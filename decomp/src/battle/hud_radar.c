/* The round radar in the display of each side: both fighters, what is searched for, and what the camera sees. */
#include "common.h"
#include "battle/battle_hud.h"
#include "battle/battle_work.h"
#include "battle/hud_env.h"
#include "battle/hud_radar.h"
#include "gfx/sprite.h"
#include "sys/gs.h"
#include "sys/lib.h"
#include "sys/vu0.h"
#include "pc_settings.h"

f32 fabsf(f32 x); /* built in */

#define PI 3.1415926f
#define RADAR_SIZE 128
#define RADAR_RADIUS 36.0f
#define RADAR_CENTER 0x800
#define RADAR_TEX_ADDR 0x2A00
#define RADAR_CLUT_ADDR 0x2C00

#define GIF_TAG(flags, num) (((u64)(flags) << 56) | (num))
#define RADAR_COLOR(color, a) (((u64)0x3F800000 << 32) | ((u64)(a) << 24) | (color))

typedef struct {
    u8 unk0[0x9C0];
    VuVec pos;
    u8 unk9D0[0x18580 - 0x9D0];
} RadarChar; /* 0x18580 */

typedef struct {
    VuMtx view;
    u8 unk40[0x2C0];
} RadarView; /* 0x300 */

extern RadarView *gBattleView;
extern RadarChar **gCharaModels;
extern s32 gVecZeroPoint[];

void *VifList_Begin(void);
void VifList_End(u64 *end);
void Side_GetMotionAngles(s32 side, f32 *angles);
f32 Side_GetViewTurn(s32 side);
s32 Side_IsLockedOn(s32 side);
s32 Side_IsFrozen(s32 side);
s32 Side_IsInHitScene(s32 side);
s32 Side_IsInBeamStruggle(s32 side);
s32 Side_IsInClash(s32 side);
s32 Side_IsThrowing(s32 side);
s32 Side_StopsTime(s32 side);
s32 Side_SensesOther(s32 side);
s32 Side_IsInFastCombo(s32 side);
s32 Side_KeepsRadar(s32 side);
f32 Side_GetSearchAngle(s32 side);
f32 Side_GetNearDist(s32 side);
f32 Side_GetChargeRate(s32 side);
f32 Side_GetHitPower(s32 side);
s32 Side_IsSwitching(s32 side);
u32 DropItem_GetPos(f32 *pos, s32 side);
f32 Stage_GetInnerRadius(void);
s32 TexSize_GetLog2(s32 size);
void Cur_SetUnit(void);
void Cur_Move(f32 *offset);
void Cur_MoveTurn(void *order, f32 *angle);
void MtxStack_Push(void);
void MtxStack_Pop(s32 num);
void Cur_Store(VuMtx out);
void Cur_Mul(VuMtx mtx);
u64 *HudRadar_WriteField(u64 *pkt, HudRadar *radar, f32 scale, f32 *eyePos);

f32 Vec_GetDistanceSq(f32 *a, f32 *b) {
    f32 dist;

    __asm__ volatile("lqc2 $vf4, 0(%1)\n"
                     "lqc2 $vf5, 0(%2)\n"
                     "vsub.xyzw $vf6, $vf4, $vf5\n"
                     "vmul.xyz $vf7, $vf6, $vf6\n"
                     "vaddy.x $vf7, $vf7, $vf7y\n"
                     "vaddz.x $vf7, $vf7, $vf7z\n"
                     "qmfc2 $2, $vf7\n"
                     "mtc1 $2, %0"
                     : "=f"(dist)
                     : "r"(a), "r"(b)
                     : "$2");
    return dist;
}

void HudRadar_MakeViewMtx(VuMtx out, f32 *dir, f32 *pos) {
    VuVec up = { 0.0f, 1.0f, 0.0f, 1.0f };
    VuVec right;
    VuVec front;

    sceVu0Normalize(front, dir);
    sceVu0OuterProduct(right, front, up);
    sceVu0Normalize(right, right);
    sceVu0UnitMatrix(out);
    out[0][0] = right[0];
    out[0][1] = front[0];
    out[0][2] = up[0];
    out[1][0] = right[1];
    out[1][1] = front[1];
    out[1][2] = up[1];
    out[2][0] = right[2];
    out[2][1] = front[2];
    out[2][2] = up[2];
    out[3][0] = right[0] * pos[0] + right[1] * pos[1] + right[2] * pos[2];
    out[3][1] = front[0] * pos[0] + front[1] * pos[1] + front[2] * pos[2];
    out[3][2] = up[0] * pos[0] + up[1] * pos[1] + up[2] * pos[2];
    out[3][3] = 1.0f;
}

f32 HudRadar_GetSearchAngle(s32 side) {
    if (Side_IsLockedOn(side)) {
        return -Side_GetViewTurn(side);
    }
    return 0.0f;
}

