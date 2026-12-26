// MUSIC page: the player's own entrance songs, added from the phone (idea: the Movies & music tab of
// KaikoClanworth1's SvR 2011 Android launcher, see THIRD_PARTY.md).
// The songs go into the app folder's music/, the same folder as next to the PC exe: the game lists each one by its
// file name in Create an Entrance (USER PLAYLIST) and plays it with the phone's decoders (SDK xmp_music.cpp).
package io.github.imrburn.wwe12;

import android.app.AlertDialog;
import android.content.Intent;
import android.media.MediaPlayer;
import android.net.Uri;
import android.view.Gravity;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.TextView;

import java.io.File;
import java.text.Normalizer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;
import java.util.Locale;

final class MusicPage {
    static final String[] TYPES = {".mp3", ".m4a", ".aac", ".wav", ".flac", ".ogg"};  // as xmp_music.cpp on Android
    static final int NAME_CHARS = 39;       // the longest name the game shows (xmp_music.cpp kNameChars)
    static final int PREVIEW_MS = 20000;
    static final String WHERE = "In the game: Create an Entrance, music, USER PLAYLIST.";

    private final LauncherActivity a;
    private final LinearLayout box;         // the panel's content, rebuilt after each change
    private String status = "";
    private boolean busy;
    private MediaPlayer player;
    private File playing;

    MusicPage(LauncherActivity a, LinearLayout box) {
        this.a = a;
        this.box = box;
        build();
    }

    File folder() { return new File(GameFiles.appDir(a), "music"); }

    // ---- file names ----

    // The song's type from its name, else from what Android says it is; null when the game can't play it.
    static String typeOf(String name, String mime) {
        String n = name.toLowerCase(Locale.ROOT);
        for (String t : TYPES) if (n.endsWith(t)) return t;
        if (mime == null || n.endsWith(".wma")) return null;
        switch (mime.toLowerCase(Locale.ROOT)) {
            case "audio/mpeg": case "audio/mp3": return ".mp3";
            case "audio/mp4": case "audio/x-m4a": case "audio/m4a": return ".m4a";
            case "audio/aac": case "audio/x-aac": case "audio/aac-adts": return ".aac";
            case "audio/wav": case "audio/x-wav": case "audio/wave": return ".wav";
            case "audio/flac": case "audio/x-flac": return ".flac";
            case "audio/ogg": case "application/ogg": return ".ogg";
            default: return null;
        }
    }

    static String stem(String name) {
        int dot = name.lastIndexOf('.');
        return dot > 0 ? name.substring(0, dot) : name;
    }

    // A name the game's font can write: accents removed, plain characters only, 39 at most.
    static String cleanName(String s) {
        String[] whole = {"ß", "ss", "æ", "ae", "Æ", "AE", "œ", "oe", "Œ", "OE", "ø", "o", "Ø", "O", "ł", "l", "Ł", "L",
                "đ", "d", "Đ", "D", "ı", "i", "’", "'"};  // letters without a separate accent
        for (int i = 0; i < whole.length; i += 2) s = s.replace(whole[i], whole[i + 1]);
        String out = Normalizer.normalize(s, Normalizer.Form.NFD).replaceAll("[^A-Za-z0-9 _'()&.-]", "")
                .replaceAll(" +", " ").trim();
        if (out.length() > NAME_CHARS) out = out.substring(0, NAME_CHARS);
        out = out.replaceAll("^\\.+|[ .]+$", "");
        return out.isEmpty() ? "Song" : out;
    }

    // Two songs can't share a name, whatever their types (the game shows the name alone): " (2)", " (3)"...
    static File freeFile(File dir, String name, String type) {
        String s = name;
        for (int n = 2; ; n++) {
            boolean taken = false;
            for (String t : TYPES) if (new File(dir, s + t).exists()) taken = true;
            if (!taken) return new File(dir, s + type);
            String end = " (" + n + ")";
            s = name.substring(0, Math.min(name.length(), NAME_CHARS - end.length())).trim() + end;
        }
    }

    // ---- the page ----

