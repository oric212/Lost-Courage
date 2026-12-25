#include "common.h"
#include "battle/battle_scene.h"
#include "battle/battle_work.h"
#include "battle/eft_task.h"
#include "battle/emitter.h"
#include "gfx/poly.h"
#include "gfx/tex_set.h"
#include "sys/gs.h"
#include "sys/lib.h"
#include "sys/math3d.h"
#include "sys/vu0.h"

/*
 * Trails behind things that fly: a band through a chain of points that always turns its flat side to the camera. A
 * straight trail reaches from the start to the head, a bent one keeps the last places of the head, and the third kind
 * is made by light_tail.c.
 */

#define TRAIL_NUM 40
#define POINT_NUM 500 /* for all trails together */
#define TEX_NUM 4

/* TrailDesc.kind */
#define TRAIL_STRAIGHT 0
#define TRAIL_BENT 1
#define TRAIL_LIGHT 2

/* TrailWork.flags */
#define TRAIL_IS_USED 1
#define TRAIL_IS_ENDING 2 /* becomes thinner, then ends */
#define TRAIL_IS_OVER 4
#define TRAIL_NO_TIME 8
#define TRAIL_HAS_GLOW 0x10  /* a second band whose picture moves along */
#define TRAIL_IS_FLIPPED 0x20 /* the picture is upside down */

/* TrailPoint.tex, the piece of the band behind the point */
#define TEX_START 0
#define TEX_MIDDLE 1
#define TEX_HEAD 2
#define TEX_GLOW 3

#define STRAIGHT_POINT_MAX 32
#define BENT_POINT_MAX 16
#define BENT_POINT_MAX_SPLIT 6
#define POINT_DIST 60.0f /* of a straight trail */
#define GROW_STEP 0.2f
#define FADE_TIME 5.0f
#define BEND_MIN 0.9f
#define COMMON_FILE_GLOW 0x26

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

typedef struct TrailPoint {
    s32 flags; /* 1: used */
    u8 tex;
    u8 unk5;
    VuVec pos;   /* 0x10 */
    VuVec color; /* 0x20 */
    VuVec glow;  /* 0x30 */
    struct TrailPoint *next; /* 0x40 */
    struct TrailPoint *prev;
} TrailPoint; /* 0x50 */

typedef struct {
    u8 unk0;
    u8 kind;
    u8 mayFlip;
    f32 width;
    f32 glowWidth; /* 0x8 */
    f32 glowSpeed;
} TrailDesc;       /* 0x10 */

typedef struct {
    VuVec color;
    VuVec glow;
} TrailColors; /* 0x20 */

typedef struct {
    u8 kind;
    s32 side;
    f32 time; /* 0x8 */
    f32 size;
    VuVec pos;  /* 0x10 */
    VuVec dir;  /* 0x20 */
    s32 texIdx; /* 0x30 */
    EmitTexSet *tex;
    TrailDesc *desc; /* 0x38 */
    TrailColors *colors;
} TrailParam; /* 0x40 */

typedef struct {
    TrailPoint *first;
    TrailPoint *last;
    TrailParam param; /* 0x10 */
    s32 flags;        /* 0x50 */
    s32 kind;
    s32 glowTex; /* 0x58 */
    s32 pointMax;
    s32 pointWant; /* 0x60 */
    s32 pointNum;
    f32 time; /* 0x68 */
    f32 fadeTime;
    f32 dist; /* 0x70 */
    f32 width;
    f32 glowWidth; /* 0x78 */
    f32 life;      /* 0 to 1 */
    f32 glowMove;  /* 0x80 */
    VuVec pos;     /* 0x90, the head */
    VuVec color;   /* 0xA0 */
    VuVec unkB0;
    s32 texNum;                 /* 0xC0 */
    TexEntry entry[TEX_NUM][2]; /* 0xC8, the second gives the colours (guess) */
    u64 tex0[TEX_NUM];          /* 0x148 */
    EftTask *lightTail;         /* 0x168 */
} TrailWork;                    /* 0x170 */

typedef struct {
    void *file;
    EmitTexSet tex; /* 0x8 */
    s32 unk110;
    u64 tex0; /* 0x118 */
} TrailGlow;  /* 0x120 */

typedef struct {
    TrailPoint *point;
    s32 cur;
    TrailGlow glow; /* 0x8 */
} TrailSet;         /* 0x128 */

u64 EftTex_AddImage(TexEntry *entry, s32 arg1, s32 arg2);
void TexSet_Read16(EmitTexSet *tex, void *file);
EftTask *LightTail_Add(u8 kind, s32 side, f32 *pos, f32 *color, EmitTexSet *tex, f32 width);
void LightTail_FadeOut(EftTask *task, s32 time);
void LightTail_SetPos(EftTask *task, f32 *pos);

