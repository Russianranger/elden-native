// Those a game calls for the player (its "spirits"), found in the memory of the running game by what has to be there: the object that holds every character, the set of the called ones, the one
// that calls them, the effects on a character. Reading only. The places in these objects (sm_form) are the ones the modding community documents for the PC version; the player's address and the
// HP have been seen in this one. What follows a list or a tree lies elsewhere here, as those are built differently, and is looked for. What does not agree with the game's own tables and with
// itself counts as not found, and nothing is done with it. Pure logic, no system calls: tests/t_summons.c
#pragma once
#include "param_tables.h"
#include <math.h>

typedef struct {
    uint32_t player, caller;                              // in the object with every character: the address of the player's own, and of the one that calls the spirits
    uint16_t handle, row, team, effects, hit_by, parts;   // in a character: its handle, its row in the character table, its team, its effects, the handle of who hit it last, its parts
    uint16_t hp, mover, spot;                             // in the first part: the HP now and at most; which part moves it, and in that one where it stands
} sm_form;
static uint64_t sm_p(const pt_mem *m, uint64_t a) { uint8_t b[8]; if (!a || (a & 7) || pt_rd(m, a, b, 8)) return 0; uint64_t v = pt_u64(b); return v & 7 ? 0 : v; }   // an address that stands here, 0: none
static int32_t sm_i(const pt_mem *m, uint64_t a, int32_t none) { uint8_t b[4]; return !a || pt_rd(m, a, b, 4) ? none : (int32_t)pt_u32(b); }

// ---------- A character ----------
typedef struct { uint64_t me, hp_at, handle, by; int32_t row, hp, most; uint8_t team; } sm_chr;
static int sm_chr_at(const pt_mem *m, const sm_form *f, uint64_t at, sm_chr *c) {   // 1: there is one
    uint8_t b[0x200], v[8]; size_t n = f->parts + 8u; memset(c, 0, sizeof *c); if (!at || (at & 7) || n > sizeof b || pt_rd(m, at, b, n)) return 0;
    c->me = at; c->handle = pt_u64(b + f->handle); c->by = pt_u64(b + f->hit_by); c->row = (int32_t)pt_u32(b + f->row); c->team = b[f->team];
    uint64_t first = sm_p(m, pt_u64(b + f->parts)); if (!first || pt_rd(m, first + f->hp, v, 8)) return 0;
    c->hp_at = first + f->hp; c->hp = (int32_t)pt_u32(v); c->most = (int32_t)pt_u32(v + 4); return c->most > 0 && c->most < 100000000 && c->hp >= 0 && c->hp < 100000000;
}
static int sm_spot(const pt_mem *m, const sm_form *f, uint64_t at, float p[3]) {   // where it stands: 1, metres
    uint8_t b[16]; float v[4]; uint64_t mover = sm_p(m, sm_p(m, at + f->parts) + f->mover); if (!mover || pt_rd(m, mover + f->spot, b, 16)) return 0;
    memcpy(v, b, 16); for (int i = 0; i < 3; i++) { if (!isfinite(v[i]) || fabsf(v[i]) > 100000) return 0; p[i] = v[i]; }
    return p[0] != 0 || p[1] != 0 || p[2] != 0;
}
// Its effects: a list, each entry with the address of its row in the effect table, its ID and the time it has left. How many there are, -1: nothing of that form
typedef struct { int32_t id; float left; } sm_ef;
static int sm_effects(const pt_mem *m, const sm_form *f, uint64_t at, sm_ef *out, int cap) {
    uint8_t b[0x48]; int n = 0; uint64_t list = sm_p(m, at + f->effects); if (!list || sm_p(m, list + 0x10) != at) return -1;
    for (uint64_t e = sm_p(m, list + 8); e && n < cap && !(e & 7) && !pt_rd(m, e, b, sizeof b); e = pt_u64(b + 0x30)) { out[n].id = (int32_t)pt_u32(b + 8); memcpy(&out[n++].left, b + 0x44, 4); }
    return n;
}
static int sm_effects_fit(const pt_mem *m, const sm_form *f, uint64_t at, const pt_table *t) {   // does every entry's address lead to the row of its ID? 0: another form, or an effect without a row
    uint8_t b[0x48]; int n = 0; uint64_t list = sm_p(m, at + f->effects); if (!list || sm_p(m, list + 0x10) != at) return 0;
    for (uint64_t e = sm_p(m, list + 8); e && n < 256; e = pt_u64(b + 0x30), n++) { if ((e & 7) || pt_rd(m, e, b, sizeof b) || pt_row(m, t, (int32_t)pt_u32(b + 8)) != pt_u64(b)) return 0; }
    return n > 0;
}

