#include "common.h"
#include "battle/battle_main.h"
#include "battle/chara.h"
#include "battle/fighter.h"
#include "sys/vu0.h"

/*
 * The large attacks of a fighter, the states 0xAC to 0xD8 (guess): those with ki, and those in which it flies at the
 * other one. Each group has a state for each of three attacks, whose motions are alike: the first begins with 0x11C, the second with 0x13E,
 * the third with 0x160, all of them after 0x182 when that one is played in front. The table gFighterStates has four
 * functions for each state: begin, each picture, choose the state that follows (or -1), end.
 */

#define PI 3.1415926f
#define TWO_PI 6.2831853f
#define QUARTER_PI 0.78539816f

#define GRAVITY 0.9259259f /* added to the speed in each picture */
#define STEP_ANY 10000.0f  /* the speed changes at once */
#define LEAN_MAX 1.0995573f /* 63 degrees */
#define STATE_NONE -1
#define CHARGE_MAX 151 /* pictures that a motion is held at most */

/* The rest of FighterBody.unkC4. */
#define BODY_C4(body) (*(f32 *)&(body)->unkC4)

/* Two parts of Fighter.unkA30: how far the attack is charged, 0 to 1, and pictures that are left after it (guess). */
#define CHARGE(fighter) ((fighter)->unkA30[0][0])
#define REST(fighter) (*(s32 *)&(fighter)->unkA30[0][1])

/* Sums over the motions of an attack. */
#define RUSH(fighter, idx) (*(s32 *)&(fighter)->unkA90[idx])

/* The second motion's data in the character: halfwords, the second is its length (guess). */
#define MOTION_DATA(chara) (*(u16 **)&(chara)->coord.unk54[0x208])

/* Bits of what an attack can do, Large_GetFlags. */
#define ATTACK_NO_FX 0x10

/* Bits of Fighter.stateFlags in the states 0xB8 to 0xC0 and 0xD0 to 0xD5: the second kind of them. */
#define KIND_SECOND 1

#define SLOT_LAST 4 /* the last of the special attacks */
#define MOTION_OTHER 0x10 /* of Motion_GetFlags: the attack is the other fighter's (guess) */
/* Bits of Fighter.stateFlags in the states 0xC1 to 0xC6. */
#define ATTACK_OVER 1
#define ATTACK_LONG 2 /* it goes on after the hit (guess) */
/* Fighter.unkA30 in these states: the time in pictures that Large_GetRest gives. */
#define WAIT(fighter, i) (((s32 *)(fighter)->unkA30)[i])
/* Fighter.unkA90: how many hits, then their times, then the first and last picture with a hit (guess). */
#define HIT_NUM(fighter) (((s32 *)(fighter)->unkA90)[0])
#define HIT_FIRST(fighter) (((s32 *)(fighter)->unkA90)[6])
#define HIT_LAST(fighter) (((s32 *)(fighter)->unkA90)[7])

/* Another view of Chara. */
typedef struct {
    u8 unk0[0xAF0];
    s32 unkAF0;
    u8 unkAF4[0xEC];
    f32 unkBE0;
    u8 unkBE4[0x14];
    u16 *unkBF8; /* a motion; [3]: where its root's keys are, in words */
} ActChara;

#define CHARA(fighter) ((ActChara *)(fighter)->chara)

extern VuVec gVecZeroPoint; /* 0, 0, 0, 1 */

void Fighter_StartMotion(Fighter *fighter, s32 motion); /* starts a motion */
void Fighter_SetNextMotion(Fighter *fighter, s32 motion);
void Fighter_AskBlend(Fighter *fighter, f32 arg1);
void Fighter_SkipBlend(Fighter *fighter);
s32 Fighter_StepMotion(Fighter *fighter, s32 flags);
u8 Fighter_StepMotionTo(Fighter *fighter, s32 next, s32 flags);
void Fighter_StepMotionLoop(Fighter *fighter, s32 flags);
s32 Fighter_IsMotionNew(Fighter *fighter); /* the motion has just begun (guess) */
f32 Fighter_GetMotionFrame(Fighter *fighter); /* the picture of the motion */
f32 Fighter_GetMotionRate(Fighter *fighter); /* the picture of the motion as a part of its length */
f32 Fighter_GetMotionLength(Fighter *fighter); /* its length (guess) */
void Fighter_SetMotionSpeed(Fighter *fighter, f32 speed);
void FighterView_EndFlight(Fighter *fighter);
s32 Fighter_TakeHealth(Fighter *fighter, s32 value, s32 bits); /* gives the damage */
s32 Fighter_TakeKi(Fighter *fighter, s32 value, s32 isForced); /* takes ki away */
void Fighter_ClearItemFlag(Fighter *fighter, u64 mask);
void FighterFx_SetBits(Fighter *fighter, u64 bits);
s32 FighterPad_IsPressed(Fighter *fighter, s32 button); /* just pressed (guess) */
s32 FighterPad_IsHeld(Fighter *fighter, s32 button); /* held (guess) */
s32 FighterPad_GetButtons(Fighter *fighter, s32 action); /* the buttons of an action */
void Fighter_AskSound(Fighter *fighter, s32 num); /* a sound */
void Fighter_GetOtherAngles(Fighter *fighter, f32 *angle); /* of the other fighter */
s32 Fighter_GetOtherSide(Fighter *fighter); /* side of the other one */
void Fighter_GetOtherSpherePos(Fighter *fighter, f32 *pos); /* where to stand next to the other fighter (guess) */
f32 Angle_Wrap(f32 angle); /* brings it between -pi and pi */
void Fighter_NoteLesson(Fighter *fighter, s32 bits);
void Fighter_SetStartCenter(Fighter *fighter, f32 *center);
s32 Fighter_GetTechNum(Fighter *fighter); /* which attack it uses, 2 to 4 for the three of these states (guess) */
void Fight_AddRingWait(s32 time);
void Fighter_ShakeLarge(Fighter *fighter, f32 power, f32 time);
void Fighter_ShakeSmall(Fighter *fighter, f32 time);
void Fighter_Shake(Fighter *fighter, f32 power, f32 time); /* shakes the controller (guess) */
void Fighter_Turn(Fighter *fighter, s32 yawKind, s32 pitchKind, f32 max, f32 rate); /* turns it */
void Fighter_TurnAround(Fighter *fighter, f32 speed, f32 yawStep, f32 pitchStep, f32 yawMax, f32 pitchMax,
                        f32 turnMax, f32 turnRate, s32 hasPitch); /* turns it to where the other one will be */
void Fighter_SetAngles(Fighter *fighter, f32 yaw, f32 pitch);
void Fighter_SetDir(Fighter *fighter, s32 kind, f32 rate);
void Fighter_Move(Fighter *fighter, f32 to, f32 step);
void Fighter_Fall(Fighter *fighter);
void Fighter_AimByStick(Fighter *fighter, f32 step, f32 scale);
s32 Fighter_GetState(Fighter *fighter);
void Fighter_AimBody(Fighter *fighter, s32 motionDown, s32 motionUp, u8 isNew);
void Fighter_LimitLean(Fighter *fighter, f32 far);
s32 Fighter_GetNextWish(Fighter *fighter); /* what it does without a wish (guess) */
f32 Move_GetTurn(Fighter *fighter, s32 idx); /* an angle in each picture (guess) */
f32 Move_GetAngle(Fighter *fighter, s32 idx); /* an angle */
s32 Tech_IsAimed(Fighter *fighter, s32 attack);
s32 Large_GetFlags(Fighter *fighter, s32 attack); /* bits of what the attack can do (guess) */
f32 Large_GetTime(Fighter *fighter, s32 attack); /* seconds that it lasts (guess) */
s32 Large_GetRest(Fighter *fighter, s32 attack); /* pictures of rest after it (guess) */
s32 Large_GetDamage(Fighter *fighter, s32 attack, u8 arg2); /* the damage of an attack */
s32 Large_GetKi(Fighter *fighter, s32 attack); /* its ki */
s32 Large_GetHealthCost(Fighter *fighter, s32 attack);
f32 Large_GetChargeTime(Fighter *fighter, s32 attack); /* seconds to charge it (guess) */
f32 Large_GetFlySpeed(Fighter *fighter, s32 attack); /* the speed of a flight with it (guess) */
s32 CharaMotion_GetMark(Chara *chara, s64 marks, s32 arg2, s32 arg3);
f32 Vec_Length(f32 *v); /* length */
void Fighter_StartMotion(Fighter *fighter, s32 motion); /* starts a motion */
void Fighter_SetMixMotion(Fighter *fighter, s32 motion); /* mixes a second motion in (guess) */
s32 Fighter_IsMotionAtFrame(Fighter *fighter, f32 frame);
void FighterView_Shake(Fighter *fighter, f32 power, f32 time);
void FighterView_StartCharaFlight(Fighter *fighter, s32 idx);
void Side_ShakeViewNear(f32 *pos, f32 near, f32 far, f32 power, f32 time);
void Side_ShakePadNear(f32 *pos, f32 near, f32 far, f32 power, f32 time);
s32 Tech_GetKind(Fighter *fighter, s32 attack); /* values of its attacks */
s32 Tech_GetMotionNum(Fighter *fighter, s32 attack);
s32 CharaMotion_HasMark(Chara *chara, s64 mark);
void CharaSway_Push(Chara *chara, f32 *dir, f32 max);
void FighterView_StartFlight(Fighter *fighter, f32 *from, f32 *fromWay, f32 *look, f32 *lookWay, f32 *aim, f32 *aimWay,
                             s32 fromNode, s32 fromNodeEnd, s32 aimNode, s32 aimNodeEnd, f32 yaw, f32 yawWay,
                             f32 pitch, f32 pitchWay, f32 dist, f32 distWay, s32 time, s32 flags); /* moves the view */
void FighterModel_Free(Fighter *fighter);
void FighterModel_SetMotion(Fighter *fighter, s32 motion);
s32 FighterModel_StepMotion(Fighter *fighter);
void FighterModel_SetShadow(Fighter *fighter, u8 isOn);
f32 Side_GetHeight(s32 side);                           /* the height of the fighter */
s32 Fighter_GetOtherFlags38(Fighter *fighter);
void Fighter_SaveStart(Fighter *fighter);
void Fighter_AskPlace(Fighter *fighter, s32 arg1, s32 arg2, u8 isOwn); /* asks for a place */
s32 Fighter_GetRushStep(Fighter *fighter); /* the number of its motion in the attack */
void Fighter_TurnByStick(Fighter *fighter, f32 yawStep, f32 pitchStep, f32 rate);
void Fighter_FallFree(Fighter *fighter);
void Fighter_StepFall(Fighter *fighter, f32 to, f32 step); /* its speed up or down (guess) */
void Fighter_StopFall(Fighter *fighter);
s32 Fighter_IsTouchingGround(Fighter *fighter, f32 angle); /* it comes against the ground */
s32 Fighter_IsTouchingWall(Fighter *fighter, f32 angle); /* it comes against a wall */
s32 Tech_GetId(Fighter *fighter, s32 attack);
s32 Large_GetHealthSteal(Fighter *fighter, s32 attack); /* the health that it takes over */

/* The view of a blast (guess): each of the three attacks has its own. */
void FighterBlast_StartView(Fighter *fighter, s32 attack) {
    s32 view = 0;

    if (!Fighter_IsBit(fighter, 7, 0x20000)) {
        switch (attack) {
            case 2:
                view = 0;
                break;
            case 3:
                view = 1;
                break;
            case 4:
                view = 2;
                break;
        }
        FighterView_StartCharaFlight(fighter, view);
    }
}

/* The view of the other kind of blast (guess). */
void FighterBlast_StartFrontView(Fighter *fighter) {
    FighterView_StartCharaFlight(fighter, 3);
}

/* The bits of a fighter that fires a blast (guess): what cannot hit it. */
void FighterBlast_SetSafe(Fighter *fighter, u8 isFiring) {
    if (!Fighter_IsBit(fighter, 7, 0x20000)) {
        if (isFiring) {
            Fighter_SetBit(fighter, 3, 0xA, 1);
            Fighter_SetBit(fighter, 9, 0x20000, 1);
        } else {
            Fighter_SetBit(fighter, 3, 0xF, 1);
            Fighter_SetBit(fighter, 9, 0x10000, 1);
            Fighter_SetBit(fighter, 15, 0x100000, 1);
        }
        Fighter_SetBit(fighter, 9, 0x200000, 1);
    }
}