void TrailSet_Update(EftTask *task);
void TrailSet_Init(EftTask *task, void *param);
void TrailSet_Term(EftTask *task);
void TrailSet_Draw(EftTask *task);
void Trail_Update(EftTask *task);
void Trail_Init(EftTask *task, void *param);
void Trail_Term(EftTask *task);
void Trail_PostUpdate(EftTask *task);
void Trail_Reset(EftTask *task);
void Trail_Draw(EftTask *task);
void Trail_DrawGlow(u8 r, u8 g, u8 b, u8 a, f32 x, f32 y, f32 z, u32 width, u32 height, s32 scale, f32 u0, f32 v0,
                    f32 u1, f32 v1, f32 angle, s32 layer, u64 tex0);

EftClass gTrailSetClass = { TrailSet_Update, TrailSet_Init, TrailSet_Term, NULL, TrailSet_Draw };
EftClass gTrailClass = { Trail_Update, Trail_Init, Trail_Term, Trail_PostUpdate, Trail_Reset, Trail_Draw };

TrailSet *gTrail = NULL;
EftGroup *gTrailGroup = NULL;

TrailPoint *Trail_TakePoint(TrailWork *work) {
    TrailPoint *point = NULL;
    s32 idx = gTrail->cur;
    s32 i;

    for (i = 0; i < POINT_NUM; i++) {
        if (!gTrail->point[idx].flags) {
            point = &gTrail->point[idx];
            point->next = NULL;
            point->prev = NULL;
            gTrail->cur = idx + 1;
            if (gTrail->cur >= POINT_NUM) {
                gTrail->cur = 0;
            }
            break;
        }
        idx++;
        if (idx >= POINT_NUM) {
            idx = 0;
        }
    }
    if (point != NULL) {
        if (work->first == NULL) {
            work->first = point;
        }
        if (work->last == NULL) {
            work->last = point;
        } else {
            point->prev = work->last;
            work->last->next = point;
            work->last = point;
        }
    }
    return point;
}

void Trail_FreePoints(TrailWork *work) {
    TrailPoint **link;
    TrailPoint *point;

    for (link = &work->first; *link != NULL; link = &point->next) {
        point = *link;
        point->flags = 0;
    }
    work->first = NULL;
    work->last = NULL;
}

void Trail_SetTex(TrailWork *work, s32 idx, EmitTexSet *tex, s32 image, s32 color) {
    memcpy(&work->entry[idx][0], &tex->entry[image], sizeof(TexEntry));
    memcpy(&work->entry[idx][1], &tex->entry[color], sizeof(TexEntry));
    work->param.texIdx = color;
}

s32 Trail_AddPoint(TrailWork *work, TrailParam *param) {
    TrailPoint *point = Trail_TakePoint(work);

    if (point == NULL) {
        return 0;
    }
    point->flags |= 1;
    if (work->last != NULL) {
        Vec4_Copy(point->pos, work->last->pos);
    } else {
        Vec4_Copy(point->pos, param->pos);
    }
    point->unk5 = 1;
    return 1;
}

void Trail_Begin(TrailWork *work, TrailParam *param) {
    TrailDesc *desc = param->desc;
    TrailColors *colors = param->colors;
    s32 i;

    if (desc->glowSpeed < 0.0f || desc->glowSpeed > 0.0f) {
        work->flags |= TRAIL_HAS_GLOW;
    }
    if ((u8)(desc->mayFlip & 1)) {
        if (!(rand() & 1)) {
            work->flags |= TRAIL_IS_FLIPPED;
        }
    }
    Vec4_Copy(work->pos, param->pos);
    work->life = 0.0f;
    Vec4_Copy(work->color, colors->color);
    work->unkB0[0] = 0.0f;
    work->unkB0[1] = 0.0f;
    work->unkB0[2] = 0.0f;
    work->unkB0[3] = 0.0f;
    if (desc->kind == TRAIL_STRAIGHT) {
        if (desc->glowSpeed < work->unkB0[0] || desc->glowSpeed > work->unkB0[0]) {
            work->texNum = 4;
        } else {
            work->texNum = 3;
        }
        work->pointMax = STRAIGHT_POINT_MAX;
    } else {
        work->texNum = 1;
        if (!(gBattle->flags & BATTLE_FLAG_SPLIT)) {
            work->pointMax = BENT_POINT_MAX;
        } else {
            work->pointMax = BENT_POINT_MAX_SPLIT;
        }
    }
    for (i = 0; i < work->texNum; i++) {
        Trail_SetTex(work, i, param->tex, param->texIdx + i, param->texIdx + i);
    }
}

