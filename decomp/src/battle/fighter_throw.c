#include "common.h"
#include "battle/battle_work.h"
#include "battle/chara.h"
#include "battle/fighter.h"
#include "sys/vu0.h"

/*
 * What a fighter does in the states 0x73 and 0x7E to 0x85: the throw and what it leads to (guess). The table
 * gFighterStates has four functions for each state: begin, each picture, choose the state that follows (or -1), end.
 */

#define PI 3.1415926f
#define HALF_PI 1.5707963f
#define QUARTER_PI 0.78539816f

#define GRAVITY 0.9259259f /* added to the speed in each picture */
#define STATE_NONE -1

/* The motion of a charge that another button ends. */
#define MOTION_CANCEL 0x39

/* A bit of Fighter.stateFlags in the states 0x80 and 0x84. */
#define THROW_AWAY 1 /* the other fighter was let go (guess) */

/* The rest of FighterBody.unkC4. */
#define BODY_C4(body) (*(f32 *)&(body)->unkC4)

/* The way of the left stick up or down (guess). */
#define STICK_X(fighter) (((f32 *)(fighter)->unk154)[1])

/* Another view of Chara. */
typedef struct {
    u8 unk0[0xAF0];
    s32 unkAF0;
    u8 unkAF4[0xEC];
    f32 unkBE0;
    u8 unkBE4[0x14];
    u16 *unkBF8; /* a motion; [3]: where its root's keys are, in words */
} ActChara;

/* The keys of a part of a motion. */
typedef struct {
    u16 flags; /* 1: turns only */
    u16 num;
    u32 data[1];
} MotionKeys;

extern VuVec gVecZeroPoint; /* 0, 0, 0, 1 */

f32 fabsf(f32 x); /* built in */
f32 sqrtf(f32 x);
f32 cosf(f32 x);

void Fighter_StartMotion(Fighter *fighter, s32 motion); /* starts a motion */
void Fighter_SetNextMotion(Fighter *fighter, s32 motion);
void Fighter_AskBlend(Fighter *fighter, f32 arg1);
void Fighter_SkipNodeBlend(Fighter *fighter, s32 idx); /* marks a part of the model */
void Fighter_SkipBlend(Fighter *fighter);
s32 Fighter_StepMotion(Fighter *fighter, s32 flags);
u8 Fighter_StepMotionTo(Fighter *fighter, s32 next, s32 flags);
void Fighter_StepMotionLoop(Fighter *fighter, s32 flags);
f32 Fighter_GetMotionRate(Fighter *fighter); /* the picture of the motion as a part of its length */
void FighterView_StartFlightFromHere(Fighter *fighter, f32 *fromWay, f32 *lookWay, f32 *aimWay, f32 yawWay, f32 pitchWay, f32 distWay,
                   s32 fromNodeEnd, s32 aimNodeEnd, s32 time, s32 flags); /* the same from where the camera is */
void FighterFx_SetBits(Fighter *fighter, u64 bits);
s32 FighterPad_IsPressed(Fighter *fighter, s32 button); /* just pressed (guess) */
f32 Side_GetHeight(s32 side);                           /* the height of the fighter */
void Fighter_AskSound(Fighter *fighter, s32 num);       /* a sound */
s32 Fighter_GetOtherFlags38(Fighter *fighter);
f32 Angle_Wrap(f32 angle);                  /* brings it between -pi and pi */
s32 Fighter_WasBit(Fighter *fighter, s32 word, s32 bit); /* set in the last picture */
s32 Fight_IsRingStage(void);             /* the fight is on stage 4 */
void Fighter_ShakeLarge(Fighter *fighter, f32 power, f32 time);
void Fighter_Shake(Fighter *fighter, f32 power, f32 time); /* shakes the controller (guess) */
void Fighter_Say(Fighter *fighter, s32 num);
void Fighter_Turn(Fighter *fighter, s32 yawKind, s32 pitchKind, f32 max, f32 rate); /* turns it */
void Fighter_SetAngles(Fighter *fighter, f32 yaw, f32 pitch);
void Fighter_SetDir(Fighter *fighter, s32 kind, f32 rate);
void Fighter_Move(Fighter *fighter, f32 to, f32 step);
void Fighter_Fall(Fighter *fighter);
void Fighter_StepFall(Fighter *fighter, f32 to, f32 step); /* its speed up or down (guess) */
void Fighter_StopFall(Fighter *fighter);
f32 Fighter_GetLandTime(Fighter *fighter);
void Melee_FaceOther(Fighter *fighter); /* turns to the other fighter once */
void Fighter_NoteCancelButton(Fighter *fighter); /* keeps which button is pressed */
s32 Fighter_GetNextWish(Fighter *fighter); /* what it does without a wish (guess) */
s32 Fighter_GetAttackWish(Fighter *fighter, s32 mask);
s32 Fighter_GetReactState(Fighter *fighter, s32 arg1);
s32 Melee_GetDamage(Fighter *fighter); /* the damage of its attack */
s32 Melee_GetHealthSteal(Fighter *fighter); /* the health that it takes over */
s32 Melee_GetKiSteal(Fighter *fighter); /* the ki that it takes over (guess) */
s32 Melee_GetFlags(Fighter *fighter); /* bits of its attack */
f32 Melee_GetTurn(Fighter *fighter);
s32 CharaInfo_GetFlags30(Fighter *fighter);
s32 CharaMotion_GetMark(Chara *chara, u64 marks, s32 arg2, s32 arg3);
f32 Stage_GetInnerRadius(void);        /* radius of the stage */
s32 Stage_GetWater(f32 *height); /* of the water */
void Quat_Unpack64(f32 *quat, u64 packed);
void Quat_ToEuler(f32 *angle, f32 *in);

