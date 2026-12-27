#include "common.h"
#include "battle/battle_work.h"
#include "battle/chara.h"
#include "battle/fighter.h"
#include "sys/vu0.h"

/*
 * The state a fighter is forced into, and what it does while it is hit, thrown away or on its way back (guess): the
 * states 0x81, 0x8E to 0xAB. The table gFighterStates has four functions for each state: begin, each
 * picture, choose the state that follows (or -1), end.
 */

#ifdef BT2_PC
s32 DebugAttack_GetState(Fighter *fighter); /* debug_attack.c */
#endif

#define PI 3.1415926f
#define TWO_PI 6.2831853f
#define QUARTER_PI 0.78539816f

#define GRAVITY 0.9259259f /* added to the speed in each picture */
#define STATE_NONE -1
#define LANDING_TIME 4.4999998f /* pictures (guess) */
#define TOUCH_ANGLE 1.2217303f /* 70 degrees */

/* The rest of FighterBody.unkC4. */
#define BODY_C4(body) (*(f32 *)&(body)->unkC4)

void Fighter_StartMotion(Fighter *fighter, s32 motion); /* starts a motion */
void Fighter_SetNextMotion(Fighter *fighter, s32 motion);
void Fighter_AskBlend(Fighter *fighter, f32 arg1);
s32 Fighter_StepMotion(Fighter *fighter, s32 flags);
u8 Fighter_StepMotionTo(Fighter *fighter, s32 next, s32 flags);
void Fighter_StepMotionLoop(Fighter *fighter, s32 flags);
s32 Fighter_IsMotionOver(Fighter *fighter, s32 motion);
f32 Fighter_GetMotionRate(Fighter *fighter); /* the picture of the motion as a part of its length */
void Fighter_SetMotionSpeed(Fighter *fighter, f32 speed);
void FighterView_Shake(Fighter *fighter, f32 power, f32 time);
s32 Fighter_TakeHealth(Fighter *fighter, s32 value, s32 bits); /* gives the damage */
s32 Fighter_HasKi(Fighter *fighter, s32 value);           /* it has that much ki */
s32 Fighter_TakeKi(Fighter *fighter, s32 value, s32 isForced); /* takes ki away */
f32 Fighter_GetHealthRate(Fighter *fighter);
void FighterFx_SetBits(Fighter *fighter, u64 bits);
s32 FighterPad_IsPressed(Fighter *fighter, s32 button); /* just pressed (guess) */
s32 FighterPad_IsHeld(Fighter *fighter, s32 button); /* held (guess) */
f32 Side_GetHeight(s32 side);                     /* the height of the fighter */
void Side_ShakeViewNear(f32 *pos, f32 near, f32 far, f32 power, f32 time);
void Side_ShakePadNear(f32 *pos, f32 near, f32 far, f32 power, f32 time);
void Fighter_AskSound(Fighter *fighter, s32 num); /* a sound */
void Sound_StopBattle(s32 id);
void Fighter_AskCry(Fighter *fighter, s32 num);
f32 Angle_Wrap(f32 angle); /* brings it between -pi and pi */
s32 Fighter_GetTechNum(Fighter *fighter);
s32 Fighter_IsDown(Fighter *fighter); /* no health left */
s32 Fighter_CanAct(Fighter *fighter);
s32 Fight_IsRingStage(void);    /* the fight is on stage 4 */
s32 FightClock_Mod(s32 num); /* the clock of the fight modulo that */
void Fighter_Shake(Fighter *fighter, f32 power, f32 time); /* shakes the controller (guess) */
void Fighter_Say(Fighter *fighter, s32 num);
void Fighter_Turn(Fighter *fighter, s32 yawKind, s32 pitchKind, f32 max, f32 rate); /* turns it */
void Fighter_SetAngles(Fighter *fighter, f32 yaw, f32 pitch);
void Fighter_SetDir(Fighter *fighter, s32 kind, f32 rate);
void Fighter_Move(Fighter *fighter, f32 to, f32 step);
void Fighter_Fall(Fighter *fighter);
void Fighter_StopFall(Fighter *fighter);
void Fighter_SlideAlongBorder(Fighter *fighter, s32 isBack);
f32 Fighter_GetGroundDist(Fighter *fighter); /* height above the ground */
f32 Fighter_GetLandTime(Fighter *fighter);
s32 Fighter_GetOldState(Fighter *fighter);            /* the state before this one */
s32 FighterState_Join(s32 state, s32 subState);     /* both in one number */
s32 Fighter_IsTouchingGround(Fighter *fighter, f32 angle); /* it comes against the ground */
s32 Fighter_IsTouchingWall(Fighter *fighter, f32 angle); /* it comes against a wall */
s32 Fighter_IsBackward(Fighter *fighter, u8 isKept);
s32 Fighter_GetWish(Fighter *fighter, s32 mask); /* what its buttons ask for (guess) */
s32 Fighter_GetNextWish(Fighter *fighter);           /* what it does without a wish (guess) */
s32 Fighter_GetRiseState(Fighter *fighter);
s32 Fighter_GetAttackWish(Fighter *fighter, s32 mask);
s32 Fighter_GetReactState(Fighter *fighter, s32 arg1);
s32 Fighter_GetRecoverWish(Fighter *fighter, u8 isHeld);
s32 CharaInfo_GetFlags30(Fighter *fighter);
s32 CharaInfo_GetFlags34(Fighter *fighter); /* bits of what the character can do (guess) */
s32 CharaInfo_GetCounterKind(Fighter *fighter, s32 arg1);
s32 CharaInfo_GetRecoverKi(Fighter *fighter); /* ki (guess) */
void Fighter_FallFree(Fighter *fighter);
void Fighter_StepFall(Fighter *fighter, f32 to, f32 step);
f32 Vec_Length(f32 *v);           /* length */

/* The state it is forced into by what happened to it, or -1. */
s32 Fighter_GetForcedState(Fighter *fighter) {
    s32 next;

    if (fighter->unk1014) {
        return STATE_NONE;
    }
#ifdef BT2_PC
    next = DebugAttack_GetState(fighter);
    if (next != STATE_NONE) {
        return next;
    }
#endif
    if (Fighter_IsBit(fighter, 7, 0x400)) {
        switch (Fighter_GetTechNum(fighter)) {
            case 2:
                return 0xE0;
            case 3:
                return 0xE1;
            case 4:
                return 0xE2;
        }
    }
    if (Fighter_IsBit(fighter, 7, 0x4000)) {
        return 0xE4;
    }
    next = Fighter_GetReactState(fighter, fighter->react);
    if (next != STATE_NONE) {
        return next;
    }
    if (Fighter_IsBit(fighter, 11, 1)) {
        return 3;
    }
    if (Fighter_IsBit(fighter, 11, 4)) {
        return 4;
    }
    if (Fighter_IsBit(fighter, 11, 0x10)) {
        return 5;
    }
    if (Fighter_IsBit(fighter, 4, 0x200000)) {
        return 0x9E;
    }
    if (Fighter_IsBit(fighter, 4, 0x400000)) {
        return 0x3B;
    }
    if (Fighter_IsBit(fighter, 4, 0x4000)) {
        return 0x3C;
    }
    if (Fighter_IsBit(fighter, 4, 0x8000)) {
        return 0x3D;
    }
    if (Fighter_IsBit(fighter, 4, 0x10000)) {
        return 0x3E;
    }
    if (Fighter_IsBit(fighter, 4, 0x20000)) {
        return 0x3F;
    }
    if (Fighter_IsBit(fighter, 4, 0x40000)) {
        return 0x40;
    }
    if (Fighter_IsBit(fighter, 4, 0x80000)) {
        return CharaInfo_GetFlags30(fighter) & 2 ? 0x47 : 0x43;
    }
    if (Fighter_IsBit(fighter, 4, 0x10000000)) {
        return 0x81;
    }
    if (Fighter_CanAct(fighter)) {
        if (Fighter_IsBit(fighter, 4, 0x20000000)) {
            Fighter_SetBit(fighter, 0, 2, 1);
            if (FighterPad_IsHeld(fighter, 14)) {
                return 0x1C;
            }
            if (FighterPad_IsHeld(fighter, 15)) {
                return 0x1D;
            }
            return 0x1F;
        }
        if (Fighter_IsBit(fighter, 4, 0x80000000)) {
            Fighter_SetBit(fighter, 0, 2, 1);
            if (FighterPad_IsHeld(fighter, 14)) {
                return 0x1C;
            }
            if (FighterPad_IsHeld(fighter, 15)) {
                return 0x1D;
            }
            return FightClock_Mod(2) ? 0x1C : 0x1D;
        }
        if (Fighter_IsBit(fighter, 4, 0x40000000)) {
            s32 state;

            Fighter_SetBit(fighter, 0, 2, 1);
            state = FightClock_Mod(2) ? 0x1C : 0x1D;
            if (FighterPad_IsHeld(fighter, 14)) {
                state = 0x1C;
            }
            if (FighterPad_IsHeld(fighter, 15)) {
                state = 0x1D;
            }
            if (Fight_IsRingStage()) {
                state = FighterState_Join(state, 0x5C);
            } else {
                state = FighterState_Join(state, 0x5B);
            }
            return state;
        }
    }
    return STATE_NONE;
}

