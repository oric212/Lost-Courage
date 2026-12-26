#include "common.h"
#include "pc_settings.h"
#include "gfx/camera.h"

/* The camera's matrices: projection, limits of what it sees, loading them into the vector unit. */

#define SCREEN_CENTER 2048.0f

#define SCREEN_LEFT 1792.0f /* the visible part begins here */
#define SCREEN_TOP 1824.0f

Camera *gCamera = NULL;

void Mtx24_Set(VuMtx mtx); /* loads the matrix to the screen */
void Mtx20_Set(VuMtx mtx); /* loads the matrix to the clipping cube */
void Mtx24_SetProduct(VuMtx a, VuMtx b);
void Mtx24_Get(VuMtx mtx);
void Mtx20_SetProduct(VuMtx a, VuMtx b);
void Mtx20_Get(VuMtx mtx);

void Camera_MakeProj(Camera *camera) {
    VuMtx mtx;
    f32 width;
    f32 height;
    f32 shift;
    f32 depth;
    f32 x;
    f32 y;

    width = camera->nearZ * camera->size[0] / camera->dist;
    height = camera->nearZ * camera->size[1] / camera->dist;
    shift = (-camera->maxZ * camera->nearZ + camera->minZ * camera->farZ) / (camera->farZ - camera->nearZ);
    depth = camera->farZ * camera->nearZ * (camera->maxZ - camera->minZ) / (camera->farZ - camera->nearZ);
    x = (camera->centerX - SCREEN_CENTER) / (camera->size[0] * camera->aspectX);
    y = (camera->centerY - SCREEN_CENTER) / (camera->size[1] * camera->aspectY);

    sceVu0UnitMatrix(camera->proj);
    camera->proj[0][0] = camera->dist * camera->zoom;
    camera->proj[1][1] = camera->dist * camera->zoom;
    camera->proj[2][2] = 0.0f;
    camera->proj[3][3] = 0.0f;
    camera->proj[3][2] = 1.0f;
    camera->proj[2][3] = 1.0f;
    sceVu0UnitMatrix(mtx);
    mtx[0][0] = camera->aspectX;
    mtx[1][1] = camera->aspectY;
    mtx[2][2] = depth;
    mtx[3][0] = camera->centerX;
    mtx[3][1] = camera->centerY;
    mtx[3][2] = shift;
    sceVu0MulMatrix(camera->proj, mtx, camera->proj);

    sceVu0UnitMatrix(camera->clip);
    camera->clip[0][0] = 2.0f * camera->nearZ / (width + width) * camera->zoom;
    camera->clip[1][1] = 2.0f * camera->nearZ / (height + height) * camera->zoom;
    camera->clip[2][2] = (camera->farZ + camera->nearZ) / (camera->farZ - camera->nearZ);
    camera->clip[3][2] = camera->farZ * camera->nearZ * -2.0f / (camera->farZ - camera->nearZ);
    camera->clip[2][3] = 1.0f;
    camera->clip[3][3] = 0.0f;
    sceVu0UnitMatrix(mtx);
    mtx[3][0] = x;
    mtx[3][1] = y;
    sceVu0MulMatrix(camera->clip, mtx, camera->clip);

    sceVu0UnitMatrix(camera->toGs);
    camera->toGs[0][0] = camera->dist * camera->aspectX * width / camera->nearZ;
    camera->toGs[1][1] = camera->dist * camera->aspectY * height / camera->nearZ;
    camera->toGs[2][2] = (camera->minZ - camera->maxZ) * 0.5f;
    camera->toGs[3][0] = SCREEN_CENTER;
    camera->toGs[3][1] = SCREEN_CENTER;
    camera->toGs[3][2] = (camera->maxZ + camera->minZ) * 0.5f;
    camera->toGs[3][3] = 1.0f;
}

/* The direction (a, b) with length 1. */
static __inline__ void Camera_GetNormal(f32 a, f32 b, f32 *outA, f32 *outB) {
    f32 scale = 1.0f / sqrtf(a * a + b * b);

    *outB = scale * b;
    *outA = scale * a;
}

