#include "common.h"
#include "battle/battle_work.h"
#include "battle/chara.h"
#include "battle/fighter.h"
#include "game/game_work.h"
#include "game/save_data.h"
#include "sys/vu0.h"

/*
 * What a fighter does next: from the buttons that are pressed, from its ki and from what the character can do comes
 * the number of a state in the table gFighterStates, or -1. Behind it the turning of the eyes and which attack a fighter
 * is in.
 */

#define PI 3.1415926f
#define HALF_PI 1.5707963f
#define ANGLE_UNIT 180.0f
#define FAR_ANGLE 1.7f /* further away than this the other fighter is behind it */
#define KI_BAR 100000
#define START_SPEED 4.6296296f
#define STATE_NONE -1
#define SKILL_NONE 0xFF
#define ATTACK_NUM 0x6A

/* Parts of Fighter.unkA10, unkA30 and unkAC4 (see fighter_shoot.c and fighter_blast.c). */
#define SHOT_COUNT(fighter) (*(s32 *)&(fighter)->unkA10[0])
#define REST(fighter) (*(s32 *)&(fighter)->unkA30[0][1])
#define POWER_TIME(fighter) (*(f32 *)&(fighter)->unkAC4[0])

/* Another view of Fighter.unkB94. */
typedef struct {
    u8 unk0[0xB98];
    s8 askCount[0x28]; /* how often each kind of Fighter_GetReactState was asked for (guess) */
} WishCount;

#define ASK_COUNT(fighter) (((WishCount *)(fighter))->askCount)

/* What the model says about an attack. */
typedef struct {
    u8 unk0[0x64];
} CharaAttackInfo; /* 0x64 */

/* How far the eyes turn, in degrees. */
typedef struct {
    u8 unk0[0x294];
    u8 yawMax;
    u8 pitchMax;
    u8 pitchMin;
    s8 pitchA; /* added to the pitch */
    s8 pitchB;
} CharaEyeInfo;

/* Other parts of the character. */
typedef struct {
    u8 unk0[0x95C];
    CharaEyeInfo *eyeInfo;
    u8 unk960[0x14];
    CharaAttackInfo *attackInfo; /* 0x974 */
    u8 unk978[0x3B8];
    VuVec eyeTurn[2]; /* 0xD30 */
    f32 eyeRate[2];
} WishChara;

#define CHARA(fighter) ((WishChara *)(fighter)->chara)

/* A part of the model. */
typedef struct {
    u8 unk0[0x40];
    VuMtx mtx;
    u8 unk80[0x10];
    VuVec pos;
    u8 unkA0[0x30];
    s32 flags; /* 0xD0 */
} WishNode;

f32 fabsf(f32 x); /* built in */
f32 asinf(f32 x); /* arc sine */
void *memset(void *out, s32 value, u32 size);

f32 Fighter_GetMotionFrame(Fighter *fighter); /* the picture of the motion */
s32 Fighter_CountLiving(Fighter *fighter);
s32 Fighter_HasKi(Fighter *fighter, s32 value); /* it has that much ki */
s32 Fighter_TakeKi(Fighter *fighter, s32 value, s32 isForced); /* takes ki away */
s32 Fighter_HasStock(Fighter *fighter, s32 value);
void Fighter_ClearItemFlag(Fighter *fighter, u64 mask);
s32 FighterPad_IsPressed(Fighter *fighter, s32 button); /* just pressed (guess) */
s32 FighterPad_IsHeld(Fighter *fighter, s32 button); /* held (guess) */
s32 FighterPad_IsPushed(Fighter *fighter, s32 button);
f32 FighterPad_GetMoveX(Fighter *fighter); /* the controller: to the side */
f32 FighterPad_GetMoveY(Fighter *fighter); /* and down */
f32 Side_GetHeight(s32 side); /* the height of the fighter */
u32 *Side_GetShotFile(s32 side, s32 idx);
void Fighter_GetWayToOther(Fighter *fighter, f32 *way); /* to the other fighter */
f32 Fighter_GetOtherYaw(Fighter *fighter); /* the angle to the other fighter */
s32 Fighter_GetOtherSide(Fighter *fighter); /* side of the other one */
void Fighter_GetOtherLookPos(Fighter *fighter, f32 *pos);
f32 Angle_Wrap(f32 angle); /* brings it between -pi and pi */
s32 Fighter_WasBit(Fighter *fighter, s32 word, s32 bit); /* set in the last picture */
s32 Fighter_FindFusionPartner(Fighter *fighter, s32 idx, s32 *chara, s32 *variant);
s32 Fighter_IsDown(Fighter *fighter); /* no health left */
s32 Fighter_CanAct(Fighter *fighter);
f32 Fighter_GetGroundDist(Fighter *fighter); /* height above the ground */
s32 FighterState_Join(s32 state, s32 subState); /* both in one number */
s32 Fighter_HasMaxPowerSkill(Fighter *fighter, u32 idx);
s32 Fighter_GetThreat(Fighter *fighter, f32 time, f32 bigTime); /* what comes at it within a time */
s32 Fighter_CanAddBlast(Fighter *fighter);
s32 Fighter_GetDashWish(Fighter *fighter);
s32 Fighter_GetBlastWish(Fighter *fighter);
s32 Fighter_GetSkillWish(Fighter *fighter);
s32 Fighter_GetChangeWish(Fighter *fighter);
s32 CharaInfo_GetFlags30(Fighter *fighter);
s32 CharaInfo_GetFlags34(Fighter *fighter); /* bits of what the character can do (guess) */
s32 CharaInfo_GetFlags38(Fighter *fighter);
s32 CharaInfo_GetDefaultForm(Fighter *fighter);
s32 CharaInfo_GetFormItem(Fighter *fighter, s32 idx);
s32 CharaInfo_GetFormCost(Fighter *fighter, s32 idx); /* its ki */
s32 CharaInfo_GetFusionItem(Fighter *fighter, s32 idx);
s32 CharaInfo_GetFusionChara(Fighter *fighter, s32 idx);
s32 CharaInfo_GetFusionCost(Fighter *fighter, s32 idx); /* its ki */
s32 CharaInfo_GetFusionKind(Fighter *fighter, s32 idx);
s32 CharaInfo_GetShotMax(Fighter *fighter);
s32 CharaInfo_GetCounterKind(Fighter *fighter, s32 arg1);
s32 CharaInfo_GetLeapAttack(Fighter *fighter, s32 arg1);
s32 ShotKind_GetKi(Fighter *fighter, s32 idx); /* the ki for one of its attacks (guess) */
s32 Tech_GetStateKind(Fighter *fighter, s32 attack);
s32 Large_GetFlags(Fighter *fighter, s32 attack); /* bits of what the attack can do (guess) */
s32 Large_GetKi(Fighter *fighter, s32 attack); /* its ki */
s32 Small_GetKind(Fighter *fighter, s32 arg1);
s32 Small_GetCost(Fighter *fighter, s32 arg1); /* its ki */
s32 Small_GetFlags(Fighter *fighter, s32 attack);
s32 CharaMotion_GetMark(Chara *chara, s32 mark, s32 arg2, s32 arg3);
WishNode *CharaModel_GetNode(Chara *chara, s32 node);
void Quat_FromAxisAngle(void *out, f32 x, f32 y, f32 z, f32 angle); /* a turn around an axis (guess) */
void Quat_FromTwoDirs(f32 *out, f32 *from, f32 *to, f32 rate); /* a turn from one direction to another (guess) */
void Quat_Mul(f32 *out, f32 *a, f32 *b); /* two turns one after the other (guess) */
void Vec_TurnAround(f32 *out, f32 *vec, f32 *axis, f32 angle); /* turns a vector around an axis */
void sceVu0RotMatrixX(VuMtx out, VuMtx in, f32 angle); /* sceVu0RotMatrixX (guess) */