/* What is behind the radar on the screen becomes its background. */
u64 *HudRadar_WriteBack(u64 *pkt) {
    SpriteRect rect;

    Sprite_GetLastRect(&rect);
    pkt[0] = GIF_TAG(0x10, 5);
    pkt[1] = 0xE;
    pkt += 2;
    pkt[0] = 0x3F80000080808080;
    pkt[1] = 1;
    pkt += 2;
    pkt[0] = 0x44;
    pkt[1] = GS_ALPHA_1;
    pkt += 2;
    pkt[0] = !(gGsState.frame & 1) ? 0xA64020E00 : 0xA64020000;
    pkt[1] = GS_TEX0_1;
    pkt += 2;
    pkt[0] = 0;
    pkt[1] = 0x3F;
    pkt += 2;
    pkt[0] = 0x116;
    pkt[1] = 0;
    pkt += 2;
    pkt[0] = 0x4400000000008001;
    pkt[1] = 0x5353;
    pkt += 2;
    pkt[0] = GS_UV((rect.x0 << 4) + 8, (rect.y0 << 4) + 8);
    pkt[1] = 0x7C007C00;
    pkt += 2;
    pkt[0] = GS_UV((rect.x1 << 4) + 8, (rect.y1 << 4) + 8);
    pkt[1] = 0x84008400;
    pkt += 2;
    return pkt;
}

/* Lines every 200 units, and a cross through the middle. */
u64 *HudRadar_WriteGrid(u64 *pkt, f32 scale) {
    VuVec pos = { 0.0f, 0.0f, 0.0f, 1.0f };
    VuVec scaled = { 0.0f, 0.0f, 0.0f, 1.0f };
    s32 point[4] __attribute__((aligned(16)));
    s32 center[4] __attribute__((aligned(16)));
    s32 i;
    s32 num;
    u64 *tag;
    s32 y;

    center[0] = RADAR_CENTER;
    center[1] = RADAR_CENTER;
    pkt[0] = GIF_TAG(0x10, 0x8002);
    pkt[1] = 0xE;
    pkt += 2;
    pkt[0] = 0x41;
    pkt[1] = 0;
    pkt += 2;
    pkt[0] = 0x3F80000080606060;
    pkt[1] = 1;
    pkt += 2;
    tag = pkt;
    pkt += 2;
    num = 0;
    for (i = -800; i < 800; i += 200) {
        if (i == 0) {
            continue;
        }
        pos[0] = i;
        scaled[0] = pos[0] * RADAR_RADIUS * scale;
        point[0] = (s32)scaled[0] + center[0];
        pkt[0] = GS_UV(point[0] << 4, (center[1] + 36) << 4);
        pkt[1] = GS_UV(point[0] << 4, (center[1] - 36) << 4);
        pkt += 2;
        num++;
    }
    for (i = -800; i < 800; i += 200) {
        if (i == 0) {
            continue;
        }
        y = (s32)(i * RADAR_RADIUS * scale) + center[1];
        pkt[0] = GS_UV((center[0] + 36) << 4, y << 4);
        pkt[1] = GS_UV((center[0] - 36) << 4, y << 4);
        pkt += 2;
        num++;
    }
    tag[0] = GIF_TAG(0x24, num | 0x8000);
    tag[1] = 0x55;
    pkt[0] = GIF_TAG(0x10, 0x8001);
    pkt[1] = 0xE;
    pkt += 2;
    pkt[0] = 0x3F80000080808080;
    pkt[1] = 1;
    pkt += 2;
    pkt[0] = GIF_TAG(0x24, 0x8002);
    pkt[1] = 0x55;
    pkt += 2;
    pkt[0] = 0x7DC08000;
    pkt[1] = 0x82408000;
    pkt += 2;
    pkt[0] = 0x80007DC0;
    pkt[1] = 0x80008240;
    pkt += 2;
    return pkt;
}

/* The part of the circle that is searched. */
u64 *HudRadar_WriteSearch(u64 *pkt, s32 side, f32 range) {
    s32 x = RADAR_CENTER;
    s32 y = RADAR_CENTER;
    s32 i;
    s32 odd;
    u64 *out;
    f32 start;
    f32 angle;

    pkt[0] = 0xC400000000008001;
    pkt[1] = 0x55555555DD10;
    pkt += 2;
    pkt[0] = 0x45;
    pkt[1] = 0x3F800000500EBB2D;
    pkt += 2;
    start = HudRadar_GetSearchAngle(side);
    for (i = 0; i < 10; i++) {
        if (i == 0) {
            pkt[0] = 0x80008000;
            odd = 0;
        } else {
            odd = i & 1;
            out = &pkt[odd];
            angle = start + range * (i - 5) * 0.25f;
            *out = GS_UV((x - (s32)(sinf(angle) * 72.0f)) << 4, (y - (s32)(cosf(angle) * 72.0f)) << 4);
        }
        if (odd) {
            pkt += 2;
        }
    }
    return pkt;
}

#define RADAR_FLAT_POINT(out, radius, num) { \
    f32 angle = step * (num) / 180.0f * PI; \
\
    pos[0] = cosf(angle) * (radius); \
    pos[1] = sinf(angle) * -(radius); \
    scaled[0] = pos[0] * RADAR_RADIUS * scale; \
    scaled[1] = pos[1] * RADAR_RADIUS * scale; \
    point[0] = (s32)scaled[0] + center[0]; \
    point[1] = (s32)scaled[1] + center[1]; \
    (out) = GS_UV(point[0] << 4, point[1] << 4); \
}

