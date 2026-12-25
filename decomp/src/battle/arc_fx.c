#include "common.h"
#include "battle/battle_scene.h"
#include "battle/eft_task.h"
#include "battle/emitter.h"
#include "battle/shot_fx.h"
#include "gfx/poly.h"
#include "gfx/tex_set.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/*
 * Arcs of electricity (guess): jagged bands of light that start at a point and grow outwards. An effect sends out arcs
 * at intervals; an arc is a list of parts, each a corner of the band, whose places are shaken again in every picture.
 */

#define FX_MAX 6
#define ARC_MAX 16
#define ARC_PART_MAX 500
#define ANGLE_NUM 4
#define PART_NUM_MIN 3
#define PART_NUM_MAX 7
#define FILE_TEX 0x1F

/* ArcPart.flags */
#define PART_IS_USED 1
#define PART_IS_SHOWN 2

/* Arc.flags */
#define ARC_IS_USED 1
#define ARC_IS_GROWN 2
#define ARC_IS_SHRUNK 4
#define ARC_IS_OVER 8
#define ARC_IS_BRIGHT 0x10 /* has its full colour */
#define ARC_FADES 0x20
#define ARC_MOVES 0x40
#define ARC_HAS_FLASHED 0x80

/* ArcWork.flags */
#define FX_IS_USED 1
#define FX_ENDS 2
#define FX_IS_OVER 4
#define FX_IS_ENDLESS 8
#define FX_IS_ON_TOP 0x10 /* drawn over everything */

/* ArcDesc.kind */
#define KIND_TURN 1 /* turns around the point */
#define KIND_FALL 2 /* runs downwards */
#define KIND_DIR 3  /* goes along the direction it was given */

/* ArcDesc.colorMode */
#define COLOR_CHANGES 0
#define COLOR_CHANGES_SOME 1 /* half of the arcs */

#define FRAMES 30.0f
#define RAND_RANGE 2147483647.0f
#define RAND_F() ((f32)rand() / RAND_RANGE)
#define Z_MAX 0xFFFFFF

typedef struct {
    u8 unk0;
    u8 kind;
    u8 colorMode;
    u8 num; /* how many arcs start together */
    u8 numRand;
    f32 interval;
    f32 turnMin; /* between two arcs */
    f32 turnRange;
    f32 grow; /* parts for each picture */
    f32 shrink;
    f32 lifeMin;
    f32 lifeRange; /* 0x20 */
    f32 moveRate;  /* the times below are parts of the arc's life */
    f32 widthMin;
    f32 widthRange;
    f32 flashRate; /* 0x30 */
    f32 flashWidth;
    f32 flashAlpha;
    f32 startMin; /* distance of the first part */
    f32 startRange; /* 0x40 */
    f32 endMin;     /* distance of the last part */
    f32 endRange;
    f32 heightMin;
    f32 heightMax; /* 0x50 */
    f32 noise;
    f32 dirNoise;
    f32 speedMin;
    f32 speedRange; /* 0x60 */
    f32 spinMin;
    f32 spinRange;
    f32 fadeIn;
    f32 fadeOut; /* 0x70 */
} ArcDesc;

typedef struct {
    VuVec base;
    VuVec baseRange;
    VuVec to; /* what it changes to */
    VuVec toRange;
} ArcColor;

typedef struct {
    s32 side;
    s32 texIdx; /* of the common pictures, if `tex` is NULL */
    f32 time;   /* in seconds, 0: no end */
    f32 size;
    VuVec pos; /* 0x10 */
    VuVec dir;
    s32 clutIdx; /* 0x30 */
    EmitTexSet *tex;
    ArcDesc *desc;
    ArcColor *color;
} ArcParam; /* 0x40 */

typedef struct ArcPart {
    s32 flags;
    f32 widthA;
    f32 widthB;
    f32 dist;
    f32 noise;            /* 0x10 */
    VuVec ofs;            /* 0x20 */
    VuVec shake;          /* 0x30 */
    VuVec pos;            /* 0x40 */
    VuVec color;          /* 0x50 */
    struct ArcPart *next; /* 0x60 */
} ArcPart;                /* 0x70 */

typedef struct {
    ArcPart *first;
    s32 num;
    s32 flags;
    f32 shown; /* how many parts */
    f32 time;  /* 0x10 */
    f32 life;
    f32 shrinkTime;
    f32 moveTime;
    f32 flashTime; /* 0x20 */
    f32 fadeTime;
    f32 angle[2];
    f32 spin[2]; /* 0x30 */
    f32 width;
    f32 alpha;
    f32 step;  /* 0x40: distance between two parts */
    VuVec ofs; /* 0x50 */
    VuVec move;
    s32 unk70[4];
    VuVec color; /* 0x80 */
    VuVec colorStep;
} Arc; /* 0xA0 */

typedef struct {
    ArcParam param;
    Arc arc[ARC_MAX]; /* 0x40 */
    s32 flags;        /* 0xA40 */
    u8 kind;
    s32 arcNum;
    s32 angleIdx;
    s32 partNum; /* 0xA50 */
    f32 time;
    f32 life;
    f32 delay;      /* until the next arcs */
    f32 startDelay; /* 0xA60 */
    f32 endDelay;
    f32 angleX[ANGLE_NUM]; /* 0xA68 */
    f32 angleY[ANGLE_NUM];
    TexEntry tex;  /* 0xA88 */
    TexEntry clut; /* 0xA98 */
    u64 tex0;
} ArcWork; /* 0xAB0 */

