// Rules of our own in the running game (rules.h, param_tables.h): once the game has unpacked its rule tables they are looked for in its memory, what the rules.txt of each mod that is on
// says is written into them, and FP comes back over time if one says so. The game's files are not opened and nothing of them is kept. One host thread of low priority does all of it.
//   DM_RULES=1   set by the launcher for a game that takes mods: the rules apply. Without any, one look half a minute in says what tables a game known here has, and nothing else is done
// The search reads the game's own memory only: pages it has written (mincore), in private mappings (what is shared with the GPU is read slowly and holds no tables), through the kernel's
// copy, which reports a page that is gone instead of faulting on it. It is repeated until the tables are all there, which is before the title screen. The game unpacks them anew when a
// save is loaded: the places where it keeps their addresses are watched, ten times a second, and the rules are in the new ones before it has used them for long
#include "dm.h"
#include "rules_look.h"
#include <stdatomic.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#if defined(__ANDROID__)
void svc_guest_range(uint8_t **base, size_t *size);   // hle_svc.c, both
int dm_guest_as_contains(uintptr_t a);

enum { R_TABLES = 512, R_PIECE = 1 << 20, R_PAGES = 16384, R_MODS = 8, R_INSTS = 64, R_CELLS = 16384, R_BARE_S = 60, R_GIVE_UP_S = 180 };
typedef struct { pt_table t[R_TABLES]; int n, over, bad; uint64_t bytes; } look_t;
static look_t g_look; static uint8_t g_piece[R_PIECE], g_core[R_PAGES], g_room[24 << 10];
static ru_inst g_x[R_INSTS]; static int g_nx;   // the tables rules name, as the game has them now
static ru_op g_ops[R_MODS][RU_OPS]; static ru_ask g_asks[R_MODS][RU_ASKS]; static ru_turn g_turns[R_MODS][RU_TURNS]; static ru_text g_texts[R_MODS][RU_TEXTS]; static char g_words[R_MODS][RU_WORDS]; static ru_set g_set[R_MODS]; static int g_nset; static uint8_t g_need[RU_TABLES];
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
// Every run of pages the game has written, in private mappings: pages that follow on are one run, as what is looked for may start at the end of one
void rules_walk(void (*run)(void *ctx, uint64_t lo, uint64_t hi), void *ctx) {
    uint8_t *as = NULL; size_t size = 0, pg = plat_page_size(); char line[512]; uint64_t from = 0, to = 0; svc_guest_range(&as, &size);
    FILE *f = fopen("/proc/self/maps", "re"); if (!f || !as) { if (f) fclose(f); return; }
    while (fgets(line, sizeof line, f)) {
        unsigned long long a, b; char perm[5] = ""; uint64_t lo = (uint64_t)(uintptr_t)as, hi = lo + size;
        if (sscanf(line, "%llx-%llx %4s", &a, &b, perm) != 3 || b <= lo || a >= hi || perm[0] != 'r' || perm[3] != 'p') continue;
        if (a < lo) a = lo; if (b > hi) b = hi;
        for (uint64_t p = a, n; p < b; p += n) {
            n = b - p < R_PAGES * pg ? b - p : R_PAGES * pg; if (mincore((void *)(uintptr_t)p, (size_t)n, g_core)) continue;
            for (uint64_t i = 0, j; i * pg < n; i = j) {
                for (j = i; j * pg < n && (g_core[j] & 1) == (g_core[i] & 1); ) j++;
                if (!(g_core[i] & 1)) continue;
                if (p + i * pg != to) { if (to > from) run(ctx, from, to); from = p + i * pg; }
                to = p + j * pg;
            }
        }
    }
    fclose(f); if (to > from) run(ctx, from, to);
}
static void look_run(void *ctx, uint64_t lo, uint64_t hi) { look_t *l = ctx; l->bad += pt_scan(&k_mem, lo, hi, g_piece, R_PIECE, look_hit, l); l->bytes += hi - lo; }
static void look(look_t *l) { memset(l, 0, sizeof *l); rules_walk(look_run, l); }
// The tables the rules name, among all found: 1 when each is there. A table with the game's list behind it is one its look-ups read. Without any such, bare_too takes the only one of its
// type: not at first, as it may be what the game is still unpacking its tables from. A table that was known already keeps what is known about it. What is there twice is sorted out
// afterwards (one_each)
static int look_pick(const look_t *l, int bare_too, int say) {
    static ru_inst x[R_INSTS]; int nx = 0, all = 1;
    for (int i = 0; i < RU_TABLES; i++) {
        const ru_table *r = &ru_tables[i]; int with = 0, bare = 0, other = 0, from = nx; pt_table first = {0}; if (!g_need[i]) continue;
        for (int k = 0; k < l->n; k++) {
            const pt_table *t = &l->t[k]; if (strcmp(t->type, r->type) || (r->has >= 0 && pt_place(&k_mem, t, r->has) < 0)) continue;
            if (t->row_size != r->row_size) { other++; if (say) LOG("[RED] rules: %s has rows of %u bytes here, not %u: a version of the game these rules do not know, not used", r->name, t->row_size, r->row_size); continue; }
            if (!pt_sound(&k_mem, t, g_room)) { other++; if (say) LOG("[RED] rules: %s does not agree with itself: not used", r->name); continue; }   // (or the game is still filling it: looked at again)
            if (!t->list) { if (!bare++) first = *t; continue; }
            with++; if (nx < R_INSTS) { memset(&x[nx], 0, sizeof x[0]); x[nx].t = *t; x[nx++].name = (uint8_t)i; }
        }
        if (!with && bare == 1 && bare_too && nx < R_INSTS) { memset(&x[nx], 0, sizeof x[0]); x[nx].t = first; x[nx++].name = (uint8_t)i; if (say) LOG("rules: %s has no list of the game's behind it, it is the only one of its type", r->name); }
        if (say && !with && bare > 1) LOG("[RED] rules: %d tables look like %s, none has the game's list: not used", bare, r->name);
        if (say && !with && !bare && !other) LOG("[RED] rules: no table %s", r->name);
        all &= nx > from;
    }
    for (int i = 0; i < nx; i++) for (int k = 0; k < g_nx; k++) if (g_x[k].name == x[i].name && g_x[k].t.at == x[i].t.at && g_x[k].t.rows == x[i].t.rows && !ru_gone(&k_mem, &g_x[k])) { x[i] = g_x[k]; break; }
    memcpy(g_x, x, sizeof x); g_nx = nx; return all;
}
static uint64_t heap_off(uint64_t a) { uint64_t b = 0; size_t n = 0; dm_guest_heap_range(&b, &n); return b && a >= b ? a - b : a; }
static void look_log(const look_t *l, double at, double took, int every) {
    LOG("rules: %d rule tables in the game's memory %.0f s after the start (this look: %.2f s, %.0f MiB read%s)", l->n, at, took, l->bytes / 1048576.0, l->bad ? ", some pages went away" : "");
    for (int i = 0; i < g_nx; i++) { const pt_table *t = &g_x[i].t; LOG("rules: %s: %u rows of %u bytes, IDs %d to %d, form %02x %02x %02x, heap+%#llx", ru_tables[g_x[i].name].name, t->rows, t->row_size, t->first, t->last, t->form[1], t->form[2], t->form[3], (unsigned long long)heap_off(t->at)); }
    if (!every) return;
    char b[240] = ""; for (int k = 0; k < l->n; k++) {
        char one[96]; snprintf(one, sizeof one, "%s%s %ux%u%s", b[0] ? ", " : "", l->t[k].type, l->t[k].rows, l->t[k].row_size, l->t[k].list ? "" : " (no list)");
        if (strlen(b) + strlen(one) + 1 > sizeof b) { LOG("rules: all: %s", b); b[0] = 0; memmove(one, one + 2, strlen(one) - 1); }
        strcat(b, one);
    }
    if (b[0]) LOG("rules: all: %s", b);
}
// Where the game keeps the tables' addresses: every word of its memory that is one of them. The first in an object of a class of main's (a table's address is 0x50 into it) is the one the
// game's look-ups go by: once another address stands there, the game has other tables. say: each table's places for the log ("show pointers")
static uint8_t g_held[RU_TABLES];   // the tables of which one has been seen held so
static void holders(int say) {
    uint8_t *as = NULL; size_t size = 0, pg = plat_page_size(); char line[512]; module_t *mm = NULL; static uint8_t maybe[1024]; int shown[R_INSTS] = {0}; svc_guest_range(&as, &size);
    for (int i = 0; i < g_nmod; i++) if (!strcmp(g_mod[i].name, "main") && !g_mod[i].nro) mm = &g_mod[i];
    FILE *f = fopen("/proc/self/maps", "re"); if (!f || !as || !mm) { if (f) fclose(f); return; }
    uint64_t lo = (uint64_t)(uintptr_t)as, hi = lo + size, ml = (uint64_t)(uintptr_t)mm->base, mh = ml + mm->size; memset(maybe, 0, sizeof maybe);
    for (int i = 0; i < g_nx; i++) { maybe[g_x[i].t.at >> 4 & 1023] = 1; g_x[i].holder = 0; }
    while (fgets(line, sizeof line, f)) {
        unsigned long long a, b; char perm[5] = ""; if (sscanf(line, "%llx-%llx %4s", &a, &b, perm) != 3 || perm[0] != 'r' || perm[3] != 'p') continue;
        if (a < hi && b > lo) { if (a < lo) a = lo; if (b > hi) b = hi; } else if (say && a < mh && b > ml) { if (a < ml) a = ml; if (b > mh) b = mh; } else continue;
        for (uint64_t p = a, k; p < b; p += k) {
            k = b - p < R_PIECE ? b - p : R_PIECE; if (mincore((void *)(uintptr_t)p, (size_t)k, g_core)) continue;
            uint64_t any = 0; for (uint64_t i = 0; i * pg < k; i++) any |= g_core[i] & 1; if (!any || plat_mem_read(p, g_piece, (size_t)k)) continue;
            for (uint64_t i = 0; i + 8 <= k; i += 8) {
                uint64_t v = pt_u64(g_piece + i), w = p + i, c = 0; if (!v || !maybe[v >> 4 & 1023]) continue;
                int j = 0; while (j < g_nx && g_x[j].t.at != v) j++;
                if (j == g_nx) continue;
                const char *name = ru_tables[g_x[j].name].name; if (w >= ml && w < mh) { if (shown[j]++ < 8) LOG("rules: %s is named by main+%#llx", name, (unsigned long long)(w - ml)); continue; }
                int classy = !plat_mem_read(w - 0x50, &c, 8) && c >= ml && c < mh; if (classy && !g_x[j].holder) { g_x[j].holder = w; g_held[g_x[j].name] = 1; }
                if (!say || shown[j]++ >= 8) continue;
                uint64_t back = 8; while (back <= 0x400 && !(!plat_mem_read(w - back, &c, 8) && c >= ml && c < mh)) back += 8;
                if (back <= 0x400) LOG("rules: %s is named by heap+%#llx, %#llx bytes into an object of main+%#llx at heap+%#llx", name, (unsigned long long)heap_off(w), (unsigned long long)back, (unsigned long long)(c - ml), (unsigned long long)heap_off(w - back));
                else LOG("rules: %s is named by heap+%#llx", name, (unsigned long long)heap_off(w));
            }
        }
    }
    fclose(f); if (say) for (int i = 0; i < g_nx; i++) if (!shown[i]) LOG("rules: nothing in the game's memory names %s by its address", ru_tables[g_x[i].name].name);
}

