#include "common.h"
#include "battle/battle_work.h"
#include "battle/chara.h"
#include "battle/fighter.h"
#include "pc_settings.h"
#include "sys/vu0.h"

/*
 * What a fighter does in the states 0x22 to 0x2C: it gets up, catches itself in the air, lands; then the states 0xD9,
 * 0xE0 to 0xE4 (struggles of two fighters; all of it guess). The table gFighterStates has four
 * functions for each state: begin, each picture, choose the state that follows (or -1), end.
 */

#define PI 3.1415926f
#define TWO_PI 6.2831853f
#define QUARTER_PI 0.78539816f
#define BACK_ANGLE 0.34906584f /* 20 degrees */

#define GRAVITY 0.9259259f /* added to the speed in each picture */
#define GRAVITY_HALF 0.46296293f
#define STEP_ANY 10000.0f /* the speed changes at once */
#define STATE_NONE -1

/* The rest of FighterBody.unkC4. */
#define BODY_C4(body) (*(f32 *)&(body)->unkC4)

/* How strongly it pushes in the states 0xE0 to 0xE2; its presses of the button in state 0xE4. */
#define PUSH(fighter) ((fighter)->unkA30[0][2])
#define PRESSES(fighter) (*(s32 *)&(fighter)->unkA30[0][3])

#ifdef BT2_PC
/*
 * Square in place of turning the sticks, which still works as well. BeamStruggle_Update asks in each picture only who
 * pushes more. So each press of Square adds to a push that fades slowly: the faster the presses, the higher it stays.
 * The computer pushes 0.2 (level 0), 0.8 (3), 1.2 (5) or 1.5 (7), as in the original. A press adds less than would make it
 * easy, and more once they come fast, or only a machine could beat level 7.
 */
#define MASH(fighter) ((fighter)->unkA30[1][1])
#define MASH_ACTION 27 /* Square, whatever the player's buttons are */
#define MASH_PUSH 0.6f
#define MASH_PUSH_FAST 1.0f
#define MASH_FAST 0.9f /* from this push on */
#define MASH_FADE 0.88f
/*
 * In a clash a press counts as so many moves of the stick, two of them in a picture at most: 99 is meant to be really
 * hard (about 10 presses each second). The computer reaches 32 (level 0), 64 (3) or 80 (5 and 7) in the 2.5 seconds:
 * even at about 3, 6 or 8.
 */
#define MASH_COUNT 4

static s32 Struggle_IsMashed(Fighter *fighter) {
    return PC_SETTINGS->useStruggleButton && !gBattle->side[fighter->side].unk1C4 &&
           FighterPad_IsPressed(fighter, MASH_ACTION);
}
#endif

/* Bits of Fighter.stateFlags, in the states 0xD9 and 0xE4. */
#define BACK_OVER 1
#define CLASH_BONUS 1 /* it comes from the states 0xB8 to 0xC0 */