/* Turns it the way in which the throw sends it (guess). */
void FighterThrown_TurnAway(Fighter *fighter) {
    f32 yaw;
    f32 pitch;

    if (fighter->isHitBehind) {
        yaw = Angle_Wrap(Angle_Wrap(Fighter_GetBody(fighter)->yaw + fighter->thrownYaw) + PI);
        pitch = fighter->thrownPitch;
    } else {
        yaw = Angle_Wrap(Fighter_GetBody(fighter)->yaw + fighter->thrownYaw);
        pitch = -fighter->thrownPitch;
    }
    Fighter_SetAngles(fighter, yaw, pitch * cosf(Fighter_GetBody(fighter)->unk94));
}

/* States 0x73, 0x7E and 0x82: it reaches for the other fighter to throw it (guess); 0x73 goes on with the motion it
 * has. Begins. */
void FighterThrowReach_Begin(Fighter *fighter) {
    switch (Fighter_GetState(fighter)) {
        case 0x7E:
            Fighter_StartMotion(fighter, 0xA3);
            break;
        case 0x82:
            Fighter_StartMotion(fighter, 0x19F);
            break;
    }
    Melee_FaceOther(fighter);
    fighter->throwTryNum++;
}

/* States 0x73, 0x7E and 0x82, each picture. */
void FighterThrowReach_Update(Fighter *fighter) {
    switch (Fighter_GetMotion(fighter)) {
        case 0xA3:
        case 0x19F:
            switch (Fighter_GetMotion(fighter)) {
                case 0xA3:
                    Fighter_StepMotionTo(fighter, 0xA4, 0);
                    if (Fighter_GetMotionRate(fighter) > 0.5f &&
                        (FighterPad_IsPressed(fighter, 2) || FighterPad_IsPressed(fighter, 1) ||
                         FighterPad_IsPressed(fighter, 0))) {
                        Fighter_SetNextMotion(fighter, MOTION_CANCEL);
                        Fighter_NoteCancelButton(fighter);
                        Fighter_AskSound(fighter, 0x1F);
                    }
                    break;
                case 0x19F:
                    Fighter_StepMotionTo(fighter, 0x1A0, 0);
                    break;
            }
            fighter->chargeRate = 1.0f;
            if (Fighter_IsBit(fighter, 4, 0x8000000)) {
                Fighter_SetNextMotion(fighter, 0xAC);
            }
            break;
        case 0xA4:
        case 0x1A0:
            Fighter_StepMotion(fighter, 0);
            if (Fighter_IsBit(fighter, 4, 0x8000000)) {
                Fighter_SetNextMotion(fighter, 0xAC);
            }
            break;
        case 0xAC:
            Fighter_StepMotion(fighter, 0);
            break;
        case MOTION_CANCEL:
            Fighter_StepMotion(fighter, 0);
            Fighter_SetBit(fighter, 5, 0x800, 1);
            break;
    }
    Fighter_Turn(fighter, 5, 12, QUARTER_PI, 0.5f);
    Fighter_SetDir(fighter, 2, 0.3f);
    Fighter_Move(fighter, 0.0f, GRAVITY);
    Fighter_Fall(fighter);
    Fighter_SetBit(fighter, 9, 0x200, 1);
}

