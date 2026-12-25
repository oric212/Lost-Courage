#include "common.h"
#include "battle/battle_work.h"
#include "battle/chara.h"
#include "battle/fighter.h"
#include "sys/vu0.h"

/*
 * What a fighter does in the states 0x11 to 0x21: it rises and sinks, dashes up and down, steps aside, darts around
 * the other fighter, lies on the ground or falls (guess). The table gFighterStates has four functions for each state:
 * begin, each picture, choose the state that follows (or -1), end.
 */

#define PI 3.1415926f
#define HALF_PI 1.5707963f
#define QUARTER_PI 0.78539816f

#define GRAVITY 0.9259259f /* added to the speed in each picture */
#define GRAVITY_HALF 0.46296293f
#define GRAVITY_SIXTH 0.15432098f
#define STEP_ANY 10000.0f /* the speed changes at once */
#define STATE_NONE -1

/* The rest of FighterBody.unkC4. */
#define BODY_C4(body) (*(f32 *)&(body)->unkC4)

/* The start of Fighter.unkB94: how often a button is still to be pressed until it gets up (guess). */
#define TRIES(fighter) (*(s32 *)(fighter)->unkB94)

/* The height of the character (guess). */
#define CHARA_HEIGHT(chara) (*(f32 *)&(chara)->body.unkA0[0x1C])

/* Bits of Fighter.unk8DC in the states 0x13 and 0x14. */
#define DASH_AGAIN 1 /* the button for the next one was held */
#define DASH_FAST 2  /* it begins faster */

/* The same in the states 0x1C to 0x1F. */
#define DART_SIDE 1
#define DART_MOVES 2 /* it has begun to move */

/* The same in the state 0x20. */
#define LIE_LONG 1

#define CLAMP_WAY(way) \
    if (way[0] < -1.0f) { \
        way[0] = -1.0f; \
    } \
    if (way[1] < -1.0f) { \
        way[1] = -1.0f; \
    } \
    if (way[2] < -1.0f) { \
        way[2] = -1.0f; \
    } \
    if (way[0] > 1.0f) { \
        way[0] = 1.0f; \
    } \
    if (way[1] > 1.0f) { \
        way[1] = 1.0f; \
    } \
    if (way[2] > 1.0f) { \
        way[2] = 1.0f; \
    }

f32 fabsf(f32 x); /* built in */

void Fighter_StartMotion(Fighter *fighter, s32 motion); /* starts a motion */
void Fighter_SetNextMotion(Fighter *fighter, s32 motion);
void func_001F9DF8(Fighter *fighter, f32 arg1);
s32 Fighter_StepMotion(Fighter *fighter, s32 flags);
u8 Fighter_StepMotionTo(Fighter *fighter, s32 next, s32 flags);
void Fighter_StepMotionLoop(Fighter *fighter, s32 flags);
s32 Fighter_IsMotionOver(Fighter *fighter, s32 motion);
f32 Fighter_GetMotionRate(Fighter *fighter); /* the picture of the motion as a part of its length */
f32 Fighter_GetMotionLength(Fighter *fighter); /* its length (guess) */
f32 func_001FA350(Fighter *fighter);
void func_001FA360(Fighter *fighter, f32 speed);
s32 func_00203118(Fighter *fighter);
s32 Fighter_TakeKi(Fighter *fighter, s32 value, s32 isForced); /* takes ki away */
void FighterFx_SetBits(Fighter *fighter, u64 bits);
s32 FighterPad_IsPressed(Fighter *fighter, s32 button); /* just pressed (guess) */
s32 FighterPad_IsHeld(Fighter *fighter, s32 button); /* held (guess) */
f32 func_00207E80(Fighter *fighter);
f32 func_00207E88(Fighter *fighter);
f32 func_00207E90(Fighter *fighter);
void func_0020D048(f32 *pos, f32 near, f32 far, f32 power, f32 time);
void func_0020D240(f32 *pos, f32 near, f32 far, f32 power, f32 time);
void func_0020D7E8(Fighter *fighter, f32 near, f32 far);
void Fighter_AskSound(Fighter *fighter, s32 num); /* a sound */
void func_002100C0(Fighter *fighter, s32 num);
void func_002107B0(Fighter *fighter, f32 *pos);   /* of the other fighter */
void func_00210868(Fighter *fighter, f32 *angle); /* of the other fighter */
void Fighter_GetWayToOther(Fighter *fighter, f32 *way);   /* to the other fighter */
void func_002109C8(Fighter *fighter, f32 *move);  /* of the other fighter */
f32 func_00210C40(Fighter *fighter);
f32 Angle_Wrap(f32 angle); /* brings it between -pi and pi */
s32 func_00211328(Fighter *fighter, s32 word, s32 bit); /* set in the last picture */
void func_00211418(Fighter *fighter, s32 bits);
s32 Fighter_IsDown(Fighter *fighter); /* no health left */
s32 func_00212820(Fighter *fighter);
s32 func_00212878(void); /* the fight is of mode 4 */
void func_00212890(s32 time);
void func_00212A18(Fighter *fighter, f32 power, f32 time);
void Fighter_Shake(Fighter *fighter, f32 power, f32 time); /* shakes the controller (guess) */
void Fighter_Say(Fighter *fighter, s32 num);
void Fighter_Turn(Fighter *fighter, s32 yawKind, s32 pitchKind, f32 max, f32 rate); /* turns it */
void Fighter_SetDir(Fighter *fighter, s32 kind, f32 rate);
void Fighter_Move(Fighter *fighter, f32 to, f32 step);
void Fighter_Fall(Fighter *fighter);
void func_00216770(Fighter *fighter);
void func_00216890(Fighter *fighter, f32 to, f32 step); /* its speed up or down (guess) */
void func_00216970(Fighter *fighter);
f32 Fighter_GetGroundDist(Fighter *fighter); /* height above the ground */
f32 func_00217360(Fighter *fighter);
f32 func_002173E8(Fighter *fighter, f32 speed, f32 scale, f32 time);
s32 Fighter_GetOldState(Fighter *fighter);             /* the state before this one */
s32 Fighter_GetNextState(Fighter *fighter);             /* the state that is asked for, or -1 */
void Fighter_AskState(Fighter *fighter, s32 state); /* asks for a state */
s32 func_00217518(s32 state, s32 subState);      /* both in one number */
s32 func_00217560(s32 state);
f32 func_00217690(f32 height, f32 speed); /* the speed of a fall that ends this far below */
s32 func_00218128(Fighter *fighter, u32 idx);
s32 func_00218838(Fighter *fighter, s32 isKept);
s32 func_00227DA0(Fighter *fighter, s32 motion); /* the motion that fits to how it lies (guess) */
s32 Fighter_GetWish(Fighter *fighter, s32 mask);   /* what its buttons ask for (guess) */
s32 Fighter_GetNextWish(Fighter *fighter);             /* what it does without a wish (guess) */
s32 func_0023C780(Fighter *fighter);
s32 Fighter_GetAttackWish(Fighter *fighter, s32 mask);
s32 func_0023D1E0(Fighter *fighter, s32 arg1);
s32 CharaInfo_GetFlags30(Fighter *fighter);
s32 CharaInfo_GetFlags34(Fighter *fighter); /* bits of what the character can do (guess) */
s32 func_0023F440(Fighter *fighter);
s32 func_0023F948(Fighter *fighter, s32 arg1);
f32 Move_GetSpeed(Fighter *fighter, s32 idx); /* a speed */
f32 Move_GetAccel(Fighter *fighter, s32 idx); /* how fast it is reached (guess) */
s32 Move_GetKi(Fighter *fighter, s32 idx); /* ki in each picture (guess) */
f32 Stage_GetBottom(void);                      /* its lowest */
s32 Stage_GetWater(f32 *height);               /* of the water */
f32 Vec_Length(f32 *v);                    /* length */
f32 asinf(f32 x);                     /* arc sine */