s32 rand(void);
f32 tanf(f32 x);
void Fighter_StartMotion(Fighter *fighter, s32 motion); /* starts a motion */
void Fighter_SetNextMotion(Fighter *fighter, s32 motion);
void Fighter_AskBlend(Fighter *fighter, f32 arg1);
s32 Fighter_StepMotion(Fighter *fighter, s32 flags);
void Fighter_StepMotionLoop(Fighter *fighter, s32 flags);
s32 Fighter_IsMotionAtRate(Fighter *fighter, f32 rate);
s32 Fighter_IsMotionOver(Fighter *fighter, s32 motion);
f32 Fighter_GetMotionRate(Fighter *fighter);   /* the same as a part of its length */
void FighterView_Shake(Fighter *fighter, f32 power, f32 time);
s32 Fighter_TakeHealth(Fighter *fighter, s32 value, s32 bits); /* damage to itself */
s32 Fighter_TakeKi(Fighter *fighter, s32 value, s32 isForced); /* takes ki away */
s32 Fighter_IsKiEmpty(Fighter *fighter); /* no ki left */
void Fighter_ClearItemFlag(Fighter *fighter, u64 mask);
void FighterFx_SetBits(Fighter *fighter, u64 bits);
s32 FighterPad_IsPressed(Fighter *fighter, s32 button); /* just pressed (guess) */
f32 Side_GetRadius(s32 side); /* radius of the fighter (guess) */
void Fighter_SetCircling(Fighter *fighter, f32 near, f32 far);
void Fighter_AskSound(Fighter *fighter, s32 num); /* a sound */
void Fighter_GetOtherPos(Fighter *fighter, f32 *pos); /* of the other fighter */
s32 Fighter_GetOtherSide(Fighter *fighter); /* side of the other one */
f32 Angle_Wrap(f32 angle); /* brings it between -pi and pi */
void Fighter_NoteLesson(Fighter *fighter, s32 bits);
s32 Fighter_GetTechNum(Fighter *fighter); /* which of its attacks (guess) */
s32 Fight_IsRingStage(void); /* the fight is on stage 4 */
void Fight_AddRingWait(s32 time);
void Fighter_ShakeSmall(Fighter *fighter, f32 time);
void Fighter_Shake(Fighter *fighter, f32 power, f32 time); /* shakes the controller (guess) */
void Fighter_Say(Fighter *fighter, s32 num);
void Fighter_Turn(Fighter *fighter, s32 yawKind, s32 pitchKind, f32 max, f32 rate); /* turns it */
void Fighter_TurnAround(Fighter *fighter, f32 speed, f32 yawStep, f32 pitchStep, f32 yawMax, f32 pitchMax, f32 turnMax, f32 turnRate, u8 hasPitch); /* turns it to where the other one will be */
void Fighter_SetDir(Fighter *fighter, s32 kind, f32 rate);
void Fighter_Move(Fighter *fighter, f32 to, f32 step);
void Fighter_Fall(Fighter *fighter);
s32 Fighter_GetOldState(Fighter *fighter);  /* the state before this one */
s32 Fighter_GetNextState(Fighter *fighter); /* the state that is asked for, or -1 */
void Fighter_AimBody(Fighter *fighter, s32 motionDown, s32 motionUp, u8 isNew); /* bends it to the other one */
s32 Fighter_GetIdleMotion(Fighter *fighter); /* the motion of a fighter that does nothing */
f32 FighterPad_GetStickTurn(Fighter *fighter); /* how far the sticks turned */
s32 Fighter_IsBackward(Fighter *fighter, u8 isKept);
s32 Fighter_GetWish(Fighter *fighter, s32 mask); /* what its buttons ask for (guess) */
s32 Fighter_GetNextWish(Fighter *fighter);           /* what it does without a wish (guess) */
s32 Fighter_GetAttackWish(Fighter *fighter, s32 mask);
s32 Tech_GetKind(Fighter *fighter, s32 attack); /* values of its attacks */
s32 Large_GetFlags(Fighter *fighter, s32 attack);
void PoseChara_ResetSphere(Chara *chara);
void CharaSway_Push(Chara *chara, f32 *dir, f32 max);
f32 Stage_GetInnerRadius(void); /* radius of the stage */
f32 Stage_GetTop(void); /* its highest place */
f32 Vec_Length(f32 *v);  /* length */

/* States 0x22 to 0x25: it gets up (guess), each time in another way. Begins. */
void FighterGetUp_Begin(Fighter *fighter) {
    s32 motion = 0;
    s32 sound = -1;

    switch (Fighter_GetState(fighter)) {
        case 0x22:
            motion = Fighter_IsBackward(fighter, 0) ? 0xF4 : 0xF3;
            if (Fighter_GetGauge(fighter)->isBattered && !Fighter_GetGauge(fighter)->unk2A) {
                Fighter_Say(fighter, (rand() & 1) ? 0x20 : 0x21);
                Fighter_GetGauge(fighter)->unk2A = 1;
            }
            break;
        case 0x23:
            motion = Fighter_IsBackward(fighter, 0) ? 0xF6 : 0xF5;
            sound = 0x1F;
            break;
        case 0x24:
            motion = Fighter_IsBackward(fighter, 0) ? 0xF8 : 0xF7;
            sound = 0x1F;
            break;
        case 0x25:
            motion = 0x114;
            sound = 0x1F;
            if (Fighter_IsBackward(fighter, 0)) {
                Fighter_GetBody(fighter)->yaw = Angle_Wrap(Fighter_GetBody(fighter)->yaw + PI);
            }
            break;
    }
    Fighter_StartMotion(fighter, motion);
    if (sound >= 0) {
        Fighter_AskSound(fighter, sound);
    }
}