/* States 0x73, 0x7E and 0x82: the state that follows, or -1. */
s32 FighterThrowReach_GetNext(Fighter *fighter) {
    if (Fighter_IsBit(fighter, 4, 2)) {
        switch (Fighter_GetState(fighter)) {
            case 0x7E:
                return (CharaInfo_GetFlags30(fighter) & 0x200) ? 0x85 : 0x7F;
            case 0x82:
                return 0x83;
        }
    }
    if (Fighter_IsBit(fighter, 2, 1)) {
        Fighter_AskBlend(fighter, 0.15f);
        if (Fighter_GetMotion(fighter) == MOTION_CANCEL && fighter->cancelButton >= 0) {
            s32 next = Fighter_GetAttackWish(fighter, 0x200);

            if (next != STATE_NONE) {
                return next;
            }
        }
        return Fighter_GetNextWish(fighter);
    }
    return STATE_NONE;
}

/* States 0x73, 0x7E and 0x82 end. */
void FighterThrowReach_End(Fighter *fighter) {
}

/* States 0x7F and 0x83: it has the other fighter and throws it (guess). Begins. */
void FighterThrow_Begin(Fighter *fighter) {
    s32 isSecond = Fighter_GetState(fighter) == 0x83;
    s32 rest;
    s32 isOff;

    Fighter_StartMotion(fighter, isSecond ? 0x1A1 : 0xA5);
    if (fighter->unkB55) {
        Fighter_SkipBlend(fighter);
    } else {
        Fighter_AskBlend(fighter, 0.3f);
        Fighter_SkipNodeBlend(fighter, 0x34);
    }
    Fighter_Say(fighter, 7);
    Fighter_SetBit(fighter, 0, 2, 1);
    Fighter_SetBit(fighter, 16, 0x20000, 1);
    fighter->throwNum++;
    fighter->hitDamageLeft = fighter->hitDamage = Melee_GetDamage(fighter);
    fighter->hitsLeft = CharaMotion_GetMark(fighter->chara, 0x200000000, 0, 2);
    fighter->hitDamageStep = fighter->hitDamage / (fighter->hitsLeft + 5);
    fighter->hitDamageBits = 0x4000;
    rest = fighter->hitDamageStep % 10;
    if (rest) {
        fighter->hitDamageStep = fighter->hitDamageStep - rest + 10;
    }
    isOff = Fighter_GetOtherFlags38(fighter) & 0x80;
    if (!isOff) {
        s32 ki = Melee_GetHealthSteal(fighter);
        s32 ki2 = Melee_GetKiSteal(fighter);

        if (ki > 0 || ki2 > 0) {
            s32 from = CharaMotion_GetMark(fighter->chara, 0x20000, 0, 0);
            s32 to = CharaMotion_GetMark(fighter->chara, 0x40000, 0, 1);
            s32 num = (to - from) / 2;

            if (num < 1) {
                num = 1;
            }
            fighter->healthStealLeft = fighter->healthSteal = ki;
            fighter->healthStealStep = ki / num + 1;
            fighter->kiStealLeft = fighter->kiSteal = ki2;
            fighter->kiStealStep = ki2 / num + 1;
            fighter->unk9F0 = from;
        }
    }
    if (!isSecond && !(Melee_GetFlags(fighter) & 0x8000)) {
        f32 dist = Side_GetHeight(fighter->side) * 0.5f;

        FighterView_StartFlightFromHere(fighter, gVecZeroPoint, gVecZeroPoint, gVecZeroPoint, STICK_X(fighter) > 0.0f ? HALF_PI : -HALF_PI, -0.3f,
                      dist, 3, 3, 60, 0x1E8);
    }
    if (fabsf(Melee_GetTurn(fighter)) < HALF_PI) {
        f32 radius = Stage_GetInnerRadius();
        f32 x = Fighter_GetBody(fighter)->pos[0];
        f32 z = Fighter_GetBody(fighter)->pos[2];

        if (sqrtf(x * x + z * z) > radius - 200.0f) {
            if (isSecond) {
                Fighter_Turn(fighter, 7, 12, 0.0f, 0.0f);
            } else {
                Fighter_Turn(fighter, 6, 12, 0.0f, 0.0f);
            }
        }
    }
}

