#include "common.h"
#include "battle/battle_scene.h"
#include "battle/battle_work.h"
#include "battle/eft_root.h"
#include "gfx/edge_wall.h"
#include "gfx/poly.h"
#include "gfx/tex_set.h"
#include "sys/gs.h"
#include "sys/lib.h"
#include "sys/math3d.h"
#include "sys/vu0.h"

/*
 * The edge of the stage: a piece of a round wall that lights up where a fighter comes near it.
 */

#define PI 3.14159265f
#define WALL_COLS 6
#define WALL_ROWS 4

typedef struct {
    f32 f[4];
} __attribute__((aligned(16))) WallVec;

typedef struct {
    s32 x;
    s32 y;
    s32 z;
    s32 w;
} __attribute__((aligned(16))) WallPos;

typedef struct {
    f32 m[4][4];
} __attribute__((aligned(16))) WallMtx;

typedef struct {
    WallVec pos;
    WallVec unk10;
    WallVec st;
    WallVec color;
} WallVtx; /* 0x40 */

typedef struct {
    s32 v[4];
} __attribute__((aligned(16))) WallIdx;

/* Two triangles: corners 0, 1, 2 and 2, 1, 3. */
typedef struct {
    WallIdx idx;
    VuVec normal;
} WallQuad; /* 0x20 */

typedef struct {
    u8 isOn;
    u8 unk1;
    s16 quadNum;
    f32 dist; /* between the fighter and the wall */
    f32 angle; /* 0x8: that the piece covers */
    f32 cols;
    f32 rows; /* 0x10 */
    f32 phase; /* of the flicker */
    f32 scrollU;
    f32 scrollV;
    VuVec center; /* 0x20: the wall's nearest place */
    WallVtx vtx[WALL_ROWS * WALL_COLS]; /* 0x30 */
    WallQuad quad[(WALL_ROWS - 1) * (WALL_COLS - 1)]; /* 0x630 */
} Wall; /* 0x810 */

typedef struct {
    s32 side; /* the fighter's */
    f32 radius; /* 0x4 */
    f32 top;
    f32 height;
    f32 angle; /* 0x10: of the fighter, seen from the middle */
    f32 scale;
    f32 bodyRadius; /* 0x18 */
    s32 unk1C;
    VuVec pos; /* 0x20 */
    Wall front; /* 0x30: seen from inside only */
    Wall back; /* 0x840 */
} EdgeWall; /* 0x1050 */

typedef struct {
    f32 range; /* from here on it is seen */
    f32 height;
    f32 unk8;
    f32 radius; /* added to the stage's */
    f32 top; /* 0x10 */
    f32 alpha;
    f32 fadeDist;
    f32 angle;
    f32 scaleU; /* 0x20 */
    f32 scaleV;
    f32 unk28;
    f32 speedU;
    f32 speedV; /* 0x30 */
    f32 flickerSpeed;
    s32 layer; /* 0x38 */
} WallSetting;

typedef struct {
    u8 isTexSent;
    u8 isShown;
    u8 unk2[0xA];
    void *file; /* 0xC */
    TexSet tex; /* 0x10 */
    WallSetting *setting; /* 0x218 */
    f32 *color;
} EdgeWallSet; /* 0x220 */

typedef struct {
    s32 side;
} EdgeWallParam;

typedef struct {
    u8 unk0[0x1F0];
    VuVec pos;
} WallCamera;

void *EftHeap_Alloc(s32 heap, s32 size);
void EftHeap_Free(s32 heap, void *ptr);
s32 EftHeap_GetCur(void);
void EftGroup_Clear(EftGroup *group);
f32 Side_GetHeight(s32 side);
void Side_GetNodePos(s32 side, f32 *pos, s32 arg2);
f32 Side_GetBodySphere(s32 side, f32 *pos);
s32 Side_IsLockedOn(s32 side);
s32 Side_IsHidden(s32 side);
s32 Side_IsUsingBlast(s32 side);
s32 Side_IsInHitScene(s32 side);
s32 Side_IsRushing(s32 side);
s32 Side_GetOther(s32 side); /* the other side */
f32 Stage_GetInnerRadius(void); /* radius of the stage */
f32 Stage_GetTop(void); /* the stage's highest place */
f32 Stage_GetBottom(void); /* its lowest */
void Mtx24_Get(f32 (*mtx)[4]);

extern WallCamera *gCamera;