/* States 0x22 to 0x25, each picture. */
void FighterGetUp_Update(Fighter *fighter) {
    Fighter_StepMotion(fighter, 0);
    Fighter_Turn(fighter, 5, 12, QUARTER_PI, 0.3f);
    Fighter_SetDir(fighter, 7, 0.3f);
    Fighter_Move(fighter, 0.0f, GRAVITY_HALF);
    Fighter_Fall(fighter);
    Fighter_SetBit(fighter, 3, 0x4000, 1);
    Fighter_SetCircling(fighter, 20.0f, 50.0f);
}

/* States 0x22 to 0x25: the state that follows, or -1. */
s32 FighterGetUp_GetNext(Fighter *fighter) {
    f32 rate = 0.7f;

    if (Fighter_GetState(fighter) != 0x22) {
        rate = 0.5f;
    }
    if (Fighter_GetMotionRate(fighter) > rate) {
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
        return Fighter_GetNextWish(fighter);
    }
    return STATE_NONE;
}

/* States 0x22 to 0x25 end. */
void FighterGetUp_End(Fighter *fighter) {
}

/* State 0x26: it catches itself in the air (guess). Begins. */
void FighterAirRecover_Begin(Fighter *fighter) {
    Fighter_GetMotion(fighter); /* not used */
    Fighter_StartMotion(fighter, Fighter_IsBackward(fighter, 0) ? 0xFC : 0xFB);
    Fighter_SetBit(fighter, 0, 2, 1);
    if (Fighter_IsBit(fighter, 0, 1)) {
        if (Motion_GetFlags(Fighter_GetMotion(fighter)) & 0x1000000) {
            Fighter_Turn(fighter, 2, 12, TWO_PI, 0.0f);
        } else {
            Fighter_Turn(fighter, 1, 12, TWO_PI, 0.0f);
        }
    }
}

/* State 0x26, each picture. */
void FighterAirRecover_Update(Fighter *fighter) {
    Fighter_StepMotion(fighter, 0);
    Fighter_Turn(fighter, 5, 13, QUARTER_PI, 0.3f);
    Fighter_SetDir(fighter, 7, 0.3f);
    Fighter_Move(fighter, 0.0f, GRAVITY_HALF);
    Fighter_Fall(fighter);
    Fighter_SetBit(fighter, 3, 0x4000, 1);
    Fighter_SetBit(fighter, 6, 4, 1);
    Fighter_SetBit(fighter, 1, 0x800000, 1);
}

/* State 0x26: the state that follows, or -1. */
s32 FighterAirRecover_GetNext(Fighter *fighter) {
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
        return Fighter_GetNextWish(fighter);
    }
    return STATE_NONE;
}

/* State 0x26 ends. */
void FighterAirRecover_End(Fighter *fighter) {
    Fighter_SetBit(fighter, 2, 0x100, 1);
}