/* Called when a state begins; does nothing. */
void Fighter_OnStateBegin(Fighter *fighter, s32 state) {
}

/* The next of several alike motions, each in its turn. */
s32 Fighter_NextVariant(Fighter *fighter, s32 num) {
    if (num < 2) {
        return 0;
    }
    fighter->unkB50++;
    fighter->unkB50 %= num;
    return fighter->unkB50;
}

/* States 0x8E to 0x94, 0x9E, 0xA2, 0xA3: it is hit and stays where it is (guess). */
void FighterFlinch_Begin(Fighter *fighter) {
    s32 motion = 0xAD;

    switch (Fighter_GetState(fighter)) {
        case 0x8E:
            if (Fighter_IsBackward(fighter, 1)) {
                motion = Fighter_NextVariant(fighter, 4) + 0xB1;
            } else {
                motion = Fighter_NextVariant(fighter, 4) + 0xAD;
            }
            break;
        case 0x8F:
            if (Fighter_IsBackward(fighter, 1)) {
                motion = Fighter_NextVariant(fighter, 4) + 0xB9;
            } else {
                motion = Fighter_NextVariant(fighter, 4) + 0xB5;
            }
            break;
        case 0x90:
            motion = Fighter_IsBackward(fighter, 1) ? 0xC0 : 0xC2;
            break;
        case 0x91:
            motion = Fighter_IsBackward(fighter, 1) ? 0xC0 : 0xC3;
            break;
        case 0x92:
            motion = Fighter_IsBackward(fighter, 1) ? 0xC0 : 0xBF;
            break;
        case 0x93:
            motion = Fighter_IsBackward(fighter, 1) ? 0xC0 : 0xC1;
            break;
        case 0x94:
            if (Fighter_IsBackward(fighter, 1)) {
                motion = 0xC0;
            } else {
                motion = Fighter_NextVariant(fighter, 2) + 0xC4;
            }
            break;
        case 0x9E:
            motion = 0xF0;
            break;
        case 0xA2:
            motion = 0xF1;
            break;
        case 0xA3:
            motion = 0xF2;
            break;
    }
    Fighter_StartMotion(fighter, motion);
    Fighter_GetBody(fighter)->speed = 0.0f;
    BODY_C4(Fighter_GetBody(fighter)) = 0.0f;
}

/* The same states, each picture. */
void FighterFlinch_Update(Fighter *fighter) {
    Fighter_StepMotion(fighter, 0);
    Fighter_Turn(fighter, 5, 12, QUARTER_PI, 0.3f);
    if (Fighter_IsBackward(fighter, 0)) {
        Fighter_SetDir(fighter, 2, 0.3f);
    } else {
        Fighter_SetDir(fighter, 4, 0.3f);
    }
    Fighter_Move(fighter, 0.0f, GRAVITY);
    Fighter_Fall(fighter);
    Fighter_SetBit(fighter, 9, 0x200, 1);
    Fighter_SetBit(fighter, 6, 4, 1);
    Fighter_SetBit(fighter, 6, 8, 1);
    Fighter_SetBit(fighter, 3, 0x2000, 1);
    Fighter_SetBit(fighter, 3, 0x4000, 1);
    Fighter_SetBit(fighter, 1, 0x400000, 1);
    if (Fighter_IsBit(fighter, 0, 4) && Vec_Length(Fighter_GetBody(fighter)->move) > 1.8518516f) {
        FighterFx_SetBits(fighter, 0x800000000);
    }
    if (Fighter_IsBit(fighter, 0, 0x100)) {
        Fighter_SetBit(fighter, 0, 2, 1);
    }
    if (Fighter_IsBit(fighter, 0, 4)) {
        Fighter_SetBit(fighter, 0, 2, 0);
    }
}

/* The same states: the state that follows, or -1. */
s32 FighterFlinch_GetNext(Fighter *fighter) {
    s32 next = Fighter_GetWish(fighter, 0x200000);

    if (next != STATE_NONE) {
        Fighter_AskBlend(fighter, 0.15f);
        return next;
    }
    if (Fighter_IsBit(fighter, 2, 1)) {
        Fighter_AskBlend(fighter, 0.15f);
        return Fighter_GetNextWish(fighter);
    }
    return STATE_NONE;
}

/* The same states end. */
void FighterFlinch_End(Fighter *fighter) {
    Fighter_SetBit(fighter, 2, 0x100, 1);
    fighter->unkB84 = 30;
}

/* States 0x81, 0x9C, 0x9D: it is stunned (guess); a button shortens it. */
void FighterDaze_Begin(Fighter *fighter) {
    s32 motion = 0xBD;

    switch (Fighter_GetState(fighter)) {
        case 0x9C:
            motion = Fighter_IsBackward(fighter, 1) ? 0xBE : 0xBD;
            break;
        case 0x9D:
            motion = 0xC7;
            break;
        case 0x81:
            motion = 0xAB;
            break;
    }
    Fighter_StartMotion(fighter, motion);
    Fighter_GetBody(fighter)->speed = 0.0f;
    BODY_C4(Fighter_GetBody(fighter)) = 0.0f;
}

/* States 0x81, 0x9C, 0x9D, each picture. */
void FighterDaze_Update(Fighter *fighter) {
    if (!Fighter_IsDown(fighter)) {
        if (Fighter_GetState(fighter) == 0x9C) {
            if (FighterPad_IsPressed(fighter, 24)) {
                Fighter_SetMotionSpeed(fighter, 4.0f);
            } else if (Fighter_GetMotionRate(fighter) > 0.2f) {
                Fighter_SetMotionSpeed(fighter, ((1.0f - fighter->reactForce) * 0.5f + 0.5f) * 2.0f);
            }
        } else if (FighterPad_IsPressed(fighter, 24)) {
            Fighter_SetMotionSpeed(fighter, 4.0f);
        }
    }
    Fighter_StepMotion(fighter, 0);
    Fighter_Turn(fighter, 5, 12, QUARTER_PI, 0.3f);
    if (Fighter_IsBackward(fighter, 0)) {
        Fighter_SetDir(fighter, 2, 0.3f);
    } else {
        Fighter_SetDir(fighter, 4, 0.3f);
    }
    Fighter_Move(fighter, 0.0f, GRAVITY);
    Fighter_Fall(fighter);
    Fighter_SetBit(fighter, 9, 0x200, 1);
    Fighter_SetBit(fighter, 6, 4, 1);
    Fighter_SetBit(fighter, 6, 8, 1);
    Fighter_SetBit(fighter, 3, 0x2000, 1);
    Fighter_SetBit(fighter, 3, 0x4000, 1);
    Fighter_SetBit(fighter, 1, 0x400000, 1);
    Fighter_SetBit(fighter, 15, 1, 1);
    if (Fighter_IsBit(fighter, 0, 0x100)) {
        Fighter_SetBit(fighter, 0, 2, 1);
    }
    if (Fighter_IsBit(fighter, 0, 4)) {
        Fighter_SetBit(fighter, 0, 2, 0);
    }
}

