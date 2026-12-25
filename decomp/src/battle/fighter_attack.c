
#include "common.h"
#include "battle/battle_work.h"
#include "battle/chara.h"
#include "battle/fighter.h"
#include "sys/vu0.h"

/*
 * What a fighter does in the states 0x50 to 0x65, 0x76 to 0x78 and 0x7B to 0x7D: attacks from near, most of them in
 * three motions (it draws back, holds, hits), and attacks in flight. The table gFighterStates has four functions for each
 * state: begin, each picture, choose the state that follows (or -1), end.
 */

#define PI 3.1415926f
#define TWO_PI 6.2831853f
#define QUARTER_PI 0.78539816f

#define GRAVITY 0.9259259f /* added to the speed in each picture */
#define STATE_NONE -1
#define CHARGE_SPEED 0.4629629f

/* The motion of a charge that another button ends. */
#define MOTION_CANCEL 0x39

#define KICK_NUM 5

extern VuVec gVecZeroPoint; /* 0, 0, 0, 1 */

f32 fabsf(f32 x); /* built in */

void Fighter_StartMotion(Fighter *fighter, s32 motion); /* starts a motion */
void Fighter_SetNextMotion(Fighter *fighter, s32 motion);
void Fighter_AskBlend(Fighter *fighter, f32 arg1);
s32 Fighter_StepMotion(Fighter *fighter, s32 flags);
u8 Fighter_StepMotionTo(Fighter *fighter, s32 next, s32 flags);
s32 Fighter_IsMotionAtRate(Fighter *fighter, f32 rate);
s32 Fighter_IsMotionOver(Fighter *fighter, s32 motion);
s32 Fighter_IsMotionNew(Fighter *fighter); /* the motion has just begun (guess) */
f32 Fighter_GetMotionFrame(Fighter *fighter); /* the picture of the motion */
f32 Fighter_GetMotionRate(Fighter *fighter); /* the same as a part of its length */
f32 Fighter_GetMotionLength(Fighter *fighter); /* its length (guess) */
void func_001FA380(Fighter *fighter, f32 speed);
void FighterView_StartFlight(Fighter *fighter, f32 *from, f32 *fromWay, f32 *look, f32 *lookWay, f32 *aim, f32 *aimWay,
                   s32 fromNode, s32 fromNodeEnd, s32 aimNode, s32 aimNodeEnd, f32 yaw, f32 yawWay, f32 pitch,
                   f32 pitchWay, f32 dist, f32 distWay, s32 time, s32 flags); /* moves the camera */
void FighterView_EndFlight(Fighter *fighter);
s32 Fighter_TakeKi(Fighter *fighter, s32 value, s32 isForced); /* takes ki away */
void FighterFx_SetBits(Fighter *fighter, u64 bits);
s32 FighterPad_IsPressed(Fighter *fighter, s32 button); /* just pressed (guess) */
s32 FighterPad_IsHeld(Fighter *fighter, s32 button); /* held (guess) */
f32 Side_GetHeight(s32 side);                     /* the height of the fighter */
u32 *Side_GetShotFile(s32 side, s32 idx);
void Fighter_AskSound(Fighter *fighter, s32 num); /* a sound */
f32 Fighter_GetOtherYaw(Fighter *fighter);           /* the angle to the other fighter */
s32 Fighter_GetOtherState(Fighter *fighter);           /* what the other fighter does */
f32 Angle_Wrap(f32 angle);                  /* brings it between -pi and pi */
void Fighter_ShakeLarge(Fighter *fighter, f32 power, f32 time);
void Fighter_Say(Fighter *fighter, s32 num);
void Fighter_Turn(Fighter *fighter, s32 yawKind, s32 pitchKind, f32 max, f32 rate); /* turns it */
void Fighter_TurnAround(Fighter *fighter, f32 speed, f32 yawStep, f32 pitchStep, f32 yawMax, f32 pitchMax,
                   f32 turnMax, f32 turnRate, s32 hasPitch); /* turns it to where the other one will be */
void Fighter_SetAngles(Fighter *fighter, f32 yaw, f32 pitch);
void Fighter_SetDir(Fighter *fighter, s32 kind, f32 rate);
void Fighter_Move(Fighter *fighter, f32 to, f32 step);
void Fighter_Fall(Fighter *fighter);
void Fighter_FallFree(Fighter *fighter);
void Fighter_StopFall(Fighter *fighter);
s32 Fighter_GetOldState(Fighter *fighter);             /* the state before this one */
s32 Fighter_GetNextState(Fighter *fighter);             /* the state that is asked for, or -1 */
void Fighter_AskState(Fighter *fighter, s32 state); /* asks for a state */
s32 Fighter_IsOnSomething(Fighter *fighter);             /* whether it stands on something */
void Melee_FaceOther(Fighter *fighter);            /* turns to the other fighter once */
void Fighter_NoteCancelButton(Fighter *fighter);            /* keeps which button is pressed */
void Fighter_SetChargeSpeed(Fighter *fighter);            /* sets the speed of a charge */
s32 Fighter_GetNextWish(Fighter *fighter);             /* what it does without a wish (guess) */
s32 Fighter_GetAttackWish(Fighter *fighter, s32 mask);
s32 Fighter_GetBlastState(Fighter *fighter, s32 idx, s32 arg2); /* the state for one of its blasts (guess) */
s32 Melee_GetVoice(Fighter *fighter);
s32 CharaInfo_GetFlags34(Fighter *fighter); /* bits of what the character can do (guess) */
s32 CharaInfo_GetRushBlast(Fighter *fighter);
f32 Move_GetSpeed(Fighter *fighter, s32 idx); /* a speed */
f32 Move_GetLeapAngle(Fighter *fighter);          /* an angle */
s32 Move_GetKi(Fighter *fighter, s32 idx); /* ki in each picture (guess) */
f32 Move_GetTurn(Fighter *fighter, s32 idx); /* an angle in each picture (guess) */
f32 Move_GetAngle(Fighter *fighter, s32 idx); /* an angle */
s32 CharaMotion_GetMark(Chara *chara, s32 mark, s32 arg2, s32 arg3);

