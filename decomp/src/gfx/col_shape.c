#include "common.h"
#include "gfx/col.h"

/* Shapes made from others, and the points of two segments that are nearest to each other. */

#define ABS(x) __builtin_fabsf(x)
#define CLAMP01(x) (((x) < 1.0f ? (x) : 1.0f) < 0.0f ? 0.0f : ((x) < 1.0f ? (x) : 1.0f))
#define IS_OUTSIDE(x) ((x) < 0.0f || (x) > 1.0f)

/* A little larger than needed: the box around the boxes of both ends. */
void ColBox_FromCapsule(ColBox *box, ColCapsule *capsule) {
    VuVec point;
    s32 i;

    ColBox_Clear(box);
    for (i = 0; i < 3; i++) {
        sceVu0CopyVector(point, capsule->from);
        point[i] += capsule->radius;
        ColBox_AddPointW1(box, point);
        sceVu0CopyVector(point, capsule->from);
        point[i] -= capsule->radius;
        ColBox_AddPointW1(box, point);
        sceVu0CopyVector(point, capsule->to);
        point[i] += capsule->radius;
        ColBox_AddPointW1(box, point);
        sceVu0CopyVector(point, capsule->to);
        point[i] -= capsule->radius;
        ColBox_AddPointW1(box, point);
    }
}

void ColBox_FromSphere(ColBox *box, ColSphere *sphere) {
    VuVec point;

    ColBox_Clear(box);
    sceVu0CopyVector(point, sphere->pos);
    point[0] += sphere->radius;
    point[1] += sphere->radius;
    point[2] += sphere->radius;
    ColBox_AddPointW1(box, point);
    sceVu0CopyVector(point, sphere->pos);
    point[0] -= sphere->radius;
    point[1] -= sphere->radius;
    point[2] -= sphere->radius;
    ColBox_AddPointW1(box, point);
}

void ColRay_FromSeg(ColRay *ray, ColSeg *seg) {
    sceVu0CopyVector(ray->from, seg->from);
    sceVu0SubVector(ray->dir, seg->to, seg->from);
    sceVu0Normalize(ray->dir, ray->dir);
}

void ColBox_AddSphere(ColBox *box, ColSphere *sphere) {
    VuVec point;

    sceVu0CopyVector(point, sphere->pos);
    point[0] += sphere->radius;
    point[1] += sphere->radius;
    point[2] += sphere->radius;
    ColBox_AddPoint(box, point);
    sceVu0CopyVector(point, sphere->pos);
    point[0] -= sphere->radius;
    point[1] -= sphere->radius;
    point[2] -= sphere->radius;
    ColBox_AddPoint(box, point);
}

void ColBox_FromObb(ColBox *box, ColObb *obb) {
    s32 i;

    ColBox_Clear(box);
    for (i = 0; i < 8; i++) {
        ColBox_AddPoint(box, ((ColObbFull *)obb)->placed[i]);
    }
}

void ColBox_FromSeg(ColBox *box, ColSeg *seg) {
    ColBox_Clear(box);
    ColBox_AddPointW1(box, seg->from);
    ColBox_AddPointW1(box, seg->to);
}

/* Both ends go out by the radius. */
void ColSeg_FromCapsule(ColSeg *out, ColCapsule *in) {
    VuVec dir;

    sceVu0SubVector(dir, in->to, in->from);
    sceVu0Normalize(dir, dir);
    sceVu0CopyVector(out->from, in->from);
    sceVu0CopyVector(out->to, in->to);
    out->to[0] += dir[0] * in->radius;
    out->to[1] += dir[1] * in->radius;
    out->to[2] += dir[2] * in->radius;
    out->from[0] -= dir[0] * in->radius;
    out->from[1] -= dir[1] * in->radius;
    out->from[2] -= dir[2] * in->radius;
}

void ColSeg_FromCapsuleDir(ColSeg *out, f32 *dir, ColCapsule *in) {
    sceVu0SubVector(dir, in->to, in->from);
    sceVu0Normalize(dir, dir);
    sceVu0CopyVector(out->from, in->from);
    sceVu0CopyVector(out->to, in->to);
    out->to[0] += dir[0] * in->radius;
    out->to[1] += dir[1] * in->radius;
    out->to[2] += dir[2] * in->radius;
    out->from[0] -= dir[0] * in->radius;
    out->from[1] -= dir[1] * in->radius;
    out->from[2] -= dir[2] * in->radius;
    dir[3] = 1.0f;
}

void ColSphere_FromCapsule(ColSphere *sphere, ColCapsule *capsule) {
    f32 radius;

    ColSeg_GetMiddleXYZ(sphere->pos, (ColSeg *)capsule);
    radius = Vec_GetDist(capsule->from, capsule->to) * 0.5f + capsule->radius;
    sphere->radius = radius;
    sphere->radiusSq = radius * radius;
}

