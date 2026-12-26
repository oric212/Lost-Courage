#include "common.h"
#include "battle/battle_work.h"
#include "battle/chara.h"
#include "battle/fighter.h"
#include "sys/vu0.h"

/*
 * How a fighter moves by its own wish (guess), the states 8 to 0x10: slow flight and steps on the ground, a jump, the
 * fall after it, a fast way down, a short dash and the long one at the other fighter. The table gFighterStates has four
 * functions for each state: begin, each picture, choose the state that follows (or -1), end.
 */

#define PI 3.1415926f
#define TWO_PI 6.2831853f
#define HALF_PI 1.5707963f
#define QUARTER_PI 0.78539816f

#define GRAVITY 0.9259259f /* added to the speed in each picture */
#define STATE_NONE -1
#define STEP_ANY 10000.0f /* the speed changes at once */
#define TURN_STEP 0.16666667f
#define LEAN_MAX 1.0995573f /* 63 degrees */

/* The motion of a walk on the ground. */
#define MOTION_WALK 0x1A4

/* The rest of FighterBody.unkC4. */
#define BODY_C4(body) (*(f32 *)&(body)->unkC4)

f32 fabsf(f32 x); /* built in */
f32 sqrtf(f32 x);
f32 sinf(f32 x);
f32 atan2f(f32 y, f32 x);

void Fighter_StartMotion(Fighter *fighter, s32 motion); /* starts a motion */
void Fighter_SetMixMotion(Fighter *fighter, s32 motion); /* mixes a second motion in (guess), */
void Fighter_SetMixRate(Fighter *fighter, f32 rate);   /* by so much */
void Fighter_SetNextMotion(Fighter *fighter, s32 motion);
void Fighter_SetReplaceMotion(Fighter *fighter, s32 motion);
void Fighter_AskBlend(Fighter *fighter, f32 arg1);
void Fighter_SkipBlend(Fighter *fighter);
s32 Fighter_StepMotion(Fighter *fighter, s32 flags);
u8 Fighter_StepMotionTo(Fighter *fighter, s32 next, s32 flags);
void Fighter_StepMotionLoop(Fighter *fighter, s32 flags);
s32 Fighter_IsMotionAtRate(Fighter *fighter, f32 rate);
s32 Fighter_IsMotionOver(Fighter *fighter, s32 motion);
s32 Fighter_IsMotionNew(Fighter *fighter);            /* the motion has just begun (guess) */
f32 Fighter_GetMotionRate(Fighter *fighter);            /* the picture of the motion as a part of its length */
s32 Fighter_HasKi(Fighter *fighter, s32 value); /* it has that much ki */
s32 Fighter_TakeKi(Fighter *fighter, s32 value, s32 isForced); /* takes ki away */
void FighterFx_SetBits(Fighter *fighter, u64 bits);
s32 FighterPad_IsPressed(Fighter *fighter, s32 button); /* just pressed (guess) */
s32 FighterPad_IsHeld(Fighter *fighter, s32 button); /* held (guess) */
s32 FighterPad_GetIdleTime(Fighter *fighter, s32 button); /* for how long it is not held (guess) */
s32 FighterPad_IsPushed(Fighter *fighter, s32 button);
f32 FighterPad_GetMoveX(Fighter *fighter); /* the controller: to the side */
f32 FighterPad_GetMoveY(Fighter *fighter); /* and down */
f32 FighterPad_GetMoveSize(Fighter *fighter); /* and how far */
f32 Side_GetHeight(s32 side);         /* the height of the fighter */
void Side_ShakeViewNear(f32 *pos, f32 near, f32 far, f32 power, f32 time);
void Side_ShakePadNear(f32 *pos, f32 near, f32 far, f32 power, f32 time);
void Fighter_SetCircling(Fighter *fighter, f32 near, f32 far);
void Fighter_AskSound(Fighter *fighter, s32 num);  /* a sound */
void Fighter_GetWayToOther(Fighter *fighter, f32 *way); /* to the other fighter */
f32 Fighter_GetOtherMidPitch(Fighter *fighter);
f32 Angle_Wrap(f32 angle);                 /* brings it between -pi and pi */
FighterBody *Fighter_GetOldBody(Fighter *fighter); /* one picture ago */
void Fighter_NoteLesson(Fighter *fighter, s32 bits);
s32 Fight_IsRingStage(void); /* the fight is on stage 4 */
void Fighter_ShakeLarge(Fighter *fighter, f32 power, f32 time);
void Fighter_Shake(Fighter *fighter, f32 power, f32 time); /* shakes the controller (guess) */
void Fighter_Say(Fighter *fighter, s32 num);
void Fighter_Turn(Fighter *fighter, s32 yawKind, s32 pitchKind, f32 max, f32 rate); /* turns it */
void Fighter_TurnAround(Fighter *fighter, f32 speed, f32 yawStep, f32 pitchStep, f32 yawMax, f32 pitchMax,
                   f32 turnMax, f32 turnRate, s32 hasPitch); /* turns it to where the other one will be */
void Fighter_SetDir(Fighter *fighter, s32 kind, f32 rate);
void Fighter_Move(Fighter *fighter, f32 to, f32 step);
void Fighter_Fall(Fighter *fighter);
void Fighter_FallOrSink(Fighter *fighter);
void Fighter_StepFall(Fighter *fighter, f32 to, f32 step);
void Fighter_StopFall(Fighter *fighter);
f32 Fighter_GetGroundDist(Fighter *fighter); /* height above the ground */
f32 Fighter_GetLandTime(Fighter *fighter);
s32 Fighter_GetOldState(Fighter *fighter);        /* the state before this one */
s32 FighterState_Join(s32 state, s32 subState); /* both in one number */
f32 Fighter_GetStickYaw(Fighter *fighter);
f32 Fighter_GetJumpSpeed(f32 height);       /* the speed of a jump that high (guess) */
s32 Fighter_IsOnSomething(Fighter *fighter); /* whether it stands on something */
s32 Fighter_HasMaxPowerSkill(Fighter *fighter, s32 arg1);
void Fighter_LimitLean(Fighter *fighter, f32 far);
s32 Fighter_IsStickReversed(Fighter *fighter);
s32 Fighter_CanAddBlast(Fighter *fighter);
s32 Fighter_GetWish(Fighter *fighter, s32 mask); /* what its buttons ask for (guess) */
s32 Fighter_GetNextWish(Fighter *fighter);           /* what it does without a wish (guess) */
s32 Fighter_GetAttackWish(Fighter *fighter, s32 mask);
s32 Fighter_GetDashWish(Fighter *fighter);
s32 CharaInfo_GetFlags30(Fighter *fighter);
s32 CharaInfo_GetFlags34(Fighter *fighter); /* bits of what the character can do (guess) */
s32 CharaInfo_GetSize(Fighter *fighter);
f32 CharaInfo_GetJumpFrame(Fighter *fighter);          /* when its jump leaves the ground (guess) */
s32 ShotKind_GetKi(Fighter *fighter, s32 idx); /* the ki for one of its attacks (guess) */
f32 Move_GetSpeed(Fighter *fighter, s32 idx); /* a speed */
f32 Move_GetAccel(Fighter *fighter, s32 idx);
s32 Move_GetTime(Fighter *fighter, s32 idx); /* a time in pictures */
f32 Move_GetHeight(Fighter *fighter, s32 idx); /* a height (guess) */
s32 Move_GetKi(Fighter *fighter, s32 idx); /* ki in each picture (guess) */
f32 Move_GetTurn(Fighter *fighter, s32 idx); /* an angle in each picture (guess) */
f32 Move_GetAngle(Fighter *fighter, s32 idx); /* an angle */
f32 Vec_Length(f32 *v);                    /* length */

