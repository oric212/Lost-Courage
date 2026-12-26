#include "common.h"
#include "gfx/col.h"
#include "gfx/col_vu0.h"

/* Two spheres, and a sphere against a triangle. */

#define ABS(x) __builtin_fabsf(x)
#define SPEED_MIN 1.1754944e-36f /* 1.1754944e-38, the smallest number, was probably meant */
#define GAP 0.001f

static f32 ColSphere_LengthSq(f32 *vec) {
    f32 result;

    COL_LENGTH_SQ(result, vec);
    return result;
}

s32 ColSphere_VsSphere(ColSphere *a, ColSphere *b) {
    VuVec diff;
    f32 radius = a->radius + b->radius;

    sceVu0SubVector(diff, a->pos, b->pos);
    if (ColSphere_LengthSq(diff) <= radius * radius) {
        return 1;
    }
    return 0;
}

/* normal: from b to a; point: in the middle of where they overlap (it is measured from a, though); depth: how far. */
s32 ColSphere_VsSphereHit(ColSphere *a, ColSphere *b, f32 *normal, f32 *point, f32 *depth) {
    VuVec diff;
    f32 radius = a->radius + b->radius;
    f32 dist;

    sceVu0SubVector(diff, a->pos, b->pos);
    dist = ColSphere_LengthSq(diff);
    if (dist <= radius * radius) {
        dist = sqrtf(dist);
        *depth = radius - dist;
        normal[0] = diff[0] / dist;
        normal[1] = diff[1] / dist;
        normal[2] = diff[2] / dist;
        point[0] = a->pos[0] + normal[0] * (b->radius - *depth * 0.5f);
        point[1] = a->pos[1] + normal[1] * (b->radius - *depth * 0.5f);
        point[2] = a->pos[2] + normal[2] * (b->radius - *depth * 0.5f);
        sceVu0Normalize(normal, normal);
        return 1;
    }
    return 0;
}

/* Both move; time: the part of the way until they touch, 0 when they do already. It can be above 1. */
s32 ColSphere_VsMovingSphere(ColSphere *a, ColSphere *b, f32 *moveA, f32 *moveB, f32 *time) {
    VuVec diff;
    VuVec move;
    f32 radius;
    f32 c, speed, slope, discr;

    sceVu0SubVector(diff, b->pos, a->pos);
    sceVu0SubVector(move, moveB, moveA);
    radius = b->radius + a->radius;
    c = sceVu0InnerProduct(diff, diff) - radius * radius;
    if (c < 0.0f) {
        *time = 0.0f;
        return 1;
    }
    speed = sceVu0InnerProduct(move, move);
    if (speed < SPEED_MIN) {
        return 0;
    }
    slope = sceVu0InnerProduct(move, diff);
    if (slope >= 0.0f) {
        return 0;
    }
    discr = slope * slope - speed * c;
    if (discr < 0.0f) {
        return 0;
    }
    *time = (-slope - sqrtf(discr)) / speed;
    return 1;
}

/* Moves both apart by the same way until there is a small gap. normal: from a to b. */
s32 ColSphere_PushApart(ColSphere *a, ColSphere *b, f32 *posA, f32 *posB, f32 *normal) {
    f32 dist;
    f32 sum;
    f32 way;

    sceVu0SubVector(normal, b->pos, a->pos);
    dist = sqrtf(sceVu0InnerProduct(normal, normal));
    way = dist;
    if (way != 0.0f) {
        f32 inv = 1.0f / way;

        normal[0] *= inv;
        normal[1] *= inv;
        normal[2] *= inv;
        normal[3] = 1.0f;
    } else {
        normal[0] = 1.0f;
        normal[1] = 0.0f;
        normal[2] = 0.0f;
        normal[3] = 1.0f;
    }
    sum = a->radius + b->radius;
    if (sum < dist && ABS(dist - sum) > GAP) {
        return 0;
    }
    way = (sum - dist) * 0.5f + GAP;
    posA[0] = a->pos[0] - normal[0] * way;
    posA[1] = a->pos[1] - normal[1] * way;
    posA[2] = a->pos[2] - normal[2] * way;
    posB[0] = b->pos[0] + normal[0] * way;
    posB[1] = b->pos[1] + normal[1] * way;
    posB[2] = b->pos[2] + normal[2] * way;
    return 1;
}

/*
 * Square of the distance to a triangle; u and v: the nearest point is vert[0] + u * (side to vert[1]) + v * (side to
 * vert[2]). The plane is divided into seven parts by the lines of the sides. After Eberly's method.
 */