/* What the player owns, in the save data at 0x25E8 (guess); the numbers 0x61 and 0x62 share an entry. */
static __inline__ SaveSkill *GetItem(s32 idx) {
    u8 *save = (u8 *)gSaveData;
    s32 ofs;

    if (idx >= 0x62) {
        ofs = idx * 4 + 0x25E4;
    } else {
        ofs = idx * 4 + 0x25E8;
    }
    return (SaveSkill *)(save + ofs);
}

/* Whether it can change with another one of its team (guess). */
s32 Fighter_CanSwitch(Fighter *fighter) {
    if (gBattle->setup.flags & 1) {
        return 0;
    }
    if (fighter->switchGauge < KI_BAR) {
        return 0;
    }
    if (Fighter_IsBit(fighter, 10, 0x10)) {
        return 0;
    }
    if (Fighter_CountLiving(fighter) < 2) {
        return 0;
    }
    return 1;
}

/* What the buttons ask for: a state, or -1. Each bit of the mask allows one kind. */
s32 Fighter_GetWish(Fighter *fighter, s32 mask) {
    s32 state;

    if ((mask & 0x4000000) && fighter->stunTime > 0) {
        return 0x9F;
    }
    if ((mask & 0x2000000) && Fighter_IsBit(fighter, 0, 0x4000)) {
        return 0xA1;
    }
    if ((mask & 0x80) && !(Fighter_IsBit(fighter, 0, 2) || Fighter_IsBit(fighter, 0, 4) ||
                            Fighter_WasBit(fighter, 0, 4))) {
        return 0xA;
    }
    if ((mask & 0x1000000) && Fighter_IsDown(fighter)) {
        return 0xA0;
    }
    if (CharaInfo_GetFlags34(fighter) & 1) {
        if ((mask & 0x100) && FighterPad_IsHeld(fighter, 7) && FighterPad_IsPressed(fighter, 3)) {
            if (Fighter_IsBit(fighter, 0, 1) && !FighterPad_IsHeld(fighter, 8)) {
                return 0x10;
            }
            return 0xF;
        }
        if ((mask & 0x200) && FighterPad_IsHeld(fighter, 7) && FighterPad_IsPressed(fighter, 4)) {
            return 0x13;
        }
        if ((mask & 0x400) && !Fighter_IsBit(fighter, 0, 4) && FighterPad_IsHeld(fighter, 7) &&
            FighterPad_IsPressed(fighter, 5)) {
            return 0x14;
        }
    }
    if ((mask & 2) && Fighter_IsBit(fighter, 0, 4) && !Fighter_IsBit(fighter, 0, 0x100) &&
        FighterPad_IsPressed(fighter, 4)) {
        return 9;
    }
    if ((mask & 4) && FighterPad_IsPressed(fighter, 3)) {
        return Fighter_GetDashWish(fighter);
    }
    if ((mask & 0x800) && Fighter_IsBit(fighter, 0, 1) && FighterPad_IsPressed(fighter, 3)) {
        if (FighterPad_IsHeld(fighter, 8)) {
            if (fabsf(FighterPad_GetMoveY(fighter)) > fabsf(FighterPad_GetMoveX(fighter))) {
                if (!(FighterPad_GetMoveY(fighter) < 0.0f)) {
                    return 0x18;
                }
            } else {
                if (FighterPad_GetMoveX(fighter) < 0.0f) {
                    return 0x15;
                }
                return 0x16;
            }
        } else if ((mask & 0x1000) && (CharaInfo_GetFlags34(fighter) & 8)) {
            return 0x17;
        }
    }
    if ((mask & 0x10000) && (CharaInfo_GetFlags34(fighter) & 0x200) && Fighter_IsBit(fighter, 0, 1) &&
        FighterPad_IsPressed(fighter, 2) && !FighterPad_IsHeld(fighter, 7)) {
        s32 ki = 10000;

        if (Fighter_HasKi(fighter, Fighter_HasItemFlag(fighter, 0x4000) ? 0 : ki) && FighterPad_IsHeld(fighter, 8)) {
            if (fabsf(FighterPad_GetMoveY(fighter)) > fabsf(FighterPad_GetMoveX(fighter))) {
                if (FighterPad_GetMoveY(fighter) < 0.0f) {
                    return 0x1E;
                }
                return 0x1F;
            }
            if (FighterPad_GetMoveX(fighter) < 0.0f) {
                return 0x1C;
            }
            return 0x1D;
        }
    }
    if ((mask & 0x2000) && Fighter_IsBit(fighter, 0, 1) && Fighter_IsBit(fighter, 0, 0x102) &&
        FighterPad_IsPressed(fighter, 4)) {
        return (CharaInfo_GetFlags30(fighter) & 0x1000) ? 0xC : 0x19;
    }
    if ((mask & 0x8000) && Fighter_IsBit(fighter, 0, 1) && !Fighter_IsBit(fighter, 0, 4) &&
        FighterPad_IsPressed(fighter, 5)) {
        if (Fighter_IsBit(fighter, 0, 0x100)) {
            if (Fighter_GetGroundDist(fighter) < Side_GetHeight(fighter->side)) {
                return 0x12;
            }
            return 0x1A;
        }
        if (Fighter_IsBit(fighter, 0, 2)) {
            if (CharaInfo_GetFlags30(fighter) & 0x1000) {
                return 0xA;
            }
            if (Fighter_GetGroundDist(fighter) < Side_GetHeight(fighter->side)) {
                return 0x12;
            }
            return 0x1A;
        }
    }
    if (mask & 0x40000) {
        state = Fighter_GetBlastWish(fighter);
        if (state != STATE_NONE) {
            return state;
        }
    }
    if (mask & 0x200000) {
        state = Fighter_GetSkillWish(fighter);
        if (state != STATE_NONE) {
            return state;
        }
    }
    if ((mask & 0x20) && !Fighter_IsBit(fighter, 0, 0x800) && !Fighter_IsBit(fighter, 8, 1) &&
        FighterPad_IsHeld(fighter, 7)) {
        if (!(CharaInfo_GetFlags38(fighter) & 0x80) ||
            (Fighter_HasKi(fighter, Fighter_GetGauge(fighter)->kiMax) && Fighter_HasStock(fighter, KI_BAR))) {
            return 0x2D;
        }
    }
    if ((mask & 0x400000) && (CharaInfo_GetFlags34(fighter) & 0x100) && FighterPad_IsPressed(fighter, 2)) {
        s32 kind = Fighter_GetThreat(fighter, 5.0f, 2.0f);

        if (kind == 1) {
            return (CharaInfo_GetFlags30(fighter) & 2) ? 0x47 : 0x43;
        }
        if (kind == 2) {
            return (CharaInfo_GetFlags30(fighter) & 2) ? 0x47 : 0x44;
        }
    }
    if ((mask & 0x20000) && FighterPad_IsHeld(fighter, 2)) {
        if (Fighter_IsBit(fighter, 0, 1) && fabsf(Fighter_GetOtherYaw(fighter)) > FAR_ANGLE) {
            return FighterState_Join(0x41, 0x3A);
        }
        return 0x3A;
    }
    if ((mask & 0x80000) && FighterPad_IsPressed(fighter, 6) && fighter->dazzledTime <= 0 && !Fighter_IsBit(fighter, 0, 1)) {
        return 0x42;
    }
    if ((mask & 8) && Fighter_IsBit(fighter, 0, 0x102) && FighterPad_IsPressed(fighter, 4)) {
        return (CharaInfo_GetFlags30(fighter) & 0x1000) ? 0xC : 0x11;
    }
    if ((mask & 0x10) && Fighter_IsBit(fighter, 0, 0x102) && !Fighter_IsBit(fighter, 0, 4) &&
        FighterPad_IsPressed(fighter, 5)) {
        if (!(CharaInfo_GetFlags30(fighter) & 0x1000) || Fighter_IsBit(fighter, 0, 0x100)) {
            return 0x12;
        }
        return 0xA;
    }
    if ((mask & 0x800000) && Fighter_IsBit(fighter, 0, 1) && FighterPad_IsHeld(fighter, 12) &&
        FighterPad_IsPressed(fighter, 6)) {
        return 0x48;
    }
    if ((mask & 0x100000) && Fighter_CanSwitch(fighter) && FighterPad_IsHeld(fighter, 7)) {
        if (FighterPad_IsHeld(fighter, 0x1C) && FighterPad_IsPressed(fighter, 0x1D)) {
            return 0x32;
        }
        if (FighterPad_IsHeld(fighter, 0x1D) && FighterPad_IsPressed(fighter, 0x1C)) {
            return 0x32;
        }
    }
    if (mask & 0x40) {
        state = Fighter_GetChangeWish(fighter);
        if (state != STATE_NONE) {
            return state;
        }
    }
    if ((mask & 1) && FighterPad_IsHeld(fighter, 8)) {
        if (Fighter_IsBit(fighter, 0, 1) && Fighter_IsBit(fighter, 1, 1)) {
            if (Fighter_GetState(fighter) != 8) {
                return 8;
            }
        } else if (Fighter_GetState(fighter) != 7) {
            return 7;
        }
    }
    return STATE_NONE;
}