/* States 0x27 to 0x2C: it lands on its feet or rolls off when it hits the ground (guess). Begins. */
void FighterBreakfall_Begin(Fighter *fighter) {
    s32 motion = 0x114;

    if (Fighter_IsBackward(fighter, 0)) {
        Fighter_GetBody(fighter)->yaw = Angle_Wrap(Fighter_GetBody(fighter)->yaw + PI);
    }
    switch (Fighter_GetState(fighter)) {
        case 0x27:
        case 0x28:
            motion = 0x114;
            break;
        case 0x29:
            motion = 0x115;
            Fighter_SetBit(fighter, 0, 2, 1);
            break;
        case 0x2A:
            Fighter_SetBit(fighter, 0, 2, 1);
            Fighter_GetBody(fighter)->speed = 0.0f;
            motion = 0x116;
            Fighter_GetBody(fighter)->yaw = Angle_Wrap(Fighter_GetBody(fighter)->yaw + PI);
            Fighter_GetBody(fighter)->angle[1] = Angle_Wrap(Fighter_GetBody(fighter)->angle[1] + PI);
            break;
        case 0x2B:
            motion = 0x117;
            Fighter_SetBit(fighter, 0, 2, 1);
            break;
        case 0x2C:
            Fighter_SetBit(fighter, 0, 2, 1);
            Fighter_GetBody(fighter)->speed = 0.0f;
            motion = 0x118;
            Fighter_GetBody(fighter)->yaw = Angle_Wrap(Fighter_GetBody(fighter)->yaw + PI);
            Fighter_GetBody(fighter)->angle[1] = Angle_Wrap(Fighter_GetBody(fighter)->angle[1] + PI);
            break;
    }
    Fighter_StartMotion(fighter, motion);
    Fighter_AskSound(fighter, 0x21);
}

/* States 0x27 to 0x2C, each picture. */
void FighterBreakfall_Update(Fighter *fighter) {
    Fighter_StepMotion(fighter, 0);
    Fighter_Turn(fighter, 5, 13, QUARTER_PI, 0.3f);
    Fighter_SetDir(fighter, 7, 0.3f);
    Fighter_Move(fighter, 0.0f, GRAVITY);
    Fighter_Fall(fighter);
    if (Fighter_IsBit(fighter, 0, 0x100)) {
        Fighter_SetBit(fighter, 0, 2, 1);
    }
}

/* States 0x27 to 0x2C: the state that follows, or -1. */
s32 FighterBreakfall_GetNext(Fighter *fighter) {
    if (Fighter_GetState(fighter) == 0x28 && Fighter_GetMotionRate(fighter) > 0.4f) {
        Fighter_AskBlend(fighter, 0.15f);
        return Fighter_IsBit(fighter, 0, 1) ? 0xE : 0xD;
    }
    if (Fighter_IsBit(fighter, 2, 1)) {
        Fighter_AskBlend(fighter, 0.15f);
        switch (Fighter_GetState(fighter)) {
            case 0x27:
            case 0x29:
            case 0x2A:
                return Fighter_GetNextWish(fighter);
            case 0x2B:
            case 0x2C:
                return 0x10;
            case 0x28:
                return Fighter_IsBit(fighter, 0, 1) ? 0xE : 0xD;
        }
    }
    return STATE_NONE;
}

/* States 0x27 to 0x2C end. */
void FighterBreakfall_End(Fighter *fighter) {
    Fighter_SetBit(fighter, 2, 0x100, 1);
}

/* State 0xD9: it vanishes and comes back on the other side of the stage, high above (guess). Begins. */
void FighterWarpAway_Begin(Fighter *fighter) {
    Fighter_StartMotion(fighter, 0x10C);
    Fighter_GetBody(fighter)->speed = 0.0f;
    BODY_C4(Fighter_GetBody(fighter)) = 0.0f;
    FighterFx_SetBits(fighter, 0x2000);
    Fighter_AskSound(fighter, 0x20);
    Fighter_ShakeSmall(fighter, 0.2f);
    Fighter_SetBit(fighter, 0, 2, 1);
}

