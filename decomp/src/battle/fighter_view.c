#include "common.h"
#include "battle/battle_work.h"
#include "battle/chara.h"
#include "battle/fighter.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/* The camera behind a fighter. */

#define PI 3.1415926f
#define HALF_PI 1.5707963f
#define OTHER_SIDE 0x40000000 /* in the number of a node: of the other fighter */

#define VIEW_FLAG_1 0x1
#define VIEW_FLAG_4 0x4
#define VIEW_FLAG_8 0x8
#define VIEW_FLAG_20 0x20
#define VIEW_FLAG_80 0x80   /* stays at the end of the flight (guess) */
#define VIEW_FLAG_TURN 0x100 /* turns back to the direction of the camera afterwards (guess) */

#define BATTLE_FLAGS_NO_TIME 0x3800 /* the clock of the fight stands still (guess) */

/* The camera's part of Fighter, at 0x150. */
typedef struct {
    f32 yaw;
    f32 yawStep;
    f32 swing;    /* how far it stands beside the fighter, as an angle */
    f32 swingMax;
    f32 dist;     /* added to the distance, 0 to -0.5 */
    f32 distStep; /* 0x14 */
    f32 yawRest;  /* still to be turned */
    f32 phase;    /* of its up and down */
    f32 turn;     /* 0x20 */
    u8 unk24[0xC];
    VuVec pos; /* 0x30 */
    VuVec eye;
    VuVec angle;
    VuVec target;
    VuVec center; /* 0x70: of the body */
    f32 shake[8]; /* up to four shakes: time left, strength */
    f32 rate;     /* 0xA0 */
    f32 freeRate;
    u8 isBlocked;
    f32 unkAC;
    u8 unkB0[4];
    s32 kind; /* 0xB4: which of the three distances */
    u8 canShake;
    u8 unkB9[7];
    VuVec from; /* 0xC0: the flight around parts of the fighters; each value with its way */
    VuVec fromWay;
    VuVec look;
    VuVec lookWay;
    VuVec aim; /* 0x100 */
    VuVec aimWay;
    f32 flyYaw; /* 0x120 */
    f32 flyYawWay;
    f32 flyPitch;
    f32 flyPitchWay;
    f32 flyDist;
    f32 flyDistWay;
    s32 fromNode; /* 0x138 */
    s32 fromNodeEnd;
    s32 aimNode;
    s32 aimNodeEnd;
    s32 time; /* 0x148 */
    s32 timeMax;
    s32 flags;
} FighterView; /* 0x160 */

#define VIEW(fighter) ((FighterView *)&(fighter)->unk150)

/* What one half of the screen shows. */
typedef struct {
    u8 unk0[0x2C0];
    u8 unk2C0;
    f32 unk2C4;
    u8 unk2C8[0x38];
} BattleView; /* 0x300 */

/* A flight of the camera in the file of a character; angles in degrees. */
typedef struct {
    u8 fromNode[2]; /* at the start and at the end */
    u8 aimNode[2];
    f32 yaw[2]; /* at the start, and the way to the end */
    f32 pitch[2];
    f32 dist[2]; /* 0x14: in sizes of the fighter */
    f32 time;    /* in seconds */
    u16 viewFlags;
    u16 flags;
} FlightDef; /* 0x24 */

typedef struct {
    FlightDef flight[1];
} FlightFile;

#define FLIGHT_FROM_FIXED 0x1 /* does not follow the node */
#define FLIGHT_FROM_OTHER 0x2 /* nodes of the other fighter */
#define FLIGHT_AIM_FIXED 0x4
#define FLIGHT_AIM_OTHER 0x8
#define FLIGHT_END_FIXED 0x10
#define FLIGHT_END_OTHER 0x20

/* Another view of Chara. */
typedef struct {
    u8 unk0[8];
    s32 unk8;
    u8 unkC[0x97C];
    FlightFile *flights; /* 0x988 */
} CharaFlights;

extern BattleView *gBattleView;
extern VuVec gVecZeroPoint; /* 0, 0, 0, 1 */

void FighterView_EndFlight(Fighter *fighter);
s32 FighterPad_IsPressed(Fighter *fighter, s32 button);
s32 FighterPad_IsHeld(Fighter *fighter, s32 button);
f32 FighterPad_GetRightX(Fighter *fighter);
f32 FighterPad_GetRightY(Fighter *fighter);
f32 FighterPad_GetMoveX(Fighter *fighter);
f32 Side_GetHeight(s32 side);
void Side_GetNodePos(s32 side, f32 *pos, s32 node);
void Fighter_GetOtherPos(Fighter *fighter, f32 *pos); /* of the other fighter */
void Fighter_GetWayToOther(Fighter *fighter, f32 *way);
f32 Fighter_GetOtherDist(Fighter *fighter); /* how far away the other one is */
f32 Fighter_GetMidHeightDiff(Fighter *fighter);
f32 Angle_Wrap(f32 angle); /* brings it between -pi and pi */
s32 Fighter_IsBitNew(Fighter *fighter, s32 word, s32 bit);
f32 Stage_GetBottom(void); /* the lowest place of the stage */
f32 Vec_Length(f32 *v); /* length */
void Vec_TurnX(f32 *out, f32 *in, f32 angle); /* turns it up or down (guess) */
void Vec_TurnY(f32 *out, f32 *in, f32 angle); /* turns it sideways (guess) */
f32 tanf(f32 x); /* tangent (guess) */
f32 asinf(f32 x); /* arc sine */
void Fighter_GetOtherAngles(Fighter *fighter, f32 *angle); /* of the other fighter */
f32 Fighter_GetOtherHeight(Fighter *fighter);              /* size of the other fighter */
void Fighter_GetOtherNodePos(Fighter *fighter, f32 *pos, s32 node); /* of the other fighter */
void Angle_Wrap3(f32 *out, f32 *in); /* the same for three angles */
s32 Fighter_WasBit(Fighter *fighter, s32 word, s32 bit); /* set now and in the last picture */
void CamAnim_Stop(void);
void CamAnim_PlayFusionHere(s32 side);
void CamAnim_PlayFusionThere(s32 side);
void CamAnim_PlayFusionEnd(s32 side);
void CamShake_Add(f32 *shake, f32 power, f32 time);
void CamShake_Step(f32 *shake);
void CamShake_GetOffset(f32 *shake, f32 *pos, f32 *angle);
s32 Camera_TraceStage(f32 *eye, f32 *pos, f32 *target, f32 *arg3, f32 *arg4);
f32 Stage_GetRadius(void); /* radius of the stage (guess) */
f32 fabsf(f32 x); /* built in */