#define RADAR_FLAT_CIRCLE(radius) \
    pkt[0] = 0x140000000000801F; \
    pkt[1] = 5; \
    pkt += 2; \
    for (i = 0; i < num; i += 2) { \
        RADAR_FLAT_POINT(pkt[0], radius, i); \
        RADAR_FLAT_POINT(pkt[1], radius, i + 1); \
        pkt += 2; \
    } \
    pos[0] = (radius); \
    pos[1] = 0.0f; \
    scaled[0] = pos[0] * RADAR_RADIUS * scale; \
    scaled[1] = pos[1] * RADAR_RADIUS * scale; \
    point[0] = (s32)scaled[0] + center[0]; \
    point[1] = (s32)scaled[1] + center[1]; \
    pkt[0] = GS_UV(point[0] << 4, point[1] << 4); \
    pkt[1] = 0; \
    pkt += 2

#define RADAR_VIEW_POINT(out, num) { \
    f32 angle = step * (num) / 180.0f * PI; \
\
    pos[0] = cosf(angle) * radar->unk10; \
    pos[2] = sinf(angle) * -radar->unk10; \
    sceVu0ApplyMatrix(scaled, mtx, pos); \
    scaled[0] = scaled[0] * RADAR_RADIUS * scale; \
    scaled[1] = scaled[1] * RADAR_RADIUS * scale; \
    point[0] = (s32)scaled[0] + center[0]; \
    point[1] = (s32)scaled[1] + center[1]; \
    (out) = GS_UV(point[0] << 4, point[1] << 4); \
}

/* The edge of the battlefield, turned with the camera, and the circles of both distances. */
u64 *HudRadar_WriteField(u64 *pkt, HudRadar *radar, f32 scale, f32 *eyePos) {
    VuVec pos = { 0.0f, 0.0f, 0.0f, 1.0f };
    VuVec scaled = { 0.0f, 0.0f, 0.0f, 1.0f };
    s32 point[4] __attribute__((aligned(16)));
    VuMtx mtx;
    s32 center[4] __attribute__((aligned(16)));
    VuVec dir;
    VuVec eye;
    s32 num = 30; /* corners of a circle */
    f32 step = 12.0f; /* degrees */
    s32 i;

    sceVu0CopyVector(eye, eyePos);
    eye[1] = 0.0f;
    dir[0] = radar->view[0][2];
    dir[1] = 0.0f;
    dir[2] = radar->view[2][2];
    dir[3] = 1.0f;
    sceVu0Normalize(dir, dir);
    HudRadar_MakeViewMtx(mtx, dir, eye);
    center[0] = RADAR_CENTER;
    center[1] = RADAR_CENTER;
    pkt[0] = GIF_TAG(0x10, 2);
    pkt[1] = 0xE;
    pkt += 2;
    pkt[0] = 0xC2;
    pkt[1] = 0;
    pkt += 2;
    pkt[0] = 0x3F80000080FFFFFF;
    pkt[1] = 1;
    pkt += 2;
    pkt[0] = 0x140000000000801F;
    pkt[1] = 5;
    pkt += 2;
    for (i = 0; i < num; i += 2) {
        RADAR_VIEW_POINT(pkt[0], i);
        RADAR_VIEW_POINT(pkt[1], i + 1);
        pkt += 2;
    }
    pos[0] = radar->unk10;
    pos[2] = 0.0f;
    sceVu0ApplyMatrix(scaled, mtx, pos);
    scaled[0] = scaled[0] * RADAR_RADIUS * scale;
    scaled[1] = scaled[1] * RADAR_RADIUS * scale;
    point[0] = (s32)scaled[0] + center[0];
    point[1] = (s32)scaled[1] + center[1];
    pkt[0] = GS_UV(point[0] << 4, point[1] << 4);
    pkt[1] = 0;
    pkt += 2;
    if (radar->zoom > 0.2f) {
        pkt[0] = GIF_TAG(0x10, 2);
        pkt[1] = 0xE;
        pkt += 2;
        pkt[0] = 0xC2;
        pkt[1] = 0;
        pkt += 2;
        pkt[0] = 0x3F800000500EBB2D;
        pkt[1] = 1;
        pkt += 2;
        RADAR_FLAT_CIRCLE(radar->far);
    }
    if (radar->zoom < 1.0f) {
        pkt[0] = GIF_TAG(0x10, 2);
        pkt[1] = 0xE;
        pkt += 2;
        pkt[0] = 0x45;
        pkt[1] = 0;
        pkt += 2;
        if (radar->zoom == 0.0f) {
            pkt[0] = 0x3F8000005000FFFF;
            pkt[1] = 1;
            pkt += 2;
        } else {
            pkt[0] = 0x3F8000005000FFFF;
            pkt[1] = 1;
            pkt += 2;
        }
        RADAR_FLAT_CIRCLE(radar->near);
        pkt[0] = GIF_TAG(0x10, 2);
        pkt[1] = 0xE;
        pkt += 2;
        pkt[0] = 0xC2;
        pkt[1] = 0;
        pkt += 2;
        if (radar->zoom == 0.0f) {
            pkt[0] = 0x3F8000008000FFFF;
            pkt[1] = 1;
            pkt += 2;
        } else {
            pkt[0] = 0x3F8000008000FFFF;
            pkt[1] = 1;
            pkt += 2;
        }
        RADAR_FLAT_CIRCLE(radar->near);
    }
    return pkt;
}

