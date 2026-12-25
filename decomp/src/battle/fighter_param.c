#include "common.h"
#include "battle/battle_work.h"
#include "battle/chara.h"
#include "battle/effect.h"
#include "battle/fighter.h"

/*
 * The values of a character, as the rest of the fight wants them: of its attacks from near, its small blasts, its
 * techniques and its movement. The files have speeds in km/h, angles in degrees and times in seconds; here they
 * become lengths, radians and counts of pictures (30 in a second, 10 units of length are one metre).
 */

#define FRAMES 30
#define KI_BAR 100000
#define COMBO_NUM 10 /* the ten hits in a row */
#define VARIANT_NUM 6
#define KMH(speed) ((speed) * 10.0f * 0.0092592592f) /* 1000 / 3600 / 30 */
#define DEG(angle) ((angle) / 180.0f * 3.1415926f)
#define SPEED_MAX 27.777776f /* 300 km/h */

/* An attack from near. */
typedef struct {
    s32 flags;
    s32 damage;
    s32 guardDamage; /* guess */
    s32 kiDamage; /* taken from the opponent */
    s32 kiGain;
    s32 healthSteal; /* 0x14 */
    s32 kiSteal; /* guess */
    s32 powerGain;
    s8 react; /* 0x20: how the opponent reacts; in the others 0 stands for this one */
    s8 reactAir; /* guess */
    s8 react22;
    s8 react23;
    s8 react24;
    s8 throwReact;
    s8 react26;
    s8 react27;
    s8 burst;
    s8 sound; /* guess */
    s8 unk2A; /* its strength when two attacks meet (guess) */
    f32 push; /* 0x2C: speeds */
    f32 speed30;
    f32 speed34;
    f32 speed38;
    f32 flySpeed;
    f32 turn; /* 0x40: angles */
    f32 pitch;
    f32 shake; /* 0x48 */
    f32 shakeTime;
    f32 guardShake;
    f32 guardShakeTime;
    f32 force;
    s8 guardResultLeft;
    s8 guardResultRight;
    s8 guardResultUp;
    s8 guardResultDown;
    s8 guardResult;
    s8 counterResult;
    s8 guardReact;
} MeleeParam; /* 0x64 */

/* A small blast. */
typedef struct {
    s32 flags;
    s32 damage;
    s32 guardDamage; /* guess */
    s32 ki;
    f32 speed; /* 0x10 */
    f32 turn;
    f32 time;
    f32 push;
    f32 guardPush; /* 0x20, guess */
    s8 react; /* as in MeleeParam */
    s8 react25;
    s8 react26;
    s8 react27;
    f32 size;
    f32 trailTime;
    s8 look; /* 0x30 */
    s8 color;
    s8 num; /* shot at once; damage and push are shared */
    s8 spread; /* guess */
    u8 unk34[4];
} BlastParam; /* 0x38 */

/* The large attacks, three of each value. */
typedef struct {
    s32 unk0[3];
    s32 damage[3];
    s32 guardDamage[3]; /* 0x18, guess */
    f32 speed[3];
    f32 turn[3]; /* 0x30 */
    f32 time[3];
    f32 rest[3]; /* 0x48 */
    s32 ki[3];
    s32 healthCost[3];
    f32 push[3];
    f32 guardPush[3]; /* 0x78, guess */
    s32 unk84[3];
    u8 react[4][3]; /* 0x90: 0 in the second and fourth stands for the one in front */
    u8 endReact[3];
    u8 guardReact[3];
    u8 hitSound[3];
    s8 loadStep[3];
    s8 fadeStep[3];
    s16 fileA[3]; /* 0xAC: numbers of files (guess) */
    s16 fileB[3];
    f32 throwYaw[3];
    f32 throwPitch[3];
    s32 flags[3]; /* 0xD0 */
    f32 size[3];
    f32 chargeTime[3]; /* 0xE8 */
    f32 chargeRate[3];
    s32 healthSteal[3]; /* 0x100 */
    f32 flySpeed[3];
} LargeParam; /* 0x118 */

/* The two small techniques, two of each value. */
typedef struct {
    s32 kind[2];
    s32 ki[2]; /* in bars */
    f32 time[2];
    s32 attackBonus[2];
    s32 speedBonus[2];
    s32 defenseBonus[2];
    s32 blastBonus[2];
    s32 health[2]; /* 0x38: hundredths of the whole */
    s32 kiGiven[2];
    s32 damage[2];
    s32 guardDamage[2]; /* 0x50, guess */
    s32 bonusKind[2];
    s32 react[2][2]; /* 0x60 */
    s32 hitSound[2];
    f32 push[2];
    f32 guardPush[2]; /* 0x80, guess */
    s32 flags[2];
    f32 size[2]; /* 0x90 */
    f32 speed[2];
    s32 powerMin[2];
    s32 kiGain[2];
} SmallParam; /* 0xB0 */

/* How it moves. */
typedef struct {
    f32 speed[19];
    f32 accel[2]; /* 0x4C */
    f32 unk54;
    f32 time[4]; /* 0x58 */
    f32 height[2];
    s32 ki[3]; /* 0x70 */
    f32 turn[5];
    f32 angle[5]; /* 0x90 */
} MoveParam; /* 0xA4 */

typedef struct {
    u8 formItem[4];
    u8 formCost[4]; /* in bars of ki */
    s8 defaultForm;
    u8 formBonus;
    u8 fusionCost[3]; /* in bars of ki */
    u8 fusionKind[3];
    u8 fusionItem[3];
    u8 fusionChara[3]; /* characters that it becomes (guess) */
    u8 fusionPartner[3][6];
    u8 fusionBonus;
    s8 search[VARIANT_NUM]; /* 0x29: how it finds its opponent, for each costume (guess) */
    s32 flags30;
    s32 flags34; /* what the character can do (guess) */
    s32 unk38;
    u8 unk3C[2];
    s8 size;
    s8 unk3F;
    u8 unk40[0xC];
    s8 shotMax;
    s8 comboBranch[4];
    s8 counterKind[3];
    s8 leapAttack[3];
    s8 blastMax; /* 0x57: how many of its blasts may fly (guess) */
    s32 health; /* 0x58, guess */
    s32 unk5C;
    s32 skillKi;
    s32 kiRest;
    s32 tiredEnd;
    s32 stockMax; /* 0x6C, guess */
    s32 kiGain; /* 0x70: these up to 0x8C in a second */
    s32 kiGain74;
    s32 unk78;
    s32 counterKi;
    s32 recoverKi;
    s32 unk84;
    s32 tiredKiGain;
    s32 stockGain;
    f32 maxPowerTime; /* seconds until a bar is full (guess) */
    f32 maxPowerRunTime;
    f32 jumpFrame; /* 0x98: when its jump leaves the ground (guess) */
    f32 forceRate;
    u8 unkA0[8];
    u8 dashMax;
    u8 vanishMax;
    s8 rushBlast;
    f32 comboSpeedLow;
    f32 comboSpeedHigh;
    f32 unkB4;
    f32 switchTime;
    u8 unkBC[3]; /* for each level of the computer */
    u8 unkBF[3];
    u8 unkC2[3];
    u8 unkC5[3];
    u8 unkC8[3];
} CharaInfo;

/* The files of a character's values; see Chara. */
typedef struct {
    u8 unk0[0x958];
    CharaInfo *info;
    u8 unk95C[0x18];
    MeleeParam *melee; /* 0x974 */
    BlastParam *blast;
    u8 unk97C[4];
    LargeParam *large; /* 0x980 */
    SmallParam *small;
    u8 unk988[4];
    MoveParam *move;
} CharaParams;

