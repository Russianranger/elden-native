// Rules of our own for a game: a text file in a mod's folder (rules.txt) that says which values of the game's rule tables (param_tables.h) change to what, what the host itself does for
// the player (FP that comes back over time), and what the log should tell about the game while it runs. It names tables, rows and fields and holds nothing of the game's: the values it
// does not name stay the game's own. Read when the game has its tables ready, applied in its memory only. Pure logic: tests/t_rules.c
//   rules 1                      the form of the file; first
//   name = ...                   shown in the log
//   [player]                     what the host does: fp_regen = percent of the whole FP bar a second, fp_regen_wait = seconds without it after FP was spent
//   [Magic 5030]                 a row of a table, by its ID; [BuddyStoneParam *] is every row. A table the game has once for each console is named once and meant with all its copies
//   copy = 5000                  the whole of another row over this one, as that one is now; the lines below then change it
//   mp = 18                      a field of that row and its new value; a line's words after # are a note
//   drawDist *= 0.8              the game's value times this one; <= 600 no more than this, >= 5 no less
//   refId2-10 = -1               several fields of one name, by their numbers (lotItemNum02-08 where they are written with a zero)
//   iconId = row 215000          what the same field of another row holds, as it is now; refId1 = Magic 5010 refId2: any field of any row of a table named here
//   difference = 100 200         what the second of these rows has other than the first, this one gets as well: a thing is changed as the game itself has changed another
//   [Text EquipParamGoods 4900]  what the player reads about a thing: name = ..., info = ..., caption = ... (\n: a new line). It takes the place of the words there and is no longer than they are
//   replaces = First steps       at the top: a mod of this name is left out while this one is on
//   [summons]                    what the host does with those the game has called for the player (hle_rules_summons.c). Each begins when an effect comes onto the player:
//   call 102006 = 215000         a group is asked for (BuddyParam rows with this trigger), beside those who are there; one that is there falls and is called anew
//   rise 7230 = 23500000 141660000   the last enemy killed takes the place in this BuddyParam row, with its own ways in this NpcThinkParam row, and is called
//   fall 7240 = 136610000        one of them with this NpcParam row falls, the weakest (0: whoever is)
//   share 7250 = 25              while it is there: this percent of the HP the player loses is lost by them as well, each its part
//   most = 20                    no more of them than this at a time
//   level = intelligence + faith : 24 104   how strong they come, by these attributes of the character together (or "level", its own): the game has eleven steps for them, the first up to 24, the last from 104
//   every 136610000 = 2 : 8      the game works on those with this NpcParam row only every second frame (2 to 30) while eight or more are out: less for the processor, and they move in coarser steps
//   show                         what the game keeps about them, for the log
// Asking the log, which changes nothing:
//   show tables                  before the first [ ], as the next four: every rule table the game has
//   show quality                 what the game's own picture settings mean, level by level
//   show code 0x1834a58          the piece of the game's code around this place of main
//   show calls 373               where that code hands this number to something
//   show uses 0x1eb90            the functions that reach this far into an object
//   show work 20 30              where the time of the game's main thread goes: 20 seconds of it, beginning when the player has been in the world for 30; under [summons], when 30 of them are out
//   show memory 0x4623660 0x190 0x20 : 64    bytes of the game's memory: from a place of main along pointers, each step added to the address read there, once the player is there
//   show effects                 under [player]: the effects on the player as they come and go
//   show                         the row's values as the game has them (before any change); of [table *] the most frequent ones, or of a short table each row's
//   show stateInfo = 373         of [table *]: which rows have this value
//   show readers                 which places in the game's code read the row, or the table
//   show pointers                where the game keeps the table's address
// Trying one thing after another, for measurements: each is on for a while, then the game's own for as long
//   turns 10 40                  how many seconds each, and how many the player is in the world before the first
//   turn = Shadows low           the lines below belong to this turn, up to the next one
//   quality shadows = 1          one of the game's picture settings, 0 (lowest) to 4
//   switch DM_VK_CHUNK = 128     a switch of the renderer that can change while the game runs
#pragma once
#include "rules_fields.h"
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>

enum { RU_OPS = 2048, RU_FILE = 256 << 10, RU_ASKS = 64, RU_TURNS = 40, RU_SWITCHES = 4, RU_CHAIN = 7, RU_LEVELS = 13, RU_DEEDS = 24, RU_TEXTS = 64, RU_WORDS = 16 << 10 };
// The game's picture settings, in the order it keeps them (hle_fpslock.c dm_er_quality)
static const char *const ru_quality[RU_LEVELS] = {"textures", "antialiasing", "ssao", "dof", "blur", "shadows", "lighting", "effects", "decals", "reflections", "water", "shaders", "fog"};

