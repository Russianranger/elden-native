// Rules of our own for a game: a text file in a mod's folder (rules.txt) that says which values of the game's rule tables (param_tables.h) change to what, what the host itself does for
// the player (FP that comes back over time), and what the log should tell about the game while it runs. It names tables, rows and fields and holds nothing of the game's: the values it
// does not name stay the game's own. Read when the game has its tables ready, applied in its memory only. Pure logic: tests/t_rules.c
//   rules 1                      the form of the file; first
//   name = ...                   shown in the log
//   [player]                     what the host does: fp_regen = percent of the whole FP bar a second, fp_regen_wait = seconds without it after FP was spent
//   [Magic 5030]                 a row of a table, by its ID; [BuddyStoneParam *] is every row. A table the game has once for each console is named once and meant with all its copies
//   copy = 5000                  the whole of another row over this one, as that one is now; the lines below then change it
//   mp = 18                      a field of that row and its new value; a line's words after # are a note
//   drawDist *= 0.8              the game's value times this one
// Asking the log, which changes nothing:
//   show tables                  before the first [ ], as the next four: every rule table the game has
//   show quality                 what the game's own picture settings mean, level by level
//   show code 0x1834a58          the piece of the game's code around this place of main
//   show calls 373               where that code hands this number to something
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
#include "param_tables.h"
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>

