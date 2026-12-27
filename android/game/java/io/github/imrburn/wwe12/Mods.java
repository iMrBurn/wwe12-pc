// Installed mods (.svrmod): the PC launcher's port/src/launcher/mods.h for Android, same folders and same rules:
//   mods/.svrmods/<Kind>/<id>/          an installed mod, unpacked; a "disabled" file in it switches it off
//   mods/<disc path>, textures/<id>/    copies of the files of the mods that are on (files/ and textures/)
//   mods/.svrmods/deployed.txt          which of those files the launcher put there (path, mod, size)
// A file the player put in mods/ by hand is never replaced; of two mods with the same file the first one wins.
// The other kinds (arenas, superstars...) are read by the game from their own folder. The .svrmod format is from
// KaikoClanworth1's SvR 2011 port (docs/mod_maker.md). Call from one worker thread, with the game closed.
package io.github.imrburn.wwe12;

import android.content.Context;

import java.io.BufferedReader;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.InputStreamReader;
import java.io.OutputStream;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Enumeration;
import java.util.List;
import java.util.Locale;
import java.util.Map;
import java.util.TreeMap;
import java.util.zip.ZipEntry;
import java.util.zip.ZipFile;

final class Mods {
    static final class Mod {
        File dir;
        String id, name, author, version, type;
        boolean on;
        int files;
    }

    private static final class Placed {
        String rel, mod;
        long size;
        File source;
    }

    private static final String[] KINDS = {  // mods.h KindOf
        "superstar", "Superstars", "attire", "Attires", "arena", "Arenas", "moves", "Moves", "backstage", "Backstage",
        "signs", "Signs", "media", "Media", "background", "Backgrounds", "matchtype", "MatchTypes", "textures", "Textures",
        "files", "Files", "menupics", "MenuPictures", "entrance", "Entrances", "staff", "Staff", "show", "Shows",
        "scenes", "Scenes", "belt", "Belts"};
    private static final String[] CONTENT = {"files/", "textures/", "arena/", "superstar/", "attire/", "signs/",
        "backgrounds/", "media/", "matchtype/", "pictures/", "belt/", "scenes/", "staff/", "show/"};
    private static final String[] REFUSED = {".exe", ".dll", ".bat", ".cmd", ".ps1", ".vbs", ".js", ".lnk", ".scr", ".com",
        ".msi", ".xex", ".xexp", ".iso", ".so", ".apk", ".dex", ".jar", ".sh"};
    private static final long MAX_UNPACKED = 1L << 30;
    private static final String TEX = "textures:";

    private final File mods, root, textures, warning;
    private final Context context;
    final List<String> conflicts = new ArrayList<>();  // files left out by the last deploy, in words

    Mods(Context c) {
        mods = new File(GameFiles.appDir(c), "mods");
        root = new File(mods, ".svrmods");
        textures = new File(GameFiles.appDir(c), "textures");
        warning = new File(GameFiles.userData(c), "mods_warning.txt");
        context = c.getApplicationContext();
    }

    private static String lower(String s) { return s.toLowerCase(Locale.ROOT); }

    /** key=value lines, the last one wins. */
    static String value(String manifest, String key) {
        String found = "";
        for (String line : manifest.split("\r?\n"))
            if (line.startsWith(key + "=")) found = line.substring(key.length() + 1);
        return found;
    }

    static String folderId(String id) {
        String s = id.replaceAll("[^A-Za-z0-9_.-]", "_");
        return s.isEmpty() || s.equals(".") || s.equals("..") ? "mod" : s;
    }

    private static String readText(InputStream in) throws IOException {
        java.io.ByteArrayOutputStream b = new java.io.ByteArrayOutputStream();
        byte[] buf = new byte[8192];
        for (int n; (n = in.read(buf)) > 0 && b.size() < (1 << 20); ) b.write(buf, 0, n);
        return b.toString("UTF-8");
    }

    // ---- the list ----