typedef struct {
    ArcPart *part;
    s32 next;
    s32 taskNum;
    ShotFxTexD fx; /* 0x10 */
} ArcSet;          /* 0x128 */

/* A quad with a colour for each corner. */
typedef struct {
    u64 tag;
    u64 vif;
    u64 gifTag;
    u64 gifRegs;
    u64 prim;
    u64 tex0;
    PacketVtx vtx[4];
} PacketQuad; /* 0x90 */

#define PACKET_QUAD_REGS 0x42142142142160

s32 Arc_AllocParts(Arc *arc, s32 num);
void Arc_FreeParts(Arc *arc);
void ArcFx_CopyTex(ArcWork *work, EmitTexSet *tex, s32 texIdx, s32 clutIdx);
void Arc_StartParts(EftTask *task, Arc *arc);
void Arc_UpdateParts(EftTask *task, Arc *arc);
void Arc_Draw(ArcParam *param, ArcWork *work, Arc *arc);
s32 Arc_Start(EftTask *task, Arc *arc);
void ArcFx_UpdateArcs(EftTask *task);
void ArcFx_DrawArcs(EftTask *task);
void ArcFx_AddArcs(EftTask *task);
void ArcFx_SendTex(ArcWork *work, ArcParam *param);
void ArcFx_Init(EftTask *task, void *param);
void ArcFx_Term(EftTask *task);
void ArcFx_Update(EftTask *task);
void ArcFx_PostUpdate(EftTask *task);
void ArcFx_Reset(EftTask *task);
void ArcFx_TaskDraw(EftTask *task);
void ArcSet_Init(EftTask *task, void *param);
void ArcSet_Term(EftTask *task);
void ArcSet_Update(EftTask *task);
void ArcSet_Reset(EftTask *task);

EftClass gArcSetClass = { ArcSet_Update, ArcSet_Init, ArcSet_Term, NULL, ArcSet_Reset };
EftClass gArcFxClass = {
    ArcFx_Update, ArcFx_Init, ArcFx_Term, ArcFx_PostUpdate, ArcFx_Reset, ArcFx_TaskDraw,
};

ArcSet *gArc = NULL;
EftGroup *gArcGroup = NULL;

/* Gives the arc as many parts as there are, `num` at most. */
s32 Arc_AllocParts(Arc *arc, s32 num) {
    ArcPart *last = NULL;
    s32 found = 0;
    s32 i;
    s32 idx;

    for (i = 0, idx = gArc->next; i < ARC_PART_MAX; i++) {
        ArcPart *part = (ArcPart *)(idx * sizeof(ArcPart) + (u32)gArc->part);

        if (part->flags == 0) {
            part->next = NULL;
            if (last == NULL) {
                arc->first = part;
            } else {
                last->next = part;
            }
            gArc->next = idx + 1;
            last = part;
            if (gArc->next >= ARC_PART_MAX) {
                gArc->next = 0;
            }
            found++;
            if (found >= num) {
                break;
            }
        }
        idx++;
        if (idx >= ARC_PART_MAX) {
            idx = 0;
        }
    }
    arc->num = found;
    return 1;
}

void Arc_FreeParts(Arc *arc) {
    ArcPart **link;

    for (link = &arc->first; *link != NULL;) {
        ArcPart *part = *link;

        link = &part->next;
        part->flags = 0;
    }
    arc->first = NULL;
}

void ArcFx_CopyTex(ArcWork *work, EmitTexSet *tex, s32 texIdx, s32 clutIdx) {
    TexEntry *entry = tex->entry;

    work->tex = *(entry + texIdx);
    work->clut = *(entry + clutIdx);
    work->param.clutIdx = clutIdx;
}

#define WRAP(angle) \
    if ((angle) >= PI) { \
        (angle) -= TWO_PI; \
    } else if ((angle) <= -PI) { \
        (angle) += TWO_PI; \
    }

