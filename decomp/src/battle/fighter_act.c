
#include "common.h"
#include "battle/battle_work.h"
#include "battle/chara.h"
#include "battle/effect.h"
#include "battle/fighter.h"
#include "sys/vu0.h"

/* The states of a fighter: helpers, and the first of them, 0x49 to 0x4F (the hits in a row and the charged ones).
   The table gFighterStates has four functions for each: it begins, each picture, which one follows (or -1), it ends. */

#define PI 3.1415926f
#define TWO_PI 6.2831853f
#define QUARTER_PI 0.78539815f
#define GRAVITY 0.9259259f /* added to the speed in each picture */
#define GRAVITY_HALF 0.46296293f
#define FALL_MAX 7.407407f
#define FAR_AWAY 1000000.0f
#define NODE_BODY 17
#define STATE_NONE -1
#define LIMIT(value, low, high) \
    if (value < low) {          \
        value = low;            \
    }                           \
    if (high < value) {         \
        value = high;           \
    }

f32 fabsf(f32 x); /* built in */

void Fighter_StartMotion(Fighter *fighter, s32 motion); /* starts a motion */
void Fighter_SetMixMotion(Fighter *fighter, s32 motion);
void Fighter_SetMixRate(Fighter *fighter, f32 arg1);
void Fighter_SetNextMotion(Fighter *fighter, s32 motion);
void Fighter_AskBlend(Fighter *fighter, f32 arg1);
s32 Fighter_StepMotion(Fighter *fighter, s32 flags);
u8 Fighter_StepMotionTo(Fighter *fighter, s32 next, s32 flags);
s32 Fighter_IsMotionAtRate(Fighter *fighter, f32 rate);
s32 Fighter_IsMotionNew(Fighter *fighter); /* the motion has just begun (guess) */
f32 Fighter_GetMotionFrame(Fighter *fighter); /* the picture of the motion */
f32 Fighter_GetMotionRate(Fighter *fighter); /* the same as a part of its length */
void Fighter_SetMotionSpeed(Fighter *fighter, f32 speed);
void FighterFx_SetBits(Fighter *fighter, u64 bits);
s32 FighterPad_IsPressed(Fighter *fighter, s32 button); /* just pressed (guess) */
s32 FighterPad_IsHeld(Fighter *fighter, s32 button); /* held (guess) */
f32 FighterPad_GetMoveX(Fighter *fighter);
f32 FighterPad_GetMoveY(Fighter *fighter);
f32 Side_GetHeight(s32 side); /* the height of the fighter */
f32 Side_GetRadius(s32 side); /* guess: radius of the fighter */
void Side_GetNodePos(s32 side, f32 *pos, s32 node);
s32 Side_IsUsingBlast(s32 side);
void Fighter_AskSound(Fighter *fighter, s32 num); /* a sound */
void Fighter_GetWayToOther(Fighter *fighter, f32 *way); /* to the other fighter */
void Fighter_GetOtherMove(Fighter *fighter, f32 *move); /* of the other fighter */
f32 Fighter_GetOtherDist(Fighter *fighter); /* how far away the other one is */
f32 Fighter_GetOtherFlatDist(Fighter *fighter); /* the same without the height */
f32 Fighter_GetOtherYaw(Fighter *fighter); /* the angle to the other fighter */
f32 Fighter_GetMidHeightDiff(Fighter *fighter);
f32 Fighter_GetOtherRadius(Fighter *fighter); /* guess: radius of the other fighter */
f32 Fighter_GetOtherHeight(Fighter *fighter); /* size of the other fighter */
s32 Fighter_GetOtherFlags38(Fighter *fighter); /* flags of the other fighter's motion (guess) */
s32 Fighter_GetOtherState(Fighter *fighter); /* what the other fighter does */
void Fighter_GetOtherNodePos(Fighter *fighter, f32 *pos, s32 node); /* of the other fighter */
f32 Angle_Wrap(f32 angle); /* brings it between -pi and pi */
void Fighter_NoteLesson(Fighter *fighter, s32 bits);
void Fighter_ShakeLarge(Fighter *fighter, f32 power, f32 time);
void Fighter_Say(Fighter *fighter, s32 arg1);
void Fighter_Turn(Fighter *fighter, s32 yawKind, s32 pitchKind, f32 max, f32 rate); /* turns it */
void Fighter_SetDir(Fighter *fighter, s32 kind, f32 rate);
void Fighter_Move(Fighter *fighter, f32 to, f32 step);
void Fighter_Fall(Fighter *fighter);
s32 Fighter_GetWish(Fighter *fighter, s32 mask); /* what its buttons ask for (guess) */
s32 Fighter_GetNextWish(Fighter *fighter);           /* what it does without a wish (guess) */
s32 Fighter_GetAttackWish(Fighter *fighter, s32 mask);
s32 Fighter_GetAttackNum(Fighter *fighter); /* number of its attack, or -1 */
f32 Melee_GetStepSpeed(Fighter *fighter);
s32 Melee_GetVoice(Fighter *fighter);
s32 CharaInfo_GetFlags30(Fighter *fighter);
s32 CharaInfo_GetFlags34(Fighter *fighter);
f32 CharaInfo_GetSearchTurn(Fighter *fighter);
f32 CharaInfo_GetSearchFar(Fighter *fighter);
f32 CharaInfo_GetSearchLeast(Fighter *fighter);
s32 CharaInfo_IsKeen(Fighter *fighter);
s32 CharaInfo_GetBlastMax(Fighter *fighter); /* how many blasts it may have (guess) */
s32 CharaInfo_GetComboBranch(Fighter *fighter, s32 idx);
f32 CharaInfo_GetComboSpeedLow(Fighter *fighter);
f32 CharaInfo_GetComboSpeedHigh(Fighter *fighter);
s32 CharaMotion_GetMark(Chara *chara, s32 mark, s32 arg2, s32 arg3);
f32 Vec_Length(f32 *v); /* length */
f32 asinf(f32 x); /* arc sine */
s32 Fighter_GetNextState(Fighter *fighter); /* the state that is asked for, or -1 */
void Fighter_AskState(Fighter *fighter, s32 state); /* asks for one */

