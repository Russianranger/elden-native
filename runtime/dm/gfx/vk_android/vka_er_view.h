// Elden Ring's handheld mode (DM_OPMODE=0; after PR #17 by s7oth, measured there on an Odin 3). Free of Vulkan: tests/t_android_er_view.c
// 1. The scene's rectangle. The game draws its 3D scene from the corner of 1920x1080 targets, at most as large as its DLSS output (1536x864), but names only half that size as the
//    DLSS input: the host's answer to its size query has one input size per method (hle_nvn.c GetOptimalSettings). The stand-in then enlarged the picture's top left quarter. The
//    replay knows what was drawn: the largest viewport from the corner that this frame's draws used in the colour target, else in the depth target.
// 2. The GPU time the game reads. Its handheld resolution controller goes by it and swung between 1536x864 and 1408x792 every few frames (flickering shadow bands). The frame's
//    timestamps are drawn together, so the controller stays at its full size; the size is the player's own choice there (loader.c elden_handheld).
// Both go by the frame a submission belongs to (vka_job_frame). In 0.30.1 they went by the game's frame number, which moves on while the replay is still inside the frame: the
// frame's last report then counted as the next one's first, its GPU time read as nearly the whole frame, and the scene went to 1216x684 and back (a Thor, 1280x720)
#ifndef VKA_ER_VIEW_H
#define VKA_ER_VIEW_H
#include <stdint.h>

// The part of a target a viewport (x, y, w, h; w and h may be negative) under a scissor ending at sx1, sy1 covers, when it starts at the corner: 1 with its size in *rw, *rh
static inline int erv_rect(float x, float y, float w, float h, int64_t sx1, int64_t sy1, uint32_t *rw, uint32_t *rh) {
    float x0 = w < 0 ? x + w : x, y0 = h < 0 ? y + h : y, x1 = w < 0 ? x : x + w, y1 = h < 0 ? y : y + h;
    if (!(x0 < 2 && y0 < 2 && x1 >= 256 && y1 >= 144 && x1 < 16384 && y1 < 16384)) return 0;   // (a NaN fails too)
    int64_t rx = (int64_t)(x1 + 0.5f), ry = (int64_t)(y1 + 0.5f); if (rx > sx1) rx = sx1; if (ry > sy1) ry = sy1;
    if (rx < 256 || ry < 144) return 0;
    *rw = (uint32_t)rx; *rh = (uint32_t)ry; return 1;
}
// Notes such a rectangle for a target of tw x th in this frame. One that fills the target (a clear, a full-screen pass) says nothing about the scene
typedef struct { uint64_t frame; uint32_t w, h; } erv_view;
static inline void erv_note(erv_view *v, uint64_t frame, uint32_t rw, uint32_t rh, uint32_t tw, uint32_t th) {
    if (rw >= tw && rh >= th) return;
    if (v->frame != frame) { v->frame = frame; v->w = rw; v->h = rh; return; }
    if (rw > v->w) v->w = rw; if (rh > v->h) v->h = rh;
}
// The input rectangle of a DLSS evaluation that names iw x ih for an output of ow x oh: the colour's or the depth's noted view (at least half the output, the controller's
// smallest), else twice the named size where that fits (what the game draws at its full size), else the output's. Returns which: 1 colour, 2 depth, 3 twice, 4 output; 0 = the
// named size stands (it is what was drawn, it is as large as the output and nothing else was noted, or the output does not fit the texture)
static inline int erv_input(uint64_t frame, const erv_view *c, const erv_view *z, int *iw, int *ih, int ow, int oh, int64_t room_w, int64_t room_h) {
    if (*iw <= 0 || *ih <= 0 || *iw > ow || *ih > oh || ow > room_w || oh > room_h) return 0;
    const erv_view *v[2] = {c, z};
    for (int i = 0; i < 2; i++) if (v[i] && v[i]->frame == frame && v[i]->w <= (uint32_t)ow && v[i]->h <= (uint32_t)oh && v[i]->w * 2 >= (uint32_t)ow && v[i]->h * 2 >= (uint32_t)oh) {
        if ((int)v[i]->w == *iw && (int)v[i]->h == *ih) return 0;
        *iw = (int)v[i]->w; *ih = (int)v[i]->h; return 1 + i; }
    if (*iw == ow || *ih == oh) return 0;
    if (*iw * 2 <= ow && *ih * 2 <= oh) { *iw *= 2; *ih *= 2; return 3; }
    *iw = ow; *ih = oh; return 4;
}
// The game's motion scale (one axis) for an input of `drawn` pixels where it named `named`: a scale that turns fractions of the picture into pixels was made from the size it
// named, one of a pixel or so says the vectors are in pixels already
static inline float erv_motion(float mv, int named, int drawn) {
    return named > 0 && drawn != named && (mv > 8 || mv < -8) ? mv * (float)drawn / (float)named : mv;
}
// The time a submission's timestamps are written with in place of the completion time `now`: the first of a frame keeps it, later ones follow at half the pace up to 6 ms, at
// an eighth after that (a 26 ms frame reads 7.75), and past 10 (a frame held up by loading or a shader) they all but stand still, never going back. frame: the submission's own
// (vka_job_frame); one of an earlier frame that comes late (a queue that waited) goes with the frame that is open
typedef struct { int on; uint32_t frame; uint64_t base, last; } erv_clock;
static inline uint64_t erv_time(erv_clock *c, uint32_t frame, uint64_t now) {
    if (!c->on || (int32_t)(frame - c->frame) > 0 || now < c->base) { c->on = 1; c->frame = frame; c->base = now > c->last ? now : c->last; }
    uint64_t dt = now > c->base ? now - c->base : 0, t = c->base + (dt > 44000000ull ? 10000000ull + (dt - 44000000ull) / 256 : dt > 12000000ull ? 6000000ull + (dt - 12000000ull) / 8 : dt / 2);
    if (t < c->last) t = c->last;
    return c->last = t;
}
// The last submissions with timestamps, for the log when the scene's size changes all the same: their frame, how many reports, and the time (ns) they ended and were told
enum { ERV_NLOG = 32 };
typedef struct { uint64_t n; struct { uint32_t frame, reports; uint64_t real, told; } e[ERV_NLOG]; } erv_log;
static inline void erv_log_add(erv_log *l, uint32_t frame, uint32_t reports, uint64_t real, uint64_t told) {
    unsigned i = (unsigned)(l->n++ % ERV_NLOG); l->e[i].frame = frame; l->e[i].reports = reports; l->e[i].real = real; l->e[i].told = told;
}
#endif