/* Puts the points of a straight trail between the start and the head. */
void Trail_PlacePoints(TrailDesc *desc, TrailColors *colors, TrailWork *work, TrailParam *param) {
    VuVec at;
    VuVec step;
    TrailPoint **link;
    TrailPoint *point;
    s32 i = 0;

    Vec4_Copy(at, param->pos);
    Vec3_Sub(step, work->pos, at);
    Vec3_Div(step, step, work->pointNum);
    step[3] = 0.0f;
    for (link = &work->first; *link != NULL; link = &point->next) {
        point = *link;
        Vec3_Copy(point->pos, at);
        if (i == 0) {
            point->tex = TEX_START;
        } else if (i < work->pointNum - 2) {
            point->tex = TEX_MIDDLE;
        } else {
            point->tex = TEX_HEAD;
        }
        Vec4_Copy(point->color, work->color);
        if (work->flags & TRAIL_HAS_GLOW) {
            Vec4_Copy(point->glow, colors->glow);
            if (i == 0 || point->next == NULL) {
                point->glow[3] = 0.0f;
            }
        }
        if (i < work->pointNum - 2) {
            Vec3_Add(at, at, step);
        } else {
            Vec3_Copy(at, work->pos);
        }
        i++;
    }
}

/* Each point of a bent trail goes where the one before it was. */
void Trail_ShiftPoints(TrailDesc *desc, TrailWork *work, TrailParam *param) {
    VuVec pos;
    VuVec old;
    TrailPoint **link;
    TrailPoint *point;

    Vec4_Copy(pos, work->pos);
    for (link = &work->first; *link != NULL; link = &point->next) {
        point = *link;
        Vec4_Copy(old, point->pos);
        Vec4_Copy(point->pos, pos);
        Vec4_Copy(pos, old);
        point->tex = 0;
    }
}

void Trail_UpdatePoints(TrailDesc *desc, TrailColors *colors, TrailWork *work, TrailParam *param) {
    VuVec diff;
    s32 num;

    if (!(work->flags & TRAIL_IS_ENDING)) {
        if (work->life < 1.0f) {
            work->life += GROW_STEP;
            if (work->life > 1.0f) {
                work->life = 1.0f;
            }
        }
        if (desc->kind == TRAIL_STRAIGHT) {
            Vec4_Sub(diff, work->pos, param->pos);
            work->dist = sqrtf(Vec3_Dot(diff, diff));
            work->pointWant = work->dist / POINT_DIST + 4.0f;
        } else {
            work->pointWant++;
        }
        if (work->pointWant > work->pointMax) {
            work->pointWant = work->pointMax;
        }
        if (work->pointWant > work->pointNum) {
            for (num = work->pointWant - work->pointNum; num != 0; num--) {
                if (Trail_AddPoint(work, param)) {
                    work->pointNum++;
                } else {
                    break;
                }
            }
        }
    } else {
        work->life -= 1.0f / work->fadeTime;
        if (work->life <= 0.0f) {
            work->life = 0.0f;
            work->flags |= TRAIL_IS_OVER;
        }
    }
    work->width = desc->width * param->size * work->life;
    if (work->flags & TRAIL_HAS_GLOW) {
        work->glowWidth = desc->glowWidth * param->size * work->life;
        work->glowMove += desc->glowSpeed;
        if (work->glowMove >= 1.0f) {
            work->glowMove -= 1.0f;
        } else if (work->glowMove <= -1.0f) {
            work->glowMove += 1.0f;
        }
    }
    if (desc->kind == TRAIL_STRAIGHT) {
        Trail_PlacePoints(desc, colors, work, param);
    } else if (desc->kind == TRAIL_BENT) {
        if (!(work->flags & TRAIL_IS_ENDING)) {
            Trail_ShiftPoints(desc, work, param);
        }
    }
}

