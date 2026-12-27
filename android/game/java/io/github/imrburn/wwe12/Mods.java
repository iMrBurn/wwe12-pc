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

    private final File mods, root, textures;

    Mods(Context c) {
        mods = new File(GameFiles.appDir(c), "mods");
        root = new File(mods, ".svrmods");
        textures = new File(GameFiles.appDir(c), "textures");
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
                out.add(m);
            }
        return out;
    }

    private static File[] sorted(File dir) {
        File[] f = dir.listFiles();
        if (f == null) return new File[0];
        Arrays.sort(f);
        return f;
    }

    // ---- actions ----

    /** Installs a downloaded .svrmod (untrusted: mods.h InstallDownloaded); returns its name. */
    String install(File file, String fallbackId) throws IOException {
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
                    if (low.endsWith(bad)) throw new IOException("Refused: the mod holds a file that is not allowed (" + name + ").");
                if (low.equals("manifest.txt"))
                    try (InputStream in = zip.getInputStream(e)) { manifest = readText(in); }
                for (String c : CONTENT) content |= low.startsWith(c);
                entries.add(e);
                names.add(name);
            }
            if (manifest == null) throw new IOException("Not a mod: manifest.txt is missing.");
            if (!lower(value(manifest, "game")).equals("wwe12")) throw new IOException("This mod is not for WWE '12.");
            if (value(manifest, "private").equals("1"))
                throw new IOException("Refused: this mod was made from a game disc and is never shared.");
            String type = lower(value(manifest, "type")), kind = null;
            for (int i = 0; i < KINDS.length; i += 2) if (KINDS[i].equals(type)) kind = KINDS[i + 1];
            if (kind == null) throw new IOException("This version can't install mods of type \"" + type + "\".");
            if (!content) throw new IOException("This mod has no files for the game.");
            String id = folderId(value(manifest, "id").isEmpty() ? fallbackId : value(manifest, "id"));

            // Unpacked beside, then swapped in: a cut install never leaves half a mod.
            long total = 0;
            byte[] buf = new byte[1 << 16];
            for (int i = 0; i < entries.size(); i++) {
                File to = new File(incoming, names.get(i));
                to.getParentFile().mkdirs();
                try (InputStream in = zip.getInputStream(entries.get(i)); OutputStream out = new FileOutputStream(to)) {
                    for (int n; (n = in.read(buf)) > 0; ) {
                        total += n;
                        if (total > MAX_UNPACKED) throw new IOException("Refused: the mod unpacks to more than 1 GB.");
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

    private static void walk(File dir, String prefix, Mod m, Map<String, Placed> want) {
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
            }
        }
    }

    private void deploy() throws IOException {
        Map<String, Placed> deployed = new TreeMap<>(), want = new TreeMap<>();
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
            if (d == null && t.exists()) continue;  // the player's own file: never replaced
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
}