/* State 0xD9, each picture. The new place lies on a line from the other fighter through the middle of the stage. */
void FighterWarpAway_Update(Fighter *fighter) {
    s32 *time = &fighter->step;

    switch (Fighter_GetMotion(fighter)) {
        case 0x10C:
            if (Fighter_StepMotion(fighter, 0)) {
                Fighter_SetBit(fighter, 9, 0x4000, 1);
                (*time)++;
                if (*time >= 9) {
                    VuVec otherPos;
                    VuVec pos;
                    VuVec dir;
                    f32 top;
                    f32 len;
                    f32 dist;

                    Fighter_GetOtherPos(fighter, otherPos);
                    top = Stage_GetTop();
                    dir[0] = -otherPos[0];
                    dir[2] = -otherPos[2];
                    dir[1] = -tanf(BACK_ANGLE) * sqrtf(dir[0] * dir[0] + dir[2] * dir[2]);
                    if (Vec_Length(dir) < 0.001f) {
                        dir[0] = 0.0f;
                        dir[1] = -sinf(BACK_ANGLE);
                        dir[2] = cosf(BACK_ANGLE);
                    } else {
                        sceVu0Normalize(dir, dir);
                    }
                    len = (top - otherPos[1]) / dir[1];
                    if (len < 300.0f) {
                        len = 300.0f;
                    }
                    pos[0] = otherPos[0] + dir[0] * len;
                    pos[1] = otherPos[1] + dir[1] * len;
                    pos[2] = otherPos[2] + dir[2] * len;
                    if (Fight_IsRingStage()) {
                        len = 300.0f - Side_GetRadius(fighter->side);
                    } else {
                        len = Stage_GetInnerRadius() - Side_GetRadius(fighter->side);
                    }
                    dist = sqrtf(pos[0] * pos[0] + pos[2] * pos[2]);
                    if (dist > len) {
                        len /= dist;
                        pos[0] *= len;
                        pos[2] *= len;
                    }
                    sceVu0CopyVector(Fighter_GetBody(fighter)->pos, pos);
                    Fighter_AskBlend(fighter, 0.15f);
                    Fighter_Turn(fighter, 1, 13, TWO_PI, 1.0f);
                    PoseChara_ResetSphere(fighter->chara);
                    Fighter_SetBit(fighter, 3, 0x800, 1);
                    Fighter_SetBit(fighter, 14, 0x40, 1);
                    Fighter_SetBit(fighter, 15, 0x20, 1);
                    Fighter_SetBit(fighter, 7, 0x200, 1);
                    Fighter_SetNextMotion(fighter, Fighter_GetIdleMotion(fighter));
                    *time = 0;
                }
            }
            Fighter_SetBit(fighter, 3, 0xF, 1);
            break;
        case 0:
        case 1:
        case 0x32:
        case 0x33:
            (*time)++;
            if (*time == 5) {
                FighterFx_SetBits(fighter, 0x4000);
            }
            if (*time >= 6) {
                Fighter_StepMotion(fighter, 0);
                if (Fighter_GetMotionRate(fighter) > 0.3f) {
                    fighter->stateFlags |= BACK_OVER;
                }
            } else {
                Fighter_SetBit(fighter, 9, 0x4000, 1);
                Fighter_SetBit(fighter, 3, 0xF, 1);
            }
            break;
    }
    Fighter_Turn(fighter, 5, 13, QUARTER_PI, 0.3f);
    Fighter_SetDir(fighter, 7, 0.3f);
    Fighter_Move(fighter, 0.0f, GRAVITY);
    Fighter_Fall(fighter);
}

/* State 0xD9: the state that follows, or -1. */
s32 FighterWarpAway_GetNext(Fighter *fighter) {
    if (fighter->stateFlags & BACK_OVER) {
        Fighter_AskBlend(fighter, 0.15f);
        if (Fighter_GetNextState(fighter) != STATE_NONE) {
            return Fighter_GetNextState(fighter);
        }
        return Fighter_GetNextWish(fighter);
    }
    return STATE_NONE;
}

/* State 0xD9 ends. */
void FighterWarpAway_End(Fighter *fighter) {
}

/* States 0xE0 to 0xE2: its blast meets that of the other fighter, and both push (guess); one state for each of three
 * attacks. Begins. */
void FighterBeamStruggle_Begin(Fighter *fighter) {
    s32 motion = 0;
    s32 attack = 2;

    switch (Fighter_GetState(fighter)) {
        case 0xE0:
            motion = 0x11F;
            attack = 2;
            break;
        case 0xE1:
            motion = 0x141;
            attack = 3;
            break;
        case 0xE2:
            motion = 0x163;
            attack = 4;
            break;
    }
    if (Tech_GetKind(fighter, attack) == 1) {
        motion = 0x183;
    }
    Fighter_StartMotion(fighter, motion);
    Fighter_NoteLesson(fighter, 0x400000);
#ifdef BT2_PC
    MASH(fighter) = 0.0f;
#endif
}