/* The definition of a technique, see EffectParam. */
typedef struct {
    s32 id;
    s32 class;
    s32 kind;
    u8 unkC[8];
    s32 unk14;
    u8 unk18[8];
    s32 unk20;
    u8 unk24[0xC];
    s32 flags; /* 0x30 */
    s16 unk34; /* how many blasts share its damage (guess) */
    s8 maxHits;
    u8 unk37[0x13];
    s16 unk4A;
} TechParam;

typedef struct {
    f32 x;
    f32 y;
    f32 z;
    f32 angle; /* in degrees */
} PlaceParam; /* 0x10: five for each stage */

#define PARAMS(fighter) ((CharaParams *)(fighter)->chara)
#define INFO(fighter) (PARAMS(fighter)->info)
#define LARGE(fighter) (PARAMS(fighter)->large)
#define SMALL(fighter) (PARAMS(fighter)->small)
#define MOVES(fighter) (PARAMS(fighter)->move)

s32 Fighter_GetLevelKiGain(Fighter *fighter);
s32 Fighter_GetLevelKiRefill(Fighter *fighter);
s32 Fighter_GetLevelTiredKiGain(Fighter *fighter);
s32 Fighter_GetLevelStockGain(Fighter *fighter);
s32 Fighter_GetMeleeRate(Fighter *fighter); /* this and the next five: hundredths, by its level */
s32 Fighter_GetKiDamageRate(Fighter *fighter);
s32 Fighter_GetShotRate(Fighter *fighter);
s32 Fighter_GetSpeedRate(Fighter *fighter);
s32 Fighter_GetBlastRate(Fighter *fighter);
s32 Fighter_GetUltimateRate(Fighter *fighter);
u32 *Side_GetTechParam(s32 side, s32 idx); /* the definition of a technique */
s32 Fight_IsRingStage(void); /* the fight is on stage 4 */
s32 Fighter_HasMaxPowerSkill(Fighter *fighter, u32 idx);
s32 Fighter_GetAttackNum(Fighter *fighter); /* number of its attack, or -1 */
MeleeParam *Melee_GetCurParam(Fighter *fighter); /* the values of its attack */
MeleeParam *Melee_GetParam(Fighter *fighter, s32 idx);
s32 CharaMotion_GetMark(Chara *chara, s32 mark, s32 arg2, s32 arg3); /* how many parts of the body hit (guess) */

s32 Melee_GetPower(Fighter *fighter) {
    return Melee_GetCurParam(fighter)->unk2A;
}

/* Its damage, for each part of the body that hits. */
s32 Melee_GetDamage(Fighter *fighter) {
    f32 damage = Melee_GetCurParam(fighter)->damage;
    s32 hits;

    damage = damage * Fighter_GetMeleeRate(fighter) / 100.0f;
    if (Fighter_IsBit(fighter, 0, 0x800) && Fighter_HasMaxPowerSkill(fighter, 4) && (u32)Fighter_GetAttackNum(fighter) < COMBO_NUM) {
        damage -= damage * 3.0f / 10.0f;
    }
    hits = CharaMotion_GetMark(fighter->chara, 1, 0, 2);
    if (hits > 0) {
        damage /= hits;
    }
    return damage;
}

/* The same against a guard (guess). */
s32 Melee_GetGuardDamage(Fighter *fighter) {
    f32 damage = Melee_GetCurParam(fighter)->guardDamage;
    s32 hits;

    damage = damage * Fighter_GetMeleeRate(fighter) / 100.0f;
    if (Fighter_IsBit(fighter, 0, 0x800) && Fighter_HasMaxPowerSkill(fighter, 4) && (u32)Fighter_GetAttackNum(fighter) < COMBO_NUM) {
        damage -= damage * 3.0f / 10.0f;
    }
    hits = CharaMotion_GetMark(fighter->chara, 1, 0, 2);
    if (hits > 0) {
        damage /= hits;
    }
    return damage;
}

s32 Melee_GetHealthSteal(Fighter *fighter) {
    return Melee_GetCurParam(fighter)->healthSteal;
}

s32 Melee_GetKiSteal(Fighter *fighter) {
    return Melee_GetCurParam(fighter)->kiSteal;
}

s32 Melee_GetKiGain(Fighter *fighter) {
    s32 value = Melee_GetCurParam(fighter)->kiGain;
    s32 hits = CharaMotion_GetMark(fighter->chara, 1, 0, 2);

    if (hits > 0) {
        value /= hits;
    }
    return value;
}

s32 Melee_GetKiDamage(Fighter *fighter) {
    s32 value = Melee_GetCurParam(fighter)->kiDamage;

    value = value * Fighter_GetKiDamageRate(fighter) / 100;
    return value;
}

s32 Melee_GetPowerGain(Fighter *fighter) {
    s32 value = Melee_GetCurParam(fighter)->powerGain;
    s32 hits = CharaMotion_GetMark(fighter->chara, 1, 0, 2);

    if (hits > 0) {
        value /= hits;
    }
    return value;
}

s32 Melee_GetReact(Fighter *fighter) {
    return Melee_GetCurParam(fighter)->react;
}

s32 Melee_GetReact100000(Fighter *fighter) {
    MeleeParam *data = Melee_GetCurParam(fighter);

    return data->reactAir != 0 ? data->reactAir : data->react;
}

s32 Melee_GetReact800000(Fighter *fighter) {
    MeleeParam *data = Melee_GetCurParam(fighter);

    return data->react24 != 0 ? data->react24 : data->react;
}

s32 Melee_GetReact200000(Fighter *fighter) {
    MeleeParam *data = Melee_GetCurParam(fighter);

    return data->react22 != 0 ? data->react22 : data->react;
}

s32 Melee_GetReact400000(Fighter *fighter) {
    MeleeParam *data = Melee_GetCurParam(fighter);

    return data->react23 != 0 ? data->react23 : data->react;
}

s32 Melee_GetThrowReact(Fighter *fighter) {
    return Melee_GetCurParam(fighter)->throwReact;
}

s32 Melee_GetReact20000(Fighter *fighter) {
    MeleeParam *data = Melee_GetCurParam(fighter);

    return data->react26 != 0 ? data->react26 : data->react;
}

s32 Melee_GetReact40000(Fighter *fighter) {
    MeleeParam *data = Melee_GetCurParam(fighter);

    return data->react27 != 0 ? data->react27 : data->react;
}

/* Bits of its attack. */
s32 Melee_GetFlags(Fighter *fighter) {
    return Melee_GetCurParam(fighter)->flags;
}

f32 Melee_GetPush(Fighter *fighter) {
    return KMH(Melee_GetCurParam(fighter)->push);
}

f32 Melee_GetPushBack(Fighter *fighter) {
    return KMH(Melee_GetCurParam(fighter)->speed30);
}

f32 Melee_GetStepSpeed(Fighter *fighter) {
    return KMH(Melee_GetCurParam(fighter)->speed34);
}

f32 func_0023F080(Fighter *fighter) {
    f32 speed = KMH(Melee_GetCurParam(fighter)->speed38);

    return speed * (Fighter_GetSpeedRate(fighter) * 0.01f);
}

f32 func_0023F0E0(Fighter *fighter, s32 idx) {
    f32 speed = KMH(Melee_GetParam(fighter, idx)->speed38);

    return speed * (Fighter_GetSpeedRate(fighter) * 0.01f);
}

f32 Melee_GetFlySpeed(Fighter *fighter) {
    return KMH(Melee_GetCurParam(fighter)->flySpeed);
}