/* Shakes the view and the controller, when a blast begins (step 0) and while it lasts (step 1). */
void FighterBlast_Shake(Fighter *fighter, s32 attack, s32 step) {
    switch (step) {
        case 0:
            if (Large_GetFlags(fighter, attack) & 0x800000) {
                s32 num = CharaMotion_GetMark(fighter->chara, 0x400, 0, 2);

                if (num == 1) {
                    s32 frame = CharaMotion_GetMark(fighter->chara, 0x400, 0, 0) - 4;

                    if (frame < 0) {
                        frame = 0;
                    }
                    if (Fighter_IsMotionAtFrame(fighter, frame)) {
                        if (Large_GetFlags(fighter, attack) & 0x4000000) {
                            Side_ShakeViewNear(Fighter_GetBody(fighter)->pos, 100.0f, 1000.0f, 10.0f, 0.2f);
                            Side_ShakePadNear(Fighter_GetBody(fighter)->pos, 100.0f, 1000.0f, 1.0f, 0.3f);
                        } else {
                            FighterView_Shake(fighter, 10.0f, 0.2f);
                            Fighter_Shake(fighter, 1.0f, 0.3f);
                        }
                    }
                } else if (num >= 2) {
                    if (CharaMotion_HasMark(fighter->chara, 0x400)) {
                        if (Large_GetFlags(fighter, attack) & 0x4000000) {
                            Side_ShakeViewNear(Fighter_GetBody(fighter)->pos, 100.0f, 1000.0f, 10.0f, 0.1f);
                            Side_ShakePadNear(Fighter_GetBody(fighter)->pos, 100.0f, 1000.0f, 1.0f, 0.2f);
                        } else {
                            FighterView_Shake(fighter, 10.0f, 0.1f);
                            Fighter_Shake(fighter, 1.0f, 0.2f);
                        }
                    }
                }
            }
            break;
        case 1:
            if (Large_GetFlags(fighter, attack) & 0x1000000) {
                if (Large_GetFlags(fighter, attack) & 0x4000000) {
                    Side_ShakeViewNear(Fighter_GetBody(fighter)->pos, 100.0f, 1000.0f, 3.0f, 0.1f);
                    Side_ShakePadNear(Fighter_GetBody(fighter)->pos, 100.0f, 1000.0f, 1.0f, 0.1f);
                } else {
                    FighterView_Shake(fighter, 3.0f, 0.1f);
                    Fighter_Shake(fighter, 1.0f, 0.1f);
                }
            }
            break;
    }
}

/* The wind of a blast blows the parts of the model backwards (guess): of some kinds as long as the blast lasts, of
 * others only while it begins. */
void FighterBlast_PushSway(Fighter *fighter, s32 attack, s32 step) {
    s32 isOn = 0;

    switch (Tech_GetKind(fighter, attack)) {
        case 0:
        case 7:
            isOn = 1;
            break;
        case 1:
        case 2:
        case 3:
        case 6:
            isOn = step == 0;
            break;
        case 4:
        case 5:
            break;
    }
    if (isOn) {
        VuVec dir;

        dir[0] = -sinf(Fighter_GetBody(fighter)->angle[1]);
        dir[1] = 0.0f;
        dir[2] = -cosf(Fighter_GetBody(fighter)->angle[1]);
        sceVu0ScaleVector(dir, dir, 0.5f);
        CharaSway_Push(fighter->chara, dir, 4.0f);
    }
}

/* Mixes in one of the motions of a rush attack (guess) and adds up its hits and its length. */
void FighterRush_SumHits(Fighter *fighter, s32 attack, s32 idx) {
    if (idx < Tech_GetMotionNum(fighter, attack)) {
        if (idx == 0) {
            RUSH(fighter, 0) = 0;
            RUSH(fighter, 6) = 0;
            RUSH(fighter, 7) = 0;
        }
        Fighter_SetMixMotion(fighter, idx + attack * 34 + 0xEF);
        if (MOTION_DATA(fighter->chara) != NULL) {
            RUSH(fighter, 0) += CharaMotion_GetMark(fighter->chara, 0x200000000, 1, 2);
            if (CharaMotion_GetMark(fighter->chara, 0x20000, 1, 2) > 0) {
                RUSH(fighter, 6) += CharaMotion_GetMark(fighter->chara, 0x20000, 1, 0);
            } else {
                RUSH(fighter, 6) += MOTION_DATA(fighter->chara)[1] + 1.0f;
            }
            if (CharaMotion_GetMark(fighter->chara, 0x40000, 1, 2) > 0) {
                RUSH(fighter, 7) += CharaMotion_GetMark(fighter->chara, 0x40000, 1, 1);
            } else {
                RUSH(fighter, 7) += MOTION_DATA(fighter->chara)[1] + 1.0f;
            }
        }
    }
}

/* States 0xAC to 0xAE: a blast (guess), one state for each of three attacks. Begins and takes the ki. */
void FighterBlast_Begin(Fighter *fighter) {
    s32 attack;

    Fighter_SetBit(fighter, 7, ~0x20000, 0);
    if (Fighter_IsBit(fighter, 0, 1)) {
        Fighter_Turn(fighter, 1, 12, TWO_PI, 1.0f);
    }
    switch (Fighter_GetState(fighter)) {
        case 0xAC:
            Fighter_StartMotion(fighter, 0x11C);
            FighterFx_SetBits(fighter, 0x20000000000000);
            Fighter_SetBit(fighter, 15, 0x1000, 1);
            Fighter_NoteLesson(fighter, 0x80000);
            break;
        case 0xAD:
            Fighter_StartMotion(fighter, 0x13E);
            FighterFx_SetBits(fighter, 0x40000000000000);
            Fighter_SetBit(fighter, 15, 0x2000, 1);
            Fighter_NoteLesson(fighter, 0x80000);
            break;
        case 0xAE:
            Fighter_StartMotion(fighter, 0x182);
            FighterFx_SetBits(fighter, 0x80000000000000);
            Fighter_SetBit(fighter, 15, 0x4000, 1);
            Fighter_NoteLesson(fighter, 0x100000);
            break;
    }
    attack = Fighter_GetTechNum(fighter);
    Fighter_AskSound(fighter, 0x2B);
    if (Fighter_HasItemFlag(fighter, 0x10000000)) {
        Fighter_TakeKi(fighter, 100000, 1);
    } else {
        Fighter_TakeKi(fighter, Large_GetKi(fighter, attack), 1);
    }
    Fighter_GetGauge(fighter)->techCount[attack]++;
    fighter->unkA30[0][0] = 0.0f;
    Fighter_GetBody(fighter)->speed = 0.0f;
    BODY_C4(Fighter_GetBody(fighter)) = 0.0f;
}

/* States 0xAC to 0xAE, each picture. Each of the attacks has the same motions: it begins, gathers, fires, the blast
 * lasts, it ends. */
void FighterBlast_Update(Fighter *fighter) {
    s32 isAimed = 0;
    s32 *time = &fighter->step;
    s32 isBent = 1;
    s32 attack = Fighter_GetTechNum(fighter);

    switch (Fighter_GetMotion(fighter)) {
        case 0x182:
            Fighter_StepMotionTo(fighter, 0x160, 0);
            if (Fighter_IsMotionNew(fighter)) {
                FighterBlast_StartFrontView(fighter);
            }
            FighterBlast_SetSafe(fighter, 0);
            if (!Fighter_IsBit(fighter, 7, 0x20000)) {
                Fighter_SetBit(fighter, 9, 4, 1);
            }
            isBent = 0;
            break;
        case 0x11C:
        case 0x13E:
        case 0x160:
            if (Fighter_IsBit(fighter, 7, 0x20000)) {
                f32 len = Fighter_GetMotionLength(fighter);

                if (len > 30.0f) {
                    Fighter_SetMotionSpeed(fighter, len / 30.0f * 2.0f);
                }
            }
            Fighter_StepMotionTo(fighter, Fighter_GetMotion(fighter) + 1, 0);
            if (Fighter_IsMotionNew(fighter)) {
                FighterBlast_StartView(fighter, attack);
            }
            FighterBlast_SetSafe(fighter, 0);
            if (!Fighter_IsBit(fighter, 7, 0x20000)) {
                Fighter_SetBit(fighter, 9, 4, 1);
            }
            isAimed = 1;
            break;
        case 0x11D:
        case 0x13F:
        case 0x161: {
            Fighter_StepMotionLoop(fighter, 0);
            Fighter_ShakeLarge(fighter, 0.8f, 0.1f);
            (*time)++;
            if (Fighter_IsBit(fighter, 7, 0x20000)) {
                s32 isOver = 0;

                if (*time >= 31) {
                    isOver = 1;
                }
                if (!FighterPad_IsHeld(fighter, 1)) {
                    isOver = 1;
                }
                if (isOver) {
                    Fighter_SetNextMotion(fighter, Fighter_GetMotion(fighter) + 1);
                    *time = 0;
                }
            } else {
                if (*time >= 151) {
                    Fighter_SetBit(fighter, 7, 1, 1);
                }
                if (Fighter_IsBit(fighter, 7, 1)) {
                    Fighter_SetNextMotion(fighter, Fighter_GetMotion(fighter) + 1);
                    *time = 0;
                }
            }
            FighterBlast_SetSafe(fighter, 0);
            if (!Fighter_IsBit(fighter, 7, 0x20000)) {
                Fighter_SetBit(fighter, 9, 4, 1);
            }
            isAimed = 1;
            break;
        }
        case 0x11E:
        case 0x140:
        case 0x162: {
            f32 frame;

            if (Fighter_StepMotionTo(fighter, Fighter_GetMotion(fighter) + 1, 0)) {
                if (Large_GetFlags(fighter, Fighter_GetTechNum(fighter)) & 0x400) {
                    Fighter_TakeHealth(fighter, Fighter_GetGauge(fighter)->health - 1, 0x5B);
                    Fighter_SetBit(fighter, 6, 0x10, 1);
                }
                if (Fighter_TakeHealth(fighter, Large_GetHealthCost(fighter, attack), 0x2F)) {
                    Fighter_SetBit(fighter, 6, 4, 1);
                }
            }
            frame = Fighter_GetMotionFrame(fighter);
            if (frame < CharaMotion_GetMark(fighter->chara, 0x400, 0, 0)) {
                FighterBlast_SetSafe(fighter, 1);
            }
            if (Fighter_IsMotionNew(fighter)) {
                FighterView_EndFlight(fighter);
            }
            FighterBlast_Shake(fighter, attack, 0);
            FighterBlast_PushSway(fighter, attack, 0);
            if (Tech_IsAimed(fighter, attack)) {
                isAimed = 1;
            }
            break;
        }
        case 0x11F:
        case 0x141:
        case 0x163:
            Fighter_StepMotionLoop(fighter, 0);
            FighterBlast_Shake(fighter, attack, 1);
            FighterBlast_PushSway(fighter, attack, 1);
            (*time)++;
            if (*time >= 151) {
                Fighter_SetBit(fighter, 7, 2, 1);
            }
            if (Fighter_IsBit(fighter, 7, 2)) {
                Fighter_SetNextMotion(fighter, Fighter_GetMotion(fighter) + 3);
                *time = 0;
            }
            if (Tech_IsAimed(fighter, attack)) {
                isAimed = 1;
            }
            break;
        case 0x122:
        case 0x144:
        case 0x166:
            Fighter_StepMotion(fighter, 0);
            break;
    }
    if (isBent && !(Large_GetFlags(fighter, attack) & 0x400000)) {
        Fighter_AimBody(fighter, Fighter_GetMotion(fighter) + 7, Fighter_GetMotion(fighter) + 14, isAimed);
    }
    if (isAimed) {
        Fighter_Turn(fighter, 1, 12, QUARTER_PI, 0.3f);
        Fighter_SetDir(fighter, 2, 0.3f);
        Fighter_Move(fighter, 0.0f, GRAVITY);
    } else {
        Fighter_Turn(fighter, 5, 12, QUARTER_PI, 0.3f);
        Fighter_SetDir(fighter, 6, 0.3f);
        Fighter_Move(fighter, 0.0f, GRAVITY);
    }
    Fighter_Fall(fighter);
    Fighter_SetBit(fighter, 9, 0x200, 1);
    Fighter_SetBit(fighter, 13, 8, 1);
    Fighter_SetBit(fighter, 13, 1, 1);
    Fighter_SetBit(fighter, 13, 0x10, 1);
    Fighter_SetBit(fighter, 9, 0x40000, 1);
    Fighter_SetBit(fighter, 1, 0x800000, 1);
    if (!(Large_GetFlags(fighter, attack) & 0x10)) {
        FighterFx_SetBits(fighter, 0x8000);
    }
    if (!Fighter_IsBit(fighter, 0, 2) && !Fighter_IsBit(fighter, 0, 4)) {
        Fighter_SetBit(fighter, 0, 2, 1);
    }
}

/* States 0xAC to 0xAE: the state that follows, or -1. */
s32 FighterBlast_GetNext(Fighter *fighter) {
    if (Fighter_IsBit(fighter, 4, 0x4000000)) {
        Fighter_AskBlend(fighter, 0.15f);
        switch (Fighter_GetTechNum(fighter)) {
            case 2:
                return 0xCD;
            case 3:
                return 0xCE;
            case 4:
                return 0xCF;
        }
    }
    if (Fighter_IsBit(fighter, 2, 1)) {
        Fighter_AskBlend(fighter, 0.15f);
        if (Large_GetFlags(fighter, Fighter_GetTechNum(fighter)) & 0x200000) {
            Fighter_SetBit(fighter, 1, 0x40000, 1);
            Fighter_SetBit(fighter, 1, 0x80000, 1);
            Fighter_SetBit(fighter, 2, 0x1000, 1);
            return 0x21;
        }
        return Fighter_GetNextWish(fighter);
    }
    return STATE_NONE;
}

/* States 0xAC to 0xAE end. */
void FighterBlast_End(Fighter *fighter) {
    if (Large_GetFlags(fighter, Fighter_GetTechNum(fighter)) & 0x40000) {
        fighter->unkAC4[0] = 0;
    }
    *(s32 *)&fighter->unkA30[0][1] = Large_GetRest(fighter, Fighter_GetTechNum(fighter));
    fighter->unk14FC[5] = 0;
    if (!Fighter_IsBit(fighter, 4, 0x4000000)) {
        Fighter_ClearItemFlag(fighter, 0x8000000);
        if (Fighter_HasItemFlag(fighter, 0x10000000)) {
            Fighter_SetBit(fighter, 0, 0x4000, 1);
        }
    }
}