/* State 0x11: it rises (guess). Begins. */
void func_0022BF00(Fighter *fighter) {
    Fighter_StartMotion(fighter, 0x37);
    Fighter_SetBit(fighter, 0, 2, 1);
    Fighter_AskSound(fighter, 0x18);
    func_00211418(fighter, 8);
}

/* State 0x11, each picture. */
void func_0022BF50(Fighter *fighter) {
    f32 speed;

    if (Fighter_IsBit(fighter, 0, 0x100)) {
        speed = Move_GetSpeed(fighter, 1) * func_00207E90(fighter);
    } else {
        speed = Move_GetSpeed(fighter, 0) * func_00207E90(fighter);
    }
    Fighter_StepMotionLoop(fighter, 0);
    Fighter_Turn(fighter, 0, 12, QUARTER_PI, 0.3f);
    Fighter_SetDir(fighter, 0, 0.3f);
    Fighter_Move(fighter, speed, GRAVITY_HALF);
    func_00216890(fighter, -Move_GetSpeed(fighter, 0x10), Move_GetAccel(fighter, 0));
    Fighter_SetBit(fighter, 9, 0x80000, 1);
    func_0020D7E8(fighter, 20.0f, 50.0f);
    if (Fighter_GetGauge(fighter)->unk29) {
        Fighter_SetBit(fighter, 6, 8, 1);
    }
}

/* State 0x11: the state that follows, or -1. */
s32 func_0022C090(Fighter *fighter) {
    if (!FighterPad_IsHeld(fighter, 4)) {
        func_001F9DF8(fighter, 0.15f);
        return Fighter_GetNextWish(fighter);
    }
    return STATE_NONE;
}

/* State 0x11 ends. */
void func_0022C0E8(Fighter *fighter) {
}

/* State 0x12: it sinks, down to the ground (guess). Begins. */
void func_0022C0F0(Fighter *fighter) {
    Fighter_StartMotion(fighter, 0x38);
    Fighter_SetBit(fighter, 0, 2, 1);
    Fighter_AskSound(fighter, 0x1A);
    func_00211418(fighter, 0x10);
}

/* State 0x12, each picture. Two motions: it sinks, and it lands. */
void func_0022C140(Fighter *fighter) {
    f32 speed;

    if (Fighter_IsBit(fighter, 0, 0x100)) {
        speed = Move_GetSpeed(fighter, 1) * func_00207E90(fighter);
    } else {
        speed = Move_GetSpeed(fighter, 0) * func_00207E90(fighter);
    }
    switch (Fighter_GetMotion(fighter)) {
        case 0x38:
            Fighter_StepMotionLoop(fighter, 0);
            func_00216890(fighter, Move_GetSpeed(fighter, 0x11), Move_GetAccel(fighter, 1));
            if (func_00217360(fighter) < 1.0f || Fighter_IsBit(fighter, 0, 4)) {
                if ((!func_00212878() || Fighter_IsBit(fighter, 0, 0x8000) ||
                     fighter->chara->contact.ground.y < -10.0f) &&
                    !(fighter->chara->contact.ground.flags & 0x40)) {
                    Fighter_SetNextMotion(fighter, 0x39);
                    if (func_0023F440(fighter) == 4) {
                        func_0020D240(Fighter_GetBody(fighter)->pos, 100.0f, 1000.0f, 0.8f, 0.1f);
                        func_0020D048(Fighter_GetBody(fighter)->pos, 100.0f, 1000.0f, 3.0f, 0.3f);
                        Fighter_AskSound(fighter, 0x25);
                        FighterFx_SetBits(fighter, 0x4000000000);
                    } else {
                        if (CharaInfo_GetFlags30(fighter) & 0x8000) {
                            Fighter_AskSound(fighter, 0xB);
                        } else {
                            Fighter_AskSound(fighter, 0x30);
                        }
                        FighterFx_SetBits(fighter, 0x800000000);
                    }
                }
            }
            Fighter_SetBit(fighter, 9, 0x80000, 1);
            break;
        case 0x39:
            Fighter_StepMotion(fighter, 0);
            Fighter_Fall(fighter);
            speed = 0.0f;
            Fighter_SetBit(fighter, 0, 2, 0);
            break;
    }
    Fighter_Turn(fighter, 0, 12, QUARTER_PI, 0.3f);
    Fighter_SetDir(fighter, 0, 0.3f);
    Fighter_Move(fighter, speed, GRAVITY_HALF);
    func_0020D7E8(fighter, 20.0f, 50.0f);
    if (Fighter_GetGauge(fighter)->unk29) {
        Fighter_SetBit(fighter, 6, 8, 1);
    }
}