/* Where the stick points to in the stage. */
f32 Fighter_GetStickYaw(Fighter *fighter) {
    if (!FighterPad_IsHeld(fighter, 8)) {
        return 0.0f;
    }
    return Angle_Wrap(atan2f(FighterPad_GetMoveX(fighter), -FighterPad_GetMoveY(fighter)) + fighter->unk150);
}

/* The speed of a jump that reaches this height. */
f32 Fighter_GetJumpSpeed(f32 height) {
    f32 speed = 0.0f;

    for (;;) {
        height -= speed;
        speed += GRAVITY_HALF;
        if (height < 0.0f) {
            speed += (1.0f - -height / speed) * GRAVITY_HALF - GRAVITY_HALF;
            return -speed;
        }
    }
}

/* The speed of a fall that ends this far below, on top of another speed. */
f32 Fighter_GetReachSpeed(f32 height, f32 speed) {
    f32 fall = 0.0f;

    for (;;) {
        if (height > 0.0f) {
            height -= fall;
            fall += GRAVITY;
            if (height < 0.0f) {
                fall += (1.0f - -height / fall) * GRAVITY - GRAVITY;
                break;
            }
        } else {
            height -= fall;
            fall -= GRAVITY;
            if (height > 0.0f) {
                fall -= (1.0f - -height / fall) * GRAVITY - GRAVITY;
                break;
            }
        }
    }
    fall += speed;
    if (fall > FALL_MAX) {
        fall = FALL_MAX;
    }
    if (fall < -FALL_MAX) {
        fall = -FALL_MAX;
    }
    return fall;
}

/* Bends the body up or down to the other fighter: mixes in one of two motions. */
void Fighter_AimBody(Fighter *fighter, s32 motionDown, s32 motionUp, u8 isNew) {
    f32 rate;

    if (!Fighter_IsBit(fighter, 0, 1)) {
        Fighter_GetBody(fighter)->aimPitch = 0.0f;
        return;
    }
    if (isNew) {
        VuVec pos;
        VuVec otherPos;
        VuVec dir;
        f32 len;

        Side_GetNodePos(fighter->side, pos, NODE_BODY);
        Fighter_GetOtherNodePos(fighter, otherPos, NODE_BODY);
        sceVu0SubVector(dir, otherPos, pos);
        len = Vec_Length(dir);
        if (len > 0.0001f) {
            sceVu0ScaleVector(dir, dir, 1.0f / len);
        }
        LIMIT(dir[1], -1.0f, 1.0f);
        Fighter_GetBody(fighter)->aimPitch = -asinf(dir[1]);
        if (Side_IsUsingBlast(fighter->side)) {
            fighter->unkA30[1][3] += (fighter->unkA30[1][1] - fighter->unkA30[1][3]) * 0.2f;
            Fighter_GetBody(fighter)->aimPitch += fighter->unkA30[1][3];
        }
    }
    rate = Fighter_GetBody(fighter)->aimPitch / QUARTER_PI;
    LIMIT(rate, -1.0f, 1.0f);
    if (rate < 0.0f) {
        Fighter_SetMixRate(fighter, -rate);
        Fighter_SetMixMotion(fighter, motionUp);
    } else {
        Fighter_SetMixRate(fighter, rate);
        Fighter_SetMixMotion(fighter, motionDown);
    }
}

