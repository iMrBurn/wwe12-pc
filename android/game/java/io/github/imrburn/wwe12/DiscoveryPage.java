// DISCOVERY page: the community's mods (search, type, sort, 24 per page, a page per mod, install) and the mods
// installed on this phone. Same source and rules as the PC launcher's port/src/launcher/discovery.h; the look of the
// list follows KaikoClanworth1's SvR 2011 launchers. Nothing is read from the network before the player says yes,
// and a mod is downloaded only after a second yes.
package io.github.imrburn.wwe12;

import android.app.AlertDialog;
import android.content.Context;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.graphics.Color;
import android.text.Editable;
import android.text.InputType;
import android.text.TextUtils;
import android.text.TextWatcher;
import android.view.Gravity;
import android.view.View;
import android.view.inputmethod.EditorInfo;
import android.view.inputmethod.InputMethodManager;
import android.widget.AdapterView;
import android.widget.Button;
import android.widget.EditText;
import android.widget.ImageView;
import android.widget.LinearLayout;
import android.widget.Spinner;
import android.widget.TextView;
import android.widget.Toast;

import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.util.ArrayList;
import java.util.Collections;
import java.util.Comparator;
import java.util.HashMap;
import java.util.HashSet;
import java.util.List;
import java.util.Locale;
import java.util.Map;
import java.util.Set;
import java.util.TreeSet;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;

final class DiscoveryPage {
    static final int PER_PAGE = 24, MAX_PICTURES = 80;
    static final String[] SORTS = {"Newest", "Name A-Z", "Author"};

    // Shared by the screens built one after the other (the launcher rebuilds itself after some settings), so a running
    // download goes on and reports to the screen that is there. Touched on the UI thread only.
    private static final ExecutorService work = Executors.newSingleThreadExecutor();  // list, install, mods folder
    private static final ExecutorService pictures = Executors.newFixedThreadPool(3);
    private static DiscoveryPage current;
    private static CommunityIndex.Index index;
    private static boolean loading, busy;
    private static String problem = "", status = "", statusId = "";
    private static boolean statusOk;
    private static List<Mods.Mod> installed = new ArrayList<>();
    private static List<String> conflicts = new ArrayList<>(), ownPictures = new ArrayList<>(), ownFiles = new ArrayList<>();
    private static String packWarning = "";
    private static int dumped;

    private final LauncherActivity a;
    private final LinearLayout page;
    private final Map<String, Bitmap> bitmaps = new HashMap<>();
    private final Set<String> asked = new HashSet<>();
    private String search = "", type = "";
    private int sort, number, listScroll;
    private CommunityIndex.Entry open;      // the mod whose page is shown, null = the list
    private int tab;                        // LIST, INSTALLED, TEXTURES
    static final int LIST = 0, INSTALLED = 1, TEXTURES = 2;
    private LinearLayout results;           // the part under the search bar
    private TextView statusView;

    DiscoveryPage(LauncherActivity a, LinearLayout page) {
        this.a = a;
        this.page = page;
        current = this;
    }

    /** The page comes on screen (LauncherActivity.showPage). */
    void show(int tab) {
        this.tab = tab;
        open = null;
        build();
        readInstalled();
        if (tab == LIST && consent() && index == null) load();
    }

    /** Back: from a mod's page to the list. False = nothing to close here. */
    boolean back() {
        if (tab != LIST || open == null) return false;
        open = null;
        build();
        a.scroll.post(() -> a.scroll.scrollTo(0, listScroll));
        return true;
    }

    private boolean consent() { return a.prefs.getBoolean("discovery_consent", false); }

    private static void refresh() {
        DiscoveryPage p = current;
        if (p != null && !p.a.isDestroyed()) p.build();
    }

    // ---- work ----

    private void readInstalled() {
        final Mods mods = new Mods(a);
        final boolean closed = !GameFiles.gameRunning(a);
        work.execute(() -> {
            if (closed)
                try {
                    mods.check();
                } catch (IOException ignored) {  // (said when the player changes a mod)
                }
            read(mods, () -> { });
        });
    }