/* State 0x12: the state that follows, or -1. */
s32 func_0022C450(Fighter *fighter) {
    if (Fighter_GetMotion(fighter) == 0x38 && !FighterPad_IsHeld(fighter, 5)) {
        func_001F9DF8(fighter, 0.15f);
        return Fighter_GetNextWish(fighter);
    }
    if (Fighter_GetMotion(fighter) == 0x39 && (CharaInfo_GetFlags34(fighter) & 0x80000) && FighterPad_IsPressed(fighter, 1)) {
        return 0x57;
    }
    if (Fighter_IsMotionOver(fighter, 0x39)) {
        func_001F9DF8(fighter, 0.15f);
        return Fighter_GetNextWish(fighter);
    }
    return STATE_NONE;
}

/* State 0x12 ends. */
void func_0022C528(Fighter *fighter) {
}

/* State 0x13: a dash upwards (guess). Begins. */
void func_0022C530(Fighter *fighter) {
    Fighter_StartMotion(fighter, 0x3A);
    Fighter_SetBit(fighter, 0, 2, 1);
    if (fighter->unkB84 > 0) {
        fighter->unk8DC |= DASH_FAST;
    }
}

/* State 0x13, each picture. Three motions: it begins, dashes, and comes to a stop. */
void func_0022C588(Fighter *fighter) {
    s32 *time = &fighter->unk8C0;

    switch (Fighter_GetMotion(fighter)) {
        case 0x3A:
            if (fighter->unk8DC & DASH_FAST) {
                func_001FA360(fighter, 0.8f);
            }
            if (Fighter_StepMotionTo(fighter, 0x3B, 0)) {
                func_001F9DF8(fighter, 0.15f);
                if (CharaInfo_GetFlags30(fighter) & 0x10) {
                    Fighter_AskSound(fighter, 0x1D);
                } else {
                    Fighter_AskSound(fighter, 0x1C);
                }
                Fighter_Shake(fighter, 0.8f, 0.3f);
                Fighter_SetBit(fighter, 14, 0x200, 1);
            }
            func_00216970(fighter);
            break;
        case 0x3B:
            Fighter_StepMotionLoop(fighter, 0);
            func_00216890(fighter, -Move_GetSpeed(fighter, 9), STEP_ANY);
            FighterFx_SetBits(fighter, 8);
            FighterFx_SetBits(fighter, 0x80000000000);
            Fighter_SetBit(fighter, 1, 0x2000, 1);
            func_00212A18(fighter, 0.7f, 0.1f);
            if (Vec_Length(Fighter_GetBody(fighter)->unk50) < 0.9259258f) {
                (*time)++;
                if (*time >= 16) {
                    Fighter_SetNextMotion(fighter, 0x3C);
                    func_001F9DF8(fighter, 0.15f);
                }
            } else {
                *time = 0;
            }
            if (FighterPad_IsPressed(fighter, 3)) {
                Fighter_SetNextMotion(fighter, 0x3C);
                func_001F9DF8(fighter, 0.15f);
                if (!Fighter_IsBit(fighter, 1, 1) && FighterPad_IsHeld(fighter, 7)) {
                    fighter->unk8DC |= DASH_AGAIN;
                }
            }
            if (Fighter_IsBit(fighter, 0, 0x10)) {
                Fighter_SetNextMotion(fighter, 0x3C);
                func_001F9DF8(fighter, 0.15f);
            }
            if (Fighter_TakeKi(fighter, Move_GetKi(fighter, 2), 0)) {
                Fighter_SetNextMotion(fighter, 0x3C);
                func_001F9DF8(fighter, 0.15f);
            }
            Fighter_SetBit(fighter, 13, 8, 1);
            break;
        case 0x3C:
            Fighter_StepMotion(fighter, 0);
            func_00216970(fighter);
            break;
    }
    Fighter_Turn(fighter, 5, 12, QUARTER_PI, 0.3f);
    Fighter_SetDir(fighter, 6, 0.3f);
    Fighter_Move(fighter, 0.0f, GRAVITY_HALF);
    Fighter_SetBit(fighter, 1, 0x800000, 1);
    Fighter_SetBit(fighter, 8, 4, 1);
}

/* State 0x13: the state that follows, or -1. */
s32 func_0022C8B0(Fighter *fighter) {
    if (Fighter_GetMotion(fighter) == 0x3B) {
        s32 next = Fighter_GetWish(fighter, 0x400);

        if (next != STATE_NONE) {
            func_001F9DF8(fighter, 0.15f);
            return next;
        }
    }
    if (Fighter_IsMotionOver(fighter, 0x3C)) {
        if ((fighter->unk8DC & DASH_AGAIN) && !Fighter_IsBit(fighter, 1, 1)) {
            if (!Fighter_IsBit(fighter, 0, 1)) {
                return 0xF;
            }
            return FighterPad_IsHeld(fighter, 8) ? 0xF : 0x10;
        }
        func_001F9DF8(fighter, 0.15f);
        return Fighter_GetNextWish(fighter);
    }
    return STATE_NONE;
}

/* State 0x13 ends. */
void func_0022C9B0(Fighter *fighter) {
}

/* State 0x14: a dash downwards (guess). Begins. */
void func_0022C9B8(Fighter *fighter) {
    Fighter_StartMotion(fighter, 0x3D);
    Fighter_SetBit(fighter, 0, 2, 1);
    if (fighter->unkB84 > 0) {
        fighter->unk8DC |= DASH_FAST;
    }
}

