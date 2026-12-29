package dev.nxnative.android;

import java.util.List;

public final class EldenHandheldJvmTest {
    private static void check(boolean ok) {
        if (!ok) throw new AssertionError();
    }

    public static void main(String[] args) {
        // Docked is the default and changes nothing about the start; so does a height no longer offered
        check(EldenHandheld.index(0) == 0 && EldenHandheld.index(900) == 0 && EldenHandheld.index(-1) == 0);
        check(EldenHandheld.env(0).isEmpty() && EldenHandheld.env(900).isEmpty());
        for (int i = 1; i < EldenHandheld.HEIGHTS.length; i++) {
            int h = EldenHandheld.HEIGHTS[i];
            check(EldenHandheld.index(h) == i);
            check(EldenHandheld.env(h).equals(List.of("DM_OPMODE=0", "DM_ER_HANDHELD=" + h)));
        }
        check(List.of(EldenHandheld.labels("Docked", "Handheld")).equals(
            List.of("Docked", "Handheld · 1536 × 864", "Handheld · 1280 × 720", "Handheld · 960 × 540")));

        // 40 and 45 fps want 120 Hz, the limits 60 Hz shows evenly do not; handheld mode does with any limit and without one
        check(EvenPace.fast(40, false) && EvenPace.fast(45, false) && EvenPace.fast(40, true));
        check(!EvenPace.fast(0, false) && !EvenPace.fast(60, false) && !EvenPace.fast(30, false) && !EvenPace.fast(20, false));
        check(EvenPace.fast(0, true) && EvenPace.fast(60, true) && EvenPace.fast(30, true) && EvenPace.fast(20, true));
        check(EvenPace.above30(40) && EvenPace.above30(45) && !EvenPace.above30(30) && !EvenPace.above30(20) && !EvenPace.above30(0) && !EvenPace.above30(60));   // 60 stays the switch's own business
        // The AYN Thor's main screen: the 120 Hz mode at 60 Hz and at 120 Hz. A screen without one, or with it only at another size: none
        int[][] thor = {{1, 1080, 1920}, {2, 1080, 1920}};
        check(EvenPace.mode(thor, new float[] {60.000004f, 120.00001f}, 1) == 2 && EvenPace.mode(thor, new float[] {60.000004f, 120.00001f}, 2) == 2);
        check(EvenPace.mode(new int[][] {{1, 1080, 1240}}, new float[] {60}, 1) == 0);
        check(EvenPace.mode(new int[][] {{1, 1080, 2400}, {2, 1440, 3200}}, new float[] {60, 120}, 1) == 0);
        check(EvenPace.mode(new int[][] {{1, 1080, 2400}, {2, 1080, 2400}, {3, 1080, 2400}}, new float[] {60, 90, 144}, 1) == 0);
        check(EvenPace.mode(thor, new float[] {60, 120}, 9) == 0 && EvenPace.mode(new int[0][], new float[0], 1) == 0);
        System.out.println("ok");
    }
}
