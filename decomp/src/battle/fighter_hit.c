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
s32 Fighter_TakeHealth(Fighter *fighter, s32 value, s32 bits); /* gives the damage */
s32 Fighter_TakeKi(Fighter *fighter, s32 value, s32 arg2); /* takes ki away */
void Fighter_AddStock(Fighter *fighter, s32 value);
void Fighter_TakeStock(Fighter *fighter, s32 value);
s32 Fighter_IsKiEmpty(Fighter *fighter); /* no ki left */
void FighterFx_SetBits(Fighter *fighter, u64 bits);
s32 FighterPad_IsHeld(Fighter *fighter, s32 button);
void Fighter_PushYaw(Fighter *fighter, f32 yaw, f32 speed); /* pushes it away */
void Fighter_AskSound(Fighter *fighter, s32 num);
f32 Fighter_GetOtherYaw(Fighter *fighter);
s32 Fighter_GetOtherSide(Fighter *fighter); /* side of the other one */
void Fighter_NoteLesson(Fighter *fighter, s32 bits);
s32 Fighter_GetTechNum(Fighter *fighter);
s32 Fighter_IsDown(Fighter *fighter); /* no health left */
s32 Fighter_CanAct(Fighter *fighter);
void Fight_AddRingWait(s32 time);
s32 FightClock_Mod(s32 num);
void Fighter_Shake(Fighter *fighter, f32 power, f32 time); /* shakes the controller (guess) */
void Fighter_Say(Fighter *fighter, s32 arg1);
s32 Fighter_IsOnSomething(Fighter *fighter);
s32 Fighter_GetAttackNum(Fighter *fighter); /* number of its attack, or -1 */
s32 Melee_GetPower(Fighter *fighter);
s32 Melee_GetGuardDamage(Fighter *fighter);
s32 Melee_GetKiDamage(Fighter *fighter);
s32 Melee_GetFlags(Fighter *fighter); /* bits of its attack */
f32 Melee_GetPushBack(Fighter *fighter);
f32 Melee_GetGuardShake(Fighter *fighter);
f32 Melee_GetGuardShakeTime(Fighter *fighter);
s32 Melee_GetGuardResult(Fighter *fighter);
s32 Melee_GetGuardResultUp(Fighter *fighter);
s32 Melee_GetGuardResultDown(Fighter *fighter);
s32 Melee_GetGuardResultLeft(Fighter *fighter);
s32 Melee_GetGuardResultRight(Fighter *fighter);
s32 Melee_GetCounterResult(Fighter *fighter);
s32 Melee_GetGuardReact(Fighter *fighter);
s32 CharaInfo_GetFlags30(Fighter *fighter);
s32 CharaInfo_GetFlags34(Fighter *fighter);
s32 CharaInfo_GetFlags38(Fighter *fighter);
s32 CharaInfo_GetSize(Fighter *fighter);
s32 CharaInfo_GetCounterKi(Fighter *fighter);
s32 Tech_GetMotionNum(Fighter *fighter, s32 arg1);
s32 Large_GetFlags(Fighter *fighter, s32 arg1);
s32 Large_GetEndReact(Fighter *fighter, s32 arg1);
s32 Large_GetLoadStep(Fighter *fighter, s32 arg1);
f32 Large_GetThrowYaw(Fighter *fighter, s32 arg1);
f32 Large_GetThrowPitch(Fighter *fighter, s32 arg1);
s32 Large_GetFileA(Fighter *fighter, s32 arg1);
s32 Small_GetTime(Fighter *fighter, s32 arg1);
void Fighter_AddKi(Fighter *fighter, s32 value);
f32 Fighter_GetHealthRate(Fighter *fighter);
s32 Fight_IsRingStage(void); /* takes the fighter (sic) */
s32 Fighter_HasMaxPowerSkill(Fighter *fighter, s32 arg1);
s32 Melee_GetDamage(Fighter *fighter); /* the values of its attack */
s32 Melee_GetKiGain(Fighter *fighter);
s32 Melee_GetPowerGain(Fighter *fighter);
s32 Melee_GetReact(Fighter *fighter);
s32 Melee_GetReact100000(Fighter *fighter);
s32 Melee_GetReact800000(Fighter *fighter);
s32 Melee_GetReact200000(Fighter *fighter);
s32 Melee_GetReact400000(Fighter *fighter);
s32 Melee_GetThrowReact(Fighter *fighter);
s32 Melee_GetReact20000(Fighter *fighter);
s32 Melee_GetReact40000(Fighter *fighter);
f32 Melee_GetPush(Fighter *fighter);
f32 Melee_GetFlySpeed(Fighter *fighter);
f32 Melee_GetTurn(Fighter *fighter);
f32 Melee_GetPitch(Fighter *fighter);
f32 Melee_GetShake(Fighter *fighter);
f32 Melee_GetShakeTime(Fighter *fighter);
f32 Melee_GetForce(Fighter *fighter);
s32 Melee_GetBurst(Fighter *fighter);
f32 CharaInfo_GetForceRate(Fighter *fighter);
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
void FighterHit_CountHit(Fighter *fighter, s32 num) {
    COUNT_ATTACK(&fighter->hitCount[0], num)
}

/* Counts an attack that hit the fighter. */
void FighterHit_CountStopped(Fighter *fighter, s32 num) {
    COUNT_ATTACK(&fighter->hitCount[1], num)
}

void FighterHit_MarkLesson(Fighter *fighter, s32 num) {
    if (IS_BETWEEN(num, 0, 9)) {
        Fighter_NoteLesson(fighter, 0x400);
    }
    if (IS_BETWEEN(num, 0x11, 0x25)) {
        Fighter_NoteLesson(fighter, 0x1000);
    }
    if (IS_BETWEEN(num, 0x33, 0x37)) {
        Fighter_NoteLesson(fighter, 0x4000);
    }
    if (IS_BETWEEN(num, 0x47, 0x48)) {
        Fighter_NoteLesson(fighter, 0x20000);
    }
    if (num == 0x4A) {
        Fighter_NoteLesson(fighter, 0x800);
    }
}

/* The time that the fight slows down for an attack that hits (guess). */
void FighterHit_AddWait(s32 num) {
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
        Fight_AddRingWait(30);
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
        Fight_AddRingWait(45);
        break;
    case 0x62:
    case 0x63:
    case 0x64:
    case 0x65:
    case 0x66:
        Fight_AddRingWait(60);
        break;
    }
}