/* Widens the field in which it sees the other fighter; whether the angle has just come to `angle` (guess). */
s32 Fighter_WidenSearch(Fighter *fighter, f32 angle) {
    s32 isSlow = (Fighter_GetOtherFlags38(fighter) >> 7) & 1;
    f32 turn = CharaInfo_GetSearchTurn(fighter);
    f32 far = CharaInfo_GetSearchFar(fighter);
    f32 old;

    if (isSlow) {
        turn *= 0.6f;
        far *= 0.6f;
    }
    old = fighter->searchAngle;
    fighter->searchAngle += turn;
    if (fighter->searchAngle > PI) {
        fighter->searchAngle = PI;
    }
    fighter->searchDist += far;
    if (fighter->searchDist > FAR_AWAY) {
        fighter->searchDist = FAR_AWAY;
    }
    if (old < angle && angle <= fighter->searchAngle) {
        return 1;
    }
    return 0;
}

/* Whether the other fighter is in that field. */
s32 Fighter_CanSeeOther(Fighter *fighter) {
    s32 isSeen = 0;
    s32 isSlow = (Fighter_GetOtherFlags38(fighter) >> 7) & 1;
    s32 isHidden = Fighter_IsBit(fighter, 10, 0x100);
    s32 isKeen = CharaInfo_IsKeen(fighter);
    s32 isOff = Fighter_IsBit(fighter, 0, 0x400);
    f32 dist = Fighter_GetOtherFlatDist(fighter);
    f32 angle = fabsf(Fighter_GetOtherYaw(fighter));

    if (angle <= fighter->searchAngle) {
        f32 least = CharaInfo_GetSearchLeast(fighter);
        f32 far = fighter->searchDist * ((1.0f - least) * (1.0f - angle / PI) + least);

        if (dist < far) {
            isSeen = !isOff;
            if (isKeen) {
                if (Fighter_GetMotion(fighter) == 0x197) {
                    s32 isNear = isHidden ? isSeen : 1;

                    if (!isSlow) {
                        isSeen = isNear;
                    }
                }
            }
            if (Fighter_HasItemFlag(fighter, 0x100000)) {
                if (Fighter_GetMotion(fighter) == 0x197) {
                    isSeen = 1;
                }
            }
        }
    }
    return isSeen;
}

/* Whether it stands on something: the stage or the other fighter. */
s32 Fighter_IsOnSomething(Fighter *fighter) {
    VuVec way;

    if (fighter->chara->contact.unk4[0] & 3) {
        return 1;
    }
    if (Fighter_IsBit(fighter, 4, 0x80)) {
        if (Fighter_IsBit(fighter, 4, 0x100)) {
            return 1;
        }
        Fighter_GetWayToOther(fighter, way);
        if (way[1] > 0.0f) {
            if (way[1] < Fighter_GetOtherHeight(fighter) * 0.5f) {
                return 1;
            }
        } else if (-way[1] < Side_GetHeight(fighter->side) * 0.5f) {
            return 1;
        }
    }
    return 0;
}

/* Turns to the other fighter once at the start of a hit, and jumps to its height. */
void Melee_FaceOther(Fighter *fighter) {
    if (!Fighter_IsBit(fighter, 5, 8)) {
        if (Fighter_IsBit(fighter, 0, 1)) {
            VuVec way;
            VuVec move;
            f32 speed;

            Fighter_Turn(fighter, 1, 12, TWO_PI, 0.0f);
            Fighter_SetBit(fighter, 0, 2, 1);
            Fighter_GetWayToOther(fighter, way);
            Fighter_GetOtherMove(fighter, move);
            speed = Fighter_GetReachSpeed(way[1] + Fighter_GetMidHeightDiff(fighter), move[1] * 0.5f);
            *(f32 *)Fighter_GetBody(fighter)->unkC4 = speed;
            Fighter_SetBit(fighter, 5, 4, 1);
        }
    }
    Fighter_SetBit(fighter, 5, 2, 1);
    Fighter_SetBit(fighter, 5, 8, 1);
}

