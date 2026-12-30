// What a rules file has the host do with those the game has called for the player (rules.h "[summons]"; how they are found: summons.h). All of it on the rules thread, fifty times a second while the
// player is in the world. A deed begins when its effect comes onto the player, which a spell of the file puts there. What is changed in the game: numbers in its rule tables, the HP of the called
// ones, and the number by which the game notes which group is to be called; each only while it still holds what was just read.
//   A group can be called in two ways. The game's own: an effect on the player that asks for it (state 357). It is taken when a summoning stone is in reach and nobody is out, else those who are
//   out are sent away. And directly: its number written where the game keeps the call that waits. That is how several groups are out at once, and it is tried where the game does not take the
//   first. While someone is out, the effects that ask in the game's way are kept from asking (cut), or a second spell would send the first group away
#include "dm.h"
#include "rules_look.h"
#include "summons.h"
_Static_assert(SM_STATS == RU_STATS, "a rules file names what the game keeps");

#if defined(__ANDROID__)
enum { S_KINDS = 8, S_OUT = 96, S_EF = 256, S_SEEN = 4096, S_WAYS = 5, S_PLACES = 128 };
typedef struct {
    ru_deed d; int32_t group, cut; int on, own, bare;                       // group: the trigger of its rows; cut: what its effect asks for in the game's own way now, -1: nothing; on: its effect is there; own: it can ask in that way; bare: only without a level
    int want, nkind, nold; int32_t kind[S_KINDS], old[S_KINDS];       // how many come; their character rows; the triggers their rows had before the rules
    int32_t ways[S_WAYS]; double fired, put;                          // what makes an AI row one of a called one (k_ways); when its effect came; the last enemy (by its time) that was put into its row
} deed;
static const char *const k_ways[S_WAYS] = {"logicId", "isBuddyAI", "maxBackhomeDist", "backhomeDist", "backhomeBattleDist"};   // it follows the player, and does not go back to where it came from
typedef struct { sm_chr c; double came, falls; int slow; } one_out;   // falls: since when it is to, 0: it is not; slow: the game works on it less often, which is our doing
typedef struct { uint64_t me, hp_at; int32_t row, hp; } one_seen;
static const sm_form *g_form; static deed g_d[RU_DEEDS]; static int g_nd, g_show, g_rise, g_most, g_lv, g_lv_lo, g_lv_hi; static uint16_t g_lv_of; static ru_every g_ev[RU_EVERY]; static int g_nev; static const ru_mem *g_w; static ru_inst *g_x; static int g_nx; static int32_t g_was[256][2]; static int g_nwas;
static struct { uint64_t world, player, me, all, stats; sm_set set; sm_caller c; uint16_t spot; int tries, fit; double next, looked; } g_at;   // stats: the character's attributes; looked: when they were last read
static one_out g_out[S_OUT]; static int g_nout; static uint8_t g_place[S_PLACES * 0x10]; static uint32_t g_nplace; static one_seen g_seen[S_SEEN]; static uint8_t g_room[16 << 10];
enum { C_NONE, C_GAME, C_ASK, C_WAIT };
static struct { int st, direct, ikey, nkey, has_p, nleft, came; deed *q; double t0, t, asked; int32_t key[S_KINDS + 1]; float p[3]; uint64_t left[S_OUT]; } g_c;   // the call that is going on; t0: when it began, t: when this part of it did; left: those who have to be gone before it; came: how many of it have been seen at once
static struct { deed *q; double t0, until; int32_t last, stone; double last_t; } g_a;   // afterwards: whether they stay; the last call the game carried out, and since when it is that; a stone for them where none is in reach
static deed *g_queue[4]; static int g_nqueue, g_game_no, g_direct_no, g_works;   // game_no, direct_no: how often either way has failed; works: how often the second has brought somebody
static struct { int32_t row, think; double t; } g_dead; static int g_ours;   // the last enemy that died; how many died by the player or one of the called, by the handle of who hit them last
static int g_told[4];   // lines of the log so far: what is done, who comes and goes, who dies, what they take
#define SAY(...) do { if (g_told[0] < 240) { g_told[0]++; LOG(__VA_ARGS__); } } while (0)
#define SAY_OUT(...) do { if (g_told[1] < 120) { g_told[1]++; LOG(__VA_ARGS__); } } while (0)
#define SAY_DEAD(...) do { if (g_told[2] < 40) { g_told[2]++; LOG(__VA_ARGS__); } } while (0)
#define SAY_HURT(...) do { if (g_told[3] < 20) { g_told[3]++; LOG(__VA_ARGS__); } } while (0)