void Trail_DrawStraight(TrailColors *colors, TrailWork *work, TrailParam *param) {
    VuVec stUp[4] = {
        { 0.02f, 0.0f, 1.0f, 0.0f },
        { 0.02f, 0.98f, 1.0f, 0.0f },
        { 0.98f, 0.0f, 1.0f, 0.0f },
        { 0.98f, 0.98f, 1.0f, 0.0f },
    };
    VuVec stDown[4] = {
        { 0.0f, 1.0f, 1.0f, 0.0f },
        { 0.0f, 0.0f, 1.0f, 0.0f },
        { 1.0f, 1.0f, 1.0f, 0.0f },
        { 1.0f, 0.0f, 1.0f, 0.0f },
    };
    VuVec pos[4];
    VuVec last[2];
    VuVec glowPos[4];
    VuVec glowLast[2];
    VuVec eye;
    VuVec side;
    VuVec toEye;
    VuVec st[4];
    VuVec glowSt[4];
    VuVec color[4];
    VuVec offset = { 0.0f, 0.0f, 0.0f, 0.0f };
    IVec4 screen[4];
    PolyVtx poly;
    TrailPoint **link;
    TrailPoint *point;
    TrailPoint *next;
    PacketReg *packet;
    s32 isFirst = 1;
    s32 z;
    s32 i;

    Vec4_Copy(eye, D_00387A34->pos);
    if (!(work->flags & TRAIL_IS_FLIPPED)) {
        for (i = 0; i < 4; i++) {
            Vec4_Copy(st[i], stUp[i]);
        }
        if (work->flags & TRAIL_HAS_GLOW) {
            for (i = 0; i < 4; i++) {
                Vec4_Copy(glowSt[i], stUp[i]);
                glowSt[i][0] += work->glowMove;
            }
        }
    } else {
        for (i = 0; i < 4; i++) {
            Vec4_Copy(st[i], stDown[i]);
        }
        if (work->flags & TRAIL_HAS_GLOW) {
            for (i = 0; i < 4; i++) {
                Vec4_Copy(glowSt[i], stDown[i]);
                glowSt[i][0] += work->glowMove;
            }
        }
    }
    for (link = &work->first; *link != NULL; link = &point->next) {
        point = *link;
        next = point->next;
        if (next == NULL) {
            continue;
        }
        Vec4_Sub(side, next->pos, point->pos);
        Vec4_Sub(toEye, point->pos, eye);
        Vec3_Cross(side, side, toEye);
        Vec3_Normalize(side, side);
        Vec3_Scale(offset, side, work->width);
        if (isFirst) {
            Vec3_Sub(pos[0], point->pos, offset);
            pos[0][3] = 1.0f;
            Vec3_Add(pos[1], point->pos, offset);
            pos[1][3] = 1.0f;
        } else {
            Vec4_Copy(pos[0], last[0]);
            Vec4_Copy(pos[1], last[1]);
        }
        Vec3_Sub(pos[2], next->pos, offset);
        pos[2][3] = 1.0f;
        Vec3_Add(pos[3], next->pos, offset);
        pos[3][3] = 1.0f;
        Vec4_Copy(last[0], pos[2]);
        Vec4_Copy(last[1], pos[3]);
        if (work->flags & TRAIL_HAS_GLOW) {
            if (isFirst) {
                Vec3_Scale(offset, side, work->glowWidth);
                Vec3_Sub(glowPos[0], point->pos, offset);
                glowPos[0][3] = 1.0f;
                Vec3_Add(glowPos[1], point->pos, offset);
                glowPos[1][3] = 1.0f;
            } else {
                Vec4_Copy(glowPos[0], glowLast[0]);
                Vec4_Copy(glowPos[1], glowLast[1]);
            }
            Vec3_Scale(offset, side, work->glowWidth);
            Vec3_Sub(glowPos[2], next->pos, offset);
            glowPos[2][3] = 1.0f;
            Vec3_Add(glowPos[3], next->pos, offset);
            glowPos[3][3] = 1.0f;
            Vec4_Copy(glowLast[0], glowPos[2]);
            Vec4_Copy(glowLast[1], glowPos[3]);
        }
        isFirst = 0;
        Vec4_Copy(color[0], point->color);
        Vec4_Copy(color[1], point->color);
        Vec4_Copy(color[2], next->color);
        Vec4_Copy(color[3], next->color);
        Vu0Cur_ProjectPoints(screen[0], pos, 4, 1);
        z = (screen[0][2] + screen[1][2] + screen[2][2] + screen[3][2]) >> 10;
        for (i = 0; i < 2; i++) {
            Vec4_Copy(poly.pos[0], pos[i]);
            Vec4_Copy(poly.pos[1], pos[i + 1]);
            Vec4_Copy(poly.pos[2], pos[i + 2]);
            Vec4_Copy(poly.st[0], st[i]);
            Vec4_Copy(poly.st[1], st[i + 1]);
            Vec4_Copy(poly.st[2], st[i + 2]);
            Vec4_Copy(poly.color[0], color[i]);
            Vec4_Copy(poly.color[1], color[i + 1]);
            Vec4_Copy(poly.color[2], color[i + 2]);
            PolyVtx_Draw(&poly, D_00387A34->toScreen, 1, 0, 0, 0, work->tex0[point->tex], z);
        }
        if (work->flags & TRAIL_HAS_GLOW) {
            PACKET_ADD_REG(packet, 0, GS_CLAMP_1, z, 1)
            Vec4_Copy(color[0], point->glow);
            Vec4_Copy(color[1], point->glow);
            Vec4_Copy(color[2], next->glow);
            Vec4_Copy(color[3], next->glow);
            for (i = 0; i < 2; i++) {
                Vec4_Copy(poly.pos[0], glowPos[i]);
                Vec4_Copy(poly.pos[1], glowPos[i + 1]);
                Vec4_Copy(poly.pos[2], glowPos[i + 2]);
                Vec4_Copy(poly.st[0], glowSt[i]);
                Vec4_Copy(poly.st[1], glowSt[i + 1]);
                Vec4_Copy(poly.st[2], glowSt[i + 2]);
                Vec4_Copy(poly.color[0], color[i]);
                Vec4_Copy(poly.color[1], color[i + 1]);
                Vec4_Copy(poly.color[2], color[i + 2]);
                PolyVtx_Draw(&poly, D_00387A34->toScreen, 1, 1, 0, 0, work->tex0[TEX_GLOW], z);
            }
        }
    }
}