    // Worker thread: what the tabs show, then "then" and a new drawing on the UI thread.
    private void read(Mods mods, Runnable then) {
        final List<Mods.Mod> list = mods.list();
        final List<String> pictures = mods.own(true), files = mods.own(false);
        final String warning = mods.packWarning();
        final int dumps = mods.dumped();
        a.runOnUiThread(() -> {
            installed = list;
            conflicts = new ArrayList<>(mods.conflicts);
            ownPictures = pictures;
            ownFiles = files;
            packWarning = warning;
            dumped = dumps;
            then.run();
            refresh();
        });
    }

    private boolean isInstalled(CommunityIndex.Entry e) {
        for (Mods.Mod m : installed) if (m.id.equalsIgnoreCase(Mods.folderId(e.id))) return true;
        return false;
    }

    private void load() {
        if (loading) return;
        loading = true;
        problem = "";
        asked.clear();  // (pictures that failed are asked again)
        build();
        final Context c = a.getApplicationContext();
        final boolean test = CommunityIndex.testFolder(c) != null;
        work.execute(() -> {
            CommunityIndex.Index got = null;
            String error = "";
            File copy = new File(c.getCacheDir(), "discovery_index.json");
            try {
                byte[] json = CommunityIndex.bytes(c, "index.json", CommunityIndex.MAX_INDEX);
                got = CommunityIndex.parse(json);
                if (!test) try (OutputStream out = new FileOutputStream(copy)) { out.write(json); }
            } catch (IOException e) {
                error = "Could not read the list: " + reason(e);
                if (got == null && !test && copy.isFile() && copy.length() <= CommunityIndex.MAX_INDEX)
                    try (InputStream in = new FileInputStream(copy)) {  // the last list read
                        java.io.ByteArrayOutputStream b = new java.io.ByteArrayOutputStream();
                        byte[] buf = new byte[1 << 16];
                        for (int n; (n = in.read(buf)) > 0; ) b.write(buf, 0, n);
                        got = CommunityIndex.parse(b.toByteArray());
                        error = "No connection: this is the last list read.";
                    } catch (IOException ignored) {
                    }
            }
            final CommunityIndex.Index result = got;
            final String text = got != null && !error.startsWith("No connection") ? "" : error;
            a.runOnUiThread(() -> {
                loading = false;
                if (result != null) index = result;
                problem = text;
                refresh();
            });
        });
    }

    private static String reason(IOException e) {
        if (e instanceof java.net.UnknownHostException) return "no internet connection.";
        if (e instanceof java.net.SocketTimeoutException) return "GitHub did not answer in time.";
        return e.getMessage() != null ? e.getMessage() : "read error.";
    }

    // Shows the picture when it is there (asked once per screen).
    private void picture(ImageView view, String rel, long max) {
        Bitmap b = bitmaps.get(rel);
        if (b != null) {
            view.setImageBitmap(b);
            return;
        }
        view.setTag(rel);
        if (rel.isEmpty() || !asked.add(rel)) return;
        final Context c = a.getApplicationContext();
        pictures.execute(() -> {
            Bitmap got = null;
            try {
                byte[] data = CommunityIndex.bytes(c, rel, max);
                BitmapFactory.Options o = new BitmapFactory.Options();
                o.inJustDecodeBounds = true;
                BitmapFactory.decodeByteArray(data, 0, data.length, o);
                if (o.outWidth > 0 && o.outHeight > 0 && o.outWidth <= 4096 && o.outHeight <= 4096) {
                    o.inJustDecodeBounds = false;
                    o.inSampleSize = Math.max(1, Math.max(o.outWidth, o.outHeight) / 1024);
                    got = BitmapFactory.decodeByteArray(data, 0, data.length, o);
                }
            } catch (IOException ignored) {  // no picture: the type stays written in its place
            }
            final Bitmap result = got;
            a.runOnUiThread(() -> {
                if (result == null) return;
                if (bitmaps.size() >= MAX_PICTURES) {
                    bitmaps.clear();
                    asked.clear();
                }
                bitmaps.put(rel, result);
                ImageView now = page.findViewWithTag(rel);
                if (now != null) now.setImageBitmap(result);
            });
        });
    }

