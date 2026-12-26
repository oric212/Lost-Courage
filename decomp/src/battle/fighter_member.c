#include "common.h"
#include "battle/battle_work.h"
#include "battle/chara.h"
#include "battle/fighter.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/* The members of a fighter's team, and their health and ki. */

#define MOTION_100000 0x100000

#define UNK1C_MAX 30000
#define DAMAGE_MAX 99999
#define HITS_MAX 99

/* The damage of a series of hits, at 0xBC0 of Fighter. */
typedef struct {
    s32 value;
    s32 num;
    s32 time; /* in pictures */
    s32 shownValue;
    s32 shownNum;
    u8 isNew;
    u8 isGuarded; /* guess */
} FighterDamage;

#define DAMAGE(fighter) ((FighterDamage *)&(fighter)->unkB94[0x2C])

s32 Fighter_GetDefenseRate(Fighter *fighter);
void VanishFx_Create(s32 side);
void VanishFx_End(s32 side);
void VanishFx_Forget(s32 side);
void Fighter_ChooseNextMember(Fighter *fighter);
void Fighter_ClearItemFlag(Fighter *fighter, u64 mask);
s32 FightClock_Mod(s32 num);
f32 CharaInfo_GetDamageRate(Fighter *fighter);

/* By its place in the order of the team. */
FighterMember *Fighter_GetMember(Fighter *fighter, s32 idx) {
    return &fighter->member[fighter->order[idx]];
}

FighterMember *Fighter_GetCurMember(Fighter *fighter) {
    return Fighter_GetMember(fighter, fighter->curMember);
}

FighterMember *Fighter_FindMember(Fighter *fighter, s32 chara) {
    s32 i;

    for (i = 0; i < fighter->memberNum; i++) {
        if (Fighter_GetMember(fighter, i)->chara == chara) {
            return Fighter_GetMember(fighter, i);
        }
    }
    return NULL;
}

FighterGauge *Fighter_GetMemberGauge(Fighter *fighter, s32 idx) {
    return &Fighter_GetMember(fighter, idx)->gauge;
}

FighterGauge *Fighter_GetGauge(Fighter *fighter) {
    return &Fighter_GetCurMember(fighter)->gauge;
}

/* Adds a member; returns its place, or -1. */
s32 Fighter_AddMember(Fighter *fighter, s32 chara, s32 variant) {
    s32 place = -1;
    s32 i;

    if (fighter->memberNum >= BATTLE_TEAM_MAX) {
        return -1;
    }
    for (i = 0; i < BATTLE_TEAM_MAX; i++) {
        if (fighter->order[i] < 0) {
            place = i;
            break;
        }
    }
    if (place < 0) {
        return -1;
    }
    for (i = 0; i < BATTLE_TEAM_MAX; i++) {
        if (!fighter->member[i].isUsed) {
            fighter->member[i].isUsed = 1;
            fighter->order[place] = i;
            fighter->memberNum++;
            Fighter_GetMember(fighter, place)->chara = chara;
            Fighter_GetMember(fighter, place)->variant = variant;
            return place;
        }
    }
    return -1;
}

/* The place of a member, or -1. */
s32 Fighter_FindMemberPlace(Fighter *fighter, s32 chara) {
    s32 i;

    for (i = 0; i < fighter->memberNum; i++) {
        if (Fighter_GetMember(fighter, i)->chara == chara) {
            return i;
        }
    }
    return -1;
}

/* Takes a member out of the team. */
void Fighter_RemoveMember(Fighter *fighter, s32 chara) {
    s32 place = Fighter_FindMemberPlace(fighter, chara);
    s32 i;

    if (place >= 0) {
        Fighter_GetMember(fighter, place)->chara = -1;
        Fighter_GetMember(fighter, place)->isUsed = 0;
        for (i = place; i < BATTLE_TEAM_MAX - 1; i++) {
            fighter->order[i] = fighter->order[i + 1];
        }
        fighter->order[BATTLE_TEAM_MAX - 1] = -1;
        fighter->memberNum--;
        if (place < fighter->curMember) {
            fighter->curMember--;
        }
        if (place < fighter->nextMember) {
            fighter->nextMember--;
        }
    }
}

void Fighter_SetCurMember(Fighter *fighter, s32 place) {
    fighter->curMember = place;
}

