// WWE '12 PC - Android. SDL3 runs the game: this activity only says where things are.
// The app's files folder (Android/data/io.github.imrburn.wwe12/files, reachable over USB from a
// PC) plays the role of the PC game folder: game/ (the player's ISO or extracted files),
// wwe12.toml, logs/, mods/, dlc/, and wwe12/ for saves (like Documents\wwe12 on PC).
// Started by LauncherActivity, which gives the game to run in EXTRA_GAME (a folder or file path)
// or EXTRA_GAME_URI (an ISO picked with Android's file picker). The game has its own process
// (":game" in the manifest), ended when the game closes: the runtime cannot start twice in one.
package io.github.imrburn.wwe12;

import android.content.Context;
import android.net.Uri;
import android.os.Bundle;
import android.os.ParcelFileDescriptor;
import android.system.Os;
import android.util.Log;

import org.libsdl.app.SDLActivity;

import java.io.File;
import java.io.FileOutputStream;
import java.io.InputStream;
import java.io.OutputStream;

public class WWE12Activity extends SDLActivity {
    static final String TAG = "WWE12";
    static final String EXTRA_GAME = "io.github.imrburn.wwe12.GAME";
    static final String EXTRA_GAME_URI = "io.github.imrburn.wwe12.GAME_URI";

    // The ISO picked in the launcher stays open for the whole game process: the game reads it
    // through /proc/self/fd/<n> (Android gives apps no plain path to other folders' files).
    static ParcelFileDescriptor pickedIso;