/* The speed of a jump, which depends on how far the controller is moved. */
static inline f32 GetJumpSpeed(Fighter *fighter) {
    if (Fighter_IsBit(fighter, 1, 2)) {
        return Move_GetSpeed(fighter, 0xE) * FighterPad_GetMoveSize(fighter);
    }
    return Move_GetSpeed(fighter, 0xD) * FighterPad_GetMoveSize(fighter);
}

/* State 8: flight or a walk on the ground (guess). The controller leads forward or back. */
void FighterTargetMove_Begin(Fighter *fighter) {
    s32 motion = 0xB;

    if (!(FighterPad_GetMoveY(fighter) < 0.0f)) {
        motion = 0xE;
    }
    if ((CharaInfo_GetFlags30(fighter) & 0x1000) && Fighter_IsBit(fighter, 0, 2) && !Fighter_IsBit(fighter, 0, 0x100)) {
        motion = MOTION_WALK;
    }
    Fighter_StartMotion(fighter, motion);
    Fighter_SetDir(fighter, 0, 1.0f);
    if (motion != MOTION_WALK) {
        f32 yaw = atan2f(Fighter_GetBody(fighter)->dir[0], Fighter_GetBody(fighter)->dir[2]);

        fighter->unk8D0 = sinf(Angle_Wrap(yaw - fighter->unk150));
    }
}

/* State 8, each picture. */
void FighterTargetMove_Update(Fighter *fighter) {
    f32 *side = &fighter->unk8D0;
    f32 speed = 0.0f;
    f32 far;
    f32 dist;
    s32 kind;
    VuVec way;

    if (Fighter_IsBit(fighter, 0, 4)) {
        Fighter_SetBit(fighter, 0, 2, 0);
    }
    if (Fighter_GetMotion(fighter) != MOTION_WALK) {
        s32 isNew = 0;
        f32 angle =
            Angle_Wrap(atan2f(Fighter_GetBody(fighter)->dir[0], Fighter_GetBody(fighter)->dir[2]) - fighter->unk150);
        f32 to;

        if (angle > -HALF_PI && angle < HALF_PI) {
            switch (Fighter_GetMotion(fighter)) {
                case 0xE:
                    Fighter_SetReplaceMotion(fighter, 0xB);
                    isNew = 1;
                    break;
                case 0xF:
                    Fighter_SetReplaceMotion(fighter, 0xC);
                    isNew = 1;
                    break;
                case 0x10:
                    Fighter_SetReplaceMotion(fighter, 0xD);
                    isNew = 1;
                    break;
            }
        } else {
            switch (Fighter_GetMotion(fighter)) {
                case 0xB:
                    Fighter_SetReplaceMotion(fighter, 0xE);
                    isNew = 1;
                    break;
                case 0xC:
                    Fighter_SetReplaceMotion(fighter, 0xF);
                    isNew = 1;
                    break;
                case 0xD:
                    Fighter_SetReplaceMotion(fighter, 0x10);
                    isNew = 1;
                    break;
            }
        }
        if (isNew) {
            Fighter_AskBlend(fighter, 0.15f);
        }
        to = sinf(angle);
        if (*side < to) {
            *side += TURN_STEP;
            if (*side > to) {
                *side = to;
            }
        } else {
            *side -= TURN_STEP;
            if (*side < to) {
                *side = to;
            }
        }
        if (*side > 0.0f) {
            Fighter_SetMixRate(fighter, *side);
            switch (Fighter_GetMotion(fighter)) {
                case 0xB:
                case 0xE:
                    Fighter_SetMixMotion(fighter, 0x14);
                    break;
                case 0xC:
                case 0xF:
                    Fighter_SetMixMotion(fighter, 0x15);
                    break;
                case 0xD:
                case 0x10:
                    Fighter_SetMixMotion(fighter, 0x16);
                    break;
            }
        } else {
            Fighter_SetMixRate(fighter, -*side);
            switch (Fighter_GetMotion(fighter)) {
                case 0xB:
                case 0xE:
                    Fighter_SetMixMotion(fighter, 0x11);
                    break;
                case 0xC:
                case 0xF:
                    Fighter_SetMixMotion(fighter, 0x12);
                    break;
                case 0xD:
                case 0x10:
                    Fighter_SetMixMotion(fighter, 0x13);
                    break;
            }
        }
    }
    switch (Fighter_GetMotion(fighter)) {
        case 0xB:
        case 0xE:
            if (Fighter_StepMotionTo(fighter, Fighter_GetMotion(fighter) + 1, 0)) {
                Fighter_AskBlend(fighter, 0.15f);
            }
            if (Fighter_IsBit(fighter, 0, 0x100)) {
                speed = Move_GetSpeed(fighter, 3);
            } else {
                speed = Move_GetSpeed(fighter, 2);
            }
            break;
        case 0xC:
        case 0xF:
            Fighter_StepMotionLoop(fighter, 0);
            if (Fighter_IsBit(fighter, 0, 0x100)) {
                speed = Move_GetSpeed(fighter, 3);
            } else {
                speed = Move_GetSpeed(fighter, 2);
            }
            if (!FighterPad_IsHeld(fighter, 8) && FighterPad_GetIdleTime(fighter, 8) >= 3) {
                Fighter_SetNextMotion(fighter, Fighter_GetMotion(fighter) + 1);
                Fighter_AskBlend(fighter, 0.15f);
            }
            if ((CharaInfo_GetFlags30(fighter) & 0x1000) && Fighter_IsBit(fighter, 0, 2) &&
                !Fighter_IsBit(fighter, 0, 0x100)) {
                Fighter_AskBlend(fighter, 0.15f);
                Fighter_SetNextMotion(fighter, MOTION_WALK);
            }
            break;
        case 0xD:
        case 0x10:
            Fighter_StepMotion(fighter, 0);
            if (FighterPad_IsHeld(fighter, 8)) {
                Fighter_SetNextMotion(fighter, FighterPad_GetMoveY(fighter) > 0.0f ? 0xE : 0xB);
                Fighter_AskBlend(fighter, 0.15f);
            }
            speed = 0.0f;
            break;
        case MOTION_WALK:
            Fighter_StepMotionLoop(fighter, 0);
            if (Fighter_IsBit(fighter, 0, 0x100)) {
                speed = Move_GetSpeed(fighter, 3);
            } else {
                speed = Move_GetSpeed(fighter, 2);
            }
            if (Fighter_IsBit(fighter, 0, 0x104)) {
                Fighter_AskBlend(fighter, 0.15f);
                if (FighterPad_GetMoveY(fighter) < 0.0f) {
                    Fighter_SetNextMotion(fighter, 0xB);
                } else {
                    Fighter_SetNextMotion(fighter, 0xE);
                }
            }
            break;
    }
    Fighter_GetWayToOther(fighter, way);
    far = 30.0f;
    way[1] = 0.0f;
    dist = sqrtf(way[0] * way[0] + way[2] * way[2]);
    if (dist < far) {
        VuVec front;
        f32 rate;

        sceVu0Normalize(front, Fighter_GetBody(fighter)->moveDir);
        front[1] = 0.0f;
        rate = fabsf(sceVu0InnerProduct(front, way) / dist);
        speed = speed * rate + speed * (1.0f - rate) * (dist / far);
    }
    kind = Fighter_IsBit(fighter, 0, 2) != 0;
    Fighter_Turn(fighter, 1, 10, QUARTER_PI, 0.3f);
    Fighter_SetDir(fighter, kind, 0.3f);
    Fighter_Move(fighter, speed, GRAVITY);
    if (Fighter_GetMotion(fighter) == MOTION_WALK) {
        Fighter_FallOrSink(fighter);
    } else {
        Fighter_Fall(fighter);
    }
    Fighter_SetCircling(fighter, 10.0f, 20.0f);
    Fighter_SetBit(fighter, 9, 0x40, 1);
    Fighter_SetBit(fighter, 1, 0x400, 1);
    Fighter_SetBit(fighter, 1, 0x400000, 1);
    if (Fighter_GetGauge(fighter)->isWeak) {
        Fighter_SetBit(fighter, 6, 8, 1);
    }
}

