#include "common.h"
#include "gfx/col.h"

/* A sphere that moves, a segment, a ray, and what they hit. */

#define ABS(x) __builtin_fabsf(x)
#define NONE 3.4028233e38f

/* Where the line p, q crosses the line a, b on a plane; 0 when they are parallel. */
s32 ColLine2_Cross(f32 *p, f32 *q, f32 *a, f32 *b, f32 *time) {
    VuVec d;
    VuVec e;
    f32 det;

    d[0] = q[0] - p[0];
    d[1] = q[1] - p[1];
    e[0] = a[0] - b[0];
    e[1] = a[1] - b[1];
    det = e[1] * d[0] - e[0] * d[1];
    if (det == 0.0f) {
        return 0;
    }
    if (time != NULL) {
        *time = (e[0] * (p[1] - a[1]) - e[1] * (p[0] - a[0])) / det;
    }
    return 1;
}

#define HIT_NONE -1
#define HIT_FACE 0
#define HIT_CORNER 1
#define HIT_EDGE 2

/* point: the middle of the sphere when it touches; time: the way until then. */
s32 ColSweep_VsTri(ColSweep *sweep, ColTri *tri, f32 *point, f32 *time) {
    VuVec normal;
    VuVec dir;
    VuVec plane;
    f32 best;
    f32 dist;
    s32 hit;
    s32 i;

    sceVu0CopyVector(dir, sweep->dir);
    if (sceVu0InnerProduct(dir, tri->normal) > -0.001f) {
        return 0;
    }
    best = NONE;
    sceVu0CopyVector(plane, tri->normal);
    plane[3] = -plane[3];
    hit = HIT_NONE;
    dist = sceVu0InnerProduct(plane, sweep->start.pos) + plane[3];
    if (dist < -sweep->start.radius) {
        return 0;
    }
    {
        VuVec at;
        VuVec back;
        VuVec diff;
        s32 num;
        f32 t0, t1;

        if (dist > sweep->start.radius) {
            f32 slope;

            dist -= sweep->start.radius;
            slope = sceVu0InnerProduct(tri->normal, dir);
            if (slope != 0.0f) {
                f32 t = -dist / slope;

                at[0] = sweep->start.pos[0] + dir[0] * t;
                at[1] = sweep->start.pos[1] + dir[1] * t;
                at[2] = sweep->start.pos[2] + dir[2] * t;
                at[3] = 1.0f;
                if (ColTri_HasPoint(tri, at) && t < best) {
                    sceVu0CopyVector(normal, tri->normal);
                    best = t;
                    hit = HIT_FACE;
                }
            }
        }
        for (i = 0; i < 3; i++) {
            t1 = t0 = NONE;
            sceVu0CopyVector(at, tri->vert[i]);
            sceVu0SubVector(back, at, dir);
            sceVu0SubVector(diff, back, at);
            if (ColSphere_VsLine(&sweep->start, at, back, &num, &t0, &t1)) {
                f32 t = t0;

                if (t1 < t0) {
                    t = t1;
                }
                if (!(t < 0.0f) && t < best) {
                    VuVec touch;

                    best = t;
                    touch[0] = at[0] + diff[0] * best;
                    touch[1] = at[1] + diff[1] * best;
                    touch[2] = at[2] + diff[2] * best;
                    hit = HIT_CORNER;
                    sceVu0SubVector(normal, sweep->start.pos, touch);
                }
            }
        }
    }
    for (i = 0; i < 3; i++) {
        VuVec a;
        VuVec b;
        VuVec side; /* the plane through the edge along the way */
        VuVec third;
        s32 u = 0;
        s32 v = 1;
        s32 next;
        f32 height;

        sceVu0CopyVector(a, tri->vert[i]);
        next = i + 1;
        if (next == 3) {
            next = 0;
        }
        sceVu0CopyVector(b, tri->vert[next]);
        sceVu0SubVector(third, b, dir);
        ColPlane_Set(side, a, b, third);
        height = sceVu0InnerProduct(side, sweep->start.pos) + side[3];
        if (height > sweep->start.radius || height < -sweep->start.radius) {
            continue;
        }
        {
            VuVec center;
            VuVec near;
            VuVec out;
            VuVec at;
            VuVec to;
            f32 p[4], q[4], c[4], d[4];
            VuVec touch;
            VuVec fromA;
            VuVec fromB;
            f32 t;
            f32 x, y, z;
            f32 radius = sqrtf(sweep->start.radius * sweep->start.radius - height * height);

            ColPlane_Project(center, side, sweep->start.pos);
            ColLine_GetDist(center, a, b, near);
            sceVu0SubVector(out, near, center);
            sceVu0Normalize(out, out);
            at[0] = out[0] * radius + center[0];
            at[1] = out[1] * radius + center[1];
            at[2] = out[2] * radius + center[2];
            x = ABS(side[0]);
            y = ABS(side[1]);
            z = ABS(side[2]);
            if (x > y && x > z) {
                u = 1;
                v = 2;
            } else if (y > z) {
                u = 0;
                v = 2;
            }
            sceVu0AddVector(to, at, dir);
            p[0] = at[u];
            p[1] = at[v];
            q[0] = to[u];
            q[1] = to[v];
            c[0] = a[u];
            c[1] = a[v];
            d[0] = b[u];
            d[1] = b[v];
            if (ColLine2_Cross(p, q, c, d, &t) && !(t < 0.0f)) {
                touch[0] = at[0] + dir[0] * t;
                touch[1] = at[1] + dir[1] * t;
                touch[2] = at[2] + dir[2] * t;
                sceVu0SubVector(fromA, a, touch);
                sceVu0SubVector(fromB, b, touch);
                if (!(sceVu0InnerProduct(fromA, fromB) > 0.0f) && !(t > best)) {
                    best = t;
                    sceVu0SubVector(normal, sweep->start.pos, at);
                    hit = HIT_EDGE;
                }
            }
        }
    }
    if (hit != HIT_NONE) {
        point[0] = sweep->path.from[0] + best * dir[0];
        point[1] = sweep->path.from[1] + best * dir[1];
        point[2] = sweep->path.from[2] + best * dir[2];
        *time = best;
    }
    return hit != HIT_NONE;
}

