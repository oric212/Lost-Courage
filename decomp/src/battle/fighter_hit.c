#include "common.h"
#include "battle/battle_work.h"
#include "battle/chara.h"
#include "battle/effect.h"
#include "battle/fighter.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/* What a hit does to the two fighters: who is hit, what stands against it, how the one that is hit reacts. */

#define PI 3.1415926f
#define HALF_PI 1.5707963f

#define HIT_DAMAGE 20000
#define KI_UNIT 100000 /* one bar */

#define FIGHTERS_FLAG_4 0x4 /* FighterSys.flags */

#define MOTION_100000 0x100000

/* Bits of a motion, Motion_GetFlags. */
#define MOTION_GUARDS 0x10031 /* guess */

/* Numbers of attacks, Fighter_GetAttackNum. */
#define IS_BETWEEN(num, first, last) ((num) >= (first) && (num) <= (last))

/* The part of Fighter from 0xBE0 on. */
typedef struct {
    VuVec unk0;
    s32 side;   /* of the one it has hit at the same time as that one hit it, or -1 (guess) */
    s32 attack; /* the last picture's CharaAttack.unk1D */
} FighterHit;

#define HIT(fighter) ((FighterHit *)&(fighter)->unkBE0)

/* Another view of Chara. */
typedef struct {
    u8 unk0[8];
    s32 unk8;
} CharaHead;

/* These kinds of reaction are not replaced when the fighter resists. */
#define IS_GRABBED(kind) ((kind) >= 0x12 && ((kind) < 0x15 || (kind) == 0x23))

/* Another view of Chara. */
typedef struct {
    u8 unk0[0xD7C];
    s8 unkD7C;
    s8 unkD7D;
} CharaAim;

#define CHARA_AIM(fighter) ((CharaAim *)(fighter)->chara)

f32 Side_GetHeight(s32 side);
void Side_GetNodePos(s32 side, f32 *pos, s32 node);
f32 Angle_Wrap(f32 angle); /* brings it between -pi and pi */
f32 Vec_Length(f32 *v); /* length */
void FighterView_Shake(Fighter *fighter, f32 power, f32 time);
s32 func_00203310(Fighter *fighter, s32 value, s32 bits); /* gives the damage */
s32 Fighter_TakeKi(Fighter *fighter, s32 value, s32 arg2); /* takes ki away */
void func_00203968(Fighter *fighter, s32 value);
void func_00203A10(Fighter *fighter, s32 value);
s32 func_00203C08(Fighter *fighter); /* no ki left */
void FighterFx_SetBits(Fighter *fighter, u64 bits);
s32 FighterPad_IsHeld(Fighter *fighter, s32 button);
void Fighter_PushYaw(Fighter *fighter, f32 yaw, f32 speed); /* pushes it away */
void Fighter_AskSound(Fighter *fighter, s32 num);
f32 func_00210A98(Fighter *fighter);
s32 Fighter_GetOtherSide(Fighter *fighter); /* side of the other one */
void func_00211418(Fighter *fighter, s32 bits);
s32 func_00212320(Fighter *fighter);
s32 Fighter_IsDown(Fighter *fighter); /* no health left */
s32 func_00212820(Fighter *fighter);
void func_00212890(s32 time);
s32 FightClock_Mod(s32 num);
void Fighter_Shake(Fighter *fighter, f32 power, f32 time); /* shakes the controller (guess) */
void Fighter_Say(Fighter *fighter, s32 arg1);
s32 func_00217BD0(Fighter *fighter);
s32 Fighter_GetAttackNum(Fighter *fighter); /* number of its attack, or -1 */
s32 Melee_GetPower(Fighter *fighter);
s32 Melee_GetGuardDamage(Fighter *fighter);
s32 Melee_GetKiDamage(Fighter *fighter);
s32 Melee_GetFlags(Fighter *fighter); /* bits of its attack */
f32 Melee_GetPushBack(Fighter *fighter);
f32 Melee_GetThrowShake(Fighter *fighter);
f32 Melee_GetThrowShakeTime(Fighter *fighter);
s32 func_0023F330(Fighter *fighter);
s32 func_0023F350(Fighter *fighter);
s32 func_0023F370(Fighter *fighter);
s32 func_0023F390(Fighter *fighter);
s32 func_0023F3B0(Fighter *fighter);
s32 func_0023F3D0(Fighter *fighter);
s32 func_0023F3F0(Fighter *fighter);
s32 CharaInfo_GetFlags30(Fighter *fighter);
s32 CharaInfo_GetFlags34(Fighter *fighter);
s32 func_0023F430(Fighter *fighter);
s32 func_0023F440(Fighter *fighter);
s32 func_0023FB20(Fighter *fighter);
s32 func_00241050(Fighter *fighter, s32 arg1);
s32 Large_GetFlags(Fighter *fighter, s32 arg1);
s32 func_002418E8(Fighter *fighter, s32 arg1);
s32 func_00241990(Fighter *fighter, s32 arg1);
f32 func_00241A00(Fighter *fighter, s32 arg1);
f32 func_00241A58(Fighter *fighter, s32 arg1);
s32 Large_GetFileA(Fighter *fighter, s32 arg1);
s32 Small_GetTime(Fighter *fighter, s32 arg1);
void func_00203810(Fighter *fighter, s32 value);
f32 func_00203AC8(Fighter *fighter);
s32 func_00212878(); /* takes the fighter (sic) */
s32 func_00218128(Fighter *fighter, s32 arg1);
s32 Melee_GetDamage(Fighter *fighter); /* the values of its attack */
s32 func_0023ED10(Fighter *fighter);
s32 Melee_GetPowerGain(Fighter *fighter);
s32 Melee_GetReact(Fighter *fighter);
s32 Melee_GetReact100000(Fighter *fighter);
s32 Melee_GetReact800000(Fighter *fighter);
s32 Melee_GetReact200000(Fighter *fighter);
s32 Melee_GetReact400000(Fighter *fighter);
s32 func_0023EF28(Fighter *fighter);
s32 func_0023EF48(Fighter *fighter);
s32 Melee_GetReact40000(Fighter *fighter);
f32 Melee_GetPush(Fighter *fighter);
f32 func_0023F140(Fighter *fighter);
f32 Melee_GetTurn(Fighter *fighter);
f32 Melee_GetPitch(Fighter *fighter);
f32 Melee_GetShake(Fighter *fighter);
f32 Melee_GetShakeTime(Fighter *fighter);
f32 func_0023F278(Fighter *fighter);
s32 func_0023F298(Fighter *fighter);
f32 func_0023FC68(Fighter *fighter);
s32 CharaMotion_GetMark(Chara *chara, s32 arg1, s32 arg2, s32 arg3);
void Quat_ToEuler(f32 *angle, f32 *in);
f32 fabsf(f32 x); /* built in */

#define COUNT_ATTACK(count, num) \
    if (IS_BETWEEN(num, 0, 9)) { \
        (count)->unk0++; \
    } \
    if (IS_BETWEEN(num, 0xA, 0xF)) { \
        (count)->unk10++; \
    } \
    if (IS_BETWEEN(num, 0x11, 0x1F)) { \
        (count)->unk4++; \
    } \
    if (IS_BETWEEN(num, 0x20, 0x22)) { \
        (count)->unk24++; \
    } \
    if (IS_BETWEEN(num, 0x23, 0x25)) { \
        (count)->unk20++; \
    } \
    if (IS_BETWEEN(num, 0x26, 0x28)) { \
        (count)->unk14++; \
    } \
    if (IS_BETWEEN(num, 0x3D, 0x3F)) { \
        (count)->unk8++; \
    } \
    if (IS_BETWEEN(num, 0x40, 0x42)) { \
        (count)->unkC++; \
    } \
    if ((num) == 0x4A) { \
        (count)->unk1C++; \
    }

/* Counts an attack that begins. */
void func_001FCE88(Fighter *fighter, s32 num) {
    COUNT_ATTACK(&fighter->hitCount[0], num)
}

/* Counts an attack that hit the fighter. */
void func_001FCF88(Fighter *fighter, s32 num) {
    COUNT_ATTACK(&fighter->hitCount[1], num)
}

void func_001FD088(Fighter *fighter, s32 num) {
    if (IS_BETWEEN(num, 0, 9)) {
        func_00211418(fighter, 0x400);
    }
    if (IS_BETWEEN(num, 0x11, 0x25)) {
        func_00211418(fighter, 0x1000);
    }
    if (IS_BETWEEN(num, 0x33, 0x37)) {
        func_00211418(fighter, 0x4000);
    }
    if (IS_BETWEEN(num, 0x47, 0x48)) {
        func_00211418(fighter, 0x20000);
    }
    if (num == 0x4A) {
        func_00211418(fighter, 0x800);
    }
}

/* The time that the fight slows down for an attack that hits (guess). */
void func_001FD138(s32 num) {
    switch (num) {
    case 0x4:
    case 0x9:
    case 0xA:
    case 0xB:
    case 0xD:
    case 0xE:
    case 0x16:
    case 0x17:
    case 0x18:
    case 0x19:
    case 0x1A:
    case 0x20:
    case 0x21:
    case 0x22:
    case 0x23:
    case 0x24:
    case 0x25:
    case 0x26:
    case 0x2E:
    case 0x2F:
    case 0x30:
    case 0x31:
    case 0x32:
    case 0x3D:
    case 0x3E:
    case 0x3F:
    case 0x40:
    case 0x41:
    case 0x42:
    case 0x47:
    case 0x4A:
    case 0x4C:
    case 0x50:
    case 0x51:
    case 0x52:
    case 0x53:
    case 0x54:
    case 0x55:
    case 0x5B:
    case 0x5E:
    case 0x5F:
        func_00212890(30);
        break;
    case 0xC:
    case 0xF:
    case 0x1B:
    case 0x1C:
    case 0x1D:
    case 0x1E:
    case 0x1F:
    case 0x27:
    case 0x28:
    case 0x33:
    case 0x34:
    case 0x35:
    case 0x36:
    case 0x37:
    case 0x38:
    case 0x39:
    case 0x3A:
    case 0x3B:
    case 0x3C:
    case 0x48:
    case 0x49:
    case 0x4D:
    case 0x4E:
    case 0x4F:
    case 0x5C:
    case 0x5D:
    case 0x60:
    case 0x61:
    case 0x67:
        func_00212890(45);
        break;
    case 0x62:
    case 0x63:
    case 0x64:
    case 0x65:
    case 0x66:
        func_00212890(60);
        break;
    }
}

/* Turns the kind of a reaction into a number from 0 to 4 (guess). */
s32 func_001FD1A8(s32 kind) {
    switch (kind) {
    case 0xE:
    case 0xF:
        return 4;
    case 0x5:
    case 0x6:
    case 0x7:
    case 0x8:
    case 0x9:
    case 0xA:
    case 0x10:
    case 0x11:
        return 1;
    case 0x3:
    case 0x4:
    case 0xB:
    case 0x12:
    case 0x13:
    case 0x14:
        return 0;
    }
    return 0;
}

/* The state in which the fighter meets a hit: 0 none, 1 to 6 by its guard, 7 to 9 (guess). */
s32 FighterHit_GetGuard(Fighter *fighter) {
    if (fighter->unk1514[5] > 0) {
        return 9;
    }
    if (Fighter_IsBit(fighter, 3, 0x200000)) {
        return 8;
    }
    switch (Fighter_GetMotion(fighter)) {
    case 0x100:
    case 0x101:
    case 0x10B:
        return 1;
    case 0x106:
    case 0x107:
        return 2;
    case 0x108:
    case 0x109:
        return 3;
    case 0x102:
    case 0x103:
        return 4;
    case 0x104:
    case 0x105:
        return 5;
    case 0xFD:
        return 6;
    case 0x192:
        return 8;
    case 0x10D:
        switch (Fighter_GetState(fighter)) {
        case 0x66:
        case 0x67:
            return 7;
        }
        return 0;
    }
    return 0;
}