/* State 8: the state that follows, or -1. */
s32 FighterTargetMove_GetNext(Fighter *fighter) {
    s32 next;
    s32 wish;
    s32 mask;

    if (Fighter_GetMotion(fighter) == MOTION_WALK) {
        if (Fighter_GetBody(fighter)->airTime > 90) {
            f32 height;

            Fighter_AskBlend(fighter, 0.15f);
            height = Fighter_GetGroundDist(fighter);
            if (height > Side_GetHeight(fighter->side) * 2.0f ||
                (Fight_IsRingStage() && !(fighter->chara->contact.ground.flags & 0x80))) {
                Fighter_Say(fighter, 0);
                return 0x21;
            }
            return 0xA;
        }
        if (!FighterPad_IsHeld(fighter, 8)) {
            Fighter_AskBlend(fighter, 0.15f);
            return Fighter_GetNextWish(fighter);
        }
    }
    next = Fighter_GetAttackWish(fighter, 0x44F);
    if (next != STATE_NONE) {
        Fighter_AskBlend(fighter, 0.1f);
        return next;
    }
    mask = 0x100BF83;
    if (Fighter_GetMotion(fighter) != MOTION_WALK) {
        mask |= 0x60;
        mask |= 0x20000;
        mask |= 0x100000;
        mask |= 0x800000;
    }
    mask |= 0x40000;
    mask |= 0x200000;
    mask |= 0x400000;
    mask |= 0x2000000;
    mask |= 0x4000000;
    if (Fighter_HasMaxPowerSkill(fighter, 3)) {
        mask |= 0x10000;
    }
    wish = Fighter_GetWish(fighter, mask);
    if (wish != STATE_NONE) {
        Fighter_AskBlend(fighter, 0.15f);
        return wish;
    }
    if (Fighter_IsMotionOver(fighter, 0xD) || Fighter_IsMotionOver(fighter, 0x10)) {
        Fighter_AskBlend(fighter, 0.15f);
        return Fighter_GetNextWish(fighter);
    }
    return STATE_NONE;
}

/* State 8 ends. */
void FighterTargetMove_End(Fighter *fighter) {
}

/* State 9: a jump (guess). */
void FighterJump_Begin(Fighter *fighter) {
    Fighter_StartMotion(fighter, 0x2B);
    Fighter_SetBit(fighter, 0, 2, 0);
    Fighter_SkipBlend(fighter);
    Fighter_Turn(fighter, 0, 12, PI, 0.0f);
    Fighter_AskSound(fighter, 0x31);
    Fighter_NoteLesson(fighter, 0x20);
}

/* State 9, each picture: it leaves the ground at a set part of the motion. */
void FighterJump_Update(Fighter *fighter) {
    f32 speed;

    Fighter_StepMotion(fighter, 0);
    if (Fighter_IsMotionAtRate(fighter, CharaInfo_GetJumpFrame(fighter))) {
        f32 fall;

        if (Fighter_IsBit(fighter, 1, 2)) {
            fall = Fighter_GetJumpSpeed(Move_GetHeight(fighter, 1));
        } else {
            fall = Fighter_GetJumpSpeed(Move_GetHeight(fighter, 0));
        }
        BODY_C4(Fighter_GetBody(fighter)) = fall;
    }
    speed = GetJumpSpeed(fighter);
    Fighter_Turn(fighter, 5, 12, QUARTER_PI, 0.3f);
    Fighter_SetDir(fighter, 2, 0.3f);
    Fighter_Move(fighter, speed, GRAVITY);
    Fighter_Fall(fighter);
    Fighter_SetCircling(fighter, 20.0f, 50.0f);
    Fighter_SetBit(fighter, 9, 0x1000, 1);
    Fighter_SetBit(fighter, 1, 0x40, 1);
    FighterFx_SetBits(fighter, 0x80000000000);
    if (Fighter_GetGauge(fighter)->isWeak) {
        Fighter_SetBit(fighter, 6, 8, 1);
    }
}

/* State 9: the state that follows, or -1. */
s32 FighterJump_GetNext(Fighter *fighter) {
    s32 next = Fighter_GetWish(fighter, 4);

    if (next != STATE_NONE) {
        Fighter_AskBlend(fighter, 0.15f);
        return next;
    }
    if (!Fighter_IsBit(fighter, 5, 0x10)) {
        if (FighterPad_IsPressed(fighter, 0)) {
            Fighter_AskBlend(fighter, 0.1f);
            return 0x65;
        }
        if (CharaInfo_GetFlags34(fighter) & 0x800) {
            if (FighterPad_IsPushed(fighter, 2) && Fighter_HasKi(fighter, ShotKind_GetKi(fighter, 8))) {
                Fighter_AskBlend(fighter, 0.1f);
                return 0x89;
            }
            if (FighterPad_IsPushed(fighter, 3) && Fighter_HasKi(fighter, ShotKind_GetKi(fighter, 0xB)) &&
                Fighter_CanAddBlast(fighter)) {
                Fighter_AskBlend(fighter, 0.1f);
                return 0x8A;
            }
        }
        if (FighterPad_IsPressed(fighter, 2) && (CharaInfo_GetFlags34(fighter) & 0x100)) {
            Fighter_AskBlend(fighter, 0.1f);
            return 0x46;
        }
    }
    if (!Fighter_IsBit(fighter, 0, 4)) {
        if (FighterPad_IsPressed(fighter, 4)) {
            Fighter_SetBit(fighter, 0, 2, 1);
            Fighter_AskBlend(fighter, 0.15f);
            return Fighter_GetNextWish(fighter);
        }
        if (!(CharaInfo_GetFlags30(fighter) & 0x1000) && FighterPad_IsPressed(fighter, 5)) {
            Fighter_SetBit(fighter, 0, 2, 1);
            Fighter_AskBlend(fighter, 0.15f);
            return 0x12;
        }
    }
    if (Fighter_IsMotionOver(fighter, 0x2B)) {
        Fighter_AskBlend(fighter, 0.15f);
        return 0xA;
    }
    return STATE_NONE;
}