/* States 0xE0 to 0xE2, each picture. The sticks give the strength; more of it with a button that costs ki. */
void FighterBeamStruggle_Update(Fighter *fighter) {
    s32 attack = Fighter_GetTechNum(fighter);
    s32 motionDown = -1;
    s32 motionUp = -1;
    VuVec dir;

    Fighter_StepMotionLoop(fighter, 0);
    switch (Fighter_GetMotion(fighter)) {
        case 0x11F:
            motionDown = 0x126;
            motionUp = 0x12D;
            break;
        case 0x141:
            motionDown = 0x148;
            motionUp = 0x14F;
            break;
        case 0x163:
            motionDown = 0x16A;
            motionUp = 0x171;
            break;
        case 0x183:
            motionDown = 0x185;
            motionUp = 0x187;
            break;
    }
    if (motionDown >= 0 && motionUp >= 0 && !(Large_GetFlags(fighter, attack) & 0x400000)) {
        Fighter_AimBody(fighter, motionDown, motionUp, 1);
    }
    Fighter_Turn(fighter, 5, 12, QUARTER_PI, 0.3f);
    Fighter_SetDir(fighter, 6, 0.3f);
    Fighter_Move(fighter, 0.0f, GRAVITY);
    Fighter_Fall(fighter);
    Fighter_SetBit(fighter, 13, 8, 1);
    Fighter_SetBit(fighter, 13, 1, 1);
    Fighter_SetBit(fighter, 13, 0x10, 1);
    Fighter_SetBit(fighter, 9, 0x200000, 1);
    FighterFx_SetBits(fighter, 0x8000);
    FighterView_Shake(fighter, 5.0f, 0.1f);
    Fighter_Shake(fighter, 1.0f, 0.1f);
    Fighter_SetBit(fighter, 9, 0x1000, 1);
    Fighter_SetBit(fighter, 3, 0xF, 1);
    Fighter_SetBit(fighter, 15, 0x100000, 1);
    dir[0] = -sinf(Fighter_GetBody(fighter)->angle[1]);
    dir[1] = 0.0f;
    dir[2] = -cosf(Fighter_GetBody(fighter)->angle[1]);
    sceVu0ScaleVector(dir, dir, 0.5f);
    CharaSway_Push(fighter->chara, dir, 4.0f);
    if (!Fighter_IsBit(fighter, 7, 0x40000)) {
        if (!Fighter_IsBit(fighter, 0, 0x4000) && FighterPad_IsPressed(fighter, 7)) {
            Fighter_SetBit(fighter, 7, 0x40000, 1);
            Fighter_Say(fighter, 0x17);
        }
    } else {
        Fighter_TakeKi(fighter, 400, 1);
        if (Fighter_IsKiEmpty(fighter)) {
            Fighter_SetBit(fighter, 7, 0x40000, 0);
            Fighter_SetBit(fighter, 0, 0x4000, 1);
        }
    }
    PUSH(fighter) = FighterPad_GetStickTurn(fighter);
#ifdef BT2_PC
    MASH(fighter) *= MASH_FADE;
    if (Struggle_IsMashed(fighter)) {
        MASH(fighter) += MASH(fighter) < MASH_FAST ? MASH_PUSH : MASH_PUSH_FAST;
    }
    if (PUSH(fighter) < MASH(fighter)) {
        PUSH(fighter) = MASH(fighter);
    }
#endif
    if (Fighter_GetState(fighter) == 0xE2) {
        PUSH(fighter) *= 1.1f;
    }
    if (Fighter_IsBit(fighter, 7, 0x40000)) {
        PUSH(fighter) *= (f32)Fighter_GetGauge(fighter)->ki / (f32)Fighter_GetGauge(fighter)->kiMax * 0.5f + 1.3f;
    } else if (Fighter_IsBit(fighter, 0, 0x4000)) {
        PUSH(fighter) *= 0.9f;
    }
    if (Fighter_IsBit(fighter, 7, 0x800)) {
        Fighter_SetBit(fighter, 7, 0x40000, 0);
    } else {
        Fighter_SetBit(fighter, 15, 0x10, 1);
    }
}

