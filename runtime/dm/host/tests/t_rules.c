// rules.h: rule files read, their values put into tables made here (no game's) and taken back, and FP that comes back over time
#include "../rules.h"
#include <assert.h>
static uint8_t mem[4 << 20]; static size_t top = 0x1000; static int refuse;
enum { BASE = 0x40000000 };
static int in(uint64_t a, size_t n) { return a >= BASE && a - BASE <= sizeof mem && n <= sizeof mem - (a - BASE); }
static int rd(void *c, uint64_t a, void *o, size_t n) { (void)c; if (!in(a, n)) return -1; memcpy(o, mem + (a - BASE), n); return 0; }
static int wr(void *c, uint64_t a, const void *b, size_t n) { (void)c; if (refuse || !in(a, n)) return -1; memcpy(mem + (a - BASE), b, n); return 0; }
static char said[80][400]; static int nsaid; static void say(void *c, const char *t) { (void)c; assert(nsaid < 80); snprintf(said[nsaid++], sizeof said[0], "%s", t); }
static int told(const char *w) { for (int i = 0; i < nsaid; i++) if (strstr(said[i], w)) return 1; printf("not said: %s\n", w); for (int i = 0; i < nsaid; i++) puts(said[i]); return 0; }
static const pt_mem M = {rd, NULL};
// a table of this kind with these rows, each byte of a row's data its place in the list of rows + 1
static void mk(int table, const int32_t *id, uint32_t rows, ru_inst *x) {
    pt_table *t = &x->t; memset(x, 0, sizeof *x); x->name = (uint8_t)table;
    uint8_t *o = mem + top, *f = o + 16; uint32_t size = ru_tables[table].row_size; uint64_t data = (0x40 + rows * 0x18 + 15) & ~15ull, name = data + (uint64_t)rows * size, end = name + strlen(ru_tables[table].type) + 1, list = (end + 15) & ~15ull;
    pt_w32(o, (uint32_t)end); pt_w32(o + 4, rows); pt_w32(f, (uint32_t)name); pt_w16(f + 0xa, (uint16_t)rows); pt_w64(f + 0x10, name); f[0x2d] = 0x85; pt_w64(f + 0x30, data); strcpy((char *)f + name, ru_tables[table].type);
    for (uint32_t i = 0; i < rows; i++) { uint8_t *e = f + 0x40 + i * 0x18; pt_w32(e, (uint32_t)id[i]); pt_w64(e + 8, data + (uint64_t)i * size); memset(f + data + (uint64_t)i * size, (int)i + 1, size); pt_w32(f + list + i * 8, (uint32_t)id[i]); pt_w32(f + list + i * 8 + 4, i); }
    assert(pt_look(&M, BASE + top + 16, t) && t->list); top += 16 + list + rows * 8 + 64; top &= ~15ull;
}
static double val(const ru_inst *x, int table, int32_t row, const char *field) { uint8_t b[4]; const pt_field *f = ru_field(table, field, strlen(field)); assert(f && x->name == table && !rd(NULL, pt_row(&M, &x->t, row) + f->at, b, (size_t)pt_width(f->kind))); return pt_get(f, b); }
static uint8_t *at(uint64_t a) { return mem + (a - BASE); }
int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0);
    static ru_op ops[RU_OPS]; static ru_ask asks[RU_ASKS]; static ru_turn turns[RU_TURNS]; static ru_text texts[RU_TEXTS]; static char words[RU_WORDS]; ru_set s = {.op = ops, .ask = asks, .turn = turns, .text = texts, .words = words, .say = say};
    int magic = ru_table_at("Magic", 5), stone = ru_table_at("BuddyStoneParam", 15), sp = ru_table_at("SpEffectParam", 13), dist = ru_table_at("LoadBalancerNewDrawDistScaleParam", 33), failed;
    assert(magic == 0 && stone == 3 && ru_table_at("Magi", 4) < 0 && ru_table_at("Magics", 6) < 0 && ru_tables[dist].every);
    // the places of the fields: rising never past the row, none twice in a table under one name
    for (int i = 0; i < RU_FIELDS; i++) {
        int t = ru_table_at(ru_fields[i].table, strlen(ru_fields[i].table)); assert(t >= 0 && ru_fields[i].row_size == ru_tables[t].row_size && ru_fields[i].at + pt_width(ru_fields[i].kind) <= ru_fields[i].row_size && ru_fields[i].at % pt_width(ru_fields[i].kind) == 0);
        for (int j = 0; j < i; j++) assert(strcmp(ru_fields[i].table, ru_fields[j].table) || (strcmp(ru_fields[i].name, ru_fields[j].name) && (ru_fields[i].at != ru_fields[j].at || (ru_fields[i].kind == PT_BIT && ru_fields[i].bit != ru_fields[j].bit))));
    }
    for (int i = 0; i < RU_TABLES; i++) assert(ru_tables[i].row_size <= 0x400);   // what a copy of a row has room for
    enum { N = 6 }; ru_inst t[N]; static const int32_t spells[] = {4000, 5000, 5030}, stones[] = {1, 2, 9, 40}, effects[] = {0, 212000}, kinds[] = {0, 1}, more[] = {0, 1, 7};
    ru_inst *M0 = &t[0], *S0 = &t[1], *E0 = &t[2]; mk(magic, spells, 3, M0); mk(stone, stones, 4, S0); mk(sp, effects, 2, E0); mk(dist, kinds, 2, &t[3]); mk(dist, kinds, 2, &t[4]); mk(dist, more, 3, &t[5]);
    static uint8_t before[sizeof mem]; memcpy(before, mem, sizeof mem);
