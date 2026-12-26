#include "common.h"
#include "battle/battle_work.h"
#include "battle/chara.h"
#include "battle/fighter.h"
#include "game/game_work.h"
#include "sys/vu0.h"

/* What a fighter's motion belongs to, the clock of the fight, random numbers, and shaking of the controller. */

#define STAGE_4 4 /* BattleSetup.stageLoaded */
#define WAIT_MAX 150
#define FPS 30.0f

#define SHAKE_TURN 37.69911f /* six waves in a second */
#define SHAKE_MAX 127.0f

#define BATTLE_FLAG_NO_SHAKE 0x400000000 /* guess */

#define PICTURES 6 /* costumes of a character (guess) */

/* The first motions of six groups of five. */
#define IS_GROUP(motion, first) ((motion) >= (first) && (motion) < (first) + 5)

/* The part of Fighter from 0x13C on. */
typedef struct {
    f32 power;
    s32 time;      /* pictures left for the large motor */
    s32 smallTime; /* and for the small one */
    s32 count;
    s32 smallCount;
} FighterShake; /* 0x14 */

#define SHAKE(fighter) ((FighterShake *)(fighter)->unk13C)

typedef struct {
    u8 unk0[0x254];
    s32 side;
} StateView;

typedef struct {
    u8 unk0[0x600];
    StateView *view;
} StateViewWork;

extern StateViewWork *gBattleView;

s32 Fighter_IsDown(Fighter *fighter);
void PadVib_Add(s32 port, s32 large, s32 small); /* sets the motors */
void Fighter_ShakeLarge(Fighter *fighter, f32 power, f32 time);
void Fighter_ShakeSmall(Fighter *fighter, f32 time);
s32 CharaInfo_GetFusionPartner(Fighter *fighter, s32 arg1, s32 idx);
s32 Large_GetFlags(Fighter *fighter, s32 attack);
s32 Large_GetDamage(Fighter *fighter, s32 attack, u8 arg2); /* the damage of an attack */
s32 Large_GetGuardDamage(Fighter *fighter, s32 attack, u8 arg2);
f32 Large_GetChargeRate(Fighter *fighter, s32 attack);

s32 Fighter_GetTechNum(Fighter *fighter) {
    s32 flags = Motion_GetFlags(Fighter_GetMotion(fighter));

    switch (Fighter_GetState(fighter)) {
    case 0xDE:
        return 0;
    case 0xDF:
        return 1;
    case 0xE0:
        return 2;
    case 0xE1:
        return 3;
    case 0xE2:
        return 4;
    }
    if (flags & 0x4000000) {
        return 2;
    }
    if (flags & 0x8000000) {
        return 3;
    }
    if (flags & 0x10000000) {
        return 4;
    }
    if (flags & 0x20000000) {
        return 0;
    }
    if (flags & 0x40000000) {
        return 1;
    }
    return -1;
}

/* The damage of an attack with all that changes it. */
s32 Fighter_GetLargeDamage(Fighter *fighter, s32 attack, u8 arg2, u8 arg3) {
    s32 damage;

    if (arg2) {
        damage = Large_GetGuardDamage(fighter, attack, arg3);
    } else {
        damage = Large_GetDamage(fighter, attack, arg3);
    }
    if (Fighter_IsBit(fighter, 7, 0x20000)) {
        damage -= damage * 4 / 10;
    } else if (Fighter_IsBit(fighter, 0, 0x800) && attack != 4) {
        damage += damage / 5;
    }
    if (Large_GetFlags(fighter, attack) & 0x40000) {
        f32 power = *(f32 *)&fighter->unkAC4[0];

        if (power > 0.0f) {
            damage = damage * ((power - 1.0f) * 0.5f + 1.0f);
        }
    }
    return damage + damage * (fighter->unkA30[0][0] * (Large_GetChargeRate(fighter, attack) - 1.0f));
}

/* Which of the five the current motion is. */
s32 Fighter_GetRushStep(Fighter *fighter) {
    s32 motion = Fighter_GetMotion(fighter);

    if (IS_GROUP(motion, 0x133)) {
        return motion - 0x133;
    }
    if (IS_GROUP(motion, 0x155)) {
        return motion - 0x155;
    }
    if (IS_GROUP(motion, 0x177)) {
        return motion - 0x177;
    }
    if (IS_GROUP(motion, 0x138)) {
        return motion - 0x138;
    }
    if (IS_GROUP(motion, 0x15A)) {
        return motion - 0x15A;
    }
    if (IS_GROUP(motion, 0x17C)) {
        return motion - 0x17C;
    }
    return 0;
}

s32 Fighter_GetFormIdx(Fighter *fighter) {
    switch (Fighter_GetState(fighter)) {
    case 0x2E:
        return 0;
    case 0x2F:
        return 1;
    case 0x30:
        return 2;
    case 0x31:
        return 3;
    }
    return -1;
}

s32 Fighter_GetFusionIdx(Fighter *fighter) {
    switch (Fighter_GetState(fighter)) {
    case 0x34:
    case 0x37:
        return 0;
    case 0x35:
    case 0x38:
        return 1;
    case 0x36:
    case 0x39:
        return 2;
    }
    return -1;
}