/* States 0x7F and 0x83, each picture. */
void FighterThrow_Update(Fighter *fighter) {
    switch (Fighter_GetMotion(fighter)) {
        case 0xA5:
            Fighter_StepMotionTo(fighter, 0xA7, 1);
            Fighter_SetBit(fighter, 5, 0x20, 1);
            break;
        case 0x1A1:
            Fighter_StepMotionTo(fighter, 0x1A3, 1);
            Fighter_SetBit(fighter, 5, 0x20, 1);
            break;
        case 0xA7:
        case 0x1A3:
            Fighter_StepMotion(fighter, 0);
            break;
    }
    Fighter_Turn(fighter, 5, 12, 0.05f, 0.5f);
    Fighter_SetDir(fighter, 2, 0.3f);
    Fighter_Move(fighter, 0.0f, GRAVITY);
    Fighter_Fall(fighter);
    Fighter_SetBit(fighter, 13, 1, 1);
    Fighter_SetBit(fighter, 1, 0x40, 1);
    Fighter_SetBit(fighter, 3, 0x800, 1);
    Fighter_SetBit(fighter, 3, 0xE, 1);
    Fighter_SetBit(fighter, 1, 0x800000, 1);
}

/* States 0x7F and 0x83: the state that follows, or -1. */
s32 FighterThrow_GetNext(Fighter *fighter) {
    if (Fighter_IsBit(fighter, 2, 1)) {
        Fighter_SetBit(fighter, 5, 0x100, 1);
        Fighter_AskBlend(fighter, 0.15f);
        return Fighter_GetNextWish(fighter);
    }
    return STATE_NONE;
}

/* States 0x7F and 0x83 end. */
void FighterThrow_End(Fighter *fighter) {
    Fighter_SetBit(fighter, 2, 0x100, 1);
}

static inline u16 MotionKeys_IsTurn(MotionKeys *keys) {
    return keys->flags & 1;
}

/* States 0x80 and 0x84: it is thrown (guess). Begins; the turn that the motion starts with is taken off its own. */
void FighterThrown_Begin(Fighter *fighter) {
    u16 *motion;

    switch (Fighter_GetState(fighter)) {
        case 0x80:
            Fighter_StartMotion(fighter, 0xA6);
            break;
        case 0x84:
            Fighter_StartMotion(fighter, 0x1A2);
            break;
    }
    Fighter_SetBit(fighter, 0, 2, 1);
    if (fighter->unkB55) {
        Fighter_SkipBlend(fighter);
    } else {
        Fighter_AskBlend(fighter, 0.3f);
    }
    motion = ((ActChara *)fighter->chara)->unkBF8;
    if (motion != NULL && motion[3] != 0) {
        MotionKeys *keys = (MotionKeys *)((u32 *)motion + motion[3]);
        f32 yaw = 0.0f;

        s32 num = keys->num;

        if (num > 0) {
            VuVec quat;
            VuVec angles;
            u64 packed;

            if (MotionKeys_IsTurn(keys)) {
                u32 *data = keys->data;

                packed = data[0] + ((u64)data[1] << 32);
            } else {
                u32 *data = keys->data;

                packed = data[4] + ((u64)data[5] << 32);
            }
            Quat_Unpack64(quat, packed);
            Quat_ToEuler(angles, quat);
            yaw = angles[1];
        }
        Fighter_SetAngles(fighter, Angle_Wrap(Fighter_GetBody(fighter)->yaw - yaw), 0.0f);
    }
}

/* States 0x80 and 0x84, each picture. */
void FighterThrown_Update(Fighter *fighter) {
    Fighter_StepMotion(fighter, 1);
    Fighter_Turn(fighter, 8, 13, QUARTER_PI, 0.5f);
    Fighter_SetDir(fighter, 3, 0.3f);
    Fighter_Move(fighter, 9.259259f, GRAVITY);
    Fighter_Fall(fighter);
    Fighter_SetBit(fighter, 6, 2, 1);
    Fighter_SetBit(fighter, 6, 4, 1);
    Fighter_SetBit(fighter, 13, 1, 1);
    Fighter_SetBit(fighter, 1, 0x1000, 1);
    Fighter_SetBit(fighter, 1, 0x40, 1);
    Fighter_SetBit(fighter, 3, 0x800, 1);
    Fighter_SetBit(fighter, 3, 0xE, 1);
    Fighter_SetBit(fighter, 6, 8, 1);
    FighterFx_SetBits(fighter, 0x100000000000);
    Fighter_SetBit(fighter, 1, 0x800, 1);
    if (!Fighter_IsBit(fighter, 1, 0x200) && Fighter_WasBit(fighter, 1, 0x200)) {
        FighterThrown_TurnAway(fighter);
        fighter->stateFlags |= THROW_AWAY;
    }
    if (fighter->stateFlags & THROW_AWAY) {
        FighterBody *body = Fighter_GetBody(fighter);

        body->lean = -Fighter_GetBody(fighter)->pitch;
    }
}

