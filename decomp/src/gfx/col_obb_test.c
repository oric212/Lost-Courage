#include "common.h"
#include "gfx/col.h"
#include "gfx/col_vu0.h"

/* Two boxes that are turned: whether they touch, and where. */

void func_00312F60(f32 *out, f32 *in); /* copies x, y and z: sceVu0CopyVectorXYZ */

#define ABS(x) __builtin_fabsf(x)
#define SMALL 0.000001f

static f32 ColObb_LengthSq(f32 *vec) {
    f32 result;

    COL_LENGTH_SQ(result, vec);
    return result;
}

/* `const`: without it the compiler loads rot and distB again after each call in ColObb_GetContact. */
s32 ColObb_IsNear(f32 a, f32 b, f32 range) __attribute__((const));

s32 ColObb_IsNear(f32 a, f32 b, f32 range) {
    if (ABS(a - b) <= range) {
        return 1;
    }
    return 0;
}

/* The nearest points of two lines, as ways along them from pointA and pointB. The directions have length 1. */
void ColLine_GetNearestTimes(f32 *timeA, f32 *timeB, f32 *pointA, f32 *dirA, f32 *pointB, f32 *dirB) {
    VuVec diff;
    f32 dot, a, b, det;

    if (ColObb_IsNear(ColObb_LengthSq(dirA), 1.0f, SMALL)) {
        *timeA = 0.0f;
        *timeB = 0.0f;
        return;
    }
    if (ColObb_IsNear(ColObb_LengthSq(dirB), 1.0f, SMALL)) {
        *timeA = 0.0f;
        *timeB = 0.0f;
        return;
    }
    sceVu0SubVector(diff, pointB, pointA);
    a = sceVu0InnerProduct(diff, dirA);
    b = sceVu0InnerProduct(diff, dirB);
    dot = sceVu0InnerProduct(dirA, dirB);
    det = dot * dot - 1.0f;
    if (det < -SMALL) {
        f32 inv = 1.0f / det;

        *timeA = (dot * b - a) * inv;
        *timeB = (b - dot * a) * inv;
    } else {
        *timeA = 0.0f;
        *timeB = 0.0f;
    }
}

/* Whether they touch: looks for a direction in which there is a gap between them, among the 15 that can have one. */
s32 ColObb_VsObb(ColObb *a, ColObb *b) {
    f32 reachA;
    f32 reachB;
    f32 gap;
    f32 sum;
    VuVec halfA;
    VuVec halfB;
    VuVec diff;
    f32 rot[3][3];
    f32 absRot[3][3];
    f32 dist[3];

    func_00312F60(halfA, a->half);
    func_00312F60(halfB, b->half);
    sceVu0SubVector(diff, a->center, b->center);
#define FACE_A(i) \
    rot[i][0] = sceVu0InnerProduct(a->axis[i], b->axis[0]); \
    rot[i][1] = sceVu0InnerProduct(a->axis[i], b->axis[1]); \
    rot[i][2] = sceVu0InnerProduct(a->axis[i], b->axis[2]); \
    dist[i] = sceVu0InnerProduct(a->axis[i], diff); \
    absRot[i][0] = ABS(rot[i][0]); \
    absRot[i][1] = ABS(rot[i][1]); \
    absRot[i][2] = ABS(rot[i][2]); \
    gap = ABS(dist[i]); \
    reachB = halfB[0] * absRot[i][0] + halfB[1] * absRot[i][1] + halfB[2] * absRot[i][2]; \
    sum = halfA[i] + reachB; \
    if (gap > sum) { \
        return 0; \
    }
#define FACE_B(i) \
    gap = ABS(sceVu0InnerProduct(b->axis[i], diff)); \
    reachA = halfA[0] * absRot[0][i] + halfA[1] * absRot[1][i] + halfA[2] * absRot[2][i]; \
    sum = reachA + halfB[i]; \
    if (gap > sum) { \
        return 0; \
    }
    /* i1, i2: the two axes of a other than i, j1, j2: those of b other than j */
#define EDGES(i, i1, i2, j, j1, j2, d1, d2) \
    gap = ABS(dist[d2] * rot[d1][j] - dist[d1] * rot[d2][j]); \
    reachA = halfA[i1] * absRot[i2][j] + halfA[i2] * absRot[i1][j]; \
    reachB = halfB[j1] * absRot[i][j2] + halfB[j2] * absRot[i][j1]; \
    sum = reachA + reachB; \
    if (gap > sum) { \
        return 0; \
    }
    FACE_A(0);
    FACE_A(1);
    FACE_A(2);
    FACE_B(0);
    FACE_B(1);
    FACE_B(2);
    EDGES(0, 1, 2, 0, 1, 2, 1, 2);
    EDGES(0, 1, 2, 1, 0, 2, 1, 2);
    EDGES(0, 1, 2, 2, 0, 1, 1, 2);
    EDGES(1, 0, 2, 0, 1, 2, 2, 0);
    EDGES(1, 0, 2, 1, 0, 2, 2, 0);
    EDGES(1, 0, 2, 2, 0, 1, 2, 0);
    EDGES(2, 0, 1, 0, 1, 2, 0, 1);
    EDGES(2, 0, 1, 1, 0, 2, 0, 1);
    EDGES(2, 0, 1, 2, 0, 1, 0, 1);
    return 1;
}