/* An arrow, or a box when the fighter is at the edge. */
u64 *HudRadar_WriteMark(u64 *pkt, u64 color, s32 x, s32 y, f32 angle, f32 scale, s32 isBox) {
    s32 point[4][4] __attribute__((aligned(16)));
    VuVec shape[4] = {
        { -16.2f, 27.0f, 0.0f, 1.0f },
        { 16.2f, 27.0f, 0.0f, 1.0f },
        { 0.0f, -27.0f, 0.0f, 1.0f },
        { 0.0f, 16.2f, 0.0f, 1.0f },
    };
    VuVec turned[4];
    s32 i;

    if (!isBox) {
        f32 s = sinf(angle);
        f32 c = cosf(angle);

        for (i = 0; i < 4; i++) {
            turned[i][0] = shape[i][0] * scale * c - shape[i][1] * scale * s;
            turned[i][1] = shape[i][0] * scale * s + shape[i][1] * scale * c;
            point[i][0] = x << 4;
            point[i][1] = y << 4;
            point[i][0] += (s32)turned[i][0] << 2;
            point[i][1] += (s32)turned[i][1] << 2;
        }
        pkt[0] = 0x6400000000008002;
        pkt[1] = 0xF5DD10;
        pkt += 2;
        pkt[0] = 0xC4;
        pkt[1] = color;
        pkt += 2;
        pkt[0] = GS_UV(point[0][0], point[0][1]);
        pkt[1] = GS_UV(point[3][0], point[3][1]);
        pkt += 2;
        pkt[0] = GS_UV(point[2][0], point[2][1]);
        pkt[1] = 0;
        pkt += 2;
        pkt[0] = 0xC4;
        pkt[1] = color;
        pkt += 2;
        pkt[0] = GS_UV(point[1][0], point[1][1]);
        pkt[1] = GS_UV(point[3][0], point[3][1]);
        pkt += 2;
        pkt[0] = GS_UV(point[2][0], point[2][1]);
        pkt[1] = 0;
        pkt += 2;
        pkt[0] = 0x8400000000008001;
        pkt[1] = 0x55555D10;
        pkt += 2;
        pkt[0] = 0xC2;
        pkt[1] = 0x3F80000080000000;
        pkt += 2;
        pkt[0] = GS_UV(point[1][0], point[1][1]);
        pkt[1] = GS_UV(point[2][0], point[2][1]);
        pkt += 2;
        pkt[0] = GS_UV(point[0][0], point[0][1]);
        pkt[1] = GS_UV(point[3][0], point[3][1]);
        pkt += 2;
        pkt[0] = GS_UV(point[1][0], point[1][1]);
        pkt[1] = GS_UV(point[2][0], point[2][1]);
        pkt += 2;
    } else {
        point[0][0] = (x - 3) << 4;
        point[0][1] = (y - 3) << 4;
        point[1][0] = (x + 3) << 4;
        point[1][1] = (y + 3) << 4;
        pkt[0] = 0x4400000000008001;
        pkt[1] = 0x5510;
        pkt += 2;
        pkt[0] = 0xC6;
        pkt[1] = color;
        pkt += 2;
        pkt[0] = GS_UV(point[0][0], point[0][1]);
        pkt[1] = GS_UV(point[1][0], point[1][1]);
        pkt += 2;
        pkt[0] = 0x8400000000008001;
        pkt[1] = 0xF5555D10;
        pkt += 2;
        pkt[0] = 0xC2;
        pkt[1] = 0x3F80000080000000;
        pkt += 2;
        pkt[0] = GS_UV(point[0][0], point[0][1]);
        pkt[1] = GS_UV(point[0][0], point[1][1]);
        pkt += 2;
        pkt[0] = GS_UV(point[1][0], point[1][1]);
        pkt[1] = GS_UV(point[1][0], point[0][1]);
        pkt += 2;
        pkt[0] = GS_UV(point[0][0], point[0][1]);
        pkt[1] = 0;
        pkt += 2;
    }
    return pkt;
}