static ru_inst *tb(const char *name) { rl_pages_open(); int k = ru_table_at(name, strlen(name)); for (int i = 0; i < g_nx; i++) if (g_x[i].name == k) return &g_x[i]; return NULL; }
static int32_t get(const ru_inst *x, int32_t row, const char *field, int32_t none) { uint64_t r = x ? pt_row(g_w->m, &x->t, row) : 0; const pt_field *f = x ? ru_field(x->name, field, strlen(field)) : NULL; return r && f ? (int32_t)ru_val(g_w->m, r, f) : none; }
static int put(ru_inst *x, int32_t row, const char *field, int32_t v) {   // 1: it stands there
    uint64_t r = x ? pt_row(g_w->m, &x->t, row) : 0; ru_op o = {.f = x ? ru_field(x->name, field, strlen(field)) : NULL}; ru_cell c; ru_undo u = {&c, 0, 1}; return r && o.f && ru_one(g_w, x, r, &o, v, &u) >= 0;
}
static void bytes_out(const char *what, uint64_t at, int n) {
    uint8_t b[0x200]; if (n > (int)sizeof b) n = sizeof b; if (!g_show || !at || pt_rd(g_w->m, at, b, (size_t)n)) return;
    for (int i = 0; i < n; i += 32) { char s[80] = ""; for (int k = i; k < i + 32 && k + 4 <= n; k += 4) ru_add(s, sizeof s, " %08x", pt_u32(b + k)); SAY("rules: %s +%03x:%s", what, i, s); }
}

void rs_open(const ru_set *sets, int nsets, const sm_form *form) {
    g_form = form; for (int i = 0; i < nsets; i++) { g_show |= sets[i].spirits; if (sets[i].most) g_most = sets[i].most; if (sets[i].lv_of) { g_lv_of = sets[i].lv_of; g_lv_lo = sets[i].lv_lo; g_lv_hi = sets[i].lv_hi; } for (int k = 0; k < sets[i].nevery && g_nev < RU_EVERY; k++) g_ev[g_nev++] = sets[i].every[k];
        for (int k = 0; k < sets[i].ndeed && g_nd < RU_DEEDS; k++) { g_d[g_nd++] = (deed){.d = sets[i].deed[k]}; g_rise |= sets[i].deed[k].what == RU_RISE; } }
}
int rs_on(void) { return g_form && (g_nd || g_show); }
void rs_need(uint8_t *need) { static const char *const t[] = {"BuddyParam", "BuddyStoneParam", "NpcParam", "NpcThinkParam", "SpEffectParam"}; for (int i = 0; rs_on() && i < 5; i++) need[ru_table_at(t[i], strlen(t[i]))] = 1; }
void rs_before(const ru_mem *w, ru_inst *x, int nx) {   // the tables as the game has them, before any rule
    g_w = w; g_x = x; g_nx = nx; const ru_inst *b = tb("BuddyParam"); const pt_field *f = b ? ru_field(b->name, "triggerSpEffectId", 17) : NULL; if (!f || g_nwas) return;
    for (uint32_t k = 0; k < b->t.rows && g_nwas < 256; k++) { g_was[g_nwas][0] = pt_id(w->m, &b->t, k); g_was[g_nwas++][1] = (int32_t)ru_val(w->m, ru_at(&b->t, k), f); }
}
static void add_one(int32_t *v, int *n, int32_t k) { int i = 0; while (i < *n && v[i] != k) i++; if (i == *n && *n < S_KINDS) v[(*n)++] = k; }
void rs_tables(const ru_mem *w, ru_inst *x, int nx) {   // the rules are in them, for the first time or once more
    g_w = w; g_x = x; g_nx = nx; ru_inst *b = tb("BuddyParam"), *e = tb("SpEffectParam"), *th = tb("NpcThinkParam"); if (!b) return;
    const pt_field *ft = ru_field(b->name, "triggerSpEffectId", 17), *fk = ru_field(b->name, "npcParamId", 10);
    for (int i = 0; i < g_nd; i++) {
        deed *q = &g_d[i]; q->want = q->nkind = q->nold = q->bare = 0; q->put = 0; if (q->d.what != RU_CALL && q->d.what != RU_RISE) continue;
        q->group = q->d.what == RU_CALL ? q->d.to : get(b, q->d.to, "triggerSpEffectId", 0);
        for (uint32_t k = 0; k < b->t.rows; k++) {
            uint64_t row = ru_at(&b->t, k); int32_t id, kind; if ((int32_t)ru_val(w->m, row, ft) != q->group || (kind = (int32_t)ru_val(w->m, row, fk)) <= 0) continue;
            q->want++; add_one(q->kind, &q->nkind, kind); id = pt_id(w->m, &b->t, k); for (int j = 0; j < g_nwas; j++) if (g_was[j][0] == id && g_was[j][1] > 0 && g_was[j][1] != q->group) add_one(q->old, &q->nold, g_was[j][1]);
        }
        q->cut = get(e, q->d.effect, "cycleOccurrenceSpEffectId", -1); if (q->cut == q->group) q->own = 1;
        for (int k = 0; q->d.what == RU_RISE && k < S_WAYS; k++) q->ways[k] = get(th, q->d.with, k_ways[k], 0);
        if (!q->want) LOG("[RED] rules: line %d: BuddyParam has no row with trigger %d and a character", q->d.line, q->group);
    }
}