f32 Melee_GetTurn(Fighter *fighter) {
    return DEG(Melee_GetCurParam(fighter)->turn);
}

f32 Melee_GetPitch(Fighter *fighter) {
    return DEG(Melee_GetCurParam(fighter)->pitch);
}

f32 Melee_GetShake(Fighter *fighter) {
    return Melee_GetCurParam(fighter)->shake;
}

f32 Melee_GetShakeTime(Fighter *fighter) {
    return Melee_GetCurParam(fighter)->shakeTime;
}

f32 Melee_GetGuardShake(Fighter *fighter) {
    return Melee_GetCurParam(fighter)->guardShake;
}

f32 Melee_GetGuardShakeTime(Fighter *fighter) {
    return Melee_GetCurParam(fighter)->guardShakeTime;
}

f32 Melee_GetForce(Fighter *fighter) {
    return Melee_GetCurParam(fighter)->force;
}

s32 Melee_GetBurst(Fighter *fighter) {
    return Melee_GetCurParam(fighter)->burst;
}

s32 Melee_GetSound(Fighter *fighter) {
    return Melee_GetCurParam(fighter)->sound;
}

/* What it says with its attack. */
s32 Melee_GetVoice(Fighter *fighter) {
    s32 voice = 5;

    switch (Fighter_GetAttackNum(fighter)) {
        case 0x16:
        case 0x17:
        case 0x18:
        case 0x19:
        case 0x1A:
        case 0x29:
        case 0x2A:
        case 0x2B:
        case 0x2C:
        case 0x2D:
        case 0x3E:
        case 0x41:
        case 0x5C:
            voice = 6;
            break;
        case 0x1B:
        case 0x1C:
        case 0x1D:
        case 0x1E:
        case 0x1F:
        case 0x33:
        case 0x34:
        case 0x35:
        case 0x36:
        case 0x37:
        case 0x3F:
        case 0x42:
        case 0x48:
        case 0x4A:
        case 0x4B:
        case 0x4C:
        case 0x62:
        case 0x63:
        case 0x64:
        case 0x65:
        case 0x66:
            voice = 7;
            break;
    }
    return voice;
}

s32 Melee_GetGuardResult(Fighter *fighter) {
    return Melee_GetCurParam(fighter)->guardResult;
}

s32 Melee_GetGuardResultUp(Fighter *fighter) {
    return Melee_GetCurParam(fighter)->guardResultUp;
}

s32 Melee_GetGuardResultDown(Fighter *fighter) {
    return Melee_GetCurParam(fighter)->guardResultDown;
}

s32 Melee_GetGuardResultLeft(Fighter *fighter) {
    return Melee_GetCurParam(fighter)->guardResultLeft;
}

s32 Melee_GetGuardResultRight(Fighter *fighter) {
    return Melee_GetCurParam(fighter)->guardResultRight;
}

s32 Melee_GetCounterResult(Fighter *fighter) {
    return Melee_GetCurParam(fighter)->counterResult;
}

s32 Melee_GetGuardReact(Fighter *fighter) {
    return Melee_GetCurParam(fighter)->guardReact;
}

s32 CharaInfo_GetFlags30(Fighter *fighter) {
    return INFO(fighter)->flags30;
}

s32 CharaInfo_GetFlags34(Fighter *fighter) {
    return INFO(fighter)->flags34;
}

s32 CharaInfo_GetFlags38(Fighter *fighter) {
    return INFO(fighter)->unk38;
}

s32 CharaInfo_GetSize(Fighter *fighter) {
    return INFO(fighter)->size;
}

s32 CharaInfo_GetDefaultForm(Fighter *fighter) {
    return INFO(fighter)->defaultForm;
}

s32 CharaInfo_GetFormItem(Fighter *fighter, s32 idx) {
    return INFO(fighter)->formItem[idx];
}

s32 CharaInfo_GetFormCost(Fighter *fighter, s32 idx) {
    return INFO(fighter)->formCost[idx] * KI_BAR;
}

s32 CharaInfo_GetFormBonus(Fighter *fighter) {
    return INFO(fighter)->formBonus;
}

s32 CharaInfo_GetFusionItem(Fighter *fighter, s32 idx) {
    return INFO(fighter)->fusionItem[idx];
}

s32 CharaInfo_GetFusionChara(Fighter *fighter, s32 idx) {
    return INFO(fighter)->fusionChara[idx];
}

s32 CharaInfo_GetFusionPartner(Fighter *fighter, s32 arg1, s32 idx) {
    return INFO(fighter)->fusionPartner[arg1][idx];
}

s32 CharaInfo_GetFusionCost(Fighter *fighter, s32 idx) {
    return INFO(fighter)->fusionCost[idx] * KI_BAR;
}

s32 CharaInfo_GetFusionBonus(Fighter *fighter) {
    return INFO(fighter)->fusionBonus;
}

s32 CharaInfo_GetFusionKind(Fighter *fighter, s32 idx) {
    return INFO(fighter)->fusionKind[idx];
}

s32 func_0023F548(Fighter *fighter) {
    return INFO(fighter)->unk3F;
}

/* How well it finds its opponent (guess): a number for the tables below. */
s32 CharaInfo_GetSearchKind(Fighter *fighter) {
    CharaInfo *info = INFO(fighter);
    s32 variant = Fighter_GetCurMember(fighter)->variant;
    s32 kind;

    if ((u32)variant >= VARIANT_NUM) {
        variant = 0;
    }
    kind = info->search[variant];
    switch (kind) {
    case 2:
    case 3:
    case 4:
        if (Fighter_GetGauge(fighter)->isBattered) {
            kind = kind == 4 ? 8 : 7;
        }
        break;
    }
    return kind;
}

/* How fast the field in which it looks for the opponent widens (guess). */
f32 CharaInfo_GetSearchTurn(Fighter *fighter) {
    f32 value[] = {
        0.022577715f, 0.027516591f, 0.06289506f, 0.110066365f, 0.2935103f,
        0.02201327f, 0.030363134f, 0.016933287f, 0.019567353f, 0.025158024f,
    };
    f32 cur = value[CharaInfo_GetSearchKind(fighter)];

    if (Fighter_IsBit(fighter, 0, 0x10000)) {
        cur = value[7];
    }
    if (Fighter_HasItemFlag(fighter, 4)) {
        cur += cur;
    }
    return cur;
}

/* How fast it gets longer (guess). */
f32 CharaInfo_GetSearchFar(Fighter *fighter) {
    f32 value[] = {
        27.777778f, 32.407404f, 185.18517f, 277.77776f, 370.37035f,
        27.777778f, 37.037035f, 18.518517f, 23.148147f, 27.777778f,
    };
    f32 cur = value[CharaInfo_GetSearchKind(fighter)];

    if (Fighter_IsBit(fighter, 0, 0x10000)) {
        cur = value[7];
    }
    if (Fighter_HasItemFlag(fighter, 4)) {
        cur += cur;
    }
    return cur;
}

f32 CharaInfo_GetSearchLeast(Fighter *fighter) {
    f32 value[] = {0.15f, 0.2f, 0.4f, 0.45f, 0.5f, 0.2f, 0.35f, 0.1f, 0.15f, 0.2f};

    return value[CharaInfo_GetSearchKind(fighter)];
}

s32 CharaInfo_HasScouter(Fighter *fighter) {
    switch (CharaInfo_GetSearchKind(fighter)) {
    case 2:
    case 3:
    case 4:
        return 1;
    }
    return 0;
}

