// Looking at the game while it plays, for the log of a rules file that asks (rules_look.h, rules.h "Asking the log"): the effects on the player, the places in the game's code that read a
// table, pieces of that code, bytes of its memory. Nothing of the game is changed and nothing is kept but the log, which then holds pieces of the player's own copy of the game: it is for
// the one who works on the rules, not for the public. Only what a file asks for runs.
//   Readers: the pages that lie wholly inside the rows asked about lose their access for a moment; the first instruction that reads there faults, is noted with the calls that led to it, and
//   goes on with the page open again. The rules thread shuts it again a few hundredths of a second later, but only while the game still holds that very table: memory it has given back may
//   by then be a buffer that the kernel reads, and the kernel does not fault, it fails. Where the game holds a table has to be known for that, or the table is not watched.
//   Effects: each active effect of a character is a small object in a chain, with the address of its row in the table. The chain is found from the player's object by those addresses
#include "dm.h"
#include "code_find.h"
#include "rules_look.h"
#include <errno.h>
#include <stdatomic.h>
#include <sys/mman.h>

#if defined(__ANDROID__)
int dm_guest_as_contains(uintptr_t a); void dm_fault_hook_register(int (*fn)(void *addr, int is_write, void *uc)); void dm_guest_write_prep_register(void (*fn)(void *addr, size_t len));
int nvn_dirty_tracked(const void *addr, size_t len);   // nvn_dirty.c

static const module_t *g_main; static cf_code g_code; static uint64_t g_mask = ~0ull;
static int rd(uint64_t a, void *out, size_t n) { return plat_mem_read(a, out, n); }
static int rd_(void *c, uint64_t a, void *out, size_t n) { (void)c; return plat_mem_read(a, out, n); }
static const pt_mem k_m = {rd_, NULL};
static int heap(uint64_t a) { return a && !(a & 7) && dm_guest_as_contains((uintptr_t)a); }
static uint64_t in_main(uint64_t a) { uint64_t b = (uint64_t)(uintptr_t)g_main->base; a &= g_mask; return a >= b && a - b < g_main->text_end ? a - b : 0; }   // a place in main's code, without a signature the processor put on a return address; 0: none

void rl_open(const module_t *m) {
    g_main = m; uint64_t b = (uint64_t)(uintptr_t)m->base; g_mask = b >> 39 ? 0xffffffffffffull : 0x7fffffffffull;   // (a signature uses the bits above the highest address a process can have)
    if (m->text_end && !cf_open(&g_code, m->base, m->size, m->text_end)) LOG("rules: this game's main names no functions: its code is shown around a place only");
}