/* A picture that faces the camera. */
void Trail_DrawGlow(u8 r, u8 g, u8 b, u8 a, f32 x, f32 y, f32 z, u32 width, u32 height, s32 scale, f32 u0, f32 v0,
                    f32 u1, f32 v1, f32 angle, s32 layer, u64 tex0) {
    IVec4 screen[4];
    EmitCorner pos[4];
    VuVec center;
    VuVec dir;
    VuMtx mtx;
    PacketSprite *packet;
    f32 w;
    f32 h;
    s32 i;

    if (angle > PI) {
        angle -= TWO_PI;
    } else if (angle < -PI) {
        angle += TWO_PI;
    }
    w = ((width * scale) >> 12) * 0.0625f;
    h = ((height * scale) >> 12) * 0.0625f;
    Vec4_Set(center, x, y, z, 1.0f);
    Vec4_Sub(dir, D_00387A34->pos, center);
    Vec3_Normalize(dir, dir);
    Mtx_MakeFromDirDown(mtx, dir, angle);
    Vec4_Set(&pos[0].x, -w, -h, 0.0f, 1.0f);
    Vec4_Set(&pos[1].x, w, -h, 0.0f, 1.0f);
    Vec4_Set(&pos[2].x, -w, h, 0.0f, 1.0f);
    Vec4_Set(&pos[3].x, w, h, 0.0f, 1.0f);
    for (i = 0; i < 4; i++) {
        Mtx_MulVec4(&pos[i].x, mtx, &pos[i].x);
        Vec3_Add(&pos[i].x, &pos[i].x, center);
        pos[i].w = 1.0f;
    }
    Mtx_ProjectPoints(screen[0], D_00387A34->toScreen, (VuVec *)pos, 4, 1);
    if (ClipPoly_IsOffScreen(screen[0]) || ClipPoly_IsOffScreen(screen[1]) || ClipPoly_IsOffScreen(screen[2]) ||
        ClipPoly_IsOffScreen(screen[3])) {
        return;
    }
    packet = (PacketSprite *)gPacketCur;
    gPacketCur += sizeof(PacketSprite);
    packet->prim = 0x54;
    packet->tag = PACKET_TAG(7);
    packet->gifTag = 0xC400000000008001;
    packet->gifRegs = PACKET_SPRITE_REGS;
    packet->r = r;
    packet->g = g;
    packet->b = b;
    packet->a = a;
    packet->q = 1.0f;
    packet->tex0 = tex0;
    packet->vtx[0].s = u0;
    packet->vtx[0].t = v0;
    packet->vtx[1].s = u1;
    packet->vtx[1].t = v0;
    packet->vtx[2].s = u0;
    packet->vtx[2].t = v1;
    packet->vtx[3].s = u1;
    packet->vtx[3].t = v1;
    packet->vtx[0].x = screen[0][0];
    packet->vtx[0].y = screen[0][1];
    packet->vtx[0].z = screen[0][2];
    packet->vtx[0].f = 0xFF;
    packet->vtx[1].x = screen[1][0];
    packet->vtx[1].y = screen[1][1];
    packet->vtx[1].z = screen[1][2];
    packet->vtx[1].f = 0xFF;
    packet->vtx[2].x = screen[2][0];
    packet->vtx[2].y = screen[2][1];
    packet->vtx[2].z = screen[2][2];
    packet->vtx[2].f = 0xFF;
    packet->vtx[3].x = screen[3][0];
    packet->vtx[3].y = screen[3][1];
    packet->vtx[3].z = screen[3][2];
    packet->vtx[3].f = 0xFF;
    Packet_Add(packet, screen[0][2] >> 8, layer);
}