// The tables a rule can name: the file name the community knows, the type name in the table, the length of a row (another length: a version these places do not fit, left alone), a row
// only the meant table has where several share a type (-1: no other has it), and whether every table of the type is meant
typedef struct { const char *name, *type; uint16_t row_size; int32_t has; uint8_t every; } ru_table;
static const ru_table ru_tables[] = {
    {"Magic", "MAGIC_PARAM_ST", 0xa8, -1, 0},
    {"SpEffectParam", "SP_EFFECT_PARAM_ST", 0x390, -1, 0},
    {"BuddyParam", "BUDDY_PARAM_ST", 0xa0, -1, 0},
    {"BuddyStoneParam", "BUDDY_STONE_PARAM_ST", 0x40, -1, 0},
    {"GameSystemCommonParam", "GAME_SYSTEM_COMMON_PARAM_ST", 0x400, -1, 0},
    {"EquipParamWeapon", "EQUIP_PARAM_WEAPON_ST", 0x298, -1, 0},
    {"NpcParam", "NPC_PARAM_ST", 0x2e0, -1, 0},
    {"ShopLineupParam", "SHOP_LINEUP_PARAM", 0x34, 100500, 0},
    {"EquipParamGoods", "EQUIP_PARAM_GOODS_ST", 0xb0, -1, 0},
    {"LoadBalancerParam", "LOAD_BALANCER_PARAM_ST", 0x50, -1, 0},
    {"LoadBalancerDrawDistScaleParam", "LOAD_BALANCER_DRAW_DIST_SCALE_PARAM_ST", 0x80, -1, 1},
    {"LoadBalancerNewDrawDistScaleParam", "LOAD_BALANCER_NEW_DRAW_DIST_SCALE_PARAM_ST", 0x30, -1, 1},
    {"GrassTypeParam", "GRASS_TYPE_PARAM_ST", 0x114, -1, 1},
    {"GrassLodRangeParam", "GRASS_LOD_RANGE_PARAM_ST", 0x18, -1, 0},
    {"PartsDrawParam", "PARTS_DRAW_PARAM_ST", 0x90, -1, 0},
};
enum { RU_TABLES = sizeof ru_tables / sizeof ru_tables[0] };
// The fields a rule can name: only those used so far, a name and its place in the row each. The tables' order is ru_tables'
static const pt_field ru_fields[] = {
    {"Magic", "requirementLuck", 0xe, PT_U8, 0, 0xa8}, {"Magic", "mp", 0x10, PT_S16, 0, 0xa8}, {"Magic", "stamina", 0x12, PT_S16, 0, 0xa8}, {"Magic", "slotLength", 0x21, PT_U8, 0, 0xa8},
    {"Magic", "requirementIntellect", 0x22, PT_U8, 0, 0xa8}, {"Magic", "requirementFaith", 0x23, PT_U8, 0, 0xa8}, {"Magic", "ezStateBehaviorType", 0x26, PT_U8, 0, 0xa8},
    {"Magic", "refType", 0x29, PT_U8, 0, 0xa8}, {"Magic", "castSfxId", 0x34, PT_S32, 0, 0xa8}, {"Magic", "fireSfxId", 0x38, PT_S32, 0, 0xa8}, {"Magic", "effectSfxId", 0x3c, PT_S32, 0, 0xa8},
    {"Magic", "mp_charge", 0x5c, PT_S16, 0, 0xa8}, {"Magic", "stamina_charge", 0x5e, PT_S16, 0, 0xa8}, {"Magic", "enableRiding", 0x32, PT_BIT, 4, 0xa8},
    {"Magic", "consumeLoopMP_forMenu", 0x9e, PT_S16, 0, 0xa8}, {"Magic", "refCategory1", 0x1e, PT_U8, 0, 0xa8}, {"Magic", "refCategory2", 0x20, PT_U8, 0, 0xa8},
    {"Magic", "refCategory3", 0x27, PT_U8, 0, 0xa8}, {"Magic", "refCategory4", 0x2b, PT_U8, 0, 0xa8}, {"Magic", "refCategory5", 0x49, PT_U8, 0, 0xa8}, {"Magic", "refCategory6", 0x61, PT_U8, 0, 0xa8},
    {"Magic", "refCategory7", 0x64, PT_U8, 0, 0xa8}, {"Magic", "refCategory8", 0x65, PT_U8, 0, 0xa8}, {"Magic", "refCategory9", 0x66, PT_U8, 0, 0xa8}, {"Magic", "refCategory10", 0x67, PT_U8, 0, 0xa8},
    {"Magic", "refId1", 0x68, PT_S32, 0, 0xa8}, {"Magic", "refId2", 0x6c, PT_S32, 0, 0xa8}, {"Magic", "refId3", 0x70, PT_S32, 0, 0xa8}, {"Magic", "refId4", 0x78, PT_S32, 0, 0xa8},
    {"Magic", "refId5", 0x7c, PT_S32, 0, 0xa8}, {"Magic", "refId6", 0x80, PT_S32, 0, 0xa8}, {"Magic", "refId7", 0x84, PT_S32, 0, 0xa8}, {"Magic", "refId8", 0x88, PT_S32, 0, 0xa8},
    {"Magic", "refId9", 0x8c, PT_S32, 0, 0xa8}, {"Magic", "refId10", 0x90, PT_S32, 0, 0xa8}, {"Magic", "consumeType1", 0x94, PT_U8, 0, 0xa8}, {"Magic", "consumeType2", 0x95, PT_U8, 0, 0xa8},
    {"Magic", "consumeType3", 0x96, PT_U8, 0, 0xa8}, {"Magic", "consumeType4", 0x97, PT_U8, 0, 0xa8}, {"Magic", "consumeType5", 0x98, PT_U8, 0, 0xa8}, {"Magic", "consumeType6", 0x99, PT_U8, 0, 0xa8},
    {"Magic", "consumeType7", 0x9a, PT_U8, 0, 0xa8}, {"Magic", "consumeType8", 0x9b, PT_U8, 0, 0xa8}, {"Magic", "consumeType9", 0x9c, PT_U8, 0, 0xa8}, {"Magic", "consumeType10", 0x9d, PT_U8, 0, 0xa8},
    {"SpEffectParam", "iconId", 0x0, PT_S32, 0, 0x390}, {"SpEffectParam", "conditionHp", 0x4, PT_F32, 0, 0x390}, {"SpEffectParam", "effectEndurance", 0x8, PT_F32, 0, 0x390},
    {"SpEffectParam", "motionInterval", 0xc, PT_F32, 0, 0x390}, {"SpEffectParam", "maxHpRate", 0x10, PT_F32, 0, 0x390}, {"SpEffectParam", "maxMpRate", 0x14, PT_F32, 0, 0x390},
    {"SpEffectParam", "maxStaminaRate", 0x18, PT_F32, 0, 0x390}, {"SpEffectParam", "changeHpRate", 0x9c, PT_F32, 0, 0x390}, {"SpEffectParam", "changeHpPoint", 0xa0, PT_S32, 0, 0x390},
    {"SpEffectParam", "changeMpRate", 0xa4, PT_F32, 0, 0x390}, {"SpEffectParam", "changeMpPoint", 0xa8, PT_S32, 0, 0x390}, {"SpEffectParam", "replaceSpEffectId", 0x124, PT_S32, 0, 0x390},
    {"SpEffectParam", "cycleOccurrenceSpEffectId", 0x128, PT_S32, 0, 0x390}, {"SpEffectParam", "atkOccurrenceSpEffectId", 0x12c, PT_S32, 0, 0x390},
    {"SpEffectParam", "spCategory", 0x13e, PT_U16, 0, 0x390}, {"SpEffectParam", "stateInfo", 0x156, PT_U16, 0, 0x390}, {"SpEffectParam", "changeTeamType", 0x16d, PT_S8, 0, 0x390},
    {"SpEffectParam", "applyIdOnGetSoul", 0x30c, PT_S32, 0, 0x390}, {"SpEffectParam", "spiritDeathSpEffectId", 0x38c, PT_S32, 0, 0x390},
    {"SpEffectParam", "artsConsumptionRate", 0x2e4, PT_F32, 0, 0x390}, {"SpEffectParam", "magicConsumptionRate", 0x2e8, PT_F32, 0, 0x390},
    {"SpEffectParam", "miracleConsumptionRate", 0x2f0, PT_F32, 0, 0x390}, {"SpEffectParam", "goodsConsumptionRate", 0x384, PT_F32, 0, 0x390},
    {"SpEffectParam", "conditionHpRate", 0x1f0, PT_F32, 0, 0x390}, {"SpEffectParam", "invocationConditionsStateChange1", 0x2b8, PT_U16, 0, 0x390},
    {"SpEffectParam", "invocationConditionsStateChange2", 0x2ba, PT_U16, 0, 0x390}, {"SpEffectParam", "vfxId", 0x170, PT_S32, 0, 0x390}, {"SpEffectParam", "saveCategory", 0x141, PT_S8, 0, 0x390},
    {"SpEffectParam", "accumuOverFireId", 0x174, PT_S32, 0, 0x390}, {"SpEffectParam", "accumuOverVal", 0x178, PT_S32, 0, 0x390}, {"SpEffectParam", "accumuVal", 0x184, PT_S32, 0, 0x390},
    {"BuddyParam", "triggerSpEffectId", 0x4, PT_S32, 0, 0xa0}, {"BuddyParam", "npcParamId", 0x8, PT_S32, 0, 0xa0}, {"BuddyParam", "npcThinkParamId", 0xc, PT_S32, 0, 0xa0},
    {"BuddyParam", "x_offset", 0x18, PT_F32, 0, 0xa0}, {"BuddyParam", "z_offset", 0x1c, PT_F32, 0, 0xa0}, {"BuddyParam", "y_angle", 0x20, PT_F32, 0, 0xa0},
    {"BuddyParam", "appearOnAroundSekihi", 0x24, PT_U8, 0, 0xa0}, {"BuddyParam", "disablePCTargetShare", 0x25, PT_U8, 0, 0xa0}, {"BuddyParam", "pcFollowType", 0x26, PT_U8, 0, 0xa0},
    {"BuddyParam", "npcPlayerInitParamId", 0x54, PT_S32, 0, 0xa0}, {"BuddyParam", "generateAnimId", 0x58, PT_S32, 0, 0xa0}, {"BuddyParam", "dopingSpEffect_lv0", 0x28, PT_S32, 0, 0xa0},
    {"BuddyParam", "dopingSpEffect_lv1", 0x2c, PT_S32, 0, 0xa0}, {"BuddyParam", "dopingSpEffect_lv2", 0x30, PT_S32, 0, 0xa0}, {"BuddyParam", "dopingSpEffect_lv3", 0x34, PT_S32, 0, 0xa0},
    {"BuddyParam", "dopingSpEffect_lv4", 0x38, PT_S32, 0, 0xa0}, {"BuddyParam", "dopingSpEffect_lv5", 0x3c, PT_S32, 0, 0xa0}, {"BuddyParam", "dopingSpEffect_lv6", 0x40, PT_S32, 0, 0xa0},
    {"BuddyParam", "dopingSpEffect_lv7", 0x44, PT_S32, 0, 0xa0}, {"BuddyParam", "dopingSpEffect_lv8", 0x48, PT_S32, 0, 0xa0}, {"BuddyParam", "dopingSpEffect_lv9", 0x4c, PT_S32, 0, 0xa0},
    {"BuddyParam", "dopingSpEffect_lv10", 0x50, PT_S32, 0, 0xa0},
    {"BuddyStoneParam", "talkChrEntityId", 0x4, PT_U32, 0, 0x40}, {"BuddyStoneParam", "eliminateTargetEntityId", 0x8, PT_U32, 0, 0x40},
    {"BuddyStoneParam", "summonedEventFlagId", 0xc, PT_U32, 0, 0x40}, {"BuddyStoneParam", "isSpecial", 0x10, PT_BIT, 0, 0x40}, {"BuddyStoneParam", "buddyId", 0x14, PT_S32, 0, 0x40},
    {"BuddyStoneParam", "dopingSpEffectId", 0x18, PT_S32, 0, 0x40}, {"BuddyStoneParam", "activateRange", 0x1c, PT_U16, 0, 0x40}, {"BuddyStoneParam", "overwriteReturnRange", 0x1e, PT_S16, 0, 0x40},
    {"BuddyStoneParam", "overwriteActivateRegionEntityId", 0x20, PT_U32, 0, 0x40}, {"BuddyStoneParam", "warnRegionEntityId", 0x24, PT_U32, 0, 0x40},
    {"GameSystemCommonParam", "activityOfDeadSpEffect_BulletId", 0x108, PT_S32, 0, 0x400}, {"GameSystemCommonParam", "activityOfDeadSpEffect_ShootBulletDummypolyId", 0x10c, PT_S32, 0, 0x400},
    {"GameSystemCommonParam", "activityOfDeadSpEffect_DeadFadeOutTime", 0x110, PT_F32, 0, 0x400},
    {"GameSystemCommonParam", "activityOfDeadTargetSearchSpEffect_OnHitSpEffect", 0x12c, PT_S32, 0, 0x400},
    {"GameSystemCommonParam", "activityOfDeadTargetSearchSpEffect_MaxLength", 0x130, PT_F32, 0, 0x400}, {"GameSystemCommonParam", "buddyDisappearDelaySec", 0x198, PT_F32, 0, 0x400},
    {"GameSystemCommonParam", "buddyWarp_TriggerTimeRayBlocked", 0x208, PT_F32, 0, 0x400}, {"GameSystemCommonParam", "buddyWarp_TriggerDistToPlayer", 0x20c, PT_F32, 0, 0x400},
    {"EquipParamWeapon", "properStrength", 0xf2, PT_U8, 0, 0x298}, {"EquipParamWeapon", "properAgility", 0xf3, PT_U8, 0, 0x298}, {"EquipParamWeapon", "properMagic", 0xf4, PT_U8, 0, 0x298},
    {"EquipParamWeapon", "properFaith", 0xf5, PT_U8, 0, 0x298}, {"EquipParamWeapon", "properLuck", 0x195, PT_U8, 0, 0x298}, {"EquipParamWeapon", "residentSpEffectId", 0x50, PT_S32, 0, 0x298},
    {"EquipParamWeapon", "residentSpEffectId1", 0x54, PT_S32, 0, 0x298}, {"EquipParamWeapon", "residentSpEffectId2", 0x58, PT_S32, 0, 0x298},
    {"NpcParam", "hp", 0x24, PT_U32, 0, 0x2e0}, {"NpcParam", "getSoul", 0x2c, PT_U32, 0, 0x2e0}, {"NpcParam", "teamType", 0x133, PT_U8, 0, 0x2e0}, {"NpcParam", "spEffectID0", 0x4c, PT_S32, 0, 0x2e0},
    {"NpcParam", "spEffectID1", 0x50, PT_S32, 0, 0x2e0}, {"NpcParam", "spEffectID2", 0x54, PT_S32, 0, 0x2e0}, {"NpcParam", "spEffectID3", 0x58, PT_S32, 0, 0x2e0},
    {"NpcParam", "spEffectID4", 0x5c, PT_S32, 0, 0x2e0}, {"NpcParam", "spEffectID5", 0x60, PT_S32, 0, 0x2e0}, {"NpcParam", "spEffectID6", 0x64, PT_S32, 0, 0x2e0},
    {"NpcParam", "spEffectID7", 0x68, PT_S32, 0, 0x2e0}, {"NpcParam", "spEffectID8", 0x178, PT_S32, 0, 0x2e0}, {"NpcParam", "spEffectID9", 0x17c, PT_S32, 0, 0x2e0},
    {"NpcParam", "spEffectID10", 0x180, PT_S32, 0, 0x2e0}, {"NpcParam", "spEffectID11", 0x184, PT_S32, 0, 0x2e0}, {"NpcParam", "spEffectID12", 0x188, PT_S32, 0, 0x2e0},
    {"NpcParam", "spEffectID13", 0x18c, PT_S32, 0, 0x2e0}, {"NpcParam", "spEffectID14", 0x190, PT_S32, 0, 0x2e0}, {"NpcParam", "spEffectID15", 0x194, PT_S32, 0, 0x2e0},
    {"NpcParam", "spEffectID16", 0x1e8, PT_S32, 0, 0x2e0}, {"NpcParam", "spEffectID17", 0x1ec, PT_S32, 0, 0x2e0}, {"NpcParam", "spEffectID18", 0x1f0, PT_S32, 0, 0x2e0},
    {"NpcParam", "spEffectID19", 0x1f4, PT_S32, 0, 0x2e0}, {"NpcParam", "spEffectID20", 0x1f8, PT_S32, 0, 0x2e0}, {"NpcParam", "spEffectID21", 0x1fc, PT_S32, 0, 0x2e0},
    {"NpcParam", "spEffectID22", 0x200, PT_S32, 0, 0x2e0}, {"NpcParam", "spEffectID23", 0x204, PT_S32, 0, 0x2e0}, {"NpcParam", "spEffectID24", 0x208, PT_S32, 0, 0x2e0},
    {"NpcParam", "spEffectID25", 0x20c, PT_S32, 0, 0x2e0}, {"NpcParam", "spEffectID26", 0x210, PT_S32, 0, 0x2e0}, {"NpcParam", "spEffectID27", 0x214, PT_S32, 0, 0x2e0},
    {"NpcParam", "spEffectID28", 0x218, PT_S32, 0, 0x2e0}, {"NpcParam", "spEffectID29", 0x21c, PT_S32, 0, 0x2e0}, {"NpcParam", "spEffectID30", 0x220, PT_S32, 0, 0x2e0},
    {"NpcParam", "spEffectID31", 0x224, PT_S32, 0, 0x2e0},
    {"ShopLineupParam", "equipId", 0x0, PT_S32, 0, 0x34}, {"ShopLineupParam", "value", 0x4, PT_S32, 0, 0x34}, {"ShopLineupParam", "mtrlId", 0x8, PT_S32, 0, 0x34},
    {"ShopLineupParam", "eventFlag_forStock", 0xc, PT_U32, 0, 0x34}, {"ShopLineupParam", "eventFlag_forRelease", 0x10, PT_U32, 0, 0x34}, {"ShopLineupParam", "sellQuantity", 0x14, PT_S16, 0, 0x34},
    {"ShopLineupParam", "equipType", 0x17, PT_U8, 0, 0x34}, {"ShopLineupParam", "costType", 0x18, PT_U8, 0, 0x34}, {"ShopLineupParam", "setNum", 0x1a, PT_U16, 0, 0x34},
    {"EquipParamGoods", "refId_default", 0x4, PT_S32, 0, 0xb0}, {"EquipParamGoods", "goodsType", 0x3e, PT_U8, 0, 0xb0}, {"EquipParamGoods", "refCategory", 0x3f, PT_U8, 0, 0xb0},
    {"EquipParamGoods", "goodsUseAnim", 0x42, PT_U8, 0, 0xb0}, {"EquipParamGoods", "opmeMenuType", 0x43, PT_U8, 0, 0xb0}, {"EquipParamGoods", "useEnableSpEffectType", 0x2c, PT_U16, 0, 0xb0},
    {"EquipParamGoods", "useLimitCategory", 0x44, PT_U8, 0, 0xb0}, {"EquipParamGoods", "useLimitSummonBuddy", 0x79, PT_U8, 0, 0xb0}, {"EquipParamGoods", "useLimitSpEffectType", 0x7a, PT_U16, 0, 0xb0},
    {"EquipParamGoods", "consumeMP", 0x80, PT_S16, 0, 0xb0}, {"EquipParamGoods", "consumeHP", 0x82, PT_S16, 0, 0xb0}, {"EquipParamGoods", "isConsume", 0x48, PT_BIT, 7, 0xb0},
    {"EquipParamGoods", "isOnlyOne", 0x49, PT_BIT, 2, 0xb0}, {"EquipParamGoods", "maxNum", 0x3a, PT_S16, 0, 0xb0},
    {"LoadBalancerParam", "lowerFpsThreshold", 0x0, PT_F32, 0, 0x50}, {"LoadBalancerParam", "upperFpsThreshold", 0x4, PT_F32, 0, 0x50},
    {"LoadBalancerParam", "lowerFpsContinousCount", 0x8, PT_U32, 0, 0x50}, {"LoadBalancerParam", "upperFpsContinousCount", 0xc, PT_U32, 0, 0x50},
    {"LoadBalancerParam", "downAfterChangeSleep", 0x10, PT_U32, 0, 0x50}, {"LoadBalancerParam", "upAfterChangeSleep", 0x14, PT_U32, 0, 0x50},
    {"LoadBalancerParam", "postProcessLightShaft", 0x18, PT_U8, 0, 0x50}, {"LoadBalancerParam", "postProcessBloom", 0x19, PT_U8, 0, 0x50},
    {"LoadBalancerParam", "postProcessGlow", 0x1a, PT_U8, 0, 0x50}, {"LoadBalancerParam", "postProcessAA", 0x1b, PT_U8, 0, 0x50}, {"LoadBalancerParam", "postProcessSSAO", 0x1c, PT_U8, 0, 0x50},
    {"LoadBalancerParam", "postProcessDOF", 0x1d, PT_U8, 0, 0x50}, {"LoadBalancerParam", "postProcessMotionBlur", 0x1e, PT_U8, 0, 0x50},
    {"LoadBalancerParam", "postProcessMotionBlurIteration", 0x1f, PT_U8, 0, 0x50}, {"LoadBalancerParam", "shadowBlur", 0x21, PT_U8, 0, 0x50},
    {"LoadBalancerParam", "sfxParticleHalf", 0x22, PT_U8, 0, 0x50}, {"LoadBalancerParam", "sfxReflection", 0x23, PT_U8, 0, 0x50}, {"LoadBalancerParam", "sfxWaterInteraction", 0x24, PT_U8, 0, 0x50},
    {"LoadBalancerParam", "sfxGlow", 0x25, PT_U8, 0, 0x50}, {"LoadBalancerParam", "sfxDistortion", 0x26, PT_U8, 0, 0x50}, {"LoadBalancerParam", "sftSoftSprite", 0x27, PT_U8, 0, 0x50},
    {"LoadBalancerParam", "sfxLightShaft", 0x28, PT_U8, 0, 0x50}, {"LoadBalancerParam", "sfxScaleRenderDistanceScale", 0x29, PT_U8, 0, 0x50},
    {"LoadBalancerParam", "dynamicResolution", 0x2a, PT_U8, 0, 0x50}, {"LoadBalancerParam", "shadowCascade0ResolutionHalf", 0x2b, PT_U8, 0, 0x50},
    {"LoadBalancerParam", "shadowCascade1ResolutionHalf", 0x2c, PT_U8, 0, 0x50}, {"LoadBalancerParam", "chrWetDisablePlayer", 0x2d, PT_U8, 0, 0x50},
    {"LoadBalancerParam", "chrWetDisableRemotePlayer", 0x2e, PT_U8, 0, 0x50}, {"LoadBalancerParam", "chrWetDisableEnemy", 0x2f, PT_U8, 0, 0x50},
    {"LoadBalancerParam", "dynamicResolutionPercentageMin", 0x30, PT_U8, 0, 0x50}, {"LoadBalancerParam", "dynamicResolutionPercentageMax", 0x31, PT_U8, 0, 0x50},
    {"LoadBalancerDrawDistScaleParam", "Lv00", 0x0, PT_F32, 0, 0x80}, {"LoadBalancerDrawDistScaleParam", "Lv01", 0x4, PT_F32, 0, 0x80},
    {"LoadBalancerDrawDistScaleParam", "Lv02", 0x8, PT_F32, 0, 0x80}, {"LoadBalancerDrawDistScaleParam", "Lv03", 0xc, PT_F32, 0, 0x80},
    {"LoadBalancerDrawDistScaleParam", "Lv04", 0x10, PT_F32, 0, 0x80}, {"LoadBalancerDrawDistScaleParam", "Lv05", 0x14, PT_F32, 0, 0x80},
    {"LoadBalancerDrawDistScaleParam", "Lv06", 0x18, PT_F32, 0, 0x80}, {"LoadBalancerDrawDistScaleParam", "Lv07", 0x1c, PT_F32, 0, 0x80},
    {"LoadBalancerDrawDistScaleParam", "Lv08", 0x20, PT_F32, 0, 0x80}, {"LoadBalancerDrawDistScaleParam", "Lv09", 0x24, PT_F32, 0, 0x80},
    {"LoadBalancerDrawDistScaleParam", "Lv10", 0x28, PT_F32, 0, 0x80}, {"LoadBalancerDrawDistScaleParam", "Lv11", 0x2c, PT_F32, 0, 0x80},
    {"LoadBalancerDrawDistScaleParam", "Lv12", 0x30, PT_F32, 0, 0x80}, {"LoadBalancerDrawDistScaleParam", "Lv13", 0x34, PT_F32, 0, 0x80},
    {"LoadBalancerDrawDistScaleParam", "Lv14", 0x38, PT_F32, 0, 0x80}, {"LoadBalancerDrawDistScaleParam", "Lv15", 0x3c, PT_F32, 0, 0x80},
    {"LoadBalancerDrawDistScaleParam", "Lv16", 0x40, PT_F32, 0, 0x80}, {"LoadBalancerDrawDistScaleParam", "Lv17", 0x44, PT_F32, 0, 0x80},
    {"LoadBalancerDrawDistScaleParam", "Lv18", 0x48, PT_F32, 0, 0x80}, {"LoadBalancerDrawDistScaleParam", "Lv19", 0x4c, PT_F32, 0, 0x80},
    {"LoadBalancerDrawDistScaleParam", "Lv20", 0x50, PT_F32, 0, 0x80},
    {"LoadBalancerNewDrawDistScaleParam", "DrawDist_LvBegin", 0x0, PT_U8, 0, 0x30}, {"LoadBalancerNewDrawDistScaleParam", "DrawDist_LvEnd", 0x1, PT_U8, 0, 0x30},
    {"LoadBalancerNewDrawDistScaleParam", "DrawDist_ScaleBegin", 0x4, PT_F32, 0, 0x30}, {"LoadBalancerNewDrawDistScaleParam", "DrawDist_ScaleEnd", 0x8, PT_F32, 0, 0x30},
    {"LoadBalancerNewDrawDistScaleParam", "ShadwDrawDist_LvBegin", 0xc, PT_U8, 0, 0x30}, {"LoadBalancerNewDrawDistScaleParam", "ShadwDrawDist_LvEnd", 0xd, PT_U8, 0, 0x30},
    {"LoadBalancerNewDrawDistScaleParam", "ShadwDrawDist_ScaleBegin", 0x10, PT_F32, 0, 0x30}, {"LoadBalancerNewDrawDistScaleParam", "ShadwDrawDist_ScaleEnd", 0x14, PT_F32, 0, 0x30},
    {"GrassTypeParam", "lodRange", 0x0, PT_U16, 0, 0x114}, {"GrassTypeParam", "lod0ClusterType", 0x2, PT_U8, 0, 0x114}, {"GrassTypeParam", "lod1ClusterType", 0x3, PT_U8, 0, 0x114},
    {"GrassTypeParam", "lod2ClusterType", 0x4, PT_U8, 0, 0x114}, {"GrassTypeParam", "baseDensity", 0x8, PT_F32, 0, 0x114}, {"GrassTypeParam", "castShadow", 0xc0, PT_U8, 0, 0x114},
    {"GrassTypeParam", "spacing", 0xcc, PT_F32, 0, 0x114},
    {"GrassLodRangeParam", "LOD0_range", 0x0, PT_F32, 0, 0x18}, {"GrassLodRangeParam", "LOD0_play", 0x4, PT_F32, 0, 0x18}, {"GrassLodRangeParam", "LOD1_range", 0x8, PT_F32, 0, 0x18},
    {"GrassLodRangeParam", "LOD1_play", 0xc, PT_F32, 0, 0x18}, {"GrassLodRangeParam", "LOD2_range", 0x10, PT_F32, 0, 0x18}, {"GrassLodRangeParam", "LOD2_play", 0x14, PT_F32, 0, 0x18},
    {"PartsDrawParam", "lv01_BorderDist", 0x0, PT_F32, 0, 0x90}, {"PartsDrawParam", "lv12_BorderDist", 0x8, PT_F32, 0, 0x90}, {"PartsDrawParam", "lv23_BorderDist", 0x10, PT_F32, 0, 0x90},
    {"PartsDrawParam", "lv34_BorderDist", 0x18, PT_F32, 0, 0x90}, {"PartsDrawParam", "lv45_BorderDist", 0x20, PT_F32, 0, 0x90}, {"PartsDrawParam", "tex_lv01_BorderDist", 0x28, PT_F32, 0, 0x90},
    {"PartsDrawParam", "drawDist", 0x34, PT_F32, 0, 0x90}, {"PartsDrawParam", "drawFadeRange", 0x38, PT_F32, 0, 0x90}, {"PartsDrawParam", "shadowDrawDist", 0x3c, PT_F32, 0, 0x90},
    {"PartsDrawParam", "shadowFadeRange", 0x40, PT_F32, 0, 0x90}, {"PartsDrawParam", "isDirLightShadowSrc", 0x49, PT_S8, 0, 0x90}, {"PartsDrawParam", "shadowDrawLodOffset", 0x51, PT_S8, 0, 0x90},
    {"PartsDrawParam", "lodType", 0x50, PT_U8, 0, 0x90}, {"PartsDrawParam", "LBDrawDistScaleParamID", 0x6d, PT_U8, 0, 0x90},
};
enum { RU_FIELDS = sizeof ru_fields / sizeof ru_fields[0], RU_OPS = 2048, RU_FILE = 256 << 10, RU_ASKS = 64, RU_TURNS = 40, RU_SWITCHES = 4, RU_CHAIN = 7, RU_LEVELS = 13 };
// The game's picture settings, in the order it keeps them (hle_fpslock.c dm_er_quality)
static const char *const ru_quality[RU_LEVELS] = {"textures", "antialiasing", "ssao", "dof", "blur", "shadows", "lighting", "effects", "decals", "reflections", "water", "shaders", "fog"};
static int ru_table_at(const char *name, size_t n) { for (int i = 0; i < RU_TABLES; i++) if (strlen(ru_tables[i].name) == n && !strncmp(ru_tables[i].name, name, n)) return i; return -1; }
static const pt_field *ru_field(int table, const char *name, size_t n) {
    for (int i = 0; i < RU_FIELDS; i++) if (!strcmp(ru_fields[i].table, ru_tables[table].name) && strlen(ru_fields[i].name) == n && !strncmp(ru_fields[i].name, name, n)) return &ru_fields[i];
    return NULL;
}