    /** By kind then folder name: the order in which "the first one wins". */
    List<Mod> list() {
        List<Mod> out = new ArrayList<>();
        for (File kind : sorted(root))
            for (File d : kind.isDirectory() && !kind.getName().startsWith(".") ? sorted(kind) : new File[0]) {
                if (!d.isDirectory()) continue;
                String text = "";
                try (InputStream in = new FileInputStream(new File(d, "manifest.txt"))) {
                    text = readText(in);
                } catch (IOException ignored) {  // no manifest: shown by its folder name
                }
                Mod m = new Mod();
                m.dir = d;
                m.id = d.getName();
                m.name = value(text, "name").isEmpty() ? m.id : value(text, "name");
                m.author = value(text, "author");
                m.version = value(text, "version");
                m.type = value(text, "type");
                m.on = !new File(d, "disabled").exists();
                m.files = Math.max(0, count(d) - 1);
                out.add(m);
            }
        return out;
    }

    private static int count(File dir) {
        int n = 0;
        for (File f : sorted(dir)) n += f.isDirectory() ? count(f) : f.getName().equals("disabled") ? 0 : 1;
        return n;
    }

    /** Added superstars that are gone but kept by the game (a save may use them), said by it in mods_warning.txt; or "". */
    String packWarning() {
        try (BufferedReader r = new BufferedReader(new InputStreamReader(new FileInputStream(warning), "UTF-8"))) {
            for (String line; (line = r.readLine()) != null; ) if (line.startsWith("missing=")) return line.substring(8);
        } catch (IOException ignored) {
        }
        return "";
    }

    /** Puts the files of the mods in place again (a mod changed by hand, a cut copy) and finds the conflicts. */
    void check() throws IOException { if (root.isDirectory()) deploy(); }

    private static File[] sorted(File dir) {
        File[] f = dir.listFiles();
        if (f == null) return new File[0];
        Arrays.sort(f);
        return f;
    }

    // ---- actions ----

    /** Installs a .svrmod; returns its name. mine = a file the player picked (mods.h Install), else a downloaded one
     *  (untrusted, with more refusals: mods.h InstallDownloaded). */
    String install(File file, String fallbackId, boolean mine) throws IOException {
        File incoming = new File(root, ".incoming");
        GameFiles.deleteTree(incoming);
        try (ZipFile zip = new ZipFile(file)) {
            // Everything is checked by name before anything is written.
            String manifest = null;
            boolean content = false;
            List<ZipEntry> entries = new ArrayList<>();
            List<String> names = new ArrayList<>();
            for (Enumeration<? extends ZipEntry> it = zip.entries(); it.hasMoreElements(); ) {
                ZipEntry e = it.nextElement();
                String name = e.getName().replace('\\', '/'), low = lower(name);
                if (name.isEmpty() || name.endsWith("/")) continue;
                if (name.startsWith("/") || name.contains(":") || Arrays.asList(name.split("/", -1)).contains(".."))
                    throw new IOException("Refused: unsafe path in the mod (" + name + ").");
                for (String bad : REFUSED)
                    if (!mine && low.endsWith(bad)) throw new IOException("Refused: the mod holds a file that is not allowed (" + name + ").");
                if (low.equals("manifest.txt"))
                    try (InputStream in = zip.getInputStream(e)) { manifest = readText(in); }
                for (String c : CONTENT) content |= low.startsWith(c);
                entries.add(e);
                names.add(name);
            }
            if (manifest == null) throw new IOException("Not a mod: manifest.txt is missing.");
            if (!lower(value(manifest, "game")).equals("wwe12")) throw new IOException("This mod is not for WWE '12.");
            if (!mine && value(manifest, "private").equals("1"))
                throw new IOException("Refused: this mod was made from a game disc and is never shared.");
            String type = lower(value(manifest, "type")), kind = null;
            for (int i = 0; i < KINDS.length; i += 2) if (KINDS[i].equals(type)) kind = KINDS[i + 1];
            if (kind == null) throw new IOException("This version can't install mods of type \"" + type + "\".");
            if (!content) throw new IOException("This mod has no files for the game.");
            String id = folderId(value(manifest, "id").isEmpty() ? fallbackId : value(manifest, "id"));

            long need = 0;
            for (ZipEntry e : entries) need += Math.max(0, e.getSize());
            if (need * 2 > mods.getParentFile().getUsableSpace())  // (unpacked, then copied in place)
                throw new IOException("Not enough free space: " + GameFiles.formatSize(need * 2) + " needed.");

            // Unpacked beside, then swapped in: a cut install never leaves half a mod.
            long total = 0;
            byte[] buf = new byte[1 << 16];
            for (int i = 0; i < entries.size(); i++) {
                File to = new File(incoming, names.get(i));
                to.getParentFile().mkdirs();
                try (InputStream in = zip.getInputStream(entries.get(i)); OutputStream out = new FileOutputStream(to)) {
                    for (int n; (n = in.read(buf)) > 0; ) {
                        total += n;
                        if (!mine && total > MAX_UNPACKED) throw new IOException("Refused: the mod unpacks to more than 1 GB.");
                        out.write(buf, 0, n);
                    }
                }
            }
            File dest = new File(new File(root, kind), id);
            boolean off = new File(dest, "disabled").exists();  // the same mod again: replaced, still off if it was
            GameFiles.deleteTree(dest);
            dest.getParentFile().mkdirs();
            if (!incoming.renameTo(dest)) throw new IOException("Cannot write " + dest.getName() + ".");
            if (off) new FileOutputStream(new File(dest, "disabled")).close();
            deploy();
            String name = value(manifest, "name");
            return name.isEmpty() ? id : name;
        } finally {
            GameFiles.deleteTree(incoming);
        }
    }