/* States 0x80 and 0x84: the state that follows, or -1. */
s32 FighterThrown_GetNext(Fighter *fighter) {
    if (Fighter_IsBit(fighter, 2, 1)) {
        Fighter_AskBlend(fighter, 0.15f);
        Fighter_Say(fighter, 2);
        if (fighter->isHitBehind) {
            Fighter_SetBit(fighter, 2, 0x1000, 1);
        }
        return Fighter_GetReactState(fighter, fighter->throwReact);
    }
    return STATE_NONE;
}

/* States 0x80 and 0x84 end. */
void FighterThrown_End(Fighter *fighter) {
    Fighter_SetBit(fighter, 2, 0x100, 1);
    if (!(fighter->stateFlags & THROW_AWAY)) {
        FighterThrown_TurnAway(fighter);
    }
}

/* State 0x85: a throw in which it falls with the other fighter (guess), in place of 0x7F. Begins. */
void FighterDropThrow_Begin(Fighter *fighter) {
    Fighter_StartMotion(fighter, 0xA5);
    if (fighter->unkB55) {
        Fighter_SkipBlend(fighter);
    } else {
        Fighter_AskBlend(fighter, 0.3f);
        Fighter_SkipNodeBlend(fighter, 0x34);
    }
    Fighter_Say(fighter, 7);
    Fighter_SetBit(fighter, 0, 2, 1);
    Fighter_SetBit(fighter, 16, 0x20000, 1);
    fighter->throwNum++;
}

/* State 0x85, each picture. Three motions: it jumps, falls until it is near the ground, and lands. */
void FighterDropThrow_Update(Fighter *fighter) {
    s32 *time = &fighter->step;

    switch (Fighter_GetMotion(fighter)) {
        case 0xA5:
            if (Fighter_StepMotionTo(fighter, 0xA8, 1)) {
                Fighter_Shake(fighter, 0.8f, 0.3f);
            }
            if (Fighter_GetMotionRate(fighter) < 0.9f) {
                Fighter_StopFall(fighter);
            } else {
                Fighter_StepFall(fighter, 13.888888f, GRAVITY);
            }
            Fighter_SetBit(fighter, 5, 0x20, 1);
            break;
        case 0xA8: {
            s32 isOver = 0;

            Fighter_StepMotionLoop(fighter, 0);
            Fighter_StepFall(fighter, 13.888888f, GRAVITY);
            Fighter_SetBit(fighter, 5, 0x20, 1);
            Fighter_ShakeLarge(fighter, 0.7f, 0.1f);
            FighterFx_SetBits(fighter, 8);
            (*time)++;
            if (Fighter_GetLandTime(fighter) < 2.0f) {
                isOver = 1;
            }
            if (Fighter_IsBit(fighter, 0, 0x20)) {
                isOver = 1;
            }
            if (Fight_IsRingStage() && Fighter_IsBit(fighter, 0, 0x40)) {
                isOver = 1;
            }
            if (*time > 10) {
                if (*time > 90) {
                    isOver = 1;
                }
                if (CharaInfo_GetFlags30(fighter) & 0x400) {
                    f32 height;

                    if (Stage_GetWater(&height) &&
                        height - Fighter_GetBody(fighter)->pos[1] < Side_GetHeight(fighter->side) * 3.0f) {
                        isOver = 1;
                    }
                }
            }
            if (isOver) {
                Fighter_SetNextMotion(fighter, 0xA7);
                BODY_C4(Fighter_GetBody(fighter)) = 0.0f;
            }
            break;
        }
        case 0xA7:
            Fighter_StepMotion(fighter, 0);
            break;
    }
    Fighter_Turn(fighter, 5, 12, 0.05f, 0.5f);
    Fighter_SetDir(fighter, 2, 0.3f);
    Fighter_Move(fighter, 0.0f, GRAVITY);
    Fighter_SetBit(fighter, 13, 1, 1);
    Fighter_SetBit(fighter, 1, 0x40, 1);
    Fighter_SetBit(fighter, 3, 0x800, 1);
    Fighter_SetBit(fighter, 3, 0xE, 1);
}

/* State 0x85: the state that follows, or -1. */
s32 FighterDropThrow_GetNext(Fighter *fighter) {
    if (Fighter_IsBit(fighter, 2, 1)) {
        Fighter_AskBlend(fighter, 0.15f);
        return Fighter_GetNextWish(fighter);
    }
    return STATE_NONE;
}

/* State 0x85 ends. */
void FighterDropThrow_End(Fighter *fighter) {
}