#define FAR 3.4028233e38f
#define EDGE_SMALL -0.00001f

/*
 * The axis with the least overlap of both boxes gives the normal, the depth and one point where they touch.
 * Nothing calls it. The nine edge axes never count: `near` compares two ways to calculate the same number, which agree,
 * and the axis is left out when they do; the opposite was probably meant.
 */
s32 ColObb_GetContact(ColObb *a, ColObb *b, f32 *normal, f32 *point, f32 *depth) {
    VuVec diff;
    f32 rot[3][3];
    f32 absRot[3][3];
    f32 distA[3];
    f32 distB[3];
    VuVec edgeA;
    VuVec edgeB;
    VuVec way;
    s32 signA[3];
    s32 signB[3];
    f32 gap;
    f32 len;
    f32 over;
    f32 reachA;
    f32 reachB;
    f32 sum;
    s32 axis = -1;

    *depth = FAR;
    sceVu0SubVector(diff, b->center, a->center);
#define CHECK(number) \
    if (over < 0.0f) { \
        return 0; \
    } \
    if (over < *depth) { \
        *depth = over; \
        axis = number; \
    }
#define FACE_A(i) \
    rot[i][0] = sceVu0InnerProduct(a->axis[i], b->axis[0]); \
    rot[i][1] = sceVu0InnerProduct(a->axis[i], b->axis[1]); \
    rot[i][2] = sceVu0InnerProduct(a->axis[i], b->axis[2]); \
    distA[i] = sceVu0InnerProduct(a->axis[i], diff); \
    absRot[i][0] = ABS(rot[i][0]); \
    absRot[i][1] = ABS(rot[i][1]); \
    absRot[i][2] = ABS(rot[i][2]); \
    gap = ABS(distA[i]); \
    reachB = b->half[0] * absRot[i][0] + b->half[1] * absRot[i][1] + b->half[2] * absRot[i][2]; \
    sum = a->half[i] + reachB; \
    over = sum - gap; \
    CHECK(i)
#define FACE_B(i) \
    distB[i] = sceVu0InnerProduct(b->axis[i], diff); \
    gap = ABS(distB[i]); \
    reachA = a->half[0] * absRot[0][i] + a->half[1] * absRot[1][i] + a->half[2] * absRot[2][i]; \
    sum = reachA + b->half[i]; \
    over = sum - gap; \
    CHECK(3 + i)
/* i1, i2: the two axes of a other than i, d1, d2: the same in the order of the cross product; j1, j2: those of b */
#define EDGES(i, i1, i2, d1, d2, j, j1, j2, LEN, LEN2, BEFORE, AFTER) \
    { \
        f32 x; \
        f32 y; \
        s32 near; \
\
        gap = ABS(distA[d2] * rot[d1][j] - distA[d1] * rot[d2][j]); \
        LEN; \
        x = rot[i][j2]; \
        y = rot[i][j1]; \
        near = ColObb_IsNear(ABS(distB[j1] * x - distB[j2] * y), gap, SMALL); \
        near |= ColObb_IsNear(len, LEN2, SMALL); \
        if (!near) { \
            BEFORE; \
            reachA = a->half[i1] * absRot[i2][j] + a->half[i2] * absRot[i1][j]; \
            reachB = b->half[j1] * absRot[i][j2] + b->half[j2] * absRot[i][j1]; \
            sum = reachA + reachB; \
            AFTER; \
            over = (sum - gap) / len; \
            if (over != 0.0f) { \
                CHECK(6 + i * 3 + j) \
            } \
        } \
    }
#define LEN(i1, j1, i2, j2) len = sqrtf(rot[i1][j1] * rot[i1][j1] + rot[i2][j2] * rot[i2][j2])
#define NOT_ZERO \
    if (len == 0.0f) { \
        len = SMALL; \
    }
    FACE_A(0);
    FACE_A(1);
    FACE_A(2);
    FACE_B(0);
    FACE_B(1);
    FACE_B(2);
    {
        f32 len2;
        s32 near;

        gap = ABS(distA[2] * rot[1][0] - distA[1] * rot[2][0]);
        /* rot[2][0] and rot[1][0] were probably meant, as in the other eight */
        len = len2 = sqrtf(rot[0][2] * rot[0][2] + rot[0][1] * rot[0][1]);
        near = ColObb_IsNear(ABS(distB[1] * rot[0][2] - distB[2] * rot[0][1]), gap, SMALL);
        near |= ColObb_IsNear(len, len2, SMALL);
        if (!near) {
            NOT_ZERO
            reachA = a->half[1] * absRot[2][0] + a->half[2] * absRot[1][0];
            reachB = b->half[1] * absRot[0][2] + b->half[2] * absRot[0][1];
            sum = reachA + reachB;
            over = (sum - gap) / len;
            if (over != 0.0f) {
                CHECK(6)
            }
        }
    }
    EDGES(0, 1, 2, 1, 2, 1, 0, 2, LEN(2, 1, 1, 1), sqrtf(x * x + y * y), , NOT_ZERO);
    EDGES(0, 1, 2, 1, 2, 2, 0, 1, LEN(2, 2, 1, 2), sqrtf(x * x + y * y), , NOT_ZERO);
    EDGES(1, 0, 2, 2, 0, 0, 1, 2, LEN(2, 0, 0, 0), sqrtf(x * x + y * y), , NOT_ZERO);
    EDGES(1, 0, 2, 2, 0, 1, 0, 2, LEN(2, 1, 0, 1), sqrtf(x * x + y * y), , NOT_ZERO);
    EDGES(1, 0, 2, 2, 0, 2, 0, 1, LEN(2, 2, 0, 2), sqrtf(x * x + y * y), , NOT_ZERO);
    EDGES(2, 0, 1, 0, 1, 0, 1, 2, LEN(1, 0, 0, 0), sqrtf(x * x + y * y), , NOT_ZERO);
    EDGES(2, 0, 1, 0, 1, 1, 0, 2, LEN(1, 1, 0, 1), sqrtf(x * x + y * y), , NOT_ZERO);
    EDGES(2, 0, 1, 0, 1, 2, 0, 1, LEN(1, 2, 0, 2), sqrtf(x * x + y * y), , NOT_ZERO);
#define SIGN(x) ((x) > EDGE_SMALL ? 1 : -1)
#define CORNER(out, box, op) \
    out[0] = box->center[0] op sign[0] * box->axis[0][0] * box->half[0] op sign[1] * box->axis[1][0] * box->half[1] \
        op sign[2] * box->axis[2][0] * box->half[2]; \
    out[1] = box->center[1] op sign[0] * box->axis[0][1] * box->half[0] op sign[1] * box->axis[1][1] * box->half[1] \
        op sign[2] * box->axis[2][1] * box->half[2]; \
    out[2] = box->center[2] op sign[0] * box->axis[0][2] * box->half[0] op sign[1] * box->axis[1][2] * box->half[1] \
        op sign[2] * box->axis[2][2] * box->half[2]
    if (axis < 3) {
        s32 sign[3] = {SIGN(rot[axis][0]), SIGN(rot[axis][1]), SIGN(rot[axis][2])};

        if (!(distA[axis] > 0.0f)) {
            normal[0] = a->axis[axis][0];
            normal[1] = a->axis[axis][1];
            normal[2] = a->axis[axis][2];
            CORNER(point, b, +);
        } else {
            normal[0] = -a->axis[axis][0];
            normal[1] = -a->axis[axis][1];
            normal[2] = -a->axis[axis][2];
            CORNER(point, b, -);
        }
    } else if (axis < 6) {
        s32 sign[3] = {SIGN(rot[0][axis - 3]), SIGN(rot[1][axis - 3]), SIGN(rot[2][axis - 3])};

        if (!(sceVu0InnerProduct(b->axis[axis - 3], diff) > 0.0f)) {
            normal[0] = b->axis[axis - 3][0];
            normal[1] = b->axis[axis - 3][1];
            normal[2] = b->axis[axis - 3][2];
            CORNER(point, a, -);
        } else {
            normal[0] = -b->axis[axis - 3][0];
            normal[1] = -b->axis[axis - 3][1];
            normal[2] = -b->axis[axis - 3][2];
            CORNER(point, a, +);
        }
    } else {
        f32 timeA;
        f32 timeB;

#define SUM0(box, k, s, p) \
    box->center[k] + -box->axis[0][k] * box->half[0] \
        + p box->axis[1][k] * box->half[1] * s[0] + p box->axis[2][k] * box->half[2] * s[1]
#define SUM1(box, k, s, p) \
    box->center[k] + p box->axis[0][k] * box->half[0] * s[0] \
        + -box->axis[1][k] * box->half[1] + p box->axis[2][k] * box->half[2] * s[1]
#define SUM2(box, k, s, p) \
    box->center[k] + p box->axis[0][k] * box->half[0] * s[0] \
        + p box->axis[1][k] * box->half[1] * s[1] + -box->axis[2][k] * box->half[2]
#define DIR0(v1, v2, k) {0.0f, -v2 * k, v1 * k}
#define DIR1(v0, v2, k) {v2 * k, 0.0f, -v0 * k}
#define DIR2(v0, v1, k) {-v1 * k, v0 * k, 0.0f}
#define WAY0(d, v1, v2) (-v2 * d[1] + v1 * d[2])
#define WAY1(d, v0, v2) (v2 * d[0] - v0 * d[2])
#define WAY2(d, v0, v1) (-v1 * d[0] + v0 * d[1])
#define POINT(out, box, SUM, s, dir, i1, i2, P, N) \
    if (box->half[i1] * s[0] * dir[i1] + box->half[i2] * s[1] * dir[i2] > EDGE_SMALL) { \
        out[0] = SUM(box, 0, s, P); \
        out[1] = SUM(box, 1, s, P); \
        out[2] = SUM(box, 2, s, P); \
    } else { \
        out[0] = SUM(box, 0, s, N); \
        out[1] = SUM(box, 1, s, N); \
        out[2] = SUM(box, 2, s, N); \
    }
#define ON_EDGE0(out, box, s, dist, v1, v2, P, N) \
    { \
        f32 len = WAY0(dist, v1, v2); \
        f32 dir[3] = DIR0(v1, v2, len); \
\
        POINT(out, box, SUM0, s, dir, 1, 2, P, N) \
    }
#define ON_EDGE1(out, box, s, dist, v1, v2, P, N) \
    { \
        f32 len = WAY1(dist, v1, v2); \
        f32 dir[3] = DIR1(v1, v2, len); \
\
        POINT(out, box, SUM1, s, dir, 0, 2, P, N) \
    }
#define ON_EDGE2(out, box, s, dist, v1, v2, P, N) \
    { \
        f32 len = WAY2(dist, v1, v2); \
        f32 dir[3] = DIR2(v1, v2, len); \
\
        POINT(out, box, SUM2, s, dir, 0, 1, P, N) \
    }
#define PLUS(x) ((x) > 0.0f ? 1 : -1)
#define MINUS(x) ((x) < 0.0f ? 1 : -1)
#define SIGNS0(s, v1, v2) s[0] = MINUS(v2); s[1] = PLUS(v1)
#define SIGNS1(s, v0, v2) s[0] = PLUS(v2); s[1] = MINUS(v0)
#define SIGNS2(s, v0, v1) s[0] = MINUS(v1); s[1] = PLUS(v0)
#define CASE(i, i1, i2, j, j1, j2) \
    case i * 3 + j: \
        SIGNS##i(signA, rot[i1][j], rot[i2][j]); \
        SIGNS##j(signB, rot[i][j1], rot[i][j2]); \
        ON_EDGE##i(edgeA, a, signA, distA, rot[i1][j], rot[i2][j], +, -); \
        ON_EDGE##j(edgeB, b, signB, distB, rot[i][j1], rot[i][j2], -, +); \
        ColLine_GetNearestTimes(&timeA, &timeB, edgeA, a->axis[i], edgeB, b->axis[j]); \
        point[0] = edgeA[0] + a->axis[i][0] * timeA; \
        point[1] = edgeA[1] + a->axis[i][1] * timeA; \
        point[2] = edgeA[2] + a->axis[i][2] * timeA; \
        way[0] = edgeB[0] + b->axis[j][0] * timeB - point[0]; \
        way[1] = edgeB[1] + b->axis[j][1] * timeB - point[1]; \
        way[2] = edgeB[2] + b->axis[j][2] * timeB - point[2]; \
        sceVu0Normalize(normal, way); \
        break
        switch (axis - 6) {
            CASE(0, 1, 2, 0, 1, 2);
            CASE(0, 1, 2, 1, 0, 2);
            CASE(0, 1, 2, 2, 0, 1);
            CASE(1, 0, 2, 0, 1, 2);
            CASE(1, 0, 2, 1, 0, 2);
            CASE(1, 0, 2, 2, 0, 1);
            CASE(2, 0, 1, 0, 1, 2);
            CASE(2, 0, 1, 1, 0, 2);
            CASE(2, 0, 1, 2, 0, 1);
        }
    }
    return 1;
}
