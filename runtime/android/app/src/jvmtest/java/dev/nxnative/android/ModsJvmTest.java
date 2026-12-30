package dev.nxnative.android;

import java.io.ByteArrayInputStream;
import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Collections;
import java.util.HashMap;
import java.util.List;
import java.util.Map;
import java.util.Set;
import java.util.TreeSet;
import java.util.zip.ZipEntry;
import java.util.zip.ZipOutputStream;

/** Mods (the data mods' folders and zip import) on the JVM, driven by dm/tools/tests/test_android_mods.py. Prints "ok" or the failed checks. */
public final class ModsJvmTest {
    private static int fails;
    private static void check(boolean c, String m) { if (!c) { fails++; System.out.println("FAIL " + m); } }

    private static byte[] zip(String... entries) throws IOException {
        ByteArrayOutputStream b = new ByteArrayOutputStream();
        try (ZipOutputStream z = new ZipOutputStream(b)) {
            for (String e : entries) {   // a file holds its own path, or what follows a tab
                String[] f = e.split("\t", 2);
                z.putNextEntry(new ZipEntry(f[0]));
                if (!e.endsWith("/")) z.write(f[f.length - 1].getBytes(StandardCharsets.UTF_8));
                z.closeEntry();
            }
        }
        return b.toByteArray();
    }

    /** A game's files as ModFit asks for them; a folder ends in '/' */
    private static ModFit.Tree game(String... paths) {
        return folder -> {
            Map<String, Boolean> m = new HashMap<>();
            String at = folder.isEmpty() ? "" : folder + "/";
            for (String p : paths) if (p.startsWith(at) && p.length() > at.length()) {
                String rest = p.substring(at.length());
                int s = rest.indexOf('/');
                m.merge(s < 0 ? rest : rest.substring(0, s), s >= 0, (x, y) -> x || y);
            }
            return m.isEmpty() ? null : m;
        };
    }
    private static String refused(ModFit.Tree game, File root, String... entries) throws IOException {
        int before = Mods.list(root).size();
        try { Mods.importZip(new ByteArrayInputStream(zip(entries)), root, "No.zip", game); } catch (IOException e) { check(Mods.list(root).size() == before && root.list((d, n) -> n.startsWith(".")).length == 0, "nothing left of a refused mod"); return e.getMessage(); }
        return "";
    }

