#ifndef BATTLE_FOCUS_LINES_H
#define BATTLE_FOCUS_LINES_H

#include "battle/eft_task.h"
#include "sys/vu0.h"

/* Focus lines (guess): narrow bands around a point that point away from it. */

/* FocusParam.kind */
#define FOCUS_NARROW 0      /* the lines become narrower */
#define FOCUS_TURN 1        /* they jump to other angles */
#define FOCUS_TURN_FIGHT 2  /* the same, on the other fighter, until Side_IsUsingBlast says stop */
#define FOCUS_TURN_NO_CAM 3 /* the same, until a camera of an attack runs */

/* FocusParam.space */
#define FOCUS_IN_SCENE 0
#define FOCUS_IN_SCREEN 1

typedef struct {
    VuVec pos;
    s32 color[4]; /* 0x10 */
    f32 time;     /* 0x20: in seconds, 0: no end */
    f32 length;
    f32 width;
    f32 dist;      /* from the point to the inner end */
    f32 distRange; /* 0x30 */
    s32 kind;
    u32 num;
    s32 side;
    s32 layer; /* 0x40 */
    s32 space;
    s32 delay;    /* the times here are pictures */
    s32 fadeTime;
    u8 endsAlone; /* 0x50 */
} FocusParam; /* 0x60 */

EftTask *FocusLines_Create(FocusParam *param);
s32 FocusLines_SetPos(EftTask *task, f32 *pos);
s32 FocusLines_Stop(EftTask *task);
s32 FocusLines_SetPauseKind(EftTask *task, s32 kind);
s32 FocusLines_IsBusy(EftTask *task);
EftTask *FocusLines_AddShort(s32 side, f32 *pos);
EftTask *FocusLines_AddFlash(s32 side, f32 *pos, s32 delay, s32 fadeTime, s32 unused, f32 time);
EftTask *FocusLines_AddScreen(s32 side, s32 delay, s32 fadeTime, f32 time);
EftTask *FocusLines_CreateScreen(FocusParam *param);

#endif
