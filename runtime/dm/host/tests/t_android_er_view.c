// vka_er_view.h: Elden Ring's handheld mode, which part of a target the scene fills, and the GPU time its resolution controller reads
#include "../../gfx/vk_android/vka_er_view.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

int main(void) {
    uint32_t w = 0, h = 0;
    // A viewport from the corner, either way up, cut to the scissor
    assert(erv_rect(0, 0, 1536, 864, 1920, 1080, &w, &h) && w == 1536 && h == 864);
    assert(erv_rect(0, 864, 1536, -864, 1920, 1080, &w, &h) && w == 1536 && h == 864);
    assert(erv_rect(0, 0, 1408.4f, 791.6f, 1920, 1080, &w, &h) && w == 1408 && h == 792);
    assert(erv_rect(0, 0, 1536, 864, 1280, 720, &w, &h) && w == 1280 && h == 720);
    // Not from the corner, small (a mip or an icon), or no number: no word about the scene
    assert(!erv_rect(100, 0, 1536, 864, 1920, 1080, &w, &h) && !erv_rect(0, 200, 1536, 864, 1920, 1080, &w, &h));
    assert(!erv_rect(0, 0, 128, 72, 1920, 1080, &w, &h) && !erv_rect(0, 0, 1536, 864, 64, 64, &w, &h));
    assert(!erv_rect(NAN, 0, 1536, 864, 1920, 1080, &w, &h) && !erv_rect(0, 0, INFINITY, 864, 1920, 1080, &w, &h));

    // The largest of a frame's rectangles; full-target passes are left out; a new frame starts over
    erv_view c = {0}, z = {0};
    erv_note(&c, 5, 1920, 1080, 1920, 1080); assert(!c.w);
    erv_note(&c, 5, 640, 360, 1920, 1080); erv_note(&c, 5, 1536, 864, 1920, 1080); erv_note(&c, 5, 768, 432, 1920, 1080);
    assert(c.frame == 5 && c.w == 1536 && c.h == 864);
    erv_note(&c, 6, 1408, 792, 1920, 1080); assert(c.frame == 6 && c.w == 1408 && c.h == 792);

    // What the game names (half) becomes what it drew
    int iw = 768, ih = 432;
    assert(erv_input(6, &c, &z, &iw, &ih, 1536, 864, 1920, 1080) == 1 && iw == 1408 && ih == 792);
    iw = 768; ih = 432; erv_note(&z, 7, 1536, 864, 1920, 1080);   // the colour's note is a frame old
    assert(erv_input(7, &c, &z, &iw, &ih, 1536, 864, 1920, 1080) == 2 && iw == 1536 && ih == 864);
    iw = 640; ih = 360;                                             // nothing noted: twice the named size, as the 1280x720 setting draws
    assert(erv_input(8, &c, NULL, &iw, &ih, 1280, 720, 1920, 1080) == 3 && iw == 1280 && ih == 720);
    iw = 1000; ih = 562;
    assert(erv_input(8, &c, &z, &iw, &ih, 1536, 864, 1920, 1080) == 4 && iw == 1536 && ih == 864);
    // A note larger than the output is another pass's; an input as large as the output, or an output the texture has no room for, is left alone
    iw = 640; ih = 360; erv_note(&c, 9, 1536, 864, 1920, 1080);
    assert(erv_input(9, &c, NULL, &iw, &ih, 1280, 720, 1920, 1080) == 3 && iw == 1280);
    iw = 1536; ih = 864; assert(!erv_input(9, &c, &z, &iw, &ih, 1536, 864, 1920, 1080) && iw == 1536);
    iw = 768; ih = 432; assert(!erv_input(9, &c, &z, &iw, &ih, 1536, 864, 1280, 720) && iw == 768);
    iw = 0; ih = 0; assert(!erv_input(9, &c, &z, &iw, &ih, 1536, 864, 1920, 1080));

    // The clock: monotonic, the frame's first report at its own time, a 26 ms frame read as 7.75 ms, and frames never overlap
    erv_clock k = {0}; const uint64_t ms = 1000000, t0 = 1000 * ms;
    assert(erv_time(&k, 1, t0) == t0);
    assert(erv_time(&k, 1, t0 + 10 * ms) == t0 + 5 * ms);
    assert(erv_time(&k, 1, t0 + 26 * ms) == t0 + 7750000);
    assert(erv_time(&k, 2, t0 + 33 * ms) == t0 + 33 * ms);
    uint64_t last = 0, now = t0 + 40 * ms;
    for (uint32_t f = 3; f < 400; f++) for (int s = 0; s < 22; s++) { now += (uint64_t)(s * 37 + f) % 2900 * 1000; uint64_t t = erv_time(&k, f, now); assert(t >= last && t <= now); last = t; }
    uint64_t back = erv_time(&k, 400, now - 500 * ms); assert(back >= last);   // the guest clock stepped back: still no step back here
    puts("t_android_er_view: ok");
    return 0;
}
