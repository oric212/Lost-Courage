#include "common.h"
#include "gfx/col.h"

/* Tests of a box along the axes against a box, a ray and a segment. */

#define ABS(x) __builtin_fabsf(x)
#define NEAR 0.001f
#define SEG_NEAR 1.1754944e-36f /* 1.1754944e-38, the smallest number, was probably meant */

s32 ColBox_VsBox(ColBox *a, ColBox *b) {
    if (a->min[0] > b->max[0]) {
        return 0;
    }
    if (a->max[0] < b->min[0]) {
        return 0;
    }
    if (a->min[1] > b->max[1]) {
        return 0;
    }
    if (a->max[1] < b->min[1]) {
        return 0;
    }
    if (a->min[2] > b->max[2]) {
        return 0;
    }
    if (a->max[2] < b->min[2]) {
        return 0;
    }
    return 1;
}

#define SIDE_RIGHT 0
#define SIDE_LEFT 1
#define SIDE_MIDDLE 2

/* Where a ray enters the box, after Woo's method in "Graphics Gems". The ray has no end. */
s32 ColBox_VsRay(ColBox *box, ColRay *ray, f32 *point) {
    s8 side[3];
    f32 time[3];
    f32 plane[3];
    s32 i;
    s32 which;
    s32 isInside = 1;

    for (i = 0; i < 3; i++) {
        if (ray->from[i] < box->min[i]) {
            side[i] = SIDE_LEFT;
            plane[i] = box->min[i];
            isInside = 0;
        } else if (ray->from[i] > box->max[i]) {
            side[i] = SIDE_RIGHT;
            plane[i] = box->max[i];
            isInside = 0;
        } else {
            side[i] = SIDE_MIDDLE;
        }
    }
    if (isInside) {
        point[0] = ray->from[0];
        point[1] = ray->from[1];
        point[2] = ray->from[2];
        point[3] = 1.0f;
        return 1;
    }
    for (i = 0; i < 3; i++) {
        if (side[i] != SIDE_MIDDLE && ray->dir[i] != 0.0f) {
            time[i] = (plane[i] - ray->from[i]) / ray->dir[i];
        } else {
            time[i] = -1.0f;
        }
    }
    which = 0;
    for (i = 1; i < 3; i++) {
        if (time[which] < time[i]) {
            which = i;
        }
    }
    if (time[which] < 0.0f) {
        return 0;
    }
    for (i = 0; i < 3; i++) {
        if (which != i) {
            point[i] = ray->from[i] + time[which] * ray->dir[i];
            if (point[i] < box->min[i] && ABS(box->min[i] - point[i]) > NEAR) {
                return 0;
            }
            if (point[i] > box->max[i] && ABS(point[i] - box->max[i]) > NEAR) {
                return 0;
            }
        } else {
            point[i] = plane[i];
        }
    }
    return 1;
}

/* Looks for an axis that separates the two. */
s32 ColBox_VsSeg(ColBox *box, ColSeg *seg) {
    VuVec center;
    VuVec half;
    VuVec mid;
    VuVec dir; /* from the middle of the segment to its end */
    f32 x, y, z;

    ColBox_GetCenter(box, center);
    ColBox_GetHalf(box, half);
    ColSeg_GetMiddle(seg, mid);
    sceVu0SubVector(dir, seg->to, mid);
    sceVu0SubVector(mid, mid, center);
    x = ABS(dir[0]);
    if (ABS(mid[0]) > half[0] + x) {
        return 0;
    }
    y = ABS(dir[1]);
    if (ABS(mid[1]) > half[1] + y) {
        return 0;
    }
    z = ABS(dir[2]);
    if (ABS(mid[2]) > half[2] + z) {
        return 0;
    }
    x += SEG_NEAR;
    y += SEG_NEAR;
    z += SEG_NEAR;
    if (ABS(mid[1] * dir[2] - mid[2] * dir[1]) > half[1] * z + half[2] * y) {
        return 0;
    }
    if (ABS(mid[2] * dir[0] - mid[0] * dir[2]) > half[0] * z + half[2] * x) {
        return 0;
    }
    if (ABS(mid[0] * dir[1] - mid[1] * dir[0]) > half[0] * y + half[1] * x) {
        return 0;
    }
    return 1;
}
