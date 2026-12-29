// param_tables.h: tables made here (no game's), found in memory full of other things, read, changed and made longer
#include "../param_tables.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
static uint8_t *mem; static size_t cap; static uint64_t gone_lo, gone_hi; static long reads;
enum { BASE = 0x30000000 };   // the made-up memory's address
static int rd(void *ctx, uint64_t a, void *out, size_t n) {
    (void)ctx; reads++; if (a < BASE || a - BASE > cap || n > cap - (a - BASE) || (a < gone_hi && gone_lo < a + n)) return -1;
    memcpy(out, mem + (a - BASE), n); return 0;
}
static const pt_mem M = {rd, NULL};
static uint32_t seed = 1; static uint32_t rnd(void) { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return seed; }
// A block as the game keeps one: note, table, list. first ID, step between IDs; each row's data is its ID in every fourth byte's place. pad: bytes between the data and the name
static size_t mk(uint8_t *o, const char *type, uint32_t rows, uint32_t size, int32_t id0, int32_t step, uint32_t pad, int labels) {
    uint8_t *f = o + 16; uint64_t data = (0x40 + rows * 0x18 + 15) & ~15ull, name = data + (uint64_t)rows * size + pad, end = name + strlen(type) + 1 + (labels ? rows * 6 : 0);
    memset(o, 0, 16 + end + 32); pt_w32(o, (uint32_t)end); pt_w32(o + 4, rows);
    pt_w32(f, (uint32_t)name); pt_w16(f + 6, 1); pt_w16(f + 8, 2); pt_w16(f + 0xa, (uint16_t)rows); pt_w64(f + 0x10, name); f[0x2d] = 0x85; f[0x2e] = 7; f[0x2f] = 203; pt_w64(f + 0x30, data); strcpy((char *)f + name, type);
    uint64_t list = (end + 15) & ~15ull;
    for (uint32_t i = 0; i < rows; i++) {
        uint8_t *e = f + 0x40 + i * 0x18; int32_t id = id0 + (int32_t)i * step; pt_w32(e, (uint32_t)id); pt_w64(e + 8, data + (uint64_t)i * size); pt_w64(e + 16, labels ? name + strlen(type) + 1 + i * 6 : end);
        if (labels) snprintf((char *)f + pt_u64(e + 16), 6, "r%04u", i % 10000);
        for (uint32_t b = 0; b + 4 <= size; b += 4) pt_w32(f + data + (uint64_t)i * size + b, (uint32_t)id);
        pt_w32(f + list + i * 8, (uint32_t)id); pt_w32(f + list + i * 8 + 4, i);
    }
    return 16 + list + rows * 8;
}
static pt_table got[64]; static int ngot;
static void hit(void *ctx, const pt_table *t) { (void)ctx; assert(ngot < 64); got[ngot++] = *t; }
static const pt_table *named(const char *type) { const pt_table *r = NULL; for (int i = 0; i < ngot; i++) if (!strcmp(got[i].type, type)) { assert(!r); r = &got[i]; } assert(r); return r; }
static void scan(size_t piece) { static uint8_t buf[1 << 20]; ngot = 0; pt_scan(&M, BASE, BASE + cap, buf, piece, hit, NULL); }