// Of a table the game has once there may be two for a while, the one before and the one after it has unpacked them anew: only what the game holds by its address counts
static void one_each(int say) {
    for (int i = 0; i < RU_TABLES; i++) {
        int n = 0, held = 0, k = 0, kept = 0; if (ru_tables[i].every) continue;
        for (int j = 0; j < g_nx; j++) if (g_x[j].name == i) { n++; held += g_x[j].holder != 0; }
        if (n < 2) continue;
        for (int j = 0; j < g_nx; j++) { int drop = g_x[j].name == i && (held ? !g_x[j].holder : kept); if (g_x[j].name == i && !drop) kept++; if (!drop) { if (k != j) g_x[k] = g_x[j]; k++; } }
        g_nx = k; if (say) LOG("rules: %d tables look like %s, %d used: %s", n, ru_tables[i].name, kept, held ? "the game names no other by its address" : "[RED] the first, as the game names none of them by its address");
    }
}

// ---------- The rules of the mods ----------
static void read_mods(void) {   // each folder's rules.txt; the first folder of the overlay is the one that wins, so it is read into the last set
    const char *ov = getenv("DM_ROMFS_OVERLAY"); char dir[R_MODS][600]; int n = 0; if (!ov) return;
    for (const char *p = ov; *p && n < R_MODS; ) { const char *e = strchr(p, ':'); size_t k = e ? (size_t)(e - p) : strlen(p); if (k && k < sizeof dir[0] - 12) { memcpy(dir[n], p, k); dir[n++][k] = 0; } p += k; if (*p) p++; }
    char *text = malloc(RU_FILE); if (!text) return;
    while (n--) {
        char path[640]; snprintf(path, sizeof path, "%s/rules.txt", dir[n]); FILE *f = fopen(path, "re"); if (!f) continue;
        size_t k = fread(text, 1, RU_FILE, f); fclose(f); ru_set *s = &g_set[g_nset]; s->op = g_ops[g_nset]; s->ask = g_asks[g_nset]; s->turn = g_turns[g_nset]; s->text = g_texts[g_nset]; s->words = g_words[g_nset]; s->say = r_say; const char *mod = strrchr(dir[n], '/');
        LOG("rules: %s: %zu bytes of rules", mod ? mod + 1 : dir[n], k);
        if (ru_parse(s, text, k)) { if (!s->name[0]) snprintf(s->name, sizeof s->name, "%s", mod ? mod + 1 : dir[n]); g_nset++; } else LOG("[RED] rules: this file is left out");
    }
    free(text);
    for (int i = 0; i < g_nset; i++) for (int k = 0; k < g_nset; k++) if (k != i && g_set[k].replaces[0] && !strcmp(g_set[k].replaces, g_set[i].name)) { LOG("rules: %s is left out: %s is on, which replaces it", g_set[i].name, g_set[k].name); g_nset--; for (int j = i; j < g_nset; j++) g_set[j] = g_set[j + 1]; i = -1; break; }
    for (int i = 0; i < g_nset; i++) {   // the tables they are about
        const ru_set *q = &g_set[i]; for (int k = 0; k < q->n; k++) { g_need[q->op[k].table] = 1; if (q->op[k].from) g_need[q->op[k].from - 1] = 1; }
        for (int k = 0; k < q->ntext; k++) g_need[q->text[k].table] = 1;
        if (q->effects) g_need[ru_table_at("SpEffectParam", 13)] = 1;
    }
}
static int apply_mods(int again) {   // into the tables that do not have them
    int all = 0, bad;
    for (int i = 0; i < g_nset; i++) { int failed, n = ru_apply(&g_set[i], &k_rw, g_x, g_nx, 0, NULL, &failed); all += n; bad = failed || g_set[i].bad; if (!again) LOG("%srules: %s: %d value%s changed%s", bad ? "[RED] " : "", g_set[i].name, n, n == 1 ? "" : "s", bad ? ", not every line of it could be followed (above)" : ""); }
    for (int i = 0; i < g_nx; i++) g_x[i].set = 1;
    return all;
}

