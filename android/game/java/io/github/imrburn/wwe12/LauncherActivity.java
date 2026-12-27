// WWE '12 PC - Android launcher: first screen of the app (the PC launcher is Windows-only).
// Choose the game (an ISO picked with Android's file picker, or files copied into game/),
// a few settings written to wwe12.toml like the PC launcher does, share the last log, PLAY.
package io.github.imrburn.wwe12;

import android.app.Activity;
import android.content.ClipData;
import android.content.Intent;
import android.content.SharedPreferences;
import android.content.pm.PackageInfo;
import android.database.Cursor;
import android.graphics.Color;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.net.Uri;
import android.os.Bundle;
import android.provider.OpenableColumns;
import android.view.Gravity;
import android.view.View;
import android.widget.AdapterView;
import android.widget.ArrayAdapter;
import android.widget.Button;
import android.widget.CheckBox;
import android.widget.CompoundButton;
import android.widget.FrameLayout;
import android.widget.HorizontalScrollView;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.Spinner;
import android.widget.TextView;
import android.widget.Toast;

import java.io.File;
import java.io.RandomAccessFile;

public class LauncherActivity extends Activity {
    static final int PICK_ISO = 1;
    static final int PICK_DRIVER = 2;
    static final int PICK_DLC = 3;
    static final int PICK_DLC_FOLDER = 4;
    static final int PICK_MUSIC = 5;
    static final int YELLOW = Ui.YELLOW;   // same accent as the PC launcher
    static final int BG = Ui.BG;
    static final int PANEL = Ui.SURFACE;
    static String lastPage = "PLAY";        // the section shown again after the screen is rebuilt

    Config config;
    SharedPreferences prefs;
    TextView gameStatus;
    TextView controllerStatus;   // which controller the game will use (hides the on-screen buttons)
    LinearLayout driverBox;      // GPU DRIVER panel content, rebuilt after import / delete
    LinearLayout updateArea;     // UPDATE AVAILABLE panel, shown when GitHub has a newer version
    LinearLayout dlcBox;         // DLC panel content, rebuilt after add / remove
    TextView dlcStatus;
    MusicPage music;             // MUSIC page: the player's own entrance songs
    DiscoveryPage discovery;     // DISCOVERY page: the community's mods, and the mods installed
    LinearLayout deviceBox;      // device warning + summary, filled by checkDevice()
    volatile DeviceCheck device;
    Button forget;
    FrameLayout frame;           // whole screen: the layout, and the loading overlay on top
    Ui.Loading loading;
    String[] pageNames;
    LinearLayout[] pageViews;
    TextView[] navItems;
    TextView pageTitle;          // big section title (wide screens)
    ScrollView scroll;
    boolean wideLayout;
    static final String[] TIPS = {
        "Tip: the phone gets warm during long matches. Lower the resolution, or turn off crowd and shadows, in SETTINGS.",
        "Tip: in CONTROLS, EDIT BUTTON LAYOUT moves and resizes the on-screen buttons, and adds your own.",
        "Tip: QUICK PRESETS in SETTINGS set the graphics for your phone in one tap.",
        "Tip: MANAGE MY SAVES can back up your save before you try something risky.",
        "Tip: a Bluetooth or USB controller works too: pair it in Android's settings.",
        "Tip: the first matches can stutter while the game builds its graphics cache."
    };

    @Override
    protected void onCreate(Bundle saved) {
        super.onCreate(saved);
        prefs = getSharedPreferences("launcher", MODE_PRIVATE);
        File dir = getExternalFilesDir(null);
        WWE12Activity.prepareFolder(this, dir);
        config = new Config(new File(dir, "wwe12.toml"));
        if (!prefs.getBoolean("android_defaults", false)) {
            // First start: phone-friendly defaults (the PC file picks the internal resolution from the screen).
            config.set("svr_render_scale", "720");
            // A phone short of memory or with slow cores starts with lighter settings (the same as the
            // PERFORMANCE PRESETS buttons), so the first match is playable; everything can be changed.
            long ramGb = Math.round(DeviceCheck.totalRam(this) / (1024.0 * 1024 * 1024));
            int mhz = DeviceCheck.fastestCoreMhz();
            String chosen = null;
            if ((ramGb > 0 && ramGb <= 4) || (mhz > 0 && mhz < 2000)) {
                config.set("svr_render_scale", "540");
                config.set("wwe12_shadows", "false");
                config.set("wwe12_crowd", "false");
                config.set("wwe12_dof", "false");
                config.set("bd_anisotropy", "0");
                chosen = "LOW-END PHONE";
            } else if ((ramGb > 0 && ramGb < 8) || (mhz > 0 && mhz < 2300)) {
                config.set("wwe12_crowd", "false");
                config.set("wwe12_dof", "false");
                config.set("bd_anisotropy", "4");
                chosen = "BALANCED";
            }
            config.save();
            prefs.edit().putBoolean("android_defaults", true).apply();
            if (chosen != null)
                Toast.makeText(this, "Graphics set to " + chosen + " for this phone (see PERFORMANCE PRESETS to change).",
                        Toast.LENGTH_LONG).show();
        }
        setContentView(buildUi(dir));
        refreshGame();
        checkDevice();
        Updater.check(this, new Updater.Found() {
            public void found(Updater.Release r) { showUpdate(r); }
        });
        onNewIntent(getIntent());
    }

    // Android's answer to an update install (Updater.install's PendingIntent).
    @Override
    protected void onNewIntent(Intent intent) {
        super.onNewIntent(intent);
        if (intent == null || !Updater.ACTION_STATUS.equals(intent.getAction())) return;
        String error = Updater.handleStatus(this, intent);
        if (error != null) Toast.makeText(this, error, Toast.LENGTH_LONG).show();
    }

    void showUpdate(final Updater.Release r) {
        updateArea.removeAllViews();
        LinearLayout p = panel(updateArea, "UPDATE AVAILABLE");
        p.addView(text("New version: " + (r.name.isEmpty() ? r.tag : r.name)
                + ". Your saves, settings and game files are kept.", 14, Color.WHITE, false));
        final TextView status = text("", 12, Color.LTGRAY, false);
        final Button go = button("DOWNLOAD AND INSTALL", true);
        go.setOnClickListener(new View.OnClickListener() {
            public void onClick(View v) {
                // Android asks once to allow installs from this app.
                if (!getPackageManager().canRequestPackageInstalls()) {
                    Toast.makeText(LauncherActivity.this, "Allow \"Install unknown apps\" for WWE '12 PC, "
                            + "then come back and tap again.", Toast.LENGTH_LONG).show();
                    startActivity(new Intent(android.provider.Settings.ACTION_MANAGE_UNKNOWN_APP_SOURCES,
                            Uri.parse("package:" + getPackageName())));
                    return;
                }
                go.setEnabled(false);
                Updater.install(LauncherActivity.this, r, new Updater.Progress() {
                    public void progress(String text, boolean done, boolean failed) {
                        status.setText(text);
                        if (failed) go.setEnabled(true);
                    }
                });
            }
        });
        p.addView(go);
        p.addView(status);
        updateArea.setVisibility(View.VISIBLE);
    }

    @Override
    protected void onPause() {
        super.onPause();
        if (music != null) music.pause();
    }

    @Override
    protected void onResume() {
        super.onResume();
        hideLoading();
        // A controller paired while the launcher was in the background shows up on return.
        String pad = TouchControls.realControllerName();
        controllerStatus.setText(pad != null
                ? "Controller detected: " + pad + " (the on-screen buttons hide while it is connected)"
                : "No controller detected: the on-screen buttons will show.");
        checkStartFailures();
        showGameError();
    }

    // Before Android 13 (later: DiscoveryPage.watchBack).
    @Override
    public void onBackPressed() {
        if (!lastPage.equals("DISCOVERY") || !discovery.back()) super.onBackPressed();
    }