    void setOn(Mod m, boolean on) throws IOException {
        File f = new File(m.dir, "disabled");
        if (on) f.delete();
        else new FileOutputStream(f).close();
        deploy();
    }

    void remove(Mod m) throws IOException {
        boolean gone = GameFiles.deleteTree(m.dir);
        deploy();
        if (!gone) throw new IOException("Could not remove every file of " + m.name + ".");
    }

    // ---- the files of the mods that are on ----

    private File target(String rel) {
        return rel.startsWith(TEX) ? new File(textures, rel.substring(TEX.length())) : new File(mods, rel);
    }

    private void walk(File dir, String prefix, Mod m, Map<String, Placed> want) {
        for (File f : sorted(dir)) {
            String rel = prefix + f.getName();
            if (f.isDirectory()) {
                if (!lower(rel).equals(".svrmods")) walk(f, rel + "/", m, want);
            } else if (!want.containsKey(lower(rel))) {
                Placed p = new Placed();
                p.rel = rel;
                p.mod = m.id;
                p.size = f.length();
                p.source = f;
                want.put(lower(rel), p);
            } else {
                conflicts.add(rel + ": left out, the mod " + want.get(lower(rel)).mod + " already gives it.");
            }
        }
    }

    private Map<String, Placed> readDeployed() throws IOException {
        Map<String, Placed> deployed = new TreeMap<>();
        File record = new File(root, "deployed.txt");
        if (record.isFile())
            try (BufferedReader r = new BufferedReader(new InputStreamReader(new FileInputStream(record), "UTF-8"))) {
                for (String line; (line = r.readLine()) != null; ) {
                    String[] f = line.split("\t");
                    if (f.length != 3 || !f[2].matches("\\d{1,18}")) continue;
                    Placed p = new Placed();
                    p.rel = f[0];
                    p.mod = f[1];
                    p.size = Long.parseLong(f[2]);
                    deployed.put(lower(p.rel), p);
                }
            }
        return deployed;
    }