    // Phone temperature for the FPS counter and the "too hot" message (Yexclsv's work).
    TempMonitor tempMonitor;
    ThermalWatch thermalWatch;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        prepareFolder(this, getExternalFilesDir(null));
        RunState.mark(this, "started");  // the launcher notices runs that die before the first frame
        super.onCreate(savedInstanceState);
        // On-screen controller (launcher setting, on by default), over SDL's surface.
        android.content.SharedPreferences prefs = getSharedPreferences("launcher", MODE_PRIVATE);
        if (prefs.getBoolean("touch_controls", true)) {
            addContentView(new TouchControls(this, prefs.getInt("touch_opacity", 50), prefs.getInt("touch_size", 100)),
                    new android.view.ViewGroup.LayoutParams(android.view.ViewGroup.LayoutParams.MATCH_PARENT,
                            android.view.ViewGroup.LayoutParams.MATCH_PARENT));
        }
        GameLoading.start(this);  // loading screen until the first frame (added last: it covers the buttons)
        if (prefs.getBoolean("temp_counter", true)) tempMonitor = new TempMonitor(this);
        if (prefs.getBoolean("thermal_warning", true) && android.os.Build.VERSION.SDK_INT >= 29)
            thermalWatch = new ThermalWatch(this);
    }

    // Folder layout, default settings and the variables the runtime reads
    // (rexglue-sdk-android.patch: app folder, saves, plugins).
    static void prepareFolder(Context context, File dir) {
        if (dir == null) return;
        new File(dir, "game").mkdirs();
        copyAssetIfMissing(context, "wwe12.toml", new File(dir, "wwe12.toml"));
        // Controller database (SDL_GameControllerDB, Android lines): rewritten at each start from the APK's copy
        // plus the player's own lines (gamecontrollerdb_custom.txt, same folder). The game reads it (#87).
        try (InputStream in = context.getAssets().open("gamecontrollerdb.txt");
             OutputStream o = new FileOutputStream(new File(dir, "gamecontrollerdb.txt"))) {
            byte[] buf = new byte[16384];
            for (int n; (n = in.read(buf)) > 0; ) o.write(buf, 0, n);
            File custom = new File(dir, "gamecontrollerdb_custom.txt");
            if (custom.isFile()) {
                o.write('\n');
                try (InputStream c = new java.io.FileInputStream(custom)) {
                    for (int n; (n = c.read(buf)) > 0; ) o.write(buf, 0, n);
                }
            }
            // The buttons set in the launcher (CONTROLLER BUTTONS), last: they win.
            o.write(PadMap.lines(context).getBytes(java.nio.charset.StandardCharsets.UTF_8));
        } catch (Exception e) {
            Log.e(TAG, "cannot write gamecontrollerdb.txt", e);
        }
        // Pipelines shipped with this version: replaced at each start, so an update brings its own.
        new File(dir, "pipelines_seed.w12p").delete();
        copyAssetIfMissing(context, "pipelines_seed.w12p", new File(dir, "pipelines_seed.w12p"));
        // Same for the vertex declarations the remembered pipelines need at startup (1.1).
        new File(dir, "declarations_seed.w12d").delete();
        copyAssetIfMissing(context, "declarations_seed.w12d", new File(dir, "declarations_seed.w12d"));
        try {
            Os.setenv("REX_APP_DIR", dir.getAbsolutePath(), true);
            Os.setenv("XDG_DATA_HOME", dir.getAbsolutePath(), true);
            Os.setenv("REX_NATIVE_LIB_DIR", context.getApplicationInfo().nativeLibraryDir, true);
            // Vulkan pipeline cache kept between launches (plume-android-cache.patch): fewer stutters.
            Os.setenv("PLUME_PIPELINE_CACHE", new File(context.getCacheDir(), "vk_pipelines.bin").getAbsolutePath(), true);
            // SDL hint read from the environment: landscape only, whatever the phone's rotation lock.
            Os.setenv("SDL_ORIENTATIONS", "LandscapeLeft LandscapeRight", true);
            String pads = PadMap.usbIgnored(context);
            if (!pads.isEmpty()) Os.setenv("SDL_HIDAPI_IGNORE_DEVICES", pads, true);
        } catch (Exception e) {
            Log.e(TAG, "setenv failed", e);
        }
        // Custom GPU driver chosen in the launcher (none = the phone's own driver).
        DriverManager.exportEnvironment(context);
    }

    static void copyAssetIfMissing(Context context, String name, File out) {
        if (out.exists()) return;
        try (InputStream in = context.getAssets().open(name); OutputStream o = new FileOutputStream(out)) {
            byte[] buf = new byte[16384];
            for (int n; (n = in.read(buf)) > 0; ) o.write(buf, 0, n);
        } catch (Exception e) {
            Log.e(TAG, "cannot copy " + name, e);
        }
    }

    // Game copied by hand: game/default.xex (extracted disc) or the first .iso in game/.
    static String findLocalGame(File dir) {
        if (dir == null) return null;
        File game = new File(dir, "game");
        if (new File(game, "default.xex").isFile()) return game.getAbsolutePath();
        File[] files = game.listFiles();
        if (files != null)
            for (File f : files)
                if (f.isFile() && f.getName().toLowerCase().endsWith(".iso")) return f.getAbsolutePath();
        return null;
    }

    static File childIgnoreCase(File dir, String name) {
        File[] files = dir.listFiles();
        if (files != null)
            for (File f : files)
                if (f.getName().equalsIgnoreCase(name)) return f;
        return null;
    }

    // Issue #41: a game folder with default.xex but without pac/_startup.pac (an incomplete copy) used
    // to end in a black screen. Null when the folder is fine or the game comes from an ISO.
    static String localGameProblem(File dir) {
        String local = findLocalGame(dir);
        if (local == null || local.toLowerCase().endsWith(".iso")) return null;
        File pac = childIgnoreCase(new File(local), "pac");
        if (pac != null && pac.isDirectory() && childIgnoreCase(pac, "_startup.pac") != null) return null;
        boolean hasIso = false;
        File[] files = new File(local).listFiles();
        if (files != null)
            for (File f : files)
                if (f.isFile() && f.getName().toLowerCase().endsWith(".iso")) hasIso = true;
        return "The game folder has default.xex but not the pac folder (pac/_startup.pac): the game would stay "
                + "on a black screen.\n\nCopy the whole extracted disc into\n" + local + "\nor empty that folder"
                + (hasIso ? " (it also holds an ISO, which is ignored while default.xex is there)" : "")
                + " and choose your ISO with CHOOSE MY ISO.";
    }

    // Opens the ISO picked with Android's file picker and returns a path the game can open.
    static String openPickedIso(Context context, Uri uri) {
        try {
            if (pickedIso != null) pickedIso.close();
            pickedIso = context.getContentResolver().openFileDescriptor(uri, "r");
            return pickedIso != null ? "/proc/self/fd/" + pickedIso.getFd() : null;
        } catch (Exception e) {
            Log.e(TAG, "cannot open " + uri, e);
            pickedIso = null;
            return null;
        }
    }

    // SDL is inside librexruntime.so; the game (with main()) is libwwe12.so, loaded last.
    @Override
    protected void onDestroy() {
        if (tempMonitor != null) tempMonitor.stop();
        if (thermalWatch != null) thermalWatch.stop();
        if (isFinishing()) RunState.mark(this, "clean");
        super.onDestroy();
        // Leave nothing of the runtime behind for the next PLAY (see the process note above).
        if (isFinishing()) System.exit(0);
    }

    @Override
    protected String[] getLibraries() {
        return new String[] {"c++_shared", "rexruntime", "wwe12"};
    }

    @Override
    protected String getMainFunction() {
        return "main";
    }

    @Override
    protected String[] getArguments() {
        String root = null;
        if (getIntent() != null) {
            String uri = getIntent().getStringExtra(EXTRA_GAME_URI);
            root = uri != null ? openPickedIso(this, Uri.parse(uri)) : getIntent().getStringExtra(EXTRA_GAME);
        }
        if (root == null) root = findLocalGame(getExternalFilesDir(null));
        Log.i(TAG, "game data: " + (root != null ? root : "NOT FOUND"));
        return root != null ? new String[] {"--game_data_root=" + root} : new String[0];
    }
}
