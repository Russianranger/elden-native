// Rules of our own for a game: a text file in a mod's folder (rules.txt) that says which values of the game's rule tables (param_tables.h) change to what, and what the host itself does
// for the player (FP that comes back over time). It names tables, rows and fields and holds nothing of the game's: the values it does not name stay the game's own. Read when the game has
// its tables ready, applied in its memory only, undone and applied again when the file changes. Pure logic: tests/t_rules.c
//   rules 1                      the form of the file; first
//   name = ...                   shown in the log
//   [player]                     what the host does: fp_regen = percent of the whole FP bar a second, fp_regen_wait = seconds without it after FP was spent
//   [Magic 5030]                 a row of a table, by its ID; [BuddyStoneParam *] is every row
//   mp = 18                      a field of that row and its new value; a line's words after # are a note
//   show tables                  before the first [ ]: every rule table the game has, in the log
//   show                         the row's values as the game has them, in the log (before any change); of [table *] the most frequent ones
//   show stateInfo = 373         of [table *]: which rows have this value
//   show pointers                where the game keeps the table's address
#pragma once
#include "param_tables.h"
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>

// The tables a rule can name: the file name the community knows, the type name in the table, the length of a row (another length: a version these places do not fit, left alone), and a
// row only the meant table has where several share a type (-1: no other has it)
typedef struct { const char *name, *type; uint16_t row_size; int32_t has; } ru_table;
static const ru_table ru_tables[] = {
    {"Magic", "MAGIC_PARAM_ST", 0xa8, -1},
    {"SpEffectParam", "SP_EFFECT_PARAM_ST", 0x390, -1},
    {"BuddyParam", "BUDDY_PARAM_ST", 0xa0, -1},
    {"BuddyStoneParam", "BUDDY_STONE_PARAM_ST", 0x40, -1},
    {"GameSystemCommonParam", "GAME_SYSTEM_COMMON_PARAM_ST", 0x400, -1},
    {"EquipParamWeapon", "EQUIP_PARAM_WEAPON_ST", 0x298, -1},
    {"NpcParam", "NPC_PARAM_ST", 0x2e0, -1},
    {"ShopLineupParam", "SHOP_LINEUP_PARAM", 0x34, 100500},
};
enum { RU_TABLES = sizeof ru_tables / sizeof ru_tables[0] };
// The fields a rule can name: only those used so far, a name and its place in the row each. The tables' order is ru_tables'
static const pt_field ru_fields[] = {
    {"Magic", "requirementLuck", 0xe, PT_U8, 0, 0xa8}, {"Magic", "mp", 0x10, PT_S16, 0, 0xa8}, {"Magic", "stamina", 0x12, PT_S16, 0, 0xa8},
    {"Magic", "slotLength", 0x21, PT_U8, 0, 0xa8}, {"Magic", "requirementIntellect", 0x22, PT_U8, 0, 0xa8}, {"Magic", "requirementFaith", 0x23, PT_U8, 0, 0xa8},
    {"Magic", "ezStateBehaviorType", 0x26, PT_U8, 0, 0xa8}, {"Magic", "refType", 0x29, PT_U8, 0, 0xa8}, {"Magic", "castSfxId", 0x34, PT_S32, 0, 0xa8},
    {"Magic", "fireSfxId", 0x38, PT_S32, 0, 0xa8}, {"Magic", "effectSfxId", 0x3c, PT_S32, 0, 0xa8}, {"Magic", "mp_charge", 0x5c, PT_S16, 0, 0xa8},
    {"Magic", "stamina_charge", 0x5e, PT_S16, 0, 0xa8}, {"Magic", "enableRiding", 0x32, PT_BIT, 4, 0xa8}, {"Magic", "consumeLoopMP_forMenu", 0x9e, PT_S16, 0, 0xa8},
    {"Magic", "refCategory1", 0x1e, PT_U8, 0, 0xa8}, {"Magic", "refCategory2", 0x20, PT_U8, 0, 0xa8}, {"Magic", "refCategory3", 0x27, PT_U8, 0, 0xa8},
    {"Magic", "refCategory4", 0x2b, PT_U8, 0, 0xa8}, {"Magic", "refCategory5", 0x49, PT_U8, 0, 0xa8}, {"Magic", "refCategory6", 0x61, PT_U8, 0, 0xa8},
    {"Magic", "refCategory7", 0x64, PT_U8, 0, 0xa8}, {"Magic", "refCategory8", 0x65, PT_U8, 0, 0xa8}, {"Magic", "refCategory9", 0x66, PT_U8, 0, 0xa8},
    {"Magic", "refCategory10", 0x67, PT_U8, 0, 0xa8}, {"Magic", "refId1", 0x68, PT_S32, 0, 0xa8}, {"Magic", "refId2", 0x6c, PT_S32, 0, 0xa8}, {"Magic", "refId3", 0x70, PT_S32, 0, 0xa8},
    {"Magic", "refId4", 0x78, PT_S32, 0, 0xa8}, {"Magic", "refId5", 0x7c, PT_S32, 0, 0xa8}, {"Magic", "refId6", 0x80, PT_S32, 0, 0xa8}, {"Magic", "refId7", 0x84, PT_S32, 0, 0xa8},
    {"Magic", "refId8", 0x88, PT_S32, 0, 0xa8}, {"Magic", "refId9", 0x8c, PT_S32, 0, 0xa8}, {"Magic", "refId10", 0x90, PT_S32, 0, 0xa8}, {"Magic", "consumeType1", 0x94, PT_U8, 0, 0xa8},
    {"Magic", "consumeType2", 0x95, PT_U8, 0, 0xa8}, {"Magic", "consumeType3", 0x96, PT_U8, 0, 0xa8}, {"Magic", "consumeType4", 0x97, PT_U8, 0, 0xa8},
    {"Magic", "consumeType5", 0x98, PT_U8, 0, 0xa8}, {"Magic", "consumeType6", 0x99, PT_U8, 0, 0xa8}, {"Magic", "consumeType7", 0x9a, PT_U8, 0, 0xa8},
    {"Magic", "consumeType8", 0x9b, PT_U8, 0, 0xa8}, {"Magic", "consumeType9", 0x9c, PT_U8, 0, 0xa8}, {"Magic", "consumeType10", 0x9d, PT_U8, 0, 0xa8},
    {"SpEffectParam", "iconId", 0x0, PT_S32, 0, 0x390}, {"SpEffectParam", "conditionHp", 0x4, PT_F32, 0, 0x390}, {"SpEffectParam", "effectEndurance", 0x8, PT_F32, 0, 0x390},
    {"SpEffectParam", "motionInterval", 0xc, PT_F32, 0, 0x390}, {"SpEffectParam", "maxHpRate", 0x10, PT_F32, 0, 0x390}, {"SpEffectParam", "maxMpRate", 0x14, PT_F32, 0, 0x390},
    {"SpEffectParam", "maxStaminaRate", 0x18, PT_F32, 0, 0x390}, {"SpEffectParam", "changeHpRate", 0x9c, PT_F32, 0, 0x390}, {"SpEffectParam", "changeHpPoint", 0xa0, PT_S32, 0, 0x390},
    {"SpEffectParam", "changeMpRate", 0xa4, PT_F32, 0, 0x390}, {"SpEffectParam", "changeMpPoint", 0xa8, PT_S32, 0, 0x390},
    {"SpEffectParam", "replaceSpEffectId", 0x124, PT_S32, 0, 0x390}, {"SpEffectParam", "cycleOccurrenceSpEffectId", 0x128, PT_S32, 0, 0x390},
    {"SpEffectParam", "atkOccurrenceSpEffectId", 0x12c, PT_S32, 0, 0x390}, {"SpEffectParam", "spCategory", 0x13e, PT_U16, 0, 0x390},
    {"SpEffectParam", "stateInfo", 0x156, PT_U16, 0, 0x390}, {"SpEffectParam", "changeTeamType", 0x16d, PT_S8, 0, 0x390}, {"SpEffectParam", "applyIdOnGetSoul", 0x30c, PT_S32, 0, 0x390},
    {"SpEffectParam", "spiritDeathSpEffectId", 0x38c, PT_S32, 0, 0x390}, {"SpEffectParam", "artsConsumptionRate", 0x2e4, PT_F32, 0, 0x390},
    {"SpEffectParam", "magicConsumptionRate", 0x2e8, PT_F32, 0, 0x390}, {"SpEffectParam", "miracleConsumptionRate", 0x2f0, PT_F32, 0, 0x390},
    {"SpEffectParam", "goodsConsumptionRate", 0x384, PT_F32, 0, 0x390}, {"SpEffectParam", "conditionHpRate", 0x1f0, PT_F32, 0, 0x390},
    {"SpEffectParam", "invocationConditionsStateChange1", 0x2b8, PT_U16, 0, 0x390}, {"SpEffectParam", "invocationConditionsStateChange2", 0x2ba, PT_U16, 0, 0x390},
    {"SpEffectParam", "accumuOverFireId", 0x174, PT_S32, 0, 0x390}, {"SpEffectParam", "accumuOverVal", 0x178, PT_S32, 0, 0x390}, {"SpEffectParam", "accumuVal", 0x184, PT_S32, 0, 0x390},
    {"BuddyParam", "triggerSpEffectId", 0x4, PT_S32, 0, 0xa0}, {"BuddyParam", "npcParamId", 0x8, PT_S32, 0, 0xa0}, {"BuddyParam", "npcThinkParamId", 0xc, PT_S32, 0, 0xa0},
    {"BuddyParam", "x_offset", 0x18, PT_F32, 0, 0xa0}, {"BuddyParam", "z_offset", 0x1c, PT_F32, 0, 0xa0}, {"BuddyParam", "y_angle", 0x20, PT_F32, 0, 0xa0},
    {"BuddyParam", "appearOnAroundSekihi", 0x24, PT_U8, 0, 0xa0}, {"BuddyParam", "disablePCTargetShare", 0x25, PT_U8, 0, 0xa0}, {"BuddyParam", "pcFollowType", 0x26, PT_U8, 0, 0xa0},
    {"BuddyParam", "npcPlayerInitParamId", 0x54, PT_S32, 0, 0xa0}, {"BuddyParam", "generateAnimId", 0x58, PT_S32, 0, 0xa0}, {"BuddyParam", "dopingSpEffect_lv0", 0x28, PT_S32, 0, 0xa0},
    {"BuddyParam", "dopingSpEffect_lv1", 0x2c, PT_S32, 0, 0xa0}, {"BuddyParam", "dopingSpEffect_lv2", 0x30, PT_S32, 0, 0xa0},
    {"BuddyParam", "dopingSpEffect_lv3", 0x34, PT_S32, 0, 0xa0}, {"BuddyParam", "dopingSpEffect_lv4", 0x38, PT_S32, 0, 0xa0},
    {"BuddyParam", "dopingSpEffect_lv5", 0x3c, PT_S32, 0, 0xa0}, {"BuddyParam", "dopingSpEffect_lv6", 0x40, PT_S32, 0, 0xa0},
    {"BuddyParam", "dopingSpEffect_lv7", 0x44, PT_S32, 0, 0xa0}, {"BuddyParam", "dopingSpEffect_lv8", 0x48, PT_S32, 0, 0xa0},
    {"BuddyParam", "dopingSpEffect_lv9", 0x4c, PT_S32, 0, 0xa0}, {"BuddyParam", "dopingSpEffect_lv10", 0x50, PT_S32, 0, 0xa0},
    {"BuddyStoneParam", "talkChrEntityId", 0x4, PT_U32, 0, 0x40}, {"BuddyStoneParam", "eliminateTargetEntityId", 0x8, PT_U32, 0, 0x40},
    {"BuddyStoneParam", "summonedEventFlagId", 0xc, PT_U32, 0, 0x40}, {"BuddyStoneParam", "isSpecial", 0x10, PT_BIT, 0, 0x40}, {"BuddyStoneParam", "buddyId", 0x14, PT_S32, 0, 0x40},
    {"BuddyStoneParam", "dopingSpEffectId", 0x18, PT_S32, 0, 0x40}, {"BuddyStoneParam", "activateRange", 0x1c, PT_U16, 0, 0x40},
    {"BuddyStoneParam", "overwriteReturnRange", 0x1e, PT_S16, 0, 0x40}, {"BuddyStoneParam", "overwriteActivateRegionEntityId", 0x20, PT_U32, 0, 0x40},
    {"BuddyStoneParam", "warnRegionEntityId", 0x24, PT_U32, 0, 0x40},
    {"GameSystemCommonParam", "activityOfDeadSpEffect_BulletId", 0x108, PT_S32, 0, 0x400},
    {"GameSystemCommonParam", "activityOfDeadSpEffect_ShootBulletDummypolyId", 0x10c, PT_S32, 0, 0x400},
    {"GameSystemCommonParam", "activityOfDeadSpEffect_DeadFadeOutTime", 0x110, PT_F32, 0, 0x400},
    {"GameSystemCommonParam", "activityOfDeadTargetSearchSpEffect_OnHitSpEffect", 0x12c, PT_S32, 0, 0x400},
    {"GameSystemCommonParam", "activityOfDeadTargetSearchSpEffect_MaxLength", 0x130, PT_F32, 0, 0x400}, {"GameSystemCommonParam", "buddyDisappearDelaySec", 0x198, PT_F32, 0, 0x400},
    {"GameSystemCommonParam", "buddyWarp_TriggerTimeRayBlocked", 0x208, PT_F32, 0, 0x400}, {"GameSystemCommonParam", "buddyWarp_TriggerDistToPlayer", 0x20c, PT_F32, 0, 0x400},
    {"EquipParamWeapon", "properStrength", 0xf2, PT_U8, 0, 0x298}, {"EquipParamWeapon", "properAgility", 0xf3, PT_U8, 0, 0x298},
    {"EquipParamWeapon", "properMagic", 0xf4, PT_U8, 0, 0x298}, {"EquipParamWeapon", "properFaith", 0xf5, PT_U8, 0, 0x298}, {"EquipParamWeapon", "properLuck", 0x195, PT_U8, 0, 0x298},
    {"NpcParam", "hp", 0x24, PT_U32, 0, 0x2e0}, {"NpcParam", "getSoul", 0x2c, PT_U32, 0, 0x2e0}, {"NpcParam", "teamType", 0x133, PT_U8, 0, 0x2e0},
    {"NpcParam", "spEffectID0", 0x4c, PT_S32, 0, 0x2e0}, {"NpcParam", "spEffectID1", 0x50, PT_S32, 0, 0x2e0}, {"NpcParam", "spEffectID2", 0x54, PT_S32, 0, 0x2e0},
    {"NpcParam", "spEffectID3", 0x58, PT_S32, 0, 0x2e0}, {"NpcParam", "spEffectID4", 0x5c, PT_S32, 0, 0x2e0}, {"NpcParam", "spEffectID5", 0x60, PT_S32, 0, 0x2e0},
    {"NpcParam", "spEffectID6", 0x64, PT_S32, 0, 0x2e0}, {"NpcParam", "spEffectID7", 0x68, PT_S32, 0, 0x2e0}, {"NpcParam", "spEffectID8", 0x178, PT_S32, 0, 0x2e0},
    {"NpcParam", "spEffectID9", 0x17c, PT_S32, 0, 0x2e0}, {"NpcParam", "spEffectID10", 0x180, PT_S32, 0, 0x2e0}, {"NpcParam", "spEffectID11", 0x184, PT_S32, 0, 0x2e0},
    {"NpcParam", "spEffectID12", 0x188, PT_S32, 0, 0x2e0}, {"NpcParam", "spEffectID13", 0x18c, PT_S32, 0, 0x2e0}, {"NpcParam", "spEffectID14", 0x190, PT_S32, 0, 0x2e0},
    {"NpcParam", "spEffectID15", 0x194, PT_S32, 0, 0x2e0}, {"NpcParam", "spEffectID16", 0x1e8, PT_S32, 0, 0x2e0}, {"NpcParam", "spEffectID17", 0x1ec, PT_S32, 0, 0x2e0},
    {"NpcParam", "spEffectID18", 0x1f0, PT_S32, 0, 0x2e0}, {"NpcParam", "spEffectID19", 0x1f4, PT_S32, 0, 0x2e0}, {"NpcParam", "spEffectID20", 0x1f8, PT_S32, 0, 0x2e0},
    {"NpcParam", "spEffectID21", 0x1fc, PT_S32, 0, 0x2e0}, {"NpcParam", "spEffectID22", 0x200, PT_S32, 0, 0x2e0}, {"NpcParam", "spEffectID23", 0x204, PT_S32, 0, 0x2e0},
    {"NpcParam", "spEffectID24", 0x208, PT_S32, 0, 0x2e0}, {"NpcParam", "spEffectID25", 0x20c, PT_S32, 0, 0x2e0}, {"NpcParam", "spEffectID26", 0x210, PT_S32, 0, 0x2e0},
    {"NpcParam", "spEffectID27", 0x214, PT_S32, 0, 0x2e0}, {"NpcParam", "spEffectID28", 0x218, PT_S32, 0, 0x2e0}, {"NpcParam", "spEffectID29", 0x21c, PT_S32, 0, 0x2e0},
    {"NpcParam", "spEffectID30", 0x220, PT_S32, 0, 0x2e0}, {"NpcParam", "spEffectID31", 0x224, PT_S32, 0, 0x2e0},
    {"ShopLineupParam", "equipId", 0x0, PT_S32, 0, 0x34}, {"ShopLineupParam", "value", 0x4, PT_S32, 0, 0x34}, {"ShopLineupParam", "mtrlId", 0x8, PT_S32, 0, 0x34},
    {"ShopLineupParam", "eventFlag_forStock", 0xc, PT_U32, 0, 0x34}, {"ShopLineupParam", "eventFlag_forRelease", 0x10, PT_U32, 0, 0x34},
    {"ShopLineupParam", "sellQuantity", 0x14, PT_S16, 0, 0x34}, {"ShopLineupParam", "equipType", 0x17, PT_U8, 0, 0x34}, {"ShopLineupParam", "costType", 0x18, PT_U8, 0, 0x34},
    {"ShopLineupParam", "setNum", 0x1a, PT_U16, 0, 0x34},
};
enum { RU_FIELDS = sizeof ru_fields / sizeof ru_fields[0], RU_OPS = 2048, RU_FILE = 256 << 10 };
static int ru_table_at(const char *name, size_t n) { for (int i = 0; i < RU_TABLES; i++) if (strlen(ru_tables[i].name) == n && !strncmp(ru_tables[i].name, name, n)) return i; return -1; }
static const pt_field *ru_field(int table, const char *name, size_t n) {
    for (int i = 0; i < RU_FIELDS; i++) if (!strcmp(ru_fields[i].table, ru_tables[table].name) && strlen(ru_fields[i].name) == n && !strncmp(ru_fields[i].name, name, n)) return &ru_fields[i];
    return NULL;
}