/* Begins a new hit when the motion has come to its next attack. */
void func_001FD300(Fighter *fighter) {
    FighterHit *hit = HIT(fighter);

    fighter->unkB48 = 1;
    if (Fighter_IsBit(fighter, 0, 0x80)) {
        Fighter_SetBit(fighter, 4, 2, 0);
        Fighter_SetBit(fighter, 4, 8, 0);
        Fighter_SetBit(fighter, 4, 4, 0);
    }
    if (Fighter_IsBit(fighter, 2, 2)) {
        Fighter_SetBit(fighter, 4, 1, 0);
    }
    if (fighter->chara->attack.unk1D >= 0) {
        if (hit->attack != fighter->chara->attack.unk1D) {
            Fighter_SetBit(fighter, 4, 1, 0);
            fighter->unk1438++;
        }
    } else {
        if (hit->attack >= 0 && !Fighter_IsBit(fighter, 4, 1) && !Fighter_IsBit(fighter, 2, 2) &&
            fighter->chara->attack.unk1D == ~(s8)fighter->chara->attack.unk1C) {
            Fighter_SetBit(fighter, 4, 8, 1);
        }
        Fighter_SetBit(fighter, 4, 1, 0);
    }
    hit->attack = fighter->chara->attack.unk1D;
}

/* Marks the fighter when it is near enough to the other one. */
s32 func_001FD460(Fighter *fighter, Fighter *other) {
    VuVec pos;
    VuVec otherPos;
    VuVec way;
    f32 range;

    if (!Fighter_IsBit(fighter, 3, 0x10000)) {
        return 0;
    }
    Side_GetNodePos(fighter->side, pos, 3);
    Side_GetNodePos(other->side, otherPos, 3);
    range = Side_GetHeight(fighter->side) * 5.0f;
    if (range < 20.0f) {
        range = 20.0f;
    }
    if (range > 150.0f) {
        range = 150.0f;
    }
    sceVu0SubVector(way, pos, otherPos);
    if (Vec_Length(way) < range) {
        Fighter_SetBit(fighter, 4, 0x40, 1);
    }
    return 0;
}

/* The other fighter is dazzled when it is near and looks this way (guess). */
s32 func_001FD548(Fighter *fighter, Fighter *other) {
    VuVec pos;
    VuVec otherPos;
    VuVec way;
    f32 range;
    s32 flags;
    u32 kind;
    s32 time;

    if (!Fighter_IsBit(fighter, 3, 0x80000)) {
        return 0;
    }
    if (CharaInfo_GetFlags30(other) & 0x20000) {
        return 0;
    }
    if ((CharaInfo_GetFlags30(other) & 0x10000) && ((CharaHead *)other->chara)->unk8 == 0 &&
        !Fighter_GetGauge(other)->unk28) {
        return 0;
    }
    range = 100.0f;
    Side_GetNodePos(fighter->side, pos, 3);
    Side_GetNodePos(other->side, otherPos, 3);
    sceVu0SubVector(way, pos, otherPos);
    if (Vec_Length(way) > range) {
        return 0;
    }
    flags = Motion_GetFlags(Fighter_GetMotion(other));
    if (flags & 0x100000) {
        if (flags & 0x1000000) {
            return 0;
        }
    } else {
        if (fabsf(Angle_Wrap(Fighter_GetBody(fighter)->unkB4 - Fighter_GetBody(other)->unkB4)) < HALF_PI) {
            return 0;
        }
    }
    time = 150;
    kind = func_00212320(fighter);
    switch (kind) {
    case 0:
    case 1:
        time = Small_GetTime(fighter, kind);
        break;
    }
    other->unkB8C = time;
    other->unkB90 = time * 2;
    Fighter_Say(other, 0);
    if (flags & 0x100000) {
        other->unkB48 = 13;
    } else {
        other->unkB48 = 3;
    }
    return 1;
}

/* Takes levels away from the other fighter. */
s32 func_001FD718(Fighter *fighter, Fighter *other) {
    if (!Fighter_IsBit(fighter, 3, 0x100000)) {
        return 0;
    }
    if (!Fighter_IsBit(other, 0, 1)) {
        return 0;
    }
    if (!Fighter_IsBit(fighter, 1, 1)) {
        return 0;
    }
    if (Fighter_IsBit(fighter, 0, 0x400)) {
        return 0;
    }
    if (!Fighter_IsBit(other, 0, 0x4000) && !(func_0023F430(other) & 0x80)) {
        if (CharaInfo_GetFlags34(fighter) & 0x100000) {
            Fighter_TakeKi(other, 20000, 0);
        }
        if (func_00203C58(fighter, 0x400000)) {
            Fighter_TakeKi(other, 20000, 0);
        }
    }
    if (func_00203C58(fighter, 0x1000000)) {
        other->unk1188 = 0;
    }
    if (func_00203C58(fighter, 0x100000000000)) {
        s32 value = other->unk1188 - 50000;

        if (value < 0) {
            value = 0;
        }
        other->unk1188 = value;
    }
    if (func_00203C58(fighter, 0x4000000)) {
        func_00203A10(other, KI_UNIT);
    }
    return 1;
}

/* The same for every pair of fighters. */
void func_001FD870(void) {
    s32 i;
    s32 j;

    for (i = 0; i < Fighter_GetNum(); i++) {
        for (j = 0; j < Fighter_GetNum(); j++) {
            if (i != j) {
                func_001FD460(Fighter_Get(i), Fighter_Get(j));
                func_001FD548(Fighter_Get(i), Fighter_Get(j));
                func_001FD718(Fighter_Get(i), Fighter_Get(j));
            }
        }
    }
}

/* The fighters that try to grab the other one: says whether one has got it (guess). */
s32 func_001FD940(void) {
    Fighter *fighter;
    Fighter *other;
    s32 value;
    s32 flags;
    s32 otherFlags;
    s32 bits;
    s32 isRandom;
    s32 has8000;
    s32 isOn;
    s32 i;

    for (i = 0; i < Fighter_GetNum(); i++) {
        fighter = Fighter_Get(i);
        other = Fighter_Get(Fighter_GetOtherSide(fighter));
        if (Fighter_IsBit(fighter, 7, 0x80000) && Fighter_IsBit(other, 7, 0x80000) &&
            (func_00217BD0(fighter) || func_00217BD0(other)) && Fighter_IsBit(fighter, 0, 0x400000) &&
            Fighter_IsBit(other, 0, 0x400000)) {
            Fighter_SetBit(fighter, 7, 0x4000, 1);
            Fighter_SetBit(other, 7, 0x4000, 1);
            Fighter_SetBit(fighter, 3, 0xE, 1);
            Fighter_SetBit(other, 3, 0xE, 1);
            fighter->nextDelay = 6;
            other->nextDelay = 6;
            fighter->unk98C = 0;
            other->unk98C = 0;
            Fighter_AskSound(fighter, 0x4F);
            Fighter_AskSound(other, 0x4B);
            return 1;
        }
        if (!Fighter_IsBit(fighter, 3, 0x200)) {
            continue;
        }
        if (!func_00217BD0(fighter)) {
            continue;
        }
        value = 0;
        flags = Motion_GetFlags(Fighter_GetMotion(fighter));
        otherFlags = Motion_GetFlags(Fighter_GetMotion(other));
        if (flags & 0x4000000) {
            value = 20000;
            fighter->unkA70 = 2;
        }
        if (flags & 0x8000000) {
            value = 20000;
            fighter->unkA70 = 3;
        }
        if (flags & 0x10000000) {
            value = 40000;
            fighter->unkA70 = 4;
        }
        bits = Large_GetFlags(fighter, fighter->unkA70);
        if (Fighter_IsBit(other, 3, 1) || (otherFlags & 0x100000)) {
            Fighter_SetBit(fighter, 4, 0x1000000, 1);
            continue;
        }
        if (func_0023F440(other) == 4 && !(bits & 0x100000)) {
            Fighter_SetBit(fighter, 4, 0x2000000, 1);
            Fighter_SetBit(fighter, 9, 0x4000000, 1);
            FighterFx_SetBits(fighter, 0x8000000);
            continue;
        }
        if (FighterHit_GetGuard(other) == 8 &&
            fabsf(Angle_Wrap(Fighter_GetBody(fighter)->unkB4 - Fighter_GetBody(other)->unkB4)) > HALF_PI &&
            !(bits & 1) && !func_00203C58(fighter, 0x10000000)) {
            Fighter_SetBit(fighter, 4, 0x2000000, 1);
            Fighter_SetBit(fighter, 9, 0x4000000, 1);
            FighterFx_SetBits(other, 0x1000000);
            Fighter_SetBit(other, 4, 0x2000, 1);
            Fighter_SetBit(other, 6, 1, 1);
            other->unkB64 = Angle_Wrap(Fighter_GetBody(fighter)->unkB4 + PI);
            other->unkB68 = 0.0f;
            Fighter_TakeKi(other, value, 0);
            if (func_00203C08(other)) {
                Fighter_SetBit(other, 0, 0x4000, 1);
            }
            continue;
        }
        if (other->unk1178 > 0 && (otherFlags & MOTION_GUARDS)) {
            Fighter_SetBit(fighter, 4, 0x1000000, 1);
            Fighter_SetBit(other, 4, 0x80000000, 1);
            func_00203968(other, 50000);
            continue;
        }
        if (other->unkAC4[1] > 0 && (otherFlags & MOTION_GUARDS)) {
            other->unkAC4[1]--;
            Fighter_SetBit(fighter, 4, 0x1000000, 1);
            Fighter_SetBit(other, 4, 0x80000000, 1);
            switch (other->unkAC4[3]) {
            case 0:
                Fighter_SetBit(other, 15, 0x400, 1);
                break;
            case 1:
                Fighter_SetBit(other, 15, 0x800, 1);
                break;
            }
            continue;
        }
        if (other->unkAC4[2] > 0 && (otherFlags & MOTION_GUARDS)) {
            other->unkAC4[2]--;
            Fighter_SetBit(fighter, 4, 0x1000000, 1);
            Fighter_SetBit(other, 4, 0x40000000, 1);
            switch (other->unkAC4[3]) {
            case 0:
                Fighter_SetBit(other, 15, 0x400, 1);
                break;
            case 1:
                Fighter_SetBit(other, 15, 0x800, 1);
                break;
            }
            continue;
        }
        if (func_00203C58(other, 0x100000000) && !Fighter_IsDown(other) && Fighter_IsBit(other, 0, 0x4000) &&
            Fighter_GetGauge(other)->unk2B) {
            Fighter_SetBit(fighter, 4, 0x1000000, 1);
            Fighter_SetBit(other, 4, 0x20000000, 1);
            Fighter_SetBit(other, 0, 0x4000, 0);
            continue;
        }
        if (!Fighter_IsBit(fighter, 0, 0x400000)) {
            Fighter_SetBit(fighter, 4, 0x1000000, 1);
            continue;
        }
        isRandom = 0;
        isOn = 1;
        Fighter_SetBit(fighter, 4, 0x800000, 1);
        fighter->unkA74 = func_00241050(fighter, fighter->unkA70);
        fighter->unkA80 = Large_GetFileA(fighter, fighter->unkA70);
        fighter->unkA7C = func_00241990(fighter, fighter->unkA70);
        Fighter_SetBit(fighter, 6, 1, 1);
        fighter->unkB64 = Fighter_GetBody(fighter)->unkB4;
        fighter->unkB68 = 0.0f;
        if (bits & 0x8000) {
            has8000 = 1;
        } else {
            has8000 = 0;
        }
        if (bits & 0x80) {
            isRandom = FightClock_Mod(2) != 0;
        }
        fighter->unkA85 = isRandom;
        fighter->unkA78 = func_002418E8(fighter, fighter->unkA70);
        if (bits & 0x800) {
            fighter->unkA84 = isOn;
            fighter->unkA88 = func_00241A00(fighter, fighter->unkA70);
            fighter->unkA8C = func_00241A58(fighter, fighter->unkA70);
        } else {
            fighter->unkA84 = 0;
            fighter->unkA88 = 0.0f;
            fighter->unkA8C = 0.0f;
        }
        other->unkB48 = 0x20;
        other->unkA70 = fighter->unkA70;
        other->unkA74 = fighter->unkA74;
        other->unkA80 = -1;
        other->unkA7C = fighter->unkA7C;
        other->unkA78 = fighter->unkA78;
        other->unkA84 = fighter->unkA84;
        other->unkA88 = fighter->unkA88;
        other->unkA8C = fighter->unkA8C;
        other->unkA85 = fighter->unkA85;
        Fighter_SetBit(other, 6, 1, 1);
other->unkB64 = fighter->unkB64;
other->unkB68 = fighter->unkB68;
other->unkB5C = other->unkB64;
other->unkB54 = has8000;
        Fighter_SetBit(fighter, 3, 0xE, 1);
        Fighter_SetBit(other, 3, 0xE, 1);
        if (!(gFighterSys->flags & FIGHTERS_FLAG_4)) {
            gFighterSys->flags |= FIGHTERS_FLAG_4;
            Fighter_SetBit(fighter, 16, 0x4000000, 1);
        }
        Fighter_SetBit(fighter, 9, 0x200000, 1);
        return 1;
    }
    return 0;
}

