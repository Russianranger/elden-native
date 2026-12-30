// summons.h: the player's called ones found in a memory made up here: a world of characters, sets of them, the one that calls them with its tree of groups, effects, HP
#include "../summons.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
static uint8_t mem[2 << 20]; enum { BASE = 0x50000000, WORLD = 0x1000, PLAYER = 0x40000, CALLER = 0x50000 };
static int rd(void *c, uint64_t a, void *o, size_t n) { (void)c; if (a < BASE || a - BASE > sizeof mem || n > sizeof mem - (a - BASE)) return -1; memcpy(o, mem + (a - BASE), n); return 0; }
static const pt_mem M = {rd, NULL};
static const sm_form F = {.player = 0x1eb90, .caller = 0x1ebc0, .handle = 8, .row = 0x60, .team = 0x6c, .effects = 0x178, .hit_by = 0x180, .parts = 0x190, .hp = 0x160, .mover = 0x68, .spot = 0x70, .step = 0xb0, .every = 0xb4, .forced = 0x1c4};
static void w32(uint32_t at, uint32_t v) { pt_w32(mem + at, v); } static void w64(uint32_t at, uint64_t v) { pt_w64(mem + at, v); } static void wa(uint32_t at, uint32_t to) { w64(at, to ? BASE + to : 0); }
static void wf(uint32_t at, float v) { memcpy(mem + at, &v, 4); }
static uint32_t top = 0x100000; static uint32_t room(uint32_t n) { uint32_t a = top; top = (top + n + 15) & ~15u; return a; }
static void chr(uint32_t at, int32_t row, uint8_t team, int32_t hp, int32_t most, float x, float y, float z) {
    uint32_t parts = room(0x80), first = room(0x200), mover = room(0x100); w64(at, BASE + 0x100); w64(at + 8, 0x7000000000ull + at); w32(at + 0x60, (uint32_t)row); mem[at + 0x6c] = team; wa(at + 0x190, parts); wa(parts, first); wa(parts + 0x68, mover);
    w32(first + 0x160, (uint32_t)hp); w32(first + 0x164, (uint32_t)most); wf(mover + 0x70, x); wf(mover + 0x74, y); wf(mover + 0x78, z); wf(mover + 0x7c, 1);
}
static uint32_t node(int32_t key, uint32_t left, uint32_t right) { uint32_t n = room(0x60); wa(n, left); wa(n + 8, right); mem[n + 0x18] = 1; w32(n + 0x20, (uint32_t)key); return n; }
static size_t table(uint32_t at, const char *type, const int32_t *id, uint32_t rows, uint32_t size, pt_table *t) {   // as in t_rules.c
    uint8_t *o = mem + at, *f = o + 16; uint64_t data = (0x40 + rows * 0x18 + 15) & ~15ull, name = data + (uint64_t)rows * size, end = name + strlen(type) + 1, list = (end + 15) & ~15ull;
    pt_w32(o, (uint32_t)end); pt_w32(o + 4, rows); pt_w32(f, (uint32_t)name); pt_w16(f + 0xa, (uint16_t)rows); pt_w64(f + 0x10, name); f[0x2d] = 0x85; pt_w64(f + 0x30, data); strcpy((char *)f + name, type);
    for (uint32_t i = 0; i < rows; i++) { uint8_t *e = f + 0x40 + i * 0x18; pt_w32(e, (uint32_t)id[i]); pt_w64(e + 8, data + (uint64_t)i * size); pt_w32(f + list + i * 8, (uint32_t)id[i]); pt_w32(f + list + i * 8 + 4, i); }
    assert(pt_look(&M, BASE + at + 16, t) && t->list); return 16 + list + rows * 8;
}
int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0); static uint8_t buf[0x2800]; const uint64_t W = BASE + WORLD, P = BASE + PLAYER; float p[3]; sm_chr c;
    // characters
    chr(PLAYER, 0, 1, 300, 414, 100, 20, -40); wa(WORLD + F.player, PLAYER); uint32_t dead[3]; for (int i = 0; i < 3; i++) { dead[i] = room(0x600); chr(dead[i], 135000000 + i, 47, 50 * i, 100, 101, 20, -41); }
    assert(sm_chr_at(&M, &F, P, &c) && c.hp == 300 && c.most == 414 && c.team == 1 && c.handle == 0x7000000000ull + PLAYER && c.me == P && !sm_chr_at(&M, &F, P + 4, &c) && !sm_chr_at(&M, &F, 0, &c) && !sm_chr_at(&M, &F, BASE + 0x9000, &c));
    assert(sm_chr_at(&M, &F, BASE + dead[1], &c) && c.row == 135000001 && c.hp == 50 && rd(NULL, c.hp_at, &c.hp, 4) == 0 && c.hp == 50 && sm_spot(&M, &F, P, p) && p[0] == 100 && p[2] == -40 && !sm_spot(&M, &F, BASE + 0x9000, p));

    // sets: many small ones, the players', the ghosts', the called ones' behind each other; a wrong one that holds the player as well
    sm_set s; assert(!sm_set_find(&M, &F, W, P, &s, buf, sizeof buf));
    uint32_t ps = room(6 * 16), gs = room(15 * 16), ss = room(80 * 16), other = room(4 * 16); wa(ps + 2 * 16, PLAYER); wa(other, PLAYER); w32(WORLD + 0x500 + 8, 3); w32(WORLD + 0x500 + 0x10, 4); wa(WORLD + 0x500 + 0x18, other);
    static const struct { uint32_t nr, n; } set[] = {{196, 6}, {197, 15}, {198, 80}, {199, 20}}; const uint32_t at[] = {ps, gs, ss, gs};
    for (uint32_t i = 0; i < 4; i++) { uint32_t q = WORLD + 0x10ee8 + i * 0x68; w64(q, BASE + 0x100); w32(q + 8, set[i].nr); w32(q + 0x10, set[i].n); wa(q + 0x18, at[i]); }
    assert(sm_set_find(&M, &F, W, P, &s, buf, sizeof buf) && s.slots == BASE + ss && s.n == 80 && sm_set_find(&M, &F, W, P, &s, buf, 0x400) && s.slots == BASE + ss);
    w32(WORLD + 0x10ee8 + 0x68 + 8, 5); assert(!sm_set_find(&M, &F, W, P, &s, buf, sizeof buf)); w32(WORLD + 0x10ee8 + 0x68 + 8, 197);   // numbers that do not follow on each other
    // every character: room for 2048, the player among them
    assert(!sm_all_find(&M, &F, W, P, buf, sizeof buf)); uint32_t all = room(0x4000), v = WORLD + 0x1f8a0; for (int i = 0; i < 90; i++) wa(all + (uint32_t)i * 8, i == 70 ? PLAYER : dead[i % 3]);
    wa(v, all); wa(v + 8, all + 90 * 8); wa(v + 16, all + 0x4000); assert(sm_all_find(&M, &F, W, P, buf, sizeof buf) == BASE + v); wa(v + 8, all + 60 * 8); assert(!sm_all_find(&M, &F, W, P, buf, sizeof buf)); wa(v + 8, all + 90 * 8);

    // the one that calls: a tree of groups at its start, a word more before the call than the PC version has, and one form without
    sm_caller k = {0};
    assert(!sm_caller_find(&M, &F, W, 200000, &k)); uint32_t l = node(200000, 0, 0), r = node(20200000, node(258000, 0, 0), 0), root = node(215000, l, r); wa(CALLER, l); wa(CALLER + 8, root); wa(WORLD + F.caller, CALLER);
    assert(sm_group(&M, BASE + CALLER, 200000) == BASE + l && sm_group(&M, BASE + CALLER, 258000) && sm_group(&M, BASE + CALLER, 20200000) == BASE + r && !sm_group(&M, BASE + CALLER, 212000) && !sm_group(&M, BASE + PLAYER, 200000));
    assert(sm_caller_find(&M, &F, W, 200000, &k) == 1 && !k.ask && !sm_caller_find(&M, &F, W, 212000, &k));   // its tree alone; and not without a group that must be there
    w64(CALLER + 0x18, 85); w32(CALLER + 0x28, 0xffffffffu); w32(CALLER + 0x2c, 215003); w32(CALLER + 0x40, 10000102); assert(sm_caller_find(&M, &F, W, 200000, &k) == 2 && k.at == BASE + CALLER && k.ask == 0x28);
    w32(CALLER + 0x40, 777); assert(sm_caller_find(&M, &F, W, 200000, &k) == 1); w32(CALLER + 0x40, 10000100); w32(CALLER + 0x2c, 299900); assert(sm_caller_find(&M, &F, W, 200000, &k) == 1); w32(CALLER + 0x2c, 0xffffffffu);
    wa(WORLD + F.caller, 0); wa(WORLD + F.player + 0x88, CALLER); assert(sm_caller_find(&M, &F, W, 200000, &k) == 2 && k.ask == 0x28);   // elsewhere near the player's address
    memset(mem + CALLER + 0x10, 0, 0x70); w64(CALLER + 0x10, 85); w32(CALLER + 0x20, 0xffffffffu); w32(CALLER + 0x24, 0xffffffffu); assert(sm_caller_find(&M, &F, W, 200000, &k) == 2 && k.ask == 0x20);
    assert(!sm_spot(&M, &F, BASE + CALLER, p) && sm_spot(&M, &F, P, p) && !sm_spot_in(&M, BASE + CALLER, 0x60, 0x140, p)); wf(CALLER + 0xc0, 103); wf(CALLER + 0xc4, 20.5f); wf(CALLER + 0xc8, -44); assert(sm_spot_in(&M, BASE + CALLER, 0x60, 0x140, p) == 0xc0 && !sm_spot_in(&M, BASE + CALLER, 0x60, 0xc8, p));

    // effects: a list of three; another owner; an entry whose row is not the one of its ID
    static const int32_t effects[] = {0, 9540, 102006}; pt_table et; table(0x70000, "SP_EFFECT_PARAM_ST", effects, 3, 0x390, &et); sm_ef e[8]; assert(sm_effects(&M, &F, P, e, 8) == -1 && !sm_effects_fit(&M, &F, P, &et));
    uint32_t list = room(0x40), en[3]; wa(PLAYER + 0x178, list); wa(list + 0x10, PLAYER); for (int i = 0; i < 3; i++) en[i] = room(0x80);
    for (int i = 0; i < 3; i++) { w64(en[i], pt_row(&M, &et, effects[2 - i])); w32(en[i] + 8, (uint32_t)effects[2 - i]); wa(en[i] + 0x30, i < 2 ? en[i + 1] : 0); wf(en[i] + 0x44, i ? -1 : 1.5f); } assert(!sm_effects(&M, &F, P, e, 8)); wa(list + 8, en[0]);
    assert(sm_effects(&M, &F, P, e, 8) == 3 && e[0].id == 102006 && e[0].left == 1.5f && e[1].id == 9540 && e[2].id == 0 && e[2].left == -1 && sm_effects(&M, &F, P, e, 2) == 2 && sm_effects_fit(&M, &F, P, &et));
    w32(en[1] + 8, 0); assert(!sm_effects_fit(&M, &F, P, &et)); w32(en[1] + 8, 9540); wa(list + 0x10, dead[0]); assert(sm_effects(&M, &F, P, e, 8) == -1);

    // how often the game works on one: as it likes, every fifth frame by a flag, and places that hold something else
    int32_t often; uint32_t flags; wf(PLAYER + 0xb0, 0.033f); w32(PLAYER + 0x1c4, 0x12); assert(sm_every(&M, &F, P, &often, &flags) && !often && flags == 0x12); w32(PLAYER + 0xb4, 5); assert(sm_every(&M, &F, P, &often, &flags) && !often);
    w32(PLAYER + 0x1c4, 0x13); assert(sm_every(&M, &F, P, &often, &flags) && often == 5); w32(PLAYER + 0xb4, 500); assert(!sm_every(&M, &F, P, &often, &flags)); w32(PLAYER + 0xb4, 2); wf(PLAYER + 0xb0, 9); assert(!sm_every(&M, &F, P, &often, &flags));
    // a fifth of 100 on four of them, on 17, on none; one HP stays
    assert(sm_part(100, 20, 4, 90) == 5 && sm_part(100, 20, 17, 90) == 2 && sm_part(3, 20, 7, 90) == 1 && sm_part(1000, 100, 1, 90) == 89 && !sm_part(100, 20, 0, 90) && !sm_part(100, 20, 4, 1) && !sm_part(0, 20, 4, 90) && !sm_part(-5, 20, 4, 90));
    // what the character is made of: an object the player's leads to, with eight numbers whose sum is the level and 79 more; another object before it does not count that way
    static const int32_t made[] = {10, 13, 10, 12, 12, 9, 14, 9}; int32_t v9[SM_STATS], sum; uint32_t wrong = room(0x200), data = room(0x200); assert(!sm_stats_find(&M, P, 0x400, 0x900)); wa(PLAYER + 0x500, wrong); wa(PLAYER + 0x5a8, data);
    for (int i = 0; i < 8; i++) { w32(wrong + 0x3c + (uint32_t)i * 4, 20); w32(data + 0x3c + (uint32_t)i * 4, (uint32_t)made[i]); } w32(wrong + 0x68, 80); w32(data + 0x68, 10); uint64_t st = sm_stats_find(&M, P, 0x400, 0x900);
    assert(st == BASE + data + 0x3c && sm_stats_at(&M, st, v9) && v9[5] == 9 && v9[6] == 14 && v9[8] == 10 && !sm_stats_at(&M, st + 4, v9) && !sm_stats_at(&M, 0, v9) && !sm_stats_find(&M, P, 0x400, 0x5a8)); w32(data + 0x68, 11); assert(!sm_stats_at(&M, st, v9));
    w32(data + 0x68, 10); assert(sm_stats_at(&M, st, v9) && sm_level(v9, 1 << 5 | 1 << 6, 24, 104, &sum) == 0 && sum == 23); v9[5] = 32; assert(sm_level(v9, 1 << 5 | 1 << 6, 24, 104, &sum) == 2 && sum == 46); v9[6] = 71; assert(sm_level(v9, 1 << 5 | 1 << 6, 24, 104, &sum) == 9);
    v9[6] = 72; assert(sm_level(v9, 1 << 5 | 1 << 6, 24, 104, &sum) == 10 && sm_level(v9, 1 << 8, 1, 150, &sum) == 0 && sum == 10 && sm_level(v9, 1 << 8, 5, 5, &sum) == 0);
    // memory at random: nothing is found and nothing is read outside
    srand(5); for (int i = 0; i < 40; i++) { for (size_t j = 0; j < sizeof mem; j += 4) pt_w32(mem + j, rand() % 3 ? (uint32_t)rand() % 200 : BASE + ((uint32_t)rand() % sizeof mem & ~7u)); (void)sm_set_find(&M, &F, W, P, &s, buf, sizeof buf); (void)sm_stats_find(&M, P, 0x400, 0x900); (void)sm_all_find(&M, &F, W, P, buf, sizeof buf); (void)sm_caller_find(&M, &F, W, 200000, &k); (void)sm_effects(&M, &F, P, e, 8); }
    puts("ok"); return 0;
}