int main(void) {
    cap = 48 << 20; mem = malloc(cap); assert(mem);
    // half noise, a quarter small numbers (which look like offsets), a quarter zeros
    for (size_t i = 0; i < cap; i += 4) { uint32_t r = rnd(); pt_w32(mem + i, i < cap / 2 ? r : i < cap * 3 / 4 ? ((i & 4) ? 0 : r % 4096) : 0); }
    size_t a = 0x100010, b = 0x1a00330, c = 0x2500000 - 0x20, d = 0x2f00000;
    size_t na = mk(mem + a, "SPELL_TABLE_ST", 300, 0xa8, 4000, 10, 0, 1); (void)na;
    size_t nb = mk(mem + b, "EFFECT_TABLE_ST", 9000, 0x390, 0, 7, 8, 0); (void)nb;
    mk(mem + c, "ONE_ROW_ST", 1, 0x400, 0, 1, 0, 0); mk(mem + d, "SPIRIT_TABLE_ST", 153, 0xa0, 20000000, 100, 0, 0);
    // near misses: a header whose rows' data does not follow on, a name in small letters, a table without its note (a copy the game does not use)
    size_t x = 0x2f80000; mk(mem + x, "BROKEN_ST", 20, 0x40, 1, 1, 0, 0); pt_w64(mem + x + 16 + 0x40 + 19 * 0x18 + 8, 0x9999);
    size_t y = 0x2fa0000; mk(mem + y, "small_ST", 20, 0x40, 1, 1, 0, 0);
    size_t z = 0x2fc0000; mk(mem + z, "UNUSED_COPY_ST", 20, 0x40, 1, 1, 0, 0); memset(mem + z, 0xcc, 16);
    for (size_t piece = 0x1000; piece <= 1 << 20; piece *= 4) { scan(piece); assert(ngot == 5); }
    const pt_table s = *named("SPELL_TABLE_ST"), e = *named("EFFECT_TABLE_ST"), o = *named("ONE_ROW_ST"), p = *named("SPIRIT_TABLE_ST"), u = *named("UNUSED_COPY_ST"); static uint8_t room[24 << 10];
    assert(s.at == BASE + a + 16 && s.rows == 300 && s.row_size == 0xa8 && s.first == 4000 && s.last == 6990 && s.list && s.bytes && s.form[1] == 0x85 && s.form[3] == 203 && pt_sound(&M, &s, room));
    assert(e.rows == 9000 && e.row_size == 0x390 && pt_sound(&M, &e, room) && o.rows == 1 && o.row_size == 0x400 && o.list && pt_sound(&M, &o, room) && p.rows == 153 && pt_sound(&M, &p, room));
    assert(!u.bytes && !u.list && u.rows == 20 && pt_sound(&M, &u, room) && pt_row(&M, &u, 7) == u.at + u.data + 6 * 0x40);   // found and readable, but not as the game keeps its own
    // look-ups, by the list and by the entries
    assert(pt_row(&M, &s, 5030) == s.at + s.data + 103 * 0xa8 && !pt_row(&M, &s, 5031) && !pt_row(&M, &s, 3999) && !pt_row(&M, &s, 7000) && pt_id(&M, &s, 299) == 6990);
    { pt_table n = s; n.list = 0; assert(pt_row(&M, &n, 5030) == pt_row(&M, &s, 5030) && !pt_row(&M, &n, 5031)); }
    // values: each kind there and back, and what does not fit is refused
    static const pt_field F[] = {{"T", "s8", 0, PT_S8, 0, 0}, {"T", "u8", 0, PT_U8, 0, 0}, {"T", "s16", 0, PT_S16, 0, 0}, {"T", "u16", 0, PT_U16, 0, 0}, {"T", "s32", 0, PT_S32, 0, 0}, {"T", "u32", 0, PT_U32, 0, 0}, {"T", "f32", 0, PT_F32, 0, 0}, {"T", "bit", 0, PT_BIT, 3, 0}};
    static const double yes[][3] = {{-128, 127, -1}, {0, 255, 1}, {-32768, 32767, -1}, {0, 65535, 9}, {-2147483648.0, 2147483647, -1}, {0, 4294967295.0, 7}, {-0.5, 1e6, 0}, {0, 1, 1}}, no[][2] = {{128, 0.5}, {-1, 256}, {32768, 1.5}, {-1, 65536}, {2147483648.0, 0.1}, {-1, 4294967296.0}, {1e39, -1e39}, {2, -1}};
    for (int i = 0; i < 8; i++) {
        uint8_t v[4] = {0xf7, 0xff, 0xff, 0xff}, w[4]; for (int k = 0; k < 3; k++) { assert(pt_put(&F[i], v, yes[i][k]) && pt_get(&F[i], v) == yes[i][k]); }
        memcpy(w, v, 4); for (int k = 0; k < 2; k++) assert(!pt_put(&F[i], v, no[i][k]) && !memcmp(v, w, 4));
    }
    { uint8_t v[1] = {0xff}; assert(pt_put(&F[7], v, 0) && v[0] == 0xf7); }   // the other bits stay
    // a longer copy: new rows before, between and behind the old ones; the game's look-up finds each, the old rows' data is as it was, the names of rows still fit them
    static const int32_t add[][2] = {{-5, 4000}, {5031, 5030}, {5032, 5030}, {900000, 6990}}; size_t room2 = 1 << 20; uint8_t *out = mem + 0x2000000;
    size_t used = pt_grow(&s, mem + a + 16, add, 4, out, room2); assert(used); pt_table g;
    assert(pt_look(&M, BASE + 0x2000010, &g) && g.rows == 304 && g.row_size == 0xa8 && g.first == -5 && g.last == 900000 && !strcmp(g.type, "SPELL_TABLE_ST") && g.bytes && g.list && pt_sound(&M, &g, room) && used == 16 + (g.list - g.at) + 304 * 8);
    for (int32_t id = 4000; id < 7000; id += 10) {
        uint8_t v[0xa8], w[0xa8]; assert(!rd(NULL, pt_row(&M, &g, id), v, sizeof v) && !rd(NULL, pt_row(&M, &s, id), w, sizeof w) && !memcmp(v, w, sizeof v));
        uint8_t *en = out + 16 + 0x40 + (size_t)pt_place(&M, &g, id) * 0x18; char want[8]; snprintf(want, sizeof want, "r%04d", (id - 4000) / 10); assert(!strcmp((char *)out + 16 + pt_u64(en + 16), want));
    }
    for (int i = 0; i < 4; i++) { uint8_t v[4]; assert(!rd(NULL, pt_row(&M, &g, add[i][0]), v, 4) && (int32_t)pt_u32(v) == add[i][1]); }
    static const int32_t taken[][2] = {{5030, 4000}}, none[][2] = {{5031, 5033}}, back[][2] = {{5032, 5030}, {5031, 5030}}, twice[][2] = {{5031, 5030}, {5031, 5030}};
    assert(!pt_grow(&s, mem + a + 16, taken, 1, out, room2) && !pt_grow(&s, mem + a + 16, none, 1, out, room2) && !pt_grow(&s, mem + a + 16, back, 2, out, room2) && !pt_grow(&s, mem + a + 16, twice, 2, out, room2) && !pt_grow(&s, mem + a + 16, add, 4, out, 5000) && !pt_grow(&u, mem + z + 16, add, 1, out, room2));
    // a list out of order, or a row whose data lies elsewhere: found, but not one to change
    { uint8_t *l = mem + (p.list - BASE); pt_w32(l + 8 * 50, 7); assert(pt_look(&M, p.at, &g) && !pt_sound(&M, &g, room)); }
    { pt_w64(mem + (o.at - BASE) + 0x40 + 8, 0x50); assert(!pt_look(&M, o.at, &g)); }
    // memory that goes away while it is read: that piece is left out, the rest is still found
    gone_lo = e.at + 0x5000; gone_hi = gone_lo + 0x1000; scan(1 << 16); { int seen = 0; for (int i = 0; i < ngot; i++) seen += !strcmp(got[i].type, "SPELL_TABLE_ST"); assert(seen == 1); } gone_lo = gone_hi = 0;
    if (getenv("SPEED")) {   // SPEED=1: how long a gigabyte takes
        free(mem); cap = 1ull << 30; mem = malloc(cap); for (size_t i = 0; i < cap; i += 4) pt_w32(mem + i, i % (3 << 20) < (2 << 20) ? rnd() : (i & 4) ? 0 : (uint32_t)i % 65536);
        struct timespec t0, t1; clock_gettime(CLOCK_MONOTONIC, &t0); scan(1 << 20); clock_gettime(CLOCK_MONOTONIC, &t1); printf("1 GiB in %.0f ms, %ld reads\n", (double)(t1.tv_sec - t0.tv_sec) * 1e3 + (double)(t1.tv_nsec - t0.tv_nsec) / 1e6, reads);
    }
    puts("ok"); free(mem); return 0;
}
