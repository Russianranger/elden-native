// vka_er_pace.h: a trial of the queue release on a fast panel is kept only when frames come faster with it
#include "../../gfx/vk_android/vka_er_pace.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static uint32_t rs;
static double jitter(double spread) { rs = rs * 1664525u + 1013904223u; return ((double)(rs >> 8) / (1 << 24) - 0.5) * 2 * spread; }

typedef struct { int trials, kept, on; double ms; } result;
// frames of `off` ms, `on` ms while the queue is released, each +- spread; blocked ms inside the present; drift: added to every frame's time over the run
static result run(er_pace *p, int frames, double off, double on, double blocked, double spread, double drift) {
    result r = {0}; uint64_t t = 1000000000ull; memset(p, 0, sizeof *p);
    for (int i = 0; i < frames; i++) {
        int rel = erp_on(p); double ms = (rel ? on : off) + jitter(spread) + drift * i / frames;
        t += (uint64_t)(ms * 1e6); r.ms += ms; r.on += rel;
        if (rel) { unsigned us = erp_us(p); assert(us >= 6000 && us <= 14000); }
        int e = erp_sample(p, t, (uint64_t)(blocked * 1e6)); if (e) r.trials++; if (e > 0) r.kept++;
    }
    return r;
}

int main(void) {
    er_pace p; result r;
    // The 740 phone's numbers (30.33 fps, 5.75 ms in the present): a release that brings 37 fps is found and stays on
    r = run(&p, 6000, 32.97, 27.0, 5.75, 6, 0);
    assert(r.trials >= 5 && r.kept == r.trials && r.on > 5000);
    assert(p.avg_blocked == 5750000 && erp_us(&p) == 11500);
    // The release changes nothing: tried rarely, and hardly ever on
    int trials = 0, kept = 0, on = 0;
    for (rs = 1; rs < 200; rs++) { uint32_t s = rs; r = run(&p, 6000, 32.97, 32.97, 5.75, 8, 0); trials += r.trials; kept += r.kept; on += r.on; rs = s; }
    printf("no gain: %d of %d trials kept, on %.1f %% of frames\n", kept, trials, on * 100.0 / (199 * 6000));
    assert(kept * 20 <= trials);
    // It makes things worse: never kept
    r = run(&p, 6000, 32.97, 36, 5.75, 5, 0); assert(!r.kept && r.trials <= 5);
    // A scene that gets steadily heavier or lighter does not pass for a gain
    r = run(&p, 400, 30, 30, 5.75, 0, 12); assert(r.trials && !r.kept);
    r = run(&p, 400, 42, 42, 5.75, 0, -12); assert(r.trials && !r.kept);
    // Frames that do not wait in the present, or are fast already, are left alone
    r = run(&p, 6000, 32.97, 20, 1.0, 5, 0); assert(!r.trials && !r.on);
    r = run(&p, 6000, 17.0, 10, 5.75, 1, 0); assert(!r.trials && !r.on);
    // A hitch restarts a measurement and leaves a kept release on; a loading screen starts everything over; a second present at the same time is not a frame
    memset(&p, 0, sizeof p); uint64_t t = 1;
    for (int i = 0; i < 40; i++) erp_sample(&p, t += 33000000, 6000000);
    assert(p.state == ERP_TRIAL);
    erp_sample(&p, t += 400000000, 6000000); assert(p.state == ERP_WATCH && !erp_on(&p));
    for (int i = 0; i < 28; i++) erp_sample(&p, t += 33000000, 6000000);
    assert(p.state == ERP_TRIAL);
    for (int i = 0; i < 112; i++) erp_sample(&p, t += erp_on(&p) ? 26000000 : 33000000, 6000000);
    assert(p.state == ERP_KEEP && erp_on(&p) && p.left == ERP_KEEP_N);
    for (int i = 0; i < 100; i++) erp_sample(&p, t += i % 10 ? 26000000 : 300000000, 6000000);
    assert(p.state == ERP_KEEP && p.left == ERP_KEEP_N - 100);
    erp_sample(&p, t += 5000000000ull, 0); assert(p.state == ERP_WATCH);
    erp_sample(&p, t, 0); assert(p.state == ERP_WATCH && !p.cnt[0]);
    // A light scene: the kept release goes within a second, and none is tried while frames come at 60 fps
    memset(&p, 0, sizeof p); p.state = ERP_KEEP; p.left = ERP_KEEP_N; p.last = t;
    int on_light = 0; for (int i = 0; i < 1000; i++) { on_light += erp_on(&p); assert(!erp_sample(&p, t += erp_on(&p) ? 17800000 : 16700000, 4000000)); }
    assert(on_light == ERP_BLOCK);
    // It is measured again after ERP_KEEP_N frames, and dropped when it no longer helps
    memset(&p, 0, sizeof p); p.state = ERP_KEEP; p.left = ERP_KEEP_N; p.last = t; int lost = 0;
    for (int i = 0; i < ERP_KEEP_N + 200; i++) lost |= erp_sample(&p, t += 33000000, 6000000) < 0;
    assert(lost && p.state == ERP_REST && p.left < ERP_REST_N);
    puts("t_android_er_pace: ok");
    return 0;
}
