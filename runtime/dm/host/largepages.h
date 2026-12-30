// Large pages (2 MiB instead of 4 KiB) for the game's own code and, if asked for, its heap (DM_LARGE_PAGES; docs/reference/memory.md "Large pages for the game's code"). The console maps
// both in large pages. Here a game with 200 MiB of code and constants spreads over 50,000 small ones, more than a core keeps the places of, and each one it has forgotten is looked up in memory first.
//   DM_LARGE_PAGES=0   ordinary pages
//   DM_LARGE_PAGES=1   the modules (the default): all of that memory is filled at the start, so it takes no more than before
//   DM_LARGE_PAGES=2   and the game's heap: a page is then whole from its first byte on, so the game takes more memory than it uses
// Asked for before the memory is first touched. The kernel gives large pages where it has them and small ones elsewhere; one without them refuses, and nothing changes
#pragma once
#include <errno.h>
#include <stdlib.h>
#include <sys/mman.h>

#ifndef MADV_HUGEPAGE
#define MADV_HUGEPAGE 14
#endif
static int lp_level(void) { static int v = -1; if (v < 0) { const char *e = getenv("DM_LARGE_PAGES"); int k = e && *e ? atoi(e) : 1; v = k < 0 ? 0 : k > 2 ? 2 : k; } return v; }
static int lp_ask(void *at, size_t n, int level) {   // 0: asked for, or not wanted; else the errno of the refusal
    if (lp_level() < level || !n) return 0;
    return madvise(at, n, MADV_HUGEPAGE) ? errno : 0;
}