// ---------- Finding them ----------
static void look_for(double t) {
    ru_inst *ef = tb("SpEffectParam"); int all; const pt_mem *m = g_w->m;
    g_at.next = t + (++g_at.tries < 8 ? 2 : 30); int32_t key = 0; for (int i = 0; i < g_nwas && key <= 0; i++) key = g_was[i][1];
    if (!g_at.fit && ef && sm_effects_fit(m, g_form, g_at.player, &ef->t)) { g_at.fit = 1; SAY("rules: the called ones: the player's effects can be read"); }
    if (!g_at.set.slots && sm_set_find(m, g_form, g_at.world, g_at.player, &g_at.set, g_room, sizeof g_room)) SAY("rules: the called ones: the game has %u places for them", g_at.set.n);
    if (g_rise && !g_at.all && (g_at.all = sm_all_find(m, g_form, g_at.world, g_at.player, g_room, sizeof g_room))) SAY("rules: the called ones: the list of every character is at +%#llx", (unsigned long long)(g_at.all - g_at.world));
    if (g_lv_of && !g_at.stats && (g_at.stats = sm_stats_find(m, g_at.player, 0x400, 0x900))) SAY("rules: the called ones: the character's attributes are found");
    if (!g_at.c.ask) {
        int r = sm_caller_find(m, g_form, g_at.world, key, &g_at.c);
        if (r == 2) {
            SAY("rules: the called ones: what calls them has its waiting call at +%#x (now %d, the last %d; stone in reach %d, theirs %d)", g_at.c.ask, sm_i(m, g_at.c.at + g_at.c.ask, 0), sm_i(m, g_at.c.at + g_at.c.ask + 4, 0), sm_i(m, g_at.c.at + g_at.c.ask + 0x18, 0), sm_i(m, g_at.c.at + g_at.c.ask + 0x1c, 0));
            for (int i = 0; i < g_nd; i++) {
                const deed *q = &g_d[i]; uint64_t n = q->group ? sm_group(m, g_at.c.at, q->group) : 0; char old[120] = ""; if (!q->group) continue;
                for (int k = 0; k < q->nold; k++) ru_add(old, sizeof old, " %d%s", q->old[k], sm_group(m, g_at.c.at, q->old[k]) ? " (still a group of its own there)" : "");
                SAY("rules: the called ones: group %d of %d: the game %s%s%s", q->group, q->want, n ? "knows it" : "does not know it", old[0] ? "; its rows were of" : "", old); if (n && i < 2) bytes_out("the group's place", n, 0x60);
            }
        } else if (r) SAY("rules: the called ones: what calls them is there, where its waiting call is not");
        uint64_t o = r ? g_at.c.at : sm_p(m, g_at.world + g_form->caller); if (g_at.tries < 3) bytes_out("what calls them", o, 0x180);
        if (g_at.tries < 3 && !r && o) bytes_out("the first of its tree", sm_p(m, o + 8), 0x60);
    }
    all = g_at.fit && g_at.set.slots && g_at.c.ask && (!g_rise || g_at.all);
    if (g_lv_of && !g_at.stats && g_at.tries == 8) LOG("[RED] rules: the called ones: the character's attributes are not found in this version of the game: they come at level %d", g_lv);
    if (!all && g_at.tries == 8) { LOG("[RED] rules: the called ones: not found in this version of the game:%s%s%s%s", g_at.fit ? "" : " the player's effects,", g_at.set.slots ? "" : " their set,", g_at.c.ask ? "" : " what calls them,", g_rise && !g_at.all ? " the list of every character," : ""); bytes_out("around the player's address", g_at.world + g_form->player - 0x40, 0x100); }
}

// ---------- How strong they come ----------
// The last two digits of a call are the level (0 to 10): the group's rows name an effect for each, which makes them stronger
static void level_step(double t) {
    int32_t v[SM_STATS], sum; char s[160] = ""; if (!g_lv_of || !g_at.stats || t < g_at.looked + 1 || !sm_stats_at(g_w->m, g_at.stats, v)) return;
    int lv = sm_level(v, g_lv_of, g_lv_lo, g_lv_hi, &sum), first = !g_at.looked; g_at.looked = t; if (lv == g_lv && !first) return;
    g_lv = lv; for (int i = 0; i < SM_STATS; i++) if (g_lv_of >> i & 1) ru_add(s, sizeof s, "%s%s %d", s[0] ? " + " : "", ru_stats[i], v[i]);
    SAY("rules: %.1f s: %s = %d: the called ones come at level %d of 10", t, s, sum, lv);
}
static int32_t of_group(int32_t v) { return v > 0 ? v / 100 * 100 : v; }   // a call without its level