/* From -1 to 1, slower to both ends. */
#define EASE_SIGNED(x) x = -x * fabsf(x) + x * 2.0f

/* The same from 0 to 1. */
#define EASE(x) \
    x = x * 2.0f - 1.0f; \
    EASE_SIGNED(x); \
    x = x * 0.5f + 0.5f

/* Where a value lies between two others. */
#define GET_RATE(out, x, min, max) \
    if (x < min) { \
        out = 0.0f; \
    } else if (x < max) { \
        out = (x - min) / (max - min); \
    } else { \
        out = 1.0f; \
    }

/* The same, falling from 1 to 0. */
static inline f32 GetFall(f32 x, f32 min, f32 max) {
    if (x < min) {
        return 1.0f;
    } else if (x < max) {
        return 1.0f - (x - min) / (max - min);
    }
    return 0.0f;
}

/* The way from the fighter to the camera, before it is turned. */
void FighterView_GetWay(Fighter *fighter, f32 *way, s32 kind) {
    f32 dist = Side_GetHeight(fighter->side) * 0.5f + 1.0f;

    if (dist < 10.0f) {
        dist = 10.0f;
    }
    switch (kind) {
    case 0:
        way[0] = 0.0f;
        way[1] = -dist * 1.5f;
        way[2] = -dist * 2.8f;
        break;
    case 1:
        way[0] = 0.0f;
        way[1] = -dist * 2.0f;
        way[2] = -dist * 3.3f;
        break;
    case 2:
        way[0] = 0.0f;
        way[1] = -dist * 1.2f;
        way[2] = -dist * 2.4f;
        break;
    }
    if (gBattle->flags & BATTLE_FLAG_SPLIT) {
        way[0] *= 1.1f;
        way[1] *= 1.1f;
        way[2] *= 1.1f;
    }
}

/* How far it looks down. */
f32 FighterView_GetPitch(Fighter *fighter, s32 kind) {
    f32 size = Side_GetHeight(fighter->side);
    f32 pitch = 0.0f;

    switch (kind) {
    case 0:
        pitch = size * -0.001f + -0.06f;
        break;
    case 1:
        pitch = size * -0.001f + -0.1f;
        break;
    case 2:
        pitch = size * -0.001f + -0.05f;
        break;
    }
    return pitch;
}

/* The part of its way that the camera goes in one picture. */
f32 FighterView_GetRate(Fighter *fighter, f32 *from, f32 *to) {
    VuVec way;
    f32 rate = 1.0f;

    if (!(gBattle->flags & BATTLE_FLAGS_NO_TIME)) {
        sceVu0SubVector(way, to, from);
        rate = Vec_Length(way) / Side_GetHeight(fighter->side) * 0.2f + 0.2f;
        if (rate > 1.0f) {
            rate = 1.0f;
        }
    }
    return rate;
}

/* The same, changed slowly. */
f32 FighterView_StepRate(Fighter *fighter, f32 *from, f32 *to) {
    FighterView *view = VIEW(fighter);
    f32 rate;

    if (gBattle->flags & BATTLE_FLAGS_NO_TIME) {
        return 1.0f;
    }
    rate = FighterView_GetRate(fighter, from, to);
    if (view->rate < rate) {
        view->rate += 0.4f / 30.0f;
        if (view->rate > rate) {
            view->rate = rate;
        }
    }
    if (view->rate > rate) {
        view->rate -= 0.4f / 30.0f;
        if (view->rate < rate) {
            view->rate = rate;
        }
    }
    if (Fighter_IsBit(fighter, 14, 0x400)) {
        view->rate = 0.3f;
    }
    if (Fighter_IsBit(fighter, 14, 0x200)) {
        view->rate = 0.25f;
    }
    if (Fighter_IsBit(fighter, 14, 0x400)) {
        view->rate = 0.2f;
    }
    return view->rate;
}

/* The camera's slow up and down; without bit 1 of the fighter's first word it runs out. */
f32 FighterView_UpdateHeight(Fighter *fighter) {
    FighterView *view = VIEW(fighter);

    if (gBattle->flags & BATTLE_FLAGS_NO_TIME) {
        return 0.0f;
    }
    if (!fighter->unk208) {
        return 0.0f;
    }
    if (Fighter_IsBit(fighter, 0, 2)) {
        view->phase = Angle_Wrap(view->phase + 0.0418879f);
    } else {
        if (view->phase > HALF_PI) {
            view->phase = PI - view->phase;
        }
        if (view->phase < -HALF_PI) {
            view->phase = -PI - view->phase;
        }
        if (view->phase > 0.0f) {
            view->phase -= 0.10471975f;
            if (view->phase < 0.0f) {
                view->phase = 0.0f;
            }
        }
        if (view->phase < 0.0f) {
            view->phase += 0.10471975f;
            if (view->phase > 0.0f) {
                view->phase = 0.0f;
            }
        }
    }
    return sinf(view->phase) * 1.5f;
}