/* The picture's far end runs out along the band; where the band bends too much, glows hide the gap. */
void Trail_DrawBent(TrailColors *colors, TrailWork *work, TrailParam *param) {
    VuVec stUp[4] = {
        { 1.0f, 0.0f, 1.0f, 0.0f },
        { 1.0f, 1.0f, 1.0f, 0.0f },
        { 0.0f, 0.0f, 1.0f, 0.0f },
        { 0.0f, 1.0f, 1.0f, 0.0f },
    };
    VuVec stDown[4] = {
        { 1.0f, 1.0f, 1.0f, 0.0f },
        { 1.0f, 0.0f, 1.0f, 0.0f },
        { 0.0f, 1.0f, 1.0f, 0.0f },
        { 0.0f, 0.0f, 1.0f, 0.0f },
    };
    VuVec pos[4];
    VuVec last[2];
    VuVec eye;
    VuVec side;
    VuVec lastSide;
    VuVec toEye;
    VuVec st[4];
    VuVec color;
    VuVec offset;
    VuVec mid;
    IVec4 screen[4];
    IVec4 rgba;
    PolyVtx poly;
    TrailGlow *glow = &gTrail->glow;
    TrailPoint **link;
    TrailPoint *point;
    TrailPoint *next;
    s32 isFirst = 1;
    s32 isGap;
    s32 idx = 0;
    f32 u = 1.0f;
    f32 uNext;
    f32 uStep;
    f32 size;
    s32 z;
    s32 i;

    Vec4_Copy(eye, D_00387A34->pos);
    uStep = -1.0f / work->pointNum;
    uNext = uStep + u;
    if (!(work->flags & TRAIL_IS_FLIPPED)) {
        for (i = 0; i < 4; i++) {
            Vec4_Copy(st[i], stUp[i]);
        }
    } else {
        for (i = 0; i < 4; i++) {
            Vec4_Copy(st[i], stDown[i]);
        }
    }
    Vec4_Copy(color, work->color);
    Vec4_ToInt(rgba, color);
    size = work->width + work->width;
    for (link = &work->first; *link != NULL; link = &point->next) {
        point = *link;
        next = point->next;
        if (next != NULL) {
            isGap = 0;
            Vec4_Sub(side, next->pos, point->pos);
            Vec4_Sub(toEye, point->pos, eye);
            Vec3_Cross(side, side, toEye);
            Vec3_Normalize(side, side);
            Vec4_Scale(offset, side, work->width);
            if (isFirst) {
                isFirst = 0;
                Vec3_Add(pos[0], point->pos, offset);
                pos[0][3] = 1.0f;
                Vec3_Sub(pos[1], point->pos, offset);
                pos[1][3] = 1.0f;
            } else {
                if (Vec3_Dot(side, lastSide) < 0.0f) {
                    Vec3_Scale(offset, offset, -1.0f);
                    Vec3_Scale(side, side, -1.0f);
                }
                if (param->kind != 1 && Vec3_Dot(side, lastSide) < BEND_MIN) {
                    f32 rate;
                    f32 glowSize;

                    isGap = 1;
                    mid[0] = (point->pos[0] + next->pos[0]) * 0.5f;
                    mid[1] = (point->pos[1] + next->pos[1]) * 0.5f;
                    mid[2] = (point->pos[2] + next->pos[2]) * 0.5f;
                    rate = 1.0f - idx / work->pointNum;
                    glowSize = size * rate;
                    Trail_DrawGlow(rgba[0], rgba[1], rgba[2], rgba[3] * rate, point->pos[0], point->pos[1],
                                   point->pos[2], glowSize, glowSize, 0x1000, 0.0f, 0.0f, 1.0f, 1.0f, 0.0f, 1,
                                   glow->tex.entry[work->glowTex].tex0);
                    Trail_DrawGlow(rgba[0], rgba[1], rgba[2], rgba[3] * rate, mid[0], mid[1], mid[2], glowSize,
                                   glowSize, 0x1000, 0.0f, 0.0f, 1.0f, 1.0f, 0.0f, 1,
                                   glow->tex.entry[work->glowTex].tex0);
                    Trail_DrawGlow(rgba[0], rgba[1], rgba[2], rgba[3] * rate, next->pos[0], next->pos[1],
                                   next->pos[2], glowSize, glowSize, 0x1000, 0.0f, 0.0f, 1.0f, 1.0f, 0.0f, 1,
                                   glow->tex.entry[work->glowTex].tex0);
                }
                Vec4_Copy(pos[0], last[0]);
                Vec4_Copy(pos[1], last[1]);
            }
            Vec3_Add(pos[2], next->pos, offset);
            pos[2][3] = 1.0f;
            Vec3_Sub(pos[3], next->pos, offset);
            pos[3][3] = 1.0f;
            Vec4_Copy(last[0], pos[2]);
            Vec4_Copy(last[1], pos[3]);
            Vec4_Copy(lastSide, side);
            if (!isGap) {
                Vu0Cur_ProjectPoints(screen[0], pos, 4, 1);
                z = (screen[0][2] + screen[1][2] + screen[2][2] + screen[3][2]) >> 10;
                st[1][0] = st[0][0] = u;
                st[3][0] = st[2][0] = uNext;
                for (i = 0; i < 2; i++) {
                    Vec4_Copy(poly.pos[0], pos[i]);
                    Vec4_Copy(poly.pos[1], pos[i + 1]);
                    Vec4_Copy(poly.pos[2], pos[i + 2]);
                    Vec4_Copy(poly.st[0], st[i]);
                    Vec4_Copy(poly.st[1], st[i + 1]);
                    Vec4_Copy(poly.st[2], st[i + 2]);
                    Vec4_Copy(poly.color[0], color);
                    Vec4_Copy(poly.color[1], color);
                    Vec4_Copy(poly.color[2], color);
                    PolyVtx_Draw(&poly, D_00387A34->toScreen, 1, 0, 0, 0, work->tex0[point->tex], z);
                }
            }
        }
        u += uStep;
        uNext += uStep;
        if (idx >= work->pointNum - 2) {
            uNext = 0.0f;
        }
        idx++;
    }
}