/* The state after another one: what the buttons ask for, else it stands (state 6). */
s32 Fighter_GetNextWish(Fighter *fighter) {
    s32 mask = 0x7000081;
    s32 state;

    CharaInfo_GetFlags30(fighter);
    if (Fighter_IsBit(fighter, 0, 4)) {
        mask |= 0x20000;
        mask |= 0x20;
    }
    state = Fighter_GetWish(fighter, mask);
    if (state == STATE_NONE) {
        state = 6;
    }
    return state;
}

s32 Fighter_GetRiseState(Fighter *fighter) {
    if (fighter->stunTime > 0) {
        return 0xAA;
    }
    return 0x20;
}

/* The attack that the buttons ask for: a state, or -1. Each bit of the mask allows one kind. */
s32 Fighter_GetAttackWish(Fighter *fighter, s32 mask) {
    if (!Fighter_CanAct(fighter)) {
        return STATE_NONE;
    }
    if ((mask & 1) && FighterPad_IsPushed(fighter, 0)) {
        if (Fighter_IsBit(fighter, 0, 1) && fabsf(Fighter_GetOtherYaw(fighter)) > FAR_ANGLE) {
            return FighterState_Join(0x41, 0x49);
        }
        return 0x49;
    }
    if ((mask & 2) && FighterPad_IsPushed(fighter, 1)) {
        s32 isBig = 0;

        if (Fighter_HasMaxPowerSkill(fighter, 8) && FighterPad_IsHeld(fighter, 7)) {
            isBig = Fighter_IsBit(fighter, 1, 1) != 0;
        }
        if (!FighterPad_IsHeld(fighter, 8)) {
            if (fighter->comboNum >= 6) {
                return isBig ? 0x55 : 0x4F;
            }
            return isBig ? 0x54 : 0x4E;
        }
        if (fabsf(FighterPad_GetMoveX(fighter)) > fabsf(FighterPad_GetMoveY(fighter))) {
            if (FighterPad_GetMoveX(fighter) < 0.0f) {
                return isBig ? 0x50 : 0x4A;
            }
            return isBig ? 0x51 : 0x4B;
        }
        if (FighterPad_GetMoveY(fighter) < 0.0f) {
            return isBig ? 0x52 : 0x4C;
        }
        return isBig ? 0x53 : 0x4D;
    }
    if ((mask & 0x400) && (CharaInfo_GetFlags34(fighter) & 0x20000) && Fighter_IsBit(fighter, 1, 1) &&
        FighterPad_IsPressed(fighter, 1)) {
        if (FighterPad_IsHeld(fighter, 14)) {
            return 0x74;
        }
        if (FighterPad_IsHeld(fighter, 15)) {
            return 0x75;
        }
    }
    if ((mask & 4) && FighterPad_IsPushed(fighter, 2) &&
        (!Fighter_IsBit(fighter, 1, 1) || !FighterPad_IsHeld(fighter, 12) || !(CharaInfo_GetFlags34(fighter) & 0x8000)) &&
        SHOT_COUNT(fighter) < CharaInfo_GetShotMax(fighter) && Fighter_HasKi(fighter, ShotKind_GetKi(fighter, 0))) {
        if (Fighter_IsBit(fighter, 0, 1) && fabsf(Fighter_GetOtherYaw(fighter)) > FAR_ANGLE) {
            return FighterState_Join(0x41, 0x87);
        }
        return 0x87;
    }
    if ((mask & 8) && FighterPad_IsPushed(fighter, 3) &&
        (!Fighter_IsBit(fighter, 1, 1) || !FighterPad_IsHeld(fighter, 12) || !(CharaInfo_GetFlags34(fighter) & 0x8000)) &&
        SHOT_COUNT(fighter) < CharaInfo_GetShotMax(fighter) && Fighter_CanAddBlast(fighter) &&
        Fighter_HasKi(fighter, ShotKind_GetKi(fighter, 3))) {
        if (Fighter_IsBit(fighter, 0, 1)) {
            if (fabsf(Fighter_GetOtherYaw(fighter)) > FAR_ANGLE) {
                return 0x88;
            }
            return 0x88;
        }
        return 0x88;
    }
    if ((mask & 0x10) && (CharaInfo_GetFlags34(fighter) & 2) && FighterPad_IsPressed(fighter, 1) &&
        FighterPad_IsHeld(fighter, 12)) {
        if (Fighter_GetState(fighter) == 0x17) {
            switch (CharaInfo_GetLeapAttack(fighter, 1)) {
                case 0:
                    return 0x56;
                case 1:
                    return FighterState_Join(0x1B, 0x56);
            }
        } else {
            return 0x56;
        }
    }
    if ((mask & 0x20) && (CharaInfo_GetFlags34(fighter) & 4) && FighterPad_IsPressed(fighter, 1) &&
        FighterPad_IsHeld(fighter, 13)) {
        if (Fighter_GetState(fighter) == 0x17) {
            switch (CharaInfo_GetLeapAttack(fighter, 2)) {
                case 0:
                    return 0x57;
                case 1:
                    return FighterState_Join(0x1B, 0x57);
            }
        } else {
            return 0x57;
        }
    }
    if ((mask & 0x40) && Fighter_IsBit(fighter, 1, 1) && FighterPad_IsHeld(fighter, 12)) {
        if ((CharaInfo_GetFlags34(fighter) & 0x8000) && FighterPad_IsPressed(fighter, 1) && !FighterPad_IsHeld(fighter, 7)) {
            return 0x82;
        }
        if (FighterPad_IsPressed(fighter, 3)) {
            return 0x7E;
        }
    }
    if (mask & 0x380) {
        s32 kind = -1;

        if (FighterPad_IsPressed(fighter, 2) && !FighterPad_IsHeld(fighter, 8)) {
            if (mask & 0x80) {
                kind = 0;
            } else if (mask & 0x100) {
                kind = 1;
            }
        }
        if (mask & 0x200) {
            kind = 2;
        }
        if (kind >= 0) {
            switch (CharaInfo_GetCounterKind(fighter, kind)) {
                case 1:
                    return 0x66;
                case 2:
                    return 0x68;
                case 3:
                    return 0x67;
                case 4:
                    return 0x1B;
            }
        }
    }
    return STATE_NONE;
}