s32 CharaInfo_IsKeen(Fighter *fighter) {
    switch (CharaInfo_GetSearchKind(fighter)) {
    case 2:
    case 3:
    case 4:
    case 6:
    case 9:
        return 1;
    }
    return 0;
}

s32 CharaInfo_CanSense(Fighter *fighter) {
    switch (CharaInfo_GetSearchKind(fighter)) {
    case 0:
    case 1:
    case 2:
    case 3:
    case 4:
    case 6:
    case 9:
        return 1;
    }
    return 0;
}

s32 CharaInfo_GetShotMax(Fighter *fighter) {
    return INFO(fighter)->shotMax;
}

s32 CharaInfo_GetBlastMax(Fighter *fighter) {
    return INFO(fighter)->blastMax;
}

s32 CharaInfo_GetComboBranch(Fighter *fighter, s32 idx) {
    return INFO(fighter)->comboBranch[idx];
}

s32 CharaInfo_GetCounterKind(Fighter *fighter, s32 idx) {
    return INFO(fighter)->counterKind[idx];
}

s32 CharaInfo_GetLeapAttack(Fighter *fighter, s32 idx) {
    return INFO(fighter)->leapAttack[idx];
}

s32 CharaInfo_GetHealth(Fighter *fighter) {
    return INFO(fighter)->health;
}

s32 func_0023F970(Fighter *fighter) {
    return INFO(fighter)->unk5C;
}

s32 CharaInfo_GetSkillKi(Fighter *fighter) {
    return INFO(fighter)->skillKi;
}

s32 CharaInfo_GetKiRest(Fighter *fighter) {
    return INFO(fighter)->kiRest;
}

s32 CharaInfo_GetTiredEnd(Fighter *fighter) {
    return INFO(fighter)->tiredEnd;
}

s32 CharaInfo_GetStockMax(Fighter *fighter) {
    return INFO(fighter)->stockMax;
}

/* The ki that it gathers in each picture (guess). */
s32 CharaInfo_GetKiGain(Fighter *fighter) {
    s32 value = INFO(fighter)->kiGain / FRAMES;

    return value + Fighter_GetLevelKiGain(fighter) + fighter->unkAC4[10];
}

s32 CharaInfo_GetKiGainFast(Fighter *fighter) {
    s32 value = INFO(fighter)->kiGain74 / FRAMES;

    return value + Fighter_GetLevelKiGain(fighter) + fighter->unkAC4[10];
}

s32 CharaInfo_GetKiRefill(Fighter *fighter) {
    s32 value = INFO(fighter)->unk78 / FRAMES;

    return value + Fighter_GetLevelKiRefill(fighter);
}

s32 CharaInfo_GetTiredKiGain(Fighter *fighter) {
    s32 value = INFO(fighter)->tiredKiGain / FRAMES;

    value += Fighter_GetLevelTiredKiGain(fighter);
    if (Fighter_HasItemFlag(fighter, 0x40000000)) {
        value *= 2;
    }
    return value;
}

s32 CharaInfo_GetCounterKi(Fighter *fighter) {
    s32 ki = INFO(fighter)->counterKi;

    if (Fighter_HasItemFlag(fighter, 0x8000)) {
        ki = 0;
    }
    return ki;
}

s32 CharaInfo_GetRecoverKi(Fighter *fighter) {
    return INFO(fighter)->recoverKi;
}

s32 CharaInfo_GetGuardKi(Fighter *fighter) {
    return INFO(fighter)->unk84 / FRAMES;
}

s32 CharaInfo_GetStockGain(Fighter *fighter) {
    s32 value = INFO(fighter)->stockGain / FRAMES;

    return value + Fighter_GetLevelStockGain(fighter);
}

s32 CharaInfo_GetMaxPowerGain(Fighter *fighter) {
    return 30000 / (s32)(INFO(fighter)->maxPowerTime * 30.0f);
}

s32 CharaInfo_GetMaxPowerDrain(Fighter *fighter) {
    return 30000 / (s32)(INFO(fighter)->maxPowerRunTime * 30.0f);
}

f32 CharaInfo_GetJumpFrame(Fighter *fighter) {
    return INFO(fighter)->jumpFrame;
}

f32 CharaInfo_GetForceRate(Fighter *fighter) {
    return INFO(fighter)->forceRate;
}

s32 CharaInfo_GetDashMax(Fighter *fighter) {
    return INFO(fighter)->dashMax;
}

s32 CharaInfo_GetVanishMax(Fighter *fighter) {
    return INFO(fighter)->vanishMax;
}

s32 CharaInfo_GetRushBlast(Fighter *fighter) {
    return INFO(fighter)->rushBlast;
}

f32 CharaInfo_GetComboSpeedLow(Fighter *fighter) {
    return INFO(fighter)->comboSpeedLow;
}

f32 CharaInfo_GetComboSpeedHigh(Fighter *fighter) {
    return INFO(fighter)->comboSpeedHigh;
}

f32 CharaInfo_GetDamageRate(Fighter *fighter) {
    return INFO(fighter)->unkB4;
}

f32 CharaInfo_GetSwitchTime(Fighter *fighter) {
    return INFO(fighter)->switchTime;
}

/* The computer's habits, for each of its three levels. */
s32 func_0023FCE8(Fighter *fighter, s32 level) {
    if ((u32)level >= 3) {
        level = 0;
    }
    if (Fight_IsRingStage()) {
        return 100;
    }
    return INFO(fighter)->unkBC[level];
}

s32 func_0023FD38(Fighter *fighter, s32 level) {
    if ((u32)level >= 3) {
        level = 0;
    }
    return INFO(fighter)->unkBF[level];
}

s32 func_0023FD58(Fighter *fighter, s32 level) {
    if ((u32)level >= 3) {
        level = 0;
    }
    return INFO(fighter)->unkC2[level];
}

s32 func_0023FD78(Fighter *fighter, s32 level) {
    if ((u32)level >= 3) {
        level = 0;
    }
    return INFO(fighter)->unkC5[level];
}

s32 func_0023FD98(Fighter *fighter, s32 level) {
    if ((u32)level >= 3) {
        level = 0;
    }
    return INFO(fighter)->unkC8[level];
}

/* Which of its small blasts the motion shoots, or -1. */
s32 Fighter_GetShotKind(Fighter *fighter) {
    f32 low = 0.3f;
    f32 high = 0.9f;
    f32 charge;

    switch (Fighter_GetMotion(fighter)) {
    case 0x7D:
    case 0x7E:
        return 0;
    case 0x87:
    case 0x88:
        return 1;
    case 0x89:
        charge = fighter->unkA10[3];
        if (charge < low) {
            return 1;
        }
        if (charge < high) {
            return 2;
        }
        return 3;
    case 0x83:
    case 0x84:
    case 0x85:
        return 4;
    case 0x90:
    case 0x91:
    case 0x93:
    case 0x94:
    case 0x96:
    case 0x97:
        return 5;
    case 0x92:
    case 0x95:
    case 0x98:
        charge = fighter->unkA10[3];
        if (charge < low) {
            return 5;
        }
        if (charge < high) {
            return 6;
        }
        return 7;
    case 0x86:
        return 8;
    case 0x99:
    case 0x9A:
        return 9;
    case 0x9B:
        charge = fighter->unkA10[3];
        if (charge < low) {
            return 9;
        }
        if (charge < high) {
            return 10;
        }
        return 11;
    case 0x1AC:
        return 12;
    case 0x1AD:
        return 13;
    }
    return -1;
}