s32 ColSeg_GetNearest(ColSeg *a, ColSeg *b, f32 *outA, f32 *outB) {
    ColSeg copyA;
    ColSeg copyB;

    sceVu0CopyVector(copyA.from, a->from);
    sceVu0CopyVector(copyA.to, a->to);
    sceVu0CopyVector(copyB.from, b->from);
    sceVu0CopyVector(copyB.to, b->to);
    if (ColSeg_Nearest(&copyA, &copyB, outA, outB)) {
        outA[3] = 1.0f;
        outB[3] = 1.0f;
        return 1;
    }
    return 0;
}

/* Square of the distance to the line through a and b, which has no end; near: the nearest point of it. */
f32 ColLine_GetDistSq(f32 *point, f32 *a, f32 *b, f32 *near) {
    VuVec diff;
    VuVec dir;
    VuVec way;
    f32 len;

    sceVu0SubVector(diff, point, a);
    sceVu0SubVector(dir, b, a);
    len = sceVu0InnerProduct(dir, dir);
    if (len == 0.0f) {
        len = 0.0001f;
    }
    sceVu0ScaleVectorXYZ(way, dir, sceVu0InnerProduct(diff, dir) / len);
    sceVu0AddVector(near, a, way);
    sceVu0SubVector(diff, diff, way);
    return sceVu0InnerProduct(diff, diff);
}

f32 ColLine_GetDist(f32 *point, f32 *a, f32 *b, f32 *near) {
    return sqrtf(ColLine_GetDistSq(point, a, b, near));
}

/* The point of a line that is nearest to `point`; time: 0 at `from`, 1 at from + dir. isLine 0: it has two ends. */
void ColLine_NearestToPoint(f32 *from, f32 *dir, f32 *point, s32 isLine, f32 small, f32 *out, f32 *time) {
    f32 len = sceVu0InnerProduct(dir, dir);

    if (len < small) {
        sceVu0CopyVector(out, from);
    } else {
        VuVec diff;

        sceVu0SubVector(diff, point, from);
        *time = sceVu0InnerProduct(dir, diff) / len;
        if (!isLine) {
            *time = CLAMP01(*time);
        }
        sceVu0ScaleVector(out, dir, *time);
        sceVu0AddVector(out, out, from);
    }
}

/* Two parallel ones: a point in the middle of the part that lies side by side. */
void ColSeg_NearestParallel(VuVec *a, f32 *dirA, VuVec *b, f32 *dirB, s32 isLine, f32 small, f32 *outA, f32 *outB) {
    f32 times[2];
    VuVec near;
    f32 time;

    ColLine_NearestToPoint(a[0], dirA, b[0], 1, small, outA, &times[0]);
    if (isLine == 1) {
        sceVu0CopyVector(outB, b[0]);
        return;
    }
    ColLine_NearestToPoint(a[0], dirA, b[1], 1, small, near, &times[1]);
    if (times[0] < 0.0f && times[1] < 0.0f) {
        sceVu0CopyVector(outA, a[0]);
        if (times[0] < times[1]) {
            sceVu0CopyVector(outB, b[1]);
        } else {
            sceVu0CopyVector(outB, b[0]);
        }
    } else if (times[0] > 1.0f && times[1] > 1.0f) {
        sceVu0CopyVector(outA, a[1]);
        if (times[0] < times[1]) {
            sceVu0CopyVector(outB, b[0]);
        } else {
            sceVu0CopyVector(outB, b[1]);
        }
    } else {
        time = (CLAMP01(times[0]) + CLAMP01(times[1])) * 0.5f;
        outA[0] = a[0][0] + time * dirA[0];
        outA[1] = a[0][1] + time * dirA[1];
        outA[2] = a[0][2] + time * dirA[2];
        ColLine_NearestToPoint(b[0], dirB, outA, 1, small, outB, &time);
    }
}

