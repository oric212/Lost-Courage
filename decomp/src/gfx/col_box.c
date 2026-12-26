#include "common.h"
#include "gfx/col.h"

/* Boxes along the axes, for the collision tests. */

#define BOX_FAR 1e10f
#define SIZE_MIN 0.000001f

/* Makes the box empty: every point that is added then moves its sides. */
void ColBox_Clear(ColBox *box) {
    box->min[0] = BOX_FAR;
    box->min[1] = BOX_FAR;
    box->min[2] = BOX_FAR;
    box->max[0] = -box->min[0];
    box->max[1] = -box->min[1];
    box->max[2] = -box->min[2];
}

void ColBox_Set(ColBox *box, f32 *center, f32 *half) {
    box->min[0] = center[0] - half[0];
    box->min[1] = center[1] - half[1];
    box->min[2] = center[2] - half[2];
    box->max[0] = center[0] + half[0];
    box->max[1] = center[1] + half[1];
    box->max[2] = center[2] + half[2];
}

#define ADD_POINT(axis) \
    if (point[axis] < box->min[axis]) { \
        box->min[axis] = point[axis]; \
    } \
    if (point[axis] > box->max[axis]) { \
        box->max[axis] = point[axis]; \
    }

/* Also sets the fourth value of the point to 1. */
void ColBox_AddPointW1(ColBox *box, f32 *point) {
    ADD_POINT(0);
    ADD_POINT(1);
    ADD_POINT(2);
    point[3] = 1.0f;
}

void ColBox_AddPoint(ColBox *box, f32 *point) {
    ADD_POINT(0);
    ADD_POINT(1);
    ADD_POINT(2);
}

void ColBox_GetCenter(ColBox *box, f32 *center) {
    center[0] = (box->max[0] + box->min[0]) * 0.5f;
    center[1] = (box->max[1] + box->min[1]) * 0.5f;
    center[2] = (box->max[2] + box->min[2]) * 0.5f;
    center[3] = 1.0f;
}

void ColBox_GetHalf(ColBox *box, f32 *half) {
    half[0] = (box->max[0] - box->min[0]) * 0.5f;
    half[1] = (box->max[1] - box->min[1]) * 0.5f;
    half[2] = (box->max[2] - box->min[2]) * 0.5f;
    half[3] = 1.0f;
}

void ColBox_GetSize(ColBox *box, f32 *size) {
    size[0] = box->max[0] - box->min[0];
    size[1] = box->max[1] - box->min[1];
    size[2] = box->max[2] - box->min[2];
    size[3] = 1.0f;
}

/* 1 when the box has a size on every axis. */
s32 ColBox_IsValid(ColBox *box) {
    if (box->max[0] < box->min[0] + SIZE_MIN || box->max[1] < box->min[1] + SIZE_MIN ||
        box->max[2] < box->min[2] + SIZE_MIN) {
        return 0;
    }
    return 1;
}

s32 ColBox_HasPoint(ColBox *box, f32 *point) {
    if (point[0] > box->max[0]) {
        return 0;
    }
    if (point[0] < box->min[0]) {
        return 0;
    }
    if (point[1] > box->max[1]) {
        return 0;
    }
    if (point[1] < box->min[1]) {
        return 0;
    }
    if (point[2] > box->max[2]) {
        return 0;
    }
    if (point[2] < box->min[2]) {
        return 0;
    }
    return 1;
}