/* Turns the kind of a reaction into a number from 0 to 4 (guess). */
s32 FighterHit_GetCryKind(s32 kind) {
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
void FighterHit_BeginPicture(Fighter *fighter) {
    FighterHit *hit = HIT(fighter);

    fighter->react = 1;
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
s32 FighterHit_CheckBurst(Fighter *fighter, Fighter *other) {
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
s32 FighterHit_CheckFlare(Fighter *fighter, Fighter *other) {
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
        !Fighter_GetGauge(other)->isBattered) {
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
        if (fabsf(Angle_Wrap(Fighter_GetBody(fighter)->yaw - Fighter_GetBody(other)->yaw)) < HALF_PI) {
            return 0;
        }
    }
    time = 150;
    kind = Fighter_GetTechNum(fighter);
    switch (kind) {
    case 0:
    case 1:
        time = Small_GetTime(fighter, kind);
        break;
    }
    other->dazzledTime = time;
    other->blindTime = time * 2;
    Fighter_Say(other, 0);
    if (flags & 0x100000) {
        other->react = 13;
    } else {
        other->react = 3;
    }
    return 1;
}

/* Takes levels away from the other fighter. */
s32 FighterHit_CheckTaunt(Fighter *fighter, Fighter *other) {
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
    if (!Fighter_IsBit(other, 0, 0x4000) && !(CharaInfo_GetFlags38(other) & 0x80)) {
        if (CharaInfo_GetFlags34(fighter) & 0x100000) {
            Fighter_TakeKi(other, 20000, 0);
        }
        if (Fighter_HasItemFlag(fighter, 0x400000)) {
            Fighter_TakeKi(other, 20000, 0);
        }
    }
    if (Fighter_HasItemFlag(fighter, 0x1000000)) {
        other->switchGauge = 0;
    }
    if (Fighter_HasItemFlag(fighter, 0x100000000000)) {
        s32 value = other->switchGauge - 50000;

        if (value < 0) {
            value = 0;
        }
        other->switchGauge = value;
    }
    if (Fighter_HasItemFlag(fighter, 0x4000000)) {
        Fighter_TakeStock(other, KI_UNIT);
    }
    return 1;
}

/* The same for every pair of fighters. */
void FighterHit_UpdateSpecials(void) {
    s32 i;
    s32 j;

    for (i = 0; i < Fighter_GetNum(); i++) {
        for (j = 0; j < Fighter_GetNum(); j++) {
            if (i != j) {
                FighterHit_CheckBurst(Fighter_Get(i), Fighter_Get(j));
                FighterHit_CheckFlare(Fighter_Get(i), Fighter_Get(j));
                FighterHit_CheckTaunt(Fighter_Get(i), Fighter_Get(j));
            }
        }
    }
}

/* The fighters that try to grab the other one: says whether one has got it (guess). */
s32 FighterHit_UpdateRush(void) {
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
            (Fighter_IsOnSomething(fighter) || Fighter_IsOnSomething(other)) && Fighter_IsBit(fighter, 0, 0x400000) &&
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
        if (!Fighter_IsOnSomething(fighter)) {
            continue;
        }
        value = 0;
        flags = Motion_GetFlags(Fighter_GetMotion(fighter));
        otherFlags = Motion_GetFlags(Fighter_GetMotion(other));
        if (flags & 0x4000000) {
            value = 20000;
            fighter->rushSlot = 2;
        }
        if (flags & 0x8000000) {
            value = 20000;
            fighter->rushSlot = 3;
        }
        if (flags & 0x10000000) {
            value = 40000;
            fighter->rushSlot = 4;
        }
        bits = Large_GetFlags(fighter, fighter->rushSlot);
        if (Fighter_IsBit(other, 3, 1) || (otherFlags & 0x100000)) {
            Fighter_SetBit(fighter, 4, 0x1000000, 1);
            continue;
        }
        if (CharaInfo_GetSize(other) == 4 && !(bits & 0x100000)) {
            Fighter_SetBit(fighter, 4, 0x2000000, 1);
            Fighter_SetBit(fighter, 9, 0x4000000, 1);
            FighterFx_SetBits(fighter, 0x8000000);
            continue;
        }
        if (FighterHit_GetGuard(other) == 8 &&
            fabsf(Angle_Wrap(Fighter_GetBody(fighter)->yaw - Fighter_GetBody(other)->yaw)) > HALF_PI &&
            !(bits & 1) && !Fighter_HasItemFlag(fighter, 0x10000000)) {
            Fighter_SetBit(fighter, 4, 0x2000000, 1);
            Fighter_SetBit(fighter, 9, 0x4000000, 1);
            FighterFx_SetBits(other, 0x1000000);
            Fighter_SetBit(other, 4, 0x2000, 1);
            Fighter_SetBit(other, 6, 1, 1);
            other->askedYaw = Angle_Wrap(Fighter_GetBody(fighter)->yaw + PI);
            other->askedPitch = 0.0f;
            Fighter_TakeKi(other, value, 0);
            if (Fighter_IsKiEmpty(other)) {
                Fighter_SetBit(other, 0, 0x4000, 1);
            }
            continue;
        }
        if (other->evadeRushWindow > 0 && (otherFlags & MOTION_GUARDS)) {
            Fighter_SetBit(fighter, 4, 0x1000000, 1);
            Fighter_SetBit(other, 4, 0x80000000, 1);
            Fighter_AddStock(other, 50000);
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
        if (Fighter_HasItemFlag(other, 0x100000000) && !Fighter_IsDown(other) && Fighter_IsBit(other, 0, 0x4000) &&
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
        fighter->rushMotionNum = Tech_GetMotionNum(fighter, fighter->rushSlot);
        fighter->rushFile = Large_GetFileA(fighter, fighter->rushSlot);
        fighter->rushLoadStep = Large_GetLoadStep(fighter, fighter->rushSlot);
        Fighter_SetBit(fighter, 6, 1, 1);
        fighter->askedYaw = Fighter_GetBody(fighter)->yaw;
        fighter->askedPitch = 0.0f;
        if (bits & 0x8000) {
            has8000 = 1;
        } else {
            has8000 = 0;
        }
        if (bits & 0x80) {
            isRandom = FightClock_Mod(2) != 0;
        }
        fighter->unkA85 = isRandom;
        fighter->rushEndReact = Large_GetEndReact(fighter, fighter->rushSlot);
        if (bits & 0x800) {
            fighter->rushHasAngle = isOn;
            fighter->rushYaw = Large_GetThrowYaw(fighter, fighter->rushSlot);
            fighter->rushPitch = Large_GetThrowPitch(fighter, fighter->rushSlot);
        } else {
            fighter->rushHasAngle = 0;
            fighter->rushYaw = 0.0f;
            fighter->rushPitch = 0.0f;
        }
        other->react = 0x20;
        other->rushSlot = fighter->rushSlot;
        other->rushMotionNum = fighter->rushMotionNum;
        other->rushFile = -1;
        other->rushLoadStep = fighter->rushLoadStep;
        other->rushEndReact = fighter->rushEndReact;
        other->rushHasAngle = fighter->rushHasAngle;
        other->rushYaw = fighter->rushYaw;
        other->rushPitch = fighter->rushPitch;
        other->unkA85 = fighter->unkA85;
        Fighter_SetBit(other, 6, 1, 1);
        other->askedYaw = fighter->askedYaw;
        other->askedPitch = fighter->askedPitch;
        other->hitYaw = other->askedYaw;
        other->isHitBehind = has8000;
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
s32 FighterHit_CanReach(Fighter *fighter, s32 side) {
    Fighter *other = Fighter_Get(side);
    s32 isBehind = 0;
    f32 yaw;
    s32 flags;

    yaw = Angle_Wrap(Fighter_GetBody(other)->angle[1] + Fighter_GetBody(other)->unk94);
    if (fabsf(Angle_Wrap(yaw - Fighter_GetBody(fighter)->yaw)) < HALF_PI) {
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
s32 FighterHit_PassesEvade(Fighter *fighter, s32 side) {
    Fighter *other = Fighter_Get(side);

    if (Fighter_HasItemFlag(other, 0x100000000) && !Fighter_IsDown(other) && Fighter_IsBit(other, 0, 0x4000) &&
        Fighter_GetGauge(other)->unk2B) {
        Fighter_SetBit(other, 4, 0x20000000, 1);
        Fighter_SetBit(other, 0, 0x4000, 0);
        return 0;
    }
    if (!Fighter_CanAct(other)) {
        return 1;
    }
    if (Motion_GetFlags(Fighter_GetMotion(other)) & MOTION_GUARDS) {
        if (other->evadeWindow > 0 && (Melee_GetFlags(fighter) & 1)) {
            Fighter_SetBit(other, 4, 0x20000000, 1);
            Fighter_AddStock(other, 20000);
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
    if (Fighter_IsBit(other, 3, 0x8000) && Melee_GetCounterResult(fighter) == 4) {
        Fighter_SetBit(other, 4, 0x20000000, 1);
        Fighter_SetBit(other, 16, 0x400000, 1);
        Fighter_TakeKi(other, CharaInfo_GetCounterKi(other), 0);
        return 0;
    }
    return 1;
}

/* Some motions are only touched by attacks with a bit of their own. */
s32 FighterHit_PassesMotion(Fighter *fighter, s32 side) {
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

#define PUSH_AWAY(fighter, other) Fighter_PushYaw(other, Fighter_GetBody(fighter)->yaw, Melee_GetPushBack(fighter))

/* The attack is guarded. */
void FighterHit_OnGuard(Fighter *fighter, Fighter *other) {
    FighterFx_SetBits(fighter, 0x400000);
    ADD_ATTACK_BITS(fighter)
    Fighter_SetBit(fighter, 5, 8, 0);
    Fighter_SetBit(fighter, 4, 4, 1);
    fighter->stoppedNum++;
    PUSH_AWAY(fighter, other);
    switch (Melee_GetGuardReact(fighter)) {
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
    FighterHit_CountStopped(other, Fighter_GetAttackNum(fighter));
    Fighter_NoteLesson(other, 0x800000);
}

/* Both attacks meet. */
void FighterHit_OnBothAttack(Fighter *fighter, Fighter *other) {
    f32 power;
    f32 time;

    FighterFx_SetBits(fighter, 0x4000000);
    ADD_ATTACK_BITS(fighter)
    Fighter_SetBit(fighter, 5, 8, 0);
    Fighter_SetBit(fighter, 4, 4, 1);
    Fighter_SetBit(fighter, 16, 0x10000000, 1);
    Fighter_SetBit(other, 16, 0x10000000, 1);
    FighterHit_CountStopped(other, Fighter_GetAttackNum(fighter));
    power = Melee_GetGuardShake(fighter);
    time = Melee_GetGuardShakeTime(fighter);
    if (Melee_GetFlags(fighter) & 0x800) {
        FighterView_Shake(fighter, power, time);
    }
    FighterView_Shake(other, power, time);
    Fighter_Shake(fighter, power * 0.5f, time * 0.5f);
    Fighter_Shake(other, power * 0.5f, time * 0.5f);
}

/* The other fighter has pressed something in time (guess). */
void FighterHit_OnLateGuard(Fighter *fighter, Fighter *other) {
    FighterFx_SetBits(fighter, 0x400000);
    ADD_ATTACK_BITS(fighter)
    Fighter_SetBit(fighter, 5, 8, 0);
    Fighter_SetBit(fighter, 4, 4, 1);
    fighter->stoppedNum++;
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
    FighterHit_CountStopped(other, Fighter_GetAttackNum(fighter));
}

/* The attack is turned against the fighter itself (guess). */
void FighterHit_OnGuardBreak(Fighter *fighter, Fighter *other) {
    Fighter_SetBit(fighter, 4, 0x1000, 1);
    Fighter_SetBit(fighter, 5, 8, 0);
    Fighter_SetBit(fighter, 5, 0x200, 1);
    fighter->powerUp += 30000;
    if (fighter->powerUp > KI_UNIT) {
        fighter->powerUp = KI_UNIT;
    }
    Fighter_SetBit(fighter, 16, 0x2000, 1);
    FighterFx_SetBits(other, 0x1000000);
    PUSH_AWAY(fighter, other);
    Fighter_SetBit(other, 4, 0x2000, 1);
    Fighter_TakeKi(other, Melee_GetKiDamage(fighter), 0);
    if (Fighter_IsKiEmpty(other)) {
        Fighter_SetBit(other, 0, 0x4000, 1);
    }
    FighterHit_CountStopped(other, Fighter_GetAttackNum(fighter));
}

/* The guard is broken (guess). */
void FighterHit_OnRepel(Fighter *fighter, Fighter *other) {
    FighterFx_SetBits(fighter, 0x2000000);
    ADD_ATTACK_BITS(fighter)
    Fighter_SetBit(fighter, 4, 0x200000, 1);
    fighter->stoppedNum++;
    PUSH_AWAY(fighter, other);
    Fighter_SetBit(other, 4, 0x100000, 1);
    Fighter_AddStock(other, 50000);
    FighterHit_CountStopped(other, Fighter_GetAttackNum(fighter));
    Fighter_NoteLesson(other, 0x800000);
}

void FighterHit_OnCatch(Fighter *fighter, Fighter *other) {
    FighterFx_SetBits(fighter, 0x10000000);
    ADD_ATTACK_BITS(fighter)
    Fighter_SetBit(fighter, 4, 0x200000, 1);
    fighter->nextDelay = 2;
    fighter->unk98C = 1;
    fighter->stoppedNum++;
    Fighter_SetBit(other, 4, 0x10, 1);
    Fighter_Say(other, 0x12);
    other->nextDelay = 3;
    other->unk98C = 0;
    Fighter_TakeKi(other, CharaInfo_GetCounterKi(other), 0);
    Fighter_SetBit(other, 16, 0x400000, 1);
    FighterHit_CountStopped(other, Fighter_GetAttackNum(fighter));
}

void FighterHit_OnCounter(Fighter *fighter, Fighter *other) {
    FighterFx_SetBits(fighter, 0x2000000);
    ADD_ATTACK_BITS(fighter)
    Fighter_SetBit(fighter, 4, 0x200000, 1);
    fighter->nextDelay = 2;
    fighter->unk98C = 1;
    fighter->stoppedNum++;
    PUSH_AWAY(fighter, other);
    Fighter_SetBit(other, 4, 0x400000, 1);
    Fighter_SetBit(other, 16, 0x200000, 1);
    Fighter_AddStock(other, 50000);
    other->nextDelay = 3;
    other->unk98C = 0;
    FighterHit_CountStopped(other, Fighter_GetAttackNum(fighter));
}

void FighterHit_OnStrongGuard(Fighter *fighter, Fighter *other) {
    f32 speed;

    FighterFx_SetBits(fighter, 0x400000);
    ADD_ATTACK_BITS(fighter)
    Fighter_SetBit(fighter, 5, 8, 0);
    Fighter_SetBit(fighter, 4, 4, 1);
    fighter->stoppedNum++;
    speed = Melee_GetPushBack(fighter);
    if (speed < 2.7777775f) {
        speed = 2.7777775f;
    }
    Fighter_PushYaw(other, Fighter_GetBody(fighter)->yaw, speed);
    Fighter_SetBit(other, 16, 0x1000000, 1);
    FighterHit_CountStopped(other, Fighter_GetAttackNum(fighter));
}

/* What the attack does to a fighter that guards or is in another special state; 0: it did something. */
s32 FighterHit_PassesGuard(Fighter *fighter, s32 side) {
    s32 kind = 0;
    Fighter *other = Fighter_Get(side);
    s32 state = FighterHit_GetGuard(other);
    f32 power;
    f32 time;

    if (state != 9) {
        f32 yaw = Angle_Wrap(Fighter_GetBody(other)->angle[1] + Fighter_GetBody(other)->unk94);

        if (fabsf(Angle_Wrap(yaw - Fighter_GetBody(fighter)->yaw)) < HALF_PI) {
            return 1;
        }
    }
    if (Fighter_IsBit(other, 3, 0x2000) && other->counterWindow > 0 && Fighter_CanAct(other)) {
        FighterHit_OnCounter(fighter, other);
        return 0;
    }
    if (Fighter_IsBit(other, 3, 0x40000) && (u32)Fighter_GetAttackNum(fighter) < 10) {
        FighterHit_OnBothAttack(fighter, other);
        return 0;
    }
    if (Fighter_IsBit(other, 3, 0x4000) && (Melee_GetFlags(fighter) & 0x10) && Fighter_CanAct(other) &&
        FighterPad_IsHeld(other, 2)) {
        s32 isCaught = 0;
        s32 what;

        if (FighterPad_IsHeld(other, 12)) {
            what = Melee_GetGuardResultUp(fighter);
            if (what == 0 || what == 2) {
                isCaught = 1;
            }
        }
        if (FighterPad_IsHeld(other, 13)) {
            what = Melee_GetGuardResultDown(fighter);
            if (what == 0 || what == 2) {
                isCaught = 1;
            }
        }
        if (FighterPad_IsHeld(other, 14)) {
            what = Melee_GetGuardResultLeft(fighter);
            if (what == 0 || what == 2) {
                isCaught = 1;
            }
        }
        if (FighterPad_IsHeld(other, 15)) {
            what = Melee_GetGuardResultUp(fighter);
            if (what == 0 || what == 2) {
                isCaught = 1;
            }
        }
        if (!FighterPad_IsHeld(other, 8)) {
            what = Melee_GetGuardResult(fighter);
            if (what == 0 || what == 2) {
                isCaught = 1;
            }
        }
        if (isCaught) {
            FighterHit_OnLateGuard(fighter, other);
            return 0;
        }
    }
    if (state == 0) {
        return 1;
    }
    switch (state) {
    case 4:
        kind = Melee_GetGuardResultUp(fighter);
        break;
    case 5:
        kind = Melee_GetGuardResultDown(fighter);
        break;
    case 2:
        kind = Melee_GetGuardResultLeft(fighter);
        break;
    case 3:
        kind = Melee_GetGuardResultRight(fighter);
        break;
    case 7:
        kind = Melee_GetCounterResult(fighter);
        break;
    case 1:
    case 8:
        kind = Melee_GetGuardResult(fighter);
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
            FighterHit_OnStrongGuard(fighter, other);
        } else {
            FighterHit_OnGuard(fighter, other);
        }
        break;
    case 1:
        FighterHit_OnGuardBreak(fighter, other);
        break;
    case 2:
        FighterHit_OnRepel(fighter, other);
        break;
    case 4:
        FighterHit_OnCatch(fighter, other);
        break;
    }
    power = Melee_GetGuardShake(fighter);
    time = Melee_GetGuardShakeTime(fighter);
    if (Melee_GetFlags(fighter) & 0x800) {
        FighterView_Shake(fighter, power, time);
    }
    FighterView_Shake(other, power, time);
    Fighter_Shake(fighter, power * 0.5f, time * 0.5f);
    Fighter_Shake(other, power * 0.5f, time * 0.5f);
    return 0;
}

/* The attack 0x4A: a grab (guess); 0: it has got the other one or was thrown off. */
s32 FighterHit_PassesThrowEscape(Fighter *fighter, s32 side) {
    Fighter *other = Fighter_Get(side);
    s32 flags;

    if (Fighter_GetAttackNum(fighter) != 0x4A) {
        return 1;
    }
    if (CharaInfo_GetSize(other) == 4 || ((CharaInfo_GetFlags30(other) & 0x4000) && (Melee_GetFlags(fighter) & 0x4000))) {
        Fighter_SetBit(fighter, 4, 0x8000000, 1);
        Fighter_AskSound(other, 0x44);
        Fighter_Say(fighter, 0);
        FighterHit_CountStopped(other, Fighter_GetAttackNum(fighter));
        return 0;
    }
    if (!Fighter_CanAct(other)) {
        return 1;
    }
    flags = Motion_GetFlags(Fighter_GetMotion(other));
    if ((flags & 0x31) && !(flags & 0x100000) &&
        fabsf(Angle_Wrap(Fighter_GetBody(fighter)->yaw - Fighter_GetBody(other)->yaw)) > HALF_PI &&
        other->throwEscapeWindow > 0) {
        Fighter_SetBit(fighter, 4, 0x8000000, 1);
        Fighter_SetBit(other, 4, 0x10000000, 1);
        Fighter_AskSound(other, 0x44);
        Fighter_Say(fighter, 0);
        Fighter_Say(other, 0x11);
        FighterHit_CountStopped(other, Fighter_GetAttackNum(fighter));
        Fighter_NoteLesson(other, 0x4000000);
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
        if (fabsf(Fighter_GetOtherYaw(fighter)) < HALF_PI) {
            isHit = 1;
        }
        if (Melee_GetFlags(fighter) & 8) {
            isHit = 1;
        }
        if (isHit) {
            Fighter_SetBit(fighter, 4, 1, 1);
            if (!FighterHit_CanReach(fighter, side) || !FighterHit_PassesEvade(fighter, side) || !FighterHit_PassesMotion(fighter, side)) {
                Fighter_SetBit(fighter, 4, 8, 1);
            } else if (!FighterHit_PassesGuard(fighter, side)) {
                Fighter_TakeHealth(other, Melee_GetGuardDamage(fighter), 12);
            } else if (FighterHit_PassesThrowEscape(fighter, side)) {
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
void FighterHit_Apply(Fighter *fighter) {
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

    if (fighter->hitSide < 0) {
        return;
    }
    other = Fighter_Get(fighter->hitSide);
    num = Fighter_GetAttackNum(fighter);
    sceVu0CopyVector(pos, Fighter_GetBody(fighter)->pos);
    sceVu0CopyVector(otherPos, Fighter_GetBody(other)->pos);
    sceVu0SubVector(diff, otherPos, pos);
    if (fabsf(diff[0]) > 0.001f || fabsf(diff[2]) > 0.001f) {
        yaw = atan2f(diff[0], diff[2]);
    }
    Quat_ToEuler(angle, (f32 *)&Fighter_GetBody(other)->unk60[0x20]);
    if (fabsf(Angle_Wrap(Angle_Wrap(Fighter_GetBody(other)->angle[1] + angle[1]) - yaw)) < HALF_PI) {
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
        if (Fighter_HasMaxPowerSkill(other, 6)) {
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
                kind = Melee_GetReact20000(fighter);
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
    other->react = kind;
    if (kind != 2) {
        other->throwReact = Melee_GetThrowReact(fighter);
        other->reactForce = fighter->chargeRate * Melee_GetForce(fighter) * CharaInfo_GetForceRate(other);
        if (Fight_IsRingStage()) {
            other->reactForce *= 1.0f - Fighter_GetHealthRate(other);
        }
        other->reactSpeed = Melee_GetFlySpeed(fighter);
        if (Melee_GetFlags(fighter) & 0x40) {
            Fighter_SetBit(other, 0, 2, 1);
        }
        Fighter_Say(other, FighterHit_GetCryKind(other->react));
    } else {
        other->hitShakeTime = 3;
        if (isKiLost) {
            Fighter_TakeKi(other, 2000, 0);
        }
    }
    if (Melee_GetBurst(fighter)) {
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

            other->isHitBehind = (Melee_GetFlags(fighter) & 0x1000) != 0;
            if (Fighter_GetGauge(fighter)->isBodyChanged && num == 0x4A) {
                other->isHitBehind = 0;
                turn = 0.0f;
                pitch = -1.2217303f;
            }
            other->hitYaw = Fighter_GetBody(fighter)->yaw;
            other->thrownYaw = turn;
            other->thrownPitch = pitch;
            other->askedYaw = 0.0f;
            other->askedPitch = 0.0f;
            Fighter_SetBit(fighter, 3, 0xE, 1);
            Fighter_SetBit(other, 3, 0xE, 1);
        } else {
            other->isHitBehind = isBehind;
            other->hitYaw = yaw;
            Fighter_PushYaw(other, other->hitYaw, Melee_GetPush(fighter));
            if (Melee_GetFlags(fighter) & 0x100) {
                f32 turn;
                f32 pitch;

                Fighter_SetBit(other, 6, 1, 1);
                turn = Melee_GetTurn(fighter);
                pitch = Melee_GetPitch(fighter);
                if (other->isHitBehind) {
                    other->askedYaw = Angle_Wrap(other->hitYaw + turn);
                    other->askedPitch = pitch;
                } else {
                    other->askedYaw = Angle_Wrap(Angle_Wrap(other->hitYaw + turn) + PI);
                    other->askedPitch = -pitch;
                }
            }
            other->thrownYaw = 0.0f;
            other->thrownPitch = 0.0f;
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
        if (other->isHitBehind && !(Motion_GetFlags(Fighter_GetMotion(other)) & MOTION_100000)) {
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
        Fighter_TakeHealth(other, value, bits);
    }
    if (!Fighter_IsBit(fighter, 8, 1)) {
        value = Melee_GetKiGain(fighter);
        if (Fighter_HasItemFlag(fighter, 0x40)) {
            value += value / 2;
        }
        Fighter_AddKi(fighter, value);
    }
    fighter->powerUp += Melee_GetPowerGain(fighter);
    if (fighter->powerUp > 100000) {
        fighter->powerUp = 100000;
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
    fighter->landedNum++;
    if (!(gFighterSys->flags & FIGHTERS_FLAG_4)) {
        gFighterSys->flags |= FIGHTERS_FLAG_4;
        Fighter_SetBit(fighter, 0x10, 0x4000000, 1);
    }
    if (Melee_GetFlags(fighter) & 1) {
        other->unk14A4++;
    }
    FighterHit_CountHit(other, num);
    FighterHit_MarkLesson(fighter, num);
    FighterHit_AddWait(num);
}

/*
 * Blasts, techniques and attacks that reach a fighter: whether it is hit, evades or guards, and what that does.
 * The same file as above: FighterHit_UpdateAll matches only behind FighterHit_UpdateSpecials.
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

#define REACT(fighter) ((FighterReact *)&(fighter)->react)

/* The fighter looks along the way of the hit: it comes from behind. */
#define IS_FROM_BEHIND(fighter, yaw) (fabsf(Angle_Wrap(Fighter_GetBody(fighter)->angle[1] - (yaw))) < HALF_PI)

/* The sounds of a guarded or reflected hit. */
#define PLAY_HIT_SOUND(effect) Sound_PlayAt((effect)->pos, FightClock_Mod(2) ? 0x1B : 0x11)
#define PLAY_GUARD_SOUND(effect) Sound_PlayAt((effect)->pos, FightClock_Mod(2) ? 0xC : 0xD)

s32 FighterHit_GetGuard(Fighter *fighter);
void FighterHit_BeginPicture(Fighter *fighter);
void FighterHit_UpdateSpecials(void);
s32 FighterHit_UpdateRush(void);
void FighterHit_Update(Fighter *fighter);
void FighterHit_UpdateClash(void);
void FighterHit_Apply(Fighter *fighter);
void FighterHit_Clear(Fighter *fighter);
void Fighter_AddStock(Fighter *fighter, s32 value);
void Side_GetNodePos(s32 side, f32 *pos, s32 node);
void Side_ShakeViewNear(f32 *pos, f32 near, f32 far, f32 arg3, f32 arg4);
void Side_ShakePadNear(f32 *pos, f32 near, f32 far, f32 arg3, f32 arg4);
void Fighter_PushDir(Fighter *fighter, f32 *dir, f32 speed);
void Sound_PlayAt(f32 *pos, s32 id); /* a sound */
f32 Fighter_GetOtherYaw(Fighter *fighter);
void Fighter_NoteLesson(Fighter *fighter, s32 bits);
s32 Fighter_GetLargeDamage(Fighter *fighter, s32 attack, u8 arg2, u8 arg3);
s32 Fighter_IsDown(Fighter *fighter);
s32 Fighter_CanAct(Fighter *fighter);
void Fight_AddRingWait(s32 time);
s32 FightClock_Mod(s32 num); /* the clock of the fight modulo that */
s32 CharaInfo_GetSize(Fighter *fighter);
s32 EffectShot_GetFlags(Effect *effect); /* bits of the blast */
s32 EffectShot_GetDamage(Effect *effect);
s32 EffectShot_GetGuardDamage(Effect *effect);
s32 EffectShot_GetKi(Effect *effect);
s32 EffectShot_GetReact(Effect *effect);
s32 EffectShot_GetReact100000(Effect *effect);
s32 EffectShot_GetReact800000(Effect *effect);
s32 EffectShot_GetReact40000(Effect *effect);
s32 EffectShot_GetLook(Effect *effect);
f32 EffectShot_GetPush(Effect *effect);
f32 EffectShot_GetGuardPush(Effect *effect);
s32 Tech_GetKind(Fighter *fighter, s32 attack); /* the values of a technique */
s32 Tech_GetStateKind(Fighter *fighter, s32 attack);
s32 Tech_GetShotNum(Fighter *fighter, s32 attack);
s32 Large_GetFlags(Fighter *fighter, s32 attack);
f32 Large_GetPush(Fighter *fighter, s32 attack);
f32 Large_GetGuardPush(Fighter *fighter, s32 attack);
s32 Large_GetKi(Fighter *fighter, s32 attack);
s32 Large_GetReact(Fighter *fighter, s32 attack);
s32 Large_GetReactB(Fighter *fighter, s32 attack);
s32 Large_GetReact100000(Fighter *fighter, s32 attack);
s32 Large_GetReact100000B(Fighter *fighter, s32 attack);
s32 Large_GetEndReact(Fighter *fighter, s32 attack);
s32 Large_GetGuardReact(Fighter *fighter, s32 attack);
s32 Large_GetHitSound(Fighter *fighter, s32 attack);
f32 Large_GetThrowYaw(Fighter *fighter, s32 attack);
f32 Large_GetThrowPitch(Fighter *fighter, s32 attack);
s32 Small_GetTime(Fighter *fighter, s32 attack);
s32 Small_GetDamage(Fighter *fighter, s32 attack);
s32 Small_GetGuardDamage(Fighter *fighter, s32 attack);
s32 Small_GetReact(Fighter *fighter, s32 attack);
s32 Small_GetReact100000(Fighter *fighter, s32 attack);
s32 Small_GetHitSound(Fighter *fighter, s32 attack);
f32 Small_GetPush(Fighter *fighter, s32 attack);
f32 Small_GetGuardPush(Fighter *fighter, s32 attack);
s32 Small_GetFlags(Fighter *fighter, s32 attack);

/* The direction that a hit comes with; returns its angle around the vertical axis. */
f32 FighterHit_GetEffectDir(Fighter *fighter, Effect *effect, f32 *dir) {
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
s32 FighterHit_GuardBlast(Fighter *fighter, Effect *effect) {
    VuVec dir;
    s32 state;
    s32 value;
    f32 yaw;

    if (Fighter_IsBit(fighter, 3, 2)) {
        return 0;
    }
    state = FighterHit_GetGuard(fighter);
    yaw = FighterHit_GetEffectDir(fighter, effect, dir);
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
    Fighter_TakeHealth(fighter, value, 0xC);
    switch (EffectShot_GetLook(effect)) {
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
    Fighter_PushDir(fighter, dir, EffectShot_GetGuardPush(effect));
    FighterView_Shake(fighter, 3.0f, 0.1f);
    Fighter_Shake(fighter, 1.0f, 0.1f);
    fighter->blastsGuarded++;
    return 1;
}

/* The fighter guards a technique of the first two kinds. */
s32 FighterHit_GuardSmall(Fighter *fighter, Effect *effect) {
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
    yaw = FighterHit_GetEffectDir(fighter, effect, dir);
    if (state != 9 && IS_FROM_BEHIND(fighter, yaw)) {
        return 0;
    }
    attack = effect->data->kind;
    other = Fighter_Get(effect->data->side);
    if (Small_GetFlags(other, attack) & 0x200000) {
        return 0;
    }
    value = Small_GetGuardDamage(other, attack);
    switch (state) {
    case 0:
    case 7:
        return 0;
    case 8:
        value /= 2;
        break;
    }
    Fighter_SetBit(fighter, 4, 0x200, 1);
    Fighter_TakeHealth(fighter, value, 0xC);
    switch (Small_GetHitSound(other, attack)) {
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
    Fighter_PushDir(fighter, dir, Small_GetGuardPush(other, attack));
    FighterView_Shake(fighter, 3.0f, 0.2f);
    Fighter_Shake(fighter, 1.0f, 0.2f);
    return 1;
}

/* The fighter guards a technique of the other three kinds. */
s32 FighterHit_GuardLarge(Fighter *fighter, Effect *effect) {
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
        if (CharaInfo_GetSize(fighter) == 4 && !(Large_GetFlags(other, attack) & 0x100000)) {
            switch (Large_GetHitSound(other, attack)) {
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
    yaw = FighterHit_GetEffectDir(fighter, effect, dir);
    if (state != 9 && IS_FROM_BEHIND(fighter, yaw)) {
        return 0;
    }
    if (Large_GetFlags(other, attack) & 1) {
        if (isGrab || state != 9) {
            return 0;
        }
    }
    if (Fighter_HasItemFlag(other, 0x10000000) && state != 9) {
        return 0;
    }
    if ((Tech_GetStateKind(other, attack) & 3) && *(f32 *)other->unkA30 >= 0.9999f && (Large_GetFlags(other, attack) & 8) &&
        state != 9) {
        return 0;
    }
    switch (state) {
    case 0:
    case 7:
        return 0;
    }
    speed = Large_GetGuardPush(other, attack);
    switch (Large_GetGuardReact(other, attack)) {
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
    value = Fighter_GetLargeDamage(other, attack, 1, 0);
    if (state == 8) {
        value /= 2;
    }
    bits = 0xC;
    if (Fighter_HasItemFlag(other, 0x8000000)) {
        bits = 0xD;
    }
    Fighter_TakeHealth(fighter, value, bits);
    switch (Large_GetHitSound(other, attack)) {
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
    Fighter_PushDir(fighter, dir, speed);
    FighterView_Shake(fighter, 5.0f, 0.3f);
    Fighter_Shake(fighter, 1.0f, 0.3f);
    return 1;
}

/* A blast hits the fighter. */
s32 FighterHit_TakeBlast(Fighter *fighter, Effect *effect) {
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
    yaw = FighterHit_GetEffectDir(fighter, effect, dir);
    if (IS_FROM_BEHIND(fighter, yaw)) {
        isBehind = 1;
    } else {
        isBehind = 0;
    }
    if (fighter->unkAC4[6] > 0) {
        kind = 2;
    } else if (flags & MOTION_100000) {
        kind = EffectShot_GetReact100000(effect);
    } else if (flags & 0x800000) {
        kind = EffectShot_GetReact800000(effect);
    } else if (flags & 0x40000) {
        kind = EffectShot_GetReact40000(effect);
    } else {
        level = 0;
        if (CharaInfo_GetFlags30(fighter) & 4) {
            level = 1;
        }
        if (Fighter_HasMaxPowerSkill(fighter, 6)) {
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
        fighter->askedYaw = 0.0f;
        fighter->askedPitch = 0.0f;
        react->yaw = yaw;
        react->isBehind = isBehind;
        Fighter_PushDir(fighter, dir, EffectShot_GetPush(effect));
        Fighter_Say(fighter, 0);
    }
    FighterFx_SetBits(fighter, 0x800000);
    if (EffectShot_GetLook(effect) == 0xE) {
        Sound_PlayAt(effect->pos, 0x42);
    } else {
        PLAY_HIT_SOUND(effect);
    }
    Fighter_TakeHealth(fighter, EffectShot_GetDamage(effect), 0);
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
    fighter->blastsTaken++;
    return 1;
}

/* A technique of the first two kinds hits the fighter. */
s32 FighterHit_TakeSmall(Fighter *fighter, Effect *effect) {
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
    yaw = FighterHit_GetEffectDir(fighter, effect, dir);
    if (IS_FROM_BEHIND(fighter, yaw)) {
        isBehind = 1;
    } else {
        isBehind = 0;
    }
    attack = effect->data->kind;
    other = Fighter_Get(effect->data->side);
    if (Tech_GetKind(other, attack) != 4 && fabsf(Fighter_GetOtherYaw(other)) > HALF_PI) {
        return 0;
    }
    if (Motion_GetFlags(Fighter_GetMotion(fighter)) & MOTION_100000) {
        kind = Small_GetReact100000(other, attack);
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
        fighter->askedYaw = 0.0f;
        fighter->askedPitch = 0.0f;
        react->yaw = yaw;
        react->isBehind = isBehind;
        Fighter_PushDir(fighter, dir, Small_GetPush(other, attack));
        switch (kind) {
        case 0x15:
        case 0x16:
        case 0x17:
        case 0x18:
        case 0x19:
        case 0x1A:
            fighter->stunTime = Small_GetTime(other, attack);
            if (Fighter_HasItemFlag(fighter, 0x80000)) {
                fighter->stunTime /= 2;
            }
            break;
        }
    }
    FighterFx_SetBits(fighter, 0x800000);
    switch (Small_GetHitSound(other, attack)) {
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
    value = Small_GetDamage(other, attack);
    bits = 0;
    switch (attack) {
    case 0:
        bits = 0x80;
        break;
    case 1:
        bits = 0x100;
        break;
    }
    Fighter_TakeHealth(fighter, value, bits);
    FighterView_Shake(fighter, 3.0f, 0.2f);
    Fighter_Shake(fighter, 1.0f, 0.2f);
    return 1;
}

/* A technique of the other three kinds hits the fighter. */
void FighterHit_ReactToLarge(Fighter *fighter, Fighter *other, Effect *effect, s32 kind, f32 yaw, u8 isBehind, f32 *dir) {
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
        fighter->askedYaw = yaw;
        fighter->askedPitch = 0.0f;
    } else {
        fighter->askedYaw = Angle_Wrap(yaw + PI);
        fighter->askedPitch = 0.0f;
    }
    react->yaw = yaw;
    react->isBehind = isBehind;
    Fighter_PushDir(fighter, dir, Large_GetPush(other, attack));
    FighterFx_SetBits(fighter, 0x800000);
    switch (Large_GetHitSound(other, attack)) {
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
    value = Fighter_GetLargeDamage(other, attack, 0, 0);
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
    if (Fighter_HasItemFlag(other, 0x8000000)) {
        bits |= 1;
    }
    Fighter_TakeHealth(fighter, value, bits);
    Fighter_SetBit(fighter, 6, 0x10, 1);
    Side_ShakeViewNear(effect->pos, 100.0f, 1500.0f, 5.0f, 0.3f);
    Side_ShakePadNear(effect->pos, 100.0f, 1000.0f, 1.0f, 0.3f);
    Fighter_SetBit(fighter, 1, 0x40000, 1);
    Fighter_SetBit(fighter, 1, 0x80000, 1);
    if (Tech_GetStateKind(other, attack) == 2) {
        Fighter_SetBit(other, 4, 0x4000000, 1);
    }
    fighter->evadeEffectWindow = 0;
    if (attack == 4 && !Fighter_IsBit(fighter, 1, 1)) {
        Fighter_SetBit(fighter, 0, 1, 0);
        if (Fighter_IsBit(fighter, 10, 0x200)) {
            Fighter_SetBit(fighter, 0, 0x10000, 1);
        }
    }
    switch (attack) {
    case 2:
    case 3:
        Fight_AddRingWait(90);
        break;
    case 4:
        Fight_AddRingWait(120);
        break;
    }
}

/* The same without a reaction. */
void FighterHit_DamageByLarge(Fighter *fighter, Fighter *other, Effect *effect) {
    s32 attack = effect->data->kind;
    s32 value;
    s32 bits;

    FighterFx_SetBits(fighter, 0x800000);
    switch (Large_GetHitSound(other, attack)) {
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
    value = Fighter_GetLargeDamage(other, attack, 0, 0);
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
    if (Fighter_HasItemFlag(other, 0x8000000)) {
        bits |= 1;
    }
    Fighter_TakeHealth(fighter, value, bits);
    Fighter_SetBit(fighter, 6, 0x10, 1);
    Side_ShakeViewNear(effect->pos, 100.0f, 1500.0f, 5.0f, 0.3f);
    Side_ShakePadNear(effect->pos, 100.0f, 1000.0f, 1.0f, 0.3f);
}

/* A technique that takes hold of the fighter (guess): both get its values. */
void FighterHit_StartLargeScene(Fighter *fighter, Fighter *other, Effect *effect, s32 kind) {
    FighterReact *react = REACT(fighter);
    s32 attack = effect->data->kind;
    s32 flags;
    s32 isBehind;

    if (other->react >= 3) {
        return;
    }
    react->kind = kind;
    react->unk10 = 0.0f;
    react->unk18 = 0.0f;
    fighter->askedYaw = 0.0f;
    fighter->askedPitch = 0.0f;
    other->blastSlot = attack;
    other->blastEndReact = Large_GetEndReact(other, attack);
    flags = Large_GetFlags(other, attack);
    isBehind = 0;
    if (flags & 0x8000) {
        isBehind = 1;
    }
    if (flags & 0x800) {
        other->blastHasAngle = 1;
        other->blastYaw = Large_GetThrowYaw(other, attack);
        other->blastPitch = Large_GetThrowPitch(other, attack);
    } else {
        other->blastHasAngle = 0;
        other->blastYaw = 0.0f;
        other->blastPitch = 0.0f;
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
    fighter->blastSlot = other->blastSlot;
    fighter->blastEndReact = other->blastEndReact;
    fighter->blastHasAngle = other->blastHasAngle;
    fighter->unkAB9 = other->unkAB9;
    fighter->unkABA = other->unkABA;
    fighter->blastYaw = other->blastYaw;
    fighter->blastPitch = other->blastPitch;
    fighter->isHitBehind = isBehind;
    switch (Large_GetHitSound(other, attack)) {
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

s32 FighterHit_TakeLarge(Fighter *fighter, Effect *effect) {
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
    yaw = FighterHit_GetEffectDir(fighter, effect, dir);
    if (IS_FROM_BEHIND(fighter, yaw)) {
        isBehind = 1;
    } else {
        isBehind = 0;
    }
    attack = effect->data->kind;
    other = Fighter_Get(effect->data->side);
    shape = Tech_GetKind(other, attack);
    if ((shape == 0 || shape == 2) && fabsf(Fighter_GetOtherYaw(other)) > HALF_PI) {
        return 0;
    }
    if (Motion_GetFlags(Fighter_GetMotion(fighter)) & MOTION_100000) {
        if (effect->flags & EFFECT_UNK10) {
            kind = Large_GetReact100000B(other, attack);
        } else {
            kind = Large_GetReact100000(other, attack);
        }
    } else {
        if (effect->flags & EFFECT_UNK10) {
            kind = Large_GetReactB(other, attack);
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
        FighterHit_DamageByLarge(fighter, other, effect);
    } else if (kind == 0x1B || kind == 0x1C) {
        FighterHit_StartLargeScene(fighter, other, effect, kind);
    } else if (fighter->unkAC4[6] > 0) {
        FighterHit_DamageByLarge(fighter, other, effect);
    } else {
        FighterHit_ReactToLarge(fighter, other, effect, kind, yaw, isBehind, dir);
    }
    return 1;
}

/* The attacks of all fighters against each other. */
void FighterHit_UpdateAll(void) {
    s32 i;

    for (i = 0; i < Fighter_GetNum(); i++) {
        FighterHit_BeginPicture(Fighter_Get(i));
    }
    if (FighterHit_UpdateRush()) {
        return;
    }
    FighterHit_UpdateSpecials();
    for (i = 0; i < Fighter_GetNum(); i++) {
        Fighter *fighter = Fighter_Get(i);

        FighterHit_Clear(fighter);
        FighterHit_Update(fighter);
    }
    FighterHit_UpdateClash();
    for (i = 0; i < Fighter_GetNum(); i++) {
        FighterHit_Apply(Fighter_Get(i));
    }
}

void FighterHit_Clear(Fighter *fighter) {
    fighter->hitSide = -1;
}

/* The fighter gets out of the way of a blast or technique (guess). */
s32 FighterHit_EvadeEffect(s32 side, Effect *effect) {
    Fighter *fighter = Fighter_Get(side);
    Fighter *other;
    s32 attack;
    s32 canEvade;
    s32 isLarge;

    if (Side_IsFrozen(side)) {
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
            if (Small_GetFlags(other, attack) & 0x400000) {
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
    if (Fighter_HasItemFlag(fighter, 0x100000000) && !Fighter_IsDown(fighter) && Fighter_IsBit(fighter, 0, 0x4000) &&
        Fighter_GetGauge(fighter)->unk2B && canEvade) {
        Fighter_SetBit(fighter, 4, 0x80000000, 1);
        Fighter_SetBit(fighter, 0, 0x4000, 0);
        return 1;
    }
    if (!Fighter_CanAct(fighter)) {
        return 0;
    }
    if ((Motion_GetFlags(Fighter_GetMotion(fighter)) & 0x10031) && !EftHit_GetHitCount(effect) && canEvade) {
        if (fighter->evadeEffectWindow > 0) {
            Fighter_SetBit(fighter, 4, 0x80000000, 1);
            Fighter_AddStock(fighter, 50000);
            if (Fighter_HasItemFlag(fighter, 0x20000) && isLarge) {
                Fighter_AddStock(fighter, 50000);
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
s32 FighterHit_DeflectEffect(s32 side, Effect *effect) {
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
    if (!Fighter_CanAct(fighter)) {
        return 0;
    }
    if (!Fighter_IsBit(fighter, 3, 0x30) && Fighter_HasMaxPowerSkill(fighter, 7)) {
        Sound_PlayAt(effect->pos, 0x13);
        return 1;
    }
    yaw = FighterHit_GetEffectDir(fighter, effect, dir);
    if (IS_FROM_BEHIND(fighter, yaw)) {
        return 0;
    }
    if (Fighter_IsBit(fighter, 3, 0x4000) && fighter->deflectWindow > 0 && !(CharaInfo_GetFlags30(fighter) & 2)) {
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
    switch (EffectShot_GetLook(effect)) {
    case 0xE:
    case 0xF:
        PLAY_GUARD_SOUND(effect);
        break;
    default:
        Sound_PlayAt(effect->pos, 0x13);
        break;
    }
    Fighter_Say(fighter, 0xB);
    Fighter_AddStock(fighter, 10000);
    Fighter_SetBit(fighter, 0x10, 0x2000000, 1);
    fighter->blastsDeflected++;
    Fighter_NoteLesson(fighter, 0x2000000);
    return 1;
}

s32 FighterHit_ReflectEffect(s32 side, Effect *effect) {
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
    if (!Fighter_CanAct(fighter)) {
        return 0;
    }
    yaw = FighterHit_GetEffectDir(fighter, effect, dir);
    if (IS_FROM_BEHIND(fighter, yaw)) {
        return 0;
    }
    switch (EffectShot_GetLook(effect)) {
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
    fighter->blastsDeflected++;
    Fighter_NoteLesson(fighter, 0x2000000);
    return 1;
}

/* The fighter takes the ki of a blast or technique for itself. */
s32 FighterHit_AbsorbEffect(s32 side, Effect *effect) {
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

        if (Fighter_IsBit(fighter, 3, 0x4000) && fighter->deflectWindow > 0 && (CharaInfo_GetFlags30(fighter) & 2)) {
            isReady = 1;
            Fighter_SetBit(fighter, 4, 0x80000, 1);
        }
        if (!isReady) {
            return 0;
        }
    }
    if (!Fighter_CanAct(fighter)) {
        return 0;
    }
    yaw = FighterHit_GetEffectDir(fighter, effect, dir);
    if (IS_FROM_BEHIND(fighter, yaw)) {
        return 0;
    }
    if (effect->type == 0) {
        if (EffectShot_GetFlags(effect) & 2) {
            return 0;
        }
        switch (EffectShot_GetLook(effect)) {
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
            num = Tech_GetShotNum(other, attack);
            if (num >= 2) {
                value /= num;
            }
            break;
        }
    }
    Sound_PlayAt(effect->pos, 0x37);
    Fighter_AddKi(fighter, value);
    FighterFx_SetBits(fighter, 0x20000000000);
    fighter->blastsDeflected++;
    return 1;
}

/* Whether the fighter guards a blast or technique. */
s32 FighterHit_GuardEffect(s32 side, Effect *effect) {
    Fighter *fighter = Fighter_Get(side);
    s32 isGuarded = 0;

    if (effect->type == 0) {
        isGuarded = FighterHit_GuardBlast(fighter, effect);
    } else if (effect->data != NULL) {
        switch (effect->data->kind) {
        case 0:
        case 1:
            isGuarded = FighterHit_GuardSmall(fighter, effect);
            break;
        case 2:
        case 3:
        case 4:
            isGuarded = FighterHit_GuardLarge(fighter, effect);
            break;
        }
    }
    if (isGuarded && FighterHit_GetGuard(fighter) == 8) {
        Fighter_SetBit(fighter, 0x10, 0x1000000, 1);
    }
    return isGuarded;
}

/* Whether a blast or technique hits the fighter. */
s32 FighterHit_TakeEffect(s32 side, Effect *effect) {
    Fighter *fighter = Fighter_Get(side);
    s32 isHit = 0;

    switch (fighter->react) {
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
        isHit = FighterHit_TakeBlast(fighter, effect);
    } else if (effect->data != NULL) {
        switch (effect->data->kind) {
        case 0:
        case 1:
            isHit = FighterHit_TakeSmall(fighter, effect);
            break;
        case 2:
        case 3:
        case 4:
            isHit = FighterHit_TakeLarge(fighter, effect);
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
void FighterHit_CancelScenes(void) {
    Fighter *a = Fighter_Get(0);
    Fighter *b = Fighter_Get(1);
    FighterReact *reactA;
    FighterReact *reactB;
    u8 isHeld[2] = { 0 };

    switch (a->react) {
    case 0x12:
    case 0x13:
    case 0x14:
    case 0x1B:
    case 0x1C:
    case 0x20:
        isHeld[0] = 1;
        break;
    }
    switch (b->react) {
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
        memset(&a->blastSlot, 0, 0x14);
        memset(&b->blastSlot, 0, 0x14);
        reactA->kind = 0xF;
        reactB->kind = 0xF;
        a->reactSpeed = 4.6296296f;
        b->reactSpeed = 4.6296296f;
    }
}