/* `other`: the fighter whose place is marked; -1: the one in the middle. */
u64 *HudRadar_WriteFighter(u64 *pkt, HudRadar *radar, s32 side, s32 other, u8 isTurned, f32 unused) {
    VuVec from;
    VuVec to;
    VuVec diff;
    VuVec front;
    VuVec axisX;
    VuVec axisZ;
    VuVec out;
    s32 center[4] __attribute__((aligned(16)));
    VuVec rot;
    s32 isBox;
    f32 angle;
    f32 scale;
    f32 x;
    f32 range;
    f32 dist;

    Side_GetMotionAngles(side, rot);
    isBox = isTurned == 0;
    front[0] = sinf(rot[1]);
    front[1] = 0.0f;
    front[2] = cosf(rot[1]);
    front[3] = 1.0f;
    axisX[0] = radar->view[0][0];
    axisX[1] = 0.0f;
    axisX[2] = radar->view[2][0];
    sceVu0Normalize(axisX, axisX);
    x = sceVu0InnerProduct(axisX, front);
    axisZ[0] = radar->view[0][2];
    axisZ[1] = 0.0f;
    axisZ[2] = radar->view[2][2];
    sceVu0Normalize(axisZ, axisZ);
    angle = atan2f(x, sceVu0InnerProduct(axisZ, front));
    scale = 1.0f - radar->zoom * 0.1f + 0.25f;
    if (other == -1) {
        center[0] = RADAR_CENTER;
        center[1] = RADAR_CENTER;
        pkt = HudRadar_WriteMark(pkt, 0x3F800000801D94F7, center[0], center[1], angle, scale, 0);
    } else {
        from[0] = (s32)((*gCharaModels)[side].pos[0] * 100.0f) * 0.01f;
        from[1] = 0.0f;
        from[2] = (s32)((*gCharaModels)[side].pos[2] * 100.0f) * 0.01f;
        from[3] = 1.0f;
        to[0] = (s32)((*gCharaModels)[other].pos[0] * 100.0f) * 0.01f;
        to[1] = 0.0f;
        to[2] = (s32)((*gCharaModels)[other].pos[2] * 100.0f) * 0.01f;
        to[3] = 1.0f;
        sceVu0SubVector(diff, to, from);
        dist = sqrtf(sceVu0InnerProduct(diff, diff));
        range = radar->range - 170.0f;
        if (range < dist) {
            isBox = 1;
            from[0] = to[0] - diff[0] * range / dist;
            from[2] = to[2] - diff[2] * range / dist;
        }
        sceVu0ApplyMatrix(out, radar->mtx, from);
        pkt = HudRadar_WriteMark(pkt, 0x3F80000080FE0092, (s32)out[0], (s32)out[1], angle, scale, isBox);
    }
    return pkt;
}

u64 *HudRadar_WriteRing(u64 *pkt, s32 *center, f32 radius, f32 end, u32 color, u8 alpha) {
    s32 i;
    s32 odd;
    u64 *out;
    f32 angle;

    pkt[0] = GIF_TAG(0x24, 0x8001);
    pkt[1] = 0x10;
    pkt += 2;
    pkt[0] = 0x45;
    pkt[1] = color | ((u64)(s32)((end - radius) / end * alpha) << 24) | ((u64)0x3F800000 << 32);
    pkt += 2;
    pkt[0] = 0x1400000000008014;
    pkt[1] = 5;
    pkt += 2;
    for (i = 0; i < 20; i++) {
        if (i == 0) {
            pkt[0] = GS_UV(center[0] << 4, center[1] << 4);
            odd = 0;
        } else {
            odd = i & 1;
            out = &pkt[odd];
            angle = (i - 1) * 6.2831852f / 18.0f;
            *out = GS_UV((center[0] - (s32)(radius * sinf(angle))) << 4,
                         (center[1] - (s32)(radius * cosf(angle))) << 4);
        }
        if (odd) {
            pkt += 2;
        }
    }
    return pkt;
}

void HudRadar_UpdateEnemyRing(HudRadar *radar, s32 side, s32 other) {
    VuVec from;
    VuVec to;
    VuVec diff;
    VuVec out;
    f32 dist;
    f32 range;

    if (Side_SensesOther(side)) {
        from[0] = (s32)(*gCharaModels)[side].pos[0];
        from[1] = 0.0f;
        from[2] = (s32)(*gCharaModels)[side].pos[2];
        from[3] = 1.0f;
        to[0] = (s32)(*gCharaModels)[other].pos[0];
        to[1] = 0.0f;
        to[2] = (s32)(*gCharaModels)[other].pos[2];
        to[3] = 1.0f;
        sceVu0SubVector(diff, to, from);
        dist = sqrtf(sceVu0InnerProduct(diff, diff));
        if (radar->range < dist) {
            range = radar->range - 170.0f;
            to[0] = from[0] + diff[0] * range / dist;
            to[2] = from[2] + diff[2] * range / dist;
        }
        sceVu0ApplyMatrix(out, radar->mtx, to);
        radar->enemy.isShown = 1;
        radar->enemy.pos[0] = out[0];
        radar->enemy.pos[1] = out[1];
        radar->enemy.color = 0xC8C8C8;
        radar->enemy.end = 15.0f;
        radar->enemy.radius += (16.0f - radar->enemy.radius) * 0.1f;
        if (radar->enemy.radius > 15.0f) {
            radar->enemy.radius = 0.0f;
            radar->enemy.isShown = 0;
        }
    } else {
        radar->enemy.isShown = 0;
        radar->enemy.radius = 0.0f;
        radar->enemy.end = 15.0f;
        radar->enemy.pos[0] = 0;
        radar->enemy.pos[1] = 0;
    }
}