/* States 0x81, 0x9C, 0x9D: the state that follows, or -1. */
s32 FighterDaze_GetNext(Fighter *fighter) {
    s32 next = Fighter_GetWish(fighter, 0x200000);

    if (next != STATE_NONE) {
        Fighter_AskBlend(fighter, 0.15f);
        return next;
    }
    if (Fighter_IsBit(fighter, 2, 1)) {
        Fighter_AskBlend(fighter, 0.15f);
        return Fighter_GetNextWish(fighter);
    }
    return STATE_NONE;
}

/* States 0x81, 0x9C, 0x9D end. */
void FighterDaze_End(Fighter *fighter) {
    fighter->unkB84 = 30;
}

/* States 0x97, 0x98, 0xA4: it is thrown back (guess). */
void FighterKnockBack_Begin(Fighter *fighter) {
    s32 motion = 0;

    switch (Fighter_GetState(fighter)) {
        case 0x97:
            motion = Fighter_IsBackward(fighter, 1) ? 0xCB : 0xCA;
            Fighter_SetBit(fighter, 0, 2, 0);
            break;
        case 0x98:
            motion = 0xD4;
            if (Fighter_IsBackward(fighter, 1)) {
                Fighter_GetBody(fighter)->angle[1] = Angle_Wrap(Fighter_GetBody(fighter)->angle[1] + PI);
                Fighter_GetBody(fighter)->yaw = Angle_Wrap(Fighter_GetBody(fighter)->yaw + PI);
                Fighter_GetBody(fighter)->pitch = -Fighter_GetBody(fighter)->pitch;
            }
            Fighter_SetBit(fighter, 0, 2, 0);
            break;
        case 0xA4:
            motion = Fighter_IsBackward(fighter, 1) ? 0x194 : 0x193;
            break;
    }
    Fighter_StartMotion(fighter, motion);
}

/* States 0x97, 0x98, 0xA4, each picture. */
void FighterKnockBack_Update(Fighter *fighter) {
    f32 speed;

    Fighter_StepMotion(fighter, 0);
    speed = 0.0f;
    switch (Fighter_GetState(fighter)) {
        case 0x97:
            speed = 4.6296296f;
            break;
        case 0x98:
            speed = 4.6296296f;
            break;
        case 0xA4:
            break;
    }
    Fighter_Turn(fighter, 5, 13, QUARTER_PI, 0.3f);
    if (Fighter_IsBackward(fighter, 0)) {
        Fighter_SetDir(fighter, 3, 0.3f);
    } else {
        Fighter_SetDir(fighter, 5, 0.3f);
    }
    Fighter_Move(fighter, speed, GRAVITY);
    Fighter_StopFall(fighter);
    Fighter_SetBit(fighter, 9, 0x200, 1);
    Fighter_SetBit(fighter, 6, 4, 1);
    Fighter_SetBit(fighter, 6, 8, 1);
    Fighter_SetBit(fighter, 16, 0x100000, 1);
    FighterFx_SetBits(fighter, 0x100000000000);
    if (Fighter_IsBit(fighter, 0, 0x100)) {
        Fighter_SetBit(fighter, 0, 2, 1);
    }
    if (Fighter_IsBit(fighter, 0, 4)) {
        Fighter_SetBit(fighter, 0, 2, 0);
    }
}

/* States 0x97, 0x98, 0xA4: the state that follows, or -1. */
s32 FighterKnockBack_GetNext(Fighter *fighter) {
    if (Fighter_GetMotionRate(fighter) > 0.5f && Fighter_IsTouchingWall(fighter, 1.2217303f)) {
        if (fighter->chara->contact.poly.flags & 0x40) {
            return Fighter_CanAct(fighter) ? 0x9B : 0xA9;
        }
        if (Fighter_CanAct(fighter) && !Fighter_IsBit(fighter, 1, 0x80000) && FighterPad_IsHeld(fighter, 8)) {
            return 0x2A;
        }
        Fighter_TakeHealth(fighter, 300, 0);
        Fighter_SetBit(fighter, 6, 0x10, 1);
        FighterView_Shake(fighter, 3.0f, 0.1f);
        Fighter_Shake(fighter, 0.8f, 0.1f);
        return 0xA9;
    }
    if (Fighter_GetMotionRate(fighter) > 0.7f && !Fighter_IsBit(fighter, 0, 4)) {
        Fighter_AskBlend(fighter, 0.15f);
        if (Fight_IsRingStage() && Fighter_CanAct(fighter)) {
            return 0x26;
        }
        return 0x21;
    }
    if (Fighter_IsBit(fighter, 2, 1)) {
        Fighter_AskBlend(fighter, 0.15f);
        if (Fighter_CanAct(fighter) && !Fighter_IsBit(fighter, 1, 0x80000)) {
            if (FighterPad_IsHeld(fighter, 12)) {
                Fighter_SetBit(fighter, 0, 2, 1);
                return 0x28;
            }
            if (FighterPad_IsHeld(fighter, 13)) {
                return 0x27;
            }
        }
        return 0xA6;
    }
    return STATE_NONE;
}

/* States 0x97, 0x98, 0xA4 end. */
void FighterKnockBack_End(Fighter *fighter) {
}

/* State 0x95: it is thrown up and falls down again (guess). */
void FighterLaunch_Begin(Fighter *fighter) {
    Fighter_StartMotion(fighter, 0xEB);
    Fighter_AskBlend(fighter, 0.15f);
    BODY_C4(Fighter_GetBody(fighter)) = (fighter->reactForce * 0.3f + 0.7f) * -11.11111f;
    Fighter_SetBit(fighter, 0, 2, 0);
}

/* State 0x95, each picture. */
void FighterLaunch_Update(Fighter *fighter) {
    Fighter_Fall(fighter);
    switch (Fighter_GetMotion(fighter)) {
        case 0xEB:
            Fighter_StepMotionLoop(fighter, 0);
            if (BODY_C4(Fighter_GetBody(fighter)) > 0.0f) {
                Fighter_SetNextMotion(fighter, 0xEC);
                Fighter_AskBlend(fighter, 0.4f);
            }
            break;
        case 0xEC:
            Fighter_StepMotionLoop(fighter, 0);
            break;
    }
    Fighter_Turn(fighter, 5, 12, QUARTER_PI, 0.3f);
    if (Fighter_IsBackward(fighter, 1)) {
        Fighter_SetDir(fighter, 2, 0.3f);
    } else {
        Fighter_SetDir(fighter, 4, 0.3f);
    }
    Fighter_Move(fighter, 4.6296296f, GRAVITY);
    Fighter_SetBit(fighter, 6, 4, 1);
    Fighter_SetBit(fighter, 6, 8, 1);
    FighterFx_SetBits(fighter, 0x100000000000);
}