void EdgeWallSet_Update(EftTask *task);
void EdgeWallSet_Init(EftTask *task, void *param);
void EdgeWallSet_Term(EftTask *task);
void EdgeWall_TaskUpdate(EftTask *task);
void EdgeWall_TaskInit(EftTask *task, void *param);
void EdgeWall_TaskTerm(EftTask *task);
void EdgeWall_TaskStub(EftTask *task);
void EdgeWall_TaskStub2(EftTask *task);
void EdgeWall_TaskDraw(EftTask *task);

EftClass gEdgeWallSetClass = { EdgeWallSet_Update, EdgeWallSet_Init, EdgeWallSet_Term };
EftClass gEdgeWallClass = { EdgeWall_TaskUpdate, EdgeWall_TaskInit,  EdgeWall_TaskTerm,
                            EdgeWall_TaskStub,   EdgeWall_TaskStub2, EdgeWall_TaskDraw };
EdgeWallSet *gEdgeWall = NULL;
EftGroup *gEdgeWallGroup = NULL;

void EdgeWall_Track(EdgeWall *edge, s32 *side) {
    VuVec dir;

    Side_GetNodePos(*side, edge->pos, 3);
    Vec3_Normalize(dir, edge->pos);
    edge->angle = atan2f(dir[0], dir[2]);
}

#ifdef NON_MATCHING
/* Places the wall's corners and gives them their colours. */
void EdgeWall_Build(EdgeWall *edge, s32 *side) {
    VuVec diff;
    WallIdx idx;
    WallSetting *setting = gEdgeWall->setting;
    f32 *color = gEdgeWall->color;
    Wall *wall = &edge->front;
    WallVtx *vtx;
    f32 near;
    f32 top;
    f32 flicker;
    f32 angle;
    f32 fade;
    f32 u;
    f32 v;
    WallQuad *quad;
    s32 col;
    s32 i;
    s32 j;
    s32 k;
    s16 *num;

    wall->center[0] = sinf(edge->angle) * edge->radius;
    wall->center[1] = edge->pos[1];
    wall->center[2] = cosf(edge->angle) * edge->radius;
    wall->center[3] = 1.0f;
    Vec3_Sub(diff, wall->center, edge->pos);
    wall->dist = sqrtf(diff[0] * diff[0] + diff[2] * diff[2]);
    wall->dist -= edge->bodyRadius;
    if (wall->dist < 0.0f) {
        wall->dist = 0.0f;
    }
    near = (setting->range - wall->dist) / setting->range;
    if (near < 0.0f) {
        near = 0.0f;
    }
    if (!(gBattle->flags & BATTLE_FLAG_100)) {
        wall->scrollU += setting->speedU;
        if (wall->scrollU > 1.0f) {
            wall->scrollU -= 1.0f;
        }
        wall->scrollV += setting->speedV;
        if (wall->scrollV > 1.0f) {
            wall->scrollV -= 1.0f;
        }
        wall->phase += setting->flickerSpeed * (2 * PI);
        if (wall->phase < -PI) {
            wall->phase += 2 * PI;
        } else if (wall->phase > PI) {
            wall->phase -= 2 * PI;
        }
    }
    if (Side_IsUsingBlast(*side) || Side_IsInHitScene(*side) || Side_IsRushing(*side)) {
        near = 0.0f;
    }
    if (!(near > 0.0f)) {
        wall->isOn = 0;
        return;
    }
    wall->isOn = 1;
    wall->angle = setting->angle;
    wall->cols = WALL_COLS;
    wall->rows = WALL_ROWS;
    top = edge->pos[1] - setting->height * 0.5f;
    flicker = fabsf(cosf(wall->phase));
    for (i = 0; i < (s32)wall->rows; i++) {
        for (j = 0; j < (s32)wall->cols; j++) {
            vtx = &wall->vtx[i * (s32)wall->cols + j];
            angle = edge->angle - wall->angle * 0.5f + wall->angle * (j / (wall->cols - 1.0f));
            vtx->pos.f[0] = sinf(angle) * edge->radius;
            vtx->pos.f[2] = cosf(angle) * edge->radius;
            vtx->pos.f[1] = top + i / (wall->rows - 1.0f) * setting->height;
            vtx->pos.f[3] = 1.0f;
            u = wall->scrollU + angle / setting->scaleU;
            v = wall->scrollV + vtx->pos.f[1] / setting->scaleV;
            vtx->st.f[0] = u;
            vtx->st.f[1] = v;
            vtx->st.f[2] = 1.0f;
            vtx->st.f[3] = 0.0f;
            diff[0] = vtx->pos.f[0] - wall->center[0];
            diff[1] = vtx->pos.f[1] - wall->center[1];
            diff[2] = vtx->pos.f[2] - wall->center[2];
            fade = sqrtf(diff[0] * diff[0] + diff[1] * diff[1] + diff[2] * diff[2]);
            fade = (setting->fadeDist - fade) / setting->fadeDist;
            if (fade < 0.0f) {
                fade = 0.0f;
            } else if (fade > 1.0f) {
                fade = 1.0f;
            }
            vtx->color.f[0] = color[0];
            vtx->color.f[1] = color[1];
            vtx->color.f[2] = color[2];
            vtx->color.f[3] = setting->alpha * near * fade;
            vtx->color.f[3] += vtx->color.f[3] * flicker;
            if (vtx->color.f[3] > 255.0f) {
                vtx->color.f[3] = 255.0f;
            }
        }
    }
    num = &wall->quadNum;
    *num = ((s32)wall->cols - 1) * ((s32)wall->rows - 1);
    idx.v[0] = 0;
    idx.v[1] = 1;
    idx.v[2] = (s32)wall->cols;
    idx.v[3] = (s32)wall->cols + 1;
    col = 0;
    for (k = 0; k < wall->quadNum; k++) {
        quad = &wall->quad[k];
        quad->idx = idx;
        col = (col + 1) % ((s32)wall->cols - 1);
        for (i = 0; i < 4; i++) {
            if (col == 0) {
                idx.v[i] += 2;
            } else {
                idx.v[i] += 1;
            }
        }
    }
    vtx = wall->vtx;
    for (j = 0; j < wall->quadNum; j++) {
        VuVec a;
        VuVec b;
        s32 tri[4];

        quad = &wall->quad[j];
        memcpy(tri, quad->idx.v, 12);
        Vec3_Sub(a, vtx[tri[1]].pos.f, vtx[tri[0]].pos.f);
        Vec3_Sub(b, vtx[tri[2]].pos.f, vtx[tri[1]].pos.f);
        Vec3_Cross(quad->normal, b, a);
        Vec3_Normalize(quad->normal, quad->normal);
    }
}
#else
INCLUDE_ASM("asm/nonmatchings/gfx/edge_wall", EdgeWall_Build);
#endif