    private void say(String id, String text, boolean ok) {
        statusId = id;
        status = text;
        statusOk = ok;
    }

    // One change of the mods folder at a time, the game closed; the result is written on the page.
    private interface Job { String run(Mods mods) throws IOException; }

    private void change(String id, String doing, Job job) {
        if (busy) return;
        if (GameFiles.gameRunning(a)) {
            say(id, "The game is running: close it first.", false);
            build();
            return;
        }
        busy = true;
        say(id, doing, true);
        build();
        final Mods mods = new Mods(a);
        work.execute(() -> {
            String text;
            boolean ok = true;
            try {
                text = job.run(mods);
            } catch (IOException | RuntimeException e) {
                ok = false;
                text = e.getMessage() != null ? e.getMessage() : "It did not work (" + e.getClass().getSimpleName() + ").";
            }
            final String said = text;
            final boolean fine = ok;
            read(mods, () -> {
                busy = false;
                say(id, said, fine);
                // (the installed list is long: its status line, at the top, may be out of sight)
                if (id.isEmpty() && !a.isDestroyed()) Toast.makeText(a, said, Toast.LENGTH_LONG).show();
            });
        });
    }

    private void install(final CommunityIndex.Entry e) {
        final Context c = a.getApplicationContext();
        change(e.id, "Downloading...", mods -> {
            File file = new File(c.getCacheDir(), "discovery_download.svrmod");
            try {
                final int[] shown = {-1};
                try {
                    CommunityIndex.download(c, e, file, done -> {
                        final int percent = (int) (done * 100 / e.size);
                        if (percent == shown[0]) return;
                        shown[0] = percent;
                        a.runOnUiThread(() -> {
                            if (!busy) return;
                            status = percent < 100 ? "Downloading... " + percent + " %" : "Installing...";
                            if (current != null && current.statusView != null) current.statusView.setText(status);
                        });
                    });
                } catch (IOException x) {
                    throw new IOException("Download refused or cut: " + reason(x));
                }
                return "Installed: " + mods.install(file, e.id, false) + ". It is in the game at its next start.";
            } finally {
                file.delete();
            }
        });
    }

    // ---- the screens ----

    private TextView label(LinearLayout to, String s, int sp, int color) {
        TextView t = a.text(s, sp, color, false);
        to.addView(t);
        return t;
    }

    private LinearLayout row(LinearLayout to) {
        LinearLayout r = new LinearLayout(a);
        r.setOrientation(LinearLayout.HORIZONTAL);
        r.setGravity(Gravity.CENTER_VERTICAL);
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(LinearLayout.LayoutParams.MATCH_PARENT,
                LinearLayout.LayoutParams.WRAP_CONTENT);
        lp.topMargin = Ui.dp(a, 8);
        to.addView(r, lp);
        return r;
    }