/* Says whether the attack can hit the other fighter; one kind of attack has no effect from behind (guess). */
s32 func_001FE0F8(Fighter *fighter, s32 side) {
    Fighter *other = Fighter_Get(side);
    s32 isBehind = 0;
    f32 yaw;
    s32 flags;

    yaw = Angle_Wrap(Fighter_GetBody(other)->unk10[1] + Fighter_GetBody(other)->unk94);
    if (fabsf(Angle_Wrap(yaw - Fighter_GetBody(fighter)->unkB4)) < HALF_PI) {
        isBehind = 1;
    }
    flags = Motion_GetFlags(Fighter_GetMotion(other));
    if (Fighter_GetAttackNum(fighter) == 0x4C) {
        if (flags & 0x100000) {
            if (flags & 0x1000000) {
                return 0;
            }
        }
        if (isBehind) {
            return 0;
        }
    }
    return 1;
}

/* The same for what the other fighter has against it; 0: it was stopped. */
s32 func_001FE1E8(Fighter *fighter, s32 side) {
    Fighter *other = Fighter_Get(side);

    if (func_00203C58(other, 0x100000000) && !Fighter_IsDown(other) && Fighter_IsBit(other, 0, 0x4000) &&
        Fighter_GetGauge(other)->unk2B) {
        Fighter_SetBit(other, 4, 0x20000000, 1);
        Fighter_SetBit(other, 0, 0x4000, 0);
        return 0;
    }
    if (!func_00212820(other)) {
        return 1;
    }
    if (Motion_GetFlags(Fighter_GetMotion(other)) & MOTION_GUARDS) {
        if (other->unk1164 > 0 && (Melee_GetFlags(fighter) & 1)) {
            Fighter_SetBit(other, 4, 0x20000000, 1);
            func_00203968(other, 20000);
            Fighter_SetBit(other, 16, 0x800000, 1);
            other->unk14A8++;
            return 0;
        }
        if (other->unkAC4[1] > 0) {
            other->unkAC4[1]--;
            Fighter_SetBit(other, 4, 0x20000000, 1);
            switch (other->unkAC4[3]) {
            case 0:
                Fighter_SetBit(other, 15, 0x400, 1);
                break;
            case 1:
                Fighter_SetBit(other, 15, 0x800, 1);
                break;
            }
            return 0;
        }
        if (other->unkAC4[2] > 0) {
            other->unkAC4[2]--;
            Fighter_SetBit(other, 4, 0x40000000, 1);
            switch (other->unkAC4[3]) {
            case 0:
                Fighter_SetBit(other, 15, 0x400, 1);
                break;
            case 1:
                Fighter_SetBit(other, 15, 0x800, 1);
                break;
            }
            return 0;
        }
    }
    if (Fighter_IsBit(other, 3, 0x8000) && func_0023F3D0(fighter) == 4) {
        Fighter_SetBit(other, 4, 0x20000000, 1);
        Fighter_SetBit(other, 16, 0x400000, 1);
        Fighter_TakeKi(other, func_0023FB20(other), 0);
        return 0;
    }
    return 1;
}

/* Some motions are only touched by attacks with a bit of their own. */
s32 func_001FE498(Fighter *fighter, s32 side) {
    if (Motion_GetFlags(Fighter_GetMotion(Fighter_Get(side))) & 0x40000) {
        if (Melee_GetFlags(fighter) & 2) {
            return 0;
        }
        return 1;
    }
    return 1;
}

/* What the attack does by itself, whatever it meets. */
#define ADD_ATTACK_BITS(fighter) \
    if (Melee_GetFlags(fighter) & 0x10000) { \
        FighterFx_SetBits(fighter, 0x20000000); \
    } \
    if (Melee_GetFlags(fighter) & 0x20000) { \
        FighterFx_SetBits(fighter, 0x40000000); \
    } \
    if (Melee_GetFlags(fighter) & 0x40000) { \
        FighterFx_SetBits(fighter, 0x80000000); \
    }

#define PUSH_AWAY(fighter, other) Fighter_PushYaw(other, Fighter_GetBody(fighter)->unkB4, Melee_GetPushBack(fighter))

/* The attack is guarded. */
void func_001FE4F8(Fighter *fighter, Fighter *other) {
    FighterFx_SetBits(fighter, 0x400000);
    ADD_ATTACK_BITS(fighter)
    Fighter_SetBit(fighter, 5, 8, 0);
    Fighter_SetBit(fighter, 4, 4, 1);
    fighter->unk1440++;
    PUSH_AWAY(fighter, other);
    switch (func_0023F3F0(fighter)) {
    case 0:
        Fighter_SetBit(other, 4, 0x200, 1);
        break;
    case 1:
        Fighter_SetBit(other, 4, 0x400, 1);
        break;
    case 2:
        Fighter_SetBit(other, 4, 0x400, 1);
        break;
    default:
        Fighter_SetBit(other, 4, 0x200, 1);
        break;
    }
    func_001FCF88(other, Fighter_GetAttackNum(fighter));
    func_00211418(other, 0x800000);
}

/* Both attacks meet. */
void func_001FE698(Fighter *fighter, Fighter *other) {
    f32 power;
    f32 time;

    FighterFx_SetBits(fighter, 0x4000000);
    ADD_ATTACK_BITS(fighter)
    Fighter_SetBit(fighter, 5, 8, 0);
    Fighter_SetBit(fighter, 4, 4, 1);
    Fighter_SetBit(fighter, 16, 0x10000000, 1);
    Fighter_SetBit(other, 16, 0x10000000, 1);
    func_001FCF88(other, Fighter_GetAttackNum(fighter));
    power = Melee_GetThrowShake(fighter);
    time = Melee_GetThrowShakeTime(fighter);
    if (Melee_GetFlags(fighter) & 0x800) {
        FighterView_Shake(fighter, power, time);
    }
    FighterView_Shake(other, power, time);
    Fighter_Shake(fighter, power * 0.5f, time * 0.5f);
    Fighter_Shake(other, power * 0.5f, time * 0.5f);
}

/* The other fighter has pressed something in time (guess). */
void func_001FE828(Fighter *fighter, Fighter *other) {
    FighterFx_SetBits(fighter, 0x400000);
    ADD_ATTACK_BITS(fighter)
    Fighter_SetBit(fighter, 5, 8, 0);
    Fighter_SetBit(fighter, 4, 4, 1);
    fighter->unk1440++;
    PUSH_AWAY(fighter, other);
    if (FighterPad_IsHeld(other, 12)) {
        Fighter_SetBit(other, 4, 0x4000, 1);
    }
    if (FighterPad_IsHeld(other, 13)) {
        Fighter_SetBit(other, 4, 0x8000, 1);
    }
    if (FighterPad_IsHeld(other, 14)) {
        Fighter_SetBit(other, 4, 0x10000, 1);
    }
    if (FighterPad_IsHeld(other, 15)) {
        Fighter_SetBit(other, 4, 0x20000, 1);
    }
    if (!FighterPad_IsHeld(other, 8)) {
        Fighter_SetBit(other, 4, 0x40000, 1);
    }
    func_001FCF88(other, Fighter_GetAttackNum(fighter));
}

/* The attack is turned against the fighter itself (guess). */
void func_001FE9F0(Fighter *fighter, Fighter *other) {
    Fighter_SetBit(fighter, 4, 0x1000, 1);
    Fighter_SetBit(fighter, 5, 8, 0);
    Fighter_SetBit(fighter, 5, 0x200, 1);
    fighter->unk9B4 += 30000;
    if (fighter->unk9B4 > KI_UNIT) {
        fighter->unk9B4 = KI_UNIT;
    }
    Fighter_SetBit(fighter, 16, 0x2000, 1);
    FighterFx_SetBits(other, 0x1000000);
    PUSH_AWAY(fighter, other);
    Fighter_SetBit(other, 4, 0x2000, 1);
    Fighter_TakeKi(other, Melee_GetKiDamage(fighter), 0);
    if (func_00203C08(other)) {
        Fighter_SetBit(other, 0, 0x4000, 1);
    }
    func_001FCF88(other, Fighter_GetAttackNum(fighter));
}

/* The guard is broken (guess). */
void func_001FEB28(Fighter *fighter, Fighter *other) {
    FighterFx_SetBits(fighter, 0x2000000);
    ADD_ATTACK_BITS(fighter)
    Fighter_SetBit(fighter, 4, 0x200000, 1);
    fighter->unk1440++;
    PUSH_AWAY(fighter, other);
    Fighter_SetBit(other, 4, 0x100000, 1);
    func_00203968(other, 50000);
    func_001FCF88(other, Fighter_GetAttackNum(fighter));
    func_00211418(other, 0x800000);
}

void func_001FEC50(Fighter *fighter, Fighter *other) {
    FighterFx_SetBits(fighter, 0x10000000);
    ADD_ATTACK_BITS(fighter)
    Fighter_SetBit(fighter, 4, 0x200000, 1);
    fighter->nextDelay = 2;
    fighter->unk98C = 1;
    fighter->unk1440++;
    Fighter_SetBit(other, 4, 0x10, 1);
    Fighter_Say(other, 0x12);
    other->nextDelay = 3;
    other->unk98C = 0;
    Fighter_TakeKi(other, func_0023FB20(other), 0);
    Fighter_SetBit(other, 16, 0x400000, 1);
    func_001FCF88(other, Fighter_GetAttackNum(fighter));
}

void func_001FED88(Fighter *fighter, Fighter *other) {
    FighterFx_SetBits(fighter, 0x2000000);
    ADD_ATTACK_BITS(fighter)
    Fighter_SetBit(fighter, 4, 0x200000, 1);
    fighter->nextDelay = 2;
    fighter->unk98C = 1;
    fighter->unk1440++;
    PUSH_AWAY(fighter, other);
    Fighter_SetBit(other, 4, 0x400000, 1);
    Fighter_SetBit(other, 16, 0x200000, 1);
    func_00203968(other, 50000);
    other->nextDelay = 3;
    other->unk98C = 0;
    func_001FCF88(other, Fighter_GetAttackNum(fighter));
}