/* State 0x14, each picture. It ends near the ground, over water only just above it. */
void func_0022CA10(Fighter *fighter) {
    switch (Fighter_GetMotion(fighter)) {
        case 0x3D:
            if (fighter->unk8DC & DASH_FAST) {
                func_001FA360(fighter, 0.8f);
            }
            if (Fighter_StepMotionTo(fighter, 0x3E, 0)) {
                func_001F9DF8(fighter, 0.15f);
                if (CharaInfo_GetFlags30(fighter) & 0x10) {
                    Fighter_AskSound(fighter, 0x1D);
                } else {
                    Fighter_AskSound(fighter, 0x1C);
                }
                Fighter_Shake(fighter, 0.8f, 0.3f);
                Fighter_SetBit(fighter, 14, 0x200, 1);
            }
            func_00216970(fighter);
            break;
        case 0x3E: {
            s32 isOver = 0;

            Fighter_StepMotionLoop(fighter, 0);
            func_00216890(fighter, Move_GetSpeed(fighter, 9), STEP_ANY);
            FighterFx_SetBits(fighter, 8);
            FighterFx_SetBits(fighter, 0x80000000000);
            Fighter_SetBit(fighter, 1, 0x2000, 1);
            func_00212A18(fighter, 0.7f, 0.1f);
            if (FighterPad_IsPressed(fighter, 3)) {
                isOver = 1;
                if (!Fighter_IsBit(fighter, 1, 1) && FighterPad_IsHeld(fighter, 7)) {
                    fighter->unk8DC |= DASH_AGAIN;
                }
            }
            if (!(fighter->chara->contact.ground.flags & 0x40000000) ||
                (fighter->chara->contact.ground.flags & 0x1000000)) {
                f32 height;
                f32 near = 10.0f;

                if (Stage_GetWater(&height) && height < fighter->chara->contact.ground.y) {
                    near = 3.0f;
                }
                if (func_00217360(fighter) < near) {
                    isOver = 1;
                    Fighter_SetBit(fighter, 0, 2, 0);
                }
            }
            if (Fighter_IsBit(fighter, 0, 0x20)) {
                isOver = 1;
            }
            if (Fighter_TakeKi(fighter, Move_GetKi(fighter, 2), 0)) {
                isOver = 1;
            }
            if (isOver) {
                Fighter_SetNextMotion(fighter, 0x3F);
                func_001F9DF8(fighter, 0.15f);
            }
            Fighter_SetBit(fighter, 13, 8, 1);
            break;
        }
        case 0x3F:
            Fighter_StepMotion(fighter, 0);
            Fighter_Fall(fighter);
            if (Fighter_IsBit(fighter, 0, 4)) {
                Fighter_SetBit(fighter, 0, 2, 0);
            }
            break;
    }
    Fighter_Turn(fighter, 5, 12, QUARTER_PI, 0.3f);
    Fighter_SetDir(fighter, 6, 0.3f);
    Fighter_Move(fighter, 0.0f, GRAVITY_HALF);
    Fighter_SetBit(fighter, 1, 0x800000, 1);
    Fighter_SetBit(fighter, 8, 4, 1);
}

/* State 0x14: the state that follows, or -1. */
s32 func_0022CD70(Fighter *fighter) {
    if (Fighter_GetMotion(fighter) == 0x3E) {
        s32 next = Fighter_GetWish(fighter, 0x200);

        if (next != STATE_NONE) {
            func_001F9DF8(fighter, 0.15f);
            return next;
        }
    }
    if (Fighter_IsMotionOver(fighter, 0x3F)) {
        if ((fighter->unk8DC & DASH_AGAIN) && !Fighter_IsBit(fighter, 1, 1)) {
            if (!Fighter_IsBit(fighter, 0, 1)) {
                return 0xF;
            }
            return FighterPad_IsHeld(fighter, 8) ? 0xF : 0x10;
        }
        func_001F9DF8(fighter, 0.15f);
        return Fighter_GetNextWish(fighter);
    }
    return STATE_NONE;
}

/* State 0x14 ends. */
void func_0022CE70(Fighter *fighter) {
}

/* States 0x15, 0x16 and 0x18 to 0x1A: a step to one side, the other, back, back and up, back and down, seen from the
 * way to the other fighter. Begins. */
void func_0022CE78(Fighter *fighter) {
    s32 motion = 0;
    s32 voice = -1;
    s32 sound = -1;
    s32 stepSound = -1;
    VuVec dir;
    VuVec way;
    f32 len;
    f32 yaw;

    dir[0] = 0.0f;
    dir[1] = 0.0f;
    dir[2] = 0.0f;
    Fighter_GetWayToOther(fighter, way);
    len = Vec_Length(way);
    if (len > 0.00001f) {
        sceVu0ScaleVector(way, way, 1.0f / len);
        CLAMP_WAY(way);
    }
    yaw = -atan2f(way[0], way[2]);
    switch (Fighter_GetState(fighter)) {
        case 0x15:
            if (Fighter_GetGroundDist(fighter) < 5.0f) {
                Fighter_SetBit(fighter, 0, 2, 0);
            }
            motion = Fighter_IsBit(fighter, 0, 0x102) ? 0x35 : 0x29;
            dir[0] = -1.0f;
            stepSound = 1;
            voice = 8;
            break;
        case 0x16:
            if (Fighter_GetGroundDist(fighter) < 5.0f) {
                Fighter_SetBit(fighter, 0, 2, 0);
            }
            motion = Fighter_IsBit(fighter, 0, 0x102) ? 0x36 : 0x2A;
            dir[0] = 1.0f;
            stepSound = 1;
            voice = 8;
            break;
        case 0x18:
            if (Fighter_GetGroundDist(fighter) < 5.0f) {
                Fighter_SetBit(fighter, 0, 2, 0);
            }
            motion = Fighter_IsBit(fighter, 0, 0x102) ? 0x34 : 0x28;
            dir[2] = -1.0f;
            sound = 0x1F;
            voice = 9;
            break;
        case 0x19:
            motion = 0x34;
            dir[1] = -2.0f;
            dir[2] = -1.0f;
            sound = 0x1F;
            voice = 9;
            break;
        case 0x1A:
            motion = 0x34;
            dir[1] = 2.0f;
            dir[2] = -1.0f;
            sound = 0x1F;
            voice = 9;
            break;
    }
    Fighter_StartMotion(fighter, motion);
    sceVu0Normalize(dir, dir);
    Fighter_GetBody(fighter)->unk20[0] = dir[0] * cosf(yaw) - dir[2] * sinf(yaw);
    Fighter_GetBody(fighter)->unk20[1] = dir[1];
    Fighter_GetBody(fighter)->unk20[2] = dir[0] * sinf(yaw) + dir[2] * cosf(yaw);
    if (sound >= 0) {
        Fighter_AskSound(fighter, sound);
    }
    if (stepSound >= 0) {
        func_002100C0(fighter, stepSound);
    }
    if (voice >= 0) {
        Fighter_Say(fighter, voice);
    }
}