void HudRadar_UpdateItemRing(HudRadar *radar, s32 side) {
    VuVec item;
    VuVec from;
    VuVec to;
    VuVec diff;
    VuVec out;
    f32 dist;
    f32 range;
    u32 kind = DropItem_GetPos(item, side);

    if (kind != 0) {
        from[0] = (s32)(*gCharaModels)[side].pos[0];
        from[1] = 0.0f;
        from[2] = (s32)(*gCharaModels)[side].pos[2];
        from[3] = 1.0f;
        to[0] = item[0];
        to[1] = 0.0f;
        to[2] = item[2];
        to[3] = 1.0f;
        sceVu0SubVector(diff, to, from);
        dist = sqrtf(sceVu0InnerProduct(diff, diff));
        if (radar->range < dist) {
            range = radar->range - 170.0f;
            to[0] = from[0] + diff[0] * range / dist;
            to[2] = from[2] + diff[2] * range / dist;
        }
        sceVu0ApplyMatrix(out, radar->mtx, to);
        radar->item.isShown = 1;
        radar->item.pos[0] = out[0];
        radar->item.pos[1] = out[1];
        switch (kind) {
        case 8:
            radar->item.color = 0x4EFF00;
            break;
        case 9:
            radar->item.color = 0xF6FF00;
            break;
        case 10:
            radar->item.color = 0xF6FF;
            break;
        case 11:
            radar->item.color = 0x100B3;
            break;
        default:
            radar->item.color = 0x4EC8EC;
            break;
        }
        radar->item.end = 15.0f;
        radar->item.radius += (16.0f - radar->item.radius) * 0.1f;
        if (radar->item.radius > 15.0f) {
            radar->item.radius = 0.0f;
            radar->item.isShown = 0;
        }
    } else {
        radar->item.isShown = 0;
        radar->item.radius = 0.0f;
        radar->item.end = 15.0f;
        radar->item.pos[0] = 0;
        radar->item.pos[1] = 0;
    }
}

void HudRadar_UpdateOwnRing(HudRadar *radar, s32 side, s32 other) {
    VuVec from;
    VuVec out;

    if (Side_IsLockedOn(other)) {
        from[0] = (s32)(*gCharaModels)[side].pos[0];
        from[1] = 0.0f;
        from[2] = (s32)(*gCharaModels)[side].pos[2];
        from[3] = 1.0f;
        sceVu0ApplyMatrix(out, radar->mtx, from);
        radar->own.isShown = 1;
        radar->own.pos[0] = out[0];
        radar->own.pos[1] = out[1];
        radar->own.color = 0xFF;
        radar->own.end = 44.0f;
        radar->own.radius += (45.0f - radar->own.radius) * 0.1f;
        if (radar->own.radius > 44.0f) {
            radar->own.radius = 0.0f;
            radar->own.isShown = 0;
        }
    } else {
        radar->own.isShown = 0;
        radar->own.radius = 0.0f;
        radar->own.pos[0] = 0;
        radar->own.pos[1] = 0;
        radar->own.end = 31.0f;
    }
}

f32 HudRadar_GetDistance(s32 side, s32 other) {
    VuVec a;
    VuVec b;
    RadarChar *chara0 = &(*gCharaModels)[side];
    RadarChar *chara1 = &(*gCharaModels)[other];

    sceVu0CopyVector(a, chara0->pos);
    sceVu0CopyVector(b, chara1->pos);
    a[1] = 0.0f;
    b[1] = 0.0f;
    return sqrtf(Vec_GetDistanceSq(a, b));
}

/* Near the other fighter less is shown, but larger. */
f32 HudRadar_UpdateScale(HudRadar *radar, f32 dist) {
    f32 zoom;
    f32 size = 0.0f;

    if (dist > radar->far) {
        zoom = 1.0f;
    } else if (dist > radar->near) {
        zoom = (dist - radar->near) / (radar->far - radar->near);
    } else {
        zoom = 0.0f;
    }
    if (radar->zoom > zoom) {
        radar->zoom -= 0.033333335f;
        if (radar->zoom < zoom) {
            radar->zoom = zoom;
        }
    }
    if (radar->zoom < zoom) {
        radar->zoom += 0.033333335f;
        if (radar->zoom > zoom) {
            radar->zoom = zoom;
        }
    }
    size = radar->near + radar->border;
    size += (radar->range - size) * radar->zoom;
    if (size == 0.0f) {
        return 1.0f;
    }
    return 1.0f / size;
}

void HudRadar_MakeMtx(VuMtx out, VuMtx view, f32 *pos, f32 scale, f32 radius, f32 x, f32 y) {
    VuMtx mtx;
    VuVec offset;
    VuVec angle;

    Cur_SetUnit();
    offset[0] = x;
    offset[1] = y;
    offset[2] = 0.0f;
    offset[3] = 1.0f;
    Cur_Move(offset);
    sceVu0UnitMatrix(mtx);
    mtx[0][0] = scale * radius;
    mtx[1][1] = scale * radius;
    mtx[2][2] = scale * radius;
    Cur_Mul(mtx);
    mtx[0][0] = 1.0f;
    mtx[0][1] = 0.0f;
    mtx[0][2] = 0.0f;
    mtx[0][3] = 0.0f;
    mtx[1][0] = 0.0f;
    mtx[1][1] = 0.0f;
    mtx[1][2] = 0.0f;
    mtx[1][3] = 0.0f;
    mtx[2][0] = 0.0f;
    mtx[2][1] = -1.0f;
    mtx[2][2] = 0.0f;
    mtx[2][3] = 0.0f;
    mtx[3][0] = 0.0f;
    mtx[3][1] = 0.0f;
    mtx[3][2] = 0.0f;
    mtx[3][3] = 1.0f;
    Cur_Mul(mtx);
    angle[0] = 0.0f;
    angle[1] = atan2f(view[2][0], view[0][0]);
    angle[2] = 0.0f;
    angle[3] = 0.0f;
    Cur_MoveTurn(gVecZeroPoint, angle);
    offset[0] = -pos[0];
    offset[1] = -pos[1];
    offset[2] = -pos[2];
    offset[3] = 1.0f;
    Cur_Move(offset);
    Cur_Store(out);
}