/* State 9 ends. */
void FighterJump_End(Fighter *fighter) {
}

/* State 0xA: it is in the air without flying (guess), first up, then down, then it lands. */
void FighterJumpFall_Begin(Fighter *fighter) {
    if (BODY_C4(Fighter_GetBody(fighter)) < 0.0f) {
        Fighter_StartMotion(fighter, 0x2C);
    } else {
        Fighter_StartMotion(fighter, 0x2D);
    }
    if (Fighter_GetOldState(fighter) != 9 && FighterPad_IsHeld(fighter, 8)) {
        Fighter_Turn(fighter, 0, 12, PI, 0.0f);
    }
    Fighter_SetBit(fighter, 0, 2, 0);
}

/* State 0xA, each picture. */
void FighterJumpFall_Update(Fighter *fighter) {
    f32 speed = GetJumpSpeed(fighter);
    f32 step = 0.46296293f;

    switch (Fighter_GetMotion(fighter)) {
        case 0x2C:
            Fighter_StepMotionLoop(fighter, 0);
            if (BODY_C4(Fighter_GetBody(fighter)) >= 0.0f) {
                Fighter_SetNextMotion(fighter, 0x2D);
                Fighter_AskBlend(fighter, 0.15f);
            }
            FighterFx_SetBits(fighter, 0x80000000000);
            break;
        case 0x2D:
            Fighter_StepMotionLoop(fighter, 0);
            if (Fighter_GetLandTime(fighter) < 3.0f || Fighter_IsBit(fighter, 0, 4)) {
                if (!Fight_IsRingStage() || Fighter_IsBit(fighter, 0, 0x8000) ||
                    fighter->chara->contact.ground.y < -10.0f) {
                    Fighter_SetNextMotion(fighter, 0x2E);
                    Fighter_AskBlend(fighter, 0.1f);
                    FighterFx_SetBits(fighter, 0x800000000);
                }
            }
            break;
        case 0x2E:
            Fighter_StepMotion(fighter, 1);
            if (Fighter_IsMotionAtRate(fighter, 0.1f)) {
                if (CharaInfo_GetSize(fighter) == 4) {
                    Side_ShakePadNear(Fighter_GetBody(fighter)->pos, 100.0f, 1000.0f, 0.8f, 0.1f);
                    Side_ShakeViewNear(Fighter_GetBody(fighter)->pos, 100.0f, 1000.0f, 3.0f, 0.3f);
                    Fighter_AskSound(fighter, 0x25);
                    FighterFx_SetBits(fighter, 0x4000000000);
                } else {
                    if (CharaInfo_GetFlags30(fighter) & 0x8000) {
                        Fighter_AskSound(fighter, 0xB);
                    } else {
                        Fighter_AskSound(fighter, 0x33);
                    }
                    FighterFx_SetBits(fighter, 0x800000000);
                }
            }
            speed = 0.0f;
            step = GRAVITY;
            break;
    }
    Fighter_Turn(fighter, 5, 12, QUARTER_PI, 0.3f);
    Fighter_SetDir(fighter, 2, 0.3f);
    Fighter_Move(fighter, speed, step);
    Fighter_Fall(fighter);
    Fighter_SetCircling(fighter, 20.0f, 50.0f);
    Fighter_SetBit(fighter, 9, 0x1000, 1);
    Fighter_SetBit(fighter, 1, 0x40, 1);
    if (Fighter_GetGauge(fighter)->isWeak) {
        Fighter_SetBit(fighter, 6, 8, 1);
    }
}

/* State 0xA: the state that follows, or -1. */
s32 FighterJumpFall_GetNext(Fighter *fighter) {
    if (Fighter_GetMotion(fighter) == 0x2C || Fighter_GetMotion(fighter) == 0x2D) {
        if (!Fighter_IsBit(fighter, 5, 0x10)) {
            if (FighterPad_IsPressed(fighter, 0)) {
                Fighter_AskBlend(fighter, 0.1f);
                return 0x65;
            }
            if (CharaInfo_GetFlags34(fighter) & 0x800) {
                if (FighterPad_IsPushed(fighter, 2) && Fighter_HasKi(fighter, ShotKind_GetKi(fighter, 8))) {
                    Fighter_AskBlend(fighter, 0.1f);
                    return 0x89;
                }
                if (FighterPad_IsPushed(fighter, 3) && Fighter_HasKi(fighter, ShotKind_GetKi(fighter, 0xB)) &&
                    Fighter_CanAddBlast(fighter)) {
                    Fighter_AskBlend(fighter, 0.1f);
                    return 0x8A;
                }
            }
            if (FighterPad_IsPressed(fighter, 2) && (CharaInfo_GetFlags34(fighter) & 0x100)) {
                Fighter_AskBlend(fighter, 0.1f);
                return 0x46;
            }
        }
        if (FighterPad_IsPressed(fighter, 3) && !Fighter_IsBit(fighter, 1, 8)) {
            Fighter_AskBlend(fighter, 0.15f);
            return Fighter_GetDashWish(fighter);
        }
        if (FighterPad_IsPressed(fighter, 4)) {
            Fighter_SetBit(fighter, 0, 2, 1);
            Fighter_AskBlend(fighter, 0.15f);
            return Fighter_GetNextWish(fighter);
        }
        if (FighterPad_IsHeld(fighter, 4) && BODY_C4(Fighter_GetBody(fighter)) > 0.0f &&
            BODY_C4(Fighter_GetOldBody(fighter)) <= 0.0f) {
            Fighter_SetBit(fighter, 0, 2, 1);
            Fighter_AskBlend(fighter, 0.15f);
            return Fighter_GetNextWish(fighter);
        }
        if (!(CharaInfo_GetFlags30(fighter) & 0x1000) && FighterPad_IsPressed(fighter, 5)) {
            Fighter_SetBit(fighter, 0, 2, 1);
            Fighter_AskBlend(fighter, 0.15f);
            return 0x12;
        }
        if (Fighter_IsBit(fighter, 0, 0x100)) {
            Fighter_SetBit(fighter, 0, 2, 1);
            Fighter_AskBlend(fighter, 0.15f);
            return Fighter_GetNextWish(fighter);
        }
    }
    if (Fighter_GetMotion(fighter) == 0x2E && (CharaInfo_GetFlags34(fighter) & 0x80000) && FighterPad_IsPressed(fighter, 1)) {
        return 0x57;
    }
    if (Fighter_IsMotionOver(fighter, 0x2E)) {
        Fighter_AskBlend(fighter, 0.15f);
        return Fighter_GetNextWish(fighter);
    }
    if (Fighter_IsBit(fighter, 0, 0x20)) {
        Fighter_AskBlend(fighter, 0.15f);
        Fighter_SetBit(fighter, 0, 2, 1);
        return Fighter_GetNextWish(fighter);
    }
    if (Fight_IsRingStage() && Fighter_IsBit(fighter, 0, 0x40)) {
        Fighter_AskBlend(fighter, 0.15f);
        Fighter_SetBit(fighter, 0, 2, 1);
        return Fighter_GetNextWish(fighter);
    }
    return STATE_NONE;
}

