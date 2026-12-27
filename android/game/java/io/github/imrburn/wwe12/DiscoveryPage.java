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
import android.os.Build;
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

    private final LauncherActivity a;
    private final LinearLayout page;
    private final Map<String, Bitmap> bitmaps = new HashMap<>();
    private final Set<String> asked = new HashSet<>();
    private String search = "", type = "";
    private int sort, number, listScroll;
    private CommunityIndex.Entry open;      // the mod whose page is shown, null = the list
    private boolean showInstalled;
    private LinearLayout results;           // the part under the search bar
    private TextView statusView;
    private Object backCallback;            // Android 13+: the back gesture goes to the list first

    DiscoveryPage(LauncherActivity a, LinearLayout page) {
        this.a = a;
        this.page = page;
        current = this;
    }

    /** The page comes on screen (LauncherActivity.showPage). */
    void show() {
        build();
        readInstalled();
        if (consent() && index == null) load();
    }

    /** The page or the launcher leaves the screen. */
    void hide() { watchBack(false); }

    /** Back: from a mod's page to the list. False = nothing to close here. */
    boolean back() {
        if (open == null && !showInstalled) return false;
        open = null;
        showInstalled = false;
        build();
        a.scroll.post(() -> a.scroll.scrollTo(0, listScroll));
        return true;
    }

    private void watchBack(boolean on) {
        if (Build.VERSION.SDK_INT < 33) return;  // LauncherActivity.onBackPressed
        android.window.OnBackInvokedCallback cb = (android.window.OnBackInvokedCallback) backCallback;
        if (on && cb == null) {
            cb = this::back;
            a.getOnBackInvokedDispatcher().registerOnBackInvokedCallback(0, cb);
            backCallback = cb;
        } else if (!on && cb != null) {
            a.getOnBackInvokedDispatcher().unregisterOnBackInvokedCallback(cb);
            backCallback = null;
        }
    }

    private boolean consent() { return a.prefs.getBoolean("discovery_consent", false); }

    private static void refresh() {
        DiscoveryPage p = current;
        if (p != null && !p.a.isDestroyed()) p.build();
    }

    // ---- work ----

    private void readInstalled() {
        final Mods mods = new Mods(a);
        work.execute(() -> {
            final List<Mods.Mod> list = mods.list();
            a.runOnUiThread(() -> {
                installed = list;
                refresh();
            });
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
            final List<Mods.Mod> list = mods.list();
            a.runOnUiThread(() -> {
                busy = false;
                installed = list;
                say(id, said, fine);
                refresh();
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
                return "Installed: " + mods.install(file, e.id) + ". It is in the game at its next start.";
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
        boolean here = page.getVisibility() == View.VISIBLE;
        watchBack(here && (open != null || showInstalled));
        if (showInstalled) buildInstalled();
        else if (!consent()) buildConsent();
        else if (open != null) buildMod(open);
        else buildList();
    }

    private void installedButton(LinearLayout to) {
        button(to, "MY INSTALLED MODS (" + installed.size() + ")", () -> {
            listScroll = a.scroll.getScrollY();
            showInstalled = true;
            say("", "", true);
            build();
            a.scroll.scrollTo(0, 0);
        });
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
        installedButton(a.panel(page, null));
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

        LinearLayout buttons = row(bar);
        button(buttons, "REFRESH", this::load);
        TextView gap = a.text("", 12, Color.GRAY, false);
        buttons.addView(gap, share(0));
        installedButton(buttons);

        results = new LinearLayout(a);
        results.setOrientation(LinearLayout.VERTICAL);
        page.addView(results);
        buildResults();
    }

    private interface Picked { void picked(int i); }

    private View drop(String label, String[] names, final int now, final Picked picked) {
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
        return a.dropRow(label, s);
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

    private void buildInstalled() {
        LinearLayout box = a.panel(page, "INSTALLED MODS");
        button(box, "< BACK", this::back);
        label(box, "Changes are in the game at its next start. Before removing an added superstar, stop using them in your "
                + "save (Universe, matches, rivalries): else the game keeps them.", 12, Color.GRAY);
        showStatus(box, "");
        if (installed.isEmpty()) label(box, "No mod installed yet.", 14, Color.LTGRAY);
        for (final Mods.Mod m : installed) {
            LinearLayout r = row(box);
            String about = m.type + (m.author.isEmpty() ? "" : ", by " + m.author) + (m.version.isEmpty() ? "" : ", v" + m.version);
            View sw = Ui.switchRow(a, m.name + "\n" + about, m.on, (b, on) -> change("", on ? "Switching on..." : "Switching off...",
                    mods -> {
                        mods.setOn(m, on);
                        return m.name + (on ? " is on." : " is off.");
                    }));
            r.addView(sw, share(0));
            Button del = button(r, "REMOVE", () -> new AlertDialog.Builder(a)
                    .setMessage("Remove " + m.name + " for good?")
                    .setPositiveButton("Remove", (d, w) -> change("", "Removing...", mods -> {
                        mods.remove(m);
                        return "Removed " + m.name + ".";
                    }))
                    .setNegativeButton("Cancel", null).show());
            ((LinearLayout.LayoutParams) del.getLayoutParams()).leftMargin = Ui.dp(a, 8);
            del.setEnabled(!busy);
        }
    }
}