void Arc_StartParts(EftTask *task, Arc *arc) {
    ArcWork *work = task->work;
    ArcDesc *desc = work->param.desc;
    VuMtx mtx;
    VuMtx identity;
    VuVec dir;
    VuVec diff;
    VuVec last;
    f32 dist;
    f32 step;
    ArcPart **link;
    ArcPart *part;
    s32 i;

    dist = desc->startMin + desc->startRange * RAND_F();
    step = desc->endMin + desc->endRange * RAND_F();
    step = (step - dist) / arc->num;
    arc->step = step;
    dist *= work->param.size;
    step *= work->param.size;
    Mtx_StoreIdentity(identity);
    i = 0;
    for (link = &arc->first; *link != NULL; link = &part->next) {
        part = *link;
        part->flags |= PART_IS_USED;
        if (desc->kind == KIND_FALL) {
            Vec4_Set(dir, 0.0f, -1.0f, 0.0f, 1.0f);
            dir[0] += desc->dirNoise * (RAND_F() - RAND_F());
            dir[2] += desc->dirNoise * (RAND_F() - RAND_F());
            Vec3_Normalize(dir, dir);
        } else if (desc->kind == KIND_DIR) {
            Vec4_Copy(dir, work->param.dir);
        } else {
            Vec4_Set(dir, 0.0f, 0.0f, 1.0f, 1.0f);
            Mtx_RotateX(mtx, identity, arc->angle[0]);
            Mtx_RotateY(mtx, mtx, arc->angle[1]);
            Mtx_MulVec4(dir, mtx, dir);
        }
        part->dist = dist;
        Vec3_Scale(part->ofs, dir, dist);
        part->ofs[3] = 1.0f;
        if (i == 0) {
            Vec4_Set(part->shake, 0.0f, 0.0f, 0.0f, 1.0f);
            part->noise = 0.0f;
        } else {
            Vec3_Sub(diff, part->ofs, last);
            diff[3] = 1.0f;
            part->noise = sqrtf(Vec3_Dot(diff, diff)) * desc->noise;
            part->shake[0] = part->noise * (RAND_F() - RAND_F());
            part->shake[1] = part->noise * (RAND_F() - RAND_F());
            part->shake[2] = part->noise * (RAND_F() - RAND_F());
            part->shake[3] = 1.0f;
        }
        Vec4_Copy(last, part->ofs);
        part->widthA = desc->widthMin + desc->widthRange * RAND_F();
        part->widthB = desc->widthMin + desc->widthRange * RAND_F();
        if (i == 0 || part->next == NULL) {
            part->widthA *= 0.2f;
            part->widthB *= 0.2f;
        }
        Vec4_Copy(part->color, arc->color);
        arc->angle[0] += arc->spin[0];
        WRAP(arc->angle[0])
        arc->angle[1] += arc->spin[1];
        WRAP(arc->angle[1])
        dist += step;
        i++;
    }
    Vec3_Copy(arc->move, diff);
}

void Arc_UpdateParts(EftTask *task, Arc *arc) {
    ArcWork *work = task->work;
    ArcDesc *desc = work->param.desc;
    ArcPart **link;
    ArcPart *part;
    s32 i = 0;

    for (link = &arc->first; *link != NULL; link = &part->next) {
        ArcPart *next;

        part = *link;
        next = part->next;

        if (i < arc->shown) {
            part->flags |= PART_IS_SHOWN;
        } else {
            part->flags &= ~PART_IS_SHOWN;
        }
        if (arc->flags & ARC_IS_GROWN) {
            if (desc->kind == KIND_TURN) {
                if (next != NULL) {
                    Vec4_Copy(part->ofs, next->ofs);
                    Vec4_Copy(part->shake, next->shake);
                } else {
                    VuMtx mtx;
                    VuVec last;
                    VuVec diff;
                    VuVec dir;

                    Vec4_Copy(last, part->ofs);
                    Vec4_Set(dir, 0.0f, 0.0f, 1.0f, 1.0f);
                    Mtx_StoreIdentity(mtx);
                    Mtx_RotateX(mtx, mtx, arc->angle[0]);
                    Mtx_RotateY(mtx, mtx, arc->angle[1]);
                    Mtx_MulVec4(dir, mtx, dir);
                    Vec3_Scale(part->ofs, dir, part->dist);
                    part->ofs[3] = 1.0f;
                    Vec3_Sub(diff, last, part->ofs);
                    diff[3] = 1.0f;
                    part->noise = sqrtf(Vec3_Dot(diff, diff)) * desc->noise;
                    part->shake[0] = part->noise * (RAND_F() - RAND_F());
                    part->shake[1] = part->noise * (RAND_F() - RAND_F());
                    part->shake[2] = part->noise * (RAND_F() - RAND_F());
                    part->shake[3] = 1.0f;
                    arc->angle[0] += arc->spin[0];
                    WRAP(arc->angle[0])
                    arc->angle[1] += arc->spin[1];
                    WRAP(arc->angle[1])
                }
            } else if (desc->kind == KIND_FALL) {
                if (next != NULL) {
                    Vec4_Copy(part->ofs, next->ofs);
                    Vec4_Copy(part->shake, next->shake);
                } else {
                    Vec4_Set(arc->move, 0.0f, -1.0f, 0.0f, 1.0f);
                    arc->move[0] += desc->dirNoise * (RAND_F() - RAND_F());
                    arc->move[2] += desc->dirNoise * (RAND_F() - RAND_F());
                    Vec3_Normalize(arc->move, arc->move);
                    Vec3_Scale(arc->move, arc->move, arc->step);
                    Vec3_Scale(arc->move, arc->move, desc->speedMin + desc->speedRange * RAND_F());
                    Vec3_Add(part->ofs, part->ofs, arc->move);
                    part->shake[0] = part->noise * (RAND_F() - RAND_F());
                    part->shake[1] = part->noise * (RAND_F() - RAND_F());
                    part->shake[2] = part->noise * (RAND_F() - RAND_F());
                    part->shake[3] = 1.0f;
                }
            } else {
                Vec3_Add(part->ofs, part->ofs, arc->move);
                part->shake[0] = part->noise * (RAND_F() - RAND_F());
                part->shake[1] = part->noise * (RAND_F() - RAND_F());
                part->shake[2] = part->noise * (RAND_F() - RAND_F());
                part->shake[3] = 1.0f;
            }
        }
        Vec3_Add4(part->pos, work->param.pos, arc->ofs, part->ofs, part->shake);
        part->pos[3] = 1.0f;
        Vec4_Copy(part->color, arc->color);
        part->color[3] *= arc->alpha;
        if (part->color[3] > 255.0f) {
            part->color[3] = 255.0f;
        }
        if (desc->kind == 0 || desc->kind == KIND_DIR) {
            if (i >= arc->shown - 1.0f) {
                part->color[3] *= 0.0f;
            } else if (i >= arc->shown - 2.0f) {
                part->color[3] *= 0.5f;
            }
        }
        i++;
    }
}