void HudRadar_Update(HudRadar *radar, s32 side) {
    s32 other = side == 0;
    RadarView *view = &gBattleView[side];
    f32 dist;

    radar->range = 800.0f;
    radar->far = 319.99997f;
    radar->border = 10.0f;
    radar->near = Side_GetNearDist(side);
    radar->unk10 = Stage_GetInnerRadius();
    if (!Side_KeepsRadar(side)) {
        sceVu0CopyVector(radar->pos, (*gCharaModels)[side].pos);
        sceVu0CopyMatrix(radar->view, view->view);
    }
    radar->pos[1] = 0.0f;
    if (Side_IsLockedOn(side)) {
        dist = HudRadar_GetDistance(0, 1);
    } else {
        dist = radar->range;
    }
    radar->scale = HudRadar_UpdateScale(radar, dist);
    MtxStack_Push();
    HudRadar_MakeMtx(radar->mtx, radar->view, radar->pos, radar->scale, RADAR_RADIUS, 2048.0f, 2048.0f);
    MtxStack_Pop(1);
    HudRadar_UpdateEnemyRing(radar, side, other);
    HudRadar_UpdateOwnRing(radar, side, other);
    HudRadar_UpdateItemRing(radar, side);
}

void HudRadar_DrawField(HudRadar *radar, s32 side) {
    s32 other = side == 0;
    u64 *pkt = (u64 *)VifList_Begin();

    pkt = HudRadar_WriteBack(pkt);
    pkt = HudRadar_WriteGrid(pkt, radar->scale);
    pkt = HudRadar_WriteField(pkt, radar, radar->scale, radar->pos);
    pkt = HudRadar_WriteSearch(pkt, side, Side_GetSearchAngle(side));
    if (radar->own.isShown) {
        pkt = HudRadar_WriteRing(pkt, radar->own.pos, radar->own.radius, radar->own.end, radar->own.color, 0x30);
    }
    if (Side_IsLockedOn(side)) {
        pkt = HudRadar_WriteFighter(pkt, radar, other, side, 1, radar->scale);
    } else if (radar->enemy.isShown) {
        pkt = HudRadar_WriteRing(pkt, radar->enemy.pos, radar->enemy.radius, radar->enemy.end, radar->enemy.color, 0x70);
    }
    pkt = HudRadar_WriteFighter(pkt, radar, side, -1, 0, radar->scale);
    if (radar->item.isShown) {
        pkt = HudRadar_WriteRing(pkt, radar->item.pos, radar->item.radius, radar->item.end, radar->item.color, 0x80);
    }
    VifList_End(pkt);
}

void HudRadar_DrawMask(s32 side) {
    BattleHudFiles *files = BattleHud_GetFiles();
    Sprite *sprite = BattleHud_GetSide(side)->radar;

    HudEnv_LockColor();
    Sprite_Draw((SpriteTex *)files->unk10, &sprite[0], 1, RADAR_TEX_ADDR, RADAR_CLUT_ADDR, 0, 0);
    HudEnv_UnlockColor();
    Sprite_Draw((SpriteTex *)files->unk10, &sprite[6], 1, RADAR_TEX_ADDR, RADAR_CLUT_ADDR, 0, 0);
    Sprite_ClearAlpha(&sprite[6], 1);
    HudEnv_BeginMark();
    Sprite_Draw((SpriteTex *)files->unk10, &sprite[9], 1, RADAR_TEX_ADDR, RADAR_CLUT_ADDR, 0, 0);
    HudEnv_EndMark();
    HudEnv_LockColor();
    Sprite_Draw((SpriteTex *)files->unk10, &sprite[2], 1, RADAR_TEX_ADDR, RADAR_CLUT_ADDR, 0, 0);
    HudEnv_UnlockColor();
}

void HudRadar_DrawTexture(s32 side) {
    BattleHudSide *sprites = BattleHud_GetSide(side);

    HudEnv_SetTexture(((u64)TexSize_GetLog2(RADAR_SIZE) << 26) | ((u64)TexSize_GetLog2(RADAR_SIZE) << 30) | 0x800009C00);
    Sprite_WriteCopy(&sprites->radar[4], 1);
    HudEnv_ResetBlend();
}