/* State 0xA ends. */
void FighterJumpFall_End(Fighter *fighter) {
}

/* State 0xB: it rushes on until it stands on something (guess). */
void FighterLiftChase_Begin(Fighter *fighter) {
    Fighter_StartMotion(fighter, 0x2F);
    Fighter_SetBit(fighter, 0, 2, 1);
    Fighter_AskSound(fighter, 0x31);
}

/* State 0xB, each picture. */
void FighterLiftChase_Update(Fighter *fighter) {
    s32 yawKind = 1;
    s32 pitchKind = 9;
    f32 speed = Move_GetSpeed(fighter, 0xF);
    f32 step = STEP_ANY;

    switch (Fighter_GetMotion(fighter)) {
        case 0x2F:
            Fighter_StepMotionTo(fighter, 0x30, 0);
            break;
        case 0x30:
            Fighter_StepMotionLoop(fighter, 0);
            if (Fighter_IsOnSomething(fighter)) {
                Fighter_SetNextMotion(fighter, 0x31);
            }
            break;
        case 0x31:
            speed = 0.0f;
            Fighter_StepMotion(fighter, 0);
            step = GRAVITY;
            yawKind = 5;
            pitchKind = 13;
            break;
    }
    Fighter_Turn(fighter, yawKind, pitchKind, TWO_PI, 1.0f);
    Fighter_SetDir(fighter, 3, 0.3f);
    Fighter_Move(fighter, speed, step);
    Fighter_Fall(fighter);
    FighterFx_SetBits(fighter, 0x1000);
    FighterFx_SetBits(fighter, 0x80000000000);
}

/* State 0xB: the state that follows, or -1. */
s32 FighterLiftChase_GetNext(Fighter *fighter) {
    if (FighterPad_IsPressed(fighter, 0)) {
        return 0x59;
    }
    if (FighterPad_IsPressed(fighter, 3)) {
        return 0x7E;
    }
    if (FighterPad_IsPressed(fighter, 1)) {
        return 0x6D;
    }
    if (Fighter_IsMotionOver(fighter, 0x31)) {
        Fighter_AskBlend(fighter, 0.15f);
        return Fighter_GetNextWish(fighter);
    }
    return STATE_NONE;
}

/* State 0xB ends. */
void FighterLiftChase_End(Fighter *fighter) {
}

/* State 0xC: a jump from the ground into flight (guess). */
void FighterHighJump_Begin(Fighter *fighter) {
    Fighter_StartMotion(fighter, 0x1A5);
    Fighter_SetBit(fighter, 0, 2, 1);
    Fighter_AskSound(fighter, 0x1F);
    Fighter_Say(fighter, 0xD);
}

/* State 0xC, each picture: fast at first, slower up to the end of the motion. */
void FighterHighJump_Update(Fighter *fighter) {
    f32 speed;
    f32 rise;
    f32 riseStep;
    f32 rate;

    if (Fighter_IsBit(fighter, 0, 0x100)) {
        speed = Move_GetSpeed(fighter, 1) * FighterPad_GetMoveSize(fighter);
    } else {
        speed = Move_GetSpeed(fighter, 0) * FighterPad_GetMoveSize(fighter);
    }
    rise = Move_GetSpeed(fighter, 0x10);
    riseStep = Move_GetAccel(fighter, 0);
    rate = 1.0f - Fighter_GetMotionRate(fighter);
    riseStep *= 0.5f;
    speed *= rate;
    rise *= rate;
    Fighter_StepMotion(fighter, 0);
    Fighter_Turn(fighter, 0, 12, QUARTER_PI, 0.3f);
    Fighter_SetDir(fighter, 0, 0.3f);
    Fighter_Move(fighter, speed, 0.46296293f);
    Fighter_StepFall(fighter, -rise, riseStep);
    Fighter_SetBit(fighter, 9, 0x80000, 1);
    Fighter_SetCircling(fighter, 20.0f, 50.0f);
    Fighter_SetBit(fighter, 1, 0x800000, 1);
    if (Fighter_GetGauge(fighter)->isWeak) {
        Fighter_SetBit(fighter, 6, 8, 1);
    }
    FighterFx_SetBits(fighter, 0x80000000000);
}

/* State 0xC: the state that follows, or -1. */
s32 FighterHighJump_GetNext(Fighter *fighter) {
    if (Fighter_IsBit(fighter, 2, 1)) {
        Fighter_AskBlend(fighter, 0.15f);
        return Fighter_GetNextWish(fighter);
    }
    return STATE_NONE;
}

/* State 0xC ends. */
void FighterHighJump_End(Fighter *fighter) {
}

/* States 0xD, 0xE: a short dash (guess), the second one at the other fighter. */
void FighterShortDash_Begin(Fighter *fighter) {
    Fighter_StartMotion(fighter, 0x17);
    if (Fighter_GetState(fighter) == 0xE) {
        if (!FighterPad_IsHeld(fighter, 8)) {
            Fighter_SetBit(fighter, 0, 2, 1);
        }
    } else {
        Fighter_Turn(fighter, 0, 12, PI, 0.0f);
    }
    if (Fighter_IsBit(fighter, 0, 0x200)) {
        Fighter_AskSound(fighter, 0x23);
    } else if (Fighter_IsBit(fighter, 0, 0x100)) {
        Fighter_AskSound(fighter, 0x39);
    } else {
        Fighter_AskSound(fighter, 0x1E);
    }
    Fighter_SetBit(fighter, 14, 0x200, 1);
    Fighter_NoteLesson(fighter, 2);
}

