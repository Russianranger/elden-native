// rules.h: rule files read, their values put into tables made here (no game's) and taken back, and FP that comes back over time
#include "../rules.h"
#include <assert.h>
static uint8_t mem[4 << 20]; static size_t top = 0x1000; static int refuse;
enum { BASE = 0x40000000 };
static int in(uint64_t a, size_t n) { return a >= BASE && a - BASE <= sizeof mem && n <= sizeof mem - (a - BASE); }
static int rd(void *c, uint64_t a, void *o, size_t n) { (void)c; if (!in(a, n)) return -1; memcpy(o, mem + (a - BASE), n); return 0; }
static int wr(void *c, uint64_t a, const void *b, size_t n) { (void)c; if (refuse || !in(a, n)) return -1; memcpy(mem + (a - BASE), b, n); return 0; }
static char said[40][400]; static int nsaid; static void say(void *c, const char *t) { (void)c; assert(nsaid < 40); snprintf(said[nsaid++], sizeof said[0], "%s", t); }
static int told(const char *w) { for (int i = 0; i < nsaid; i++) if (strstr(said[i], w)) return 1; printf("not said: %s\n", w); for (int i = 0; i < nsaid; i++) puts(said[i]); return 0; }
static const pt_mem M = {rd, NULL};
// a table of this kind with these rows, each byte of a row's data its place in the list of rows + 1
static void mk(int table, const int32_t *id, uint32_t rows, pt_table *t) {
    uint8_t *o = mem + top, *f = o + 16; uint32_t size = ru_tables[table].row_size; uint64_t data = (0x40 + rows * 0x18 + 15) & ~15ull, name = data + (uint64_t)rows * size, end = name + strlen(ru_tables[table].type) + 1, list = (end + 15) & ~15ull;
    pt_w32(o, (uint32_t)end); pt_w32(o + 4, rows); pt_w32(f, (uint32_t)name); pt_w16(f + 0xa, (uint16_t)rows); pt_w64(f + 0x10, name); f[0x2d] = 0x85; pt_w64(f + 0x30, data); strcpy((char *)f + name, ru_tables[table].type);
    for (uint32_t i = 0; i < rows; i++) { uint8_t *e = f + 0x40 + i * 0x18; pt_w32(e, (uint32_t)id[i]); pt_w64(e + 8, data + (uint64_t)i * size); memset(f + data + (uint64_t)i * size, (int)i + 1, size); pt_w32(f + list + i * 8, (uint32_t)id[i]); pt_w32(f + list + i * 8 + 4, i); }
    assert(pt_look(&M, BASE + top + 16, t) && t->list); top += 16 + list + rows * 8 + 64; top &= ~15ull;
}
static double val(const pt_table *t, int table, int32_t row, const char *field) { uint8_t b[4]; const pt_field *f = ru_field(table, field, strlen(field)); assert(f && !rd(NULL, pt_row(&M, t, row) + f->at, b, (size_t)pt_width(f->kind))); return pt_get(f, b); }
int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0);
    static ru_op ops[RU_OPS]; ru_set s = {.op = ops, .say = say}; int magic = ru_table_at("Magic", 5), stone = ru_table_at("BuddyStoneParam", 15), sp = ru_table_at("SpEffectParam", 13), failed;
    assert(magic == 0 && stone == 3 && ru_table_at("Magi", 4) < 0 && ru_table_at("Magics", 6) < 0);
    // the places of the fields: rising never past the row, none twice in a table under one name
    for (int i = 0; i < RU_FIELDS; i++) {
        int t = ru_table_at(ru_fields[i].table, strlen(ru_fields[i].table)); assert(t >= 0 && ru_fields[i].row_size == ru_tables[t].row_size && ru_fields[i].at + pt_width(ru_fields[i].kind) <= ru_fields[i].row_size && ru_fields[i].at % pt_width(ru_fields[i].kind) == 0);
        for (int j = 0; j < i; j++) assert(strcmp(ru_fields[i].table, ru_fields[j].table) || (strcmp(ru_fields[i].name, ru_fields[j].name) && (ru_fields[i].at != ru_fields[j].at || (ru_fields[i].kind == PT_BIT && ru_fields[i].bit != ru_fields[j].bit))));
    }
    pt_table t[RU_TABLES] = {{0}}; static const int32_t spells[] = {4000, 5000, 5030}, stones[] = {1, 2, 9, 40}, effects[] = {0, 212000};
    mk(magic, spells, 3, &t[magic]); mk(stone, stones, 4, &t[stone]); mk(sp, effects, 2, &t[sp]); static uint8_t before[sizeof mem]; memcpy(before, mem, sizeof mem);
    static const char text[] = "\xef\xbb\xbf# ours\r\n\r\nrules 1\r\nname = First steps   # a note\r\nshow tables\r\n\r\n[player]\r\nfp_regen = 1.5\r\nfp_regen_wait=2\r\n[Magic 5030]\r\n  mp = 18\r\nrefCategory1 = 2 # an effect\r\nrefId1=212000\r\nenableRiding = 1\r\n"
        "[ BuddyStoneParam  * ]\nactivateRange = 65535\nsummonedEventFlagId = 0\n[SpEffectParam 212000]\nchangeMpRate = -1.25\nstateInfo = 357";
    assert(ru_parse(&s, text, sizeof text - 1) && !s.bad && !nsaid && s.n == 8 && s.fp_regen == 1.5 && s.fp_wait == 2 && s.tables && !strcmp(s.name, "First steps"));
    const ru_mem w = {.m = &M, .write = wr}; assert(ru_apply(&s, &w, t, &failed) == 4 + 4 * 2 + 2 && !failed);
    assert(val(&t[magic], magic, 5030, "mp") == 18 && val(&t[magic], magic, 5030, "refCategory1") == 2 && val(&t[magic], magic, 5030, "refId1") == 212000 && val(&t[magic], magic, 5030, "enableRiding") == 1 && val(&t[magic], magic, 5030, "stamina") == 0x0303);
    assert(val(&t[magic], magic, 5000, "mp") == 0x0202 && val(&t[stone], stone, 1, "activateRange") == 65535 && val(&t[stone], stone, 40, "summonedEventFlagId") == 0 && val(&t[stone], stone, 9, "buddyId") == 0x03030303 && val(&t[sp], sp, 212000, "changeMpRate") == -1.25 && val(&t[sp], sp, 212000, "stateInfo") == 357);
    assert(!ru_apply(&s, &w, t, &failed) && !failed);   // a second time: nothing left to change
    pt_w16(mem + (pt_row(&M, &t[magic], 5030) + 0x10 - BASE), 99); assert(ru_apply(&s, &w, t, &failed) == 1 && val(&t[magic], magic, 5030, "mp") == 18);   // the game set one back
    memcpy(mem, before, sizeof mem);
    // lines that are wrong are said with their number and left out; the rest counts
    static const char wrong[] = "rules 1\nmp = 3\n[Magic 5030]\nmp = lots\nmp = 70000\nmana = 3\nmp\nstamina = 7\n[Spells 3]\nmp = 9\n[Magic]\nmp = 9\n[Magic 5030\nmp = 9\n[player]\nhp_regen = 1\nfp_regen = 200\n[Magic 5031]\nmp = 1\n[NpcParam 3]\nhp = 9\n";
    nsaid = 0; assert(ru_parse(&s, wrong, sizeof wrong - 1) && s.n == 3 && s.bad == 10 && s.fp_regen == 0);
    assert(told("line 2: a value before") && told("line 4: \"lots\" is not a number") && told("line 5: 70000 does not fit mp") && told("line 6: Magic has no field mana") && told("line 7: no =") && told("line 9: no table called Spells") && told("line 11: which row of Magic?") && told("line 13: no ]") && told("line 16: [player] has no hp_regen") && told("line 17: [player] has no fp_regen = 200"));
    nsaid = 0; assert(ru_apply(&s, &w, t, &failed) == 1 && failed == 2 && told("line 19: Magic has no row 5031") && told("line 21: the table NpcParam was not found") && val(&t[magic], magic, 5030, "stamina") == 7); memcpy(mem, before, sizeof mem);
    nsaid = 0; assert(!ru_parse(&s, "mp = 3\n", 7) && told("does not start with") && !ru_parse(&s, "", 0) && told("empty") && !ru_parse(&s, "rules 2\n", 8));
    // memory that takes no change: each rule is said
    ru_parse(&s, text, sizeof text - 1); refuse = 1; nsaid = 0; assert(!ru_apply(&s, &w, t, &failed) && failed == 8 && told("line 11: Magic 5030 mp could not be changed") && told("4 rows of BuddyStoneParam could not be changed")); refuse = 0;
    assert(!memcmp(before, mem, sizeof mem));
    // what the game has: a row, the rows with a value, what most rows have; asking changes nothing
    static const char ask[] = "rules 1\n[Magic 5030]\nshow\n[SpEffectParam *]\nshow stateInfo = 257\nshow stateInfo = 9\nshow pointers\n[BuddyStoneParam *]\nshow\n[Magic 7]\nshow\n[NpcParam *]\nshow\n[Magic 5030]\nshow mana = 3\nshowy = 3\n";
    pt_w16(mem + (pt_row(&M, &t[stone], 9) + 0x1c - BASE), 0x0101); { uint8_t *r = mem + (pt_row(&M, &t[magic], 5030) - BASE); pt_w32(r + 0x6c, 0xffffffffu); pt_w32(r + 0x78, 0xffffffffu); pt_w16(r + 0x10, 0); } memcpy(before, mem, sizeof mem); nsaid = 0; assert(ru_parse(&s, ask, sizeof ask - 1) && s.bad == 2 && s.n == 7 && told("Magic has no field mana") && told("Magic has no field showy")); nsaid = 0; ru_show(&s, &M, t);
    assert(told("Magic 5030: requirementLuck 3 stamina 771") && told("refId10 50529027") && told("Magic 5030: none (-1): refId2 refId4") && told("SpEffectParam with stateInfo 257: 1 of 2 rows: 0") && told("SpEffectParam with stateInfo 9: 0 of 2 rows") && told("Magic has no row 7") && told("NpcParam: not found"));
    assert(told("BuddyStoneParam, 4 rows:") && told("activateRange 257 in 2, 514 in 1, 1028 in 1;") && told(" isSpecial 1 in 2, 0 in 2;") && !memcmp(before, mem, sizeof mem)); { int f; assert(!ru_apply(&s, &w, t, &f) && !f); }

    // FP: 1 percent of 80 a second, looked at ten times a second: 48 points a minute, none while the bar is full, none for a while after a spell
    ru_fp fp = {0}; int32_t cur = 0; for (int i = 0; i < 600; i++) cur += ru_fp_step(&fp, 1, 0, cur, 80, 0.1); assert(cur == 47 || cur == 48);
    for (int i = 0; i < 2000; i++) cur += ru_fp_step(&fp, 1, 2, cur, 80, 0.1); assert(cur == 80);
    cur -= 30; int first = -1; for (int i = 0; i < 100; i++) { int32_t a = ru_fp_step(&fp, 1, 2, cur, 80, 0.1); if (a && first < 0) first = i; cur += a; } assert(first >= 31 && first <= 34);   // 2 s without, then 1.25 s for the first point
    int32_t was_at = cur; for (int i = 0; i < 20; i++) cur += ru_fp_step(&fp, 1, 2, cur, 80, 30.0); assert(cur - was_at <= 20 * 0.5 * 0.8 + 1);   // the app was away: not a bar full at once
    assert(!ru_fp_step(&fp, 1, 0, 90, 80, 0.1) && !ru_fp_step(&fp, 1, 0, 5, 0, 0.1) && !ru_fp_step(&fp, 1, 0, -1, 80, 0.1) && !ru_fp_step(&fp, 0, 0, 5, 80, 0.1));   // not a character's numbers, or off
    cur = 79; fp = (ru_fp){0}; for (int i = 0; i < 50; i++) { cur += ru_fp_step(&fp, 100, 0, cur, 80, 0.1); assert(cur <= 80); }   // never over the bar
    puts("ok"); return 0;
}
