package dev.nxnative.android;

import java.io.BufferedInputStream;
import java.io.File;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.nio.file.Files;
import java.nio.file.StandardCopyOption;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Collections;
import java.util.List;
import java.util.Locale;
import java.util.Set;
import java.util.zip.ZipEntry;
import java.util.zip.ZipInputStream;

/**
 * Data mods for a game whose profile has the mods key (game.tsv): folders of replacement files laid over the game's RomFS by the host (DM_ROMFS_OVERLAY, a colon list:
 * the first folder that has a file wins, then the dump). Each mod is a folder of the player's own, &lt;files&gt;/mods/&lt;title ID&gt;/&lt;name&gt;/, made from a .zip
 * ({@link #importZip}); the dump and the save are never touched. No Android classes: ModsJvmTest runs it on the JVM.
 * <ul>
 * <li>A mod that is a rules.txt alone and has the name of one already here (the name in the file) is a newer version of it, and takes its place.</li>
 * <li>A zip is laid out as the game's RomFS. With the game's own file list at hand ({@link ModFit}) the folder in it that holds the game's top folders is the mod's root,
 *     what lies beside it is left out, and names get the game's spelling. Without one, an outer folder (the zip's own name, a version such as 2.0.1, or "romfs") is
 *     dropped and a zip with several top-level entries is taken as it is.</li>
 * <li>A mod may be rules for the game's own values alone, or have them beside its files: a rules.txt at its top ({@link ModFit#RULES}), which the host applies in the game's memory.</li>
 * <li>Entries are written only inside the mod's folder (a path with "..", an absolute path or a drive is refused), at most {@link #MAX_FILES} files and {@link #MAX_BYTES} bytes.</li>
 * <li>A mod the player turned off stays on disk and out of the overlay; the order is by name.</li>
 * <li>A start with a mod on plays a save of its own ({@link #saveFolder}), made from the player's at the first such start (GameActivity.modSave): what a mod does to a save
 *     never reaches the player's own.</li>
 * </ul>
 */
final class Mods {
    private Mods() {}

    static final int MAX_FILES = 200_000;
    static final long MAX_BYTES = 6L << 30;

    /** The game's mods folder in the app's own storage */
    static File root(File filesDir, String titleId) { return new File(new File(filesDir, "mods"), titleId); }

    /** A mod's folder name from a file name: no extension, no path or list separators (the overlay is a ':' list), never empty, never hidden */
    static String safeName(String fileName) {
        String n = fileName == null ? "" : fileName;
        n = n.substring(n.lastIndexOf('/') + 1);
        if (n.toLowerCase(Locale.ROOT).endsWith(".zip")) n = n.substring(0, n.length() - 4);
        n = n.replaceAll("[^A-Za-z0-9 ._()+\\-]", "_").trim();
        while (n.startsWith(".")) n = n.substring(1);
        if (n.length() > 60) n = n.substring(0, 60).trim();
        return n.isEmpty() ? "mod" : n;
    }

    /** The mods on disk, by name (a hidden or temporary folder is not one) */
    static List<File> list(File root) {
        File[] fs = root.listFiles(f -> f.isDirectory() && !f.getName().startsWith("."));
        if (fs == null) return Collections.emptyList();
        Arrays.sort(fs, (a, b) -> a.getName().compareToIgnoreCase(b.getName()));
        return Arrays.asList(fs);
    }

    /** The overlay's folders: the mods that are not turned off, in order; "" when none */
    static String overlay(File root, Set<String> off) {
        StringBuilder out = new StringBuilder();
        for (File f : list(root)) {
            if (off.contains(f.getName())) continue;
            if (out.length() > 0) out.append(':');
            out.append(f.getPath());
        }
        return out.toString();
    }

    /** A DM_ROMFS_OVERLAY line with the mods' folders after those already in the env (the Resolution choice's), or a line of their own; env is changed */
    static void addTo(List<String> env, String mods) {
        if (mods.isEmpty()) return;
        String key = "DM_ROMFS_OVERLAY=";
        for (int i = env.size() - 1; i >= 0; i--)
            if (env.get(i).startsWith(key)) { env.set(i, env.get(i) + ":" + mods); return; }
        env.add(key + mods);
    }