/* State 0x95: the state that follows, or -1. */
s32 FighterLaunch_GetNext(Fighter *fighter) {
    if (Fighter_GetMotion(fighter) == 0xEC) {
        if (Fighter_GetLandTime(fighter) < 2.0f || Fighter_IsTouchingGround(fighter, -TWO_PI)) {
            if (!Fight_IsRingStage() || fighter->chara->contact.ground.y < -10.0f) {
                if (Fighter_CanAct(fighter) && !Fighter_IsBit(fighter, 1, 0x80000) && FighterPad_IsHeld(fighter, 8)) {
                    return CharaInfo_GetFlags30(fighter) & 0x1000 ? 0x27 : 0x29;
                }
                Fighter_Say(fighter, 0);
                return 0xA7;
            }
            if (Fighter_IsBit(fighter, 0, 0x8000)) {
                Fighter_Say(fighter, 0);
                return 0xA7;
            }
        }
        if (Fighter_IsTouchingWall(fighter, -TWO_PI)) {
            if (fighter->chara->contact.poly.flags & 0x40) {
                return Fighter_CanAct(fighter) ? 0x9B : 0xA9;
            }
            if (Fighter_IsBackward(fighter, 1)) {
                if (Fighter_CanAct(fighter) && !Fighter_IsBit(fighter, 1, 0x80000) && FighterPad_IsHeld(fighter, 8)) {
                    return CharaInfo_GetFlags30(fighter) & 0x1000 ? 0x27 : 0x29;
                }
                Fighter_Say(fighter, 0);
                return 0xA7;
            }
            if (Fighter_CanAct(fighter) && !Fighter_IsBit(fighter, 1, 0x80000) && FighterPad_IsHeld(fighter, 8)) {
                return 0x2A;
            }
            return 0xA9;
        }
        if (Fighter_IsBit(fighter, 0, 0x100)) {
            Fighter_SetBit(fighter, 0, 2, 1);
            Fighter_AskBlend(fighter, 0.15f);
            return 0x20;
        }
        if (Fighter_IsBit(fighter, 0, 0x20) && Fighter_CanAct(fighter)) {
            Fighter_AskBlend(fighter, 0.15f);
            return 0x26;
        }
        if (Fight_IsRingStage() && Fighter_IsBit(fighter, 0, 0x40) && Fighter_CanAct(fighter)) {
            return 0x26;
        }
    }
    if (fighter->stateTime >= 16 && FighterPad_IsPressed(fighter, 2) && Fighter_CanAct(fighter)) {
        if (FighterPad_IsHeld(fighter, 13) && Fighter_HasKi(fighter, 10000)) {
            Fighter_TakeKi(fighter, 10000, 0);
            Fighter_SetBit(fighter, 0, 2, 1);
            Fighter_AskBlend(fighter, 0.15f);
            return 0x26;
        }
        if (FighterPad_IsHeld(fighter, 12)) {
            Fighter_SetBit(fighter, 0, 2, 1);
            Fighter_AskBlend(fighter, 0.15f);
            switch (CharaInfo_GetCounterKind(fighter, 0)) {
                case 0:
                case 1:
                    return 0x66;
                case 2:
                    return 0x68;
                case 3:
                    return 0x67;
            }
        }
    }
    return STATE_NONE;
}

/* State 0x95 ends. */
void FighterLaunch_End(Fighter *fighter) {
}

/* State 0x96: it is hit up into the air (guess). */
void FighterCrumple_Begin(Fighter *fighter) {
    Fighter_StartMotion(fighter, 0xED);
    if (Fighter_IsBackward(fighter, 1)) {
        Fighter_SetAngles(fighter, fighter->hitYaw, 0.0f);
    } else {
        Fighter_SetAngles(fighter, Angle_Wrap(fighter->hitYaw + PI), 0.0f);
    }
}

/* State 0x96, each picture. */
void FighterCrumple_Update(Fighter *fighter) {
    if (!Fighter_IsDown(fighter)) {
        if (FighterPad_IsPressed(fighter, 24)) {
            Fighter_SetMotionSpeed(fighter, 4.0f);
        } else if (Fighter_GetMotionRate(fighter) > 0.2f) {
            Fighter_SetMotionSpeed(fighter, ((1.0f - fighter->reactForce) * 0.5f + 0.5f) * 2.0f);
        }
    }
    switch (Fighter_GetMotion(fighter)) {
        case 0xED:
            Fighter_StepMotionTo(fighter, 0xEE, 0);
            break;
        case 0xEE:
            Fighter_StepMotion(fighter, 0);
            break;
    }
    Fighter_Turn(fighter, 5, 12, QUARTER_PI, 0.3f);
    if (Fighter_IsBackward(fighter, 1)) {
        Fighter_SetDir(fighter, 2, 0.3f);
    } else {
        Fighter_SetDir(fighter, 4, 0.3f);
    }
    Fighter_Move(fighter, 0.4629629f, GRAVITY);
    Fighter_Fall(fighter);
    Fighter_SetBit(fighter, 6, 4, 1);
    Fighter_SetBit(fighter, 6, 8, 1);
    Fighter_SetBit(fighter, 15, 1, 1);
    if (Fighter_IsBit(fighter, 0, 0x100)) {
        Fighter_SetBit(fighter, 0, 2, 1);
    }
    if (Fight_IsRingStage() && Fighter_IsBit(fighter, 0, 0x40)) {
        Fighter_SetBit(fighter, 0, 2, 1);
    }
}

/* State 0x96: the state that follows, or -1. */
s32 FighterCrumple_GetNext(Fighter *fighter) {
    if (Fighter_IsMotionOver(fighter, 0xEE)) {
        Fighter_AskBlend(fighter, 0.15f);
        if (Fighter_IsBit(fighter, 0, 2)) {
            return Fighter_CanAct(fighter) ? 0x26 : 0x21;
        }
        if (Fighter_CanAct(fighter) && !Fighter_IsBit(fighter, 1, 0x80000)) {
            s32 next = STATE_NONE;

            if (FighterPad_IsHeld(fighter, 13)) {
                next = 0x27;
            }
            if (FighterPad_IsHeld(fighter, 12)) {
                next = CharaInfo_GetFlags30(fighter) & 0x1000 ? 0x27 : 0x29;
            }
            if (FighterPad_IsHeld(fighter, 14)) {
                next = 0x23;
            }
            if (FighterPad_IsHeld(fighter, 15)) {
                next = 0x24;
            }
            if (next >= 0) {
                if (Fighter_IsBackward(fighter, 1)) {
                    Fighter_GetBody(fighter)->yaw = Angle_Wrap(Fighter_GetBody(fighter)->yaw + PI);
                }
                return next;
            }
        }
        return 0xA6;
    }
    return STATE_NONE;
}

/* State 0x96 ends. */
void FighterCrumple_End(Fighter *fighter) {
}

/* State 0x99: it flies away from a hard hit (guess); a button brakes it. */
void FighterBlowAway_Begin(Fighter *fighter) {
    if (Fighter_IsBackward(fighter, 1)) {
        Fighter_StartMotion(fighter, 0xD3);
    } else {
        Fighter_StartMotion(fighter, 0xD2);
    }
    Fighter_SetBit(fighter, 0, 2, 1);
    fighter->step = 50;
    if (Fight_IsRingStage()) {
        fighter->step = (1.0f - Fighter_GetHealthRate(fighter)) * 50.0f;
    }
    BODY_C4(Fighter_GetBody(fighter)) = 0.0f;
    Fighter_AskSound(fighter, 0x48);
}