/* States 0xD, 0xE, each picture. */
void FighterShortDash_Update(Fighter *fighter) {
    f32 speed = 0.0f;
    f32 step = 0.0f;
    f32 fast;
    s32 timeMin;
    s32 timeMax;
    s32 motion;
    f32 angle;
    f32 side;

    if (Fighter_IsBit(fighter, 0, 0x100)) {
        fast = Move_GetSpeed(fighter, 5);
        timeMin = Move_GetTime(fighter, 3);
        timeMax = Move_GetTime(fighter, 2);
    } else {
        fast = Move_GetSpeed(fighter, 4);
        timeMin = Move_GetTime(fighter, 1);
        timeMax = Move_GetTime(fighter, 0);
    }
    switch (Fighter_GetMotion(fighter)) {
        case 0x17:
            speed = fast;
            Fighter_StepMotionTo(fighter, 0x18, 0);
            step = 1.8518518f;
            if (fighter->stateTime > timeMin && FighterPad_IsPressed(fighter, 3)) {
                Fighter_SetNextMotion(fighter, 0x20);
            }
            FighterFx_SetBits(fighter, 0x1000);
            if (Fighter_IsBit(fighter, 0, 4)) {
                FighterFx_SetBits(fighter, 0x200000000);
            }
            break;
        case 0x18:
            speed = fast;
            step = 1.8518518f;
            Fighter_StepMotionLoop(fighter, 0);
            if (Fighter_GetState(fighter) == 0xE) {
                if (!Fighter_IsBit(fighter, 0, 1)) {
                    Fighter_SetNextMotion(fighter, 0x19);
                } else if (!Fighter_IsBit(fighter, 0, 2) && Fighter_IsBit(fighter, 4, 0x80)) {
                    Fighter_SetNextMotion(fighter, 0x19);
                }
            }
            if (fighter->stateTime > timeMax) {
                Fighter_SetNextMotion(fighter, 0x19);
            } else if (fighter->stateTime > timeMin && FighterPad_IsPressed(fighter, 3)) {
                Fighter_SetNextMotion(fighter, 0x20);
            } else if (Fighter_IsOnSomething(fighter)) {
                Fighter_SetNextMotion(fighter, 0x19);
                speed = 0.0f;
                Fighter_GetBody(fighter)->speed = speed;
            }
            FighterFx_SetBits(fighter, 0x1000);
            if (Fighter_IsBit(fighter, 0, 4)) {
                FighterFx_SetBits(fighter, 0x200000000);
            }
            break;
        case 0x19:
            speed = 0.0f;
            if (!Fighter_IsBit(fighter, 0, 2)) {
                step = Fighter_IsBit(fighter, 1, 4) ? 0.46296293f : GRAVITY;
            } else {
                step = 0.46296293f;
            }
            Fighter_StepMotion(fighter, 0);
            if (Fighter_IsBit(fighter, 0, 4)) {
                Fighter_SetBit(fighter, 0, 2, 0);
            }
            if (FighterPad_IsPressed(fighter, 3)) {
                Fighter_SetNextMotion(fighter, 0x20);
            }
            break;
        case 0x20:
            Fighter_StepMotion(fighter, 0);
            speed = 0.0f;
            step = GRAVITY;
            if (Fighter_IsMotionNew(fighter) && Fighter_IsBit(fighter, 0, 4)) {
                FighterFx_SetBits(fighter, 0x400000000);
            }
            if (Fighter_IsOnSomething(fighter)) {
                Fighter_GetBody(fighter)->speed = 0.0f;
            }
            if (Fighter_IsBit(fighter, 0, 4)) {
                Fighter_SetBit(fighter, 0, 2, 0);
            }
            break;
    }
    motion = -1;
    angle = Angle_Wrap(atan2f(Fighter_GetBody(fighter)->dir[0], Fighter_GetBody(fighter)->dir[2]) - fighter->unk150);
    side = fabsf(sinf(angle));
    if (angle < 0.0f) {
        switch (Fighter_GetMotion(fighter)) {
            case 0x17:
                motion = 0x1A;
                break;
            case 0x18:
                motion = 0x1B;
                break;
            case 0x19:
                motion = 0x1C;
                break;
        }
    } else {
        switch (Fighter_GetMotion(fighter)) {
            case 0x17:
                motion = 0x1D;
                break;
            case 0x18:
                motion = 0x1E;
                break;
            case 0x19:
                motion = 0x1F;
                break;
        }
    }
    if (motion >= 0) {
        Fighter_SetMixRate(fighter, side);
        Fighter_SetMixMotion(fighter, motion);
    }
    if (Fighter_GetState(fighter) == 0xE && Fighter_IsBit(fighter, 0, 1)) {
        Fighter_TurnAround(fighter, fast, Move_GetTurn(fighter, 0), 0.0f, Move_GetAngle(fighter, 0), 0.0f,
                      QUARTER_PI, 0.3f, Fighter_IsBit(fighter, 0, 2));
    } else {
        Fighter_Turn(fighter, 5, 12, QUARTER_PI, 0.3f);
    }
    Fighter_SetDir(fighter, 3, 0.3f);
    Fighter_Move(fighter, speed, step);
    if (Fighter_IsBit(fighter, 1, 4)) {
        Fighter_StopFall(fighter);
        if (fighter->nextMotion == 0x19 || fighter->nextMotion == 0x20) {
            fighter->stateFlags |= 2;
        }
    } else {
        Fighter_Fall(fighter);
    }
    Fighter_SetCircling(fighter, 20.0f, 50.0f);
    if (Fighter_IsBit(fighter, 0, 1) && Fighter_GetState(fighter) == 0xE && Fighter_IsBit(fighter, 0, 2)) {
        f32 rate = 0.0f;
        f32 lean;

        switch (Fighter_GetMotion(fighter)) {
            case 0x17:
                rate = Fighter_GetMotionRate(fighter);
                break;
            case 0x18:
                rate = 1.0f;
                break;
            case 0x19:
            case 0x20:
                rate = 1.0f - Fighter_GetMotionRate(fighter);
                break;
        }
        lean = Fighter_GetOtherMidPitch(fighter);
        if (lean > 0.0f) {
            lean *= 0.5f;
        }
        Fighter_GetBody(fighter)->lean = lean * rate;
        Fighter_LimitLean(fighter, 10.0f);
    }
    if (Fighter_GetState(fighter) == 0xE) {
        Fighter_SetBit(fighter, 1, 0x800000, 1);
    } else {
        Fighter_SetBit(fighter, 1, 0x40, 1);
    }
    if (Fighter_IsBit(fighter, 0, 0x100)) {
        Fighter_SetBit(fighter, 0, 2, 1);
    }
    if (Fighter_GetGauge(fighter)->isWeak) {
        Fighter_SetBit(fighter, 6, 8, 1);
    }
    FighterFx_SetBits(fighter, 0x80000000000);
}

/* States 0xD, 0xE: the state that follows, or -1. */
s32 FighterShortDash_GetNext(Fighter *fighter) {
    if (Fighter_GetMotion(fighter) != 0x20) {
        s32 next;
        s32 mask = 0x1A;

        if (Fighter_HasMaxPowerSkill(fighter, 3)) {
            mask |= 0x10000;
        }
        next = Fighter_GetWish(fighter, mask);

        if (next != STATE_NONE) {
            Fighter_AskBlend(fighter, 0.15f);
            return next;
        }
        if (FighterPad_IsPressed(fighter, 0)) {
            if (Fighter_HasMaxPowerSkill(fighter, 1) && Fighter_IsBit(fighter, 0, 1)) {
                return FighterState_Join(0x1E, 0x64);
            }
            Fighter_AskBlend(fighter, 0.1f);
            return 0x63;
        }
        if (CharaInfo_GetFlags34(fighter) & 0x800) {
            if (FighterPad_IsPushed(fighter, 2) && Fighter_HasKi(fighter, ShotKind_GetKi(fighter, 4))) {
                Fighter_AskBlend(fighter, 0.1f);
                return 0x8B;
            }
            if (FighterPad_IsPushed(fighter, 3) && Fighter_HasKi(fighter, ShotKind_GetKi(fighter, 7)) &&
                Fighter_CanAddBlast(fighter)) {
                Fighter_AskBlend(fighter, 0.1f);
                return 0x8C;
            }
        }
        if (FighterPad_IsPressed(fighter, 2) && (CharaInfo_GetFlags34(fighter) & 0x100)) {
            Fighter_AskBlend(fighter, 0.1f);
            return 0x45;
        }
        if (Fighter_IsBit(fighter, 1, 4)) {
            if (FighterPad_IsPressed(fighter, 4)) {
                Fighter_AskBlend(fighter, 0.15f);
                return CharaInfo_GetFlags30(fighter) & 0x1000 ? 0xC : 0x11;
            }
            if (FighterPad_IsPressed(fighter, 5)) {
                Fighter_AskBlend(fighter, 0.15f);
                return CharaInfo_GetFlags30(fighter) & 0x1000 ? 0xA : 0x12;
            }
        }
    }
    if (Fighter_GetMotion(fighter) == 0x20 && Fighter_IsStickReversed(fighter)) {
        Fighter_AskBlend(fighter, 0.15f);
        Fighter_SetBit(fighter, 14, 0x200, 1);
        if (Fighter_IsBit(fighter, 1, 4)) {
            Fighter_SetBit(fighter, 1, 4, 0);
            Fighter_SetBit(fighter, 0, 2, 1);
        }
        return Fighter_GetDashWish(fighter);
    }
    if (Fighter_IsMotionOver(fighter, 0x19)) {
        Fighter_AskBlend(fighter, 0.15f);
        return Fighter_GetNextWish(fighter);
    }
    if (Fighter_IsMotionOver(fighter, 0x20)) {
        Fighter_AskBlend(fighter, 0.15f);
        return Fighter_GetNextWish(fighter);
    }
    if (fighter->stateFlags & 2) {
        Fighter_AskBlend(fighter, 0.15f);
        return Fighter_GetNextWish(fighter);
    }
    return STATE_NONE;
}