// ---------- Every character, and the called ones ----------
// The game keeps its characters in sets, each with a number, how many places it has and where they are (0x10 bytes each, the character's address first). Three that it has once follow on each
// other, with numbers that do: the players, the ghosts of others, the called ones. The first is known by the player in it
typedef struct { uint64_t slots; uint32_t n; } sm_set;
static int sm_set_find(const pt_mem *m, const sm_form *f, uint64_t world, uint64_t player, sm_set *out, uint8_t *b, size_t size) {   // b: room to read into, 4 KiB or more
    for (uint64_t a = world, end = world + f->player; a + 0x100 < end; a += size - 0x100) {
        size_t k = end - a < size ? (size_t)(end - a) : size; if (pt_rd(m, a, b, k)) continue;
        for (size_t i = 0; i + 0x20 <= k; i += 8) {
            uint32_t n = pt_u32(b + i + 0x10), nr = pt_u32(b + i + 8); uint64_t s = pt_u64(b + i + 0x18), q = a + i; uint8_t v[16 * 0x10], one[0x20], two[0x20]; int in = 0; if (!n || n > 16 || !s || (s & 7) || pt_rd(m, s, v, n * 0x10)) continue;
            for (uint32_t j = 0; j < n; j++) in |= pt_u64(v + j * 0x10) == player;
            for (uint64_t d = 0x48; in && d <= 0xa0; d += 8) {
                if (pt_rd(m, q + d, one, 0x20) || pt_rd(m, q + 2 * d, two, 0x20) || pt_u32(one + 8) != nr + 1 || pt_u32(two + 8) != nr + 2) continue;
                uint32_t n1 = pt_u32(one + 0x10), n2 = pt_u32(two + 0x10); uint64_t s2 = pt_u64(two + 0x18); if (!n1 || n1 > 4096 || n2 < 8 || n2 > 1024 || !s2 || (s2 & 7)) continue;
                out->slots = s2; out->n = n2; return 1;
            }
        }
    }
    return 0;
}
// The list the game makes of all of them each frame: the address of its first, of its end and of the end of its room, which stay the same size. 0: not found
static uint64_t sm_all_find(const pt_mem *m, const sm_form *f, uint64_t world, uint64_t player, uint8_t *b, size_t size) {
    uint8_t v[0x100]; uint64_t from = world + f->player; size_t k = size < 0x2800 ? size : 0x2800; if (pt_rd(m, from, b, k)) return 0;
    for (size_t i = 8; i + 24 <= k; i += 8) {
        uint64_t lo = pt_u64(b + i), hi = pt_u64(b + i + 8), room = pt_u64(b + i + 16); if (!lo || (lo & 7) || (hi & 7) || hi <= lo || room < hi || room - lo < 0x1000 || room - lo > 0x40000 || (room - lo & 0xff)) continue;
        for (uint64_t a = lo; a < hi; a += sizeof v) { size_t n = hi - a < sizeof v ? (size_t)(hi - a) : sizeof v; if (pt_rd(m, a, v, n)) break; for (size_t j = 0; j < n; j += 8) if (pt_u64(v + j) == player) return from + i; }
    }
    return 0;
}