/* How many members have health left. */
s32 Fighter_CountLiving(Fighter *fighter) {
    s32 num = 0;
    s32 i;

    for (i = 0; i < fighter->memberNum; i++) {
        num += Fighter_GetMemberGauge(fighter, i)->health > 0;
    }
    return num;
}

/* The member that is chosen to come next. */
s32 Fighter_GetNextMember(Fighter *fighter) {
    if (Fighter_GetMemberGauge(fighter, fighter->nextMember) == NULL) {
        Fighter_ChooseNextMember(fighter);
    }
    if (fighter->nextMember == fighter->curMember) {
        Fighter_ChooseNextMember(fighter);
    }
    return fighter->nextMember;
}

/* Chooses the next one that can fight. */
void Fighter_ChooseNextMember(Fighter *fighter) {
    s32 place;
    s32 i;

    for (i = 0; i < fighter->memberNum; i++) {
        s32 num = fighter->memberNum;

        place = (fighter->nextMember + i + 1) % num;
        if (place != fighter->curMember && Fighter_GetMemberGauge(fighter, place)->health > 0) {
            fighter->nextMember = place;
            return;
        }
    }
}

/* Chooses the one before. */
void Fighter_ChoosePrevMember(Fighter *fighter) {
    s32 place;
    s32 i;

    for (i = fighter->memberNum - 1; i >= 0; i--) {
        s32 num = fighter->memberNum;

        place = (fighter->nextMember + i) % num;
        if (place != fighter->curMember && Fighter_GetMemberGauge(fighter, place)->health > 0) {
            fighter->nextMember = place;
            return;
        }
    }
}

/* One point of health stays. */
#define SPARE(gauge, damage) \
    if (damage > gauge->health - 1) { \
        damage = gauge->health - 1; \
    }

/* How long the damage is shown. */
#define SET_DAMAGE_TIME(hit) \
    hit->time = (s32)(hit->value * 30.0f * 0.0001f) + 30; \
    if (hit->time > 90) { \
        hit->time = 90; \
    }

/* Takes health away; returns how much. */
s32 Fighter_TakeHealth(Fighter *fighter, s32 value, s32 bits) {
    FighterDamage *hit = DAMAGE(fighter);
    FighterGauge *gauge = Fighter_GetGauge(fighter);
    s32 old = gauge->health;
    s32 damage = value;
    s32 health;
    s32 rest;
    s32 isLast;

    if (!(bits & 0x8000) && (Motion_GetFlags(Fighter_GetMotion(fighter)) & MOTION_100000)) {
        damage /= 2;
    }
    if (!(bits & 1)) {
        s32 level = Fighter_GetDefenseRate(fighter);
        s32 whole = 100;

        damage = damage * level / whole;
        damage = damage * CharaInfo_GetDamageRate(fighter);
    }
    if (damage <= 0) {
        if (!(bits & 0x10000)) {
            return 0;
        }
        damage = 0;
    }
    if (!Fighter_IsBit(fighter, 0, 0x400000) && !(bits & 0x40)) {
        return 0;
    }
    if (!(bits & 2) && damage >= 10) {
        s32 step = 10;

        rest = damage % step;
        if (rest != 0) {
            damage = damage - rest + 10;
        }
    }
    if (gBattle->setup.mode == 4 || gBattle->setup.mode == 5) {
        SPARE(gauge, damage)
    }
    if (Fighter_HasItemFlag(fighter, 0x400)) {
        if (damage > gauge->health - 1) {
            damage = gauge->health - 1;
            Fighter_ClearItemFlag(fighter, 0x400);
        }
    }
    isLast = Fighter_HasItemFlag(fighter, 0x10000);
    health = gauge->health;
    if (isLast) {
        if (damage > health - 1) {
            damage = health - 1;
            Fighter_ClearItemFlag(fighter, 0x10000);
            fighter->unk1514[5] = 90;
            health = gauge->health;
        }
    }
    if (bits & 4) {
        if (damage > health - 1) {
            damage = health - 1;
        }
        if (Fighter_HasItemFlag(fighter, 0x20000000)) {
            damage = 0;
        }
        health = gauge->health;
    }
    gauge->health = health - damage;
    if (bits & 8) {
        if ((damage > 0 || (bits & 0x10000)) && !(bits & 0x10)) {
            hit->value += damage;
            if (!(bits & 0x20)) {
                SET_DAMAGE_TIME(hit)
            }
            hit->isNew = 1;
        }
    } else if (damage > 0 || (bits & 0x10000)) {
        hit->num++;
        if (hit->num > HITS_MAX) {
            hit->num = HITS_MAX;
        }
        hit->value += damage;
        SET_DAMAGE_TIME(hit)
        hit->isNew = 1;
    }
    if (hit->value > DAMAGE_MAX) {
        hit->value = DAMAGE_MAX;
    }
    hit->shownValue = hit->value;
    hit->shownNum = hit->num;
    hit->isGuarded = (bits & 4) != 0;
    health = gauge->health;
    if (health < 0) {
        gauge->health = 0;
        health = 0;
    }
    if (old > 0 && health == 0) {
        if (bits & 0x80) {
            Fighter_SetBit(fighter, 0x10, 4, 1);
        }
        if (bits & 0x100) {
            Fighter_SetBit(fighter, 0x10, 4, 1);
        }
        if (bits & 0x200) {
            Fighter_SetBit(fighter, 0x10, 2, 1);
        }
        if (bits & 0x400) {
            Fighter_SetBit(fighter, 0x10, 2, 1);
        }
        if (bits & 0x800) {
            Fighter_SetBit(fighter, 0x10, 1, 1);
        }
        if (bits & 0x1000) {
            Fighter_SetBit(fighter, 0x10, 8, 1);
        }
        if (bits & 0x2000) {
            Fighter_SetBit(fighter, 0x10, 0x10, 1);
        }
        if (bits & 0x4000) {
            Fighter_SetBit(fighter, 0x10, 0x20, 1);
        }
    }
    if (fighter->mostDamage < hit->value) {
        fighter->mostDamage = hit->value;
    }
    if (fighter->mostHits < hit->num) {
        fighter->mostHits = hit->num;
    }
    if (damage > 0) {
        fighter->unk1464 = 1;
    }
    if (gauge->health == 0) {
        gauge->ki = 0;
        gauge->stock = 0;
        gauge->maxPower = 0;
        fighter->stunTime = 0;
        Fighter_SetBit(fighter, 0, 0x4000, 0);
    }
    return old - health;
}

