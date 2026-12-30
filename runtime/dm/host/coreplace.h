// Which processor cores a game's threads get when its main thread carries the frame (hle_place.c, profile key main_fast_core). Android moves a thread to the fastest core once the one it
// is on can no longer hold it. A main thread that works four fifths of a frame and rests for the rest stays below that, so it is left on a middle core at full clock while the fastest
// one idles. Pure logic: tests/t_android_coreplace.c
#pragma once
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

enum { CP_CPUS = 64, CP_FAST_MAX = 2, CP_MID_MIN = 3 };
typedef struct { uint64_t fast, rest; int nfast; long khz; } cp_cores;   // sets of cores, a bit each

// khz[i]: the highest clock core i can have, 0 not known. fast: the cores that reach the highest of all, for the main thread; rest: all others. 0, nothing to place: the clocks are not
// known, the fastest are not the one or two this is for, or the others hold fewer than three cores of 70 % of its clock or more, which the renderer and the game's own workers need
static int cp_split(const long *khz, int n, cp_cores *o) {
    int mid = 0; memset(o, 0, sizeof *o); if (n > CP_CPUS) n = CP_CPUS;
    for (int i = 0; i < n; i++) if (khz[i] > o->khz) o->khz = khz[i];
    if (o->khz <= 0) return 0;
    for (int i = 0; i < n; i++) {
        if (khz[i] <= 0) continue;
        if (khz[i] == o->khz) { o->fast |= 1ull << i; o->nfast++; } else { o->rest |= 1ull << i; mid += khz[i] * 10 >= o->khz * 7; }
    }
    return o->nfast <= CP_FAST_MAX && mid >= CP_MID_MIN;
}

// A thread by its name (15 characters at most, as /proc has it): the game's main thread, the replay, or another busy one that must not end up beside the main thread: the replay's
// encoder and the game's other threads. 0: none of ours, left where Android puts it
enum { CP_NONE, CP_MAIN, CP_REPLAY, CP_OTHER };
static int cp_kind(const char *name) {
    if (!strncmp(name, "0x1001 ", 7)) return CP_MAIN;
    if (!strcmp(name, "vk-replay")) return CP_REPLAY;
    return !strcmp(name, "vk-enc") || !strncmp(name, "0x", 2) ? CP_OTHER : CP_NONE;
}
// Where it belongs. A second fast core is the replay's
static uint64_t cp_want(const cp_cores *c, int kind) { return kind == CP_MAIN ? c->fast : kind == CP_REPLAY && c->nfast > 1 ? c->fast : kind == CP_NONE ? 0 : c->rest; }
// Whether the cores it may use now are in order: none outside the wanted ones (fewer are fine: "Use fast cores" keeps the others off the small ones)
static int cp_right(uint64_t now, uint64_t want) { return now && !(now & ~want); }

// The core a thread ran on last: the 39th value of its stat line, counted from after the name, which may hold spaces and brackets. -1: not such a line
static int cp_last_core(const char *stat) {
    const char *p = strrchr(stat, ')'); if (!p) return -1;
    for (int f = 2; f < 39; f++) { p = strchr(p + 1, ' '); if (!p) return -1; }
    char *e; long v = strtol(p + 1, &e, 10); return e == p + 1 || v < 0 || v >= CP_CPUS ? -1 : (int)v;
}