/* States 0x15, 0x16 and 0x18 to 0x1A, each picture. */
void func_0022D200(Fighter *fighter) {
    f32 step = 0.0f;
    f32 speed = 0.0f;
    f32 rate = Fighter_GetMotionRate(fighter);

    if (func_00218128(fighter, 2)) {
        func_001FA360(fighter, 2.6f);
    }
    switch (Fighter_GetMotion(fighter)) {
        case 0x28:
        case 0x34:
            Fighter_StepMotion(fighter, 0);
            if (rate > 0.1f && rate < 0.6f) {
                speed = Move_GetSpeed(fighter, 0xB);
                step = GRAVITY;
            } else {
                speed = 0.0f;
                step = GRAVITY;
            }
            break;
        case 0x29:
        case 0x2A:
        case 0x35:
        case 0x36:
            Fighter_StepMotion(fighter, 0);
            if (rate > 0.1f && rate < 0.6f) {
                f32 most = Move_GetSpeed(fighter, 0xC);

                speed = func_002173E8(fighter, most, HALF_PI,
                                      Fighter_GetMotionLength(fighter) / func_001FA350(fighter) * 0.49999998f);
                step = GRAVITY;
            } else {
                speed = 0.0f;
                step = GRAVITY;
            }
            break;
    }
    Fighter_Turn(fighter, 1, 12, QUARTER_PI, 0.3f);
    Fighter_SetDir(fighter, 7, 0.3f);
    Fighter_Move(fighter, speed, step);
    Fighter_Fall(fighter);
    func_0020D7E8(fighter, 5.0f, 10.0f);
    Fighter_SetBit(fighter, 5, 1, 1);
    Fighter_SetBit(fighter, 9, 0x200, 1);
    if (Fighter_IsBit(fighter, 0, 1)) {
        switch (Fighter_GetState(fighter)) {
            case 0x19:
            case 0x1A: {
                f32 now = Fighter_GetMotionRate(fighter);
                f32 part;
                f32 rise;

                if (now < 0.3f) {
                    part = now / 0.3f;
                } else if (now < 0.7f) {
                    part = 1.0f;
                } else {
                    part = 1.0f - (now - 0.7f) / (1.0f - 0.7f);
                }
                rise = sinf(Fighter_GetBody(fighter)->unk20[1]) * 0.5f;
                Fighter_GetBody(fighter)->unkD4 = rise * part;
                break;
            }
        }
    }
    if (Fighter_GetState(fighter) == 0x1A && Fighter_IsBit(fighter, 0, 4)) {
        Fighter_SetBit(fighter, 0, 2, 0);
    }
    if (Fighter_IsBit(fighter, 0, 0x100)) {
        Fighter_SetBit(fighter, 0, 2, 1);
    }
    if (Fighter_GetGauge(fighter)->unk29) {
        Fighter_SetBit(fighter, 6, 8, 1);
    }
}

/* States 0x15, 0x16 and 0x18 to 0x1A: the state that follows, or -1. */
s32 func_0022D550(Fighter *fighter) {
    Fighter_AskState(fighter, Fighter_GetAttackWish(fighter, 0xC3));
    if (Fighter_GetMotionRate(fighter) > 0.3f) {
        s32 mask = 0x800;

        if (Fighter_IsBit(fighter, 1, 1)) {
            mask = 0x1800;
        } else if (!FighterPad_IsHeld(fighter, 8)) {
            mask = 0x804;
        }
        Fighter_AskState(fighter, Fighter_GetWish(fighter, mask));
    }
    if (Fighter_IsBit(fighter, 0, 6) && Fighter_IsBit(fighter, 0, 1)) {
        if (func_00217560(Fighter_GetNextState(fighter)) & 0x800) {
            f32 rate = 0.8f;

            if (Fighter_GetMotion(fighter) == 0x28 && (CharaInfo_GetFlags30(fighter) & 0x20)) {
                rate = 0.6f;
            }
            if (Fighter_GetMotionRate(fighter) > rate) {
                func_001F9DF8(fighter, 0.15f);
                return Fighter_GetNextState(fighter);
            }
        } else if (func_00217560(Fighter_GetNextState(fighter)) & 2) {
            if (fighter->unk998 > 0 && Fighter_GetMotionRate(fighter) > 0.6f) {
                func_001F9DF8(fighter, 0.1f);
                return Fighter_GetNextState(fighter);
            }
        } else if (Fighter_GetNextState(fighter) == 0xE) {
            if (Fighter_GetMotionRate(fighter) > 0.6f) {
                func_001F9DF8(fighter, 0.15f);
                return Fighter_GetNextState(fighter);
            }
        }
    }
    if (Fighter_IsBit(fighter, 2, 1)) {
        func_001F9DF8(fighter, 0.15f);
        func_00211418(fighter, 0x1000000);
        if (Fighter_IsBit(fighter, 0, 2)) {
            if (Fighter_GetState(fighter) == 0x19 && FighterPad_IsHeld(fighter, 4)) {
                return CharaInfo_GetFlags30(fighter) & 0x1000 ? 0xC : 0x11;
            }
            if (Fighter_GetState(fighter) == 0x1A && FighterPad_IsHeld(fighter, 5)) {
                return 0x12;
            }
        }
        if (Fighter_GetState(fighter) == 0x18 && FighterPad_IsHeld(fighter, 3) && FighterPad_IsHeld(fighter, 0xD) &&
            fabsf(func_00207E88(fighter)) > fabsf(func_00207E80(fighter))) {
            return 0xD;
        }
        if (Fighter_GetNextState(fighter) != STATE_NONE) {
            func_001F9DF8(fighter, 0.1f);
            return Fighter_GetNextState(fighter);
        }
        return Fighter_GetNextWish(fighter);
    }
    return STATE_NONE;
}

/* States 0x15, 0x16 and 0x18 to 0x1A end. */
void func_0022D8D8(Fighter *fighter) {
}

/* State 0x17: a leap to the height of the other fighter (guess). Begins. */
void func_0022D8E0(Fighter *fighter) {
    VuVec way;
    VuVec move;
    f32 speed;

    Fighter_StartMotion(fighter, 0x27);
    Fighter_AskSound(fighter, 0x1F);
    Fighter_GetWayToOther(fighter, way);
    func_002109C8(fighter, move);
    speed = func_00217690(way[1] + func_00210C40(fighter), move[1] * 0.5f);
    BODY_C4(Fighter_GetBody(fighter)) = speed;
    Fighter_SetBit(fighter, 0, 2, 1);
}