/* The motion of a fighter that does nothing. */
s32 Fighter_GetIdleMotion(Fighter *fighter) {
    s32 motion;

    if (Fighter_IsBit(fighter, 0, 2)) {
        if (CharaInfo_GetFlags30(fighter) & 0x1000) {
            if (Fighter_IsBit(fighter, 0, 0x100)) {
                motion = Fighter_GetGauge(fighter)->isWeak ? 0x33 : 0x32;
            } else {
                motion = 0x1A4;
            }
        } else {
            motion = Fighter_GetGauge(fighter)->isWeak ? 0x33 : 0x32;
        }
    } else {
        motion = Fighter_GetGauge(fighter)->isWeak != 0;
    }
    return motion;
}

/* How far the sticks turned since the last picture; the larger of both. */
f32 FighterPad_GetStickTurn(Fighter *fighter) {
    f32 most = 0.0f;
    f32 left = 0.0f;
    f32 right = 0.0f;
    VuVec now;
    VuVec old;
    VuVec now2;
    VuVec old2;
    f32 len;
    f32 oldLen;
    f32 len2;
    f32 oldLen2;
    f32 dot;

    now[0] = fighter->unk0[2];
    now[1] = fighter->unk0[3];
    now[2] = 0.0f;
    old[0] = fighter->unk24[2];
    old[1] = fighter->unk24[3];
    old[2] = 0.0f;
    now2[0] = fighter->unk0[4];
    now2[1] = fighter->unk0[5];
    now2[2] = 0.0f;
    old2[0] = fighter->unk24[4];
    old2[1] = fighter->unk24[5];
    old2[2] = 0.0f;
    len = sqrtf(now[0] * now[0] + now[1] * now[1]);
    oldLen = sqrtf(old[0] * old[0] + old[1] * old[1]);
    len2 = sqrtf(now2[0] * now2[0] + now2[1] * now2[1]);
    oldLen2 = sqrtf(old2[0] * old2[0] + old2[1] * old2[1]);
    if (len > 0.5f && oldLen > 0.5f) {
        sceVu0ScaleVector(now, now, 1.0f / len);
        sceVu0ScaleVector(old, old, 1.0f / oldLen);
        dot = sceVu0InnerProduct(now, old);
        if (dot > 0.0f) {
            if (dot > 1.0f) {
                dot = 1.0f;
            }
            left = acosf(dot);
        }
    }
    if (len2 > 0.5f && oldLen2 > 0.5f) {
        sceVu0ScaleVector(now2, now2, 1.0f / len2);
        sceVu0ScaleVector(old2, old2, 1.0f / oldLen2);
        dot = sceVu0InnerProduct(now2, old2);
        if (dot > 0.0f) {
            if (dot > 1.0f) {
                dot = 1.0f;
            }
            right = acosf(dot);
        }
    }
    if (most < left) {
        most = left;
    }
    if (most < right) {
        most = right;
    }
    return most;
}

/* Whether the character has one of nine abilities; only while bit 0x800 is set. */
s32 Fighter_HasMaxPowerSkill(Fighter *fighter, u32 idx) {
    u32 mask = 0;

    if (!Fighter_IsBit(fighter, 0, 0x800)) {
        return 0;
    }
    switch (idx) {
        case 0:
            mask = 0x800000;
            break;
        case 1:
            mask = 0x1000000;
            break;
        case 2:
            mask = 0x2000000;
            break;
        case 3:
            mask = 0x4000000;
            break;
        case 4:
            mask = 0x8000000;
            break;
        case 5:
            mask = 0x10000000;
            break;
        case 6:
            mask = 0x20000000;
            break;
        case 7:
            mask = 0x40000000;
            break;
        case 8:
            mask = 0x80000000;
            break;
    }
    return (CharaInfo_GetFlags34(fighter) & mask) != 0;
}

/* Slows a turn down (guess) when the other fighter is nearer than this. */
void Fighter_LimitLean(Fighter *fighter, f32 far) {
    if (Fighter_IsBit(fighter, 0, 1)) {
        f32 rate = Fighter_GetOtherDist(fighter) - Side_GetRadius(fighter->side);

        rate -= Fighter_GetOtherRadius(fighter);
        rate = rate / far;
        LIMIT(rate, 0.0f, 1.0f);
        Fighter_GetBody(fighter)->lean *= rate;
    }
}

/* Keeps which of the first four buttons is pressed. */
void Fighter_NoteCancelButton(Fighter *fighter) {
    if (FighterPad_IsPressed(fighter, 3)) {
        fighter->cancelButton = 3;
    }
    if (FighterPad_IsPressed(fighter, 2)) {
        fighter->cancelButton = 2;
    }
    if (FighterPad_IsPressed(fighter, 1)) {
        fighter->cancelButton = 1;
    }
    if (FighterPad_IsPressed(fighter, 0)) {
        fighter->cancelButton = 0;
    }
}