void Fighter_AddHealth(Fighter *fighter, s32 value) {
    FighterGauge *gauge = Fighter_GetGauge(fighter);

    if (value > 0) {
        gauge->health += value;
        if (gauge->health > gauge->healthMax) {
            gauge->health = gauge->healthMax;
        }
    }
}

void Fighter_AddKi(Fighter *fighter, s32 value) {
    FighterGauge *gauge = Fighter_GetGauge(fighter);

    if (value > 0) {
        gauge->ki += value;
        if (gauge->ki > gauge->kiMax) {
            gauge->ki = gauge->kiMax;
        }
    }
}

s32 Fighter_HasKi(Fighter *fighter, s32 value) {
    if (Fighter_GetGauge(fighter)->ki < value) {
        return 0;
    }
    return 1;
}

/* Takes ki away; returns 1 when there was not enough. */
s32 Fighter_TakeKi(Fighter *fighter, s32 value, s32 isForced) {
    FighterGauge *gauge = Fighter_GetGauge(fighter);
    s32 isEmpty = 0;

    if (!isForced && Fighter_IsBit(fighter, 0, 0x800)) {
        return 0;
    }
    gauge->ki -= value;
    if (gauge->ki < 0) {
        gauge->ki = 0;
        isEmpty = 1;
    }
    gauge->maxPower = 0;
    return isEmpty;
}

/* Takes ki away; returns how much. */
s32 Fighter_DrainKi(Fighter *fighter, s32 value) {
    FighterGauge *gauge = Fighter_GetGauge(fighter);
    s32 old;
    s32 ki;

    if (value <= 0) {
        return 0;
    }
    old = gauge->ki;
    gauge->maxPower = 0;
    ki = old - value;
    if (ki < 0) {
        ki = 0;
    }
    gauge->ki = ki;
    return old - ki;
}

void Fighter_AddStock(Fighter *fighter, s32 value) {
    FighterGauge *gauge = Fighter_GetGauge(fighter);

    gauge->stock += value;
    if (gauge->stock > gauge->stockMax) {
        gauge->stock = gauge->stockMax;
        Fighter_SetBit(fighter, 0x10, 0x20000000, 1);
    }
}

