// Rules of our own in the running game (rules.h, param_tables.h): once the game has unpacked its rule tables they are looked for in its memory, what the rules.txt of each mod that is on
// says is written into them, and FP comes back over time if one says so. The game's files are not opened and nothing of them is kept. One host thread of low priority does all of it.
//   DM_RULES=1   set by the launcher for a game that takes mods: the rules apply. Without any, one look half a minute in says what tables a game known here has, and nothing else is done
// The search reads the game's own memory only: pages it has written (mincore), in private mappings (what is shared with the GPU is read slowly and holds no tables), through the kernel's
// copy, which reports a page that is gone instead of faulting on it. It is repeated until the tables are all there, which is before the title screen, and not after that
#include "dm.h"
#include "rules.h"
#include <stdatomic.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#if defined(__ANDROID__)
void svc_guest_range(uint8_t **base, size_t *size);   // hle_svc.c, both
int dm_guest_as_contains(uintptr_t a);

enum { R_TABLES = 512, R_PIECE = 1 << 20, R_PAGES = 16384, R_MODS = 8, R_BARE_S = 60, R_GIVE_UP_S = 180 };
typedef struct { pt_table t[R_TABLES]; int n, over, bad; uint64_t bytes, lo, hi; } look_t;
static look_t g_look; static uint8_t g_piece[R_PIECE], g_core[R_PAGES], g_room[24 << 10];
static pt_table g_t[RU_TABLES];
static ru_op g_ops[R_MODS][RU_OPS]; static ru_set g_set[R_MODS]; static int g_nset;
static double now_s(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (double)t.tv_sec + (double)t.tv_nsec / 1e9; }
static int r_read(void *ctx, uint64_t a, void *out, size_t n) { (void)ctx; return plat_mem_read(a, out, n); }
static int r_write(void *ctx, uint64_t a, const void *b, size_t n) {
    (void)ctx; if (!dm_guest_heap_write(a, b, n)) return 0;   // the heap, where the tables are
    if (!dm_guest_as_contains((uintptr_t)a)) return -1;
    dm_guest_write_prepare((void *)(uintptr_t)a, n); return plat_mem_write(a, b, n);
}
static const pt_mem k_mem = {r_read, NULL};
static const ru_mem k_rw = {&k_mem, r_write};
static void r_say(void *ctx, const char *text) { (void)ctx; LOG("rules: %s", text); }