// ---------- Those who are out ----------
static int is_of(const deed *q, int32_t row) { for (int i = 0; i < q->nkind; i++) if (q->kind[i] == row) return 1; return 0; }
static int out_now(const deed *q, double from, double to) { int n = 0; for (int i = 0; i < g_nout; i++) n += !g_out[i].falls && (!q || is_of(q, g_out[i].c.row)) && g_out[i].came >= from && g_out[i].came < to; return n; }   // q: NULL all of them; from, to: when they came
#define EVER 1e300
static void out_step(double t) {
    static one_out was[S_OUT]; int nwas = g_nout; uint8_t *v = g_place; uint32_t n = g_nplace = g_at.set.n < S_PLACES ? g_at.set.n : S_PLACES; if (!g_at.set.slots || pt_rd(g_w->m, g_at.set.slots, v, n * 0x10)) { g_nplace = 0; g_nout = 0; return; }
    memcpy(was, g_out, sizeof was[0] * (size_t)nwas); g_nout = 0;
    for (uint32_t i = 0; i < n && g_nout < S_OUT; i++) {
        one_out o = {.came = t}; if (!sm_chr_at(g_w->m, g_form, pt_u64(v + i * 0x10), &o.c) || o.c.hp <= 0) continue;
        int k = 0; while (k < nwas && !(was[k].c.me == o.c.me && was[k].c.row == o.c.row)) k++;
        if (k < nwas) {
            o.came = was[k].came; o.falls = was[k].falls; o.slow = was[k].slow; was[k].c.me = 0; if (o.falls && t - o.falls > 2.5 && o.c.hp > o.c.most / 4) o.falls = 0;   // (skeletons get up again once)
            if (o.falls && t - o.falls > 3 && dm_guest_heap_swap32(o.c.hp_at, (uint32_t)o.c.hp, 0)) SAY_OUT("rules: %.1f s: nothing has taken the last HP of %d: taken from here", t, o.c.row);
        }
        else {
            sm_ef e[24]; char b[260] = ""; int m = sm_effects(g_w->m, g_form, o.c.me, e, 24), first = 1; for (int j = 0; j < g_nout; j++) first &= g_out[j].c.row != o.c.row;
            for (int j = 0; first && j < m; j++) ru_add(b, sizeof b, "%s%d", j ? " " : ", with ", e[j].id);
            float a[3], p[3]; int far = sm_spot(g_w->m, g_form, o.c.me, a) && sm_spot(g_w->m, g_form, g_at.player, p) ? (int)sqrtf((a[0] - p[0]) * (a[0] - p[0]) + (a[1] - p[1]) * (a[1] - p[1]) + (a[2] - p[2]) * (a[2] - p[2])) : -1;
            SAY_OUT("rules: %.1f s: %d has come, HP %d of %d, team %d, %d m away%s", t, o.c.row, o.c.hp, o.c.most, o.c.team, far, b);
        }
        g_out[g_nout++] = o;
    }
    for (int k = 0; k < nwas; k++) if (was[k].c.me) SAY_OUT("rules: %.1f s: %d is gone after %.0f s%s", t, was[k].c.row, t - was[k].came, was[k].falls ? ", as it was to" : "");
}
int rs_out(void) { return out_now(NULL, 0, EVER); }
int rs_slow(void) { int n = 0; for (int i = 0; i < g_nout; i++) n += g_out[i].slow != 0; return n; }
// While there are many, the game works on some of them only every few frames: it has a number and a flag for that in each character, which its own events use. The flag stands among others the
// game writes all the time, so it may get lost and is set again
static void every_step(double t) {
    static int was; int n = rs_out(), slow = 0, wrong = 0; if (!g_nev || (!n && !was)) return;
    for (int i = 0; i < g_nout; i++) {
        one_out *o = &g_out[i]; int32_t want = 0, now; uint32_t flags; for (int k = 0; k < g_nev; k++) if (g_ev[k].row == o->c.row && n >= g_ev[k].from - (o->slow ? 2 : 0) && !rw_waits()) want = g_ev[k].frames;   // (two fewer before it ends again)
        if (!want && !o->slow) continue;
        if (!sm_every(g_w->m, g_form, o->c.me, &now, &flags)) { wrong++; continue; }
        if (want && !now) { int32_t v = sm_i(g_w->m, o->c.me + g_form->every, 0); if (v == want || dm_guest_heap_swap32(o->c.me + g_form->every, (uint32_t)v, (uint32_t)want)) o->slow = dm_guest_heap_swap32(o->c.me + g_form->forced, flags, flags | 1) || o->slow; }
        else if (!want && o->slow && (!now || dm_guest_heap_swap32(o->c.me + g_form->forced, flags, flags & ~1u))) o->slow = 0;
        slow += o->slow;
    }
    if (wrong && !was) SAY("rules: %.1f s: how often the game works on %d of them does not stand where it should: left alone", t, wrong);
    if ((slow > 0) != (was > 0)) SAY("rules: %.1f s: %d of the %d who are out %s", t, slow ? slow : was, n, slow ? "are worked on less often now" : "are worked on every frame again");
    was = slow ? slow : wrong ? 1 : 0;
}
static void out_said(double t) {   // now and then how many are out, for the frame rate beside it in the log
    static double next; static int told, was; int n = out_now(NULL, 0, EVER), k = 0; int32_t kind[S_KINDS * 2]; char b[200] = ""; if (t < next || n == was || told >= 200) return;
    next = t + 5; was = n; told++;
    for (int i = 0; i < g_nout; i++) { int j = 0; if (g_out[i].falls) continue; while (j < k && kind[j] != g_out[i].c.row) j++; if (j == k && k < S_KINDS * 2) kind[k++] = g_out[i].c.row; }
    for (int j = 0; j < k; j++) { int c = 0; for (int i = 0; i < g_nout; i++) c += !g_out[i].falls && g_out[i].c.row == kind[j]; ru_add(b, sizeof b, "%s%d x %d", j ? ", " : ": ", c, kind[j]); }
    LOG("rules: %.1f s: %d are out now%s", t, n, b);
}
static int fall(one_out *o, double t) {   // to its last point of HP, the game's own effect on it takes that one (the file's: HP that wither), or out_step after a while
    for (int i = 0; i < 3 && !o->falls; i++) { int32_t hp = sm_i(g_w->m, o->c.hp_at, 0); if (hp <= 1 || dm_guest_heap_swap32(o->c.hp_at, (uint32_t)hp, 1)) o->falls = t; }
    return o->falls > 0;
}
static one_out *weakest(const deed *q, int32_t row, double to) { one_out *w = NULL; for (int i = 0; i < g_nout; i++) { one_out *o = &g_out[i]; if (!o->falls && o->came < to && (q ? is_of(q, o->c.row) : !row || o->c.row == row) && (!w || o->c.hp < w->c.hp)) w = o; } return w; }