void func_001FEED0(Fighter *fighter, Fighter *other) {
    f32 speed;

    FighterFx_SetBits(fighter, 0x400000);
    ADD_ATTACK_BITS(fighter)
    Fighter_SetBit(fighter, 5, 8, 0);
    Fighter_SetBit(fighter, 4, 4, 1);
    fighter->unk1440++;
    speed = Melee_GetPushBack(fighter);
    if (speed < 2.7777775f) {
        speed = 2.7777775f;
    }
    Fighter_PushYaw(other, Fighter_GetBody(fighter)->unkB4, speed);
    Fighter_SetBit(other, 16, 0x1000000, 1);
    func_001FCF88(other, Fighter_GetAttackNum(fighter));
}

/* What the attack does to a fighter that guards or is in another special state; 0: it did something. */
s32 func_001FF008(Fighter *fighter, s32 side) {
    s32 kind = 0;
    Fighter *other = Fighter_Get(side);
    s32 state = FighterHit_GetGuard(other);
    f32 power;
    f32 time;

    if (state != 9) {
        f32 yaw = Angle_Wrap(Fighter_GetBody(other)->unk10[1] + Fighter_GetBody(other)->unk94);

        if (fabsf(Angle_Wrap(yaw - Fighter_GetBody(fighter)->unkB4)) < HALF_PI) {
            return 1;
        }
    }
    if (Fighter_IsBit(other, 3, 0x2000) && other->unk116C > 0 && func_00212820(other)) {
        func_001FED88(fighter, other);
        return 0;
    }
    if (Fighter_IsBit(other, 3, 0x40000) && (u32)Fighter_GetAttackNum(fighter) < 10) {
        func_001FE698(fighter, other);
        return 0;
    }
    if (Fighter_IsBit(other, 3, 0x4000) && (Melee_GetFlags(fighter) & 0x10) && func_00212820(other) &&
        FighterPad_IsHeld(other, 2)) {
        s32 isCaught = 0;
        s32 what;

        if (FighterPad_IsHeld(other, 12)) {
            what = func_0023F350(fighter);
            if (what == 0 || what == 2) {
                isCaught = 1;
            }
        }
        if (FighterPad_IsHeld(other, 13)) {
            what = func_0023F370(fighter);
            if (what == 0 || what == 2) {
                isCaught = 1;
            }
        }
        if (FighterPad_IsHeld(other, 14)) {
            what = func_0023F390(fighter);
            if (what == 0 || what == 2) {
                isCaught = 1;
            }
        }
        if (FighterPad_IsHeld(other, 15)) {
            what = func_0023F350(fighter);
            if (what == 0 || what == 2) {
                isCaught = 1;
            }
        }
        if (!FighterPad_IsHeld(other, 8)) {
            what = func_0023F330(fighter);
            if (what == 0 || what == 2) {
                isCaught = 1;
            }
        }
        if (isCaught) {
            func_001FE828(fighter, other);
            return 0;
        }
    }
    if (state == 0) {
        return 1;
    }
    switch (state) {
    case 4:
        kind = func_0023F350(fighter);
        break;
    case 5:
        kind = func_0023F370(fighter);
        break;
    case 2:
        kind = func_0023F390(fighter);
        break;
    case 3:
        kind = func_0023F3B0(fighter);
        break;
    case 7:
        kind = func_0023F3D0(fighter);
        break;
    case 1:
    case 8:
        kind = func_0023F330(fighter);
        break;
    case 6:
    case 9:
        kind = 0;
        break;
    }
    if (kind == 3) {
        return 1;
    }
    switch (kind) {
    case 0:
        if (state == 8) {
            func_001FEED0(fighter, other);
        } else {
            func_001FE4F8(fighter, other);
        }
        break;
    case 1:
        func_001FE9F0(fighter, other);
        break;
    case 2:
        func_001FEB28(fighter, other);
        break;
    case 4:
        func_001FEC50(fighter, other);
        break;
    }
    power = Melee_GetThrowShake(fighter);
    time = Melee_GetThrowShakeTime(fighter);
    if (Melee_GetFlags(fighter) & 0x800) {
        FighterView_Shake(fighter, power, time);
    }
    FighterView_Shake(other, power, time);
    Fighter_Shake(fighter, power * 0.5f, time * 0.5f);
    Fighter_Shake(other, power * 0.5f, time * 0.5f);
    return 0;
}

/* The attack 0x4A: a grab (guess); 0: it has got the other one or was thrown off. */
s32 func_001FF478(Fighter *fighter, s32 side) {
    Fighter *other = Fighter_Get(side);
    s32 flags;

    if (Fighter_GetAttackNum(fighter) != 0x4A) {
        return 1;
    }
    if (func_0023F440(other) == 4 || ((CharaInfo_GetFlags30(other) & 0x4000) && (Melee_GetFlags(fighter) & 0x4000))) {
        Fighter_SetBit(fighter, 4, 0x8000000, 1);
        Fighter_AskSound(other, 0x44);
        Fighter_Say(fighter, 0);
        func_001FCF88(other, Fighter_GetAttackNum(fighter));
        return 0;
    }
    if (!func_00212820(other)) {
        return 1;
    }
    flags = Motion_GetFlags(Fighter_GetMotion(other));
    if ((flags & 0x31) && !(flags & 0x100000) &&
        fabsf(Angle_Wrap(Fighter_GetBody(fighter)->unkB4 - Fighter_GetBody(other)->unkB4)) > HALF_PI &&
        other->unk1174 > 0) {
        Fighter_SetBit(fighter, 4, 0x8000000, 1);
        Fighter_SetBit(other, 4, 0x10000000, 1);
        Fighter_AskSound(other, 0x44);
        Fighter_Say(fighter, 0);
        Fighter_Say(other, 0x11);
        func_001FCF88(other, Fighter_GetAttackNum(fighter));
        func_00211418(other, 0x4000000);
        return 0;
    }
    return 1;
}

/* Looks whether the fighter's attack hits the other one and what comes of it. */
void FighterHit_Update(Fighter *fighter) {
    FighterHit *hit = HIT(fighter);
    Fighter *other;
    s32 side;
    s32 isHit;

    if (Fighter_IsBit(fighter, 4, 1)) {
        return;
    }
    if (Fighter_GetAttackNum(fighter) == -1) {
        return;
    }
    if (!(fighter->chara->contact.flags & 0xF000000) && !Fighter_IsBit(fighter, 4, 0x40)) {
        return;
    }
    side = Fighter_GetOtherSide(fighter);
    other = Fighter_Get(side);
    if (!Fighter_IsBit(other, 3, 1)) {
        isHit = 0;
        if (fabsf(func_00210A98(fighter)) < HALF_PI) {
            isHit = 1;
        }
        if (Melee_GetFlags(fighter) & 8) {
            isHit = 1;
        }
        if (isHit) {
            Fighter_SetBit(fighter, 4, 1, 1);
            if (!func_001FE0F8(fighter, side) || !func_001FE1E8(fighter, side) || !func_001FE498(fighter, side)) {
                Fighter_SetBit(fighter, 4, 8, 1);
            } else if (!func_001FF008(fighter, side)) {
                func_00203310(other, Melee_GetGuardDamage(fighter), 12);
            } else if (func_001FF478(fighter, side)) {
                hit->side = side;
            }
        }
    } else {
        Fighter_SetBit(fighter, 4, 1, 1);
        Fighter_SetBit(fighter, 4, 8, 1);
    }
}

/* Two fighters that hit each other in the same picture: the stronger attack counts, equal ones meet. */
void FighterHit_UpdateClash(void) {
    s32 i;
    s32 j;

    for (i = 0; i < Fighter_GetNum(); i++) {
        for (j = i + 1; j < Fighter_GetNum(); j++) {
            Fighter *fighter = Fighter_Get(i);
            Fighter *other = Fighter_Get(j);
            FighterHit *hit = HIT(fighter);
            FighterHit *otherHit = HIT(other);
            s32 power;
            s32 otherPower;

            if (hit->side != other->side || otherHit->side != fighter->side) {
                continue;
            }
            power = Melee_GetPower(fighter);
            otherPower = Melee_GetPower(other);
            if (power > otherPower) {
                otherHit->side = -1;
            } else if (power < otherPower) {
                hit->side = -1;
            } else {
                hit->side = -1;
                otherHit->side = -1;
                FighterFx_SetBits(fighter, 0x4000000);
                FighterFx_SetBits(other, 0x4000000);
                FighterView_Shake(fighter, 2.0f, 0.3f);
                FighterView_Shake(other, 2.0f, 0.3f);
                Fighter_Shake(fighter, 1.0f, 0.1f);
                Fighter_Shake(other, 1.0f, 0.1f);
                Fighter_SetBit(fighter, 16, 0x10000000, 1);
                Fighter_SetBit(other, 16, 0x10000000, 1);
            }
        }
    }
}