/* States 0xAF to 0xB1: an attack that is charged as long as the button is held, up to a limit (guess). Begins. */
void FighterChargedBlast_Begin(Fighter *fighter) {
    s32 attack;

    Fighter_SetBit(fighter, 7, ~0x20000, 0);
    if (Fighter_IsBit(fighter, 0, 1)) {
        Fighter_Turn(fighter, 1, 12, TWO_PI, 1.0f);
    }
    switch (Fighter_GetState(fighter)) {
        case 0xAF:
            Fighter_StartMotion(fighter, 0x11C);
            FighterFx_SetBits(fighter, 0x20000000000000);
            Fighter_SetBit(fighter, 15, 0x1000, 1);
            Fighter_NoteLesson(fighter, 0x80000);
            break;
        case 0xB0:
            Fighter_StartMotion(fighter, 0x13E);
            FighterFx_SetBits(fighter, 0x40000000000000);
            Fighter_SetBit(fighter, 15, 0x2000, 1);
            Fighter_NoteLesson(fighter, 0x80000);
            break;
        case 0xB1:
            Fighter_StartMotion(fighter, 0x182);
            FighterFx_SetBits(fighter, 0x80000000000000);
            Fighter_SetBit(fighter, 15, 0x4000, 1);
            Fighter_NoteLesson(fighter, 0x100000);
            break;
    }
    attack = Fighter_GetTechNum(fighter);
    Fighter_AskSound(fighter, 0x2B);
    if (Fighter_HasItemFlag(fighter, 0x10000000)) {
        Fighter_TakeKi(fighter, 100000, 1);
    } else {
        Fighter_TakeKi(fighter, Large_GetKi(fighter, attack), 1);
    }
    Fighter_GetGauge(fighter)->techCount[attack]++;
    CHARGE(fighter) = 0.0f;
    Fighter_GetBody(fighter)->speed = 0.0f;
    BODY_C4(Fighter_GetBody(fighter)) = 0.0f;
}

/* States 0xAF to 0xB1, each picture. */
void FighterChargedBlast_Update(Fighter *fighter) {
    s32 *time = &fighter->step;
    s32 *held = &fighter->unk8C4;
    s32 isCharging = 0;
    s32 canSteer = 0;
    s32 isShown = 1;
    s32 attack = Fighter_GetTechNum(fighter);

    switch (Fighter_GetMotion(fighter)) {
        case 0x182:
            if (Fighter_StepMotionTo(fighter, 0x160, 0)) {
                FighterView_EndFlight(fighter);
            }
            if (Fighter_IsMotionNew(fighter)) {
                FighterBlast_StartFrontView(fighter);
            }
            FighterBlast_SetSafe(fighter, 0);
            Fighter_SetBit(fighter, 9, 4, 1);
            isShown = 0;
            canSteer = 1;
            break;
        case 0x11C:
        case 0x13E:
        case 0x160:
            if (Fighter_IsBit(fighter, 7, 0x20000)) {
                f32 length = Fighter_GetMotionLength(fighter);

                if (length > 30.0f) {
                    Fighter_SetMotionSpeed(fighter, length / 30.0f * 2.0f);
                }
            }
            Fighter_StepMotionTo(fighter, Fighter_GetMotion(fighter) + 1, 0);
            isCharging = 1;
            canSteer = 1;
            break;
        case 0x11D:
        case 0x13F:
        case 0x161:
            Fighter_StepMotionLoop(fighter, 0);
            Fighter_ShakeLarge(fighter, 0.8f, 0.1f);
            (*held)++;
            if (!FighterPad_IsHeld(fighter, 1)) {
                Fighter_SetNextMotion(fighter, Fighter_GetMotion(fighter) + 1);
            } else {
                CHARGE(fighter) += 1.0f / (Large_GetChargeTime(fighter, attack) * 30.0f);
                if (CHARGE(fighter) > 1.0f) {
                    CHARGE(fighter) = 1.0f;
                    Fighter_SetNextMotion(fighter, Fighter_GetMotion(fighter) + 1);
                }
            }
            isCharging = 1;
            canSteer = 1;
            break;
        case 0x11E:
        case 0x140:
        case 0x162:
            if (Fighter_StepMotionTo(fighter, Fighter_GetMotion(fighter) + 1, 0)) {
                if (Fighter_TakeHealth(fighter, Large_GetHealthCost(fighter, attack), 0x2F)) {
                    Fighter_SetBit(fighter, 6, 4, 1);
                }
            }
            if (Fighter_GetMotionFrame(fighter) < CharaMotion_GetMark(fighter->chara, 0x400, 0, 0)) {
                isCharging = 1;
            } else {
                isCharging = Tech_IsAimed(fighter, attack) != 0;
            }
            FighterBlast_Shake(fighter, attack, 0);
            FighterBlast_PushSway(fighter, attack, 0);
            break;
        case 0x11F:
        case 0x141:
        case 0x163:
            Fighter_StepMotionLoop(fighter, 0);
            FighterBlast_Shake(fighter, attack, 1);
            FighterBlast_PushSway(fighter, attack, 1);
            isCharging = Tech_IsAimed(fighter, attack) != 0;
            (*time)++;
            if (*time >= CHARGE_MAX) {
                Fighter_SetBit(fighter, 7, 2, 1);
            }
            if (Fighter_IsBit(fighter, 7, 2)) {
                Fighter_SetNextMotion(fighter, Fighter_GetMotion(fighter) + 3);
                *time = 0;
            }
            break;
        case 0x122:
        case 0x144:
        case 0x166:
            Fighter_StepMotion(fighter, 0);
            break;
    }
    if (isCharging) {
        if (!FighterPad_IsHeld(fighter, 8)) {
            Fighter_SetBit(fighter, 7, 0x100000, 1);
        }
        if (Fighter_IsBit(fighter, 7, 0x100000)) {
            Fighter_AimByStick(fighter, 0.10471975f, 0.23561942f);
        }
    }
    if (isShown) {
        if (!(Large_GetFlags(fighter, attack) & 0x400000)) {
            Fighter_AimBody(fighter, Fighter_GetMotion(fighter) + 7, Fighter_GetMotion(fighter) + 14, isCharging);
        }
    }
    if (isCharging) {
        Fighter_Turn(fighter, 3, 12, QUARTER_PI, 0.3f);
        Fighter_SetDir(fighter, 2, 0.3f);
        Fighter_Move(fighter, 0.0f, GRAVITY);
    } else {
        Fighter_Turn(fighter, 5, 12, QUARTER_PI, 0.3f);
        Fighter_SetDir(fighter, 6, 0.3f);
        Fighter_Move(fighter, 0.0f, GRAVITY);
    }
    Fighter_Fall(fighter);
    Fighter_SetBit(fighter, 9, 0x200, 1);
    Fighter_SetBit(fighter, 13, 8, 1);
    Fighter_SetBit(fighter, 13, 1, 1);
    Fighter_SetBit(fighter, 13, 0x10, 1);
    if (!(Large_GetFlags(fighter, attack) & ATTACK_NO_FX)) {
        FighterFx_SetBits(fighter, 0x8000);
    }
    Fighter_SetBit(fighter, 15, 0x40, 1);
    Fighter_SetBit(fighter, 9, 0x40000, 1);
    Fighter_SetBit(fighter, 1, 0x800000, 1);
    if (!Fighter_IsBit(fighter, 0, 2) && !Fighter_IsBit(fighter, 0, 4)) {
        Fighter_SetBit(fighter, 0, 2, 1);
    }
    if (canSteer) {
        switch (FighterPad_GetButtons(fighter, 1)) {
            case 0x2000:
                Fighter_SetBit(fighter, 15, 0x8000, 1);
                break;
            case 0x4000:
                Fighter_SetBit(fighter, 15, 0x10000, 1);
                break;
            case 0x1000:
                Fighter_SetBit(fighter, 15, 0x20000, 1);
                break;
            case 0x8000:
                Fighter_SetBit(fighter, 15, 0x40000, 1);
                break;
        }
    }
}

/* States 0xAF to 0xB1: the state that follows, or -1. */
s32 FighterChargedBlast_GetNext(Fighter *fighter) {
    if (Fighter_IsBit(fighter, 4, 0x4000000)) {
        Fighter_AskBlend(fighter, 0.15f);
        switch (Fighter_GetTechNum(fighter)) {
            case 2:
                return 0xCD;
            case 3:
                return 0xCE;
            case 4:
                return 0xCF;
        }
    }
    if (Fighter_IsBit(fighter, 2, 1)) {
        Fighter_AskBlend(fighter, 0.15f);
        if (Large_GetFlags(fighter, Fighter_GetTechNum(fighter)) & 0x200000) {
            Fighter_SetBit(fighter, 1, 0x40000, 1);
            Fighter_SetBit(fighter, 1, 0x80000, 1);
            Fighter_SetBit(fighter, 2, 0x1000, 1);
            return 0x21;
        }
        return Fighter_GetNextWish(fighter);
    }
    return STATE_NONE;
}

/* States 0xAF to 0xB1 end. */
void FighterChargedBlast_End(Fighter *fighter) {
    REST(fighter) = Large_GetRest(fighter, Fighter_GetTechNum(fighter));
    fighter->unk14FC[5] = 0;
    Fighter_ClearItemFlag(fighter, 0x8000000);
    if (Fighter_HasItemFlag(fighter, 0x10000000)) {
        Fighter_SetBit(fighter, 0, 0x4000, 1);
    }
}

/* States 0xB2 to 0xB4: an attack that goes on by itself after a while (guess). Begins. */
void FighterLateBlast_Begin(Fighter *fighter) {
    s32 attack;

    Fighter_SetBit(fighter, 7, ~0x20000, 0);
    if (Fighter_IsBit(fighter, 0, 1)) {
        Fighter_Turn(fighter, 1, 12, TWO_PI, 1.0f);
    }
    switch (Fighter_GetState(fighter)) {
        case 0xB2:
            Fighter_StartMotion(fighter, 0x11C);
            FighterFx_SetBits(fighter, 0x20000000000000);
            Fighter_SetBit(fighter, 15, 0x1000, 1);
            Fighter_NoteLesson(fighter, 0x80000);
            break;
        case 0xB3:
            Fighter_StartMotion(fighter, 0x13E);
            FighterFx_SetBits(fighter, 0x40000000000000);
            Fighter_SetBit(fighter, 15, 0x2000, 1);
            Fighter_NoteLesson(fighter, 0x80000);
            break;
        case 0xB4:
            Fighter_StartMotion(fighter, 0x182);
            FighterFx_SetBits(fighter, 0x80000000000000);
            Fighter_SetBit(fighter, 15, 0x4000, 1);
            Fighter_NoteLesson(fighter, 0x100000);
            break;
    }
    attack = Fighter_GetTechNum(fighter);
    Fighter_AskSound(fighter, 0x2B);
    if (Fighter_HasItemFlag(fighter, 0x10000000)) {
        Fighter_TakeKi(fighter, 100000, 1);
    } else {
        Fighter_TakeKi(fighter, Large_GetKi(fighter, attack), 1);
    }
    Fighter_GetGauge(fighter)->techCount[attack]++;
    CHARGE(fighter) = 0.0f;
    Fighter_GetBody(fighter)->speed = 0.0f;
    BODY_C4(Fighter_GetBody(fighter)) = 0.0f;
}