/* The segment comes from the front of the triangle. */
s32 ColSeg_VsTri(ColSeg *seg, ColTri *tri, f32 *point, f32 *time) {
    VuVec ab;
    VuVec ac;
    VuVec normal;
    VuVec back;
    VuVec cross;
    VuVec start;
    f32 det;
    f32 v, w, u;
    f32 inv;

    sceVu0SubVector(ab, tri->vert[1], tri->vert[0]);
    sceVu0SubVector(ac, tri->vert[2], tri->vert[0]);
    sceVu0SubVector(back, seg->from, seg->to);
    sceVu0OuterProduct(normal, ab, ac);
    det = sceVu0InnerProduct(back, normal);
    if (det <= 0.0f) {
        return 0;
    }
    sceVu0SubVector(start, seg->from, tri->vert[0]);
    *time = sceVu0InnerProduct(start, normal);
    if (*time < 0.0f) {
        return 0;
    }
    if (*time > det) {
        return 0;
    }
    sceVu0OuterProduct(cross, back, start);
    v = sceVu0InnerProduct(ac, cross);
    if (v < 0.0f || v > det) {
        return 0;
    }
    w = -sceVu0InnerProduct(ab, cross);
    if (w < 0.0f || v + w > det) {
        return 0;
    }
    inv = 1.0f / det;
    *time *= inv;
    v *= inv;
    w *= inv;
    u = 1.0f - v - w;
    point[0] = tri->vert[0][0] * u + tri->vert[1][0] * v + tri->vert[2][0] * w;
    point[1] = tri->vert[0][1] * u + tri->vert[1][1] * v + tri->vert[2][1] * w;
    point[2] = tri->vert[0][2] * u + tri->vert[1][2] * v + tri->vert[2][2] * w;
    point[3] = 1.0f;
    return 1;
}

