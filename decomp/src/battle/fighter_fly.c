
#include "common.h"
#include "battle/battle_work.h"
#include "battle/chara.h"
#include "battle/fighter.h"
#include "sys/vu0.h"

/* How a fighter flies and falls: the borders of the stage, the other fighter; and access to its state. */

#define PI 3.1415926f
#define FAR_AWAY 1000000.0f
#define BOX_HALF 185.0f /* the small stage (guess) */
#define STATE_NONE -1
#define STATE_HISTORY 256
#define STEP_TO(value, target, step)     \
    if (value + step < target) {         \
        value += step;                   \
    } else if (target < value - step) {  \
        value -= step;                   \
    } else {                             \
        value = target;                  \
    }

extern VuVec gVecZeroPoint; /* 0, 0, 0, 1 */

f32 Side_GetHeight(s32 side); /* the height of the fighter */
f32 Side_GetRadius(s32 side); /* guess: radius of the fighter */
void Fighter_GetOldPos(Fighter *fighter, f32 *out, s32 step);
void Fighter_GetOldWay(Fighter *fighter, f32 *way, s32 from, s32 to);
void Fighter_GetOtherOldPos(Fighter *fighter, f32 *pos, s32 step); /* where the other fighter was */
f32 Fighter_GetOtherFlatDist(Fighter *fighter); /* the same without the height */
f32 Fighter_GetOtherRadius(Fighter *fighter); /* guess: radius of the other fighter */
f32 Fighter_GetOtherHeight(Fighter *fighter); /* size of the other fighter */
f32 Angle_Wrap(f32 angle); /* brings it between -pi and pi */
s32 Fighter_IsDown(Fighter *fighter); /* no health left */
s32 Fighter_CanAct(Fighter *fighter);
s32 Fight_IsRingStage(void); /* the fight is on stage 4 */
f32 Stage_GetInnerRadius(void); /* radius of the stage */
f32 Stage_GetTop(void); /* its highest place */
f32 Stage_GetBottom(void); /* its lowest */
f32 Vec_Length(f32 *v); /* length */

/* Keeps the fighter inside the stage, and notes which borders it touches. */
void Fighter_KeepBodyInStage(Fighter *fighter) {
    f32 x = Fighter_GetBody(fighter)->pos[0];
    f32 z = Fighter_GetBody(fighter)->pos[2];
    f32 rate = sqrtf(x * x + z * z);
    f32 most = Stage_GetInnerRadius() - fighter->chara->body.sphere->radius;
    f32 y;

    if (most < rate) {
        rate = most / rate;
        Fighter_GetBody(fighter)->pos[0] *= rate;
        Fighter_GetBody(fighter)->pos[2] *= rate;
        Fighter_SetBit(fighter, 0, 8, 1);
    } else {
        Fighter_SetBit(fighter, 0, 8, 0);
    }
    if (!Fighter_IsBit(fighter, 1, 0x100000)) {
        y = Stage_GetTop() + Side_GetHeight(fighter->side) * 0.5f;
        if (Fighter_GetBody(fighter)->pos[1] < y) {
            Fighter_GetBody(fighter)->pos[1] = y;
            Fighter_SetBit(fighter, 0, 0x10, 1);
        } else {
            Fighter_SetBit(fighter, 0, 0x10, 0);
        }
    }
    if (!Fighter_IsDown(fighter)) {
        y = Stage_GetBottom() + Side_GetHeight(fighter->side) * 0.5f;
        if (y < Fighter_GetBody(fighter)->pos[1]) {
            Fighter_GetBody(fighter)->pos[1] = y;
            Fighter_SetBit(fighter, 0, 0x20, 1);
        } else {
            Fighter_SetBit(fighter, 0, 0x20, 0);
        }
    }
    Fighter_SetBit(fighter, 0, 0x40, 0);
    if (Fight_IsRingStage()) {
        if (Fighter_CanAct(fighter) && !Fighter_IsBit(fighter, 1, 0x2000000) && !Fighter_IsBit(fighter, 0, 0x8000)) {
            f32 top = -10.0f;

            if (top < Fighter_GetBody(fighter)->pos[1]) {
                Fighter_GetBody(fighter)->pos[1] = top;
                Fighter_SetBit(fighter, 0, 0x40, 1);
            }
        }
        if (Fighter_IsBit(fighter, 0, 0x200000)) {
            f32 half = BOX_HALF;

            if (Fighter_GetBody(fighter)->pos[0] < -half) {
                Fighter_GetBody(fighter)->pos[0] = -half;
            }
            if (Fighter_GetBody(fighter)->pos[2] < -half) {
                Fighter_GetBody(fighter)->pos[2] = -half;
            }
            if (Fighter_GetBody(fighter)->pos[0] > half) {
                Fighter_GetBody(fighter)->pos[0] = half;
            }
            if (Fighter_GetBody(fighter)->pos[2] > half) {
                Fighter_GetBody(fighter)->pos[2] = half;
            }
        }
    }
}