/* States 0xB2 to 0xB4, each picture. */
void FighterLateBlast_Update(Fighter *fighter) {
    s32 *time = &fighter->step;
    s32 isCharging = 0;
    s32 isShown = 1;
    s32 attack = Fighter_GetTechNum(fighter);

    switch (Fighter_GetMotion(fighter)) {
        case 0x182:
            Fighter_StepMotionTo(fighter, 0x160, 0);
            if (Fighter_IsMotionNew(fighter)) {
                FighterBlast_StartFrontView(fighter);
            }
            FighterBlast_SetSafe(fighter, 0);
            Fighter_SetBit(fighter, 9, 4, 1);
            isShown = 0;
            break;
        case 0x11C:
        case 0x13E:
        case 0x160:
            Fighter_StepMotionTo(fighter, Fighter_GetMotion(fighter) + 1, 0);
            if (Fighter_IsMotionNew(fighter)) {
                FighterBlast_StartView(fighter, attack);
            }
            FighterBlast_SetSafe(fighter, 0);
            Fighter_SetBit(fighter, 9, 4, 1);
            isCharging = 1;
            break;
        case 0x11D:
        case 0x13F:
        case 0x161:
            Fighter_StepMotionLoop(fighter, 0);
            Fighter_ShakeLarge(fighter, 0.8f, 0.1f);
            (*time)++;
            if (*time >= CHARGE_MAX) {
                Fighter_SetBit(fighter, 7, 1, 1);
            }
            if (Fighter_IsBit(fighter, 7, 1)) {
                Fighter_SetNextMotion(fighter, Fighter_GetMotion(fighter) + 1);
                *time = 0;
            }
            FighterBlast_SetSafe(fighter, 0);
            Fighter_SetBit(fighter, 9, 4, 1);
            isCharging = 1;
            break;
        case 0x11E:
        case 0x140:
        case 0x162:
            if (Fighter_StepMotionTo(fighter, Fighter_GetMotion(fighter) + 1, 0)) {
                if (Fighter_TakeHealth(fighter, Large_GetHealthCost(fighter, attack), 0x2F)) {
                    Fighter_SetBit(fighter, 6, 4, 1);
                }
            }
            if (Fighter_IsMotionNew(fighter)) {
                FighterView_EndFlight(fighter);
            }
            FighterBlast_SetSafe(fighter, 1);
            FighterBlast_Shake(fighter, attack, 0);
            FighterBlast_PushSway(fighter, attack, 0);
            break;
        case 0x11F:
        case 0x141:
        case 0x163:
            Fighter_StepMotionLoop(fighter, 0);
            FighterBlast_Shake(fighter, attack, 1);
            FighterBlast_PushSway(fighter, attack, 1);
            FighterBlast_SetSafe(fighter, 1);
            (*time)++;
            if (*time >= CHARGE_MAX) {
                Fighter_SetBit(fighter, 7, 2, 1);
            }
            if (Fighter_IsBit(fighter, 7, 2)) {
                Fighter_SetNextMotion(fighter, Fighter_GetMotion(fighter) + 1);
                *time = 0;
            }
            break;
        case 0x120:
        case 0x142:
        case 0x164:
            Fighter_StepMotionTo(fighter, Fighter_GetMotion(fighter) + 1, 0);
            break;
        case 0x121:
        case 0x143:
        case 0x165:
            Fighter_StepMotionLoop(fighter, 0);
            (*time)++;
            if (*time >= CHARGE_MAX) {
                Fighter_SetBit(fighter, 7, 8, 1);
            }
            if (Fighter_IsBit(fighter, 7, 8)) {
                Fighter_SetNextMotion(fighter, Fighter_GetMotion(fighter) + 1);
                *time = 0;
            }
            break;
        case 0x122:
        case 0x144:
        case 0x166:
            Fighter_StepMotion(fighter, 0);
            break;
    }
    if (isShown) {
        if (!(Large_GetFlags(fighter, attack) & 0x400000)) {
            Fighter_AimBody(fighter, Fighter_GetMotion(fighter) + 7, Fighter_GetMotion(fighter) + 14, isCharging);
        }
    }
    Fighter_Turn(fighter, 5, 12, QUARTER_PI, 0.3f);
    Fighter_SetDir(fighter, 6, 0.3f);
    Fighter_Move(fighter, 0.0f, GRAVITY);
    Fighter_Fall(fighter);
    Fighter_SetBit(fighter, 9, 0x200, 1);
    Fighter_SetBit(fighter, 13, 8, 1);
    Fighter_SetBit(fighter, 13, 1, 1);
    Fighter_SetBit(fighter, 13, 0x10, 1);
    Fighter_SetBit(fighter, 9, 0x40000, 1);
    Fighter_SetBit(fighter, 1, 0x800000, 1);
    if (!(Large_GetFlags(fighter, attack) & ATTACK_NO_FX)) {
        FighterFx_SetBits(fighter, 0x8000);
    }
    if (!Fighter_IsBit(fighter, 0, 2) && !Fighter_IsBit(fighter, 0, 4)) {
        Fighter_SetBit(fighter, 0, 2, 1);
    }
}

/* States 0xB2 to 0xB4: the state that follows, or -1. */
s32 FighterLateBlast_GetNext(Fighter *fighter) {
    if (Fighter_IsBit(fighter, 2, 1)) {
        Fighter_AskBlend(fighter, 0.15f);
        if (Large_GetFlags(fighter, Fighter_GetTechNum(fighter)) & 0x200000) {
            Fighter_SetBit(fighter, 1, 0x40000, 1);
            Fighter_SetBit(fighter, 1, 0x80000, 1);
            Fighter_SetBit(fighter, 2, 0x1000, 1);
            return 0x21;
        }
        return Fighter_GetNextWish(fighter);
    }
    return STATE_NONE;
}

/* States 0xB2 to 0xB4 end. */
void FighterLateBlast_End(Fighter *fighter) {
    REST(fighter) = Large_GetRest(fighter, Fighter_GetTechNum(fighter));
    fighter->unk14FC[5] = 0;
    Fighter_ClearItemFlag(fighter, 0x8000000);
    if (Fighter_HasItemFlag(fighter, 0x10000000)) {
        Fighter_SetBit(fighter, 0, 0x4000, 1);
    }
}

/* States 0xB5 to 0xB7: an attack that is shot again with each press of the button, up to ten times (guess). Begins. */
void FighterRepeatBlast_Begin(Fighter *fighter) {
    s32 attack;

    Fighter_SetBit(fighter, 7, ~0x20000, 0);
    if (Fighter_IsBit(fighter, 0, 1)) {
        Fighter_Turn(fighter, 1, 12, TWO_PI, 1.0f);
    }
    switch (Fighter_GetState(fighter)) {
        case 0xB5:
            Fighter_StartMotion(fighter, 0x11C);
            FighterFx_SetBits(fighter, 0x20000000000000);
            Fighter_SetBit(fighter, 15, 0x1000, 1);
            Fighter_NoteLesson(fighter, 0x80000);
            break;
        case 0xB6:
            Fighter_StartMotion(fighter, 0x13E);
            FighterFx_SetBits(fighter, 0x40000000000000);
            Fighter_SetBit(fighter, 15, 0x2000, 1);
            Fighter_NoteLesson(fighter, 0x80000);
            break;
        case 0xB7:
            Fighter_StartMotion(fighter, 0x182);
            FighterFx_SetBits(fighter, 0x80000000000000);
            Fighter_SetBit(fighter, 15, 0x4000, 1);
            Fighter_NoteLesson(fighter, 0x100000);
            break;
    }
    attack = Fighter_GetTechNum(fighter);
    Fighter_AskSound(fighter, 0x2B);
    if (Fighter_HasItemFlag(fighter, 0x10000000)) {
        Fighter_TakeKi(fighter, 100000, 1);
    } else {
        Fighter_TakeKi(fighter, Large_GetKi(fighter, attack), 1);
    }
    Fighter_GetGauge(fighter)->techCount[attack]++;
    CHARGE(fighter) = 0.0f;
    Fighter_GetBody(fighter)->speed = 0.0f;
    BODY_C4(Fighter_GetBody(fighter)) = 0.0f;
}

/* States 0xB5 to 0xB7, each picture. */
void FighterRepeatBlast_Update(Fighter *fighter) {
    s32 *time = &fighter->step;
    s32 *shots = &fighter->unk8C4;
    s32 isOver;
    s32 isCharging = 0;
    s32 canSteer = 0;
    s32 isShown = 1;
    s32 attack = Fighter_GetTechNum(fighter);

    switch (Fighter_GetMotion(fighter)) {
        case 0x182:
            Fighter_StepMotionTo(fighter, 0x160, 0);
            if (Fighter_IsMotionNew(fighter)) {
                FighterBlast_StartFrontView(fighter);
            }
            FighterBlast_SetSafe(fighter, 0);
            Fighter_SetBit(fighter, 9, 4, 1);
            isShown = 0;
            break;
        case 0x11C:
        case 0x13E:
        case 0x160:
            Fighter_StepMotionTo(fighter, Fighter_GetMotion(fighter) + 1, 0);
            if (Fighter_IsMotionNew(fighter)) {
                FighterBlast_StartView(fighter, attack);
            }
            FighterBlast_SetSafe(fighter, 0);
            Fighter_SetBit(fighter, 9, 4, 1);
            isCharging = 1;
            break;
        case 0x11D:
        case 0x13F:
        case 0x161:
            Fighter_StepMotionLoop(fighter, 0);
            Fighter_ShakeLarge(fighter, 0.8f, 0.1f);
            (*time)++;
            if (*time >= CHARGE_MAX) {
                Fighter_SetBit(fighter, 7, 1, 1);
            }
            if (Fighter_IsBit(fighter, 7, 1)) {
                Fighter_SetNextMotion(fighter, Fighter_GetMotion(fighter) + 1);
                *time = 0;
            }
            FighterBlast_SetSafe(fighter, 0);
            Fighter_SetBit(fighter, 9, 4, 1);
            isCharging = 1;
            break;
        case 0x11E:
        case 0x140:
        case 0x162:
            if (Fighter_StepMotionTo(fighter, Fighter_GetMotion(fighter) + 1, 0)) {
                if (Fighter_TakeHealth(fighter, Large_GetHealthCost(fighter, attack), 0x2F)) {
                    Fighter_SetBit(fighter, 6, 4, 1);
                }
                (*shots)++;
            }
            if (Fighter_IsMotionNew(fighter)) {
                FighterView_EndFlight(fighter);
            }
            FighterBlast_Shake(fighter, attack, 0);
            FighterBlast_PushSway(fighter, attack, 0);
            (*time)++;
            canSteer = 1;
            isCharging = 1;
            break;
        case 0x11F:
        case 0x141:
        case 0x163:
            isOver = 0;
            Fighter_StepMotionLoop(fighter, 0);
            FighterBlast_Shake(fighter, attack, 1);
            FighterBlast_PushSway(fighter, attack, 1);
            (*time)++;
            canSteer = 1;
            isCharging = 1;
            if (*time >= (s32)(Large_GetTime(fighter, attack) * 30.0f) - 1) {
                isOver = 1;
            } else if (Fighter_GetGauge(fighter)->health == 1) {
                isOver = 1;
            } else if (*shots == 10) {
                isOver = 1;
            } else {
                if (FighterPad_IsPressed(fighter, 1) && *time >= 16) {
                    Fighter_SetNextMotion(fighter, Fighter_GetMotion(fighter) - 1);
                    Fighter_AskBlend(fighter, 0.15f);
                    *time = 0;
                }
                if (FighterPad_IsPressed(fighter, 3) || FighterPad_IsPressed(fighter, 0) ||
                    FighterPad_IsPressed(fighter, 2)) {
                    isOver = 1;
                }
            }
            if (isOver) {
                Fighter_SetNextMotion(fighter, Fighter_GetMotion(fighter) + 3);
                *time = 0;
            }
            break;
        case 0x122:
        case 0x144:
        case 0x166:
            Fighter_StepMotion(fighter, 0);
            break;
    }
    if (isShown) {
        Fighter_AimByStick(fighter, 0.10471975f, 0.23561942f);
        if (!(Large_GetFlags(fighter, attack) & 0x400000)) {
            Fighter_AimBody(fighter, Fighter_GetMotion(fighter) + 7, Fighter_GetMotion(fighter) + 14, isCharging);
        }
        Fighter_Turn(fighter, 1, 12, QUARTER_PI, 0.3f);
    } else {
        Fighter_Turn(fighter, 5, 12, QUARTER_PI, 0.3f);
    }
    Fighter_SetDir(fighter, 6, 0.3f);
    Fighter_Move(fighter, 0.0f, GRAVITY);
    Fighter_Fall(fighter);
    Fighter_SetBit(fighter, 9, 0x200, 1);
    Fighter_SetBit(fighter, 13, 8, 1);
    Fighter_SetBit(fighter, 13, 1, 1);
    Fighter_SetBit(fighter, 13, 0x10, 1);
    Fighter_SetBit(fighter, 9, 0x40000, 1);
    Fighter_SetBit(fighter, 1, 0x800000, 1);
    if (!(Large_GetFlags(fighter, attack) & ATTACK_NO_FX)) {
        FighterFx_SetBits(fighter, 0x8000);
    }
    if (!Fighter_IsBit(fighter, 0, 2) && !Fighter_IsBit(fighter, 0, 4)) {
        Fighter_SetBit(fighter, 0, 2, 1);
    }
    if (canSteer && Fighter_GetGauge(fighter)->health >= 2) {
        switch (FighterPad_GetButtons(fighter, 1)) {
            case 0x2000:
                Fighter_SetBit(fighter, 15, 1, 1);
                break;
            case 0x4000:
                Fighter_SetBit(fighter, 15, 2, 1);
                break;
            case 0x1000:
                Fighter_SetBit(fighter, 15, 4, 1);
                break;
            case 0x8000:
                Fighter_SetBit(fighter, 15, 8, 1);
                break;
        }
    }
}

/* States 0xB5 to 0xB7: the state that follows, or -1. The states 0xAC to 0xAE never come here. */
s32 FighterRepeatBlast_GetNext(Fighter *fighter) {
    if (Fighter_IsBit(fighter, 4, 0x4000000)) {
        Fighter_AskBlend(fighter, 0.15f);
        switch (Fighter_GetState(fighter)) {
            case 0xAC:
                return 0xCD;
            case 0xAD:
                return 0xCE;
            case 0xAE:
                return 0xCF;
        }
    }
    if (Fighter_IsBit(fighter, 2, 1)) {
        Fighter_AskBlend(fighter, 0.15f);
        if (Large_GetFlags(fighter, Fighter_GetTechNum(fighter)) & 0x200000) {
            Fighter_SetBit(fighter, 1, 0x40000, 1);
            Fighter_SetBit(fighter, 1, 0x80000, 1);
            Fighter_SetBit(fighter, 2, 0x1000, 1);
            return 0x21;
        }
        return Fighter_GetNextWish(fighter);
    }
    return STATE_NONE;
}

/* States 0xB5 to 0xB7 end. */
void FighterRepeatBlast_End(Fighter *fighter) {
    if (Large_GetFlags(fighter, Fighter_GetTechNum(fighter)) & 0x40000) {
        fighter->unkAC4[0] = 0;
    }
    REST(fighter) = Large_GetRest(fighter, Fighter_GetTechNum(fighter));
    fighter->unk14FC[5] = 0;
    Fighter_ClearItemFlag(fighter, 0x8000000);
    if (Fighter_HasItemFlag(fighter, 0x10000000)) {
        Fighter_SetBit(fighter, 0, 0x4000, 1);
    }
}