// ---------- Reading a file ----------
enum { RU_SET, RU_SHOW, RU_WHICH, RU_POINTERS };
typedef struct { uint8_t table, all, what; uint16_t line; int32_t row; const pt_field *f; double v; } ru_op;
typedef struct { ru_op *op; int n, bad, tables; double fp_regen, fp_wait; char name[96]; void (*say)(void *ctx, const char *text); void *ctx; } ru_set;
static void ru_say(const ru_set *s, const char *fmt, ...) { char b[400]; va_list a; if (!s->say) return; va_start(a, fmt); vsnprintf(b, sizeof b, fmt, a); va_end(a); s->say(s->ctx, b); }
static const char *ru_trim(const char *p, const char *e, size_t *n) { while (p < e && (*p == ' ' || *p == '\t')) p++; while (e > p && (e[-1] == ' ' || e[-1] == '\t' || e[-1] == '\r')) e--; *n = (size_t)(e - p); return p; }
static int ru_number(const char *p, size_t n, double *v) { char b[48], *e; if (!n || n >= sizeof b) return 0; memcpy(b, p, n); b[n] = 0; *v = strtod(b, &e); return !*e && isfinite(*v); }
// text: the file, n bytes; op: room for RU_OPS. A line that cannot be understood is said and left out, the others count. 0: not a rules file of this form, nothing taken
static int ru_parse(ru_set *s, const char *text, size_t n) {
    const char *p = text, *end = text + n; int table = -1, player = 0, all = 0, line = 0, form = 0, skip = 0; int32_t row = 0; s->n = s->bad = s->tables = 0; s->fp_regen = s->fp_wait = 0; s->name[0] = 0;
    if (n >= 3 && !memcmp(p, "\xef\xbb\xbf", 3)) p += 3;
    for (const char *nl; p < end; p = nl + 1) {
        nl = memchr(p, '\n', (size_t)(end - p)); if (!nl) nl = end;
        const char *note = memchr(p, '#', (size_t)(nl - p)), *l, *v; size_t k, kv; line++; l = ru_trim(p, note ? note : nl, &k); if (!k) continue;
        if (!form) { double f; if (k > 6 && !memcmp(l, "rules ", 6) && ru_number(ru_trim(l + 6, l + k, &kv), kv, &f) && f == 1) { form = 1; continue; } ru_say(s, "line %d: the file does not start with \"rules 1\"", line); s->bad++; return 0; }
        if (*l == '[') {
            player = 0; table = -1; skip = 1;
            if (l[k - 1] != ']') { ru_say(s, "line %d: no ] at the end", line); s->bad++; continue; }
            l = ru_trim(l + 1, l + k - 1, &k);
            if (k == 6 && !memcmp(l, "player", 6)) { player = 1; skip = 0; continue; }
            const char *sp = memchr(l, ' ', k); double id; int t = ru_table_at(l, sp ? (size_t)(sp - l) : k);
            if (t < 0) { ru_say(s, "line %d: no table called %.*s", line, (int)(sp ? sp - l : (long)k), l); s->bad++; continue; }
            v = sp ? ru_trim(sp, l + k, &kv) : l; if (!sp) kv = 0;
            all = kv == 1 && *v == '*'; if (!all && (!ru_number(v, kv, &id) || id != (double)(int32_t)id)) { ru_say(s, "line %d: which row of %s?", line, ru_tables[t].name); s->bad++; continue; }
            table = t; row = all ? 0 : (int32_t)id; skip = 0; continue;
        }
        if (skip) continue;   // (its table was said already)
        if (!player && table < 0 && k == 11 && !memcmp(l, "show tables", 11)) { s->tables = 1; continue; }
        int what = RU_SET; if (table >= 0 && k >= 4 && !memcmp(l, "show", 4) && (k == 4 || l[4] == ' ')) { l = ru_trim(l + 4, l + k, &k); what = !k ? RU_SHOW : k == 8 && !memcmp(l, "pointers", 8) ? RU_POINTERS : RU_WHICH; }
        const char *eq = memchr(l, '=', k); double x = 0;
        if (what == RU_SHOW || what == RU_POINTERS) { if (s->n < RU_OPS) s->op[s->n++] = (ru_op){(uint8_t)table, (uint8_t)all, (uint8_t)what, (uint16_t)line, row, NULL, 0}; continue; }
        if (!eq) { ru_say(s, "line %d: no = in \"%.*s\"", line, (int)k, l); s->bad++; continue; }
        size_t kn; const char *name = ru_trim(l, eq, &kn); v = ru_trim(eq + 1, l + k, &kv);
        if (!player && table < 0) {
            if (kn == 4 && !memcmp(name, "name", 4)) { snprintf(s->name, sizeof s->name, "%.*s", (int)kv, v); continue; }
            ru_say(s, "line %d: a value before the first [table row]", line); s->bad++; continue;
        }
        if (!ru_number(v, kv, &x)) { ru_say(s, "line %d: \"%.*s\" is not a number", line, (int)kv, v); s->bad++; continue; }
        if (player) {
            if (kn == 8 && !memcmp(name, "fp_regen", 8) && x >= 0 && x <= 100) s->fp_regen = x; else if (kn == 13 && !memcmp(name, "fp_regen_wait", 13) && x >= 0 && x <= 600) s->fp_wait = x;
            else { ru_say(s, "line %d: [player] has no %.*s = %g", line, (int)kn, name, x); s->bad++; }
            continue;
        }
        const pt_field *f = ru_field(table, name, kn); uint8_t b[4] = {0};
        if (!f) { ru_say(s, "line %d: %s has no field %.*s (or none known here yet)", line, ru_tables[table].name, (int)kn, name); s->bad++; continue; }
        if (!pt_put(f, b, x)) { ru_say(s, "line %d: %g does not fit %s", line, x, f->name); s->bad++; continue; }
        if (s->n == RU_OPS) { ru_say(s, "line %d: more than %d values, the rest is left out", line, RU_OPS); s->bad++; break; }
        s->op[s->n++] = (ru_op){(uint8_t)table, (uint8_t)all, (uint8_t)what, (uint16_t)line, row, f, x};
    }
    if (!form) { ru_say(s, "the file is empty"); s->bad++; }
    return form;
}