/* The camera's flight around parts of the fighters: gives its place, its angles and the point it looks at. */
void FighterView_StepFlight(Fighter *fighter, f32 *pos, f32 *angle, f32 *target) {
    FighterView *view = VIEW(fighter);
    VuVec aim;
    VuVec dir;
    f32 rate = 0.0f;
    f32 yaw;
    f32 pitch;
    f32 dist;
    f32 len;
    s32 isSet = 0;
    s32 isOther = 0;
    s32 side;

    if (view->timeMax > 0) {
        rate = 1.0f - (f32)view->time / view->timeMax;
    }
    if (view->fromNode >= 0) {
        if (view->fromNode & OTHER_SIDE) {
            side = Fighter_GetOtherSide(fighter);
            isOther = 1;
        } else {
            side = fighter->side;
        }
        Side_GetNodePos(side, view->from, view->fromNode & ~OTHER_SIDE);
        isSet = 1;
    }
    if (view->fromNodeEnd >= 0) {
        if (view->fromNode == view->fromNodeEnd) {
            sceVu0CopyVector(view->fromWay, gVecZeroPoint);
        } else {
            VuVec end;

            if (view->fromNodeEnd & OTHER_SIDE) {
                isOther = 1;
                side = Fighter_GetOtherSide(fighter);
            } else {
                side = fighter->side;
            }
            Side_GetNodePos(side, end, view->fromNodeEnd & ~OTHER_SIDE);
            sceVu0SubVector(view->fromWay, end, view->from);
        }
        isSet = 1;
    }
    if (view->aimNode >= 0) {
        if (view->aimNode & OTHER_SIDE) {
            side = Fighter_GetOtherSide(fighter);
        } else {
            side = fighter->side;
        }
        Side_GetNodePos(side, view->aim, view->aimNode & ~OTHER_SIDE);
    }
    if (view->aimNodeEnd >= 0) {
        if (view->aimNode == view->aimNodeEnd) {
            sceVu0CopyVector(view->fromWay, gVecZeroPoint);
        } else {
            VuVec end;

            if (view->aimNodeEnd & OTHER_SIDE) {
                side = Fighter_GetOtherSide(fighter);
            } else {
                side = fighter->side;
            }
            Side_GetNodePos(side, end, view->aimNodeEnd & ~OTHER_SIDE);
            sceVu0SubVector(view->aimWay, end, view->aim);
        }
    }
    if (isSet) {
        if (isOther) {
            sceVu0CopyVector(view->look, Fighter_Get(Fighter_GetOtherSide(fighter))->chara->body.sphere->pos);
        } else {
            sceVu0CopyVector(view->look, fighter->chara->body.sphere->pos);
        }
        sceVu0CopyVector(view->lookWay, gVecZeroPoint);
    }
    sceVu0ScaleVector(pos, view->fromWay, rate);
    sceVu0AddVector(pos, pos, view->from);
    sceVu0ScaleVector(target, view->lookWay, rate);
    sceVu0AddVector(target, target, view->look);
    sceVu0ScaleVector(aim, view->aimWay, rate);
    sceVu0AddVector(aim, aim, view->aim);
    yaw = view->flyYaw + view->flyYawWay * rate;
    pitch = -(view->flyPitch + view->flyPitchWay * rate);
    dist = view->flyDist + view->flyDistWay * rate;
    dir[0] = cosf(pitch) * sinf(yaw);
    dir[1] = sinf(pitch);
    dir[2] = cosf(pitch) * cosf(yaw);
    sceVu0ScaleVector(dir, dir, dist);
    sceVu0SubVector(pos, pos, dir);
    angle[0] = angle[1] = angle[2] = angle[3] = 0.0f;
    sceVu0SubVector(dir, aim, pos);
    len = Vec_Length(dir);
    if (len > 0.001f) {
        sceVu0ScaleVector(dir, dir, 1.0f / len);
        if (dir[0] > 1.0f) {
            dir[0] = 1.0f;
        }
        if (dir[0] < -1.0f) {
            dir[0] = -1.0f;
        }
        if (dir[1] > 1.0f) {
            dir[1] = 1.0f;
        }
        if (dir[1] < -1.0f) {
            dir[1] = -1.0f;
        }
        if (dir[2] > 1.0f) {
            dir[2] = 1.0f;
        }
        if (dir[2] < -1.0f) {
            dir[2] = -1.0f;
        }
        angle[0] = asinf(-dir[1]);
        angle[1] = atan2f(dir[0], dir[2]);
    }
    if (view->flags & 2) {
        Fighter_SetBit(fighter, 14, 0x40, 1);
    }
    if (view->flags & 0x10) {
        Fighter_SetBit(fighter, 14, 0x400, 1);
    }
    if (view->flags & 0x40) {
        Fighter_SetBit(fighter, 14, 0x800, 1);
    }
    if (view->time > 0) {
        view->time--;
        if (view->time == 0 && !(view->flags & 0x80)) {
            if (view->flags & 4) {
                Fighter_SetBit(fighter, 14, 0x80, 1);
            }
            FighterView_EndFlight(fighter);
        }
    }
    Fighter_SetBit(fighter, 14, 0x2000, 1);
}

/* The camera without regard to the other fighter. */
void FighterView_GetAlone(Fighter *fighter, f32 *pos, f32 *angle, f32 *target) {
    FighterView *view = VIEW(fighter);
    VuVec center;
    VuVec way;
    VuVec head;
    f32 size = Side_GetHeight(fighter->side);
    f32 low;
    f32 pitch;
    f32 yaw;
    f32 scale;

    sceVu0CopyVector(center, Fighter_GetBody(fighter)->pos);
    low = Stage_GetBottom() + Side_GetHeight(fighter->side) * 0.5f;
    if (center[1] > low) {
        center[1] = low;
    }
    head[0] = 0.0f;
    head[1] = -(size * 0.7f);
    head[2] = 0.0f;
    head[3] = 1.0f;
    FighterView_GetWay(fighter, way, view->kind);
    pitch = FighterView_GetPitch(fighter, view->kind);
    yaw = view->yaw;
    scale = view->dist + 1.0f;
    pos[0] = center[0] + sinf(yaw) * (way[2] - head[2]) * scale + head[2];
    pos[1] = center[1] + (way[1] - head[1]) * scale + head[1];
    pos[2] = center[2] + cosf(yaw) * (way[2] - head[2]) * scale + head[2];
    pos[3] = 1.0f;
    target[0] = head[0] + center[0];
    target[1] = head[1] + center[1];
    target[2] = head[2] + center[2];
    target[3] = 1.0f;
    angle[0] = pitch;
    angle[1] = yaw;
    angle[2] = 0.0f;
    angle[3] = 0.0f;
    pos[1] += FighterView_UpdateHeight(fighter);
}

