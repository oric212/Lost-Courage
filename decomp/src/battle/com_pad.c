#include "common.h"
#include "battle/com.h"
#include "sys/lib.h"

/* The controller of the opponent. */

#define PI 3.1415926f

typedef struct {
    u8 unk0[0x150];
    f32 dir;
} ComChara;

f32 *func_002112C8(ComChara *chara); /* its position */
f32 func_0029DFD0(f32 *v);           /* length */
void func_00312680(f32 *out, f32 *in, f32 scale);

/* From -1 .. 1 to 0 .. 255. */
static inline void SetStick(ComPad *pad, f32 x, f32 y) {
    s32 v;

    x = (x * 0.5f + 0.5f) * 255.0f;
    y = (y * 0.5f + 0.5f) * 255.0f;
    v = x;
    if (v < 0) {
        v = 0;
    }
    if (v > 255) {
        v = 255;
    }
    pad->stick[0] = v;
    v = y;
    if (v < 0) {
        v = 0;
    }
    if (v > 255) {
        v = 255;
    }
    pad->stick[1] = v;
}

void Com_ClearPad(ComWork *com) {
    ComPad *pad = &com->pad;

    com->prevPad = *pad;
    pad->stick[0] = 0x80;
    pad->stick[1] = 0x80;
    pad->stick[2] = 0x80;
    pad->stick[3] = 0x80;
    pad->frame = (pad->frame + 1) & 0x3FFFFFFF;
    pad->pad = 0;
}

/* Moves the stick a part of the way towards a place, unless it is near. */
void Com_StickTo(ComWork *com, f32 *pos, f32 near, f32 rate) {
    ComPad *pad = &com->pad;
    ComPad *prev = &com->prevPad;
    VuVec d;
    f32 len;
    f32 dir;
    f32 x;
    f32 y;
    f32 oldX;
    f32 oldY;

    sceVu0SubVector(d, pos, func_002112C8(func_00126040(com)));
    d[1] = 0.0f;
    len = func_0029DFD0(d);
    if (!(len < near)) {
        func_00312680(d, d, 1.0f / len);
        dir = ((ComChara *)func_00126040(com))->dir;
        x = cosf(dir) * d[0] - sinf(dir) * d[2];
        y = -(sinf(dir) * d[0] + cosf(dir) * d[2]);
        oldX = prev->stick[0] * 0.0039215684f * 2.0f - 1.0f;
        oldY = prev->stick[1] * 0.0039215684f * 2.0f - 1.0f;
        x = oldX + (x - oldX) * rate;
        y = oldY + (y - oldY) * rate;
        SetStick(pad, x, y);
    }
}

void Com_Mash(ComWork *com, s32 button) {
    ComPad *pad = &com->pad;
    s32 period = 10 - com->speed * 2;

    if (period < 2) {
        period = 2;
    }
    if (pad->frame % period == 1) {
        pad->pad |= button;
    }
}

void Com_SwingStick(ComWork *com) {
    ComPad *pad = &com->pad;
    f32 step;
    f32 x;
    f32 y;

    pad->swing += 0.041887898f;
    step = (com->speed + 1) * 1.1f;
    step += (sinf(pad->swing) * 0.5f + 0.5f) * 1.6f;
    pad->angle += step * 0.20943949f;
    if (pad->angle > PI) {
        pad->angle -= 6.2831852f;
    }
    x = cosf(pad->angle);
    y = -sinf(pad->angle);
    SetStick(pad, x, y);
}

void Com_TurnStick(ComWork *com) {
    ComPad *pad = &com->pad;
    f32 x;
    f32 y;

    pad->angle += (com->speed * 0.9f + 1.0f) * 0.20943949f;
    if (pad->angle > PI) {
        pad->angle -= 6.2831852f;
    }
    x = cosf(pad->angle);
    y = -sinf(pad->angle);
    if (x > 0.0f) {
        x += (1.0f - x) * 0.39215684f;
    } else {
        x -= (x + 1.0f) * 0.39215684f;
    }
    if (y > 0.0f) {
        y += (1.0f - y) * 0.39215684f;
    } else {
        y -= (y + 1.0f) * 0.39215684f;
    }
    SetStick(pad, x, y);
}

/* What the controller of a side reports instead of the real one. */
u32 Com_GetPadState(s32 side, u8 *stick) {
    ComWork *com = func_00125FF0(side);

    if (com == NULL) {
        return 0;
    }
    stick[0] = com->pad.stick[0];
    stick[1] = com->pad.stick[1];
    stick[2] = com->pad.stick[2];
    stick[3] = com->pad.stick[3];
    return com->pad.pad;
}
