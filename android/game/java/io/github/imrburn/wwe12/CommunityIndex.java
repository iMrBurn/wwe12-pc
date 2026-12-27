// Community mods (DISCOVERY page): the read-only side, the same rules as the PC launcher's
// port/src/common/community_index.h. The repository's index.json (format 1) is data from the outside: an entry is
// shown only when every field passes its check, never repaired; a mod marked private is never listed; paths stay
// inside the repository; a file must have the size and SHA-256 the index gives. HTTPS to raw.githubusercontent.com
// only, redirects refused, nothing is ever sent. The repository is written here, never typed by the player.
package io.github.imrburn.wwe12;

import android.content.Context;

import org.json.JSONArray;
import org.json.JSONObject;

import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileInputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.HttpURLConnection;
import java.net.URL;
import java.security.MessageDigest;
import java.util.ArrayList;
import java.util.HashSet;
import java.util.List;
import java.util.Locale;
import java.util.Set;

final class CommunityIndex {
    static final long MAX_INDEX = 4L << 20, MAX_MOD = 50L << 20, MAX_PREVIEW = 64L << 10, MAX_PIC = 2L << 20;
    static final int MAX_ENTRIES = 2000, MAX_PICS = 4;
    static final String REPO_NAME = "WWE '12 community mods";
    static final String REPO = "https://raw.githubusercontent.com/iMrBurn/wwe12-community-mods/main";

    static final class Entry {
        String id, name, author, version, sha256, url, created, updated, description, preview, creator, port, notes;
        List<String> types = new ArrayList<>(), tags = new ArrayList<>(), pics = new ArrayList<>();
        long size, downloads, upvotes;

        String date() { return updated.isEmpty() ? created : updated; }
        boolean forModMaker() { return types.contains("caw") || types.contains("logo"); }
    }

    static final class Index {
        final List<Entry> entries = new ArrayList<>();
        int skipped, forModMaker;
    }

    interface Progress { void progress(long done); }

    // ---- checks ----

    /** Inside the repository: plain characters, no "..", no "\", no ":", not absolute, no empty part. */
    static boolean safePath(String p) {
        if (p.isEmpty() || p.length() > 200 || !p.matches("[A-Za-z0-9._ ()+,/-]+")) return false;
        for (String part : p.split("/", -1))
            if (part.isEmpty() || part.endsWith(".") || part.endsWith(" ")) return false;
        return true;
    }

    static boolean safeId(String id) {
        return id.length() <= 80 && id.matches("[A-Za-z0-9._-]+") && !id.equals(".") && !id.equals("..");
    }

    private static String str(JSONObject o, String key) {
        Object v = o.opt(key);
        return v instanceof String ? (String) v : "";
    }

    private static String clean(String s, int max) {
        String t = s.replaceAll("[\\x00-\\x09\\x0b-\\x1f]", " ");
        if (t.length() <= max) return t;
        return t.substring(0, Character.isHighSurrogate(t.charAt(max - 1)) ? max - 1 : max);
    }

    private static List<String> strs(JSONObject o, String key) {
        List<String> out = new ArrayList<>();
        JSONArray a = o.optJSONArray(key);
        for (int i = 0; a != null && i < a.length(); i++)
            if (a.opt(i) instanceof String) out.add((String) a.opt(i));
        return out;
    }

    private static double num(JSONObject o, String key) {
        Object v = o.opt(key);
        return v instanceof Number ? ((Number) v).doubleValue() : 0;
    }

    /** One entry of the index, or null when a field is refused. */
    static Entry read(Object item) {
        if (!(item instanceof JSONObject)) return null;
        JSONObject o = (JSONObject) item;
        if (Boolean.TRUE.equals(o.opt("private"))) return null;  // made from the player's own disc: never listed
        Entry e = new Entry();
        e.id = str(o, "id");
        e.name = clean(str(o, "name"), 80).trim();
        if (!safeId(e.id) || e.name.isEmpty()) return null;
        e.author = clean(str(o, "author"), 60);
        e.version = clean(str(o, "version"), 24);
        List<String> types = strs(o, "types");
        if (types.isEmpty() && !str(o, "type").isEmpty()) types.add(str(o, "type"));
        if (types.isEmpty() || types.size() > 8) return null;
        for (String t : types) e.types.add(clean(t, 24).toLowerCase(Locale.ROOT));
        for (String t : strs(o, "tags")) if (e.tags.size() < 16) e.tags.add(clean(t, 30));
        double size = num(o, "size");
        if (!(size > 0 && size <= MAX_MOD)) return null;
        e.size = (long) size;
        e.sha256 = str(o, "sha256").toLowerCase(Locale.ROOT);
        e.url = str(o, "url");
        if (!e.sha256.matches("[0-9a-f]{64}") || !safePath(e.url)) return null;
        String url = e.url.toLowerCase(Locale.ROOT);
        if (!url.endsWith(e.types.contains("caw") ? ".wwe12caw" : e.types.contains("logo") ? ".wwe12logo" : ".svrmod"))
            return null;
        e.downloads = (long) Math.max(0, num(o, "downloads"));
        e.upvotes = (long) Math.max(0, num(o, "upvotes"));
        String created = str(o, "created");
        e.created = clean(created.isEmpty() ? str(o, "date") : created, 32);
        e.updated = clean(str(o, "updated"), 32);
        e.description = clean(str(o, "description"), 2000);
        e.creator = clean(str(o, "original_creator"), 60);
        e.port = clean(str(o, "port_version"), 24);
        e.notes = clean(str(o, "notes"), 400);
        e.preview = str(o, "preview");
        if (!safePath(e.preview) || num(o, "preview_size") > MAX_PREVIEW) e.preview = "";  // no picture, still listed
        if (safePath(str(o, "picture"))) e.pics.add(str(o, "picture"));
        for (String p : strs(o, "pics")) if (safePath(p) && e.pics.size() < MAX_PICS) e.pics.add(p);
        return e;
    }