#define TOUCH_POINT(len) \
    point[0] = sphere->pos[0] - normal[0] * sphere->radius; \
    point[1] = sphere->pos[1] - normal[1] * sphere->radius; \
    point[2] = sphere->pos[2] - normal[2] * sphere->radius; \
    *depth = sphere->radius - (len); \
    return 1

/* The direction in the box, turned into the scene. */
#define TURN_NORMAL() \
    normal[0] = dir[0] * obb->axis[0][0] + dir[1] * obb->axis[1][0] + dir[2] * obb->axis[2][0]; \
    normal[1] = dir[0] * obb->axis[0][1] + dir[1] * obb->axis[1][1] + dir[2] * obb->axis[2][1]; \
    normal[2] = dir[0] * obb->axis[0][2] + dir[1] * obb->axis[1][2] + dir[2] * obb->axis[2][2]

/*
 * The normals of the sides y and z are wrong in the original: all three parts come from the first one of the axis, and
 * the side y takes the sign of z.
 */
s32 ColSphere_VsObb(ColSphere *sphere, ColObb *obb, f32 *normal, f32 *point, f32 *depth) {
    VuVec diff;
    VuVec rest;
    VuVec at;
    VuVec dir;
    f32 signZ = 1.0f;
    f32 signY = 1.0f;
    f32 signX = 1.0f;
    f32 dist;

    sceVu0SubVector(diff, sphere->pos, obb->center);
    at[0] = diff[0] * obb->axis[0][0] + diff[1] * obb->axis[0][1] + diff[2] * obb->axis[0][2];
    at[1] = diff[0] * obb->axis[1][0] + diff[1] * obb->axis[1][1] + diff[2] * obb->axis[1][2];
    at[2] = diff[0] * obb->axis[2][0] + diff[1] * obb->axis[2][1] + diff[2] * obb->axis[2][2];
    sceVu0CopyVector(rest, at);
    if (rest[0] < 0.0f) {
        rest[0] = -rest[0];
        signX = -1.0f;
    }
    if (rest[1] < 0.0f) {
        rest[1] = -rest[1];
        signY = -1.0f;
    }
    if (rest[2] < 0.0f) {
        rest[2] = -rest[2];
        signZ = -1.0f;
    }
    rest[0] -= obb->half[0];
    rest[1] -= obb->half[1];
    rest[2] -= obb->half[2];
    if (rest[0] > sphere->radius || rest[1] > sphere->radius || rest[2] > sphere->radius) {
        return 0;
    }
    if (rest[0] < 0.0f) {
        if (rest[1] < 0.0f) {
            normal[0] = obb->axis[2][0] * signZ;
            normal[1] = obb->axis[2][0] * signZ;
            normal[2] = obb->axis[2][0] * signZ;
            TOUCH_POINT(rest[2]);
        } else if (rest[2] < 0.0f) {
            normal[0] = obb->axis[1][0] * signZ;
            normal[1] = obb->axis[1][0] * signZ;
            normal[2] = obb->axis[1][0] * signZ;
            TOUCH_POINT(rest[1]);
        } else {
            dist = rest[1] * rest[1] + rest[2] * rest[2];
            if (dist <= sphere->radius * sphere->radius) {
                f32 len = sqrtf(dist);

                dir[0] = 0.0f;
                dir[1] = signY * rest[1] / len;
                dir[2] = signZ * rest[2] / len;
                TURN_NORMAL();
                TOUCH_POINT(len);
            }
        }
    } else if (rest[1] < 0.0f) {
        if (rest[2] < 0.0f) {
            normal[0] = obb->axis[0][0] * signX;
            normal[1] = obb->axis[0][1] * signX;
            normal[2] = obb->axis[0][2] * signX;
            TOUCH_POINT(rest[0]);
        } else {
            dist = rest[0] * rest[0] + rest[2] * rest[2];
            if (dist <= sphere->radius * sphere->radius) {
                f32 len = sqrtf(dist);

                dir[0] = signX * rest[0] / len;
                dir[1] = 0.0f;
                dir[2] = signZ * rest[2] / len;
                TURN_NORMAL();
                TOUCH_POINT(len);
            }
        }
    } else if (rest[2] < 0.0f) {
        dist = rest[0] * rest[0] + rest[1] * rest[1];
        if (dist <= sphere->radius * sphere->radius) {
            f32 len = sqrtf(dist);

            dir[0] = signX * rest[0] / len;
            dir[1] = signY * rest[1] / len;
            dir[2] = 0.0f;
            TURN_NORMAL();
            TOUCH_POINT(len);
        }
    } else {
        dist = rest[0] * rest[0] + rest[1] * rest[1] + rest[2] * rest[2];
        if (dist <= sphere->radius * sphere->radius) {
            f32 len = sqrtf(dist);

            dir[0] = signX * rest[0] / len;
            dir[1] = signY * rest[1] / len;
            dir[2] = signZ * rest[2] / len;
            TURN_NORMAL();
            TOUCH_POINT(len);
        }
    }
    return 0;
}

