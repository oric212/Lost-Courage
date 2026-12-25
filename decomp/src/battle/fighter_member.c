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

s32 func_001F9940(Fighter *fighter);
void VanishFx_Create(s32 side);
void VanishFx_End(s32 side);
void VanishFx_Forget(s32 side);
void func_002031E0(Fighter *fighter);
void func_00203C88(Fighter *fighter, u64 mask);
s32 FightClock_Mod(s32 num);
f32 CharaInfo_GetDamageRate(Fighter *fighter);

/* By its place in the order of the team. */
FighterMember *Fighter_GetMember(Fighter *fighter, s32 idx) {
    return &fighter->member[fighter->order[idx]];
}

FighterMember *Fighter_GetCurMember(Fighter *fighter) {
    return Fighter_GetMember(fighter, fighter->unk1180);
}

FighterMember *func_00202DD8(Fighter *fighter, s32 chara) {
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
s32 func_00202EA0(Fighter *fighter, s32 chara, s32 variant) {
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
        if (!fighter->member[i].unk8) {
            fighter->member[i].unk8 = 1;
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
s32 func_00202FC8(Fighter *fighter, s32 chara) {
    s32 i;

    for (i = 0; i < fighter->memberNum; i++) {
        if (Fighter_GetMember(fighter, i)->chara == chara) {
            return i;
        }
    }
    return -1;
}

/* Takes a member out of the team. */
void func_00203040(Fighter *fighter, s32 chara) {
    s32 place = func_00202FC8(fighter, chara);
    s32 i;

    if (place >= 0) {
        Fighter_GetMember(fighter, place)->chara = -1;
        Fighter_GetMember(fighter, place)->unk8 = 0;
        for (i = place; i < BATTLE_TEAM_MAX - 1; i++) {
            fighter->order[i] = fighter->order[i + 1];
        }
        fighter->order[BATTLE_TEAM_MAX - 1] = -1;
        fighter->memberNum--;
        if (place < fighter->unk1180) {
            fighter->unk1180--;
        }
        if (place < fighter->unk118C) {
            fighter->unk118C--;
        }
    }
}

void func_00203110(Fighter *fighter, s32 place) {
    fighter->unk1180 = place;
}

/* How many members have health left. */
s32 func_00203118(Fighter *fighter) {
    s32 num = 0;
    s32 i;

    for (i = 0; i < fighter->memberNum; i++) {
        num += Fighter_GetMemberGauge(fighter, i)->health > 0;
    }
    return num;
}

/* The member that is chosen to come next. */
s32 func_00203188(Fighter *fighter) {
    if (Fighter_GetMemberGauge(fighter, fighter->unk118C) == NULL) {
        func_002031E0(fighter);
    }
    if (fighter->unk118C == fighter->unk1180) {
        func_002031E0(fighter);
    }
    return fighter->unk118C;
}

/* Chooses the next one that can fight. */
void func_002031E0(Fighter *fighter) {
    s32 place;
    s32 i;

    for (i = 0; i < fighter->memberNum; i++) {
        s32 num = fighter->memberNum;

        place = (fighter->unk118C + i + 1) % num;
        if (place != fighter->unk1180 && Fighter_GetMemberGauge(fighter, place)->health > 0) {
            fighter->unk118C = place;
            return;
        }
    }
}

/* Chooses the one before. */
void func_00203280(Fighter *fighter) {
    s32 place;
    s32 i;

    for (i = fighter->memberNum - 1; i >= 0; i--) {
        s32 num = fighter->memberNum;

        place = (fighter->unk118C + i) % num;
        if (place != fighter->unk1180 && Fighter_GetMemberGauge(fighter, place)->health > 0) {
            fighter->unk118C = place;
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
s32 func_00203310(Fighter *fighter, s32 value, s32 bits) {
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
        s32 level = func_001F9940(fighter);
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
    if (func_00203C58(fighter, 0x400)) {
        if (damage > gauge->health - 1) {
            damage = gauge->health - 1;
            func_00203C88(fighter, 0x400);
        }
    }
    isLast = func_00203C58(fighter, 0x10000);
    health = gauge->health;
    if (isLast) {
        if (damage > health - 1) {
            damage = health - 1;
            func_00203C88(fighter, 0x10000);
            fighter->unk1514[5] = 90;
            health = gauge->health;
        }
    }
    if (bits & 4) {
        if (damage > health - 1) {
            damage = health - 1;
        }
        if (func_00203C58(fighter, 0x20000000)) {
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
    if (fighter->unk145C < hit->value) {
        fighter->unk145C = hit->value;
    }
    if (fighter->unk1460 < hit->num) {
        fighter->unk1460 = hit->num;
    }
    if (damage > 0) {
        fighter->unk1464 = 1;
    }
    if (gauge->health == 0) {
        gauge->ki = 0;
        gauge->unk14 = 0;
        gauge->unk1C = 0;
        fighter->unkB74 = 0;
        Fighter_SetBit(fighter, 0, 0x4000, 0);
    }
    return old - health;
}

void func_002037C8(Fighter *fighter, s32 value) {
    FighterGauge *gauge = Fighter_GetGauge(fighter);

    if (value > 0) {
        gauge->health += value;
        if (gauge->health > gauge->healthMax) {
            gauge->health = gauge->healthMax;
        }
    }
}

void func_00203810(Fighter *fighter, s32 value) {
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
    gauge->unk1C = 0;
    return isEmpty;
}

/* Takes ki away; returns how much. */
s32 func_00203918(Fighter *fighter, s32 value) {
    FighterGauge *gauge = Fighter_GetGauge(fighter);
    s32 old;
    s32 ki;

    if (value <= 0) {
        return 0;
    }
    old = gauge->ki;
    gauge->unk1C = 0;
    ki = old - value;
    if (ki < 0) {
        ki = 0;
    }
    gauge->ki = ki;
    return old - ki;
}

void func_00203968(Fighter *fighter, s32 value) {
    FighterGauge *gauge = Fighter_GetGauge(fighter);

    gauge->unk14 += value;
    if (gauge->unk14 > gauge->unk18) {
        gauge->unk14 = gauge->unk18;
        Fighter_SetBit(fighter, 0x10, 0x20000000, 1);
    }
}

s32 func_002039E0(Fighter *fighter, s32 value) {
    if (Fighter_GetGauge(fighter)->unk14 < value) {
        return 0;
    }
    return 1;
}

void func_00203A10(Fighter *fighter, s32 value) {
    FighterGauge *gauge = Fighter_GetGauge(fighter);
    s32 rest = gauge->unk14 - value;

    if (rest < 0) {
        rest = 0;
    }
    gauge->unk14 = rest;
}

void func_00203A48(Fighter *fighter, s32 value) {
    FighterGauge *gauge = Fighter_GetGauge(fighter);

    gauge->unk1C += value;
    if (gauge->unk1C > UNK1C_MAX) {
        gauge->unk1C = UNK1C_MAX;
    }
}

void func_00203A90(Fighter *fighter, s32 value) {
    FighterGauge *gauge = Fighter_GetGauge(fighter);
    s32 rest = gauge->unk1C - value;

    if (rest < 0) {
        rest = 0;
    }
    gauge->unk1C = rest;
}

/* Health from 0 to 1. */
f32 func_00203AC8(Fighter *fighter) {
    FighterGauge *gauge = Fighter_GetGauge(fighter);

    if (gauge->healthMax <= 0) {
        return 0.0f;
    }
    return (f32)gauge->health / (f32)gauge->healthMax;
}

/* Ki from 0 to 1. */
f32 func_00203B10(Fighter *fighter) {
    FighterGauge *gauge = Fighter_GetGauge(fighter);

    if (gauge->kiMax <= 0) {
        return 0.0f;
    }
    return (f32)gauge->ki / (f32)gauge->kiMax;
}

s32 func_00203B58(Fighter *fighter) {
    FighterGauge *gauge = Fighter_GetGauge(fighter);

    if (gauge->health < gauge->healthMax) {
        return 0;
    }
    return 1;
}

s32 func_00203B88(Fighter *fighter) {
    FighterGauge *gauge = Fighter_GetGauge(fighter);

    if (gauge->ki < gauge->kiMax) {
        return 0;
    }
    return 1;
}

s32 func_00203BB8(Fighter *fighter) {
    if (Fighter_GetGauge(fighter)->unk1C < UNK1C_MAX) {
        return 0;
    }
    return 1;
}

s32 func_00203BE0(Fighter *fighter) {
    return Fighter_GetGauge(fighter)->health <= 0;
}

s32 func_00203C08(Fighter *fighter) {
    return Fighter_GetGauge(fighter)->ki <= 0;
}

s32 func_00203C30(Fighter *fighter) {
    return Fighter_GetGauge(fighter)->unk1C <= 0;
}

/* Bits of the one in play. */
s32 func_00203C58(Fighter *fighter, u64 mask) {
    return (Fighter_GetCurMember(fighter)->unk28 & mask) != 0;
}

void func_00203C88(Fighter *fighter, u64 mask) {
    Fighter_GetCurMember(fighter)->unk28 &= ~mask;
}

/* The gauge of a side's fighter, NULL outside of a fight. */
FighterGauge *func_00203CC0(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        return Fighter_GetGauge(Fighter_Get(side));
    }
    return NULL;
}

/* That of the member that comes next. */
FighterGauge *func_00203D08(s32 side) {
    if (gFighterSys != NULL && (u32)side < BATTLE_SIDES) {
        Fighter *fighter = Fighter_Get(side);

        return Fighter_GetMemberGauge(fighter, func_00203188(fighter));
    }
    return NULL;
}

s32 func_00203D70(s32 kind) {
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

void func_00203DE0(Fighter *fighter) {
    s64 bits = fighter->input.unk88;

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