/* State 0x99, each picture. */
void FighterBlowAway_Update(Fighter *fighter) {
    s32 *time = &fighter->step;
    s32 *count = &fighter->unk8C4;
    f32 speed = 0.0f;
    f32 step = 0.0f;
    s32 isBack;
    f32 turn;
    f32 rate;

    switch (Fighter_GetMotion(fighter)) {
        case 0xD2:
        case 0xD3:
            Fighter_StepMotionLoop(fighter, 0);
            speed = 9.259259f;
            step = 10000.0f;
            if (Fight_IsRingStage()) {
                speed = ((1.0f - Fighter_GetHealthRate(fighter)) * 0.5f + 0.5f) * speed;
            }
            (*time)--;
            if (*time < 0) {
                if (Fighter_CanAct(fighter) && !Fighter_IsBit(fighter, 1, 0x40000) &&
                    (FighterPad_IsHeld(fighter, 8) || Fight_IsRingStage())) {
                    Fighter_SetNextMotion(fighter, Fighter_GetMotion(fighter) == 0xD2 ? 0xF9 : 0xFA);
                } else {
                    fighter->stateFlags |= 1;
                }
            } else if ((CharaInfo_GetFlags34(fighter) & 0x1000) && !Fighter_IsBit(fighter, 1, 0x40000) &&
                       Fighter_CanAct(fighter)) {
                Fighter_SetBit(fighter, 15, 1, 1);
                if (FighterPad_IsPressed(fighter, 24)) {
                    (*count)++;
                    if (*count >= (s32)((1.0f - Fighter_GetHealthRate(fighter)) * 10.0f) + 5) {
                        Fighter_SetNextMotion(fighter, Fighter_GetMotion(fighter) == 0xD2 ? 0x1A6 : 0x1A7);
                        Fighter_GetBody(fighter)->speed *= 0.5f;
                        speed = Fighter_GetBody(fighter)->speed;
                        Fighter_AskSound(fighter, 0x1F);
                    }
                }
            }
            if (fighter->stateTime > 4.4999997f && Fighter_CanAct(fighter) &&
                Fighter_HasKi(fighter, CharaInfo_GetRecoverKi(fighter))) {
                if (FighterPad_IsHeld(fighter, 12)) {
                    Fighter_SetBit(fighter, 1, 0x8000, 1);
                } else if (FighterPad_IsHeld(fighter, 13)) {
                    Fighter_SetBit(fighter, 1, 0x4000, 1);
                }
            }
            Fighter_SetBit(fighter, 1, 0x1000, 1);
            Fighter_SetBit(fighter, 1, 0x2000000, 1);
            FighterFx_SetBits(fighter, 0x100000000000);
            if (fighter->stateTime > 0) {
                Fighter_SlideAlongBorder(fighter, Fighter_IsBackward(fighter, 0));
            }
            break;
        case 0xF9:
            Fighter_StepMotionTo(fighter, 0xFB, 0);
            speed = 0.0f;
            step = 0.46296293f;
            break;
        case 0xFA:
            Fighter_StepMotionTo(fighter, 0xFC, 0);
            speed = 0.0f;
            step = 0.46296293f;
            break;
        case 0xFB:
        case 0xFC:
        case 0x1A6:
        case 0x1A7:
            Fighter_StepMotion(fighter, 0);
            Fighter_SetBit(fighter, 0, 2, 1);
            speed = 0.0f;
            step = 0.46296293f;
            break;
    }
    isBack = Fighter_IsBackward(fighter, 0) != 0;
    Fighter_Turn(fighter, 5, 13, QUARTER_PI, 0.3f);
    if (isBack) {
        Fighter_SetDir(fighter, 3, 0.3f);
    } else {
        Fighter_SetDir(fighter, 5, 0.3f);
    }
    Fighter_Move(fighter, speed, step);
    Fighter_Fall(fighter);
    Fighter_SetBit(fighter, 9, 0x200, 1);
    Fighter_SetBit(fighter, 1, 0x800, 1);
    Fighter_SetBit(fighter, 6, 4, 1);
    Fighter_SetBit(fighter, 6, 8, 1);
    rate = 0.0f;
    turn = Fighter_GetBody(fighter)->pitch;
    switch (Fighter_GetMotion(fighter)) {
        case 0xD2:
        case 0xD3:
            rate = 1.0f;
            break;
        case 0xF9:
        case 0xFA:
        case 0x1A6:
        case 0x1A7:
            rate = 1.0f - Fighter_GetMotionRate(fighter);
            break;
        case 0xFB:
        case 0xFC:
            break;
    }
    Fighter_GetBody(fighter)->lean = turn * rate;
}

/* State 0x99: the state that follows, or -1. */
s32 FighterBlowAway_GetNext(Fighter *fighter) {
    if (fighter->stateFlags & 1) {
        Fighter_AskBlend(fighter, 0.3f);
        return 0x21;
    }
    switch (Fighter_GetMotion(fighter)) {
        case 0xD2:
        case 0xD3:
            if (Fighter_IsTouchingGround(fighter, 1.2217303f)) {
                if (fighter->stateTime > 4.4999997f && Fighter_CanAct(fighter) && !Fighter_IsBit(fighter, 1, 0x80000)) {
                    if (Fighter_IsBit(fighter, 1, 0x4000)) {
                        Fighter_TakeKi(fighter, CharaInfo_GetRecoverKi(fighter), 0);
                        return CharaInfo_GetFlags30(fighter) & 0x1000 ? 0x27 : 0x29;
                    }
                    if (Fighter_IsBit(fighter, 1, 0x8000)) {
                        Fighter_TakeKi(fighter, CharaInfo_GetRecoverKi(fighter), 0);
                        if (Fighter_IsBit(fighter, 0, 1)) {
                            return 0x2B;
                        }
                        return CharaInfo_GetFlags30(fighter) & 0x1000 ? 0x27 : 0x29;
                    }
                }
                Fighter_TakeHealth(fighter, 500, 0);
                Fighter_SetBit(fighter, 6, 0x10, 1);
                Side_ShakeViewNear(Fighter_GetBody(fighter)->pos, 100.0f, 1000.0f, 3.0f, 0.4f);
                Side_ShakePadNear(Fighter_GetBody(fighter)->pos, 100.0f, 1000.0f, 0.8f, 0.2f);
                return 0xA8;
            }
            if (Fighter_IsTouchingWall(fighter, 1.2217303f)) {
                if (fighter->chara->contact.poly.flags & 0x40) {
                    return Fighter_CanAct(fighter) ? 0x9B : 0xA9;
                }
                if (fighter->stateTime > 4.4999997f && Fighter_CanAct(fighter) && !Fighter_IsBit(fighter, 1, 0x80000)) {
                    if (Fighter_IsBit(fighter, 1, 0x4000)) {
                        Fighter_TakeKi(fighter, CharaInfo_GetRecoverKi(fighter), 0);
                        return 0x2A;
                    }
                    if (Fighter_IsBit(fighter, 1, 0x8000)) {
                        Fighter_TakeKi(fighter, CharaInfo_GetRecoverKi(fighter), 0);
                        if (!Fighter_IsBit(fighter, 0, 1)) {
                            return 0x2A;
                        }
                        return 0x2C;
                    }
                }
                Fighter_TakeHealth(fighter, 600, 0);
                Fighter_SetBit(fighter, 6, 0x10, 1);
                Side_ShakeViewNear(Fighter_GetBody(fighter)->pos, 100.0f, 1000.0f, 3.0f, 0.4f);
                Side_ShakePadNear(Fighter_GetBody(fighter)->pos, 100.0f, 1000.0f, 0.8f, 0.2f);
                return 0xA9;
            }
            if (Fighter_IsBit(fighter, 0, 8)) {
                VuVec out;
                VuVec way;

                sceVu0Normalize(out, Fighter_GetBody(fighter)->pos);
                sceVu0Normalize(way, Fighter_GetBody(fighter)->step);
                if (sceVu0InnerProduct(out, way) > 0.7f) {
                    return Fighter_CanAct(fighter) ? 0x9B : 0xA9;
                }
            }
            break;
        case 0xFB:
        case 0xFC:
            if (Fighter_GetMotionRate(fighter) > 0.4f) {
                s32 next = Fighter_GetAttackWish(fighter, 3);
                s32 wish;

                if (next != STATE_NONE) {
                    Fighter_AskBlend(fighter, 0.1f);
                    return next;
                }
                wish = Fighter_GetWish(fighter, 0x420000);
                if (wish != STATE_NONE) {
                    Fighter_AskBlend(fighter, 0.15f);
                    return wish;
                }
            }
        case 0x1A6:
        case 0x1A7:
            if (Fighter_IsBit(fighter, 2, 1)) {
                Fighter_AskBlend(fighter, 0.15f);
                return Fighter_GetNextWish(fighter);
            }
            break;
    }
    return STATE_NONE;
}

/* State 0x99 ends. */
void FighterBlowAway_End(Fighter *fighter) {
    Fighter_SetBit(fighter, 2, 0x100, 1);
    Sound_StopBattle(0x48);
}

/* State 0x9A: it slides over the ground (guess), longer after a stronger hit. */
void FighterSlide_Begin(Fighter *fighter) {
    if (Fighter_IsBackward(fighter, 1)) {
        if (Fighter_GetOldState(fighter) == 0x80) {
            Fighter_StartMotion(fighter, 0xD0);
        } else {
            Fighter_StartMotion(fighter, 0xCF);
        }
    } else {
        if (Fighter_GetOldState(fighter) == 0x80) {
            Fighter_StartMotion(fighter, 0xCD);
        } else {
            Fighter_StartMotion(fighter, 0xCC);
        }
    }
    fighter->step = fighter->reactForce * 15.0f;
    BODY_C4(Fighter_GetBody(fighter)) = 0.0f;
    Fighter_SetBit(fighter, 0, 2, 0);
}