/* The attack of a fighter hits another one. */
void func_001FF9F0(Fighter *fighter) {
    VuVec pos;
    VuVec otherPos;
    VuVec diff;
    VuVec angle;
    s32 isBehind = 0;
    f32 yaw = 0.0f;
    s32 isKiLost = 0;
    Fighter *other;
    f32 power;
    f32 time;
    s32 num;
    s32 flags;
    s32 kind;
    s32 level;
    s32 value;
    s32 bits;
    s32 isStrong;

    if (fighter->unkBF0 < 0) {
        return;
    }
    other = Fighter_Get(fighter->unkBF0);
    num = Fighter_GetAttackNum(fighter);
    sceVu0CopyVector(pos, Fighter_GetBody(fighter)->pos);
    sceVu0CopyVector(otherPos, Fighter_GetBody(other)->pos);
    sceVu0SubVector(diff, otherPos, pos);
    if (fabsf(diff[0]) > 0.001f || fabsf(diff[2]) > 0.001f) {
        yaw = atan2f(diff[0], diff[2]);
    }
    Quat_ToEuler(angle, (f32 *)&Fighter_GetBody(other)->unk60[0x20]);
    if (fabsf(Angle_Wrap(Angle_Wrap(Fighter_GetBody(other)->unk10[1] + angle[1]) - yaw)) < HALF_PI) {
        isBehind = 1;
    }
    flags = Motion_GetFlags(Fighter_GetMotion(other));
    if (flags & 0x200000) {
        kind = Melee_GetReact200000(fighter);
    } else if (flags & 0x400000) {
        kind = Melee_GetReact400000(fighter);
        fighter->unk1444++;
    } else if (flags & 0x800000) {
        kind = Melee_GetReact800000(fighter);
    } else if (Fighter_GetState(other) == 0x9C || (flags & 0x40000)) {
        kind = Melee_GetReact40000(fighter);
    } else {
        level = 0;
        if (CharaInfo_GetFlags30(other) & 4) {
            level = 1;
        }
        if (CharaInfo_GetFlags30(other) & 8) {
            level--;
        }
        if (CharaInfo_GetFlags30(fighter) & 4) {
            level--;
        }
        if (CharaInfo_GetFlags30(fighter) & 8) {
            level++;
        }
        if (func_00218128(other, 6)) {
            level = 1;
        }
        if (other->unkAC4[5] > 0) {
            level = 1;
        }
        if (level > 0 && (Melee_GetFlags(fighter) & 4)) {
            kind = 2;
            if (CharaInfo_GetFlags30(other) & 4) {
                isKiLost = 1;
            }
        } else if (flags & MOTION_100000) {
            kind = Melee_GetReact100000(fighter);
        } else if (flags & 0x20000) {
            if (isBehind ||
                (CharaMotion_GetMark(other->chara, 1, 0, 2) && CHARA_AIM(other)->unkD7D == ~CHARA_AIM(other)->unkD7C)) {
                kind = Melee_GetReact(fighter);
            } else {
                kind = func_0023EF48(fighter);
            }
        } else {
            kind = Melee_GetReact(fighter);
        }
    }
    if (kind == 1) {
        Fighter_SetBit(fighter, 4, 8, 1);
        return;
    }
    if (!IS_GRABBED(kind)) {
        if (other->unkAC4[6] > 0) {
            kind = 2;
        }
    }
    other->unkB48 = kind;
    if (kind != 2) {
        other->unkB4C = func_0023EF28(fighter);
        other->unkB58 = fighter->unk9B0 * func_0023F278(fighter) * func_0023FC68(other);
        if (func_00212878()) {
            other->unkB58 *= 1.0f - func_00203AC8(other);
        }
        other->unkB60 = func_0023F140(fighter);
        if (Melee_GetFlags(fighter) & 0x40) {
            Fighter_SetBit(other, 0, 2, 1);
        }
        Fighter_Say(other, func_001FD1A8(other->unkB48));
    } else {
        other->unkB7C = 3;
        if (isKiLost) {
            Fighter_TakeKi(other, 2000, 0);
        }
    }
    if (func_0023F298(fighter)) {
        FighterFx_SetBits(other, 0x800000);
    }
    power = Melee_GetShake(fighter);
    time = Melee_GetShakeTime(fighter);
    if (Melee_GetFlags(fighter) & 0x800) {
        FighterView_Shake(fighter, power, time);
    }
    FighterView_Shake(other, power, time);
    Fighter_Shake(fighter, power * 0.5f, time * 0.5f);
    Fighter_Shake(other, power * 0.5f, time * 0.5f);
    FighterFx_SetBits(fighter, 0x200000);
    if (Melee_GetFlags(fighter) & 0x10000) {
        FighterFx_SetBits(fighter, 0x20000000);
    }
    if (Melee_GetFlags(fighter) & 0x20000) {
        FighterFx_SetBits(fighter, 0x40000000);
    }
    if (Melee_GetFlags(fighter) & 0x40000) {
        FighterFx_SetBits(fighter, 0x80000000);
    }
    Fighter_SetBit(fighter, 5, 8, 0);
    Fighter_SetBit(fighter, 4, 2, 1);
    if (flags & 2) {
        Fighter_SetBit(fighter, 4, 0x20, 1);
    }
    if (Melee_GetFlags(fighter) & 0x200) {
        Fighter_SetBit(fighter, 5, 0x200, 1);
    }
    if (kind != 2) {
        if (Motion_GetFlags(Fighter_GetMotion(fighter)) & 8) {
            f32 turn = Melee_GetTurn(fighter);
            f32 pitch = Melee_GetPitch(fighter);

            other->unkB54 = (Melee_GetFlags(fighter) & 0x1000) != 0;
            if (Fighter_GetGauge(fighter)->unk2C && num == 0x4A) {
                other->unkB54 = 0;
                turn = 0.0f;
                pitch = -1.2217303f;
            }
            other->unkB5C = Fighter_GetBody(fighter)->unkB4;
            other->unkB6C = turn;
            other->unkB70 = pitch;
            other->unkB64 = 0.0f;
            other->unkB68 = 0.0f;
            Fighter_SetBit(fighter, 3, 0xE, 1);
            Fighter_SetBit(other, 3, 0xE, 1);
        } else {
            other->unkB54 = isBehind;
            other->unkB5C = yaw;
            Fighter_PushYaw(other, other->unkB5C, Melee_GetPush(fighter));
            if (Melee_GetFlags(fighter) & 0x100) {
                f32 turn;
                f32 pitch;

                Fighter_SetBit(other, 6, 1, 1);
                turn = Melee_GetTurn(fighter);
                pitch = Melee_GetPitch(fighter);
                if (other->unkB54) {
                    other->unkB64 = Angle_Wrap(other->unkB5C + turn);
                    other->unkB68 = pitch;
                } else {
                    other->unkB64 = Angle_Wrap(Angle_Wrap(other->unkB5C + turn) + PI);
                    other->unkB68 = -pitch;
                }
            }
            other->unkB6C = 0.0f;
            other->unkB70 = 0.0f;
        }
    }
    if (num == 0x4A) {
        other->unkB55 = fighter->unkB55 = (CharaInfo_GetFlags30(fighter) & 0x80000) != 0;
    } else {
        other->unkB55 = fighter->unkB55 = 0;
    }
    if (IS_GRABBED(kind)) {
        other->unkB80 = Melee_GetDamage(fighter);
    } else {
        value = Melee_GetDamage(fighter);
        bits = 0;
        if (other->unkB54 && !(Motion_GetFlags(Fighter_GetMotion(other)) & MOTION_100000)) {
            value += value / 2;
        }
        switch (num) {
        case 0x38:
        case 0x39:
        case 0x3A:
        case 0x3B:
        case 0x3C:
            bits = 0x2000;
            break;
        case 0x33:
        case 0x34:
        case 0x35:
        case 0x36:
        case 0x37:
            bits = 0x1000;
            break;
        case 0x4F:
        case 0x5D:
            bits = 0x80;
            break;
        }
        func_00203310(other, value, bits);
    }
    if (!Fighter_IsBit(fighter, 8, 1)) {
        value = func_0023ED10(fighter);
        if (func_00203C58(fighter, 0x40)) {
            value += value / 2;
        }
        func_00203810(fighter, value);
    }
    fighter->unk9B4 += Melee_GetPowerGain(fighter);
    if (fighter->unk9B4 > 100000) {
        fighter->unk9B4 = 100000;
    }
    if (Melee_GetFlags(fighter) & 0x400) {
        Fighter_SetBit(other, 0, 1, 0);
        if (Fighter_IsBit(other, 10, 0x200)) {
            Fighter_SetBit(other, 0, 0x10000, 1);
        }
    }
    isStrong = 0;
    switch (kind) {
    case 0x10:
    case 0x11:
    case 0x26:
        isStrong = 1;
        break;
    }
    switch (Fighter_GetAttackNum(fighter)) {
    case 0x1B:
    case 0x33:
    case 0x38:
        if (isStrong) {
            Fighter_SetBit(fighter, 0x10, 0x100, 1);
        }
        break;
    case 0x1C:
    case 0x34:
    case 0x39:
        if (isStrong) {
            Fighter_SetBit(fighter, 0x10, 0x200, 1);
        }
        break;
    case 0x1D:
    case 0x35:
    case 0x3A:
        if (isStrong) {
            Fighter_SetBit(fighter, 0x10, 0x40, 1);
        }
        break;
    case 0x1E:
    case 0x36:
    case 0x3B:
        if (isStrong) {
            Fighter_SetBit(fighter, 0x10, 0x80, 1);
        }
        break;
    case 0x1F:
    case 0x37:
    case 0x3C:
        if (isStrong) {
            Fighter_SetBit(fighter, 0x10, 0x400, 1);
        }
        break;
    case 0x62:
        if (isStrong) {
            Fighter_SetBit(fighter, 0x10, 0x100, 1);
        }
        Fighter_SetBit(fighter, 0x10, 0x800, 1);
        break;
    case 0x63:
        if (isStrong) {
            Fighter_SetBit(fighter, 0x10, 0x200, 1);
        }
        Fighter_SetBit(fighter, 0x10, 0x800, 1);
        break;
    case 0x64:
        if (isStrong) {
            Fighter_SetBit(fighter, 0x10, 0x40, 1);
        }
        Fighter_SetBit(fighter, 0x10, 0x800, 1);
        break;
    case 0x65:
        if (isStrong) {
            Fighter_SetBit(fighter, 0x10, 0x80, 1);
        }
        Fighter_SetBit(fighter, 0x10, 0x800, 1);
        break;
    case 0x66:
        if (isStrong) {
            Fighter_SetBit(fighter, 0x10, 0x400, 1);
        }
        Fighter_SetBit(fighter, 0x10, 0x800, 1);
        break;
    case 0x67:
        Fighter_SetBit(fighter, 0x10, 0x1000, 1);
        break;
    case 0x20:
    case 0x21:
    case 0x22:
        Fighter_SetBit(fighter, 0x10, 0x4000, 1);
        break;
    case 0x23:
    case 0x24:
    case 0x25:
        Fighter_SetBit(fighter, 0x10, 0x8000, 1);
        break;
    }
    fighter->unk143C++;
    if (!(gFighterSys->flags & FIGHTERS_FLAG_4)) {
        gFighterSys->flags |= FIGHTERS_FLAG_4;
        Fighter_SetBit(fighter, 0x10, 0x4000000, 1);
    }
    if (Melee_GetFlags(fighter) & 1) {
        other->unk14A4++;
    }
    func_001FCE88(other, num);
    func_001FD088(fighter, num);
    func_001FD138(num);
}

/*
 * Blasts, techniques and attacks that reach a fighter: whether it is hit, evades or guards, and what that does.
 * The same file as above: func_00201F90 matches only behind func_001FD870.
 */

#define EFFECT_UNK10 0x10 /* Effect.flags */

/* How a fighter reacts to a hit, at 0xB48 of Fighter. */
typedef struct {
    s32 kind;
    s32 unk4;
    u8 unk8[4];
    u8 isBehind;
    u8 unkD;
    f32 unk10;
    f32 yaw;
    f32 unk18;
    f32 unk1C;
    f32 unk20;
    f32 unk24;
    f32 unk28;
    s32 unk2C;
    s32 unk30;
    s32 unk34;
    s32 unk38;
    u8 unk3C[4];
    s32 attack;
    u8 unk44[0x34];
} FighterReact; /* 0x78 */

#define REACT(fighter) ((FighterReact *)&(fighter)->unkB48)

/* The fighter looks along the way of the hit: it comes from behind. */
#define IS_FROM_BEHIND(fighter, yaw) (fabsf(Angle_Wrap(Fighter_GetBody(fighter)->unk10[1] - (yaw))) < HALF_PI)

/* The sounds of a guarded or reflected hit. */
#define PLAY_HIT_SOUND(effect) Sound_PlayAt((effect)->pos, FightClock_Mod(2) ? 0x1B : 0x11)
#define PLAY_GUARD_SOUND(effect) Sound_PlayAt((effect)->pos, FightClock_Mod(2) ? 0xC : 0xD)

s32 FighterHit_GetGuard(Fighter *fighter);
void func_001FD300(Fighter *fighter);
void func_001FD870(void);
s32 func_001FD940(void);
void FighterHit_Update(Fighter *fighter);
void FighterHit_UpdateClash(void);
void func_001FF9F0(Fighter *fighter);
void func_00202078(Fighter *fighter);
void func_00203968(Fighter *fighter, s32 value);
void Side_GetNodePos(s32 side, f32 *pos, s32 node);
void func_0020D048(f32 *pos, f32 near, f32 far, f32 arg3, f32 arg4);
void func_0020D240(f32 *pos, f32 near, f32 far, f32 arg3, f32 arg4);
void func_0020E478(Fighter *fighter, f32 *dir, f32 speed);
void Sound_PlayAt(f32 *pos, s32 id); /* a sound */
f32 func_00210A98(Fighter *fighter);
void func_00211418(Fighter *fighter, s32 bits);
s32 func_00212408(Fighter *fighter, s32 attack, u8 arg2, u8 arg3);
s32 Fighter_IsDown(Fighter *fighter);
s32 func_00212820(Fighter *fighter);
void func_00212890(s32 time);
s32 FightClock_Mod(s32 num); /* the clock of the fight modulo that */
s32 func_0023F440(Fighter *fighter);
s32 EffectShot_GetFlags(Effect *effect); /* bits of the blast */
s32 EffectShot_GetDamage(Effect *effect);
s32 EffectShot_GetGuardDamage(Effect *effect);
s32 EffectShot_GetKi(Effect *effect);
s32 EffectShot_GetReact(Effect *effect);
s32 func_002407A0(Effect *effect);
s32 func_00240848(Effect *effect);
s32 func_002408F0(Effect *effect);
s32 func_00240980(Effect *effect);
f32 EffectShot_GetPush(Effect *effect);
f32 EffectShot_GetGuardPush(Effect *effect);
s32 Tech_GetKind(Fighter *fighter, s32 attack); /* the values of a technique */
s32 func_00240FC8(Fighter *fighter, s32 attack);
s32 func_00240FF0(Fighter *fighter, s32 attack);
s32 Large_GetFlags(Fighter *fighter, s32 attack);
f32 Large_GetPush(Fighter *fighter, s32 attack);
f32 Large_GetGuardPush(Fighter *fighter, s32 attack);
s32 Large_GetKi(Fighter *fighter, s32 attack);
s32 Large_GetReact(Fighter *fighter, s32 attack);
s32 func_00241820(Fighter *fighter, s32 attack);
s32 func_00241868(Fighter *fighter, s32 attack);
s32 func_002418A0(Fighter *fighter, s32 attack);
s32 func_002418E8(Fighter *fighter, s32 attack);
s32 func_00241920(Fighter *fighter, s32 attack);
s32 func_00241958(Fighter *fighter, s32 attack);
f32 func_00241A00(Fighter *fighter, s32 attack);
f32 func_00241A58(Fighter *fighter, s32 attack);
s32 Small_GetTime(Fighter *fighter, s32 attack);
s32 func_00241DD0(Fighter *fighter, s32 attack);
s32 func_00241E30(Fighter *fighter, s32 attack);
s32 Small_GetReact(Fighter *fighter, s32 attack);
s32 func_00241ED0(Fighter *fighter, s32 attack);
s32 func_00241F00(Fighter *fighter, s32 attack);
f32 Small_GetPush(Fighter *fighter, s32 attack);
f32 Small_GetGuardPush(Fighter *fighter, s32 attack);
s32 func_00241F80(Fighter *fighter, s32 attack);