/* States 0x50 to 0x55: a charged attack with its own view. Begins one of the six. */
void FighterBigSmash_Begin(Fighter *fighter) {
    s32 motion = 0;
    f32 yaw;
    f32 yawWay = 0.0f;
    f32 pitch = 0.0f;
    f32 pitchWay = 0.0f;
    f32 dist = Side_GetHeight(fighter->side) * 0.8f;
    f32 distWay = -dist * 0.2f;
    f32 time;

    switch (Fighter_GetState(fighter)) {
        case 0x50:
            motion = 0x62;
            yawWay = 1.1f;
            break;
        case 0x51:
            motion = 0x65;
            yawWay = -1.1f;
            break;
        case 0x52:
            motion = 0x5C;
            pitchWay = 1.1f;
            break;
        case 0x53:
            motion = 0x5F;
            pitchWay = -1.1f;
            break;
        case 0x54:
            motion = 0x56;
            distWay = -dist * 0.8f;
            break;
        case 0x55:
            motion = 0x59;
            distWay = -dist * 0.8f;
            break;
    }
    Fighter_StartMotion(fighter, motion);
    Melee_FaceOther(fighter);
    if (Fighter_IsBit(fighter, 0, 1)) {
        Fighter_Turn(fighter, 1, 12, TWO_PI, 1.0f);
    }
    Fighter_AskSound(fighter, 0x2E);
    Fighter_AskSound(fighter, 0x17);
    Fighter_AskSound(fighter, 0x26);
    Fighter_Say(fighter, Melee_GetVoice(fighter));
    yaw = Angle_Wrap(Fighter_GetBody(fighter)->yaw + PI);
    yaw = Angle_Wrap(yaw - yawWay);
    time = Fighter_GetMotionLength(fighter) * 0.5f + 15.0f;
    FighterView_StartFlight(fighter, gVecZeroPoint, gVecZeroPoint, gVecZeroPoint, gVecZeroPoint, gVecZeroPoint, gVecZeroPoint, 17, 17, 17, 17,
                  yaw, yawWay, pitch - pitchWay, pitchWay, dist - distWay, distWay, time, 0xC7);
}

/* States 0x50 to 0x55, each picture. Each has three motions: it draws back, holds, hits. */
void FighterBigSmash_Update(Fighter *fighter) {
    f32 speed = CHARGE_SPEED;
    f32 frame;

    switch (Fighter_GetMotion(fighter)) {
        case 0x56:
        case 0x59:
        case 0x5C:
        case 0x5F:
        case 0x62:
        case 0x65:
            Fighter_StepMotionTo(fighter, Fighter_GetMotion(fighter) + 1, 0);
            Fighter_SetBit(fighter, 9, 0x10000, 1);
            Fighter_SetBit(fighter, 9, 4, 1);
            break;
        case 0x57:
        case 0x5A:
        case 0x5D:
        case 0x60:
        case 0x63:
        case 0x66:
            if (Fighter_StepMotionTo(fighter, Fighter_GetMotion(fighter) + 1, 0)) {
                Fighter_ShakeLarge(fighter, 1.0f, 0.3f);
            }
            fighter->chargeRate = Fighter_GetMotionRate(fighter);
            FighterFx_SetBits(fighter, 0x40000);
            Fighter_SetBit(fighter, 9, 0x10000, 1);
            Fighter_SetBit(fighter, 9, 4, 1);
            break;
        case 0x58:
        case 0x5B:
        case 0x5E:
        case 0x61:
        case 0x64:
        case 0x67:
            Fighter_StepMotion(fighter, 0);
            if (Fighter_IsMotionNew(fighter)) {
                FighterView_EndFlight(fighter);
            }
            speed = 0.0f;
            frame = Fighter_GetMotionFrame(fighter) - 15.0f;
            if (frame < CharaMotion_GetMark(fighter->chara, 2, 0, 1)) {
                FighterFx_SetBits(fighter, 0x40000);
            }
            break;
    }
    if (!Fighter_IsBit(fighter, 5, 4)) {
        speed = 0.0f;
    }
    Fighter_Turn(fighter, 5, 12, QUARTER_PI, 0.5f);
    Fighter_SetDir(fighter, 2, 0.3f);
    Fighter_Move(fighter, speed, GRAVITY);
    Fighter_Fall(fighter);
    Fighter_SetBit(fighter, 9, 0x200, 1);
    Fighter_SetBit(fighter, 15, 0x40, 1);
    if (Fighter_IsBit(fighter, 0, 0x100)) {
        Fighter_SetBit(fighter, 0, 2, 1);
    }
}

/* States 0x50 to 0x55: the state that follows, or -1. */
s32 FighterBigSmash_GetNext(Fighter *fighter) {
    switch (Fighter_GetMotion(fighter)) {
        case 0x58:
        case 0x5B:
        case 0x5E:
        case 0x61:
        case 0x64:
        case 0x67:
            if (Fighter_IsBit(fighter, 4, 2) && Fighter_GetOtherState(fighter) == 0x99) {
                if ((CharaInfo_GetFlags34(fighter) & 0x80) && FighterPad_IsPressed(fighter, 3)) {
                    Fighter_AskState(fighter, 0x10);
                }
                if (!FighterPad_IsHeld(fighter, 7)) {
                    FighterPad_IsPressed(fighter, 2);
                    if ((CharaInfo_GetFlags34(fighter) & 0x10) && FighterPad_IsPressed(fighter, 1)) {
                        Fighter_AskState(fighter, 0x70);
                    }
                }
                if (Fighter_IsMotionAtRate(fighter, 0.6f)) {
                    switch (Fighter_GetNextState(fighter)) {
                        case 0x10:
                        case 0x70:
                        case 0x8D:
                            Fighter_AskBlend(fighter, 0.15f);
                            return Fighter_GetNextState(fighter);
                    }
                }
            }
            if (Fighter_IsBit(fighter, 2, 1)) {
                Fighter_AskBlend(fighter, 0.15f);
                return Fighter_GetNextWish(fighter);
            }
            break;
    }
    return STATE_NONE;
}

/* States 0x50 to 0x55 end: counts what follows. */
void FighterBigSmash_End(Fighter *fighter, s32 next) {
    switch (next) {
        case 0x10:
            fighter->longDashNum++;
            break;
        case 0x70:
            fighter->vanishNum++;
            break;
    }
}

/* State 0x56: a charged attack; after the state 0x1B it is already drawn back. */
void FighterLiftSmash_Begin(Fighter *fighter) {
    if (Fighter_GetOldState(fighter) == 0x1B) {
        Fighter_StartMotion(fighter, 0x4E);
    } else {
        Fighter_StartMotion(fighter, 0x4D);
    }
    Melee_FaceOther(fighter);
    Fighter_AskSound(fighter, 0x2E);
    fighter->unk147C[8]++;
}

