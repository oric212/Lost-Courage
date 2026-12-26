#ifndef GFX_CAMERA_H
#define GFX_CAMERA_H

#include "sys/vu0.h"

/* What a camera sees, for quick tests (0x180 in a Camera). */
typedef struct {
    f32 posX; /* the eye on the ground */
    f32 posZ;
    f32 nearX[2]; /* sides of the field seen from above: x, then z */
    f32 farX;
    f32 nearZ[2];
    f32 farZ;
    VuVec plane[5]; /* 0x20: left, right, top, bottom, front (guess); w: the distance */
} CameraField; /* 0x70 */

typedef struct {
    VuMtx view;     /* from the world to the view */
    VuMtx proj;     /* 0x40: from the view to the screen */
    VuMtx clip;     /* 0x80: from the view to the clipping cube */
    VuMtx toGs;     /* 0xC0: from the cube to the screen */
    VuMtx toScreen; /* 0x100: view and proj */
    VuMtx toClip;   /* 0x140: view and clip */
    CameraField field; /* 0x180 */
    VuVec pos;      /* 0x1F0 */
    s32 left;       /* 0x200: the part of the screen that is drawn to */
    s32 right;
    s32 top;
    s32 bottom;
    VuVec size;     /* 0x210: width and height of the drawing area, nearest and farthest place */
    f32 unk220;     /* the same number as aspectY */
    f32 dist;       /* 0x224: from the eye to the screen */
    f32 aspectX;
    f32 aspectY;
    f32 centerX;    /* 0x230 */
    f32 centerY;
    f32 minZ;
    f32 maxZ;
    f32 nearZ;      /* 0x240 */
    f32 farZ;
    f32 zoom;       /* 0x248 (guess) */
} Camera; /* 0x250 */

void Camera_MakeProj(Camera *camera);
void Camera_MakeField(Camera *camera, f32 *pos);
void Camera_UseView(Camera *camera);
void Camera_Use(Camera *camera, f32 *pos);
void Camera_Load(Camera *camera);
void Camera_SetProj(Camera *camera, f32 *size, f32 dist, f32 aspectX, f32 aspectY, f32 centerX, f32 centerY, f32 minZ,
                    f32 maxZ, f32 nearZ, f32 farZ, f32 zoom);
#ifdef BT2_PC
void Camera_FollowShape(Camera *camera, f32 aspect); /* after widescreen was turned on or off */
#endif
f32 Camera_GetDepth(f32 *pos);
s32 Camera_IsOnScreen(Camera *camera, f32 *pos);

extern Camera *gCamera; /* the one in use */

#endif