/* The direction that a hit comes with; returns its angle around the vertical axis. */
f32 func_00200550(Fighter *fighter, Effect *effect, f32 *dir) {
    VuVec pos;

    if (effect->unk54 == 0) {
        if (effect->type == 0) {
            sceVu0SubVector(dir, effect->pos, effect->prevPos);
        } else if (effect->data == NULL) {
            sceVu0SubVector(dir, effect->pos, effect->prevPos);
        } else {
            s32 attack = effect->data->kind;
            s32 kind = Tech_GetKind(Fighter_Get(effect->data->side), attack);

            if (kind == 0 || kind == 2) {
                sceVu0SubVector(dir, effect->pos, effect->from);
            } else {
                sceVu0SubVector(dir, effect->pos, effect->prevPos);
            }
        }
    } else {
        Side_GetNodePos(fighter->side, pos, 3);
        sceVu0SubVector(dir, pos, effect->pos);
    }
    if (fabsf(dir[0]) > 0.001f || fabsf(dir[2]) > 0.001f) {
        sceVu0Normalize(dir, dir);
        return atan2f(dir[0], dir[2]);
    }
    if (fabsf(dir[1]) > 0.001f) {
        sceVu0Normalize(dir, dir);
    }
    return 0.0f;
}

/* The fighter guards a blast. */
s32 func_00200680(Fighter *fighter, Effect *effect) {
    VuVec dir;
    s32 state;
    s32 value;
    f32 yaw;

    if (Fighter_IsBit(fighter, 3, 2)) {
        return 0;
    }
    state = FighterHit_GetGuard(fighter);
    yaw = func_00200550(fighter, effect, dir);
    if (state != 9 && IS_FROM_BEHIND(fighter, yaw)) {
        return 0;
    }
    if ((EffectShot_GetFlags(effect) & 1) && state != 9) {
        return 0;
    }
    value = EffectShot_GetGuardDamage(effect);
    switch (state) {
    case 0:
    case 7:
        return 0;
    case 8:
        value /= 2;
        break;
    }
    Fighter_SetBit(fighter, 4, 0x200, 1);
    func_00203310(fighter, value, 0xC);
    switch (func_00240980(effect)) {
    case 0xE:
        Sound_PlayAt(effect->pos, 0x42);
        break;
    case 0xF:
        PLAY_GUARD_SOUND(effect);
        break;
    default:
        PLAY_HIT_SOUND(effect);
        break;
    }
    func_0020E478(fighter, dir, EffectShot_GetGuardPush(effect));
    FighterView_Shake(fighter, 3.0f, 0.1f);
    Fighter_Shake(fighter, 1.0f, 0.1f);
    fighter->unk1474++;
    return 1;
}

/* The fighter guards a technique of the first two kinds. */
s32 func_00200890(Fighter *fighter, Effect *effect) {
    VuVec dir;
    Fighter *other;
    s32 attack;
    s32 state;
    s32 value;
    f32 yaw;

    if (Fighter_IsBit(fighter, 3, 8)) {
        return 0;
    }
    if (effect->data == NULL) {
        return 0;
    }
    state = FighterHit_GetGuard(fighter);
    yaw = func_00200550(fighter, effect, dir);
    if (state != 9 && IS_FROM_BEHIND(fighter, yaw)) {
        return 0;
    }
    attack = effect->data->kind;
    other = Fighter_Get(effect->data->side);
    if (func_00241F80(other, attack) & 0x200000) {
        return 0;
    }
    value = func_00241E30(other, attack);
    switch (state) {
    case 0:
    case 7:
        return 0;
    case 8:
        value /= 2;
        break;
    }
    Fighter_SetBit(fighter, 4, 0x200, 1);
    func_00203310(fighter, value, 0xC);
    switch (func_00241F00(other, attack)) {
    case 0:
        break;
    case 1:
        PLAY_HIT_SOUND(effect);
        break;
    case 2:
        Sound_PlayAt(effect->pos, 0x47);
        break;
    case 3:
        Sound_PlayAt(effect->pos, 0x4A);
        break;
    }
    func_0020E478(fighter, dir, Small_GetGuardPush(other, attack));
    FighterView_Shake(fighter, 3.0f, 0.2f);
    Fighter_Shake(fighter, 1.0f, 0.2f);
    return 1;
}

/* The fighter guards a technique of the other three kinds. */
s32 func_00200AD0(Fighter *fighter, Effect *effect) {
    VuVec dir;
    Fighter *other;
    s32 attack;
    s32 state;
    s32 value;
    s32 bits;
    s32 isGrab = 0;
    f32 yaw;
    f32 speed;

    if (Fighter_IsBit(fighter, 3, 4)) {
        return 0;
    }
    if (effect->data == NULL) {
        return 0;
    }
    attack = effect->data->kind;
    other = Fighter_Get(effect->data->side);
    state = FighterHit_GetGuard(fighter);
    switch (Large_GetReact(other, attack)) {
    case 0x1B:
    case 0x1C:
        if (func_0023F440(fighter) == 4 && !(Large_GetFlags(other, attack) & 0x100000)) {
            switch (func_00241958(other, attack)) {
            case 0:
                break;
            case 1:
                PLAY_HIT_SOUND(effect);
                break;
            case 2:
                Sound_PlayAt(effect->pos, 0x47);
                break;
            case 3:
                Sound_PlayAt(effect->pos, 0x4A);
                break;
            }
            return 1;
        }
        isGrab = 1;
        break;
    }
    yaw = func_00200550(fighter, effect, dir);
    if (state != 9 && IS_FROM_BEHIND(fighter, yaw)) {
        return 0;
    }
    if (Large_GetFlags(other, attack) & 1) {
        if (isGrab || state != 9) {
            return 0;
        }
    }
    if (func_00203C58(other, 0x10000000) && state != 9) {
        return 0;
    }
    if ((func_00240FC8(other, attack) & 3) && *(f32 *)other->unkA30 >= 0.9999f && (Large_GetFlags(other, attack) & 8) &&
        state != 9) {
        return 0;
    }
    switch (state) {
    case 0:
    case 7:
        return 0;
    }
    speed = Large_GetGuardPush(other, attack);
    switch (func_00241920(other, attack)) {
    case 0:
        Fighter_SetBit(fighter, 4, 0x200, 1);
        break;
    case 1:
        Fighter_SetBit(fighter, 4, 0x400, 1);
        break;
    case 2:
        Fighter_SetBit(fighter, 4, 0x400, 1);
        break;
    }
    value = func_00212408(other, attack, 1, 0);
    if (state == 8) {
        value /= 2;
    }
    bits = 0xC;
    if (func_00203C58(other, 0x8000000)) {
        bits = 0xD;
    }
    func_00203310(fighter, value, bits);
    switch (func_00241958(other, attack)) {
    case 0:
        break;
    case 1:
        PLAY_HIT_SOUND(effect);
        break;
    case 2:
        Sound_PlayAt(effect->pos, 0x47);
        break;
    case 3:
        Sound_PlayAt(effect->pos, 0x4A);
        break;
    }
    func_0020E478(fighter, dir, speed);
    FighterView_Shake(fighter, 5.0f, 0.3f);
    Fighter_Shake(fighter, 1.0f, 0.3f);
    return 1;
}

/* A blast hits the fighter. */
s32 func_00200EF8(Fighter *fighter, Effect *effect) {
    VuVec dir;
    s32 flags;
    s32 level;
    s32 kind;
    s32 isBehind;
    f32 yaw;

    if (effect->blast == NULL) {
        return 0;
    }
    flags = Motion_GetFlags(Fighter_GetMotion(fighter));
    if (Fighter_IsBit(fighter, 3, 2)) {
        return 0;
    }
    if (flags & 0x40) {
        return 1;
    }
    yaw = func_00200550(fighter, effect, dir);
    if (IS_FROM_BEHIND(fighter, yaw)) {
        isBehind = 1;
    } else {
        isBehind = 0;
    }
    if (fighter->unkAC4[6] > 0) {
        kind = 2;
    } else if (flags & MOTION_100000) {
        kind = func_002407A0(effect);
    } else if (flags & 0x800000) {
        kind = func_00240848(effect);
    } else if (flags & 0x40000) {
        kind = func_002408F0(effect);
    } else {
        level = 0;
        if (CharaInfo_GetFlags30(fighter) & 4) {
            level = 1;
        }
        if (func_00218128(fighter, 6)) {
            level = 1;
        }
        if (fighter->unkAC4[5] > 0) {
            level = 1;
        }
        if (level > 0 && (EffectShot_GetFlags(effect) & 0x10)) {
            kind = 2;
        } else if ((flags & 0x20000) && (EffectShot_GetFlags(effect) & 0x10)) {
            if (CharaMotion_GetMark(fighter->chara, 1, 0, 2) &&
                CHARA_AIM(fighter)->unkD7D == ~CHARA_AIM(fighter)->unkD7C) {
                kind = EffectShot_GetReact(effect);
            } else {
                kind = 2;
            }
        } else {
            kind = EffectShot_GetReact(effect);
        }
    }
    if (kind == 2) {
        FighterReact *react = REACT(fighter);

        react->kind = 2;
        react->unk34 = 3;
    } else {
        FighterReact *react = REACT(fighter);

        react->kind = kind;
        react->unk10 = 0.0f;
        react->unk18 = 0.0f;
        fighter->unkB64 = 0.0f;
        fighter->unkB68 = 0.0f;
        react->yaw = yaw;
        react->isBehind = isBehind;
        func_0020E478(fighter, dir, EffectShot_GetPush(effect));
        Fighter_Say(fighter, 0);
    }
    FighterFx_SetBits(fighter, 0x800000);
    if (func_00240980(effect) == 0xE) {
        Sound_PlayAt(effect->pos, 0x42);
    } else {
        PLAY_HIT_SOUND(effect);
    }
    func_00203310(fighter, EffectShot_GetDamage(effect), 0);
    FighterView_Shake(fighter, 3.0f, 0.1f);
    Fighter_Shake(fighter, 1.0f, 0.1f);
    switch (effect->blast->kind) {
    case 1:
    case 2:
    case 3:
    case 5:
    case 6:
    case 7:
    case 9:
    case 10:
    case 11:
        Fighter_SetBit(fighter, 0x10, 0x10000, 1);
        break;
    }
    fighter->unk1470++;
    return 1;
}