/* State 0x56, each picture. */
void FighterLiftSmash_Update(Fighter *fighter) {
    f32 speed = CHARGE_SPEED;
    f32 frame;

    switch (Fighter_GetMotion(fighter)) {
        case 0x4D:
            Fighter_SetChargeSpeed(fighter);
            Fighter_StepMotionTo(fighter, 0x4E, 0);
            break;
        case 0x4E:
            Fighter_SetChargeSpeed(fighter);
            if (Fighter_StepMotionTo(fighter, 0x4F, 0)) {
                Fighter_ShakeLarge(fighter, 1.0f, 0.3f);
            } else {
                if (!FighterPad_IsHeld(fighter, 1)) {
                    Fighter_SetNextMotion(fighter, 0x4F);
                }
                if (FighterPad_IsPressed(fighter, 3) || FighterPad_IsPressed(fighter, 2) || FighterPad_IsPressed(fighter, 0)) {
                    Fighter_SetNextMotion(fighter, MOTION_CANCEL);
                    Fighter_NoteCancelButton(fighter);
                    Fighter_AskSound(fighter, 0x1F);
                    fighter->unk147C[9]++;
                }
            }
            fighter->chargeRate = Fighter_GetMotionRate(fighter);
            FighterFx_SetBits(fighter, 0x40000);
            break;
        case 0x4F:
            Fighter_StepMotion(fighter, 0);
            if (Fighter_IsMotionNew(fighter)) {
                Fighter_Say(fighter, Melee_GetVoice(fighter));
            }
            speed = 0.0f;
            frame = Fighter_GetMotionFrame(fighter) - 15.0f;
            if (frame < CharaMotion_GetMark(fighter->chara, 2, 0, 1)) {
                FighterFx_SetBits(fighter, 0x40000);
            }
            break;
        case MOTION_CANCEL:
            Fighter_StepMotion(fighter, 0);
            speed = 0.0f;
            Fighter_SetBit(fighter, 5, 0x800, 1);
            break;
    }
    if (!Fighter_IsBit(fighter, 5, 4)) {
        speed = 0.0f;
    }
    Fighter_Turn(fighter, 5, 12, QUARTER_PI, 0.5f);
    Fighter_SetDir(fighter, 2, 0.3f);
    Fighter_Move(fighter, speed, GRAVITY);
    Fighter_Fall(fighter);
    Fighter_SetBit(fighter, 9, 0x200, 1);
    Fighter_SetBit(fighter, 15, 0x40, 1);
    if (Fighter_IsBit(fighter, 0, 0x100)) {
        Fighter_SetBit(fighter, 0, 2, 1);
    }
}