    /** An import with the game's own file list: the folder a PC loader's mod keeps its files in, the game's spelling, what is no use here */
    private static void fitted(File tmp) throws IOException {
        File root = Mods.root(tmp, "0400F5802371E000");
        ModFit.Tree er = game("regulation.bin", "msg/engus/item.msgbnd.dcx", "msg/engus/menu.msgbnd.dcx", "chr/c0000.chrbnd.dcx", "event/common.emevd.dcx", "version.txt");
        Mods.Imported r = Mods.importZip(new ByteArrayInputStream(zip("Loader 2/config.toml", "Loader 2/loader.exe", "Loader 2/mod/Regulation.bin", "Loader 2/mod/msg/ENGUS/item.msgbnd.dcx", "Loader 2/mod/readme.txt",
                "Loader 2/mod/chr/c9999.chrbnd.dcx", "Loader 2/mod/extra.dll", "Loader 2/mod/docs/how.md", "Loader 2/launch.bat")), root, "Big Mod.zip", er);
        check(r.dir.getName().equals("Big Mod") && new File(r.dir, "regulation.bin").isFile() && new File(r.dir, "msg/engus/item.msgbnd.dcx").isFile() && new File(r.dir, "chr/c9999.chrbnd.dcx").isFile(), "the loader's mod folder is the root, names as the game spells them");
        check(Mods.countFiles(r.dir) == 3 && r.files == 3 && r.left == 6 && r.programs == 3 && !new File(r.dir, "docs").exists(), "a loader, its settings and notes are left out: " + r.files + " " + r.left + " " + r.programs);
        check(r.fit.replaced == 2 && r.fit.extra == 1 && r.fit.extras.equals(Collections.singletonList("chr/c9999.chrbnd.dcx")), "replaced and extra files");
        r = Mods.importZip(new ByteArrayInputStream(zip("msg/engus/item.msgbnd.dcx", "version.txt")), root, "Text.zip", er);
        check(r.fit.replaced == 2 && r.left == 0 && new File(r.dir, "version.txt").isFile(), "a flat mod; a text file the game has stays");
        r = Mods.importZip(new ByteArrayInputStream(zip("engus/menu.msgbnd.dcx")), root, "Inside.zip", er);
        check(new File(r.dir, "msg/engus/menu.msgbnd.dcx").isFile() && r.fit.replaced == 1, "a mod packed from inside a folder goes to its place");
        r = Mods.importZip(new ByteArrayInputStream(zip("mod/regulation.bin", "mod/msg/engus/item.msgbnd.dcx", "mod/event/common.emevd.dcx", "optional/no fog/regulation.bin")), root, "Main.zip", er);
        check(r.fit.replaced == 3 && r.left == 1, "the fullest folder wins over an option beside it");
        ModFit.Tree deep = game("Data/regulation.bin", "Data/msg/engus/item.msgbnd.dcx", "boot.txt");
        r = Mods.importZip(new ByteArrayInputStream(zip("mod/regulation.bin", "mod/msg/engus/item.msgbnd.dcx")), root, "Deep.zip", deep);
        check(new File(r.dir, "Data/regulation.bin").isFile() && r.fit.replaced == 2, "a game that keeps its data one folder down");
        check(refused(er, root, "A/regulation.bin", "B/regulation.bin").contains("more than one version of the mod (A, B)"), "two versions of a mod");
        check(refused(er, root, "scripts/x.lua", "readme.txt").contains("none of its folders or files"), "nothing of this game");
        check(refused(er, root, "chr/c1.chrbnd.dcx").contains("none of its files replaces one of this game's (chr/c1.chrbnd.dcx)"), "only files the game does not have");
        r = Mods.importZip(new ByteArrayInputStream(zip("Necromancer/rules.txt\t\uFEFF# ours\r\n\r\nrules 1\r\n[Magic 5030]\r\nmp = 3\r\n", "Necromancer/readme.txt")), root, "Necromancer.zip", er);
        check(r.fit.rules && r.fit.replaced == 0 && r.files == 1 && r.left == 1 && new File(r.dir, "rules.txt").isFile() && Mods.countFiles(r.dir) == 1, "rules alone are a mod");
        r = Mods.importZip(new ByteArrayInputStream(zip("rules.txt\trules 1\nname = First steps   # one\n[Magic 5030]\nmp = 3\n")), root, "First-steps.zip", er);
        check(!r.update && r.dir.getName().equals("First-steps"), "rules with a name");
        int mods = Mods.list(root).size();
        r = Mods.importZip(new ByteArrayInputStream(zip("rules.txt\trules 1\nname= first Steps\n[Magic 5030]\nmp = 15\n", "readme.txt")), root, "First-steps (1).zip", er);
        check(r.update && r.dir.getName().equals("First-steps") && r.files == 1 && r.left == 1 && Mods.list(root).size() == mods && get(new File(r.dir, "rules.txt")).contains("mp = 15"), "a newer version of the same rules takes the old one's place");
        r = Mods.importZip(new ByteArrayInputStream(zip("rules.txt\trules 1\n[Magic 5030]\nname = First steps\n")), root, "First-steps.zip", er);
        check(!r.update && r.dir.getName().equals("First-steps 2") && Mods.list(root).size() == mods + 1, "rules that say no name stay a mod of their own");
        r = Mods.importZip(new ByteArrayInputStream(zip("regulation.bin", "rules.txt\trules 1\nname = First steps\n")), root, "First-steps.zip", er);
        check(!r.update && r.dir.getName().equals("First-steps 3") && get(new File(root, "First-steps/rules.txt")).contains("mp = 15"), "so does a mod with files beside its rules");
        r = Mods.importZip(new ByteArrayInputStream(zip("mod/regulation.bin", "mod/RULES.txt\trules 1", "mod/chr/rules.txt\trules 1")), root, "Both.zip", er);
        check(r.fit.rules && r.fit.replaced == 1 && new File(r.dir, "rules.txt").isFile() && !new File(r.dir, "chr").exists(), "rules beside files, at the top only");
        r = Mods.importZip(new ByteArrayInputStream(zip("regulation.bin", "rules.txt\tBe nice to others")), root, "Notes.zip", er);
        check(!r.fit.rules && r.fit.replaced == 1 && !new File(r.dir, "rules.txt").exists(), "another file of that name is a note");
        check(refused(er, root, "rules.txt\trules 10").contains("none of its folders or files"), "rules of a form not known here");
        String rar = "";
        try { Mods.importZip(new ByteArrayInputStream("Rar!....".getBytes(StandardCharsets.UTF_8)), root, "x.rar", er); } catch (IOException e) { rar = e.getMessage(); }
        check(rar.contains("not a .zip"), "another archive: " + rar);
        check(EldenMods.media("c0000.chrbnd.dcx") && EldenMods.media("x.TPF") && EldenMods.media("a.wem") && !EldenMods.media("item.msgbnd.dcx") && !EldenMods.media("regulation.bin") && !EldenMods.media("a.emevd.dcx")
                && !EldenMods.media("c0000.anibnd.dcx"), "models, textures, effects and sounds");
        check(ModFit.program("A.DLL") && !ModFit.program("a.dcx") && ModFit.note("x.TOML") && !ModFit.note("x.bin"), "kinds of file");
    }

