// Finding one's way in a game's own code while it runs, for the log (hle_rules_look.c; "show code", "show calls", "show readers" of a rules file): the function around an address, by the
// table the module carries for its exceptions, and the places that hand a number to something. Nothing is changed. Pure logic: tests/t_code_find.c
#pragma once
#include <stdint.h>
#include <string.h>

typedef struct { const uint8_t *img; uint64_t size, text, hdr; uint32_t n; } cf_code;   // a module's image, its length, the end of its code; where its function table is and how many it names
static inline uint32_t cf_u32(const uint8_t *p) { uint32_t v; memcpy(&v, p, 4); return v; }
static inline int64_t cf_s32(const uint8_t *p) { int32_t v; memcpy(&v, p, 4); return v; }

// The table is the module's .eh_frame_hdr, which its MOD0 header names: a pair for each function, sorted, its start and its entry in .eh_frame, both counted from the table.
// 0: the module has none of the usual form, and nothing is known about where functions begin
static int cf_open_at(cf_code *c, const uint8_t *img, uint64_t size, uint64_t text, uint64_t hdr) {   // where the table is known otherwise: a library of the system's names it in its headers
    memset(c, 0, sizeof *c); c->img = img; c->size = size; c->text = text;
    if (hdr > size || hdr + 12 > size || img[hdr] != 1 || img[hdr + 1] != 0x1b || img[hdr + 2] != 3 || img[hdr + 3] != 0x3b) return 0;
    uint64_t n = cf_u32(img + hdr + 8); if (!n || n > (size - hdr - 12) / 8) return 0;
    c->hdr = hdr; c->n = (uint32_t)n; return 1;
}
static int cf_open(cf_code *c, const uint8_t *img, uint64_t size, uint64_t text) {
    memset(c, 0, sizeof *c); c->img = img; c->size = size; c->text = text; if (size < 8) return 0;
    uint64_t mod = cf_u32(img + 4); if (mod + 0x1c > size || memcmp(img + mod, "MOD0", 4)) return 0;
    return cf_open_at(c, img, size, text, mod + (uint64_t)cf_s32(img + mod + 0x10));
}
static uint64_t cf_start(const cf_code *c, uint32_t i) { return c->hdr + (uint64_t)cf_s32(c->img + c->hdr + 12 + (uint64_t)i * 8); }
// The function that holds this place: its start and end. 0: none does (padding, or the rewriter's own code)
static int cf_fn(const cf_code *c, uint64_t off, uint64_t *start, uint64_t *end) {
    uint32_t lo = 0, hi = c->n; if (!c->n || off >= c->text) return 0;
    while (lo < hi) { uint32_t mid = lo + (hi - lo) / 2; if (cf_start(c, mid) <= off) lo = mid + 1; else hi = mid; }   // lo: the first one that starts after it
    if (!lo) return 0;
    uint64_t s = cf_start(c, lo - 1), e = lo < c->n ? cf_start(c, lo) : c->text, fde = c->hdr + (uint64_t)cf_s32(c->img + c->hdr + 12 + (uint64_t)(lo - 1) * 8 + 4);
    if (fde + 16 <= c->size) { uint64_t len = cf_u32(c->img + fde + 12); if (len && s + len < e) e = s + len; }   // its own length, where the entry has it: the next one may start later
    if (off >= e || s >= e) return 0;
    *start = s; *end = e; return 1;
}

// Every place in [lo, hi) that puts the number into one of the first eight registers and calls within the next eight instructions, or compares a register with it: hit(place). Returns how many
static int cf_calls(const cf_code *c, uint64_t lo, uint64_t hi, uint32_t number, void (*hit)(void *ctx, uint64_t off), void *ctx) {
    int n = 0; if (hi > c->text) hi = c->text;
    const uint32_t low = number & 0xffff, high = number >> 16;
    for (uint64_t o = lo & ~3ull; o + 4 <= hi; o += 4) {
        uint32_t w = cf_u32(c->img + o);
        if (number < 4096 && (w & 0x7ffffc1f) == (0x7100001f | number << 10)) { n++; hit(ctx, o); continue; }   // cmp wN / xN, #number
        if ((w & 0x7fffffe0) != (0x52800000 | low << 5) || (w & 31) > 7) continue;                               // mov wN / xN, #its low half
        uint32_t r = w & 31; int whole = !high, called = 0;
        for (uint64_t k = o + 4; k + 4 <= hi && k <= o + 32; k += 4) {
            uint32_t v = cf_u32(c->img + k);
            if (!whole) { if ((v & 0x7fffffff) == (0x72a00000 | high << 5 | r)) whole = 1; else if ((v & 0x7f80001f) == (0x52800000 | r)) break; continue; }   // movk wN, #its high half, lsl #16
            if ((v >> 26) == 0x25 || (v & 0xfffffc1f) == 0xd63f0000) { called = 1; break; }                        // bl, blr
            if ((v & 0x5f80001f) == (0x52800000 | r) || (v >> 26) == 5 || (v & 0xfffffc1f) == 0xd65f0000) break;   // another number there (mov, movk), b, ret: this one is for something else
        }
        if (called) { n++; hit(ctx, o); }
    }
    return n;
}

// Every place in [lo, hi) that reaches this far into an object: the number put together in a register (mov, movk), or added to an address in two steps, the second one often part of a read or a
// write (add xD, xN, #its upper part, lsl #12; ldr ..., [xD, #the rest]). hit(place) of the first instruction. Returns how many
static int cf_uses(const cf_code *c, uint64_t lo, uint64_t hi, uint32_t number, void (*hit)(void *ctx, uint64_t off), void *ctx) {
    int n = 0; if (hi > c->text) hi = c->text;
    const uint32_t low = number & 0xffff, high = number >> 16, page = number >> 12, rest = number & 0xfff;
    for (uint64_t o = lo & ~3ull; o + 4 <= hi; o += 4) {
        uint32_t w = cf_u32(c->img + o), r = w & 31; int mov = (w & 0x7fffffe0) == (0x52800000 | low << 5), add = page && page < 4096 && (w & 0xfffffc00 & ~0x3e0u) == (0x91400000 | page << 10), yes = (mov && !high) || (add && !rest);
        for (uint64_t k = o + 4; (mov || add) && !yes && k + 4 <= hi && k <= o + 32; k += 4) {
            uint32_t v = cf_u32(c->img + k), size = v >> 30; if ((v >> 26 & 1) && (v >> 23 & 1)) size = 4;   // (a register of 128 bits)
            if (mov) yes = (v & 0x7fffffff) == (0x72a00000 | high << 5 | r);
            else yes = (v >> 5 & 31) == r && (((v & 0x3b000000) == 0x39000000 && (v >> 10 & 0xfff) << size == rest) || (v & 0xfffffc00 & ~0x3e0u) == (0x91000000 | rest << 10));
        }
        if (yes) { n++; hit(ctx, o); }
    }
    return n;
}