s32 ColSphere_VsRay(ColSphere *sphere, ColRay *ray, f32 *time, f32 *point) {
    VuVec diff;
    f32 b;
    f32 c;
    f32 discr;

    sceVu0SubVector(diff, ray->from, sphere->pos);
    b = sceVu0InnerProduct(diff, ray->dir);
    c = sceVu0InnerProduct(diff, diff) - sphere->radius * sphere->radius;
    if (c > 0.0f && b > 0.0f) {
        return 0;
    }
    discr = b * b - c;
    if (discr < 0.0f) {
        return 0;
    }
    *time = -b - sqrtf(discr);
    if (*time < 0.0f) {
        *time = 0.0f;
    }
    point[0] = ray->from[0] + *time * ray->dir[0];
    point[1] = ray->from[1] + *time * ray->dir[1];
    point[2] = ray->from[2] + *time * ray->dir[2];
    point[3] = 1.0f;
    return 1;
}

/* The line through from and to; time 0 is at from, 1 at to. num: 1 when it only touches, otherwise 2. */
s32 ColSphere_VsLine(ColSphere *sphere, f32 *from, f32 *to, s32 *num, f32 *time0, f32 *time1) {
    f32 a, b, c, det;

    a = (to[0] - from[0]) * (to[0] - from[0]) + (to[1] - from[1]) * (to[1] - from[1]) +
        (to[2] - from[2]) * (to[2] - from[2]);
    b = 2.0f * ((to[0] - from[0]) * (from[0] - sphere->pos[0]) + (to[1] - from[1]) * (from[1] - sphere->pos[1]) +
                (to[2] - from[2]) * (from[2] - sphere->pos[2]));
    c = sphere->pos[0] * sphere->pos[0] + sphere->pos[1] * sphere->pos[1] + sphere->pos[2] * sphere->pos[2] +
        from[0] * from[0] + from[1] * from[1] + from[2] * from[2] -
        2.0f * (sphere->pos[0] * from[0] + sphere->pos[1] * from[1] + sphere->pos[2] * from[2]) -
        sphere->radius * sphere->radius;
    det = b * b - 4.0f * a * c;
    if (det < 0.0f) {
        return 0;
    }
    if (a == 0.0f) {
        a = 0.0001f;
    }
    if (det == 0.0f) {
        if (num != NULL) {
            *num = 1;
        }
        if (time0 != NULL) {
            *time0 = -b / (2.0f * a);
        }
        return 1;
    }
    if (num != NULL) {
        *num = 2;
    }
    if (time0 != NULL) {
        *time0 = (sqrtf(b * b - 4.0f * a * c) - b) / (2.0f * a);
    }
    if (time1 != NULL) {
        *time1 = (-b - sqrtf(b * b - 4.0f * a * c)) / (2.0f * a);
    }
    return 1;
}
