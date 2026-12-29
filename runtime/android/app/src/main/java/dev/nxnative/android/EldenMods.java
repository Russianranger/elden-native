package dev.nxnative.android;

import java.io.File;
import java.util.Locale;

/**
 * What of an Elden Ring mod is made for the machine it was made on: models, textures, effects, shaders and sounds. Texts, item data, events and scripts are the same kind of
 * file on every machine; these hold the graphics and sound formats of one. The import says how many there are (ModsUi). No Android classes: ModsJvmTest runs it on the JVM.
 */
final class EldenMods {
    private EldenMods() {}

    static boolean media(String name) {
        return name.toLowerCase(Locale.ROOT).matches(".*\\.((tpf|texbnd|chrbnd|partsbnd|geombnd|objbnd|mapbnd|ffxbnd|shaderbnd|flver|mtdbnd|matbinbnd)(\\.dcx)?|tpfbhd|tpfbdt|dds|bnk|wem|bk2|usm)");
    }

    /** How many such files a mod's folder holds */
    static int media(File dir) {
        int n = 0;
        File[] kids = dir.listFiles();
        if (kids != null) for (File k : kids) n += k.isDirectory() ? media(k) : media(k.getName()) ? 1 : 0;
        return n;
    }
}