/* Pushes the fighter back out of the other one. Returns whether they touch. */
s32 Fighter_PushApart(Fighter *fighter) {
    VuVec near;
    VuVec rel;
    VuVec dir;
    VuVec plane;
    VuVec oldPos;
    VuVec otherPos;
    f32 size[2];
    s32 isFlat;
    f32 len;
    f32 rate;

    Fighter_SetBit(fighter, 4, 0x80, 0);
    Fighter_SetBit(fighter, 4, 0x100, 0);
    if (Fighter_IsBit(fighter, 3, 0x800)) {
        return 0;
    }
    if (Fighter_IsBit(fighter, 10, 8)) {
        return 0;
    }
    isFlat = !Fighter_IsBit(fighter, 0, 1);
    if (Fighter_IsBit(fighter, 1, 0x40)) {
        isFlat = 1;
    }
    if (Fighter_IsBit(fighter, 10, 4)) {
        isFlat = 1;
    }
    Fighter_GetOldPos(fighter, oldPos, 0);
    Fighter_GetOtherOldPos(fighter, otherPos, 0);
    sceVu0SubVector(rel, otherPos, oldPos);
    if (isFlat) {
        size[0] = Side_GetHeight(fighter->side);
        size[1] = Fighter_GetOtherHeight(fighter);
        if (rel[1] < -size[0] || size[1] < rel[1]) {
            return 0;
        }
    }
    sceVu0CopyVector(dir, rel);
    dir[1] = 0.0f;
    len = dir[0] * dir[0] + dir[2] * dir[2];
    if (len < 0.0001f) {
        return 0;
    }
    len = sqrtf(len);
    {
        f32 scale = 1.0f / len;

        dir[0] *= scale;
        dir[2] *= scale;
    }
    {
        VuVec move;
        VuVec from;
        VuVec to;

        Fighter_GetOtherOldPos(fighter, from, 0);
        Fighter_GetOtherOldPos(fighter, to, 1);
        sceVu0SubVector(move, to, from);
        move[1] = 0.0f;
        if (sceVu0InnerProduct(move, dir) < 0.0f) {
            sceVu0CopyVector(near, from);
        } else {
            sceVu0CopyVector(near, to);
        }
    }
    plane[0] = -dir[0];
    plane[1] = 0.0f;
    plane[2] = -dir[2];
    plane[3] = -sceVu0InnerProduct(plane, near);
    plane[3] -= Side_GetRadius(fighter->side);
    plane[3] -= Fighter_GetOtherRadius(fighter);
    {
        VuVec way;
        VuVec otherWay;
        VuVec pos;
        VuVec push;
        f32 depth;
        f32 sum;

        Fighter_GetOldWay(fighter, way, 0, 1);
        Fighter_GetOtherOldPos(fighter, pos, 1);
        sceVu0SubVector(otherWay, pos, near);
        way[1] = 0.0f;
        otherWay[1] = 0.0f;
        size[0] = sceVu0InnerProduct(dir, way);
        size[1] = -sceVu0InnerProduct(dir, otherWay);
        if (size[0] < 0.0f) {
            size[0] = 0.0f;
        }
        if (size[1] < 0.0f) {
            size[1] = 0.0f;
        }
        sum = size[0] + size[1];
        if (sum < 0.001f) {
            rate = 0.5f;
        } else {
            rate = size[0] / sum;
        }
        depth = (sceVu0InnerProduct(Fighter_GetBody(fighter)->pos, plane) + plane[3] + size[0]) * rate - size[0];
        if (depth < 0.0f) {
            sceVu0ScaleVector(push, dir, depth);
            sceVu0AddVector(Fighter_GetBody(fighter)->pos, Fighter_GetBody(fighter)->pos, push);
            Fighter_SetBit(fighter, 4, 0x80, 1);
            if (isFlat) {
                Fighter_SetBit(fighter, 4, 0x100, 1);
            }
            return 1;
        }
    }
    return 0;
}

/* Moves the fighter by what pushes it, which grows weaker. */
void Fighter_ApplyPush(Fighter *fighter) {
    FighterBody *body = Fighter_GetBody(fighter);
    f32 *push = body->push;
    f32 len;

    sceVu0AddVector(body->pos, body->pos, push);
    body->pos[3] = 1.0f;
    len = Vec_Length(push);
    if (len < 0.6172839f) {
        sceVu0CopyVector(push, gVecZeroPoint);
    } else {
        sceVu0ScaleVector(push, push, (len - 0.6172839f) / len);
    }
}