/* States 0xD, 0xE end. */
void FighterShortDash_End(Fighter *fighter) {
}

/* States 0xF, 0x10: the long dash that takes ki (guess), the second one at the other fighter. */
void FighterLongDash_Begin(Fighter *fighter) {
    Fighter_SetBit(fighter, 0, 2, 1);
    switch (Fighter_GetOldState(fighter)) {
        case 0x4A:
        case 0x4B:
        case 0x4C:
        case 0x4D:
        case 0x4E:
        case 0x4F:
        case 0x50:
        case 0x51:
        case 0x52:
        case 0x53:
        case 0x54:
        case 0x55:
            Fighter_Say(fighter, 0x1C);
        case 0xF:
        case 0x10:
        case 0x2B:
        case 0x2C:
        case 0x5E:
        case 0x5F:
        case 0x60:
        case 0x61:
        case 0x62:
        case 0x70:
            Fighter_StartMotion(fighter, 0x26);
            Fighter_Shake(fighter, 0.8f, 0.3f);
            if (CharaInfo_GetFlags30(fighter) & 0x10) {
                Fighter_AskSound(fighter, 0x1D);
            } else {
                Fighter_AskSound(fighter, 0x1C);
            }
            Fighter_SetBit(fighter, 14, 0x200, 1);
            break;
        case 0x13:
        case 0x14:
            Fighter_StartMotion(fighter, 0x39);
            break;
        default:
            if (Fighter_GetState(fighter) == 0x10) {
                Fighter_StartMotion(fighter, 0x23);
                Fighter_Say(fighter, 0x24);
            } else if (fighter->unkB84 > 0) {
                Fighter_StartMotion(fighter, 0x23);
            } else {
                Fighter_StartMotion(fighter, 0x39);
            }
            break;
    }
    if (Fighter_GetState(fighter) == 0x10) {
        Fighter_NoteLesson(fighter, 0x40);
    } else {
        Fighter_Turn(fighter, 0, 12, PI, 0.0f);
        Fighter_NoteLesson(fighter, 0x80);
    }
}