// ---------- Finding the tables ----------
static void look_hit(void *ctx, const pt_table *t) { look_t *l = ctx; if (l->n < R_TABLES) l->t[l->n++] = *t; else l->over++; }
static void look_flush(look_t *l) { if (l->hi > l->lo) { l->bad += pt_scan(&k_mem, l->lo, l->hi, g_piece, R_PIECE, look_hit, l); l->bytes += l->hi - l->lo; } l->lo = l->hi = 0; }
static void look_run(look_t *l, uint64_t lo, uint64_t hi) { if (lo != l->hi) { look_flush(l); l->lo = lo; } l->hi = hi; }   // pages that follow on are one run: a table may start at the end of one
static void look(look_t *l) {
    uint8_t *as = NULL; size_t size = 0, pg = plat_page_size(); char line[512]; svc_guest_range(&as, &size); memset(l, 0, sizeof *l);
    FILE *f = fopen("/proc/self/maps", "re"); if (!f || !as) { if (f) fclose(f); return; }
    while (fgets(line, sizeof line, f)) {
        unsigned long long a, b; char perm[5] = ""; uint64_t lo = (uint64_t)(uintptr_t)as, hi = lo + size;
        if (sscanf(line, "%llx-%llx %4s", &a, &b, perm) != 3 || b <= lo || a >= hi || perm[0] != 'r' || perm[3] != 'p') continue;
        if (a < lo) a = lo; if (b > hi) b = hi;
        for (uint64_t p = a, n; p < b; p += n) {
            n = b - p < R_PAGES * pg ? b - p : R_PAGES * pg; if (mincore((void *)(uintptr_t)p, (size_t)n, g_core)) continue;
            for (uint64_t i = 0, j; i * pg < n; i = j) { for (j = i; j * pg < n && (g_core[j] & 1) == (g_core[i] & 1); ) j++; if (g_core[i] & 1) look_run(l, p + i * pg, p + j * pg); }
        }
    }
    fclose(f); look_flush(l);
}
// The tables a rule can name, among all found: how many are there. A table with the game's list behind it is one its look-ups read. Without any such, bare takes the only one of its type: not at
// first, as it may be what the game is still unpacking its tables from
static int look_pick(const look_t *l, int bare_too, int say) {
    int have = 0;
    for (int i = 0; i < RU_TABLES; i++) {
        const ru_table *r = &ru_tables[i]; int with = 0, bare = 0, other = 0; pt_table first = {0}; memset(&g_t[i], 0, sizeof g_t[i]);
        for (int k = 0; k < l->n; k++) {
            const pt_table *t = &l->t[k]; if (strcmp(t->type, r->type) || (r->has >= 0 && pt_place(&k_mem, t, r->has) < 0)) continue;
            if (t->row_size != r->row_size) { other++; if (say) LOG("[RED] rules: %s has rows of %u bytes here, not %u: a version of the game these rules do not know, not used", r->name, t->row_size, r->row_size); continue; }
            if (!pt_sound(&k_mem, t, g_room)) { other++; if (say) LOG("[RED] rules: %s does not agree with itself: not used", r->name); continue; }   // (or the game is still filling it: looked at again)
            if (t->list && !with++) g_t[i] = *t; else if (!t->list && !bare++) first = *t;
        }
        if (!with && bare == 1 && bare_too) { g_t[i] = first; if (say) LOG("rules: %s has no list of the game's behind it, it is the only one of its type", r->name); }
        if (say && (with > 1 || (!with && bare > 1))) LOG("[RED] rules: %d tables look like %s, %s", with ? with : bare, r->name, with ? "the first is used" : "none has the game's list: not used");
        if (say && !with && !bare && !other) LOG("[RED] rules: no table %s", r->name);
        have += g_t[i].at != 0;
    }
    return have;
}
static uint64_t heap_off(uint64_t a) { uint64_t b = 0; size_t n = 0; dm_guest_heap_range(&b, &n); return b && a >= b ? a - b : a; }
static void look_log(const look_t *l, double at, double took, int every) {
    LOG("rules: %d rule tables in the game's memory %.0f s after the start (this look: %.2f s, %.0f MiB read%s)", l->n, at, took, l->bytes / 1048576.0, l->bad ? ", some pages went away" : "");
    for (int i = 0; i < RU_TABLES; i++) if (g_t[i].at) { const pt_table *t = &g_t[i]; LOG("rules: %s: %u rows of %u bytes, IDs %d to %d, form %02x %02x %02x, heap+%#llx", ru_tables[i].name, t->rows, t->row_size, t->first, t->last, t->form[1], t->form[2], t->form[3], (unsigned long long)heap_off(t->at)); }
    if (!every) return;
    char b[240] = ""; for (int k = 0; k < l->n; k++) {
        char one[96]; snprintf(one, sizeof one, "%s%s %ux%u%s", b[0] ? ", " : "", l->t[k].type, l->t[k].rows, l->t[k].row_size, l->t[k].list ? "" : " (no list)");
        if (strlen(b) + strlen(one) + 1 > sizeof b) { LOG("rules: all: %s", b); b[0] = 0; memmove(one, one + 2, strlen(one) - 1); }
        strcat(b, one);
    }
    if (b[0]) LOG("rules: all: %s", b);
}
// Who holds a table's address: the words of the game's memory that are it, each with the object around it (the nearest word before it that points into main, its class). A table can
// only be made longer once these are known
static void pointers(const char *name, uint64_t to) {
    uint8_t *as = NULL; size_t size = 0, pg = plat_page_size(); char line[512]; int n = 0; module_t *mm = NULL; svc_guest_range(&as, &size); for (int i = 0; i < g_nmod; i++) if (!strcmp(g_mod[i].name, "main") && !g_mod[i].nro) mm = &g_mod[i];
    FILE *f = fopen("/proc/self/maps", "re"); if (!f || !as || !mm) { if (f) fclose(f); return; }
    uint64_t lo = (uint64_t)(uintptr_t)as, hi = lo + size, ml = (uint64_t)(uintptr_t)mm->base, mh = ml + mm->size;
    while (n < 8 && fgets(line, sizeof line, f)) {
        unsigned long long a, b; char perm[5] = ""; if (sscanf(line, "%llx-%llx %4s", &a, &b, perm) != 3 || perm[0] != 'r' || perm[3] != 'p') continue;
        if (a < hi && b > lo) { if (a < lo) a = lo; if (b > hi) b = hi; } else if (a < mh && b > ml) { if (a < ml) a = ml; if (b > mh) b = mh; } else continue;
        for (uint64_t p = a, k; p < b && n < 8; p += k) {
            k = b - p < R_PIECE ? b - p : R_PIECE; if (mincore((void *)(uintptr_t)p, (size_t)k, g_core)) continue;
            uint64_t any = 0; for (uint64_t i = 0; i * pg < k; i++) any |= g_core[i] & 1; if (!any || plat_mem_read(p, g_piece, (size_t)k)) continue;
            for (uint64_t i = 0; i + 8 <= k && n < 8; i += 8) {
                if (pt_u64(g_piece + i) != to) continue;
                uint64_t w = p + i, v = 0, back = 8; n++; if (w >= ml && w < mh) { LOG("rules: %s is named by main+%#llx", name, (unsigned long long)(w - ml)); continue; }
                while (back <= 0x400 && !(!plat_mem_read(w - back, &v, 8) && v >= ml && v < mh)) back += 8;
                if (back <= 0x400) LOG("rules: %s is named by heap+%#llx, %#llx bytes into an object of main+%#llx at heap+%#llx", name, (unsigned long long)heap_off(w), (unsigned long long)back, (unsigned long long)(v - ml), (unsigned long long)heap_off(w - back));
                else LOG("rules: %s is named by heap+%#llx", name, (unsigned long long)heap_off(w));
            }
        }
    }
    fclose(f); if (!n) LOG("rules: nothing in the game's memory names %s by its address", name);
}