/* States 0xCD to 0xCF: the attack has met the other fighter and deals its damage bit by bit (guess). Begins. */
void FighterBlastCatch_Begin(Fighter *fighter) {
    s32 motion = 0;
    s32 attack;

    switch (Fighter_GetState(fighter)) {
        case 0xCD:
            motion = 0x131;
            break;
        case 0xCE:
            motion = 0x153;
            break;
        case 0xCF:
            motion = 0x175;
            break;
    }
    Fighter_StartMotion(fighter, motion);
    attack = Fighter_GetTechNum(fighter);
    Fighter_GetBody(fighter)->speed = 0.0f;
    BODY_C4(Fighter_GetBody(fighter)) = 0.0f;
    Fighter_SetBit(fighter, 7, 0x20, 1);
    if (!(Large_GetFlags(fighter, attack) & 0x8000000)) {
        s32 unit;
        s32 rest;
        s32 damage = Large_GetDamage(fighter, attack, 0);

        if (Fighter_IsBit(fighter, 0, 0x800) && attack != 4) {
            damage += damage / 5;
        }
        fighter->hitDamage = damage;
        fighter->hitDamageLeft = damage;
        fighter->hitsLeft = CharaMotion_GetMark(fighter->chara, 0x200000000, 0, 2);
        fighter->hitDamageStep = fighter->hitDamage / (fighter->hitsLeft + 5);
        fighter->hitDamageBits = 0x8000;
        switch (attack) {
            case 2:
                fighter->hitDamageBits = 0x8200;
                break;
            case 3:
                fighter->hitDamageBits = 0x8400;
                break;
            case 4:
                fighter->hitDamageBits = 0x8800;
                break;
        }
        if (Fighter_HasItemFlag(fighter, 0x8000000)) {
            fighter->hitDamageBits |= 1;
        }
        unit = 10;
        rest = fighter->hitDamageStep % unit;
        if (rest) {
            fighter->hitDamageStep = fighter->hitDamageStep - rest + unit;
        }
    }
    if (Large_GetFlags(fighter, attack) & 0x40) {
        VuVec pos;
        VuVec angle;

        Fighter_GetOtherAngles(fighter, angle);
        Fighter_SetAngles(fighter, angle[1], 0.0f);
        Fighter_SetBit(fighter, 7, 0x100, 1);
        Fighter_GetOtherSpherePos(fighter, pos);
        Fighter_SetStartCenter(fighter, pos);
        Fighter_SetBit(fighter, 3, 0x1000, 1);
        Fighter_SetBit(fighter, 1, 0x20000, 1);
        Fighter_SkipBlend(fighter);
    }
    CHARGE(fighter) = 0.0f;
}

/* States 0xCD to 0xCF, each picture. */
void FighterBlastCatch_Update(Fighter *fighter) {
    s32 attack = Fighter_GetTechNum(fighter);

    Fighter_StepMotion(fighter, 0);
    Fighter_Turn(fighter, 5, 12, QUARTER_PI, 0.3f);
    Fighter_SetDir(fighter, 6, 0.3f);
    Fighter_Move(fighter, 0.0f, GRAVITY);
    Fighter_Fall(fighter);
    Fighter_SetBit(fighter, 1, 0x40, 1);
    Fighter_SetBit(fighter, 3, 0x800, 1);
    Fighter_SetBit(fighter, 3, 0xE, 1);
    Fighter_SetBit(fighter, 13, 8, 1);
    Fighter_SetBit(fighter, 13, 0x10, 1);
    Fighter_SetBit(fighter, 13, 1, 1);
    Fighter_SetBit(fighter, 9, 0x200000, 1);
    Fighter_SetBit(fighter, 1, 0x800000, 1);
    if (!(Large_GetFlags(fighter, attack) & ATTACK_NO_FX)) {
        FighterFx_SetBits(fighter, 0x8000);
    }
    if (!Fighter_IsBit(fighter, 0, 2) && !Fighter_IsBit(fighter, 0, 4)) {
        Fighter_SetBit(fighter, 0, 2, 1);
    }
    if (fighter->unkAB9) {
        Fighter_SetBit(fighter, 5, 0x20, 1);
        Fighter_SetBit(fighter, 1, 0x2000, 1);
    }
}

/* States 0xCD to 0xCF: the state that follows, or -1. */
s32 FighterBlastCatch_GetNext(Fighter *fighter) {
    if (Fighter_IsBit(fighter, 2, 1)) {
        Fighter_SetBit(fighter, 5, 0x100, 1);
        Fighter_AskBlend(fighter, 0.15f);
        Fight_AddRingWait(90);
        return Fighter_GetNextWish(fighter);
    }
    return STATE_NONE;
}

/* States 0xCD to 0xCF end. */
void FighterBlastCatch_End(Fighter *fighter) {
    REST(fighter) = Large_GetRest(fighter, Fighter_GetTechNum(fighter));
    fighter->unk14FC[5] = 0;
    Fighter_ClearItemFlag(fighter, 0x8000000);
    if (Fighter_HasItemFlag(fighter, 0x10000000)) {
        Fighter_SetBit(fighter, 0, 0x4000, 1);
    }
}

/* States 0xD0 to 0xD5: this fighter is the one that is met, or is grabbed; in the last three the motion is repeated
 * until something ends it (guess). Begins. */
void FighterBlastCaught_Begin(Fighter *fighter) {
    s32 motion = 0;

    switch (Fighter_GetState(fighter)) {
        case 0xD0:
            motion = 0x132;
            break;
        case 0xD1:
            motion = 0x154;
            break;
        case 0xD2:
            motion = 0x176;
            break;
        case 0xD3:
            motion = 0x132;
            fighter->stateFlags |= KIND_SECOND;
            break;
        case 0xD4:
            motion = 0x154;
            fighter->stateFlags |= KIND_SECOND;
            break;
        case 0xD5:
            motion = 0x176;
            fighter->stateFlags |= KIND_SECOND;
            break;
    }
    Fighter_StartMotion(fighter, motion);
    Fighter_GetBody(fighter)->speed = 0.0f;
    BODY_C4(Fighter_GetBody(fighter)) = 0.0f;
    Fighter_SkipBlend(fighter);
    if (fighter->stateFlags & KIND_SECOND) {
        Fighter_AskSound(fighter, 0x12);
    }
    if (fighter->unkABA) {
        Fighter_Turn(fighter, 1, 12, TWO_PI, 1.0f);
    }
}

/* States 0xD0 to 0xD5, each picture. */
void FighterBlastCaught_Update(Fighter *fighter) {
    if (fighter->stateFlags & KIND_SECOND) {
        Fighter_StepMotionLoop(fighter, 0);
    } else {
        Fighter_StepMotion(fighter, 0);
    }
    Fighter_Turn(fighter, 5, 12, QUARTER_PI, 0.3f);
    Fighter_SetDir(fighter, 6, 0.3f);
    Fighter_Move(fighter, 0.0f, GRAVITY);
    Fighter_Fall(fighter);
    Fighter_SetBit(fighter, 1, 0x40, 1);
    Fighter_SetBit(fighter, 3, 0x800, 1);
    if (fighter->stateFlags & KIND_SECOND) {
        Fighter_SetBit(fighter, 3, 0xA, 1);
    } else {
        Fighter_SetBit(fighter, 3, 0xE, 1);
    }
    Fighter_SetBit(fighter, 13, 8, 1);
    Fighter_SetBit(fighter, 13, 0x10, 1);
    Fighter_SetBit(fighter, 13, 1, 1);
    Fighter_SetBit(fighter, 9, 0x200000, 1);
    FighterFx_SetBits(fighter, 0x100000000000);
    Fighter_SetBit(fighter, 1, 0x800000, 1);
    Fighter_SetBit(fighter, 6, 4, 1);
    if (fighter->unkAB9) {
        Fighter_SetBit(fighter, 6, 2, 1);
        Fighter_SetBit(fighter, 1, 0x1000, 1);
    }
}

/* States 0xD0 to 0xD5: the state that follows, or -1. Fighter.blastEndReact says how it is thrown off (guess). */
s32 FighterBlastCaught_GetNext(Fighter *fighter) {
    s32 isOver = Fighter_IsBit(fighter, 2, 1) != 0;

    if (fighter->stateFlags & KIND_SECOND) {
        if (!Fighter_IsBit(fighter, 10, 0x10)) {
            isOver = 1;
        }
    }
    if (isOver) {
        s32 next = 0x20;

        Fighter_SetBit(fighter, 2, 0x100, 1);
        switch (fighter->blastEndReact) {
            case 0:
                next = 0x20;
                break;
            case 1:
                next = 0x21;
                break;
            case 2:
                next = 0x97;
                break;
            case 3:
                next = 0x98;
                break;
            case 4:
                next = 0x99;
                break;
            case 5:
                next = Fighter_GetState(fighter) + 3;
                break;
            case 6:
                next = 0x9A;
                break;
            case 7:
                next = 0xA6;
                break;
            case 8:
                Fighter_AskBlend(fighter, 0.15f);
                return 6;
        }
        Fighter_SetBit(fighter, 1, 0x40000, 1);
        Fighter_SetBit(fighter, 1, 0x80000, 1);
        Fighter_SetBit(fighter, 6, 0x10, 1);
        if (Fighter_HasItemFlag(Fighter_Get(Fighter_GetOtherSide(fighter)), 0x80000000)) {
            Fighter_SetBit(fighter, 0, 0x4000, 1);
            Fighter_TakeKi(fighter, 100000, 1);
            Fighter_ClearItemFlag(Fighter_Get(Fighter_GetOtherSide(fighter)), 0x80000000);
        }
        if (fighter->blastHasAngle) {
            VuVec angle;
            f32 turn;
            f32 yaw;
            f32 pitch;

            Fighter_SetBit(fighter, 6, 1, 1);
            Fighter_GetOtherAngles(fighter, angle);
            turn = angle[1];
            yaw = fighter->blastYaw;
            pitch = fighter->blastPitch;
            if (fighter->isHitBehind) {
                fighter->askedYaw = Angle_Wrap(turn + yaw);
                fighter->askedPitch = pitch;
            } else {
                fighter->askedYaw = Angle_Wrap(Angle_Wrap(turn + yaw) + PI);
                fighter->askedPitch = -pitch;
            }
        }
        return next;
    }
    return STATE_NONE;
}

/* States 0xD0 to 0xD5 end. */
void FighterBlastCaught_End(Fighter *fighter) {
}

/* States 0xB8 to 0xBA and 0xBE to 0xC0: an attack in which the fighter itself flies at the other one; the second three
 * follow another state (guess). Begins. */
void FighterRushFlight_Begin(Fighter *fighter) {
    Fighter_SetBit(fighter, 7, ~0x20000, 0);
    if (Fighter_IsBit(fighter, 0, 1)) {
        Fighter_Turn(fighter, 1, 9, TWO_PI, 1.0f);
        Fighter_SetDir(fighter, 3, 1.0f);
    }
    switch (Fighter_GetState(fighter)) {
        case 0xB8:
        case 0xBE:
            Fighter_StartMotion(fighter, 0x11C);
            FighterFx_SetBits(fighter, 0x20000000000000);
            Fighter_SetBit(fighter, 15, 0x1000, 1);
            Fighter_NoteLesson(fighter, 0x80000);
            break;
        case 0xB9:
        case 0xBF:
            Fighter_StartMotion(fighter, 0x13E);
            FighterFx_SetBits(fighter, 0x40000000000000);
            Fighter_SetBit(fighter, 15, 0x2000, 1);
            Fighter_NoteLesson(fighter, 0x80000);
            break;
        case 0xBA:
        case 0xC0:
            Fighter_StartMotion(fighter, 0x182);
            FighterFx_SetBits(fighter, 0x80000000000000);
            Fighter_SetBit(fighter, 15, 0x4000, 1);
            Fighter_NoteLesson(fighter, 0x100000);
            break;
    }
    switch (Fighter_GetState(fighter)) {
        case 0xBE:
        case 0xBF:
        case 0xC0:
            fighter->stateFlags |= KIND_SECOND;
            break;
    }
    Fighter_AskSound(fighter, 0x2B);
    Fighter_SetBit(fighter, 0, 2, 1);
    if (Large_GetFlags(fighter, Fighter_GetTechNum(fighter)) & 0x20000) {
        if (!Fighter_IsBit(fighter, 8, 1)) {
            CHARA(fighter)->unkAF0 &= 0xFF00FFFF;
            CHARA(fighter)->unkAF0 |= 0x40000;
        }
    }
    CHARGE(fighter) = 0.0f;
    Fighter_GetBody(fighter)->speed = 0.0f;
    BODY_C4(Fighter_GetBody(fighter)) = 0.0f;
}