// ---------- Trying one thing after another ----------
// A file's turns, for measurements: the game's own for a while, then a turn's changes for as long, and so on; what each part of it cost goes to the log, and at the end each turn beside the
// parts before and after it. The first seconds of a part do not count, and near its end one frame is timed pass by pass (DM_VK_GPUPROF)
uint64_t vka_frame(void); double mtl_gpu_ms(uint64_t f); void mtl_stats(uint64_t *passes, uint64_t *draws); void vka_worker_waits(uint64_t *room_ns, uint64_t *sub_ns); extern uint64_t vka_n_rp;
void dm_gfx_ctl_env(const char *key, const char *val); void nxhost_er_quality(int cmd, char *out, size_t size); int dm_main_tid(void); int dm_er_quality_log(const char *const name[13]);
enum { T_GPU = 4096 };
typedef struct { double fps, gpu, lo, hi, draws, passes, rec, main; } cost;
static struct { const ru_set *s; int k, on, half, prof; double begin; cost c[2 * RU_TURNS + 1]; ru_undo u; char was[RU_SWITCHES][24]; } g_tn;   // k: the part, even ones the game's own; half: 1 counting, 2 counted
static struct { double t, gpu[T_GPU]; uint64_t frame, draws, passes, rec, main, seen; int n; } g_st; static ru_cell g_cells[R_CELLS];
static uint64_t main_ns(void) { char p[64], b[64]; unsigned long long v = 0; int t = dm_main_tid(); snprintf(p, sizeof p, "/proc/self/task/%d/schedstat", t); FILE *f = t ? fopen(p, "re") : NULL; if (f) { if (fgets(b, sizeof b, f)) v = strtoull(b, NULL, 10); fclose(f); } return v; }
static int by_size(const void *a, const void *b) { double x = *(const double *)a, y = *(const double *)b; return x < y ? -1 : x > y; }
static void count_begin(double t) { g_st.t = t; g_st.frame = g_st.seen = vka_frame(); mtl_stats(NULL, &g_st.draws); g_st.passes = vka_n_rp; vka_worker_waits(NULL, &g_st.rec); g_st.main = main_ns(); g_st.n = 0; }
static void count_step(void) { uint64_t f = vka_frame(); for (; g_st.seen + 10 < f; g_st.seen++) { double ms = mtl_gpu_ms(g_st.seen); if (ms >= 0 && g_st.n < T_GPU) g_st.gpu[g_st.n++] = ms; } }   // (a frame's time comes a few frames later)
static cost count_end(double t) {
    cost c = {0}; count_step(); uint64_t d = 0, r = 0, m = main_ns(), f = vka_frame(); mtl_stats(NULL, &d); vka_worker_waits(NULL, &r); double n = f > g_st.frame ? (double)(f - g_st.frame) : 1; qsort(g_st.gpu, (size_t)g_st.n, sizeof g_st.gpu[0], by_size);
    c.fps = n / (t - g_st.t); if (g_st.n) { c.gpu = g_st.gpu[g_st.n / 2]; c.lo = g_st.gpu[g_st.n / 10]; c.hi = g_st.gpu[g_st.n * 9 / 10]; }
    c.draws = (double)(d - g_st.draws) / n; c.passes = (double)(vka_n_rp - g_st.passes) / n; c.rec = (double)(r - g_st.rec) / 1e6 / n; c.main = (double)(m - g_st.main) / 1e6 / n; return c;
}
static const char *part_name(void) { return g_tn.k & 1 ? g_tn.s->turn[g_tn.k / 2].name : "the game's own"; }
static void turn_on(void) {
    const ru_turn *t = &g_tn.s->turn[g_tn.k / 2]; char out[200]; int failed; g_tn.on = 1; g_tn.u = (ru_undo){g_cells, 0, R_CELLS}; ru_apply(g_tn.s, &k_rw, g_x, g_nx, g_tn.k / 2 + 1, &g_tn.u, &failed);
    for (int i = 0; i < RU_LEVELS; i++) if (t->level[i] >= 0) nxhost_er_quality(10 + i * 5 + t->level[i], out, sizeof out);
    for (int i = 0; i < t->nsw; i++) { const char *e = getenv(t->sw[i].name); snprintf(g_tn.was[i], sizeof g_tn.was[i], "%s", e ? e : ""); dm_gfx_ctl_env(t->sw[i].name, t->sw[i].value); }
}
static void turn_off(void) {
    const ru_turn *t = &g_tn.s->turn[g_tn.k / 2]; char out[200]; int level = 0; g_tn.on = 0; ru_back(&k_rw, g_x, g_nx, &g_tn.u);
    for (int i = 0; i < RU_LEVELS; i++) level |= t->level[i] >= 0;
    if (level) nxhost_er_quality(1, out, sizeof out);   // all of them as the game has them
    for (int i = 0; i < t->nsw; i++) dm_gfx_ctl_env(t->sw[i].name, g_tn.was[i]);
}
static void turns_end(void) {
    LOG("rules: the turns are over. Each beside the parts before and after it:");
    for (int i = 0; i < g_tn.s->nturn; i++) {
        const cost *c = &g_tn.c[2 * i + 1], *a = c - 1, *b = c + 1; double g = (a->gpu + b->gpu) / 2, m = (a->main + b->main) / 2, d = (a->draws + b->draws) / 2;
        LOG("rules: %-28s GPU %5.1f ms, without %5.1f (%+.0f %%); main thread %4.1f ms, without %4.1f (%+.0f %%); draws %4.0f, without %4.0f; %.1f fps", g_tn.s->turn[i].name, c->gpu, g, g > 0 ? 100 * (c->gpu / g - 1) : 0, c->main, m, m > 0 ? 100 * (c->main / m - 1) : 0, c->draws, d, c->fps);
    }
}
static void turns_step(double t) {
    const ru_set *s = g_tn.s; if (!s) return;
    double in = t - g_tn.begin, hold = s->hold;
    if (!g_tn.half && in >= hold * 0.3) { g_tn.half = 1; count_begin(t); }
    if (g_tn.half == 1) count_step();
    if (g_tn.half == 1 && in >= hold * 0.8) {
        cost c = g_tn.c[g_tn.k] = count_end(t); g_tn.half = 2;
        LOG("rules: part %d of %d, %s: %.1f fps, GPU %.1f ms a frame (%.1f to %.1f), %.0f draws in %.0f passes, recording %.1f ms, main thread %.1f ms", g_tn.k + 1, 2 * s->nturn + 1, part_name(), c.fps, c.gpu, c.lo, c.hi, c.draws, c.passes, c.rec, c.main);
        dm_gfx_ctl_env("DM_VK_GPUPROF_LIST", g_tn.k && g_tn.k < 2 * s->nturn ? "" : "1"); dm_gfx_ctl_env("DM_VK_GPUPROF", "30"); g_tn.prof = 1;   // the first and the last part with every step
    }
    if (g_tn.prof && in >= hold * 0.8 + 0.7) { g_tn.prof = 0; dm_gfx_ctl_env("DM_VK_GPUPROF", ""); }
    if (in < hold) return;
    if (g_tn.on) turn_off();
    if (g_tn.prof) { g_tn.prof = 0; dm_gfx_ctl_env("DM_VK_GPUPROF", ""); }
    if (++g_tn.k > 2 * s->nturn) { turns_end(); g_tn.s = NULL; return; }
    g_tn.begin = t; g_tn.half = 0; LOG("rules: part %d of %d: %s", g_tn.k + 1, 2 * s->nturn + 1, part_name()); if (g_tn.k & 1) turn_on();
}
static void turns_begin(double t) {
    for (int i = 0; i < g_nset && !g_tn.s; i++) if (g_set[i].nturn) g_tn.s = &g_set[i];
    if (!g_tn.s) return;
    g_tn.k = 0; g_tn.begin = t; g_tn.half = 0; LOG("rules: %s: %d turns of %.0f s with the game's own between them, %.0f s in all: the picture should show the same all the time", g_tn.s->name, g_tn.s->nturn, g_tn.s->hold, (2 * g_tn.s->nturn + 1) * g_tn.s->hold);
    if (getenv("DM_ER_GRAPHICS")) LOG("rules: the picture settings chosen in the app are not kept through the turns: \"the game's own\" are its original ones");
    LOG("rules: part 1 of %d: the game's own", 2 * g_tn.s->nturn + 1);
}

