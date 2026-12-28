// Elden Ring's handheld mode (DM_OPMODE=0; after PR #17 by s7oth, measured there on an Odin 3). Free of Vulkan: tests/t_android_er_view.c
// 1. The scene's rectangle. The game draws its 3D scene from the corner of 1920x1080 targets, at most as large as its DLSS output (1536x864), but names only half that size as the
//    DLSS input: the host's answer to its size query has one input size per method (hle_nvn.c GetOptimalSettings). The stand-in then enlarged the picture's top left quarter. The
//    replay knows what was drawn: the largest viewport from the corner that this frame's draws used in the colour target, else in the depth target.
// 2. The GPU time the game reads. Its handheld resolution controller goes by it and swung between 1536x864 and 1408x792 every few frames (flickering shadow bands). The frame's
//    timestamps are drawn together, so the controller stays at its full size; the size is the player's own choice there (loader.c elden_handheld).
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
// The input rectangle of a DLSS evaluation that names iw x ih for an output of ow x oh: the colour's or the depth's noted view, else twice the named size where that fits (what
// the game draws at its full size), else the output's. Returns which: 1 colour, 2 depth, 3 twice, 4 output; 0 = the named size stands (it is no part of the output, or does not fit)
static inline int erv_input(uint64_t frame, const erv_view *c, const erv_view *z, int *iw, int *ih, int ow, int oh, int64_t room_w, int64_t room_h) {
    if (*iw <= 0 || *ih <= 0 || *iw >= ow || *ih >= oh || ow > room_w || oh > room_h) return 0;
    const erv_view *v[2] = {c, z};
    for (int i = 0; i < 2; i++) if (v[i] && v[i]->frame == frame && v[i]->w && v[i]->h && v[i]->w <= (uint32_t)ow && v[i]->h <= (uint32_t)oh) { *iw = (int)v[i]->w; *ih = (int)v[i]->h; return 1 + i; }
    if (*iw * 2 <= ow && *ih * 2 <= oh) { *iw *= 2; *ih *= 2; return 3; }
    *iw = ow; *ih = oh; return 4;
}
// The time a submission's timestamps are written with in place of the completion time `now`: the first of a frame keeps it, later ones follow at half the pace up to 6 ms and at
// an eighth after that (a 26 ms frame reads 7.75), never going back
typedef struct { int on; uint32_t frame; uint64_t base, last; } erv_clock;
static inline uint64_t erv_time(erv_clock *c, uint32_t frame, uint64_t now) {
    if (!c->on || frame != c->frame || now < c->base) { c->on = 1; c->frame = frame; c->base = now > c->last ? now : c->last; }
    uint64_t dt = now > c->base ? now - c->base : 0, t = c->base + (dt > 12000000ull ? 6000000ull + (dt - 12000000ull) / 8 : dt / 2);
    if (t < c->last) t = c->last;
    return c->last = t;
}
#endif
