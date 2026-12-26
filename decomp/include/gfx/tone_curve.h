#ifndef GFX_TONE_CURVE_H
#define GFX_TONE_CURVE_H

#include "sys/vu0.h"

/* A curve through three points: x is the entry of the table (0 to 255), z its value (0 to 255). */
typedef struct {
    struct {
        VuVec pos;
        VuVec out;  /* 0x10: the slope towards the next point */
        VuVec back; /* 0x20: the slope towards the one before */
        VuVec unk30;
    } point[3];
    s32 num; /* 0xC0: entries written so far */
} ToneCurve; /* 0xD0 */

void ToneCurve_Make(ToneCurve *curve, f32 *out);

#endif