// ---------- The last enemy that died ----------
static void rise_put(deed *q) {   // into the row that is there for it, with its own ways to fight and those of a called one to follow
    ru_inst *b = tb("BuddyParam"), *th = tb("NpcThinkParam"); if (!g_dead.row || !b || q->kind[0] == g_dead.row || q->put == g_dead.t) return;
    q->put = g_dead.t; uint64_t to = th ? pt_row(g_w->m, &th->t, q->d.with) : 0, from = th && g_dead.think ? pt_row(g_w->m, &th->t, g_dead.think) : 0; int ai = to && from && ru_copy(g_w, th, to, from) >= 0;
    for (int k = 0; ai && k < S_WAYS; k++) put(th, q->d.with, k_ways[k], q->ways[k]);
    if (!put(b, q->d.to, "npcParamId", g_dead.row) || !put(b, q->d.to, "npcThinkParamId", q->d.with)) return;
    q->kind[0] = g_dead.row; q->nkind = 1; SAY("rules: the one that can rise now is %d (AI of %d%s)", g_dead.row, ai ? g_dead.think : q->d.with, ai ? "" : ", its own is not known");
}
static void has_died(double t, const sm_chr *c) {
    ru_inst *np = tb("NpcParam"), *th = tb("NpcThinkParam"); int ours = c->by && c->by == g_at.me, team = get(np, c->row, "teamType", -1); int32_t think = 0; for (int i = 0; i < g_nout; i++) ours |= c->by && c->by == g_out[i].c.handle;
    if (ours) g_ours++;
    int fits = team == 6 || (team >= 23 && team <= 25);   // an enemy, no boss, no person, no animal of the fields
    for (uint64_t a = c->me + 0x560; fits && th && a < c->me + 0x680 && think != c->row; a += 4) { int32_t v = sm_i(g_w->m, a, 0); if (v > 9999 && v / 10000 == c->row / 10000 && v != think && pt_place(g_w->m, &th->t, v) >= 0) think = v; }
    if (fits && !think && th && pt_place(g_w->m, &th->t, c->row) >= 0) think = c->row;
    SAY_DEAD("rules: %.1f s: %d has died, team %d, AI %d, hit last by %s", t, c->row, team, think, ours ? "the player or one of the called" : c->by ? "someone else" : "nobody known"); if (!fits || (!ours && g_ours)) return;
    g_dead.row = c->row; g_dead.think = think; g_dead.t = t;
}
static void deaths_step(double t) {
    static double next; static uint32_t round_; static uint64_t list[2048]; uint8_t v[16]; if (!g_at.all || t < next || pt_rd(g_w->m, g_at.all, v, 16)) return;
    next = t + 0.1; round_++; uint64_t lo = pt_u64(v), hi = pt_u64(v + 8); size_t n = hi > lo && hi - lo <= sizeof list ? (size_t)(hi - lo) / 8 : 0; if (!n || pt_rd(g_w->m, lo, list, n * 8)) return;
    for (size_t i = 0; i < n; i++) {
        uint64_t a = list[i]; if (!a || (a & 7) || a == g_at.player) continue;
        uint32_t h = (uint32_t)((a >> 4) * 2654435761u) % S_SEEN, k = 0; while (k < 8 && g_seen[(h + k) % S_SEEN].me && g_seen[(h + k) % S_SEEN].me != a) k++;
        one_seen *s = &g_seen[(h + k % 8) % S_SEEN]; sm_chr c; int32_t hp;
        if (s->me != a || (a >> 4 & 31) == (round_ & 31)) { hp = s->me == a ? s->hp : 0; int32_t row = s->row; if (!sm_chr_at(g_w->m, g_form, a, &c)) { s->me = 0; continue; } if (row != c.row) hp = 0; *s = (one_seen){a, c.hp_at, c.row, c.hp}; }   // seen for the first time, or looked at whole again: another may be there now
        else { hp = s->hp; s->hp = sm_i(g_w->m, s->hp_at, 0); }
        if (hp <= 0 || s->hp > 0 || !sm_chr_at(g_w->m, g_form, a, &c) || c.hp > 0 || c.row != s->row) continue;
        int called = 0; for (int j = 0; j < g_nout; j++) called |= g_out[j].c.me == a;
        if (!called && c.team != 47) has_died(t, &c);
    }
}