/* Looks for a partner in the team that can still fight, for an attack of two (guess). */
s32 Fighter_FindFusionPartner(Fighter *fighter, s32 idx, s32 *chara, s32 *variant) {
    s32 i;
    s32 j;

    for (i = 0; i < fighter->memberNum; i++) {
        if (Fighter_GetMemberGauge(fighter, i)->health > 0 && Fighter_GetMemberGauge(fighter, i)->isBodyChanged == 0) {
            for (j = 0; j < PICTURES; j++) {
                if (Fighter_GetMember(fighter, i)->chara == CharaInfo_GetFusionPartner(fighter, idx, j)) {
                    if (chara != NULL) {
                        *chara = Fighter_GetMember(fighter, i)->chara;
                    }
                    if (variant != NULL) {
                        *variant = Fighter_GetMember(fighter, i)->variant;
                    }
                    return 1;
                }
            }
        }
    }
    return 0;
}

/* Is the current view the fighter's? */
s32 Fighter_IsViewed(Fighter *fighter) {
    if (gBattle->flags & BATTLE_FLAG_SPLIT) {
        return 1;
    }
    return fighter->side == gBattleView->view->side;
}

/* Is it out of health? */
s32 Fighter_IsDown(Fighter *fighter) {
    return Fighter_GetGauge(fighter)->health <= 0;
}

s32 Fighter_CanAct(Fighter *fighter) {
    if (Fighter_IsDown(fighter) || Fighter_IsBit(fighter, 0, 0x4000)) {
        return 0;
    }
    return fighter->stunTime <= 0;
}

s32 Fight_IsRingStage(void) {
    return gBattle->setup.stageLoaded == STAGE_4;
}

/* Makes the fight wait on that stage. */
void Fight_AddRingWait(s32 time) {
    if (gBattle->setup.stageLoaded == STAGE_4 && gFighterSys != NULL) {
        gFighterSys->wait += time;
        if (gFighterSys->wait > WAIT_MAX) {
            gFighterSys->wait = WAIT_MAX;
        }
    }
}

/* Sets the start of the random numbers. */
void FightRand_SetSeed(f32 seed) {
    gFighterSys->unkC = seed;
    gFighterSys->unk10 = seed;
}

f32 FightRand_GetSeed(void) {
    return gFighterSys->unkC;
}

/* The next random number, as the bits of a float. */
s32 FightRand_Bits(void) {
    if (gBattle->flags & 0x3800) {
        return 0;
    }
    if (gFighterSys->unk10 == 0.0f) {
        gFighterSys->unk10 = 0.5f;
    }
    gFighterSys->unk10 = gFighterSys->unk10 * 3.9999f * (1.0f - gFighterSys->unk10);
    return *(s32 *)&gFighterSys->unk10;
}

/* The same from 0 to 1. */
f32 FightRand_Float(void) {
    if (gBattle->flags & 0x3800) {
        return 0.0f;
    }
    if (gFighterSys->unk10 == 0.0f) {
        gFighterSys->unk10 = 0.5f;
    }
    gFighterSys->unk10 = gFighterSys->unk10 * 3.9999f * (1.0f - gFighterSys->unk10);
    return gFighterSys->unk10;
}

/* The pictures since the fight began. */
s32 FightClock_GetFrame(void) {
    return gFighterSys->frame;
}

/* A number below another one, out of the clock. */
s32 FightClock_Mod(s32 num) {
    if (num < 1) {
        num = 1;
    }
    return gFighterSys->frame % num;
}

/* How hard the controller shakes. */
void Fighter_ShakeLarge(Fighter *fighter, f32 power, f32 time) {
    FighterShake *shake = SHAKE(fighter);

    if (power > 1.0f) {
        power = 1.0f;
    }
    if (shake->time <= 0 || power > shake->power) {
        shake->power = power;
        shake->time = time * FPS;
    }
}

/* And how long. */
void Fighter_ShakeSmall(Fighter *fighter, f32 time) {
    FighterShake *shake = SHAKE(fighter);
    s32 frames = time * FPS;

    if (shake->smallTime < frames) {
        shake->smallTime = frames;
    }
}

void Fighter_Shake(Fighter *fighter, f32 power, f32 time) {
    Fighter_ShakeLarge(fighter, power, time);
    Fighter_ShakeSmall(fighter, time);
}

/* The motors of the controller. */
void Fighter_UpdateShake(Fighter *fighter) {
    FighterShake *shake = SHAKE(fighter);
    s32 port = fighter->port;
    s32 large;
    s32 small;
    s32 time;
    s32 smallTime;

    if (gBattle->flags & BATTLE_FLAG_NO_SHAKE) {
        return;
    }
    if (gBattle->side[fighter->side].unk1C4) {
        shake->time = 0;
        shake->smallTime = 0;
        return;
    }
    large = 0;
    small = 0;
    if (shake->time > 0) {
        f32 half = 0.5f;
        f32 wave = sinf(shake->count * SHAKE_TURN / 30.0f) * half + half;

        large = shake->power * SHAKE_MAX * (wave * half + half);
        shake->count++;
    } else {
        shake->count = 0;
    }
    if (shake->smallTime > 0) {
        if (shake->smallCount & 1) {
            small = 0;
        } else {
            small = 1;
        }
        shake->smallCount++;
    } else {
        shake->smallCount = 0;
    }
    PadVib_Add(port, large, small);
    time = shake->time - 1;
    if (time < 0) {
        time = 0;
    }
    smallTime = shake->smallTime - 1;
    if (smallTime < 0) {
        smallTime = 0;
    }
    shake->time = time;
    shake->smallTime = smallTime;
}
