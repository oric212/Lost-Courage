#include "common.h"
#include "battle/battle_work.h"
#include "battle/chara.h"
#include "battle/fighter.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/* The seven levels of a fighter, with what is added to them for a time, and the values that they give. */

#define BONUS_NUM 4
#define BONUS_MAX 10
#define LEVELS 50
#define FRAMES 30 /* the tables count in thirtieths (guess) */

/* What each level gives; the first entry is for the highest one. */
typedef struct {
    s16 kiGain[LEVELS];
    s16 kiRefill[LEVELS];
    s16 tiredKiGain[LEVELS];
    s16 meleeRate[LEVELS];
    s16 kiDamageRate[LEVELS];
    s16 shotRate[LEVELS];
    u8 defenseRate[LEVELS];
    u8 speedRate[LEVELS];
    s16 stockGain[LEVELS];
    s16 blastRate[LEVELS];
    s16 ultimateRate[LEVELS];
} FighterLevels; /* 0x3E8 */

#define LEVEL_TABLES ((FighterLevels *)gFighterSys->unk1C)

/* Two bytes behind the timers. */
#define BONUS_MARKS(fighter) ((u8 *)&(fighter)->unkAC4[12])

s32 Fighter_GetOldMotion(Fighter *fighter);

void Fighter_ClearBonus4(Fighter *fighter) {
    s32 i;

    for (i = 0; i < BONUS_NUM; i++) {
        fighter->bonus[i].unk4[0] = 0;
        fighter->bonus[i].unk4[1] = 0;
    }
    BONUS_MARKS(fighter)[0] = 0;
}

void Fighter_ClearBonus6(Fighter *fighter) {
    s32 i;

    for (i = 0; i < BONUS_NUM; i++) {
        fighter->bonus[i].unk6[0] = 0;
        fighter->bonus[i].unk6[1] = 0;
    }
    BONUS_MARKS(fighter)[1] = 0;
}

void Fighter_ClearBonus8(Fighter *fighter) {
    s32 i;

    for (i = 0; i < BONUS_NUM; i++) {
        fighter->bonus[i].unk8[0] = 0;
        fighter->bonus[i].unk8[1] = 0;
    }
}

void Fighter_ClearBonusA(Fighter *fighter) {
    s32 i;

    for (i = 0; i < BONUS_NUM; i++) {
        fighter->bonus[i].unkA = 0;
    }
}

/* Clears all of them. */
s32 Fighter_ClearBonuses(Fighter *fighter) {
    s32 i;
    s32 j;

    for (i = 0; i < BONUS_NUM; i++) {
        for (j = 0; j < 2; j++) {
            fighter->bonus[i].unk0[j] = 0;
            fighter->bonus[i].unk2[j] = 0;
            fighter->bonus[i].unk4[j] = 0;
            fighter->bonus[i].unk6[j] = 0;
            fighter->bonus[i].unk8[j] = 0;
            fighter->bonus[i].time[j] = 0;
        }
        fighter->bonus[i].unkA = 0;
    }
}

/* Counts the times down. The end of an attack takes its bonus away (guess). */
void Fighter_UpdateBonus(Fighter *fighter) {
    s32 flags;
    s32 oldFlags;
    s32 i;
    s32 j;

    for (i = 0; i < BONUS_NUM; i++) {
        for (j = 0; j < 2; j++) {
            fighter->bonus[i].time[j]--;
            if (fighter->bonus[i].time[j] <= 0) {
                fighter->bonus[i].time[j] = 0;
                fighter->bonus[i].unk2[j] = 0;
            }
        }
    }
    flags = Motion_GetFlags(Fighter_GetMotion(fighter));
    oldFlags = Motion_GetFlags(Fighter_GetOldMotion(fighter));
    if ((oldFlags & 0x50) == 0x40 && (flags & 0x50) != (oldFlags & 0x50)) {
        Fighter_ClearBonus4(fighter);
    }
}

void Fighter_SetBonus0(Fighter *fighter, s32 idx, s32 which, s32 value, s32 isAdded) {
    if (isAdded) {
        fighter->bonus[idx].unk0[which] += value;
    } else {
        fighter->bonus[idx].unk0[which] = value;
    }
}

void Fighter_SetBonusA(Fighter *fighter, s32 idx, s32 value, s32 isAdded) {
    if (isAdded) {
        fighter->bonus[idx].unkA += value;
    } else {
        fighter->bonus[idx].unkA = value;
    }
}

void Fighter_SetBonus2(Fighter *fighter, s32 idx, s32 which, s32 value, s32 time) {
    fighter->bonus[idx].unk2[which] = value;
    fighter->bonus[idx].time[which] = time;
}

void Fighter_SetBonus4(Fighter *fighter, s32 idx, s32 which, s32 value, s32 isAdded) {
    if (isAdded) {
        fighter->bonus[idx].unk4[which] += value;
    } else {
        fighter->bonus[idx].unk4[which] = value;
    }
}

void Fighter_SetBonus6(Fighter *fighter, s32 idx, s32 which, s32 value) {
    fighter->bonus[idx].unk6[which] = value;
}