/* The state for a hit of this kind (guess), or -1. */
s32 Fighter_GetReactState(Fighter *fighter, s32 kind) {
    s32 state = STATE_NONE;

    if (kind == 0 || kind == 1) {
        return STATE_NONE;
    }
    if (kind == 2 && !Fighter_IsDown(fighter)) {
        return STATE_NONE;
    }
    if (ASK_COUNT(fighter)[kind] < 100) {
        ASK_COUNT(fighter)[kind]++;
    }
    switch (kind) {
        case 9:
        case 10:
        case 11:
        case 12:
        case 0x21:
        case 0x22:
            if (ASK_COUNT(fighter)[kind] >= 2) {
                Fighter_SetBit(fighter, 6, 1, 1);
                kind = 0xF;
                if (fighter->isHitBehind) {
                    fighter->askedYaw = fighter->hitYaw;
                    fighter->askedPitch = 0.0f;
                } else {
                    fighter->askedYaw = Angle_Wrap(fighter->hitYaw + PI);
                    fighter->askedPitch = 0.0f;
                }
                fighter->reactSpeed = START_SPEED;
            }
            break;
    }
    if (Fighter_HasItemFlag(Fighter_Get(Fighter_GetOtherSide(fighter)), 0x80000000)) {
        switch (kind) {
            case 0xA:
            case 0xB:
            case 0xE:
            case 0xF:
            case 0x10:
            case 0x11:
            case 0x24:
            case 0x26:
            case 0x27:
                Fighter_SetBit(fighter, 0, 0x4000, 1);
                Fighter_TakeKi(fighter, KI_BAR, 1);
                Fighter_ClearItemFlag(Fighter_Get(Fighter_GetOtherSide(fighter)), 0x80000000);
                break;
        }
    }
    if (Fighter_IsDown(fighter)) {
        switch (kind) {
            case 2:
            case 3:
            case 4:
            case 5:
            case 6:
            case 7:
            case 8:
            case 9:
            case 0x15:
            case 0x16:
            case 0x17:
                Fighter_SetBit(fighter, 6, 1, 1);
                kind = 0xE;
                if (fighter->isHitBehind) {
                    fighter->askedYaw = fighter->hitYaw;
                    fighter->askedPitch = 0.0f;
                } else {
                    fighter->askedYaw = Angle_Wrap(fighter->hitYaw + PI);
                    fighter->askedPitch = 0.0f;
                }
                fighter->reactSpeed = START_SPEED;
                break;
        }
    }
    switch (kind) {
        case 0x3:
            state = 0x8E;
            break;
        case 0x4:
            state = 0x8F;
            break;
        case 0x5:
            state = 0x90;
            break;
        case 0x6:
            state = 0x91;
            break;
        case 0x7:
            state = 0x92;
            break;
        case 0x8:
            state = 0x93;
            break;
        case 0x9:
            state = 0x94;
            break;
        case 0xA:
            state = 0x95;
            break;
        case 0xB:
            state = 0x96;
            break;
        case 0xD:
            state = 0xA5;
            break;
        case 0xE:
            state = 0x97;
            break;
        case 0xF:
            state = 0x98;
            break;
        case 0x10:
            state = 0x99;
            break;
        case 0x11:
            state = 0x9A;
            break;
        case 0x12:
            state = 0x80;
            break;
        case 0x23:
            state = 0x86;
            break;
        case 0x14:
            state = 0x84;
            break;
        case 0xC:
        case 0x25:
            state = 0x9C;
            break;
        case 0x1D:
            state = 0xA6;
            break;
        case 0x1E:
            state = 0xA7;
            break;
        case 0x1F:
            state = 0xA8;
            break;
        case 0x21:
            state = 0xA2;
            break;
        case 0x22:
            state = 0xA3;
            break;
        case 0x24:
            state = 0xA4;
            break;
        case 0x26:
            state = 0xAB;
            break;
        case 0x15:
            state = 0x9F;
            if (fighter->stunTime < 15) {
                fighter->stunTime = 15;
            }
            break;
        case 0x16:
            state = 0x9F;
            if (fighter->stunTime < 30) {
                fighter->stunTime = 30;
            }
            break;
        case 0x17:
            state = 0x9F;
            if (fighter->stunTime < 45) {
                fighter->stunTime = 45;
            }
            break;
        case 0x18:
            state = 0xAA;
            if (fighter->stunTime < 15) {
                fighter->stunTime = 15;
            }
            break;
        case 0x19:
            state = 0xAA;
            if (fighter->stunTime < 30) {
                fighter->stunTime = 30;
            }
            break;
        case 0x1A:
            state = 0xAA;
            if (fighter->stunTime < 45) {
                fighter->stunTime = 45;
            }
            break;
        case 0x20:
            state = fighter->rushSlot + 0xC2;
            break;
        case 0x1B:
            state = fighter->blastSlot + 0xCE;
            break;
        case 0x1C:
            state = fighter->blastSlot + 0xD1;
            break;
        case 0x27:
            state = fighter->unkB88 + 0xD4;
            break;
    }
    Fighter_SetBit(fighter, 9, 0x4000000, 1);
    return state;
}