    void build() {
        box.removeAllViews();
        box.addView(a.text("Add your own songs from the phone (mp3, m4a, aac, wav, flac, ogg), then pick them for an "
                + "entrance. " + WHERE + " Their volume is set to match the game's music.", 12, android.graphics.Color.GRAY, false));
        Button add = a.button(busy ? "ADDING..." : "ADD SONGS...", false);
        add.setEnabled(!busy);
        add.setOnClickListener(v -> pick());
        box.addView(add);
        box.addView(a.text(status, 12, Ui.YELLOW, false));

        File[] songs = folder().listFiles((d, n) -> !n.startsWith(".") && typeOf(n, null) != null);
        if (songs == null || songs.length == 0) {
            box.addView(a.text("No songs yet.", 14, android.graphics.Color.LTGRAY, false));
            return;
        }
        Arrays.sort(songs, (x, y) -> x.getName().compareToIgnoreCase(y.getName()));
        for (File f : songs) {
            final boolean mine = f.equals(playing);
            LinearLayout row = new LinearLayout(a);
            row.setOrientation(LinearLayout.HORIZONTAL);
            row.setGravity(Gravity.CENTER_VERTICAL);
            TextView name = a.text(stem(f.getName()) + "\n" + GameFiles.formatSize(f.length()), 12,
                    android.graphics.Color.LTGRAY, false);
            row.addView(name, new LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 1));
            Button play = a.button(mine ? "STOP" : "LISTEN", false);
            play.setOnClickListener(v -> {
                if (mine) stop();
                else listen(f);
                build();
            });
            row.addView(play);
            Button del = a.button("REMOVE", false);
            del.setOnClickListener(v -> new AlertDialog.Builder(a)
                    .setMessage("Remove " + stem(f.getName()) + "? An entrance that uses it will have no music.")
                    .setPositiveButton("Remove", (d, w) -> {
                        if (f.equals(playing)) stop();
                        status = f.delete() ? "Removed " + stem(f.getName()) + "." : "Could not remove " + f.getName() + ".";
                        build();
                    })
                    .setNegativeButton("Cancel", null).show());
            row.addView(del);
            box.addView(row);
        }
    }

    void pick() {
        Intent i = new Intent(Intent.ACTION_OPEN_DOCUMENT);
        i.addCategory(Intent.CATEGORY_OPENABLE);
        i.setType("*/*");
        i.putExtra(Intent.EXTRA_MIME_TYPES, new String[] {"audio/*", "application/ogg", "application/octet-stream"});
        i.putExtra(Intent.EXTRA_ALLOW_MULTIPLE, true);
        a.startActivityForResult(i, LauncherActivity.PICK_MUSIC);
    }

    // The files picked (LauncherActivity.onActivityResult): copied one by one on a worker thread.
    void add(Intent data) {
        final List<Uri> uris = new ArrayList<>();
        if (data.getClipData() != null)
            for (int k = 0; k < data.getClipData().getItemCount(); k++) uris.add(data.getClipData().getItemAt(k).getUri());
        else if (data.getData() != null)
            uris.add(data.getData());
        if (uris.isEmpty() || busy) return;
        busy = true;
        status = "Copying...";
        build();
        new Thread(() -> {
            int added = 0;
            String last = "";
            StringBuilder refused = new StringBuilder();
            for (Uri u : uris) {
                String name = GameFiles.displayName(a, u);
                try {
                    String type = typeOf(name, a.getContentResolver().getType(u));
                    if (type == null) throw new java.io.IOException("the game can't play this type of file");
                    File to = freeFile(folder(), cleanName(stem(name)), type);
                    GameFiles.copy(a, u, to, null, name);
                    if (to.length() == 0) {
                        to.delete();
                        throw new java.io.IOException("empty file");
                    }
                    last = stem(to.getName());
                    added++;
                } catch (Exception e) {  // unreadable, no room left, access refused...
                    refused.append("\nNot added: ").append(name).append(" (").append(e.getMessage()).append(")");
                }
            }
            final String report = (added == 0 ? "" : "Added " + (added == 1 ? last : added + " songs") + ". " + WHERE)
                    + (added == 0 && refused.length() > 0 ? refused.substring(1) : refused.toString());
            a.runOnUiThread(() -> {
                busy = false;
                status = report;
                build();
            });
        }).start();
    }

    // ---- a short listen ----

    void listen(File f) {
        stop();
        final MediaPlayer p = new MediaPlayer();
        try {
            p.setDataSource(f.getPath());
            p.prepare();
        } catch (Exception e) {
            p.release();
            status = "This phone can't play " + stem(f.getName()) + ": the game won't either.";
            return;
        }
        status = "";
        player = p;
        playing = f;
        p.setOnCompletionListener(m -> end(p));
        p.start();
        box.postDelayed(() -> end(p), PREVIEW_MS);
    }

    private void end(MediaPlayer p) {
        if (player != p) return;  // stopped or replaced since
        stop();
        build();
    }

    // The launcher leaves the screen (LauncherActivity.onPause).
    void pause() {
        if (player != null) end(player);
    }

    void stop() {
        if (player != null) player.release();
        player = null;
        playing = null;
    }
}