// ---------- The tables move ----------
// Ten times a second: are the rules still in the tables the game reads? What has been set back or is somewhere else now gets them again. While no player is there (hurry) the places where the
// game keeps the tables' addresses are looked at a hundred times a second: a world that is loaded is made from the tables, and what it has made of them by then stays
static struct { double next, since, again, hold; int tries, looks, holds; } g_mv;
static int moved(void) { uint64_t at; for (int i = 0; i < g_nx; i++) if (g_x[i].holder && !plat_mem_read(g_x[i].holder, &at, 8) && at != g_x[i].t.at) return 1; return 0; }
static void tables_step(double t, double t0, int bare, int hurry) {
    if (t < g_mv.next && !(hurry && !g_mv.since && moved())) return;
    int back = 0, lost = 0, loose = 0, bound = 1; g_mv.next = t + 0.1; rl_pages_open();
    for (int i = 0; i < g_nx; i++) {
        ru_inst *x = &g_x[i]; uint64_t at = 0; pt_table q; int gone; loose |= g_held[x->name] && !x->holder; bound &= x->holder || g_held[x->name] || ru_tables[x->name].every;
        if (x->holder && !plat_mem_read(x->holder, &at, 8) && at != x->t.at) {   // the game has another one now
            if (at && !(at & 15) && dm_guest_as_contains((uintptr_t)at) && pt_look(&k_mem, at, &q) && !strcmp(q.type, x->t.type) && q.row_size == x->t.row_size && q.list && pt_sound(&k_mem, &q, g_room)) { x->t = q; x->set = 0; x->nmark = 0; back++; } else lost++;
        } else if ((gone = ru_gone(&k_mem, x))) {
            if (gone == 1 && ++x->again > 40) { x->nmark = 0; LOG("[RED] rules: the game keeps changing %s itself: what it has there now stays", ru_tables[x->name].name); continue; }   // not a table set back whole: a value that is multiplied would grow each time
            x->set = 0; if (gone == 1) back++; else lost++;
        }
    }
    if (loose && !lost && t > g_mv.again) { lost = 1; g_mv.again = t + (g_mv.looks++ < 60 ? hurry ? 0.3 : 1.5 : 30); }   // whole still, but no longer what the game holds: the new ones are on their way
    if (!bound && !back && !lost && g_mv.holds < 6 && t > g_mv.hold) { if (g_mv.hold > 0) { lost = 1; g_mv.holds++; } g_mv.hold = t + (2 << g_mv.holds); }   // found before the game had noted where it is: without that place it would not be seen that the game has another one
    if (!back && !lost) return;
    if (!g_mv.since) g_mv.since = t;
    if (lost) {
        look(&g_look); if (!look_pick(&g_look, bare, 0)) { g_mv.next = t + (++g_mv.tries < 120 ? hurry ? 0.1 : 0.5 : 10); if (g_mv.tries == 120) LOG("[RED] rules: some of the game's tables are gone from its memory and have not come back: looked for more seldom now"); if (!back) { rl_tables(NULL, 0, g_x, g_nx); return; } }
        else { holders(0); one_each(0); g_mv.tries = 0; }
        back = 0; for (int i = 0; i < g_nx; i++) back += !g_x[i].set; if (!back) { if (!loose) g_mv.since = 0; return; }
    }
    int turn = g_tn.on; if (turn) ru_back(&k_rw, g_x, g_nx, &g_tn.u);
    int n = apply_mods(1); if (turn) { int failed; ru_apply(g_tn.s, &k_rw, g_x, g_nx, g_tn.k / 2 + 1, &g_tn.u, &failed); }
    if (n) LOG("rules: %.1f s after the start the game has %s: %d value%s changed once more, %.2f s after it was seen", t - t0, lost ? "unpacked its tables again" : "set tables back or moved them", n, n == 1 ? "" : "s", now_s() - g_mv.since);
    g_mv.since = 0; rl_tables(g_set, g_nset, g_x, g_nx); rs_tables(&k_rw, g_x, g_nx);
}

