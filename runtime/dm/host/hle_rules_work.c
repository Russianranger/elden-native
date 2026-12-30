// Where the time of the game's main thread goes, for the log of a rules file that asks ("show work", rules.h): that thread carries the frame, so what it does is what a frame costs the processor.
// A timer that counts the thread's own time on a core interrupts it a few hundred times a second (the kernel looks at such timers once a tick, so rarely more often). Each time, the place it was
// at and the calls that led there are noted; afterwards they are counted by function (work_count.h). Nothing of the game is changed. The log names the functions by their place in their module
// and holds the code of the first of them: pieces of the player's own copy of the game, for the one who works on this and not for the public
#include "dm.h"
#include "code_find.h"
#include "rules_look.h"
#include "work_count.h"
#include <errno.h>
#include <stdatomic.h>

#if defined(__ANDROID__)
#include <signal.h>
#include <stdio.h>
#include <time.h>
#include <unistd.h>
int dm_main_tid(void); uint64_t vka_frame(void);
#ifndef sigev_notify_thread_id
#define sigev_notify_thread_id _sigev_un._tid
#endif

enum { W_UP = 14, W_MAX = 24000, W_MODS = 200, W_CAP = 1 << 14, W_LINES = 40, W_CODE = 16 };
typedef struct { uint64_t at[W_UP + 2]; } look_t;   // where it was, its link register, then the return addresses of the frames above; 0 ends them
static look_t *g_look; static _Atomic uint32_t g_n; static _Atomic int g_on, g_in; static timer_t g_timer; static uint64_t g_mask;
static struct { int alone[2], crowd[2], many[2], stage, again; double since, from, until; uint64_t ran, frame; char when[60]; } g_w;

// ---------- The looks ----------
static void on_look(int sig, siginfo_t *si, void *uc_) {   // on the main thread, wherever it is: no lock, no allocation
    (void)sig; (void)si; int kept = errno; const ucontext_t *uc = uc_; atomic_fetch_add(&g_in, 1);
    uint32_t k = atomic_load(&g_on) ? atomic_fetch_add(&g_n, 1) : W_MAX;
    if (k < W_MAX) {
        look_t *s = &g_look[k]; s->at[0] = PLAT_UC_PC(uc); s->at[1] = PLAT_UC_LR(uc); uint64_t fp = PLAT_UC_FP(uc), w[2]; int j = 2;
        while (j < W_UP + 2 && fp && !(fp & 7) && !plat_mem_read(fp, w, 16)) { s->at[j++] = w[1]; if (w[0] <= fp) break; fp = w[0]; }
        if (j < W_UP + 2) s->at[j] = 0;
    }
    atomic_fetch_sub(&g_in, 1); errno = kept;
}
static uint64_t ran_ns(int tid) { char p[64]; unsigned long long v = 0; snprintf(p, sizeof p, "/proc/self/task/%d/schedstat", tid); FILE *f = fopen(p, "re"); if (f) { if (fscanf(f, "%llu", &v) != 1) v = 0; fclose(f); } return v; }
static int begin(double t, int seconds, const char *when) {
    static int set; int tid = dm_main_tid(); struct sigaction old, sa = {.sa_sigaction = on_look, .sa_flags = SA_SIGINFO | SA_ONSTACK | SA_RESTART}; sigemptyset(&sa.sa_mask); if (!tid) return 0;
    if (!set) {
        if (sigaction(SIGPROF, NULL, &old) || (!(old.sa_flags & SA_SIGINFO) ? old.sa_handler != SIG_DFL && old.sa_handler != SIG_IGN : 1) || sigaction(SIGPROF, &sa, NULL)) { LOG("rules: work: the signal for it is taken: no look at the main thread"); return 0; }
        set = 1;
    }
    if (!(g_look = malloc(W_MAX * sizeof *g_look))) return 0;
    struct sigevent ev = {.sigev_notify = SIGEV_THREAD_ID, .sigev_signo = SIGPROF}; ev.sigev_notify_thread_id = tid; struct itimerspec every = {.it_interval = {0, 1000000}, .it_value = {0, 1000000}};
    const clockid_t clock = (clockid_t)(~(unsigned)tid << 3 | 6);   // the time this thread has spent on a core, as the kernel numbers its clocks
    atomic_store(&g_n, 0); snprintf(g_w.when, sizeof g_w.when, "%s", when); g_w.from = t; g_w.until = t + seconds; g_w.ran = ran_ns(tid); g_w.frame = vka_frame(); atomic_store(&g_on, 1);
    if (timer_create(clock, &ev, &g_timer)) { LOG("rules: work: no timer for the main thread (errno %d): no look at it", errno); atomic_store(&g_on, 0); free(g_look); g_look = NULL; return 0; }
    timer_settime(g_timer, 0, &every, NULL); LOG("rules: %.1f s: work, %s: looking at the main thread for %d s", t, when, seconds); return 1;
}