// ---------- The game's code ----------
enum { L_FNS = 400, L_WORDS = 60000, L_LONG = 1500 };
static struct { uint64_t fn[L_FNS]; int n, words, full; } g_out;
static void words_out(uint64_t a, uint64_t e) {
    for (; a < e; a += 128) { char b[32 * 9 + 8]; size_t n = 0; for (uint64_t k = a; k < e && k < a + 128; k += 4) n += (size_t)snprintf(b + n, sizeof b - n, " %08x", cf_u32(g_main->base + k)); LOG("rules:  %llx:%s", (unsigned long long)a, b); }
}
static void code_out(uint64_t off, const char *why) {   // the function around a place, once; a long one only in part
    uint64_t s, e; if (!g_main || !off || off >= g_main->text_end) return;
    int whole = cf_fn(&g_code, off, &s, &e); if (!whole) { s = off > 256 ? (off - 256) & ~3ull : 0; e = off + 256 < g_main->text_end ? (off + 256) & ~3ull : g_main->text_end; }
    uint64_t first = s; for (int i = 0; i < g_out.n; i++) if (g_out.fn[i] == first && (e - s) / 4 <= L_LONG) return;
    if ((e - s) / 4 > L_LONG) { uint64_t lo = off > s + 1200 ? (off - 1200) & ~3ull : s, hi = off + 2400 < e ? (off + 2400) & ~3ull : e; s = lo; e = hi; whole = 2; }
    int n = (int)((e - s) / 4); if (g_out.n == L_FNS || g_out.words + n > L_WORDS) { if (!g_out.full++) LOG("rules: enough of the game's code is in this log: no more"); return; }
    g_out.fn[g_out.n++] = first; g_out.words += n;
    LOG("rules: code main+%#llx, %d instructions%s (%s)", (unsigned long long)first, n, whole == 2 ? ", a part of it" : whole ? "" : ", around the place", why); words_out(s, e);
}
void rl_code_at(uint64_t place, const char *why) { code_out(place, why); }
typedef struct { uint32_t number; int n; uint64_t at[8]; } calls_t;
static void call_hit(void *ctx, uint64_t off) {
    calls_t *c = ctx; uint64_t s = 0, e = 0; if (c->n < 8) c->at[c->n] = off; if (c->n++ >= 60) return;
    int fn = cf_fn(&g_code, off, &s, &e); uint64_t lo = off > 40 ? off - 40 : 0, hi = off + 88 < g_main->text_end ? off + 88 : g_main->text_end; if (fn && lo < s) lo = s; if (fn && hi > e) hi = e;
    LOG("rules: %u at main+%#llx, in the function at main+%#llx of %llu instructions", c->number, (unsigned long long)off, (unsigned long long)s, (unsigned long long)(e - s) / 4); words_out(lo, hi);
}
static uint64_t bl_to(uint64_t off) { uint32_t w = off + 4 <= g_main->text_end ? cf_u32(g_main->base + off) : 0; int64_t d = (int64_t)(int32_t)(w << 6) >> 4; return w >> 26 == 0x25 && (int64_t)off + d > 0 && (uint64_t)((int64_t)off + d) < g_main->text_end ? (uint64_t)((int64_t)off + d) : 0; }   // where a call at this place goes, 0: there is none
static void use_hit(void *ctx, uint64_t off) {   // the function, and the first two it calls from there: what is reached is often handed on
    int *n = ctx, to = 0; char why[64]; if (++*n > 80) return;
    snprintf(why, sizeof why, "at main+%#llx it reaches that far", (unsigned long long)off); code_out(off, why); snprintf(why, sizeof why, "called at main+%#llx and on", (unsigned long long)off);
    for (uint64_t o = off; o < off + 80 && to < 2; o += 4) { uint64_t t = bl_to(o); if (t) { code_out(t, why); to++; } }
}
void rl_code(const ru_set *s) {
    for (int i = 0; i < s->nask; i++) {
        const ru_ask *a = &s->ask[i]; if (!g_main || a->what == RU_MEMORY) continue;
        if (a->what == RU_CODE) { if (a->v[0] < g_main->text_end) code_out(a->v[0], "asked for"); else LOG("rules: line %d: main's code ends at %#llx", a->line, (unsigned long long)g_main->text_end); continue; }
        if (a->what == RU_USES) { int k = 0, n = cf_uses(&g_code, 0, g_main->text_end, (uint32_t)a->v[0], use_hit, &k); LOG("rules: the game's code reaches %#llx into an object in %d places%s", (unsigned long long)a->v[0], n, n > 80 ? ": the first 80 above" : n ? ": above" : ""); continue; }
        calls_t c = {(uint32_t)a->v[0], 0, {0}}; int n = cf_calls(&g_code, 0, g_main->text_end, c.number, call_hit, &c); LOG("rules: the game's code hands the number %u to a call, or compares with it, in %d places%s", c.number, n, n > 60 ? ": the first 60 above" : n ? ": above" : "");
        for (int k = 0; k < n && n <= 8; k++) code_out(c.at[k], "of those places");
    }
}