// ---------- Reading a file ----------
enum { RU_SET, RU_COPY, RU_DIFF, RU_SHOW, RU_WHICH, RU_POINTERS, RU_READERS };
enum { RU_IS, RU_TIMES, RU_MOST, RU_LEAST };
// how: the value is v, or the game's is multiplied by it, or kept below or above it. RU_COPY: v is the row this one is made of; RU_DIFF: v and other are the two rows. from: the value is not v but
// what field g holds in the row other of table from - 1. turn: 0 always
typedef struct { uint8_t table, all, what, how, turn, from; uint16_t line; int32_t row, other; const pt_field *f, *g; double v; } ru_op;
enum { RU_CODE, RU_CALLS, RU_USES, RU_MEMORY };
typedef struct { uint8_t what, n; uint16_t line, bytes; uint64_t v[RU_CHAIN]; } ru_ask;
typedef struct { char name[48]; int8_t level[RU_LEVELS]; int nsw; struct { char name[40], value[24]; } sw[RU_SWITCHES]; } ru_turn;   // level: -1 the game's own
enum { RU_CALL, RU_RISE, RU_FALL, RU_SHARE };
typedef struct { uint8_t what; uint16_t line; int32_t effect, to, with; } ru_deed;   // to: the group, the BuddyParam row, the character's row, the percent; with: the NpcThinkParam row that is there for it
typedef struct { int32_t row; uint8_t frames, from; } ru_every;
enum { RU_STATS = 9, RU_EVERY = 8 };
static const char *const ru_stats[RU_STATS] = {"vigor", "mind", "endurance", "strength", "dexterity", "intelligence", "faith", "arcane", "level"};   // in the order the game keeps them
enum { RU_NAME, RU_INFO, RU_CAPTION };
typedef struct { uint8_t table, kind; uint16_t line, n; int32_t id; uint32_t at; } ru_text;   // n bytes of UTF-8 at this place of words
typedef struct {
    ru_op *op; ru_ask *ask; ru_turn *turn; ru_text *text; char *words; int n, nask, nturn, ntext, ndeed, bad; uint32_t nwords;   // room for RU_OPS, RU_ASKS, RU_TURNS, RU_TEXTS and RU_WORDS bytes
    uint8_t tables, quality, effects, spirits; uint16_t lv_of; int most, lv_lo, lv_hi, work[2], crowd[2]; double fp_regen, fp_wait, hold, begin; char name[96], replaces[96]; ru_deed deed[RU_DEEDS]; ru_every every[RU_EVERY]; int nevery;
    void (*say)(void *ctx, const char *text); void *ctx;
} ru_set;
static void ru_say(const ru_set *s, const char *fmt, ...) { char b[400]; va_list a; if (!s->say) return; va_start(a, fmt); vsnprintf(b, sizeof b, fmt, a); va_end(a); s->say(s->ctx, b); }
static const char *ru_trim(const char *p, const char *e, size_t *n) { while (p < e && (*p == ' ' || *p == '\t')) p++; while (e > p && (e[-1] == ' ' || e[-1] == '\t' || e[-1] == '\r')) e--; *n = (size_t)(e - p); return p; }
static int ru_number(const char *p, size_t n, double *v) { char b[48], *e; if (!n || n >= sizeof b) return 0; memcpy(b, p, n); b[n] = 0; *v = strtod(b, &e); return !*e && isfinite(*v); }
static int ru_is(const char *p, size_t n, const char *w) { return strlen(w) == n && !memcmp(p, w, n); }
static const char *ru_after(const char *l, size_t k, const char *word, size_t *n) {   // what follows this word at the start of the line, NULL: the line starts with another
    size_t w = strlen(word); if (k < w || memcmp(l, word, w) || (k > w && l[w] != ' ' && l[w] != '\t' && l[w] != '=')) return NULL;
    return ru_trim(l + w, l + k, n);
}
// "show code ...", "show calls ...", "show uses ...", "show memory ...": 1 taken, 0 none of these, -1 wrong
static int ru_asked(ru_set *s, const char *l, size_t k, int line) {
    size_t n; const char *p; ru_ask a = {.line = (uint16_t)line}; double v;
    if ((p = ru_after(l, k, "code", &n))) a.what = RU_CODE; else if ((p = ru_after(l, k, "calls", &n))) a.what = RU_CALLS; else if ((p = ru_after(l, k, "uses", &n))) a.what = RU_USES; else if ((p = ru_after(l, k, "memory", &n))) a.what = RU_MEMORY; else return 0;
    const char *e = p + n, *c = a.what == RU_MEMORY ? memchr(p, ':', n) : NULL;
    if (a.what == RU_MEMORY) { size_t m; if (!c) return -1; const char *q = ru_trim(c + 1, e, &m); if (!ru_number(q, m, &v) || v < 1 || v > 1024) return -1; a.bytes = (uint16_t)v; e = c; }
    while (p < e) {
        const char *q = p; while (q < e && *q != ' ' && *q != '\t') q++;
        if (q - p > 5 && !memcmp(p, "main+", 5)) p += 5;
        if (q > p) { if (a.n == RU_CHAIN || !ru_number(p, (size_t)(q - p), &v) || v < 0 || v != floor(v) || v > 1e12) return -1; a.v[a.n++] = (uint64_t)v; }
        p = q; while (p < e && (*p == ' ' || *p == '\t')) p++;
    }
    if (!a.n || (a.what != RU_MEMORY && a.n != 1) || s->nask == RU_ASKS) return -1;
    s->ask[s->nask++] = a; return 1;
}
static int ru_words(const char *p, size_t n, const char **w, size_t *k, int cap) {   // the words of a value, one after another: how many
    int c = 0; const char *e = p + n;
    for (;;) { while (p < e && (*p == ' ' || *p == '\t')) p++; if (p == e) return c; const char *q = p; while (q < e && *q != ' ' && *q != '\t') q++; if (c < cap) { w[c] = p; k[c] = (size_t)(q - p); } c++; p = q; }
}
static int ru_id(const char *p, size_t n, int32_t *id) { double v; if (!ru_number(p, n, &v) || v < -2147483648.0 || v > 2147483647.0 || v != floor(v)) return 0; *id = (int32_t)v; return 1; }
static int ru_other(ru_op *o, const char *v, size_t n) {   // "Magic 5010 refId1": 1, and the op says where its value is from; "row 215000", the same field of another row: 2
    const char *w[3]; size_t k[3]; int c = ru_words(v, n, w, k, 3), t;
    if (c == 2 && o->f && ru_is(w[0], k[0], "row") && ru_id(w[1], k[1], &o->other)) { o->from = (uint8_t)(o->table + 1); o->g = o->f; return 2; }
    if (c != 3 || (t = ru_table_at(w[0], k[0])) < 0 || !ru_id(w[1], k[1], &o->other) || !(o->g = ru_field(t, w[2], k[2]))) return 0;
    o->from = (uint8_t)(t + 1); return 1;
}
static int ru_work(const char *l, size_t k, int to[2], int most) {   // "work 20 30": 1 taken, 0 another line, -1 wrong
    const char *w[2], *p; size_t n, kw[2]; int32_t a, b; if (!(p = ru_after(l, k, "work", &n))) return 0;
    if (ru_words(p, n, w, kw, 2) != 2 || !ru_id(w[0], kw[0], &a) || !ru_id(w[1], kw[1], &b) || a < 1 || a > 60 || b < 1 || b > most) return -1;
    to[0] = a; to[1] = b; return 1;
}
static int ru_deeds(ru_set *s, const char *l, size_t k, int line) {   // a line under [summons]: 1 taken
    static const char *const word[] = {"call", "rise", "fall", "share"}; const char *eq = memchr(l, '=', k), *q = NULL, *w[2]; size_t n, m, kw[2]; ru_deed d = {.line = (uint16_t)line}; int32_t v;
    if (ru_is(l, k, "show")) return s->spirits = 1;
    if ((q = ru_after(l, k, "show", &n))) return ru_work(q, n, s->crowd, 60) > 0;
    if (!eq) return 0;
    int c = ru_words(eq + 1, (size_t)(l + k - eq - 1), w, kw, 2);
    if ((q = ru_after(l, k, "most", &n)) && q == eq) { if (c != 1 || !ru_id(w[0], kw[0], &v) || v < 1 || v > 60) return 0; s->most = v; return 1; }
    if ((q = ru_after(l, k, "level", &n)) && q == eq) {
        const char *e = l + k, *to = memchr(eq, ':', (size_t)(e - eq)), *a = eq + 1; uint16_t of = 0; int32_t hi; if (!to) return 0;
        while (a < to) { const char *plus = memchr(a, '+', (size_t)(to - a)), *z = plus ? plus : to; int i = 0; a = ru_trim(a, z, &m); while (i < RU_STATS && !ru_is(a, m, ru_stats[i])) i++; if (i == RU_STATS) return 0; of |= (uint16_t)(1u << i); a = z + 1; }
        if (!of || ru_words(to + 1, (size_t)(e - to - 1), w, kw, 2) != 2 || !ru_id(w[0], kw[0], &v) || !ru_id(w[1], kw[1], &hi) || v < 0 || hi <= v || hi > 2000) return 0;
        s->lv_of = of; s->lv_lo = v; s->lv_hi = hi; return 1;
    }
    if ((q = ru_after(l, k, "every", &n)) && q < eq) {
        const char *e = l + k, *to = memchr(eq, ':', (size_t)(e - eq)), *a = to ? ru_trim(eq + 1, to, &m) : NULL; int32_t row, from; size_t mr; q = ru_trim(q, eq, &mr);
        if (!to || !ru_id(q, mr, &row) || row <= 0 || !ru_id(a, m, &v) || v < 2 || v > 30 || ru_words(to + 1, (size_t)(e - to - 1), w, kw, 2) != 1 || !ru_id(w[0], kw[0], &from) || from < 1 || from > 60 || s->nevery == RU_EVERY) return 0;
        s->every[s->nevery++] = (ru_every){row, (uint8_t)v, (uint8_t)from}; return 1;
    }
    for (q = NULL; d.what < 4 && !(q = ru_after(l, k, word[d.what], &n)); ) d.what++;
    if (!q || q >= eq) return 0;
    q = ru_trim(q, eq, &m); if (!ru_id(q, m, &d.effect) || d.effect <= 0 || c != (d.what == RU_RISE ? 2 : 1) || !ru_id(w[0], kw[0], &d.to) || (c == 2 && (!ru_id(w[1], kw[1], &d.with) || d.with <= 0))) return 0;
    if (d.to < (d.what == RU_FALL ? 0 : 1) || (d.what == RU_SHARE && d.to > 100) || s->ndeed == RU_DEEDS) return 0;
    s->deed[s->ndeed++] = d; return 1;
}
static int ru_writes(ru_set *s, int table, int32_t id, int kind, const char *v, size_t n, int line) {   // a line under [Text ...]: 1 taken. \n in it is a new line
    if (!s->text || !n || s->ntext == RU_TEXTS || s->nwords + n > RU_WORDS) return 0;
    ru_text *t = &s->text[s->ntext++]; *t = (ru_text){.table = (uint8_t)table, .kind = (uint8_t)kind, .line = (uint16_t)line, .id = id, .at = s->nwords};
    for (size_t i = 0; i < n; i++) { char c = v[i]; if (c == '\\' && i + 1 < n && v[i + 1] == 'n') { c = '\n'; i++; } s->words[s->nwords++] = c; t->n++; }
    return 1;
}
// text: the file, n bytes. A line that cannot be understood is said and left out, the others count. 0: not a rules file of this form, nothing taken
static int ru_parse(ru_set *s, const char *text, size_t n) {
    enum { TOP, PLAYER, SUMMONS, TEXT, ROWS, SKIP }; static const char *const texts[] = {"name", "info", "caption"};
    const char *p = text, *end = text + n; int in = TOP, table = -1, all = 0, line = 0, form = 0, turn = 0; int32_t row = 0;
    s->n = s->nask = s->nturn = s->ntext = s->ndeed = s->bad = s->most = s->lv_lo = s->lv_hi = s->nevery = 0; s->lv_of = 0; memset(s->work, 0, sizeof s->work); memset(s->crowd, 0, sizeof s->crowd); s->nwords = 0; s->tables = s->quality = s->effects = s->spirits = 0; s->fp_regen = s->fp_wait = s->hold = 0; s->begin = 25; s->name[0] = s->replaces[0] = 0;
    if (n >= 3 && !memcmp(p, "\xef\xbb\xbf", 3)) p += 3;
    for (const char *nl; p < end; p = nl + 1) {
        nl = memchr(p, '\n', (size_t)(end - p)); if (!nl) nl = end;
        const char *note = memchr(p, '#', (size_t)(nl - p)), *l, *v; size_t k, kv; double x = 0; line++; l = ru_trim(p, note ? note : nl, &k); if (!k) continue;
        if (!form) { if ((v = ru_after(l, k, "rules", &kv)) && ru_number(v, kv, &x) && x == 1) { form = 1; continue; } ru_say(s, "line %d: the file does not start with \"rules 1\"", line); s->bad++; return 0; }
        if (*l == '[') {
            in = SKIP; table = -1; const char *w[3]; size_t kw[3];
            if (l[k - 1] != ']') { ru_say(s, "line %d: no ] at the end", line); s->bad++; continue; }
            l = ru_trim(l + 1, l + k - 1, &k); int c = ru_words(l, k, w, kw, 3), at = 0, t;
            if (!turn && ru_is(l, k, "player")) { in = PLAYER; continue; }
            if (!turn && ru_is(l, k, "summons")) { in = SUMMONS; continue; }
            if (!turn && c > 1 && ru_is(w[0], kw[0], "Text")) at = 1;
            if (!c || (t = ru_table_at(w[at], kw[at])) < 0) { ru_say(s, "line %d: no table called %.*s", line, c ? (int)kw[at] : 0, c ? w[at] : ""); s->bad++; continue; }
            all = !at && c == 2 && ru_is(w[1], kw[1], "*"); if (!all && (c != at + 2 || !ru_id(w[at + 1], kw[at + 1], &row))) { ru_say(s, "line %d: which row of %s?", line, ru_tables[t].name); s->bad++; continue; }
            if (all) row = 0;
            table = t; in = at ? TEXT : ROWS; continue;
        }
        const char *eq = memchr(l, '=', k), *q;
        // Turns: their lines stand by themselves, whatever section is open
        if ((q = ru_after(l, k, "turns", &kv))) {
            const char *two = memchr(q, ' ', kv); double y = 25; size_t ky = 0; if (two) { two = ru_trim(two, q + kv, &ky); kv = (size_t)((const char *)memchr(q, ' ', kv) - q); }
            if (ru_number(q, kv, &x) && x >= 4 && x <= 600 && (!two || (ru_number(two, ky, &y) && y >= 5 && y <= 600))) { s->hold = x; s->begin = y; } else { ru_say(s, "line %d: turns of 4 to 600 seconds, the first after 5 to 600", line); s->bad++; }
            continue;
        }
        if ((q = ru_after(l, k, "turn", &kv)) && kv && *q == '=') {
            table = -1; in = SKIP; q = ru_trim(q + 1, l + k, &kv); if (!kv || s->nturn == RU_TURNS) { ru_say(s, "line %d: a turn without a name, or more than %d", line, RU_TURNS); s->bad++; continue; }
            ru_turn *t = &s->turn[s->nturn++]; memset(t, 0, sizeof *t); memset(t->level, -1, sizeof t->level); snprintf(t->name, sizeof t->name, "%.*s", (int)kv, q); turn = s->nturn; in = TOP; continue;
        }
        if (turn && eq && ((q = ru_after(l, k, "quality", &kv)) || (q = ru_after(l, k, "switch", &kv)))) {
            int sw = *l == 's'; size_t kn; const char *name = ru_trim(q, eq, &kn), *to = ru_trim(eq + 1, l + k, &kv); ru_turn *t = &s->turn[turn - 1]; int i = 0;
            if (!sw) { while (i < RU_LEVELS && !ru_is(name, kn, ru_quality[i])) i++; if (i < RU_LEVELS && ru_number(to, kv, &x) && x >= 0 && x <= 4 && x == floor(x)) { t->level[i] = (int8_t)x; continue; } }
            else if (kn > 6 && kn < sizeof t->sw[0].name && kv < sizeof t->sw[0].value && t->nsw < RU_SWITCHES && (!memcmp(name, "DM_VK_", 6) || !memcmp(name, "DM_ER_", 6))) { snprintf(t->sw[t->nsw].name, sizeof t->sw[0].name, "%.*s", (int)kn, name); snprintf(t->sw[t->nsw++].value, sizeof t->sw[0].value, "%.*s", (int)kv, to); continue; }
            ru_say(s, sw ? "line %d: not a renderer switch (DM_VK_... or DM_ER_...), or more than four" : "line %d: no such picture setting, or not 0 to 4", line); s->bad++; continue;
        }
        if (in == SKIP) continue;   // (its table was said already)
        if (in == SUMMONS) { if (!ru_deeds(s, l, k, line)) { ru_say(s, "line %d: [summons] does not know \"%.*s\"", line, (int)k, l); s->bad++; } continue; }
        q = ru_after(l, k, "show", &kv);
        if (q && !turn && in != ROWS && in != TEXT) {   // (with nothing open: about the game as a whole; under [player]: the effects)
            int r = 0; if (in == PLAYER) r = ru_is(q, kv, "effects") ? (s->effects = 1) : -1; else if (ru_is(q, kv, "tables")) r = s->tables = 1; else if (ru_is(q, kv, "quality")) r = s->quality = 1; else if (!(r = ru_work(q, kv, s->work, 600))) r = ru_asked(s, q, kv, line);
            if (r <= 0) { ru_say(s, "line %d: show what? \"%.*s\"", line, (int)k, l); s->bad++; }
            continue;
        }
        int what = RU_SET, how = RU_IS; if (q && in == ROWS) { l = q; k = kv; what = !k ? RU_SHOW : ru_is(l, k, "pointers") ? RU_POINTERS : ru_is(l, k, "readers") ? RU_READERS : RU_WHICH; }
        if (what != RU_SET && turn) { ru_say(s, "line %d: a turn only changes values", line); s->bad++; continue; }
        if (what == RU_SHOW || what == RU_POINTERS || what == RU_READERS) { if (s->n < RU_OPS) s->op[s->n++] = (ru_op){.table = (uint8_t)table, .all = (uint8_t)all, .what = (uint8_t)what, .line = (uint16_t)line, .row = row}; continue; }
        if (!eq) { ru_say(s, "line %d: no = in \"%.*s\"", line, (int)k, l); s->bad++; continue; }
        size_t kn; const char *name = ru_trim(l, eq, &kn); v = ru_trim(eq + 1, l + k, &kv);
        if (in == TEXT) {
            int i = 0; while (i < 3 && !ru_is(name, kn, texts[i])) i++;
            if (i == 3 || !ru_writes(s, table, row, i, v, kv, line)) { ru_say(s, i == 3 ? "line %d: a text is a name, an info or a caption" : "line %d: an empty text, or no room for more", line); s->bad++; }
            continue;
        }
        if (in == TOP) {
            if (!turn && ru_is(name, kn, "name")) { snprintf(s->name, sizeof s->name, "%.*s", (int)kv, v); continue; }
            if (!turn && ru_is(name, kn, "replaces")) { snprintf(s->replaces, sizeof s->replaces, "%.*s", (int)kv, v); continue; }
            ru_say(s, "line %d: a value before the first [table row]", line); s->bad++; continue;
        }
        if (kn > 1 && what == RU_SET && in == ROWS) { how = name[kn - 1] == '*' ? RU_TIMES : name[kn - 1] == '<' ? RU_MOST : name[kn - 1] == '>' ? RU_LEAST : RU_IS; if (how) name = ru_trim(name, name + kn - 1, &kn); }
        ru_op o = {.table = (uint8_t)(in == ROWS ? table : 0), .all = (uint8_t)all, .what = (uint8_t)what, .how = (uint8_t)how, .turn = (uint8_t)turn, .line = (uint16_t)line, .row = row};
        // the field, or several by their numbers: refId2-10
        int first = 0, last = 0, many = 0, wide = 1; size_t base = kn; char fname[64];
        if (in == ROWS) {
            size_t d = kn; while (d && name[d - 1] >= '0' && name[d - 1] <= '9') d--;
            if (d > 1 && d < kn && name[d - 1] == '-') { base = d - 1; while (base && name[base - 1] >= '0' && name[base - 1] <= '9') base--; many = base < d - 1 && kn - d < 4 && d - 1 - base < 4; if (many) { first = atoi(name + base); last = atoi(name + d); many = last > first && base < 48; if (name[base] == '0') wide = (int)(d - 1 - base); } }
            if (many) { snprintf(fname, sizeof fname, "%.*s%0*d", (int)base, name, wide, first); o.f = ru_field(table, fname, strlen(fname)); } else o.f = ru_field(table, name, kn);
        }
        int row_op = in == ROWS && what == RU_SET && !o.f ? ru_is(name, kn, "copy") ? RU_COPY : ru_is(name, kn, "difference") ? RU_DIFF : 0 : 0, number = ru_number(v, kv, &x);
        if (row_op) {
            const char *w[2]; size_t kw[2]; int32_t a = 0; if (all || turn || how) { ru_say(s, "line %d: a copy is of one row, for one row, and not for a turn", line); s->bad++; continue; }
            if (s->n == RU_OPS) { ru_say(s, "line %d: more than %d values, the rest is left out", line, RU_OPS); s->bad++; break; }
            if (row_op == RU_DIFF ? ru_words(v, kv, w, kw, 2) != 2 || !ru_id(w[0], kw[0], &a) || !ru_id(w[1], kw[1], &o.other) : number ? !ru_id(v, kv, &a) : !ru_other(&o, v, kv)) { ru_say(s, "line %d: which row%s of %s?", line, row_op == RU_DIFF ? "s" : "", ru_tables[table].name); s->bad++; continue; }
            o.what = (uint8_t)row_op; o.v = a; s->op[s->n++] = o; continue;
        }
        int same = 0; if (!number && (in != ROWS || what != RU_SET || how || !o.f || !(same = ru_other(&o, v, kv) & 3))) {
            if (in == ROWS && !o.f) ru_say(s, "line %d: %s has no field %.*s (or none known here yet)", line, ru_tables[table].name, (int)kn, name); else ru_say(s, "line %d: \"%.*s\" is not a number", line, (int)kv, v);
            s->bad++; continue;
        }
        if (in == PLAYER) {
            if (ru_is(name, kn, "fp_regen") && x >= 0 && x <= 100) s->fp_regen = x; else if (ru_is(name, kn, "fp_regen_wait") && x >= 0 && x <= 600) s->fp_wait = x;
            else { ru_say(s, "line %d: [player] has no %.*s = %g", line, (int)kn, name, x); s->bad++; }
            continue;
        }
        if (!o.f) { ru_say(s, "line %d: %s has no field %.*s (or none known here yet)", line, ru_tables[table].name, (int)kn, name); s->bad++; continue; }
        if (what == RU_WHICH) many = 0;
        for (int i = first; i <= (many ? last : first); i++) {
            uint8_t b[4] = {0}; if (many) { snprintf(fname, sizeof fname, "%.*s%0*d", (int)base, name, wide, i); o.f = ru_field(table, fname, strlen(fname)); }
            if (s->n == RU_OPS) { ru_say(s, "line %d: more than %d values, the rest is left out", line, RU_OPS); s->bad++; return form; }
            if (!o.f) { ru_say(s, "line %d: %s has no field %s (or none known here yet)", line, ru_tables[table].name, fname); s->bad++; break; }
            if (same == 2) o.g = o.f;
            if (!o.from && (how == RU_TIMES ? x < 0 || x > 1000 : !pt_put(o.f, b, x))) { ru_say(s, "line %d: %g does not fit %s", line, x, o.f->name); s->bad++; break; }
            o.v = x; s->op[s->n++] = o;
        }
    }
    if (!form) { ru_say(s, "the file is empty"); s->bad++; }
    if (s->nturn && !s->hold) s->hold = 10;
    return form;
}

