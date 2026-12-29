package dev.nxnative.android;

import java.io.File;
import java.util.Arrays;
import java.util.Collections;
import java.util.Map;
import java.util.TreeMap;

/** GameTree (a game's own file list) on a RomFS folder and on the same files in a .nup, made and named by dm/tools/tests/test_android_mods.py. Prints "ok" or the failed checks. */
public final class GameTreeJvmTest {
    private static int fails;
    private static void check(boolean c, String m) { if (!c) { fails++; System.out.println("FAIL " + m); } }

    public static void main(String[] a) throws Exception {
        for (String romfs : a) {
            ModFit.Tree t = GameTree.of(romfs);
            Map<String, Boolean> top = new TreeMap<>(t.list(""));
            check(top.keySet().containsAll(Arrays.asList("msg", "regulation.bin")) && top.get("msg") && !top.get("regulation.bin"), "top of " + romfs + ": " + top);
            check(t.list("msg").equals(Collections.singletonMap("engus", true)), "a folder: " + t.list("msg"));
            check(t.list("msg/engus").equals(Collections.singletonMap("item.msgbnd.dcx", false)), "a folder in it: " + t.list("msg/engus"));
            check(t.list("nothing") == null && t.list("regulation.bin") == null, "no such folder");
        }
        boolean refused = false;
        try { GameTree.of(new File(a[a.length - 1]).getPath().replaceAll("\\.nup:.*", ".nup:update/7/romfs")).list(""); } catch (java.io.IOException e) { refused = true; }
        check(refused, "a package the .nup does not hold");
        System.out.println(fails == 0 ? "ok" : fails + " failures");
        System.exit(fails == 0 ? 0 : 1);
    }
}