void Fighter_SetBonus8(Fighter *fighter, s32 idx, s32 which, s32 value) {
    fighter->bonus[idx].unk8[which] = value;
}

/* All that is added to a level. */
s32 Fighter_GetBonus(Fighter *fighter, s32 idx) {
    FighterBonus *bonus = &fighter->bonus[idx];
    s32 sum = 0;
    s32 i;

    for (i = 0; i < 2; i++) {
        sum += bonus->unk0[i];
        sum += bonus->unk2[i];
        sum += bonus->unk4[i];
        sum += bonus->unk6[i];
        sum += bonus->unk8[i];
    }
    sum += bonus->unkA;
    return sum > BONUS_MAX ? BONUS_MAX : sum;
}

#define LIMIT_LEVEL(level) \
    if (level > LEVELS - 1) { \
        level = LEVELS - 1; \
    } \
    if (level < 0) { \
        level = 0; \
    }

s32 Fighter_GetKiLevel(Fighter *fighter) {
    s32 level = Fighter_GetCurMember(fighter)->kiLevel;

    LIMIT_LEVEL(level)
    return level;
}

s32 Fighter_GetAttackLevel(Fighter *fighter) {
    s32 level = Fighter_GetCurMember(fighter)->attackLevel;

    level += Fighter_GetBonus(fighter, 0);
    LIMIT_LEVEL(level)
    return level;
}

s32 Fighter_GetDefenseLevel(Fighter *fighter) {
    s32 level = Fighter_GetCurMember(fighter)->defenseLevel;

    level += Fighter_GetBonus(fighter, 1);
    LIMIT_LEVEL(level)
    return level;
}

s32 Fighter_GetSpeedLevel(Fighter *fighter) {
    s32 level = Fighter_GetCurMember(fighter)->speedLevel;

    level += Fighter_GetBonus(fighter, 2);
    LIMIT_LEVEL(level)
    return level;
}

s32 Fighter_GetStockLevel(Fighter *fighter) {
    s32 level = Fighter_GetCurMember(fighter)->stockLevel;

    LIMIT_LEVEL(level)
    return level;
}

s32 Fighter_GetBlastLevel(Fighter *fighter) {
    s32 level = Fighter_GetCurMember(fighter)->blastLevel;

    level += Fighter_GetBonus(fighter, 3);
    LIMIT_LEVEL(level)
    return level;
}

s32 Fighter_GetUltimateLevel(Fighter *fighter) {
    s32 level = Fighter_GetCurMember(fighter)->ultimateLevel;

    level += Fighter_GetBonus(fighter, 3);
    LIMIT_LEVEL(level)
    return level;
}

s32 Fighter_GetLevelKiGain(Fighter *fighter) {
    return LEVEL_TABLES->kiGain[LEVELS - 1 - Fighter_GetKiLevel(fighter)] / FRAMES;
}

s32 Fighter_GetLevelKiRefill(Fighter *fighter) {
    return LEVEL_TABLES->kiRefill[LEVELS - 1 - Fighter_GetKiLevel(fighter)] / FRAMES;
}

s32 Fighter_GetLevelTiredKiGain(Fighter *fighter) {
    return LEVEL_TABLES->tiredKiGain[LEVELS - 1 - Fighter_GetKiLevel(fighter)] / FRAMES;
}

s32 Fighter_GetLevelStockGain(Fighter *fighter) {
    return LEVEL_TABLES->stockGain[LEVELS - 1 - Fighter_GetStockLevel(fighter)] / FRAMES;
}

s32 Fighter_GetMeleeRate(Fighter *fighter) {
    s32 level = Fighter_GetAttackLevel(fighter);

    return LEVEL_TABLES->meleeRate[LEVELS - 1 - level];
}

s32 Fighter_GetKiDamageRate(Fighter *fighter) {
    s32 level = Fighter_GetAttackLevel(fighter);

    return LEVEL_TABLES->kiDamageRate[LEVELS - 1 - level];
}

s32 Fighter_GetShotRate(Fighter *fighter) {
    s32 level = Fighter_GetAttackLevel(fighter);

    return LEVEL_TABLES->shotRate[LEVELS - 1 - level];
}

s32 Fighter_GetDefenseRate(Fighter *fighter) {
    s32 level = Fighter_GetDefenseLevel(fighter);

    return LEVEL_TABLES->defenseRate[LEVELS - 1 - level];
}

s32 Fighter_GetSpeedRate(Fighter *fighter) {
    s32 level = Fighter_GetSpeedLevel(fighter);

    return LEVEL_TABLES->speedRate[LEVELS - 1 - level];
}

s32 Fighter_GetBlastRate(Fighter *fighter) {
    s32 level = Fighter_GetBlastLevel(fighter);

    return LEVEL_TABLES->blastRate[LEVELS - 1 - level];
}

s32 Fighter_GetUltimateRate(Fighter *fighter) {
    s32 level = Fighter_GetUltimateLevel(fighter);

    return LEVEL_TABLES->ultimateRate[LEVELS - 1 - level];
}