// ---------- Changing the tables ----------
typedef struct { const pt_mem *m; int (*write)(void *ctx, uint64_t addr, const void *b, size_t n); } ru_mem;   // write: 0 done
static int ru_want(const pt_mem *m, uint64_t row, const ru_op *o, uint8_t *c) {   // the bytes the rule wants there: 1 not yet so, 0 already so, -1 the memory cannot be read
    uint8_t b[4]; size_t n = (size_t)pt_width(o->f->kind); if (pt_rd(m, row + o->f->at, b, n)) return -1;
    memcpy(c, b, n); return !pt_put(o->f, c, o->v) ? -1 : memcmp(b, c, n) != 0;
}
static int ru_one(const ru_mem *w, uint64_t row, const ru_op *o) {   // 1 changed, 0 already so, -1 failed
    uint8_t c[4]; int r = ru_want(w->m, row, o, c); return r <= 0 ? r : w->write(w->m->ctx, row + o->f->at, c, (size_t)pt_width(o->f->kind)) ? -1 : 1;
}
static uint64_t ru_at(const pt_table *t, uint32_t place) { return t->at + t->data + (uint64_t)place * t->row_size; }
// The rules in the tables found (t[i] for ru_tables[i], .at 0: not found): values changed; *failed counts the rules that found no table, no row or no memory, each said with its line.
// Rules that hold already change nothing, so asking again tells whether the game has set something back
static int ru_apply(const ru_set *s, const ru_mem *w, const pt_table *t, int *failed) {
    int changed = 0; *failed = 0;
    for (int i = 0; i < s->n; i++) {
        const ru_op *o = &s->op[i]; const pt_table *x = &t[o->table]; const char *name = ru_tables[o->table].name; int bad = 0; if (o->what != RU_SET) continue;
        if (!x->at) { ru_say(s, "line %d: the table %s was not found", o->line, name); ++*failed; continue; }
        if (o->all) { for (uint32_t k = 0; k < x->rows; k++) { int r = ru_one(w, ru_at(x, k), o); if (r < 0) bad++; else changed += r; } if (bad) { ru_say(s, "line %d: %d rows of %s could not be changed", o->line, bad, name); ++*failed; } continue; }
        uint64_t row = pt_row(w->m, x, o->row); if (!row) { ru_say(s, "line %d: %s has no row %d", o->line, name, o->row); ++*failed; continue; }
        int r = ru_one(w, row, o); if (r < 0) { ru_say(s, "line %d: %s %d %s could not be changed", o->line, name, o->row, o->f->name); ++*failed; } else changed += r;
    }
    return changed;
}

