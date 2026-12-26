#include "common.h"
#include "gfx/tone_curve.h"
#include "sys/hermite.h"
#include "sys/lib.h"

/* Makes tables of 256 values from curves of three points; palettes over the depth are filled from them. */

/* Writes the entries between two points and returns the last value. */
f32 ToneCurve_AddPart(ToneCurve *curve, f32 *out, VuVec *from, VuVec *to, s32 num) {
    VuVec fromPos;
    VuVec toPos;
    VuVec outFrom;
    VuVec backTo;
    VuVec pos;
    s32 i;

    memset(fromPos, 0, sizeof(VuVec));
    fromPos[3] = 1.0f;
    memset(toPos, 0, sizeof(VuVec));
    toPos[3] = 1.0f;
    memset(outFrom, 0, sizeof(VuVec));
    outFrom[3] = 1.0f;
    memset(backTo, 0, sizeof(VuVec));
    backTo[3] = 1.0f;
    memset(pos, 0, sizeof(VuVec));
    pos[3] = 1.0f;
    for (i = 0; i <= num; i++) {
        f32 t = (f32)i / (f32)num;

        sceVu0CopyVector(fromPos, from[0]);
        sceVu0CopyVector(toPos, to[0]);
        sceVu0CopyVector(outFrom, from[1]);
        sceVu0CopyVector(backTo, to[2]);
        outFrom[0] = -outFrom[0];
        outFrom[1] = -outFrom[1];
        outFrom[2] = -outFrom[2];
        Vec3_Hermite(pos, fromPos, toPos, outFrom, backTo, t);
        if (pos[0] < 0.0f) {
            pos[0] = 0.0f;
        }
        if (pos[0] > 255.0f) {
            pos[0] = 255.0f;
        }
        if (pos[2] < 0.0f) {
            pos[2] = 0.0f;
        }
        if (pos[2] > 255.0f) {
            pos[2] = 255.0f;
        }
        out[curve->num] = pos[2] / 255.0f;
        if (curve->num < 255) {
            curve->num++;
        }
    }
    return pos[2];
}

void ToneCurve_Make(ToneCurve *curve, f32 *out) {
    f32 last;
    s32 num;
    s32 i;

    for (i = 0; i < 3; i++) {
        VuVec dir;
        f32 len;

        memset(dir, 0, sizeof(VuVec));
        dir[3] = 1.0f;
        if (i != 0 && i != 2) {
            sceVu0SubVector(dir, curve->point[i + 1].pos, curve->point[i].pos);
            len = sceVu0InnerProduct(dir, dir);
            len = sqrtf(len);
            sceVu0SubVector(dir, curve->point[i + 1].pos, curve->point[i - 1].pos);
            sceVu0Normalize(dir, dir);
            sceVu0ScaleVectorXYZ(dir, dir, len);
            sceVu0CopyVector(curve->point[i].back, dir);
            sceVu0SubVector(dir, curve->point[i - 1].pos, curve->point[i].pos);
            len = sceVu0InnerProduct(dir, dir);
            len = sqrtf(len);
            sceVu0SubVector(dir, curve->point[i - 1].pos, curve->point[i + 1].pos);
            sceVu0Normalize(dir, dir);
            sceVu0ScaleVectorXYZ(dir, dir, len);
            sceVu0CopyVector(curve->point[i].out, dir);
        }
    }
    curve->num = 0;
    for (i = 0; i < (s32)curve->point[0].pos[0]; i++) {
        out[i] = 0.0f;
        curve->num++;
    }
    for (i = 0; i < 2; i++) {
        if (i == 0) {
            num = (s32)curve->point[1].pos[0] - (s32)curve->point[0].pos[0];
        } else {
            num = (s32)curve->point[2].pos[0] - (s32)curve->point[1].pos[0];
        }
        last = ToneCurve_AddPart(curve, out, &curve->point[i].pos, &curve->point[i + 1].pos, num);
    }
    for (i = curve->num; i < 256; i++) {
        out[i] = last / 255.0f;
    }
}