/* State 0x9A, each picture. */
void FighterSlide_Update(Fighter *fighter) {
    s32 *time = &fighter->step;
    s32 isFlat = 1;
    f32 speed = 6.481481f;
    f32 step = 10000.0f;

    switch (Fighter_GetMotion(fighter)) {
        case 0xCC:
            Fighter_StepMotionTo(fighter, 0xCD, 0);
            FighterFx_SetBits(fighter, 0x100000000000);
            break;
        case 0xCF:
            Fighter_StepMotionTo(fighter, 0xD0, 0);
            FighterFx_SetBits(fighter, 0x100000000000);
            break;
        case 0xCD:
        case 0xD0:
            if (Fight_IsRingStage()) {
                speed *= (1.0f - Fighter_GetHealthRate(fighter)) * 0.5f + 0.5f;
            }
            if (*time > 0) {
                Fighter_StepMotionLoop(fighter, 0);
                (*time)--;
            } else {
                s32 next = Fighter_GetMotion(fighter) == 0xCD ? 0xCE : 0xD1;

                if (Fighter_CanAct(fighter) && !Fighter_IsBit(fighter, 1, 0x40000) &&
                    (FighterPad_IsHeld(fighter, 8) || Fight_IsRingStage())) {
                    next = Fighter_GetMotion(fighter) == 0xCD ? 0xFB : 0xFC;
                }
                Fighter_StepMotionTo(fighter, next, 0);
            }
            if (fighter->stateTime > 0) {
                Fighter_SlideAlongBorder(fighter, Fighter_IsBackward(fighter, 0));
            }
            FighterFx_SetBits(fighter, 0x100000000000);
            break;
        case 0xCE:
        case 0xD1:
            Fighter_StepMotion(fighter, 0);
            isFlat = 0;
            break;
        case 0xFB:
        case 0xFC:
            Fighter_StepMotion(fighter, 0);
            speed = 0.0f;
            step = 0.46296293f;
            Fighter_SetBit(fighter, 0, 2, 1);
            break;
    }
    Fighter_Turn(fighter, 5, 13, QUARTER_PI, 0.3f);
    if (Fighter_IsBackward(fighter, 0)) {
        Fighter_SetDir(fighter, 3, 0.3f);
    } else {
        Fighter_SetDir(fighter, 5, 0.3f);
    }
    Fighter_Move(fighter, speed, step);
    if (isFlat) {
        Fighter_StopFall(fighter);
    } else {
        Fighter_Fall(fighter);
    }
    Fighter_SetBit(fighter, 9, 0x200, 1);
    Fighter_SetBit(fighter, 1, 0x800, 1);
    Fighter_SetBit(fighter, 6, 4, 1);
    Fighter_SetBit(fighter, 6, 8, 1);
    if (Fighter_IsBit(fighter, 0, 0x100)) {
        Fighter_SetBit(fighter, 0, 2, 1);
    }
}

/* State 0x9A: the state that follows, or -1. */
s32 FighterSlide_GetNext(Fighter *fighter) {
    switch (Fighter_GetMotion(fighter)) {
        case 0xCE:
        case 0xD1:
            if (Fighter_GetGroundDist(fighter) > Side_GetHeight(fighter->side)) {
                if (Fighter_GetMotionRate(fighter) > 0.6f) {
                    Fighter_AskBlend(fighter, 0.15f);
                    return Fighter_GetRiseState(fighter);
                }
            } else if (Fighter_IsBit(fighter, 2, 1)) {
                Fighter_AskBlend(fighter, 0.15f);
                if (Fighter_CanAct(fighter) && !Fighter_IsBit(fighter, 1, 0x80000)) {
                    if (FighterPad_IsHeld(fighter, 12)) {
                        Fighter_SetBit(fighter, 0, 2, 1);
                        return 0x28;
                    }
                    if (FighterPad_IsHeld(fighter, 13)) {
                        return 0x27;
                    }
                }
                Fighter_AskCry(fighter, 2);
                return Fighter_GetRiseState(fighter);
            }
            break;
        case 0xFB:
        case 0xFC:
            if (Fighter_GetMotionRate(fighter) > 0.4f) {
                s32 next = Fighter_GetAttackWish(fighter, 3);
                s32 wish;

                if (next != STATE_NONE) {
                    Fighter_AskBlend(fighter, 0.1f);
                    return next;
                }
                wish = Fighter_GetWish(fighter, 0x420000);
                if (wish != STATE_NONE) {
                    Fighter_AskBlend(fighter, 0.15f);
                    return wish;
                }
            }
            if (Fighter_IsBit(fighter, 2, 1)) {
                Fighter_AskBlend(fighter, 0.15f);
                Fighter_SetBit(fighter, 0, 2, 1);
                return Fighter_GetNextWish(fighter);
            }
            break;
    }
    return STATE_NONE;
}

/* State 0x9A ends. */
void FighterSlide_End(Fighter *fighter) {
    Fighter_SetBit(fighter, 2, 0x100, 1);
}

/* States 0xA5 to 0xA8: it lies on the ground (guess), after a fall with a sound and dust. */
void FighterHitGround_Begin(Fighter *fighter) {
    s32 motion = 0;
    u64 bits = 0;
    s32 hit = -1;
    s32 isDown = 0;
    s32 fx = -1;
    s32 sound = -1;

    switch (Fighter_GetState(fighter)) {
        case 0xA5:
            motion = Fighter_IsBackward(fighter, 0) ? 0xC9 : 0xC8;
            Fighter_SetBit(fighter, 16, 0x8000000, 1);
            break;
        case 0xA6:
            motion = Fighter_IsBackward(fighter, 0) ? 0xDC : 0xDB;
            fx = 2;
            isDown = 1;
            bits = 0x2000000000;
            break;
        case 0xA7:
            motion = Fighter_IsBackward(fighter, 0) ? 0xDE : 0xDD;
            hit = 0;
            fx = 3;
            isDown = 1;
            bits = 0x2000000000;
            break;
        case 0xA8:
            motion = Fighter_IsBackward(fighter, 0) ? 0xE0 : 0xDF;
            hit = 1;
            sound = 0x25;
            isDown = 1;
            bits = 0x4000000000;
            break;
    }
    Fighter_StartMotion(fighter, motion);
    if (hit >= 0) {
        Fighter_Say(fighter, hit);
    }
    if (sound >= 0) {
        Fighter_AskSound(fighter, sound);
    }
    if (fx >= 0) {
        Fighter_AskCry(fighter, fx);
    }
    if (bits) {
        FighterFx_SetBits(fighter, bits);
    }
    if (isDown) {
        Fighter_SetBit(fighter, 0, 2, 0);
    }
}

/* States 0xA5 to 0xA8, each picture. */
void FighterHitGround_Update(Fighter *fighter) {
    Fighter_StepMotion(fighter, 0);
    Fighter_Turn(fighter, 5, 12, QUARTER_PI, 0.3f);
    Fighter_SetDir(fighter, 6, 0.3f);
    Fighter_Move(fighter, 0.0f, 0.15432098f);
    Fighter_Fall(fighter);
    Fighter_SetBit(fighter, 6, 4, 1);
    Fighter_SetBit(fighter, 6, 8, 1);
    if (Fighter_IsBit(fighter, 0, 0x100)) {
        Fighter_SetBit(fighter, 0, 2, 1);
    }
}