/* The state in which it darts around the other fighter (guess), or -1; asks for held or for just pressed buttons. */
s32 Fighter_GetRecoverWish(Fighter *fighter, u8 isHeld) {
    s32 (*test)(Fighter *fighter, s32 button);
    s32 isPressed;

    if (isHeld) {
        test = FighterPad_IsHeld;
    } else {
        test = FighterPad_IsPressed;
    }
    if (Fighter_CanAct(fighter)) {
        if (Fighter_IsBit(fighter, 0, 0x100)) {
            if (test(fighter, 8)) {
                return 0x26;
            }
            if (test(fighter, 10)) {
                return 0x26;
            }
        } else {
            isPressed = FighterPad_IsPressed(fighter, 10);
            if (isPressed) {
                test = FighterPad_IsHeld;
            }
            if (test(fighter, 14)) {
                if (fabsf(Angle_Wrap(Fighter_GetBody(fighter)->angle[1] - fighter->unk150)) < HALF_PI) {
                    return 0x23;
                }
                return 0x24;
            }
            if (test(fighter, 15)) {
                if (fabsf(Angle_Wrap(Fighter_GetBody(fighter)->angle[1] - fighter->unk150)) < HALF_PI) {
                    return 0x24;
                }
                return 0x23;
            }
            if (test(fighter, 12) || test(fighter, 13)) {
                if (fabsf(Angle_Wrap(Fighter_GetBody(fighter)->angle[1] - fighter->unk150)) < HALF_PI) {
                    return 0x25;
                }
                return 0x25;
            }
            if (isPressed) {
                return 0x22;
            }
        }
    }
    return STATE_NONE;
}

/* A dash: to the other fighter or into another direction (guess). */
s32 Fighter_GetDashWish(Fighter *fighter) {
    if (Fighter_IsBit(fighter, 0, 1)) {
        if (!FighterPad_IsHeld(fighter, 8)) {
            return 0xE;
        }
        if (FighterPad_GetMoveY(fighter) < -0.9f && !Fighter_IsBit(fighter, 1, 4)) {
            return 0xE;
        }
    }
    return 0xD;
}

s32 func_0023D408(Fighter *fighter) {
    return STATE_NONE;
}

/* The state for one of its blasts, or -1. */
s32 Fighter_GetBlastState(Fighter *fighter, s32 idx, u8 arg2) {
    s32 state = STATE_NONE;

    switch (Tech_GetStateKind(fighter, idx)) {
        case 2:
        case 8:
            if (arg2) {
                break;
            }
        case 0:
            state = idx + 0xAA;
            break;
        case 3:
            state = idx + 0xAD;
            break;
        case 1:
            if (!arg2) {
                state = idx + 0xB0;
            }
            break;
        case 4:
            if (!arg2) {
                state = idx + 0xB3;
            }
            break;
        case 5:
            if (!arg2) {
                state = idx + 0xB6;
            }
            break;
        case 6:
            if (!arg2) {
                state = idx + 0xB9;
            }
            break;
        case 7:
            if (!arg2) {
                state = idx + 0xBC;
            }
            break;
        case 9:
            if (!arg2) {
                state = idx + 0xC8;
            }
            break;
    }
    return state;
}

/* Whether it can use this blast now. */
s32 Fighter_CanBlast(Fighter *fighter, s32 kind) {
    s32 flags;

    if (!Side_GetShotFile(fighter->side, kind)) {
        return 0;
    }
    if (!Fighter_IsBit(fighter, 0, 1)) {
        return 0;
    }
    if (Fighter_GetGauge(fighter)->isBodyChanged) {
        return 0;
    }
    if (kind == 4 && !Fighter_IsBit(fighter, 0, 0x800)) {
        return 0;
    }
    flags = Large_GetFlags(fighter, kind);
    if (!Fighter_HasKi(fighter, Large_GetKi(fighter, kind))) {
        return 0;
    }
    if ((flags & 0x40000) && POWER_TIME(fighter) <= 0.0f) {
        return 0;
    }
    if ((flags & 0x400) && !(gBattle->setup.mode == 4 || gBattle->setup.mode == 5) &&
        Fighter_GetGauge(fighter)->techCount[kind] > 0) {
        return 0;
    }
    return 1;
}

/* The blast that the buttons ask for: a state, or -1. */
s32 Fighter_GetBlastWish(Fighter *fighter) {
    s32 kind;
    s32 flags;
    s32 state;
    s32 before;

    if (!FighterPad_IsHeld(fighter, 7)) {
        return STATE_NONE;
    }
    if (!FighterPad_IsPressed(fighter, 1)) {
        return STATE_NONE;
    }
    if (REST(fighter) > 0) {
        return STATE_NONE;
    }
    if (FighterPad_IsHeld(fighter, 12)) {
        kind = 3;
    } else if (FighterPad_IsHeld(fighter, 13)) {
        kind = 4;
    } else {
        kind = 2;
    }
    if (!Fighter_CanBlast(fighter, kind)) {
        return STATE_NONE;
    }
    flags = Large_GetFlags(fighter, kind);
    before = STATE_NONE;
    state = Fighter_GetBlastState(fighter, kind, 0);
    if (Fighter_IsBit(fighter, 1, 1) && !(flags & 0x10000000)) {
        before = 0x18;
    }
    if ((flags & 0x80000) && POWER_TIME(fighter) > 0.0f) {
        before = 0xD9;
    }
    if (before != STATE_NONE) {
        state = FighterState_Join(before, state);
    }
    return state;
}