void Camera_MakeField(Camera *camera, f32 *pos) {
    CameraField *field = &camera->field;
    VuMtx mtx;
    f32 rate;
    f32 dist;
    f32 x;
    f32 y;
    s32 i;

    sceVu0CopyVector(camera->pos, pos);
    dist = camera->dist;
    if (camera->size[0] < 2046.0f) {
        rate = dist / 1200.0f;
    } else {
        rate = dist / 512.0f;
    }
    Camera_GetNormal(rate, 1.0f, &x, &y);
    field->plane[0][0] = x;
    field->plane[0][1] = 0.0f;
    field->plane[0][2] = y;
    field->plane[0][3] = 1.0f;
    field->plane[1][0] = -x;
    field->plane[1][1] = 0.0f;
    field->plane[1][2] = y;
    field->plane[1][3] = 1.0f;
    Camera_GetNormal(rate, 0.75f, &y, &x);
    field->plane[2][0] = 0.0f;
    field->plane[2][1] = y;
    field->plane[2][2] = x;
    field->plane[2][3] = 1.0f;
    field->plane[3][0] = 0.0f;
    field->plane[3][1] = -y;
    field->plane[3][2] = x;
    field->plane[3][3] = 1.0f;
    field->plane[4][0] = 0.0f;
    field->plane[4][1] = 0.0f;
    field->plane[4][2] = 1.0f;
    field->plane[4][3] = 1.0f;

    sceVu0InversMatrix(mtx, camera->view);
    mtx[3][0] = 0.0f;
    mtx[3][1] = 0.0f;
    mtx[3][2] = 0.0f;
    for (i = 0; i < 5; i++) {
        sceVu0ApplyMatrix(field->plane[i], mtx, field->plane[i]);
        field->plane[i][3] = -sceVu0InnerProduct(field->plane[i], pos);
    }
    field->plane[4][3] -= 0.3f;

    {
        VuVec down = {0.0f, -1.0f, 0.0f, 1.0f};
        VuVec normal;
        VuVec side;

        field->posX = pos[0];
        field->posZ = pos[2];
        normal[0] = field->plane[0][0];
        normal[1] = 0.0f;
        normal[2] = field->plane[0][2];
        normal[3] = 1.0f;
        sceVu0OuterProduct(side, normal, down);
        sceVu0Normalize(side, side);
        field->nearX[0] = -side[0];
        field->nearZ[0] = -side[2];
        normal[0] = field->plane[1][0];
        normal[1] = 0.0f;
        normal[2] = field->plane[1][2];
        normal[3] = 1.0f;
        sceVu0OuterProduct(side, normal, down);
        sceVu0Normalize(side, side);
        field->nearX[1] = side[0];
        field->nearZ[1] = side[2];
        field->farX = field->plane[4][0];
        field->farZ = field->plane[4][2];
    }
}

void Camera_UseView(Camera *camera) {
    Mtx24_SetProduct(camera->proj, camera->view);
    Mtx24_Get(camera->toScreen);
    Mtx20_SetProduct(camera->clip, camera->view);
    Mtx20_Get(camera->toClip);
    gCamera = camera;
}

void Camera_Use(Camera *camera, f32 *pos) {
    Mtx24_SetProduct(camera->proj, camera->view);
    Mtx24_Get(camera->toScreen);
    Mtx20_SetProduct(camera->clip, camera->view);
    Mtx20_Get(camera->toClip);
    Camera_MakeField(camera, pos);
    gCamera = camera;
}

void Camera_Load(Camera *camera) {
    Mtx24_Set(camera->toScreen);
    Mtx20_Set(camera->toClip);
    gCamera = camera;
}

void Camera_SetProj(Camera *camera, f32 *size, f32 dist, f32 aspectX, f32 aspectY, f32 centerX, f32 centerY, f32 minZ,
                    f32 maxZ, f32 nearZ, f32 farZ, f32 zoom) {
    camera->size[0] = size[0];
    camera->size[1] = size[1];
    camera->size[2] = size[2];
    camera->size[3] = size[3];
    camera->dist = dist;
    camera->aspectX = aspectX;
    camera->aspectY = aspectY;
    camera->centerX = centerX;
    camera->centerY = centerY;
    camera->minZ = minZ;
    camera->maxZ = maxZ;
    camera->nearZ = nearZ;
    camera->farZ = farZ;
    camera->zoom = zoom;
    if (camera->aspectX > WIDE_OR(0.75f, 1.0f)) {
        camera->aspectY = camera->aspectY / camera->aspectX;
        camera->aspectX = WIDE_OR(0.75f, 1.0f);
    }
    if (camera->aspectY > WIDE_OR(0.75f, 1.0f)) {
        camera->aspectX = camera->aspectX / camera->aspectY;
        camera->aspectY = WIDE_OR(0.75f, 1.0f);
    }
    Camera_MakeProj(camera);
}

#ifdef BT2_PC
/*
 * The player may turn widescreen on or off in the middle of a fight, but a camera keeps the shape that Camera_SetProj
 * gave it. This gives it the present one; `aspect` is the number its owner would pass now. The larger of a camera's two
 * scales is always the one in the `lui` at 0x25B694, so it tells with which shape the camera was made.
 */
void Camera_FollowShape(Camera *camera, f32 aspect) {
    f32 largest = WIDE_OR(0.75f, 1.0f);
    f32 now = camera->aspectX > camera->aspectY ? camera->aspectX : camera->aspectY;
    f32 to = WIDE_OR(577.33191f, 433.0f);

    if (now == largest || !(now > 0.0f)) {
        return;
    }
    Camera_SetProj(camera, camera->size, to, 1.0f, aspect, camera->centerX, camera->centerY, camera->minZ, camera->maxZ,
                   camera->nearZ, camera->farZ, camera->zoom);
}
#endif

f32 Camera_GetDepth(f32 *pos) {
    Camera *camera = gCamera;

    return camera->field.plane[4][0] * pos[0] + camera->field.plane[4][1] * pos[1] + camera->field.plane[4][2] * pos[2] +
           camera->field.plane[4][3];
}

s32 Camera_IsOnScreen(Camera *camera, f32 *pos) {
    VuVec screen;
    f32 rate;
    s32 isOn;

    sceVu0ApplyMatrix(screen, camera->toScreen, pos);
    rate = 1.0f / screen[3];
    screen[0] *= rate;
    screen[1] *= rate;
    screen[2] *= rate;
    screen[0] -= SCREEN_LEFT;
    screen[1] -= SCREEN_TOP;
    isOn = 0;
    if (!(screen[2] < 0.0f || screen[0] < camera->left || screen[0] > camera->right || screen[1] < camera->top ||
          screen[1] > camera->bottom)) {
        isOn = 1;
    }
    return isOn;
}
