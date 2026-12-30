package dev.nxnative.android;

import java.io.BufferedReader;
import java.io.File;
import java.io.FileInputStream;
import java.io.IOException;
import java.io.InputStreamReader;
import java.nio.charset.StandardCharsets;
import java.util.ArrayDeque;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Deque;
import java.util.HashMap;
import java.util.List;
import java.util.Locale;
import java.util.Map;
import java.util.TreeMap;

/**
 * Fits an imported mod to the game whose files it replaces (Mods.importZip). A mod for a PC loader comes as "mod/" beside the loader, its settings and its .dll files, or as
 * one folder for each choice, and spells names its own way, while the host looks a file up by its exact path. So the game's own file list decides: the mod's root is the folder
 * that holds the most of the game's top folders and files, names are given the game's spelling, and what the game has no file for is counted, so the player knows before a
 * start. No Android classes: ModsJvmTest runs it on the JVM.
 */
final class ModFit {
    private ModFit() {}

    static final int DEPTH = 4, FOLDERS = 4000;

    /** The game's files (GameTree): the names in a folder of its RomFS ("" is the top) and whether each is a folder; null when there is no such folder */
    interface Tree { Map<String, Boolean> list(String folder) throws IOException; }

    /** A mod's own rules for the game's values (dm/host/rules.h): a text at the mod's top that the host reads. Only a file that starts as one is, so another mod's notes of that name are not */
    static final String RULES = "rules.txt";

    static boolean rules(File f) {
        try (BufferedReader r = new BufferedReader(new InputStreamReader(new FileInputStream(f), StandardCharsets.UTF_8))) {
            for (String l; (l = r.readLine()) != null; ) {
                l = l.replace("\uFEFF", "").replaceFirst("#.*", "").trim();
                if (!l.isEmpty()) return l.matches("rules +1");
            }
        } catch (IOException e) {
            return false;
        }
        return false;
    }

    /** The name a rules file gives its mod ("name = …", above the first [ ]), whatever the file or folder is called; "" without one */
    static String rulesName(File f) {
        try (BufferedReader r = new BufferedReader(new InputStreamReader(new FileInputStream(f), StandardCharsets.UTF_8))) {
            for (String l; (l = r.readLine()) != null; ) {
                l = l.replace("\uFEFF", "").replaceFirst("#.*", "").trim();
                if (l.startsWith("[")) break;
                if (l.matches("name\\s*=.*")) return l.substring(l.indexOf('=') + 1).trim();
            }
        } catch (IOException e) {
            return "";
        }
        return "";
    }

    /** The game's files with a mod's rules among them: with rules in it, a mod need not replace any file */
    static Tree withRules(Tree game) {
        return folder -> {
            Map<String, Boolean> names = game.list(folder);
            if (names == null || !folder.isEmpty()) return names;
            names = new HashMap<>(names);
            names.put(RULES, false);
            return names;
        };
    }

    /** What a mod's files are to the game */
    static final class Fit {
        boolean rules;                                  // it has rules for the game's values
        int replaced, extra;                            // files in place of one of the game's; files the game has none for
        final List<String> extras = new ArrayList<>();  // the first of those
    }

    private static Map<String, String> lower(Map<String, Boolean> names) {
        Map<String, String> m = new HashMap<>();
        for (String n : names.keySet()) m.put(n.toLowerCase(Locale.ROOT), n);
        return m;
    }

    private static File[] kids(File dir) {
        File[] l = dir.listFiles();
        if (l == null) return new File[0];
        Arrays.sort(l);
        return l;
    }

    /** Where a mod's files belong: its folder that holds them, and the game's folder they are laid over ("" the top) */
    static final class Place {
        final File root;
        final String in;
        private final int most;
        Place(File root, String in, int most) { this.root = root; this.in = in; this.most = most; }
    }

    /**
     * Where the mod under top belongs: the folder in it that holds the most of the game's top folders and files; or, when none holds any, of those one folder down (a game that
     * keeps its data in a folder, a mod packed from inside one). null when nothing fits
     */
    static Place place(File top, Tree game) throws IOException {
        Map<String, Boolean> names = game.list("");
        if (names == null || names.isEmpty()) return new Place(top, "", 0);
        Place best = root(top, "", names);
        if (best != null) return best;
        boolean twice = false;
        for (Map.Entry<String, Boolean> e : new TreeMap<>(names).entrySet()) {
            Map<String, Boolean> in = e.getValue() ? game.list(e.getKey()) : null;
            Place p = in == null ? null : root(top, e.getKey(), in);
            if (p == null) continue;
            if (best == null || p.most > best.most) { best = p; twice = false; } else if (p.most == best.most) twice = true;
        }
        return twice ? null : best;
    }