#define AGAIN do { memcpy(mem, before, sizeof mem); for (int q = 0; q < N; q++) t[q].set = t[q].nmark = 0; nsaid = 0; } while (0)
#define HAVE do { for (int q = 0; q < N; q++) t[q].set = 1; } while (0)
    static const char text[] = "\xef\xbb\xbf# ours\r\n\r\nrules 1\r\nname = First steps   # a note\r\nshow tables\r\n\r\n[player]\r\nfp_regen = 1.5\r\nfp_regen_wait=2\r\n[Magic 5030]\r\n  mp = 18\r\nrefCategory1 = 2 # an effect\r\nrefId1=212000\r\nenableRiding = 1\r\n"
        "[ BuddyStoneParam  * ]\nactivateRange = 65535\nsummonedEventFlagId = 0\n[SpEffectParam 212000]\nchangeMpRate = -1.25\nstateInfo = 357";
    assert(ru_parse(&s, text, sizeof text - 1) && !s.bad && !nsaid && s.n == 8 && s.fp_regen == 1.5 && s.fp_wait == 2 && s.tables && !s.effects && !s.nask && !s.nturn && !strcmp(s.name, "First steps"));
    const ru_mem w = {.m = &M, .write = wr}; assert(ru_apply(&s, &w, t, N, 0, NULL, &failed) == 4 + 4 * 2 + 2 && !failed); HAVE;
    assert(val(M0, magic, 5030, "mp") == 18 && val(M0, magic, 5030, "refCategory1") == 2 && val(M0, magic, 5030, "refId1") == 212000 && val(M0, magic, 5030, "enableRiding") == 1 && val(M0, magic, 5030, "stamina") == 0x0303);
    assert(val(M0, magic, 5000, "mp") == 0x0202 && val(S0, stone, 1, "activateRange") == 65535 && val(S0, stone, 40, "summonedEventFlagId") == 0 && val(S0, stone, 9, "buddyId") == 0x03030303 && val(E0, sp, 212000, "changeMpRate") == -1.25);
    assert(!ru_apply(&s, &w, t, N, 0, NULL, &failed) && !failed && !nsaid);   // they have them: nothing is done twice
    // the game sets a table back, whole: seen by the last place a rule changed in it, and only that table is done again
    for (int q = 0; q < N; q++) assert(!ru_gone(&M, &t[q])); assert(!t[3].nmark);   // (no rule for that one)
    memcpy(at(M0->t.at), before + (M0->t.at - BASE), M0->t.bytes); assert(ru_gone(&M, M0) == 1 && !ru_gone(&M, S0)); M0->set = 0; assert(ru_apply(&s, &w, t, N, 0, NULL, &failed) == 4 && !failed && val(M0, magic, 5030, "mp") == 18 && !ru_gone(&M, M0));
    at(S0->t.at)[0xa] = 3; assert(ru_gone(&M, S0) == 2); AGAIN;
    // lines that are wrong are said with their number and left out; the rest counts
    static const char wrong[] = "rules 1\nmp = 3\n[Magic 5030]\nmp = lots\nmp = 70000\nmana = 3\nmp\nstamina = 7\n[Spells 3]\nmp = 9\n[Magic]\nmp = 9\n[Magic 5030\nmp = 9\n[player]\nhp_regen = 1\nfp_regen = 200\n[Magic 5031]\nmp = 1\n[NpcParam 3]\nhp = 9\n";
    assert(ru_parse(&s, wrong, sizeof wrong - 1) && s.n == 3 && s.bad == 10 && s.fp_regen == 0);
    assert(told("line 2: a value before") && told("line 4: \"lots\" is not a number") && told("line 5: 70000 does not fit mp") && told("line 6: Magic has no field mana") && told("line 7: no =") && told("line 9: no table called Spells") && told("line 11: which row of Magic?") && told("line 13: no ]") && told("line 16: [player] has no hp_regen") && told("line 17: [player] has no fp_regen = 200"));
    nsaid = 0; assert(ru_apply(&s, &w, t, N, 0, NULL, &failed) == 1 && failed == 2 && told("line 19: Magic has no row 5031") && told("line 21: the table NpcParam was not found") && val(M0, magic, 5030, "stamina") == 7); AGAIN;
    assert(!ru_parse(&s, "mp = 3\n", 7) && told("does not start with") && !ru_parse(&s, "", 0) && told("empty") && !ru_parse(&s, "rules 2\n", 8));
    // memory that takes no change: each rule is said
    ru_parse(&s, text, sizeof text - 1); refuse = 1; nsaid = 0; assert(!ru_apply(&s, &w, t, N, 0, NULL, &failed) && failed == 8 && told("line 11: Magic 5030 mp could not be changed") && told("4 rows of BuddyStoneParam could not be changed")); refuse = 0;
    assert(!memcmp(before, mem, sizeof mem)); AGAIN;

    // a row made from another, then changed; a value times a number, whole where the field is; a table the game has more than once, with a row only one of them has
    static const char made[] = "rules 1\n[SpEffectParam 212000]\nstateInfo = 357\n[SpEffectParam 0]\ncopy = 212000\nstateInfo = 373\n[Magic 4000]\nmp *= 1.5\nstamina*=1000\n[LoadBalancerNewDrawDistScaleParam *]\nDrawDist_ScaleBegin = 2\nDrawDist_ScaleBegin *= 0.25\n[LoadBalancerNewDrawDistScaleParam 7]\nDrawDist_LvEnd = 9\n[Magic 5000]\ncopy = 5001\n";
    assert(ru_parse(&s, made, sizeof made - 1) && !s.bad && s.n == 9 && ops[1].what == RU_COPY && ops[1].v == 212000 && ops[3].how == RU_TIMES && !ops[5].how);
    assert(ru_apply(&s, &w, t, N, 0, NULL, &failed) == 1 + 2 + 2 + 7 * 2 + 1 && failed == 1 && told("line 16: Magic has no row 5000, or not the one to copy")); HAVE;
    assert(val(E0, sp, 212000, "stateInfo") == 357 && val(E0, sp, 0, "stateInfo") == 373 && val(E0, sp, 0, "iconId") == 0x02020202 && val(E0, sp, 0, "spiritDeathSpEffectId") == 0x02020202);
    assert(val(M0, magic, 4000, "mp") == 386 && val(M0, magic, 4000, "stamina") == 32767 && val(&t[3], dist, 1, "DrawDist_ScaleBegin") == 0.5 && val(&t[4], dist, 0, "DrawDist_ScaleBegin") == 0.5 && val(&t[5], dist, 7, "DrawDist_ScaleBegin") == 0.5 && val(&t[5], dist, 7, "DrawDist_LvEnd") == 9 && val(&t[4], dist, 1, "DrawDist_LvEnd") == 2);
    for (int q = 0; q < N; q++) assert(!ru_gone(&M, &t[q])); assert(!ru_apply(&s, &w, t, N, 0, NULL, &failed) && val(M0, magic, 4000, "mp") == 386);
    memcpy(at(E0->t.at), before + (E0->t.at - BASE), E0->t.bytes); assert(ru_gone(&M, E0) == 1); E0->set = 0; ru_apply(&s, &w, t, N, 0, NULL, &failed); assert(val(E0, sp, 0, "stateInfo") == 373); AGAIN;
    static const char only[] = "rules 1\n[Magic 5000]\ncopy = 5030\n"; assert(ru_parse(&s, only, sizeof only - 1) && ru_apply(&s, &w, t, N, 0, NULL, &failed) == 1 && !memcmp(at(pt_row(&M, &M0->t, 5000)), at(pt_row(&M, &M0->t, 5030)), 0xa8) && !ru_gone(&M, M0)); M0->set = 1;
    pt_w32(at(pt_row(&M, &M0->t, 5000)), 0x02020202); assert(ru_gone(&M, M0) == 1); AGAIN;
    static const char badcopy[] = "rules 1\n[Magic *]\ncopy = 5030\n[Magic 1]\ncopy *= 2\ncopy = 1.5\nmp *= -1\nmp *= 2000\n"; assert(ru_parse(&s, badcopy, sizeof badcopy - 1) && s.bad == 5 && !s.n); AGAIN;

    // no more than, no less than; several fields by their numbers; what another row holds, of this table or another; what the game changed from one row to another
    { uint8_t *a = at(pt_row(&M, &M0->t, 4000)), *b = at(pt_row(&M, &M0->t, 5000)); pt_w16(a + 0x10, 700); pt_w16(b + 0x10, 5); pt_w32(a + 0x68, 111); pt_w32(a + 0x6c, 5000); pt_w32(b + 0x70, 333); pt_w32(a + 0x70, 222); }
    static const char more_[] = "rules 1\nname = More\nreplaces = First steps\n[Magic *]\nmp <= 600\nstamina >= 600\n[Magic 5030]\nrefId4-6 = -1\nrefId1 = Magic 4000 refId1\nrefId2-3 = row 4000\nmp=row 5000\n[SpEffectParam 0]\nvfxId = Magic 5000 refId3\n[Magic 5000]\ncopy = Magic 4000 refId2\n";
    assert(ru_parse(&s, more_, sizeof more_ - 1) && !s.bad && s.n == 11 && !strcmp(s.replaces, "First steps") && ops[0].how == RU_MOST && ops[1].how == RU_LEAST && ops[2].f->at == 0x78 && ops[4].f->at == 0x80 && ops[5].from == magic + 1 && ops[7].g->at == 0x70 && ops[10].what == RU_COPY);
    assert(ru_apply(&s, &w, t, N, 0, NULL, &failed) == 2 + 2 + 3 + 1 + 2 + 1 + 1 + 0 && !failed);
    assert(val(M0, magic, 4000, "mp") == 600 && val(M0, magic, 5030, "stamina") == 771 && val(M0, magic, 4000, "stamina") == 600 && val(M0, magic, 5030, "mp") == 5 && val(M0, magic, 5030, "refId1") == 111 && val(M0, magic, 5030, "refId2") == 5000 && val(M0, magic, 5030, "refId3") == 222);
    assert(val(M0, magic, 5030, "refId4") == -1 && val(M0, magic, 5030, "refId6") == -1 && val(M0, magic, 5030, "refId7") == 0x03030303 && val(E0, sp, 0, "vfxId") == 333); AGAIN;
    { uint8_t *a = at(pt_row(&M, &M0->t, 4000)), *b = at(pt_row(&M, &M0->t, 5000)), *c = at(pt_row(&M, &M0->t, 5030)); memcpy(b, a, 0xa8); memcpy(c, a, 0xa8);   // 5000 is 4000 with another cost, one more flag, another projectile; 5030 one like 4000 with a value beside that flag and two projectiles of its own
      pt_w16(b + 0x10, 44); b[0x31] ^= 4; pt_w32(b + 0x68, 0x01020304); c[0x32] = 9; pt_w32(c + 0x68, 77); pt_w32(c + 0x90, 88); }
    static const char diff[] = "rules 1\n[Magic 5030]\ndifference = 4000 5000\n[SpEffectParam 0]\ndifference = 0 9\n"; assert(ru_parse(&s, diff, sizeof diff - 1) && !s.bad && s.n == 2 && ops[0].what == RU_DIFF && ops[0].v == 4000 && ops[0].other == 5000); nsaid = 0;
    assert(ru_apply(&s, &w, t, N, 0, NULL, &failed) == 1 && failed == 1 && told("line 5: SpEffectParam has no row 0, or not the one to copy")); { uint8_t *c = at(pt_row(&M, &M0->t, 5030)); assert(pt_u16(c + 0x10) == 44 && c[0x31] == (1 ^ 4) && c[0x32] == 9 && pt_u32(c + 0x68) == 0x01020304 && pt_u32(c + 0x90) == 88 && !ru_gone(&M, M0)); } AGAIN;
    static const char badmore[] = "rules 1\n[Magic 5030]\nrefId1 = row\nrefId1 = Magic 1\nrefId1 = Magic 1 mana\nrefId1 *= row 4000\nrefId9-12 = 1\nmana1-2 = 3\ndifference = 4000\ndifference = 4000 5000 5030\nmp = row 77\nrefId2-1 = 3\n"; nsaid = 0;
    assert(ru_parse(&s, badmore, sizeof badmore - 1) && s.bad == 9 && s.n == 2 + 1 && told("line 7: Magic has no field refId11") && told("line 8: Magic has no field mana1-2") && told("line 9: which rows of Magic?") && ru_apply(&s, &w, t, N, 0, NULL, &failed) == 2 && failed == 1 && told("line 11: Magic has no row 77 to take a value from")); AGAIN;

    // what the host does with those the game has called, and texts
    static const char dead[] = "rules 1\n[summons]\nshow\nmost = 20\ncall 102006 = 215000\nrise 7230=23500000 141660000\nfall 7240 = 0\nshare 7250 = 25\n[Text EquipParamGoods 4900]\nname = Bone Archers  # ours\ncaption = One.\\n\\nTwo = 2, \\x\n[Magic 5030]\nmp = 1\n";
    assert(ru_parse(&s, dead, sizeof dead - 1) && !s.bad && s.spirits && s.most == 20 && s.ndeed == 4 && s.n == 1 && s.ntext == 2 && s.deed[0].what == RU_CALL && s.deed[0].effect == 102006 && s.deed[0].to == 215000 && s.deed[1].what == RU_RISE && s.deed[1].with == 141660000 && s.deed[2].to == 0 && s.deed[3].what == RU_SHARE && s.deed[3].to == 25);
    assert(texts[0].id == 4900 && texts[0].kind == RU_NAME && texts[0].table == ru_table_at("EquipParamGoods", 15) && texts[0].n == 12 && !memcmp(words, "Bone Archers", 12) && texts[1].kind == RU_CAPTION && texts[1].at == 12 && !memcmp(words + 12, "One.\n\nTwo = 2, \\x", texts[1].n));
    // how strong they come, by one attribute or several; fields whose numbers are written with a zero; two tables of one type with the same fields
    static const char lots[] = "rules 1\n[summons]\nlevel = intelligence + faith : 24 104\n[ItemLotParam_map 30386]\nlotItemId01 = 5110\nlotItemNum02-08 = 0\n[ItemLotParam_enemy *]\nlotItemId08 = -1\nlotItemNum2-3 = 0\n";
    assert(ru_parse(&s, lots, sizeof lots - 1) && s.bad == 1 && told("line 9: ItemLotParam_enemy has no field lotItemNum2") && s.lv_of == (1 << 5 | 1 << 6) && s.lv_lo == 24 && s.lv_hi == 104 && s.n == 9 && s.op[0].f->at == 0 && s.op[1].f->at == 0x8b && s.op[7].f->at == 0x91 && s.op[8].all && s.op[8].f->at == 0x1c && s.op[8].table == s.op[0].table + 1);
    static const char work[] = "rules 1\nshow work 20 30\nshow work 20\nshow work 0 5\n[summons]\nshow work 15 8\nshow work 15 61\nshow it\n[player]\nshow work 5 5\n";
    nsaid = 0; assert(ru_parse(&s, work, sizeof work - 1) && s.bad == 5 && s.work[0] == 20 && s.work[1] == 30 && s.crowd[0] == 15 && s.crowd[1] == 8 && !s.spirits && !s.nask && told("line 3: show what?") && told("line 7: [summons] does not know"));
    static const char every[] = "rules 1\n[summons]\nevery 136610000 = 2 : 8\nevery 5 = 1 : 8\nevery 5 = 2\nevery 5 = 2 : 0\nevery = 2 : 8\nevery 0 = 2 : 8\nevery 5 = 2 : 8 9\n";
    nsaid = 0; assert(ru_parse(&s, every, sizeof every - 1) && s.bad == 6 && s.nevery == 1 && s.every[0].row == 136610000 && s.every[0].frames == 2 && s.every[0].from == 8 && !s.ndeed);
    static const char badlevel[] = "rules 1\n[summons]\nlevel = level : 1 150\nlevel = luck : 1 2\nlevel = faith\nlevel = faith : 5\nlevel = faith : 9 9\nlevel = faith + : 1 2\nlevel : 1 2\nlevel 5 = faith : 1 2\n";
    nsaid = 0; assert(ru_parse(&s, badlevel, sizeof badlevel - 1) && s.bad == 7 && s.lv_of == 1 << 8 && s.lv_lo == 1 && s.lv_hi == 150);
    static const char baddead[] = "rules 1\n[summons]\ncall = 3\ncall 5\ncall 5 = 0\nrise 5 = 6\nshare 5 = 101\nmost = 0\nraise 5 = 6\nmost 5 = 6\n[Text EquipParamGoods]\n[Text Goods 5]\nname = left out\n[Text EquipParamGoods 5]\ntitle = A\nname =\nshow\n"; nsaid = 0;
    assert(ru_parse(&s, baddead, sizeof baddead - 1) && s.bad == 13 && !s.ndeed && !s.ntext && told("line 9: [summons] does not know \"raise 5 = 6\"") && told("line 11: which row of EquipParamGoods?") && told("line 12: no table called Goods") && told("line 15: a text is a name") && told("line 16: an empty text")); AGAIN;

    // turns: what one changes is put back when it is over, over what always holds, and a table's mark follows
    static const char tour[] = "rules 1\nname = Tour\nturns 8   40\n[Magic 5030]\nmp = 20\n[LoadBalancerNewDrawDistScaleParam *]\nDrawDist_ScaleBegin = 1\nturn = Shadows low\nquality shadows = 1\nquality fog=0\n[Magic 5030]\nmp *= 2\nstamina = 1\nturn = Parts\nswitch DM_VK_CHUNK = 128\n[LoadBalancerNewDrawDistScaleParam *]\nDrawDist_ScaleBegin *= 0.5\nswitch DM_ER_LONG = \n";
    assert(ru_parse(&s, tour, sizeof tour - 1) && !s.bad && s.hold == 8 && s.begin == 40 && s.nturn == 2 && !strcmp(turns[0].name, "Shadows low") && turns[0].level[5] == 1 && turns[0].level[12] == 0 && turns[0].level[0] == -1 && turns[1].nsw == 2 && !strcmp(turns[1].sw[0].name, "DM_VK_CHUNK") && !strcmp(turns[1].sw[0].value, "128") && !turns[1].sw[1].value[0] && s.n == 5 && ops[2].turn == 1 && ops[4].turn == 2 && !strcmp(s.name, "Tour"));
    ru_cell cells[8]; ru_undo u = {cells, 0, 8}; assert(ru_apply(&s, &w, t, N, 0, NULL, &failed) == 1 + 7 && !failed); HAVE; static uint8_t ours[sizeof mem]; memcpy(ours, mem, sizeof mem);
    assert(ru_apply(&s, &w, t, N, 1, &u, &failed) == 2 && !failed && u.n == 2 && val(M0, magic, 5030, "mp") == 40 && val(M0, magic, 5030, "stamina") == 1 && !ru_gone(&M, M0) && ru_back(&w, t, N, &u) == 2 && !u.n && !memcmp(ours, mem, sizeof mem) && !ru_gone(&M, M0));
    assert(ru_apply(&s, &w, t, N, 2, &u, &failed) == 7 && val(&t[5], dist, 7, "DrawDist_ScaleBegin") == 0.5 && !ru_gone(&M, &t[5]) && ru_back(&w, t, N, &u) == 7 && !memcmp(ours, mem, sizeof mem));
    ru_apply(&s, &w, t, N, 1, &u, &failed); pt_w16(at(pt_row(&M, &M0->t, 5030) + 0x12), 9); assert(ru_back(&w, t, N, &u) == 1 && val(M0, magic, 5030, "stamina") == 9 && val(M0, magic, 5030, "mp") == 20);   // a value the game has changed meanwhile stays the game's
    memcpy(mem, ours, sizeof mem); u.cap = 3; nsaid = 0; assert(ru_apply(&s, &w, t, N, 2, &u, &failed) == 3 && failed == 1 && told("4 rows of LoadBalancerNewDrawDistScaleParam could not be changed") && ru_back(&w, t, N, &u) == 3 && !memcmp(ours, mem, sizeof mem)); u.cap = 8; AGAIN;
    static const char badtour[] = "rules 1\nturns 2 30\nturn =\nturn = A\nquality mood = 1\nquality shadows = 5\nswitch DM_FPS_LIMIT = 30\nmp = 1\n[Magic 5030]\nshow\ncopy = 5000\n[player]\nfp_regen = 1\n";
    assert(ru_parse(&s, badtour, sizeof badtour - 1) && s.bad == 9 && s.nturn == 1 && !s.n && s.hold == 10 && told("line 2: turns of 4") && s.begin == 25 && told("line 3: a turn without") && told("line 5: no such picture") && told("line 7: not a renderer switch") && told("line 10: a turn only") && told("line 11: a copy is of one row") && told("line 12: no table called player")); AGAIN;

    // what the log is asked: about the game as a whole, and of tables
    static const char ask0[] = "rules 1\nshow quality\nshow code main+0x1834a58\nshow calls 373\nshow memory 0x4623660 0x1eb90 0x190 0 : 64\nshow memory 0x10 : 2000\nshow memory 5\nshow code\nshow code 1 2\nshow nothing\n[player]\nshow effects\nshow tables\n[Magic 5030]\nshow readers\n";
    assert(ru_parse(&s, ask0, sizeof ask0 - 1) && s.bad == 6 && s.quality && s.effects && !s.tables && s.nask == 3 && asks[0].what == RU_CODE && asks[0].v[0] == 0x1834a58 && asks[1].what == RU_CALLS && asks[1].v[0] == 373 && asks[2].what == RU_MEMORY && asks[2].n == 4 && asks[2].v[1] == 0x1eb90 && asks[2].bytes == 64 && s.n == 1 && ops[0].what == RU_READERS); nsaid = 0;
    static const char ask[] = "rules 1\n[Magic 5030]\nshow\n[SpEffectParam *]\nshow stateInfo = 257\nshow stateInfo = 9\nshow pointers\n[BuddyStoneParam *]\nshow\n[Magic 7]\nshow\n[NpcParam *]\nshow\n[LoadBalancerNewDrawDistScaleParam *]\nshow\n[LoadBalancerNewDrawDistScaleParam 7]\nshow\n[Magic 5030]\nshow mana = 3\nshowy = 3\n";
    pt_w16(at(pt_row(&M, &S0->t, 9) + 0x1c), 0x0101); { uint8_t *r = at(pt_row(&M, &M0->t, 5030)); pt_w32(r + 0x6c, 0xffffffffu); pt_w32(r + 0x78, 0xffffffffu); pt_w16(r + 0x10, 0); } memcpy(before, mem, sizeof mem);
    assert(ru_parse(&s, ask, sizeof ask - 1) && s.bad == 2 && s.n == 9); nsaid = 0; ru_show(&s, &M, t, N);
    assert(told("Magic 5030: requirementLuck 3 stamina 771") && told("refId10 50529027") && told("Magic 5030: none (-1): refId2 refId4") && told("SpEffectParam with stateInfo 257: 1 of 2 rows: 0") && told("SpEffectParam with stateInfo 9: 0 of 2 rows") && told("Magic has no row 7") && told("NpcParam: not found"));
    assert(told("BuddyStoneParam 9: talkChrEntityId 50529027") && told("activateRange 257") && told("LoadBalancerNewDrawDistScaleParam (3 of 3) 7: DrawDist_LvBegin 3 DrawDist_LvEnd 3") && told("LoadBalancerNewDrawDistScaleParam (1 of 3) has no row 7") && !memcmp(before, mem, sizeof mem));
    static const int32_t many[40] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39}; ru_inst big; mk(stone, many, 40, &big);   // a long table: what most rows have
    for (uint32_t k = 0; k < 40; k++) pt_w16(at(ru_at(&big.t, k) + 0x1c), k < 25 ? 999 : k < 35 ? 70 : (uint16_t)k); static const char most[] = "rules 1\n[BuddyStoneParam *]\nshow\n"; assert(ru_parse(&s, most, sizeof most - 1)); nsaid = 0; ru_show(&s, &M, &big, 1);
    assert(told("BuddyStoneParam, 40 rows:") && told("activateRange 999 in 25, 70 in 10, 35 in 1, others in 4;"));

    // FP: 1 percent of 80 a second, looked at ten times a second: 48 points a minute, none while the bar is full, none for a while after a spell
    ru_fp fp = {0}; int32_t cur = 0; for (int i = 0; i < 600; i++) cur += ru_fp_step(&fp, 1, 0, cur, 80, 0.1); assert(cur == 47 || cur == 48);
    for (int i = 0; i < 2000; i++) cur += ru_fp_step(&fp, 1, 2, cur, 80, 0.1); assert(cur == 80);
    cur -= 30; int first = -1; for (int i = 0; i < 100; i++) { int32_t a = ru_fp_step(&fp, 1, 2, cur, 80, 0.1); if (a && first < 0) first = i; cur += a; } assert(first >= 31 && first <= 34);   // 2 s without, then 1.25 s for the first point
    int32_t was_at = cur; for (int i = 0; i < 20; i++) cur += ru_fp_step(&fp, 1, 2, cur, 80, 30.0); assert(cur - was_at <= 20 * 0.5 * 0.8 + 1);   // the app was away: not a bar full at once
    assert(!ru_fp_step(&fp, 1, 0, 90, 80, 0.1) && !ru_fp_step(&fp, 1, 0, 5, 0, 0.1) && !ru_fp_step(&fp, 1, 0, -1, 80, 0.1) && !ru_fp_step(&fp, 0, 0, 5, 80, 0.1));   // not a character's numbers, or off
    cur = 79; fp = (ru_fp){0}; for (int i = 0; i < 50; i++) { cur += ru_fp_step(&fp, 100, 0, cur, 80, 0.1); assert(cur <= 80); }   // never over the bar
    puts("ok"); return 0;
}