// ---------- Changing the tables ----------
typedef struct { const pt_mem *m; int (*write)(void *ctx, uint64_t addr, const void *b, size_t n); } ru_mem;   // write: 0 done
// A table of the game's that rules name. mark: the last place a rule changed in it, and the bytes there since: when they are others, the game has set the table back, which it does whole
typedef struct { pt_table t; uint8_t name, set, nmark, want[4]; uint16_t again; uint64_t mark, holder; } ru_inst;   // name: its place in ru_tables; set: the rules are in it; again: how often they had to be put back; holder: where the game keeps its address (hle_rules.c)
typedef struct { uint64_t at; uint8_t n, was[4], now[4]; } ru_cell;
typedef struct { ru_cell *c; int n, cap; } ru_undo;   // what a turn has changed, to be put back
static uint64_t ru_at(const pt_table *t, uint32_t place) { return t->at + t->data + (uint64_t)place * t->row_size; }
static double ru_fit(const pt_field *f, double v) {   // the nearest value the field can hold
    static const double lo[] = {-128, 0, -32768, 0, -2147483648.0, 0, -3e38, 0}, hi[] = {127, 255, 32767, 65535, 2147483647.0, 4294967295.0, 3e38, 1};
    if (f->kind != PT_F32) v = round(v); return v < lo[f->kind] ? lo[f->kind] : v > hi[f->kind] ? hi[f->kind] : v;
}
static double ru_new(const ru_op *o, double now, double v) { return o->how == RU_TIMES ? ru_fit(o->f, now * v) : o->how == RU_MOST ? fmin(now, v) : o->how == RU_LEAST ? fmax(now, v) : v; }
static int ru_one(const ru_mem *w, ru_inst *x, uint64_t row, const ru_op *o, double v, ru_undo *u) {   // 1 changed, 0 already so, -1 failed
    uint8_t b[4] = {0}, c[4]; size_t n = (size_t)pt_width(o->f->kind); uint64_t at = row + o->f->at; if (pt_rd(w->m, at, b, n)) return -1;
    memcpy(c, b, 4); if (!pt_put(o->f, c, ru_new(o, pt_get(o->f, b), v))) return -1;
    if (!memcmp(b, c, n)) return 0;
    if ((u && u->n == u->cap) || w->write(w->m->ctx, at, c, n)) return -1;
    if (u) { ru_cell *e = &u->c[u->n++]; e->at = at; e->n = (uint8_t)n; memcpy(e->was, b, 4); memcpy(e->now, c, 4); if (x->nmark && x->mark == at) memcpy(x->want, c, 4); }
    else { x->mark = at; x->nmark = (uint8_t)n; memcpy(x->want, c, 4); }
    return 1;
}
static int ru_whole(const ru_mem *w, ru_inst *x, uint64_t to, const uint8_t *now, const uint8_t *want) {   // a row becomes these bytes
    size_t n = x->t.row_size, i = 0; while (i + 4 <= n && !memcmp(now + i, want + i, 4)) i += 4;
    if (i + 4 > n) return 0;
    if (w->write(w->m->ctx, to, want, n)) return -1;
    x->mark = to + i; x->nmark = 4; memcpy(x->want, want + i, 4); return 1;
}
static int ru_copy(const ru_mem *w, ru_inst *x, uint64_t to, uint64_t from) {
    uint8_t a[0x400], b[0x400]; size_t n = x->t.row_size; if (n > sizeof a || pt_rd(w->m, from, a, n) || pt_rd(w->m, to, b, n)) return -1;
    return ru_whole(w, x, to, b, a);
}
// What row b has other than row a, the row at "to" gets as well. Four bytes at a time: where it holds what a holds in the bytes that differ, only those become b's (flags of its own beside them stay);
// else the four are one value of its own, and become b's
static int ru_diff(const ru_mem *w, ru_inst *x, uint64_t to, uint64_t a, uint64_t b) {
    uint8_t p[0x400], q[0x400], was[0x400], now[0x400]; size_t n = x->t.row_size; if (n > sizeof p || pt_rd(w->m, a, p, n) || pt_rd(w->m, b, q, n) || pt_rd(w->m, to, was, n)) return -1;
    memcpy(now, was, n);
    for (size_t i = 0; i < n; i += 4) {
        size_t e = i + 4 < n ? i + 4 : n; int own = 0, any = 0; for (size_t k = i; k < e; k++) if (p[k] != q[k]) { any = 1; own |= was[k] != p[k]; }
        for (size_t k = i; any && k < e; k++) if (own || p[k] != q[k]) now[k] = q[k];
    }
    return ru_whole(w, x, to, was, now);
}
static int ru_value(const ru_mem *w, const ru_inst *x, int nx, const ru_op *o, double *v) {   // the number an op is about: its own, or what stands in another row now. 0: there is none
    uint8_t b[4] = {0}; *v = o->v; if (!o->from) return 1;
    for (int j = 0; j < nx; j++) { uint64_t row; if (x[j].name == o->from - 1 && (row = pt_row(w->m, &x[j].t, o->other)) && !pt_rd(w->m, row + o->g->at, b, (size_t)pt_width(o->g->kind))) { *v = pt_get(o->g, b); return 1; } }
    return 0;
}
// The rules of turn (0: those that always hold) in the tables that do not have them yet: values changed. *failed counts the rules that found no table, no row or no memory, each said with
// its line. u: where a turn's changes are noted. A table that has them is left alone: a value that is multiplied would be so twice
static int ru_apply(const ru_set *s, const ru_mem *w, ru_inst *x, int nx, int turn, ru_undo *u, int *failed) {
    int changed = 0; *failed = 0;
    for (int i = 0; i < s->n; i++) {
        const ru_op *o = &s->op[i]; const char *name = ru_tables[o->table].name; int bad = 0, seen = 0, had = 0, none = 0; double v; if (o->what > RU_DIFF || o->turn != turn) continue;
        int todo = 0; for (int j = 0; j < nx; j++) if (x[j].name == o->table) { seen++; if (!turn && x[j].set) had++; else todo++; }
        if (todo && !ru_value(w, x, nx, o, &v)) { ru_say(s, "line %d: %s has no row %d to take a value from", o->line, ru_tables[o->from - 1].name, o->other); *failed += 1; continue; }
        for (int j = 0; todo && j < nx; j++) {
            ru_inst *t = &x[j]; if (t->name != o->table || (!turn && t->set)) continue;
            if (o->all) { for (uint32_t k = 0; k < t->t.rows; k++) { int r = ru_one(w, t, ru_at(&t->t, k), o, v, u); if (r < 0) bad++; else changed += r; } continue; }
            uint64_t row = pt_row(w->m, &t->t, o->row), one = o->what == RU_SET ? 1 : pt_row(w->m, &t->t, (int32_t)v), two = o->what == RU_DIFF ? pt_row(w->m, &t->t, o->other) : 1; if (!row || !one || !two) { none++; continue; }
            int r = o->what == RU_COPY ? ru_copy(w, t, row, one) : o->what == RU_DIFF ? ru_diff(w, t, row, one, two) : ru_one(w, t, row, o, v, u); if (r < 0) bad++; else changed += r;
        }
        if (!seen) ru_say(s, "line %d: the table %s was not found", o->line, name); else if (none && none == seen - had) ru_say(s, "line %d: %s has no row %d%s", o->line, name, o->row, o->what != RU_SET ? ", or not the one to copy" : ""); else none = 0;
        if (bad && o->all) ru_say(s, "line %d: %d rows of %s could not be changed", o->line, bad, name); else if (bad) ru_say(s, "line %d: %s %d %s could not be changed", o->line, name, o->row, o->f ? o->f->name : "copy");
        *failed += !seen || none || bad;
    }
    return changed;
}
// A turn is over: its changes back, last one first, where the game has not changed the value itself since
static int ru_back(const ru_mem *w, ru_inst *x, int nx, ru_undo *u) {
    int n = 0;
    while (u->n) {
        const ru_cell *c = &u->c[--u->n]; uint8_t b[4]; if (pt_rd(w->m, c->at, b, c->n) || memcmp(b, c->now, c->n) || w->write(w->m->ctx, c->at, c->was, c->n)) continue;
        n++; for (int j = 0; j < nx; j++) if (x[j].nmark && x[j].mark == c->at) memcpy(x[j].want, c->was, 4);
    }
    return n;
}
// Whether a table still is as the rules left it: 0 yes, 1 the game's values are there again, 2 the table is not there any more
static int ru_gone(const pt_mem *m, const ru_inst *x) {
    pt_table t; uint8_t b[4]; if (!pt_look(m, x->t.at, &t) || strcmp(t.type, x->t.type) || t.rows != x->t.rows) return 2;
    return x->nmark && (pt_rd(m, x->mark, b, x->nmark) || memcmp(b, x->want, x->nmark));
}