/*
 * The camera that keeps both fighters in the picture.
 * `zoom` differs: the original multiplies by its 1.0, ours drops that; so do the numbers of some float registers.
 */
#ifdef NON_MATCHING
void FighterView_GetBoth(Fighter *fighter, f32 *pos, f32 *angle, f32 *target) {
    FighterView *view = VIEW(fighter);
    VuVec center;
    VuVec other;
    VuVec diff;
    VuVec dir;
    VuVec way;
    f32 size = Side_GetHeight(fighter->side);
    f32 low;
    f32 pitch;
    f32 yaw;
    f32 oldYaw;
    f32 rate;
    f32 up;
    f32 down;
    f32 turn;
    f32 max;
    f32 dist;
    f32 wayDist;
    f32 width;
    f32 half;
    f32 zoom;
    f32 side;
    f32 swing;

    sceVu0CopyVector(center, Fighter_GetBody(fighter)->pos);
    low = Stage_GetBottom() + Side_GetHeight(fighter->side) * 0.5f;
    if (center[1] > low) {
        center[1] = low;
    }
    Fighter_GetOtherPos(fighter, other);
    sceVu0SubVector(diff, other, center);
    diff[1] += Fighter_GetMidHeightDiff(fighter);
    sceVu0Normalize(dir, diff);
    target[0] = 0.0f;
    target[1] = -(size * 0.7f);
    target[2] = 0.0f;
    target[3] = 1.0f;
    if (target[1] > -10.0f) {
        target[1] = -10.0f;
    }
    FighterView_GetWay(fighter, way, view->kind);
    sceVu0SubVector(way, way, target);
    pitch = FighterView_GetPitch(fighter, view->kind);
    yaw = view->yaw;
    oldYaw = yaw;
    dist = Vec_Length(diff);
    GET_RATE(rate, dist, 0.0f, 100.0f)
    EASE(rate);
    rate = rate * 0.2f + 0.8f;
    sceVu0ScaleVector(way, way, rate);
    sceVu0ScaleVector(target, target, 1.0f - (1.0f - rate) * 0.5f);
    up = -asinf(dir[1]) / (PI * 0.35f);
    if (up > 1.0f) {
        up = 1.0f;
    }
    if (up < -1.0f) {
        up = -1.0f;
    }
    down = up;
    if (down < 0.0f) {
        down = 0.0f;
    }
    EASE(down);
    EASE_SIGNED(up);
    turn = up * (PI * 0.35f) * 0.4f;
    Vec_TurnX(way, way, turn);
    sceVu0ScaleVector(way, way, 1.0f - down * 0.3f);
    turn -= pitch * down;
    pitch += turn;
    max = view->swingMax;
    if (max <= 0.0f) {
        max = PI * 0.35f;
    }
    dist = sqrtf(diff[0] * diff[0] + diff[2] * diff[2]);
    wayDist = sqrtf(way[0] * way[0] + way[2] * way[2]);
    if (dist < 100.0f) {
        if (gBattle->flags & BATTLE_FLAG_SPLIT) {
            width = 256.0f;
        } else {
            width = 512.0f;
        }
    } else {
        if (gBattle->flags & BATTLE_FLAG_SPLIT) {
            width = 256.0f;
        } else {
            width = 512.0f;
        }
    }
    zoom = 1.0f;
    half = atanf(width * 0.5f / 433.0f);
    half *= 2.0f;
    half *= 0.7f;
    zoom = half * zoom;
    half = max - half;
    side = atanf(tanf(zoom) * (wayDist / dist));
    swing = view->swing / max;
    zoom += side * half / max;
    Vec_TurnY(way, way, zoom * swing);
    zoom += side * (max / HALF_PI);
    zoom *= 0.5f;
    zoom *= swing;
    view->turn = zoom;
    yaw = Angle_Wrap(yaw - zoom);
    target[0] += center[0];
    target[1] += center[1];
    target[2] += center[2];
    target[3] = 1.0f;
    {
        VuVec turned;

        turned[0] = -cosf(oldYaw) * way[0] + sinf(oldYaw) * way[2];
        turned[1] = way[1];
        turned[2] = sinf(oldYaw) * way[0] + cosf(oldYaw) * way[2];
        turned[3] = 1.0f;
        pos[0] = target[0] + turned[0];
        pos[1] = target[1] + turned[1];
        pos[2] = target[2] + turned[2];
        pos[3] = 1.0f;
    }
    angle[0] = pitch;
    angle[1] = yaw;
    angle[2] = 0.0f;
    angle[3] = 0.0f;
    pos[1] += FighterView_UpdateHeight(fighter);
}
#else
__asm__(".section .lit4\n"
        ".globl D_003857E8\nD_003857E8: .word 0x3F333333\n"
        ".globl D_003857EC\nD_003857EC: .word 0x3E4CCCCC\n"
        ".globl D_003857F0\nD_003857F0: .word 0x3F4CCCCC\n"
        ".globl D_003857F4\nD_003857F4: .word 0x3F8CBE4B\n"
        ".globl D_003857F8\nD_003857F8: .word 0x3ECCCCCC\n"
        ".globl D_003857FC\nD_003857FC: .word 0x3E999999\n"
        ".globl D_00385800\nD_00385800: .word 0x43D88000\n"
        ".globl D_00385804\nD_00385804: .word 0x3F333333\n"
        ".globl D_00385808\nD_00385808: .word 0x3FC90FDA\n"
        ".section .text");
INCLUDE_ASM("asm/nonmatchings/battle/fighter_view", FighterView_GetBoth);
#endif