    // True when the end (256 KB) of the newest game log holds this text.
    boolean lastLogHas(String needle) {
        File[] files = new File(String.valueOf(getExternalFilesDir(null)), "logs").listFiles();
        if (files == null) return false;
        File last = null;
        for (File f : files)
            if (f.getName().endsWith(".log") && (last == null || f.lastModified() > last.lastModified())) last = f;
        if (last == null) return false;
        try (java.io.RandomAccessFile r = new java.io.RandomAccessFile(last, "r")) {
            long from = Math.max(0, r.length() - 256 * 1024);
            byte[] buf = new byte[(int) (r.length() - from)];
            r.seek(from);
            r.readFully(buf);
            return new String(buf, "UTF-8").contains(needle);
        } catch (Exception e) {
            return false;
        }
    }

    // Two game starts in a row that never drew a picture (RunState "started" only): offer the safe mode.
    void checkStartFailures() {
        String state = RunState.take(this);
        if (state.isEmpty()) return;
        File reason = new File(getExternalFilesDir(null), "last_error.txt");
        // A custom GPU driver that loads but cannot make a device (PanVK on an Adreno, #56): say it at once.
        if (state.equals("started") && !reason.isFile() && DriverManager.selected(this) != null && lastLogHas("createDevice failed")) {
            new android.app.AlertDialog.Builder(this).setTitle("This GPU driver does not work")
                    .setMessage("The game could not start its graphics with the custom GPU driver you chose.\n\n"
                            + "Go back to the phone's own driver, or import another one (a Turnip driver for a Snapdragon).")
                    .setPositiveButton("USE THE PHONE'S DRIVER", new android.content.DialogInterface.OnClickListener() {
                        public void onClick(android.content.DialogInterface d, int w) {
                            DriverManager.select(LauncherActivity.this, "");
                            recreate();
                        }
                    })
                    .setNegativeButton("NOT NOW", null).show();
            return;
        }
        int fails = prefs.getInt("start_failures", 0);
        fails = state.equals("started") && !reason.isFile() ? fails + 1 : 0;  // a stop with a reason is explained by showGameError
        if (fails < 2 || isFinishing()) {
            prefs.edit().putInt("start_failures", fails).apply();
            return;
        }
        prefs.edit().putInt("start_failures", 0).apply();
        final boolean customDriver = DriverManager.selected(this) != null;
        new android.app.AlertDialog.Builder(this).setTitle("The game did not start twice")
                .setMessage("The game closed before showing a picture the last two times.\n\nSAFE MODE uses the lowest "
                        + "graphics (360p, no shadows, no crowd, no depth of field), turns the instant replay and the "
                        + "60 fps entrances off" + (customDriver ? " and goes back to the phone's own GPU driver" : "")
                        + ". You can change everything back in SETTINGS.\n\nIf it still does not start, send the log "
                        + "(SHARE LAST LOG) with your phone's name.")
                .setPositiveButton("USE SAFE MODE", new android.content.DialogInterface.OnClickListener() {
                    public void onClick(android.content.DialogInterface d, int w) {
                        config.set("svr_render_scale", "360");
                        config.set("wwe12_shadows", "false");
                        config.set("wwe12_crowd", "false");
                        config.set("wwe12_dof", "false");
                        config.set("bd_anisotropy", "0");
                        config.set("wwe12_60fps", "false");
                        config.set("wwe12_frame_mode", "original");
                        config.set("wwe12_instant_replay", "false");
                        config.save();
                        if (customDriver) DriverManager.select(LauncherActivity.this, "");
                        recreate();
                    }
                })
                .setNegativeButton("NOT NOW", null).show();
    }

    // The game stops with a reason it wrote to last_error.txt (files/): say it once, then forget it.
    void showGameError() {
        File f = new File(getExternalFilesDir(null), "last_error.txt");
        if (!f.isFile()) return;
        String text = "The game stopped.";
        try (java.io.FileInputStream in = new java.io.FileInputStream(f)) {
            java.io.ByteArrayOutputStream out = new java.io.ByteArrayOutputStream();
            byte[] buf = new byte[1024];
            for (int n; (n = in.read(buf)) > 0; ) out.write(buf, 0, n);
            if (out.size() > 0) text = out.toString("UTF-8");
        } catch (Exception ignored) {
        }
        f.delete();
        new android.app.AlertDialog.Builder(this).setTitle("The game stopped")
                .setMessage(text).setPositiveButton("OK", null).show();
    }

    // ---- UI ----------------------------------------------------------------------------------