    /** The save of a start with a mod on, and setting it aside */
    private static void ownSave(File tmp) throws IOException {
        File save = new File(tmp, "saves/0400F5802371E000"), mod = Mods.saveFolder(save);
        check(mod.getName().equals("0400F5802371E000-mods") && mod.getParentFile().equals(save.getParentFile()), "beside the app's save");
        for (String f : new String[] {"", "_device", "_user_0123"}) { new File(save.getPath() + f).mkdirs(); new File(mod.getPath() + f).mkdirs(); Files.write(new File(mod.getPath() + f, "a").toPath(), new byte[] {1}); }
        Files.write(new File(mod.getPath() + ".lock").toPath(), new byte[0]);
        List<File> to = Mods.setAside(mod, "20270101-120000");
        check(to.size() == 3 && to.get(0).getName().equals("0400F5802371E000-mods.20270101-120000") && new File(to.get(0).getPath() + "_device/a").isFile() && new File(to.get(0).getPath() + "_user_0123/a").isFile(), "set aside: " + to);
        check(!mod.exists() && !new File(mod.getPath() + "_device").exists() && save.isDirectory() && new File(save.getPath() + "_device").isDirectory(), "the player's own save stays");
        check(Mods.setAside(mod, "20270101-120001").isEmpty(), "nothing to set aside");
        mod.mkdirs();
        boolean taken = false;
        try { Mods.setAside(mod, "20270101-120000"); } catch (IOException e) { taken = true; }
        check(taken && mod.isDirectory(), "never over one already there");
    }

    private static void put(File f, String text) throws IOException { f.getParentFile().mkdirs(); Files.write(f.toPath(), text.getBytes(StandardCharsets.UTF_8)); }
    private static String get(File f) throws IOException { return new String(Files.readAllBytes(f.toPath()), StandardCharsets.UTF_8); }