/* Whether the stick points away from where the fighter goes, in the middle of the motion. */
s32 Fighter_IsStickReversed(Fighter *fighter) {
    if (FighterPad_IsHeld(fighter, 8) && !Fighter_IsBit(fighter, 1, 1) && Fighter_IsMotionAtRate(fighter, 0.5f)) {
        f32 angle = Fighter_GetStickYaw(fighter);

        angle = Angle_Wrap(angle - Angle_Wrap(Fighter_GetBody(fighter)->yaw - Fighter_GetBody(fighter)->unkBC));
        if (fabsf(angle) > 1.0f) {
            return 1;
        }
    }
    return 0;
}

/* Whether it comes against the ground or a wall, within this angle.
   Not matching yet: the original tests `isGround ^ 1`, here `isGround` itself (2 instructions). */
u8 Fighter_IsTouching(Fighter *fighter, u8 isGround, f32 angle) {
    VuVec normal;
    s32 isWall = 0;
    s32 i;

    for (i = 0; i < 2; i++) {
        s32 isTouched = 0;

        switch (i) {
            case 0:
                if (Fighter_IsBit(fighter, 0, 4)) {
                    isTouched = 1;
                    sceVu0CopyVector(normal, fighter->chara->contact.ground.normal);
                }
                break;
            case 1:
                if (fighter->chara->contact.unk4[0] & 0x20) {
                    if (!(fighter->chara->contact.unk4[0] & 0x40)) {
                        isTouched = 1;
                        sceVu0CopyVector(normal, fighter->chara->contact.poly.normal);
                    }
                }
                break;
        }
        if (!isTouched) {
            continue;
        }
        if (normal[1] > -0.707f) {
            isWall = isGround != 1;
            if (!isWall) {
                continue;
            }
        } else {
            if (isGround == 0) {
                continue;
            }
        }
        if (angle == -TWO_PI) {
            return 1;
        }
        if (-sceVu0InnerProduct(normal, Fighter_GetBody(fighter)->dir) > cosf(angle)) {
            return 1;
        }
    }
    return 0;
}

s32 Fighter_IsTouchingGround(Fighter *fighter, f32 angle) {
    return Fighter_IsTouching(fighter, 1, angle);
}

s32 Fighter_IsTouchingWall(Fighter *fighter, f32 angle) {
    return Fighter_IsTouching(fighter, 0, angle);
}

/* What comes at the fighter within a time: 0: nothing, 1 or 2: a blast, 3: a technique. */
s32 Fighter_GetThreat(Fighter *fighter, f32 time, f32 bigTime) {
    EffectWork *work = EftHit_GetList();
    f32 best = FAR_AWAY;
    s32 kind = 0;
    s32 i;

    for (i = 0; i < work->num; i++) {
        Effect *effect = &work->effect[i];
        VuVec move;
        VuVec way;
        f32 dist;
        f32 speed;
        f32 left;

        if (effect->unk54 == 1) {
            continue;
        }
        sceVu0SubVector(move, effect->pos, effect->prevPos);
        sceVu0SubVector(way, Fighter_GetBody(fighter)->pos, effect->pos);
        if (sceVu0InnerProduct(way, move) < 0.0f) {
            continue;
        }
        dist = Vec_Length(way);
        speed = Vec_Length(move);
        if (speed < 0.001f) {
            continue;
        }
        left = dist / speed;
        if (effect->type == 0) {
            if (left > time) {
                continue;
            }
        } else {
            if (left > bigTime) {
                continue;
            }
        }
        if (dist < best) {
            best = dist;
            if (effect->type == 0) {
                if (effect->blast == NULL) {
                    kind = 1;
                } else {
                    switch (effect->blast->kind) {
                        case 0:
                        case 4:
                        case 8:
                            kind = 1;
                            break;
                        default:
                            kind = 2;
                            break;
                    }
                }
            } else {
                kind = 3;
            }
        }
    }
    return kind;
}

/* Whether it may throw one more blast. */
s32 Fighter_CanAddBlast(Fighter *fighter) {
    s32 num = 0;
    EffectWork *work = EftHit_GetList();
    s32 i;

    for (i = 0; i < work->num; i++) {
        Effect *effect = &work->effect[i];

        if (effect->type == 0 && effect->blast != NULL && effect->blast->from == fighter->side &&
            effect->unk54 != 1 && *(s8 *)&effect->isTurnedBack == 0) {
            switch (effect->blast->kind) {
                case 0:
                case 4:
                case 8:
                    break;
                default:
                    num++;
                    break;
            }
        }
    }
    return num < CharaInfo_GetBlastMax(fighter);
}