/* The nearest points of the lines lie outside of the segments: moves them to the ends. */
void ColSeg_NearestClamp(f32 *a, f32 *dirA, f32 *b, f32 *dirB, f32 small, f32 timeA, f32 timeB, f32 *outA, f32 *outB) {
    if (IS_OUTSIDE(timeA) && IS_OUTSIDE(timeB)) {
        timeA = CLAMP01(timeA);
        outA[0] = a[0] + timeA * dirA[0];
        outA[1] = a[1] + timeA * dirA[1];
        outA[2] = a[2] + timeA * dirA[2];
        ColLine_NearestToPoint(b, dirB, outA, 1, small, outB, &timeB);
        if (IS_OUTSIDE(timeB)) {
            timeB = CLAMP01(timeB);
            outB[0] = b[0] + timeB * dirB[0];
            outB[1] = b[1] + timeB * dirB[1];
            outB[2] = b[2] + timeB * dirB[2];
            ColLine_NearestToPoint(a, dirA, outB, 0, small, outA, &timeA);
            ColLine_NearestToPoint(b, dirB, outA, 0, small, outB, &timeB);
        }
    } else if (IS_OUTSIDE(timeA)) {
        timeA = CLAMP01(timeA);
        outA[0] = a[0] + timeA * dirA[0];
        outA[1] = a[1] + timeA * dirA[1];
        outA[2] = a[2] + timeA * dirA[2];
        ColLine_NearestToPoint(b, dirB, outA, 0, small, outB, &timeB);
    } else if (IS_OUTSIDE(timeB)) {
        timeB = CLAMP01(timeB);
        outB[0] = b[0] + timeB * dirB[0];
        outB[1] = b[1] + timeB * dirB[1];
        outB[2] = b[2] + timeB * dirB[2];
        ColLine_NearestToPoint(a, dirA, outB, 0, small, outA, &timeA);
    }
}

#define SMALL 0.000001f

s32 ColSeg_Nearest(ColSeg *a, ColSeg *b, f32 *outA, f32 *outB) {
    VuVec dirA;
    VuVec dirB;
    VuVec diff;
    VuVec mid;
    VuVec gap;
    f32 time = 0.0f;
    f32 lenMin = SMALL * SMALL;
    f32 small = SMALL;
    f32 lenA, lenB;

    sceVu0SubVector(dirA, a->to, a->from);
    sceVu0SubVector(dirB, b->to, b->from);
    lenA = sceVu0InnerProduct(dirA, dirA);
    lenB = sceVu0InnerProduct(dirB, dirB);
    if (lenA < lenMin) {
        sceVu0CopyVector(outA, a->from);
        ColLine_NearestToPoint(b->from, dirB, a->from, 0, small, outB, &time);
    } else if (lenB < lenMin) {
        sceVu0CopyVector(outB, b->from);
        ColLine_NearestToPoint(a->from, dirA, b->from, 0, small, outA, &time);
    } else {
        f32 dot, det;

        sceVu0SubVector(diff, b->from, a->from);
        dot = -(dirA[0] * dirB[0]) - dirA[1] * dirB[1] - dirA[2] * dirB[2];
        det = lenA * lenB - dot * dot;
        if (ABS(det) < small) {
            ColSeg_NearestParallel(&a->from, dirA, &b->from, dirB, 0, small, outA, outB);
        } else {
            f32 d = dirA[0] * diff[0] + dirA[1] * diff[1] + dirA[2] * diff[2];
            f32 e = -dirB[0] * diff[0] - dirB[1] * diff[1] - dirB[2] * diff[2];
            f32 timeB = (lenA * e - d * dot) / det;
            f32 timeA = (d - dot * timeB) / lenA;

            outA[0] = a->from[0] + timeA * dirA[0];
            outA[1] = a->from[1] + timeA * dirA[1];
            outA[2] = a->from[2] + timeA * dirA[2];
            outB[0] = b->from[0] + timeB * dirB[0];
            outB[1] = b->from[1] + timeB * dirB[1];
            outB[2] = b->from[2] + timeB * dirB[2];
            if (IS_OUTSIDE(timeA) || IS_OUTSIDE(timeB)) {
                ColSeg_NearestClamp(a->from, dirA, b->from, dirB, SMALL, timeA, timeB, outA, outB);
            }
        }
    }
    mid[0] = (outA[0] + outB[0]) * 0.5f;
    mid[1] = (outA[1] + outB[1]) * 0.5f;
    mid[2] = (outA[2] + outB[2]) * 0.5f;
    gap[0] = outB[0] - outA[0];
    gap[1] = outB[1] - outA[1];
    gap[2] = outB[2] - outA[2];
    if (ABS(gap[0]) + ABS(gap[1]) + ABS(gap[2]) < small) {
        return 1;
    }
    return 0;
}

void ColCapsule_Set(ColCapsule *capsule, f32 *from, f32 *to, f32 radius) {
    sceVu0CopyVector(capsule->from, from);
    sceVu0CopyVector(capsule->to, to);
    capsule->radius = radius;
}

void ColSeg_GetMiddleXYZ(f32 *out, ColSeg *seg) {
    sceVu0AddVector(out, seg->from, seg->to);
    sceVu0ScaleVectorXYZ(out, out, 0.5f);
    out[3] = 1.0f;
}