// ---------- The rules of the mods ----------
static void read_mods(void) {   // each folder's rules.txt; the first folder of the overlay is the one that wins, so it is read into the last set
    const char *ov = getenv("DM_ROMFS_OVERLAY"); char dir[R_MODS][600]; int n = 0; if (!ov) return;
    for (const char *p = ov; *p && n < R_MODS; ) { const char *e = strchr(p, ':'); size_t k = e ? (size_t)(e - p) : strlen(p); if (k && k < sizeof dir[0] - 12) { memcpy(dir[n], p, k); dir[n++][k] = 0; } p += k; if (*p) p++; }
    char *text = malloc(RU_FILE); if (!text) return;
    while (n--) {
        char path[640]; snprintf(path, sizeof path, "%s/rules.txt", dir[n]); FILE *f = fopen(path, "re"); if (!f) continue;
        size_t k = fread(text, 1, RU_FILE, f); fclose(f); ru_set *s = &g_set[g_nset]; s->op = g_ops[g_nset]; s->say = r_say; const char *mod = strrchr(dir[n], '/');
        LOG("rules: %s: %zu bytes of rules", mod ? mod + 1 : dir[n], k);
        if (ru_parse(s, text, k)) { if (!s->name[0]) snprintf(s->name, sizeof s->name, "%s", mod ? mod + 1 : dir[n]); g_nset++; } else LOG("[RED] rules: this file is left out");
    }
    free(text);
}
static int apply_mods(int again) {
    int all = 0;
    for (int i = 0; i < g_nset; i++) { int failed, n = ru_apply(&g_set[i], &k_rw, g_t, &failed); all += n; if (!again) LOG("%srules: %s: %d value%s changed%s", failed || g_set[i].bad ? "[RED] " : "", g_set[i].name, n, n == 1 ? "" : "s", failed || g_set[i].bad ? ", not every line of it could be followed (above)" : ""); }
    return all;
}
// Whether the game still reads the tables the rules were written into, with our values in them: looked at by one rule of each table, as a table is only ever set back whole.
// 0 yes, 1 the game's values are there again, 2 a table is somewhere else
static const ru_op *g_mark[RU_TABLES];
static void marks(void) { for (int i = 0; i < g_nset; i++) for (int k = 0; k < g_set[i].n; k++) { const ru_op *o = &g_set[i].op[k]; if (o->what == RU_SET && !o->all && g_t[o->table].at && pt_row(&k_mem, &g_t[o->table], o->row)) g_mark[o->table] = o; } }   // (the last one: no later rule changes it)
static int moved(void) {
    pt_table x; uint8_t c[4]; int r = 0;
    for (int i = 0; i < RU_TABLES; i++) {
        const pt_table *t = &g_t[i]; uint64_t row; if (!g_mark[i]) continue;
        if (!pt_look(&k_mem, t->at, &x) || strcmp(x.type, t->type) || x.rows != t->rows || !(row = pt_row(&k_mem, t, g_mark[i]->row))) return 2;
        if (ru_want(&k_mem, row, g_mark[i], c)) r = 1;
    }
    return r;
}