/* States 0xA5 to 0xA8: the state that follows, or -1. */
s32 FighterHitGround_GetNext(Fighter *fighter) {
    s32 next;

    if (Fighter_GetState(fighter) == 0xA5 && Fighter_CanAct(fighter) && !Fighter_GetGauge(fighter)->isWeak) {
        next = Fighter_GetRecoverWish(fighter, 0);
        if (next != STATE_NONE) {
            return next;
        }
    }
    if (Fighter_IsBit(fighter, 2, 1)) {
        Fighter_AskBlend(fighter, 0.15f);
        if (Fight_IsRingStage() && Fighter_CanAct(fighter) && Fighter_IsBit(fighter, 0, 0x40)) {
            return 0x26;
        }
        switch (Fighter_GetState(fighter)) {
            case 0xA5:
            case 0xA6:
                return Fighter_GetRiseState(fighter);
            case 0xA7:
            case 0xA8:
                next = Fighter_GetRecoverWish(fighter, 1);
                if (next != STATE_NONE) {
                    Fighter_AskBlend(fighter, 0.15f);
                    return next;
                }
                if (Fighter_IsBit(fighter, 0, 0x100)) {
                    return Fighter_GetRiseState(fighter);
                }
                return 0xA6;
        }
        return Fighter_GetRiseState(fighter);
    }
    return STATE_NONE;
}

/* States 0xA5 to 0xA8 end. */
void FighterHitGround_End(Fighter *fighter) {
}

/* State 0xA9: it hits a wall and falls down from it (guess). */
void FighterHitWall_Begin(Fighter *fighter) {
    if (Fighter_IsBackward(fighter, 0)) {
        Fighter_StartMotion(fighter, 0xD9);
    } else {
        Fighter_StartMotion(fighter, 0xD7);
    }
    Fighter_SetBit(fighter, 0, 2, 0);
    Fighter_GetBody(fighter)->speed = 0.0f;
    Fighter_Say(fighter, 0);
    Fighter_AskSound(fighter, 0x32);
}

/* State 0xA9, each picture. */
void FighterHitWall_Update(Fighter *fighter) {
    switch (Fighter_GetMotion(fighter)) {
        case 0xD7:
        case 0xD9:
            if (Fighter_IsBit(fighter, 0, 4)) {
                if (Fighter_StepMotionTo(fighter, Fighter_GetMotion(fighter) + 1, 0)) {
                    Fighter_Say(fighter, 0);
                    Fighter_AskCry(fighter, 2);
                }
            } else {
                Fighter_StepMotion(fighter, 0);
            }
            break;
        case 0xD8:
        case 0xDA:
            Fighter_StepMotion(fighter, 0);
            break;
    }
    Fighter_Turn(fighter, 5, 13, QUARTER_PI, 0.3f);
    Fighter_SetDir(fighter, 7, 0.3f);
    Fighter_Move(fighter, 0.0f, GRAVITY);
    Fighter_Fall(fighter);
    Fighter_SetBit(fighter, 6, 4, 1);
    Fighter_SetBit(fighter, 6, 8, 1);
    if (Fighter_IsBit(fighter, 0, 0x100)) {
        Fighter_SetBit(fighter, 0, 2, 1);
    }
}

/* State 0xA9: the state that follows, or -1. */
s32 FighterHitWall_GetNext(Fighter *fighter) {
    if (Fighter_IsBit(fighter, 2, 1)) {
        Fighter_AskBlend(fighter, 0.15f);
        switch (Fighter_GetMotion(fighter)) {
            case 0xD7:
            case 0xD9:
                return Fighter_IsBit(fighter, 0, 0x100) ? 0x20 : 0x21;
            case 0xD8:
            case 0xDA:
                return Fighter_GetRiseState(fighter);
        }
    }
    return STATE_NONE;
}

/* State 0xA9 ends. */
void FighterHitWall_End(Fighter *fighter) {
}

/* State 0x9B: the border of the stage throws it back to the middle (guess). */
void FighterHitBorder_Begin(Fighter *fighter) {
    s32 motion;

    if (Fighter_IsBackward(fighter, 0)) {
        f32 yaw = atan2f(Fighter_GetBody(fighter)->pos[0], Fighter_GetBody(fighter)->pos[2]);

        Fighter_SetAngles(fighter, yaw, 0.0f);
        Fighter_SetDir(fighter, 4, 0.3f);
        motion = 0xE2;
    } else {
        f32 yaw = atan2f(-Fighter_GetBody(fighter)->pos[0], -Fighter_GetBody(fighter)->pos[2]);

        Fighter_SetAngles(fighter, yaw, 0.0f);
        Fighter_SetDir(fighter, 2, 0.3f);
        motion = 0xE1;
    }
    Fighter_StartMotion(fighter, motion);
    Fighter_GetBody(fighter)->speed = 6.481481f;
    Fighter_Say(fighter, 0);
    Fighter_AskCry(fighter, 9);
    Fighter_SetBit(fighter, 0, 2, 1);
}

/* State 0x9B, each picture. */
void FighterHitBorder_Update(Fighter *fighter) {
    Fighter_StepMotion(fighter, 0);
    Fighter_Turn(fighter, 5, 13, QUARTER_PI, 0.3f);
    Fighter_SetDir(fighter, 6, 0.3f);
    Fighter_Move(fighter, 0.0f, 0.46296293f);
    Fighter_Fall(fighter);
    Fighter_SetBit(fighter, 6, 4, 1);
    Fighter_SetBit(fighter, 6, 8, 1);
}

/* State 0x9B: the state that follows, or -1. */
s32 FighterHitBorder_GetNext(Fighter *fighter) {
    if (Fighter_IsBit(fighter, 2, 1)) {
        Fighter_AskBlend(fighter, 0.15f);
        return Fighter_GetNextWish(fighter);
    }
    return STATE_NONE;
}

/* State 0x9B ends. */
void FighterHitBorder_End(Fighter *fighter) {
}

/* State 0x9F begins. */
void FighterStun_Begin(Fighter *fighter) {
    Fighter_StartMotion(fighter, 0xC6);
}

/* State 0x9F, each picture. */
void FighterStun_Update(Fighter *fighter) {
    Fighter_StepMotionLoop(fighter, 0);
    Fighter_Turn(fighter, 5, 13, QUARTER_PI, 0.3f);
    Fighter_SetDir(fighter, 6, 0.3f);
    Fighter_Move(fighter, 0.0f, GRAVITY);
    Fighter_Fall(fighter);
    Fighter_SetBit(fighter, 6, 4, 1);
    Fighter_SetBit(fighter, 6, 8, 1);
    if (Fighter_IsBit(fighter, 0, 0x100)) {
        Fighter_SetBit(fighter, 0, 2, 1);
    }
}

/* State 0x9F: the state that follows, or -1. */
s32 FighterStun_GetNext(Fighter *fighter) {
    if (fighter->stunTime <= 0) {
        Fighter_AskBlend(fighter, 0.15f);
        return Fighter_GetNextWish(fighter);
    }
    return STATE_NONE;
}

/* State 0x9F ends. */
void FighterStun_End(Fighter *fighter) {
}

/* State 0xAA begins. */
void FighterStunLying_Begin(Fighter *fighter) {
    Fighter_StartMotion(fighter, Fighter_IsBackward(fighter, 0) ? 0xE4 : 0xE3);
}

/* State 0xAA, each picture. */
void FighterStunLying_Update(Fighter *fighter) {
    Fighter_StepMotionLoop(fighter, 0);
    Fighter_Turn(fighter, 5, 13, QUARTER_PI, 0.3f);
    Fighter_SetDir(fighter, 6, 0.3f);
    Fighter_Move(fighter, 0.0f, GRAVITY);
    if (Fighter_IsBit(fighter, 0, 0x100)) {
        Fighter_StepFall(fighter, 0.27777775f, GRAVITY);
    } else {
        Fighter_FallFree(fighter);
    }
    Fighter_SetBit(fighter, 6, 4, 1);
    Fighter_SetBit(fighter, 6, 8, 1);
    Fighter_SetBit(fighter, 1, 0x2000000, 1);
    if (Fighter_IsBit(fighter, 0, 0x100)) {
        Fighter_SetBit(fighter, 0, 2, 1);
    }
}

/* State 0xAA: the state that follows, or -1. */
s32 FighterStunLying_GetNext(Fighter *fighter) {
    if (fighter->stunTime <= 0) {
        Fighter_AskBlend(fighter, 0.15f);
        return Fighter_GetRiseState(fighter);
    }
    return STATE_NONE;
}