/* States 0xF, 0x10, each picture. */
void FighterLongDash_Update(Fighter *fighter) {
    s32 *count = &fighter->step;
    f32 speed = 0.0f;
    s32 kind = 3;
    f32 step = 0.0f;
    f32 rate = 1.0f;
    s32 isAimed = 0;
    f32 fast;
    s32 ki;

    if (Fighter_GetState(fighter) == 0x10) {
        fast = Move_GetSpeed(fighter, 6);
        ki = Move_GetKi(fighter, 0);
    } else {
        fast = Move_GetSpeed(fighter, 7);
        ki = Move_GetKi(fighter, 1);
    }
    switch (Fighter_GetMotion(fighter)) {
        case 0x39:
            if (Fighter_StepMotionTo(fighter, 0x26, 0)) {
                Fighter_AskBlend(fighter, 0.15f);
                Fighter_Shake(fighter, 0.8f, 0.3f);
                if (CharaInfo_GetFlags30(fighter) & 0x10) {
                    Fighter_AskSound(fighter, 0x1D);
                } else {
                    Fighter_AskSound(fighter, 0x1C);
                }
                Fighter_SetBit(fighter, 14, 0x200, 1);
            }
            speed = 0.0f;
            step = GRAVITY;
            rate = 0.3f;
            kind = 7;
            break;
        case 0x23:
            if (Fighter_StepMotionTo(fighter, 0x24, 0)) {
                Fighter_AskBlend(fighter, 0.15f);
                Fighter_Shake(fighter, 0.8f, 0.3f);
                if (CharaInfo_GetFlags30(fighter) & 0x10) {
                    Fighter_AskSound(fighter, 0x1D);
                } else {
                    Fighter_AskSound(fighter, 0x1C);
                }
                Fighter_SetBit(fighter, 14, 0x200, 1);
            }
            if (Fighter_GetState(fighter) == 0x10) {
                Fighter_SetBit(fighter, 7, 0x80000, 1);
            }
            speed = 0.0f;
            step = GRAVITY;
            rate = 0.3f;
            kind = 7;
            isAimed = 1;
            break;
        case 0x26:
            if (Fighter_StepMotionTo(fighter, 0x24, 0)) {
                Fighter_AskBlend(fighter, 0.15f);
            }
            speed = fast;
            step = STEP_ANY;
            kind = 3;
            rate = 1.0f;
            isAimed = 1;
            FighterFx_SetBits(fighter, 8);
            if (Fighter_GetState(fighter) == 0x10) {
                FighterFx_SetBits(fighter, 0x400);
            }
            Fighter_SetBit(fighter, 1, 0x2000, 1);
            Fighter_ShakeLarge(fighter, 0.7f, 0.1f);
            break;
        case 0x24:
            Fighter_StepMotionLoop(fighter, 0);
            speed = fast;
            Fighter_SetBit(fighter, 1, 0x2000, 1);
            Fighter_ShakeLarge(fighter, 0.7f, 0.1f);
            step = STEP_ANY;
            kind = 3;
            rate = 1.0f;
            isAimed = 1;
            if (!(CharaInfo_GetFlags30(fighter) & 0x2000)) {
                Fighter_SetBit(fighter, 3, 0x40, 1);
            }
            if (Vec_Length(Fighter_GetBody(fighter)->move) < 0.9259258f) {
                (*count)++;
                if (*count >= 16) {
                    Fighter_SetNextMotion(fighter, 0x25);
                    speed = 0.0f;
                    Fighter_GetBody(fighter)->speed = speed;
                }
            } else {
                *count = 0;
            }
            if (Fighter_GetState(fighter) == 0x10 && !Fighter_IsBit(fighter, 0, 1)) {
                Fighter_SetNextMotion(fighter, 0x25);
                isAimed = 0;
            }
            if (FighterPad_IsPressed(fighter, 3)) {
                Fighter_SetNextMotion(fighter, 0x20);
                Fighter_AskBlend(fighter, 0.15f);
            }
            if (Fighter_IsOnSomething(fighter)) {
                Fighter_SetNextMotion(fighter, 0x25);
                speed = 0.0f;
                Fighter_GetBody(fighter)->speed = speed;
            }
            if (Fighter_TakeKi(fighter, ki, 0)) {
                Fighter_SetNextMotion(fighter, 0x25);
            }
            Fighter_SetBit(fighter, 13, 8, 1);
            FighterFx_SetBits(fighter, 8);
            FighterFx_SetBits(fighter, 0x80000000000);
            if (Fighter_GetState(fighter) == 0x10) {
                FighterFx_SetBits(fighter, 0x400);
                Fighter_SetBit(fighter, 7, 0x80000, 1);
            }
            break;
        case 0x25:
            Fighter_StepMotion(fighter, 0);
            speed = 0.0f;
            step = 1.8518518f;
            rate = 1.0f;
            kind = 7;
            break;
        case 0x20:
            Fighter_StepMotion(fighter, 0);
            speed = 0.0f;
            step = GRAVITY;
            rate = 1.0f;
            kind = 7;
            if (Fighter_IsOnSomething(fighter)) {
                Fighter_GetBody(fighter)->speed = speed;
            }
            break;
    }
    if (Fighter_GetState(fighter) == 0x10 && isAimed == 1) {
        Fighter_TurnAround(fighter, fast, Move_GetTurn(fighter, 1), Move_GetTurn(fighter, 2), Move_GetAngle(fighter, 1),
                      Move_GetAngle(fighter, 2), QUARTER_PI, rate, 1);
    } else {
        Fighter_Turn(fighter, 5, 12, QUARTER_PI, rate);
    }
    Fighter_SetDir(fighter, kind, 0.3f);
    Fighter_Move(fighter, speed, step);
    if (Fighter_GetMotion(fighter) == 0x24) {
        if (Fighter_GetState(fighter) != 0x10) {
            f32 rise = Move_GetSpeed(fighter, 8);

            if (FighterPad_IsHeld(fighter, 4)) {
                Fighter_StepFall(fighter, -rise, GRAVITY);
            } else if (FighterPad_IsHeld(fighter, 5)) {
                Fighter_StepFall(fighter, rise, GRAVITY);
            } else {
                Fighter_Fall(fighter);
            }
        } else {
            Fighter_Fall(fighter);
        }
    } else {
        Fighter_Fall(fighter);
    }
    if (Fighter_IsBit(fighter, 0, 1) && Fighter_GetState(fighter) == 0x10) {
        f32 part = 0.0f;
        f32 lean;

        switch (Fighter_GetMotion(fighter)) {
            case 0x39:
                part = 0.0f;
                break;
            case 0x23:
                part = Fighter_GetMotionRate(fighter);
                break;
            case 0x26:
                part = Fighter_GetMotionRate(fighter) * 2.0f;
                if (part > 1.0f) {
                    part = 1.0f;
                }
                break;
            case 0x24:
                part = 1.0f;
                break;
            case 0x25:
            case 0x20:
                part = 1.0f - Fighter_GetMotionRate(fighter);
                break;
        }
        lean = Fighter_GetBody(fighter)->pitch;
        if (lean < -LEAN_MAX) {
            lean = -LEAN_MAX;
        }
        if (lean > LEAN_MAX) {
            lean = LEAN_MAX;
        }
        Fighter_GetBody(fighter)->lean = lean * part;
        Fighter_LimitLean(fighter, 10.0f);
    }
    Fighter_SetCircling(fighter, 20.0f, 50.0f);
    Fighter_SetBit(fighter, 1, 0x800000, 1);
    Fighter_SetBit(fighter, 8, 4, 1);
    if (Fighter_GetState(fighter) == 0x10) {
        Fighter_SetBit(fighter, 5, 0x40, 1);
    }
    if (Fighter_GetState(fighter) == 0xF) {
        Fighter_SetBit(fighter, 1, 0x40, 1);
    }
}

/* States 0xF, 0x10: the state that follows, or -1. */
s32 FighterLongDash_GetNext(Fighter *fighter) {
    if (Fighter_GetState(fighter) == 0x10 && Fighter_GetMotion(fighter) == 0x24) {
        if (FighterPad_IsHeld(fighter, 7)) {
            if (FighterPad_IsPressed(fighter, 4)) {
                Fighter_GetBody(fighter)->speed *= 0.5f;
                return 0x13;
            }
            if (FighterPad_IsPressed(fighter, 5)) {
                Fighter_GetBody(fighter)->speed *= 0.5f;
                return 0x14;
            }
        }
        if (FighterPad_IsHeld(fighter, 0)) {
            Fighter_AskBlend(fighter, 0.15f);
            if (!FighterPad_IsHeld(fighter, 8)) {
                return 0x62;
            }
            if (fabsf(FighterPad_GetMoveX(fighter)) > fabsf(FighterPad_GetMoveY(fighter))) {
                if (FighterPad_GetMoveX(fighter) < 0.0f) {
                    return 0x5E;
                }
                return 0x5F;
            }
            if (FighterPad_GetMoveY(fighter) < 0.0f) {
                return 0x60;
            }
            return 0x61;
        }
        if (Fighter_IsBit(fighter, 0, 0x800) && Fighter_HasMaxPowerSkill(fighter, 5) && FighterPad_IsHeld(fighter, 1)) {
            Fighter_AskBlend(fighter, 0.15f);
            return 0x6E;
        }
    }
    if (Fighter_GetMotion(fighter) == 0x20 && !Fighter_IsBit(fighter, 1, 1) && Fighter_IsMotionAtRate(fighter, 0.5f) &&
        FighterPad_IsHeld(fighter, 7)) {
        if (FighterPad_IsHeld(fighter, 8)) {
            f32 angle = Fighter_GetStickYaw(fighter);
            f32 diff;

            if (Fighter_GetState(fighter) == 0x10) {
                VuVec way;

                Fighter_GetWayToOther(fighter, way);
                diff = Angle_Wrap(angle - atan2f(way[0], way[2]));
            } else {
                diff = Angle_Wrap(angle - Fighter_GetBody(fighter)->yaw);
            }
            if (fabsf(diff) > 1.0f) {
                return 0xF;
            }
        } else if (Fighter_IsBit(fighter, 0, 1) && Fighter_GetState(fighter) == 0xF) {
            return 0x10;
        }
    }
    if (Fighter_IsMotionOver(fighter, 0x25)) {
        Fighter_AskBlend(fighter, 0.5f);
        return Fighter_GetNextWish(fighter);
    }
    if (Fighter_IsMotionOver(fighter, 0x20)) {
        Fighter_AskBlend(fighter, 0.15f);
        return Fighter_GetNextWish(fighter);
    }
    return STATE_NONE;
}

/* States 0xF, 0x10 end. */
void FighterLongDash_End(Fighter *fighter) {
}