/* Whether it can use this technique now. */
s32 Fighter_CanUseSkill(Fighter *fighter, s32 kind) {
    if (!Side_GetShotFile(fighter->side, kind)) {
        return 0;
    }
    if (Fighter_GetGauge(fighter)->isBodyChanged) {
        return 0;
    }
    if (!Fighter_HasStock(fighter, Small_GetCost(fighter, kind))) {
        return 0;
    }
    if (!Fighter_IsBit(fighter, 0, 1) && (Small_GetFlags(fighter, kind) & 1)) {
        return 0;
    }
    if ((Small_GetFlags(fighter, kind) & 0x10) && Fighter_GetGauge(fighter)->techCount[kind] > 0) {
        return 0;
    }
    switch (Small_GetKind(fighter, kind)) {
        case 0xD2:
            if (POWER_TIME(fighter) >= 3.0f) {
                return 0;
            }
            break;
        case 0xA:
        case 0xBF:
            if (fighter->unkAC4[1] > 0) {
                return 0;
            }
            break;
        case 0xC0:
            if (fighter->unkAC4[1] >= 3) {
                return 0;
            }
            break;
        case 0xC4:
            if (fighter->unkAC4[2] > 0) {
                return 0;
            }
            break;
    }
    return 1;
}

/* The technique that the buttons ask for: a state, or -1. */
s32 Fighter_GetSkillWish(Fighter *fighter) {
    s32 state = STATE_NONE;
    s32 kind;

    if (!FighterPad_IsHeld(fighter, 7) || !FighterPad_IsPressed(fighter, 2)) {
        return STATE_NONE;
    }
    kind = FighterPad_IsHeld(fighter, 12) != 0;
    if (!Fighter_CanUseSkill(fighter, kind)) {
        return STATE_NONE;
    }
    if ((Motion_GetFlags(Fighter_GetMotion(fighter)) & 0x10) && !(Small_GetFlags(fighter, kind) & 8)) {
        return STATE_NONE;
    }
    switch (Tech_GetStateKind(fighter, kind)) {
        case 0:
            state = kind + 0xDA;
            break;
        case 1:
            state = kind + 0xDC;
            break;
        case 2:
            state = kind + 0xDE;
            break;
    }
    return state;
}

/* Whether it can change into this form now (guess). */
s32 Fighter_CanTransform(Fighter *fighter, s32 idx) {
    s32 item;
    s32 ki;
    s32 isKnown;

    if (Fighter_IsBit(fighter, 10, 0x10)) {
        return 0;
    }
    if (Fighter_GetGauge(fighter)->isBodyChanged) {
        return 0;
    }
    if (!Fighter_GetCurMember(fighter)->unk9) {
        return 0;
    }
    item = CharaInfo_GetFormItem(fighter, idx);
    ki = CharaInfo_GetFormCost(fighter, idx);
    if (item == SKILL_NONE) {
        return 0;
    }
    if (!Fighter_HasStock(fighter, ki)) {
        return 0;
    }
    isKnown = 0;
    if (GetItem(item)->unk2 > 0) {
        isKnown = 1;
    }
    if (gBattle->setup.mode == 4 && gGameWork->unk478.unkC == 0x14) {
        if (item == 0x10) {
            isKnown = 1;
        }
        if (item == 0x11) {
            isKnown = 1;
        }
    }
    if (isKnown) {
        return 1;
    }
    return 0;
}

/* Whether it can join with this partner now (guess). */
s32 Fighter_CanFuse(Fighter *fighter, s32 idx) {
    s32 item;
    s32 partner;
    s32 ki;

    if (Fighter_IsBit(fighter, 10, 0x10)) {
        return 0;
    }
    if (Fighter_GetGauge(fighter)->isBodyChanged) {
        return 0;
    }
    if (!Fighter_GetCurMember(fighter)->unk9) {
        return 0;
    }
    item = CharaInfo_GetFusionItem(fighter, idx);
    partner = CharaInfo_GetFusionChara(fighter, idx);
    ki = CharaInfo_GetFusionCost(fighter, idx);
    if (item == SKILL_NONE || partner == SKILL_NONE) {
        return 0;
    }
    if (!Fighter_HasStock(fighter, ki)) {
        return 0;
    }
    if (!Fighter_FindFusionPartner(fighter, idx, NULL, NULL)) {
        return 0;
    }
    return GetItem(item)->unk2 > 0;
}

/* The change that the buttons ask for: a state, or -1. */
s32 Fighter_GetChangeWish(Fighter *fighter) {
    s32 num = 0;
    s32 joinNum = 0;
    s32 idx;
    s32 i;

    if (!FighterPad_IsPressed(fighter, 9)) {
        return STATE_NONE;
    }
    for (i = 0; i < 4; i++) {
        if (CharaInfo_GetFormItem(fighter, i) != SKILL_NONE) {
            num++;
        }
    }
    for (i = 0; i < 3; i++) {
        if (CharaInfo_GetFusionItem(fighter, i) != SKILL_NONE) {
            joinNum++;
        }
    }
    if (FighterPad_IsHeld(fighter, 7)) {
        idx = -1;
        if (FighterPad_IsHeld(fighter, 14)) {
            idx = 0;
        }
        if (FighterPad_IsHeld(fighter, 12)) {
            idx = 1;
        }
        if (FighterPad_IsHeld(fighter, 15)) {
            idx = 2;
        }
        if (idx >= 0 && Fighter_CanFuse(fighter, idx)) {
            s32 kind = CharaInfo_GetFusionKind(fighter, idx);

            switch (idx) {
                case 0:
                    return kind == 1 ? 0x34 : 0x37;
                case 1:
                    return kind == 1 ? 0x35 : 0x38;
                case 2:
                    return kind == 1 ? 0x36 : 0x39;
            }
        }
    } else {
        idx = -1;
        if (num == 1) {
            idx = CharaInfo_GetDefaultForm(fighter);
        }
        if (idx < 0) {
            if (FighterPad_IsHeld(fighter, 14)) {
                idx = 0;
            }
            if (FighterPad_IsHeld(fighter, 12)) {
                idx = 1;
            }
            if (FighterPad_IsHeld(fighter, 15)) {
                idx = 2;
            }
            if (FighterPad_IsHeld(fighter, 13)) {
                idx = 3;
            }
            if (!FighterPad_IsHeld(fighter, 8)) {
                idx = CharaInfo_GetDefaultForm(fighter);
            }
        }
        if (idx >= 0 && Fighter_CanTransform(fighter, idx)) {
            switch (idx) {
                case 0:
                    return 0x2E;
                case 1:
                    return 0x2F;
                case 2:
                    return 0x30;
                case 3:
                    return 0x31;
            }
        }
    }
    return STATE_NONE;
}