void Arc_Draw(ArcParam *param, ArcWork *work, Arc *arc) {
    VuVec st[4] = {
        { 0.0f, 0.0f, 1.0f, 0.0f },
        { 0.0f, 1.0f, 1.0f, 0.0f },
        { 1.0f, 0.0f, 1.0f, 0.0f },
        { 1.0f, 1.0f, 1.0f, 0.0f },
    };
    VuVec pos[4];
    VuVec last[2];
    VuVec stq[4];
    VuVec eye;
    VuVec side;
    VuVec toEye;
    VuVec a;
    VuVec b;
    EmitPos screen[4] __attribute__((aligned(16)));
    IVec4 color;
    IVec4 colorNext;
    u64 tex0;
    s32 isFirst = 1;
    ArcPart **link;
    ArcPart *part;

    if (param->tex == NULL) {
        TexEntry *entry = &gArc->fx.tex.entry[param->texIdx];

        tex0 = entry->tex0;
    } else {
        tex0 = work->tex0;
    }
    Vec4_Copy(eye, D_00387A34->pos);
    for (link = &arc->first; *link != NULL; link = &part->next) {
        ArcPart *next;
        PacketQuad *packet;
        s32 z;
        s32 i;
        s32 isOff;

        part = *link;
        next = part->next;
        if (next == NULL) {
            continue;
        }
        if (!(part->flags & PART_IS_SHOWN)) {
            continue;
        }
        Vec3_Sub(side, next->pos, part->pos);
        Vec3_Sub(toEye, part->pos, eye);
        Vec3_Cross(side, side, toEye);
        Vec3_Normalize(side, side);
        if (isFirst) {
            Vec3_Scale(a, side, part->widthA * arc->width);
            Vec3_Scale(b, side, part->widthB * arc->width);
            Vec3_Add(pos[0], part->pos, a);
            Vec3_Sub(pos[1], part->pos, b);
        } else {
            Vec3_Copy(pos[0], last[0]);
            Vec3_Copy(pos[1], last[1]);
        }
        isFirst = 0;
        Vec3_Scale(a, side, next->widthA * arc->width);
        Vec3_Scale(b, side, next->widthB * arc->width);
        Vec3_Add(pos[2], next->pos, a);
        Vec3_Sub(pos[3], next->pos, b);
        Vec3_Copy(last[0], pos[2]);
        Vec3_Copy(last[1], pos[3]);
        isOff = !Vu0Cur_ProjectPoints(&screen[0].x, pos, 4, 1);
        if (isOff) {
            continue;
        }
        packet = (PacketQuad *)gPacketCur;
        gPacketCur += sizeof(PacketQuad);
        if (packet == NULL) {
            return;
        }
        packet->prim = 0x5C;
        packet->tag = PACKET_TAG(8);
        packet->gifTag = 0xE400000000008001;
        packet->gifRegs = PACKET_QUAD_REGS;
        for (i = 0; i < 4; i++) {
            f32 q = 1.0f / screen[i].w;

            Vec3_Scale(stq[i], st[i], q);
        }
        Vec4_ToInt(color, part->color);
        Vec4_ToInt(colorNext, next->color);
        z = (screen[0].z + screen[2].z + (screen[3].z + screen[1].z)) >> 10;
        if (work->flags & FX_IS_ON_TOP) {
            for (i = 0; i < 4; i++) {
                screen[i].z = Z_MAX;
            }
        }
        packet->vtx[0].r = color[0];
        packet->vtx[0].g = color[1];
        packet->vtx[0].b = color[2];
        packet->vtx[0].a = color[3];
        packet->vtx[0].q = stq[0][2];
        packet->vtx[1].r = color[0];
        packet->vtx[1].g = color[1];
        packet->vtx[1].b = color[2];
        packet->vtx[1].a = color[3];
        packet->vtx[1].q = stq[1][2];
        packet->vtx[2].r = colorNext[0];
        packet->vtx[2].g = colorNext[1];
        packet->vtx[2].b = colorNext[2];
        packet->vtx[2].a = colorNext[3];
        packet->vtx[2].q = stq[2][2];
        packet->vtx[3].r = colorNext[0];
        packet->vtx[3].g = colorNext[1];
        packet->vtx[3].b = colorNext[2];
        packet->vtx[3].a = colorNext[3];
        packet->vtx[3].q = stq[3][2];
        packet->vtx[0].s = stq[0][0];
        packet->vtx[0].t = stq[0][1];
        packet->vtx[1].s = stq[1][0];
        packet->vtx[1].t = stq[1][1];
        packet->vtx[2].s = stq[2][0];
        packet->vtx[2].t = stq[2][1];
        packet->vtx[3].s = stq[3][0];
        packet->vtx[3].t = stq[3][1];
        packet->vtx[0].x = screen[0].x;
        packet->vtx[0].y = screen[0].y;
        packet->vtx[0].z = screen[0].z;
        packet->vtx[0].f = 0xFF;
        packet->vtx[1].x = screen[1].x;
        packet->vtx[1].y = screen[1].y;
        packet->vtx[1].z = screen[1].z;
        packet->vtx[1].f = 0xFF;
        packet->vtx[2].x = screen[2].x;
        packet->vtx[2].y = screen[2].y;
        packet->vtx[2].z = screen[2].z;
        packet->vtx[2].f = 0xFF;
        packet->vtx[3].x = screen[3].x;
        packet->vtx[3].y = screen[3].y;
        packet->vtx[3].z = screen[3].z;
        packet->vtx[3].f = 0xFF;
        packet->tex0 = tex0;
        Packet_Add(packet, z, 1);
    }
}