// ---------- Who reads a table ----------
enum { W_PAGES = 512, W_HITS = 512, W_UP = 6, W_SEEN = 600 };
typedef struct { _Atomic uint64_t at; _Atomic int shut; _Atomic uint32_t again; int on, rest; } w_page;   // on: still watched; rest: open for the host only. A page stays in the list for good: a thread may have faulted on it just before
typedef struct { _Atomic int full; uint64_t addr, pc, up[W_UP + 1]; } w_hit;
static w_page g_wp[W_PAGES]; static _Atomic int g_nwp; static w_hit g_hit[W_HITS]; static _Atomic uint32_t g_hin; static uint32_t g_hout; static uint64_t g_pg;
static struct { uint64_t pc, from; } g_seen[W_SEEN]; static int g_nseen, g_nwon; static const ru_inst *g_wx; static int g_nwx; static double g_wfast, g_wnext;   // shut again fifty times a second until then, four times a second from there on
static int page_open(w_page *p) { return mprotect((void *)(uintptr_t)atomic_load(&p->at), g_pg, PROT_READ | PROT_WRITE); }
static int watch_fault(void *addr, int is_write, void *ucv) {   // in the handler of the fault: no lock, no allocation
    uint64_t a = (uint64_t)(uintptr_t)addr & ~(g_pg - 1); int n = atomic_load(&g_nwp), kept = errno; ucontext_t *uc = ucv;
    for (int i = 0; i < n; i++) {
        w_page *p = &g_wp[i]; if (atomic_load(&p->at) != a) continue;
        if (!atomic_exchange(&p->shut, 0)) { if (atomic_fetch_add(&p->again, 1) > 100000) return 0; int r = page_open(p); errno = kept; return !r; }   // another thread faulted on it first: open, or about to be
        uint32_t k = atomic_load(&g_hin); w_hit *h = &g_hit[k % W_HITS];
        if (!is_write && !atomic_load(&h->full) && atomic_compare_exchange_strong(&g_hin, &k, k + 1)) {
            h->addr = (uint64_t)(uintptr_t)addr; h->pc = PLAT_UC_PC(uc); h->up[0] = PLAT_UC_LR(uc); uint64_t fp = PLAT_UC_FP(uc), w[2];
            for (int j = 1; j <= W_UP; j++) { h->up[j] = 0; if (fp && !(fp & 7) && !rd(fp, w, 16)) { h->up[j] = w[1]; fp = w[0] > fp ? w[0] : 0; } }
            atomic_store(&h->full, 1);
        }
        int r = page_open(p); errno = kept; return !r;
    }
    return 0;
}
static void watch_prep(void *addr, size_t len) {   // the host is about to have the kernel write there
    uint64_t a = (uint64_t)(uintptr_t)addr; int n = atomic_load(&g_nwp);
    for (int i = 0; i < n; i++) { uint64_t p = atomic_load(&g_wp[i].at); if (p && a < p + g_pg && a + len > p && atomic_exchange(&g_wp[i].shut, 0)) page_open(&g_wp[i]); }
}
void rl_pages_open(void) { int n = atomic_load(&g_nwp); for (int i = 0; i < n; i++) if (atomic_exchange(&g_wp[i].shut, 0)) { page_open(&g_wp[i]); g_wp[i].rest = 1; } }
static void page_shut(w_page *p) {   // (a fault from before may be handled just now: then it is open, whichever of the two came last)
    p->rest = 0; atomic_store(&p->again, 0); atomic_store(&p->shut, 1);
    if (mprotect((void *)(uintptr_t)atomic_load(&p->at), g_pg, PROT_NONE)) atomic_store(&p->shut, 0); else if (!atomic_load(&p->shut)) page_open(p);
}
static int held(const ru_inst *t) { uint64_t v = 0; return t->holder && !rd(t->holder, &v, 8) && v == t->t.at; }   // is it still the table the game has?
static void readers(const ru_set *s, const ru_inst *x, int nx) {
    static int hooked; int n = atomic_load(&g_nwp), was = g_nwon, other = 0; g_pg = plat_page_size(); g_wx = x; g_nwx = nx;
    for (int i = 0; i < s->n; i++) {
        const ru_op *o = &s->op[i]; if (o->what != RU_READERS) continue;
        for (int j = 0; j < nx; j++) {
            const ru_inst *t = &x[j]; uint64_t lo = t->t.at + t->t.data, hi = lo + (uint64_t)t->t.rows * t->t.row_size, a = lo, b = hi; if (t->name != o->table) continue;
            if (!held(t)) { LOG("rules: line %d: where the game holds %s is not known: not watched", o->line, ru_tables[t->name].name); continue; }
            if (!o->all) { a = pt_row(&k_m, &t->t, o->row); if (!a) continue; b = a + t->t.row_size; }
            a &= ~(g_pg - 1); if (a < lo) a += g_pg; b = (b + g_pg - 1) & ~(g_pg - 1); if (b > hi) b = hi & ~(g_pg - 1);   // whole pages of rows only: what lies beside the table is not this one's
            if (b <= a || (b - a) / g_pg > (o->all ? 64 : 4)) { LOG("rules: line %d: %s", o->line, b <= a ? "too small a table, or a row at its edge: its readers cannot be told from its neighbours'" : "too long a table to be watched whole: name a row"); continue; }
            for (; a < b; a += g_pg) { int k = 0; if (nvn_dirty_tracked((void *)(uintptr_t)a, g_pg)) { other++; continue; } while (k < n && atomic_load(&g_wp[k].at) != a) k++; if (k == W_PAGES) break; if (k == n) { atomic_store(&g_wp[k].at, a); atomic_store(&g_nwp, ++n); } g_nwon += !g_wp[k].on; g_wp[k].on = 1; }
        }
    }
    if (other) LOG("rules: %d pages of the game's tables lie in memory for the graphics, which has a watch of its own: left out", other);
    if (g_nwon == was) return;
    if (!hooked++) { dm_guest_write_prep_register(watch_prep); dm_fault_hook_register(watch_fault); }
    LOG("rules: %d pages of the game's tables are watched for what reads them", g_nwon - was);
}
static void place_name(uint64_t a, char *b, size_t n) { uint64_t o = in_main(a); if (o) snprintf(b, n, "main+%#llx", (unsigned long long)o); else { module_t *m = module_of((void *)(uintptr_t)(a & g_mask)); if (m) snprintf(b, n, "%s+%#llx", m->name, (unsigned long long)((a & g_mask) - (uint64_t)(uintptr_t)m->base)); else snprintf(b, n, "?"); } }
static void readers_step(double t) {
    for (; g_hout != atomic_load(&g_hin); g_hout++) {
        w_hit *h = &g_hit[g_hout % W_HITS]; if (!atomic_load(&h->full)) break;
        uint64_t pc = in_main(h->pc), from = in_main(h->up[0]), up1 = in_main(h->up[1]); if (up1 == from) up1 = in_main(h->up[2]); int k = 0; uint64_t key = from ^ up1 << 32; while (k < g_nseen && !(g_seen[k].pc == pc && g_seen[k].from == key)) k++;
        if (k == g_nseen && pc && g_nseen < W_SEEN) {   // a new way to it
            g_seen[g_nseen].pc = pc; g_seen[g_nseen++].from = key; char b[240] = "", one[64], what[80] = "a table";
            for (int j = 0; j < g_nwx; j++) { const pt_table *q = &g_wx[j].t; uint64_t lo = q->at + q->data; if (h->addr < lo || h->addr >= lo + (uint64_t)q->rows * q->row_size) continue; uint32_t place = (uint32_t)((h->addr - lo) / q->row_size); snprintf(what, sizeof what, "%s %d, byte %#llx", ru_tables[g_wx[j].name].name, pt_id(&k_m, q, place), (unsigned long long)((h->addr - lo) % q->row_size)); }
            for (int j = 0; j <= W_UP; j++) { if (!h->up[j] || (j && (h->up[j] & g_mask) == (h->up[j - 1] & g_mask))) continue; place_name(h->up[j], one, sizeof one); ru_add(b, sizeof b, " < %s", one); }
            LOG("rules: %.1f s: %s is read by main+%#llx%s", t, what, (unsigned long long)pc, b); code_out(pc, "reads a table"); int m = 0; for (int j = 0; j <= W_UP && m < 3; j++) { uint64_t u = in_main(h->up[j]); if (u) { code_out(u - 4, "leads to a reader"); m++; } }
        }
        atomic_store(&h->full, 0);
    }
    if (!g_wfast) g_wfast = t + 20;
    int n = atomic_load(&g_nwp), now = t < g_wfast || t >= g_wnext; if (now) g_wnext = t + 0.25;   // shut again: what the host had open at once, what something has read when it is time
    for (int i = 0; i < g_nwx; i++) if (g_wx[i].holder && !held(&g_wx[i])) return;   // the game has others by now (hle_rules.c tables_step, a moment later)
    for (int i = 0; i < n; i++) { w_page *p = &g_wp[i]; if (p->on && !atomic_load(&p->shut) && (now || p->rest)) page_shut(p); }
}