/* Turns the eyes to the other fighter, as far as they go (guess). */
void Fighter_TurnEyes(Fighter *fighter) {
    VuVec leftPos;
    VuVec rightPos;
    VuMtx mtx;
    VuMtx inverse;
    VuVec otherPos;
    VuMtx turn;
    VuVec way;
    f32 pitchA = CHARA(fighter)->eyeInfo->pitchA / ANGLE_UNIT * PI;
    f32 pitchB = CHARA(fighter)->eyeInfo->pitchB / ANGLE_UNIT * PI;
    f32 rate;
    WishNode *left;
    WishNode *right;
    s32 isShown = 1;
    s32 isOn = 1;

    if (!Fighter_IsBit(fighter, 0, 1)) {
        isShown = 0;
        isOn = 0;
    }
    if (!Fighter_IsBit(fighter, 9, 0x40)) {
        isShown = 0;
        isOn = 1;
    }
    if (Fighter_IsBit(fighter, 10, 1)) {
        isShown = 0;
        isOn = 0;
    }
    rate = 0.0f;
    left = CharaModel_GetNode(fighter->chara, 0x2E);
    right = CharaModel_GetNode(fighter->chara, 0x2F);
    sceVu0CopyVector(leftPos, left->pos);
    sceVu0CopyVector(rightPos, right->pos);
    sceVu0CopyMatrix(mtx, left->mtx);
    sceVu0UnitMatrix(turn);
    sceVu0RotMatrixX(turn, turn, pitchA);
    sceVu0MulMatrix(mtx, mtx, turn);
    sceVu0InversMatrix(inverse, mtx);
    Fighter_GetWayToOther(fighter, way);
    sceVu0AddVector(way, way, (f32 *)fighter->unk910);
    Fighter_GetOtherLookPos(fighter, otherPos);
    sceVu0SubVector(way, way, otherPos);
    sceVu0Normalize(way, way);
    way[3] = 0.0f;
    if (Fighter_IsBit(fighter, 9, 0x20)) {
        sceVu0CopyVector((f32 *)&fighter->unk910[0x10], way);
    } else {
        sceVu0InterVector((f32 *)&fighter->unk910[0x10], way, (f32 *)&fighter->unk910[0x10], 0.3f);
    }
    ((f32 *)&fighter->unk910[0x10])[3] = 0.0f;
    if (isOn) {
        VuVec dir;
        VuVec front = { 0.0f, 0.0f, -1.0f, 0.0f };
        f32 yawMax;
        f32 low;
        f32 high;
        f32 yaw;
        f32 pitch;

        sceVu0ApplyMatrix(dir, inverse, (f32 *)&fighter->unk910[0x10]);
        sceVu0Normalize(dir, dir);
        if (Fighter_IsBit(fighter, 9, 0x80)) {
            low = -1.0f;
            high = 1.0f;
            yawMax = 1.8f;
        } else {
            high = 0.6f;
            low = -0.6f;
            yawMax = 1.5f;
        }
        yaw = atan2f(-dir[0], -dir[2]);
        pitch = -asinf(dir[1]);
        pitch += fabsf(yaw) * 0.2f;
        if (yaw > -yawMax && yaw < yawMax && pitch > low && pitch < high) {
            if (!Fighter_IsBit(fighter, 9, 0x80)) {
                VuVec toOther;

                Fighter_GetWayToOther(fighter, toOther);
                yaw = atan2f(toOther[0], toOther[2]);
                if (fabsf(Angle_Wrap(yaw - Fighter_GetBody(fighter)->yaw)) < HALF_PI) {
                    Fighter_SetBit(fighter, 9, 0x80, 1);
                }
            }
        } else {
            Fighter_SetBit(fighter, 9, 0x80, 0);
        }
        if (Fighter_IsBit(fighter, 9, 0x80)) {
            f32 pitchMin = -(CHARA(fighter)->eyeInfo->pitchMin / ANGLE_UNIT * PI);
            f32 pitchMax = CHARA(fighter)->eyeInfo->pitchMax / ANGLE_UNIT * PI;
            f32 side = CHARA(fighter)->eyeInfo->yawMax / ANGLE_UNIT * PI;
            VuVec quat;
            VuVec up = { 0.0f, 1.0f, 0.0f, 0.0f };
            VuVec axis[2];
            f32 pitch;
            f32 yaw;
            s32 i;

            sceVu0OuterProduct(quat, dir, up);
            sceVu0Normalize(quat, quat);
            pitch = -asinf(dir[1]);
            pitch -= fabsf(atan2f(-dir[0], -dir[2])) * dir[1] * 0.2f;
            if (pitch > pitchMax) {
                Vec_TurnAround(dir, dir, quat, pitch - pitchMax);
            }
            if (pitch < pitchMin) {
                Vec_TurnAround(dir, dir, quat, pitch - pitchMin);
            }
            sceVu0CopyVector(axis[0], inverse[1]);
            axis[1][0] = 0.0f;
            axis[1][1] = 1.0f;
            axis[1][2] = 0.0f;
            axis[1][3] = 0.0f;
            for (i = 0; i < 2; i++) {
                yaw = atan2f(-dir[0], -dir[2]);
                if (yaw < -side) {
                    Vec_TurnAround(dir, dir, axis[i], -side - yaw);
                }
                if (yaw > side) {
                    Vec_TurnAround(dir, dir, axis[i], side - yaw);
                }
            }
            Quat_FromTwoDirs(quat, front, dir, 0.5f);
            Quat_FromAxisAngle(up, 1.0f, 0.0f, 0.0f, pitchB * 0.5f);
            Quat_Mul(quat, quat, up);
            Quat_FromAxisAngle(up, 1.0f, 0.0f, 0.0f, pitchA * 0.5f);
            Quat_Mul(quat, up, quat);
            sceVu0CopyVector(CHARA(fighter)->eyeTurn[0], quat);
            sceVu0CopyVector(CHARA(fighter)->eyeTurn[1], quat);
            left->flags &= ~1;
            right->flags &= ~1;
            rate = 1.0f;
            if (!isShown) {
                rate = 0.0f;
            }
        }
    } else {
        Fighter_SetBit(fighter, 9, 0x80, 0);
    }
    if (Fighter_IsBit(fighter, 9, 0x20)) {
        CHARA(fighter)->eyeRate[0] = rate;
        CHARA(fighter)->eyeRate[1] = rate;
    } else {
        CHARA(fighter)->eyeRate[0] += (rate - CHARA(fighter)->eyeRate[0]) * 0.3f;
        CHARA(fighter)->eyeRate[1] += (rate - CHARA(fighter)->eyeRate[1]) * 0.3f;
    }
}