s32 Arc_Start(EftTask *task, Arc *arc) {
    ArcWork *work = task->work;
    ArcDesc *desc = work->param.desc;
    ArcColor *color = work->param.color;
    f32 value;

    arc->first = NULL;
    Arc_AllocParts(arc, work->partNum);
    if (arc->num < PART_NUM_MIN) {
        Arc_FreeParts(arc);
        return 0;
    }
    arc->flags |= ARC_IS_USED;
    arc->life = (desc->lifeMin + desc->lifeRange * RAND_F()) * FRAMES;
    arc->time = 0.0f;
    arc->moveTime = arc->life * desc->moveRate;
    arc->flashTime = arc->life * desc->flashRate;
    arc->fadeTime = arc->life - desc->fadeOut;
    if (desc->shrink <= arc->time) {
        arc->flags |= ARC_IS_SHRUNK;
    } else {
        value = arc->num / desc->shrink;
        arc->shrinkTime = arc->life - value;
    }
    arc->shown = 0.0f;
    arc->width = 1.0f;
    arc->alpha = 1.0f;
    arc->color[0] = color->baseRange[0] * RAND_F();
    arc->color[1] = color->baseRange[1] * RAND_F();
    arc->color[2] = color->baseRange[2] * RAND_F();
    Vec3_Add(arc->color, arc->color, color->base);
    if (desc->fadeIn > 0.0f) {
        arc->color[3] = 0.0f;
    } else {
        arc->color[3] = color->base[3] + color->baseRange[3] * RAND_F();
    }
    arc->colorStep[0] = 0.0f;
    arc->colorStep[1] = 0.0f;
    arc->colorStep[2] = 0.0f;
    if (desc->colorMode == COLOR_CHANGES || (desc->colorMode == COLOR_CHANGES_SOME && !(rand() & 1))) {
        arc->colorStep[0] = color->toRange[0] * RAND_F();
        arc->colorStep[1] = color->toRange[1] * RAND_F();
        arc->colorStep[2] = color->toRange[2] * RAND_F();
        Vec3_Add(arc->colorStep, arc->colorStep, color->to);
        Vec3_Sub(arc->colorStep, arc->colorStep, color->base);
        Vec3_Scale(arc->colorStep, arc->colorStep, 1.0f / arc->life);
    }
    if (desc->fadeIn > 0.0f) {
        value = color->base[3] + color->baseRange[3] * RAND_F();
        arc->colorStep[3] = value / desc->fadeIn;
    } else {
        arc->colorStep[3] = 0.0f;
    }
    arc->angle[0] = work->angleX[work->angleIdx];
    arc->angle[1] = work->angleY[work->angleIdx];
    if (desc->kind == KIND_TURN) {
        if (!(work->angleIdx & 1)) {
            value = desc->spinMin + desc->spinRange * RAND_F();
            arc->spin[0] = value / arc->num;
            value = desc->spinMin + desc->spinRange * RAND_F();
            arc->spin[1] = value / arc->num;
        } else {
            value = desc->spinMin + desc->spinRange * RAND_F();
            arc->spin[0] = -value / arc->num;
            value = desc->spinMin + desc->spinRange * RAND_F();
            arc->spin[1] = -value / arc->num;
        }
    } else {
        arc->spin[0] = 0.0f;
        arc->spin[1] = 0.0f;
    }
    if (desc->kind == KIND_FALL) {
        VuMtx mtx;

        value = (desc->heightMax - desc->heightMin) * RAND_F();
        Vec4_Set(arc->ofs, 0.0f, 0.0f, value + desc->heightMin, 1.0f);
        Mtx_StoreIdentity(mtx);
        Mtx_RotateY(mtx, mtx, arc->angle[1]);
        Mtx_MulVec4(arc->ofs, mtx, arc->ofs);
    } else {
        Vec4_Set(arc->ofs, 0.0f, 0.0f, 0.0f, 1.0f);
    }
    Arc_StartParts(task, arc);
    value = desc->speedMin + desc->speedRange * RAND_F();
    arc->spin[0] *= value;
    arc->spin[1] *= value;
    Vec3_Scale(arc->move, arc->move, value);
    Vec3_Scale(arc->move, arc->move, 1.0f);
    Vec4_Scale(arc->colorStep, arc->colorStep, 1.0f);
    work->arcNum++;
    return 1;
}