// ---------- Calling ----------
static void c_done(double t, const char *how) {
    static int told; int n = out_now(g_c.q, g_c.t0, EVER); SAY("rules: %.1f s: group %d: %d of %d have come%s, %.1f s after the spell; %d are out", t, g_c.q->group, n, g_c.q->want, how, t - g_c.t0, out_now(NULL, 0, EVER));
    if (n && !g_at.spot && g_c.has_p && g_at.c.ask && (g_at.spot = sm_spot_in(g_w->m, g_at.c.at, (uint16_t)(g_at.c.ask + 0x40), 0x180, g_c.p))) SAY("rules: the called ones: where they appear is noted at +%#x", g_at.spot);
    if (told++ < 3 && g_at.c.at) bytes_out("what calls them", g_at.c.at, 0x180);
    if (g_c.came && g_c.direct) { g_works++; g_direct_no = 0; g_a.q = g_c.q; g_a.t0 = g_c.t0; g_a.until = t + 4; }
    g_c.st = C_NONE;
}
static void c_no(void) { if (!g_works) g_direct_no++; }   // twice, and it is left alone; not where it is known to work: then it was something else
static int still_there(void) { int n = 0; for (uint32_t i = 0; i < g_nplace; i++) for (int k = 0; k < g_c.nleft; k++) n += pt_u64(g_place + i * 0x10) == g_c.left[k]; return n; }
static int go(one_out *o, double t) { int k = fall(o, t); if (k && g_c.nleft < S_OUT) g_c.left[g_c.nleft++] = o->c.me; return k; }
static void c_ask(double t, int only_old) {
    g_c.st = C_ASK; g_c.direct = 1; g_c.t = t; g_c.asked = 0; g_c.ikey = g_c.nkey = 0; if (!only_old) g_c.key[g_c.nkey++] = g_c.q->group + g_lv;
    for (int i = 0; i < g_c.q->nold && g_c.nkey <= S_KINDS; i++) if (sm_group(g_w->m, g_at.c.at, g_c.q->old[i])) g_c.key[g_c.nkey++] = g_c.q->old[i] + g_lv;   // the game has sorted its groups before the rules were in the table: these rows are still called by what they were
    if (!g_c.nkey) g_c.st = C_WAIT;
}
static void call_begin(deed *q, double t) {
    one_out *o; g_c.q = q; g_c.t0 = q->fired; g_c.t = t; g_c.direct = g_c.nleft = g_c.came = 0; g_c.has_p = sm_spot(g_w->m, g_form, g_at.player, g_c.p);
    int most = g_at.set.n && (!g_most || g_most > (int)g_at.set.n) ? (int)g_at.set.n : g_most;   // no more than the game has places for
    for (uint32_t i = 0; i < g_nplace && g_c.nleft < S_OUT; i++) { sm_chr c; if (sm_chr_at(g_w->m, g_form, pt_u64(g_place + i * 0x10), &c) && c.hp <= 0 && is_of(q, c.row)) g_c.left[g_c.nleft++] = c.me; }   // its dead who still lie there
    int there = out_now(q, 0, g_c.t0), others = out_now(NULL, 0, g_c.t0) - there, ask = g_at.c.ask && g_direct_no < 2, game = q->own && of_group(q->cut) == q->group && !others && !there;   // (its effect has asked in the game's way, with nobody out)
    while (ask && !game && (o = weakest(q, 0, g_c.t0)) && go(o, t)) { }   // the group is called anew
    while (ask && !game && most && out_now(NULL, 0, EVER) + q->want > most && (o = weakest(NULL, 0, g_c.t0)) && go(o, t)) { }
    if (q->d.what == RU_RISE && !game) rise_put(q);
    SAY("rules: %.1f s: %d on the player: group %d, %d of them at level %d (%d of it were out, %d others): %s", t, q->d.effect, q->group, q->want, g_lv, there, others, game ? "the game's own way first" : ask ? "asked for directly" : "the game's own way alone");
    if (game) g_c.st = C_GAME; else if (ask) c_ask(t, 0); else g_c.st = C_WAIT;
}
static int32_t any_stone(void) {   // one the game has, by its ID in the map, for a call without any in reach
    ru_inst *x = tb("BuddyStoneParam"); const pt_field *f = x ? ru_field(x->name, "talkChrEntityId", 15) : NULL;
    for (uint32_t k = 0; f && k < x->t.rows; k++) { double id = ru_val(g_w->m, ru_at(&x->t, k), f); if (id > 0 && id < 2147483648.0) return (int32_t)id; }
    return 0;
}
static int again(deed *q, double t) {   // they were sent away as soon as they came: once more, with a stone to be at. 1: it will be
    if (g_a.stone || !(g_a.stone = any_stone())) return 0;
    SAY("rules: %.1f s: they were gone again at once: called once more, as if at stone %d", t, g_a.stone); q->fired = t; if (g_nqueue == 4) g_nqueue--;
    memmove(g_queue + 1, g_queue, sizeof g_queue[0] * (size_t)g_nqueue++); g_queue[0] = q; return 1;
}
static void call_step(double t) {
    const pt_mem *m = g_w->m; uint64_t at = g_at.c.ask ? g_at.c.at + g_at.c.ask : 0; int32_t last = sm_i(m, at ? at + 4 : 0, -1); if (last != g_a.last) { g_a.last = last; g_a.last_t = t; }
    if (g_a.q && t < g_a.until && g_c.st == C_NONE && !out_now(g_a.q, g_a.t0, EVER) && again(g_a.q, t)) g_a.q = NULL;
    if (g_c.st == C_NONE) { if (g_nqueue) { deed *q = g_queue[0]; memmove(g_queue, g_queue + 1, sizeof g_queue[0] * (size_t)--g_nqueue); call_begin(q, t); } return; }
    int n = out_now(g_c.q, g_c.t0, EVER), ask = at && g_direct_no < 2; double d = t - g_c.t; if (n > g_c.came) g_c.came = n;
    if (g_c.st == C_GAME) {
        int32_t now = sm_i(m, at, -1); if (n || (of_group(last) == g_c.q->group && g_a.last_t >= g_c.t0 - 0.3)) { g_c.st = C_WAIT; g_c.t = t; return; }
        if (d < (!ask || of_group(now) == g_c.q->group ? 6 : sm_i(m, at + 0x18, 0) > 0 ? 2.5 : 0.8)) return;   // (without a stone in reach it is not to be expected)
        g_game_no++; SAY("rules: %.1f s: the game has not taken the call (waiting %d, last %d, stone in reach %d)", t, now, last, sm_i(m, at ? at + 0x18 : 0, 0));
        if (ask) c_ask(t, 0); else c_done(t, "");
    } else if (g_c.st == C_ASK) {
        int32_t now = sm_i(m, at, 0), key = g_c.key[g_c.ikey];
        if (g_c.asked) {
            if (now != key) { g_c.asked = 0; if (++g_c.ikey == g_c.nkey) { g_c.st = C_WAIT; g_c.t = t; } return; }   // taken
            if (t - g_c.asked < (g_works || t - g_a.last_t < 12 ? 12 : 4)) return;   // (it may still be busy with the one before)
            dm_guest_heap_swap32(at, (uint32_t)key, 0xffffffffu); c_no(); SAY("rules: %.1f s: the call for %d was not taken in %.0f s: withdrawn", t, key, t - g_c.asked); bytes_out("what calls them", g_at.c.at, 0x180); c_done(t, ""); return;
        }
        if (g_c.nleft) { if (d < 6 && still_there()) return; g_c.nleft = 0; g_c.t = t; return; }   // first those go who have to: the game keeps one character for each row of a group
        if (now != -1) { if (d > 8) { c_no(); SAY("rules: %.1f s: another call waits there (%d)", t, now); c_done(t, ""); } return; }
        int32_t stone = sm_i(m, at + 0x18, 0), own = sm_i(m, at + 0x1c, 0); if (own <= 0 && stone <= 0) stone = g_a.stone; if (own <= 0 && stone > 0) dm_guest_heap_swap32(at + 0x1c, (uint32_t)own, (uint32_t)stone);
        g_c.has_p = sm_spot(m, g_form, g_at.player, g_c.p);
        for (int i = 0; g_at.spot && g_c.has_p && i < 3; i++) { uint32_t v; memcpy(&v, &g_c.p[i], 4); dm_guest_heap_swap32(g_at.c.at + g_at.spot + (uint64_t)i * 4, (uint32_t)sm_i(m, g_at.c.at + g_at.spot + (uint64_t)i * 4, 0), v); }
        if (dm_guest_heap_swap32(at, 0xffffffffu, (uint32_t)key)) g_c.asked = t; else if (d > 5) { c_no(); SAY("rules: %.1f s: the call cannot be written", t); c_done(t, ""); }
    } else {   // on their way: the game loads what they look like first
        if (!n && g_c.came && g_c.direct && d > 1 && again(g_c.q, t)) { g_c.st = C_NONE; return; }
        if (n >= g_c.q->want) { c_done(t, g_c.direct ? ", asked for directly" : " in the game's own way"); return; }
        if (!g_c.direct && ask && n && d > 3 && g_c.q->nold) { int k = 0; for (int i = 0; i < g_c.q->nold; i++) k += sm_group(m, g_at.c.at, g_c.q->old[i]) != 0; if (k) { SAY("rules: %.1f s: %d of %d: the others are still in groups of their own, asked for directly", t, n, g_c.q->want); c_ask(t, 1); return; } }
        double came = 0; for (int i = 0; i < g_nout; i++) if (is_of(g_c.q, g_out[i].c.row) && g_out[i].came > came) came = g_out[i].came;
        if (n ? t - came < 4 || d < 4 : d < 9) return;   // (some, and no more for a while: the next spell need not wait)
        if (!n && g_c.direct) { c_no(); bytes_out("what calls them", g_at.c.at, 0x180); }
        c_done(t, "");
    }
}
static void cut_step(double t) {   // (a moment after a call, not at once: the effect may not have asked yet)
    ru_inst *e = NULL; int yes = g_at.c.ask && g_direct_no < 2 && (g_game_no || g_c.st > C_GAME || (g_c.st == C_GAME && t - g_c.t0 > 0.5) || out_now(NULL, 0, EVER) > 0);
    for (int i = 0; i < g_nd; i++) { 
        deed *q = &g_d[i]; int32_t v = yes ? -1 : q->group + (q->bare ? 0 : g_lv); if (!q->own || q->cut == v || (!e && !(e = tb("SpEffectParam")))) continue;
        if (v > q->group && !pt_row(g_w->m, &e->t, v)) { q->bare = 1; v = q->group; }   // (the game has an effect for each level of its own groups; not here, then)
        if (put(e, q->d.effect, "cycleOccurrenceSpEffectId", v)) q->cut = v;
    }
}

