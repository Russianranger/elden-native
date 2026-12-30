// work_count.h: made-up looks at a thread
#include "../work_count.h"
#include <assert.h>
#include <stdio.h>
int main(void) {
    static wk_fn f[64]; wk w = {.f = f, .cap = 64}; const uint64_t a[] = {0x1000, 0x2000, 0x3000}, b[] = {0x4000, 0x2000, 0x2000, 0x3000}, c[] = {0x1000, 0x5000, 0x3000}; uint32_t idx[8];
    for (int i = 0; i < 10; i++) wk_add(&w, a, 3, 0x1010); for (int i = 0; i < 4; i++) wk_add(&w, b, 4, 0x4000 + (uint64_t)i * 16); for (int i = 0; i < 3; i++) wk_add(&w, c, 3, 0x1020); wk_add(&w, a, 0, 5);
    assert(w.samples == 17 && w.n == 5 && !w.lost); wk_fn *g = wk_at(&w, 0x1000); assert(g->self == 13 && g->all == 13 && g->hot.at[0] == 0x1010 && g->hot.n[0] == 10 && g->hot.n[1] == 3 && g->from.at[0] == 0x2000 && g->from.n[0] == 10 && g->from.at[1] == 0x5000);
    g = wk_at(&w, 0x2000); assert(!g->self && g->all == 14 && wk_at(&w, 0x3000)->all == 17);   // one that calls itself counts once
    assert(wk_first(&w, 0, idx, 8) == 2 && f[idx[0]].fn == 0x1000 && f[idx[1]].fn == 0x4000 && wk_first(&w, 1, idx, 3) == 3 && f[idx[0]].fn == 0x3000 && f[idx[1]].fn == 0x2000 && f[idx[2]].fn == 0x1000 && wk_first(&w, 1, idx, 1) == 1);
    // more places than are kept: the one met most stays, and comes first after sorting
    wk_top t = {0}; for (int i = 0; i < 300; i++) wk_met(&t, i % 3 ? 7 : 100 + (uint64_t)i); wk_sort(&t); assert(t.at[0] == 7 && t.n[0] >= 200 && t.n[1] <= t.n[0]);
    // more functions than there is room for
    for (uint64_t i = 1; i < 200; i++) { uint64_t one = i << 20; wk_add(&w, &one, 1, one); } assert(w.lost > 100 && w.n < 64 && wk_at(&w, 0x1000)->self == 13);
    puts("work_count: ok"); return 0;
}