/* State 0x17, each picture. */
void func_0022D980(Fighter *fighter) {
    f32 step = 0.0f;
    f32 speed = 0.0f;

    if (func_00218128(fighter, 2)) {
        func_001FA360(fighter, 2.6f);
    }
    if (Fighter_GetMotion(fighter) == 0x27) {
        Fighter_StepMotion(fighter, 0);
        if (Fighter_GetMotionRate(fighter) < 0.5f) {
            Fighter_SetBit(fighter, 3, 1, 1);
        }
        if (Fighter_GetMotionRate(fighter) < 0.7f) {
            speed = Move_GetSpeed(fighter, 0xA);
            step = STEP_ANY;
        } else {
            speed = 0.0f;
            step = GRAVITY;
        }
    }
    Fighter_Turn(fighter, 1, 12, QUARTER_PI, 0.3f);
    Fighter_SetDir(fighter, 2, 0.3f);
    Fighter_Move(fighter, speed, step);
    Fighter_Fall(fighter);
    Fighter_SetBit(fighter, 5, 1, 1);
    Fighter_SetBit(fighter, 9, 0x200, 1);
    if (Fighter_IsBit(fighter, 0, 0x100)) {
        Fighter_SetBit(fighter, 0, 2, 1);
    }
    if (Fighter_GetGauge(fighter)->unk29) {
        Fighter_SetBit(fighter, 6, 8, 1);
    }
}

/* State 0x17: the state that follows, or -1. The kind of its attack (guess) decides what a button asks for. */
s32 func_0022DB30(Fighter *fighter) {
    Fighter_AskState(fighter, Fighter_GetAttackWish(fighter, 0x133));
    if (FighterPad_IsPressed(fighter, 1) && !FighterPad_IsHeld(fighter, 8)) {
        switch (func_0023F948(fighter, 0)) {
            case 0:
                Fighter_AskState(fighter, 0x6C);
                break;
            case 1:
                Fighter_AskState(fighter, func_00217518(0x1B, 0x6C));
                break;
            case 2:
                Fighter_AskState(fighter, 0x6A);
                break;
            case 3:
                Fighter_AskState(fighter, func_00217518(0x1B, 0x6A));
                break;
            case 4:
                Fighter_AskState(fighter, 0x71);
                break;
            case 5:
                Fighter_AskState(fighter, func_00217518(0x1B, 0x71));
                break;
        }
    }
    if (Fighter_GetMotionRate(fighter) > 0.3f && Fighter_GetNextState(fighter) != STATE_NONE) {
        func_001F9DF8(fighter, 0.1f);
        return Fighter_GetNextState(fighter);
    }
    if (Fighter_IsBit(fighter, 2, 1)) {
        func_001F9DF8(fighter, 0.15f);
        return Fighter_GetNextWish(fighter);
    }
    return STATE_NONE;
}

/* State 0x17 ends. */
void func_0022DCE0(Fighter *fighter) {
}

/* State 0x1B: what comes in front of some attacks (guess). Begins. */
void func_0022DCE8(Fighter *fighter) {
    Fighter_StartMotion(fighter, 0xEF);
    Fighter_AskSound(fighter, 0x1F);
}

/* State 0x1B, each picture. */
void func_0022DD18(Fighter *fighter) {
    if (func_00218128(fighter, 2)) {
        func_001FA360(fighter, 2.6f);
    }
    Fighter_StepMotion(fighter, 0);
    if (Fighter_GetMotionRate(fighter) < 0.7f) {
        Fighter_SetBit(fighter, 3, 1, 1);
    }
    Fighter_Turn(fighter, 1, 12, QUARTER_PI, 0.3f);
    Fighter_SetDir(fighter, 2, 0.3f);
    Fighter_Move(fighter, 0.0f, GRAVITY);
    Fighter_Fall(fighter);
    Fighter_SetBit(fighter, 5, 1, 1);
    Fighter_SetBit(fighter, 9, 0x200, 1);
    if (Fighter_IsBit(fighter, 0, 0x100)) {
        Fighter_SetBit(fighter, 0, 2, 1);
    }
    if (Fighter_GetGauge(fighter)->unk29) {
        Fighter_SetBit(fighter, 6, 8, 1);
    }
}

/* State 0x1B: the state that follows, or -1. */
s32 func_0022DE68(Fighter *fighter) {
    if (Fighter_GetMotionRate(fighter) > 0.6f && Fighter_GetNextState(fighter) != STATE_NONE) {
        func_001F9DF8(fighter, 0.15f);
        return Fighter_GetNextState(fighter);
    }
    if (Fighter_IsBit(fighter, 2, 1)) {
        func_001F9DF8(fighter, 0.15f);
        return Fighter_GetNextWish(fighter);
    }
    return STATE_NONE;
}

/* State 0x1B ends. */
void func_0022DF10(Fighter *fighter) {
}

/* States 0x1C to 0x1F: it darts to one side, the other, towards the other fighter, away from it; this costs ki.
 * Begins. */
void func_0022DF18(Fighter *fighter) {
    VuVec dir;
    VuVec way;
    f32 len;
    f32 yaw;
    f32 pitch;
    s32 ki = 0x4000;

    if (func_00203C58(fighter, 0x4000)) {
        ki = 0;
    }
    if (Fighter_IsBit(fighter, 4, 0xE0000000)) {
        fighter->unk8DC |= DART_MOVES;
        Fighter_SetBit(fighter, 1, 0x1000000, 1);
        func_00212890(60);
    } else {
        switch (Fighter_GetOldState(fighter)) {
            case 0xD:
            case 0xE:
                fighter->unk8DC |= DART_MOVES;
                break;
            default:
                Fighter_StartMotion(fighter, 0x10C);
                Fighter_TakeKi(fighter, ki, 0);
                break;
        }
    }
    dir[0] = 0.0f;
    dir[1] = 0.0f;
    dir[2] = 0.0f;
    Fighter_GetWayToOther(fighter, way);
    fighter->unk8D0 = sqrtf(way[0] * way[0] + way[2] * way[2]);
    len = Vec_Length(way);
    if (len > 0.00001f) {
        sceVu0ScaleVector(way, way, 1.0f / len);
        CLAMP_WAY(way);
    }
    yaw = -atan2f(way[0], way[2]);
    pitch = asinf(way[1]);
    switch (Fighter_GetState(fighter)) {
        case 0x1C:
            dir[0] = -1.0f;
            fighter->unk8DC |= DART_SIDE;
            break;
        case 0x1D:
            dir[0] = 1.0f;
            fighter->unk8DC |= DART_SIDE;
            break;
        case 0x1E:
            dir[1] = pitch;
            dir[2] = sqrtf(1.0f - pitch * pitch);
            break;
        case 0x1F:
            dir[2] = -1.0f;
            break;
    }
    sceVu0Normalize(dir, dir);
    Fighter_GetBody(fighter)->unk20[0] = dir[0] * cosf(yaw) - dir[2] * sinf(yaw);
    Fighter_GetBody(fighter)->unk20[1] = dir[1];
    Fighter_GetBody(fighter)->unk20[2] = dir[0] * sinf(yaw) + dir[2] * cosf(yaw);
    fighter->unk8C0 = 8;
    FighterFx_SetBits(fighter, 0x2000);
    Fighter_SetBit(fighter, 0, 2, 1);
    Fighter_AskSound(fighter, 0x20);
    if ((fighter->unk8DC & DART_SIDE) && Fighter_IsBit(fighter, 1, 1)) {
        VuVec angle;

        func_00210868(fighter, angle);
        if (fabsf(Angle_Wrap(Fighter_GetBody(fighter)->unkB4 - angle[1])) > HALF_PI) {
            Fighter_Say(fighter, 0x1D);
        }
    }
}

