#ifndef BATTLE_RUSH_BALL_H
#define BATTLE_RUSH_BALL_H

#include "battle/shot_fx.h"

/* A ball in flight of an attack that fires several. */

#define RUSH_BALL_WIDE 0x1 /* guess */
#define RUSH_BALL_GOES_ON 0x2 /* after it hit (guess) */
#define RUSH_BALL_LAST 0x4
#define RUSH_BALL_NO_FX 0x8

/* The way of a ball, as the function that moves it gets it. */
typedef struct {
    VuVec from;
    VuVec pos; /* 0x10 */
    VuVec prevPos; /* 0x20 */
    VuVec dir; /* 0x30 */
    f32 speed; /* 0x40 */
    f32 curSpeed;
    f32 turn; /* 0x48 */
    f32 curTurn;
} RushBall; /* 0x50 */

typedef struct RushBallParam {
    u8 flags;
    u8 idx;
    u8 delay; /* pictures before it hits, and by which its picture trails the fighter's events */
    s16 time;
    f32 size; /* 0x8 */
    f32 radius;
    u8 shows[6]; /* 0x10: which parts of the picture it has: those that start then */
    void (*update)(struct RushBallParam *param, RushBall *ball, s32 time); /* 0x18 */
    void (*updateRadius)(struct RushBallParam *param, f32 *radius, s32 time);
    EftTask *task; /* 0x20 */
    ShotFxGroup *group;
    ShotSlot *slot;
    RushBall ball; /* 0x30 */
} RushBallParam; /* 0x80 */

void RushBall_Move(RushBall *ball, s32 side, f32 *offset, u8 homing); /* homing 0: only while it flies away (guess) */
EftTask *RushBall_Create(RushBallParam *param);
void RushBall_Free(EftTask *task);
s32 RushBall_IsOver(EftTask *task);

#endif