/* States 0xB8 to 0xBA and 0xBE to 0xC0, each picture. */
void FighterRushFlight_Update(Fighter *fighter) {
    s32 *still = &fighter->step;
    s32 *time = &fighter->unk8C4;
    s32 isFlying = 0;
    s32 attack = Fighter_GetTechNum(fighter);

    switch (Fighter_GetMotion(fighter)) {
        case 0x182:
            Fighter_StepMotionTo(fighter, 0x160, 0);
            if (Fighter_IsMotionNew(fighter)) {
                FighterBlast_StartFrontView(fighter);
            }
            FighterBlast_SetSafe(fighter, 0);
            Fighter_SetBit(fighter, 9, 4, 1);
            break;
        case 0x11C:
        case 0x13E:
        case 0x160:
            Fighter_StepMotionTo(fighter, Fighter_GetMotion(fighter) + 1, 0);
            if (Fighter_IsMotionNew(fighter)) {
                FighterBlast_StartView(fighter, attack);
            }
            FighterBlast_SetSafe(fighter, 0);
            Fighter_SetBit(fighter, 9, 4, 1);
            break;
        case 0x11D:
        case 0x13F:
        case 0x161:
            Fighter_StepMotionTo(fighter, Fighter_GetMotion(fighter) + 1, 0);
            FighterBlast_SetSafe(fighter, 0);
            Fighter_SetBit(fighter, 9, 4, 1);
            break;
        case 0x11E:
        case 0x140:
        case 0x162:
            Fighter_StepMotionTo(fighter, Fighter_GetMotion(fighter) + 1, 0);
            if (Fighter_IsMotionNew(fighter)) {
                Fighter_Shake(fighter, 0.8f, 0.3f);
                Fighter_SetBit(fighter, 14, 0x200, 1);
                FighterView_EndFlight(fighter);
            }
            FighterFx_SetBits(fighter, 8);
            FighterFx_SetBits(fighter, 0x80000000000);
            Fighter_SetBit(fighter, 1, 0x2000, 1);
            Fighter_SetBit(fighter, 7, 0x80000, 1);
            if (fighter->stateFlags & KIND_SECOND) {
                Fighter_SetBit(fighter, 3, 0x200, 1);
            }
            isFlying = 1;
            break;
        case 0x11F:
        case 0x141:
        case 0x163:
            Fighter_StepMotionLoop(fighter, 0);
            isFlying = 1;
            Fighter_SetBit(fighter, 3, 0x200, 1);
            Fighter_SetBit(fighter, 7, 0x80000, 1);
            FighterFx_SetBits(fighter, 8);
            FighterFx_SetBits(fighter, 0x80000000000);
            Fighter_SetBit(fighter, 1, 0x2000, 1);
            Fighter_ShakeSmall(fighter, 0.1f);
            if (Vec_Length(Fighter_GetBody(fighter)->move) < 0.9259258f) {
                (*still)++;
                if (*still >= 16) {
                    isFlying = 0;
                    Fighter_SetNextMotion(fighter, Fighter_GetMotion(fighter) + 3);
                    Fighter_GetBody(fighter)->speed = 0.0f;
                }
            } else {
                *still = 0;
            }
            (*time)++;
            if (*time > Large_GetTime(fighter, attack) * 30.0f) {
                isFlying = 0;
                Fighter_SetNextMotion(fighter, Fighter_GetMotion(fighter) + 3);
                Fighter_GetBody(fighter)->speed = 0.0f;
            }
            if (!Fighter_IsBit(fighter, 0, 1)) {
                isFlying = 0;
                Fighter_SetNextMotion(fighter, Fighter_GetMotion(fighter) + 3);
            }
            if (Fighter_IsBit(fighter, 4, 0x1000000)) {
                isFlying = 0;
                Fighter_SetNextMotion(fighter, Fighter_GetMotion(fighter) + 3);
                Fighter_GetBody(fighter)->speed = 0.0f;
            }
            break;
        case 0x122:
        case 0x144:
        case 0x166:
            Fighter_StepMotion(fighter, 0);
            break;
    }
    if (isFlying) {
        f32 speed = Large_GetFlySpeed(fighter, attack);

        if (fighter->stateFlags & KIND_SECOND) {
            Fighter_Turn(fighter, 5, 13, QUARTER_PI, 0.3f);
        } else {
            Fighter_TurnAround(fighter, speed, Move_GetTurn(fighter, 3), Move_GetTurn(fighter, 4),
                               Move_GetAngle(fighter, 3), Move_GetAngle(fighter, 4), QUARTER_PI, 0.2f, 1);
        }
        Fighter_SetDir(fighter, 3, 0.3f);
        Fighter_Move(fighter, speed, STEP_ANY);
    } else {
        Fighter_Turn(fighter, 5, 13, QUARTER_PI, 0.3f);
        Fighter_SetDir(fighter, 7, 0.3f);
        Fighter_Move(fighter, 0.0f, 1.8518518f);
    }
    Fighter_Fall(fighter);
    Fighter_SetBit(fighter, 13, 8, 1);
    Fighter_SetBit(fighter, 13, 0x10, 1);
    Fighter_SetBit(fighter, 13, 1, 1);
    if (!(Large_GetFlags(fighter, attack) & ATTACK_NO_FX)) {
        FighterFx_SetBits(fighter, 0x8000);
    }
    Fighter_SetBit(fighter, 1, 0x800000, 1);
    if (fighter->stateFlags & KIND_SECOND) {
        Fighter_SetBit(fighter, 1, 0x40, 1);
    }
    if (Fighter_IsBit(fighter, 0, 1) && !(Large_GetFlags(fighter, attack) & 0x80000000)) {
        f32 part = 0.0f;
        f32 pitch;

        switch (Fighter_GetMotion(fighter)) {
            case 0x11C:
            case 0x11D:
            case 0x13E:
            case 0x13F:
            case 0x160:
            case 0x161:
            case 0x182:
                part = 0.0f;
                break;
            case 0x11E:
            case 0x140:
            case 0x162:
                part = Fighter_GetMotionRate(fighter);
                break;
            case 0x11F:
            case 0x141:
            case 0x163:
                part = 1.0f;
                break;
            case 0x122:
            case 0x144:
            case 0x166:
                part = 1.0f - Fighter_GetMotionRate(fighter);
                break;
        }
        pitch = Fighter_GetBody(fighter)->pitch;
        if (pitch < -LEAN_MAX) {
            pitch = -LEAN_MAX;
        }
        if (pitch > LEAN_MAX) {
            pitch = LEAN_MAX;
        }
        Fighter_GetBody(fighter)->lean = pitch * part;
        Fighter_LimitLean(fighter, 10.0f);
    }
    FighterRush_SumHits(fighter, attack, fighter->stateTime);
}

/* States 0xB8 to 0xBA and 0xBE to 0xC0: the state that follows, or -1. */
s32 FighterRushFlight_GetNext(Fighter *fighter) {
    if (Fighter_IsBit(fighter, 4, 0x2000000)) {
        Fighter_SetBit(fighter, 2, 0x800, 1);
        return 0x97;
    }
    if (Fighter_IsBit(fighter, 4, 0x800000)) {
        FighterFx_SetBits(fighter, 0x20);
        switch (Fighter_GetState(fighter)) {
            case 0xB8:
            case 0xBE:
                return 0xC1;
            case 0xB9:
            case 0xBF:
                return 0xC2;
            case 0xBA:
            case 0xC0:
                return 0xC3;
        }
    }
    if (Fighter_IsBit(fighter, 2, 1)) {
        Fighter_AskBlend(fighter, 0.15f);
        if (Large_GetFlags(fighter, Fighter_GetTechNum(fighter)) & 0x40000000) {
            return 0x21;
        }
        return Fighter_GetNextWish(fighter);
    }
    return STATE_NONE;
}

/* States 0xB8 to 0xBA and 0xBE to 0xC0 end. */
void FighterRushFlight_End(Fighter *fighter, s32 next) {
    REST(fighter) = Large_GetRest(fighter, Fighter_GetTechNum(fighter));
    fighter->unk14FC[5] = 0;
    switch (next) {
        case 0xC1:
        case 0xC2:
        case 0xC3:
            break;
        default:
            if (Large_GetFlags(fighter, Fighter_GetTechNum(fighter)) & 0x20000) {
                if (!Fighter_IsBit(fighter, 8, 1)) {
                    CHARA(fighter)->unkAF0 &= 0xFF00FFFF;
                    CHARA(fighter)->unkAF0 |= 0x10000;
                }
            }
            break;
    }
}

/* States 0xBB to 0xBD: it flies at the other fighter for a special attack. Begins. */
void FighterRushLeap_Begin(Fighter *fighter) {
    Fighter_SetBit(fighter, 7, ~0x20000, 0);
    if (Fighter_IsBit(fighter, 0, 1)) {
        Fighter_Turn(fighter, 1, 12, TWO_PI, 1.0f);
    }
    switch (Fighter_GetState(fighter)) {
        case 0xBB:
            Fighter_StartMotion(fighter, 0x11C);
            FighterFx_SetBits(fighter, 0x20000000000000);
            Fighter_SetBit(fighter, 15, 0x1000, 1);
            Fighter_NoteLesson(fighter, 0x80000);
            break;
        case 0xBC:
            Fighter_StartMotion(fighter, 0x13E);
            FighterFx_SetBits(fighter, 0x40000000000000);
            Fighter_SetBit(fighter, 15, 0x2000, 1);
            Fighter_NoteLesson(fighter, 0x80000);
            break;
        case 0xBD:
            Fighter_StartMotion(fighter, 0x182);
            FighterFx_SetBits(fighter, 0x80000000000000);
            Fighter_SetBit(fighter, 15, 0x4000, 1);
            Fighter_NoteLesson(fighter, 0x100000);
            break;
    }
    Fighter_AskSound(fighter, 0x2B);
    Fighter_SetBit(fighter, 0, 2, 1);
    WAIT(fighter, 0) = 0;
    Fighter_GetBody(fighter)->speed = 0.0f;
    BODY_C4(Fighter_GetBody(fighter)) = 0.0f;
}

/* States 0xBB to 0xBD, each picture. */
void FighterRushLeap_Update(Fighter *fighter) {
    s32 isFlying = 0;
    s32 attack = Fighter_GetTechNum(fighter);

    switch (Fighter_GetMotion(fighter)) {
        case 0x182:
            Fighter_StepMotionTo(fighter, 0x160, 0);
            if (Fighter_IsMotionNew(fighter)) {
                FighterBlast_StartFrontView(fighter);
            }
            FighterBlast_SetSafe(fighter, 0);
            Fighter_SetBit(fighter, 9, 4, 1);
            break;
        case 0x11C:
        case 0x13E:
        case 0x160:
            Fighter_StepMotionTo(fighter, Fighter_GetMotion(fighter) + 1, 0);
            if (Fighter_IsMotionNew(fighter)) {
                FighterBlast_StartView(fighter, attack);
            }
            FighterBlast_SetSafe(fighter, 0);
            Fighter_SetBit(fighter, 9, 4, 1);
            break;
        case 0x11D:
        case 0x13F:
        case 0x161:
            Fighter_StepMotionTo(fighter, Fighter_GetMotion(fighter) + 1, 0);
            FighterBlast_SetSafe(fighter, 0);
            Fighter_SetBit(fighter, 9, 4, 1);
            break;
        case 0x11E:
        case 0x140:
        case 0x162:
            Fighter_StepMotionTo(fighter, Fighter_GetMotion(fighter) + 4, 0);
            if (Fighter_IsMotionNew(fighter)) {
                Fighter_Shake(fighter, 0.8f, 0.3f);
                Fighter_SetBit(fighter, 14, 0x200, 1);
                FighterView_EndFlight(fighter);
            }
            Fighter_SetBit(fighter, 1, 0x2000, 1);
            if (Fighter_GetMotionRate(fighter) > 0.5f) {
                Fighter_SetBit(fighter, 3, 0x200, 1);
                Fighter_SetBit(fighter, 7, 0x80000, 1);
            }
            isFlying = 1;
            break;
        case 0x122:
        case 0x144:
        case 0x166:
            Fighter_StepMotion(fighter, 0);
            if (Fighter_GetMotionRate(fighter) < 0.5f) {
                Fighter_SetBit(fighter, 3, 0x200, 1);
                Fighter_SetBit(fighter, 7, 0x80000, 1);
            }
            break;
    }
    if (isFlying) {
        f32 speed = Large_GetFlySpeed(fighter, attack);

        Fighter_Turn(fighter, 1, 9, QUARTER_PI, 0.3f);
        Fighter_SetDir(fighter, 3, 0.3f);
        Fighter_Move(fighter, speed, STEP_ANY);
    } else {
        Fighter_Turn(fighter, 5, 12, QUARTER_PI, 0.3f);
        Fighter_SetDir(fighter, 7, 0.3f);
        Fighter_Move(fighter, 0.0f, 1.8518518f);
    }
    Fighter_Fall(fighter);
    Fighter_SetBit(fighter, 13, 8, 1);
    Fighter_SetBit(fighter, 13, 0x10, 1);
    Fighter_SetBit(fighter, 13, 1, 1);
    if (!(Large_GetFlags(fighter, attack) & 0x10)) {
        FighterFx_SetBits(fighter, 0x8000);
    }
    Fighter_SetBit(fighter, 1, 0x800000, 1);
    FighterRush_SumHits(fighter, attack, fighter->stateTime);
}

/* States 0xBB to 0xBD: the state that follows, or -1. */
s32 FighterRushLeap_GetNext(Fighter *fighter) {
    if (Fighter_IsBit(fighter, 4, 0x2000000)) {
        Fighter_SetBit(fighter, 2, 0x800, 1);
        return 0x97;
    }
    if (Fighter_IsBit(fighter, 4, 0x800000)) {
        switch (Fighter_GetState(fighter)) {
            case 0xBB:
                return 0xC1;
            case 0xBC:
                return 0xC2;
            case 0xBD:
                return 0xC3;
        }
    }
    if (Fighter_IsBit(fighter, 2, 1)) {
        Fighter_AskBlend(fighter, 0.15f);
        return Fighter_GetNextWish(fighter);
    }
    return STATE_NONE;
}