void ArcFx_UpdateArcs(EftTask *task) {
    ArcWork *work = task->work;
    ArcDesc *desc = work->param.desc;
    Arc *arc = work->arc;
    s32 i;

    for (i = 0; i < ARC_MAX; i++, arc++) {
        if (!(arc->flags & ARC_IS_USED)) {
            continue;
        }
        if (!(arc->flags & ARC_IS_OVER)) {
            if (!(arc->flags & ARC_IS_GROWN)) {
                arc->shown += desc->grow;
                if (arc->shown >= arc->num) {
                    arc->flags |= ARC_IS_GROWN;
                    arc->shown = arc->num;
                }
            }
            if (!(arc->flags & ARC_IS_SHRUNK)) {
                if (arc->time >= arc->shrinkTime) {
                    arc->shown -= desc->shrink;
                    if (arc->shown <= 0.0f) {
                        arc->flags |= ARC_IS_SHRUNK;
                        arc->shown = 0.0f;
                    }
                }
            }
            if (!(arc->flags & ARC_IS_BRIGHT)) {
                if (arc->time >= desc->fadeIn) {
                    arc->flags |= ARC_IS_BRIGHT;
                    arc->colorStep[3] = 0.0f;
                }
            }
            if (!(arc->flags & ARC_FADES)) {
                if (arc->time >= arc->fadeTime) {
                    f32 rest = arc->life - arc->time;

                    arc->flags |= ARC_FADES;
                    arc->colorStep[3] = -arc->color[3] / rest;
                }
            }
            if (!(arc->flags & ARC_MOVES)) {
                if (arc->time >= arc->moveTime) {
                    arc->flags |= ARC_MOVES;
                }
            }
            if (!(arc->flags & ARC_HAS_FLASHED)) {
                if (arc->time >= arc->flashTime) {
                    arc->width = desc->flashWidth;
                    arc->alpha = desc->flashAlpha;
                    arc->flags |= ARC_HAS_FLASHED;
                }
            } else {
                arc->width = 1.0f;
                arc->alpha = 1.0f;
            }
            Vec4_Add(arc->color, arc->color, arc->colorStep);
            Vec4_Clamp(arc->color, arc->color, 0.0f, 255.0f);
            Arc_UpdateParts(task, arc);
            arc->time += 1.0f;
            if (arc->time >= arc->life) {
                arc->flags |= ARC_IS_OVER;
            }
        } else {
            Arc_FreeParts(arc);
            arc->flags = 0;
            work->arcNum--;
        }
    }
}

void ArcFx_DrawArcs(EftTask *task) {
    ArcWork *work = task->work;
    Arc *arc = work->arc;
    s32 i;

    for (i = 0; i < ARC_MAX; i++, arc++) {
        if (arc->flags & ARC_IS_USED) {
            Arc_Draw(&work->param, work, arc);
        }
    }
}

void ArcFx_AddArcs(EftTask *task) {
    ArcWork *work = task->work;
    ArcDesc *desc = work->param.desc;
    s32 isFull = 0;

    while (work->delay <= 0.0f) {
        s32 num = desc->num;

        if (desc->numRand >= 2) {
            num += rand() % desc->numRand;
        }
        for (; num > 0; num--) {
            Arc *arc;
            f32 turn;
            s32 i;

            isFull = 1;
            arc = NULL;
            for (i = 0; i < ARC_MAX; i++) {
                if (work->arc[i].flags == 0) {
                    isFull = 0;
                    arc = &work->arc[i];
                    break;
                }
            }
            if (isFull) {
                break;
            }
            if (!Arc_Start(task, arc)) {
                break;
            }
            if (!(work->angleIdx & 1)) {
                turn = desc->turnMin + desc->turnRange * RAND_F();
                work->angleX[work->angleIdx] += turn;
                turn = desc->turnMin + desc->turnRange * RAND_F();
                work->angleY[work->angleIdx] += turn;
            } else {
                turn = desc->turnMin + desc->turnRange * RAND_F();
                work->angleX[work->angleIdx] -= turn;
                turn = desc->turnMin + desc->turnRange * RAND_F();
                work->angleY[work->angleIdx] -= turn;
            }
            WRAP(work->angleX[work->angleIdx])
            WRAP(work->angleY[work->angleIdx])
            work->angleIdx++;
            if (work->angleIdx >= ANGLE_NUM) {
                work->angleIdx = 0;
            }
        }
        work->delay += desc->interval;
        if (isFull) {
            break;
        }
    }
}

