package dev.nxnative.android;

import java.util.List;

/**
 * Elden Ring's console mode (Game settings › Picture): docked, as this app always ran it, or handheld with a 3D scene of the chosen height. The game draws its handheld
 * scene at 1536x864; the two smaller sizes are the loader's (loader.c elden_handheld). Menus and text stay at 1080p in all of them. After PRs #14 and #17 by s7oth.
 */
final class EldenHandheld {
    private EldenHandheld() {}

    /** The stored heights in the list's order; 0 = docked */
    static final int[] HEIGHTS = {0, 864, 720, 540};

    /** A stored height's place in the list; docked for a height that is not in it */
    static int index(int height) {
        for (int i = 1; i < HEIGHTS.length; i++) if (HEIGHTS[i] == height) return i;
        return 0;
    }

    static String[] labels(String docked, String handheld) {
        String[] labels = new String[HEIGHTS.length];
        labels[0] = docked;
        for (int i = 1; i < labels.length; i++) labels[i] = handheld + " · " + HEIGHTS[i] * 16 / 9 + " × " + HEIGHTS[i];
        return labels;
    }

    /** What the game is started with */
    static List<String> env(int height) {
        return index(height) == 0 ? List.of() : List.of("DM_OPMODE=0", "DM_ER_HANDHELD=" + height);
    }
}