/* States 0xE0 to 0xE2: the state that follows, or -1. */
s32 FighterBeamStruggle_GetNext(Fighter *fighter) {
    if (Fighter_IsBit(fighter, 7, 0x2000)) {
        Fighter_AskBlend(fighter, 0.15f);
        Fight_AddRingWait(120);
        return Fighter_GetNextWish(fighter);
    }
    if (Fighter_IsBit(fighter, 7, 0x1000)) {
        Fighter_AskBlend(fighter, 0.15f);
        return 0xE3;
    }
    return STATE_NONE;
}

/* States 0xE0 to 0xE2 end. */
void FighterBeamStruggle_End(Fighter *fighter) {
    Fighter_SetBit(fighter, 7, 0x40000, 0);
}

/* State 0xE3: it has lost that struggle (guess). Begins. */
void FighterBeamLoss_Begin(Fighter *fighter) {
    Fighter_StartMotion(fighter, 0x189);
}

/* State 0xE3, each picture. */
void FighterBeamLoss_Update(Fighter *fighter) {
    Fighter_StepMotion(fighter, 0);
    Fighter_Turn(fighter, 5, 12, QUARTER_PI, 0.3f);
    Fighter_SetDir(fighter, 6, 0.3f);
    Fighter_Move(fighter, 0.0f, GRAVITY);
    Fighter_Fall(fighter);
    Fighter_SetBit(fighter, 9, 0x1000, 1);
    Fighter_SetBit(fighter, 13, 8, 1);
    Fighter_SetBit(fighter, 13, 1, 1);
    Fighter_SetBit(fighter, 13, 0x10, 1);
    Fighter_SetBit(fighter, 9, 0x200000, 1);
    Fighter_SetBit(fighter, 6, 4, 1);
    Fighter_SetBit(fighter, 3, 0xF, 1);
    Fighter_SetBit(fighter, 6, 8, 1);
    FighterFx_SetBits(fighter, 0x8000);
    Fighter_SetBit(fighter, 15, 0x100000, 1);
}

/* State 0xE3: the state that follows, or -1. */
s32 FighterBeamLoss_GetNext(Fighter *fighter) {
    if (Fighter_IsBit(fighter, 7, 0x2000)) {
        Fighter_AskBlend(fighter, 0.15f);
        Fighter_SetBit(fighter, 1, 0x40000, 1);
        Fighter_SetBit(fighter, 1, 0x80000, 1);
        Fighter_SetBit(fighter, 6, 0x10, 1);
        if (Fighter_HasItemFlag(Fighter_Get(Fighter_GetOtherSide(fighter)), 0x80000000)) {
            Fighter_SetBit(fighter, 0, 0x4000, 1);
            Fighter_TakeKi(fighter, 100000, 1);
            Fighter_ClearItemFlag(Fighter_Get(Fighter_GetOtherSide(fighter)), 0x80000000);
        }
        return 0x21;
    }
    return STATE_NONE;
}

/* State 0xE3 ends. */
void FighterBeamLoss_End(Fighter *fighter) {
}

/* State 0xE4: both fighters fly into each other, and the faster button wins (guess). Begins. */
void FighterRushClash_Begin(Fighter *fighter) {
    Fighter_StartMotion(fighter, fighter->side == 0 ? 0x18A : 0x18B);
    PRESSES(fighter) = 0;
#ifdef BT2_PC
    MASH(fighter) = 0.0f;
#endif
    Fighter_NoteLesson(fighter, 0x200000);
    switch (Fighter_GetOldState(fighter)) {
        case 0xB8:
        case 0xB9:
        case 0xBA:
        case 0xBB:
        case 0xBC:
        case 0xBD:
        case 0xBE:
        case 0xBF:
        case 0xC0:
            fighter->stateFlags |= CLASH_BONUS;
            break;
    }
}