s32 Fighter_IsBackward(Fighter *fighter, u8 isKept) {
    s32 isOn;

    if (Fighter_IsBit(fighter, 2, 0x1000)) {
        isOn = 1;
    } else if (Fighter_IsBit(fighter, 2, 0x800)) {
        isOn = 0;
    } else if (isKept) {
        isOn = fighter->isHitBehind;
    } else if (Motion_GetFlags(Fighter_GetMotion(fighter)) & 0x1000000) {
        isOn = 1;
    } else {
        isOn = 0;
    }
    return isOn;
}

/* The speed of the motion, by how much is left at 0x9B4 (guess). */
void Fighter_SetChargeSpeed(Fighter *fighter) {
    f32 rate = fighter->powerUp / 100000.0f;
    f32 first = CharaInfo_GetComboSpeedLow(fighter);
    f32 last = CharaInfo_GetComboSpeedHigh(fighter);

    rate = rate * rate;
    Fighter_SetMotionSpeed(fighter, ((1.0f - rate) * first + rate * last) * 2.0f);
}

/* State 0x49: hits in a row. Begins the next of them. */
void FighterCombo_Begin(Fighter *fighter) {
    s32 motion;
    s32 num;

    if (Fighter_HasMaxPowerSkill(fighter, 4)) {
        if (fighter->comboNum == 4) {
            fighter->comboNum = 5;
        }
        if (fighter->comboNum == 9) {
            fighter->comboNum = 0;
        }
    }
    if (Fighter_IsBit(fighter, 5, 0x200)) {
        if (fighter->comboNum < 5) {
            fighter->comboNum = 5;
        }
        Fighter_SetBit(fighter, 5, 0x200, 0);
    }
    num = 10;
    motion = fighter->comboNum + 0x43;
    fighter->comboNum++;
    fighter->comboNum %= num;
    Fighter_StartMotion(fighter, motion);
    Melee_FaceOther(fighter);
    Fighter_GetBody(fighter)->speed = Melee_GetStepSpeed(fighter);
}