/* A sphere on its way from one end of the capsule to the other. */
void ColSweep_Set(ColSweep *sweep, ColCapsule *path) {
    f32 length;

    sweep->path = *path;
    sceVu0CopyVector(sweep->start.pos, sweep->path.from);
    sweep->start.radius = sweep->path.radius;
    sweep->start.radiusSq = sweep->path.radius * sweep->path.radius;
    sceVu0SubVector(sweep->move, sweep->path.to, sweep->path.from);
    length = sqrtf(sceVu0InnerProduct(sweep->move, sweep->move));
    sweep->length = length;
    if (length > 0.0f) {
        sceVu0ScaleVector(sweep->dir, sweep->move, 1.0f / length);
    } else {
        sweep->dir[0] = 0.0f;
        sweep->dir[1] = 0.0f;
        sweep->dir[2] = 0.0f;
        sweep->dir[3] = 1.0f;
    }
}

/* The normal; its fourth value is the distance from 0 with the sign changed. */
void ColPlane_Set(f32 *plane, f32 *a, f32 *b, f32 *c) {
    VuVec side0;
    VuVec side1;
    VuVec normal;

    sceVu0SubVector(side0, a, b);
    sceVu0SubVector(side1, c, b);
    sceVu0OuterProduct(normal, side1, side0);
    sceVu0Normalize(normal, normal);
    sceVu0CopyVector(plane, normal);
    plane[3] = -sceVu0InnerProduct(a, plane);
}

void ColPlane_Project(f32 *out, f32 *plane, f32 *point) {
    f32 dist = sceVu0InnerProduct(plane, point) + plane[3];

    out[0] = point[0] - plane[0] * dist;
    out[1] = point[1] - plane[1] * dist;
    out[2] = point[2] - plane[2] * dist;
    out[3] = 1.0f;
}

void ColRay_Set(ColRay *ray, f32 *from, f32 *dir) {
    ray->from[0] = from[0];
    ray->from[1] = from[1];
    ray->from[2] = from[2];
    ray->from[3] = 1.0f;
    ray->dir[0] = dir[0];
    ray->dir[1] = dir[1];
    ray->dir[2] = dir[2];
    ray->dir[3] = 1.0f;
}

void ColSeg_Set(ColSeg *seg, f32 *from, f32 *to) {
    seg->from[0] = from[0];
    seg->from[1] = from[1];
    seg->from[2] = from[2];
    seg->from[3] = 1.0f;
    seg->to[0] = to[0];
    seg->to[1] = to[1];
    seg->to[2] = to[2];
    seg->to[3] = 1.0f;
}

void ColSeg_GetMiddle(ColSeg *seg, f32 *out) {
    sceVu0CopyVector(out, seg->from);
    sceVu0AddVector(out, out, seg->to);
    sceVu0ScaleVector(out, out, 0.5f);
    out[3] = 1.0f;
}

void ColSphere_Set(ColSphere *sphere, f32 *pos, f32 radius) {
    sphere->pos[0] = pos[0];
    sphere->pos[1] = pos[1];
    sphere->pos[2] = pos[2];
    sphere->pos[3] = 1.0f;
    sphere->radius = radius;
    sphere->radiusSq = radius * radius;
}

void ColTri_Set(ColTri *tri, f32 *a, f32 *b, f32 *c, f32 *normal) {
    sceVu0CopyVector(tri->vert[0], a);
    sceVu0CopyVector(tri->vert[1], b);
    sceVu0CopyVector(tri->vert[2], c);
    sceVu0CopyVector(tri->normal, normal);
}

/* The point lies on the triangle's plane; tells whether it is inside of the triangle. */
s32 ColTri_HasPoint(ColTri *tri, f32 *point) {
    VuVec side0;
    VuVec side1;
    VuVec diff;
    f32 a00, a01, a11, b0, b1;
    f32 det, inv, s, t;

    sceVu0SubVector(side0, tri->vert[1], tri->vert[0]);
    sceVu0SubVector(side1, tri->vert[2], tri->vert[0]);
    sceVu0SubVector(diff, point, tri->vert[0]);
    a00 = sceVu0InnerProduct(side0, side0);
    a01 = sceVu0InnerProduct(side0, side1);
    a11 = sceVu0InnerProduct(side1, side1);
    b0 = sceVu0InnerProduct(diff, side0);
    b1 = sceVu0InnerProduct(diff, side1);
    det = a01 * a01 - a00 * a11;
    if (det == 0.0f) {
        det = 0.001f;
    }
    inv = 1.0f / det;
    s = (a01 * b1 - a11 * b0) * inv;
    if (s < 0.0f || s > 1.0f) {
        return 0;
    }
    t = (a01 * b0 - a00 * b1) * inv;
    if (t < 0.0f || s + t > 1.0f) {
        return 0;
    }
    return 1;
}