// ---------- What they say ----------
typedef struct { char name[32]; uint64_t base, lo, hi; cf_code c; int whose; } mod_t;   // whose: 0 the game's main, 1 another module of the game's, 2 this app's, 3 the system's
static mod_t g_mods[W_MODS]; static int g_nm;
struct w_phdr { uint32_t type, flags; uint64_t off, vaddr, paddr, filesz, memsz, align; };   // (the ELF64 layouts: <link.h> clashes with dm.h's)
struct w_info { uint64_t addr; const char *name; const struct w_phdr *phdr; uint16_t phnum; };
extern int dl_iterate_phdr(int (*)(struct w_info *, size_t, void *), void *);
static int sys_mod(struct w_info *i, size_t size, void *ctx) {
    (void)size; uint64_t lo = ~0ull, hi = 0, end = 0, eh = 0, base = i->addr, me = (uint64_t)(uintptr_t)ctx; if (g_nm == W_MODS) return 1;
    for (int k = 0; k < i->phnum; k++) {
        const struct w_phdr *p = &i->phdr[k]; uint64_t a = base + p->vaddr, e = a + p->memsz;
        if (p->type == 1 && (p->flags & 1)) { if (a < lo) lo = a; if (e > hi) hi = e; }   // a part that is loaded and holds code
        if (p->type == 1 && e > end) end = e;
        if (p->type == 0x6474e550) eh = a;                                                  // PT_GNU_EH_FRAME
    }
    if (hi <= lo) return 0;
    mod_t *m = &g_mods[g_nm++]; const char *n = i->name ? strrchr(i->name, '/') : NULL; memset(m, 0, sizeof *m); snprintf(m->name, sizeof m->name, "%s", n ? n + 1 : i->name && *i->name ? i->name : "?");
    m->base = base; m->lo = lo; m->hi = hi; m->whose = me >= lo && me < hi ? 2 : 3; if (eh) (void)cf_open_at(&m->c, (const uint8_t *)(uintptr_t)base, end - base, hi - base, eh - base); return 0;
}
static void mods(void) {
    g_nm = 0; for (int i = 0; i < g_nmod && g_nm < W_MODS; i++) {
        const module_t *g = &g_mod[i]; mod_t *m = &g_mods[g_nm++]; memset(m, 0, sizeof *m); snprintf(m->name, sizeof m->name, "%s", g->name); m->base = m->lo = (uint64_t)(uintptr_t)g->base; m->hi = m->lo + g->text_end; m->whose = strcmp(g->name, "main") ? 1 : 0;
        if (g->text_end) (void)cf_open(&m->c, g->base, g->size, g->text_end);
    }
    dl_iterate_phdr(sys_mod, (void *)(uintptr_t)mods);
}
static const mod_t *mod_of(uint64_t a) { static int last; if (last < g_nm && a >= g_mods[last].lo && a < g_mods[last].hi) return &g_mods[last]; for (int i = 0; i < g_nm; i++) if (a >= g_mods[i].lo && a < g_mods[i].hi) { last = i; return &g_mods[i]; } return NULL; }
static uint64_t fn_of(uint64_t a) {   // where the function around it begins; without a table of functions, the start of its 4 KiB; 1: in no module
    const mod_t *m = mod_of(a); uint64_t s, e; if (!m) return 1;
    return cf_fn(&m->c, a - m->base, &s, &e) ? m->base + s : a & ~0xfffull;
}
static const char *place(char *b, size_t n, uint64_t a) { const mod_t *m = mod_of(a); if (m) snprintf(b, n, "%s+%#llx", m->name, (unsigned long long)(a - m->base)); else snprintf(b, n, "elsewhere"); return b; }
static void tops(char *b, size_t n, wk_top *t, uint64_t from, int k) {   // from: the function they are places in, 0: they are functions
    char p[64]; wk_sort(t); b[0] = 0;
    for (int i = 0; i < k && t->n[i]; i++) if (from) ru_add(b, n, " +%#llx (%u)", (unsigned long long)(t->at[i] - from), t->n[i]); else ru_add(b, n, " %s (%u)", place(p, sizeof p, t->at[i]), t->n[i]);
}
static void lines(const wk *w, int by_all, const char *what) {
    uint32_t idx[W_LINES]; int n = wk_first(w, by_all, idx, W_LINES); LOG("rules: work: %s:", what);
    for (int i = 0; i < n; i++) {
        wk_fn *f = &w->f[idx[i]]; char p[64], in[160], by[240]; tops(in, sizeof in, &f->hot, f->fn, by_all ? 0 : 4); tops(by, sizeof by, &f->from, 0, by_all ? 0 : 3);
        LOG("rules: work: %5.1f %% itself, %5.1f %% with what it calls: %s%s%s%s%s", 100.0 * f->self / w->samples, 100.0 * f->all / w->samples, place(p, sizeof p, f->fn), in[0] ? "; most at" : "", in, by[0] ? "; called from" : "", by);
    }
}
static void end(double t) {
    timer_delete(g_timer); atomic_store(&g_on, 0); while (atomic_load(&g_in)) usleep(1000);
    uint32_t n = atomic_load(&g_n), all = n; if (n > W_MAX) n = W_MAX; double took = t - g_w.from, ran = (ran_ns(dm_main_tid()) - g_w.ran) / 1e9; uint64_t frames = vka_frame() - g_w.frame; uint32_t by[4] = {0}, none = 0;
    if (!n) LOG("rules: work, %s: no signal has reached the main thread", g_w.when);
    wk w = {.f = calloc(W_CAP, sizeof(wk_fn)), .cap = W_CAP}; if (!n || !w.f) { free(w.f); free(g_look); g_look = NULL; return; }
    mods(); uint64_t b = 0; for (int i = 0; i < g_nm; i++) if (!g_mods[i].whose) b = g_mods[i].base; g_mask = b >> 39 ? 0xffffffffffffull : 0x7fffffffffull;   // (a signature uses the bits above the highest address a process can have)
    for (uint32_t i = 0; i < n; i++) {
        const look_t *s = &g_look[i]; uint64_t fn[W_UP + 2]; int k = 1; fn[0] = fn_of(s->at[0]); const mod_t *m = mod_of(s->at[0]); if (m) by[m->whose]++; else none++;
        uint64_t lr = (s->at[1] & g_mask) - 4, up; if ((s->at[1] & g_mask) > 4 && s->at[1] != s->at[2] && (up = fn_of(lr)) != fn[0] && up != 1) fn[k++] = up;   // in a function that has made no frame of its own, only this register knows who called
        for (int j = 2; j < W_UP + 2 && s->at[j] && k < W_UP + 2; j++) if ((up = fn_of((s->at[j] & g_mask) - 4)) != 1) fn[k++] = up;
        wk_add(&w, fn, k, s->at[0] & ~3ull);
    }
    LOG("rules: work, %s: the main thread was on a core for %.1f of %.1f s, %.1f ms for each of %llu frames; %u looks%s: %.0f %% in the game's main, %.0f %% in its other modules, %.0f %% in this app, %.0f %% in the system's libraries, %.0f %% elsewhere", g_w.when, ran, took,
        frames ? ran * 1000 / (double)frames : 0, (unsigned long long)frames, all, all > n ? " (more than there is room for)" : "", 100.0 * by[0] / n, 100.0 * by[1] / n, 100.0 * by[2] / n, 100.0 * by[3] / n, 100.0 * none / n);
    lines(&w, 0, "by the time in the function itself"); lines(&w, 1, "by the time in it and what it calls");
    uint32_t idx[W_CODE * 2]; int k = wk_first(&w, 0, idx, W_CODE * 2), out = 0; for (int i = 0; i < k && out < W_CODE; i++) { wk_fn *f = &w.f[idx[i]]; const mod_t *m = mod_of(f->fn); if (m && !m->whose) { wk_sort(&f->hot); rl_code_at(f->hot.at[0] - m->base, "of the work"); out++; } }
    free(w.f); free(g_look); g_look = NULL;
}