// ---------- The player ----------
// Where the player's numbers are, by the main build they were found in: a pointer in main to the object with every character, then one more at each step from the object reached; HP and FP are
// each the value now and the most it can be, 32 bits both. The object after the first step is the player's character. form: where the rest is (summons.h)
static const struct { const char *build; uint64_t at; uint32_t step[3], hp, fp; sm_form form; } k_player[] = {
    {"ae47a0f46afa8322153bc8541855a908", 0x4623660, {0x1eb90, 0x190, 0}, 0x160, 0x170,   // ELDEN RING Tarnished Edition 1.0.1: as its built-in cheats have them (dm/games/0400F5802371E000/cheats)
     {.player = 0x1eb90, .caller = 0x1ebc0, .handle = 8, .row = 0x60, .team = 0x6c, .effects = 0x178, .hit_by = 0x180, .parts = 0x190, .hp = 0x160, .mover = 0x68, .spot = 0x70, .step = 0xb0, .every = 0xb4, .forced = 0x1c4}},
};
static int player(int row, uint64_t main_base, int32_t hp[2], int32_t fp[2], uint64_t *fp_at, uint64_t who[2]) {   // 1: a living character's numbers. who: the object with every character, the player's
    uint64_t p = 0; who[0] = who[1] = 0; hp[0] = hp[1] = 0; if (plat_mem_read(main_base + k_player[row].at, &p, 8)) return 0;
    for (int i = 0; i < 3; i++) { if (!i) who[0] = p; if (!p || !dm_guest_as_contains((uintptr_t)p) || plat_mem_read(p + k_player[row].step[i], &p, 8)) return 0; if (!i) who[1] = p; }
    if (!p || !dm_guest_as_contains((uintptr_t)p) || plat_mem_read(p + k_player[row].hp, hp, 8) || plat_mem_read(p + k_player[row].fp, fp, 8)) return 0;
    *fp_at = p + k_player[row].fp;
    return hp[1] > 0 && hp[1] < 1000000 && hp[0] > 0 && hp[0] <= hp[1] && fp[1] > 0 && fp[1] < 100000 && fp[0] >= 0 && fp[0] <= fp[1];
}