    private LinearLayout.LayoutParams share(int leftDp) {
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 1f);
        lp.leftMargin = Ui.dp(a, leftDp);
        return lp;
    }

    private Button button(LinearLayout to, String s, Runnable r) {
        Button b = a.button(s, false);
        b.setOnClickListener(v -> r.run());
        to.addView(b);
        return b;
    }

    private void build() {
        page.removeAllViews();
        statusView = null;
        results = null;
        if (tab == INSTALLED) buildInstalled();
        else if (tab == TEXTURES) buildTextures();
        else if (!consent()) buildConsent();
        else if (open != null) buildMod(open);
        else buildList();
    }

    private void buildConsent() {
        LinearLayout box = a.panel(page, "COMMUNITY MODS");
        label(box, "DISCOVERY shows mods made by players and shared on GitHub.", 14, Color.WHITE);
        label(box, "\nNothing is read from the internet until you tap the button below. Then the launcher reads the list of "
                + "mods and the pictures of the page you look at, from raw.githubusercontent.com. It sends nothing about you. "
                + "A mod is downloaded only when you tap INSTALL and confirm.", 13, Color.LTGRAY);
        label(box, "\nThese mods are made by players and are not checked by us. The launcher refuses programs, and every "
                + "file is checked against the list's SHA-256. Install only what you trust.\n", 13, Ui.ORANGE);
        button(box, "LOOK AT THE COMMUNITY MODS", () -> {
            a.prefs.edit().putBoolean("discovery_consent", true).apply();
            build();
            load();
        });
    }

    private void buildList() {
        LinearLayout bar = a.panel(page, "SEARCH");
        LinearLayout line = row(bar);
        final EditText edit = new EditText(a);
        edit.setSingleLine(true);
        edit.setInputType(InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS);
        edit.setImeOptions(EditorInfo.IME_ACTION_SEARCH | EditorInfo.IME_FLAG_NO_EXTRACT_UI);
        edit.setHint("Name, author, tag");
        edit.setHintTextColor(Color.GRAY);
        edit.setTextColor(Ui.TEXT);
        edit.setTextSize(15);
        edit.setBackground(Ui.box(a, Ui.SURFACE2));
        edit.setPadding(Ui.dp(a, 12), Ui.dp(a, 11), Ui.dp(a, 12), Ui.dp(a, 11));
        edit.setText(search);
        line.addView(edit, share(0));
        final Runnable go = () -> {
            ((InputMethodManager) a.getSystemService(Context.INPUT_METHOD_SERVICE)).hideSoftInputFromWindow(edit.getWindowToken(), 0);
            edit.clearFocus();
            if (results != null) a.scroll.smoothScrollTo(0, page.getTop() + results.getTop());
        };
        Button search = button(line, "SEARCH", go);
        ((LinearLayout.LayoutParams) search.getLayoutParams()).leftMargin = Ui.dp(a, 8);
        edit.setOnEditorActionListener((v, action, key) -> {
            go.run();
            return true;
        });
        edit.addTextChangedListener(new TextWatcher() {
            public void beforeTextChanged(CharSequence s, int x, int y, int z) {}
            public void onTextChanged(CharSequence s, int x, int y, int z) {}
            public void afterTextChanged(Editable s) {
                DiscoveryPage.this.search = s.toString();
                number = 0;
                buildResults();
            }
        });

        LinearLayout drops = row(bar);
        final List<String> types = new ArrayList<>();
        types.add("");
        if (index != null) {
            TreeSet<String> all = new TreeSet<>();
            for (CommunityIndex.Entry e : index.entries) all.addAll(e.types);
            types.addAll(all);
        }
        String[] names = types.toArray(new String[0]);
        names[0] = "All types";
        if (!types.contains(type)) type = "";
        drops.addView(drop("Type", names, types.indexOf(type), i -> type = types.get(i)), share(0));
        drops.addView(drop("Sort", SORTS, sort, i -> sort = i), share(8));

        button(line, "REFRESH", this::load);

        results = new LinearLayout(a);
        results.setOrientation(LinearLayout.VERTICAL);
        page.addView(results);
        buildResults();
    }

    private View drop(String label, String[] names, final int now, final Ui.Picked picked) {
        Spinner s = Ui.spinner(a, names);
        s.setSelection(now);
        final int[] last = {now};
        s.setOnItemSelectedListener(new AdapterView.OnItemSelectedListener() {
            public void onItemSelected(AdapterView<?> p, View v, int i, long id) {
                if (i == last[0]) return;
                last[0] = i;
                picked.picked(i);
                number = 0;
                buildResults();
            }
            public void onNothingSelected(AdapterView<?> p) {}
        });
        LinearLayout l = new LinearLayout(a);
        l.setOrientation(LinearLayout.VERTICAL);
        l.addView(a.text(label, 12, Color.GRAY, false));
        l.addView(s);
        return l;
    }

    private boolean matches(CommunityIndex.Entry e, String needle) {
        if (!type.isEmpty() && !e.types.contains(type)) return false;
        if (needle.isEmpty() || e.name.toLowerCase(Locale.ROOT).contains(needle)
                || e.author.toLowerCase(Locale.ROOT).contains(needle)) return true;
        for (String t : e.tags) if (t.toLowerCase(Locale.ROOT).contains(needle)) return true;
        return false;
    }

    // The lines under the search bar: rebuilt alone while the player types (the keyboard stays).
    private void buildResults() {
        if (results == null) return;
        results.removeAllViews();
        LinearLayout box = a.panel(results, a.wideLayout ? null : "MODS");
        if (loading) label(box, "Reading the list...", 14, Color.LTGRAY);
        if (!problem.isEmpty()) label(box, problem, 13, Ui.ORANGE);
        if (index == null) return;
        if (index.entries.isEmpty()) {
            label(box, "No community mods yet.", 16, Color.WHITE);
            label(box, "Share yours: docs/SHARING_MODS.md on the project's GitHub page (iMrBurn/wwe12-pc) says how, "
                    + "with the Mod Maker on a PC.", 12, Color.GRAY);
        } else {
            List<CommunityIndex.Entry> found = new ArrayList<>();
            String needle = search.trim().toLowerCase(Locale.ROOT);
            for (CommunityIndex.Entry e : index.entries) if (matches(e, needle)) found.add(e);
            Comparator<CommunityIndex.Entry> by = sort == 1 ? (x, y) -> x.name.compareToIgnoreCase(y.name)
                    : sort == 2 ? (x, y) -> x.author.compareToIgnoreCase(y.author) : (x, y) -> y.date().compareTo(x.date());
            Collections.sort(found, by);
            int pages = Math.max(1, (found.size() + PER_PAGE - 1) / PER_PAGE);
            number = Math.min(number, pages - 1);
            label(box, found.size() + " found. Tap a mod for its page.", 13, Color.LTGRAY);
            for (int i = number * PER_PAGE; i < Math.min(found.size(), (number + 1) * PER_PAGE); i++) card(box, found.get(i));
            if (pages > 1) {
                LinearLayout nav = row(box);
                button(nav, "PREVIOUS", () -> turn(-1)).setEnabled(number > 0);
                TextView t = a.text("Page " + (number + 1) + " / " + pages, 14, Color.WHITE, false);
                t.setGravity(Gravity.CENTER);
                nav.addView(t, share(0));
                button(nav, "NEXT", () -> turn(1)).setEnabled(number + 1 < pages);
            }
        }
        if (index.forModMaker > 0)
            label(box, index.forModMaker + " creation(s) (CAW, logos) install from the Mod Maker on a PC.", 12, Color.GRAY);
        if (index.skipped > 0)
            label(box, index.skipped + " entry(ies) of the list were refused (invalid or not allowed).", 12, Color.GRAY);
        TextView stop = label(box, "\nStop reading community mods", 12, Color.GRAY);
        stop.setOnClickListener(v -> {
            a.prefs.edit().putBoolean("discovery_consent", false).apply();
            index = null;
            problem = "";
            build();
        });
    }

    private void turn(int by) {
        number += by;
        buildResults();
        a.scroll.scrollTo(0, 0);
    }

    private static String facts(CommunityIndex.Entry e) {
        String s = GameFiles.formatSize(e.size) + (e.date().isEmpty() ? "" : "  |  " + e.date());
        if (e.downloads > 0) s += "  |  " + e.downloads + " downloads";  // (only when the list gives them)
        if (e.upvotes > 0) s += "  |  " + e.upvotes + " votes";
        return s;
    }

    private void card(LinearLayout to, final CommunityIndex.Entry e) {
        LinearLayout r = row(to);
        r.setBackground(Ui.box(a, Ui.SURFACE2));
        r.setPadding(Ui.dp(a, 8), Ui.dp(a, 8), Ui.dp(a, 8), Ui.dp(a, 8));
        ImageView pic = new ImageView(a);
        pic.setScaleType(ImageView.ScaleType.CENTER_CROP);
        pic.setBackgroundColor(Ui.LINE);
        picture(pic, e.preview, CommunityIndex.MAX_PREVIEW);
        r.addView(pic, new LinearLayout.LayoutParams(Ui.dp(a, 112), Ui.dp(a, 63)));
        LinearLayout words = new LinearLayout(a);
        words.setOrientation(LinearLayout.VERTICAL);
        one(words, e.name, 16, Ui.TEXT, true);
        one(words, "by " + e.author + "  |  " + TextUtils.join(", ", e.types), 12, Ui.SOFT, false);
        label(words, facts(e), 12, Ui.MUTED);
        if (isInstalled(e)) one(words, "INSTALLED", 12, Ui.GREEN, true);
        r.addView(words, share(10));
        r.setOnClickListener(v -> {
            listScroll = a.scroll.getScrollY();
            open = e;
            if (!busy) say("", "", true);
            build();
            a.scroll.scrollTo(0, 0);
        });
    }

    private void one(LinearLayout to, String s, int sp, int color, boolean bold) {
        TextView t = a.text(s, sp, color, bold);
        t.setSingleLine(true);
        t.setEllipsize(TextUtils.TruncateAt.END);
        to.addView(t);
    }

    private void showStatus(LinearLayout box, String id) {
        if (status.isEmpty() || !statusId.equals(id)) return;
        statusView = label(box, status, 14, statusOk ? Ui.GREEN : Ui.RED);
    }

    private void buildMod(final CommunityIndex.Entry e) {
        LinearLayout box = a.panel(page, null);
        button(box, "< BACK TO THE LIST", this::back);
        label(box, "", 6, Color.GRAY);
        box.addView(a.text(e.name, 24, Color.WHITE, true));
        label(box, "by " + e.author + (e.version.isEmpty() ? "" : "   v" + e.version), 14, Ui.SOFT);
        if (!e.creator.isEmpty()) label(box, "Original creator: " + e.creator, 13, Ui.SOFT);
        List<String> pics = e.pics.isEmpty() && !e.preview.isEmpty() ? Collections.singletonList(e.preview) : e.pics;
        for (String rel : pics) {
            ImageView v = new ImageView(a);
            v.setAdjustViewBounds(true);
            v.setMaxWidth(Ui.dp(a, 480));
            v.setMaxHeight(Ui.dp(a, 360));
            v.setScaleType(ImageView.ScaleType.FIT_START);
            picture(v, rel, CommunityIndex.MAX_PIC);
            LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(LinearLayout.LayoutParams.MATCH_PARENT,
                    LinearLayout.LayoutParams.WRAP_CONTENT);
            lp.topMargin = Ui.dp(a, 8);
            box.addView(v, lp);
        }
        label(box, "", 6, Color.GRAY);
        label(box, "Type: " + TextUtils.join(", ", e.types), 13, Color.LTGRAY);
        if (!e.tags.isEmpty()) label(box, "Tags: " + TextUtils.join(", ", e.tags), 13, Color.LTGRAY);
        label(box, facts(e), 13, Color.LTGRAY);
        if (!e.port.isEmpty()) label(box, "Made for the port version: " + e.port, 13, Color.LTGRAY);
        if (!e.description.isEmpty()) label(box, "\n" + e.description, 14, Color.WHITE);
        if (!e.notes.isEmpty()) label(box, "\nNotes: " + e.notes, 13, Color.LTGRAY);
        label(box, "", 6, Color.GRAY);
        final boolean again = isInstalled(e);
        if (again) label(box, "Already installed (installing again replaces it).", 13, Ui.GREEN);
        showStatus(box, e.id);
        button(box, again ? "INSTALL AGAIN" : "INSTALL", () -> new AlertDialog.Builder(a)
                .setTitle("Download and install this mod?")
                .setMessage(e.name + "\nby " + e.author + "\n" + GameFiles.formatSize(e.size) + ", from " + CommunityIndex.repoName(a)
                        + "\n\nThe file is checked (size and SHA-256) before it is installed. A mod made by a player is not "
                        + "checked by us.")
                .setPositiveButton("Install", (d, w) -> install(e))
                .setNegativeButton("Cancel", null).show()).setEnabled(!busy);
    }

    private static final int SHOWN = 60;  // (lines of a long list: more would make the page slow)

    /** Files picked by the player (LauncherActivity.onActivityResult). */
    void picked(int request, List<android.net.Uri> uris) {
        final Context c = a.getApplicationContext();
        if (uris.isEmpty()) return;
        if (request == LauncherActivity.SAVE_DUMPS) {
            change("", "Writing the .zip...", mods -> mods.exportDumps(uris.get(0)));
        } else if (request == LauncherActivity.PICK_TEXTURES || request == LauncherActivity.PICK_GAME_FILES) {
            change("", "Copying...", mods -> mods.addOwn(uris, request == LauncherActivity.PICK_TEXTURES));
        } else {
            change("", "Installing...", mods -> {
                StringBuilder ok = new StringBuilder(), bad = new StringBuilder();
                File temp = new File(c.getCacheDir(), "picked.svrmod");
                for (android.net.Uri uri : uris) {
                    String name = GameFiles.displayName(c, uri);
                    if (name == null) name = "mod";
                    try {
                        GameFiles.copy(c, uri, temp, t -> { }, name);
                        String id = name.replaceAll("(?i)(\\.zip|\\.svrmod)+$", "");
                        ok.append(ok.length() > 0 ? ", " : "").append(mods.install(temp, id, true));
                    } catch (java.util.zip.ZipException e) {
                        bad.append("\n").append(name).append(": not a mod (.svrmod), or a damaged file.");
                    } catch (IOException e) {
                        bad.append("\n").append(name).append(": ").append(e.getMessage());
                    } finally {
                        temp.delete();
                    }
                }
                if (ok.length() == 0) throw new IOException(bad.toString().trim());
                return "Installed: " + ok + ". In the game at its next start." + bad;
            });
        }
    }

    private void buildInstalled() {
        LinearLayout box = a.panel(page, "INSTALLED MODS");
        button(box, "INSTALL A MOD FILE (.svrmod)", () -> a.pickFiles(LauncherActivity.PICK_MOD)).setEnabled(!busy);
        showStatus(box, "");
        if (!packWarning.isEmpty())
            label(box, "Added superstars removed but kept by the game (your save may use them): " + packWarning
                    + ". Superstar mods added since don't get into the game: put the mod back.", 13, Ui.RED);
        for (int i = 0; i < Math.min(conflicts.size(), 8); i++) label(box, conflicts.get(i), 12, Ui.ORANGE);
        if (conflicts.size() > 8) label(box, "... and " + (conflicts.size() - 8) + " more file(s) left out.", 12, Ui.ORANGE);
        if (installed.isEmpty())
            label(box, "No mod installed yet. Take one in DISCOVERY, or install a .svrmod file from this phone.", 14, Color.LTGRAY);
        else
            label(box, "Changes are in the game at its next start. Before removing an added superstar, stop using them in your "
                    + "save (Universe, matches, rivalries): else the game keeps them.", 12, Color.GRAY);
        for (final Mods.Mod m : installed) {
            LinearLayout r = row(box);
            String about = m.type + (m.author.isEmpty() ? "" : ", by " + m.author) + (m.version.isEmpty() ? "" : ", v" + m.version)
                    + ", " + m.files + " file(s)";
            View sw = Ui.switchRow(a, m.name + "\n" + about, m.on, (b, on) -> change("", on ? "Switching on..." : "Switching off...",
                    mods -> {
                        mods.setOn(m, on);
                        return m.name + (on ? " is on." : " is off.");
                    }));
            r.addView(sw, share(0));
            remove(r, "Remove " + m.name + " for good?", mods -> {
                mods.remove(m);
                return "Removed " + m.name + ".";
            });
        }

        LinearLayout own = a.panel(page, "YOUR OWN GAME FILES");
        label(own, "Files that replace the ones of the disc, without a mod: a .zip with the disc's folders (pac/..., movies/...). "
                + "Same as the mods folder on PC.", 12, Color.GRAY);
        button(own, "ADD FILES FROM A .ZIP", () -> a.pickFiles(LauncherActivity.PICK_GAME_FILES)).setEnabled(!busy);
        ownList(own, ownFiles, false);
    }

    private void remove(LinearLayout r, String question, Job job) {
        Button del = button(r, "REMOVE", () -> new AlertDialog.Builder(a).setMessage(question)
                .setPositiveButton("Remove", (d, w) -> change("", "Removing...", job)).setNegativeButton("Cancel", null).show());
        ((LinearLayout.LayoutParams) del.getLayoutParams()).leftMargin = Ui.dp(a, 8);
        del.setEnabled(!busy);
    }

    private void ownList(LinearLayout box, final List<String> files, final boolean pictures) {
        for (int i = 0; i < Math.min(files.size(), SHOWN); i++) {
            final String f = files.get(i);
            LinearLayout r = row(box);
            r.addView(a.text(f, 13, Color.WHITE, false), share(0));
            remove(r, "Remove " + f + "?", mods -> {
                mods.removeOwn(pictures, f);
                return "Removed " + f + ".";
            });
        }
        if (files.size() > SHOWN) label(box, "... and " + (files.size() - SHOWN) + " more.", 12, Color.GRAY);
        if (files.size() > 1) {
            final List<String> all = new ArrayList<>(files);
            button(box, "REMOVE ALL (" + files.size() + ")", () -> new AlertDialog.Builder(a)
                    .setMessage("Remove these " + all.size() + " files? The mods installed are not touched.")
                    .setPositiveButton("Remove", (d, w) -> change("", "Removing...", mods -> {
                        for (String f : all) mods.removeOwn(pictures, f);
                        return "Removed " + all.size() + " files.";
                    })).setNegativeButton("Cancel", null).show()).setEnabled(!busy);
        }
    }

    // The PC launcher's Textures tab: the game's textures out as pictures, the player's own ones in.
    private void buildTextures() {
        LinearLayout in = a.panel(page, "YOUR TEXTURES");
        label(in, "A picture whose name ends with a texture's number (..._0123456789abcdef.png or .dds) replaces that texture in the "
                + "game, at any size. Add pictures, or a .zip of them.", 12, Color.GRAY);
        button(in, "ADD TEXTURES (.png, .dds, .zip)", () -> a.pickFiles(LauncherActivity.PICK_TEXTURES)).setEnabled(!busy);
        showStatus(in, "");
        ownList(in, ownPictures, true);

        LinearLayout out = a.panel(page, "GET THE GAME'S TEXTURES");
        label(out, "Switch this on, play, and every texture shown is saved once as a picture with the right name. Change the picture, "
                + "then add it above. Switch it off afterwards: it makes the game slower.", 12, Color.GRAY);
        out.addView(a.toggle("Save the textures shown in the game", "wwe12_texture_dump", false));
        label(out, dumped + " texture(s) saved.", 14, Color.WHITE);
        if (dumped > 0) {
            button(out, "EXPORT THEM (.zip)", () -> a.saveZip(LauncherActivity.SAVE_DUMPS, "WWE12-textures.zip")).setEnabled(!busy);
            button(out, "DELETE THEM", () -> new AlertDialog.Builder(a).setMessage("Delete the " + dumped + " saved textures?")
                    .setPositiveButton("Delete", (d, w) -> change("", "Deleting...", mods -> {
                        mods.clearDumps();
                        return "Saved textures deleted.";
                    })).setNegativeButton("Cancel", null).show()).setEnabled(!busy);
        }
    }
}