// ---------- Reading a file ----------
enum { RU_SET, RU_COPY, RU_SHOW, RU_WHICH, RU_POINTERS, RU_READERS };
typedef struct { uint8_t table, all, what, times, turn; uint16_t line; int32_t row; const pt_field *f; double v; } ru_op;   // times: v is what the game's value is multiplied by; RU_COPY: v is the row it is made of; turn: 0 always
enum { RU_CODE, RU_CALLS, RU_MEMORY };
typedef struct { uint8_t what, n; uint16_t line, bytes; uint64_t v[RU_CHAIN]; } ru_ask;
typedef struct { char name[48]; int8_t level[RU_LEVELS]; int nsw; struct { char name[40], value[24]; } sw[RU_SWITCHES]; } ru_turn;   // level: -1 the game's own
typedef struct {
    ru_op *op; ru_ask *ask; ru_turn *turn; int n, nask, nturn, bad;   // room for RU_OPS, RU_ASKS and RU_TURNS
    uint8_t tables, quality, effects; double fp_regen, fp_wait, hold, begin; char name[96];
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
// "show code ...", "show calls ...", "show memory ...": 1 taken, 0 none of these, -1 wrong
static int ru_asked(ru_set *s, const char *l, size_t k, int line) {
    size_t n; const char *p; ru_ask a = {.line = (uint16_t)line}; double v;
    if ((p = ru_after(l, k, "code", &n))) a.what = RU_CODE; else if ((p = ru_after(l, k, "calls", &n))) a.what = RU_CALLS; else if ((p = ru_after(l, k, "memory", &n))) a.what = RU_MEMORY; else return 0;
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
// text: the file, n bytes. A line that cannot be understood is said and left out, the others count. 0: not a rules file of this form, nothing taken
static int ru_parse(ru_set *s, const char *text, size_t n) {
    const char *p = text, *end = text + n; int table = -1, player = 0, all = 0, line = 0, form = 0, skip = 0, turn = 0; int32_t row = 0;
    s->n = s->nask = s->nturn = s->bad = 0; s->tables = s->quality = s->effects = 0; s->fp_regen = s->fp_wait = s->hold = 0; s->begin = 25; s->name[0] = 0;
    if (n >= 3 && !memcmp(p, "\xef\xbb\xbf", 3)) p += 3;
    for (const char *nl; p < end; p = nl + 1) {
        nl = memchr(p, '\n', (size_t)(end - p)); if (!nl) nl = end;
        const char *note = memchr(p, '#', (size_t)(nl - p)), *l, *v; size_t k, kv; double x = 0; line++; l = ru_trim(p, note ? note : nl, &k); if (!k) continue;
        if (!form) { if ((v = ru_after(l, k, "rules", &kv)) && ru_number(v, kv, &x) && x == 1) { form = 1; continue; } ru_say(s, "line %d: the file does not start with \"rules 1\"", line); s->bad++; return 0; }
        if (*l == '[') {
            player = 0; table = -1; skip = 1;
            if (l[k - 1] != ']') { ru_say(s, "line %d: no ] at the end", line); s->bad++; continue; }
            l = ru_trim(l + 1, l + k - 1, &k);
            if (ru_is(l, k, "player") && !turn) { player = 1; skip = 0; continue; }
            const char *sp = memchr(l, ' ', k); double id; int t = ru_table_at(l, sp ? (size_t)(sp - l) : k);
            if (t < 0) { ru_say(s, "line %d: no table called %.*s", line, (int)(sp ? sp - l : (long)k), l); s->bad++; continue; }
            v = sp ? ru_trim(sp, l + k, &kv) : l; if (!sp) kv = 0;
            all = kv == 1 && *v == '*'; if (!all && (!ru_number(v, kv, &id) || id != (double)(int32_t)id)) { ru_say(s, "line %d: which row of %s?", line, ru_tables[t].name); s->bad++; continue; }
            table = t; row = all ? 0 : (int32_t)id; skip = 0; continue;
        }
        const char *eq = memchr(l, '=', k), *q;
        // Turns: their lines stand by themselves, whatever section is open
        if ((q = ru_after(l, k, "turns", &kv))) {
            const char *two = memchr(q, ' ', kv); double y = 25; size_t ky = 0; if (two) { two = ru_trim(two, q + kv, &ky); kv = (size_t)((const char *)memchr(q, ' ', kv) - q); }
            if (ru_number(q, kv, &x) && x >= 4 && x <= 600 && (!two || (ru_number(two, ky, &y) && y >= 5 && y <= 600))) { s->hold = x; s->begin = y; } else { ru_say(s, "line %d: turns of 4 to 600 seconds, the first after 5 to 600", line); s->bad++; }
            continue;
        }
        if ((q = ru_after(l, k, "turn", &kv)) && kv && *q == '=') {
            table = -1; player = 0; skip = 1; q = ru_trim(q + 1, l + k, &kv); if (!kv || s->nturn == RU_TURNS) { ru_say(s, "line %d: a turn without a name, or more than %d", line, RU_TURNS); s->bad++; continue; }
            ru_turn *t = &s->turn[s->nturn++]; memset(t, 0, sizeof *t); memset(t->level, -1, sizeof t->level); snprintf(t->name, sizeof t->name, "%.*s", (int)kv, q); turn = s->nturn; skip = 0; continue;
        }
        if (turn && eq && ((q = ru_after(l, k, "quality", &kv)) || (q = ru_after(l, k, "switch", &kv)))) {
            int sw = *l == 's'; size_t kn; const char *name = ru_trim(q, eq, &kn), *to = ru_trim(eq + 1, l + k, &kv); ru_turn *t = &s->turn[turn - 1]; int i = 0;
            if (!sw) { while (i < RU_LEVELS && !ru_is(name, kn, ru_quality[i])) i++; if (i < RU_LEVELS && ru_number(to, kv, &x) && x >= 0 && x <= 4 && x == floor(x)) { t->level[i] = (int8_t)x; continue; } }
            else if (kn > 6 && kn < sizeof t->sw[0].name && kv < sizeof t->sw[0].value && t->nsw < RU_SWITCHES && (!memcmp(name, "DM_VK_", 6) || !memcmp(name, "DM_ER_", 6))) { snprintf(t->sw[t->nsw].name, sizeof t->sw[0].name, "%.*s", (int)kn, name); snprintf(t->sw[t->nsw++].value, sizeof t->sw[0].value, "%.*s", (int)kv, to); continue; }
            ru_say(s, sw ? "line %d: not a renderer switch (DM_VK_... or DM_ER_...), or more than four" : "line %d: no such picture setting, or not 0 to 4", line); s->bad++; continue;
        }
        if (skip) continue;   // (its table was said already)
        q = ru_after(l, k, "show", &kv);
        if (q && !turn && table < 0) {   // (with nothing open: about the game as a whole; under [player]: the effects)
            int r = 0; if (player) r = ru_is(q, kv, "effects") ? (s->effects = 1) : -1; else if (ru_is(q, kv, "tables")) r = s->tables = 1; else if (ru_is(q, kv, "quality")) r = s->quality = 1; else r = ru_asked(s, q, kv, line);
            if (r <= 0) { ru_say(s, "line %d: show what? \"%.*s\"", line, (int)k, l); s->bad++; }
            continue;
        }
        int what = RU_SET, times = 0; if (q && table >= 0) { l = q; k = kv; what = !k ? RU_SHOW : ru_is(l, k, "pointers") ? RU_POINTERS : ru_is(l, k, "readers") ? RU_READERS : RU_WHICH; }
        if (what != RU_SET && turn) { ru_say(s, "line %d: a turn only changes values", line); s->bad++; continue; }
        if (what == RU_SHOW || what == RU_POINTERS || what == RU_READERS) { if (s->n < RU_OPS) s->op[s->n++] = (ru_op){.table = (uint8_t)table, .all = (uint8_t)all, .what = (uint8_t)what, .line = (uint16_t)line, .row = row}; continue; }
        if (!eq) { ru_say(s, "line %d: no = in \"%.*s\"", line, (int)k, l); s->bad++; continue; }
        size_t kn; const char *name = ru_trim(l, eq, &kn); v = ru_trim(eq + 1, l + k, &kv);
        if (kn > 1 && name[kn - 1] == '*' && what == RU_SET && table >= 0) { times = 1; name = ru_trim(name, name + kn - 1, &kn); }
        if (!player && table < 0) {
            if (ru_is(name, kn, "name") && !turn) { snprintf(s->name, sizeof s->name, "%.*s", (int)kv, v); continue; }
            ru_say(s, "line %d: a value before the first [table row]", line); s->bad++; continue;
        }
        if (!ru_number(v, kv, &x)) { ru_say(s, "line %d: \"%.*s\" is not a number", line, (int)kv, v); s->bad++; continue; }
        if (player) {
            if (ru_is(name, kn, "fp_regen") && x >= 0 && x <= 100) s->fp_regen = x; else if (ru_is(name, kn, "fp_regen_wait") && x >= 0 && x <= 600) s->fp_wait = x;
            else { ru_say(s, "line %d: [player] has no %.*s = %g", line, (int)kn, name, x); s->bad++; }
            continue;
        }
        if (s->n == RU_OPS) { ru_say(s, "line %d: more than %d values, the rest is left out", line, RU_OPS); s->bad++; break; }
        ru_op o = {.table = (uint8_t)table, .all = (uint8_t)all, .what = (uint8_t)what, .times = (uint8_t)times, .turn = (uint8_t)turn, .line = (uint16_t)line, .row = row, .v = x};
        if (what == RU_SET && ru_is(name, kn, "copy")) {
            if (all || turn || times || x != (double)(int32_t)x) { ru_say(s, "line %d: a copy is of one row, for one row, and not for a turn", line); s->bad++; continue; }
            o.what = RU_COPY; s->op[s->n++] = o; continue;
        }
        uint8_t b[4] = {0}; o.f = ru_field(table, name, kn);
        if (!o.f) { ru_say(s, "line %d: %s has no field %.*s (or none known here yet)", line, ru_tables[table].name, (int)kn, name); s->bad++; continue; }
        if (times ? x < 0 || x > 1000 : !pt_put(o.f, b, x)) { ru_say(s, "line %d: %g does not fit %s", line, x, o.f->name); s->bad++; continue; }
        s->op[s->n++] = o;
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
static int ru_one(const ru_mem *w, ru_inst *x, uint64_t row, const ru_op *o, ru_undo *u) {   // 1 changed, 0 already so, -1 failed
    uint8_t b[4] = {0}, c[4]; size_t n = (size_t)pt_width(o->f->kind); uint64_t at = row + o->f->at; if (pt_rd(w->m, at, b, n)) return -1;
    memcpy(c, b, 4); if (!pt_put(o->f, c, o->times ? ru_fit(o->f, pt_get(o->f, b) * o->v) : o->v)) return -1;
    if (!memcmp(b, c, n)) return 0;
    if ((u && u->n == u->cap) || w->write(w->m->ctx, at, c, n)) return -1;
    if (u) { ru_cell *e = &u->c[u->n++]; e->at = at; e->n = (uint8_t)n; memcpy(e->was, b, 4); memcpy(e->now, c, 4); if (x->nmark && x->mark == at) memcpy(x->want, c, 4); }
    else { x->mark = at; x->nmark = (uint8_t)n; memcpy(x->want, c, 4); }
    return 1;
}
static int ru_copy(const ru_mem *w, ru_inst *x, uint64_t to, uint64_t from) {
    uint8_t a[0x400], b[0x400]; size_t n = x->t.row_size, i = 0; if (n > sizeof a || pt_rd(w->m, from, a, n) || pt_rd(w->m, to, b, n)) return -1;
    while (i + 4 <= n && !memcmp(a + i, b + i, 4)) i += 4;
    if (i + 4 > n) return 0;
    if (w->write(w->m->ctx, to, a, n)) return -1;
    x->mark = to + i; x->nmark = 4; memcpy(x->want, a + i, 4); return 1;
}
// The rules of turn (0: those that always hold) in the tables that do not have them yet: values changed. *failed counts the rules that found no table, no row or no memory, each said with
// its line. u: where a turn's changes are noted. A table that has them is left alone: a value that is multiplied would be so twice
static int ru_apply(const ru_set *s, const ru_mem *w, ru_inst *x, int nx, int turn, ru_undo *u, int *failed) {
    int changed = 0; *failed = 0;
    for (int i = 0; i < s->n; i++) {
        const ru_op *o = &s->op[i]; const char *name = ru_tables[o->table].name; int bad = 0, seen = 0, had = 0, none = 0; if ((o->what != RU_SET && o->what != RU_COPY) || o->turn != turn) continue;
        for (int j = 0; j < nx; j++) {
            ru_inst *t = &x[j]; if (t->name != o->table) continue;
            seen++; if (!turn && t->set) { had++; continue; }
            if (o->all) { for (uint32_t k = 0; k < t->t.rows; k++) { int r = ru_one(w, t, ru_at(&t->t, k), o, u); if (r < 0) bad++; else changed += r; } continue; }
            uint64_t row = pt_row(w->m, &t->t, o->row), from = o->what == RU_COPY ? pt_row(w->m, &t->t, (int32_t)o->v) : 0; if (!row || (o->what == RU_COPY && !from)) { none++; continue; }
            int r = o->what == RU_COPY ? ru_copy(w, t, row, from) : ru_one(w, t, row, o, u); if (r < 0) bad++; else changed += r;
        }
        if (!seen) ru_say(s, "line %d: the table %s was not found", o->line, name); else if (none && none == seen - had) ru_say(s, "line %d: %s has no row %d%s", o->line, name, o->row, o->what == RU_COPY ? ", or not the one to copy" : ""); else none = 0;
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
// One row's values: its zeros are not named, its fields that say "none" (-1) come last
static void ru_show_row(const ru_set *s, const pt_mem *m, const ru_inst *x, const char *name, int32_t id, uint64_t row) {
    char b[340], none[340] = "", v[80], z[40]; snprintf(b, sizeof b, "%s %d:", name, id); size_t head = strlen(b);
    for (int f = 0; f < RU_FIELDS; f++) {
        const pt_field *q = &ru_fields[f]; if (strcmp(q->table, ru_tables[x->name].name)) continue;
        double y = ru_val(m, row, q); if (!y) continue; if (y == -1) { ru_add(none, sizeof none, " %s", q->name); continue; }
        snprintf(v, sizeof v, " %s %s", q->name, ru_num(z, sizeof z, y)); if (strlen(b) + strlen(v) + 1 > sizeof b) { ru_say(s, "%s", b); b[head] = 0; } ru_add(b, sizeof b, "%s", v);
    }
    ru_say(s, "%s", b); if (none[0]) ru_say(s, "%s %d: none (-1):%s", name, id, none);
}
static void ru_show_all(const ru_set *s, const pt_mem *m, const ru_inst *x, const char *name) {   // the three values most rows have, of each field (looked for among those of the first 512)
    char b[340], z[40]; const pt_table *t = &x->t; snprintf(b, sizeof b, "%s, %u rows:", name, t->rows); size_t head = strlen(b); double *col = malloc(t->rows * sizeof *col); if (!col) return;
    for (int f = 0; f < RU_FIELDS; f++) {
        const pt_field *q = &ru_fields[f]; char v[160]; double top[3] = {0}; uint32_t many[3] = {0}, left = t->rows; if (strcmp(q->table, ru_tables[x->name].name)) continue;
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
