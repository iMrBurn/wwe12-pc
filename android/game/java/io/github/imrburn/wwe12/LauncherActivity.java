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
import android.net.Uri;
import android.os.Bundle;
import android.provider.OpenableColumns;
import android.view.Gravity;
import android.view.View;
import android.widget.AdapterView;
import android.widget.Button;
import android.widget.CompoundButton;
import android.widget.FrameLayout;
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
    static final int PICK_MOD = 6, PICK_TEXTURES = 7, PICK_GAME_FILES = 8, SAVE_DUMPS = 9;  // DiscoveryPage.picked
    static final int YELLOW = Ui.YELLOW;   // same accent as the PC launcher
    static final int BG = Ui.BG;
    static final int PANEL = Ui.SURFACE;
    static String lastPage = "HOME";        // the page shown again after the screen is rebuilt
    static final java.util.Map<String, Integer> lastTab = new java.util.HashMap<>();   // and the tab of each page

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
    java.util.Map<String, Page> pages = new java.util.LinkedHashMap<>();
    View home;                   // first screen: logo, PLAY, status, menu
    LinearLayout homeStatus;     // its lines (game, phone, controller, update)
    Button homePlay;
    LinearLayout pageScreen;     // the other pages: header, tabs, content
    FrameLayout headerPlace, tabPlace;
    Updater.Release update;      // a newer version found on GitHub
    Object backCallback;         // Android 13+: back goes to the home page first
    ScrollView scroll;
    boolean wideLayout;
    static final String[] TIPS = {
        "Tip: the phone gets warm during long matches. Lower the resolution, or turn off crowd and shadows, in SETTINGS.",
        "Tip: in CONTROLS, EDIT BUTTON LAYOUT moves and resizes the on-screen buttons, and adds your own.",
        "Tip: QUICK PRESETS in SETTINGS set the graphics for your phone in one tap.",
        "Tip: SAVES can back up your save before you try something risky.",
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
            // QUICK PRESETS buttons), so the first match is playable; everything can be changed.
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
                Toast.makeText(this, "Graphics set to " + chosen + " for this phone (see SETTINGS, GRAPHICS to change).",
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
        update = r;
        refreshHome();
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
        String pad = TouchControls.realControllerName(this), unknown = pad == null ? PadMap.unknown(this) : null;
        controllerStatus.setText(unknown != null
                ? unknown + ": the game does not know its buttons. Press SET CONTROLLER BUTTONS." : pad != null
                ? "Controller detected: " + pad + " (the on-screen buttons hide while it is connected)"
                : "No controller detected: the on-screen buttons will show.");
        refreshHome();
        checkStartFailures();
        showGameError();
    }

    // Before Android 16 (later: watchBack).
    @Override
    public void onBackPressed() {
        if (!back()) super.onBackPressed();
    }

    // Back: a mod's page to the list, a page to the home page. False = the launcher closes.
    boolean back() {
        if (lastPage.equals("HOME")) return false;
        if (!lastPage.equals("MODS") || !discovery.back()) showPage("HOME");
        return true;
    }

    void watchBack(boolean on) {
        if (android.os.Build.VERSION.SDK_INT < 33) return;
        android.window.OnBackInvokedCallback cb = (android.window.OnBackInvokedCallback) backCallback;
        if (on && cb == null) {
            cb = this::back;
            getOnBackInvokedDispatcher().registerOnBackInvokedCallback(0, cb);
            backCallback = cb;
        } else if (!on && cb != null) {
            getOnBackInvokedDispatcher().unregisterOnBackInvokedCallback(cb);
            backCallback = null;
        }
    }

    // The screen turned: upright and sideways have their own layout.
    @Override
    public void onConfigurationChanged(android.content.res.Configuration c) {
        super.onConfigurationChanged(c);
        if (Ui.wide(this) != wideLayout) recreate();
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
        wideLayout = Ui.wide(this);
        // The pages opened from the home page's menu, with their tabs.
        LinearLayout displayPage = column(), graphicsPage = column(), universePage = column(), gamePage = column(),
                debugPage = column(), controlsPage = column(), modsPage = column(), dlcPage = column(),
                musicPage = column(), driverPage = column(), aboutPage = column();
        pages.clear();
        pages.put("SETTINGS", new Page(new String[] {"DISPLAY", "GRAPHICS", "UNIVERSE", "GAME FILES", "ADVANCED"},
                displayPage, graphicsPage, universePage, gamePage, debugPage));
        pages.put("CONTROLS", new Page(null, controlsPage));
        pages.put("MODS", new Page(new String[] {"DISCOVERY", "INSTALLED", "TEXTURES", "DLC"},
                modsPage, modsPage, modsPage, dlcPage));
        pages.put("MUSIC", new Page(null, musicPage));
        pages.put("DRIVER", new Page(null, driverPage));
        pages.put("ABOUT", new Page(null, aboutPage));

        // Device warning: what will stop the game, or make it run badly, on this phone. Filled by
        // checkDevice() (the check needs a background thread): a small loading bar until then.
        deviceBox = column();
        deviceBox.addView(text("Checking your phone...", 12, Color.GRAY, false));
        LinearLayout.LayoutParams barLp = new LinearLayout.LayoutParams(Ui.dp(this, 160), Ui.dp(this, 8));
        barLp.topMargin = Ui.dp(this, 6);
        deviceBox.addView(new Ui.LoadingBar(this), barLp);
        // Filled by Updater.check when GitHub has a newer Android release.
        updateArea = column();
        updateArea.setVisibility(View.GONE);
        aboutPage.addView(updateArea);
        buildAbout(aboutPage);

        // Game
        LinearLayout game = panel(gamePage, "GAME FILES");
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

        // DLC: packages copied into dlc/, installed by the game at its next start (as on PC)
        dlcBox = panel(dlcPage, "YOUR DLC");
        buildDlcPanel();

        // The player's own songs for Create an Entrance, copied into music/ (as on PC)
        if (music != null) music.stop();
        music = new MusicPage(this, panel(musicPage, "ENTRANCE MUSIC"));

        // Mods made by players (the PC launcher's MODS > Discovery), filled when the page is opened
        discovery = new DiscoveryPage(this, modsPage);

        // Quick presets for phones that drop frames.
        LinearLayout presets = panel(graphicsPage, "QUICK PRESETS");
        presets.addView(text("Sets resolution, shadows, crowd, blur and texture sharpness in one tap.",
                12, Color.GRAY, false));
        LinearLayout three = new LinearLayout(this);
        presetButton(three, "LOW-END", "540p, fastest", "540", "false", "false", "false", "0");
        presetButton(three, "BALANCED", "720p, no crowd", "720", "true", "false", "false", "4");
        presetButton(three, "QUALITY", "1080p, all on", "1080", "true", "true", "true", "16");
        presets.addView(three);

        LinearLayout gfx = panel(graphicsPage, "GRAPHICS");
        gfx.addView(choice("Internal resolution (lower = faster; Auto = screen size)", "svr_render_scale",
                new String[] {"360p", "480p", "540p", "720p", "1080p", "Auto"},
                new String[] {"360", "480", "540", "720", "1080", "0"}));
        gfx.addView(toggle("Shadows", "wwe12_shadows"));
        gfx.addView(crowdChoice());
        gfx.addView(toggle("Depth of field (blur, heavier)", "wwe12_dof"));
        gfx.addView(choice("Texture sharpness at an angle (lower = faster)", "bd_anisotropy",
                new String[] {"Off", "2x", "4x", "8x", "16x"},
                new String[] {"0", "2", "4", "8", "16"}));
        gfx.addView(toggle("V-sync (no tearing)", "bd_vsync"));

        LinearLayout set = panel(displayPage, "PICTURE");
        set.addView(choice("Picture shape (16:9 has black bars)", "bd_aspect_ratio",
                new String[] {"16:9 (original)", "Stretched"},
                new String[] {"5", "6"}));
        // 1.0: matches and entrances take the shape of a wide phone screen (20:9...); the HUD stays in the middle.
        set.addView(toggle("Wide screens: matches and entrances fill the whole screen", "wwe12_widescreen", true));
        set.addView(frameRateChoice());
        set.addView(toggle("FPS counter", "wwe12_show_fps"));
        // From Yexclsv's work: phone temperature after the FPS, and a message when it gets hot.
        set.addView(prefToggle("Show the phone temperature next to the FPS (battery, in C)", "temp_counter", true));
        set.addView(prefToggle("Warn me when the phone gets too hot (Android 10+)", "thermal_warning", true));
        LinearLayout lang = panel(displayPage, "GAME");
        lang.addView(choice("Language", "user_language",
                new String[] {"English", "Deutsch", "Français", "Español", "Italiano"},
                new String[] {"1", "3", "4", "5", "6"}));
        // #77: button pictures in the game's prompts (Auto = PlayStation only when a Sony pad is connected).
        lang.addView(choice("Button icons (Auto = PlayStation with a Sony pad)", "wwe12_button_icons",
                new String[] {"Auto", "Xbox", "PlayStation"},
                new String[] {"auto", "xbox", "playstation"}));
        lang.addView(toggle("Fast loading screens (shorter loads; untick if a load ever hangs)", "wwe12_fast_loading", true));
        lang.addView(toggle("Elimination Chamber: entrances through the cage's door", "wwe12_chamber_entrances", true));
        lang.addView(choice("Loading screens", "wwe12_load_slice_ms",
                new String[] {"Original pace", "About 2x faster"}, new String[] {"0", "12"}));

        // WWE Universe options (off by default; the Universe screens themselves are in the game's menus).
        LinearLayout uni = panel(universePage, "WWE UNIVERSE");
        uni.addView(choice("Title defenses in the weekly shows", "wwe12_universe_title_defenses",
                new String[] {"Original", "Some (25 %)", "Often (50 %)"}, new String[] {"0", "25", "50"}));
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
                new String[] {"Small", "Medium", "Normal", "Large"},
                new int[] {70, 85, 100, 110}, 100));
        ctl.addView(prefToggle("Bigger LT / RT touch zones (easier to hit)", "touch_big_triggers", true));
        ctl.addView(prefToggle("Vibration when pressing a button", "touch_haptics", true));
        ctl.addView(prefToggle("Game vibration (rumble) on the phone", "touch_rumble", true));
        ctl.addView(prefChoice("Vibration strength", "touch_vib_strength",
                new String[] {"Light", "Normal", "Strong"}, new int[] {50, 100, 150}, 100));
        ctl.addView(prefChoice("Stick dead zone (raise it if the character drifts)", "touch_deadzone",
                new String[] {"None", "5 %", "10 %", "15 %", "20 %", "30 %"}, new int[] {0, 5, 10, 15, 20, 30}, 10));
        ctl.addView(prefChoice("Stick sensitivity", "touch_sens",
                new String[] {"Low", "Normal", "High", "Very high"},
                new int[] {80, 100, 115, 130}, 100));
        Button editLayout = button("EDIT BUTTON LAYOUT", false);
        editLayout.setOnClickListener(new View.OnClickListener() {
            public void onClick(View v) { startActivity(new Intent(LauncherActivity.this, LayoutEditorActivity.class)); }
        });
        ctl.addView(editLayout);
        ctl = panel(controlsPage, "CONTROLLER");
        controllerStatus = text("", 13, Color.WHITE, false);
        ctl.addView(controllerStatus);
        Button padButtons = button("SET CONTROLLER BUTTONS", false);
        padButtons.setOnClickListener(v -> startActivity(new Intent(this, PadActivity.class)));
        ctl.addView(padButtons);
        ctl.addView(text("USB controller: plug it in BEFORE starting the game, and accept Android's USB permission "
                + "request when it appears. Bluetooth controllers: pair them in Android first.", 12, Color.GRAY, false));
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

        return assemble(dir);
    }

    LinearLayout column() {
        LinearLayout l = new LinearLayout(this);
        l.setOrientation(LinearLayout.VERTICAL);
        return l;
    }

    /** A page of the menu: one content per tab (the same one twice when it draws both tabs itself). */
    static class Page {
        final String[] tabs;
        final LinearLayout[] views;
        Page(String[] tabs, LinearLayout... views) { this.tabs = tabs; this.views = views; }
    }

    void buildAbout(LinearLayout page) {
        LinearLayout p = panel(page, "WWE '12 PC");
        p.addView(text("Android version " + versionName(), 15, Color.WHITE, false));
        p.addView(text("A free fan project, not affiliated with WWE, THQ, Yuke's or 2K. It needs your own copy of the game.",
                13, Color.LTGRAY, false));
        p.addView(text("Made by iMrBurn, with Yexclsv on the Android version. Built on ReXGlue and on the SvR ports of "
                + "nefariousjosiah and KaikoClanworth1. Titles in Anton (SIL Open Font License). The full list of credits is "
                + "on the project's page.", 13, Color.LTGRAY, false));
        Button web = button("PROJECT PAGE (GitHub)", false);
        web.setOnClickListener(v -> {
            try {
                startActivity(new Intent(Intent.ACTION_VIEW, Uri.parse("https://github.com/iMrBurn/wwe12-pc")));
            } catch (RuntimeException e) {
                Toast.makeText(this, "No web browser on this phone.", Toast.LENGTH_LONG).show();
            }
        });
        p.addView(web);
        Button share = button("SHARE LAST LOG (for bug reports)", false);
        share.setOnClickListener(v -> shareLog());
        p.addView(share);
        panel(page, "THIS PHONE").addView(deviceBox);
    }

    // ---- Layout: the home page, and one screen for all the other pages ---------------------------

    View assemble(File dir) {
        getWindow().setBackgroundDrawable(new android.graphics.drawable.ColorDrawable(BG));

        scroll = new ScrollView(this);
        scroll.setVerticalScrollBarEnabled(false);
        scroll.setClipToPadding(false);
        int side = Ui.dp(this, wideLayout ? 22 : 14);
        scroll.setPadding(side, 0, side, Ui.dp(this, 24));
        FrameLayout stack = new FrameLayout(this);
        for (Page p : pages.values())
            for (LinearLayout v : p.views)
                if (v.getParent() == null) stack.addView(v, new FrameLayout.LayoutParams(Ui.FILL, Ui.WRAP));
        scroll.addView(stack);

        headerPlace = new FrameLayout(this);
        tabPlace = new FrameLayout(this);
        tabPlace.setPadding(side, Ui.dp(this, 10), 0, 0);
        pageScreen = column();
        pageScreen.addView(headerPlace);
        pageScreen.addView(tabPlace);
        pageScreen.addView(scroll, Ui.lp(Ui.FILL, 0, 1f));

        home = buildHome();
        frame = new FrameLayout(this);
        frame.setFitsSystemWindows(true);  // below the status bar
        frame.addView(home, new FrameLayout.LayoutParams(Ui.FILL, Ui.FILL));
        frame.addView(pageScreen, new FrameLayout.LayoutParams(Ui.FILL, Ui.FILL));
        showPage(pages.containsKey(lastPage) ? lastPage : "HOME");
        return frame;
    }

    View buildHome() {
        android.widget.ImageView logo = new android.widget.ImageView(this);
        logo.setImageBitmap(Ui.logo(this));
        logo.setContentDescription("WWE '12");
        homePlay = Ui.bar(this, "PLAY", wideLayout ? 42 : 46, wideLayout ? 76 : 88, true);
        homePlay.setOnClickListener(v -> {
            if (gameChosen()) play();
            else openTab("SETTINGS", 3);
        });
        homeStatus = new LinearLayout(this);
        homeStatus.setOrientation(wideLayout ? LinearLayout.HORIZONTAL : LinearLayout.VERTICAL);

        // Menu, two columns
        int height = getResources().getConfiguration().screenHeightDp;
        int bar = wideLayout ? Math.max(44, Math.min(66, (height - 120) / 4)) : 58;
        LinearLayout menu = column();
        menu.addView(menuRow(bar, menuItem("SETTINGS", bar, 0, null), menuItem("CONTROLS", bar, 1, null)));
        menu.addView(menuRow(bar, menuItem("MODS", bar, 2, null),
                menuItem("SAVES", bar, 3, () -> startActivity(new Intent(this, SavesActivity.class)))));
        menu.addView(menuRow(bar, menuItem("MUSIC", bar, 4, null), menuItem("DRIVER", bar, 5, null)));
        menu.addView(menuRow(bar, menuItem("ABOUT", bar, 6, null), menuItem("SHARE LOG", bar, 7, this::shareLog)));

        LinearLayout main = column();
        if (wideLayout) {
            main.setPadding(Ui.dp(this, 34), Ui.dp(this, 14), Ui.dp(this, 26), Ui.dp(this, 10));
            LinearLayout left = column();
            left.addView(logo, Ui.lp(Ui.FILL, 0, 1f));
            LinearLayout.LayoutParams pp = Ui.lp(Ui.FILL, Ui.WRAP, 0);
            pp.topMargin = Ui.dp(this, 12);
            left.addView(homePlay, pp);
            LinearLayout both = new LinearLayout(this);
            both.setGravity(Gravity.CENTER_VERTICAL);
            // As high as the menu, so the logo and PLAY line up with it (tablets).
            both.addView(left, Ui.lp(0, Ui.dp(this, (bar + 7) * 4), 0.92f));
            LinearLayout.LayoutParams mp = Ui.lp(0, Ui.WRAP, 1f);
            mp.leftMargin = Ui.dp(this, 44);
            both.addView(menu, mp);
            main.addView(both, Ui.lp(Ui.FILL, 0, 1f));
            main.addView(homeStatus, Ui.lp(Ui.FILL, Ui.WRAP, 0));
        } else {
            main.setPadding(Ui.dp(this, 16), Ui.dp(this, 20), Ui.dp(this, 16), Ui.dp(this, 16));
            logo.setAdjustViewBounds(true);
            LinearLayout.LayoutParams lp = Ui.lp(Ui.FILL, 0, 1f);
            main.addView(logo, lp);
            logo.setMinimumHeight(Ui.dp(this, 150));
            LinearLayout.LayoutParams pp = Ui.lp(Ui.FILL, Ui.WRAP, 0);
            pp.topMargin = Ui.dp(this, 18);
            pp.bottomMargin = Ui.dp(this, 10);
            main.addView(homePlay, pp);
            main.addView(homeStatus);
            LinearLayout.LayoutParams mp = Ui.lp(Ui.FILL, Ui.WRAP, 0);
            mp.topMargin = Ui.dp(this, 10);
            main.addView(menu, mp);
            // The PC launcher's two brush strokes
            for (int i = 0; i < 2; i++) {
                View brush = new View(this);
                brush.setBackground(new Ui.Slant(i == 0 ? Ui.BRUSH : YELLOW, 0, Ui.dp(this, i == 0 ? 10 : 5)));
                LinearLayout.LayoutParams bp = Ui.lp(Ui.dp(this, i == 0 ? 300 : 220), Ui.dp(this, i == 0 ? 10 : 5), 0);
                bp.topMargin = Ui.dp(this, i == 0 ? 14 : 5);
                main.addView(brush, bp);
            }
        }
        ScrollView fit = new ScrollView(this);  // only moves on a very small screen
        fit.setFillViewport(true);
        fit.setVerticalScrollBarEnabled(false);
        fit.addView(main);
        FrameLayout all = new FrameLayout(this);
        all.setBackground(new Ui.Fire(this, 0.5f, wideLayout ? Ui.Fire.WIDE : Ui.Fire.TALL));
        all.addView(new Ui.Embers(this, wideLayout ? 1f : 0.55f), new FrameLayout.LayoutParams(Ui.FILL, Ui.FILL));
        all.addView(fit, new FrameLayout.LayoutParams(Ui.FILL, Ui.FILL));
        return all;
    }

    LinearLayout menuRow(int bar, View a, View b) {
        LinearLayout r = new LinearLayout(this);
        r.setPadding(0, Ui.dp(this, 3.5f), 0, Ui.dp(this, 3.5f));
        r.addView(a, Ui.lp(0, Ui.WRAP, 1f));
        LinearLayout.LayoutParams p = Ui.lp(0, Ui.WRAP, 1f);
        p.leftMargin = -(int) (Ui.dp(this, bar) * 0.31f) + Ui.dp(this, 5);  // the slants fit into each other
        r.addView(b, p);
        return r;
    }

    Button menuItem(final String name, int bar, int n, final Runnable action) {
        Button b = Ui.bar(this, name, 21, bar, false);
        b.setSingleLine(true);
        b.setBackground(new Ui.Slant(Color.argb(238, 30, 30, 34), Ui.BRUSH, Ui.dp(this, bar) * 0.31f)
                .edge(n % 2 == 0 ? Ui.BRUSH : YELLOW, Ui.dp(this, 5)));
        b.setOnClickListener(v -> {
            if (action != null) action.run();
            else showPage(name);
        });
        return b;
    }

    boolean gameChosen() {
        return prefs.getString("iso_uri", null) != null || WWE12Activity.findLocalGame(getExternalFilesDir(null)) != null;
    }

    // The lines under PLAY; those with something to do open the right page.
    void refreshHome() {
        homeStatus.removeAllViews();
        boolean game = gameChosen();
        homePlay.setText(game ? "PLAY" : "CHOOSE MY GAME");
        homePlay.setTextSize(game ? (wideLayout ? 42 : 46) : (wideLayout ? 28 : 34));
        if (update != null) homeLine("Update available: tap to see it", YELLOW, () -> showPage("ABOUT"));
        String iso = prefs.getString("iso_uri", null) != null ? prefs.getString("iso_name", null) : null;
        homeLine(game ? iso != null ? "Game: " + iso : "Game files found" : "No game yet: choose your WWE '12 ISO",
                game ? Ui.GREEN : Ui.ORANGE, () -> openTab("SETTINGS", 3));
        DeviceCheck d = device;
        homeLine(d == null ? "Checking your phone..." : d.ok() ? "This phone can run the game"
                : d.blockers.isEmpty() ? "This phone may struggle: tap to see why" : "This phone cannot run the game: tap to see why",
                d == null ? Ui.MUTED : d.ok() ? Ui.GREEN : d.blockers.isEmpty() ? Ui.ORANGE : Ui.RED, () -> showPage("ABOUT"));
        String pad = TouchControls.realControllerName(this), unknown = pad == null ? PadMap.unknown(this) : null;
        homeLine(unknown != null ? "Controller to set up: " + unknown : pad != null ? "Controller: " + pad
                : "No controller: on-screen buttons", unknown != null ? Ui.ORANGE : pad != null ? Ui.GREEN : Ui.MUTED,
                () -> showPage("CONTROLS"));
    }

    void homeLine(String s, int color, Runnable open) {
        LinearLayout l = new LinearLayout(this);
        l.setGravity(Gravity.CENTER_VERTICAL);
        l.setMinimumHeight(Ui.dp(this, wideLayout ? 40 : 34));
        View dot = new View(this);
        dot.setBackground(new Ui.Slant(color, color, Ui.dp(this, 4)));
        l.addView(dot, Ui.lp(Ui.dp(this, 14), Ui.dp(this, 10), 0));
        TextView t = text(s, 13, Ui.TEXT, false);
        t.setSingleLine(true);
        t.setEllipsize(android.text.TextUtils.TruncateAt.END);
        t.setPadding(Ui.dp(this, 9), 0, Ui.dp(this, 14), 0);
        l.addView(t);
        l.setOnClickListener(v -> open.run());
        homeStatus.addView(l, wideLayout ? Ui.lp(0, Ui.WRAP, 1f) : Ui.lp(Ui.FILL, Ui.WRAP, 0));
    }

    void openTab(String page, int tab) {
        lastTab.put(page, tab);
        showPage(page);
    }

    void showPage(final String name) {
        lastPage = name;
        final Page p = pages.get(name);
        home.setVisibility(p == null ? View.VISIBLE : View.GONE);
        pageScreen.setVisibility(p == null ? View.GONE : View.VISIBLE);
        watchBack(p != null);
        View shown = p == null ? home : pageScreen;
        shown.setAlpha(0f);
        shown.animate().alpha(1f).setDuration(160).start();
        if (p == null) {
            refreshHome();
            return;
        }
        Button play = Ui.bar(this, "PLAY", 22, 46, true);
        play.setOnClickListener(v -> play());
        headerPlace.removeAllViews();
        headerPlace.addView(Ui.header(this, name, v -> back(), play));
        tabPlace.removeAllViews();
        tabPlace.setVisibility(p.tabs == null ? View.GONE : View.VISIBLE);
        Integer last = lastTab.get(name);
        int tab = last == null ? 0 : last;
        if (p.tabs != null) tabPlace.addView(Ui.tabs(this, p.tabs, tab, i -> showTab(name, i)));
        showTab(name, tab);
    }

    void showTab(String name, int tab) {
        lastTab.put(name, tab);
        Page p = pages.get(name);
        for (Page each : pages.values())
            for (LinearLayout v : each.views) if (v != p.views[tab]) v.setVisibility(View.GONE);
        p.views[tab].setVisibility(View.VISIBLE);
        scroll.scrollTo(0, 0);
        if (name.equals("MODS") && tab < 3) discovery.show(tab);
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

    // One-tap graphics preset: resolution, shadows, crowd, depth of field, texture sharpness. Gold = the one in use.
    void presetButton(LinearLayout row, String label, String about, final String scale, final String shadows,
                      final String crowd, final String dof, final String aniso) {
        final String[] keys = {"svr_render_scale", "wwe12_shadows", "wwe12_crowd", "wwe12_dof", "bd_anisotropy"};
        final String[] values = {scale, shadows, crowd, dof, aniso};
        boolean now = true;
        for (int i = 0; i < keys.length; i++) now &= values[i].equals(config.get(keys[i], ""));
        final boolean full = "true".equals(crowd);  // a preset with the crowd has all of it
        if (full) now &= "100".equals(config.get("wwe12_crowd_density", "100"));
        Button b = Ui.bar(this, "", 18, 62, now);
        android.text.SpannableString s = new android.text.SpannableString(label + "\n" + about);
        s.setSpan(new android.text.style.RelativeSizeSpan(0.62f), label.length() + 1, s.length(), 0);
        b.setText(s);
        b.setPadding(Ui.dp(this, 10), 0, Ui.dp(this, 10), 0);
        b.setOnClickListener(v -> {
            for (int i = 0; i < keys.length; i++) config.set(keys[i], values[i]);
            if (full) config.set("wwe12_crowd_density", "100");
            config.set("wwe12_60fps", "false");
            config.set("wwe12_frame_mode", "original");
            config.save();
            recreate();  // rebuilds the settings with the new values
        });
        LinearLayout.LayoutParams p = Ui.lp(0, Ui.WRAP, 1f);
        if (row.getChildCount() > 0) p.leftMargin = -Ui.dp(this, 14);
        row.addView(b, p);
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

    // A setting with a few short values shows them all (slanted bars); the others use a drop-down.
    View pick(String label, String[] names, int now, final Ui.Picked picked) {
        int letters = 0;
        for (String n : names) letters += n.length();
        View control;
        if (names.length <= 6 && letters <= 36) {
            control = Ui.segments(this, names, now, 14, 38, true, picked);
        } else {
            Spinner s = Ui.spinner(this, names);
            s.setSelection(now);
            s.setOnItemSelectedListener(new AdapterView.OnItemSelectedListener() {
                public void onItemSelected(AdapterView<?> p, View v, int pos, long id) { picked.picked(pos); }
                public void onNothingSelected(AdapterView<?> p) {}
            });
            control = s;
        }
        LinearLayout row = Ui.setting(this, label, control, wideLayout);
        if (wideLayout) {
            int w = Math.min(380, getResources().getConfiguration().screenWidthDp / 2);
            control.setLayoutParams(Ui.lp(Ui.dp(this, w), Ui.WRAP, 0));
        }
        return row;
    }

    View choice(String label, final String key, String[] names, final String[] values) {
        String current = config.get(key, values[0]);
        int now = 0;
        for (int i = 0; i < values.length; i++) if (values[i].equals(current)) now = i;
        return pick(label, names, now, pos -> {
            if (values[pos].equals(config.get(key, ""))) return;
            config.set(key, values[pos]);
            config.save();
        });
    }

    // How full the stands are (#113), like OPTIONS > GRAPHICS in the game: wwe12_crowd off = empty, else the density.
    View crowdChoice() {
        final String[] values = {"100", "50", "25", "0"};
        int density = 100;
        try {
            density = Integer.parseInt(config.get("wwe12_crowd_density", "100").trim());
        } catch (NumberFormatException ignored) {
        }
        if (!"true".equals(config.get("wwe12_crowd", "false"))) density = 0;
        int now = density <= 0 ? 3 : density < 38 ? 2 : density < 75 ? 1 : 0;
        return pick("Crowd (fewer people = faster)", new String[] {"Full", "Medium", "Quarter", "Empty"}, now, pos -> {
            config.set("wwe12_crowd", pos == 3 ? "false" : "true");
            if (pos < 3) config.set("wwe12_crowd_density", values[pos]);
            config.save();
        });
    }

    // Frame rate (1.2): the game's own rates, 30 fps in matches (experimental, for slow phones, issue #57), or
    // 60 fps in entrances. Writes wwe12_frame_mode and keeps the older wwe12_60fps in step (like the PC launcher).
    View frameRateChoice() {
        final String[] values = {"original", "30", "60_entrances"};
        String current = config.get("wwe12_frame_mode", "");
        if (current.isEmpty()) current = "true".equals(config.get("wwe12_60fps", "false")) ? "60_entrances" : "original";
        int now = 0;
        for (int i = 0; i < values.length; i++) if (values[i].equals(current)) now = i;
        return pick("Frame rate (30 = experimental, for slow phones; 60 = heavier)",
                new String[] {"Original", "30 in matches", "60 entrances"}, now, pos -> {
            if (values[pos].equals(config.get("wwe12_frame_mode", ""))) return;
            config.set("wwe12_frame_mode", values[pos]);
            config.set("wwe12_60fps", pos == 2 ? "true" : "false");
            config.save();
        });
    }

    View prefChoice(String label, final String key, String[] names, final int[] values, int def) {
        int current = prefs.getInt(key, def), now = 0;
        for (int i = 0; i < values.length; i++) if (values[i] == current) now = i;
        return pick(label, names, now, pos -> prefs.edit().putInt(key, values[pos]).apply());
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
                        if (d.ok()) deviceBox.addView(text("This phone can run the game.", 14, Ui.GREEN, false));
                        deviceBox.addView(text(d.summary, 12, Color.GRAY, false));
                        refreshHome();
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
        if (request >= PICK_MOD && request <= SAVE_DUMPS) {
            java.util.List<Uri> uris = new java.util.ArrayList<>();
            if (result == RESULT_OK && data != null) {
                if (data.getClipData() != null)
                    for (int i = 0; i < data.getClipData().getItemCount(); i++) uris.add(data.getClipData().getItemAt(i).getUri());
                else if (data.getData() != null) uris.add(data.getData());
            }
            discovery.picked(request, uris);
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

    void pickFiles(int request) {
        Intent i = new Intent(Intent.ACTION_OPEN_DOCUMENT);
        i.addCategory(Intent.CATEGORY_OPENABLE);
        i.setType("*/*");
        i.putExtra(Intent.EXTRA_ALLOW_MULTIPLE, true);
        startActivityForResult(i, request);
    }

    void saveZip(int request, String name) {
        Intent i = new Intent(Intent.ACTION_CREATE_DOCUMENT);
        i.addCategory(Intent.CATEGORY_OPENABLE);
        i.setType("application/zip");
        i.putExtra(Intent.EXTRA_TITLE, name);
        startActivityForResult(i, request);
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
        refreshHome();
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
