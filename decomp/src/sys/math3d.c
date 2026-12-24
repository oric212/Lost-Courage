#include "common.h"
#include "sys/lib.h"
#include "sys/math3d.h"

/* Light calculated into palettes, matrices from directions, curves through points. */

#define PI 3.141592622f
#define TWO_PI 6.283185244f

void Clut_AddDiffuse(u8 *clut, u8 *normal, f32 *light, u8 r, u8 g, u8 b) {
    VuVec n;
    s32 value;
    s32 i;

    for (i = 0; i < 256; i++) {
        n[0] = normal[i * 4] - 128.0f;
        n[1] = normal[i * 4 + 1] - 128.0f;
        n[2] = normal[i * 4 + 2] - 128.0f;
        n[3] = 1.0f;
        sceVu0Normalize(n, n);
        value = sceVu0InnerProduct(light, n) * 128.0f;
        if (value < 0) {
            value = 0;
        }
        value = value / 2 + 32;
        if (value > 128) {
            value = 128;
        }
        clut[i * 4] += r;
        clut[i * 4 + 1] += g;
        clut[i * 4 + 2] += b;
        clut[i * 4 + 3] += value;
    }
}

void Clut_AddSpecular(u8 *clut, u8 *normal, VuMtx view, VuMtx model, f32 *light, f32 strength) {
    VuVec turned;
    VuVec mirror;
    VuVec n;
    VuVec localEye;
    VuVec eye = {0.0f, 0.0f, 0.0f, 1.0f};
    VuMtx inverse;
    f32 dot = 0.0f;
    s32 value;
    s32 i;

    sceVu0InversMatrix(inverse, view);
    eye[0] = -inverse[2][0];
    eye[1] = -inverse[2][1];
    eye[2] = -inverse[2][2];
    inverse[3][2] = 0.0f;
    inverse[3][1] = 0.0f;
    inverse[3][0] = 0.0f;
    localEye[0] = sceVu0InnerProduct(eye, model[0]);
    localEye[1] = sceVu0InnerProduct(eye, model[1]);
    localEye[2] = sceVu0InnerProduct(eye, model[2]);
    localEye[3] = 1.0f;
    for (i = 0; i < 256; i++) {
        n[0] = normal[i * 4] - 128.0f;
        n[1] = normal[i * 4 + 1] - 128.0f;
        n[2] = normal[i * 4 + 2] - 128.0f;
        n[3] = 1.0f;
        sceVu0Normalize(n, n);
        dot = sceVu0InnerProduct(light, n) * 2.0f;
        mirror[0] = n[0] * dot - light[0];
        mirror[1] = n[1] * dot - light[1];
        mirror[2] = n[2] * dot - light[2];
        mirror[3] = 1.0f;
        sceVu0ApplyMatrix(turned, inverse, mirror);
        value = sceVu0InnerProduct(localEye, turned) * (strength * 255.0f);
        if (value < 0) {
            value = 0;
        }
        if (value > 255) {
            value = 255;
        }
        clut[i * 4] += value;
        clut[i * 4 + 1] += value;
        clut[i * 4 + 2] += value;
        clut[i * 4 + 3] += 128;
    }
}

void Clut_Lerp(u8 *out, u8 *a, u8 *b, f32 rate) {
    VuVec va;
    VuVec vb;
    VuVec mixed;
    s32 i;

    if (rate < 0.0f) {
        rate = 0.0f;
    }
    if (rate > 1.0f) {
        rate = 1.0f;
    }
    for (i = 0; i < 256; i++) {
        va[0] = a[i * 4];
        va[1] = a[i * 4 + 1];
        va[2] = a[i * 4 + 2];
        va[3] = a[i * 4 + 3];
        vb[0] = b[i * 4];
        vb[1] = b[i * 4 + 1];
        vb[2] = b[i * 4 + 2];
        vb[3] = b[i * 4 + 3];
        sceVu0InterVector(mixed, va, vb, rate);
        out[i * 4] = mixed[0];
        out[i * 4 + 1] = mixed[1];
        out[i * 4 + 2] = mixed[2];
        out[i * 4 + 3] = mixed[3];
    }
}