/* State 0xE4, each picture. The count rises with each press, and every seventh picture by itself. */
void FighterRushClash_Update(Fighter *fighter) {
    switch (Fighter_GetMotion(fighter)) {
        case 0x18A:
        case 0x18B:
            Fighter_StepMotionLoop(fighter, 0);
            Fighter_SetBit(fighter, 15, 0x10, 1);
#ifdef BT2_PC
            if (Struggle_IsMashed(fighter)) {
                MASH(fighter) += MASH_COUNT;
            }
            if (MASH(fighter) >= 1.0f) {
                s32 num = MASH(fighter) >= 2.0f ? 2 : 1;

                MASH(fighter) -= num;
                PRESSES(fighter) += num;
            } else
#endif
            if (FighterPad_IsPressed(fighter, 0x1E) || FighterPad_IsPressed(fighter, 0x1F)) {
                PRESSES(fighter)++;
            } else {
                s32 step = 7;

                PRESSES(fighter) += fighter->stateTime % step == 0;
            }
            if (fighter->stateFlags & CLASH_BONUS) {
                s32 step = 20;

                PRESSES(fighter) += fighter->stateTime % step == 0;
            }
            if (PRESSES(fighter) >= 99) {
                PRESSES(fighter) = 98;
            }
            if (Fighter_IsBit(fighter, 7, 0x8000)) {
                Fighter_AskBlend(fighter, 0.15f);
                Fighter_SetNextMotion(fighter, 0x18C);
                PRESSES(fighter)++;
                *(s32 *)&fighter->unkA30[1][0] = 30;
            }
            if (Fighter_IsBit(fighter, 7, 0x10000)) {
                Fighter_AskBlend(fighter, 0.15f);
                Fighter_SetNextMotion(fighter, 0x18D);
            }
            break;
        case 0x18C:
            Fighter_StepMotion(fighter, 0);
            break;
        case 0x18D:
            Fighter_StepMotion(fighter, 0);
            if (Fighter_IsMotionAtRate(fighter, 0.5f)) {
                Fighter_TakeHealth(fighter, 4000, 0);
                Fighter_Say(fighter, 0x1A);
            }
            Fighter_SetBit(fighter, 6, 4, 1);
            Fighter_SetBit(fighter, 6, 8, 1);
            break;
    }
    Fighter_TurnAround(fighter, 0.9259258f, 0.0f, 0.0f, 0.0f, 0.0f, QUARTER_PI, 0.3f, 1);
    Fighter_GetBody(fighter)->yaw = Angle_Wrap(Fighter_GetBody(fighter)->yaw + 0.5f);
    Fighter_SetDir(fighter, 3, 0.3f);
    Fighter_Move(fighter, 0.9259258f, STEP_ANY);
    Fighter_Fall(fighter);
    Fighter_SetBit(fighter, 13, 8, 1);
    Fighter_SetBit(fighter, 13, 1, 1);
    Fighter_SetBit(fighter, 13, 0x10, 1);
    Fighter_SetBit(fighter, 9, 0x200000, 1);
    Fighter_Shake(fighter, 1.0f, 0.1f);
    Fighter_SetBit(fighter, 9, 0x1000, 1);
    Fighter_SetBit(fighter, 3, 0xF, 1);
    Fighter_SetBit(fighter, 15, 0x100000, 1);
}

/* State 0xE4: the state that follows, or -1. */
s32 FighterRushClash_GetNext(Fighter *fighter) {
    if (Fighter_IsMotionOver(fighter, 0x18C)) {
        Fighter_AskBlend(fighter, 0.15f);
        return Fighter_GetNextWish(fighter);
    }
    if (Fighter_IsMotionOver(fighter, 0x18D)) {
        if (Fighter_HasItemFlag(Fighter_Get(Fighter_GetOtherSide(fighter)), 0x80000000)) {
            Fighter_SetBit(fighter, 0, 0x4000, 1);
            Fighter_TakeKi(fighter, 100000, 1);
            Fighter_ClearItemFlag(Fighter_Get(Fighter_GetOtherSide(fighter)), 0x80000000);
        }
        return 0x99;
    }
    return STATE_NONE;
}

/* State 0xE4 ends. */
void FighterRushClash_End(Fighter *fighter) {
}