/* States 0xBB to 0xBD end. */
void FighterRushLeap_End(Fighter *fighter) {
    WAIT(fighter, 1) = Large_GetRest(fighter, Fighter_GetTechNum(fighter));
    fighter->unk14FC[5] = 0;
}

/* States 0xC1 to 0xC6: the special attack has hit; 0xC4 to 0xC6 are those of the fighter that is hit (guess).
 * Begins. */
void FighterRushScene_Begin(Fighter *fighter) {
    s32 motion = 0;
    s32 attack;
    s32 damage;
    s32 rest;
    s32 isOff;

    switch (Fighter_GetState(fighter)) {
        case 0xC1:
            motion = 0x133;
            break;
        case 0xC2:
            motion = 0x155;
            break;
        case 0xC3:
            motion = 0x177;
            break;
        case 0xC4:
            motion = 0x138;
            break;
        case 0xC5:
            motion = 0x15A;
            break;
        case 0xC6:
            motion = 0x17C;
            break;
    }
    Fighter_StartMotion(fighter, motion);
    attack = Fighter_GetTechNum(fighter);
    Fighter_GetBody(fighter)->speed = 0.0f;
    BODY_C4(Fighter_GetBody(fighter)) = 0.0f;
    Fighter_SkipBlend(fighter);
    Fighter_SetBit(fighter, 7, 0x20, 1);
    fighter->unkA90[1] = 0.0f;
    fighter->unkA90[2] = 0.0f;
    fighter->unkA90[3] = 0.0f;
    fighter->unkA90[4] = 0.0f;
    fighter->unkA90[5] = 0.0f;
    Fighter_SetBit(fighter, 12, 0x1000, 0);
    Fighter_SetBit(fighter, 12, 0x2000, 0);
    Fighter_SetBit(fighter, 12, 0x4000, 0);
    if (Motion_GetFlags(Fighter_GetMotion(fighter)) & MOTION_OTHER) {
        return;
    }
    if (Fighter_HasItemFlag(fighter, 0x10000000)) {
        Fighter_TakeKi(fighter, 100000, 1);
    } else {
        Fighter_TakeKi(fighter, Large_GetKi(fighter, attack), 1);
    }
    Fighter_GetGauge(fighter)->techCount[Fighter_GetTechNum(fighter)]++;
    if (fighter->rushFile >= 0) {
        Fighter_SetBit(fighter, 12, 0x1000, 1);
    }
    if (Large_GetFlags(fighter, attack) & 0x8000000) {
        return;
    }
    damage = Large_GetDamage(fighter, attack, 0);
    if (Fighter_IsBit(fighter, 0, 0x800) && attack != SLOT_LAST) {
        damage += damage / 5;
    }
    if ((Large_GetFlags(fighter, attack) & 0x20000) && !Fighter_IsBit(fighter, 8, 1)) {
        damage = damage * 6 / 10;
    }
    rest = damage % 10;
    if (rest) {
        damage = damage - rest + 10;
    }
    fighter->hitDamageLeft = fighter->hitDamage = damage;
    fighter->hitsLeft = HIT_NUM(fighter);
    fighter->hitDamageStep = fighter->hitDamage / (fighter->hitsLeft + 5);
    fighter->hitDamageBits = 0x8000;
    switch (attack) {
        case 2:
            fighter->hitDamageBits |= 0x200;
            break;
        case 3:
            fighter->hitDamageBits |= 0x400;
            break;
        case 4:
            fighter->hitDamageBits |= 0x800;
            break;
    }
    if (Fighter_HasItemFlag(fighter, 0x8000000)) {
        fighter->hitDamageBits |= 1;
    }
    rest = fighter->hitDamageStep % 10;
    if (rest) {
        fighter->hitDamageStep = fighter->hitDamageStep - rest + 10;
    }
    isOff = Fighter_GetOtherFlags38(fighter) & 0x80;
    if (!isOff) {
        s32 ki = Large_GetHealthSteal(fighter, attack);

        if (ki > 0) {
            s32 num = (HIT_LAST(fighter) - HIT_FIRST(fighter)) / 2;

            if (num < 1) {
                num = 1;
            }
            fighter->healthStealLeft = fighter->healthSteal = ki;
            fighter->healthStealStep = ki / num + 1;
            fighter->unk9F0 = HIT_FIRST(fighter);
        }
    }
    if (Large_GetFlags(fighter, attack) & 0x80) {
        fighter->hitDamageStep = 0;
        fighter->hitDamageBits |= 0x10000;
        if (fighter->unkA85) {
            fighter->hitDamageLeft = fighter->hitDamage = 1;
            fighter->hitDamageBits |= 3;
        }
    }
}

/* States 0xC1 to 0xC6, each picture. */
void FighterRushScene_Update(Fighter *fighter) {
    s32 attack = Fighter_GetTechNum(fighter);
    s32 idx = Fighter_GetRushStep(fighter);
    s32 isOther = Motion_GetFlags(Fighter_GetMotion(fighter)) & MOTION_OTHER;

    if (isOther) {
        if (Tech_GetId(Fighter_Get(Fighter_GetOtherSide(fighter)), attack) == 0xA7) {
            fighter->stateFlags |= ATTACK_LONG;
        }
    } else {
        if (Tech_GetId(fighter, attack) == 0xA7) {
            fighter->stateFlags |= ATTACK_LONG;
        }
    }
    if (Fighter_IsMotionNew(fighter) && idx) {
        if (isOther) {
            Fighter_AskPlace(fighter, attack, idx, 0);
        } else {
            Fighter_AskPlace(fighter, attack, idx, 1);
        }
        Fighter_SetBit(fighter, 1, 0x20000, 1);
    }
    if (idx == fighter->rushLoadStep) {
        if (Fighter_StepMotion(fighter, 0) && Fighter_IsBit(fighter, 12, 0x2000)) {
            if (fighter->rushFile >= 0) {
                Fighter_SetBit(fighter, 12, 0x4000, 1);
            }
            Fighter_SetNextMotion(fighter, Fighter_GetMotion(fighter) + 1);
        }
    } else if (fighter->stateFlags & ATTACK_LONG) {
        if (idx < fighter->rushMotionNum - 1) {
            Fighter_StepMotionTo(fighter, Fighter_GetMotion(fighter) + 1, 0);
        } else {
            if (Fighter_IsMotionNew(fighter) && !isOther) {
                Fighter_SetBit(fighter, 12, 0x8000, 1);
                Fighter_SetBit(fighter, 12, 0x10000, 0);
                Fighter_SetBit(fighter, 12, 0x20000, 0);
                Fighter_SetBit(fighter, 12, 0x40000, 0);
                Fighter_SetBit(fighter, 12, 0x80000, 0);
                Fighter_SaveStart(fighter);
            }
            if (Fighter_StepMotion(fighter, 0)) {
                if (!isOther && !Fighter_IsBit(fighter, 12, 0x10000)) {
                    Fighter_SetBit(fighter, 9, 0x10000, 1);
                } else {
                    fighter->stateFlags |= ATTACK_OVER;
                }
            }
        }
    } else {
        if (idx < fighter->rushMotionNum - 1) {
            Fighter_StepMotionTo(fighter, Fighter_GetMotion(fighter) + 1, 0);
        } else if (Fighter_StepMotion(fighter, 0)) {
            fighter->stateFlags |= ATTACK_OVER;
            if (fighter->rushFile >= 0) {
                FighterModel_Free(fighter);
            }
        }
        if (fighter->rushFile >= 0 && fighter->rushLoadStep < idx) {
            if (Fighter_IsMotionNew(fighter)) {
                FighterModel_SetMotion(fighter, idx - fighter->rushLoadStep + 0x1B0);
            }
            if (Large_GetFlags(fighter, attack) & 0x10000) {
                FighterModel_SetShadow(fighter, 0);
            }
            FighterModel_StepMotion(fighter);
        }
    }
    Fighter_Turn(fighter, 5, 13, QUARTER_PI, 1.0f);
    Fighter_SetDir(fighter, 6, 1.0f);
    Fighter_Move(fighter, 0.0f, STEP_ANY);
    if (isOther || idx < fighter->rushMotionNum - 1) {
        Fighter_StopFall(fighter);
    } else if (Large_GetFlags(fighter, attack) & 0x1000) {
        Fighter_FallFree(fighter);
    } else {
        Fighter_StopFall(fighter);
    }
    Fighter_SetBit(fighter, 9, 0x200, 1);
    Fighter_SetBit(fighter, 1, 0x40, 1);
    Fighter_SetBit(fighter, 3, 0x800, 1);
    Fighter_SetBit(fighter, 3, 0xE, 1);
    Fighter_SetBit(fighter, 13, 8, 1);
    Fighter_SetBit(fighter, 13, 0x10, 1);
    Fighter_SetBit(fighter, 13, 1, 1);
    Fighter_SetBit(fighter, 9, 0x200000, 1);
    Fighter_SetBit(fighter, 1, 0x800000, 1);
    FighterFx_SetBits(fighter, 0x100000000000);
    Fighter_SetBit(fighter, 15, 0x100000, 1);
    Fighter_SetBit(fighter, 1, 0x100000, 1);
    if (Fighter_IsMotionNew(fighter)) {
        Fighter_SetBit(fighter, 2, 0x400, 1);
    }
    if (isOther) {
        Fighter_SetBit(fighter, 6, 2, 1);
        Fighter_SetBit(fighter, 6, 4, 1);
        Fighter_SetBit(fighter, 1, 0x1000, 1);
    } else {
        Fighter_SetBit(fighter, 5, 0x20, 1);
        Fighter_SetBit(fighter, 1, 0x2000, 1);
    }
    fighter->unkA90[idx + 1] = ((ActChara *)fighter->chara)->unkBE0;
}

/* States 0xC1 to 0xC6: the state that follows, or -1. */
s32 FighterRushScene_GetNext(Fighter *fighter) {
    if (fighter->stateFlags & ATTACK_OVER) {
        switch (Fighter_GetState(fighter)) {
            case 0xC1:
            case 0xC2:
            case 0xC3:
                Fighter_SetBit(fighter, 5, 0x100, 1);
                Fighter_SetBit(fighter, 2, 0x100, 1);
                Fight_AddRingWait(90);
                if (fighter->stateFlags & ATTACK_LONG) {
                    Fighter_SetBit(fighter, 12, 0x20000, 1);
                    Fighter_GetGauge(fighter)->isBodyChanged = 1;
                }
                if (Large_GetFlags(fighter, Fighter_GetTechNum(fighter)) & 0x400) {
                    Fighter_TakeHealth(fighter, Fighter_GetGauge(fighter)->health - 1, 0x5B);
                    Fighter_SetBit(fighter, 6, 0x10, 1);
                }
                if (Large_GetFlags(fighter, Fighter_GetTechNum(fighter)) & 0x200000) {
                    Fighter_SetBit(fighter, 1, 0x40000, 1);
                    Fighter_SetBit(fighter, 1, 0x80000, 1);
                    Fighter_SetBit(fighter, 2, 0x1000, 1);
                    return 0x21;
                }
                return Fighter_GetNextWish(fighter);
            case 0xC4:
            case 0xC5:
            case 0xC6: {
                s32 next = 0x20;

                Fighter_SetBit(fighter, 2, 0x100, 1);
                if (fighter->unkA85 || (fighter->stateFlags & ATTACK_LONG)) {
                    Fighter_SetBit(fighter, 0, 2, 1);
                    return 6;
                }
                Fighter_SetBit(fighter, 6, 0x10, 1);
                Fighter_SetBit(fighter, 1, 0x40000, 1);
                Fighter_SetBit(fighter, 1, 0x80000, 1);
                switch (fighter->rushEndReact) {
                    case 0:
                        next = 0x20;
                        break;
                    case 1:
                        next = 0x21;
                        break;
                    case 2:
                        next = 0x97;
                        break;
                    case 3:
                        next = 0x98;
                        break;
                    case 4:
                        next = 0x99;
                        break;
                    case 5:
                        next = Fighter_GetState(fighter) + 3;
                        break;
                    case 6:
                        next = 0x9A;
                        break;
                    case 7:
                        next = 0xA6;
                        break;
                }
                if (Fighter_HasItemFlag(Fighter_Get(Fighter_GetOtherSide(fighter)), 0x80000000)) {
                    Fighter_SetBit(fighter, 0, 0x4000, 1);
                    Fighter_TakeKi(fighter, 100000, 1);
                    Fighter_ClearItemFlag(Fighter_Get(Fighter_GetOtherSide(fighter)), 0x80000000);
                }
                if (fighter->rushHasAngle) {
                    f32 yaw;
                    f32 turn;
                    f32 pitch;

                    Fighter_SetBit(fighter, 6, 1, 1);
                    yaw = Fighter_GetBody(fighter)->angle[1];
                    turn = fighter->rushYaw;
                    pitch = fighter->rushPitch;
                    if (fighter->isHitBehind) {
                        fighter->askedYaw = Angle_Wrap(yaw + turn);
                        fighter->askedPitch = pitch;
                    } else {
                        fighter->askedYaw = Angle_Wrap(Angle_Wrap(yaw + turn) + PI);
                        fighter->askedPitch = -pitch;
                    }
                } else if (fighter->isHitBehind) {
                    f32 yaw = Angle_Wrap(Fighter_GetBody(fighter)->yaw + PI);

                    Fighter_SetAngles(fighter, yaw, Fighter_GetBody(fighter)->pitch);
                }
                if (fighter->isHitBehind) {
                    Fighter_SetBit(fighter, 2, 0x1000, 1);
                }
                return next;
            }
        }
    }
    return STATE_NONE;
}