/* State 0x49, each picture. */
void FighterCombo_Update(Fighter *fighter) {
    f32 frame;

    switch (Fighter_GetMotion(fighter)) {
        case 0x43:
        case 0x44:
        case 0x45:
        case 0x46:
        case 0x48:
        case 0x49:
        case 0x4A:
        case 0x4B:
            if (Fighter_GetNextState(fighter) == STATE_NONE) {
                if (Fighter_StepMotionTo(fighter, Fighter_IsBit(fighter, 0, 2) ? 0x32 : 0, 0)) {
                    Fighter_AskBlend(fighter, 0.3f);
                }
            } else {
                Fighter_StepMotion(fighter, 0);
            }
            Fighter_SetBit(fighter, 3, 0x40000, 1);
            break;
        case 0x47:
        case 0x4C:
            Fighter_StepMotion(fighter, 0);
            frame = Fighter_GetMotionFrame(fighter);
            if (frame < CharaMotion_GetMark(fighter->chara, 2, 0, 1)) {
                Fighter_SetBit(fighter, 3, 0x40000, 1);
            }
            break;
        case 0:
        case 0x32:
            Fighter_StepMotion(fighter, 1);
            Fighter_SetBit(fighter, 5, 0x800, 1);
            break;
    }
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

/* State 0x49: the state that follows, or -1. */
s32 FighterCombo_GetNext(Fighter *fighter) {
    s32 next;

    Fighter_AskState(fighter, Fighter_GetWish(fighter, 0x1A800));
    Fighter_AskState(fighter, Fighter_GetAttackWish(fighter, 0x4F3));
    if (FighterPad_IsPressed(fighter, 1) && !FighterPad_IsHeld(fighter, 8)) {
        s32 num = 5;
        s32 idx = (fighter->comboNum - 1) % num;

        if ((u32)idx < 4) {
            s32 state = STATE_NONE;

            switch (CharaInfo_GetComboBranch(fighter, idx)) {
                case 0:
                    state = 0x6C;
                    break;
                case 2:
                    state = 0x71;
                    break;
                case 1:
                    state = 0x6A;
                    break;
            }
            if (state >= 0) {
                Fighter_AskState(fighter, state);
            }
        }
    }
    switch (Fighter_GetMotion(fighter)) {
        default:
            if (!Fighter_IsBit(fighter, 2, 1)) {
                return STATE_NONE;
            }
            if (Fighter_GetNextState(fighter) != STATE_NONE) {
                switch (Fighter_GetNextState(fighter)) {
                    case 0x4A:
                    case 0x4B:
                    case 0x4C:
                    case 0x4D:
                    case 0x4E:
                    case 0x4F:
                        fighter->unk147C[0]++;
                        break;
                    case 0x6C:
                        fighter->unk147C[3]++;
                        break;
                    case 0x6A:
                        fighter->unk147C[4]++;
                        break;
                    case 0x71:
                        fighter->unk147C[5]++;
                        break;
                    case 0x56:
                        fighter->unk147C[1]++;
                        break;
                    case 0x57:
                        fighter->unk147C[2]++;
                        break;
                    case 0x66:
                    case 0x67:
                    case 0x68:
                        fighter->unk147C[7]++;
                        break;
                    case 0x7F:
                        fighter->unk147C[6]++;
                        break;
                }
                Fighter_AskBlend(fighter, 0.1f);
                return Fighter_GetNextState(fighter);
            }
            break;
        case 0x47:
            if ((CharaInfo_GetFlags34(fighter) & 0x20) && Fighter_IsBit(fighter, 4, 2)) {
                if (FighterPad_IsPressed(fighter, 3)) {
                    Fighter_AskState(fighter, 0x17);
                }
                if (Fighter_GetMotionRate(fighter) > 0.5f && Fighter_GetNextState(fighter) == 0x17) {
                    Fighter_AskBlend(fighter, 0.1f);
                    return Fighter_GetNextState(fighter);
                }
            }
            if (Fighter_IsBit(fighter, 2, 1)) {
                Fighter_AskBlend(fighter, 0.15f);
                return Fighter_GetNextWish(fighter);
            }
            break;
        case 0x4C:
            if ((CharaInfo_GetFlags34(fighter) & 0x40) && Fighter_IsBit(fighter, 4, 2)) {
                if (FighterPad_IsHeld(fighter, 12) && FighterPad_IsPressed(fighter, 2)) {
                    Fighter_AskState(fighter, 0x1E);
                }
                if (Fighter_GetMotionRate(fighter) > 0.5f && Fighter_GetNextState(fighter) == 0x1E) {
                    Fighter_AskBlend(fighter, 0.1f);
                    return Fighter_GetNextState(fighter);
                }
            }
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
            next = Fighter_GetWish(fighter, 0x718);
            if (next != STATE_NONE) {
                Fighter_AskBlend(fighter, 0.15f);
                return next;
            }
            if (!Fighter_IsBit(fighter, 2, 0x200)) {
                Fighter_AskBlend(fighter, 0.15f);
                return Fighter_GetNextWish(fighter);
            }
            break;
    }
    return STATE_NONE;
}

/* State 0x49 ends. */
void FighterCombo_End(Fighter *fighter) {
    if (Fighter_GetMotion(fighter) == 0x4C) {
        Fighter_SetBit(fighter, 5, 0x200, 0);
    }
}

/* States 0x4A to 0x4F: a hit that is charged. Begins one of the six. */
void FighterSmash_Begin(Fighter *fighter) {
    s32 motion = 0;

    switch (Fighter_GetState(fighter)) {
        case 0x4A:
            motion = 0x62;
            fighter->unk14FC[2]++;
            break;
        case 0x4B:
            motion = 0x65;
            fighter->unk14FC[3]++;
            break;
        case 0x4C:
            motion = 0x5C;
            fighter->unk14FC[0]++;
            break;
        case 0x4D:
            motion = 0x5F;
            fighter->unk14FC[1]++;
            break;
        case 0x4E:
            motion = 0x56;
            fighter->unk14FC[4]++;
            break;
        case 0x4F:
            motion = 0x59;
            fighter->unk14FC[4]++;
            break;
    }
    Fighter_StartMotion(fighter, motion);
    Melee_FaceOther(fighter);
    Fighter_AskSound(fighter, 0x2E);
    fighter->unk147C[8]++;
}

/* States 0x4A to 0x4F, each picture. Each has three motions: it draws back, holds, hits. */
void FighterSmash_Update(Fighter *fighter) {
    f32 speed = 0.4629629f;
    f32 frame;

    switch (Fighter_GetMotion(fighter)) {
        case 0x56:
        case 0x59:
        case 0x5C:
        case 0x5F:
        case 0x62:
        case 0x65:
            Fighter_SetChargeSpeed(fighter);
            Fighter_StepMotionTo(fighter, Fighter_GetMotion(fighter) + 1, 0);
            break;
        case 0x57:
        case 0x5A:
        case 0x5D:
        case 0x60:
        case 0x63:
        case 0x66:
            Fighter_SetChargeSpeed(fighter);
            if (Fighter_StepMotionTo(fighter, Fighter_GetMotion(fighter) + 1, 0)) {
                Fighter_AskSound(fighter, 0x2F);
                Fighter_ShakeLarge(fighter, 1.0f, 0.3f);
            } else {
                if (!FighterPad_IsHeld(fighter, 0)) {
                    Fighter_SetNextMotion(fighter, Fighter_GetMotion(fighter) + 1);
                }
                if (FighterPad_IsPressed(fighter, 3) || FighterPad_IsPressed(fighter, 2) || FighterPad_IsPressed(fighter, 1)) {
                    Fighter_SetNextMotion(fighter, 0x39);
                    Fighter_NoteCancelButton(fighter);
                    Fighter_AskSound(fighter, 0x1F);
                    fighter->unk147C[9]++;
                }
            }
            fighter->chargeRate = Fighter_GetMotionRate(fighter);
            FighterFx_SetBits(fighter, 0x40000);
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
                if (Fighter_GetMotion(fighter) == 0x58 || Fighter_GetMotion(fighter) == 0x5B) {
                    Fighter_GetBody(fighter)->speed = Melee_GetStepSpeed(fighter);
                }
            }
            speed = 0.0f;
            frame = Fighter_GetMotionFrame(fighter) - 15.0f;
            if (frame < CharaMotion_GetMark(fighter->chara, 2, 0, 1)) {
                FighterFx_SetBits(fighter, 0x40000);
            }
            break;
        case 0x39:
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

/* States 0x4A to 0x4F: the state that follows, or -1. */
s32 FighterSmash_GetNext(Fighter *fighter) {
    f32 rate = Fighter_GetMotionRate(fighter);
    s32 next;

    switch (Fighter_GetMotion(fighter)) {
        case 0x39:
            if (Fighter_IsBit(fighter, 2, 1)) {
                Fighter_AskBlend(fighter, 0.15f);
                if (fighter->cancelButton >= 0) {
                    next = Fighter_GetAttackWish(fighter, 0x200);
                    if (next != STATE_NONE) {
                        return next;
                    }
                }
                return Fighter_GetNextWish(fighter);
            }
            break;
        case 0x58:
        case 0x5B:
        case 0x5E:
        case 0x61:
        case 0x64:
        case 0x67:
            switch (Fighter_GetAttackNum(fighter)) {
                case 0x16:
                case 0x17:
                case 0x18:
                case 0x19:
                case 0x1A:
                    if (Fighter_IsBit(fighter, 4, 2) && Fighter_GetOtherState(fighter) == 0x9A) {
                        if (FighterPad_IsPressed(fighter, 3)) {
                            Fighter_AskState(fighter, 0xE);
                        }
                        if (rate > 0.55f && rate < 0.8f && Fighter_GetNextState(fighter) == 0xE) {
                            Fighter_AskBlend(fighter, 0.15f);
                            return Fighter_GetNextState(fighter);
                        }
                    }
                    break;
                case 0x1B:
                case 0x1C:
                case 0x1D:
                case 0x1E:
                case 0x1F:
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
                        if (rate > 0.55f && rate < 0.8f) {
                            switch (Fighter_GetNextState(fighter)) {
                                case 0x10:
                                case 0x70:
                                case 0x8D:
                                    Fighter_AskBlend(fighter, 0.15f);
                                    return Fighter_GetNextState(fighter);
                            }
                        }
                    }
                    break;
            }
            Fighter_AskState(fighter, Fighter_GetAttackWish(fighter, 3));
            if (Fighter_IsBit(fighter, 2, 1)) {
                Fighter_AskBlend(fighter, 0.15f);
                switch (Fighter_GetNextState(fighter)) {
                    case 0x49:
                    case 0x4A:
                    case 0x4B:
                    case 0x4C:
                    case 0x4D:
                    case 0x4E:
                    case 0x4F:
                        Fighter_AskBlend(fighter, 0.1f);
                        return Fighter_GetNextState(fighter);
                }
                return Fighter_GetNextWish(fighter);
            }
            break;
    }
    return STATE_NONE;
}

/* States 0x4A to 0x4F end: counts what follows. */
void FighterSmash_End(Fighter *fighter, s32 next) {
    switch (next) {
        case 0x10:
            fighter->longDashNum++;
            Fighter_NoteLesson(fighter, 0x2000);
            break;
        case 0x70:
            fighter->vanishNum++;
            break;
    }
}