/* The first effect of a picture sends the set, the others take the places from it. */
void ArcFx_SendTex(ArcWork *work, ArcParam *param) {
    if (param->tex == NULL) {
        ShotFxTexD *fx = &gArc->fx;
        FxTexD *tex = &fx->tex;

        if (tex->isSent == 0) {
            fx->tex.tex0 = EftTex_AddImage(&tex->entry[0], 1, 0);
            tex->entry[param->texIdx].tex0 = fx->tex.tex0 | (EftTex_AddClut(&tex->entry[param->texIdx]) << 37);
            tex->isSent |= 1 << param->texIdx;
        } else {
            s32 bit = 1;

            if (!(tex->isSent & (bit << param->texIdx))) {
                tex->entry[param->texIdx].tex0 = fx->tex.tex0 | (EftTex_AddClut(&tex->entry[param->texIdx]) << 37);
                tex->isSent |= bit << param->texIdx;
            }
        }
    } else {
        s32 bit = 1;

        if (!(param->tex->isSent & (bit << param->clutIdx))) {
            work->tex0 = EftTex_AddImage(&work->tex, 1, 0);
            work->tex0 |= EftTex_AddClut(&work->clut) << 37;
            param->tex->entry[param->clutIdx].tex0 = work->tex0;
            param->tex->isSent |= bit << param->clutIdx;
        } else {
            work->tex0 = param->tex->entry[param->clutIdx].tex0;
        }
    }
}

#ifdef NON_MATCHING
void ArcFx_Init(EftTask *task, void *arg) {
    ArcParam *param = arg;
    ArcWork *work = task->work;
    f32 time;

    memset(work, 0, sizeof(ArcWork));
    work->param = *param;
    work->flags |= FX_IS_USED;
    time = param->time;
    if (time <= 0.0f) {
        work->flags |= FX_IS_ENDLESS;
    } else {
        work->time = 0.0f;
        work->life = time * FRAMES;
    }
    work->partNum = PART_NUM_MAX;
    work->angleX[0] = 0.0f;
    work->angleY[0] = 0.0f;
    work->angleX[1] = PI;
    work->angleY[1] = 0.0f;
    work->angleX[2] = 0.0f;
    work->angleY[2] = PI;
    work->angleX[3] = PI;
    work->angleY[3] = PI;
    ArcFx_CopyTex(work, param->tex, param->clutIdx, param->clutIdx);
    gArc->taskNum++;
}
#else
INCLUDE_ASM("asm/nonmatchings/battle/arc_fx", ArcFx_Init);
#endif

void ArcFx_Term(EftTask *task) {
    ArcWork *work = task->work;
    Arc *arc = work->arc;
    s32 i;

    work->flags = 0;
    for (i = 0; i < ARC_MAX; i++, arc++) {
        Arc_FreeParts(arc);
        arc->flags = 0;
    }
    gArc->taskNum--;
}

void ArcFx_Update(EftTask *task) {
    ArcWork *work = task->work;
    s32 isBusy = 0;
    s32 i;

    if (!BtlScene_IsEffectStopped(work->param.side, work->kind)) {
        if (!(work->flags & FX_ENDS) || work->endDelay > 0.0f) {
            if (work->startDelay <= 0.0f) {
                if (work->delay <= 0.0f) {
                    ArcFx_AddArcs(task);
                } else {
                    work->delay -= 1.0f;
                }
            } else {
                work->startDelay -= 1.0f;
            }
        }
        if ((work->flags & FX_ENDS) && work->endDelay > 0.0f) {
            work->endDelay -= 1.0f;
        }
        ArcFx_UpdateArcs(task);
        if (!(work->flags & FX_IS_ENDLESS) && work->startDelay <= 0.0f) {
            work->time += 1.0f;
            if (work->time >= work->life) {
                work->flags |= FX_ENDS;
            }
        }
        if ((work->flags & FX_ENDS) && work->endDelay <= 0.0f) {
            for (i = 0; i < ARC_MAX; i++) {
                if (work->arc[i].flags != 0) {
                    isBusy = 1;
                    break;
                }
            }
            if (!isBusy) {
                work->flags |= FX_IS_OVER;
            }
        }
    }
    if (work->flags & FX_IS_OVER) {
        EftTask_End(task);
    } else {
        ArcFx_SendTex(work, &work->param);
    }
}

void ArcFx_PostUpdate(EftTask *task) {
}

void ArcFx_Reset(EftTask *task) {
    EftTask_End(task);
}

void ArcFx_TaskDraw(EftTask *task) {
    ArcWork *work = task->work;

    if (BtlScene_IsEffectHidden(work->param.side, work->kind)) {
        return;
    }
    if ((work->flags & FX_IS_ON_TOP) && !BtlScene_IsCharInView(work->param.side)) {
        return;
    }
    Vu0Cur_Push();
    Vu0Cur_LoadMtx(D_00387A34->toScreen);
    ArcFx_DrawArcs(task);
    Vu0Cur_Pop();
}

void ArcSet_Init(EftTask *task, void *param) {
    gArc = EftHeap_Alloc(EftHeap_GetCur(), sizeof(ArcSet));
    memset(gArc, 0, sizeof(ArcSet));
    gArc->part = EftHeap_Alloc(EftHeap_GetCur(), ARC_PART_MAX * sizeof(ArcPart));
    memset(gArc->part, 0, ARC_PART_MAX * sizeof(ArcPart));
    gArc->fx.texFile = BtlScene_GetCommonEntry(FILE_TEX);
    TexSet_Read16((EmitTexSet *)&gArc->fx.tex, gArc->fx.texFile);
    gArcGroup = EftTask_MakeGroup(task, FX_MAX, sizeof(ArcWork));
}

