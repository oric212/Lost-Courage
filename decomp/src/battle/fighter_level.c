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
    s16 unk0[LEVELS];
    s16 unk64[LEVELS];
    s16 unkC8[LEVELS];
    s16 unk12C[LEVELS];
    s16 unk190[LEVELS];
    s16 unk1F4[LEVELS];
    u8 unk258[LEVELS];
    u8 unk28A[LEVELS];
    s16 unk2BC[LEVELS];
    s16 unk320[LEVELS];
    s16 unk384[LEVELS];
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
s32 func_001F91F8(Fighter *fighter) {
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

s32 func_001F9530(Fighter *fighter) {
    s32 level = Fighter_GetCurMember(fighter)->unkC;

    LIMIT_LEVEL(level)
    return level;
}

s32 func_001F9568(Fighter *fighter) {
    s32 level = Fighter_GetCurMember(fighter)->unk10;

    level += Fighter_GetBonus(fighter, 0);
    LIMIT_LEVEL(level)
    return level;
}

s32 func_001F95C0(Fighter *fighter) {
    s32 level = Fighter_GetCurMember(fighter)->unk14;

    level += Fighter_GetBonus(fighter, 1);
    LIMIT_LEVEL(level)
    return level;
}

s32 func_001F9618(Fighter *fighter) {
    s32 level = Fighter_GetCurMember(fighter)->unk18;

    level += Fighter_GetBonus(fighter, 2);
    LIMIT_LEVEL(level)
    return level;
}

s32 func_001F9670(Fighter *fighter) {
    s32 level = Fighter_GetCurMember(fighter)->unk1C;

    LIMIT_LEVEL(level)
    return level;
}

s32 func_001F96A8(Fighter *fighter) {
    s32 level = Fighter_GetCurMember(fighter)->unk20;

    level += Fighter_GetBonus(fighter, 3);
    LIMIT_LEVEL(level)
    return level;
}

s32 func_001F9700(Fighter *fighter) {
    s32 level = Fighter_GetCurMember(fighter)->unk24;

    level += Fighter_GetBonus(fighter, 3);
    LIMIT_LEVEL(level)
    return level;
}

s32 func_001F9758(Fighter *fighter) {
    return LEVEL_TABLES->unk0[LEVELS - 1 - func_001F9530(fighter)] / FRAMES;
}

s32 func_001F97A8(Fighter *fighter) {
    return LEVEL_TABLES->unk64[LEVELS - 1 - func_001F9530(fighter)] / FRAMES;
}

s32 func_001F97F8(Fighter *fighter) {
    return LEVEL_TABLES->unkC8[LEVELS - 1 - func_001F9530(fighter)] / FRAMES;
}

s32 func_001F9848(Fighter *fighter) {
    return LEVEL_TABLES->unk2BC[LEVELS - 1 - func_001F9670(fighter)] / FRAMES;
}

s32 func_001F9898(Fighter *fighter) {
    s32 level = func_001F9568(fighter);

    return LEVEL_TABLES->unk12C[LEVELS - 1 - level];
}

s32 func_001F98D0(Fighter *fighter) {
    s32 level = func_001F9568(fighter);

    return LEVEL_TABLES->unk190[LEVELS - 1 - level];
}

s32 func_001F9908(Fighter *fighter) {
    s32 level = func_001F9568(fighter);

    return LEVEL_TABLES->unk1F4[LEVELS - 1 - level];
}

s32 func_001F9940(Fighter *fighter) {
    s32 level = func_001F95C0(fighter);

    return LEVEL_TABLES->unk258[LEVELS - 1 - level];
}

s32 func_001F9978(Fighter *fighter) {
    s32 level = func_001F9618(fighter);

    return LEVEL_TABLES->unk28A[LEVELS - 1 - level];
}

s32 func_001F99B0(Fighter *fighter) {
    s32 level = func_001F96A8(fighter);

    return LEVEL_TABLES->unk320[LEVELS - 1 - level];
}

s32 func_001F99E8(Fighter *fighter) {
    s32 level = func_001F9700(fighter);

    return LEVEL_TABLES->unk384[LEVELS - 1 - level];
}