/* Moves a place back that lies in front of the fighter, seen along the angles (guess). */
void FighterView_KeepBehind(Fighter *fighter, f32 *pos, f32 *angle) {
    VuVec plane;
    VuVec node;
    VuVec dir;
    f32 size;
    f32 dist;

    Side_GetNodePos(fighter->side, node, 0x30);
    size = Side_GetHeight(fighter->side) * 0.15f;
    dir[0] = sinf(angle[1]);
    dir[1] = 0.0f;
    dir[2] = cosf(angle[1]);
    dir[3] = 0.0f;
    plane[0] = dir[0];
    plane[1] = dir[1];
    plane[2] = dir[2];
    plane[3] = -sceVu0InnerProduct(dir, node);
    plane[3] = plane[3] + size * (cosf(angle[0]) + 1.0f) + 10.0f;
    dist = sceVu0InnerProduct(plane, pos) + plane[3];
    if (dist > 0.0f) {
        VuVec back;

        sceVu0ScaleVector(back, plane, dist);
        sceVu0SubVector(pos, pos, back);
        pos[3] = 1.0f;
    }
}

/* Turns the camera to the other fighter, the more the nearer that one is. */
void FighterView_TurnToOther(Fighter *fighter, f32 *angle) {
    FighterView *view = VIEW(fighter);
    VuVec eye;
    VuVec center;
    VuVec other;
    VuVec diff;
    f32 yaw;
    f32 rate;

    sceVu0CopyVector(eye, view->eye);
    sceVu0CopyVector(center, Fighter_GetBody(fighter)->pos);
    Fighter_GetOtherPos(fighter, other);
    sceVu0SubVector(diff, other, eye);
    yaw = atan2f(diff[0], diff[2]);
    rate = GetFall(Fighter_GetOtherDist(fighter), 50.0f, 1000.0f);
    EASE(rate);
    rate *= 1.0f - view->freeRate;
    if (rate > 0.0f) {
        angle[1] = Angle_Wrap(angle[1] + Angle_Wrap(yaw - angle[1]) * rate);
    }
}

/* The largest angle beside the fighter; it follows from the size of the body. */
f32 FighterView_GetSwingMax(Fighter *fighter) {
    return atanf(fighter->chara->body.radius);
}

/* Moves the camera's angles and distance. */
void FighterView_Steer(Fighter *fighter) {
    switch (Fighter_GetMotion(fighter)) {
    case 307:
    case 341:
    case 375:
        break;
    default:
        sceVu0CopyVector(VIEW(fighter)->center, fighter->chara->body.sphere->pos);
        break;
    }
    if (gBattle->flags & BATTLE_FLAGS_NO_TIME) {
        return;
    }
    if (Fighter_IsBit(fighter, 0, 1)) {
        VuVec way;
        f32 turn;

        Fighter_GetWayToOther(fighter, way);
        turn = Angle_Wrap(atan2f(way[0], way[2]) - VIEW(fighter)->yaw);
        if (!Fighter_IsBit(fighter, 14, 0x40)) {
            turn *= 0.25f;
        }
        VIEW(fighter)->yaw = Angle_Wrap(VIEW(fighter)->yaw + turn);
        VIEW(fighter)->yawStep = turn;
        if (Fighter_IsBit(fighter, 9, 0x1000)) {
            VIEW(fighter)->dist = 0.0f;
        } else {
            s32 isSteered = 0;
            f32 limit;
            f32 step;
            f32 dist;
            f32 max;

            limit = FighterView_GetSwingMax(fighter);
            if (limit < PI / 4.0f) {
                limit = PI / 4.0f;
            }
            if (Fighter_IsBitNew(fighter, 0, 1)) {
                if (VIEW(fighter)->swing > 0.0f) {
                    VIEW(fighter)->swing = limit;
                } else {
                    VIEW(fighter)->swing = -limit;
                }
            }
            if (FighterPad_IsHeld(fighter, 22)) {
                VIEW(fighter)->swing = -limit;
                isSteered = 1;
            }
            if (FighterPad_IsHeld(fighter, 23)) {
                VIEW(fighter)->swing = limit;
                isSteered = 1;
            }
            step = VIEW(fighter)->yawStep;
            if (step > HALF_PI) {
                step -= PI;
            }
            if (step < -HALF_PI) {
                step += PI;
            }
            if (gBattleView[fighter->viewIdx].unk2C0) {
                if (VIEW(fighter)->swing > 0.0f) {
                    if (step < 0.052359875f) {
                        step = 0.052359875f;
                    }
                } else {
                    if (step > -0.052359875f) {
                        step = -0.052359875f;
                    }
                }
                dist = Fighter_GetOtherDist(fighter);
                if (gBattleView[fighter->viewIdx].unk2C4 > 0.6f || dist > 40.0f) {
                    Fighter_SetBit(fighter, 9, 0x2000, 0);
                }
                if (!Fighter_IsBit(fighter, 9, 0x2000) && fabsf(VIEW(fighter)->swing + step) > limit &&
                    gBattleView[fighter->viewIdx].unk2C4 < 0.4f && dist < 40.0f) {
                    if (VIEW(fighter)->swing > 0.0f) {
                        VIEW(fighter)->swing = -limit;
                    } else {
                        VIEW(fighter)->swing = limit;
                    }
                    step = 0.0f;
                    Fighter_SetBit(fighter, 9, 0x2000, 1);
                }
            } else {
                Fighter_SetBit(fighter, 9, 0x2000, 0);
            }
            if (isSteered) {
                Fighter_SetBit(fighter, 9, 0x2000, 1);
            }
            if (Fighter_IsBit(fighter, 9, 0xE00)) {
                f32 pull = (limit - fabsf(VIEW(fighter)->swing)) * 0.5f;

                max = PI * 0.1f;
                if (Fighter_IsBit(fighter, 14, 0x40)) {
                    pull = limit * 2.0f;
                    max = pull;
                }
                if (Fighter_IsBit(fighter, 9, 0x200) && VIEW(fighter)->swing < 0.0f) {
                    pull = -pull;
                }
                if (Fighter_IsBit(fighter, 9, 0x400)) {
                    pull = -pull;
                }
                if (pull > max) {
                    pull = max;
                }
                if (pull < -max) {
                    pull = -max;
                }
                if (pull > 0.0f) {
                    if (step < pull) {
                        step = pull;
                    }
                } else {
                    if (step > pull) {
                        step = pull;
                    }
                }
            }
            VIEW(fighter)->swing += step;
            if (VIEW(fighter)->swing < -limit) {
                VIEW(fighter)->swing = -limit;
            }
            if (VIEW(fighter)->swing > limit) {
                VIEW(fighter)->swing = limit;
            }
            VIEW(fighter)->swingMax = limit;
            VIEW(fighter)->dist = 0.0f;
        }
        VIEW(fighter)->distStep = 0.0f;
        VIEW(fighter)->yawRest = 0.0f;
    } else {
        f32 zoom = 0.0f;
        f32 turn = 0.0f;

        if (Fighter_IsBit(fighter, 9, 0x80000)) {
            if (FighterPad_IsHeld(fighter, 22) || FighterPad_IsHeld(fighter, 23)) {
                turn = FighterPad_GetRightX(fighter) * 0.033333333f * 2.0f;
            } else if (FighterPad_IsHeld(fighter, 8)) {
                turn = FighterPad_GetMoveX(fighter) * 0.033333333f;
            }
            if (FighterPad_IsHeld(fighter, 20) || FighterPad_IsHeld(fighter, 21)) {
                zoom = FighterPad_GetRightY(fighter) * 0.033333333f;
            }
        }
        if (fabsf(VIEW(fighter)->yawStep) < fabsf(turn)) {
            VIEW(fighter)->yawStep += (turn - VIEW(fighter)->yawStep) * 0.2f;
        } else {
            VIEW(fighter)->yawStep += (turn - VIEW(fighter)->yawStep) * 0.5f;
        }
        VIEW(fighter)->yaw = Angle_Wrap(VIEW(fighter)->yaw + VIEW(fighter)->yawStep);
        if (VIEW(fighter)->yawRest > 0.33333333f) {
            VIEW(fighter)->yaw += 0.33333333f;
            VIEW(fighter)->yawRest -= 0.33333333f;
        } else if (VIEW(fighter)->yawRest < -0.33333333f) {
            VIEW(fighter)->yaw -= 0.33333333f;
            VIEW(fighter)->yawRest += 0.33333333f;
        } else {
            VIEW(fighter)->yaw += VIEW(fighter)->yawRest;
            VIEW(fighter)->yawRest = 0.0f;
        }
        VIEW(fighter)->distStep += (zoom - VIEW(fighter)->distStep) * 0.2f;
        VIEW(fighter)->dist += VIEW(fighter)->distStep;
        if (VIEW(fighter)->dist < -0.5f) {
            VIEW(fighter)->dist = -0.5f;
        }
        if (VIEW(fighter)->dist > 0.0f) {
            VIEW(fighter)->dist = 0.0f;
        }
    }
    if (FighterPad_IsPressed(fighter, 32)) {
        VIEW(fighter)->kind++;
        VIEW(fighter)->kind %= 3;
    }
}