    /** What GameActivity.modSave does over several starts: the mods' save begins as the player's, goes its own way, and is never made again over what was played */
    private static void twoSaves(File tmp) throws IOException {
        File save = new File(tmp, "two/0400F5802371E000"), mod = Mods.saveFolder(save);
        check(!SaveMigrate.needed(save, mod), "no save yet: nothing to copy");
        put(new File(save, "ER0000"), "level 40");
        put(new File(save, "sub/options"), "loud");
        SaveStore.Manifest mine = SaveStore.scan(save);
        check(SaveMigrate.needed(save, mod), "the first start with a mod on");
        SaveMigrate.Result r = SaveMigrate.migrate(save, mod);
        check(r.state == SaveMigrate.State.COPIED && r.copied.files == 2 && mine.diff(SaveStore.scan(mod)) == null, "a copy of the player's save: " + r);
        put(new File(mod, "ER0000"), "level 41, a sword the game does not know");
        check(mine.diff(SaveStore.scan(save)) == null, "the player's save is not changed");
        put(new File(save, "ER0000"), "level 60");
        check(!SaveMigrate.needed(save, mod) && SaveMigrate.migrate(save, mod).state == SaveMigrate.State.APP_HAS_SAVE && get(new File(mod, "ER0000")).startsWith("level 41"), "what was played with mods stays");
        List<File> aside = Mods.setAside(mod, "20270102-090000");
        check(aside.size() == 1 && get(new File(aside.get(0), "ER0000")).startsWith("level 41") && SaveMigrate.needed(save, mod), "set aside, kept");
        check(SaveMigrate.migrate(save, mod).state == SaveMigrate.State.COPIED && get(new File(mod, "ER0000")).equals("level 60") && get(new File(save, "ER0000")).equals("level 60"), "and copied anew");
        try (SaveStore.Lock l = SaveStore.lock(save)) { check(SaveMigrate.migrate(save, new File(tmp, "two/other")).state == SaveMigrate.State.FAILED, "a save in use is not copied: the start lets go of it first"); }
    }