// ---------- The player ----------
// Where the player's numbers are, by the main build they were found in: a pointer in main, then one more at each step from the object reached; HP and FP are each the value now and the
// most it can be, 32 bits both
static const struct { const char *build; uint64_t at; uint32_t step[3], hp, fp; } k_player[] = {
    {"ae47a0f46afa8322153bc8541855a908", 0x4623660, {0x1eb90, 0x190, 0}, 0x160, 0x170},   // ELDEN RING Tarnished Edition 1.0.1: as its built-in cheats have them (dm/games/0400F5802371E000/cheats)
};
static int player(int row, uint64_t main_base, int32_t hp[2], int32_t fp[2], uint64_t *fp_at) {   // 1: a living character's numbers
    uint64_t p = 0; if (plat_mem_read(main_base + k_player[row].at, &p, 8)) return 0;
    for (int i = 0; i < 3; i++) if (!p || !dm_guest_as_contains((uintptr_t)p) || plat_mem_read(p + k_player[row].step[i], &p, 8)) return 0;
    if (!p || !dm_guest_as_contains((uintptr_t)p) || plat_mem_read(p + k_player[row].hp, hp, 8) || plat_mem_read(p + k_player[row].fp, fp, 8)) return 0;
    *fp_at = p + k_player[row].fp;
    return hp[1] > 0 && hp[1] < 1000000 && hp[0] > 0 && hp[0] <= hp[1] && fp[1] > 0 && fp[1] < 100000 && fp[0] >= 0 && fp[0] <= fp[1];
}