/* Shakes the fighter's camera. */
void FighterView_Shake(Fighter *fighter, f32 power, f32 time) {
    if (VIEW(fighter)->canShake) {
        CamShake_Add(VIEW(fighter)->shake, power, time);
    }
}

/* Passes on what the fighter's bits ask of the screen. */
void FighterView_PlayAnims(Fighter *fighter) {
    if (Fighter_IsBit(fighter, 14, 1)) {
        CamAnim_Stop();
    }
    if (Fighter_IsBit(fighter, 14, 2)) {
        CamAnim_PlayFusionHere(fighter->side);
    }
    if (Fighter_IsBit(fighter, 14, 4)) {
        CamAnim_PlayFusionThere(fighter->side);
    }
    if (Fighter_IsBit(fighter, 14, 8)) {
        CamAnim_PlayFusionEnd(fighter->side);
    }
}

/* Moves the camera: where it should be, the shaking, the border of the stage, and a slow approach to that place. */
void FighterView_Update(Fighter *fighter) {
    FighterView *view = VIEW(fighter);
    VuVec pos;
    VuVec angle;
    VuVec target;
    VuVec shakePos;
    VuVec shakeAngle;
    s32 isBehind = 0;
    s32 isTurned = 0;
    s32 isSlow;
    s32 isHit;
    f32 max;
    f32 len;
    f32 rate;

    if (Fighter_IsBit(fighter, 14, 0x20)) {
        sceVu0CopyVector(pos, VIEW(fighter)->pos);
        sceVu0CopyVector(angle, VIEW(fighter)->angle);
        sceVu0CopyVector(target, VIEW(fighter)->target);
    } else if (view->time > 0 || (view->flags & VIEW_FLAG_80)) {
        FighterView_StepFlight(fighter, pos, angle, target);
    } else if (Fighter_IsBit(fighter, 0, 1)) {
        FighterView_GetBoth(fighter, pos, angle, target);
        isBehind = 1;
        isTurned = 1;
    } else {
        FighterView_GetAlone(fighter, pos, angle, target);
        isBehind = 1;
    }
    CamShake_GetOffset(view->shake, shakePos, shakeAngle);
    pos[0] += shakePos[0];
    pos[1] += shakePos[1];
    pos[2] += shakePos[2];
    CamShake_Step(view->shake);
    max = Stage_GetRadius();
    len = sqrtf(pos[0] * pos[0] + pos[2] * pos[2]);
    if (len > max) {
        f32 scale = max / len;

        pos[0] *= scale;
        pos[2] *= scale;
    }
    len = sqrtf(target[0] * target[0] + target[2] * target[2]);
    if (len > max) {
        f32 scale = max / len;

        target[0] *= scale;
        target[2] *= scale;
    }
    isSlow = !Fighter_IsBit(fighter, 14, 0x40);
    if (Fighter_WasBit(fighter, 14, 0x80)) {
        isSlow = 0;
    }
    rate = FighterView_StepRate(fighter, pos, target);
    if (isSlow) {
        VuVec way;

        way[0] = pos[0] - view->pos[0];
        way[1] = pos[1] - view->pos[1];
        way[2] = pos[2] - view->pos[2];
        sceVu0ScaleVector(way, way, rate);
        sceVu0AddVector(view->pos, view->pos, way);
    } else {
        sceVu0CopyVector(view->pos, pos);
        view->rate = FighterView_GetRate(fighter, pos, target);
    }
    sceVu0CopyVector(view->target, target);
    if (isBehind) {
        FighterView_KeepBehind(fighter, view->pos, angle);
    }
    isHit = Camera_TraceStage(view->eye, view->pos, view->target, &view->freeRate, &view->unkAC);
    view->isBlocked = isHit;
    if (isHit && isTurned) {
        FighterView_TurnToOther(fighter, angle);
    }
    if (isSlow) {
        VuVec turn;

        turn[0] = Angle_Wrap(angle[0] - view->angle[0]);
        turn[1] = Angle_Wrap(angle[1] - view->angle[1]);
        turn[2] = Angle_Wrap(angle[2] - view->angle[2]);
        sceVu0ScaleVector(turn, turn, rate);
        sceVu0AddVector(view->angle, view->angle, turn);
        Angle_Wrap3(view->angle, view->angle);
    } else {
        sceVu0CopyVector(view->angle, angle);
    }
    view->angle[0] += shakeAngle[0];
    view->angle[1] += shakeAngle[1];
    view->angle[2] += shakeAngle[2];
    view->pos[3] = 1.0f;
    view->eye[3] = 1.0f;
    view->angle[3] = 0.0f;
    view->target[3] = 1.0f;
}