    /** How many mods are on */
    static int on(File root, Set<String> off) {
        int n = 0;
        for (File f : list(root)) if (!off.contains(f.getName())) n++;
        return n;
    }

    /** The save a start with a mod on plays: a folder beside the app's own save of the game, with its device save and its other users' beside it as they are beside that one */
    static File saveFolder(File appSave) { return new File(appSave.getPath() + "-mods"); }

    /**
     * Sets a mods' save aside under the same name with the time after it, with the folders beside it that belong to it, so the next start with a mod on makes a new copy of the
     * player's save. Nothing is deleted. The caller holds the save's lock. The new names, main save first; IOException when one cannot be moved (those before it are moved back)
     */
    static List<File> setAside(File modSave, String stamp) throws IOException {
        List<File[]> done = new ArrayList<>();
        File[] all = modSave.getAbsoluteFile().getParentFile().listFiles(f -> f.isDirectory() && (f.getName().equals(modSave.getName()) || f.getName().startsWith(modSave.getName() + "_")));
        if (all != null) Arrays.sort(all);
        for (File f : all == null ? new File[0] : all) {
            File to = new File(f.getParentFile(), modSave.getName() + "." + stamp + f.getName().substring(modSave.getName().length()));
            if (to.exists() || !f.renameTo(to)) {
                for (File[] d : done) d[1].renameTo(d[0]);
                throw new IOException("cannot move " + f + " to " + to);
            }
            done.add(new File[] {f, to});
        }
        List<File> out = new ArrayList<>();
        for (File[] d : done) out.add(d[1]);
        return out;
    }

    /** The result of an import */
    static final class Imported {
        final File dir;
        final int files, left, programs;   // the files kept; those of the zip left out (a loader's, notes, another folder's); how many of these only a PC runs
        final ModFit.Fit fit;              // against the game's own files; null when those are not known
        final boolean update;              // it took the place of an older version of itself
        Imported(File dir, int files, int left, int programs, ModFit.Fit fit, boolean update) { this.dir = dir; this.files = files; this.left = left; this.programs = programs; this.fit = fit; this.update = update; }
    }

    /** Whether a single top-level folder is only a wrapper: the zip's own name, a version number, or "romfs" */
    private static boolean wrapper(String dir, String zipBase) {
        return dir.equalsIgnoreCase("romfs") || dir.matches("[0-9][0-9.]*") || dir.equalsIgnoreCase(zipBase);
    }

    /** The mod of rules alone whose file has the same name in it as this one: another version of the same mod. null when there is none */
    private static File sameRules(File root, File rules) {
        String name = ModFit.rulesName(rules);
        if (!name.isEmpty()) for (File m : list(root)) {
            File[] in = m.listFiles();
            if (in != null && in.length == 1 && in[0].getName().equals(ModFit.RULES) && ModFit.rulesName(in[0]).equalsIgnoreCase(name)) return m;
        }
        return null;
    }

