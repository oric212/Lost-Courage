#include "common.h"
#include "battle/battle_work.h"
#include "battle/chara.h"
#include "battle/fighter.h"
#include "sys/vu0.h"

/*
 * What a fighter does in the states 0x66 to 0x72, 0x74, 0x75, 0x79 and 0x7A: hits that follow others, charged ones,
 * blows in a row, and those that first bring it next to the other fighter. The table gFighterStates has four functions
 * for each state: begin, each picture, choose the state that follows (or -1), end.
 */

#define PI 3.1415926f
#define TWO_PI 6.2831853f
#define QUARTER_PI 0.78539816f

#define GRAVITY 0.9259259f /* added to the speed in each picture */
#define STATE_NONE -1
#define CHARGE_SPEED 0.4629629f
#define STEP_ANY 10000.0f /* the speed changes at once */

/* The motion of a charge that another button ends. */
#define MOTION_CANCEL 0x39

/* Another view of Chara. */
typedef struct {
    u8 unk0[0xBDC];
    f32 unkBDC;
} ActChara;

extern VuVec gVecZeroPoint; /* 0, 0, 0, 1 */

void Fighter_StartMotion(Fighter *fighter, s32 motion); /* starts a motion */
void Fighter_SetMixMotion(Fighter *fighter, s32 motion);
void Fighter_SetNextMotion(Fighter *fighter, s32 motion);
void Fighter_AskBlend(Fighter *fighter, f32 arg1);
void Fighter_SkipBlend(Fighter *fighter);
s32 Fighter_StepMotion(Fighter *fighter, s32 flags);
u8 Fighter_StepMotionTo(Fighter *fighter, s32 next, s32 flags);
s32 Fighter_IsMotionAtRate(Fighter *fighter, f32 rate);
s32 Fighter_IsMotionNew(Fighter *fighter); /* the motion has just begun (guess) */
f32 Fighter_GetMotionFrame(Fighter *fighter); /* the picture of the motion */
f32 Fighter_GetMotionRate(Fighter *fighter); /* the same as a part of its length */
void Fighter_SetMotionSpeed(Fighter *fighter, f32 speed);
void func_001FA380(Fighter *fighter, f32 speed);
void FighterView_StartFlight(Fighter *fighter, f32 *from, f32 *fromWay, f32 *look, f32 *lookWay, f32 *aim, f32 *aimWay,
                   s32 fromNode, s32 fromNodeEnd, s32 aimNode, s32 aimNodeEnd, f32 yaw, f32 yawWay, f32 pitch,
                   f32 pitchWay, f32 dist, f32 distWay, s32 time, s32 flags); /* moves the camera */
s32 Fighter_IsKiEmpty(Fighter *fighter); /* no ki left */
void FighterFx_SetBits(Fighter *fighter, u64 bits);
s32 FighterPad_IsPressed(Fighter *fighter, s32 button); /* just pressed (guess) */
s32 FighterPad_IsHeld(Fighter *fighter, s32 button); /* held (guess) */
f32 Side_GetHeight(s32 side);                     /* the height of the fighter */
void Side_GetNodePos(s32 side, f32 *pos, s32 node);
f32 Side_GetBodySphere(s32 side, f32 *pos);
void Fighter_AskSound(Fighter *fighter, s32 num);  /* a sound */
void Fighter_GetWayToOther(Fighter *fighter, f32 *way); /* to the other fighter */
f32 Fighter_GetMidHeightDiff(Fighter *fighter);
f32 Fighter_GetOtherHeight(Fighter *fighter);                      /* size of the other fighter */
s32 Fighter_GetOtherState(Fighter *fighter);                      /* what the other fighter does */
void Fighter_GetOtherNodePos(Fighter *fighter, f32 *pos, s32 node); /* of the other fighter */
void Fighter_GetOtherSpherePos(Fighter *fighter, f32 *pos);           /* where to stand next to the other fighter (guess) */
f32 Angle_Wrap(f32 angle);                             /* brings it between -pi and pi */
s32 Fighter_WasBit(Fighter *fighter, s32 word, s32 bit);   /* set in the last picture */
void Fighter_SetStartCenter(Fighter *fighter, f32 *center);
f32 FightRand_Float(void);    /* 0 to 1, at random */
s32 FightClock_Mod(s32 num); /* the clock of the fight modulo that */
void Fighter_ShakeLarge(Fighter *fighter, f32 power, f32 time);
void Fighter_ShakeSmall(Fighter *fighter, f32 time);
void Fighter_Say(Fighter *fighter, s32 num);
void Fighter_Turn(Fighter *fighter, s32 yawKind, s32 pitchKind, f32 max, f32 rate); /* turns it */
void Fighter_TurnAround(Fighter *fighter, f32 speed, f32 yawStep, f32 pitchStep, f32 yawMax, f32 pitchMax,
                   f32 turnMax, f32 turnRate, s32 hasPitch); /* turns it to where the other one will be */