/* A technique of the first two kinds hits the fighter. */
s32 func_00201250(Fighter *fighter, Effect *effect) {
    VuVec dir;
    Fighter *other;
    s32 attack;
    s32 kind;
    s32 isBehind;
    s32 value;
    s32 bits;
    f32 yaw;

    if (Fighter_IsBit(fighter, 3, 8)) {
        return 0;
    }
    if (effect->data == NULL) {
        return 0;
    }
    yaw = func_00200550(fighter, effect, dir);
    if (IS_FROM_BEHIND(fighter, yaw)) {
        isBehind = 1;
    } else {
        isBehind = 0;
    }
    attack = effect->data->kind;
    other = Fighter_Get(effect->data->side);
    if (Tech_GetKind(other, attack) != 4 && fabsf(func_00210A98(other)) > HALF_PI) {
        return 0;
    }
    if (Motion_GetFlags(Fighter_GetMotion(fighter)) & MOTION_100000) {
        kind = func_00241ED0(other, attack);
    } else {
        kind = Small_GetReact(other, attack);
    }
    if (kind == 0) {
        kind = 3;
    }
    if (kind == 1) {
        return 0;
    }
    if (fighter->unkAC4[6] > 0) {
        kind = 2;
    }
    if (kind != 2) {
        FighterReact *react = REACT(fighter);

        react->kind = kind;
        react->unk10 = 0.0f;
        react->unk18 = 0.0f;
        fighter->unkB64 = 0.0f;
        fighter->unkB68 = 0.0f;
        react->yaw = yaw;
        react->isBehind = isBehind;
        func_0020E478(fighter, dir, Small_GetPush(other, attack));
        switch (kind) {
        case 0x15:
        case 0x16:
        case 0x17:
        case 0x18:
        case 0x19:
        case 0x1A:
            fighter->unkB74 = Small_GetTime(other, attack);
            if (func_00203C58(fighter, 0x80000)) {
                fighter->unkB74 /= 2;
            }
            break;
        }
    }
    FighterFx_SetBits(fighter, 0x800000);
    switch (func_00241F00(other, attack)) {
    case 1:
        PLAY_HIT_SOUND(effect);
        Fighter_Say(fighter, 0);
        break;
    case 0:
        Fighter_Say(fighter, 0);
        break;
    case 2:
        Sound_PlayAt(effect->pos, 0x47);
        Fighter_Say(fighter, 1);
        break;
    case 3:
        Sound_PlayAt(effect->pos, 0x4A);
        Fighter_Say(fighter, 3);
        break;
    }
    value = func_00241DD0(other, attack);
    bits = 0;
    switch (attack) {
    case 0:
        bits = 0x80;
        break;
    case 1:
        bits = 0x100;
        break;
    }
    func_00203310(fighter, value, bits);
    FighterView_Shake(fighter, 3.0f, 0.2f);
    Fighter_Shake(fighter, 1.0f, 0.2f);
    return 1;
}

/* A technique of the other three kinds hits the fighter. */
void func_00201568(Fighter *fighter, Fighter *other, Effect *effect, s32 kind, f32 yaw, u8 isBehind, f32 *dir) {
    FighterReact *react = REACT(fighter);
    s32 attack = effect->data->kind;
    s32 value;
    s32 bits;

    react->kind = kind;
    react->unk10 = 0.0f;
    react->unk18 = 0.0f;
    react->attack = attack;
    Fighter_SetBit(fighter, 6, 1, 1);
    if (isBehind) {
        fighter->unkB64 = yaw;
        fighter->unkB68 = 0.0f;
    } else {
        fighter->unkB64 = Angle_Wrap(yaw + PI);
        fighter->unkB68 = 0.0f;
    }
    react->yaw = yaw;
    react->isBehind = isBehind;
    func_0020E478(fighter, dir, Large_GetPush(other, attack));
    FighterFx_SetBits(fighter, 0x800000);
    switch (func_00241958(other, attack)) {
    case 0:
        Fighter_Say(fighter, 0);
        break;
    case 1:
        PLAY_HIT_SOUND(effect);
        Fighter_Say(fighter, 0);
        break;
    case 2:
        Sound_PlayAt(effect->pos, 0x47);
        Fighter_Say(fighter, 1);
        break;
    case 3:
        Sound_PlayAt(effect->pos, 0x4A);
        Fighter_Say(fighter, 3);
        break;
    }
    value = func_00212408(other, attack, 0, 0);
    bits = 0;
    switch (attack) {
    case 2:
        bits = 0x200;
        break;
    case 3:
        bits = 0x400;
        break;
    case 4:
        bits = 0x800;
        break;
    }
    if (func_00203C58(other, 0x8000000)) {
        bits |= 1;
    }
    func_00203310(fighter, value, bits);
    Fighter_SetBit(fighter, 6, 0x10, 1);
    func_0020D048(effect->pos, 100.0f, 1500.0f, 5.0f, 0.3f);
    func_0020D240(effect->pos, 100.0f, 1000.0f, 1.0f, 0.3f);
    Fighter_SetBit(fighter, 1, 0x40000, 1);
    Fighter_SetBit(fighter, 1, 0x80000, 1);
    if (func_00240FC8(other, attack) == 2) {
        Fighter_SetBit(other, 4, 0x4000000, 1);
    }
    fighter->unk1168 = 0;
    if (attack == 4 && !Fighter_IsBit(fighter, 1, 1)) {
        Fighter_SetBit(fighter, 0, 1, 0);
        if (Fighter_IsBit(fighter, 10, 0x200)) {
            Fighter_SetBit(fighter, 0, 0x10000, 1);
        }
    }
    switch (attack) {
    case 2:
    case 3:
        func_00212890(90);
        break;
    case 4:
        func_00212890(120);
        break;
    }
}

/* The same without a reaction. */
void func_00201968(Fighter *fighter, Fighter *other, Effect *effect) {
    s32 attack = effect->data->kind;
    s32 value;
    s32 bits;

    FighterFx_SetBits(fighter, 0x800000);
    switch (func_00241958(other, attack)) {
    case 0:
        Fighter_Say(fighter, 0);
        break;
    case 1:
        PLAY_HIT_SOUND(effect);
        Fighter_Say(fighter, 0);
        break;
    case 2:
        Sound_PlayAt(effect->pos, 0x47);
        Fighter_Say(fighter, 1);
        break;
    case 3:
        Sound_PlayAt(effect->pos, 0x4A);
        Fighter_Say(fighter, 3);
        break;
    }
    value = func_00212408(other, attack, 0, 0);
    bits = 0;
    switch (attack) {
    case 2:
        bits = 0x200;
        break;
    case 3:
        bits = 0x400;
        break;
    case 4:
        bits = 0x800;
        break;
    }
    if (func_00203C58(other, 0x8000000)) {
        bits |= 1;
    }
    func_00203310(fighter, value, bits);
    Fighter_SetBit(fighter, 6, 0x10, 1);
    func_0020D048(effect->pos, 100.0f, 1500.0f, 5.0f, 0.3f);
    func_0020D240(effect->pos, 100.0f, 1000.0f, 1.0f, 0.3f);
}

/* A technique that takes hold of the fighter (guess): both get its values. */
void func_00201B90(Fighter *fighter, Fighter *other, Effect *effect, s32 kind) {
    FighterReact *react = REACT(fighter);
    s32 attack = effect->data->kind;
    s32 flags;
    s32 isBehind;

    if (other->unkB48 >= 3) {
        return;
    }
    react->kind = kind;
    react->unk10 = 0.0f;
    react->unk18 = 0.0f;
    fighter->unkB64 = 0.0f;
    fighter->unkB68 = 0.0f;
    other->unkAB0 = attack;
    other->unkAB4 = func_002418E8(other, attack);
    flags = Large_GetFlags(other, attack);
    isBehind = 0;
    if (flags & 0x8000) {
        isBehind = 1;
    }
    if (flags & 0x800) {
        other->unkAB8 = 1;
        other->unkABC = func_00241A00(other, attack);
        other->unkAC0 = func_00241A58(other, attack);
    } else {
        other->unkAB8 = 0;
        other->unkABC = 0.0f;
        other->unkAC0 = 0.0f;
    }
    if (flags & 0x20) {
        other->unkAB9 = 1;
    } else {
        other->unkAB9 = 0;
    }
    if (flags & 0x2000000) {
        other->unkABA = 1;
    } else {
        other->unkABA = 0;
    }
    Fighter_SetBit(other, 4, 0x4000000, 1);
    fighter->unkAB0 = other->unkAB0;
    fighter->unkAB4 = other->unkAB4;
    fighter->unkAB8 = other->unkAB8;
    fighter->unkAB9 = other->unkAB9;
    fighter->unkABA = other->unkABA;
    fighter->unkABC = other->unkABC;
    fighter->unkAC0 = other->unkAC0;
    fighter->unkB54 = isBehind;
    switch (func_00241958(other, attack)) {
    case 0:
        break;
    case 1:
        PLAY_HIT_SOUND(effect);
        break;
    case 2:
        Sound_PlayAt(effect->pos, 0x47);
        break;
    case 3:
        Sound_PlayAt(effect->pos, 0x4A);
        break;
    }
}

s32 func_00201D90(Fighter *fighter, Effect *effect) {
    VuVec dir;
    Fighter *other;
    s32 attack;
    s32 kind;
    s32 isBehind;
    s32 shape;
    f32 yaw;

    if (Fighter_IsBit(fighter, 3, 4)) {
        return 0;
    }
    if (effect->data == NULL) {
        return 0;
    }
    yaw = func_00200550(fighter, effect, dir);
    if (IS_FROM_BEHIND(fighter, yaw)) {
        isBehind = 1;
    } else {
        isBehind = 0;
    }
    attack = effect->data->kind;
    other = Fighter_Get(effect->data->side);
    shape = Tech_GetKind(other, attack);
    if ((shape == 0 || shape == 2) && fabsf(func_00210A98(other)) > HALF_PI) {
        return 0;
    }
    if (Motion_GetFlags(Fighter_GetMotion(fighter)) & MOTION_100000) {
        if (effect->flags & EFFECT_UNK10) {
            kind = func_002418A0(other, attack);
        } else {
            kind = func_00241868(other, attack);
        }
    } else {
        if (effect->flags & EFFECT_UNK10) {
            kind = func_00241820(other, attack);
        } else {
            kind = Large_GetReact(other, attack);
        }
    }
    if (kind == 0) {
        kind = 3;
    }
    if (kind == 1) {
        return 0;
    }
    if (kind == 2) {
        func_00201968(fighter, other, effect);
    } else if (kind == 0x1B || kind == 0x1C) {
        func_00201B90(fighter, other, effect, kind);
    } else if (fighter->unkAC4[6] > 0) {
        func_00201968(fighter, other, effect);
    } else {
        func_00201568(fighter, other, effect, kind, yaw, isBehind, dir);
    }
    return 1;
}

/* The attacks of all fighters against each other. */
void func_00201F90(void) {
    s32 i;

    for (i = 0; i < Fighter_GetNum(); i++) {
        func_001FD300(Fighter_Get(i));
    }
    if (func_001FD940()) {
        return;
    }
    func_001FD870();
    for (i = 0; i < Fighter_GetNum(); i++) {
        Fighter *fighter = Fighter_Get(i);

        func_00202078(fighter);
        FighterHit_Update(fighter);
    }
    FighterHit_UpdateClash();
    for (i = 0; i < Fighter_GetNum(); i++) {
        func_001FF9F0(Fighter_Get(i));
    }
}

void func_00202078(Fighter *fighter) {
    fighter->unkBF0 = -1;
}