/* States 0x1C to 0x1F, each picture. It moves for eight pictures, on top of what the other fighter moves. */
void func_0022E308(Fighter *fighter) {
    s32 *time = &fighter->unk8C0;

    if (!(fighter->unk8DC & DART_MOVES)) {
        if (Fighter_GetMotion(fighter) == 0x10C && Fighter_StepMotion(fighter, 0)) {
            Fighter_SetBit(fighter, 9, 0x4000, 1);
            fighter->unk8DC |= DART_MOVES;
        }
        Fighter_Turn(fighter, 1, 12, QUARTER_PI, 0.3f);
        Fighter_SetDir(fighter, 7, 0.3f);
        Fighter_Move(fighter, 0.0f, GRAVITY);
    } else {
        f32 speed;
        VuVec pos;

        (*time)--;
        if (*time >= 2) {
            f32 most = Move_GetSpeed(fighter, 0x12);

            if (func_00218128(fighter, 3)) {
                most *= 1.5f;
            }
            speed = func_002173E8(fighter, most, PI, 7.0f);
        } else {
            speed = 0.0f;
            if (*time == 1) {
                FighterFx_SetBits(fighter, 0x4000);
            }
        }
        if (Fighter_GetNextState(fighter) == 0x64) {
            speed = 18.518518f;
        }
        if (*time == 0 && Fighter_IsBit(fighter, 0, 1) && (fighter->unk8DC & DART_SIDE)) {
            VuVec angle;
            VuVec way;

            func_002107B0(fighter, pos);
            func_00210868(fighter, angle);
            Fighter_GetWayToOther(fighter, way);
            if (fabsf(way[0]) > 0.0001f || fabsf(way[2]) > 0.0001f) {
                Angle_Wrap(atan2f(way[0], way[2]) - angle[1]); /* not used */
            }
        }
        Fighter_Turn(fighter, 1, 12, QUARTER_PI, 0.3f);
        Fighter_SetDir(fighter, 7, 0.3f);
        Fighter_Move(fighter, speed, STEP_ANY);
        if (Fighter_IsBit(fighter, 0, 1)) {
            func_002109C8(fighter, pos); /* what it moves */
            sceVu0AddVector(Fighter_GetBody(fighter)->pos, Fighter_GetBody(fighter)->pos, pos);
        }
        Fighter_SetBit(fighter, 9, 0x4000, 1);
    }
    Fighter_Fall(fighter);
    func_0020D7E8(fighter, 5.0f, 10.0f);
    Fighter_SetBit(fighter, 5, 1, 1);
    Fighter_SetBit(fighter, 3, 0xF, 1);
    if (Fighter_IsBit(fighter, 0, 0x100)) {
        Fighter_SetBit(fighter, 0, 2, 1);
    }
}

/* States 0x1C to 0x1F: the state that follows, or -1. */
s32 func_0022E5F8(Fighter *fighter) {
    s32 *time = &fighter->unk8C0;

    if (Fighter_IsBit(fighter, 2, 1)) {
        Fighter_AskState(fighter, Fighter_GetAttackWish(fighter, 0x4F));
    }
    if (*time == 0) {
        if (Fighter_GetNextState(fighter) != STATE_NONE) {
            func_001F9DF8(fighter, 0.1f);
            return Fighter_GetNextState(fighter);
        }
        func_001F9DF8(fighter, 0.15f);
        return Fighter_GetNextWish(fighter);
    }
    return STATE_NONE;
}

/* States 0x1C to 0x1F end. */
void func_0022E6C0(Fighter *fighter) {
}

/* State 0x20: it lies on the ground (guess). Begins. */
void func_0022E6C8(Fighter *fighter) {
    Fighter_StartMotion(fighter, func_00227DA0(fighter, Fighter_GetMotion(fighter)));
    if (Fighter_IsBit(fighter, 0, 0x100)) {
        Fighter_SetBit(fighter, 0, 2, 1);
    } else {
        Fighter_SetBit(fighter, 0, 2, 0);
    }
}

/* State 0x20, each picture. */
void func_0022E748(Fighter *fighter) {
    s32 isStill = 0;
    s32 *time = &fighter->unk8C0;

    Fighter_StepMotionLoop(fighter, 0);
    if (!Fighter_IsBit(fighter, 2, 0x200)) {
        s32 motion = Fighter_GetMotion(fighter);
        s32 next = func_00227DA0(fighter, motion);

        if (motion != next) {
            Fighter_SetNextMotion(fighter, next);
            func_001F9DF8(fighter, 0.15f);
        }
    }
    switch (Fighter_GetMotion(fighter)) {
        case 0xE6:
        case 0xE7:
            Fighter_Turn(fighter, 5, 12, QUARTER_PI, 0.3f);
            Fighter_SetDir(fighter, 7, 0.3f);
            Fighter_Move(fighter, 0.0f, GRAVITY);
            isStill = 1;
            func_00216770(fighter);
            break;
        case 0xE3:
        case 0xE4:
            Fighter_Turn(fighter, 5, 12, QUARTER_PI, 0.3f);
            Fighter_SetDir(fighter, 7, 0.3f);
            Fighter_Move(fighter, 0.0f, GRAVITY_SIXTH);
            func_00216770(fighter);
            if (Fighter_IsBit(fighter, 0, 4)) {
                FighterFx_SetBits(fighter, 0x1000000000);
            }
            break;
        case 0xE8:
        case 0xE9:
            Fighter_Turn(fighter, 5, 12, QUARTER_PI, 0.3f);
            Fighter_SetDir(fighter, 7, 0.3f);
            Fighter_Move(fighter, 0.0f, GRAVITY);
            isStill = 1;
            func_00216890(fighter, 0.27777775f, GRAVITY);
            break;
    }
    Fighter_SetBit(fighter, 1, 0x400000, 1);
    Fighter_SetBit(fighter, 16, 0x100000, 1);
    if (Fighter_GetGauge(fighter)->unk29) {
        Fighter_SetBit(fighter, 6, 8, 1);
        Fighter_SetBit(fighter, 15, 1, 1);
        if (FighterPad_IsPressed(fighter, 0x18)) {
            TRIES(fighter)--;
        }
    }
    if (isStill && Fighter_IsDown(fighter) && !Fighter_IsBit(fighter, 10, 0x10) && func_00203118(fighter) > 0) {
        (*time)++;
        if (*time >= 31) {
            fighter->unk8DC |= LIE_LONG;
        }
    }
}

