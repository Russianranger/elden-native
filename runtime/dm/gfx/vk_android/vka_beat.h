// A limited frame rate on an even beat: every frame on screen for the same number of refreshes (30 fps: 2 at 60 Hz, 4 at 120 Hz). Presented as soon as it is done, a frame
// finished a moment later than the one before misses its refresh, is shown one refresh late and the next one for one refresh less. Here each frame gets a refresh of its own, the
// one N after the last frame's, and the time between a frame's end and that refresh takes up the scatter. How long a frame needs from its present call to the screen (the copy,
// the way through the queue, the compositor's lead) comes from the display timing of the frames before it. A frame that cannot make its refresh moves the beat by whole
// refreshes, and a beat that has kept more than a refresh to spare for a while moves back, so the picture is not shown later than it has to be.
// The compositor shows an image at the first refresh after its desired time, so half a refresh before the one meant is asked for. Pure logic, no Vulkan: tests/t_android_beat.c
#ifndef VKA_BEAT_H
#define VKA_BEAT_H
#include <stdint.h>
#include <stdio.h>
#include <string.h>

enum { VB_RING = 64,          // frames remembered until their display timing arrives (five or more presents later)
       VB_FIRST = 6,          // measured frames before the beat starts
       VB_WAIT = 90,          // frames with a refresh and VB_ROOM to spare before the beat moves back by one; doubled when it had to move on again soon after
       VB_WAIT_MAX = 1440, VB_RELAPSE = 1800,
       VB_QUICK = 12,         // the same for all but one refresh when more are to spare
       VB_ALONE = 600,        // a frame that came late after this many on time is taken for a lone one: the beat goes back at once if the next frames allow it
       VB_LATE_RUN = 24 };    // frames in a row shown late whatever time they had: the panel is a refresh behind the compositor's count
#define VB_GUARD 700000        // ns added to the time a frame is taken to need
#define VB_ROOM 2000000        // ns still to spare after the beat has moved back
#define VB_NEED_MAX 60000000   // no frame needs that long: the timing is not what it is taken for, and the beat stays off
#define VB_PAUSE 500000000ull  // a gap this long: a loading screen, the app left. Everything is measured again
typedef struct { uint64_t ready, handed, due; uint32_t id; int bias, set; } vb_frame;
typedef struct {
    uint64_t refresh; unsigned n;      // the panel's refresh period, and how many of them a frame stays
    int off, bias;                     // no beat to be had here; refreshes the panel shows an image after the one the compositor counted on
    uint64_t grid, due, last;          // a refresh of the panel (smoothed); the one the last frame is meant for (0 = no beat); the last frame's present call
    int64_t need[VB_RING], lead[VB_RING]; unsigned needs;   // measured, of the last frames: what each needed; the compositor's lead with the copy alone
    int64_t least, quick, room; unsigned idle, idle_q, wait, since;   // least time to spare in `idle` / `idle_q` frames; frames since the beat moved back
    unsigned jump, tries, alone;       // refreshes a long frame moved the beat on by, and the frames left to take them back; frames since the beat last moved on
    unsigned late_run, off_grid;       // frames in a row shown late; frames in a row off the panel's refreshes
    vb_frame f[VB_RING];
    uint64_t seen; uint32_t seen_id;   // the last measured frame, for the intervals below
    struct { unsigned frames, on_beat, even, shorter, longer, late, on, back; int64_t spare, need; } st;   // since the last line in the log
} vka_beat;