/* The directions in which the texture's coordinates grow on a triangle, and what stands upright on both. */
void Mtx_MakeTangent(VuMtx out, VuVec *pos, VuVec *st) {
    VuVec upright;
    VuVec normal;
    VuVec a;
    VuVec b;

    a[0] = pos[1][0] - pos[0][0];
    a[1] = st[1][0] - st[0][0];
    a[2] = st[1][1] - st[0][1];
    a[3] = 1.0f;
    b[0] = pos[2][0] - pos[0][0];
    b[1] = st[2][0] - st[0][0];
    b[2] = st[2][1] - st[0][1];
    b[3] = 1.0f;
    sceVu0OuterProduct(normal, a, b);
    out[0][0] = -normal[1] / normal[0];
    out[1][0] = -normal[2] / normal[0];
    a[0] = pos[1][1] - pos[0][1];
    a[1] = st[1][0] - st[0][0];
    a[2] = st[1][1] - st[0][1];
    a[3] = 1.0f;
    b[0] = pos[2][1] - pos[0][1];
    b[1] = st[2][0] - st[0][0];
    b[2] = st[2][1] - st[0][1];
    b[3] = 1.0f;
    sceVu0OuterProduct(normal, a, b);
    out[0][1] = -normal[1] / normal[0];
    out[1][1] = -normal[2] / normal[0];
    a[0] = pos[1][2] - pos[0][2];
    a[1] = st[1][0] - st[0][0];
    a[2] = st[1][1] - st[0][1];
    a[3] = 1.0f;
    b[0] = pos[2][2] - pos[0][2];
    b[1] = st[2][0] - st[0][0];
    b[2] = st[2][1] - st[0][1];
    b[3] = 1.0f;
    sceVu0OuterProduct(normal, a, b);
    out[0][2] = -normal[1] / normal[0];
    out[1][2] = -normal[2] / normal[0];
    sceVu0OuterProduct(upright, out[0], out[1]);
    sceVu0OuterProduct(out[1], upright, out[0]);
    sceVu0Normalize(out[0], out[0]);
    sceVu0Normalize(out[1], out[1]);
    sceVu0Normalize(out[2], upright);
    out[0][3] = 1.0f;
    out[1][3] = 1.0f;
    out[2][3] = 1.0f;
    out[3][2] = 0.0f;
    out[3][0] = 0.0f;
    out[3][1] = 0.0f;
    out[3][3] = 1.0f;
}

/* A matrix whose z axis points along `dir`, turned around it by `roll`; 0 if the direction has no length. */
s32 Mtx_MakeFromDir(VuMtx out, f32 *dir, f32 roll) {
    VuVec up = {0.0f, 1.0f, 0.0f, 0.0f};
    VuVec side;
    VuVec front;
    VuMtx turn;

    sceVu0Normalize(front, dir);
    if (front[0] == 0.0f && front[1] == 0.0f && front[2] == 0.0f) {
        return 0;
    }
    sceVu0OuterProduct(side, up, front);
    sceVu0Normalize(side, side);
    sceVu0OuterProduct(up, side, front);
    sceVu0Normalize(up, up);
    sceVu0UnitMatrix(out);
    out[0][0] = side[0];
    out[0][1] = side[1];
    out[0][2] = side[2];
    out[1][0] = up[0];
    out[1][1] = up[1];
    out[1][2] = up[2];
    out[2][0] = front[0];
    out[2][1] = front[1];
    out[2][2] = front[2];
    if (roll != 0.0f) {
        sceVu0UnitMatrix(turn);
        sceVu0RotMatrixZ(turn, turn, roll);
        sceVu0MulMatrix(out, out, turn);
    }
    return 1;
}

#ifdef NON_MATCHING
/* The same with the y axis the other way round. */
s32 Mtx_MakeFromDirDown(VuMtx out, f32 *dir, f32 roll) {
    VuVec up = {0.0f, -1.0f, 0.0f, 0.0f};
    VuVec side;
    VuVec front;
    VuMtx turn;

    Vec3_Normalize(front, dir);
    if (front[0] == 0.0f && front[1] == 0.0f && front[2] == 0.0f) {
        return 0;
    }
    Vec3_Cross(side, up, front);
    Vec3_Normalize(side, side);
    Vec3_Cross(up, side, front);
    Vec3_Normalize(up, up);
    Mtx_StoreIdentity(out);
    out[0][0] = side[0];
    out[0][1] = side[1];
    out[0][2] = side[2];
    out[1][0] = up[0];
    out[1][1] = up[1];
    out[1][2] = up[2];
    out[2][0] = front[0];
    out[2][1] = front[1];
    out[2][2] = front[2];
    if (roll != 0.0f) {
        Mtx_StoreIdentity(turn);
        Mtx_RotateZ(turn, turn, roll);
        Mtx_Mul(out, out, turn);
    }
    return 1;
}
#else
INCLUDE_ASM("asm/nonmatchings/sys/math3d", Mtx_MakeFromDirDown);
#endif

/* Brings an angle into the range from -pi to pi. */
f32 Mathf_WrapAngle(f32 angle) {
    if (angle >= PI) {
        angle -= abs((s32)((angle - PI) / TWO_PI)) * TWO_PI + TWO_PI;
    } else if (angle <= -PI) {
        angle += abs((s32)((angle + PI) / TWO_PI)) * TWO_PI + TWO_PI;
    }
    return angle;
}

void Curve_CatmullRom(f32 *out, VuVec *point, f32 t) {
    VuMtx basis = {{-1.0f, 3.0f, -3.0f, 1.0f}, {2.0f, -5.0f, 4.0f, -1.0f}, {-1.0f, 0.0f, 1.0f, 0.0f}, {0.0f, 2.0f, 0.0f, 0.0f}};
    VuMtx row = {{point[0][0], point[0][1], point[0][2], point[0][3]},
                 {point[1][0], point[1][1], point[1][2], point[1][3]},
                 {point[2][0], point[2][1], point[2][2], point[2][3]},
                 {point[3][0], point[3][1], point[3][2], point[3][3]}};
    VuVec v = {t * t * t, t * t, t, 1.0f};

    sceVu0ApplyMatrix(v, basis, v);
    sceVu0ApplyMatrix(v, row, v);
    sceVu0DivVector(out, v, 2.0f);
    out[3] = 1.0f;
}

