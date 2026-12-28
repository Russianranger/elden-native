package dev.nxnative.android;

/**
 * Which display mode shows a frame limit evenly (after PR #18 by s7oth). 60 Hz shows 40 fps as one and two refreshes in turn; 120 Hz shows it as three each time, 30 as four and
 * 60 as two. The AYN Thor's main screen has both modes. No Android types, so EvenPaceJvmTest runs it on the JVM.
 */
final class EvenPace {
    private EvenPace() {}

    /**
     * Whether to ask for 120 Hz. limit: the frame limit, 0 for 60 fps (Prefs.PACE_CAPS). handheld: Elden Ring's handheld mode, whose own frame times include 40 fps, so it is
     * better off there too unless a limit that 60 Hz shows evenly is set
     */
    static boolean fast(int limit, boolean handheld) {
        if (limit <= 0 || limit >= 60) return handheld;
        return 60 % limit != 0;
    }

    /** The display mode of the current size that runs at 120 Hz: its id, 0 without one. sizes: each mode's {id, width, height}; hz: its refresh rate; current: the id in use */
    static int mode(int[][] sizes, float[] hz, int current) {
        int[] now = null;
        for (int[] s : sizes) if (s[0] == current) now = s;
        for (int i = 0; now != null && i < sizes.length; i++)
            if (sizes[i][1] == now[1] && sizes[i][2] == now[2] && hz[i] >= 118 && hz[i] <= 124) return sizes[i][0];
        return 0;
    }
}