/* The values of a small blast: of the one that it shoots, of one in flight, of any. */
BlastParam *Fighter_GetShotParam(Fighter *fighter) {
    s32 kind = Fighter_GetShotKind(fighter);

    if (kind < 0) {
        kind = 0;
    }
    return &PARAMS(fighter)->blast[kind];
}

BlastParam *Effect_GetShotParam(Effect *effect) {
    BlastParam *data = NULL;

    if (effect->blast != NULL) {
        data = &PARAMS(Fighter_Get(effect->blast->from))->blast[effect->blast->kind];
    }
    return data;
}

BlastParam *Fighter_GetShotParamOf(Fighter *fighter, s32 kind) {
    return &PARAMS(fighter)->blast[kind];
}

/* Its bits. */
s32 Shot_GetFlags(Fighter *fighter) {
    s32 flags = Fighter_GetShotParam(fighter)->flags;

    if (Fighter_GetGauge(fighter)->isBodyChanged) {
        flags &= ~3;
    }
    return flags;
}

s32 EffectShot_GetFlags(Effect *effect) {
    s32 flags = Effect_GetShotParam(effect)->flags;

    if (Fighter_GetGauge(Fighter_Get(effect->blast->from))->isBodyChanged) {
        flags &= ~3;
    }
    return flags;
}

s32 ShotKind_GetFlags(Fighter *fighter, s32 kind) {
    s32 flags = Fighter_GetShotParamOf(fighter, kind)->flags;

    if (Fighter_GetGauge(fighter)->isBodyChanged) {
        flags &= ~3;
    }
    return flags;
}

/* The damage of one of its shots. */
s32 Shot_GetDamage(Fighter *fighter) {
    BlastParam *data = Fighter_GetShotParam(fighter);
    s32 num = data->num;
    s32 value = data->damage * Fighter_GetShotRate(fighter) / 100;

    if (num > 0) {
        value /= num;
    }
    return value;
}

s32 EffectShot_GetDamage(Effect *effect) {
    BlastParam *data = Effect_GetShotParam(effect);
    Fighter *fighter = Fighter_Get(effect->blast->from);
    s32 num = data->num;
    s32 value = data->damage * Fighter_GetShotRate(fighter) / 100;

    if (num > 0) {
        value /= num;
    }
    return value;
}

s32 ShotKind_GetDamage(Fighter *fighter, s32 kind) {
    BlastParam *data = Fighter_GetShotParamOf(fighter, kind);
    s32 num = data->num;
    s32 value = data->damage * Fighter_GetShotRate(fighter) / 100;

    if (num > 0) {
        value /= num;
    }
    return value;
}

/* The same against a guard (guess). */
s32 Shot_GetGuardDamage(Fighter *fighter) {
    BlastParam *data = Fighter_GetShotParam(fighter);
    s32 num = data->num;
    s32 value = data->guardDamage * Fighter_GetShotRate(fighter) / 100;

    if (num > 0) {
        value /= num;
    }
    return value;
}

s32 EffectShot_GetGuardDamage(Effect *effect) {
    BlastParam *data = Effect_GetShotParam(effect);
    Fighter *fighter = Fighter_Get(effect->blast->from);
    s32 num = data->num;
    s32 value = data->guardDamage * Fighter_GetShotRate(fighter) / 100;

    if (num > 0) {
        value /= num;
    }
    return value;
}

s32 ShotKind_GetGuardDamage(Fighter *fighter, s32 kind) {
    BlastParam *data = Fighter_GetShotParamOf(fighter, kind);
    s32 num = data->num;
    s32 value = data->guardDamage * Fighter_GetShotRate(fighter) / 100;

    if (num > 0) {
        value /= num;
    }
    return value;
}

/* The ki that it costs. */
s32 Shot_GetKi(Fighter *fighter) {
    s32 ki = Fighter_GetShotParam(fighter)->ki;

    if (Fighter_HasItemFlag(fighter, 0x200)) {
        ki /= 2;
    }
    return ki;
}

s32 EffectShot_GetKi(Effect *effect) {
    s32 ki = Effect_GetShotParam(effect)->ki;

    if (Fighter_HasItemFlag(Fighter_Get(effect->blast->from), 0x200)) {
        ki /= 2;
    }
    return ki;
}

s32 ShotKind_GetKi(Fighter *fighter, s32 kind) {
    s32 ki = Fighter_GetShotParamOf(fighter, kind)->ki;

    if (Fighter_HasItemFlag(fighter, 0x200)) {
        ki /= 2;
    }
    return ki;
}

/* Its speed. */
f32 Shot_GetSpeed(Fighter *fighter) {
    return KMH(Fighter_GetShotParam(fighter)->speed);
}

f32 EffectShot_GetSpeed(Effect *effect) {
    return KMH(Effect_GetShotParam(effect)->speed);
}

f32 ShotKind_GetSpeed(Fighter *fighter, s32 kind) {
    return KMH(Fighter_GetShotParamOf(fighter, kind)->speed);
}

/* How much it turns after the opponent in each picture. */
f32 Shot_GetTurn(Fighter *fighter) {
    return DEG(Fighter_GetShotParam(fighter)->turn / 30.0f);
}

f32 EffectShot_GetTurn(Effect *effect) {
    return DEG(Effect_GetShotParam(effect)->turn / 30.0f);
}

f32 ShotKind_GetTurn(Fighter *fighter, s32 kind) {
    return DEG(Fighter_GetShotParamOf(fighter, kind)->turn / 30.0f);
}

/* How long it flies, in pictures. */
f32 Shot_GetTime(Fighter *fighter) {
    return Fighter_GetShotParam(fighter)->time * 30.0f;
}

f32 EffectShot_GetTime(Effect *effect) {
    return Effect_GetShotParam(effect)->time * 30.0f;
}

f32 ShotKind_GetTime(Fighter *fighter, s32 kind) {
    return Fighter_GetShotParamOf(fighter, kind)->time * 30.0f;
}

s32 Shot_GetSpread(Fighter *fighter) {
    return Fighter_GetShotParam(fighter)->spread;
}

s32 EffectShot_GetSpread(Effect *effect) {
    return Effect_GetShotParam(effect)->spread;
}

s32 ShotKind_GetSpread(Fighter *fighter, s32 kind) {
    return Fighter_GetShotParamOf(fighter, kind)->spread;
}

/* How the one that it hits reacts. */
s32 Shot_GetReact(Fighter *fighter) {
    return Fighter_GetShotParam(fighter)->react;
}

s32 EffectShot_GetReact(Effect *effect) {
    return Effect_GetShotParam(effect)->react;
}

s32 ShotKind_GetReact(Fighter *fighter, s32 kind) {
    return Fighter_GetShotParamOf(fighter, kind)->react;
}

s32 Shot_GetReact100000(Fighter *fighter) {
    BlastParam *data = Fighter_GetShotParam(fighter);

    return data->react25 != 0 ? data->react25 : data->react;
}

s32 EffectShot_GetReact100000(Effect *effect) {
    BlastParam *data = Effect_GetShotParam(effect);

    return data->react25 != 0 ? data->react25 : data->react;
}

s32 ShotKind_GetReact100000(Fighter *fighter, s32 kind) {
    BlastParam *data = Fighter_GetShotParamOf(fighter, kind);

    return data->react25 != 0 ? data->react25 : data->react;
}

s32 Shot_GetReact800000(Fighter *fighter) {
    BlastParam *data = Fighter_GetShotParam(fighter);

    return data->react26 != 0 ? data->react26 : data->react;
}

s32 EffectShot_GetReact800000(Effect *effect) {
    BlastParam *data = Effect_GetShotParam(effect);

    return data->react26 != 0 ? data->react26 : data->react;
}