/* One register write as a packet of its own. */
#define PACKET_ADD_REG(packet, regValue, regNum, z, layer) \
    { \
        void *start = gPacketCur; \
        u64 *gif; \
\
        gPacketCur += sizeof(PacketReg); \
        gif = (u64 *)start + 2; \
        packet = start; \
        packet->tag = PACKET_TAG(2); \
        gif[0] = PACKET_GIF_REG; \
        packet->gifRegs = 0xE; \
        packet->reg = regNum; \
        packet->value = regValue; \
        Packet_Add(start, z, layer); \
    }

#define SET_COLOR(i, color) \
    tri->vtx[i].r = (color).f[0]; \
    tri->vtx[i].g = (color).f[1]; \
    tri->vtx[i].b = (color).f[2]; \
    tri->vtx[i].a = (color).f[3]
#define SET_ST(i, st) \
    tri->vtx[i].s = (st).f[0]; \
    tri->vtx[i].t = (st).f[1]
#define SET_POS(i, pos) \
    tri->vtx[i].x = (pos).x; \
    tri->vtx[i].y = (pos).y; \
    tri->vtx[i].z = (pos).z; \
    tri->vtx[i].f = 0xFF

void EdgeWall_DrawTri(WallPos posA, WallPos posB, WallPos posC, WallVec stA, WallVec stB, WallVec stC, WallVec colorA,
                      WallVec colorB, WallVec colorC, s32 layer, u64 tex0) {
    PacketTri *tri = (PacketTri *)gPacketCur;
    PacketReg *packet;
    s32 z;

    gPacketCur += sizeof(PacketTri);
    if (tri == NULL) {
        return;
    }
    z = (posA.z + posB.z + posC.z) / 3 >> 8;
    PACKET_ADD_REG(packet, 0, GS_CLAMP_1, z, layer)
    tri->prim = 0x5B;
    tri->tag = PACKET_TAG(7);
    tri->gifTag = PACKET_GIF_TRI;
    tri->gifRegs = PACKET_TRI_REGS;
    SET_COLOR(0, colorA);
    tri->vtx[0].q = stA.f[2];
    SET_COLOR(1, colorB);
    tri->vtx[1].q = stB.f[2];
    SET_COLOR(2, colorC);
    tri->vtx[2].q = stC.f[2];
    SET_ST(0, stA);
    SET_ST(1, stB);
    SET_ST(2, stC);
    SET_POS(0, posA);
    SET_POS(1, posB);
    SET_POS(2, posC);
    tri->tex0 = tex0;
    Packet_Add(tri, z, layer);
}