    private void deploy() throws IOException {
        conflicts.clear();
        Map<String, Placed> deployed = readDeployed(), want = new TreeMap<>();
        File record = new File(root, "deployed.txt");
        for (Mod m : list())
            if (m.on) {
                walk(new File(m.dir, "files"), "", m, want);
                walk(new File(m.dir, "textures"), TEX + m.id + "/", m, want);
            }
        // Out: what the launcher put there and is no longer wanted, only if it is still the same file.
        for (String key : new ArrayList<>(deployed.keySet())) {
            Placed d = deployed.get(key), w = want.get(key);
            if (w != null && w.mod.equals(d.mod)) continue;
            File t = target(d.rel);
            if (t.isFile() && t.length() == d.size) t.delete();
            deployed.remove(key);
        }
        // In: what is missing. (Copies: Android's shared storage has no hard links.)
        IOException failed = null;
        for (Map.Entry<String, Placed> x : want.entrySet()) {
            Placed w = x.getValue(), d = deployed.get(x.getKey());
            File t = target(w.rel);
            if (d == null && t.exists()) {  // the player's own file: never replaced
                conflicts.add(w.rel + ": left out, a file you put there yourself is already there.");
                continue;
            }
            if (d != null && t.isFile() && t.length() == w.size && t.lastModified() >= w.source.lastModified()) continue;
            t.getParentFile().mkdirs();
            try (InputStream in = new FileInputStream(w.source); OutputStream out = new FileOutputStream(t)) {
                byte[] buf = new byte[1 << 16];
                for (int n; (n = in.read(buf)) > 0; ) out.write(buf, 0, n);
                deployed.put(x.getKey(), w);
            } catch (IOException e) {
                t.delete();
                deployed.remove(x.getKey());
                failed = e;
            }
        }
        root.mkdirs();
        try (OutputStream out = new FileOutputStream(record)) {
            for (Placed p : deployed.values()) out.write((p.rel + "\t" + p.mod + "\t" + p.size + "\n").getBytes("UTF-8"));
        }
        if (failed != null) throw new IOException("Some files of the mods could not be copied: " + failed.getMessage());
    }

    // ---- the player's own files: textures and files of the disc, without a mod -----------------------------------
    // (On PC they are dropped into the "textures" and "mods" folders; Android hides those folders, so they come in here.)

    static final String PICTURE = "(.*_)?[0-9a-fA-F]{16}\\.(png|dds)";  // wwe12_texture_packs.h: the name ends with the hash

    /** The player's own files of a folder, as paths from it: not the ones the launcher put there for a mod. */
    List<String> own(boolean pictures) {
        List<String> out = new ArrayList<>();
        try {
            own(pictures ? textures : mods, "", pictures ? TEX : "", readDeployed(), out);
        } catch (IOException ignored) {
        }
        return out;
    }

    private static void own(File dir, String prefix, String key, Map<String, Placed> deployed, List<String> out) {
        for (File f : sorted(dir)) {
            String rel = prefix + f.getName();
            if (f.isDirectory()) {
                if (!rel.equals(".svrmods")) own(f, rel + "/", key, deployed, out);
            } else if (!rel.equals("HOW_TO_USE_MODS.txt") && !deployed.containsKey(lower(key + rel))) {
                out.add(rel);
            }
        }
    }

    void removeOwn(boolean pictures, String rel) throws IOException {
        File dir = pictures ? textures : mods, f = new File(dir, rel);
        if (!f.delete()) throw new IOException("Could not remove " + rel + ".");
        for (File p = f.getParentFile(); p != null && !p.equals(dir) && p.delete(); p = p.getParentFile()) { }  // empty folders
        check();  // a mod may give this file
    }

