// texts.h: files of texts made up here, found among other bytes, read by ID, told apart, and words put in the place of a text
#include "../texts.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
static uint8_t mem[1 << 20]; enum { BASE = 0x60000000 };
static int rd(void *c, uint64_t a, void *o, size_t n) { (void)c; if (a < BASE || a - BASE > sizeof mem || n > sizeof mem - (a - BASE)) return -1; memcpy(o, mem + (a - BASE), n); return 0; }
static const pt_mem M = {rd, NULL};
static tx_file got[16]; static int ngot; static void hit(void *c, const tx_file *f) { (void)c; assert(ngot < 16); got[ngot++] = *f; }
// a file with these IDs (runs of them are a group), each text a word repeated; an ID ending in 9 has none
static uint32_t make(uint32_t at, const int32_t *id, int n, int words) {
    uint8_t *f = mem + at; int groups = 0; for (int i = 0; i < n; i++) if (!i || id[i] != id[i - 1] + 1) { uint8_t *g = f + TX_HEAD + groups++ * 16; pt_w32(g, (uint32_t)i); pt_w32(g + 4, (uint32_t)id[i]); pt_w32(g + 8, (uint32_t)id[i]); pt_w32(g + 12, 0); } else pt_w32(f + TX_HEAD + (groups - 1) * 16 + 8, (uint32_t)id[i]);
    uint64_t places = TX_HEAD + (uint64_t)groups * 16, to = places + (uint64_t)n * 8;
    for (int i = 0; i < n; i++) { if (id[i] % 10 == 9) { pt_w64(f + places + i * 8, 0); continue; } pt_w64(f + places + i * 8, to); char b[2000] = ""; for (int k = 0; k < words; k++) snprintf(b + strlen(b), sizeof b - strlen(b), "%sword%d", k ? " " : "", id[i] % 10); for (char *p = b; ; p++) { pt_w16(f + to, (uint16_t)(uint8_t)*p); to += 2; if (!*p) break; } }
    to = (to + 3) & ~3ull; pt_w32(f, 0x20000); pt_w32(f + 4, (uint32_t)to); pt_w32(f + 8, 1); pt_w32(f + 12, (uint32_t)groups); pt_w32(f + 16, (uint32_t)n); pt_w32(f + 20, 0xff); pt_w64(f + 24, places); pt_w64(f + 32, 0); return (uint32_t)to;
}
static int is(uint64_t a, const char *w) { uint8_t b[2]; for (;; a += 2, w++) { if (rd(NULL, a, b, 2) || pt_u16(b) != (uint8_t)*w) return 0; if (!*w) return 1; } }
int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0); srand(3); for (size_t i = 0; i < sizeof mem; i++) mem[i] = (uint8_t)rand();
    static const int32_t spells[] = {4000, 4001, 4002, 4009, 4460, 4470, 5030}, menu[] = {-5, 3, 4, 4460, 9000}; static uint8_t buf[0x1000];
    uint32_t a = 0x100, b = a + make(a, spells, 7, 2) + 0x38; b = (b + 7) & ~7u; uint32_t c = (b + make(b, spells, 7, 9) + 23) & ~7u, d = (c + make(c, spells, 7, 60) + 0x1007) & ~7u, e = (d + make(d, spells, 7, 2) + 0x47) & ~7u; make(e, menu, 5, 3);
    tx_scan(&M, BASE, BASE + sizeof mem, buf, sizeof buf, hit, NULL); assert(ngot == 5 && got[0].at == BASE + a && got[1].at == BASE + b && got[3].at == BASE + d && got[4].at == BASE + e && got[0].count == 7 && got[0].groups == 5 && got[4].groups == 4);
    assert(is(tx_at(&M, &got[0], 4001), "word1 word1") && tx_len(&M, &got[0], tx_at(&M, &got[0], 4001)) == 11 && tx_len(&M, &got[2], tx_at(&M, &got[2], 5030)) == 359 && !tx_at(&M, &got[0], 4009) && !tx_at(&M, &got[0], 4003) && !tx_at(&M, &got[0], 1) && !tx_at(&M, &got[0], 9999) && tx_at(&M, &got[4], -5) && !tx_at(&M, &got[4], 5));
    assert(tx_share(&M, &got[0], spells, 7) == 100 && tx_share(&M, &got[4], spells, 7) == 20 && tx_share(&M, &got[0], spells, 3) == 42 && !tx_share(&M, &got[0], spells, 0));
    // a header that is nearly one; groups out of order; a text past the end of the file
    uint8_t h[TX_HEAD]; memcpy(h, mem + a, sizeof h); assert(tx_maybe(h)); h[2] = 1; assert(!tx_maybe(h)); memcpy(h, mem + a, sizeof h); h[0x18]++; assert(!tx_maybe(h)); memcpy(h, mem + a, sizeof h); pt_w32(h + 4, 0x40); assert(!tx_maybe(h));
    tx_file f; pt_w32(mem + a + TX_HEAD + 16 + 4, 4000); assert(!tx_look(&M, BASE + a, &f)); pt_w32(mem + a + TX_HEAD + 16 + 4, 4009); assert(tx_look(&M, BASE + a, &f)); { uint8_t *p = mem + a + f.places; uint64_t was = pt_u64(p); pt_w64(p, f.bytes); assert(!tx_at(&M, &f, 4000)); pt_w64(p, was | 1); assert(!tx_at(&M, &f, 4000)); pt_w64(p, 0x20); assert(!tx_at(&M, &f, 4000)); pt_w64(p, was); assert(tx_at(&M, &f, 4000)); }
    // names, short and long descriptions, in any order and some of them twice; two kinds only are not enough
    static const double m1[] = {240, 15, 44, 16, 251}, m2[] = {15, 16, 15.5}, m3[] = {15, 45}, m4[] = {4, 30, 9}; uint8_t k[32];
    assert(tx_kinds(m1, 5, k) && k[0] == 2 && k[1] == 0 && k[2] == 1 && k[3] == 0 && k[4] == 2 && !tx_kinds(m2, 3, k) && !tx_kinds(m3, 2, k) && tx_kinds(m4, 3, k) && k[0] == 0 && k[1] == 2 && k[2] == 1);
    // words that fit, that are cut after a whole word, in one word too long, with a line's end and letters past ASCII
    uint16_t w[64]; assert(tx_fit("Bone Archers", 12, w, 12) == 12 && w[0] == 'B' && w[11] == 's' && !w[12] && tx_fit("Bone Archers", 12, w, 11) == 4 && !w[4] && tx_fit("Archers", 7, w, 3) == 3 && w[2] == 'c' && !w[3] && tx_fit("a\nb", 3, w, 9) == 3 && w[1] == '\n');
    assert(tx_fit("\xc3\xa4\xe2\x80\x94\xf0\x9f\x92\x80x", 10, w, 9) == 5 && w[0] == 0xe4 && w[1] == 0x2014 && w[2] == 0xd83d && w[3] == 0xdc80 && w[4] == 'x' && tx_fit("ab\xf0\x9f\x92\x80", 6, w, 3) == 2 && !w[2] && !tx_fit("", 0, w, 5) && !w[0]);
    puts("ok"); return 0;
}