/* The fighter gets out of the way of a blast or technique (guess). */
s32 func_00202088(s32 side, Effect *effect) {
    Fighter *fighter = Fighter_Get(side);
    Fighter *other;
    s32 attack;
    s32 canEvade;
    s32 isLarge;

    if (func_0020A658(side)) {
        return 1;
    }
    if (effect->type == 0) {
        return Fighter_IsBit(fighter, 3, 2) != 0;
    }
    canEvade = 0;
    isLarge = 0;
    if (effect->data == NULL) {
        return 0;
    }
    attack = effect->data->kind;
    other = Fighter_Get(effect->data->side);
    if (effect->data != NULL) {
        switch (attack) {
        case 0:
        case 1:
            if (Fighter_IsBit(fighter, 3, 8)) {
                return 1;
            }
            if (func_00241F80(other, attack) & 0x400000) {
                canEvade = 1;
            }
            break;
        case 2:
        case 3:
        case 4:
            if (Fighter_IsBit(fighter, 3, 4)) {
                return 0;
            }
            canEvade = 1;
            isLarge = 1;
            break;
        }
    }
    if (func_00203C58(fighter, 0x100000000) && !Fighter_IsDown(fighter) && Fighter_IsBit(fighter, 0, 0x4000) &&
        Fighter_GetGauge(fighter)->unk2B && canEvade) {
        Fighter_SetBit(fighter, 4, 0x80000000, 1);
        Fighter_SetBit(fighter, 0, 0x4000, 0);
        return 1;
    }
    if (!func_00212820(fighter)) {
        return 0;
    }
    if ((Motion_GetFlags(Fighter_GetMotion(fighter)) & 0x10031) && !EftHit_GetHitCount(effect) && canEvade) {
        if (fighter->unk1168 > 0) {
            Fighter_SetBit(fighter, 4, 0x80000000, 1);
            func_00203968(fighter, 50000);
            if (func_00203C58(fighter, 0x20000) && isLarge) {
                func_00203968(fighter, 50000);
            }
            Fighter_Say(fighter, 0x1F);
            Fighter_SetBit(fighter, 0x10, 0x800000, 1);
            return 1;
        }
        if (fighter->unkAC4[1] > 0) {
            fighter->unkAC4[1]--;
            Fighter_SetBit(fighter, 4, 0x80000000, 1);
            switch (fighter->unkAC4[3]) {
            case 0:
                Fighter_SetBit(fighter, 0xF, 0x400, 1);
                break;
            case 1:
                Fighter_SetBit(fighter, 0xF, 0x800, 1);
                break;
            }
            return 1;
        }
        if (fighter->unkAC4[2] > 0) {
            fighter->unkAC4[2]--;
            Fighter_SetBit(fighter, 4, 0x80000000, 1);
            switch (fighter->unkAC4[3]) {
            case 0:
                Fighter_SetBit(fighter, 0xF, 0x400, 1);
                break;
            case 1:
                Fighter_SetBit(fighter, 0xF, 0x800, 1);
                break;
            }
            return 1;
        }
    }
    return 0;
}

/* The fighter strikes a blast away. */
s32 func_002023D0(s32 side, Effect *effect) {
    VuVec dir;
    Fighter *fighter;
    s32 isReady = 0;
    f32 yaw;

    fighter = Fighter_Get(side);
    if (effect->type != 0) {
        return 0;
    }
    if (effect->unk54 == 1) {
        return 0;
    }
    if (effect->blast == NULL) {
        return 0;
    }
    if (EffectShot_GetFlags(effect) & 2) {
        return 0;
    }
    if (!func_00212820(fighter)) {
        return 0;
    }
    if (!Fighter_IsBit(fighter, 3, 0x30) && func_00218128(fighter, 7)) {
        Sound_PlayAt(effect->pos, 0x13);
        return 1;
    }
    yaw = func_00200550(fighter, effect, dir);
    if (IS_FROM_BEHIND(fighter, yaw)) {
        return 0;
    }
    if (Fighter_IsBit(fighter, 3, 0x4000) && fighter->unk1170 > 0 && !(CharaInfo_GetFlags30(fighter) & 2)) {
        isReady = 1;
        Fighter_SetBit(fighter, 4, 0x80000, 1);
    }
    if (!isReady) {
        switch (effect->blast->kind) {
        case 0:
        case 4:
        case 8:
            if (!Fighter_IsBit(fighter, 3, 0x40)) {
                return 0;
            }
            break;
        default:
            if (!Fighter_IsBit(fighter, 3, 0x80)) {
                return 0;
            }
            break;
        }
    }
    switch (func_00240980(effect)) {
    case 0xE:
    case 0xF:
        PLAY_GUARD_SOUND(effect);
        break;
    default:
        Sound_PlayAt(effect->pos, 0x13);
        break;
    }
    Fighter_Say(fighter, 0xB);
    func_00203968(fighter, 10000);
    Fighter_SetBit(fighter, 0x10, 0x2000000, 1);
    fighter->unk1478++;
    func_00211418(fighter, 0x2000000);
    return 1;
}

s32 func_00202630(s32 side, Effect *effect) {
    VuVec dir;
    Fighter *fighter = Fighter_Get(side);
    f32 yaw;

    if (effect->type != 0) {
        return 0;
    }
    if (effect->unk54 == 1) {
        return 0;
    }
    if (effect->blast == NULL) {
        return 0;
    }
    if (EffectShot_GetFlags(effect) & 2) {
        return 0;
    }
    if (!Fighter_IsBit(fighter, 3, 0x100)) {
        return 0;
    }
    if (!func_00212820(fighter)) {
        return 0;
    }
    yaw = func_00200550(fighter, effect, dir);
    if (IS_FROM_BEHIND(fighter, yaw)) {
        return 0;
    }
    switch (func_00240980(effect)) {
    case 0xE:
    case 0xF:
        PLAY_GUARD_SOUND(effect);
        break;
    default:
        Sound_PlayAt(effect->pos, 0x13);
        break;
    }
    Fighter_Say(fighter, 0xB);
    Fighter_SetBit(fighter, 0x10, 0x2000000, 1);
    fighter->unk1478++;
    func_00211418(fighter, 0x2000000);
    return 1;
}

/* The fighter takes the ki of a blast or technique for itself. */
s32 func_00202798(s32 side, Effect *effect) {
    VuVec dir;
    Fighter *fighter;
    s32 value = 0;
    f32 yaw;

    fighter = Fighter_Get(side);
    if (effect->unk54 == 1) {
        return 0;
    }
    if (!Fighter_IsBit(fighter, 3, 0x30)) {
        s32 isReady = 0;

        if (Fighter_IsBit(fighter, 3, 0x4000) && fighter->unk1170 > 0 && (CharaInfo_GetFlags30(fighter) & 2)) {
            isReady = 1;
            Fighter_SetBit(fighter, 4, 0x80000, 1);
        }
        if (!isReady) {
            return 0;
        }
    }
    if (!func_00212820(fighter)) {
        return 0;
    }
    yaw = func_00200550(fighter, effect, dir);
    if (IS_FROM_BEHIND(fighter, yaw)) {
        return 0;
    }
    if (effect->type == 0) {
        if (EffectShot_GetFlags(effect) & 2) {
            return 0;
        }
        switch (func_00240980(effect)) {
        case 0xE:
        case 0xF:
            return 0;
        }
        value = EffectShot_GetKi(effect) * 3;
    } else {
        Fighter *other;
        s32 attack;
        s32 num;

        if (effect->data == NULL) {
            return 0;
        }
        attack = effect->data->kind;
        other = Fighter_Get(effect->data->side);
        switch (attack) {
        case 0:
        case 1:
            return 0;
        case 2:
        case 3:
        case 4:
            if (!(Large_GetFlags(other, attack) & 2)) {
                return 0;
            }
            value = Large_GetKi(other, attack);
            num = func_00240FF0(other, attack);
            if (num >= 2) {
                value /= num;
            }
            break;
        }
    }
    Sound_PlayAt(effect->pos, 0x37);
    func_00203810(fighter, value);
    FighterFx_SetBits(fighter, 0x20000000000);
    fighter->unk1478++;
    return 1;
}

/* Whether the fighter guards a blast or technique. */
s32 func_002029C8(s32 side, Effect *effect) {
    Fighter *fighter = Fighter_Get(side);
    s32 isGuarded = 0;

    if (effect->type == 0) {
        isGuarded = func_00200680(fighter, effect);
    } else if (effect->data != NULL) {
        switch (effect->data->kind) {
        case 0:
        case 1:
            isGuarded = func_00200890(fighter, effect);
            break;
        case 2:
        case 3:
        case 4:
            isGuarded = func_00200AD0(fighter, effect);
            break;
        }
    }
    if (isGuarded && FighterHit_GetGuard(fighter) == 8) {
        Fighter_SetBit(fighter, 0x10, 0x1000000, 1);
    }
    return isGuarded;
}

/* Whether a blast or technique hits the fighter. */
s32 func_00202AA8(s32 side, Effect *effect) {
    Fighter *fighter = Fighter_Get(side);
    s32 isHit = 0;

    switch (fighter->unkB48) {
    case 0x9:
    case 0xA:
    case 0xB:
    case 0xC:
    case 0x10:
    case 0x11:
    case 0x12:
    case 0x13:
    case 0x14:
    case 0x1B:
    case 0x1C:
    case 0x20:
    case 0x23:
    case 0x25:
    case 0x26:
    case 0x27:
        return 1;
    }
    if (effect->type == 0) {
        isHit = func_00200EF8(fighter, effect);
    } else if (effect->data != NULL) {
        switch (effect->data->kind) {
        case 0:
        case 1:
            isHit = func_00201250(fighter, effect);
            break;
        case 2:
        case 3:
        case 4:
            isHit = func_00201D90(fighter, effect);
            break;
        }
    }
    if (isHit) {
        if (!(gFighterSys->flags & FIGHTERS_FLAG_4)) {
            gFighterSys->flags |= FIGHTERS_FLAG_4;
            Fighter_SetBit(Fighter_Get(effect->side), 0x10, 0x4000000, 1);
        }
    }
    return isHit;
}

void func_00202BC0(void) {
}

/* Two fighters that hold each other at the same time: both let go (guess). */
void func_00202BC8(void) {
    Fighter *a = Fighter_Get(0);
    Fighter *b = Fighter_Get(1);
    FighterReact *reactA;
    FighterReact *reactB;
    u8 isHeld[2] = { 0 };

    switch (a->unkB48) {
    case 0x12:
    case 0x13:
    case 0x14:
    case 0x1B:
    case 0x1C:
    case 0x20:
        isHeld[0] = 1;
        break;
    }
    switch (b->unkB48) {
    case 0x12:
    case 0x13:
    case 0x14:
    case 0x1B:
    case 0x1C:
    case 0x20:
        isHeld[1] = 1;
        break;
    }
    if (isHeld[0] && isHeld[1]) {
        reactA = REACT(a);
        reactB = REACT(b);
        Fighter_SetBit(a, 4, 0x800000, 0);
        Fighter_SetBit(b, 4, 0x800000, 0);
        Fighter_SetBit(a, 4, 0x4000000, 0);
        Fighter_SetBit(b, 4, 0x4000000, 0);
        Fighter_SetBit(a, 6, 1, 0);
        Fighter_SetBit(b, 6, 1, 0);
        memset(reactA, 0, sizeof(FighterReact));
        memset(reactB, 0, sizeof(FighterReact));
        memset(a->unkA50, 0, 0x60);
        memset(b->unkA50, 0, 0x60);
        memset(&a->unkAB0, 0, 0x14);
        memset(&b->unkAB0, 0, 0x14);
        reactA->kind = 0xF;
        reactB->kind = 0xF;
        a->unkB60 = 4.6296296f;
        b->unkB60 = 4.6296296f;
    }
}