/* Starts a flight: places, angles and distance at its start, each with the way to its end. */
void FighterView_StartFlight(Fighter *fighter, f32 *from, f32 *fromWay, f32 *look, f32 *lookWay, f32 *aim, f32 *aimWay,
                   s32 fromNode, s32 fromNodeEnd, s32 aimNode, s32 aimNodeEnd, f32 yaw, f32 yawWay, f32 pitch,
                   f32 pitchWay, f32 dist, f32 distWay, s32 time, s32 flags) {
    FighterView *view = VIEW(fighter);

    sceVu0CopyVector(VIEW(fighter)->from, from);
    sceVu0CopyVector(VIEW(fighter)->fromWay, fromWay);
    sceVu0CopyVector(VIEW(fighter)->look, look);
    sceVu0CopyVector(VIEW(fighter)->lookWay, lookWay);
    sceVu0CopyVector(VIEW(fighter)->aim, aim);
    sceVu0CopyVector(VIEW(fighter)->aimWay, aimWay);
    view->fromNode = fromNode;
    view->fromNodeEnd = fromNodeEnd;
    view->aimNode = aimNode;
    view->aimNodeEnd = aimNodeEnd;
    view->flyYaw = yaw;
    view->flyYawWay = yawWay;
    view->flyPitch = pitch;
    view->flyPitchWay = pitchWay;
    view->flyDist = dist;
    view->flyDistWay = distWay;
    view->time = time;
    view->timeMax = time;
    view->flags = flags;
    if (flags & VIEW_FLAG_1) {
        Fighter_SetBit(fighter, 14, 0x40, 1);
    }
    if (flags & VIEW_FLAG_8) {
        Fighter_SetBit(fighter, 14, 0x400, 1);
    }
}

/* Starts a flight from where the camera is now, also out of another flight. */
void FighterView_StartFlightFromHere(Fighter *fighter, f32 *fromWay, f32 *lookWay, f32 *aimWay, f32 yawWay, f32 pitchWay, f32 distWay,
                   s32 fromNodeEnd, s32 aimNodeEnd, s32 time, s32 flags) {
    FighterView *view = VIEW(fighter);
    VuVec from;
    VuVec look;
    VuVec aim;
    f32 yaw;
    f32 pitch;
    f32 dist;
    f32 rate = 0.0f;
    s32 fromNode;
    s32 aimNode;

    if (view->time > 0 || (view->flags & VIEW_FLAG_80)) {
        if (view->timeMax > 0) {
            rate = 1.0f - (f32)view->time / view->timeMax;
        }
        sceVu0ScaleVector(from, VIEW(fighter)->fromWay, rate);
        sceVu0AddVector(from, from, VIEW(fighter)->from);
        sceVu0ScaleVector(look, VIEW(fighter)->lookWay, rate);
        sceVu0AddVector(look, look, VIEW(fighter)->look);
        sceVu0ScaleVector(aim, VIEW(fighter)->aimWay, rate);
        sceVu0AddVector(aim, aim, VIEW(fighter)->aim);
        fromNode = view->fromNode;
        aimNode = view->aimNode;
        yaw = view->flyYaw + view->flyYawWay * rate;
        pitch = view->flyPitch + view->flyPitchWay * rate;
        dist = view->flyDist + view->flyDistWay * rate;
    } else {
        VuVec dir;

        fromNode = -1;
        aimNode = -1;
        pitch = view->angle[0];
        yaw = view->angle[1];
        sceVu0CopyVector(look, VIEW(fighter)->target);
        sceVu0SubVector(dir, VIEW(fighter)->target, VIEW(fighter)->pos);
        dist = Vec_Length(dir);
        dir[0] = cosf(-pitch) * sinf(yaw);
        dir[1] = sinf(-pitch);
        dir[2] = cosf(-pitch) * cosf(yaw);
        sceVu0ScaleVector(dir, dir, dist);
        sceVu0AddVector(from, VIEW(fighter)->pos, dir);
        sceVu0CopyVector(aim, from);
    }
    flags &= ~(VIEW_FLAG_1 | VIEW_FLAG_8);
    FighterView_StartFlight(fighter, from, fromWay, look, lookWay, aim, aimWay, fromNode, fromNodeEnd,
                  aimNode, aimNodeEnd, yaw, yawWay, pitch, pitchWay, dist, distWay, time, flags);
}