void Fighter_SetAngles(Fighter *fighter, f32 yaw, f32 pitch);
void Fighter_SetDir(Fighter *fighter, s32 kind, f32 rate);
void Fighter_Move(Fighter *fighter, f32 to, f32 step);
void Fighter_PutInWay(Fighter *fighter, f32 time);
void Fighter_PutBeforeOther(Fighter *fighter);
void Fighter_Fall(Fighter *fighter);
s32 Fighter_GetOldState(Fighter *fighter);             /* the state before this one */
s32 Fighter_GetNextState(Fighter *fighter);             /* the state that is asked for, or -1 */
void Fighter_AskState(Fighter *fighter, s32 state); /* asks for a state */
f32 Fighter_GetReachSpeed(f32 height, f32 speed);        /* the speed of a fall that ends this far below */
s32 Fighter_IsOnSomething(Fighter *fighter);             /* whether it stands on something */
void Melee_FaceOther(Fighter *fighter);            /* turns to the other fighter once */
void Fighter_NoteCancelButton(Fighter *fighter);            /* keeps which button is pressed */
void Fighter_SetChargeSpeed(Fighter *fighter);            /* sets the speed of a charge */
s32 Fighter_GetNextWish(Fighter *fighter);             /* what it does without a wish (guess) */
s32 Fighter_GetAttackWish(Fighter *fighter, s32 mask);
s32 Fighter_GetAttackNum(Fighter *fighter); /* number of its attack, or -1 */
s32 Melee_GetVoice(Fighter *fighter);
s32 CharaInfo_GetFlags34(Fighter *fighter);          /* bits of what the character can do (guess) */
f32 Move_GetSpeed(Fighter *fighter, s32 idx); /* a speed */
s32 CharaMotion_GetMark(Chara *chara, s32 mark, s32 arg2, s32 arg3);
void PoseChara_ResetSphere(Chara *chara);
f32 floorf(f32 x); /* floorf */

/* States 0x66 to 0x68: it waits for the other fighter (guess) while one of four buttons is held and ki is left. */
void FighterCounterStance_Begin(Fighter *fighter) {
    Fighter_StartMotion(fighter, 0x10D);
}

/* States 0x66 to 0x68, each picture. */
void FighterCounterStance_Update(Fighter *fighter) {
    Fighter_StepMotion(fighter, 0);
    Fighter_Turn(fighter, 5, 12, QUARTER_PI, 0.5f);
    Fighter_SetDir(fighter, 2, 0.3f);
    Fighter_Move(fighter, 0.0f, GRAVITY);
    Fighter_Fall(fighter);
    Fighter_SetBit(fighter, 9, 0x200, 1);
    Fighter_ShakeLarge(fighter, 0.7f, 0.1f);
    Fighter_SetBit(fighter, 13, 8, 1);
    if (Fighter_GetState(fighter) == 0x68) {
        Fighter_SetBit(fighter, 3, 0x8000, 1);
    }
    if (Fighter_IsBit(fighter, 0, 0x100)) {
        Fighter_SetBit(fighter, 0, 2, 1);
    }
}

/* States 0x66 to 0x68: the state that follows, or -1. */
s32 FighterCounterStance_GetNext(Fighter *fighter) {
    if (Fighter_IsBit(fighter, 4, 0x10)) {
        switch (Fighter_GetState(fighter)) {
            case 0x66:
                return 0x69;
            case 0x67:
                return 0x7E;
        }
    }
    if (Fighter_IsBit(fighter, 2, 1)) {
        s32 isOver = 0;

        if (!FighterPad_IsHeld(fighter, 2) && !FighterPad_IsHeld(fighter, 3) && !FighterPad_IsHeld(fighter, 1)) {
            isOver = !FighterPad_IsHeld(fighter, 0);
        }
        if (Fighter_IsKiEmpty(fighter)) {
            isOver = 1;
        }
        if (isOver) {
            Fighter_AskBlend(fighter, 0.15f);
            return Fighter_GetNextWish(fighter);
        }
    }
    return STATE_NONE;
}

/* States 0x66 to 0x68 end. */
void FighterCounterStance_End(Fighter *fighter) {
}

/* State 0x69: follows the state 0x66. */
void FighterCounterHit_Begin(Fighter *fighter) {
    Fighter_StartMotion(fighter, 0x10E);
    Fighter_GetBody(fighter)->speed = 9.259259f;
}

/* State 0x69, each picture. */
void FighterCounterHit_Update(Fighter *fighter) {
    Fighter_StepMotion(fighter, 0);
    Fighter_Turn(fighter, 1, 12, QUARTER_PI, 0.5f);
    Fighter_SetDir(fighter, 2, 0.3f);
    Fighter_Move(fighter, 0.0f, GRAVITY);
    Fighter_Fall(fighter);
    Fighter_SetBit(fighter, 9, 0x200, 1);
    if (Fighter_IsBit(fighter, 0, 0x100)) {
        Fighter_SetBit(fighter, 0, 2, 1);
    }
}

/* State 0x69: the state that follows, or -1. */
s32 FighterCounterHit_GetNext(Fighter *fighter) {
    if (Fighter_IsBit(fighter, 2, 1)) {
        Fighter_AskBlend(fighter, 0.15f);
        return Fighter_GetNextWish(fighter);
    }
    return STATE_NONE;
}

/* State 0x69 ends. */
void FighterCounterHit_End(Fighter *fighter) {
}

/* State 0x6A: a charged attack in the row of hits; after the state 0x1B it is already drawn back. */
void FighterSlideSmash_Begin(Fighter *fighter) {
    if (Fighter_GetOldState(fighter) == 0x1B) {
        Fighter_StartMotion(fighter, 0x9D);
    } else {
        Fighter_StartMotion(fighter, 0x9C);
    }
    Melee_FaceOther(fighter);
    Fighter_AskBlend(fighter, 0.2f);
    fighter->unk147C[8]++;
}