// ---------- The effects on the player ----------
enum { E_MAX = 256, E_OBJ = 0x2000, E_SUB = 0x100, E_ENTRY = 0x80, E_SAY = 3 };
static struct { uint64_t lo, hi; uint32_t size; const pt_table *t; } g_ef;   // the rows of the table
static struct { int found, deep, tries, steps; uint32_t f, g, at, links; double next; } g_ch;   // where the chain hangs: the player's object + f, that + g (deep), where in an entry its row's address is, and which of its words lead to other entries
static struct { int32_t place[E_MAX]; int n; } g_now; static uint8_t g_said[65536]; static char g_line[360]; static double g_line_t;
static int row_of(uint64_t p) { return p >= g_ef.lo && p < g_ef.hi && !((p - g_ef.lo) % g_ef.size) ? (int)((p - g_ef.lo) / g_ef.size) : -1; }
void rl_tables(const ru_set *sets, int nsets, const ru_inst *x, int nx) {
    int want = 0; g_ef.t = NULL; rl_pages_open(); for (int i = 0; i < W_PAGES; i++) g_wp[i].on = g_wp[i].rest = 0; g_nwon = 0; g_wfast = 0;
    for (int i = 0; i < nsets; i++) { readers(&sets[i], x, nx); want |= sets[i].effects; }
    for (int j = 0; want && j < nx; j++) if (!strcmp(ru_tables[x[j].name].name, "SpEffectParam")) { const pt_table *t = &x[j].t; g_ef.t = t; g_ef.lo = t->at + t->data; g_ef.hi = g_ef.lo + (uint64_t)t->rows * t->row_size; g_ef.size = t->row_size; g_ch.found = g_ch.tries = 0; g_ch.next = 0; }
}
int rl_busy(void) { return g_nwon > 0 || g_ef.t; }
// Every entry that can be reached from this one by the addresses in them: how many, their rows into out
static int chain(uint64_t first, uint32_t at, uint32_t *links, int32_t *out, int cap) {   // links: a bit for each word to follow, 0: all; those that led on are added
    static uint64_t todo[E_MAX]; int n = 0, done = 0; uint32_t only = *links; if (!first) return 0;
    todo[n++] = first;
    for (; done < n; done++) {
        uint8_t e[E_ENTRY]; if (rd(todo[done], e, sizeof e)) { todo[done] = 0; continue; }
        int r = row_of(pt_u64(e + at)); if (r < 0) { todo[done] = 0; continue; } if (done < cap) out[done] = r;
        for (uint32_t k = 0; k < E_ENTRY && n < E_MAX; k += 8) {
            uint64_t p = pt_u64(e + k), q; if (k == at || (only && !(only >> k / 8 & 1)) || !heap(p) || rd(p + at, &q, 8) || row_of(q) < 0) continue;
            *links |= 1u << k / 8;
            int j = 0; while (j < n && todo[j] != p) j++;
            if (j == n) todo[n++] = p;
        }
    }
    int k = 0; for (int i = 0; i < n && i < cap; i++) if (todo[i]) out[k++] = out[i];
    return k;
}
static uint64_t chain_first(uint64_t player) { uint64_t p; if (rd(player + g_ch.f, &p, 8) || !heap(p)) return 0; if (g_ch.deep && (rd(p + g_ch.g, &p, 8) || !heap(p))) return 0; return p; }
static void chain_find(uint64_t player, double t) {
    static uint8_t obj[E_OBJ]; int best = 0; int32_t rows[E_MAX]; uint32_t l; g_ch.next = t + (g_ch.tries < 5 ? 2 : 20); g_ch.tries++;
    if (rd(player, obj, sizeof obj)) return;
    for (uint32_t f = 8; f + 8 <= E_OBJ; f += 8) {
        uint8_t sub[E_SUB]; uint64_t a = pt_u64(obj + f); if (!heap(a) || a == player || rd(a, sub, sizeof sub)) continue;
        for (uint32_t g = 0; g + 8 <= E_SUB; g += 8) {
            uint64_t b = pt_u64(sub + g); uint8_t e[E_ENTRY]; int n;
            if (row_of(b) >= 0) { if (g < E_ENTRY && (l = 0, n = chain(a, g, &l, rows, E_MAX)) > best) { best = n; g_ch.found = 1; g_ch.deep = 0; g_ch.f = f; g_ch.g = 0; g_ch.at = g; g_ch.links = l; } continue; }
            if (!heap(b) || b == player || rd(b, e, sizeof e)) continue;
            for (uint32_t h = 0; h + 8 <= E_ENTRY; h += 8) if (row_of(pt_u64(e + h)) >= 0 && (l = 0, n = chain(b, h, &l, rows, E_MAX)) > best) { best = n; g_ch.found = 1; g_ch.deep = 1; g_ch.f = f; g_ch.g = g; g_ch.at = h; g_ch.links = l; }
        }
    }
    char via[24] = ""; if (g_ch.deep) snprintf(via, sizeof via, " > +%#x", g_ch.g);
    if (g_ch.found) LOG("rules: the player's effects hang at +%#x%s of its object, each with its row's address at +%#x: %d now", g_ch.f, via, g_ch.at, best);
    else if (g_ch.tries == 6) LOG("rules: no chain of effects found from the player's object yet");
}
static void line_out(double t) { if (g_line[0]) LOG("rules: effects%s", g_line); g_line[0] = 0; (void)t; }
static void changed(double t, int32_t place, char sign) {
    if (place < 0 || place >= 65536 || g_said[place] >= 2 * E_SAY) return;   // each one a few times only
    g_said[place]++; char b[32]; snprintf(b, sizeof b, " %c%d", sign, pt_id(&k_m, g_ef.t, (uint32_t)place));
    if (!g_line[0]) { snprintf(g_line, sizeof g_line, " %.2f s:", t); g_line_t = t; }
    if (strlen(g_line) + strlen(b) + 1 > sizeof g_line) { line_out(t); snprintf(g_line, sizeof g_line, " %.2f s:", t); g_line_t = t; }
    strcat(g_line, b);
}
static void effects_list(double t, const char *why) {
    char b[330]; snprintf(b, sizeof b, "rules: %.2f s, %s: %d effects on the player:", t, why, g_now.n); size_t head = strlen(b);
    for (int i = 0; i < g_now.n; i++) { char one[16]; snprintf(one, sizeof one, " %d", pt_id(&k_m, g_ef.t, (uint32_t)g_now.place[i])); if (strlen(b) + strlen(one) + 1 > sizeof b) { LOG("%s", b); b[head] = 0; } strcat(b, one); }
    LOG("%s", b);
}
static void effects_step(double t, uint64_t player) {
    if (!g_ef.t || !player) { if (g_line[0] && t - g_line_t > 0.25) line_out(t); return; }
    if (!g_ch.found) { if (t >= g_ch.next) { chain_find(player, t); if (g_ch.found) { g_now.n = chain(chain_first(player), g_ch.at, &g_ch.links, g_now.place, E_MAX); effects_list(t, "at first"); } } return; }
    int32_t now[E_MAX]; uint32_t every = 0; int n = chain(chain_first(player), g_ch.at, ++g_ch.steps % 50 ? &g_ch.links : &every, now, E_MAX); g_ch.links |= every;
    for (int i = 0; i < n; i++) { int k = 0; while (k < g_now.n && g_now.place[k] != now[i]) k++; if (k == g_now.n) changed(t, now[i], '+'); }
    for (int i = 0; i < g_now.n; i++) { int k = 0; while (k < n && now[k] != g_now.place[i]) k++; if (k == n) changed(t, g_now.place[i], '-'); }
    memcpy(g_now.place, now, sizeof now); g_now.n = n; if (g_line[0] && t - g_line_t > 0.25) line_out(t);
}

