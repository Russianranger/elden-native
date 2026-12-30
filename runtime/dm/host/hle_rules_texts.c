// Texts of our own for things of the game (rules.h "[Text ...]", texts.h): once the player is in the world the game's files of texts are looked for in its memory, and ours are put in the place of
// the ones that are named, cut where they are longer. They are looked at again now and then: the game may read its texts anew. All of it on the rules thread
#include "dm.h"
#include "rules_look.h"
#include "texts.h"

#if defined(__ANDROID__)
enum { T_FILES = 1024, T_CAND = 32, T_PUT = 512, T_IDS = 8192 };
static tx_file g_tf[T_FILES]; static int g_ntf, g_nput, g_rounds; static struct { uint64_t at; uint8_t n, now[8]; } g_put[T_PUT]; static double g_next; static uint8_t *g_buf; static size_t g_bufn; static const ru_mem *g_w;
static void hit(void *c, const tx_file *f) { (void)c; if (g_ntf < T_FILES) g_tf[g_ntf++] = *f; }
static void run(void *c, uint64_t lo, uint64_t hi) { (void)c; tx_scan(g_w->m, lo, hi, g_buf, g_bufn, hit, NULL); }
static int ids_of(const pt_table *t, int32_t *id) {   // the IDs of a table's rows, rising
    static uint8_t b[512 * PT_ENTRY]; int n = 0; uint32_t step = t->list ? 8 : PT_ENTRY;
    for (uint32_t i = 0; i < t->rows && n < T_IDS; i += 512) { uint32_t k = t->rows - i < 512 ? t->rows - i : 512; if (pt_rd(g_w->m, (t->list ? t->list : t->at + PT_HEAD) + (uint64_t)i * step, b, k * step)) return n; for (uint32_t j = 0; j < k && n < T_IDS; j++) id[n++] = (int32_t)pt_u32(b + j * step); }
    return n;
}
static void put_all(const ru_set *s, int table, const pt_table *t, int *done, int *all) {
    static int32_t id[T_IDS]; int nid = ids_of(t, id), n = 0; const tx_file *cand[T_CAND]; double mean[T_CAND]; uint8_t kind[T_CAND];
    for (int i = 0; i < g_ntf && n < T_CAND; i++) {
        double sum = 0; int have = 0, asked = 0; for (int k = 0; k < s->ntext; k++) { uint64_t a; int len; if (s->text[k].table != table) continue; asked++; if ((a = tx_at(g_w->m, &g_tf[i], s->text[k].id)) && (len = tx_len(g_w->m, &g_tf[i], a)) > 0) { have++; sum += len; } }
        if (!have || have * 2 < asked || tx_share(g_w->m, &g_tf[i], id, nid) < 60) continue;
        cand[n] = &g_tf[i]; mean[n++] = sum / have;
    }
    if (!tx_kinds(mean, n, kind)) { LOG("[RED] rules: texts: the files with names and descriptions of %s cannot be told among %d (%d have its IDs): the game's own stay", ru_tables[table].name, g_ntf, n); return; }
    for (int k = 0; k < s->ntext; k++) {
        const ru_text *x = &s->text[k]; int here = 0; if (x->table != table) continue;
        (*all)++;
        for (int i = 0; i < n; i++) {
            static uint16_t w[4096]; uint64_t a; int len, want; if (kind[i] != x->kind || !(a = tx_at(g_w->m, cand[i], x->id)) || (len = tx_len(g_w->m, cand[i], a)) <= 0) continue;
            want = tx_fit(s->words + x->at, x->n, w, len < 4095 ? len : 4095); if (g_w->write(g_w->m->ctx, a, w, (size_t)(want + 1) * 2)) continue;
            here = 1; if (!g_rounds && want < (int)x->n && len < (int)x->n) LOG("rules: texts: line %d is longer than the %d letters there: cut", x->line, len);
            if (g_nput < T_PUT) { g_put[g_nput].at = a; g_put[g_nput].n = (uint8_t)(want >= 4 ? 8 : (want + 1) * 2); memcpy(g_put[g_nput++].now, w, 8); }
        }
        *done += here; if (!here && !g_rounds) LOG("rules: texts: line %d: the game has no such text for %s %d", x->line, ru_tables[table].name, x->id);
    }
}
int rt_step(double t, const ru_set *sets, int nsets, const ru_mem *w, const ru_inst *x, int nx, uint8_t *buf, size_t n) {   // 1: something was looked for
    int any = 0; for (int i = 0; i < nsets; i++) any |= sets[i].ntext > 0;
    if (!any || t < g_next || g_rounds > 30) return 0;
    g_next = t + 5; g_w = w; g_buf = buf; g_bufn = n;
    if (g_nput) { int same = 1; for (int i = 0; same && i < g_nput; i++) { uint8_t b[8]; same = !pt_rd(w->m, g_put[i].at, b, g_put[i].n) && !memcmp(b, g_put[i].now, g_put[i].n); } if (same) return 0; }
    g_ntf = g_nput = 0; rules_walk(run, NULL); int done = 0, all = 0;
    for (int i = 0; i < nsets; i++) for (int k = 0; k < RU_TABLES; k++) { int has = 0; for (int j = 0; j < sets[i].ntext; j++) has |= sets[i].text[j].table == k; for (int j = 0; has && j < nx; j++) if (x[j].name == k) { put_all(&sets[i], k, &x[j].t, &done, &all); break; } }
    LOG("%srules: texts: %d of %d are ours now, among %d files of texts%s", done < all ? "[RED] " : "", done, all, g_ntf, g_rounds ? " (once more)" : ""); g_rounds++; if (!g_nput) g_next = t + 20;
    return 1;
}
#endif