/* Leans the fighter as the stick is held, by at most `step`. */
void Fighter_AimByStick(Fighter *fighter, f32 step, f32 scale) {
    f32 x = -fighter->unk0[1] * scale;
    f32 z = fighter->unk0[0] * scale;

    STEP_TO(fighter->unkA30[1][1], x, step);
    STEP_TO(fighter->unkA30[1][2], z, step);
}

/* Turns a fighter that flies against the border along it. */
void Fighter_SlideAlongBorder(Fighter *fighter, u8 isBack) {
    FighterBody *body = Fighter_GetBody(fighter);
    f32 angle;

    if (Fighter_IsBit(fighter, 0, 8)) {
        if (body->pos[0] * body->step[0] + body->pos[2] * body->step[2] > 0.0f) {
            if (body->pos[0] * body->step[2] - body->pos[2] * body->step[0] > 0.0f) {
                angle = atan2f(body->pos[2], -body->pos[0]);
            } else {
                angle = atan2f(-body->pos[2], body->pos[0]);
            }
            if (isBack) {
                body->yaw = Angle_Wrap(angle + PI);
            } else {
                body->yaw = angle;
            }
        }
    }
    if (Fighter_IsBit(fighter, 0, 0x10)) {
        body->pitch = 0.0f;
    }
    if (Fighter_IsBit(fighter, 0, 0x20)) {
        body->pitch = 0.0f;
    }
}

/* The height above the ground. */
f32 Fighter_GetGroundDist(Fighter *fighter) {
    f32 ground = fighter->chara->contact.ground.y;

    return ground - Fighter_GetBody(fighter)->pos[1];
}

/* How many pictures it falls until it is on the ground. */
f32 Fighter_GetLandTime(Fighter *fighter) {
    f32 speed;
    f32 height;

    if (Fighter_IsBit(fighter, 0, 4)) {
        return 0.0f;
    }
    speed = Fighter_GetBody(fighter)->move[1];
    if (speed < 0.001f) {
        return FAR_AWAY;
    }
    height = Fighter_GetGroundDist(fighter);
    if (height < 0.0f) {
        return 0.0f;
    }
    return height / speed;
}

/* Which part of `most` it takes, so that it goes no further than `way`. */
static __inline__ f32 Fighter_LimitWay(f32 most, f32 way) {
    f32 rate = 1.0f;

    if (way < most && most > 0.01f) {
        rate = way / most;
    }
    return rate;
}

/* A speed towards the other fighter that does not go past it (guess). */
f32 Fighter_LimitSpeedToOther(Fighter *fighter, f32 speed, f32 scale, f32 time) {
    if (Fighter_IsBit(fighter, 0, 1)) {
        return speed * Fighter_LimitWay(speed * time, scale * Fighter_GetOtherFlatDist(fighter));
    }
    return speed;
}

/* The number of the state. */
s32 Fighter_GetState(Fighter *fighter) {
    return fighter->state;
}

/* The state before this one. */
s32 Fighter_GetOldState(Fighter *fighter) {
    s32 idx = fighter->oldStateNum - 1;

    if (idx < 0) {
        idx = STATE_HISTORY - 1;
    }
    return fighter->oldState[idx];
}

/* The state that is asked for, or -1. */
s32 Fighter_GetNextState(Fighter *fighter) {
    if (fighter->subState != STATE_NONE) {
        return fighter->subState;
    }
    return fighter->nextState;
}

/* Asks for a state. */
void Fighter_AskState(Fighter *fighter, s32 state) {
    if (state != STATE_NONE) {
        fighter->nextState = state;
    }
}

/* Takes two states out of one number. */
void FighterState_Split(u32 both, s32 *first, s32 *second) {
    *first = both & 0xFFFF;
    *second = both >> 16;
    if (*second == 0) {
        *second = STATE_NONE;
    }
}

/* The reverse. */
s32 FighterState_Join(s32 first, s32 second) {
    if (first == STATE_NONE && second == STATE_NONE) {
        return STATE_NONE;
    }
    if (first == second) {
        return second;
    }
    if (first == STATE_NONE) {
        return second;
    }
    if (second == STATE_NONE) {
        return first;
    }
    return (first & 0xFFFF) | (second << 16);
}

/* Which kind of state it is. */
s32 FighterState_GetKind(s32 state) {
    s32 kind = 0;

    if (state >= 6 && state < 0x1B) {
        kind = 1;
    }
    if (state >= 0x15 && state < 0x1B) {
        kind |= 0x800;
    }
    if (state >= 0x49 && state < 0x5B) {
        kind |= 2;
    }
    if (state >= 0xAC && state < 0xAF) {
        kind |= 8;
    }
    if (state >= 0x8E && state < 0xAA) {
        kind |= 4;
    }
    return kind;
}