void EdgeWall_DrawClipped(WallMtx mtx, WallVec posA, WallVec posB, WallVec posC, WallVec stA, WallVec stB, WallVec stC,
                          WallVec colorA, WallVec colorB, WallVec colorC, s32 layer, u64 tex0) {
    PolyVtx poly;
    WallPos outPos[POLY_MAX];
    WallVec pos[POLY_MAX];
    WallVec color[POLY_MAX];
    WallVec st[POLY_MAX];
    WallVec outSt[POLY_MAX];
    VuVec *plane;
    s32 num = 3;
    s32 u;
    s32 v;
    s32 i;

    memset(&poly, 0, sizeof(poly));
    plane = ViewClip_GetPlanes();
    memset(outPos, 0, sizeof(outPos));
    memset(pos, 0, sizeof(pos));
    memset(color, 0, sizeof(color));
    memset(st, 0, sizeof(st));
    memset(outSt, 0, sizeof(outSt));
    Vec4_Copy(poly.pos[0], posA.f);
    Vec4_Copy(poly.pos[1], posB.f);
    Vec4_Copy(poly.pos[2], posC.f);
    Vec4_Copy(poly.st[0], stA.f);
    Vec4_Copy(poly.st[1], stB.f);
    Vec4_Copy(poly.st[2], stC.f);
    u = stA.f[0];
    v = stA.f[1];
    poly.st[0][0] -= u;
    poly.st[1][0] -= u;
    poly.st[2][0] -= u;
    poly.st[0][1] -= v;
    poly.st[1][1] -= v;
    poly.st[2][1] -= v;
    Vec4_Copy(poly.color[0], colorA.f);
    Vec4_Copy(poly.color[1], colorB.f);
    Vec4_Copy(poly.color[2], colorC.f);
    for (i = 0; i < VIEW_PLANE_NUM; i++) {
        num = PolyVtx_ClipPlane(plane[i], num, &poly);
    }
    if (num == 0) {
        return;
    }
    for (i = 0; i < num; i++) {
        Vec4_Copy(pos[i].f, poly.pos[i]);
        Vec4_Copy(color[i].f, poly.color[i]);
        Vec4_Copy(st[i].f, poly.st[i]);
        pos[i].f[3] = 1.0f;
        st[i].f[2] = 1.0f;
        st[i].f[3] = 0.0f;
    }
    Mtx_ProjectPointsStq((s32 *)outPos, (VuVec *)outSt, mtx.m, (VuVec *)pos, (VuVec *)st, num);
    for (i = 2; i < num; i++) {
        EdgeWall_DrawTri(outPos[0], outPos[i - 1], outPos[i], outSt[0], outSt[i - 1], outSt[i], color[0], color[i - 1],
                         color[i], layer, tex0);
    }
}

#define DRAW_TRI(a, b, c) \
    EdgeWall_DrawClipped(mtx, vtx[a].pos, vtx[b].pos, vtx[c].pos, vtx[a].st, vtx[b].st, vtx[c].st, vtx[a].color, \
                         vtx[b].color, vtx[c].color, setting->layer, tex->tex0)

void Wall_DrawFront(Wall *wall) {
    WallMtx mtx;
    VuVec eye;
    VuVec dir;
    WallIdx idx;
    WallVtx *vtx = wall->vtx;
    WallSetting *setting = gEdgeWall->setting;
    TexEntry *tex = gEdgeWall->tex.entry;
    WallQuad *quad;
    s32 i;

    Mtx24_Get(mtx.m);
    Vec4_Copy(eye, gCamera->pos);
    for (i = 0; i < wall->quadNum; i++) {
        quad = &wall->quad[i];
        idx = quad->idx;
        Vec3_Sub(dir, vtx[idx.v[1]].pos.f, eye);
        Vec3_Normalize(dir, dir);
        if (Vec3_Dot(quad->normal, dir) < 0.0f) {
            DRAW_TRI(idx.v[0], idx.v[1], idx.v[2]);
            DRAW_TRI(idx.v[2], idx.v[1], idx.v[3]);
        }
    }
}