    static Index parse(byte[] json) throws IOException {
        try {
            JSONObject root = new JSONObject(new String(json, "UTF-8"));
            JSONArray list = root.optJSONArray("entries");
            if (num(root, "format") != 1 || list == null) throw new IOException("unknown list format");
            Index out = new Index();
            Set<String> seen = new HashSet<>();
            for (int i = 0; i < list.length(); i++) {
                Entry e = seen.size() < MAX_ENTRIES ? read(list.opt(i)) : null;
                if (e == null || !seen.add(e.id)) out.skipped++;
                else if (e.forModMaker()) out.forModMaker++;
                else out.entries.add(e);
            }
            return out;
        } catch (org.json.JSONException | StackOverflowError x) {
            throw new IOException("the list is not readable");
        }
    }

    // ---- reading a file of the repository ----

    /** For our tests: discovery_test/ in the app's folder is read instead of the network (never both). */
    static File testFolder(Context c) {
        File d = new File(GameFiles.appDir(c), "discovery_test");
        return new File(d, "index.json").isFile() ? d : null;
    }

    static String repoName(Context c) { return testFolder(c) != null ? "Test repository (local folder)" : REPO_NAME; }

    /** Copies the file to out, at most max bytes (a longer one is refused). */
    static void fetch(Context c, String rel, long max, OutputStream out, Progress progress) throws IOException {
        if (!safePath(rel)) throw new IOException("unsafe path");
        File test = testFolder(c);
        if (test != null) {
            try (InputStream in = new FileInputStream(new File(test, rel))) { pump(in, max, out, progress); }
            return;
        }
        HttpURLConnection h = (HttpURLConnection) new URL(REPO + "/" + rel.replace(" ", "%20")).openConnection();
        try {
            h.setRequestProperty("User-Agent", "WWE12-PC-Discovery");
            h.setInstanceFollowRedirects(false);
            h.setConnectTimeout(15000);
            h.setReadTimeout(30000);
            int code = h.getResponseCode();
            if (code != 200) throw new IOException("GitHub answered HTTP " + code);
            if (h.getContentLengthLong() > max) throw new IOException("file too big");
            try (InputStream in = h.getInputStream()) { pump(in, max, out, progress); }
        } finally {
            h.disconnect();
        }
    }

    private static void pump(InputStream in, long max, OutputStream out, Progress progress) throws IOException {
        byte[] buf = new byte[1 << 16];
        long done = 0;
        for (int n; (n = in.read(buf)) > 0; ) {
            done += n;
            if (done > max) throw new IOException("file too big");
            out.write(buf, 0, n);
            if (progress != null) progress.progress(done);
        }
    }

    static byte[] bytes(Context c, String rel, long max) throws IOException {
        ByteArrayOutputStream b = new ByteArrayOutputStream();
        fetch(c, rel, max, b, null);
        return b.toByteArray();
    }

    /** The mod's file, checked against the index (size and SHA-256); a refused file is deleted. */
    static void download(Context c, Entry e, File to, Progress progress) throws IOException {
        boolean ok = false;
        try {
            MessageDigest sha = MessageDigest.getInstance("SHA-256");
            try (OutputStream out = new java.security.DigestOutputStream(new java.io.FileOutputStream(to), sha)) {
                fetch(c, e.url, e.size, out, progress);
            }
            if (to.length() != e.size) throw new IOException("the file does not have the size the list gives");
            StringBuilder hex = new StringBuilder();
            for (byte b : sha.digest()) hex.append(String.format(Locale.ROOT, "%02x", b));
            if (!hex.toString().equals(e.sha256)) throw new IOException("the file is not the one of the list (SHA-256)");
            ok = true;
        } catch (java.security.NoSuchAlgorithmException x) {
            throw new IOException(x);
        } finally {
            if (!ok) to.delete();
        }
    }
}
