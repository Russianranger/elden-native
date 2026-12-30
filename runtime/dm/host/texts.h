// The game's texts where they lie in its memory after it has unpacked them ("FMG"): found by their own header, read by ID, and words of ours put in the place of a text, never longer than it is.
// Which file holds the names, the short and the long descriptions of a kind of thing is not written anywhere: it is told by its IDs, which are the rows of that thing's rule table, and by how
// long its texts are. The layout is the one the modding community documents for the PC version, and is checked. Pure logic, no system calls: tests/t_texts.c
//   0x28 bytes of header (form 2, the file's length, 1, the number of groups and of texts, 0xff, where the texts' places are), 16 bytes a group (the place of its first text, its first and last
//   ID), 8 bytes a text: how far from the file's start it is, 0: none; UTF-16 with a zero at its end
#pragma once
#include "param_tables.h"

enum { TX_HEAD = 0x28, TX_GROUPS = 4096, TX_MAX = 16 << 20 };
typedef struct { uint64_t at, places; uint32_t bytes, groups, count; } tx_file;
static inline int tx_maybe(const uint8_t *h) {
    uint32_t groups = pt_u32(h + 0xc), count = pt_u32(h + 0x10); uint64_t places = pt_u64(h + 0x18);
    return pt_u32(h) == 0x20000 && pt_u32(h + 8) == 1 && pt_u32(h + 0x14) == 0xff && !pt_u64(h + 0x20) && groups && groups <= TX_GROUPS && count && count < 1 << 20 && places == TX_HEAD + (uint64_t)groups * 16 && pt_u32(h + 4) > places + (uint64_t)count * 8 && pt_u32(h + 4) <= TX_MAX;
}
static int tx_look(const pt_mem *m, uint64_t at, tx_file *f) {   // 1: a file of texts starts here, its groups rising
    uint8_t h[TX_HEAD], g[64 * 16]; int64_t before = -(1ll << 40); if (pt_rd(m, at, h, sizeof h) || !tx_maybe(h)) return 0;
    f->at = at; f->bytes = pt_u32(h + 4); f->groups = pt_u32(h + 0xc); f->count = pt_u32(h + 0x10); f->places = pt_u64(h + 0x18);
    for (uint32_t i = 0; i < f->groups; i += 64) {
        uint32_t n = f->groups - i < 64 ? f->groups - i : 64; if (pt_rd(m, at + TX_HEAD + i * 16ull, g, n * 16)) return 0;
        for (uint32_t k = 0; k < n; k++) { int64_t a = (int32_t)pt_u32(g + k * 16 + 4), b = (int32_t)pt_u32(g + k * 16 + 8); if (a <= before || b < a || pt_u32(g + k * 16) + (uint64_t)(b - a) >= f->count || pt_u32(g + k * 16 + 12)) return 0; before = b; }
    }
    return 1;
}
static void tx_scan(const pt_mem *m, uint64_t lo, uint64_t hi, uint8_t *buf, size_t n, void (*found)(void *ctx, const tx_file *f), void *ctx) {   // every one in [lo, hi), lo a multiple of 8; read piece by piece into buf
    tx_file f; for (uint64_t a = lo; a + TX_HEAD <= hi; a += n - (TX_HEAD - 8)) { size_t k = hi - a < n ? (size_t)(hi - a) : n; if (pt_rd(m, a, buf, k)) continue; for (size_t i = 0; i + TX_HEAD <= k; i += 8) if (tx_maybe(buf + i) && tx_look(m, a + i, &f)) found(ctx, &f); }
}
static uint64_t tx_at(const pt_mem *m, const tx_file *f, int32_t id) {   // the address of a text, 0: none of this ID
    uint32_t lo = 0, hi = f->groups; uint8_t g[16], p[8];
    while (lo < hi) {
        uint32_t mid = lo + (hi - lo) / 2; if (pt_rd(m, f->at + TX_HEAD + mid * 16ull, g, 16)) return 0;
        int32_t a = (int32_t)pt_u32(g + 4), b = (int32_t)pt_u32(g + 8); if (id < a) { hi = mid; continue; } if (id > b) { lo = mid + 1; continue; }
        if (pt_rd(m, f->at + f->places + (pt_u32(g) + (uint64_t)(id - a)) * 8, p, 8)) return 0;
        uint64_t to = pt_u64(p); return to >= f->places + f->count * 8ull && to + 2 <= f->bytes && !(to & 1) ? f->at + to : 0;
    }
    return 0;
}
static int tx_len(const pt_mem *m, const tx_file *f, uint64_t text) {   // UTF-16 units before the zero, -1: it does not end within the file
    uint8_t b[64]; int n = 0; for (uint64_t a = text, end = f->at + f->bytes; a + 2 <= end; ) { size_t k = end - a < sizeof b ? (size_t)(end - a) & ~1ull : sizeof b; if (pt_rd(m, a, b, k)) return -1; for (size_t i = 0; i < k; i += 2, n++) if (!pt_u16(b + i)) return n; a += k; }
    return -1;
}
// How many of the file's IDs are among these (rising), in percent: the file with the names of a kind of thing has little else
static int tx_share(const pt_mem *m, const tx_file *f, const int32_t *id, int n) {
    uint8_t g[64 * 16]; uint64_t in = 0, all = 0; int k = 0;
    for (uint32_t i = 0; i < f->groups; i += 64) {
        uint32_t c = f->groups - i < 64 ? f->groups - i : 64; if (pt_rd(m, f->at + TX_HEAD + i * 16ull, g, c * 16)) return 0;
        for (uint32_t j = 0; j < c; j++) { int32_t a = (int32_t)pt_u32(g + j * 16 + 4), b = (int32_t)pt_u32(g + j * 16 + 8); all += (uint64_t)((int64_t)b - a + 1); while (k < n && id[k] < a) k++; for (; k < n && id[k] <= b; k++) in++; }
    }
    return all ? (int)(in * 100 / all) : 0;
}
// Files that hold texts of the same things (their mean lengths given) are of three kinds: names, short and long descriptions, each several times as long as the one before. kind: 0, 1, 2 for
// each. 0: there are not three kinds
static int tx_kinds(const double *mean, int n, uint8_t *kind) {
    int order[32], one = 0, two = 0; double g1 = 0, g2 = 0; if (n < 3 || n > 32) return 0;
    for (int i = 0; i < n; i++) { int k = i; while (k && mean[order[k - 1]] > mean[i]) { order[k] = order[k - 1]; k--; } order[k] = i; }
    for (int i = 1; i < n; i++) { double g = mean[order[i]] / (mean[order[i - 1]] > 1 ? mean[order[i - 1]] : 1); if (g > g1) { g2 = g1; two = one; g1 = g; one = i; } else if (g > g2) { g2 = g; two = i; } }   // the two widest steps
    if (g2 < 1.4) return 0;
    if (one > two) { int x = one; one = two; two = x; }
    for (int i = 0; i < n; i++) kind[order[i]] = (uint8_t)(i < one ? 0 : i < two ? 1 : 2);
    return 1;
}
// UTF-8 as UTF-16 with a zero behind it, at most cap units before that: where it does not fit it ends after a whole word. Returns the units
static int tx_fit(const char *s, size_t n, uint16_t *out, int cap) {
    int k = 0, word = 0; size_t i = 0;
    while (i < n) {
        uint32_t c = (uint8_t)s[i++]; int more = c >= 0xf0 ? 3 : c >= 0xe0 ? 2 : c >= 0xc0 ? 1 : 0; if (more) c &= 0x3fu >> more; while (more-- && i < n) c = c << 6 | ((uint8_t)s[i++] & 0x3f);
        if (c == ' ' || c == '\n') word = k;
        if (k + (c > 0xffff) >= cap) { k = word ? word : k; break; }
        if (c > 0xffff) { c -= 0x10000; out[k++] = (uint16_t)(0xd800 | c >> 10); out[k++] = (uint16_t)(0xdc00 | (c & 0x3ff)); } else out[k++] = (uint16_t)c;
    }
    out[k] = 0; return k;
}