/* The number of its attack, or -1. */
s32 Fighter_GetAttackNum(Fighter *fighter) {
    f32 low = 0.3f;
    f32 high = 0.99f;
    f32 rate = fighter->chargeRate;
    s32 idx = fighter->longDashNum;

    switch (Fighter_GetState(fighter)) {
        case 0x59:
            switch (Fighter_GetMotion(fighter)) {
                case 0x48:
                    return 0x43;
                case 0x49:
                    return 0x44;
                case 0x4A:
                    return 0x45;
                case 0x4B:
                    return 0x46;
                case 0x4C:
                    return 0x47;
            }
            return -1;
        case 0x5A:
            return 0x48;
        case 0x5B:
            return 0x5D;
        case 0x5C:
            return 0x4F;
        case 0x6B:
            return 0x4E;
        case 0x64:
            return 0x22;
        case 0x7E:
        case 0x7F:
        case 0x85:
            return 0x4A;
        case 0x82:
        case 0x83:
            return 0x4C;
        case 0x6C:
            if (rate < low) {
                return 0xA;
            }
            if (rate < high) {
                return 0xB;
            }
            return 0xC;
        case 0x6D:
            return 0x49;
        case 0x6E:
            return 0x67;
        case 0x7B:
            return 0xD;
        case 0x7C:
            return 0xE;
        case 0x7D:
            return 0xF;
        case 0x6F:
            return 0x68;
        case 0x5D:
            return 0x1F;
        case 0x78:
            return 0x5E;
        case 0x79:
            return 0x5F;
        case 0x7A:
            return 0x60;
        case 0x70:
            switch (Fighter_GetMotion(fighter)) {
                case 0x73:
                    return 0x38;
                case 0x76:
                    return 0x39;
                case 0x6D:
                    return 0x3A;
                case 0x70:
                    return 0x3B;
                case 0x6A:
                    return 0x3C;
            }
            return -1;
        case 0x2D:
            return 0x61;
        case 0x74:
            if (rate < low) {
                return 0x50;
            }
            if (rate < high) {
                return 0x52;
            }
            return 0x54;
        case 0x75:
            if (rate < low) {
                return 0x51;
            }
            if (rate < high) {
                return 0x53;
            }
            return 0x55;
        case 0x76:
            return 0x5B;
        case 0x77:
            return 0x5C;
        case 0x50:
            return 0x62;
        case 0x51:
            return 0x63;
        case 0x52:
            return 0x64;
        case 0x53:
            return 0x65;
        case 0x54:
        case 0x55:
            return 0x66;
    }
    switch (Fighter_GetMotion(fighter)) {
        case 0x43:
            return 0;
        case 0x44:
            return 1;
        case 0x45:
            return 2;
        case 0x46:
            return 3;
        case 0x47:
            return 4;
        case 0x48:
            return 5;
        case 0x49:
            return 6;
        case 0x4A:
            return 7;
        case 0x4B:
            return 8;
        case 0x4C:
            return 9;
        case 0x9F:
            rate = Fighter_GetMotionFrame(fighter);
            if (rate < CharaMotion_GetMark(fighter->chara, 1, 0, 1)) {
                return 0x10;
            }
            return 0x69;
        case 0x64:
            if (rate < low) {
                return 0x11;
            }
            if (rate < high) {
                return 0x16;
            }
            return 0x1B;
        case 0x67:
            if (rate < low) {
                return 0x12;
            }
            if (rate < high) {
                return 0x17;
            }
            return 0x1C;
        case 0x5E:
            if (rate < low) {
                return 0x13;
            }
            if (rate < high) {
                return 0x18;
            }
            return 0x1D;
        case 0x61:
            if (rate < low) {
                return 0x14;
            }
            if (rate < high) {
                return 0x19;
            }
            return 0x1E;
        case 0x58:
        case 0x5B:
            if (rate < low) {
                return 0x15;
            }
            if (rate < high) {
                return 0x1A;
            }
            return 0x1F;
        case 0x73:
            if (idx) {
                return 0x33;
            }
            if (rate < high) {
                return 0x29;
            }
            return 0x2E;
        case 0x76:
            if (idx) {
                return 0x34;
            }
            if (rate < high) {
                return 0x2A;
            }
            return 0x2F;
        case 0x6D:
            if (idx) {
                return 0x35;
            }
            if (rate < high) {
                return 0x2B;
            }
            return 0x30;
        case 0x70:
            if (idx) {
                return 0x36;
            }
            if (rate < high) {
                return 0x2C;
            }
            return 0x31;
        case 0x6A:
            if (idx) {
                return 0x37;
            }
            if (rate < high) {
                return 0x2D;
            }
            return 0x32;
        case 0x4F:
            if (rate < low) {
                return 0x3D;
            }
            if (rate < high) {
                return 0x3E;
            }
            return 0x3F;
        case 0x52:
            if (rate < low) {
                return 0x40;
            }
            if (rate < high) {
                return 0x41;
            }
            return 0x42;
        case 0x79:
            if (rate < low) {
                return 0x20;
            }
            if (rate < high) {
                return 0x21;
            }
            return 0x22;
        case 0x7C:
            if (rate < low) {
                return 0x23;
            }
            if (rate < high) {
                return 0x24;
            }
            return 0x25;
        case 0x10E:
            return 0x4D;
        case 0x9E:
            if (rate < low) {
                return 0x26;
            }
            if (rate < high) {
                return 0x27;
            }
            return 0x28;
    }
    return -1;
}

/* What the character's file says about the attack it is in; the first one if there is none. */
CharaAttackInfo *Melee_GetCurParam(Fighter *fighter) {
    u32 idx = Fighter_GetAttackNum(fighter);

    if (idx >= ATTACK_NUM) {
        return CHARA(fighter)->attackInfo;
    }
    return &CHARA(fighter)->attackInfo[idx];
}

/* The same for an attack by its number. */
CharaAttackInfo *Melee_GetParam(Fighter *fighter, u32 idx) {
    if (idx >= ATTACK_NUM) {
        return CHARA(fighter)->attackInfo;
    }
    return &CHARA(fighter)->attackInfo[idx];
}