static void *rules_run(void *arg) {
    (void)arg; plat_thread_set_name("rules"); setpriority(PRIO_PROCESS, 0, 10);
    double t0 = now_s(); int ready = 0, bare = 0, row = -1; uint64_t base = 0;
    for (int i = 0; i < g_nmod; i++) if (!strcmp(g_mod[i].name, "main") && !g_mod[i].nro) { base = (uint64_t)(uintptr_t)g_mod[i].base; for (size_t k = 0; k < sizeof k_player / sizeof k_player[0]; k++) if (!strcmp(k_player[k].build, g_mod[i].build_id)) row = (int)k; }
    read_mods(); int every = 0; for (int i = 0; i < g_nset; i++) every |= g_set[i].tables;
    if (!g_nset) {   // no rules: only what there is, once, and only for a game known here
        if (row < 0) return NULL;
        sleep(30); double a = now_s(); look(&g_look); double b = now_s(); if (g_look.n) { look_pick(&g_look, 1, 1); look_log(&g_look, b - t0, b - a, 0); } return NULL;
    }
    for (int was = -1; !ready; ) {   // done when all are there, or nothing more has come for a while
        sleep(2); double a = now_s(); look(&g_look); double b = now_s(); bare = b - t0 > R_BARE_S; int have = look_pick(&g_look, bare, 0), late = b - t0 > R_GIVE_UP_S;
        if (have == RU_TABLES || (late && g_look.n == was)) { ready = look_pick(&g_look, bare, 1) > 0; look_log(&g_look, b - t0, b - a, every); if (!ready) { LOG("[RED] rules: none of the tables was found: no rule for them applies"); break; } }
        was = g_look.n;
    }
    if (ready) for (int i = 0; i < g_nset; i++) { ru_show(&g_set[i], &k_mem, g_t); for (int k = 0; k < g_set[i].n; k++) if (g_set[i].op[k].what == RU_POINTERS && g_t[g_set[i].op[k].table].at) pointers(ru_tables[g_set[i].op[k].table].name, g_t[g_set[i].op[k].table].at); }
    if (ready) apply_mods(0);
    int watch = ready, lost = 0; if (watch) marks(); double regen = 0, wait = 0, last = now_s(), checked = last, said = 0; for (int i = 0; i < g_nset; i++) if (g_set[i].fp_regen > 0) { regen = g_set[i].fp_regen; wait = g_set[i].fp_wait; }
    if (regen > 0 && row < 0) LOG("[RED] rules: where the player's FP is is not known for this version of the game: it does not come back over time");
    if (regen > 0 && row >= 0) LOG("rules: FP comes back: %g percent of the bar a second%s", regen, wait > 0 ? ", after a pause when it is spent" : "");
    if (!watch && row < 0) return NULL;
    ru_fp fp = {0}; long given = 0; int seen = 0, falls = 0; int32_t h[2] = {0}, f[2] = {0};   // h, f: the last numbers of a living character
    for (;;) {
        usleep(100000); double t = now_s(); int32_t hp[2], now[2]; uint64_t at;
        if (row >= 0 && player(row, base, hp, now, &at)) {
            if (seen && f[1] == now[1] && now[0] < f[0] && falls < 12) { falls++; LOG("rules: %d FP spent, %d of %d left%s", f[0] - now[0], now[0], now[1], falls == 12 ? " (not said again)" : ""); }
            memcpy(h, hp, sizeof h); memcpy(f, now, sizeof f);
            if (!seen) { seen = 1; said = t; LOG("rules: the player %.0f s after the start: HP %d of %d, FP %d of %d", t - t0, h[0], h[1], f[0], f[1]); }
            int32_t add = ru_fp_step(&fp, regen, wait, f[0], f[1], t - last); if (add > 0) { if (dm_guest_heap_swap32(at, (uint32_t)f[0], (uint32_t)(f[0] + add))) { given += add; f[0] += add; } else fp.last = f[0]; }   // (not when the game changed it in between)
        }
        last = t;
        if (seen && regen > 0 && t - said > 300) { LOG("rules: %ld FP came back in %.0f s, HP %d of %d, FP %d of %d now", given, t - said, h[0], h[1], f[0], f[1]); said = t; given = 0; }
        if (!watch || t - checked < 5) continue;
        checked = t; int m = moved(); if (!m) continue;
        if (m == 2) { look(&g_look); if (look_pick(&g_look, bare, 0) < RU_TABLES) { if (++lost < 24) continue; LOG("[RED] rules: the game's tables are gone from its memory and did not come back: the rules hold no longer"); watch = 0; continue; } lost = 0; }   // not all there yet: once more in 5 s
        int n = apply_mods(1); if (n) LOG("rules: %s: %d value%s changed once more", m == 2 ? "the game has unpacked its tables again" : "the game's own values were back", n, n == 1 ? "" : "s");
    }
    return NULL;
}
void dm_rules_start(void) {   // main.c, once the modules are loaded
    const char *e = getenv("DM_RULES"); pthread_t t;
    if (e && atoi(e) && !pthread_create(&t, NULL, rules_run, NULL)) pthread_detach(t);
}
#else
void dm_rules_start(void) {}
#endif
