// Where a thread was, looked at many times, counted by function: how often in the function itself, how often in it or in what it called, which places inside it and which callers were met most.
// For "show work" of a rules file (hle_rules_work.c). Pure logic: tests/t_work_count.c
#pragma once
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

enum { WK_TOPS = 6 };
typedef struct { uint64_t at[WK_TOPS]; uint32_t n[WK_TOPS]; } wk_top;   // the values met most often; once there are more than it has room for, the counts are a little high
typedef struct { uint64_t fn; uint32_t self, all; wk_top hot, from; } wk_fn;
typedef struct { wk_fn *f; uint32_t cap, n, samples, lost; } wk;        // cap: places, a power of two; lost: samples left out as there were more functions
static void wk_met(wk_top *t, uint64_t v) {
    int least = 0; for (int i = 0; i < WK_TOPS; i++) { if (t->n[i] && t->at[i] == v) { t->n[i]++; return; } if (t->n[i] < t->n[least]) least = i; }
    t->at[least] = v; t->n[least]++;
}
static wk_fn *wk_at(wk *w, uint64_t fn) {   // the function's place, a new one if it has none; NULL: no room
    uint32_t h = (uint32_t)((fn >> 2) * 0x9e3779b97f4a7c15ull >> 32) & (w->cap - 1);
    for (uint32_t i = 0; i < w->cap; i++, h = (h + 1) & (w->cap - 1)) {
        if (w->f[h].fn == fn) return &w->f[h];
        if (!w->f[h].fn) { if (w->n + w->cap / 8 >= w->cap) return NULL; w->n++; w->f[h].fn = fn; return &w->f[h]; }
    }
    return NULL;
}
// One look: the functions from where the thread was up to where it began (fn[0]: it was in this one, called from fn[1], and so on), and the place in the first
static void wk_add(wk *w, const uint64_t *fn, int n, uint64_t place) {
    if (n < 1) return;
    wk_fn *f = wk_at(w, fn[0]); w->samples++; if (!f) { w->lost++; return; }
    f->self++; wk_met(&f->hot, place); if (n > 1) wk_met(&f->from, fn[1]);
    for (int i = 0; i < n; i++) { int before = 0; for (int k = 0; k < i; k++) before |= fn[k] == fn[i]; if (!before && (f = wk_at(w, fn[i]))) f->all++; }   // (a function that calls itself counts once)
}
// The first k of them by one of the two counts, into idx: how many
static int wk_first(const wk *w, int by_all, uint32_t *idx, int k) {
    int n = 0;
    for (uint32_t i = 0; i < w->cap; i++) {
        uint32_t v = by_all ? w->f[i].all : w->f[i].self; if (!w->f[i].fn || !v) continue;
        int p = n; while (p > 0 && v > (by_all ? w->f[idx[p - 1]].all : w->f[idx[p - 1]].self)) p--;
        if (p >= k) continue;
        if (n < k) n++;
        memmove(idx + p + 1, idx + p, sizeof idx[0] * (size_t)(n - 1 - p)); idx[p] = i;
    }
    return n;
}
static void wk_sort(wk_top *t) { for (int i = 1; i < WK_TOPS; i++) for (int k = i; k > 0 && t->n[k] > t->n[k - 1]; k--) { uint64_t a = t->at[k]; uint32_t n = t->n[k]; t->at[k] = t->at[k - 1]; t->n[k] = t->n[k - 1]; t->at[k - 1] = a; t->n[k - 1] = n; } }