/* The first trail of a picture sends it, the others take the place from the set. */
void Trail_SendTex(TrailDesc *desc, TrailWork *work, TrailParam *param) {
    TrailGlow *glow = &gTrail->glow;
    s32 sent = param->tex->isSent;
    s32 mask = 1 << param->texIdx;
    s32 i;

    if (!(sent & mask)) {
        for (i = 0; i < work->texNum; i++) {
            work->tex0[i] = EftTex_AddImage(&work->entry[i][0], 1, 0);
            work->tex0[i] |= (u64)EftTex_AddClut(&work->entry[i][1]) << 37;
            param->tex->entry[param->texIdx + i].tex0 = work->tex0[i];
        }
        param->tex->isSent |= 1 << param->texIdx;
    } else {
        for (i = 0; i < work->texNum; i++) {
            work->tex0[i] = param->tex->entry[param->texIdx + i].tex0;
        }
    }
    if (!(glow->tex.isSent & work->glowTex)) {
        if (glow->tex.isSent == 0) {
            glow->tex0 = EftTex_AddImage(&glow->tex.entry[0], 1, 0);
        }
        glow->tex.entry[work->glowTex].tex0 =
            glow->tex0 | (u64)EftTex_AddClut(&glow->tex.entry[work->glowTex]) << 37;
        glow->tex.isSent |= 1 << work->glowTex;
    }
}

void Trail_Init(EftTask *task, void *arg) {
    TrailParam *param = arg;
    TrailWork *work = task->work;
    TrailDesc *desc;
    TrailColors *colors;

    memset(work, 0, sizeof(TrailWork));
    work->param = *param;
    desc = param->desc;
    colors = param->colors;
    work->flags |= TRAIL_IS_USED;
    work->kind = desc->kind;
    work->glowTex = param->texIdx;
    if (param->time <= 0.0f) {
        work->flags |= TRAIL_NO_TIME;
    } else {
        work->time = param->time * 30.0f;
    }
    work->fadeTime = FADE_TIME;
    if (work->kind != TRAIL_LIGHT) {
        Trail_Begin(work, param);
    } else {
        work->lightTail = LightTail_Add(param->kind, param->side, work->param.pos, colors->color, param->tex,
                                        desc->width * param->size);
    }
}

void Trail_Term(EftTask *task) {
    TrailWork *work = task->work;

    work->flags = 0;
    Trail_FreePoints(work);
}

void Trail_Update(EftTask *task) {
    TrailWork *work = task->work;
    TrailParam *param = &work->param;
    TrailDesc *desc = param->desc;
    TrailColors *colors = param->colors;

    if (!BtlScene_IsEffectStopped(param->side, param->kind)) {
        if (work->kind != TRAIL_LIGHT) {
            Trail_UpdatePoints(desc, colors, work, param);
        } else if (work->flags & TRAIL_IS_ENDING) {
            LightTail_FadeOut(work->lightTail, work->fadeTime);
            work->lightTail = NULL;
            work->flags |= TRAIL_IS_OVER;
        }
    }
    if (work->flags & TRAIL_IS_OVER) {
        EftTask_End(task);
    } else if (work->kind != TRAIL_LIGHT) {
        Trail_SendTex(desc, work, param);
    }
}

void Trail_PostUpdate(EftTask *task) {
}

void Trail_Reset(EftTask *task) {
    EftTask_End(task);
}