void rs_step(double t, uint64_t world, uint64_t player, const int32_t hp[2]) {
    static int32_t last[2]; if (!rs_on() || !g_nx || !g_w || (!player && !g_at.player)) return;
    if (!player || world != g_at.world || player != g_at.player) {   // away, or in another world
        if (g_c.st) g_c.st = C_NONE;
        g_nout = g_nqueue = g_direct_no = 0; g_a.q = NULL; last[0] = last[1] = 0; memset(&g_at, 0, sizeof g_at); memset(g_seen, 0, sizeof g_seen); for (int i = 0; i < g_nd; i++) g_d[i].on = 0;
        if (!player) return;
        g_at.world = world; g_at.player = player; g_at.next = t + 1; uint8_t b[8]; if (!pt_rd(g_w->m, player + g_form->handle, b, 8)) g_at.me = pt_u64(b);
    }
    if (t >= g_at.next && !(g_at.fit && g_at.set.slots && g_at.c.ask && (g_at.all || !g_rise))) look_for(t);
    level_step(t); out_step(t); static sm_ef e[S_EF]; int n = sm_effects(g_w->m, g_form, player, e, S_EF), lost = last[1] == hp[1] && last[0] > hp[0] && last[0] <= last[1] ? last[0] - hp[0] : 0; last[0] = hp[0]; last[1] = hp[1];
    for (int i = 0; i < g_nd; i++) {
        deed *q = &g_d[i]; int on = 0, first; for (int k = 0; k < n; k++) on |= e[k].id == q->d.effect;
        first = on && !q->on; q->on = on; if (first) q->fired = t;
        if (first && (q->d.what == RU_CALL || q->d.what == RU_RISE) && g_nqueue < 4) g_queue[g_nqueue++] = q;
        if (first && q->d.what == RU_FALL) { one_out *o = weakest(NULL, q->d.to, EVER); int ok = o && fall(o, t); SAY("rules: %.1f s: %d on the player: %s", t, q->d.effect, ok ? "one of them falls" : "none that could fall"); }
        if (on && q->d.what == RU_SHARE && lost) {
            int among = out_now(NULL, 0, EVER); int32_t sum = 0; for (int k = 0; k < g_nout; k++) { one_out *o = &g_out[k]; int32_t now = sm_i(g_w->m, o->c.hp_at, 0), p = o->falls ? 0 : sm_part(lost, q->d.to, among, now); if (p > 0 && dm_guest_heap_swap32(o->c.hp_at, (uint32_t)now, (uint32_t)(now - p))) sum += p; }
            if (among) SAY_HURT("rules: %.1f s: the player has lost %d HP, the %d who are out %d", t, lost, among, sum);
        }
        if (q->d.what == RU_RISE && g_dead.row && !out_now(q, 0, EVER) && !(g_c.st && g_c.q == q)) rise_put(q);   // ahead of the spell, so that the game's own way raises it as well
    }
    if (g_rise) deaths_step(t);
    call_step(t); cut_step(t); every_step(t); out_said(t);
}
#endif