    /** Pictures (.png / .dds, or .zip files of them) or files of the game (.zip files with the disc's folders). */
    String addOwn(List<android.net.Uri> uris, boolean pictures) throws IOException {
        Map<String, Placed> deployed = readDeployed();
        int[] count = new int[2];  // added, refused
        String first = "";
        File temp = new File(context.getCacheDir(), "own_files.tmp");
        try {
            for (android.net.Uri uri : uris) {
                String name = GameFiles.displayName(context, uri);
                if (name == null) name = "file";
                GameFiles.copy(context, uri, temp, t -> { }, name);
                boolean zip;
                try (InputStream in = new FileInputStream(temp)) { zip = in.read() == 'P' && in.read() == 'K'; }
                if (!zip) {
                    try (InputStream in = new FileInputStream(temp)) {
                        first = add(name, in, pictures, deployed, count, first);
                    }
                    continue;
                }
                try (ZipFile z = new ZipFile(temp)) {
                    if (!pictures && z.getEntry("manifest.txt") != null)
                        throw new IOException(name + " is a mod: use INSTALL A MOD FILE.");
                    for (Enumeration<? extends ZipEntry> it = z.entries(); it.hasMoreElements(); ) {
                        ZipEntry e = it.nextElement();
                        if (e.isDirectory()) continue;
                        try (InputStream in = z.getInputStream(e)) {
                            first = add(e.getName().replace('\\', '/'), in, pictures, deployed, count, first);
                        }
                    }
                }
            }
        } finally {
            temp.delete();
        }
        if (count[0] == 0)
            throw new IOException("Nothing added. " + (pictures ? "A picture's name must end with the texture's number, as in the dump: "
                    + "..._0123456789abcdef.png or .dds." : "The .zip must hold the disc's folders (pac/..., movies/...).")
                    + (first.isEmpty() ? "" : " Refused: " + first));
        return "Added " + count[0] + " file(s)" + (count[1] > 0 ? ", refused " + count[1] + " (first: " + first + ")" : "")
                + ". In the game at its next start.";
    }

    private String add(String name, InputStream in, boolean pictures, Map<String, Placed> deployed, int[] count, String first)
            throws IOException {
        String rel = name;
        if (pictures) rel = rel.substring(rel.lastIndexOf('/') + 1);
        else if (lower(rel).startsWith("mods/")) rel = rel.substring(5);
        String low = lower(rel);
        boolean ok = pictures ? rel.matches(PICTURE)
                : rel.contains("/") && !rel.startsWith("/") && !rel.contains(":") && !low.startsWith(".svrmods/")
                        && !Arrays.asList(rel.split("/", -1)).contains("..");
        for (String bad : REFUSED) ok &= !low.endsWith(bad);
        if (ok && !deployed.containsKey((pictures ? TEX : "") + low)) {
            File to = new File(pictures ? textures : mods, rel);
            to.getParentFile().mkdirs();
            try (OutputStream out = new FileOutputStream(to)) {
                byte[] buf = new byte[1 << 16];
                for (int n; (n = in.read(buf)) > 0; ) out.write(buf, 0, n);
            } catch (IOException e) {
                to.delete();
                throw e;
            }
            count[0]++;
            return first;
        }
        count[1]++;
        return first.isEmpty() ? name : first;
    }

    // ---- the textures the game saved (wwe12_texture_dump) ----

    private File dumps() { return new File(mods.getParentFile(), "texture_dumps"); }

    int dumped() { return count(dumps()); }

    void clearDumps() { GameFiles.deleteTree(dumps()); }

    String exportDumps(android.net.Uri to) throws IOException {
        int n = 0;
        try (OutputStream raw = context.getContentResolver().openOutputStream(to)) {
            if (raw == null) throw new IOException("Cannot write there.");
            java.util.zip.ZipOutputStream out = new java.util.zip.ZipOutputStream(new java.io.BufferedOutputStream(raw));
            out.setLevel(1);  // (PNGs are compressed already)
            byte[] buf = new byte[1 << 16];
            for (File f : sorted(dumps())) {
                if (!f.isFile()) continue;
                out.putNextEntry(new ZipEntry(f.getName()));
                try (InputStream in = new FileInputStream(f)) {
                    for (int k; (k = in.read(buf)) > 0; ) out.write(buf, 0, k);
                }
                out.closeEntry();
                n++;
            }
            out.finish();
            out.flush();
        }
        return "Saved " + n + " texture(s) in the .zip.";
    }
}
