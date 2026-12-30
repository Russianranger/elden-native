// The fastest core for the game's main thread (coreplace.h; docs/reference/threads.md). A game whose main thread carries the frame gains the most from it, and Android does not move
// that thread there by itself while it rests for part of each frame. The renderer's threads and the game's own others get all the other cores, so none of them shares it.
//   DM_MAIN_FAST_CORE=0 / 1   over the profile's main_fast_core: 0 leaves the placing to Android
// The threads are looked over every second, not once: Android gives every thread all cores again when it moves the app between foreground and background, and a thread the main thread
// starts begins with the main thread's own core
#include "dm.h"
#include "coreplace.h"
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>

#if PLAT_ANDROID
#include <dirent.h>
#include <sched.h>
#include <sys/resource.h>
#include <unistd.h>

static _Atomic int g_tid, g_on; static cp_cores g_c;
static int task_file(int tid, const char *what, char *b, size_t n) {   // a line of /proc about one of our threads
    char p[64]; snprintf(p, sizeof p, "/proc/self/task/%d/%s", tid, what); FILE *f = fopen(p, "re"); if (!f) return 0;
    size_t k = fread(b, 1, n - 1, f); fclose(f); b[k] = 0; b[strcspn(b, "\n")] = 0; return k > 0;
}
// The host's thread ID of the game's main thread, 0 before it has started
int dm_main_tid(void) {
    int t = atomic_load(&g_tid); if (t) return t;
    DIR *d = opendir("/proc/self/task"); if (!d) return 0;
    for (struct dirent *e; !t && (e = readdir(d)); ) { char c[32]; int k = atoi(e->d_name); if (k > 0 && task_file(k, "comm", c, sizeof c) && cp_kind(c) == CP_MAIN) t = k; }
    closedir(d); atomic_store(&g_tid, t); return t;
}
int dm_main_core(void) { char b[1024]; int t = dm_main_tid(); return t && task_file(t, "stat", b, sizeof b) ? cp_last_core(b) : -1; }   // the core it ran on last, -1 not known
// Whether the main thread has its own cores here: the launcher's own placement (Native.pinThreads) then leaves them to it
__attribute__((visibility("default"))) int nxhost_main_fast_core(void) { return atomic_load(&g_on); }

static long core_khz(int c) {
    char p[96]; long v = 0; snprintf(p, sizeof p, "/sys/devices/system/cpu/cpu%d/cpufreq/cpuinfo_max_freq", c);
    FILE *f = fopen(p, "re"); if (f) { if (fscanf(f, "%ld", &v) != 1) v = 0; fclose(f); } return v;
}
static uint64_t cores_of(int tid) { cpu_set_t s; uint64_t m = 0; if (sched_getaffinity(tid, sizeof s, &s)) return 0; for (int i = 0; i < CP_CPUS; i++) if (CPU_ISSET(i, &s)) m |= 1ull << i; return m; }
static int cores_set(int tid, uint64_t m) { cpu_set_t s; CPU_ZERO(&s); for (int i = 0; i < CP_CPUS; i++) if (m >> i & 1) CPU_SET(i, &s); return sched_setaffinity(tid, sizeof s, &s); }
void dm_place_self(void) { if (atomic_load(&g_on)) (void)cores_set(0, g_c.rest); }   // hle_thread.c: a thread of the game's, before its first instruction
static void core_names(uint64_t m, char *b, size_t n) {   // "0-2 5"
    size_t o = 0; b[0] = 0;
    for (int i = 0, j; i < CP_CPUS && o < n; i = j) { for (j = i; j < CP_CPUS && m >> j & 1; ) j++; if (j == i) { j++; continue; } int w = snprintf(b + o, n - o, j - i > 1 ? "%s%d-%d" : "%s%d", o ? " " : "", i, j - 1); if (w < 0) break; o += (size_t)w; }
}
// One look at all threads: how many had to be placed, or 0. *main_ok: the main thread is where it belongs
static int place_all(const cp_cores *c, int *main_ok) {
    int n = 0; *main_ok = 0; DIR *d = opendir("/proc/self/task"); if (!d) return 0;
    for (struct dirent *e; (e = readdir(d)); ) {
        char name[32]; int tid = atoi(e->d_name), kind; if (tid <= 0 || !task_file(tid, "comm", name, sizeof name)) continue;
        uint64_t now = cores_of(tid), want; kind = cp_kind(name);
        if (kind == CP_NONE) { if (cp_right(now, c->fast)) (void)cores_set(tid, c->fast | c->rest); continue; }   // one the main thread started: its core is not for it, all are as for any other
        want = cp_want(c, kind); int ok = cp_right(now, want);
        if (!ok && !cores_set(tid, want)) { n++; ok = 1; }   // (it fails while the core is parked or the app is in the background: the next look places it)
        if (kind == CP_MAIN) *main_ok = ok;
    }
    closedir(d); return n;
}
static void *place_run(void *arg) {
    const cp_cores *c = &g_c; char f[64], r[128]; (void)arg; plat_thread_set_name("cores"); setpriority(PRIO_PROCESS, 0, 10);
    core_names(c->fast, f, sizeof f); core_names(c->rest, r, sizeof r);
    for (int said = 0, again = 0, off = 0; ; sleep(1)) {
        int ok, n = place_all(c, &ok);
        if (!said) { if (ok) { said = 1; LOG("cores: the game's main thread has %s %s%s (up to %ld MHz), the %sgame's other threads share cores %s (DM_MAIN_FAST_CORE=0 leaves it to Android)", c->nfast > 1 ? "cores" : "core", f, c->nfast > 1 ? " with the replay" : " to itself", c->khz / 1000, c->nfast > 1 ? "" : "renderer and the ", r); } continue; }
        if (!ok && ++off == 5) LOG("cores: core %s is not to be had now (parked, or the app is in the background): Android places the game's main thread until it is", f);
        if (ok) off = 0;
        if (n > 8 && ++again <= 5) LOG("cores: Android had given %d threads all cores again: placed as before%s", n, again == 5 ? " (not said again)" : "");
    }
    return NULL;
}
void dm_place_start(void) {   // main.c, before the game's first thread
    const char *e = getenv("DM_MAIN_FAST_CORE"); int on = e && *e ? atoi(e) != 0 : DM_GAME_MAIN_FAST_CORE; long khz[CP_CPUS] = {0}; pthread_t t;
    if (on != DM_GAME_MAIN_FAST_CORE) LOG("DM_MAIN_FAST_CORE=%s: the game's main thread %s", e, on ? "gets the fastest core" : "runs where Android puts it");
    if (!on) return;
    int n = (int)sysconf(_SC_NPROCESSORS_CONF); for (int i = 0; i < n && i < CP_CPUS; i++) khz[i] = core_khz(i);
    if (!cp_split(khz, n, &g_c)) { LOG("cores: left to Android: %s", g_c.khz <= 0 ? "the cores' clocks cannot be read" : "this processor has no one or two cores that are the fastest beside three or more nearly as fast"); return; }
    atomic_store(&g_on, 1); if (pthread_create(&t, NULL, place_run, NULL)) atomic_store(&g_on, 0); else pthread_detach(t);
}
#else
void dm_place_self(void) {}
void dm_place_start(void) {}
#endif