void Trail_Draw(EftTask *task) {
    TrailWork *work = task->work;
    TrailParam *param = &work->param;

    if (!BtlScene_IsEffectHidden(param->side, param->kind) && work->kind != TRAIL_LIGHT) {
        TrailColors *colors = param->colors;

        Vu0Cur_Push();
        Vu0Cur_LoadMtx(D_00387A34->toScreen);
        if (work->kind == TRAIL_STRAIGHT) {
            Trail_DrawStraight(colors, work, param);
        } else if (work->kind == TRAIL_BENT) {
            Trail_DrawBent(colors, work, param);
        }
        Vu0Cur_Pop();
        colors = NULL; /* leaves no code */
    }
}

void TrailSet_Init(EftTask *task, void *param) {
    gTrail = EftHeap_Alloc(EftHeap_GetCur(), sizeof(TrailSet));
    memset(gTrail, 0, sizeof(TrailSet));
    gTrail->point = EftHeap_Alloc(EftHeap_GetCur(), sizeof(TrailPoint) * POINT_NUM);
    memset(gTrail->point, 0, sizeof(TrailPoint) * POINT_NUM);
    {
        TrailGlow *glow = &gTrail->glow;

        glow->file = BtlScene_GetCommonEntry(COMMON_FILE_GLOW);
        TexSet_Read16(&glow->tex, glow->file);
    }
    gTrailGroup = EftTask_MakeGroup(task, TRAIL_NUM, sizeof(TrailWork));
}

void TrailSet_Term(EftTask *task) {
    EftHeap_Free(EftHeap_GetCur(), gTrail->point);
    EftHeap_Free(EftHeap_GetCur(), gTrail);
    gTrail = NULL;
}

void TrailSet_Update(EftTask *task) {
    gTrail->glow.tex.isSent = 0;
}

void TrailSet_Draw(EftTask *task) {
}

EftTask *Trail_Create(TrailParam *param) {
    TrailParam copy = *param;

    return EftTask_Add(gTrailGroup, &gTrailClass, &copy);
}

s32 Trail_End(EftTask *task) {
    TrailWork *work;

    if (task == NULL) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & TRAIL_IS_USED)) {
        return 0;
    }
    work->flags |= TRAIL_IS_ENDING;
    return 1;
}

s32 Trail_Stop(EftTask *task) {
    TrailWork *work;

    if (task == NULL) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & TRAIL_IS_USED)) {
        return 0;
    }
    work->flags |= TRAIL_IS_OVER;
    return 1;
}

s32 Trail_EndNow(EftTask *task) {
    TrailWork *work;

    if (task == NULL) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & TRAIL_IS_USED)) {
        return 0;
    }
    work->flags |= TRAIL_IS_ENDING | TRAIL_IS_OVER;
    return 1;
}

s32 Trail_IsUsed(EftTask *task) {
    TrailWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != Trail_Update) {
        return 0;
    }
    work = task->work;
    if (work->flags & TRAIL_IS_USED) {
        return 1;
    }
    return 0;
}

s32 Trail_SetStart(EftTask *task, f32 *pos) {
    TrailWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != Trail_Update) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & TRAIL_IS_USED)) {
        return 0;
    }
    Vec4_Copy(work->param.pos, pos);
    return 1;
}

s32 Trail_SetPos(EftTask *task, f32 *pos, u8 movesFirst) {
    TrailWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != Trail_Update) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & TRAIL_IS_USED)) {
        return 0;
    }
    Vec4_Copy(work->pos, pos);
    if (work->kind == TRAIL_LIGHT) {
        LightTail_SetPos(work->lightTail, work->pos);
    } else if (movesFirst && work->first != NULL) {
        Vec3_Copy(work->first->pos, work->pos);
    }
    return 1;
}

s32 Trail_SetSize(EftTask *task, f32 size) {
    TrailWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != Trail_Update) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & TRAIL_IS_USED)) {
        return 0;
    }
    work->param.size = size;
    return 1;
}

s32 Trail_SetPointMax(EftTask *task, s32 num) {
    TrailWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != Trail_Update) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & TRAIL_IS_USED)) {
        return 0;
    }
    work->pointMax = num;
    return 1;
}

s32 Trail_SetFadeTime(EftTask *task, s32 time) {
    TrailWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != Trail_Update) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & TRAIL_IS_USED)) {
        return 0;
    }
    work->fadeTime = time;
    if (work->fadeTime < 1.0f) {
        work->fadeTime = 1.0f;
    }
    return 1;
}

s32 Trail_ChangeTex(EftTask *task, s32 idx, EmitTexSet *tex, s32 image, s32 color) {
    TrailWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != Trail_Update) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & TRAIL_IS_USED)) {
        return 0;
    }
    Trail_SetTex(work, idx, tex, image, color);
    return 1;
}

s32 Trail_SetGlowTex(EftTask *task, s32 idx) {
    TrailWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != Trail_Update) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & TRAIL_IS_USED)) {
        return 0;
    }
    work->glowTex = idx;
    return 1;
}