    View buildUi(File dir) {
        // One page per section; the side menu (or the tabs on a phone held upright) shows one at a time.
        pageNames = new String[] {"PLAY", "DLC", "MUSIC", "DISCOVERY", "SETTINGS", "CONTROLS", "DRIVER", "DEBUG"};
        pageViews = new LinearLayout[pageNames.length];
        for (int i = 0; i < pageViews.length; i++) {
            pageViews[i] = new LinearLayout(this);
            pageViews[i].setOrientation(LinearLayout.VERTICAL);
        }
        LinearLayout playPage = pageViews[0], dlcPage = pageViews[1], musicPage = pageViews[2],
                discoveryPage = pageViews[3], settingsPage = pageViews[4], controlsPage = pageViews[5],
                driverPage = pageViews[6], debugPage = pageViews[7];

        // Device warning: what will stop the game, or make it run badly, on this phone. Filled by
        // checkDevice() (the check needs a background thread): a small loading bar until then.
        deviceBox = new LinearLayout(this);
        deviceBox.setOrientation(LinearLayout.VERTICAL);
        deviceBox.addView(text("Checking your phone...", 12, Color.GRAY, false));
        LinearLayout.LayoutParams barLp = new LinearLayout.LayoutParams(Ui.dp(this, 160), Ui.dp(this, 8));
        barLp.topMargin = Ui.dp(this, 6);
        deviceBox.addView(new Ui.LoadingBar(this), barLp);
        playPage.addView(deviceBox);
        // Filled by Updater.check when GitHub has a newer Android release.
        updateArea = new LinearLayout(this);
        updateArea.setOrientation(LinearLayout.VERTICAL);
        updateArea.setVisibility(View.GONE);
        playPage.addView(updateArea);

        // Game
        LinearLayout game = panel(playPage, "GAME");
        gameStatus = text("", 14, Color.WHITE, false);
        game.addView(gameStatus);
        Button pick = button("CHOOSE MY ISO", false);
        pick.setOnClickListener(new View.OnClickListener() {
            public void onClick(View v) { pickIso(); }
        });
        game.addView(pick);
        forget = button("FORGET THIS ISO (use the game folder)", false);
        forget.setOnClickListener(new View.OnClickListener() {
            public void onClick(View v) {
                prefs.edit().remove("iso_uri").remove("iso_name").apply();
                refreshGame();
            }
        });
        game.addView(forget);
        game.addView(text("Or copy your game files (or ISO) into:\n" + new File(dir, "game").getAbsolutePath(),
                12, Color.GRAY, false));

        // Saves (own screen, like the PC launcher's SAVES page)
        Button saves = button("MANAGE MY SAVES (backups, Xbox 360 import)", false);
        saves.setOnClickListener(new View.OnClickListener() {
            public void onClick(View v) { startActivity(new Intent(LauncherActivity.this, SavesActivity.class)); }
        });
        game.addView(saves);

        // DLC: packages copied into dlc/, installed by the game at its next start (as on PC)
        dlcBox = panel(dlcPage, "YOUR DLC");
        buildDlcPanel();

        // The player's own songs for Create an Entrance, copied into music/ (as on PC)
        if (music != null) music.stop();
        music = new MusicPage(this, panel(musicPage, "ENTRANCE MUSIC"));

        // Mods made by players (the PC launcher's MODS > Discovery), filled when the page is opened
        discovery = new DiscoveryPage(this, discoveryPage);

        // Quick presets for phones that drop frames.
        LinearLayout presets = panel(settingsPage, "QUICK PRESETS");
        presets.addView(text("Sets resolution, shadows, crowd, blur and texture sharpness in one tap.",
                12, Color.GRAY, false));
        presets.addView(presetButton("LOW-END PHONE (fastest)", "540", "false", "false", "false", "0"));
        presets.addView(presetButton("BALANCED", "720", "true", "false", "false", "4"));
        presets.addView(presetButton("QUALITY (strong phones)", "1080", "true", "true", "true", "16"));

        // Settings
        LinearLayout set = panel(settingsPage, "GRAPHICS AND GAME");
        set.addView(choice("Language", "user_language",
                new String[] {"English", "Deutsch", "Français", "Español", "Italiano"},
                new String[] {"1", "3", "4", "5", "6"}));
        // #77: button pictures in the game's prompts (Auto = PlayStation only when a Sony pad is connected).
        set.addView(choice("Button icons", "wwe12_button_icons",
                new String[] {"Automatic (PlayStation with a Sony pad)", "Xbox", "PlayStation"},
                new String[] {"auto", "xbox", "playstation"}));
        set.addView(choice("Internal resolution (lower = faster)", "svr_render_scale",
                new String[] {"360p (very low)", "480p (low)", "540p (fastest)", "720p (recommended)", "1080p", "Automatic (screen size)"},
                new String[] {"360", "480", "540", "720", "1080", "0"}));
        set.addView(choice("Picture shape", "bd_aspect_ratio",
                new String[] {"16:9 with black bars (original)", "Fill the whole screen (stretched)"},
                new String[] {"5", "6"}));
        // 1.0: matches and entrances take the shape of a wide phone screen (20:9...); the HUD stays in the middle.
        set.addView(toggle("Wide screens: matches and entrances fill the whole screen", "wwe12_widescreen", true));
        set.addView(toggle("FPS counter", "wwe12_show_fps"));
        // From Yexclsv's work: phone temperature after the FPS, and a message when it gets hot.
        set.addView(prefToggle("Show the phone temperature next to the FPS (battery, in C)", "temp_counter", true));
        set.addView(prefToggle("Warn me when the phone gets too hot (Android 10+)", "thermal_warning", true));
        set.addView(toggle("Shadows", "wwe12_shadows"));
        set.addView(toggle("Crowd", "wwe12_crowd"));
        set.addView(frameRateChoice());
        set.addView(toggle("Fast loading screens (shorter loads; untick if a load ever hangs)", "wwe12_fast_loading", true));
        // From Yexclsv's work: more settings and one-tap presets.
        set.addView(toggle("Depth of field (blur, heavier)", "wwe12_dof"));
        set.addView(toggle("V-sync (no tearing)", "bd_vsync"));
        set.addView(choice("Texture sharpness at an angle (lower = faster)", "bd_anisotropy",
                new String[] {"Off (fastest)", "2x", "4x", "8x", "16x"},
                new String[] {"0", "2", "4", "8", "16"}));
        set.addView(choice("Loading screens", "wwe12_load_slice_ms",
                new String[] {"Original pace", "About 2x faster"}, new String[] {"0", "12"}));

        // WWE Universe options (off by default; the Universe screens themselves are in the game's menus).
        LinearLayout uni = panel(settingsPage, "WWE UNIVERSE");
        uni.addView(choice("Title defenses in the weekly shows", "wwe12_universe_title_defenses",
                new String[] {"Original game", "Sometimes (25 %)", "Often (50 %)"}, new String[] {"0", "25", "50"}));
        uni.addView(toggle("Qualifying matches before Money in the Bank and Elimination Chamber", "wwe12_universe_qualifiers"));

        // Controls (app settings, not wwe12.toml)
        // GPU driver: the phone's own, or a custom one (Turnip...) imported from a .zip
        driverBox = panel(driverPage, "GPU DRIVER");
        buildDriverPanel();

        LinearLayout ctl = panel(controlsPage, "ON-SCREEN BUTTONS");
        ctl.addView(prefToggle("On-screen buttons (hidden while a controller is connected)", "touch_controls", true));
        // #38: on some phones a built-in device passes for a controller and hid the buttons.
        ctl.addView(prefToggle("Always show the on-screen buttons (if they vanish in the game)", "touch_always", false));
        ctl.addView(prefChoice("On-screen buttons opacity", "touch_opacity",
                new String[] {"30 %", "50 %", "70 %", "90 %"}, new int[] {30, 50, 70, 90}, 50));
        ctl.addView(prefChoice("On-screen buttons size", "touch_size",
                new String[] {"Small (70 %)", "Medium (85 %)", "Normal (100 %)", "Large (110 %)"},
                new int[] {70, 85, 100, 110}, 100));
        ctl.addView(text("USB controller: plug it in BEFORE starting the game, and accept Android's USB permission "
                + "request when it appears. Bluetooth controllers: pair them in Android first.", 12, Color.GRAY, false));
        ctl.addView(prefToggle("Bigger LT / RT touch zones (easier to hit)", "touch_big_triggers", true));
        ctl.addView(prefToggle("Vibration when pressing a button", "touch_haptics", true));
        ctl.addView(prefToggle("Game vibration (rumble) on the phone", "touch_rumble", true));
        ctl.addView(prefChoice("Vibration strength", "touch_vib_strength",
                new String[] {"Light (50 %)", "Normal", "Strong (150 %)"}, new int[] {50, 100, 150}, 100));
        ctl.addView(prefChoice("Stick dead zone (raise it if the character drifts)", "touch_deadzone",
                new String[] {"None", "5 %", "10 %", "15 %", "20 %", "30 %"}, new int[] {0, 5, 10, 15, 20, 30}, 10));
        ctl.addView(prefChoice("Stick sensitivity", "touch_sens",
                new String[] {"Low (80 %)", "Normal", "High (115 %)", "Very high (130 %)"},
                new int[] {80, 100, 115, 130}, 100));
        Button editLayout = button("EDIT BUTTON LAYOUT (move, resize, custom buttons)", false);
        editLayout.setOnClickListener(new View.OnClickListener() {
            public void onClick(View v) { startActivity(new Intent(LauncherActivity.this, LayoutEditorActivity.class)); }
        });
        ctl.addView(editLayout);
        controllerStatus = text("", 13, Color.WHITE, false);
        ctl.addView(controllerStatus);
        ctl.addView(text("Bluetooth / USB controllers (Xbox, PlayStation...) work too: pair it in Android's settings.",
                12, Color.GRAY, false));

        // Debug: tests asked of testers, without editing wwe12.toml by hand (Android/data is hard to
        // reach on recent phones). Both keys exist on PC too.
        LinearLayout dbg = panel(debugPage, "DEBUG (only if asked)");
        dbg.addView(toggle("Release unused render targets (untick to test a freeze)",
                "svr_release_stale_targets", true));
        dbg.addView(safeGpuToggle());
        dbg.addView(toggle("Game debug messages in the log (Universe, replays)", "wwe12_game_log", false));
        dbg.addView(toggle("Instant replay after matches (can freeze the game for now)",
                "wwe12_instant_replay", false));
        dbg.addView(toggle("Empty the game's cache at each start", "wwe12_fresh_cache", false));
        dbg.addView(toggle("Log the replay file's reads and writes", "replay_io_log", false));
        dbg.addView(toggle("Decode compressed textures on the CPU (Mali GPUs get it on their own)", "wwe12_bc_decode", false));
        // Test (2.0): the game's heaps move to virtual memory, more room for graphics. OFF on Android until tested
        // (the toml value overrides the built-in default, so no game code is involved). Needs a phone with 8 GB or more.
        dbg.addView(toggle("Memory beyond 512 MB (test, phones with 8 GB or more)", "wwe12_mem_unbound", false));
        dbg.addView(text("Then play until the problem, and send the log with SHARE LAST LOG.",
                12, Color.GRAY, false));

        // Support (on the PLAY page)
        LinearLayout help = panel(playPage, "SUPPORT");
        Button share = button("SHARE LAST LOG (for bug reports)", false);
        share.setOnClickListener(new View.OnClickListener() {
            public void onClick(View v) { shareLog(); }
        });
        help.addView(share);

        return assemble(dir);
    }

