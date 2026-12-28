// Elden Ring on a panel faster than 60 Hz (the AYN Thor and other 120 Hz devices): whether the present should let the replay use the queue between the copy's submission
// and vkQueuePresentKHR. On a 60 Hz panel vka_present.c already does that when it sees the two-refresh cadence. The 740 test phone showed the same signs at 120 Hz: 30.3 fps
// with 25.5 ms of GPU work, 5.75 ms a frame inside the present with the queue lock held. Its cause is not known, so nothing is assumed here: the release is tried in blocks
// (off, on, on, off, so a scene that drifts one way favours neither) and kept only when the frames came faster with it. Pure logic, no Vulkan: tests/t_android_er_pace.c
#ifndef VKA_ER_PACE_H
#define VKA_ER_PACE_H
#include <stdint.h>

enum { ERP_WATCH, ERP_TRIAL, ERP_KEEP, ERP_REST };
enum { ERP_SKIP = 4,        // frames at the start of a block that still carry the last block's pacing
       ERP_BLOCK = 24,      // frames measured in a watch window or a block of a trial
       ERP_KEEP_N = 900,    // frames the release stays on before it is measured again
       ERP_REST_N = 600,    // frames until the next trial after one that gained nothing; doubled each time up to ERP_REST_MAX
       ERP_REST_MAX = 4800 };
#define ERP_HITCH_NS 100000000ull      // a frame this long is a hitch, not pacing: a measurement starts over, a kept release stays
#define ERP_PAUSE_NS 2000000000ull     // one this long is a loading screen or the app left: another scene may follow, so everything starts over
#define ERP_BLOCKED_NS 3000000ull      // a frame has to spend at least this long inside the present for a trial to be worth it
#define ERP_FAST_NS 20000000ull        // and take longer than this (50 fps): faster frames are paced well enough
#define ERP_LIGHT_NS 18500000ull       // a kept release is dropped once frames come this fast (54 fps): near 60 the wait would be what holds them back
typedef struct {
    int state; unsigned n, block, left, rest;
    uint64_t last, sum[2], blocked; unsigned cnt[2];
    uint64_t avg_blocked;              // a frame's time inside the present in the last watch window
    double off_ms, on_ms;              // the last trial's mean frame times
} er_pace;

// Whether the coming present lets the queue go first, and for how long (microseconds)
static inline int erp_on(const er_pace *p) { return p->state == ERP_KEEP || (p->state == ERP_TRIAL && (p->block == 1 || p->block == 2)); }
static inline unsigned erp_us(const er_pace *p) {   // twice the usual blocking, within what 60 Hz panels use
    uint64_t us = p->avg_blocked / 500; return us < 6000 ? 6000 : us > 14000 ? 14000 : (unsigned)us;
}
static inline void erp_watch(er_pace *p) { p->state = ERP_WATCH; p->n = p->block = 0; p->blocked = 0; p->sum[0] = p->sum[1] = 0; p->cnt[0] = p->cnt[1] = 0; }

// After each present: its end, and how long it was blocked. Returns 1 when a trial ended and the release stays on, -1 when it ended without a gain, else 0
static inline int erp_sample(er_pace *p, uint64_t end, uint64_t blocked) {
    uint64_t iv = p->last && end > p->last ? end - p->last : 0; p->last = end;
    if (!iv || iv > ERP_PAUSE_NS) { erp_watch(p); return 0; }
    if (p->state == ERP_REST || p->state == ERP_KEEP) {
        if (p->state == ERP_KEEP && iv <= ERP_HITCH_NS) {
            p->sum[1] += iv;
            if (++p->cnt[1] == ERP_BLOCK) { int light = p->sum[1] < ERP_LIGHT_NS * ERP_BLOCK; p->sum[1] = 0; p->cnt[1] = 0; if (light) { erp_watch(p); return 0; } }
        }
        if (!p->left || !--p->left) erp_watch(p);
        return 0;
    }
    if (iv > ERP_HITCH_NS) { erp_watch(p); return 0; }
    if (p->n++ < ERP_SKIP) return 0;
    int on = erp_on(p); p->sum[on] += iv; p->cnt[on]++; p->blocked += blocked;
    if (p->n < ERP_SKIP + ERP_BLOCK) return 0;
    if (p->state == ERP_WATCH) {
        uint64_t avg = p->sum[0] / p->cnt[0]; p->avg_blocked = p->blocked / p->cnt[0];
        int stuck = avg > ERP_FAST_NS && p->avg_blocked > ERP_BLOCKED_NS;
        erp_watch(p); if (stuck) p->state = ERP_TRIAL;
        return 0;
    }
    p->n = 0; if (++p->block < 4) return 0;
    p->off_ms = (double)p->sum[0] / p->cnt[0] / 1e6; p->on_ms = (double)p->sum[1] / p->cnt[1] / 1e6;
    int gain = p->on_ms < p->off_ms * 0.94;   // 6 %: past the scatter of two 48-frame means
    p->sum[1] = 0; p->cnt[1] = 0;
    if (gain) { p->state = ERP_KEEP; p->left = ERP_KEEP_N; p->rest = 0; }
    else { p->rest = p->rest ? p->rest * 2 : ERP_REST_N; if (p->rest > ERP_REST_MAX) p->rest = ERP_REST_MAX; p->state = ERP_REST; p->left = p->rest; }
    return gain ? 1 : -1;
}
#endif