static inline void vb_reset(vka_beat *b) {   // (what was found out about the panel and the counts stay)
    vka_beat k = {.refresh = b->refresh, .n = b->n, .off = b->off, .bias = b->bias, .last = b->last, .wait = VB_WAIT, .since = VB_RELAPSE, .alone = VB_ALONE, .st = b->st}; *b = k;
}
// How many refreshes a frame of `period` ns stays: 0 when it is not a whole number of them, or only one
static inline unsigned vb_refreshes(uint64_t period, uint64_t refresh) {
    if (!period || !refresh) return 0;
    unsigned n = (unsigned)((period + refresh / 2) / refresh); uint64_t whole = n * refresh, d = whole > period ? whole - period : period - whole;
    return n >= 2 && n <= 12 && d * 50 < period ? n : 0;
}
static inline uint64_t vb_snap(const vka_beat *b, uint64_t t) {   // the refresh nearest to t
    int64_t r = (int64_t)b->refresh, d = (int64_t)(t - b->grid); return b->grid + (uint64_t)((d >= 0 ? d + r / 2 : d - r / 2) / r * r);
}
static inline unsigned vb_kept(const vka_beat *b) { return b->needs < VB_RING ? b->needs : VB_RING; }
static inline int64_t vb_need(const vka_beat *b) {   // the second largest of the last needs (one straggler does not move the beat)
    int64_t a = 0, s = 0; for (unsigned i = 0; i < vb_kept(b); i++) { int64_t v = b->need[i]; if (v > a) { s = a; a = v; } else if (v > s) s = v; }
    return s + VB_GUARD;
}
static inline int64_t vb_lead(const vka_beat *b) {   // the smallest of the last leads: the compositor's own and little of the copy
    int64_t m = b->lead[0]; for (unsigned i = 1; i < vb_kept(b); i++) if (b->lead[i] < m) m = b->lead[i];
    return m;
}
// A frame about to be presented (now; its id comes back with its display timing) that should stay for `n` refreshes: the desired present time to give it, 0 = as soon as possible
static inline uint64_t vb_want(vka_beat *b, uint32_t id, uint64_t now, uint64_t refresh, unsigned n) {
    uint64_t d = refresh > b->refresh ? refresh - b->refresh : b->refresh - refresh;
    if (n != b->n || d * 100 > b->refresh || !b->wait || now - b->last > VB_PAUSE) { b->n = n; b->refresh = refresh; vb_reset(b); }
    b->refresh = refresh; b->last = now; b->st.frames++;
    vb_frame *f = &b->f[id % VB_RING]; *f = (vb_frame){now, 0, 0, id, b->bias, 1};
    if (b->off || b->needs < VB_FIRST) { b->due = 0; return 0; }
    int64_t need = vb_need(b), r = (int64_t)refresh, back = 0;
    if (need > VB_NEED_MAX) { b->off = 1; return 0; }
    uint64_t due = b->due ? vb_snap(b, b->due + n * refresh) : vb_snap(b, now + (uint64_t)need + refresh / 2);
    if (b->since < VB_RELAPSE) b->since++;
    if (b->alone < VB_ALONE) b->alone++;
    int64_t spare = (int64_t)(due - now) - need;
    if (spare < -VB_GUARD) {   // it cannot make that refresh: the beat moves on
        int64_t k = (r - 1 - spare) / r; due += (uint64_t)(k * r); spare += k * r;
        if (k == 1 && b->since < VB_RELAPSE) { b->since = VB_RELAPSE; b->wait = b->wait * 2 > VB_WAIT_MAX ? VB_WAIT_MAX : b->wait * 2; }
        b->room = b->alone >= VB_ALONE ? 0 : VB_ROOM; b->jump = b->due && (k > 1 || !b->room) ? (unsigned)k : 0; b->tries = 4; b->alone = 0;
        b->idle = b->idle_q = 0; b->st.on++;
    } else {
        if (b->jump) {   // the frames after a long one: ready by the old beat, so that one was alone and the beat becomes the old one again. Otherwise the game went on from there
            back = spare < b->room ? 0 : (spare - b->room) / r; if (back > b->jump) back = b->jump; if (back > (int64_t)n - 1) back = n - 1;
            b->jump -= (unsigned)back; if (!--b->tries) b->jump = 0;
        }
        if (!back) {
            if (!b->idle++ || spare < b->least) b->least = spare;
            if (!b->idle_q++ || spare < b->quick) b->quick = spare;
            if (b->idle_q >= VB_QUICK) { back = (b->quick - VB_ROOM) / r - 1; if (back < 0) back = 0; if (back > (int64_t)n - 1) back = n - 1; }
            if (!back && b->idle >= b->wait) {
                back = b->least >= r + VB_ROOM;
                if (back) { if (b->since == VB_RELAPSE && b->wait > VB_WAIT) b->wait /= 2; b->since = 0; }   // (the last move back held)
                b->idle = 0;
            }
            if (b->idle_q >= VB_QUICK) b->idle_q = 0;
        }
        if (back) { due -= (uint64_t)(back * r); spare -= back * r; b->idle = b->idle_q = 0; b->st.back++; }
    }
    if (due - now > 1000000000ull) { vb_reset(b); return 0; }   // (never that far ahead: the clock or the timing is not what it should be)
    b->due = f->due = due; b->st.on_beat++; b->st.spare += spare; b->st.need += need;
    return due - refresh / 2 - (uint64_t)(b->bias * r);
}
// The present call of that frame has returned: the image is on its way to the compositor from here, however long its copy took
static inline void vb_handed(vka_beat *b, uint32_t id, uint64_t now) { vb_frame *f = &b->f[id % VB_RING]; if (f->set && f->id == id) f->handed = now; }
// The display timing of a frame (VkPastPresentationTimingGOOGLE): when it was shown, when it could have been at the earliest, and how long before the compositor took it up it was done
static inline void vb_seen(vka_beat *b, uint32_t id, uint64_t actual, uint64_t earliest, int64_t margin) {
    vb_frame *f = &b->f[id % VB_RING]; int64_t r = (int64_t)b->refresh;
    if (!f->set || f->id != id || !actual || !r) return;
    f->set = 0;
    if (b->seen && b->seen_id + 1 == id && actual > b->seen) {
        unsigned k = (unsigned)((actual - b->seen + (uint64_t)r / 2) / (uint64_t)r);
        if (k == b->n) b->st.even++; else if (k < b->n) b->st.shorter++; else b->st.longer++;
    }
    b->seen = actual; b->seen_id = id;
    if (!b->grid) b->grid = actual;
    int64_t e = (int64_t)(actual - vb_snap(b, actual));   // off the refreshes as they were counted on
    if (e > r / 4 || e < -r / 4) { if (++b->off_grid >= 4) { b->grid = actual; b->off_grid = 0; b->due = 0; } }
    else { b->off_grid = 0; b->grid = vb_snap(b, actual) + (uint64_t)(e / 8); }
    if (!margin || f->bias != b->bias) return;   // (no margin reported: nothing to learn from)
    // What it needed: the compositor's lead and the copy's end, as the timing says, or its lead and the end of the present call, whichever came last
    int64_t took = (int64_t)(actual - f->ready), v = (int64_t)(earliest - f->ready) - margin; int late = !f->due || (int64_t)(actual - f->due) > r / 2;
    if (v < 500000 || v > VB_NEED_MAX) return;
    unsigned at = b->needs % VB_RING; b->lead[at] = v; b->need[at] = v;
    if (++b->needs >= 4 * VB_RING) b->needs -= 2 * VB_RING;   // (only its remainder and "a ring or more" count)
    if (f->handed > f->ready) { int64_t h = vb_lead(b) + (int64_t)(f->handed - f->ready); if (h > v) v = h; }
    if (late && v < took - r) v = took - r;   // it missed the refresh before the one it was shown at
    b->need[at] = v < took ? v : took;        // and made this one
    if (!f->due) return;
    if (!late) { b->late_run = 0; return; }
    b->st.late++;
    if (++b->late_run >= VB_LATE_RUN) {   // more time does not help: ask for the refresh before
        if (++b->bias > 2) { b->bias = 0; b->off = 1; }
        vb_reset(b);
    }
}
// What came of it since the last call, for the log. 0 = no frames
static inline int vb_line(vka_beat *b, char *out, size_t len) {
    unsigned k = b->st.even + b->st.shorter + b->st.longer, w = b->st.on_beat;
    if (!k || !b->st.frames) return 0;
    int m = snprintf(out, len, "%u refreshes a frame at %.2f Hz: %.2f %% of %u frames stayed that long, %u shorter, %u longer", b->n, b->refresh ? 1e9 / (double)b->refresh : 0,
                     100.0 * b->st.even / k, k, b->st.shorter, b->st.longer);
    if (m > 0 && (size_t)m < len) {
        if (w) snprintf(out + m, len - (size_t)m, "; on the beat %u, of them %u shown later than meant; it moved on %u times and back %u; a frame needs %.1f ms from its present to the screen and had %.1f more%s",
                        w, b->st.late, b->st.on, b->st.back, b->st.need / 1e6 / w, b->st.spare / 1e6 / w, b->bias ? "; the panel is behind the compositor's count" : "");
        else snprintf(out + m, len - (size_t)m, "; no beat%s", b->off ? ": the display timing does not fit" : "");
    }
    memset(&b->st, 0, sizeof b->st);
    return 1;
}
#endif