s32 Fighter_HasStock(Fighter *fighter, s32 value) {
    if (Fighter_GetGauge(fighter)->stock < value) {
        return 0;
    }
    return 1;
}

void Fighter_TakeStock(Fighter *fighter, s32 value) {
    FighterGauge *gauge = Fighter_GetGauge(fighter);
    s32 rest = gauge->stock - value;

    if (rest < 0) {
        rest = 0;
    }
    gauge->stock = rest;
}

void Fighter_AddMaxPower(Fighter *fighter, s32 value) {
    FighterGauge *gauge = Fighter_GetGauge(fighter);

    gauge->maxPower += value;
    if (gauge->maxPower > UNK1C_MAX) {
        gauge->maxPower = UNK1C_MAX;
    }
}

void Fighter_TakeMaxPower(Fighter *fighter, s32 value) {
    FighterGauge *gauge = Fighter_GetGauge(fighter);
    s32 rest = gauge->maxPower - value;

    if (rest < 0) {
        rest = 0;
    }
    gauge->maxPower = rest;
}

/* Health from 0 to 1. */
f32 Fighter_GetHealthRate(Fighter *fighter) {
    FighterGauge *gauge = Fighter_GetGauge(fighter);

    if (gauge->healthMax <= 0) {
        return 0.0f;
    }
    return (f32)gauge->health / (f32)gauge->healthMax;
}

/* Ki from 0 to 1. */
f32 Fighter_GetKiRate(Fighter *fighter) {
    FighterGauge *gauge = Fighter_GetGauge(fighter);

    if (gauge->kiMax <= 0) {
        return 0.0f;
    }
    return (f32)gauge->ki / (f32)gauge->kiMax;
}

s32 Fighter_IsHealthFull(Fighter *fighter) {
    FighterGauge *gauge = Fighter_GetGauge(fighter);

    if (gauge->health < gauge->healthMax) {
        return 0;
    }
    return 1;
}

s32 Fighter_IsKiFull(Fighter *fighter) {
    FighterGauge *gauge = Fighter_GetGauge(fighter);

    if (gauge->ki < gauge->kiMax) {
        return 0;
    }
    return 1;
}

s32 Fighter_IsMaxPowerFull(Fighter *fighter) {
    if (Fighter_GetGauge(fighter)->maxPower < UNK1C_MAX) {
        return 0;
    }
    return 1;
}

s32 Fighter_IsHealthEmpty(Fighter *fighter) {
    return Fighter_GetGauge(fighter)->health <= 0;
}

s32 Fighter_IsKiEmpty(Fighter *fighter) {
    return Fighter_GetGauge(fighter)->ki <= 0;
}

s32 Fighter_IsMaxPowerEmpty(Fighter *fighter) {
    return Fighter_GetGauge(fighter)->maxPower <= 0;
}

/* Bits of the one in play. */
s32 Fighter_HasItemFlag(Fighter *fighter, u64 mask) {
    return (Fighter_GetCurMember(fighter)->itemFlags & mask) != 0;
}

void Fighter_ClearItemFlag(Fighter *fighter, u64 mask) {
    Fighter_GetCurMember(fighter)->itemFlags &= ~mask;
}

/* The gauge of a side's fighter, NULL outside of a fight. */
FighterGauge *Side_GetGauge(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        return Fighter_GetGauge(Fighter_Get(side));
    }
    return NULL;
}

/* That of the member that comes next. */
FighterGauge *Side_GetNextGauge(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        Fighter *fighter = Fighter_Get(side);

        return Fighter_GetMemberGauge(fighter, Fighter_GetNextMember(fighter));
    }
    return NULL;
}

s32 Melee_PickSound(s32 kind) {
    switch (kind) {
    case 1:
    case 2:
    case 3:
    case 4:
        return FightClock_Mod(2);
    case 5:
    case 9:
    case 10:
    case 11:
    case 12:
        return FightClock_Mod(3) + 6;
    case 6:
        return 0x28;
    case 7:
        return 0x29;
    case 8:
        return 0x2A;
    case 0:
    default:
        return -1;
    }
}

void FighterFx_UpdateVanish(Fighter *fighter) {
    s64 bits = fighter->input.fxBits;

    if (bits & 1) {
        VanishFx_Create(fighter->side);
    }
    if (bits & 2) {
        VanishFx_End(fighter->side);
    }
    if (bits & 4) {
        VanishFx_Forget(fighter->side);
    }
}