/* State 0x20: the state that follows, or -1. */
s32 func_0022EA20(Fighter *fighter) {
    if (!Fighter_IsBit(fighter, 0, 4) && !func_00211328(fighter, 0, 4) &&
        !(fighter->chara->contact.unk4[0] & 0x20) && !Fighter_IsBit(fighter, 0, 0x100) &&
        Fighter_GetGroundDist(fighter) > CHARA_HEIGHT(fighter->chara) * 0.3f) {
        func_001F9DF8(fighter, 0.15f);
        return 0x21;
    }
    if (func_00212820(fighter)) {
        if (fighter->unk8CC > 90) {
            func_001F9DF8(fighter, 0.15f);
            return Fighter_IsBit(fighter, 0, 0x100) ? 0x26 : 0x22;
        }
        if (!Fighter_GetGauge(fighter)->unk29 || TRIES(fighter) <= 0) {
            s32 next = func_0023D1E0(fighter, 0);

            if (next != STATE_NONE) {
                func_001F9DF8(fighter, 0.15f);
                return next;
            }
        }
    }
    if (fighter->unkB74 > 0) {
        return 0xAA;
    }
    if ((fighter->unk8DC & LIE_LONG) && Fighter_IsBit(fighter, 0, 0x400000)) {
        return 0x33;
    }
    if (func_00212878() && Fighter_IsBit(fighter, 0, 0x40) && func_00212820(fighter)) {
        func_001F9DF8(fighter, 0.15f);
        return 0x26;
    }
    return STATE_NONE;
}

/* State 0x20 ends. */
void func_0022EBF0(Fighter *fighter) {
}

/* State 0x21: it falls (guess). Begins. */
void func_0022EBF8(Fighter *fighter) {
    Fighter_StartMotion(fighter, func_00218838(fighter, 0) ? 0xD6 : 0xD5);
    Fighter_SetBit(fighter, 0, 2, 0);
}

/* State 0x21, each picture. */
void func_0022EC48(Fighter *fighter) {
    Fighter_StepMotionLoop(fighter, 0);
    Fighter_Turn(fighter, 5, 12, QUARTER_PI, 0.3f);
    Fighter_SetDir(fighter, 7, 0.3f);
    Fighter_Move(fighter, 0.0f, GRAVITY_SIXTH);
    func_00216770(fighter);
    Fighter_SetBit(fighter, 6, 4, 1);
    Fighter_SetBit(fighter, 16, 0x100000, 1);
    if (Fighter_GetGauge(fighter)->unk29) {
        Fighter_SetBit(fighter, 6, 8, 1);
        if (func_00212820(fighter) && !Fighter_IsBit(fighter, 1, 0x40000) && !(CharaInfo_GetFlags30(fighter) & 0x1000)) {
            Fighter_SetBit(fighter, 15, 1, 1);
            if (FighterPad_IsPressed(fighter, 0x18)) {
                TRIES(fighter)--;
            }
        }
    }
    if (CharaInfo_GetFlags30(fighter) & 0x1000) {
        Fighter_SetBit(fighter, 1, 0x2000000, 1);
    }
}

/* State 0x21: the state that follows, or -1. */
s32 func_0022EDB0(Fighter *fighter) {
    if (func_00212878()) {
        if (Fighter_IsBit(fighter, 0, 4)) {
            if (fighter->chara->contact.ground.flags & 0x80) {
                if (func_00212820(fighter) && !Fighter_IsBit(fighter, 1, 0x80000) && FighterPad_IsHeld(fighter, 8)) {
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
    } else if (func_00217360(fighter) < 2.0f || Fighter_IsBit(fighter, 0, 4) ||
               (fighter->chara->contact.unk4[0] & 0x20)) {
        if (func_00212820(fighter) && !Fighter_IsBit(fighter, 1, 0x80000) && FighterPad_IsHeld(fighter, 8)) {
            return CharaInfo_GetFlags30(fighter) & 0x1000 ? 0x27 : 0x29;
        }
        if (fighter->chara->contact.ground.flags & 0x40) {
            if (Fighter_IsBit(fighter, 0, 4) && Fighter_IsDown(fighter) &&
                Fighter_GetBody(fighter)->pos[1] > Stage_GetBottom() && !Fighter_IsBit(fighter, 10, 0x10) &&
                func_00203118(fighter) > 0 && Fighter_IsBit(fighter, 0, 0x400000)) {
                return 0x33;
            }
        } else {
            Fighter_Say(fighter, 0);
            return 0xA7;
        }
    }
    if (FighterPad_IsPressed(fighter, 0xB) && func_00212820(fighter) && !Fighter_IsBit(fighter, 1, 0x40000) &&
        !(CharaInfo_GetFlags30(fighter) & 0x1000) && (!Fighter_GetGauge(fighter)->unk29 || TRIES(fighter) <= 0)) {
        func_001F9DF8(fighter, 0.15f);
        return 0x26;
    }
    if (Fighter_IsBit(fighter, 0, 0x100)) {
        func_001F9DF8(fighter, 0.15f);
        return func_0023C780(fighter);
    }
    if (Fighter_IsBit(fighter, 0, 0x20) && func_00212820(fighter)) {
        func_001F9DF8(fighter, 0.15f);
        return 0x26;
    }
    if (func_00212878() && Fighter_IsBit(fighter, 0, 0x40) && func_00212820(fighter)) {
        func_001F9DF8(fighter, 0.15f);
        return 0x26;
    }
    return STATE_NONE;
}

/* State 0x21 ends. */
void func_0022F0C8(Fighter *fighter) {
}