    // ---- Layout: side menu on wide screens, tabs and a bottom PLAY bar on a phone held upright ----

    View assemble(File dir) {
        wideLayout = getResources().getConfiguration().screenWidthDp >= 600;
        getWindow().setBackgroundDrawable(new android.graphics.drawable.ColorDrawable(BG));

        FrameLayout stack = new FrameLayout(this);
        for (LinearLayout p : pageViews) {
            p.setVisibility(View.GONE);
            stack.addView(p, new FrameLayout.LayoutParams(FrameLayout.LayoutParams.MATCH_PARENT,
                    FrameLayout.LayoutParams.WRAP_CONTENT));
        }
        scroll = new ScrollView(this);
        scroll.setVerticalScrollBarEnabled(false);
        scroll.addView(stack);

        navItems = new TextView[pageNames.length];
        for (int i = 0; i < navItems.length; i++) navItems[i] = navItem(pageNames[i]);

        final Button play = button("PLAY", true);
        play.setOnClickListener(new View.OnClickListener() {
            public void onClick(View v) { play(); }
        });

        int m16 = Ui.dp(this, 16);
        LinearLayout main = new LinearLayout(this);
        if (wideLayout) {
            main.setOrientation(LinearLayout.HORIZONTAL);
            // Side menu
            LinearLayout side = new LinearLayout(this);
            side.setOrientation(LinearLayout.VERTICAL);
            side.setBackgroundColor(Ui.SIDE);
            side.setPadding(m16, m16, 0, m16);
            side.addView(text("WWE '12 PC", 30, YELLOW, true));
            side.addView(text("Android " + versionName() + " - early test build", 12, Color.GRAY, false));
            LinearLayout.LayoutParams sp = new LinearLayout.LayoutParams(
                    LinearLayout.LayoutParams.MATCH_PARENT, Ui.dp(this, 7));
            sp.topMargin = Ui.dp(this, 10);
            sp.bottomMargin = Ui.dp(this, 18);
            sp.rightMargin = m16;
            side.addView(Ui.stripe(this, 5), sp);
            // The sections scroll when the screen is too low for all of them; PLAY stays at the bottom.
            LinearLayout nav = new LinearLayout(this);
            nav.setOrientation(LinearLayout.VERTICAL);
            for (TextView n : navItems) {
                LinearLayout.LayoutParams np = new LinearLayout.LayoutParams(
                        LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT);
                np.bottomMargin = Ui.dp(this, 7);
                nav.addView(n, np);
            }
            ScrollView navScroll = new ScrollView(this);
            navScroll.setVerticalScrollBarEnabled(false);
            navScroll.addView(nav);
            side.addView(navScroll, new LinearLayout.LayoutParams(LinearLayout.LayoutParams.MATCH_PARENT, 0, 1f));
            LinearLayout.LayoutParams pp = new LinearLayout.LayoutParams(
                    LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT);
            pp.rightMargin = m16;
            side.addView(play, pp);
            main.addView(side, new LinearLayout.LayoutParams(Ui.dp(this, 250), LinearLayout.LayoutParams.MATCH_PARENT));
            View edge = new View(this);
            edge.setBackgroundColor(Ui.YELLOW_DIM);
            main.addView(edge, new LinearLayout.LayoutParams(Ui.dp(this, 2), LinearLayout.LayoutParams.MATCH_PARENT));
            // Content
            LinearLayout right = new LinearLayout(this);
            right.setOrientation(LinearLayout.VERTICAL);
            right.setPadding(Ui.dp(this, 22), m16, Ui.dp(this, 22), 0);
            pageTitle = text("", 34, Ui.TEXT, true);
            right.addView(pageTitle);
            LinearLayout.LayoutParams tp = new LinearLayout.LayoutParams(Ui.dp(this, 120), Ui.dp(this, 6));
            tp.topMargin = Ui.dp(this, 4);
            right.addView(Ui.stripe(this, 4), tp);
            right.addView(scroll, new LinearLayout.LayoutParams(
                    LinearLayout.LayoutParams.MATCH_PARENT, 0, 1f));
            main.addView(right, new LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.MATCH_PARENT, 1f));
        } else {
            main.setOrientation(LinearLayout.VERTICAL);
            // Header
            LinearLayout head = new LinearLayout(this);
            head.setOrientation(LinearLayout.VERTICAL);
            head.setPadding(m16, Ui.dp(this, 12), m16, Ui.dp(this, 10));
            head.addView(text("WWE '12 PC", 28, YELLOW, true));
            head.addView(text("Android " + versionName() + " - early test build", 12, Color.GRAY, false));
            main.addView(head);
            main.addView(Ui.stripe(this, 5), new LinearLayout.LayoutParams(
                    LinearLayout.LayoutParams.MATCH_PARENT, Ui.dp(this, 7)));
            // Tabs
            HorizontalScrollView tabs = new HorizontalScrollView(this);
            tabs.setHorizontalScrollBarEnabled(false);
            LinearLayout row = new LinearLayout(this);
            row.setOrientation(LinearLayout.HORIZONTAL);
            row.setPadding(m16, Ui.dp(this, 10), m16, Ui.dp(this, 6));
            for (TextView n : navItems) {
                LinearLayout.LayoutParams np = new LinearLayout.LayoutParams(
                        LinearLayout.LayoutParams.WRAP_CONTENT, LinearLayout.LayoutParams.WRAP_CONTENT);
                np.rightMargin = Ui.dp(this, 8);
                row.addView(n, np);
            }
            tabs.addView(row);
            main.addView(tabs);
            scroll.setPadding(m16, 0, m16, 0);
            scroll.setClipToPadding(false);
            main.addView(scroll, new LinearLayout.LayoutParams(LinearLayout.LayoutParams.MATCH_PARENT, 0, 1f));
            // Bottom bar with PLAY
            LinearLayout bar = new LinearLayout(this);
            bar.setOrientation(LinearLayout.VERTICAL);
            bar.setBackgroundColor(Ui.SIDE);
            View line = new View(this);
            line.setBackgroundColor(Ui.YELLOW_DIM);
            bar.addView(line, new LinearLayout.LayoutParams(LinearLayout.LayoutParams.MATCH_PARENT, Ui.dp(this, 2)));
            LinearLayout.LayoutParams pp = new LinearLayout.LayoutParams(
                    LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT);
            pp.setMargins(m16, Ui.dp(this, 10), m16, Ui.dp(this, 10));
            bar.addView(play, pp);
            main.addView(bar);
        }