    /** Extract a zip into root/<name> (a name already taken gets " 2", " 3" …; a newer version of rules alone replaces the older one, on or off as that is); nothing stays behind when it fails. game: the game's own files, null when they cannot be read */
    static Imported importZip(InputStream in, File root, String fileName, ModFit.Tree game) throws IOException {
        String base = safeName(fileName);
        if (!root.isDirectory() && !root.mkdirs()) throw new IOException("the mods folder cannot be made");
        File tmp = new File(root, ".import-" + System.nanoTime());
        if (!tmp.mkdir()) throw new IOException("the mods folder cannot be written");
        try {
            BufferedInputStream b = new BufferedInputStream(in);
            b.mark(8);
            if (b.read() != 'P' || b.read() != 'K') throw new IOException("it is not a .zip (unpack a .rar or .7z and pack its files as a .zip)");
            b.reset();
            int files = extract(b, tmp);
            if (files == 0) throw new IOException("the zip has no files");
            File top = tmp;
            String under = "";   // the folder of the game the mod belongs in
            int programs = 0;
            ModFit.Fit fit = null;
            if (game != null) {
                programs = ModFit.programs(tmp);
                game = ModFit.withRules(game);
                ModFit.Place p = ModFit.place(tmp, game);
                if (p == null) throw new IOException("none of its folders or files is one of this game's");
                top = p.root;
                under = p.in;
                fit = ModFit.fit(p, game);
                if (fit.replaced == 0 && !fit.rules) throw new IOException(fit.extra == 0 ? "it has no files for this game" : "none of its files replaces one of this game's (" + fit.extras.get(0) + ")");
            } else for (int i = 0; i < 4; i++) {
                File[] kids = top.listFiles(f -> !f.getName().equals("__MACOSX") && !f.getName().equals(".DS_Store"));
                if (kids != null && kids.length == 1 && kids[0].isDirectory() && wrapper(kids[0].getName(), base)) top = kids[0]; else break;
            }
            File old = fit != null && fit.rules && fit.replaced + fit.extra == 0 ? sameRules(root, new File(top, ModFit.RULES)) : null;
            if (old != null) {
                Files.move(new File(top, ModFit.RULES).toPath(), new File(old, ModFit.RULES).toPath(), StandardCopyOption.REPLACE_EXISTING);
                return new Imported(old, 1, files - 1, programs, fit, true);
            }
            String name = base;
            for (int n = 2; new File(root, name).exists(); n++) name = base + " " + n;
            File dest = new File(root, name), at = under.isEmpty() ? dest : new File(dest, under);
            if (!under.isEmpty() && !at.getParentFile().mkdirs() || !top.renameTo(at)) throw new IOException("the mod cannot be placed");
            int kept = fit == null ? files : fit.replaced + fit.extra + (fit.rules ? 1 : 0);
            return new Imported(dest, kept, files - kept, programs, fit, false);
        } finally {
            deleteTree(tmp);
        }
    }

    private static int extract(InputStream in, File dir) throws IOException {
        int files = 0;
        long bytes = 0;
        byte[] buf = new byte[1 << 16];
        String canon = dir.getCanonicalPath() + File.separator;
        try (ZipInputStream z = new ZipInputStream(in)) {
            for (ZipEntry e; (e = z.getNextEntry()) != null; ) {
                String n = e.getName().replace('\\', '/');
                if (n.startsWith("__MACOSX/") || n.endsWith(".DS_Store")) continue;
                if (n.startsWith("/") || n.matches("^[A-Za-z]:.*")) throw new IOException("a path outside the mod: " + e.getName());
                File out = new File(dir, n);
                if (!out.getCanonicalPath().startsWith(canon)) throw new IOException("a path outside the mod: " + e.getName());
                if (e.isDirectory()) { out.mkdirs(); continue; }
                if (++files > MAX_FILES) throw new IOException("more than " + MAX_FILES + " files");
                File parent = out.getParentFile();
                if (parent != null && !parent.isDirectory() && !parent.mkdirs()) throw new IOException("a folder cannot be made");
                try (OutputStream o = Files.newOutputStream(out.toPath())) {
                    for (int k; (k = z.read(buf)) > 0; ) {
                        bytes += k;
                        if (bytes > MAX_BYTES) throw new IOException("more than " + (MAX_BYTES >> 30) + " GB");
                        o.write(buf, 0, k);
                    }
                }
            }
        }
        return files;
    }

    /** Remove a mod's folder */
    static void remove(File root, String name) {
        if (name == null || name.isEmpty() || name.contains("/") || name.startsWith(".")) return;
        deleteTree(new File(root, name));
    }

    static void deleteTree(File f) {
        File[] kids = f.listFiles();
        if (kids != null) for (File k : kids) deleteTree(k);
        f.delete();
    }

    /** The names turned off, kept as one string in the settings: names never hold '\n' */
    static String encodeOff(Set<String> off) { return String.join("\n", new java.util.TreeSet<>(off)); }

    static Set<String> decodeOff(String s) {
        Set<String> out = new java.util.TreeSet<>();
        if (s != null) for (String p : s.split("\n")) if (!p.isEmpty()) out.add(p);
        return out;
    }

    /** The file count of a mod, for its row */
    static int countFiles(File dir) {
        int n = 0;
        File[] kids = dir.listFiles();
        if (kids != null) for (File k : kids) n += k.isDirectory() ? countFiles(k) : 1;
        return n;
    }

    static List<String> names(File root) {
        List<String> out = new ArrayList<>();
        for (File f : list(root)) out.add(f.getName());
        return out;
    }
}