/* Starts a flight of the character's file. */
void FighterView_StartCharaFlight(Fighter *fighter, s32 idx) {
    FlightFile *file = ((CharaFlights *)fighter->chara)->flights;
    u16 flags = file->flight[idx].flags;
    VuVec from;
    VuVec fromWay;
    VuVec aim;
    VuVec aimWay;
    f32 yaw;
    f32 size;
    s32 fromNode;
    s32 fromNodeEnd;
    s32 aimNode;
    s32 aimNodeEnd;
    s32 time;
    s32 viewFlags;
    f32 yawWay;
    f32 pitch;
    f32 pitchWay;
    f32 dist;
    f32 distWay;

    if (flags & FLIGHT_FROM_OTHER) {
        VuVec angle;

        Fighter_GetOtherAngles(fighter, angle);
        yaw = angle[1];
        size = Fighter_GetOtherHeight(fighter);
        if (flags & FLIGHT_FROM_FIXED) {
            sceVu0CopyVector(from, gVecZeroPoint);
            sceVu0CopyVector(fromWay, gVecZeroPoint);
            fromNode = file->flight[idx].fromNode[0] | OTHER_SIDE;
            fromNodeEnd = file->flight[idx].fromNode[1] | OTHER_SIDE;
        } else {
            VuVec end;

            Fighter_GetOtherNodePos(fighter, from, file->flight[idx].fromNode[0]);
            Fighter_GetOtherNodePos(fighter, end, file->flight[idx].fromNode[1]);
            sceVu0SubVector(fromWay, end, from);
            fromNode = -1;
            fromNodeEnd = -1;
        }
    } else {
        yaw = Fighter_GetBody(fighter)->yaw;
        size = Side_GetHeight(fighter->side);
        if (flags & FLIGHT_FROM_FIXED) {
            sceVu0CopyVector(from, gVecZeroPoint);
            sceVu0CopyVector(fromWay, gVecZeroPoint);
            fromNode = file->flight[idx].fromNode[0];
            fromNodeEnd = file->flight[idx].fromNode[1];
        } else {
            VuVec end;

            Side_GetNodePos(fighter->side, from, file->flight[idx].fromNode[0]);
            Side_GetNodePos(fighter->side, end, file->flight[idx].fromNode[1]);
            sceVu0SubVector(fromWay, end, from);
            fromNode = -1;
            fromNodeEnd = -1;
        }
    }
    if (flags & FLIGHT_AIM_OTHER) {
        if (flags & FLIGHT_AIM_FIXED) {
            sceVu0CopyVector(aim, gVecZeroPoint);
            aimNode = file->flight[idx].aimNode[0] | OTHER_SIDE;
        } else {
            Fighter_GetOtherNodePos(fighter, aim, file->flight[idx].aimNode[0]);
            aimNode = -1;
        }
    } else {
        if (flags & FLIGHT_AIM_FIXED) {
            sceVu0CopyVector(aim, gVecZeroPoint);
            aimNode = file->flight[idx].aimNode[0];
        } else {
            Side_GetNodePos(fighter->side, aim, file->flight[idx].aimNode[0]);
            aimNode = -1;
        }
    }
    if (flags & FLIGHT_END_OTHER) {
        if (flags & FLIGHT_END_FIXED) {
            sceVu0CopyVector(aimWay, gVecZeroPoint);
            aimNodeEnd = file->flight[idx].aimNode[1] | OTHER_SIDE;
        } else {
            VuVec end;

            Fighter_GetOtherNodePos(fighter, end, file->flight[idx].aimNode[1]);
            sceVu0SubVector(aimWay, end, aim);
            aimNodeEnd = -1;
        }
    } else {
        if (flags & FLIGHT_END_FIXED) {
            sceVu0CopyVector(aimWay, gVecZeroPoint);
            aimNodeEnd = file->flight[idx].aimNode[1];
        } else {
            VuVec end;

            Side_GetNodePos(fighter->side, end, file->flight[idx].aimNode[1]);
            sceVu0SubVector(aimWay, end, aim);
            aimNodeEnd = -1;
        }
    }
    yaw = Angle_Wrap(yaw + file->flight[idx].yaw[0] / 180.0f * PI);
    yawWay = file->flight[idx].yaw[1] / 180.0f * PI;
    pitch = file->flight[idx].pitch[0] / 180.0f * PI;
    pitchWay = file->flight[idx].pitch[1] / 180.0f * PI;
    dist = file->flight[idx].dist[0] * size;
    distWay = file->flight[idx].dist[1] * size;
    viewFlags = file->flight[idx].viewFlags;
    time = file->flight[idx].time * 30.0f;
    if (time < 1) {
        time = 1;
    }
    FighterView_StartFlight(fighter, from, fromWay, gVecZeroPoint, gVecZeroPoint, aim, aimWay, fromNode, fromNodeEnd,
                  aimNode, aimNodeEnd, yaw, yawWay, pitch, pitchWay, dist, distWay, time, viewFlags);
}

/* Ends the flight. */
void FighterView_EndFlight(Fighter *fighter) {
    FighterView *view = VIEW(fighter);

    if (view->flags & VIEW_FLAG_4) {
        Fighter_SetBit(fighter, 14, 0x40, 1);
    }
    if (view->flags & VIEW_FLAG_20) {
        Fighter_SetBit(fighter, 14, 0x400, 1);
    }
    if (view->flags & VIEW_FLAG_TURN) {
        VuVec way;

        sceVu0SubVector(way, Fighter_GetBody(fighter)->pos, VIEW(fighter)->pos);
        if (fabsf(way[0]) > 0.001f || fabsf(way[2]) > 0.001f) {
            f32 max = VIEW(fighter)->swingMax;
            f32 swing = -Angle_Wrap(atan2f(way[0], way[2]) - view->yaw);

            if (fabsf(swing) > max) {
                if (swing > 0.0f) {
                    swing = max;
                } else {
                    swing = -max;
                }
            }
            VIEW(fighter)->swing = swing;
        }
    }
    view->time = 0;
    view->flags = 0;
}