/* State 0x6A, each picture. */
void FighterSlideSmash_Update(Fighter *fighter) {
    f32 speed = CHARGE_SPEED;
    f32 frame;

    switch (Fighter_GetMotion(fighter)) {
        case 0x9C:
            Fighter_SetChargeSpeed(fighter);
            Fighter_StepMotionTo(fighter, 0x9D, 1);
            break;
        case 0x9D:
            Fighter_SetChargeSpeed(fighter);
            if (Fighter_StepMotionTo(fighter, 0x9E, 0)) {
                Fighter_ShakeLarge(fighter, 1.0f, 0.3f);
            } else {
                if (!FighterPad_IsHeld(fighter, 1)) {
                    Fighter_SetNextMotion(fighter, 0x9E);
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
        case 0x9E:
            Fighter_StepMotion(fighter, 0);
            if (Fighter_IsMotionNew(fighter)) {
                Fighter_AskSound(fighter, 0x4B);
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

/* State 0x6A: the state that follows, or -1. */
s32 FighterSlideSmash_GetNext(Fighter *fighter) {
    if (Fighter_IsBit(fighter, 4, 0x1002)) {
        if (CharaInfo_GetFlags34(fighter) & 0x40000) {
            if (Fighter_GetOtherState(fighter) == 0x9A && FighterPad_IsPressed(fighter, 1) && !FighterPad_IsHeld(fighter, 7)) {
                Fighter_AskState(fighter, 0x6B);
            }
            if (Fighter_GetMotionRate(fighter) > 0.3f && Fighter_GetNextState(fighter) == 0x6B) {
                return Fighter_GetNextState(fighter);
            }
        }
        if (FighterPad_IsPressed(fighter, 0)) {
            Fighter_AskState(fighter, 0x49);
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
        if (Fighter_GetNextState(fighter) != STATE_NONE) {
            return Fighter_GetNextState(fighter);
        }
        return Fighter_GetNextWish(fighter);
    }
    return STATE_NONE;
}

/* State 0x6A ends. */
void FighterSlideSmash_End(Fighter *fighter) {
}

/* State 0x6C: another charged attack in the row of hits. */
void FighterStunSmash_Begin(Fighter *fighter) {
    if (Fighter_GetOldState(fighter) == 0x1B) {
        Fighter_StartMotion(fighter, 0x54);
    } else {
        Fighter_StartMotion(fighter, 0x53);
    }
    Melee_FaceOther(fighter);
    fighter->unk147C[8]++;
}

/* State 0x6C, each picture. */
void FighterStunSmash_Update(Fighter *fighter) {
    f32 speed = CHARGE_SPEED;
    f32 frame;

    switch (Fighter_GetMotion(fighter)) {
        case 0x53:
            Fighter_SetChargeSpeed(fighter);
            Fighter_StepMotionTo(fighter, 0x54, 0);
            break;
        case 0x54:
            Fighter_SetChargeSpeed(fighter);
            if (Fighter_StepMotionTo(fighter, 0x55, 0)) {
                Fighter_ShakeLarge(fighter, 1.0f, 0.3f);
            } else {
                if (!FighterPad_IsHeld(fighter, 1)) {
                    Fighter_SetNextMotion(fighter, 0x55);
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
        case 0x55:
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

/* State 0x6C: the state that follows, or -1. */
s32 FighterStunSmash_GetNext(Fighter *fighter) {
    if (Fighter_IsBit(fighter, 4, 0x1002)) {
        if (CharaInfo_GetFlags34(fighter) & 0x4000) {
            if (Fighter_GetOtherState(fighter) == 0x9C && FighterPad_IsPressed(fighter, 1)) {
                Fighter_AskState(fighter, 0x7B);
            }
            if (Fighter_GetMotionRate(fighter) > 0.4f && Fighter_GetNextState(fighter) == 0x7B) {
                Fighter_AskBlend(fighter, 0.15f);
                return Fighter_GetNextState(fighter);
            }
        }
        if (FighterPad_IsPressed(fighter, 0)) {
            Fighter_AskState(fighter, 0x49);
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
        if (Fighter_GetNextState(fighter) != STATE_NONE) {
            Fighter_AskBlend(fighter, 0.15f);
            return Fighter_GetNextState(fighter);
        }
        return Fighter_GetNextWish(fighter);
    }
    return STATE_NONE;
}

/* State 0x6C ends. */
void FighterStunSmash_End(Fighter *fighter) {
}

/* State 0x6D: the same attack without a charge. */
void FighterAirCharge_Begin(Fighter *fighter) {
    Fighter_StartMotion(fighter, 0x53);
    Melee_FaceOther(fighter);
    fighter->unk1454++;
}

/* State 0x6D, each picture. */
void FighterAirCharge_Update(Fighter *fighter) {
    f32 speed = 11.11111f;
    f32 step = STEP_ANY;

    switch (Fighter_GetMotion(fighter)) {
        case 0x53:
            Fighter_StepMotionTo(fighter, 0x55, 0);
            break;
        case 0x55:
            Fighter_StepMotion(fighter, 0);
            speed = 0.0f;
            step = GRAVITY;
            if (Fighter_IsBit(fighter, 4, 0xC) && Fighter_IsOnSomething(fighter)) {
                Fighter_GetBody(fighter)->speed = speed;
            }
            break;
    }
    Fighter_Turn(fighter, 1, 9, QUARTER_PI, 0.5f);
    Fighter_SetDir(fighter, 3, 0.3f);
    Fighter_Move(fighter, speed, step);
    Fighter_Fall(fighter);
    Fighter_SetBit(fighter, 9, 0x200, 1);
}

/* State 0x6D: the state that follows, or -1. */
s32 FighterAirCharge_GetNext(Fighter *fighter) {
    if (Fighter_IsBit(fighter, 4, 2)) {
        if (FighterPad_IsPressed(fighter, 0)) {
            Fighter_AskState(fighter, 0x59);
        }
        if (Fighter_GetMotionRate(fighter) > 0.5f && Fighter_GetNextState(fighter) != STATE_NONE) {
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

/* State 0x6D ends. */
void FighterAirCharge_End(Fighter *fighter) {
}

/* State 0x6E: that attack in flight. */
void FighterPowerDashHit_Begin(Fighter *fighter) {
    Fighter_StartMotion(fighter, 0x53);
    Fighter_SetBit(fighter, 0, 2, 1);
}

/* State 0x6E, each picture. */
void FighterPowerDashHit_Update(Fighter *fighter) {
    s32 isAimed = 1;
    f32 speed = Move_GetSpeed(fighter, 6);
    f32 flight = speed;
    f32 step = STEP_ANY;
    f32 frame;

    switch (Fighter_GetMotion(fighter)) {
        case 0x53:
            Fighter_StepMotionTo(fighter, 0x54, 0);
            FighterFx_SetBits(fighter, 8);
            FighterFx_SetBits(fighter, 0x400);
            Fighter_SetBit(fighter, 7, 0x80000, 1);
            break;
        case 0x54:
            if (Fighter_StepMotionTo(fighter, Fighter_GetMotion(fighter) + 1, 0)) {
                Fighter_ShakeLarge(fighter, 1.0f, 0.3f);
            } else if (!FighterPad_IsHeld(fighter, 1)) {
                Fighter_SetNextMotion(fighter, Fighter_GetMotion(fighter) + 1);
            } else if (!Fighter_IsBit(fighter, 0, 1)) {
                Fighter_SetNextMotion(fighter, Fighter_GetMotion(fighter) + 1);
            }
            fighter->chargeRate = Fighter_GetMotionRate(fighter);
            FighterFx_SetBits(fighter, 0x40000);
            FighterFx_SetBits(fighter, 8);
            FighterFx_SetBits(fighter, 8);
            FighterFx_SetBits(fighter, 0x400);
            Fighter_ShakeLarge(fighter, 0.7f, 0.1f);
            Fighter_SetBit(fighter, 7, 0x80000, 1);
            break;
        case 0x55:
            Fighter_StepMotion(fighter, 0);
            func_001FA380(fighter, 2.0f);
            if (Fighter_IsBit(fighter, 4, 2)) {
                speed = 0.0f;
                Fighter_GetBody(fighter)->speed = speed;
                if (!Fighter_WasBit(fighter, 4, 2)) {
                    VuVec way;
                    f32 fall;

                    Fighter_GetWayToOther(fighter, way);
                    fall = Fighter_GetReachSpeed(way[1] + Fighter_GetMidHeightDiff(fighter), speed);
                    *(f32 *)Fighter_GetBody(fighter)->unkC4 = fall;
                }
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
    Fighter_SetBit(fighter, 9, 0x200, 1);
    FighterFx_SetBits(fighter, 0x80000000000);
    Fighter_SetBit(fighter, 1, 0x800000, 1);
}

/* State 0x6E: the state that follows, or -1. */
s32 FighterPowerDashHit_GetNext(Fighter *fighter) {
    if (Fighter_IsBit(fighter, 4, 2) && Fighter_IsBit(fighter, 0, 0x800)) {
        if (FighterPad_IsPressed(fighter, 0)) {
            Fighter_AskState(fighter, 0x6F);
        }
        if (Fighter_GetMotionRate(fighter) > 0.5f && Fighter_GetNextState(fighter) != STATE_NONE) {
            Fighter_AskBlend(fighter, 0.1f);
            return Fighter_GetNextState(fighter);
        }
    }
    if (Fighter_IsBit(fighter, 2, 1)) {
        Fighter_AskBlend(fighter, 0.15f);
        Fighter_GetGauge(fighter)->maxPower = 0;
        *(s32 *)&fighter->unkA30[0][1] = 60;
        return Fighter_GetNextWish(fighter);
    }
    return STATE_NONE;
}

/* State 0x6E ends. */
void FighterPowerDashHit_End(Fighter *fighter) {
}

/* State 0x6F: eight fast hits in a row, one each time, with a view of their own. */
void FighterPowerCombo_Begin(Fighter *fighter) {
    s32 motion = 0x43;

    if (Fighter_GetOldState(fighter) != 0x6F) {
        fighter->rowNum = 0;
        fighter->comboViewYaw = 0.0f;
        fighter->comboViewKind = FightClock_Mod(2);
    }
    if (fighter->rowNum < 0) {
        fighter->rowNum = 0;
    }
    if (fighter->rowNum == 4) {
        fighter->rowNum = 5;
    }
    if (fighter->rowNum == 9) {
        fighter->rowNum = 0;
    }
    switch (fighter->rowNum) {
        case 0:
            motion = 0x43;
            break;
        case 1:
            motion = 0x44;
            break;
        case 2:
            motion = 0x45;
            break;
        case 3:
            motion = 0x46;
            break;
        case 5:
            motion = 0x48;
            break;
        case 6:
            motion = 0x49;
            break;
        case 7:
            motion = 0x4A;
            break;
        case 8:
            motion = 0x4B;
            break;
    }
    Fighter_StartMotion(fighter, motion);
    fighter->rowNum++;
    Melee_FaceOther(fighter);
}

/* State 0x6F, each picture. The camera turns around both, or jumps to a new place for each hit. */
void FighterPowerCombo_Update(Fighter *fighter) {
    f32 speed = 1.8518516f;
    VuVec pos;
    VuVec otherPos;
    VuVec middle;
    f32 size[2];
    f32 dist;
    f32 yaw;
    f32 pitch;

    switch (Fighter_GetMotion(fighter)) {
        case 0x43:
        case 0x44:
        case 0x45:
        case 0x46:
        case 0x48:
        case 0x49:
        case 0x4A:
        case 0x4B:
            Fighter_SetMotionSpeed(fighter, 4.0f);
            func_001FA380(fighter, 2.0f);
            if (Fighter_GetNextState(fighter) == STATE_NONE) {
                if (Fighter_StepMotionTo(fighter, Fighter_IsBit(fighter, 0, 2) ? 0x32 : 0, 0)) {
                    Fighter_AskBlend(fighter, 0.3f);
                }
            } else {
                Fighter_StepMotion(fighter, 0);
            }
            break;
        case 0:
        case 0x32:
            speed = 0.0f;
            Fighter_StepMotion(fighter, 1);
            break;
    }
    Fighter_Turn(fighter, 1, 12, QUARTER_PI, 0.5f);
    Fighter_SetDir(fighter, 2, 0.3f);
    Fighter_Move(fighter, speed, GRAVITY);
    Fighter_Fall(fighter);
    Fighter_SetBit(fighter, 9, 0x200, 1);
    Fighter_SetBit(fighter, 13, 4, 1);
    FighterFx_SetBits(fighter, 0x80000000000);
    Fighter_SetBit(fighter, 1, 0x800000, 1);
    if (Fighter_IsBit(fighter, 0, 0x100)) {
        Fighter_SetBit(fighter, 0, 2, 1);
    }
    Side_GetNodePos(fighter->side, pos, 3);
    Fighter_GetOtherNodePos(fighter, otherPos, 3);
    sceVu0InterVector(middle, pos, otherPos, 0.5f);
    size[0] = Side_GetHeight(fighter->side) * 1.5f;
    size[1] = Fighter_GetOtherHeight(fighter) * 1.5f;
    dist = size[1] < size[0] ? size[0] : size[1];
    if (fighter->comboViewKind == 0) {
        fighter->comboViewYaw = Angle_Wrap(fighter->comboViewYaw + 0.13333333f);
        yaw = fighter->comboViewYaw;
        pitch = -0.3f;
    } else {
        if (fighter->stateTime == 0) {
            fighter->unk8D0 = FightRand_Float() * TWO_PI - PI;
            fighter->unk8D4 = FightRand_Float() * 0.6f - 0.4f;
            fighter->unk8D8 = FightRand_Float() * 0.5f + 1.0f;
        } else {
            fighter->unk8D8 -= 0.05f;
            if (fighter->unk8D8 < 0.8f) {
                fighter->unk8D8 = 0.8f;
            }
        }
        dist *= fighter->unk8D8;
        yaw = fighter->unk8D0;
        pitch = fighter->unk8D4;
    }
    FighterView_StartFlight(fighter, middle, gVecZeroPoint, pos, gVecZeroPoint, middle, gVecZeroPoint, -1, -1, -1, -1, yaw, 0.0f, pitch,
                  0.0f, dist, 0.0f, 1, 0x47);
}

/* State 0x6F: the state that follows, or -1. */
s32 FighterPowerCombo_GetNext(Fighter *fighter) {
    if (Fighter_IsBit(fighter, 0, 0x800)) {
        if (FighterPad_IsPressed(fighter, 0)) {
            Fighter_AskState(fighter, 0x6F);
        }
        if (FighterPad_IsPressed(fighter, 1)) {
            Fighter_AskState(fighter, 0x5D);
        }
    }
    switch (Fighter_GetMotion(fighter)) {
        default:
            if (Fighter_IsBit(fighter, 2, 1)) {
                if (Fighter_IsBit(fighter, 4, 2) && Fighter_GetNextState(fighter) != STATE_NONE) {
                    Fighter_AskBlend(fighter, 0.1f);
                    return Fighter_GetNextState(fighter);
                }
                Fighter_AskBlend(fighter, 0.15f);
                Fighter_GetGauge(fighter)->maxPower = 0;
                *(s32 *)&fighter->unkA30[0][1] = 60;
                return Fighter_GetNextWish(fighter);
            }
            break;
        case 0:
        case 0x32:
            if (Fighter_IsBit(fighter, 4, 2) && Fighter_GetNextState(fighter) != STATE_NONE) {
                Fighter_AskBlend(fighter, 0.1f);
                return Fighter_GetNextState(fighter);
            }
            if (!Fighter_IsBit(fighter, 2, 0x200)) {
                Fighter_AskBlend(fighter, 0.15f);
                Fighter_GetGauge(fighter)->maxPower = 0;
                *(s32 *)&fighter->unkA30[0][1] = 60;
                return Fighter_GetNextWish(fighter);
            }
            break;
    }
    return STATE_NONE;
}

/* State 0x6F ends. */
void FighterPowerCombo_End(Fighter *fighter) {
    Fighter_SetBit(fighter, 14, 0x40, 1);
}

/* State 0x70: it vanishes and comes back next to the other fighter for one more hit (guess). */
void FighterVanishSmash_Begin(Fighter *fighter) {
    s32 motion;

    FighterFx_SetBits(fighter, 0x2000);
    Fighter_AskSound(fighter, 0x20);
    Fighter_ShakeSmall(fighter, 0.2f);
    switch (Fighter_GetOldState(fighter)) {
        case 0x4A:
        case 0x4B:
        case 0x4C:
        case 0x4D:
        case 0x4E:
        case 0x4F:
            Fighter_Say(fighter, 0x1D);
            break;
        default:
            Fighter_Say(fighter, 5);
            break;
    }
    Fighter_GetBody(fighter)->speed = 0.0f;
    *(f32 *)Fighter_GetBody(fighter)->unkC4 = 0.0f;
    Fighter_SetBit(fighter, 0, 2, 1);
    if (FighterPad_IsHeld(fighter, 12)) {
        motion = 0x6B;
    } else if (FighterPad_IsHeld(fighter, 13)) {
        motion = 0x6E;
    } else if (FighterPad_IsHeld(fighter, 14)) {
        motion = 0x71;
    } else if (FighterPad_IsHeld(fighter, 15)) {
        motion = 0x74;
    } else {
        motion = 0x6E;
    }
    fighter->unk8C8 = motion;
}

/* State 0x70, each picture: it waits, is moved, appears, hits. */
void FighterVanishSmash_Update(Fighter *fighter) {
    s32 *step = &fighter->step;
    s32 *time = &fighter->unk8C4;
    s32 *motion = &fighter->unk8C8;
    f32 *frame = &fighter->unk8D0;

    switch (*step) {
        case 0:
            Fighter_StepMotion(fighter, 0);
            (*time)++;
            if (*time == 1) {
                Fighter_SetMixMotion(fighter, *motion);
                *frame += ((ActChara *)fighter->chara)->unkBDC * 30.0f / 60.0f;
            }
            if (*time == 2) {
                s32 num;

                Fighter_SetMixMotion(fighter, *motion + 2);
                num = CharaMotion_GetMark(fighter->chara, 1, 1, 0);
                num += CharaMotion_GetMark(fighter->chara, 2, 1, 0);
                *frame += num * 0.5f * 30.0f / 60.0f;
            }
            if (*time >= 4) {
                Fighter_SetBit(fighter, 9, 0x4000, 1);
            }
            if (*time >= 8) {
                *time = 0;
                (*step)++;
            }
            break;
        case 1: {
            VuVec pos;
            VuVec otherPos;
            VuVec way;

            Side_GetBodySphere(fighter->side, pos);
            Fighter_GetOtherSpherePos(fighter, otherPos);
            sceVu0SubVector(way, otherPos, pos);
            sceVu0AddVector(Fighter_GetBody(fighter)->pos, Fighter_GetBody(fighter)->pos, way);
            PoseChara_ResetSphere(fighter->chara);
            Fighter_SetBit(fighter, 3, 0x800, 1);
            Fighter_SetBit(fighter, 9, 0x4000, 1);
            Fighter_SetBit(fighter, 14, 0x20, 1);
            Fighter_SetBit(fighter, 15, 0x20, 1);
            Fighter_SetBit(fighter, 1, 0x20000, 1);
            (*step)++;
            break;
        }
        case 2:
            Fighter_PutInWay(fighter, floorf(*frame + 0.5f));
            Fighter_Turn(fighter, 1, 9, TWO_PI, 1.0f);
            Fighter_SetDir(fighter, 3, 1.0f);
            Fighter_SetBit(fighter, 3, 0x800, 1);
            Fighter_SetBit(fighter, 9, 0x4000, 1);
            Fighter_SetNextMotion(fighter, *motion);
            FighterFx_SetBits(fighter, 0x4000);
            Fighter_SetBit(fighter, 14, 0x20, 1);
            Fighter_SetBit(fighter, 15, 0x20, 1);
            Fighter_SetBit(fighter, 1, 0x20000, 1);
            (*step)++;
            break;
        case 3: {
            s32 isAimed = 1;

            switch (Fighter_GetMotion(fighter)) {
                case 0x68:
                case 0x6B:
                case 0x6E:
                case 0x71:
                case 0x74:
                    Fighter_StepMotionTo(fighter, Fighter_GetMotion(fighter) + 2, 0);
                    fighter->chargeRate = 1.0f;
                    if (Fighter_GetMotionRate(fighter) < 0.7f) {
                        Fighter_SetBit(fighter, 9, 0x4000, 1);
                    }
                    if (Fighter_IsMotionNew(fighter)) {
                        Fighter_SetBit(fighter, 14, 0x40, 1);
                    }
                    break;
                case 0x6A:
                case 0x6D:
                case 0x70:
                case 0x73:
                case 0x76:
                    Fighter_StepMotion(fighter, 0);
                    fighter->stateFlags |= 1;
                    func_001FA380(fighter, 2.0f);
                    Fighter_IsBit(fighter, 4, 2);
                    isAimed = !Fighter_IsBit(fighter, 4, 8);
                    break;
            }
            if (isAimed) {
                Fighter_Turn(fighter, 1, 9, TWO_PI, 1.0f);
            } else {
                Fighter_Turn(fighter, 5, 12, QUARTER_PI, 0.5f);
            }
            Fighter_SetDir(fighter, 5, 1.0f);
            Fighter_Move(fighter, 0.0f, GRAVITY);
            break;
        }
    }
    Fighter_SetBit(fighter, 5, 0x40, 1);
    FighterFx_SetBits(fighter, 0x80000000000);
    Fighter_SetBit(fighter, 1, 0x800000, 1);
}

/* State 0x70: the state that follows, or -1. */
s32 FighterVanishSmash_GetNext(Fighter *fighter) {
    if (fighter->stateFlags & 1) {
        if (Fighter_IsBit(fighter, 4, 2)) {
            if ((CharaInfo_GetFlags34(fighter) & 0x80) && FighterPad_IsPressed(fighter, 3) && fighter->longDashNum < fighter->longDashMax) {
                Fighter_AskState(fighter, 0x10);
            }
            if (!FighterPad_IsHeld(fighter, 7)) {
                if (FighterPad_IsPressed(fighter, 2)) {
                    Fighter_GetAttackNum(fighter);
                }
                if ((CharaInfo_GetFlags34(fighter) & 0x10) && FighterPad_IsPressed(fighter, 1) &&
                    fighter->vanishNum < fighter->vanishMax) {
                    Fighter_AskState(fighter, 0x70);
                }
            }
            if (Fighter_IsMotionAtRate(fighter, 0.6f) && Fighter_GetNextState(fighter) != STATE_NONE &&
                Fighter_GetOtherState(fighter) == 0x99) {
                Fighter_AskBlend(fighter, 0.15f);
                return Fighter_GetNextState(fighter);
            }
        }
        if (Fighter_IsBit(fighter, 2, 1)) {
            Fighter_AskBlend(fighter, 0.15f);
            return Fighter_GetNextWish(fighter);
        }
    }
    return STATE_NONE;
}

/* State 0x70 ends: counts what follows. */
void FighterVanishSmash_End(Fighter *fighter, s32 next) {
    switch (next) {
        case 0x10:
            fighter->longDashNum++;
            break;
        case 0x70:
            fighter->vanishNum++;
            break;
    }
}

/* State 0x71: a hit in the row of hits without a charge. */
void FighterComboLink_Begin(Fighter *fighter) {
    Fighter_StartMotion(fighter, 0x9F);
    Melee_FaceOther(fighter);
}

/* State 0x71, each picture. */
void FighterComboLink_Update(Fighter *fighter) {
    Fighter_StepMotion(fighter, 0);
    Fighter_Turn(fighter, 5, 12, QUARTER_PI, 0.5f);
    Fighter_SetDir(fighter, 2, 0.3f);
    Fighter_Move(fighter, 0.0f, GRAVITY);
    Fighter_Fall(fighter);
    Fighter_SetBit(fighter, 9, 0x200, 1);
    Fighter_SetBit(fighter, 5, 1, 1);
    if (Fighter_IsBit(fighter, 0, 0x100)) {
        Fighter_SetBit(fighter, 0, 2, 1);
    }
}

/* State 0x71: the state that follows, or -1. */
s32 FighterComboLink_GetNext(Fighter *fighter) {
    Fighter_AskState(fighter, Fighter_GetAttackWish(fighter, 3));
    if (Fighter_GetMotionRate(fighter) > 0.8f && Fighter_GetNextState(fighter) != STATE_NONE) {
        Fighter_AskBlend(fighter, 0.1f);
        return Fighter_GetNextState(fighter);
    }
    if (Fighter_IsBit(fighter, 2, 1)) {
        Fighter_AskBlend(fighter, 0.15f);
        return Fighter_GetNextWish(fighter);
    }
    return STATE_NONE;
}

/* State 0x71 ends. */
void FighterComboLink_End(Fighter *fighter) {
}

/* States 0x6B, 0x72, 0x79, 0x7A: it vanishes and flies at the other fighter from another side. */
void FighterVanishDash_Begin(Fighter *fighter) {
    s32 motion;

    FighterFx_SetBits(fighter, 0x2000);
    Fighter_AskSound(fighter, 0x20);
    Fighter_ShakeSmall(fighter, 0.2f);
    Fighter_Say(fighter, 5);
    Fighter_GetBody(fighter)->speed = 0.0f;
    *(f32 *)Fighter_GetBody(fighter)->unkC4 = 0.0f;
    Fighter_SetBit(fighter, 0, 2, 1);
    switch (Fighter_GetState(fighter)) {
        case 0x79:
            motion = 0x6B;
            break;
        case 0x6B:
        case 0x7A:
            motion = 0x6E;
            break;
        default:
            if (FighterPad_IsHeld(fighter, 12)) {
                motion = 0x6B;
            } else if (FighterPad_IsHeld(fighter, 13)) {
                motion = 0x6E;
            } else if (FighterPad_IsHeld(fighter, 14)) {
                motion = 0x71;
            } else if (FighterPad_IsHeld(fighter, 15)) {
                motion = 0x74;
            } else {
                motion = 0x6E;
            }
            break;
    }
    fighter->unk8C8 = motion;
}

/* States 0x6B, 0x72, 0x79, 0x7A, each picture: it waits, is moved, appears, hits. */
void FighterVanishDash_Update(Fighter *fighter) {
    s32 *step = &fighter->step;
    s32 *time = &fighter->unk8C4;
    s32 *motion = &fighter->unk8C8;

    switch (*step) {
        case 0:
            Fighter_StepMotion(fighter, 0);
            (*time)++;
            if (*time >= 2) {
                Fighter_SetBit(fighter, 9, 0x4000, 1);
            }
            if (*time >= 4) {
                *time = 0;
                (*step)++;
            }
            break;
        case 1: {
            VuVec pos;
            VuVec otherPos;
            VuVec way;

            Side_GetBodySphere(fighter->side, pos);
            Fighter_GetOtherSpherePos(fighter, otherPos);
            sceVu0SubVector(way, otherPos, pos);
            sceVu0AddVector(Fighter_GetBody(fighter)->pos, Fighter_GetBody(fighter)->pos, way);
            Fighter_SetStartCenter(fighter, otherPos);
            Fighter_SetBit(fighter, 3, 0x1000, 1);
            Fighter_SetBit(fighter, 3, 0x800, 1);
            Fighter_SetBit(fighter, 9, 0x4000, 1);
            Fighter_SetBit(fighter, 14, 0x20, 1);
            Fighter_SetBit(fighter, 15, 0x20, 1);
            Fighter_SetBit(fighter, 1, 0x20000, 1);
            (*step)++;
            break;
        }
        case 2:
            Fighter_PutBeforeOther(fighter);
            Fighter_Turn(fighter, 1, 9, TWO_PI, 1.0f);
            Fighter_SetDir(fighter, 3, 1.0f);
            Fighter_SetBit(fighter, 3, 0x800, 1);
            Fighter_SetBit(fighter, 9, 0x4000, 1);
            Fighter_SetNextMotion(fighter, *motion);
            FighterFx_SetBits(fighter, 0x4000);
            Fighter_SetBit(fighter, 14, 0x20, 1);
            Fighter_SetBit(fighter, 15, 0x20, 1);
            Fighter_SetBit(fighter, 1, 0x20000, 1);
            (*step)++;
            break;
        case 3: {
            s32 isAimed = 1;
            f32 speed = 13.888888f;
            f32 change = STEP_ANY;

            switch (Fighter_GetMotion(fighter)) {
                case 0x68:
                case 0x6B:
                case 0x6E:
                case 0x71:
                case 0x74:
                    Fighter_StepMotionTo(fighter, Fighter_GetMotion(fighter) + 2, 0);
                    fighter->chargeRate = 1.0f;
                    if (Fighter_GetMotionRate(fighter) < 0.5f) {
                        Fighter_SetBit(fighter, 9, 0x4000, 1);
                    }
                    if (Fighter_IsMotionNew(fighter)) {
                        Fighter_SetBit(fighter, 14, 0x40, 1);
                    }
                    break;
                case 0x6A:
                case 0x6D:
                case 0x70:
                case 0x73:
                case 0x76:
                    Fighter_StepMotion(fighter, 0);
                    fighter->stateFlags |= 1;
                    func_001FA380(fighter, 2.0f);
                    if (Fighter_IsBit(fighter, 4, 2)) {
                        speed = 0.0f;
                        Fighter_GetBody(fighter)->speed = speed;
                    }
                    if (Fighter_IsBit(fighter, 4, 0xC)) {
                        speed = 0.0f;
                        isAimed = 0;
                        change = GRAVITY;
                        if (Fighter_IsOnSomething(fighter)) {
                            Fighter_GetBody(fighter)->speed = speed;
                        }
                    }
                    break;
            }
            if (isAimed) {
                Fighter_Turn(fighter, 1, 9, TWO_PI, 1.0f);
            } else {
                Fighter_Turn(fighter, 5, 12, QUARTER_PI, 0.5f);
            }
            Fighter_SetDir(fighter, 3, 0.3f);
            Fighter_Move(fighter, speed, change);
            break;
        }
    }
}

/* States 0x6B, 0x72, 0x79, 0x7A: the state that follows, or -1. */
s32 FighterVanishDash_GetNext(Fighter *fighter) {
    if (fighter->stateFlags & 1) {
        if (Fighter_IsBit(fighter, 4, 2)) {
            if (Fighter_GetState(fighter) == 0x79 && FighterPad_IsPressed(fighter, 0)) {
                Fighter_AskState(fighter, 0x7A);
            }
            if (Fighter_IsMotionAtRate(fighter, 0.4f) && Fighter_GetNextState(fighter) != STATE_NONE) {
                Fighter_AskBlend(fighter, 0.15f);
                return Fighter_GetNextState(fighter);
            }
        }
        if (Fighter_IsBit(fighter, 2, 1)) {
            Fighter_AskBlend(fighter, 0.15f);
            return Fighter_GetNextWish(fighter);
        }
    }
    return STATE_NONE;
}

/* States 0x6B, 0x72, 0x79, 0x7A end. */
void FighterVanishDash_End(Fighter *fighter) {
}

/* States 0x74 and 0x75: a charged attack to one side (guess). */
void FighterSideSmash_Begin(Fighter *fighter) {
    s32 motion = 0;

    switch (Fighter_GetState(fighter)) {
        case 0x74:
            motion = 0x62;
            break;
        case 0x75:
            motion = 0x65;
            break;
    }
    Fighter_StartMotion(fighter, motion);
    Melee_FaceOther(fighter);
    Fighter_AskSound(fighter, 0x2E);
    fighter->unk147C[8]++;
}

/* States 0x74 and 0x75, each picture. */
void FighterSideSmash_Update(Fighter *fighter) {
    f32 speed = CHARGE_SPEED;
    f32 frame;

    switch (Fighter_GetMotion(fighter)) {
        case 0x62:
        case 0x65:
            Fighter_SetChargeSpeed(fighter);
            Fighter_StepMotionTo(fighter, Fighter_GetMotion(fighter) + 1, 0);
            break;
        case 0x63:
        case 0x66:
            Fighter_SetChargeSpeed(fighter);
            if (Fighter_StepMotionTo(fighter, Fighter_GetMotion(fighter) + 1, 0)) {
                Fighter_ShakeLarge(fighter, 1.0f, 0.3f);
            } else {
                if (!FighterPad_IsHeld(fighter, 1)) {
                    Fighter_SetNextMotion(fighter, Fighter_GetMotion(fighter) + 1);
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
        case 0x64:
        case 0x67:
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

/* States 0x74 and 0x75: the state that follows, or -1. */
s32 FighterSideSmash_GetNext(Fighter *fighter) {
    if (Fighter_IsBit(fighter, 4, 2)) {
        if (FighterPad_IsPressed(fighter, 0)) {
            Fighter_AskState(fighter, 0x49);
        }
    }
    if (Fighter_IsBit(fighter, 2, 1)) {
        if (Fighter_GetMotion(fighter) == MOTION_CANCEL && fighter->cancelButton >= 0) {
            s32 next = Fighter_GetAttackWish(fighter, 0x200);

            if (next != STATE_NONE) {
                return next;
            }
        }
        if (Fighter_GetNextState(fighter) != STATE_NONE) {
            Fighter_AskBlend(fighter, 0.1f);
            return Fighter_GetNextState(fighter);
        }
        Fighter_AskBlend(fighter, 0.15f);
        return Fighter_GetNextWish(fighter);
    }
    return STATE_NONE;
}

/* States 0x74 and 0x75 end. */
void FighterSideSmash_End(Fighter *fighter) {
}

/* State 0 is left at once. */
s32 FighterStart_GetNext(Fighter *fighter) {
    return 6;
}

/* State 1: the state that follows. */
s32 FighterReset_GetNext(Fighter *fighter) {
    return Fighter_IsBit(fighter, 9, 0x2000000) ? 0x20 : 6;
}

/* State 2: the state that follows. */
s32 FighterRestart_GetNext(Fighter *fighter) {
    FighterFx_SetBits(fighter, 0x20);
    Fighter_SkipBlend(fighter);
    Fighter_SetBit(fighter, 9, 0x200, 1);
    Fighter_SetBit(fighter, 1, 0x20000, 1);
    Fighter_SetBit(fighter, 14, 0x40, 1);
    Fighter_SetBit(fighter, 9, 0x20, 1);
    return 6;
}

/* Before a state begins: turns the fighter to the angles that were asked for (guess). */
void Fighter_TakeAskedAngles(Fighter *fighter) {
    if (Fighter_IsBit(fighter, 6, 1)) {
        Fighter_SetAngles(fighter, fighter->askedYaw, fighter->askedPitch);
    }
}

/* Before each picture of a state. */
void Fighter_OnStateUpdate(Fighter *fighter) {
}