static void *rules_run(void *arg) {
    (void)arg; plat_thread_set_name("rules"); setpriority(PRIO_PROCESS, 0, 10);
    double t0 = now_s(); int ready = 0, bare = 0, row = -1; uint64_t base = 0;
    for (int i = 0; i < g_nmod; i++) if (!strcmp(g_mod[i].name, "main") && !g_mod[i].nro) { base = (uint64_t)(uintptr_t)g_mod[i].base; rl_open(&g_mod[i]); for (size_t k = 0; k < sizeof k_player / sizeof k_player[0]; k++) if (!strcmp(k_player[k].build, g_mod[i].build_id)) row = (int)k; }
    read_mods(); int every = 0, pointers = 0, levels = 0, code = 0; for (int i = 0; i < g_nset; i++) { every |= g_set[i].tables; levels |= g_set[i].quality; code |= g_set[i].nask; for (int k = 0; k < g_set[i].n; k++) pointers |= g_set[i].op[k].what == RU_POINTERS; }
    if (!g_nset) {   // no rules: only what there is, once, and only for a game known here
        if (row < 0) return NULL;
        memset(g_need, 1, sizeof g_need); sleep(30); double a = now_s(); look(&g_look); double b = now_s(); if (g_look.n) { look_pick(&g_look, 1, 1); look_log(&g_look, b - t0, b - a, 0); } return NULL;
    }
    rs_open(g_set, g_nset, row < 0 ? NULL : &k_player[row].form); rs_need(g_need); rw_open(g_set, g_nset); int wanted = 0; for (int i = 0; i < RU_TABLES; i++) wanted += g_need[i];
    for (int was = -1; wanted && !ready; ) {   // done when each is there and no more have come since the look before, or nothing has come for a while
        sleep(1); double a = now_s(); look(&g_look); double b = now_s(); bare = b - t0 > R_BARE_S; int all = look_pick(&g_look, bare, 0), same = g_look.n == was, late = b - t0 > R_GIVE_UP_S;
        if (same && (all || late)) { look_pick(&g_look, bare, 1); ready = g_nx > 0; look_log(&g_look, b - t0, b - a, every); if (!ready) { LOG("[RED] rules: none of the tables was found: no rule for them applies"); break; } }
        was = g_look.n; if (!g_look.n) sleep(1);
    }
    if (ready) { holders(pointers); one_each(1); for (int i = 0; i < g_nset; i++) ru_show(&g_set[i], &k_mem, g_x, g_nx); rs_before(&k_rw, g_x, g_nx); apply_mods(0); rl_tables(g_set, g_nset, g_x, g_nx); rs_tables(&k_rw, g_x, g_nx); }
    if (code) for (int i = 0; i < g_nset; i++) rl_code(&g_set[i]);
    double regen = 0, wait = 0, last = now_s(), said = 0, came = 0, came_at = 0, begin = 25; int turns = 0; for (int i = 0; i < g_nset; i++) { if (g_set[i].fp_regen > 0) { regen = g_set[i].fp_regen; wait = g_set[i].fp_wait; } if (g_set[i].nturn) { turns = 1; begin = g_set[i].begin; } }
    if ((regen > 0 || turns) && row < 0) LOG("[RED] rules: where the player's numbers are is not known for this version of the game: FP does not come back over time, and no turns are taken");
    if (regen > 0 && row >= 0) LOG("rules: FP comes back: %g percent of the bar a second%s", regen, wait > 0 ? ", after a pause when it is spent" : "");
    if (!ready && row < 0) return NULL;
    ru_fp fp = {0}; long given = 0; int seen = 0, falls = 0, away = 1; int32_t h[2] = {0}, f[2] = {0};   // h, f: the last numbers of a living character
    for (;;) {
        usleep(away && ready ? 10000 : rl_busy() || rs_on() ? 20000 : 100000); double t = now_s(); int32_t hp[2] = {0}, now[2]; uint64_t at, who[2] = {0}; int there = row >= 0 && player(row, base, hp, now, &at, who);
        if (ready) tables_step(t, t0, bare, away);
        away = !who[1];
        if (there) {
            if (seen && f[1] == now[1] && now[0] < f[0] && falls < 12) { char why[48]; falls++; snprintf(why, sizeof why, "%d FP spent", f[0] - now[0]); LOG("rules: %.1f s: %s, %d of %d left%s", t - t0, why, now[0], now[1], falls == 12 ? " (not said again)" : ""); rl_moment(g_set, g_nset, t - t0, who[1], why); }
            memcpy(h, hp, sizeof h); memcpy(f, now, sizeof f);
            if (!seen) { seen = 1; came = came_at = said = t; LOG("rules: the player %.0f s after the start: HP %d of %d, FP %d of %d", t - t0, h[0], h[1], f[0], f[1]); }
            int32_t add = ru_fp_step(&fp, regen, wait, f[0], f[1], t - last); if (add > 0) { if (dm_guest_heap_swap32(at, (uint32_t)f[0], (uint32_t)(f[0] + add))) { given += add; f[0] += add; } else fp.last = f[0]; }   // (not when the game changed it in between)
        }
        last = t; rl_step(t - t0, there ? who[1] : 0); if (ready) rs_step(t - t0, who[0], who[1], hp); rw_step(t - t0, there && seen ? t - came_at : -1, rs_out());
        if (ready && there && t - came_at > 3) rt_step(t, g_set, g_nset, &k_rw, g_x, g_nx, g_piece, R_PIECE);
        if (seen && regen > 0 && t - said > 300) { LOG("rules: %ld FP came back in %.0f s, HP %d of %d, FP %d of %d now", given, t - said, h[0], h[1], f[0], f[1]); said = t; given = 0; }
        if (seen && came && t - came > begin) { came = 0; rl_moment(g_set, g_nset, t - t0, who[1], "in the world"); if (levels && !dm_er_quality_log(ru_quality)) LOG("rules: the game's picture settings are not where they are in the version known here"); if (turns) turns_begin(t); }
        turns_step(t);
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