f32 ColTri_GetDistSq(f32 *point, ColTri *tri, f32 *u, f32 *v) {
    VuVec side0;
    VuVec side1;
    VuVec diff;
    f32 a00, a01, a11, b0, b1, c;
    f32 det, s, t, dist;

    sceVu0SubVector(side0, tri->vert[1], tri->vert[0]);
    sceVu0SubVector(side1, tri->vert[2], tri->vert[0]);
    sceVu0SubVector(diff, tri->vert[0], point);
    a00 = sceVu0InnerProduct(side0, side0);
    a01 = sceVu0InnerProduct(side0, side1);
    a11 = sceVu0InnerProduct(side1, side1);
    b0 = sceVu0InnerProduct(diff, side0);
    b1 = sceVu0InnerProduct(diff, side1);
    c = sceVu0InnerProduct(diff, diff);
    det = ABS(a00 * a11 - a01 * a01);
    s = a01 * b1 - a11 * b0;
    t = a01 * b0 - a00 * b1;
    if (ABS(det) < 1e-9f) {
        return 100000000.0f;
    }
    if (s + t <= det) {
        if (s < 0.0f) {
            if (t < 0.0f) {
                if (b0 < 0.0f) {
                    t = 0.0f;
                    if (-b0 >= a00) {
                        s = 1.0f;
                        dist = a00 + 2.0f * b0 + c;
                    } else {
                        s = -b0 / a00;
                        dist = b0 * s + c;
                    }
                } else {
                    s = 0.0f;
                    if (b1 >= 0.0f) {
                        t = 0.0f;
                        dist = c;
                    } else if (-b1 >= a11) {
                        t = 1.0f;
                        dist = a11 + 2.0f * b1 + c;
                    } else {
                        t = -b1 / a11;
                        dist = b1 * t + c;
                    }
                }
            } else {
                s = 0.0f;
                if (b1 >= 0.0f) {
                    t = 0.0f;
                    dist = c;
                } else if (-b1 >= a11) {
                    t = 1.0f;
                    dist = a11 + 2.0f * b1 + c;
                } else {
                    t = -b1 / a11;
                    dist = b1 * t + c;
                }
            }
        } else if (t < 0.0f) {
            t = 0.0f;
            if (b0 >= 0.0f) {
                s = 0.0f;
                dist = c;
            } else if (-b0 >= a00) {
                s = 1.0f;
                dist = a00 + 2.0f * b0 + c;
            } else {
                s = -b0 / a00;
                dist = b0 * s + c;
            }
        } else {
            f32 inv = 1.0f / det;

            s *= inv;
            t *= inv;
            dist = s * (a00 * s + a01 * t + 2.0f * b0) + t * (a01 * s + a11 * t + 2.0f * b1) + c;
        }
    } else {
        f32 from, to, num, den;

        if (s < 0.0f) {
            from = a01 + b0;
            to = a11 + b1;
            if (to > from) {
                num = to - from;
                den = a00 - 2.0f * a01 + a11;
                if (num >= den) {
                    s = 1.0f;
                    t = 0.0f;
                    dist = a00 + 2.0f * b0 + c;
                } else {
                    s = num / den;
                    t = 1.0f - s;
                    dist = s * (a00 * s + a01 * t + 2.0f * b0) + t * (a01 * s + a11 * t + 2.0f * b1) + c;
                }
            } else {
                s = 0.0f;
                if (to <= 0.0f) {
                    t = 1.0f;
                    dist = a11 + 2.0f * b1 + c;
                } else if (b1 >= 0.0f) {
                    t = 0.0f;
                    dist = c;
                } else {
                    t = -b1 / a11;
                    dist = b1 * t + c;
                }
            }
        } else if (t < 0.0f) {
            from = a01 + b1;
            to = a00 + b0;
            if (to > from) {
                num = to - from;
                den = a00 - 2.0f * a01 + a11;
                if (num >= den) {
                    t = 1.0f;
                    s = 0.0f;
                    dist = a11 + 2.0f * b1 + c;
                } else {
                    t = num / den;
                    s = 1.0f - t;
                    dist = s * (a00 * s + a01 * t + 2.0f * b0) + t * (a01 * s + a11 * t + 2.0f * b1) + c;
                }
            } else {
                t = 0.0f;
                if (to <= 0.0f) {
                    s = 1.0f;
                    dist = a00 + 2.0f * b0 + c;
                } else if (b0 >= 0.0f) {
                    s = 0.0f;
                    dist = c;
                } else {
                    s = -b0 / a00;
                    dist = b0 * s + c;
                }
            }
        } else {
            num = a11 + b1 - a01 - b0;
            if (num <= 0.0f) {
                s = 0.0f;
                t = 1.0f;
                dist = a11 + 2.0f * b1 + c;
            } else {
                den = a00 - 2.0f * a01 + a11;
                if (num >= den) {
                    s = 1.0f;
                    t = 0.0f;
                    dist = a00 + 2.0f * b0 + c;
                } else {
                    s = num / den;
                    t = 1.0f - s;
                    dist = s * (a00 * s + a01 * t + 2.0f * b0) + t * (a01 * s + a11 * t + 2.0f * b1) + c;
                }
            }
        }
    }
    if (u != NULL) {
        *u = s;
    }
    if (v != NULL) {
        *v = t;
    }
    return ABS(dist);
}

void ColTri_GetPoint(f32 *out, ColTri *tri, f32 u, f32 v) {
    VuVec side0;
    VuVec side1;

    sceVu0SubVector(side0, tri->vert[1], tri->vert[0]);
    sceVu0ScaleVector(side0, side0, u);
    sceVu0AddVector(side0, side0, tri->vert[0]);
    sceVu0SubVector(side1, tri->vert[2], tri->vert[0]);
    sceVu0ScaleVector(side1, side1, v);
    sceVu0AddVector(out, side0, side1);
}

s32 ColSphere_VsTri(f32 *point, ColSphere *sphere, ColTri *tri) {
    f32 u;
    f32 v;

    if (ColTri_GetDistSq(sphere->pos, tri, &u, &v) > sphere->radiusSq) {
        return 0;
    }
    ColTri_GetPoint(point, tri, u, v);
    return 1;
}

f32 Vec_GetDist(f32 *a, f32 *b) {
    f32 result;

    COL_DIST(result, a, b);
    return result;
}
