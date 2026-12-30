// coreplace.h: which cores the game's main thread, the replay and the others get on processors of different kinds, and what of a thread's line in /proc is read
#include "../coreplace.h"
#include <assert.h>
#include <stdio.h>

static cp_cores c;
static int split(int n, ...) { long k[CP_CPUS] = {0}; __builtin_va_list a; __builtin_va_start(a, n); for (int i = 0; i < n; i++) k[i] = __builtin_va_arg(a, int) * 1000l; __builtin_va_end(a); return cp_split(k, n, &c); }

int main(void) {
    // Snapdragon 8 Gen 2 (AYN Thor, Odin 2): one X3, four middle cores, three small ones
    assert(split(8, 2016, 2016, 2016, 2803, 2803, 2803, 2803, 3187) && c.fast == 0x80 && c.rest == 0x7f && c.nfast == 1 && c.khz == 3187000);
    assert(cp_want(&c, CP_MAIN) == 0x80 && cp_want(&c, CP_REPLAY) == 0x7f && cp_want(&c, CP_OTHER) == 0x7f && cp_want(&c, CP_NONE) == 0);
    // 8 Elite: two fast cores, six nearly as fast: the second fast one is the replay's
    assert(split(8, 3532, 3532, 3532, 3532, 3532, 3532, 4320, 4320) && c.fast == 0xc0 && c.nfast == 2 && cp_want(&c, CP_MAIN) == 0xc0 && cp_want(&c, CP_REPLAY) == 0xc0 && cp_want(&c, CP_OTHER) == 0x3f);
    assert(split(8, 2265, 2265, 3150, 3150, 3150, 2956, 2956, 3300) && c.fast == 0x80);   // 8 Gen 3
    assert(split(8, 1804, 1804, 1804, 1804, 2419, 2419, 2419, 2841) && c.fast == 0x80);   // 865: three middle cores are enough
    // Nothing to gain, or too little left for the others: four fast and four small ones, two middle ones only, one kind of core, clocks that cannot be read
    assert(!split(8, 1766, 1766, 1766, 1766, 2803, 2803, 2803, 2803));
    assert(!split(8, 1803, 1803, 1803, 1803, 2348, 2348, 2850, 2850));
    assert(!split(4, 2000, 2000, 2000, 2000)); assert(!split(8, 0, 0, 0, 0, 0, 0, 0, 0) && c.khz == 0); assert(!split(0));
    assert(split(8, 2016, 0, 2016, 2803, 2803, 2803, 2803, 3187) && c.rest == 0x7d);   // a core whose clock is not known gets nobody
    { long k[80]; for (int i = 0; i < 80; i++) k[i] = i < 60 ? 2500 : 2000; k[3] = 3000; assert(cp_split(k, 80, &c) && c.fast == 8); }   // more cores than a set holds

    assert(cp_kind("0x1001 main thr") == CP_MAIN && cp_kind("vk-replay") == CP_REPLAY && cp_kind("vk-enc") == CP_OTHER && cp_kind("0x1022 GXRender") == CP_OTHER);
    assert(cp_kind("0x10010 worker") == CP_OTHER && cp_kind("0x100 1001 a") == CP_OTHER && cp_kind("RenderThread") == CP_NONE && cp_kind("vk-enc2") == CP_NONE && cp_kind("") == CP_NONE && cp_kind("rules") == CP_NONE);

    assert(cp_right(0x80, 0x80) && !cp_right(0xff, 0x80) && !cp_right(0, 0x80) && cp_right(0x78, 0x7f) && !cp_right(0xf8, 0x7f));

    assert(cp_last_core("1234 (0x1001 main thr) R 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17 18 19 20 21 22 23 24 25 26 27 28 29 30 31 32 33 34 35 7 37 38") == 7);
    assert(cp_last_core("1 (a) b) (c)) S 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17 18 19 20 21 22 23 24 25 26 27 28 29 30 31 32 33 34 35 0") == 0);
    assert(cp_last_core("1 (a) S 1 2 3") == -1 && cp_last_core("no name here") == -1 && cp_last_core("") == -1);
    assert(cp_last_core("1 (a) S 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17 18 19 20 21 22 23 24 25 26 27 28 29 30 31 32 33 34 35 x") == -1);
    puts("coreplace: ok"); return 0;
}