// stage: 0 a crowd is still to be looked at as the game has it, 1 this is done. again: then once more, with some of them worked on less often
void rw_open(const ru_set *sets, int nsets) {
    for (int i = 0; i < nsets; i++) { if (sets[i].work[0]) memcpy(g_w.alone, sets[i].work, sizeof g_w.alone); if (sets[i].crowd[0]) memcpy(g_w.crowd, sets[i].crowd, sizeof g_w.crowd); g_w.again |= sets[i].nevery > 0; }
    memcpy(g_w.many, g_w.crowd, sizeof g_w.many); g_w.stage = !g_w.crowd[0];
}
int rw_waits(void) { return !g_w.stage; }
void rw_step(double t, double there, int out) {
    if (atomic_load(&g_on)) { if (t < g_w.until) return; end(t); if (!g_w.crowd[0] && g_w.many[0] && !g_w.stage) { g_w.stage = 1; g_w.since = 0; if (g_w.again) memcpy(g_w.crowd, g_w.many, sizeof g_w.crowd); } return; }
    if (there < 0) { g_w.since = 0; return; }
    if (g_w.alone[0] && there >= g_w.alone[1] && !out) { (void)begin(t, g_w.alone[0], "none out"); g_w.alone[0] = 0; return; }
    if (!g_w.crowd[0] || out < g_w.crowd[1]) { g_w.since = 0; return; }
    if (!g_w.since) g_w.since = t;
    if (t - g_w.since > 3) { char when[60]; int slow = rs_slow(); if (g_w.stage && !slow) { g_w.since = 0; return; } if (slow) snprintf(when, sizeof when, "%d out and %d of them worked on less often", out, slow); else snprintf(when, sizeof when, "%d out", out); (void)begin(t, g_w.crowd[0], when); g_w.crowd[0] = 0; }   // (once they are here and at it)
}
#endif