// ---------- Moments ----------
static void memory_out(const ru_ask *a, const char *why) {
    uint64_t p = (uint64_t)(uintptr_t)g_main->base + a->v[0]; uint8_t b[1024];
    for (int i = 1; i < a->n; i++) { if (rd(p, &p, 8) || !p) { LOG("rules: line %d, %s: nothing there after step %d", a->line, why, i - 1); return; } p += a->v[i]; }
    if (rd(p, b, a->bytes)) { LOG("rules: line %d, %s: %#llx cannot be read", a->line, why, (unsigned long long)p); return; }
    for (int i = 0; i < a->bytes; i += 32) { char s[8 * 9 + 1] = ""; for (int k = i; k < i + 32 && k + 4 <= a->bytes; k += 4) ru_add(s, sizeof s, " %08x", pt_u32(b + k)); LOG("rules: line %d, %s, %#llx +%03x:%s", a->line, why, (unsigned long long)p, i, s); }
}
void rl_moment(const ru_set *sets, int nsets, double t, uint64_t player, const char *why) {
    static int n; if (g_wfast < t + 3) g_wfast = t + 3; if (n++ >= 16) return;
    if (g_ch.found && player) { effects_step(t, player); effects_list(t, why); }
    for (int k = 0; k < nsets; k++) for (int i = 0; i < sets[k].nask; i++) if (sets[k].ask[i].what == RU_MEMORY && g_main) memory_out(&sets[k].ask[i], why);
}
void rl_step(double t, uint64_t player) { effects_step(t, player); if (g_nwon) readers_step(t); }
#endif