void Curve_CatmullRomFirst(f32 *out, VuVec *point, f32 t) {
    VuMtx basis = {{0.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, -2.0f, 1.0f}, {0.0f, -3.0f, 4.0f, -1.0f}, {0.0f, 2.0f, 0.0f, 0.0f}};
    VuMtx row = {{0.0f, 0.0f, 0.0f, 0.0f},
                 {point[0][0], point[0][1], point[0][2], point[0][3]},
                 {point[1][0], point[1][1], point[1][2], point[1][3]},
                 {point[2][0], point[2][1], point[2][2], point[2][3]}};
    VuVec v = {t * t * t, t * t, t, 1.0f};

    sceVu0ApplyMatrix(v, basis, v);
    sceVu0ApplyMatrix(v, row, v);
    sceVu0DivVector(out, v, 2.0f);
    out[3] = 1.0f;
}

void Curve_CatmullRomLast(f32 *out, VuVec *point, f32 t) {
    VuMtx basis = {{0.0f, 0.0f, 0.0f, 0.0f}, {1.0f, -2.0f, 1.0f, 0.0f}, {-1.0f, 0.0f, 1.0f, 0.0f}, {0.0f, 2.0f, 0.0f, 0.0f}};
    VuMtx row = {{point[0][0], point[0][1], point[0][2], point[0][3]},
                 {point[1][0], point[1][1], point[1][2], point[1][3]},
                 {point[2][0], point[2][1], point[2][2], point[2][3]},
                 {0.0f, 0.0f, 0.0f, 0.0f}};
    VuVec v = {t * t * t, t * t, t, 1.0f};

    sceVu0ApplyMatrix(v, basis, v);
    sceVu0ApplyMatrix(v, row, v);
    sceVu0DivVector(out, v, 2.0f);
    out[3] = 1.0f;
}

void Curve_Bezier(f32 *out, VuVec *point, f32 t) {
    VuMtx basis = {{-1.0f, 3.0f, -3.0f, 1.0f}, {3.0f, -6.0f, 3.0f, 0.0f}, {-3.0f, 3.0f, 0.0f, 0.0f}, {1.0f, 0.0f, 0.0f, 0.0f}};
    VuMtx row = {{point[0][0], point[0][1], point[0][2], point[0][3]},
                 {point[1][0], point[1][1], point[1][2], point[1][3]},
                 {point[2][0], point[2][1], point[2][2], point[2][3]},
                 {point[3][0], point[3][1], point[3][2], point[3][3]}};
    VuVec v = {t * t * t, t * t, t, 1.0f};

    sceVu0ApplyMatrix(v, basis, v);
    sceVu0ApplyMatrix(v, row, v);
    sceVu0CopyVector(out, v);
    out[3] = 1.0f;
}

void Curve_Line(f32 *out, VuVec *point, f32 t) {
    s32 i;

    for (i = 0; i < 3; i++) {
        out[i] = point[0][i] + (point[1][i] - point[0][i]) * t;
    }
    out[3] = 0.0f;
}

void Curve_KochanekBartels(f32 *out, VuVec *point, f32 t, f32 tension, f32 continuity, f32 bias) {
    VuMtx basis = {{2.0f, -2.0f, 1.0f, 1.0f}, {-3.0f, 3.0f, -2.0f, -1.0f}, {0.0f, 0.0f, 1.0f, 0.0f}, {1.0f, 0.0f, 0.0f, 0.0f}};
    VuVec v = {t * t * t, t * t, t, 1.0f};
    VuVec rate = {(1.0f - tension) * (1.0f + continuity) * (1.0f + bias) * 0.5f,
                  (1.0f - tension) * (1.0f - continuity) * (1.0f - bias) * 0.5f,
                  (1.0f - tension) * (1.0f - continuity) * (1.0f + bias) * 0.5f,
                  (1.0f - tension) * (1.0f + continuity) * (1.0f - bias) * 0.5f};
    VuMtx row;
    VuVec weight;
    VuVec part;

    sceVu0ApplyMatrix(weight, basis, v);
    sceVu0SubVector(row[0], point[1], point[0]);
    sceVu0SubVector(row[1], point[2], point[1]);
    sceVu0SubVector(row[2], point[2], point[1]);
    sceVu0SubVector(row[3], point[3], point[2]);
    sceVu0ScaleVector(part, row[0], rate[0]);
    sceVu0ScaleVector(row[2], row[1], rate[1]);
    sceVu0AddVector(row[2], row[2], part);
    sceVu0ScaleVector(part, row[1], rate[2]);
    sceVu0ScaleVector(row[3], row[3], rate[3]);
    sceVu0AddVector(row[3], row[3], part);
    sceVu0CopyVector(row[0], point[1]);
    sceVu0CopyVector(row[1], point[2]);
    sceVu0ApplyMatrix(out, row, weight);
    out[3] = 1.0f;
}