/* State 0xAA ends. */
void FighterStunLying_End(Fighter *fighter) {
}

/* State 0xAB: it is thrown through the air (guess). Begins; the time gets shorter in mode 4. */
void FighterHurl_Begin(Fighter *fighter) {
    Fighter_StartMotion(fighter, Fighter_IsBackward(fighter, 1) ? 0xD6 : 0xD5);
    Fighter_SetBit(fighter, 0, 2, 1);
    fighter->step = 32;
    if (Fight_IsRingStage()) {
        fighter->step = (1.0f - Fighter_GetHealthRate(fighter)) * 32.0f;
    }
}

/* State 0xAB, each picture. Two buttons ask for a landing on its feet, for ki (guess). */
void FighterHurl_Update(Fighter *fighter) {
    f32 speed = 18.518518f;

    if (Fight_IsRingStage()) {
        speed = (1.0f - Fighter_GetHealthRate(fighter)) * speed;
    }
    Fighter_StepMotionLoop(fighter, 0);
    Fighter_Turn(fighter, 5, 13, QUARTER_PI, 0.3f);
    if (Fighter_IsBackward(fighter, 0)) {
        Fighter_SetDir(fighter, 3, 0.3f);
    } else {
        Fighter_SetDir(fighter, 5, 0.3f);
    }
    Fighter_Move(fighter, speed, 10000.0f);
    Fighter_Fall(fighter);
    Fighter_SetBit(fighter, 6, 4, 1);
    Fighter_SetBit(fighter, 6, 8, 1);
    Fighter_SetBit(fighter, 1, 0x1000, 1);
    Fighter_SetBit(fighter, 1, 0x800, 1);
    Fighter_SetBit(fighter, 1, 0x2000000, 1);
    FighterFx_SetBits(fighter, 0x100000000000);
    if (fighter->stateTime > LANDING_TIME && Fighter_CanAct(fighter) &&
        Fighter_HasKi(fighter, CharaInfo_GetRecoverKi(fighter))) {
        if (FighterPad_IsHeld(fighter, 12)) {
            Fighter_SetBit(fighter, 1, 0x8000, 1);
        } else if (FighterPad_IsHeld(fighter, 13)) {
            Fighter_SetBit(fighter, 1, 0x4000, 1);
        }
    }
}

/* State 0xAB: the state that follows, or -1. It hits the ground or a wall, or lands on its feet. */
s32 FighterHurl_GetNext(Fighter *fighter) {
    s32 *time = &fighter->step;

    (*time)--;
    if (*time < 0 && Fighter_CanAct(fighter)) {
        Fighter_AskBlend(fighter, 0.15f);
        return 0x26;
    }
    if (Fighter_IsTouchingGround(fighter, TOUCH_ANGLE)) {
        if (fighter->stateTime > LANDING_TIME && Fighter_CanAct(fighter) && !Fighter_IsBit(fighter, 1, 0x80000)) {
            if (Fighter_IsBit(fighter, 1, 0x4000)) {
                Fighter_TakeKi(fighter, CharaInfo_GetRecoverKi(fighter), 0);
                return CharaInfo_GetFlags30(fighter) & 0x1000 ? 0x27 : 0x29;
            }
            if (Fighter_IsBit(fighter, 1, 0x8000)) {
                Fighter_TakeKi(fighter, CharaInfo_GetRecoverKi(fighter), 0);
                if (Fighter_IsBit(fighter, 0, 1)) {
                    return 0x2B;
                }
                return CharaInfo_GetFlags30(fighter) & 0x1000 ? 0x27 : 0x29;
            }
        }
        Fighter_TakeHealth(fighter, 500, 0);
        Fighter_SetBit(fighter, 6, 0x10, 1);
        Side_ShakeViewNear(Fighter_GetBody(fighter)->pos, 100.0f, 1000.0f, 3.0f, 0.4f);
        Side_ShakePadNear(Fighter_GetBody(fighter)->pos, 100.0f, 1000.0f, 0.8f, 0.2f);
        Fighter_GetBody(fighter)->speed = 0.0f;
        return 0xA8;
    }
    if (Fighter_IsTouchingWall(fighter, TOUCH_ANGLE)) {
        if (fighter->chara->contact.poly.flags & 0x40) {
            if (Fighter_CanAct(fighter)) {
                return 0x9B;
            }
            return 0xA9;
        }
        if (fighter->stateTime > LANDING_TIME && Fighter_CanAct(fighter) && !Fighter_IsBit(fighter, 1, 0x80000)) {
            if (Fighter_IsBit(fighter, 1, 0x4000)) {
                Fighter_TakeKi(fighter, CharaInfo_GetRecoverKi(fighter), 0);
                return 0x2A;
            }
            if (Fighter_IsBit(fighter, 1, 0x8000)) {
                Fighter_TakeKi(fighter, CharaInfo_GetRecoverKi(fighter), 0);
                if (!Fighter_IsBit(fighter, 0, 1)) {
                    return 0x2A;
                }
                return 0x2C;
            }
        }
        Fighter_TakeHealth(fighter, 600, 0);
        Fighter_SetBit(fighter, 6, 0x10, 1);
        Side_ShakeViewNear(Fighter_GetBody(fighter)->pos, 100.0f, 1000.0f, 3.0f, 0.4f);
        Side_ShakePadNear(Fighter_GetBody(fighter)->pos, 100.0f, 1000.0f, 0.8f, 0.2f);
        return 0xA9;
    }
    return STATE_NONE;
}

/* State 0xAB ends. */
void FighterHurl_End(Fighter *fighter) {
}

/* State 0xA0 begins. */
void FighterCollapse_Begin(Fighter *fighter) {
    Fighter_StartMotion(fighter, 0xEA);
}

/* State 0xA0, each picture. */
void FighterCollapse_Update(Fighter *fighter) {
    Fighter_StepMotion(fighter, 0);
    Fighter_Turn(fighter, 5, 13, QUARTER_PI, 0.3f);
    Fighter_SetDir(fighter, 6, 0.3f);
    Fighter_Move(fighter, 0.0f, GRAVITY);
    Fighter_Fall(fighter);
    Fighter_SetBit(fighter, 6, 4, 1);
    Fighter_SetBit(fighter, 6, 8, 1);
}

/* State 0xA0: the state that follows, or -1. */
s32 FighterCollapse_GetNext(Fighter *fighter) {
    if (Fighter_IsBit(fighter, 2, 1)) {
        Fighter_AskBlend(fighter, 0.15f);
        Fighter_SetBit(fighter, 0, 2, 0);
        if (Fighter_IsBit(fighter, 0, 4)) {
            return Fighter_GetRiseState(fighter);
        }
        return 0x21;
    }
    return STATE_NONE;
}

/* State 0xA0 ends. */
void FighterCollapse_End(Fighter *fighter) {
}

/* State 0xA1 begins. */
void FighterExhausted_Begin(Fighter *fighter) {
    Fighter_StartMotion(fighter, 0xE5);
}

/* State 0xA1, each picture. */
void FighterExhausted_Update(Fighter *fighter) {
    Fighter_StepMotionLoop(fighter, 0);
    Fighter_Turn(fighter, 5, 13, QUARTER_PI, 0.3f);
    Fighter_SetDir(fighter, 6, 0.3f);
    Fighter_Move(fighter, 0.0f, GRAVITY);
    Fighter_Fall(fighter);
    Fighter_SetBit(fighter, 6, 4, 1);
    Fighter_SetBit(fighter, 6, 8, 1);
    if (Fighter_IsBit(fighter, 0, 0x100)) {
        Fighter_SetBit(fighter, 0, 2, 1);
    }
}

/* State 0xA1: the state that follows, or -1. */
s32 FighterExhausted_GetNext(Fighter *fighter) {
    if (!Fighter_IsBit(fighter, 0, 0x4000)) {
        Fighter_AskBlend(fighter, 0.15f);
        return Fighter_GetNextWish(fighter);
    }
    return STATE_NONE;
}

/* State 0xA1 ends. */
void FighterExhausted_End(Fighter *fighter) {
}