    public static void main(String[] args) throws Exception {
        File tmp = Files.createTempDirectory("mods").toFile();
        File root = Mods.root(tmp, "0400A3A01EE4C000");
        check(root.getPath().endsWith("mods/0400A3A01EE4C000"), "root path");
        check(Mods.list(root).isEmpty(), "no mods yet");

        check(Mods.safeName("My Mod v1.zip").equals("My Mod v1"), "name keeps spaces, drops .zip");
        check(Mods.safeName("a:b/../c.zip").equals("c"), "name drops the path");
        check(Mods.safeName("x:y.zip").equals("x_y"), "name replaces the list separator");
        check(Mods.safeName("...").equals("mod") && Mods.safeName(null).equals("mod") && Mods.safeName(".hidden.zip").equals("hidden"), "name never empty or hidden");

        // a flat zip is taken as it is; a wrapper folder named like the zip is dropped
        Mods.Imported a = Mods.importZip(new ByteArrayInputStream(zip("motor_asset_re/a.bin", "motor_asset_re/b/c.bin")), root, "Flat.zip", null);
        check(a.dir.getName().equals("Flat") && a.files == 2 && new File(a.dir, "motor_asset_re/a.bin").isFile(), "flat zip kept whole");
        Mods.Imported w = Mods.importZip(new ByteArrayInputStream(zip("Wrapped/", "Wrapped/x.bin", "Wrapped/y/z.bin")), root, "Wrapped.zip", null);
        check(new File(w.dir, "x.bin").isFile() && new File(w.dir, "y/z.bin").isFile() && !new File(w.dir, "Wrapped").exists(), "wrapper named like the zip dropped");
        Mods.Imported v = Mods.importZip(new ByteArrayInputStream(zip("2.0.1/romfs/p.bin", "2.0.1/romfs/q.bin")), root, "Vers.zip", null);
        check(new File(v.dir, "p.bin").isFile() && v.files == 2, "version and romfs wrappers dropped");
        Mods.Imported s = Mods.importZip(new ByteArrayInputStream(zip("data/only.bin")), root, "Single.zip", null);
        check(new File(s.dir, "data/only.bin").isFile(), "a single folder that is not a wrapper stays (the game's own folder)");
        Mods.Imported mac = Mods.importZip(new ByteArrayInputStream(zip("__MACOSX/._a", "m.bin", "dir/.DS_Store", "dir/n.bin")), root, "Mac.zip", null);
        check(mac.files == 2 && !new File(mac.dir, "__MACOSX").exists(), "macOS metadata skipped: " + mac.files);

        // the same name again gets a number
        Mods.Imported again = Mods.importZip(new ByteArrayInputStream(zip("k.bin")), root, "Flat.zip", null);
        check(again.dir.getName().equals("Flat 2"), "name taken: " + again.dir.getName());
        check(Mods.names(root).equals(Arrays.asList("Flat", "Flat 2", "Mac", "Single", "Vers", "Wrapped")), "list by name: " + Mods.names(root));
        check(new File(root.getPath()).list((d, n) -> n.startsWith(".")).length == 0, "no temporary folder left");

        // paths that leave the mod are refused and leave nothing behind
        for (String bad : new String[] {"../evil.bin", "a/../../evil.bin", "/abs.bin", "C:/win.bin", "a\\..\\..\\evil.bin"}) {
            int before = Mods.list(root).size();
            boolean refused = false;
            try { Mods.importZip(new ByteArrayInputStream(zip(bad)), root, "Bad.zip", null); } catch (IOException e) { refused = true; }
            check(refused && Mods.list(root).size() == before, "refused: " + bad);
        }
        check(!new File(root, "evil.bin").exists() && !new File(tmp, "evil.bin").exists() && !new File(tmp, "mods/evil.bin").exists(), "nothing written outside");
        boolean empty = false;
        try { Mods.importZip(new ByteArrayInputStream(zip("only/")), root, "Empty.zip", null); } catch (IOException e) { empty = true; }
        check(empty, "a zip with no files is refused");

        // the overlay: the mods that are on, in order, as a ':' list; added after the Resolution choice's
        Set<String> off = new TreeSet<>(Collections.singleton("Flat 2"));
        String ov = Mods.overlay(root, off);
        check(!ov.contains("Flat 2") && ov.startsWith(new File(root, "Flat").getPath() + ":" + new File(root, "Mac").getPath()), "overlay: " + ov);
        check(Mods.on(root, off) == 5 && Mods.on(root, new TreeSet<>()) == 6, "count on");
        List<String> env = new ArrayList<>(Arrays.asList("A=1", "DM_ROMFS_OVERLAY=/pack/scene_res/720p", "B=2"));
        Mods.addTo(env, ov);
        check(env.get(1).equals("DM_ROMFS_OVERLAY=/pack/scene_res/720p:" + ov) && env.size() == 3, "appended to the scene overlay");
        List<String> env2 = new ArrayList<>(Collections.singletonList("A=1"));
        Mods.addTo(env2, ov);
        check(env2.equals(Arrays.asList("A=1", "DM_ROMFS_OVERLAY=" + ov)), "own line");
        List<String> env3 = new ArrayList<>(Collections.singletonList("A=1"));
        Mods.addTo(env3, "");
        check(env3.size() == 1, "nothing to add");

        // off list round trip
        check(Mods.decodeOff(Mods.encodeOff(off)).equals(off) && Mods.decodeOff("").isEmpty() && Mods.decodeOff(null).isEmpty(), "off list");

        check(Mods.countFiles(w.dir) == 2, "countFiles");
        Mods.remove(root, "Wrapped");
        Mods.remove(root, "../Flat");
        Mods.remove(root, ".");
        check(!new File(root, "Wrapped").exists() && new File(root, "Flat").isDirectory(), "remove one mod only");

        fitted(tmp);
        ownSave(tmp);
        twoSaves(tmp);

        Mods.deleteTree(tmp);
        System.out.println(fails == 0 ? "ok" : fails + " failures");
        System.exit(fails == 0 ? 0 : 1);
    }
}