s32 ShotKind_GetReact800000(Fighter *fighter, s32 kind) {
    BlastParam *data = Fighter_GetShotParamOf(fighter, kind);

    return data->react26 != 0 ? data->react26 : data->react;
}

s32 Shot_GetReact40000(Fighter *fighter) {
    BlastParam *data = Fighter_GetShotParam(fighter);

    return data->react27 != 0 ? data->react27 : data->react;
}

s32 EffectShot_GetReact40000(Effect *effect) {
    BlastParam *data = Effect_GetShotParam(effect);

    return data->react27 != 0 ? data->react27 : data->react;
}

s32 ShotKind_GetReact40000(Fighter *fighter, s32 kind) {
    BlastParam *data = Fighter_GetShotParamOf(fighter, kind);

    return data->react27 != 0 ? data->react27 : data->react;
}

s32 Shot_GetLook(Fighter *fighter) {
    return Fighter_GetShotParam(fighter)->look;
}

s32 EffectShot_GetLook(Effect *effect) {
    return Effect_GetShotParam(effect)->look;
}

s32 ShotKind_GetLook(Fighter *fighter, s32 kind) {
    return Fighter_GetShotParamOf(fighter, kind)->look;
}

s32 Shot_GetColor(Fighter *fighter) {
    return Fighter_GetShotParam(fighter)->color;
}

s32 EffectShot_GetColor(Effect *effect) {
    return Effect_GetShotParam(effect)->color;
}

s32 ShotKind_GetColor(Fighter *fighter, s32 kind) {
    return Fighter_GetShotParamOf(fighter, kind)->color;
}

/* How many it shoots at once. */
s32 Shot_GetNum(Fighter *fighter) {
    return Fighter_GetShotParam(fighter)->num;
}

s32 EffectShot_GetNum(Effect *effect) {
    return Effect_GetShotParam(effect)->num;
}

s32 ShotKind_GetNum(Fighter *fighter, s32 kind) {
    return Fighter_GetShotParamOf(fighter, kind)->num;
}

f32 Shot_GetSize(Fighter *fighter) {
    return Fighter_GetShotParam(fighter)->size;
}

f32 EffectShot_GetSize(Effect *effect) {
    return Effect_GetShotParam(effect)->size;
}

f32 ShotKind_GetSize(Fighter *fighter, s32 kind) {
    return Fighter_GetShotParamOf(fighter, kind)->size;
}

f32 Shot_GetTrailTime(Fighter *fighter) {
    return Fighter_GetShotParam(fighter)->trailTime;
}

f32 EffectShot_GetTrailTime(Effect *effect) {
    return Effect_GetShotParam(effect)->trailTime;
}

f32 ShotKind_GetTrailTime(Fighter *fighter, s32 kind) {
    return Fighter_GetShotParamOf(fighter, kind)->trailTime;
}

/* How fast it pushes the one that it hits. */
f32 Shot_GetPush(Fighter *fighter) {
    BlastParam *data = Fighter_GetShotParam(fighter);
    f32 speed = KMH(data->push);

    if (data->num > 0) {
        speed /= data->num;
    }
    return speed;
}

f32 EffectShot_GetPush(Effect *effect) {
    BlastParam *data = Effect_GetShotParam(effect);
    f32 speed = KMH(data->push);

    if (data->num > 0) {
        speed /= data->num;
    }
    return speed;
}

f32 ShotKind_GetPush(Fighter *fighter, s32 kind) {
    BlastParam *data = Fighter_GetShotParamOf(fighter, kind);
    f32 speed = KMH(data->push);

    if (data->num > 0) {
        speed /= data->num;
    }
    return speed;
}

f32 Shot_GetGuardPush(Fighter *fighter) {
    BlastParam *data = Fighter_GetShotParam(fighter);
    f32 speed = KMH(data->guardPush);

    if (data->num > 0) {
        speed /= data->num;
    }
    return speed;
}

f32 EffectShot_GetGuardPush(Effect *effect) {
    BlastParam *data = Effect_GetShotParam(effect);
    f32 speed = KMH(data->guardPush);

    if (data->num > 0) {
        speed /= data->num;
    }
    return speed;
}

f32 ShotKind_GetGuardPush(Fighter *fighter, s32 kind) {
    BlastParam *data = Fighter_GetShotParamOf(fighter, kind);
    f32 speed = KMH(data->guardPush);

    if (data->num > 0) {
        speed /= data->num;
    }
    return speed;
}

/* Its speeds. */
f32 Move_GetSpeed(Fighter *fighter, s32 idx) {
    f32 speed = KMH(MOVES(fighter)->speed[idx]);

    if (idx != 15) {
        speed *= Fighter_GetSpeedRate(fighter) * 0.01f;
    }
    if (speed > SPEED_MAX) {
        speed = SPEED_MAX;
    }
    return speed;
}

/* What is added to a speed in each picture; the data has km/h in a second. */
f32 Move_GetAccel(Fighter *fighter, s32 idx) {
    return MOVES(fighter)->accel[idx] * 10.0f * 1000.0f / 3600.0f * 0.0011111111f;
}

f32 Move_GetLeapAngle(Fighter *fighter) {
    return DEG(MOVES(fighter)->unk54);
}

/* A time in pictures. */
s32 Move_GetTime(Fighter *fighter, s32 idx) {
    return MOVES(fighter)->time[idx] * 30.0f;
}

f32 Move_GetHeight(Fighter *fighter, s32 idx) {
    return MOVES(fighter)->height[idx] * 10.0f;
}

/* Ki in each picture. */
s32 Move_GetKi(Fighter *fighter, s32 idx) {
    return MOVES(fighter)->ki[idx] / FRAMES;
}

/* How far it turns in each picture. */
f32 Move_GetTurn(Fighter *fighter, s32 idx) {
    return DEG(MOVES(fighter)->turn[idx]) * 0.033333333f;
}

f32 Move_GetAngle(Fighter *fighter, s32 idx) {
    return DEG(MOVES(fighter)->angle[idx]);
}

s32 Tech_GetFlags(Fighter *fighter, s32 attack) {
    TechParam *tech = (TechParam *)Side_GetTechParam(fighter->side, attack);

    if (tech != NULL) {
        return tech->flags;
    }
    return 0;
}

s32 Tech_GetId(Fighter *fighter, s32 attack) {
    TechParam *tech = (TechParam *)Side_GetTechParam(fighter->side, attack);

    if (tech != NULL) {
        return tech->id;
    }
    return 0;
}

s32 Tech_GetKind(Fighter *fighter, s32 attack) {
    TechParam *tech = (TechParam *)Side_GetTechParam(fighter->side, attack);

    if (tech != NULL) {
        return tech->kind;
    }
    return 0;
}

s32 Tech_GetStateKind(Fighter *fighter, s32 attack) {
    TechParam *tech = (TechParam *)Side_GetTechParam(fighter->side, attack);

    if (tech != NULL) {
        return tech->unk20;
    }
    return 0;
}

s32 Tech_GetShotNum(Fighter *fighter, s32 attack) {
    TechParam *tech = (TechParam *)Side_GetTechParam(fighter->side, attack);

    if (tech != NULL) {
        return tech->unk34;
    }
    return 1;
}

/* How often it hits. */
s32 Tech_GetHits(Fighter *fighter, s32 attack) {
    TechParam *tech = (TechParam *)Side_GetTechParam(fighter->side, attack);

    if (tech != NULL) {
        return tech->maxHits + 1;
    }
    return 1;
}