void Wall_DrawBoth(Wall *wall) {
    WallMtx mtx;
    WallIdx idx;
    WallVtx *vtx = wall->vtx;
    WallSetting *setting = gEdgeWall->setting;
    TexEntry *tex = gEdgeWall->tex.entry;
    s32 i;

    Mtx24_Get(mtx.m);
    for (i = 0; i < wall->quadNum; i++) {
        idx = wall->quad[i].idx;
        DRAW_TRI(idx.v[0], idx.v[1], idx.v[2]);
        DRAW_TRI(idx.v[2], idx.v[1], idx.v[3]);
    }
}

void EdgeWall_TaskInit(EftTask *task, void *param_) {
    EdgeWallParam *param = param_;
    EdgeWall *edge = task->work;
    WallSetting *setting = gEdgeWall->setting;
    VuVec pos;

    memset(edge, 0, sizeof(EdgeWall));
    edge->side = param->side;
    edge->scale = Side_GetHeight(param->side) / 19.35f;
    if (edge->scale < 0.7f) {
        edge->scale = 0.7f;
    }
    edge->bodyRadius = Side_GetBodySphere(param->side, pos);
    edge->radius = Stage_GetInnerRadius() + setting->radius;
    edge->top = setting->top - Stage_GetTop();
    edge->height = Stage_GetBottom() - edge->top;
    edge->front.scrollU = 0.0f;
    edge->front.scrollV = 0.0f;
    edge->back.scrollU = 0.0f;
    edge->back.scrollV = 0.0f;
    edge->front.isOn = 0;
    edge->back.isOn = 0;
}

void EdgeWall_TaskTerm(EftTask *task) {
}

void EdgeWall_TaskUpdate(EftTask *task) {
    EdgeWall *edge = task->work;
    TexSet *tex;
    s32 i;

    EdgeWall_Track(edge, &edge->side);
    EdgeWall_Build(edge, &edge->side);
    if (!gEdgeWall->isTexSent && (edge->front.isOn || edge->back.isOn)) {
        tex = &gEdgeWall->tex;
        for (i = 0; i < tex->num; i++) {
            tex->entry[i].tex0 = EftTex_Add(&tex->entry[i], 1, 0);
        }
        gEdgeWall->isTexSent = 1;
    }
}

void EdgeWall_TaskStub(EftTask *task) {
}

void EdgeWall_TaskStub2(EftTask *task) {
}

void EdgeWall_TaskDraw(EftTask *task) {
    EdgeWall *edge = task->work;

    if (!StageEft_IsVisible()) {
        return;
    }
    if (Side_IsHidden(edge->side)) {
        return;
    }
    if (Side_IsLockedOn(edge->side)) {
        if (Side_IsInHitScene(edge->side)) {
            return;
        }
        if (Side_IsInHitScene(Side_GetOther(edge->side))) {
            return;
        }
    }
    if (gEdgeWall->isShown != 1) {
        return;
    }
    if (edge->front.isOn) {
        Wall_DrawFront(&edge->front);
    }
    if (edge->back.isOn) {
        Wall_DrawBoth(&edge->back);
    }
}

void EdgeWallSet_Init(EftTask *task, void *param) {
    gEdgeWall = EftHeap_Alloc(EftHeap_GetCur(), sizeof(EdgeWallSet));
    memset(gEdgeWall, 0, sizeof(EdgeWallSet));
    gEdgeWall->file = BtlScene_GetCommonEntry(0x27);
    gEdgeWall->setting = (WallSetting *)BtlScene_GetCommonEntry(0x5E);
    gEdgeWall->color = (f32 *)BtlScene_GetCommonEntry(0x5F);
    TexSet_Read(&gEdgeWall->tex, gEdgeWall->file);
    EdgeWall_Show();
    gEdgeWallGroup = EftTask_MakeGroup(task, 2, sizeof(EdgeWall));
    EdgeWall_Create(0);
    EdgeWall_Create(1);
}

void EdgeWallSet_Term(EftTask *task) {
    EftGroup_Clear(gEdgeWallGroup);
    EftHeap_Free(EftHeap_GetCur(), gEdgeWall);
    gEdgeWall = NULL;
}

void EdgeWallSet_Update(EftTask *task) {
    gEdgeWall->isTexSent = 0;
}

s32 EdgeWall_Create(s32 side) {
    EdgeWallParam param;

    param.side = side;
    return EftTask_Add(gEdgeWallGroup, &gEdgeWallClass, &param) != NULL;
}

void EdgeWall_Show(void) {
    if (gEdgeWall != NULL) {
        gEdgeWall->isShown = 1;
    }
}

void EdgeWall_Hide(void) {
    if (gEdgeWall != NULL) {
        gEdgeWall->isShown = 0;
    }
}