    /**
     * The folder under top (or top itself) that holds the most of these names, the highest of equals; null when none holds any. Two of them side by side that hold the same are
     * two versions of the mod, and laying both over the game is never meant: IOException names them
     */
    private static Place root(File top, String in, Map<String, Boolean> names) throws IOException {
        Map<String, String> known = lower(names);
        Deque<File> todo = new ArrayDeque<>();
        Map<File, Integer> depth = new HashMap<>();
        todo.add(top);
        depth.put(top, 0);
        File best = null, same = null;
        int most = 0, looked = 0;
        while (!todo.isEmpty() && looked++ < FOLDERS) {
            File d = todo.poll();
            int at = depth.get(d), n = 0;
            List<File> next = new ArrayList<>();
            for (File k : kids(d)) {
                String own = known.get(k.getName().toLowerCase(Locale.ROOT));
                if (own != null && names.get(own) == k.isDirectory() && (!own.equals(RULES) || rules(k))) n++;
                else if (k.isDirectory() && at < DEPTH) next.add(k);
            }
            if (n > most) { most = n; best = d; same = null; }
            else if (n > 0 && n == most && at == depth.get(best) && same == null) same = d;
            for (File k : next) { todo.add(k); depth.put(k, at + 1); }
        }
        if (same != null) throw new IOException("it holds more than one version of the mod (" + best.getName() + ", " + same.getName() + "): make a .zip of the one you want");
        return best == null ? null : new Place(best, in, most);
    }

    /** Files that only a PC runs: what they do, the mod does not do here */
    static boolean program(String name) { return name.toLowerCase(Locale.ROOT).matches(".*\\.(exe|dll|asi|bat|cmd|ps1)"); }

    /** Files that come with a mod and are no game data: a loader's settings, texts for the player */
    static boolean note(String name) { return name.toLowerCase(Locale.ROOT).matches(".*\\.(toml|ini|cfg|me3|txt|md|html?|url|lnk|pdf|rtf|docx?)"); }

    /**
     * Gives the files of a placed mod the game's spelling and counts them. A program or a note the game has no file for is removed: neither is ever read
     */
    static Fit fit(Place p, Tree game) throws IOException {
        Fit f = new Fit();
        fit(p.root, p.in, game, f);
        return f;
    }

    private static void fit(File dir, String path, Tree game, Fit f) throws IOException {
        Map<String, Boolean> names = game.list(path);
        Map<String, String> known = names == null ? new HashMap<>() : lower(names);
        for (File k : kids(dir)) {
            String n = k.getName(), own = known.get(n.toLowerCase(Locale.ROOT));
            boolean folder = k.isDirectory(), ours = own != null && names.get(own) == folder;
            if (ours && !own.equals(n)) {
                File to = new File(dir, own);
                if (!to.exists() && k.renameTo(to)) { k = to; n = own; } else ours = same(k, to);   // (storage that ignores case answers for both spellings)
            }
            String at = path.isEmpty() ? n : path + "/" + n;
            if (folder) { fit(k, at, ours ? game : none(), f); continue; }
            if (ours && at.equals(RULES)) { if (rules(k)) f.rules = true; else k.delete(); continue; }
            if (ours) { f.replaced++; continue; }
            if (program(n) || note(n)) { k.delete(); continue; }
            f.extra++;
            if (f.extras.size() < 5) f.extras.add(at);
        }
        if (kids(dir).length == 0) dir.delete();   // (nothing but notes in it)
    }

    private static Tree none() { return folder -> null; }

    /** How many programs a folder holds */
    static int programs(File dir) {
        int n = 0;
        for (File k : kids(dir)) n += k.isDirectory() ? programs(k) : program(k.getName()) ? 1 : 0;
        return n;
    }

    private static boolean same(File a, File b) throws IOException { return b.exists() && a.getCanonicalPath().equals(b.getCanonicalPath()); }
}