void ArcSet_Term(EftTask *task) {
    EftHeap_Free(EftHeap_GetCur(), gArc->part);
    EftHeap_Free(EftHeap_GetCur(), gArc);
    gArc = NULL;
}

void ArcSet_Update(EftTask *task) {
    if (gArc->taskNum > 0) {
        gArc->fx.tex.isSent = 0;
    }
}

void ArcSet_Reset(EftTask *task) {
}

EftTask *ArcFx_Add(ArcParam *param) {
    ArcParam p = *param;

    return EftTask_Add(gArcGroup, &gArcFxClass, &p);
}

/* No new arcs; those that are there live on. */
s32 ArcFx_Stop(EftTask *task) {
    ArcWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != ArcFx_Update) {
        return 0;
    }
    work = task->work;
    if (work == NULL) {
        return 0;
    }
    if (!(work->flags & FX_IS_USED)) {
        return 0;
    }
    work->flags |= FX_ENDS;
    return 1;
}

s32 ArcFx_Free(EftTask *task) {
    ArcWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != ArcFx_Update) {
        return 0;
    }
    work = task->work;
    if (work == NULL) {
        return 0;
    }
    if (!(work->flags & FX_IS_USED)) {
        return 0;
    }
    work->flags |= FX_IS_OVER;
    return 1;
}

s32 ArcFx_IsAlive(EftTask *task) {
    ArcWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != ArcFx_Update) {
        return 0;
    }
    work = task->work;
    if (work == NULL) {
        return 0;
    }
    if (work->flags & FX_IS_USED) {
        return 1;
    }
    return 0;
}

s32 ArcFx_SetPos(EftTask *task, f32 *pos) {
    ArcWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != ArcFx_Update) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & FX_IS_USED)) {
        return 0;
    }
    Vec3_Copy(work->param.pos, pos);
    return 1;
}

#ifdef NON_MATCHING
/* The arcs that are there come along at once. */
s32 ArcFx_Jump(EftTask *task, f32 *pos) {
    ArcWork *work;
    Arc *arc;
    s32 i;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != ArcFx_Update) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & FX_IS_USED)) {
        return 0;
    }
    Vec3_Copy(work->param.pos, pos);
    arc = work->arc;
    for (i = 0; i < ARC_MAX; i++, arc++) {
        if (arc->flags & ARC_IS_USED) {
            ArcPart **link;
            ArcPart *part;

            for (link = &arc->first; *link != NULL; link = &part->next) {
                part = *link;
                Vec3_Add4(part->pos, work->param.pos, arc->ofs, part->ofs, part->shake);
                part->pos[3] = 1.0f;
            }
        }
    }
    return 1;
}
#else
INCLUDE_ASM("asm/nonmatchings/battle/arc_fx", ArcFx_Jump);
#endif

s32 ArcFx_SetSize(EftTask *task, f32 size) {
    ArcWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != ArcFx_Update) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & FX_IS_USED)) {
        return 0;
    }
    work->param.size = size;
    return 1;
}

s32 ArcFx_SetPartNum(EftTask *task, s32 num) {
    ArcWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != ArcFx_Update) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & FX_IS_USED)) {
        return 0;
    }
    work->partNum = num;
    if (num < PART_NUM_MIN) {
        work->partNum = PART_NUM_MIN;
    } else if (num > PART_NUM_MAX) {
        work->partNum = PART_NUM_MAX;
    }
    return 1;
}

s32 ArcFx_SetStartDelay(EftTask *task, f32 time) {
    ArcWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != ArcFx_Update) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & FX_IS_USED)) {
        return 0;
    }
    work->startDelay = time;
    return 1;
}

s32 ArcFx_SetEndDelay(EftTask *task, f32 time) {
    ArcWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != ArcFx_Update) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & FX_IS_USED)) {
        return 0;
    }
    work->endDelay = time;
    return 1;
}

s32 ArcFx_SetTex(EftTask *task, EmitTexSet *tex, s32 texIdx, s32 clutIdx) {
    ArcWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != ArcFx_Update) {
        return 0;
    }
    work = task->work;
    if (!(work->flags & FX_IS_USED)) {
        return 0;
    }
    ArcFx_CopyTex(work, tex, texIdx, clutIdx);
    return 1;
}

/* Seen through everything, but only while its fighter is in view. */
s32 ArcFx_SetOnTop(EftTask *task) {
    ArcWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != ArcFx_Update) {
        return 0;
    }
    work = task->work;
    if (work == NULL) {
        return 0;
    }
    if (!(work->flags & FX_IS_USED)) {
        return 0;
    }
    work->flags |= FX_IS_ON_TOP;
    return 1;
}

/* `kind`: see BtlScene_IsEffectStopped. */
s32 ArcFx_SetKind(EftTask *task, s32 kind) {
    ArcWork *work;

    if (task == NULL) {
        return 0;
    }
    if (task->cls->update != ArcFx_Update) {
        return 0;
    }
    work = task->work;
    if (work == NULL) {
        return 0;
    }
    if (!(work->flags & FX_IS_USED)) {
        return 0;
    }
    work->kind = kind;
    return 1;
}