        frame = new FrameLayout(this);
        frame.setBackgroundColor(BG);
        frame.setFitsSystemWindows(true);  // below the status bar
        frame.addView(main, new FrameLayout.LayoutParams(
                FrameLayout.LayoutParams.MATCH_PARENT, FrameLayout.LayoutParams.MATCH_PARENT));
        showPage(lastPage);
        return frame;
    }

    TextView navItem(final String name) {
        TextView t = text(name, wideLayout ? 18 : 15, Ui.TEXT, true);
        t.setGravity(Gravity.CENTER_VERTICAL);
        t.setClickable(true);
        if (wideLayout) {
            t.setPadding(Ui.dp(this, 18), 0, Ui.dp(this, 28), 0);
            t.setMinHeight(Ui.dp(this, 50));
            t.setBackground(new Ui.Slant(Ui.SURFACE2, Ui.LINE, Ui.dp(this, 16)));
        } else {
            t.setPadding(Ui.dp(this, 18), Ui.dp(this, 9), Ui.dp(this, 18), Ui.dp(this, 9));
            GradientDrawable g = new GradientDrawable();
            g.setCornerRadius(Ui.dp(this, 100));
            g.setColor(Ui.SURFACE2);
            t.setBackground(g);
        }
        t.setOnClickListener(new View.OnClickListener() {
            public void onClick(View v) { showPage(name); }
        });
        return t;
    }

    void showPage(String name) {
        lastPage = name;
        for (int i = 0; i < pageNames.length; i++) {
            boolean on = pageNames[i].equals(name);
            LinearLayout page = pageViews[i];
            if (on && page.getVisibility() != View.VISIBLE) {
                page.setAlpha(0f);
                page.setVisibility(View.VISIBLE);
                page.animate().alpha(1f).setDuration(160).start();
            } else if (!on) {
                page.setVisibility(View.GONE);
            }
            TextView n = navItems[i];
            n.setTextColor(on ? Color.BLACK : Ui.TEXT);
            if (wideLayout) ((Ui.Slant) n.getBackground()).setColor(on ? Ui.YELLOW : Ui.SURFACE2, on ? Ui.YELLOW : Ui.LINE);
            else ((GradientDrawable) n.getBackground()).setColor(on ? Ui.YELLOW : Ui.SURFACE2);
        }
        if (pageTitle != null) pageTitle.setText(name);
        scroll.scrollTo(0, 0);
        if (name.equals("DISCOVERY")) discovery.show();
        else discovery.hide();
    }

    // ---- Loading overlay (PLAY: the game takes a while to start) ----------------------------------

    void showLoading() {
        if (loading != null && loading.getParent() != null) return;
        loading = new Ui.Loading(this, "STARTING THE GAME", TIPS);
        loading.setAlpha(0f);
        frame.addView(loading, new FrameLayout.LayoutParams(
                FrameLayout.LayoutParams.MATCH_PARENT, FrameLayout.LayoutParams.MATCH_PARENT));
        loading.animate().alpha(1f).setDuration(180).start();
        loading.startTips();
    }

    void hideLoading() {
        if (loading != null && loading.getParent() != null) loading.dismiss();
    }

    TextView text(String s, int sp, int color, boolean bold) {
        return Ui.text(this, s, sp, color, bold);
    }

    LinearLayout panel(LinearLayout parent, String name) {
        return Ui.panel(this, parent, name);
    }

    Button button(String label, boolean big) {
        return Ui.button(this, label, big);
    }

    // App setting (not wwe12.toml): a switch stored in the launcher preferences.
    View prefToggle(String label, final String key, boolean def) {
        return Ui.switchRow(this, label, prefs.getBoolean(key, def), new CompoundButton.OnCheckedChangeListener() {
            public void onCheckedChanged(CompoundButton b, boolean on) { prefs.edit().putBoolean(key, on).apply(); }
        });
    }

    // One-tap graphics preset: resolution, shadows, crowd, depth of field, texture sharpness.
    Button presetButton(String label, final String scale, final String shadows, final String crowd,
                        final String dof, final String aniso) {
        Button b = button(label, false);
        b.setOnClickListener(new View.OnClickListener() {
            public void onClick(View v) {
                config.set("svr_render_scale", scale);
                config.set("wwe12_shadows", shadows);
                config.set("wwe12_crowd", crowd);
                config.set("wwe12_dof", dof);
                config.set("bd_anisotropy", aniso);
                config.set("wwe12_60fps", "false");
                config.set("wwe12_frame_mode", "original");
                config.save();
                recreate();  // rebuilds the settings with the new values
            }
        });
        return b;
    }

    View toggle(String label, final String key) {
        return toggle(label, key, false);
    }

    // Testers' "safe GPU" mode (#54: Adreno 650 with a recent Turnip stops in a long match): the three
    // CPU-saving tricks of 1.2 go back to the 1.1 behaviour. Nothing else changes.
    View safeGpuToggle() {
        boolean on = "false".equals(config.get("svr_readback_defer_streak", "true"))
                && "false".equals(config.get("svr_reuse_constant_blocks", "true"));
        return Ui.switchRow(this, "Safe GPU mode (if the game stops with a graphics device lost)", on,
                new CompoundButton.OnCheckedChangeListener() {
                    public void onCheckedChanged(CompoundButton b, boolean safe) {
                        config.set("svr_readback_defer_streak", safe ? "false" : "true");
                        config.set("svr_reuse_constant_blocks", safe ? "false" : "true");
                        config.set("svr_geometry_sample_min", "32768");  // same default both ways (4096 lost the blood, #78)
                        config.save();
                    }
                });
    }

    // def = the game's default when wwe12.toml has no line for the key.
    View toggle(String label, final String key, boolean def) {
        return Ui.switchRow(this, label, "true".equals(config.get(key, def ? "true" : "false")),
                new CompoundButton.OnCheckedChangeListener() {
                    public void onCheckedChanged(CompoundButton b, boolean on) {
                        config.set(key, on ? "true" : "false");
                        config.save();
                    }
                });
    }

    // A labelled drop-down row.
    LinearLayout dropRow(String label, Spinner s) {
        LinearLayout row = new LinearLayout(this);
        row.setOrientation(LinearLayout.VERTICAL);
        row.addView(text(label, 12, Color.GRAY, false));
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT);
        lp.topMargin = Ui.dp(this, 4);
        row.addView(s, lp);
        return row;
    }

    View choice(String label, final String key, String[] names, final String[] values) {
        Spinner s = Ui.spinner(this, names);
        String current = config.get(key, values[0]);
        for (int i = 0; i < values.length; i++)
            if (values[i].equals(current)) s.setSelection(i);
        s.setOnItemSelectedListener(new AdapterView.OnItemSelectedListener() {
            public void onItemSelected(AdapterView<?> p, View v, int pos, long id) {
                if (!values[pos].equals(config.get(key, ""))) {
                    config.set(key, values[pos]);
                    config.save();
                }
            }
            public void onNothingSelected(AdapterView<?> p) {}
        });
        return dropRow(label, s);
    }

    // Frame rate (1.2): the game's own rates, 30 fps in matches (experimental, for slow phones, issue #57), or
    // 60 fps in entrances. Writes wwe12_frame_mode and keeps the older wwe12_60fps in step (like the PC launcher).
    View frameRateChoice() {
        final String[] values = {"original", "30", "60_entrances"};
        String current = config.get("wwe12_frame_mode", "");
        if (current.isEmpty()) current = "true".equals(config.get("wwe12_60fps", "false")) ? "60_entrances" : "original";
        Spinner s = Ui.spinner(this, new String[] {"Original (entrances at 30)",
                "30 in matches (experimental, easier on slow phones)", "60 in entrances (heavier)"});
        for (int i = 0; i < values.length; i++)
            if (values[i].equals(current)) s.setSelection(i);
        s.setOnItemSelectedListener(new AdapterView.OnItemSelectedListener() {
            public void onItemSelected(AdapterView<?> p, View v, int pos, long id) {
                if (!values[pos].equals(config.get("wwe12_frame_mode", ""))) {
                    config.set("wwe12_frame_mode", values[pos]);
                    config.set("wwe12_60fps", pos == 2 ? "true" : "false");
                    config.save();
                }
            }
            public void onNothingSelected(AdapterView<?> p) {}
        });
        return dropRow("Frame rate", s);
    }

    View prefChoice(String label, final String key, String[] names, final int[] values, int def) {
        Spinner s = Ui.spinner(this, names);
        int current = prefs.getInt(key, def);
        for (int i = 0; i < values.length; i++)
            if (values[i] == current) s.setSelection(i);
        s.setOnItemSelectedListener(new AdapterView.OnItemSelectedListener() {
            public void onItemSelected(AdapterView<?> p, View v, int pos, long id) {
                prefs.edit().putInt(key, values[pos]).apply();
            }
            public void onNothingSelected(AdapterView<?> p) {}
        });
        return dropRow(label, s);
    }

    String versionName() {
        try {
            PackageInfo pi = getPackageManager().getPackageInfo(getPackageName(), 0);
            return pi.versionName;
        } catch (Exception e) {
            return "?";
        }
    }

    // ---- GPU driver ----------------------------------------------------------------------------

    void buildDriverPanel() {
        driverBox.removeAllViews();
        final java.util.List<DriverManager.Driver> drivers = DriverManager.list(this);
        driverBox.addView(text("GPU: " + gpuName(), 12, Color.LTGRAY, false));
        if (gpuLooksUnsupported())
            driverBox.addView(text("This GPU looks like a Mali / Tensor / Exynos chip. The game works on some of them "
                    + "(the textures Mali cannot read are converted, slower loadings), but it is still early. "
                    + "Custom drivers only exist for Snapdragon / Adreno: leave this on the system driver.",
                    12, Ui.ORANGE, false));
        driverBox.addView(text("Driver used by the game", 13, Color.LTGRAY, false));

        final String[] ids = new String[drivers.size() + 1];
        String[] names = new String[drivers.size() + 1];
        ids[0] = "";
        names[0] = "System driver (default)";
        String current = prefs.getString(DriverManager.PREF_SELECTED, "");
        int sel = 0;
        for (int i = 0; i < drivers.size(); i++) {
            ids[i + 1] = drivers.get(i).id;
            names[i + 1] = drivers.get(i).toString();
            if (drivers.get(i).id.equals(current)) sel = i + 1;
        }
        Spinner s = Ui.spinner(this, names);
        s.setSelection(sel);
        s.setOnItemSelectedListener(new AdapterView.OnItemSelectedListener() {
            public void onItemSelected(AdapterView<?> p, View v, int pos, long id) {
                DriverManager.select(LauncherActivity.this, ids[pos]);
            }
            public void onNothingSelected(AdapterView<?> p) {}
        });
        driverBox.addView(s);

        Button imp = button("IMPORT DRIVER (.zip)", false);
        imp.setOnClickListener(new View.OnClickListener() {
            public void onClick(View v) {
                Intent i = new Intent(Intent.ACTION_OPEN_DOCUMENT);
                i.addCategory(Intent.CATEGORY_OPENABLE);
                i.setType("*/*");
                startActivityForResult(i, PICK_DRIVER);
            }
        });
        driverBox.addView(imp);

        if (sel > 0) {
            final String id = ids[sel];
            Button del = button("DELETE THIS DRIVER", false);
            del.setOnClickListener(new View.OnClickListener() {
                public void onClick(View v) {
                    DriverManager.remove(LauncherActivity.this, id);
                    buildDriverPanel();
                }
            });
            driverBox.addView(del);
        }
        // Idea from KaikoClanworth1's SvR 2011 Android build: Turnip option for Xiaomi HyperOS 3 broken pictures.
        driverBox.addView(prefToggle("Xiaomi HyperOS fix for Turnip drivers (try it if the picture is broken)",
                "turnip_ubwc_hint", false));
        driverBox.addView(text("If the game shows a black screen, try a recent Turnip driver (Adreno only). "
                + "Takes effect at the next PLAY. The log tells which driver was really used.", 12, Color.GRAY, false));
    }

    static String gpuName() {
        String soc = android.os.Build.VERSION.SDK_INT >= 31 ? android.os.Build.SOC_MODEL : "";
        return android.os.Build.MANUFACTURER + " " + android.os.Build.MODEL
                + " (" + android.os.Build.HARDWARE + (soc.isEmpty() || soc.equals("unknown") ? "" : ", " + soc) + ")";
    }

    // Best guess from the chip name: Java cannot ask Vulkan directly. Only used for a hint.
    static boolean gpuLooksUnsupported() {
        String soc = android.os.Build.VERSION.SDK_INT >= 31 ? android.os.Build.SOC_MODEL : "";
        String s = (android.os.Build.HARDWARE + " " + soc + " " + android.os.Build.BOARD).toLowerCase();
        return s.contains("exynos") || s.contains("s5e") || s.contains("tensor") || s.contains("gs101")
                || s.contains("gs201") || s.contains("zuma") || s.contains("mt6") || s.contains("mt8")
                || s.contains("mediatek") || s.contains("kirin") || s.contains("unisoc");
    }

    // ---- Device warning ------------------------------------------------------------------------

    void checkDevice() {
        final File dir = getExternalFilesDir(null);
        new Thread(new Runnable() {
            public void run() {
                final DeviceCheck d = new DeviceCheck(LauncherActivity.this, dir);
                runOnUiThread(new Runnable() {
                    public void run() {
                        device = d;
                        deviceBox.removeAllViews();
                        if (!d.ok()) {
                            LinearLayout warn = panel(deviceBox, d.blockers.isEmpty() ? "THIS PHONE MAY STRUGGLE"
                                    : "THIS PHONE CANNOT RUN THE GAME");
                            warn.setBackground(Ui.alert(LauncherActivity.this, d.blockers.isEmpty() ? Ui.ORANGE : Ui.RED));
                            for (String s : d.blockers) warn.addView(text("• " + s, 14, Ui.RED, false));
                            for (String s : d.warnings) warn.addView(text("• " + s, 14, Ui.ORANGE, false));
                        }
                        deviceBox.addView(text(d.summary, 11, Color.GRAY, false));
                    }
                });
            }
        }).start();
    }

    // ---- DLC ---------------------------------------------------------------------------------

    void buildDlcPanel() {
        dlcBox.removeAllViews();
        java.util.List<GameFiles.Dlc> list = GameFiles.listDlc(this);
        dlcBox.addView(text(list.isEmpty() ? "No DLC yet." : list.size() + " DLC package(s):", 14, Color.WHITE, false));
        for (final GameFiles.Dlc d : list) {
            LinearLayout row = new LinearLayout(this);
            row.setOrientation(LinearLayout.HORIZONTAL);
            row.setGravity(Gravity.CENTER_VERTICAL);
            TextView name = text(d.file.getName() + "\n" + GameFiles.formatSize(d.file.length())
                    + (d.installed ? ", installed" : ", installed at the next start"), 12, Color.LTGRAY, false);
            row.addView(name, new LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 1));
            Button del = button("REMOVE", false);
            del.setOnClickListener(new View.OnClickListener() {
                public void onClick(View v) {
                    new android.app.AlertDialog.Builder(LauncherActivity.this)
                            .setMessage("Remove " + d.file.getName() + "? Its wrestlers and items leave the game.")
                            .setPositiveButton("Remove", new android.content.DialogInterface.OnClickListener() {
                                public void onClick(android.content.DialogInterface di, int w) {
                                    if (GameFiles.gameRunning(LauncherActivity.this)) {
                                        Toast.makeText(LauncherActivity.this, "Close the game first.", Toast.LENGTH_LONG).show();
                                        return;
                                    }
                                    GameFiles.removeDlc(LauncherActivity.this, d);
                                    buildDlcPanel();
                                }
                            })
                            .setNegativeButton("Cancel", null).show();
                }
            });
            row.addView(del);
            dlcBox.addView(row);
        }
        dlcStatus = text("", 12, Ui.YELLOW, false);
        dlcBox.addView(dlcStatus);
        Button add = button("ADD DLC...", false);
        add.setOnClickListener(new View.OnClickListener() {
            public void onClick(View v) {
                Intent i = new Intent(Intent.ACTION_OPEN_DOCUMENT);
                i.addCategory(Intent.CATEGORY_OPENABLE);
                i.setType("*/*");
                i.putExtra(Intent.EXTRA_ALLOW_MULTIPLE, true);
                startActivityForResult(i, PICK_DLC);
            }
        });
        dlcBox.addView(add);
        Button addFolder = button("ADD DLC FROM A FOLDER...", false);
        addFolder.setOnClickListener(new View.OnClickListener() {
            public void onClick(View v) {
                startActivityForResult(new Intent(Intent.ACTION_OPEN_DOCUMENT_TREE), PICK_DLC_FOLDER);
            }
        });
        dlcBox.addView(addFolder);
    }

    void addDlc(Intent data, boolean folder) {
        final java.util.List<Uri> uris = new java.util.ArrayList<>();
        final Uri tree = folder ? data.getData() : null;
        if (folder) {
            if (tree == null) return;
        } else if (data.getClipData() != null)
            for (int k = 0; k < data.getClipData().getItemCount(); k++) uris.add(data.getClipData().getItemAt(k).getUri());
        else if (data.getData() != null)
            uris.add(data.getData());
        if (tree == null && uris.isEmpty()) return;
        if (GameFiles.gameRunning(this)) {
            Toast.makeText(this, "Close the game first.", Toast.LENGTH_LONG).show();
            return;
        }
        dlcStatus.setText(tree != null ? "Looking in the folder..." : "Checking...");
        final boolean fromFolder = tree != null;
        new Thread(new Runnable() {
            public void run() {
                if (fromFolder) uris.addAll(GameFiles.treeFiles(LauncherActivity.this, tree, 5000));
                final java.util.List<GameFiles.Pick> picks = GameFiles.checkDlc(LauncherActivity.this, uris);
                int existing = 0;
                StringBuilder names = new StringBuilder();
                for (GameFiles.Pick p : picks)
                    if (p.exists) { existing++; names.append("\n").append(p.name); }
                if (existing == 0) { copyDlc(picks, false, fromFolder); return; }
                final int n = existing;
                final String list = names.toString();
                runOnUiThread(new Runnable() {
                    public void run() {
                        new android.app.AlertDialog.Builder(LauncherActivity.this)
                                .setMessage(n + (n == 1 ? " DLC is" : " DLCs are") + " already in the dlc folder:" + list + "\n\nReplace "
                                        + (n == 1 ? "it?" : "them?"))
                                .setPositiveButton("Replace", new android.content.DialogInterface.OnClickListener() {
                                    public void onClick(android.content.DialogInterface di, int w) { startCopy(picks, true, fromFolder); }
                                })
                                .setNegativeButton("Keep", new android.content.DialogInterface.OnClickListener() {
                                    public void onClick(android.content.DialogInterface di, int w) { startCopy(picks, false, fromFolder); }
                                })
                                .setOnCancelListener(new android.content.DialogInterface.OnCancelListener() {
                                    public void onCancel(android.content.DialogInterface di) { dlcStatus.setText(""); }
                                }).show();
                    }
                });
            }
        }).start();
    }

    void startCopy(final java.util.List<GameFiles.Pick> picks, final boolean replace, final boolean fromFolder) {
        dlcStatus.setText("Copying...");
        new Thread(new Runnable() { public void run() { copyDlc(picks, replace, fromFolder); } }).start();
    }

    // Worker thread. A picked folder holds many other files: only the count of refusals is shown for it.
    void copyDlc(java.util.List<GameFiles.Pick> picks, boolean replace, boolean fromFolder) {
        final String report = GameFiles.addDlc(this, picks, replace, fromFolder ? 0 : 6, new GameFiles.Progress() {
            public void progress(final String t) {
                runOnUiThread(new Runnable() { public void run() { dlcStatus.setText("Copying " + t); } });
            }
        });
        runOnUiThread(new Runnable() {
            public void run() {
                buildDlcPanel();
                dlcStatus.setText(report);
            }
        });
    }

    // ---- Game --------------------------------------------------------------------------------

    void pickIso() {
        Intent i = new Intent(Intent.ACTION_OPEN_DOCUMENT);
        i.addCategory(Intent.CATEGORY_OPENABLE);
        i.setType("*/*");
        i.putExtra(Intent.EXTRA_MIME_TYPES, new String[] {
                "application/x-iso9660-image", "application/octet-stream", "application/x-cd-image"});
        startActivityForResult(i, PICK_ISO);
    }

    @Override
    protected void onActivityResult(int request, int result, Intent data) {
        super.onActivityResult(request, result, data);
        if (request == PICK_DLC || request == PICK_DLC_FOLDER) {
            if (result == RESULT_OK && data != null) addDlc(data, request == PICK_DLC_FOLDER);
            return;
        }
        if (request == PICK_MUSIC) {
            if (result == RESULT_OK && data != null) music.add(data);
            return;
        }
        if (request == PICK_DRIVER && result == RESULT_OK && data != null && data.getData() != null) {
            try {
                String id = DriverManager.importZip(this, data.getData());
                DriverManager.select(this, id);
                Toast.makeText(this, "Driver imported and selected.", Toast.LENGTH_SHORT).show();
            } catch (Exception e) {
                Toast.makeText(this, "Import failed: " + e.getMessage(), Toast.LENGTH_LONG).show();
            }
            buildDriverPanel();
            return;
        }
        if (request != PICK_ISO || result != RESULT_OK || data == null || data.getData() == null) return;
        Uri uri = data.getData();
        try {
            getContentResolver().takePersistableUriPermission(uri, Intent.FLAG_GRANT_READ_URI_PERMISSION);
        } catch (Exception e) {
            // Some pickers give no persistable access: it still works until the app is closed.
        }
        prefs.edit().putString("iso_uri", uri.toString()).putString("iso_name", displayName(uri)).apply();
        refreshGame();
    }

    String displayName(Uri uri) {
        try (Cursor c = getContentResolver().query(uri, new String[] {OpenableColumns.DISPLAY_NAME}, null, null, null)) {
            if (c != null && c.moveToFirst()) return c.getString(0);
        } catch (Exception ignored) {
        }
        return uri.getLastPathSegment();
    }

    void refreshGame() {
        String local = WWE12Activity.findLocalGame(getExternalFilesDir(null));
        String iso = prefs.getString("iso_name", null);
        forget.setVisibility(prefs.getString("iso_uri", null) != null ? View.VISIBLE : View.GONE);
        if (prefs.getString("iso_uri", null) != null && iso != null) {
            gameStatus.setText("Game: " + iso);
        } else if (local != null) {
            gameStatus.setText(local.toLowerCase().endsWith(".iso")
                    ? "Game: " + new File(local).getName() + " (game folder)"
                    : "Game: files copied into the game folder");
        } else {
            gameStatus.setText("No game yet: choose your WWE '12 ISO (Xbox 360).");
        }
    }

    // The ARM64 game is built for ARMv8.2 (port/cmake/android.cmake): on an older core it would
    // crash at its first atomic instruction. ARMv8.2 always has LSE atomics ("atomics" in
    // /proc/cpuinfo). Only ARM lists "Features": an x86 device (emulator) is never refused.
    static boolean cpuTooOld() {
        try (java.io.BufferedReader r = new java.io.BufferedReader(new java.io.FileReader("/proc/cpuinfo"))) {
            for (String line; (line = r.readLine()) != null; ) {
                if (line.startsWith("Features"))
                    return !(" " + line.substring(line.indexOf(':') + 1) + " ").contains(" atomics ");
            }
        } catch (Exception ignored) {
        }
        return false;
    }

    // PLAY: when the device warning found something, say so first (Yexclsv's idea). The player can
    // still go on; for warnings only, also stop asking.
    void play() {
        final DeviceCheck d = device;
        if (d != null && !d.ok() && (!d.blockers.isEmpty() || !prefs.getBoolean("ignore_device_warning", false))) {
            StringBuilder sb = new StringBuilder();
            for (String s : d.blockers) sb.append("• ").append(s).append("\n\n");
            for (String s : d.warnings) sb.append("• ").append(s).append("\n\n");
            sb.append("The game may not start, or may run badly, on this phone.");
            android.app.AlertDialog.Builder b = new android.app.AlertDialog.Builder(this)
                    .setTitle("This phone may not run the game")
                    .setMessage(sb.toString())
                    .setNegativeButton("CANCEL", null)
                    .setPositiveButton("PLAY ANYWAY", new android.content.DialogInterface.OnClickListener() {
                        public void onClick(android.content.DialogInterface di, int w) { startGame(); }
                    });
            if (d.blockers.isEmpty())
                b.setNeutralButton("PLAY, DON'T ASK AGAIN", new android.content.DialogInterface.OnClickListener() {
                    public void onClick(android.content.DialogInterface di, int w) {
                        prefs.edit().putBoolean("ignore_device_warning", true).apply();
                        startGame();
                    }
                });
            b.show();
            return;
        }
        startGame();
    }

    void startGame() {
        if (cpuTooOld()) {
            Toast.makeText(this, "This processor is too old for the game (ARMv8.2 needed).", Toast.LENGTH_LONG).show();
            return;
        }
        Intent i = new Intent(this, WWE12Activity.class);
        String uri = prefs.getString("iso_uri", null);
        if (uri != null) {
            // Checked here; the game process opens it again for itself.
            try (android.os.ParcelFileDescriptor pfd =
                         getContentResolver().openFileDescriptor(Uri.parse(uri), "r")) {
                if (pfd == null) throw new java.io.IOException("no descriptor");
            } catch (Exception e) {
                Toast.makeText(this, "Cannot open the ISO any more: choose it again.", Toast.LENGTH_LONG).show();
                prefs.edit().remove("iso_uri").remove("iso_name").apply();
                refreshGame();
                return;
            }
            i.putExtra(WWE12Activity.EXTRA_GAME_URI, uri);
        } else if (WWE12Activity.findLocalGame(getExternalFilesDir(null)) == null) {
            Toast.makeText(this, "Choose your WWE '12 ISO first.", Toast.LENGTH_LONG).show();
            return;
        } else {
            String problem = WWE12Activity.localGameProblem(getExternalFilesDir(null));
            if (problem != null) {
                new android.app.AlertDialog.Builder(this).setTitle("Game files incomplete")
                        .setMessage(problem).setPositiveButton("OK", null).show();
                return;
            }
        }
        showLoading();  // taken down again when we come back (onResume)
        try {
            startActivity(i);
        } catch (RuntimeException e) {
            hideLoading();
            Toast.makeText(this, "Could not start the game: " + e.getMessage(), Toast.LENGTH_LONG).show();
        }
    }

    // Last log (logs/wwe12_NNN.log), shared as text: testers paste it in Discord or GitHub.
    void shareLog() {
        File logs = new File(getExternalFilesDir(null), "logs");
        File[] files = logs.listFiles();
        File last = null;
        if (files != null)
            for (File f : files)
                if (f.getName().endsWith(".log") && (last == null || f.lastModified() > last.lastModified()))
                    last = f;
        if (last == null) {
            Toast.makeText(this, "No log yet: play once first.", Toast.LENGTH_SHORT).show();
            return;
        }
        // 1.5: the .log file itself goes to the share sheet (a huge text made the sheet fail on many phones, #85).
        try {
            Uri uri = Uri.parse("content://" + LogProvider.AUTHORITY + "/" + Uri.encode(last.getName()));
            Intent f = new Intent(Intent.ACTION_SEND);
            f.setType("text/plain");
            f.putExtra(Intent.EXTRA_SUBJECT, "WWE12 Android log " + last.getName());
            f.putExtra(Intent.EXTRA_STREAM, uri);
            f.setClipData(android.content.ClipData.newRawUri(last.getName(), uri));
            f.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION);
            startActivity(Intent.createChooser(f, "Share log"));
            return;
        } catch (Exception e) {
            android.util.Log.w("WWE12", "sharing the log file failed, falling back to text: " + e);
        }
        // Fallback, shared as text, so it must stay small: the start of the log (phone, GPU, settings) and its
        // end (what happened last), without the pipeline detail lines that fill most of it.
        String body;
        try (java.io.BufferedReader r = new java.io.BufferedReader(
                new java.io.InputStreamReader(new java.io.FileInputStream(last), "UTF-8"))) {
            StringBuilder head = new StringBuilder();
            java.util.ArrayDeque<String> tail = new java.util.ArrayDeque<>();
            long tailSize = 0, max = 60 * 1024;
            int n = 0, dropped = 0;
            for (String l; (l = r.readLine()) != null; ) {
                if (l.contains("SvR pipeline: element") || l.contains("vertex declaration 0x")
                        || l.contains("WWE12 shader 0x")) continue;
                if (n++ < 150) { head.append(l).append('\n'); continue; }
                tail.addLast(l);
                tailSize += l.length() + 1;
                while (tailSize > max) { tailSize -= tail.removeFirst().length() + 1; dropped++; }
            }
            StringBuilder b = new StringBuilder(head);
            if (dropped > 0) b.append("\n[... ").append(dropped).append(" lines left out ...]\n\n");
            for (String l : tail) b.append(l).append('\n');
            body = b.toString();
        } catch (Exception e) {
            body = "cannot read " + last + ": " + e;
        }
        Intent i = new Intent(Intent.ACTION_SEND);
        i.setType("text/plain");
        i.putExtra(Intent.EXTRA_SUBJECT, "WWE12 Android log " + last.getName());
        i.putExtra(Intent.EXTRA_TEXT, body);
        // Also on the clipboard, so it can be pasted by hand if the share sheet fails.
        try {
            android.content.ClipboardManager cm = (android.content.ClipboardManager) getSystemService(CLIPBOARD_SERVICE);
            if (cm != null) cm.setPrimaryClip(ClipData.newPlainText("WWE12 log", body));
        } catch (Exception ignored) {
        }
        try {
            startActivity(Intent.createChooser(i, "Share log"));
        } catch (Exception e) {
            Toast.makeText(this, "Could not open the share sheet. The log is copied: paste it in Discord or GitHub. "
                    + "Or copy " + last.getAbsolutePath(), Toast.LENGTH_LONG).show();
        }
    }

    // ---- wwe12.toml: "key = value" lines, edited in place like the PC launcher -----------------

    static class Config {
        final File file;
        final java.util.List<String> lines = new java.util.ArrayList<>();

        Config(File file) {
            this.file = file;
            try (java.io.BufferedReader r = new java.io.BufferedReader(new java.io.FileReader(file))) {
                for (String l; (l = r.readLine()) != null; ) lines.add(l);
            } catch (Exception ignored) {
            }
        }

        int find(String key) {
            for (int i = 0; i < lines.size(); i++) {
                String l = lines.get(i).trim();
                if (l.startsWith(key) && l.substring(key.length()).trim().startsWith("=")) return i;
            }
            return -1;
        }

        String get(String key, String def) {
            int i = find(key);
            if (i < 0) return def;
            String v = lines.get(i).substring(lines.get(i).indexOf('=') + 1).trim();
            int hash = v.indexOf(" #");
            if (hash >= 0) v = v.substring(0, hash).trim();
            return v.replace("\"", "");
        }

        void set(String key, String value) {
            int i = find(key);
            // Text values (frame mode, button icons...) are TOML strings: quoted, like the PC launcher writes them.
            if (!value.matches("-?[0-9.]+") && !value.equals("true") && !value.equals("false")
                    && !value.startsWith("\"") && !value.startsWith("["))
                value = "\"" + value + "\"";
            String line = key + " = " + value;
            if (i >= 0) lines.set(i, line);
            else lines.add(line);
        }

        void save() {
            try (java.io.PrintWriter w = new java.io.PrintWriter(file, "UTF-8")) {
                for (String l : lines) w.println(l);
            } catch (Exception ignored) {
            }
        }
    }
}