// ---------- The one that calls them ----------
// It begins with a tree of the groups (the BuddyParam rows that have one trigger), then holds the call that waits to be carried out, -1 for none, and the last that was. at + ask: that call; 4
// further the last; 0x18 further the summoning stone in reach, 0x1c the one of those who are out (0: none)
typedef struct { uint64_t at; uint16_t ask; } sm_caller;
static uint64_t sm_group(const pt_mem *m, uint64_t caller, int32_t key) {   // the group's place in the tree, 0: it has none
    uint8_t b[0x24]; uint64_t n = sm_p(m, caller + 8);
    for (int i = 0; n && !(n & 7) && i < 64; i++) { if (pt_rd(m, n, b, sizeof b)) return 0; int32_t k = (int32_t)pt_u32(b + 0x20); if (k == key) return n; n = pt_u64(b + (key < k ? 0 : 8)); }
    return 0;
}
static int sm_call_ok(const pt_mem *m, uint64_t caller, int32_t v) { return v == -1 || (v > 0 && sm_group(m, caller, v / 100 * 100)); }
static int sm_stone_ok(const pt_mem *m, const pt_table *stones, int32_t v) { return !v || (v > 0 && (!stones || pt_place(m, stones, v) >= 0)); }
static int sm_caller_at(const pt_mem *m, uint64_t at, int32_t key, const pt_table *stones, sm_caller *c) {   // key: a group the game surely has. 2 found; 1: its tree is there, the call is not where it could be
    uint8_t b[0x80]; if (!at || (at & 7) || !sm_group(m, at, key) || pt_rd(m, at, b, sizeof b)) return 0;
    c->at = at; c->ask = 0;
    for (uint16_t i = 0x20; i <= 0x40; i += 8) {
        int32_t ask = (int32_t)pt_u32(b + i), last = (int32_t)pt_u32(b + i + 4), near_ = (int32_t)pt_u32(b + i + 0x18), own = (int32_t)pt_u32(b + i + 0x1c); uint64_t n = pt_u64(b + i - 0x10);
        if (n && n < 100000 && sm_call_ok(m, at, ask) && sm_call_ok(m, at, last) && sm_stone_ok(m, stones, near_) && sm_stone_ok(m, stones, own)) { c->ask = i; return 2; }
    }
    return 1;
}
static int sm_caller_find(const pt_mem *m, const sm_form *f, uint64_t world, int32_t key, const pt_table *stones, sm_caller *c) {   // where it was, else around the player's
    sm_caller one = {0}; int r = sm_caller_at(m, sm_p(m, world + f->caller), key, stones, c); if (r) return r;
    for (uint32_t i = f->player > 0x200 ? f->player - 0x200 : 0; i < f->player + 0x400; i += 8) if ((r = sm_caller_at(m, sm_p(m, world + i), key, stones, &one))) { *c = one; return r; }
    return 0;
}
static uint16_t sm_spot_in(const pt_mem *m, uint64_t at, uint16_t from, uint16_t to, const float p[3]) {   // where in an object a place near this one is noted, 0: nowhere
    for (uint16_t i = from; i + 12 <= to; i += 4) { uint8_t b[12]; float v[3]; if (pt_rd(m, at + i, b, 12)) return 0; memcpy(v, b, 12); if (fabsf(v[0] - p[0]) < 12 && fabsf(v[1] - p[1]) < 8 && fabsf(v[2] - p[2]) < 12) return i; }
    return 0;
}
// Each one's part of what the player lost: percent of it over all of them, rounded up; the last point of HP stays
static int32_t sm_part(int32_t lost, int32_t percent, int n, int32_t hp) { int64_t all = (int64_t)lost * percent, by = 100ll * n; int64_t p = n > 0 && lost > 0 ? (all + by - 1) / by : 0; return hp <= 1 ? 0 : (int32_t)(p < hp - 1 ? p : hp - 1); }