void HudRadar_SetSprites(BattleHud *hud, s32 idx, s32 side, s32 x, s32 y) {
    BattleHudFiles *files = BattleHud_GetFiles();
    Sprite *sprite = BattleHud_GetSide(idx)->radar;
    HudRadar *radar = &hud->radar[idx];
    f32 height;
    f32 speed;
    f32 wave;
    s32 move;

    Sprite_SetFlagsNum(sprite, SPRITE_END, 0, 12);
    Sprite_InitTexture(&sprite[0], 0, (SpriteTex *)files->unk10, 0);
    Sprite_Move(&sprite[0], x, y);
    sprite[2] = sprite[0];
    sprite[2].flags |= SPRITE_CONTEXT2;
    sprite[2].uv.tex = 1;
    sprite[4] = sprite[0];
    height = Side_GetChargeRate(side);
    SpriteUv_Set(&sprite[6].uv, 0, 0, 16, 64, 2);
    Sprite_FitUv(&sprite[6], 0);
    Sprite_Move(&sprite[6], sprite[0].rect.x0 + 100, sprite[0].rect.y0 + 34);
    sprite[7] = sprite[6];
    sprite[7].flags |= 0x20000;
    speed = Side_GetHitPower(side);
    if (speed == 0.0f) {
        radar->pulse = 0.0f;
    } else {
        radar->pulse += speed * 20.0f / 180.0f * PI;
    }
    if (radar->pulse < -PI) {
        radar->pulse += 6.2831852f;
    } else if (radar->pulse > PI) {
        radar->pulse -= 6.2831852f;
    }
    wave = fabsf(sinf(radar->pulse));
    sprite[7].color.r = 236;
    sprite[7].color.g = 50;
    sprite[7].color.b = 14;
    sprite[7].color.a = (wave * speed * 0.5f + speed * 0.5f) * 128.0f;
    sprite[10] = sprite[6];
    sprite[10].flags |= 0x10000;
    sprite[10].color.a = 100;
    sprite[9] = sprite[10];
    SpriteUv_Set(&sprite[9].uv, 32, 0, 48, 64, 2);
    sprite[9].flags |= SPRITE_CONTEXT2;
    move = 64.0f - height * 64.0f;
    sprite[9].rect.y0 -= 64;
    sprite[9].rect.y0 += move;
    sprite[9].rect.y1 -= 64;
    sprite[9].rect.y1 += move;
    Sprite_TransformNum(sprite, 1, 12);
}

void HudRadar_Unk117168(void) {
}

#ifdef BT2_PC
/* On a split screen the left player's radar stands at the line in the middle, as the right one's at the edge. */
#define HUD_AT_MIDDLE(num, i) gHudIsAtMiddle = (num) != 1 && !PC_SETTINGS->onlineSide && (i) == 0
#endif

void HudRadar_UpdateAll(void) {
    BattleHud *hud = BattleHud_GetWork();
    s32 num = (gBattle->flags & BATTLE_FLAG_SPLIT) ? 2 : 1;
    HudPos pos[3] = { { 384, 324 }, { 128, 324 }, { 384, 324 } };
    s32 i;

    if (!(gBattle->flags & 0x100)) {
        for (i = 0; i < num; i++) {
            HudRadar_Update(&hud->radar[i], BattleHud_GetUnk91F0(i));
            MtxStack_Push();
            MtxStack_Push();
#ifdef BT2_PC
            HUD_AT_MIDDLE(num, i);
            if (num == 1 || PC_SETTINGS->onlineSide) {
#else
            if (num == 1) {
#endif
                HudRadar_SetSprites(hud, i, BattleHud_GetUnk91F0(i), pos[0].x, pos[0].y);
            } else {
                HudRadar_SetSprites(hud, i, BattleHud_GetUnk91F0(i), pos[i + 1].x, pos[i + 1].y);
            }
#ifdef BT2_PC
            gHudIsAtMiddle = 0;
#endif
            MtxStack_Pop(1);
            MtxStack_Pop(1);
        }
    }
}

void HudRadar_DrawAll(void) {
    BattleHud *hud = BattleHud_GetWork();
    BattleHudFiles *files = BattleHud_GetFiles();
    s32 num = (gBattle->flags & BATTLE_FLAG_SPLIT) ? 2 : 1;
    s32 i;

#ifdef BT2_PC
    PC_SETTINGS->fightPictures++;
#endif
    if (Side_IsInHitScene(0) || Side_IsInHitScene(1) || Side_IsInBeamStruggle(0) || Side_IsInBeamStruggle(1) || Side_IsInClash(0) ||
        Side_IsInClash(1) || Side_IsSwitching(0) || Side_IsSwitching(1) || Side_IsInFastCombo(0) || Side_IsInFastCombo(1) ||
        Side_IsThrowing(0) || Side_IsThrowing(1) || Side_IsFrozen(0) || Side_IsFrozen(1) || Side_StopsTime(0) ||
        Side_StopsTime(1)) {
        return;
    }
    SpriteTex_Reset((SpriteTex *)files->unk10);
    for (i = 0; i < num; i++) {
#ifdef BT2_PC
        if (num != 1 && PC_SETTINGS->onlineSide && i != PC_SETTINGS->onlineSide - 1) {
            continue;
        }
        HUD_AT_MIDDLE(num, i);
#endif
        HudRadar_DrawMask(i);
        HudEnv_SetTarget(RADAR_SIZE, RADAR_SIZE);
        HudRadar_DrawField(&hud->radar[i], BattleHud_GetUnk91F0(i));
        HudEnv_ResetTarget();
        HudRadar_DrawTexture(i);
#ifdef BT2_PC
        gHudIsAtMiddle = 0;
#endif
    }
}

s32 HudRadar_Run(void) {
    HudRadar_Unk117168();
    HudRadar_UpdateAll();
    HudRadar_DrawAll();
    return 0;
}