/* State 0x56: the state that follows, or -1. */
s32 FighterLiftSmash_GetNext(Fighter *fighter) {
    if (Fighter_IsBit(fighter, 4, 2)) {
        f32 rate = Fighter_GetMotionRate(fighter);

        if (Fighter_GetOtherState(fighter) == 0x95 && FighterPad_IsPressed(fighter, 3)) {
            Fighter_AskState(fighter, 0xB);
        }
        if (rate > 0.5f && rate < 0.8f && Fighter_GetNextState(fighter) != STATE_NONE) {
            return Fighter_GetNextState(fighter);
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

/* State 0x56 ends. */
void FighterLiftSmash_End(Fighter *fighter) {
}

/* States 0x57 and 0x58: another charged attack. */
void FighterGroundSmash_Begin(Fighter *fighter) {
    if (Fighter_GetOldState(fighter) == 0x1B) {
        Fighter_StartMotion(fighter, 0x51);
    } else {
        Fighter_StartMotion(fighter, 0x50);
    }
    Fighter_AskSound(fighter, 0x2E);
    fighter->unk147C[8]++;
}

/* States 0x57 and 0x58, each picture. */
void FighterGroundSmash_Update(Fighter *fighter) {
    f32 speed = CHARGE_SPEED;
    f32 frame;

    switch (Fighter_GetMotion(fighter)) {
        case 0x50:
            Fighter_SetChargeSpeed(fighter);
            Fighter_StepMotionTo(fighter, 0x51, 0);
            break;
        case 0x51:
            Fighter_SetChargeSpeed(fighter);
            if (Fighter_StepMotionTo(fighter, 0x52, 0)) {
                Fighter_ShakeLarge(fighter, 1.0f, 0.3f);
            } else {
                if (!FighterPad_IsHeld(fighter, 1)) {
                    Fighter_SetNextMotion(fighter, 0x52);
                }
                if (FighterPad_IsPressed(fighter, 3) || FighterPad_IsPressed(fighter, 2) || FighterPad_IsPressed(fighter, 0)) {
                    Fighter_SetNextMotion(fighter, MOTION_CANCEL);
                    Fighter_NoteCancelButton(fighter);
                    Fighter_AskSound(fighter, 0x1F);
                    fighter->unk147C[9]++;
                }
            }
            fighter->chargeRate = Fighter_GetMotionRate(fighter);
            FighterFx_SetBits(fighter, 0x40000);
            break;
        case 0x52:
            Fighter_StepMotion(fighter, 0);
            if (Fighter_IsMotionNew(fighter)) {
                Fighter_Say(fighter, Melee_GetVoice(fighter));
            }
            speed = 0.0f;
            frame = Fighter_GetMotionFrame(fighter) - 15.0f;
            if (frame < CharaMotion_GetMark(fighter->chara, 2, 0, 1)) {
                FighterFx_SetBits(fighter, 0x40000);
            }
            break;
        case MOTION_CANCEL:
            Fighter_StepMotion(fighter, 0);
            speed = 0.0f;
            Fighter_SetBit(fighter, 5, 0x800, 1);
            break;
    }
    if (!Fighter_IsBit(fighter, 5, 4)) {
        speed = 0.0f;
    }
    Fighter_Turn(fighter, 5, 12, QUARTER_PI, 0.5f);
    Fighter_SetDir(fighter, 2, 0.3f);
    Fighter_Move(fighter, speed, GRAVITY);
    Fighter_Fall(fighter);
    Fighter_SetBit(fighter, 9, 0x200, 1);
    Fighter_SetBit(fighter, 15, 0x40, 1);
    if (Fighter_IsBit(fighter, 0, 0x100)) {
        Fighter_SetBit(fighter, 0, 2, 1);
    }
}

/* States 0x57 and 0x58: the state that follows, or -1. */
s32 FighterGroundSmash_GetNext(Fighter *fighter) {
    if (Fighter_IsBit(fighter, 4, 2)) {
        if (Fighter_GetOtherState(fighter) == 0x96) {
            if ((CharaInfo_GetFlags34(fighter) & 0x2000) && FighterPad_IsPressed(fighter, 1) && !FighterPad_IsHeld(fighter, 8)) {
                Fighter_AskState(fighter, 0x78);
            }
            if (FighterPad_IsPressed(fighter, 0)) {
                Fighter_AskState(fighter, 0x49);
            }
        }
        if (Fighter_GetMotionRate(fighter) > 0.5f && Fighter_GetNextState(fighter) != STATE_NONE) {
            return Fighter_GetNextState(fighter);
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

/* States 0x57 and 0x58 end. */
void FighterGroundSmash_End(Fighter *fighter) {
}

/* State 0x59: five kicks in a row (guess), one each time. */
void FighterAirCombo_Begin(Fighter *fighter) {
    s32 motion = 0x48;

    if (Fighter_GetOldState(fighter) != 0x59) {
        fighter->rowNum = 0;
    }
    if (fighter->rowNum < 0) {
        fighter->rowNum = 0;
    }
    if (fighter->rowNum >= KICK_NUM) {
        fighter->rowNum = KICK_NUM - 1;
    }
    switch (fighter->rowNum) {
        case 0:
            motion = 0x48;
            break;
        case 1:
            motion = 0x49;
            break;
        case 2:
            motion = 0x4A;
            break;
        case 3:
            motion = 0x4B;
            break;
        case 4:
            motion = 0x4C;
            break;
    }
    Fighter_StartMotion(fighter, motion);
    fighter->rowNum++;
    Melee_FaceOther(fighter);
    fighter->unk1454++;
}

/* State 0x59, each picture. */
void FighterAirCombo_Update(Fighter *fighter) {
    switch (Fighter_GetMotion(fighter)) {
        case 0x48:
        case 0x49:
        case 0x4A:
        case 0x4B:
            func_001FA380(fighter, 2.0f);
            if (Fighter_GetNextState(fighter) == STATE_NONE) {
                if (Fighter_StepMotionTo(fighter, Fighter_IsBit(fighter, 0, 2) ? 0x32 : 0, 0)) {
                    Fighter_AskBlend(fighter, 0.3f);
                }
            } else {
                Fighter_StepMotion(fighter, 0);
            }
            break;
        case 0x4C:
            Fighter_StepMotion(fighter, 0);
            break;
        case 0:
        case 0x32:
            Fighter_StepMotion(fighter, 1);
            break;
    }
    Fighter_Turn(fighter, 5, 12, QUARTER_PI, 0.5f);
    Fighter_SetDir(fighter, 2, 0.3f);
    Fighter_Move(fighter, 0.0f, GRAVITY);
    Fighter_Fall(fighter);
    Fighter_SetBit(fighter, 9, 0x200, 1);
    Fighter_SetBit(fighter, 1, 0x800000, 1);
    if (Fighter_IsBit(fighter, 0, 0x100)) {
        Fighter_SetBit(fighter, 0, 2, 1);
    }
}

/* State 0x59: the state that follows, or -1. */
s32 FighterAirCombo_GetNext(Fighter *fighter) {
    if (FighterPad_IsPressed(fighter, 0)) {
        Fighter_AskState(fighter, 0x59);
    }
    if (FighterPad_IsPressed(fighter, 1)) {
        Fighter_AskState(fighter, 0x5A);
    }
    switch (Fighter_GetMotion(fighter)) {
        default:
            if (Fighter_IsBit(fighter, 2, 1) && Fighter_GetNextState(fighter) != STATE_NONE) {
                Fighter_AskBlend(fighter, 0.1f);
                return Fighter_GetNextState(fighter);
            }
            break;
        case 0x4C:
            if (Fighter_IsBit(fighter, 2, 1)) {
                Fighter_AskBlend(fighter, 0.15f);
                return Fighter_GetNextWish(fighter);
            }
            break;
        case 0:
        case 0x32:
            if (Fighter_GetNextState(fighter) != STATE_NONE) {
                Fighter_AskBlend(fighter, 0.1f);
                return Fighter_GetNextState(fighter);
            }
            if (!Fighter_IsBit(fighter, 2, 0x200)) {
                Fighter_AskBlend(fighter, 0.15f);
                return Fighter_GetNextWish(fighter);
            }
            break;
    }
    return STATE_NONE;
}

/* State 0x59 ends. */
void FighterAirCombo_End(Fighter *fighter) {
}

/* State 0x5A: the attack that ends the row (guess). */
void FighterAirFinish_Begin(Fighter *fighter) {
    Fighter_StartMotion(fighter, 0x5F);
    Melee_FaceOther(fighter);
    fighter->unk1454++;
}

/* State 0x5A, each picture. */
void FighterAirFinish_Update(Fighter *fighter) {
    switch (Fighter_GetMotion(fighter)) {
        case 0x5F:
            Fighter_StepMotionTo(fighter, 0x61, 0);
            break;
        case 0x61:
            Fighter_StepMotion(fighter, 0);
            if (Fighter_IsMotionNew(fighter)) {
                Fighter_Say(fighter, Melee_GetVoice(fighter));
            }
            break;
    }
    Fighter_Turn(fighter, 5, 12, QUARTER_PI, 0.5f);
    Fighter_SetDir(fighter, 2, 0.3f);
    Fighter_Move(fighter, 0.0f, GRAVITY);
    Fighter_Fall(fighter);
    Fighter_SetBit(fighter, 9, 0x200, 1);
    Fighter_SetBit(fighter, 1, 0x800000, 1);
    if (Fighter_IsBit(fighter, 0, 0x100)) {
        Fighter_SetBit(fighter, 0, 2, 1);
    }
}

/* State 0x5A: the state that follows, or -1. */
s32 FighterAirFinish_GetNext(Fighter *fighter) {
    if (Fighter_IsMotionOver(fighter, 0x61)) {
        Fighter_AskBlend(fighter, 0.15f);
        return Fighter_GetNextWish(fighter);
    }
    return STATE_NONE;
}

/* State 0x5A ends. */
void FighterAirFinish_End(Fighter *fighter) {
}

/* States 0x5B to 0x5D, 0x76, 0x77, 0x7B to 0x7D: hits without a charge, in a row or on their own. */
void FighterQuickSmash_Begin(Fighter *fighter) {
    s32 motion = 0x5F;

    switch (Fighter_GetState(fighter)) {
        case 0x5B:
            motion = 0x5F;
            break;
        case 0x5C:
            motion = 0x5C;
            break;
        case 0x76:
            motion = 0x5E;
            break;
        case 0x77:
            motion = 0x61;
            break;
        case 0x7B:
            motion = 0x65;
            break;
        case 0x7C:
            motion = 0x62;
            break;
        case 0x5D:
        case 0x7D:
            motion = 0x59;
            break;
    }
    Fighter_StartMotion(fighter, motion);
    Melee_FaceOther(fighter);
    Fighter_GetBody(fighter)->speed = 7.4074065f;
}

/* The same states, each picture. */
void FighterQuickSmash_Update(Fighter *fighter) {
    s32 isFirst = 0;

    switch (Fighter_GetMotion(fighter)) {
        case 0x56:
        case 0x59:
        case 0x5C:
        case 0x5F:
        case 0x62:
        case 0x65:
            isFirst = 1;
            Fighter_StepMotionTo(fighter, Fighter_GetMotion(fighter) + 2, 0);
            break;
        case 0x58:
        case 0x5B:
        case 0x5E:
        case 0x61:
        case 0x64:
        case 0x67:
            Fighter_StepMotion(fighter, 0);
            if (Fighter_IsMotionNew(fighter)) {
                Fighter_Say(fighter, Melee_GetVoice(fighter));
            }
            break;
    }
    if (isFirst) {
        Fighter_Turn(fighter, 1, 12, QUARTER_PI, 0.5f);
    } else {
        Fighter_Turn(fighter, 5, 12, QUARTER_PI, 0.5f);
    }
    Fighter_SetDir(fighter, 2, 0.3f);
    Fighter_Move(fighter, 0.0f, GRAVITY);
    Fighter_Fall(fighter);
    Fighter_SetBit(fighter, 9, 0x200, 1);
    if (Fighter_IsBit(fighter, 0, 0x100)) {
        Fighter_SetBit(fighter, 0, 2, 1);
    }
}

/* The same states: the state that follows, or -1. */
s32 FighterQuickSmash_GetNext(Fighter *fighter) {
    switch (Fighter_GetState(fighter)) {
        case 0x5D:
            if (Fighter_IsBit(fighter, 0, 0x800) && Fighter_GetOtherState(fighter) == 0x99 && FighterPad_IsHeld(fighter, 7) &&
                FighterPad_IsPressed(fighter, 1) && !Fighter_GetGauge(fighter)->isBodyChanged) {
                s32 idx = -1;

                switch (CharaInfo_GetRushBlast(fighter)) {
                    case 1:
                        idx = 2;
                        break;
                    case 2:
                        idx = 3;
                        break;
                }
                if (idx >= 0 && Side_GetShotFile(fighter->side, idx)) {
                    s32 next = Fighter_GetBlastState(fighter, idx, 1);

                    if (next != STATE_NONE) {
                        Fighter_AskBlend(fighter, 0.15f);
                        Fighter_SetBit(fighter, 7, 0x20000, 1);
                        return next;
                    }
                }
            }
            break;
        case 0x76:
            if (Fighter_IsBit(fighter, 4, 2)) {
                if (FighterPad_IsPressed(fighter, 0)) {
                    Fighter_AskState(fighter, 0x77);
                }
                if (Fighter_GetMotionRate(fighter) > 0.4f && Fighter_GetMotionRate(fighter) < 0.7f &&
                    Fighter_GetNextState(fighter) != STATE_NONE) {
                    Fighter_AskBlend(fighter, 0.1f);
                    return Fighter_GetNextState(fighter);
                }
            }
            break;
        case 0x7B:
            if (Fighter_IsBit(fighter, 4, 2)) {
                if (FighterPad_IsPressed(fighter, 1)) {
                    Fighter_AskState(fighter, 0x7C);
                }
                if (Fighter_GetMotionRate(fighter) > 0.4f && Fighter_GetNextState(fighter) != STATE_NONE) {
                    Fighter_AskBlend(fighter, 0.15f);
                    return Fighter_GetNextState(fighter);
                }
            }
            break;
        case 0x7C:
            if (Fighter_IsBit(fighter, 4, 2)) {
                if (FighterPad_IsPressed(fighter, 0)) {
                    Fighter_AskState(fighter, 0x7D);
                }
                if (Fighter_GetMotionRate(fighter) > 0.4f && Fighter_GetNextState(fighter) != STATE_NONE) {
                    Fighter_AskBlend(fighter, 0.15f);
                    return Fighter_GetNextState(fighter);
                }
            }
            break;
    }
    if (Fighter_IsBit(fighter, 2, 1)) {
        Fighter_AskBlend(fighter, 0.15f);
        if (Fighter_GetState(fighter) == 0x5D) {
            Fighter_GetGauge(fighter)->maxPower = 0;
            *(s32 *)&fighter->unkA30[0][1] = 60;
        }
        return Fighter_GetNextWish(fighter);
    }
    return STATE_NONE;
}

/* The same states end. */
void FighterQuickSmash_End(Fighter *fighter) {
}

/* State 0x78: a hit after the states 0x57 and 0x58. */
void FighterGroundFollow_Begin(Fighter *fighter) {
    Fighter_StartMotion(fighter, 0x53);
    Melee_FaceOther(fighter);
    Fighter_GetBody(fighter)->speed = 4.6296296f;
}

/* State 0x78, each picture. */
void FighterGroundFollow_Update(Fighter *fighter) {
    switch (Fighter_GetMotion(fighter)) {
        case 0x53:
            Fighter_StepMotionTo(fighter, 0x55, 0);
            break;
        case 0x55:
            Fighter_StepMotion(fighter, 0);
            if (Fighter_IsMotionNew(fighter)) {
                Fighter_Say(fighter, Melee_GetVoice(fighter));
            }
            break;
    }
    Fighter_Turn(fighter, 5, 12, QUARTER_PI, 0.5f);
    Fighter_SetDir(fighter, 2, 0.3f);
    Fighter_Move(fighter, 0.0f, GRAVITY);
    Fighter_Fall(fighter);
    Fighter_SetBit(fighter, 9, 0x200, 1);
    if (Fighter_IsBit(fighter, 0, 0x100)) {
        Fighter_SetBit(fighter, 0, 2, 1);
    }
}

/* State 0x78: the state that follows, or -1. */
s32 FighterGroundFollow_GetNext(Fighter *fighter) {
    if ((CharaInfo_GetFlags34(fighter) & 0x2000) && Fighter_IsBit(fighter, 4, 2)) {
        if (FighterPad_IsPressed(fighter, 1)) {
            Fighter_AskState(fighter, 0x79);
        }
        if (Fighter_IsMotionAtRate(fighter, 0.4f) && Fighter_GetNextState(fighter) != STATE_NONE) {
            return Fighter_GetNextState(fighter);
        }
    }
    if (Fighter_IsBit(fighter, 2, 1)) {
        Fighter_AskBlend(fighter, 0.15f);
        return Fighter_GetNextWish(fighter);
    }
    return STATE_NONE;
}

/* State 0x78 ends. */
void FighterGroundFollow_End(Fighter *fighter) {
}

/* States 0x5E to 0x62: an attack in flight that is charged and takes ki. Begins one of the five. */
void FighterLongDashSmash_Begin(Fighter *fighter) {
    s32 motion = 0x68;

    switch (Fighter_GetState(fighter)) {
        case 0x5E:
            motion = 0x71;
            break;
        case 0x5F:
            motion = 0x74;
            break;
        case 0x60:
            motion = 0x6B;
            break;
        case 0x61:
            motion = 0x6E;
            break;
        case 0x62:
            motion = 0x68;
            break;
    }
    Fighter_StartMotion(fighter, motion);
    Fighter_SetBit(fighter, 0, 2, 1);
    Fighter_AskSound(fighter, 0x2E);
}

/* States 0x5E to 0x62, each picture. Each has three motions: it draws back, flies, hits. */
void FighterLongDashSmash_Update(Fighter *fighter) {
    s32 isAimed = 1;
    f32 speed = Move_GetSpeed(fighter, 6);
    f32 flight = speed;
    s32 cost = Move_GetKi(fighter, 0) * 2;
    f32 step = 10000.0f;
    f32 frame;

    switch (Fighter_GetMotion(fighter)) {
        case 0x68:
        case 0x6B:
        case 0x6E:
        case 0x71:
        case 0x74:
            Fighter_StepMotionTo(fighter, Fighter_GetMotion(fighter) + 1, 0);
            FighterFx_SetBits(fighter, 8);
            FighterFx_SetBits(fighter, 0x400);
            Fighter_ShakeLarge(fighter, 0.7f, 0.1f);
            Fighter_TakeKi(fighter, cost, 0);
            Fighter_SetBit(fighter, 7, 0x80000, 1);
            break;
        case 0x69:
        case 0x6C:
        case 0x6F:
        case 0x72:
        case 0x75:
            if (Fighter_StepMotionTo(fighter, Fighter_GetMotion(fighter) + 1, 0)) {
                Fighter_ShakeLarge(fighter, 1.0f, 0.3f);
            } else if (!FighterPad_IsHeld(fighter, 0)) {
                Fighter_SetNextMotion(fighter, Fighter_GetMotion(fighter) + 1);
            } else if (!Fighter_IsBit(fighter, 0, 1)) {
                Fighter_SetNextMotion(fighter, Fighter_GetMotion(fighter) + 1);
            }
            fighter->chargeRate = Fighter_GetMotionRate(fighter);
            FighterFx_SetBits(fighter, 0x40000);
            FighterFx_SetBits(fighter, 8);
            FighterFx_SetBits(fighter, 0x400);
            Fighter_ShakeLarge(fighter, 0.7f, 0.1f);
            Fighter_TakeKi(fighter, cost, 0);
            Fighter_SetBit(fighter, 7, 0x80000, 1);
            break;
        case 0x6A:
        case 0x6D:
        case 0x70:
        case 0x73:
        case 0x76:
            Fighter_StepMotion(fighter, 0);
            func_001FA380(fighter, 2.0f);
            if (Fighter_IsBit(fighter, 4, 2)) {
                speed = 0.0f;
                Fighter_GetBody(fighter)->speed = speed;
            }
            if (Fighter_IsBit(fighter, 4, 0xC)) {
                speed = 0.0f;
                isAimed = 0;
                step = GRAVITY;
                if (Fighter_IsOnSomething(fighter)) {
                    Fighter_GetBody(fighter)->speed = speed;
                }
            }
            frame = Fighter_GetMotionFrame(fighter) - 15.0f;
            if (frame < CharaMotion_GetMark(fighter->chara, 2, 0, 1)) {
                FighterFx_SetBits(fighter, 0x40000);
            }
            break;
    }
    if (Fighter_IsBit(fighter, 0, 1) && isAimed) {
        f32 rate = 1.0f - fighter->stateTime * 3.0f / 30.0f;

        if (rate < 0.0f) {
            rate = 0.0f;
        }
        Fighter_TurnAround(fighter, flight, 0.10471975f, 0.10471975f, rate * 0.94247768f, rate * QUARTER_PI, QUARTER_PI,
                      1.0f, 1);
    } else {
        Fighter_Turn(fighter, 5, 13, TWO_PI, 1.0f);
    }
    Fighter_SetDir(fighter, 3, 1.0f);
    Fighter_Move(fighter, speed, step);
    Fighter_Fall(fighter);
    Fighter_SetBit(fighter, 5, 0x40, 1);
    Fighter_SetBit(fighter, 1, 0x2000, 1);
    Fighter_SetBit(fighter, 15, 0x40, 1);
    Fighter_SetBit(fighter, 9, 0x200, 1);
    Fighter_SetBit(fighter, 13, 8, 1);
    FighterFx_SetBits(fighter, 0x80000000000);
    Fighter_SetBit(fighter, 1, 0x800000, 1);
}

/* States 0x5E to 0x62: the state that follows, or -1. */
s32 FighterLongDashSmash_GetNext(Fighter *fighter) {
    if (Fighter_IsBit(fighter, 4, 2)) {
        if (FighterPad_IsPressed(fighter, 0)) {
            Fighter_AskState(fighter, 0x49);
        }
        if (fighter->longDashNum > 0 || Fighter_IsBit(fighter, 0, 0x800)) {
            if ((CharaInfo_GetFlags34(fighter) & 0x80) && FighterPad_IsPressed(fighter, 3) && fighter->longDashNum < fighter->longDashMax) {
                Fighter_AskState(fighter, 0x10);
            }
            if (!FighterPad_IsHeld(fighter, 7)) {
                FighterPad_IsPressed(fighter, 2);
                if ((CharaInfo_GetFlags34(fighter) & 0x10) && FighterPad_IsPressed(fighter, 1) &&
                    fighter->vanishNum < fighter->vanishMax) {
                    Fighter_AskState(fighter, 0x70);
                }
            }
        }
        if (Fighter_IsMotionAtRate(fighter, 0.6f)) {
            switch (Fighter_GetNextState(fighter)) {
                case 0x10:
                case 0x70:
                    if (Fighter_GetOtherState(fighter) == 0x99) {
                        Fighter_AskBlend(fighter, 0.15f);
                        return Fighter_GetNextState(fighter);
                    }
                    break;
                case STATE_NONE:
                    break;
                default:
                    Fighter_AskBlend(fighter, 0.15f);
                    return Fighter_GetNextState(fighter);
            }
        }
    }
    if (Fighter_IsBit(fighter, 2, 1)) {
        Fighter_AskBlend(fighter, 0.15f);
        return Fighter_GetNextWish(fighter);
    }
    return STATE_NONE;
}

/* States 0x5E to 0x62 end: counts what follows. */
void FighterLongDashSmash_End(Fighter *fighter, s32 next) {
    switch (next) {
        case 0x10:
            fighter->longDashNum++;
            break;
        case 0x70:
            fighter->vanishNum++;
            break;
    }
}

/* State 0x63: a charged attack in flight. */
void FighterShortDashSmash_Begin(Fighter *fighter) {
    Fighter_StartMotion(fighter, 0x77);
    Fighter_SetBit(fighter, 0, 2, 1);
    Fighter_AskSound(fighter, 0x2E);
    fighter->unk147C[8]++;
}

/* State 0x63, each picture. */
void FighterShortDashSmash_Update(Fighter *fighter) {
    s32 isAimed = 1;
    f32 speed;
    f32 flight;
    f32 frame;

    if (Fighter_IsBit(fighter, 0, 0x100)) {
        speed = Move_GetSpeed(fighter, 5);
        flight = speed;
    } else {
        speed = Move_GetSpeed(fighter, 4);
        flight = speed;
    }
    switch (Fighter_GetMotion(fighter)) {
        case 0x77:
            Fighter_StepMotionTo(fighter, 0x78, 0);
            FighterFx_SetBits(fighter, 0x1000);
            break;
        case 0x78:
            if (Fighter_StepMotionTo(fighter, 0x79, 0)) {
                Fighter_AskSound(fighter, 0x2F);
                Fighter_ShakeLarge(fighter, 1.0f, 0.3f);
            } else {
                if (!FighterPad_IsHeld(fighter, 0)) {
                    Fighter_SetNextMotion(fighter, 0x79);
                }
                if (FighterPad_IsPressed(fighter, 3) || FighterPad_IsPressed(fighter, 2) || FighterPad_IsPressed(fighter, 1)) {
                    Fighter_SetNextMotion(fighter, MOTION_CANCEL);
                    Fighter_NoteCancelButton(fighter);
                    Fighter_AskSound(fighter, 0x1F);
                    fighter->unk147C[9]++;
                }
            }
            fighter->chargeRate = Fighter_GetMotionRate(fighter);
            FighterFx_SetBits(fighter, 0x40000);
            FighterFx_SetBits(fighter, 0x1000);
            break;
        case 0x79:
            Fighter_StepMotion(fighter, 0);
            if (Fighter_IsBit(fighter, 4, 2)) {
                speed = 0.0f;
                Fighter_GetBody(fighter)->speed = speed;
            } else if (Fighter_IsBit(fighter, 4, 0xC)) {
                speed = 0.0f;
                isAimed = 0;
                if (Fighter_IsOnSomething(fighter)) {
                    Fighter_GetBody(fighter)->speed = speed;
                }
            } else {
                FighterFx_SetBits(fighter, 0x1000);
            }
            frame = Fighter_GetMotionFrame(fighter) - 15.0f;
            if (frame < CharaMotion_GetMark(fighter->chara, 2, 0, 1)) {
                FighterFx_SetBits(fighter, 0x40000);
            }
            break;
        case MOTION_CANCEL:
            Fighter_StepMotion(fighter, 0);
            speed = 0.0f;
            Fighter_SetBit(fighter, 5, 0x800, 1);
            if (Fighter_IsOnSomething(fighter)) {
                Fighter_GetBody(fighter)->speed = speed;
            }
            break;
    }
    if (isAimed) {
        if (Fighter_IsBit(fighter, 0, 1)) {
            f32 yawStep = Move_GetTurn(fighter, 0);
            f32 yawMax = Move_GetAngle(fighter, 0);

            Fighter_TurnAround(fighter, flight, yawStep, 0.0f, yawMax, 0.0f, QUARTER_PI, 0.3f, 1);
        } else {
            Fighter_Turn(fighter, 5, 12, QUARTER_PI, 0.3f);
        }
    } else {
        Fighter_Turn(fighter, 5, 13, QUARTER_PI, 0.3f);
    }
    Fighter_SetDir(fighter, 3, 0.3f);
    Fighter_Move(fighter, speed, GRAVITY);
    Fighter_Fall(fighter);
    Fighter_SetBit(fighter, 9, 0x200, 1);
    Fighter_SetBit(fighter, 15, 0x40, 1);
    FighterFx_SetBits(fighter, 0x80000000000);
    Fighter_SetBit(fighter, 1, 0x800000, 1);
}

/* State 0x63: the state that follows, or -1. */
s32 FighterShortDashSmash_GetNext(Fighter *fighter) {
    if (Fighter_IsBit(fighter, 4, 2)) {
        if (FighterPad_IsPressed(fighter, 0)) {
            Fighter_AskState(fighter, 0x49);
        }
        if ((CharaInfo_GetFlags34(fighter) & 0x10000) && FighterPad_IsPressed(fighter, 1)) {
            Fighter_AskState(fighter, 0x76);
        }
        switch (Fighter_GetNextState(fighter)) {
            case STATE_NONE:
                break;
            case 0x76:
                if (Fighter_GetMotionRate(fighter) > 0.4f && Fighter_GetMotionRate(fighter) < 0.7f) {
                    Fighter_AskBlend(fighter, 0.1f);
                    return Fighter_GetNextState(fighter);
                }
                break;
            default:
                if (Fighter_GetMotionRate(fighter) > 0.6f) {
                    Fighter_AskBlend(fighter, 0.1f);
                    return Fighter_GetNextState(fighter);
                }
                break;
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

/* State 0x63 ends. */
void FighterShortDashSmash_End(Fighter *fighter) {
}

/* State 0x64: the hit of that attack without its charge. */
void FighterDartHit_Begin(Fighter *fighter) {
    Fighter_StartMotion(fighter, 0x79);
    Melee_FaceOther(fighter);
    Fighter_SetBit(fighter, 0, 2, 1);
}

/* State 0x64, each picture. */
void FighterDartHit_Update(Fighter *fighter) {
    if (Fighter_GetMotion(fighter) == 0x79) {
        Fighter_StepMotion(fighter, 0);
        if (Fighter_IsOnSomething(fighter)) {
            Fighter_GetBody(fighter)->speed = 0.0f;
        }
        if (Fighter_IsBit(fighter, 4, 0x80)) {
            Fighter_GetBody(fighter)->speed = 0.0f;
        }
    }
    Fighter_Turn(fighter, 5, 13, QUARTER_PI, 0.3f);
    Fighter_SetDir(fighter, 3, 0.3f);
    Fighter_Move(fighter, 0.0f, GRAVITY);
    Fighter_Fall(fighter);
    Fighter_SetBit(fighter, 9, 0x200, 1);
}

/* State 0x64: the state that follows, or -1. */
s32 FighterDartHit_GetNext(Fighter *fighter) {
    if (Fighter_IsBit(fighter, 4, 2)) {
        if (FighterPad_IsPressed(fighter, 0)) {
            Fighter_AskState(fighter, 0x49);
        }
        if (Fighter_IsMotionAtRate(fighter, 0.6f) && Fighter_GetNextState(fighter) != STATE_NONE) {
            Fighter_AskBlend(fighter, 0.1f);
            return Fighter_GetNextState(fighter);
        }
    }
    if (Fighter_IsBit(fighter, 2, 1)) {
        Fighter_AskBlend(fighter, 0.15f);
        return Fighter_GetNextWish(fighter);
    }
    return STATE_NONE;
}

/* State 0x64 ends. */
void FighterDartHit_End(Fighter *fighter) {
}

/* State 0x65: a charged attack that jumps at the other fighter (guess), if that one is in front of it. */
void FighterJumpSmash_Begin(Fighter *fighter) {
    Fighter_StartMotion(fighter, 0x7A);
    Fighter_SetBit(fighter, 0, 2, 0);
    Fighter_AskSound(fighter, 0x2E);
    if (Fighter_IsBit(fighter, 0, 1)) {
        f32 angle = fabsf(Fighter_GetOtherYaw(fighter));

        if (angle < Move_GetLeapAngle(fighter)) {
            Fighter_Turn(fighter, 1, 9, TWO_PI, 0.0f);
            if (Fighter_GetBody(fighter)->pitch < -1.4137166f) {
                Fighter_GetBody(fighter)->pitch = -1.4137166f;
            }
            if (Fighter_GetBody(fighter)->pitch > -0.47123884f) {
                Fighter_GetBody(fighter)->pitch = -0.47123884f;
            }
            fighter->stateFlags |= 1;
        } else {
            Fighter_SetAngles(fighter, Fighter_GetBody(fighter)->yaw, -0.62831846f);
        }
    } else {
        Fighter_SetAngles(fighter, Fighter_GetBody(fighter)->yaw, -0.62831846f);
    }
}

/* State 0x65, each picture. */
void FighterJumpSmash_Update(Fighter *fighter) {
    s32 isAimed = 1;
    s32 isHit = 0;
    f32 speed = Move_GetSpeed(fighter, 4);
    f32 frame;

    switch (Fighter_GetMotion(fighter)) {
        case 0x7A:
            Fighter_StepMotionTo(fighter, 0x7B, 0);
            break;
        case 0x7B:
            if (Fighter_StepMotionTo(fighter, 0x7C, 0)) {
                Fighter_AskSound(fighter, 0x2F);
                Fighter_ShakeLarge(fighter, 1.0f, 0.3f);
            } else {
                if (!FighterPad_IsHeld(fighter, 0)) {
                    Fighter_SetNextMotion(fighter, 0x7C);
                }
                if (FighterPad_IsPressed(fighter, 3) || FighterPad_IsPressed(fighter, 2) || FighterPad_IsPressed(fighter, 1)) {
                    fighter->stateFlags |= 2;
                    Fighter_AskSound(fighter, 0x1F);
                }
            }
            fighter->chargeRate = Fighter_GetMotionRate(fighter);
            FighterFx_SetBits(fighter, 0x40000);
            break;
        case 0x7C:
            Fighter_StepMotion(fighter, 0);
            speed = 0.0f;
            isHit = 1;
            if (Fighter_IsBit(fighter, 4, 2)) {
                Fighter_GetBody(fighter)->speed = speed;
            }
            if (Fighter_IsBit(fighter, 4, 0xC)) {
                isAimed = 0;
                if (Fighter_IsOnSomething(fighter)) {
                    Fighter_GetBody(fighter)->speed = speed;
                }
            }
            frame = Fighter_GetMotionFrame(fighter) - 15.0f;
            if (frame < CharaMotion_GetMark(fighter->chara, 2, 0, 1)) {
                FighterFx_SetBits(fighter, 0x40000);
            }
            break;
    }
    if ((fighter->stateFlags & 1) && isAimed) {
        Fighter_Turn(fighter, 1, 13, QUARTER_PI, 0.3f);
    } else {
        Fighter_Turn(fighter, 5, 13, QUARTER_PI, 0.3f);
    }
    Fighter_SetDir(fighter, 3, 0.3f);
    Fighter_Move(fighter, speed, GRAVITY);
    if (isHit && !Fighter_IsBit(fighter, 0, 2)) {
        Fighter_FallFree(fighter);
    } else {
        Fighter_StopFall(fighter);
    }
    Fighter_SetBit(fighter, 9, 0x200, 1);
    Fighter_SetBit(fighter, 15, 0x40, 1);
    if (Fighter_IsBit(fighter, 0, 0x100)) {
        Fighter_SetBit(fighter, 0, 2, 1);
    }
}

/* State 0x65: the state that follows, or -1. */
s32 FighterJumpSmash_GetNext(Fighter *fighter) {
    if (fighter->stateFlags & 2) {
        Fighter_AskBlend(fighter, 0.15f);
        return 0xA;
    }
    if ((CharaInfo_GetFlags34(fighter) & 0x80000) && Fighter_GetMotion(fighter) == 0x7C) {
        if (FighterPad_IsPressed(fighter, 1)) {
            Fighter_AskState(fighter, 0x57);
        }
        if (Fighter_IsBit(fighter, 0, 4) && Fighter_GetNextState(fighter) != STATE_NONE && Fighter_GetMotionRate(fighter) > 0.4f) {
            Fighter_AskBlend(fighter, 0.1f);
            Fighter_GetBody(fighter)->speed = 4.6296296f;
            return Fighter_GetNextState(fighter);
        }
    }
    if (Fighter_IsBit(fighter, 4, 2)) {
        if (FighterPad_IsPressed(fighter, 0)) {
            Fighter_AskState(fighter, 0x49);
        }
        if (Fighter_GetMotionRate(fighter) > 0.6f && Fighter_GetNextState(fighter) != STATE_NONE) {
            Fighter_AskBlend(fighter, 0.1f);
            return Fighter_GetNextState(fighter);
        }
    }
    if (Fighter_IsBit(fighter, 2, 1)) {
        Fighter_AskBlend(fighter, 0.15f);
        return Fighter_GetNextWish(fighter);
    }
    return STATE_NONE;
}

/* State 0x65 ends. */
void FighterJumpSmash_End(Fighter *fighter) {
}