// ---------- What the game has ----------
static int ru_add(char *b, size_t cap, const char *fmt, ...) { size_t k = strlen(b); va_list a; if (k + 1 >= cap) return 0; va_start(a, fmt); int n = vsnprintf(b + k, cap - k, fmt, a); va_end(a); return n >= 0 && (size_t)n < cap - k; }
static double ru_val(const pt_mem *m, uint64_t row, const pt_field *f) { uint8_t b[4] = {0}; (void)pt_rd(m, row + f->at, b, (size_t)pt_width(f->kind)); return pt_get(f, b); }
static const char *ru_num(char *b, size_t n, double v) { snprintf(b, n, v == floor(v) && fabs(v) < 1e15 ? "%.0f" : "%g", v); return b; }   // an ID whole, a rate short
enum { RU_SHORT = 32 };   // a table of up to so many rows is shown row by row
// One row's values: its zeros are not named, nor the rates of 1, which change nothing; its fields that say "none" (-1) come last
static void ru_show_row(const ru_set *s, const pt_mem *m, const ru_inst *x, const char *name, int32_t id, uint64_t row) {
    char b[340], none[340] = "", v[80], z[40]; snprintf(b, sizeof b, "%s %d:", name, id); size_t head = strlen(b);
    for (int f = 0; f < RU_FIELDS; f++) {
        const pt_field *q = &ru_fields[f]; if (!ru_has(x->name, q)) continue;
        size_t nl = strlen(q->name); double y = ru_val(m, row, q); if (!y || (y == 1 && nl > 4 && !strcmp(q->name + nl - 4, "Rate"))) continue; if (y == -1) { ru_add(none, sizeof none, " %s", q->name); continue; }
        snprintf(v, sizeof v, " %s %s", q->name, ru_num(z, sizeof z, y)); if (strlen(b) + strlen(v) + 1 > sizeof b) { ru_say(s, "%s", b); b[head] = 0; } ru_add(b, sizeof b, "%s", v);
    }
    ru_say(s, "%s", b); if (none[0]) ru_say(s, "%s %d: none (-1):%s", name, id, none);
}
static void ru_show_all(const ru_set *s, const pt_mem *m, const ru_inst *x, const char *name) {   // the three values most rows have, of each field (looked for among those of the first 512)
    char b[340], z[40]; const pt_table *t = &x->t; snprintf(b, sizeof b, "%s, %u rows:", name, t->rows); size_t head = strlen(b); double *col = malloc(t->rows * sizeof *col); if (!col) return;
    for (int f = 0; f < RU_FIELDS; f++) {
        const pt_field *q = &ru_fields[f]; char v[160]; double top[3] = {0}; uint32_t many[3] = {0}, left = t->rows; if (!ru_has(x->name, q)) continue;
        for (uint32_t k = 0; k < t->rows; k++) col[k] = ru_val(m, ru_at(t, k), q);
        for (int r = 0; r < 3; r++) for (uint32_t k = 0; k < t->rows && k < 512; k++) {
            uint32_t c = 0; if ((r > 0 && col[k] == top[0]) || (r > 1 && col[k] == top[1])) continue;
            for (uint32_t j = k; j < t->rows; j++) c += col[j] == col[k];
            if (c > many[r]) { many[r] = c; top[r] = col[k]; }
        }
        snprintf(v, sizeof v, " %s", q->name); for (int r = 0; r < 3 && many[r]; r++) { ru_add(v, sizeof v, "%s%s in %u", r ? ", " : " ", ru_num(z, sizeof z, top[r]), many[r]); left -= many[r]; } if (left) ru_add(v, sizeof v, ", others in %u", left); ru_add(v, sizeof v, ";");
        if (strlen(b) + strlen(v) + 1 > sizeof b) { ru_say(s, "%s", b); b[head] = 0; } ru_add(b, sizeof b, "%s", v);
    }
    free(col); ru_say(s, "%s", b);
}
// The lines that ask for values, answered from the tables as they are now
static void ru_show(const ru_set *s, const pt_mem *m, const ru_inst *x, int nx) {
    for (int i = 0; i < s->n; i++) {
        const ru_op *o = &s->op[i]; int of = 0, nr = 0; if (o->what != RU_SHOW && o->what != RU_WHICH) continue;
        for (int j = 0; j < nx; j++) of += x[j].name == o->table;
        if (!of) { ru_say(s, "%s: not found", ru_tables[o->table].name); continue; }
        for (int j = 0; j < nx; j++) {
            const ru_inst *t = &x[j]; char name[80], b[340] = "", z[40]; if (t->name != o->table) continue;
            snprintf(name, sizeof name, of > 1 ? "%s (%d of %d)" : "%s", ru_tables[o->table].name, ++nr, of);
            if (o->what == RU_WHICH) {
                int n = 0; for (uint32_t k = 0; k < t->t.rows; k++) if (ru_val(m, ru_at(&t->t, k), o->f) == o->v && n++ < 24) ru_add(b, sizeof b, " %d", pt_id(m, &t->t, k));
                ru_say(s, "%s with %s %s: %d of %u rows%s%s%s", name, o->f->name, ru_num(z, sizeof z, o->v), n, t->t.rows, n ? ":" : "", b, n > 24 ? " ..." : ""); continue;
            }
            if (!o->all) { uint64_t row = pt_row(m, &t->t, o->row); if (row) ru_show_row(s, m, t, name, o->row, row); else ru_say(s, "%s has no row %d", name, o->row); }
            else if (t->t.rows <= RU_SHORT) for (uint32_t k = 0; k < t->t.rows; k++) ru_show_row(s, m, t, name, pt_id(m, &t->t, k), ru_at(&t->t, k));
            else ru_show_all(s, m, t, name);
        }
    }
}

// ---------- FP that comes back ----------
// What the bar gains between two looks at it: percent of the whole bar a second, none for wait seconds after FP was spent, the parts of a point kept for the next look
typedef struct { double part, since; int32_t last, max; } ru_fp;
static int32_t ru_fp_step(ru_fp *s, double percent, double wait, int32_t cur, int32_t max, double dt) {   // the points to add now
    if (max <= 0 || cur < 0 || cur > max || percent <= 0 || dt <= 0) { s->part = 0; s->last = cur; s->max = max; return 0; }
    if (s->max != max) { s->max = max; s->part = 0; s->since = wait; s->last = cur; }   // another character, or a longer bar
    if (cur < s->last) { s->since = 0; s->part = 0; }
    s->last = cur; s->since += dt;
    if (s->since < wait || cur == max) { if (cur == max) s->part = 0; return 0; }
    s->part += max * percent / 100 * (dt < 0.5 ? dt : 0.5);   // a pause of the whole app gives nothing
    int32_t add = (int32_t)s->part; s->part -= add; if (add > max - cur) add = max - cur;
    s->last = cur + add; return add;
}