s32 Tech_GetMotionNum(Fighter *fighter, s32 attack) {
    TechParam *tech = (TechParam *)Side_GetTechParam(fighter->side, attack);
    s32 value;

    if (tech != NULL) {
        value = tech->unk14;
        if (value < 1) {
            value = 1;
        }
        return value;
    }
    return 1;
}

static inline PlaceParam *Place_Get(PlaceParam *place, s32 idx) {
    return &place[idx];
}

/* Where one of its techniques is shown on this stage: a place and the angle it looks at. */
void Tech_GetPlace(Fighter *fighter, s32 attack, s32 idx, f32 *pos, f32 *angles) {
    if (attack >= 2 && attack <= 4) {
        PlaceParam *place = (PlaceParam *)fighter->unk1540[attack - 2];

        if (place != NULL) {
            pos[0] = Place_Get(place, gBattle->setup.stageLoaded * 5 + idx)->x;
            pos[1] = Place_Get(place, gBattle->setup.stageLoaded * 5 + idx)->y;
            pos[2] = Place_Get(place, gBattle->setup.stageLoaded * 5 + idx)->z;
            pos[3] = 1.0f;
            angles[0] = 0.0f;
            angles[1] = DEG(Place_Get(place, gBattle->setup.stageLoaded * 5 + idx)->angle);
            angles[2] = 0.0f;
            angles[3] = 0.0f;
        }
    }
}

s32 Tech_IsAimed(Fighter *fighter, s32 attack) {
    TechParam *tech = (TechParam *)Side_GetTechParam(fighter->side, attack);

    if (tech != NULL) {
        return tech->unk4A == 0;
    }
    return 0;
}

/* The place of a large attack in the tables: 2, 3 and 4 have one. */
s32 Tech_GetLargeIdx(Fighter *fighter, s32 attack) {
    switch (attack) {
    case 2:
        return 0;
    case 3:
        return 1;
    case 4:
        return 2;
    }
    return 0;
}

/* Bits of what the attack can do (guess). */
s32 Large_GetFlags(Fighter *fighter, s32 attack) {
    s32 idx = Tech_GetLargeIdx(fighter, attack);

    return LARGE(fighter)->flags[idx];
}

/* Seconds that it lasts (guess). */
f32 Large_GetTime(Fighter *fighter, s32 attack) {
    s32 idx = Tech_GetLargeIdx(fighter, attack);

    return LARGE(fighter)->time[idx];
}

/* Pictures of rest after it (guess). */
s32 Large_GetRest(Fighter *fighter, s32 attack) {
    s32 idx = Tech_GetLargeIdx(fighter, attack);

    return LARGE(fighter)->rest[idx] * 30.0f;
}

/* The damage of an attack; of one hit alone unless isWhole is set (guess). */
s32 Large_GetDamage(Fighter *fighter, s32 attack, u8 isWhole) {
    s32 idx = Tech_GetLargeIdx(fighter, attack);
    s32 value = LARGE(fighter)->damage[idx];
    s32 num;

    switch (attack) {
    case 2:
    case 3:
        value = value * Fighter_GetBlastRate(fighter) / 100;
        break;
    case 4:
        value = value * Fighter_GetUltimateRate(fighter) / 100;
        break;
    }
    if (!isWhole) {
        num = Tech_GetShotNum(fighter, attack);
        if (num > 1) {
            value /= num;
        }
        num = Tech_GetHits(fighter, attack);
        if (num > 1) {
            value /= num;
        }
    }
    return value;
}

/* The same against a guard (guess). */
s32 Large_GetGuardDamage(Fighter *fighter, s32 attack, u8 isWhole) {
    s32 idx = Tech_GetLargeIdx(fighter, attack);
    s32 value = LARGE(fighter)->guardDamage[idx];
    s32 num;

    switch (attack) {
    case 2:
    case 3:
        value = value * Fighter_GetBlastRate(fighter) / 100;
        break;
    case 4:
        value = value * Fighter_GetUltimateRate(fighter) / 100;
        break;
    }
    if (!isWhole) {
        num = Tech_GetShotNum(fighter, attack);
        if (num > 1) {
            value /= num;
        }
        num = Tech_GetHits(fighter, attack);
        if (num > 1) {
            value /= num;
        }
    }
    return value;
}

/* How fast it pushes the one that it hits. */
f32 Large_GetPush(Fighter *fighter, s32 attack) {
    s32 idx = Tech_GetLargeIdx(fighter, attack);
    f32 speed = LARGE(fighter)->push[idx];
    s32 num = Tech_GetShotNum(fighter, attack);

    if (num > 1) {
        speed /= num;
    }
    num = Tech_GetHits(fighter, attack);
    if (num > 1) {
        speed /= num;
    }
    return KMH(speed);
}

f32 Large_GetGuardPush(Fighter *fighter, s32 attack) {
    s32 idx = Tech_GetLargeIdx(fighter, attack);
    f32 speed = LARGE(fighter)->guardPush[idx];
    s32 num = Tech_GetShotNum(fighter, attack);

    if (num > 1) {
        speed /= num;
    }
    num = Tech_GetHits(fighter, attack);
    if (num > 1) {
        speed /= num;
    }
    return KMH(speed);
}

f32 Large_GetSpeed(Fighter *fighter, s32 attack) {
    s32 idx = Tech_GetLargeIdx(fighter, attack);

    return KMH(LARGE(fighter)->speed[idx]);
}

f32 Large_GetTurn(Fighter *fighter, s32 attack) {
    s32 idx = Tech_GetLargeIdx(fighter, attack);

    return DEG(LARGE(fighter)->turn[idx] / 30.0f);
}

/* The ki that it costs. */
s32 Large_GetKi(Fighter *fighter, s32 attack) {
    s32 idx = Tech_GetLargeIdx(fighter, attack);
    s32 ki = LARGE(fighter)->ki[idx];

    if (Fighter_HasItemFlag(fighter, 0x1000000000)) {
        ki /= 2;
    }
    return ki;
}

s32 Large_GetHealthCost(Fighter *fighter, s32 attack) {
    s32 idx = Tech_GetLargeIdx(fighter, attack);

    return LARGE(fighter)->healthCost[idx];
}

s32 func_002417B0(Fighter *fighter, s32 attack) {
    s32 idx = Tech_GetLargeIdx(fighter, attack);

    return LARGE(fighter)->unk84[idx];
}

/* How the one that it hits reacts. */
s32 Large_GetReact(Fighter *fighter, s32 attack) {
    s32 idx = Tech_GetLargeIdx(fighter, attack);

    return LARGE(fighter)->react[0][idx];
}

/* The original has the address in two registers: move $v1,$a1 behind the branch. */
#ifdef NON_MATCHING
s32 Large_GetReactB(Fighter *fighter, s32 attack) {
    s32 idx = Tech_GetLargeIdx(fighter, attack);
    u8 *react = &LARGE(fighter)->react[0][idx];

    return react[3] != 0 ? react[3] : react[0];
}
#else
INCLUDE_ASM("asm/nonmatchings/battle/fighter_param", Large_GetReactB);
#endif

s32 Large_GetReact100000(Fighter *fighter, s32 attack) {
    s32 idx = Tech_GetLargeIdx(fighter, attack);

    return LARGE(fighter)->react[2][idx];
}

#ifdef NON_MATCHING
s32 Large_GetReact100000B(Fighter *fighter, s32 attack) {
    s32 idx = Tech_GetLargeIdx(fighter, attack);
    u8 *react = &LARGE(fighter)->react[0][idx];

    return react[9] != 0 ? react[9] : react[6];
}
#else
INCLUDE_ASM("asm/nonmatchings/battle/fighter_param", Large_GetReact100000B);
#endif