// ---------- What the game has ----------
static int ru_add(char *b, size_t cap, const char *fmt, ...) { size_t k = strlen(b); va_list a; if (k + 1 >= cap) return 0; va_start(a, fmt); int n = vsnprintf(b + k, cap - k, fmt, a); va_end(a); return n >= 0 && (size_t)n < cap - k; }
static double ru_val(const pt_mem *m, uint64_t row, const pt_field *f) { uint8_t b[4] = {0}; (void)pt_rd(m, row + f->at, b, (size_t)pt_width(f->kind)); return pt_get(f, b); }
static const char *ru_num(char *b, size_t n, double v) { snprintf(b, n, v == floor(v) && fabs(v) < 1e15 ? "%.0f" : "%g", v); return b; }   // an ID whole, a rate short
// The lines that ask, answered from the tables as they are now. A row's zeros are not named, its fields that say "none" (-1) come last
static void ru_show(const ru_set *s, const pt_mem *m, const pt_table *t) {
    for (int i = 0; i < s->n; i++) {
        const ru_op *o = &s->op[i]; const pt_table *x = &t[o->table]; const char *name = ru_tables[o->table].name; char b[340], none[340] = "", z[40]; if (o->what != RU_SHOW && o->what != RU_WHICH) continue;
        if (!x->at) { ru_say(s, "%s: not found", name); continue; }
        if (o->what == RU_WHICH) {
            int n = 0; b[0] = 0; for (uint32_t k = 0; k < x->rows; k++) if (ru_val(m, ru_at(x, k), o->f) == o->v && n++ < 24) ru_add(b, sizeof b, " %d", pt_id(m, x, k));
            ru_say(s, "%s with %s %s: %d of %u rows%s%s%s", name, o->f->name, ru_num(z, sizeof z, o->v), n, x->rows, n ? ":" : "", b, n > 24 ? " ..." : ""); continue;
        }
        uint64_t row = o->all ? 0 : pt_row(m, x, o->row); if (!o->all && !row) { ru_say(s, "%s has no row %d", name, o->row); continue; }
        snprintf(b, sizeof b, o->all ? "%s, %u rows:" : "%s %d:", name, o->all ? (int)x->rows : o->row); size_t head = strlen(b);
        for (int f = 0; f < RU_FIELDS; f++) {
            const pt_field *q = &ru_fields[f]; char v[120] = ""; if (strcmp(q->table, name)) continue;
            if (!o->all) { double y = ru_val(m, row, q); if (!y) continue; if (y == -1) { ru_add(none, sizeof none, " %s", q->name); continue; } snprintf(v, sizeof v, " %s %s", q->name, ru_num(z, sizeof z, y)); }
            else {   // the three values most rows have (looked for among those of the first 512)
                double top[3] = {0}, *col = malloc(x->rows * sizeof *col); uint32_t many[3] = {0}, left = x->rows; if (!col) return;
                for (uint32_t k = 0; k < x->rows; k++) col[k] = ru_val(m, ru_at(x, k), q);
                for (int r = 0; r < 3; r++) for (uint32_t k = 0; k < x->rows && k < 512; k++) {
                    uint32_t c = 0; if ((r > 0 && col[k] == top[0]) || (r > 1 && col[k] == top[1])) continue;
                    for (uint32_t j = k; j < x->rows; j++) c += col[j] == col[k];
                    if (c > many[r]) { many[r] = c; top[r] = col[k]; }
                }
                free(col); snprintf(v, sizeof v, " %s", q->name); for (int r = 0; r < 3 && many[r]; r++) { ru_add(v, sizeof v, "%s%s in %u", r ? ", " : " ", ru_num(z, sizeof z, top[r]), many[r]); left -= many[r]; } if (left) ru_add(v, sizeof v, ", others in %u", left); ru_add(v, sizeof v, ";");
            }
            if (strlen(b) + strlen(v) + 1 > sizeof b) { ru_say(s, "%s", b); b[head] = 0; }
            ru_add(b, sizeof b, "%s", v);
        }
        ru_say(s, "%s", b); if (none[0]) ru_say(s, "%s %d: none (-1):%s", name, o->row, none);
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