/* States 0xC1 to 0xC6 end. */
void FighterRushScene_End(Fighter *fighter) {
    Fighter_SetBit(fighter, 12, 0x1000, 0);
    Fighter_SetBit(fighter, 12, 0x2000, 0);
    Fighter_SetBit(fighter, 12, 0x4000, 0);
    if (!(Motion_GetFlags(Fighter_GetMotion(fighter)) & MOTION_OTHER)) {
        WAIT(fighter, 1) = Large_GetRest(fighter, Fighter_GetTechNum(fighter));
        fighter->unk14FC[5] = 0;
        Fighter_ClearItemFlag(fighter, 0x8000000);
        if (Fighter_HasItemFlag(fighter, 0x10000000)) {
            Fighter_SetBit(fighter, 0, 0x4000, 1);
        }
        if ((Large_GetFlags(fighter, Fighter_GetTechNum(fighter)) & 0x20000) && !Fighter_IsBit(fighter, 8, 1)) {
            ((ActChara *)fighter->chara)->unkAF0 &= 0xFF00FFFF;
            ((ActChara *)fighter->chara)->unkAF0 |= 0x10000;
        }
    }
}

/* States 0xC7 to 0xC9: it is thrown away by the special attack, until it comes against the ground or a wall (guess).
 * Begins. */
void FighterRushBlown_Begin(Fighter *fighter) {
    s32 motion = 0;

    switch (Fighter_GetState(fighter)) {
        case 0xC7:
            motion = 0x13D;
            break;
        case 0xC8:
            motion = 0x15F;
            break;
        case 0xC9:
            motion = 0x181;
            break;
    }
    Fighter_StartMotion(fighter, motion);
}

/* States 0xC7 to 0xC9, each picture. */
void FighterRushBlown_Update(Fighter *fighter) {
    switch (Fighter_GetMotion(fighter)) {
        case 0x13D:
        case 0x15F:
        case 0x181:
            Fighter_StepMotionLoop(fighter, 0);
            break;
    }
    Fighter_Turn(fighter, 5, 13, QUARTER_PI, 0.3f);
    Fighter_SetDir(fighter, 3, 0.3f);
    Fighter_Move(fighter, 13.888888f, STEP_ANY);
    Fighter_Fall(fighter);
    Fighter_SetBit(fighter, 1, 0x800, 1);
    Fighter_SetBit(fighter, 6, 4, 1);
    Fighter_SetBit(fighter, 6, 8, 1);
    Fighter_SetBit(fighter, 1, 0x1000, 1);
    Fighter_SetBit(fighter, 1, 0x2000000, 1);
    FighterFx_SetBits(fighter, 0x100000000000);
}

/* States 0xC7 to 0xC9: the state that follows, or -1. */
s32 FighterRushBlown_GetNext(Fighter *fighter) {
    if (Fighter_IsTouchingGround(fighter, 1.2217303f)) {
        Fighter_TakeHealth(fighter, 500, 0);
        Fighter_SetBit(fighter, 6, 0x10, 1);
        FighterView_Shake(fighter, 5.0f, 0.3f);
        Fighter_Shake(fighter, 1.0f, 0.3f);
        return 0xA8;
    }
    if (Fighter_IsTouchingWall(fighter, 1.2217303f)) {
        Fighter_TakeHealth(fighter, 600, 0);
        Fighter_SetBit(fighter, 6, 0x10, 1);
        FighterView_Shake(fighter, 5.0f, 0.3f);
        Fighter_Shake(fighter, 1.0f, 0.3f);
        return 0xA9;
    }
    return STATE_NONE;
}

/* States 0xC7 to 0xC9 end. */
void FighterRushBlown_End(Fighter *fighter) {
}

/* States 0xCA to 0xCC: a special attack in which it flies on, steered by the stick (guess). Begins. */
void FighterSteeredRush_Begin(Fighter *fighter) {
    s32 attack;

    Fighter_SetBit(fighter, 7, ~0x20000, 0);
    if (Fighter_IsBit(fighter, 0, 1)) {
        Fighter_Turn(fighter, 1, 9, TWO_PI, 1.0f);
    }
    switch (Fighter_GetState(fighter)) {
        case 0xCA:
            Fighter_StartMotion(fighter, 0x11C);
            FighterFx_SetBits(fighter, 0x20000000000000);
            Fighter_SetBit(fighter, 15, 0x1000, 1);
            Fighter_NoteLesson(fighter, 0x80000);
            break;
        case 0xCB:
            Fighter_StartMotion(fighter, 0x13E);
            FighterFx_SetBits(fighter, 0x40000000000000);
            Fighter_SetBit(fighter, 15, 0x2000, 1);
            Fighter_NoteLesson(fighter, 0x80000);
            break;
        case 0xCC:
            Fighter_StartMotion(fighter, 0x182);
            FighterFx_SetBits(fighter, 0x80000000000000);
            Fighter_SetBit(fighter, 15, 0x4000, 1);
            Fighter_NoteLesson(fighter, 0x100000);
            break;
    }
    attack = Fighter_GetTechNum(fighter);
    Fighter_AskSound(fighter, 0x2B);
    Fighter_SetBit(fighter, 0, 2, 1);
    Fighter_GetGauge(fighter)->techCount[attack]++;
    if (Fighter_HasItemFlag(fighter, 0x10000000)) {
        Fighter_TakeKi(fighter, 100000, 1);
    } else {
        Fighter_TakeKi(fighter, Large_GetKi(fighter, attack), 1);
    }
    WAIT(fighter, 0) = 0;
    Fighter_GetBody(fighter)->speed = 0.0f;
    BODY_C4(Fighter_GetBody(fighter)) = 0.0f;
}

/* States 0xCA to 0xCC, each picture. */
void FighterSteeredRush_Update(Fighter *fighter) {
    s32 *time = &fighter->unk8C4;
    s32 isFlying = 0;
    s32 hasView = 0;
    s32 attack = Fighter_GetTechNum(fighter);

    switch (Fighter_GetMotion(fighter)) {
        case 0x182:
            Fighter_StepMotionTo(fighter, 0x160, 0);
            if (Fighter_IsMotionNew(fighter)) {
                FighterBlast_StartFrontView(fighter);
            }
            FighterBlast_SetSafe(fighter, 0);
            Fighter_SetBit(fighter, 9, 4, 1);
            break;
        case 0x11C:
        case 0x13E:
        case 0x160:
            Fighter_StepMotionTo(fighter, Fighter_GetMotion(fighter) + 1, 0);
            if (Fighter_IsMotionNew(fighter)) {
                FighterBlast_StartView(fighter, attack);
            }
            FighterBlast_SetSafe(fighter, 0);
            Fighter_SetBit(fighter, 9, 4, 1);
            break;
        case 0x11D:
        case 0x13F:
        case 0x161:
            Fighter_StepMotionTo(fighter, Fighter_GetMotion(fighter) + 1, 0);
            FighterBlast_SetSafe(fighter, 0);
            Fighter_SetBit(fighter, 9, 4, 1);
            break;
        case 0x11E:
        case 0x140:
        case 0x162:
            Fighter_StepMotionTo(fighter, Fighter_GetMotion(fighter) + 1, 0);
            if (Fighter_IsMotionNew(fighter)) {
                Fighter_Shake(fighter, 0.8f, 0.3f);
                Fighter_SetBit(fighter, 14, 0x200, 1);
                FighterView_EndFlight(fighter);
            }
            Fighter_SetBit(fighter, 1, 0x2000, 1);
            isFlying = 1;
            hasView = 1;
            break;
        case 0x11F:
        case 0x141:
        case 0x163:
            Fighter_StepMotionLoop(fighter, 0);
            isFlying = 1;
            Fighter_SetBit(fighter, 3, 0x400, 1);
            hasView = 1;
            Fighter_SetBit(fighter, 1, 0x2000, 1);
            Fighter_ShakeSmall(fighter, 0.1f);
            (*time)++;
            if ((f32)*time > Large_GetTime(fighter, attack) * 30.0f) {
                Fighter_SetNextMotion(fighter, Fighter_GetMotion(fighter) + 3);
            }
            if (!Fighter_IsBit(fighter, 0, 1)) {
                Fighter_SetNextMotion(fighter, Fighter_GetMotion(fighter) + 3);
            }
            break;
        case 0x122:
        case 0x144:
        case 0x166:
            Fighter_StepMotion(fighter, 0);
            break;
    }
    if (isFlying) {
        f32 speed = Large_GetFlySpeed(fighter, attack);

        Fighter_TurnByStick(fighter, 0.031415921f, 0.031415921f, 0.3f);
        Fighter_SetDir(fighter, 3, 0.3f);
        Fighter_Move(fighter, speed, STEP_ANY);
    } else {
        Fighter_Turn(fighter, 5, 13, QUARTER_PI, 0.3f);
        Fighter_SetDir(fighter, 7, 0.3f);
        Fighter_Move(fighter, 0.0f, 1.8518518f);
    }
    Fighter_Fall(fighter);
    Fighter_SetBit(fighter, 13, 8, 1);
    Fighter_SetBit(fighter, 13, 0x10, 1);
    Fighter_SetBit(fighter, 13, 1, 1);
    Fighter_SetBit(fighter, 1, 0x40, 1);
    Fighter_SetBit(fighter, 1, 0x800000, 1);
    if (!(Large_GetFlags(fighter, attack) & 0x10)) {
        FighterFx_SetBits(fighter, 0x8000);
    }
    if (Fighter_IsBit(fighter, 0, 1)) {
        f32 part = 0.0f;
        f32 pitch;

        switch (Fighter_GetMotion(fighter)) {
            case 0x11C:
            case 0x11D:
            case 0x13E:
            case 0x13F:
            case 0x160:
            case 0x161:
            case 0x182:
                part = 0.0f;
                break;
            case 0x11E:
            case 0x140:
            case 0x162:
                part = Fighter_GetMotionRate(fighter);
                break;
            case 0x11F:
            case 0x141:
            case 0x163:
                part = 1.0f;
                break;
            case 0x122:
            case 0x144:
            case 0x166:
                part = 1.0f - Fighter_GetMotionRate(fighter);
                break;
        }
        pitch = Fighter_GetBody(fighter)->pitch;
        Fighter_GetBody(fighter)->lean = pitch * part;
        Fighter_LimitLean(fighter, 10.0f);
    }
    if (hasView) {
        f32 yaw = Fighter_GetBody(fighter)->yaw;
        f32 pitch = Fighter_GetBody(fighter)->pitch - 0.5f;

        FighterView_StartFlight(fighter, gVecZeroPoint, gVecZeroPoint, gVecZeroPoint, gVecZeroPoint, gVecZeroPoint, gVecZeroPoint, 0, 0,
                                2, 2, yaw, 0.0f, pitch, 0.0f, Side_GetHeight(fighter->side) * 3.0f, 0.0f, 1, 0x15);
    }
}

/* States 0xCA to 0xCC: the state that follows, or -1. */
s32 FighterSteeredRush_GetNext(Fighter *fighter) {
    if (Fighter_IsBit(fighter, 2, 1)) {
        Fighter_AskBlend(fighter, 0.15f);
        return Fighter_GetNextWish(fighter);
    }
    return STATE_NONE;
}

/* States 0xCA to 0xCC end. */
void FighterSteeredRush_End(Fighter *fighter) {
    WAIT(fighter, 1) = Large_GetRest(fighter, Fighter_GetTechNum(fighter));
    fighter->unk14FC[5] = 0;
    Fighter_ClearItemFlag(fighter, 0x8000000);
    if (Fighter_HasItemFlag(fighter, 0x10000000)) {
        Fighter_SetBit(fighter, 0, 0x4000, 1);
    }
}

/* States 0xD6 to 0xD8: the same motions as in 0xC7 to 0xC9, but it is thrown up (guess). Begins. */
void FighterRushLifted_Begin(Fighter *fighter) {
    s32 motion = 0;

    switch (Fighter_GetState(fighter)) {
        case 0xD6:
            motion = 0x13D;
            break;
        case 0xD7:
            motion = 0x15F;
            break;
        case 0xD8:
            motion = 0x181;
            break;
    }
    Fighter_StartMotion(fighter, motion);
}

/* States 0xD6 to 0xD8, each picture. */
void FighterRushLifted_Update(Fighter *fighter) {
    Fighter_StepMotion(fighter, 0);
    Fighter_Turn(fighter, 5, 12, QUARTER_PI, 0.3f);
    Fighter_SetDir(fighter, 6, 0.3f);
    Fighter_Move(fighter, 0.0f, GRAVITY);
    Fighter_StepFall(fighter, -13.888888f, STEP_ANY);
    Fighter_SetBit(fighter, 9, 0x200, 1);
    Fighter_SetBit(fighter, 6, 4, 1);
    Fighter_SetBit(fighter, 6, 8, 1);
    FighterFx_SetBits(fighter, 0x100000000000);
}

/* States 0xD6 to 0xD8: the state that follows, or -1. */
s32 FighterRushLifted_GetNext(Fighter *fighter) {
    if (Fighter_IsBit(fighter, 2, 1)) {
        Fighter_AskBlend(fighter, 0.15f);
        return 0x98;
    }
    return STATE_NONE;
}

/* States 0xD6 to 0xD8 end. */
void FighterRushLifted_End(Fighter *fighter) {
}