s32 Large_GetEndReact(Fighter *fighter, s32 attack) {
    s32 idx = Tech_GetLargeIdx(fighter, attack);

    return LARGE(fighter)->endReact[idx];
}

s32 Large_GetGuardReact(Fighter *fighter, s32 attack) {
    s32 idx = Tech_GetLargeIdx(fighter, attack);

    return LARGE(fighter)->guardReact[idx];
}

s32 Large_GetHitSound(Fighter *fighter, s32 attack) {
    s32 idx = Tech_GetLargeIdx(fighter, attack);

    return LARGE(fighter)->hitSound[idx];
}

s32 Large_GetLoadStep(Fighter *fighter, s32 attack) {
    s32 idx = Tech_GetLargeIdx(fighter, attack);

    return LARGE(fighter)->loadStep[idx];
}

s32 Large_GetFadeStep(Fighter *fighter, s32 attack) {
    s32 idx = Tech_GetLargeIdx(fighter, attack);

    return LARGE(fighter)->fadeStep[idx];
}

f32 Large_GetThrowYaw(Fighter *fighter, s32 attack) {
    s32 idx = Tech_GetLargeIdx(fighter, attack);

    return DEG(LARGE(fighter)->throwYaw[idx]);
}

f32 Large_GetThrowPitch(Fighter *fighter, s32 attack) {
    s32 idx = Tech_GetLargeIdx(fighter, attack);

    return DEG(LARGE(fighter)->throwPitch[idx]);
}

f32 Large_GetSize(Fighter *fighter, s32 attack) {
    s32 idx = Tech_GetLargeIdx(fighter, attack);

    return LARGE(fighter)->size[idx];
}

/* Seconds to charge it (guess). */
f32 Large_GetChargeTime(Fighter *fighter, s32 attack) {
    s32 idx = Tech_GetLargeIdx(fighter, attack);

    return LARGE(fighter)->chargeTime[idx];
}

f32 Large_GetChargeRate(Fighter *fighter, s32 attack) {
    s32 idx = Tech_GetLargeIdx(fighter, attack);

    return LARGE(fighter)->chargeRate[idx];
}

/* The ki that it burns (guess). */
s32 Large_GetHealthSteal(Fighter *fighter, s32 attack) {
    s32 idx = Tech_GetLargeIdx(fighter, attack);

    return LARGE(fighter)->healthSteal[idx];
}

/* The speed of a flight with it (guess). */
f32 Large_GetFlySpeed(Fighter *fighter, s32 attack) {
    s32 idx = Tech_GetLargeIdx(fighter, attack);

    return KMH(LARGE(fighter)->flySpeed[idx]);
}

s32 Large_GetFileA(Fighter *fighter, s32 attack) {
    s32 idx = Tech_GetLargeIdx(fighter, attack);

    return LARGE(fighter)->fileA[idx];
}

s32 Large_GetFileB(Fighter *fighter, s32 attack) {
    s32 idx = Tech_GetLargeIdx(fighter, attack);

    return LARGE(fighter)->fileB[idx];
}

/* Its two small techniques, 0 and 1. */
s32 Small_GetKind(Fighter *fighter, s32 attack) {
    s32 idx = attack != 0;

    return SMALL(fighter)->kind[idx];
}

s32 Small_GetCost(Fighter *fighter, s32 attack) {
    s32 idx = attack != 0;

    return SMALL(fighter)->ki[idx] * KI_BAR;
}

/* A time in pictures. */
s32 Small_GetTime(Fighter *fighter, s32 attack) {
    s32 idx = attack != 0;

    return SMALL(fighter)->time[idx] * 30.0f;
}

s32 Small_GetAttackBonus(Fighter *fighter, s32 attack) {
    s32 idx = attack != 0;

    return SMALL(fighter)->attackBonus[idx];
}

s32 Small_GetSpeedBonus(Fighter *fighter, s32 attack) {
    s32 idx = attack != 0;

    return SMALL(fighter)->speedBonus[idx];
}

s32 Small_GetDefenseBonus(Fighter *fighter, s32 attack) {
    s32 idx = attack != 0;

    return SMALL(fighter)->defenseBonus[idx];
}

s32 Small_GetBlastBonus(Fighter *fighter, s32 attack) {
    s32 idx = attack != 0;

    return SMALL(fighter)->blastBonus[idx];
}

/* A part of its whole health, given in hundredths. */
s32 Small_GetHealth(Fighter *fighter, s32 attack) {
    s32 idx = attack != 0;

    return Fighter_GetGauge(fighter)->healthMax * SMALL(fighter)->health[idx] / 100;
}

s32 Small_GetKi(Fighter *fighter, s32 attack) {
    s32 idx = attack != 0;

    return SMALL(fighter)->kiGiven[idx];
}

s32 Small_GetDamage(Fighter *fighter, s32 attack) {
    s32 idx = attack != 0;
    s32 value = SMALL(fighter)->damage[idx];
    s32 num = Tech_GetHits(fighter, attack);

    if (num > 1) {
        value /= num;
    }
    return value;
}

s32 Small_GetGuardDamage(Fighter *fighter, s32 attack) {
    s32 idx = attack != 0;
    s32 value = SMALL(fighter)->guardDamage[idx];
    s32 num = Tech_GetHits(fighter, attack);

    if (num > 1) {
        value /= num;
    }
    return value;
}

s32 Small_GetBonusKind(Fighter *fighter, s32 attack) {
    s32 idx = attack != 0;

    return SMALL(fighter)->bonusKind[idx];
}

s32 Small_GetReact(Fighter *fighter, s32 attack) {
    s32 idx = attack != 0;

    return SMALL(fighter)->react[0][idx];
}

#ifdef NON_MATCHING
s32 Small_GetReact100000(Fighter *fighter, s32 attack) {
    s32 idx = attack != 0;
    s32 *react = &SMALL(fighter)->react[0][idx];

    return react[2] != 0 ? react[2] : react[0];
}
#else
INCLUDE_ASM("asm/nonmatchings/battle/fighter_param", Small_GetReact100000);
#endif

s32 Small_GetHitSound(Fighter *fighter, s32 attack) {
    s32 idx = attack != 0;

    return SMALL(fighter)->hitSound[idx];
}

f32 Small_GetPush(Fighter *fighter, s32 attack) {
    s32 idx = attack != 0;

    return KMH(SMALL(fighter)->push[idx]);
}

f32 Small_GetGuardPush(Fighter *fighter, s32 attack) {
    s32 idx = attack != 0;

    return KMH(SMALL(fighter)->guardPush[idx]);
}

s32 Small_GetFlags(Fighter *fighter, s32 attack) {
    s32 idx = attack != 0;

    return SMALL(fighter)->flags[idx];
}

f32 Small_GetSize(Fighter *fighter, s32 attack) {
    s32 idx = attack != 0;

    return SMALL(fighter)->size[idx];
}

f32 Small_GetSpeed(Fighter *fighter, s32 attack) {
    s32 idx = attack != 0;

    return KMH(SMALL(fighter)->speed[idx]);
}

s32 Small_GetPowerMin(Fighter *fighter, s32 attack) {
    s32 idx = attack != 0;

    return SMALL(fighter)->powerMin[idx];
}

s32 Small_GetKiGain(Fighter *fighter, s32 attack) {
    s32 idx = attack != 0;

    return SMALL(fighter)->kiGain[idx] / FRAMES;
}
