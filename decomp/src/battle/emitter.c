#include "common.h"
#include "battle/battle_scene.h"
#include "battle/eft_task.h"
#include "gfx/poly.h"
#include "gfx/tex_set.h"
#include "sys/lib.h"
#include "sys/math3d.h"
#include "sys/vu0.h"

/*
 * Emitters: each sends out small pictures ("parts"), either from a point to all sides or along a line, as a table
 * describes it. The parts of all emitters come from one pool.
 */

#define PART_MAX 150
#define EMIT_TASK_NUM 12
#define EMIT_FRAME_MAX 16
#define EMIT_TEX_MAX 16

#define PI 3.1415927f
#define TWO_PI 6.2831853f

/* Bits of a part. */
#define PART_GROWS_A 0x1
#define PART_USED 0x2
#define PART_GROWS_B 0x8
#define PART_FADES_IN 0x40
#define PART_FADES_OUT 0x80
#define PART_KEEPS_COLOR 0x100

/* Bits of an emitter. */
#define EMIT_READY 0x2
#define EMIT_STOPS 0x4 /* the rest time runs */
#define EMIT_ENDS 0x10 /* when the last part is gone */
#define EMIT_CLEAR 0x20
#define EMIT_ONE_VIEW 0x200 /* only where the fighter is in view, in front of everything */

/* Bits of the description. */
#define DESC_LINE 0x1
#define DESC_POINT 0x2
#define DESC_OUTWARD 0x8 /* the pictures look away from the point */
#define DESC_FLAT 0x10
#define DESC_LINE_QUAD 0x20
#define DESC_KEEP_COLOR 0x80
#define DESC_MAY_KEEP_COLOR 0x100
#define DESC_MIRROR 0x200
#define DESC_LAYER0 0x400
#define DESC_ANY_TURN 0x1000
#define DESC_ANY_FRAME 0x2000

typedef struct {
    f32 x;
    f32 y;
    f32 z;
    f32 w;
} __attribute__((aligned(16))) EmitVec;

typedef struct {
    f32 x;
    f32 y;
    f32 z;
    f32 w;
} EmitCorner;

typedef struct {
    f32 width;
    f32 height;
} EmitSize;

typedef struct {
    VuMtx m;
} __attribute__((aligned(16))) EmitMtx;

typedef struct {
    s32 x;
    s32 y;
    s32 z;
    s32 w;
} EmitPos;

typedef struct {
    TexEntry entry[EMIT_TEX_MAX];
    s32 num;
    s32 isSent; /* a bit for each */
} EmitTexSet;

typedef struct {
    f32 from[4]; /* [3]: the alpha at its height */
    f32 fromRange[4];
    f32 to[4];
    f32 toRange[4];
} EmitColor; /* 0x40 */

/* Most values are a base and a range. Angles in half turns (guess). */
typedef struct {
    f32 tilt;
    f32 tiltRange;
    f32 angle; /* 0x8 */
    f32 angleRange;
    f32 around; /* 0x10 */
    f32 aroundMax;
    f32 turn; /* 0x18 */
    f32 turnRange;
    f32 yaw; /* 0x20: for each part */
    f32 pitchA;
    f32 pitchARange;
    f32 pitchB;
    f32 pitchBRange; /* 0x30 */
    f32 offsetX;
    f32 offsetY;
    f32 dist; /* 0x3C */
    f32 distRange;
    f32 distMin;
    f32 width[3]; /* 0x48: at the start, in between, at the end */
    f32 widthRange[3];
    f32 height[3]; /* 0x60 */
    f32 heightRange[3];
    f32 fadeInTo; /* 0x78: 0 to 1 */
    f32 fadeOutFrom;
    f32 growAt; /* 0x80: where the size in between is */
    f32 life;
    f32 lifeRange;
    f32 delay;
    f32 delayRange; /* 0x90 */
    f32 step; /* how many in a circle, or how far apart on a line */
    f32 shiftMin;
    f32 shiftMax;
    u8 rows; /* 0xA0: of the pictures in the file */
    u8 cols;
    u8 frameTime;
    s32 flags; /* 0xA4 */
} EmitDesc;

typedef struct EmitPart {
    VuVec pos;
    VuVec dir; /* 0x10 */
    VuVec color;
    VuVec colorStep; /* 0x30 */
    VuVec quad[4];
    f32 fadeIn; /* 0x80 */
    f32 fadeOut;
    f32 width;
    f32 height;
    f32 widthStepA; /* 0x90 */
    f32 widthStepB;
    f32 heightStepA;
    f32 heightStepB;
    f32 tilt; /* 0xA0 */
    f32 angle;
    f32 turn;
    f32 yaw;
    f32 age; /* 0xB0 */
    f32 delay;
    f32 life;
    u8 tex;
    u8 frame;
    u16 flags; /* 0xBE */
    struct EmitPart *next;
    struct EmitPart *prev;
} EmitPart; /* 0xD0 */

typedef struct {
    EmitPart part[PART_MAX];
    s32 cur; /* 0x79E0 */
    EftGroup *group;
} EmitSet; /* 0x79F0 */

typedef struct {
    EmitTexSet *tex;
    TexEntry image; /* 0x8 */
    TexEntry clut;
    u64 tex0; /* 0x28 */
    EmitDesc *desc; /* 0x30 */
    EmitColor *color;
    EmitVec pos; /* 0x40 */
    EmitVec from;
    EmitVec to; /* 0x60 */
    EmitVec dir;
    f32 scale; /* 0x80 */
    f32 time;
    f32 length;
    f32 delay;
    f32 rest; /* 0x90 */
    s32 side;
    f32 st[EMIT_FRAME_MAX][4]; /* 0x98: s and t of the first corner, then of the last */
    u8 texIdx; /* 0x198 */
    u8 frameNum;
    s32 flags; /* 0x19C */
    u8 kind;
    EmitPart *first; /* 0x1A4 */
    EmitPart *last;
} EmitWork; /* 0x1B0 */

typedef struct {
    EmitDesc *desc;
    EmitColor *color;
    EmitTexSet *tex;
    EmitVec pos; /* 0x10 */
    EmitVec from;
    EmitVec to; /* 0x30 */
    EmitVec unk40;
    f32 scale; /* 0x50 */
    f32 time; /* in seconds, 0: no end (guess) */
    s32 texIdx;
    s32 side;
} EmitParam; /* 0x60 */

typedef struct {
    f32 s;
    f32 t;
    u64 x : 16;
    u64 y : 16;
    u64 z : 24;
    u64 f : 8;
} SpriteVtx;

typedef struct {
    u64 tag;
    u64 vif;
    u64 gifTag;
    u64 gifRegs;
    u64 prim;
    u64 tex0;
    u8 r; /* 0x30 */
    u8 g;
    u8 b;
    u8 a;
    f32 q;
    SpriteVtx vtx[4];
    u64 unused;
} PacketSprite; /* 0x80 */

typedef struct {
    u8 unk0[0x100];
    VuMtx toScreen; /* 0x100 */
    u8 unk140[0xB0];
    VuVec pos; /* 0x1F0 */
    u8 unk200[0x24];
    f32 scale; /* 0x224 */
} EmitCamera;

extern EmitCamera *D_00387A34;

void *func_001EBEB8(s32 heap, s32 size);
void func_001EBF50(s32 heap, void *ptr);
s32 func_001EBFD8(void);
u64 func_001F3918(TexEntry *entry, s32 a, s32 b);
u64 func_001F39D8(TexEntry *entry);
void func_0029D920(VuMtx mtx);
f32 func_0030D610(f32 x); /* arc sine */
void PolyVtx_DrawFixedZ(PolyVtx *poly, VuMtx mtx, TexEntry *tex, s32 layer, u32 depth);

void EmitSet_Init(EftTask *task, void *param);
void EmitSet_Term(EftTask *task);
void EmitSet_Update(EftTask *task);
void EmitSet_Reset(EftTask *task);
void Emit_Init(EftTask *task, void *param);
void Emit_Term(EftTask *task);
void Emit_Update(EftTask *task);
void Emit_PostUpdate(EftTask *task);
void Emit_Reset(EftTask *task);
void Emit_Draw(EftTask *task);
s32 Emit_FillPoint(EmitWork *work);
void EmitPart_PlaceAround(EmitPart *part, EmitMtx mtx, EmitDesc *desc, f32 pitchA, f32 pitchB, f32 yaw);
s32 Emit_FillLine(EmitWork *work);
void EmitPart_PlaceOnLine(EmitPart *part, EmitDesc *desc, EmitVec pos, EmitVec dir, f32 scale, f32 yaw, s32 idx);
s32 Emit_Fill(EmitWork *work);
void EmitPart_Init(EmitPart *part, EmitDesc *desc, EmitColor *color, u8 frameNum, u8 texIdx);
void Emit_DrawSprites(EmitWork *work, s32 layer, u8 isWorld, u8 isRelative, u8 isMirrored, f32 offsetX, f32 offsetY);
void Emit_DrawPointQuads(EmitWork *work, s32 layer, u8 isOutward, u8 isMirrored, f32 offsetX, f32 offsetY);
void Emit_DrawLineQuads(EmitWork *work, s32 layer, u8 isMirrored);
void EmitPart_Add(EmitPart **first, EmitPart **last, EmitPart *part);
void EmitPart_Remove(EmitPart **first, EmitPart **last, EmitPart *part);
EmitPart *EmitPart_GetFree(void);
void EmitPart_SetLineQuad(EmitPart *part, EmitMtx mtx, EmitVec pos, EmitVec dir, f32 scale, f32 offsetX, f32 offsetY);
void EmitPart_SetOutwardQuad(EmitPart *part, EmitMtx mtx, EmitVec pos, f32 scale, f32 offsetX, f32 offsetY);
s32 EmitPart_SetFlatQuad(EmitPart *part, EmitMtx mtx, EmitVec pos, f32 scale, f32 offsetX, f32 offsetY);
void Emit_SetFrames(EmitWork *work, s32 rows, s32 cols);
void Emit_DrawQuad(VuVec *quad, EmitMtx mtx, EmitVec stA, EmitVec stB, EmitVec color, s32 layer, u8 isFront, TexEntry *tex);
void Emit_DrawSprite(u8 r, u8 g, u8 b, u8 a, f32 x, f32 y, f32 z, s32 moveX, s32 moveY, u32 width, u32 height, f32 s0,
                     f32 t0, f32 s1, f32 t1, f32 angle, s32 unk, u32 scale, f32 yaw, s32 context, s32 layer, u8 isFront,
                     u64 tex0);
void Emit_AddSprite(u8 r, u8 g, u8 b, u8 a, s32 x0, s32 y0, s32 x1, s32 y1, s32 x2, s32 y2, s32 x3, s32 y3, f32 s0, f32 t0,
                    f32 s1, f32 t1, s32 z, s32 order, s32 unk, s32 context, s32 layer, u64 tex0);
s32 Emit_IsOffScreen(s32 x, s32 y, s32 z);
void Emit_SetTex(EmitWork *work, EmitTexSet *tex, s32 image, s32 clut);
void Emit_SendTex(EmitWork *work);
void Emit_ClampColor(f32 *color, f32 min, f32 max);

EftClass gEmitSetClass = { EmitSet_Update, EmitSet_Init, EmitSet_Term, NULL, EmitSet_Reset, NULL };
EftClass gEmitClass = { Emit_Update, Emit_Init, Emit_Term, Emit_PostUpdate, Emit_Reset, Emit_Draw };
VuVec sScreenRatio = { 1.0f, 1.16666667f, 1.0f, 1.0f };

EmitSet *gEmit = NULL;

void EmitSet_Init(EftTask *task, void *param) {
    gEmit = func_001EBEB8(func_001EBFD8(), sizeof(EmitSet));
    memset(gEmit, 0, sizeof(EmitSet));
    gEmit->group = func_001F3048(task, EMIT_TASK_NUM, sizeof(EmitWork));
}

void EmitSet_Update(EftTask *task) {
}

void EmitSet_Reset(EftTask *task) {
    memset(gEmit->part, 0, sizeof(gEmit->part));
    gEmit->cur = 0;
}

void EmitSet_Term(EftTask *task) {
    func_001EBF50(func_001EBFD8(), gEmit);
    gEmit = NULL;
}

void Emit_Init(EftTask *task, void *arg) {
    EmitWork *work = task->work;
    EmitParam *param = arg;

    memset(work, 0, sizeof(EmitWork));
    if (param->pos.w != 1.0f) {
        param->pos.w = 1.0f;
    }
    work->desc = param->desc;
    work->color = param->color;
    work->side = param->side;
    work->pos = param->pos;
    work->from = param->from;
    work->to = param->from;
    Vec3_Sub(&work->dir.x, &param->to.x, &param->from.x);
    work->scale = param->scale;
    work->time = param->time * 30.0f;
    work->delay = 0.0f;
    work->rest = 0.0f;
    work->texIdx = param->texIdx;
    if (work->texIdx >= param->tex->num) {
        work->texIdx = 0;
    }
    Emit_SetTex(work, param->tex, work->texIdx, work->texIdx);
    work->flags |= EMIT_READY;
    work->first = NULL;
    work->last = NULL;
    work->frameNum = param->desc->rows * param->desc->cols;
    Emit_SetFrames(work, param->desc->rows, param->desc->cols);
}

void Emit_Update(EftTask *task) {
    EmitWork *work = task->work;
    EmitDesc *desc = work->desc;
    EmitPart *part;
    EmitMtx mtx;
    f32 rate = 0.0f;

    memset(&mtx, 0, sizeof(EmitMtx));
    if (BtlScene_IsEffectStopped(work->side, work->kind)) {
        return;
    }
    Mtx_StoreIdentity(mtx.m);
    if (work->delay > 0.0f) {
        work->delay -= 1.0f;
        return;
    }
    Vec3_Sub(&work->dir.x, &work->to.x, &work->from.x);
    work->length = Vec3_Length(&work->dir.x);
    Vec3_Normalize(&work->dir.x, &work->dir.x);
    if (!(work->flags & EMIT_STOPS)) {
        Emit_Fill(work);
    } else {
        if (work->rest > 0.0f) {
            Emit_Fill(work);
        } else {
            work->flags |= EMIT_ENDS;
        }
        work->rest -= 1.0f;
    }
    part = work->first;
    if (part != NULL) {
        for (;;) {
        if (part->delay >= 0.0f) {
            part->delay -= 1.0f;
            part = part->next;
            if (part == NULL) {
                break;
            }
            continue;
        }
        if (!(part->flags & PART_USED)) {
            if (work->flags & EMIT_ENDS) {
                part->flags = 0;
                EmitPart_Remove(&work->first, &work->last, part);
            }
        }
        rate = part->age / part->life;
        if (part->flags & PART_USED) {
            if (rate < desc->fadeInTo) {
                part->flags |= PART_FADES_IN;
            } else {
                part->flags &= ~PART_FADES_IN;
            }
            if (rate >= desc->fadeOutFrom && rate < 1.0f) {
                part->flags |= PART_FADES_OUT;
            }
            if (rate >= desc->growAt) {
                part->flags &= ~PART_GROWS_A;
                part->flags |= PART_GROWS_B;
            }
        }
        if (part->flags & PART_FADES_IN) {
            part->color[3] += part->fadeIn;
        }
        if (part->flags & PART_FADES_OUT) {
            part->color[3] -= part->fadeOut;
        }
        if (!(part->flags & PART_KEEPS_COLOR)) {
            Vec3_Add(part->color, part->color, part->colorStep);
        }
        Emit_ClampColor(part->color, 0.0f, 255.0f);
        if (part->flags & PART_GROWS_A) {
            part->width += part->widthStepA;
            part->height += part->heightStepA;
        }
        if (part->flags & PART_GROWS_B) {
            part->width += part->widthStepB;
            part->height += part->heightStepB;
        }
        part->angle += part->turn;
        part->angle = Mathf_WrapAngle(part->angle);
        if (desc->flags & DESC_POINT) {
            if (desc->flags & DESC_OUTWARD) {
                EmitPart_SetOutwardQuad(part, mtx, work->pos, work->scale, desc->offsetX, desc->offsetY);
            }
        }
        if (desc->flags & DESC_LINE) {
            if (desc->flags & DESC_LINE_QUAD) {
                EmitPart_SetLineQuad(part, mtx, work->pos, work->dir, work->scale, desc->offsetX, desc->offsetY);
            }
        }
        if ((s32)part->age % desc->frameTime == 0) {
            part->frame++;
        }
        if (part->frame >= work->frameNum) {
            part->frame = 0;
        }
        part->age += 1.0f;
        if (part->age >= part->life) {
            if (part->flags & PART_USED) {
                part->flags &= ~PART_USED;
            }
        }
        part = part->next;        if (part == NULL) {
            break;
        }
    }
    }
    if (!(work->flags & EMIT_STOPS) && work->time > 0.0f) {
        work->time -= 1.0f;
        if (work->time <= 0.0f) {
            work->time = 0.0f;
            work->flags |= EMIT_STOPS;
        }
    }
    if (work->flags & EMIT_CLEAR) {
        for (part = work->first; part != NULL; part = part->next) {
            part->flags = 0;
            EmitPart_Remove(&work->first, &work->last, part);
        }
    }
    if (work->first == NULL && (work->flags & EMIT_ENDS)) {
        work->flags = 0;
        func_001F3638(task);
    }
}

void Emit_PostUpdate(EftTask *task) {
    Emit_SendTex(task->work);
}

void Emit_Draw(EftTask *task) {
    EmitWork *work = task->work;
    EmitDesc *desc = work->desc;

    if (BtlScene_IsEffectHidden(work->side, work->kind)) {
        return;
    }
    if (desc->flags & DESC_POINT) {
        if (desc->flags & (DESC_OUTWARD | DESC_FLAT)) {
            Emit_DrawPointQuads(work, !(desc->flags & DESC_LAYER0), (desc->flags & DESC_OUTWARD) != 0,
                                (desc->flags & DESC_MIRROR) != 0, desc->offsetX, desc->offsetY);
        } else {
            Emit_DrawSprites(work, !(desc->flags & DESC_LAYER0), 0, 1, (desc->flags & DESC_MIRROR) != 0, desc->offsetX,
                             desc->offsetY);
        }
    }
    if (desc->flags & DESC_LINE) {
        if (desc->flags & DESC_LINE_QUAD) {
            Emit_DrawLineQuads(work, !(desc->flags & DESC_LAYER0), (desc->flags & DESC_MIRROR) != 0);
        } else {
            Emit_DrawSprites(work, !(desc->flags & DESC_LAYER0), 1, 0, (desc->flags & DESC_MIRROR) != 0, desc->offsetX,
                             desc->offsetY);
        }
    }
}

void Emit_Reset(EftTask *task) {
    EmitWork *work = task->work;
    EmitPart *part;

    for (part = work->first; part != NULL; part = part->next) {
        EmitPart_Remove(&work->first, &work->last, part);
    }
    work->flags = 0;
    func_001F3638(task);
}

void Emit_Term(EftTask *task) {
}

s32 Emit_FillPoint(EmitWork *work) {
    EmitDesc *desc = work->desc;
    EmitColor *color = work->color;
    EmitPart *cur;
    EmitPart *part;
    s32 num = 0;
    EmitMtx mtx;
    f32 step;
    f32 pitchA;
    f32 pitchB;
    s32 i;
    s32 j;

    memset(&mtx, 0, sizeof(EmitMtx));
    Mtx_StoreIdentity(mtx.m);
    step = TWO_PI / desc->step;
    cur = work->first;
    for (i = 0; i < (s32)desc->step; i++) {
        pitchA = Mathf_WrapAngle(step * i + Rand_FloatRange(desc->pitchA, desc->pitchA + desc->pitchARange) * PI);
        for (j = 0; j < (s32)desc->step; j++) {
            pitchB = Mathf_WrapAngle(step * j + Rand_FloatRange(desc->pitchB, desc->pitchB + desc->pitchBRange) * PI);
            if (cur != NULL) {
                part = cur;
                if (cur->flags & PART_USED) {
                    cur = cur->next;
                    continue;
                }
            } else {
                part = EmitPart_GetFree();
                if (part == NULL) {
                    continue;
                }
                EmitPart_Add(&work->first, &work->last, part);
                cur = part;
            }
            EmitPart_Init(part, desc, color, work->frameNum, work->texIdx);
            EmitPart_PlaceAround(part, mtx, desc, pitchA, pitchB, desc->yaw * num);
            num++;
            part->flags |= PART_USED | PART_GROWS_A;
            cur = cur->next;
        }
    }
    while (cur != NULL) {
        if (!(cur->flags & PART_USED)) {
            cur->flags = 0;
            EmitPart_Remove(&work->first, &work->last, cur);
        }
        cur = cur->next;
    }
    return 1;
}

void EmitPart_PlaceAround(EmitPart *part, EmitMtx mtx, EmitDesc *desc, f32 pitchA, f32 pitchB, f32 yaw) {
    f32 dist = desc->distMin + Rand_FloatRange(desc->dist, desc->dist + desc->distRange);

    part->pos[0] = sinf(pitchB) * dist;
    part->pos[1] = 0.0f;
    part->pos[2] = cosf(pitchB) * dist;
    Mtx_RotateX(mtx.m, mtx.m, pitchA);
    Mtx_MulVec4(part->pos, mtx.m, part->pos);
    Vec3_Normalize(part->dir, part->pos);
    part->yaw = Mathf_WrapAngle(yaw * TWO_PI);
}

s32 Emit_FillLine(EmitWork *work) {
    EmitDesc *desc = work->desc;
    EmitColor *color = work->color;
    f32 num = work->length / desc->step;
    EmitPart *cur = work->first;
    EmitPart *part;
    EmitVec pos;
    VuVec shift;
    VuVec along;
    s32 i;

    if (num < 1.0f) {
        return 0;
    }
    for (i = 0; i < (s32)num; i++) {
        Vec3_Scale(along, &work->dir.x, desc->step * i);
        Vec3_Scale(shift, &work->dir.x, Rand_FloatRange(desc->shiftMin, desc->shiftMax));
        Vec3_Add(along, along, shift);
        Vec3_Add(&pos.x, &work->from.x, along);
        if (cur == NULL) {
            part = EmitPart_GetFree();
            if (part == NULL) {
                break;
            }
            EmitPart_Add(&work->first, &work->last, part);
            cur = part;
        } else {
            part = cur;
            if (cur->flags & PART_USED) {
                cur = cur->next;
                continue;
            }
        }
        EmitPart_Init(part, desc, color, work->frameNum, work->texIdx);
        EmitPart_PlaceOnLine(part, desc, pos, work->dir, work->scale, desc->yaw * i, i);
        part->flags |= PART_USED | PART_GROWS_A;
        cur = cur->next;
    }
    while (cur != NULL) {
        if (!(cur->flags & PART_USED)) {
            cur->flags = 0;
            EmitPart_Remove(&work->first, &work->last, cur);
        }
        cur = cur->next;
    }
    return 1;
}

void EmitPart_PlaceOnLine(EmitPart *part, EmitDesc *desc, EmitVec pos, EmitVec dir, f32 scale, f32 yaw, s32 idx) {
    f32 around = Rand_FloatRange(desc->around, desc->aroundMax) * TWO_PI;
    f32 dist = desc->distMin + Rand_FloatRange(desc->dist, desc->dist + desc->distRange);

    dist *= scale;
    part->pos[0] = 0.0f;
    part->pos[1] = sinf(Mathf_WrapAngle(around)) * dist;
    part->pos[2] = cosf(Mathf_WrapAngle(around)) * dist;
    part->pos[3] = 1.0f;
    *(EmitVec *)part->dir = dir;
    Vec4_Add(part->pos, part->pos, &pos.x);
    part->tilt = Mathf_WrapAngle(Rand_FloatRange(desc->tilt, desc->tilt + desc->tiltRange) * TWO_PI);
    part->yaw = Mathf_WrapAngle(yaw * TWO_PI);
}

s32 Emit_Fill(EmitWork *work) {
    if (work->desc->flags & DESC_POINT) {
        return Emit_FillPoint(work);
    }
    return Emit_FillLine(work);
}

void EmitPart_Init(EmitPart *part, EmitDesc *desc, EmitColor *color, u8 frameNum, u8 texIdx) {
    s32 isOneWay;
    VuVec to;
    VuVec range;

    Vec4_Set(part->pos, 0.0f, 0.0f, 0.0f, 1.0f);
    Vec4_Set(part->dir, 0.0f, 0.0f, 1.0f, 1.0f);
    part->tex = texIdx;
    if (desc->flags & DESC_ANY_FRAME) {
        part->frame = Rand_IntRange(0, frameNum);
    } else {
        part->frame = 0;
    }
    part->flags = 0;
    isOneWay = 1;
    part->life = Rand_FloatRange(desc->life, desc->life + desc->lifeRange);
    part->age = 0.0f;
    part->delay = Rand_FloatRange(desc->delay, desc->delay + desc->delayRange);
    part->angle = Rand_FloatRange(desc->angle, desc->angle + desc->angleRange) * PI;
    part->turn = Rand_FloatRange(desc->turn, desc->turn + desc->turnRange) * PI;
    if (desc->turn < 0.0f && desc->turn + desc->turnRange > 0.0f) {
        isOneWay = 0;
    }
    if (desc->turn > 0.0f && desc->turn + desc->turnRange < 0.0f) {
        isOneWay = 0;
    }
    if (isOneWay && (desc->flags & DESC_ANY_TURN)) {
        if (!(Rand_IntRange(0, 0x400) & 1)) {
            part->turn = -part->turn;
        }
    }
    range[0] = Rand_FloatRange(0.0f, desc->widthRange[0]);
    range[1] = Rand_FloatRange(0.0f, desc->widthRange[1]);
    range[2] = Rand_FloatRange(0.0f, desc->widthRange[2]);
    to[0] = desc->width[0] + range[0];
    to[1] = desc->width[1] + range[1];
    to[2] = desc->width[2] + range[2];
    part->widthStepA = (to[1] - to[0]) / part->life * desc->growAt;
    part->widthStepB = (to[2] - to[1]) / part->life * (1.0f - desc->growAt);
    part->width = to[0];
    to[0] = desc->height[0] + range[0];
    to[1] = desc->height[1] + range[1];
    to[2] = desc->height[2] + range[2];
    part->heightStepA = (to[1] - to[0]) / part->life * desc->growAt;
    part->heightStepB = (to[2] - to[1]) / part->life * (1.0f - desc->growAt);
    part->height = to[0];
    part->color[0] = Rand_FloatRange(color->from[0], color->from[0] + color->fromRange[0]);
    part->color[1] = Rand_FloatRange(color->from[1], color->from[1] + color->fromRange[1]);
    part->color[2] = Rand_FloatRange(color->from[2], color->from[2] + color->fromRange[2]);
    part->color[3] = 0.0f;
    to[0] = Rand_FloatRange(color->to[0], color->to[0] + color->toRange[0]);
    to[1] = Rand_FloatRange(color->to[1], color->to[1] + color->toRange[1]);
    to[2] = Rand_FloatRange(color->to[2], color->to[2] + color->toRange[2]);
    to[3] = 0.0f;
    Emit_ClampColor(part->color, 0.0f, 255.0f);
    Emit_ClampColor(to, 0.0f, 255.0f);
    Vec3_Sub(part->colorStep, to, part->color);
    Vec3_Div(part->colorStep, part->colorStep, part->life);
    Vec3_Scale(part->colorStep, part->colorStep, 1.0f);
    part->fadeIn = color->from[3] / (part->life * desc->fadeInTo);
    part->fadeOut = color->from[3] / (part->life * (1.0f - desc->fadeInTo));
    if (desc->flags & DESC_KEEP_COLOR) {
        part->flags |= PART_KEEPS_COLOR;
    }
    if (desc->flags & DESC_MAY_KEEP_COLOR) {
        if (!(rand() & 1)) {
            part->flags |= PART_KEEPS_COLOR;
        }
    }
}

static __inline__ void Emit_Clear(void *out, s32 size) {
    memset(out, 0, size);
}

#ifdef NON_MATCHING
void Emit_DrawSprites(EmitWork *work, s32 layer, u8 isWorld, u8 isRelative, u8 isMirrored, f32 offsetX, f32 offsetY) {
    EmitPart *part;
    u8 isFront = 0;
    EmitVec pos;
    EmitSize size;
    VuVec st;

    Emit_Clear(&pos, sizeof(pos));
    pos.w = 1.0f;
    Emit_Clear(&size, sizeof(size));
    Emit_Clear(st, sizeof(st));
    if (work->flags & EMIT_ONE_VIEW) {
        if (!BtlScene_IsCharInView(work->side)) {
            return;
        }
        isFront = 1;
    }
    for (part = work->first; part != NULL; part = part->next) {
        if (isRelative) {
            if (isWorld) {
                pos.x = part->pos[0] + work->pos.x;
                pos.y = part->pos[1] + work->pos.y;
                pos.z = part->pos[2] + work->pos.z;
            } else {
                pos.x = part->pos[0] * work->scale + work->pos.x;
                pos.y = part->pos[1] * work->scale + work->pos.y;
                pos.z = part->pos[2] * work->scale + work->pos.z;
            }
        } else {
            if (isWorld) {
                pos.x = part->pos[0];
                pos.y = part->pos[1];
                pos.z = part->pos[2];
            } else {
                pos.x = part->pos[0] * work->scale;
                pos.y = part->pos[1] * work->scale;
                pos.z = part->pos[2] * work->scale;
            }
        }
        if (part->turn < 0.0f && isMirrored) {
            st[0] = work->st[part->frame][2];
            st[1] = work->st[part->frame][3];
            st[2] = work->st[part->frame][0];
            st[3] = work->st[part->frame][1];
        } else {
            st[0] = work->st[part->frame][0];
            st[1] = work->st[part->frame][1];
            st[2] = work->st[part->frame][2];
            st[3] = work->st[part->frame][3];
        }
        size.width = part->width * work->scale * 10.0f;
        size.height = part->height * work->scale * 10.0f;
        Emit_DrawSprite((u32)part->color[0], (u32)part->color[1], (u32)part->color[2], (u32)part->color[3],
                        pos.x, pos.y, pos.z, offsetX * size.width, offsetY * size.height, size.width, size.height, st[0],
                        st[1], st[2], st[3], part->angle, 0, 0x1000, part->yaw, 0, layer, isFront, work->tex0);
    }
}
#else
INCLUDE_ASM("asm/nonmatchings/battle/emitter", Emit_DrawSprites);
#endif

void Emit_DrawPointQuads(EmitWork *work, s32 layer, u8 isOutward, u8 isMirrored, f32 offsetX, f32 offsetY) {
    EmitPart *part;
    u8 isFront = 0;
    TexEntry *tex;
    EmitMtx view;
    EmitMtx mtx;
    EmitVec st[2];

    if (work->flags & EMIT_ONE_VIEW) {
        if (!BtlScene_IsCharInView(work->side)) {
            return;
        }
        isFront = 1;
    }
    func_0029D920(view.m);
    tex = &work->tex->entry[work->texIdx];
    Mtx_StoreIdentity(mtx.m);
    for (part = work->first; part != NULL; part = part->next) {
        if (!isOutward) {
            EmitPart_SetFlatQuad(part, mtx, work->pos, work->scale, offsetX, offsetY);
        }
        if (part->turn < 0.0f && isMirrored) {
            st[0].x = work->st[part->frame][0];
            st[0].y = work->st[part->frame][1];
            st[0].z = work->st[part->frame][0];
            st[0].w = work->st[part->frame][3];
            st[1].x = work->st[part->frame][2];
            st[1].y = work->st[part->frame][1];
            st[1].z = work->st[part->frame][2];
            st[1].w = work->st[part->frame][3];
        } else {
            st[0].x = work->st[part->frame][2];
            st[0].y = work->st[part->frame][1];
            st[0].z = work->st[part->frame][2];
            st[0].w = work->st[part->frame][3];
            st[1].x = work->st[part->frame][0];
            st[1].y = work->st[part->frame][1];
            st[1].z = work->st[part->frame][0];
            st[1].w = work->st[part->frame][3];
        }
        Emit_DrawQuad(part->quad, view, st[0], st[1], *(EmitVec *)part->color, layer, isFront, tex);
    }
}

void Emit_DrawLineQuads(EmitWork *work, s32 layer, u8 isMirrored) {
    EmitPart *part;
    u8 isFront = 0;
    TexEntry *tex;
    EmitMtx view;
    EmitVec st[2];

    if (work->flags & EMIT_ONE_VIEW) {
        if (!BtlScene_IsCharInView(work->side)) {
            return;
        }
        isFront = 1;
    }
    tex = &work->tex->entry[work->texIdx];
    for (part = work->first; part != NULL; part = part->next) {
        if (part->turn < 0.0f && isMirrored) {
            st[0].x = work->st[part->frame][0];
            st[0].y = work->st[part->frame][1];
            st[0].z = work->st[part->frame][0];
            st[0].w = work->st[part->frame][3];
            st[1].x = work->st[part->frame][2];
            st[1].y = work->st[part->frame][1];
            st[1].z = work->st[part->frame][2];
            st[1].w = work->st[part->frame][3];
        } else {
            st[0].x = work->st[part->frame][2];
            st[0].y = work->st[part->frame][1];
            st[0].z = work->st[part->frame][2];
            st[0].w = work->st[part->frame][3];
            st[1].x = work->st[part->frame][0];
            st[1].y = work->st[part->frame][1];
            st[1].z = work->st[part->frame][0];
            st[1].w = work->st[part->frame][3];
        }
        func_0029D920(view.m);
        Emit_DrawQuad(part->quad, view, st[0], st[1], *(EmitVec *)part->color, layer, isFront, tex);
    }
}

void EmitPart_Add(EmitPart **first, EmitPart **last, EmitPart *part) {
    if (*first == NULL) {
        *first = part;
        *last = part;
    } else {
        part->prev = *last;
        (*last)->next = part;
        *last = part;
    }
}

void EmitPart_Remove(EmitPart **first, EmitPart **last, EmitPart *part) {
    EmitPart *prev;
    EmitPart *next;
    EmitPart *n = NULL;
    EmitPart *p = NULL;

    if (*first == NULL) {
        return;
    }
    prev = part->prev;
    if (prev == NULL) {
        part = part->next;
        if (part == NULL) {
            *first = NULL;
            *last = NULL;
        } else {
            *first = part;
            part->prev = NULL;
        }
        return;
    }
    next = part->next;
    if (next == NULL) {
        *last = prev;
        prev->next = NULL;
    } else {
        n = next;
        p = prev;
        do {
            n->prev = p;
            p->next = n;
        } while (0);
    }
}

EmitPart *EmitPart_GetFree(void) {
    EmitPart *part;

    if (gEmit->cur >= PART_MAX) {
        gEmit->cur = 0;
    }
    part = &gEmit->part[gEmit->cur];
    do {
        gEmit->cur++;
        if (part->flags == 0) {
            part->next = NULL;
            part->prev = NULL;
            return part;
        }
        part++;
    } while (gEmit->cur < PART_MAX);
    gEmit->cur = 0;
    return NULL;
}

void EmitPart_SetLineQuad(EmitPart *part, EmitMtx mtx, EmitVec pos, EmitVec dir, f32 scale, f32 offsetX, f32 offsetY) {
    VuVec offset;
    VuVec size;
    f32 pitch;
    f32 yaw;
    s32 i;

    Vec4_Set(part->quad[0], -1.0f, -1.0f, 0.0f, 1.0f);
    Vec4_Set(part->quad[1], -1.0f, 1.0f, 0.0f, 1.0f);
    Vec4_Set(part->quad[2], 1.0f, -1.0f, 0.0f, 1.0f);
    Vec4_Set(part->quad[3], 1.0f, 1.0f, 0.0f, 1.0f);
    Vec4_Set(size, part->width * 0.5f, part->height * 0.5f, 1.0f, 1.0f);
    Vec4_Set(offset, size[0] * offsetX, size[1] * offsetY, 0.0f, 1.0f);
    Mtx_Translate(mtx.m, mtx.m, offset);
    Mtx_ScaleDiag(mtx.m, mtx.m, size);
    Mtx_ScaleDiagUniform(mtx.m, mtx.m, scale);
    Mtx_RotateZ(mtx.m, mtx.m, part->angle);
    Mtx_RotateX(mtx.m, mtx.m, part->tilt);
    Mtx_RotateZ(mtx.m, mtx.m, part->yaw);
    for (i = 0; i < 4; i++) {
        Mtx_MulVec4(part->quad[i], mtx.m, part->quad[i]);
    }
    Mtx_StoreIdentity(mtx.m);
    Vec3_Scale(&dir.x, &dir.x, -1.0f);
    pitch = Mathf_WrapAngle(func_0030D610(-dir.y));
    yaw = Mathf_WrapAngle(atan2f(dir.x, dir.z));
    Mtx_RotateX(mtx.m, mtx.m, pitch);
    Mtx_RotateY(mtx.m, mtx.m, yaw);
    Mtx_Translate(mtx.m, mtx.m, part->pos);
    for (i = 0; i < 4; i++) {
        Mtx_MulVec4(part->quad[i], mtx.m, part->quad[i]);
    }
}

void EmitPart_SetOutwardQuad(EmitPart *part, EmitMtx mtx, EmitVec pos, f32 scale, f32 offsetX, f32 offsetY) {
    f32 half = part->width * 0.5f;
    VuVec away;
    VuVec offset;
    f32 pitch;
    f32 yaw;

    Vec4_Set(offset, offsetX * half, offsetY * half, 0.0f, 1.0f);
    Vec3_Scale(away, part->pos, scale);
    Vec4_Set(part->quad[0], -half, -half, 0.0f, 1.0f);
    Vec4_Set(part->quad[1], -half, half, 0.0f, 1.0f);
    Vec4_Set(part->quad[2], half, -half, 0.0f, 1.0f);
    Vec4_Set(part->quad[3], half, half, 0.0f, 1.0f);
    Mtx_Translate(mtx.m, mtx.m, offset);
    Mtx_ScaleDiagUniform(mtx.m, mtx.m, scale);
    Mtx_RotateZ(mtx.m, mtx.m, Mathf_WrapAngle(part->angle + part->yaw));
    pitch = Mathf_WrapAngle(func_0030D610(-part->dir[1]));
    yaw = Mathf_WrapAngle(atan2f(part->dir[0], part->dir[2]));
    Mtx_RotateX(mtx.m, mtx.m, pitch);
    Mtx_RotateY(mtx.m, mtx.m, yaw);
    Mtx_Translate(mtx.m, mtx.m, away);
    Mtx_Translate(mtx.m, mtx.m, &pos.x);
    Mtx_MulVec4(part->quad[0], mtx.m, part->quad[0]);
    Mtx_MulVec4(part->quad[1], mtx.m, part->quad[1]);
    Mtx_MulVec4(part->quad[2], mtx.m, part->quad[2]);
    Mtx_MulVec4(part->quad[3], mtx.m, part->quad[3]);
}

s32 EmitPart_SetFlatQuad(EmitPart *part, EmitMtx mtx, EmitVec pos, f32 scale, f32 offsetX, f32 offsetY) {
    f32 half = part->width * 0.5f;
    VuVec away;
    VuVec world;
    VuVec offset;
    VuVec view;
    f32 pitch;
    f32 yaw;

    Vec4_Set(offset, offsetX * half, 0.0f, offsetY * half, 1.0f);
    Vec3_Scale(away, part->pos, scale);
    Vec3_Add(world, away, &pos.x);
    Vec3_Sub(view, world, D_00387A34->pos);
    Vec4_Set(part->quad[0], -half, 0.0f, -half, 1.0f);
    Vec4_Set(part->quad[1], -half, 0.0f, half, 1.0f);
    Vec4_Set(part->quad[2], half, 0.0f, -half, 1.0f);
    Vec4_Set(part->quad[3], half, 0.0f, half, 1.0f);
    Mtx_Translate(mtx.m, mtx.m, offset);
    Mtx_ScaleDiagUniform(mtx.m, mtx.m, scale);
    Mtx_RotateY(mtx.m, mtx.m, Mathf_WrapAngle(part->angle + part->yaw));
    Mtx_RotateZ(mtx.m, mtx.m, Mathf_WrapAngle(atan2f(view[0], view[1])));
    pitch = Mathf_WrapAngle(func_0030D610(-part->dir[1]));
    yaw = Mathf_WrapAngle(atan2f(part->dir[0], part->dir[2]));
    Mtx_RotateX(mtx.m, mtx.m, pitch);
    Mtx_RotateY(mtx.m, mtx.m, yaw);
    Mtx_Translate(mtx.m, mtx.m, away);
    Mtx_Translate(mtx.m, mtx.m, &pos.x);
    Mtx_MulVec4(part->quad[0], mtx.m, part->quad[0]);
    Mtx_MulVec4(part->quad[1], mtx.m, part->quad[1]);
    Mtx_MulVec4(part->quad[2], mtx.m, part->quad[2]);
    Mtx_MulVec4(part->quad[3], mtx.m, part->quad[3]);
    return 1;
}

/* Where each picture lies in the file. */
void Emit_SetFrames(EmitWork *work, s32 rows, s32 cols) {
    f32 size[2];
    s32 num;
    s32 i;
    s32 j;

    if (rows == 0 || cols == 0) {
        cols = 1;
        rows = 1;
    }
    if (rows * cols >= EMIT_FRAME_MAX) {
        cols = EMIT_FRAME_MAX;
        rows = EMIT_FRAME_MAX;
    }
    size[0] = 1.0f / rows;
    size[1] = 1.0f / cols;
    num = 0;
    for (i = 0; i < cols; i++) {
        for (j = 0; j < rows; j++) {
            work->st[num][0] = size[1] * i;
            work->st[num][1] = size[0] * j;
            work->st[num][2] = size[1] * i + size[1];
            work->st[num][3] = size[0] * j + size[0];
            num++;
        }
    }
}

#define COPY_VEC(out, in) \
    { \
        (out)[0] = (in)[0]; \
        (out)[1] = (in)[1]; \
        (out)[2] = (in)[2]; \
        (out)[3] = (in)[3]; \
    }

#define SET_COLOR(out, color) \
    { \
        (out)[0] = (color).x; \
        (out)[1] = (color).y; \
        (out)[2] = (color).z; \
        (out)[3] = (color).w; \
    }

void Emit_DrawQuad(VuVec *quad, EmitMtx mtx, EmitVec stA, EmitVec stB, EmitVec color, s32 layer, u8 isFront, TexEntry *tex) {
    VuVec corner[4];
    EmitPos pos[4];
    VuVec st[4];
    VuVec stOut[4];
    PolyVtx poly;
    s32 z;

    st[0][0] = stA.x;
    st[0][1] = stA.y;
    st[0][2] = 1.0f;
    st[0][3] = 1.0f;
    st[1][0] = stA.z;
    st[1][1] = stA.w;
    st[1][2] = 1.0f;
    st[1][3] = 1.0f;
    st[2][0] = stB.x;
    st[2][1] = stB.y;
    st[2][2] = 1.0f;
    st[2][3] = 1.0f;
    st[3][0] = stB.z;
    st[3][1] = stB.w;
    st[3][2] = 1.0f;
    st[3][3] = 1.0f;
    COPY_VEC(corner[0], quad[0]);
    COPY_VEC(corner[1], quad[1]);
    COPY_VEC(corner[2], quad[2]);
    COPY_VEC(corner[3], quad[3]);
    PolyVtx_Project((IVec4 *)pos, mtx.m, corner, 4, stOut, st);
    z = (pos[0].z + pos[1].z + pos[2].z + pos[3].z) >> 10;
    COPY_VEC(poly.pos[0], corner[0]);
    COPY_VEC(poly.pos[1], corner[1]);
    COPY_VEC(poly.pos[2], corner[2]);
    COPY_VEC(poly.st[0], st[0]);
    COPY_VEC(poly.st[1], st[1]);
    COPY_VEC(poly.st[2], st[2]);
    SET_COLOR(poly.color[0], color);
    SET_COLOR(poly.color[1], color);
    SET_COLOR(poly.color[2], color);
    if (!isFront) {
        PolyVtx_Draw(&poly, mtx.m, layer, 1, 0, 0, tex->tex0, z);
    } else {
        PolyVtx_DrawFixedZ(&poly, mtx.m, tex, layer, ORDER_Z_MAX);
    }
    COPY_VEC(poly.pos[0], corner[1]);
    COPY_VEC(poly.pos[1], corner[2]);
    COPY_VEC(poly.pos[2], corner[3]);
    COPY_VEC(poly.st[0], st[1]);
    COPY_VEC(poly.st[1], st[2]);
    COPY_VEC(poly.st[2], st[3]);
    SET_COLOR(poly.color[0], color);
    SET_COLOR(poly.color[1], color);
    SET_COLOR(poly.color[2], color);
    if (!isFront) {
        PolyVtx_Draw(&poly, mtx.m, layer, 1, 0, 0, tex->tex0, z);
    } else {
        PolyVtx_DrawFixedZ(&poly, mtx.m, tex, layer, ORDER_Z_MAX);
    }
}

#define PROJECT_POINT ((s32 (*)(s32 *, VuMtx, f32 *, s32))Mtx_ProjectPoint)

/* A picture that always faces the camera. */
void Emit_DrawSprite(u8 r, u8 g, u8 b, u8 a, f32 x, f32 y, f32 z, s32 moveX, s32 moveY, u32 width, u32 height, f32 s0,
                     f32 t0, f32 s1, f32 t1, f32 angle, s32 unk, u32 scale, f32 yaw, s32 context, s32 layer, u8 isFront,
                     u64 tex0) {
    EmitPos center;
    EmitPos corner[4];
    VuVec pos;
    EmitCorner turned[4];
    VuMtx mtx;
    f32 camScale = D_00387A34->scale;
    u32 size;
    s32 dx;
    s32 dy;
    s32 i;

    Vec4_Set(pos, x, y, z, 1.0f);
    PROJECT_POINT((s32 *)&center, D_00387A34->toScreen, pos, 1);
    size = scale * camScale / center.w;
    width = (width * size) >> 12;
    height = (height * size) >> 12;
    if (width < 2 || height < 2) {
        return;
    }
    if (angle > PI) {
        angle -= TWO_PI;
    } else if (angle < -PI) {
        angle += TWO_PI;
    }
    if (yaw > PI) {
        yaw -= TWO_PI;
    } else if (yaw < -PI) {
        yaw += TWO_PI;
    }
    Mtx_StoreIdentity(mtx);
    Mtx_RotateZ(mtx, mtx, angle);
    Mtx_RotateZ(mtx, mtx, yaw);
    if (moveX >= 0) {
        dx = (moveX * size) >> 12;
    } else {
        dx = -((-moveX * size) >> 12);
    }
    if (moveY >= 0) {
        dy = (moveY * size) >> 12;
    } else {
        dy = -((-moveY * size) >> 12);
    }
    corner[0].x = dx - width;
    corner[0].y = dy - height;
    corner[0].z = 0;
    corner[0].w = 1;
    corner[1].x = dx - width;
    corner[1].y = height + dy;
    corner[1].z = 0;
    corner[1].w = 1;
    corner[2].x = width + dx;
    corner[2].y = dy - height;
    corner[2].z = 0;
    corner[2].w = 1;
    corner[3].x = width + dx;
    corner[3].y = height + dy;
    corner[3].z = 0;
    corner[3].w = 1;
    for (i = 0; i < 4; i++) {
        turned[i].x = corner[i].x;
        turned[i].y = corner[i].y;
        turned[i].z = corner[i].z;
        turned[i].w = corner[i].w;
        Mtx_MulVec4(&turned[i].x, mtx, &turned[i].x);
        Vec3_Mul(&turned[i].x, &turned[i].x, sScreenRatio);
        corner[i].x = turned[i].x;
        corner[i].y = turned[i].y;
        corner[i].z = turned[i].z;
        corner[i].w = turned[i].w;
    }
    if (Emit_IsOffScreen(center.x + corner[0].x, center.y + corner[0].y, center.z)) {
        return;
    }
    if (Emit_IsOffScreen(center.x + corner[1].x, center.y + corner[1].y, center.z)) {
        return;
    }
    if (Emit_IsOffScreen(center.x + corner[2].x, center.y + corner[2].y, center.z)) {
        return;
    }
    if (Emit_IsOffScreen(center.x + corner[3].x, center.y + corner[3].y, center.z)) {
        return;
    }
    if (isFront) {
        center.z = ORDER_Z_MAX;
    }
    Emit_AddSprite(r, g, b, a, center.x + corner[0].x, center.y + corner[0].y, center.x + corner[1].x,
                   center.y + corner[1].y, center.x + corner[2].x, center.y + corner[2].y, center.x + corner[3].x,
                   center.y + corner[3].y, s0, t0, s1, t1, center.z, center.z >> 8, unk, context, layer, tex0);
}

#define PACKET_SPRITE_REGS 0xF42424242160 /* PRIM, TEX0, RGBAQ, then ST, XYZF2 of each corner */

#define ADD_REG(packet, regValue, regNum, z, layer) \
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

static __inline__ void Emit_SetHead(PacketSprite *sprite, s8 ctx, u64 tex0) {
    u64 prim = ((s64)ctx << 9) | 0x40;

    sprite->tex0 = tex0;
    sprite->prim = prim | 0x14;
    sprite->tag = PACKET_TAG(7);
    sprite->gifTag = 0xC400000000008001;
    sprite->gifRegs = PACKET_SPRITE_REGS + (ctx << 4);
}

void Emit_AddSprite(u8 r, u8 g, u8 b, u8 a, s32 x0, s32 y0, s32 x1, s32 y1, s32 x2, s32 y2, s32 x3, s32 y3, f32 s0, f32 t0,
                    f32 s1, f32 t1, s32 z, s32 order, s32 unk, s32 context, s32 layer, u64 tex0) {
    PacketSprite *sprite = (PacketSprite *)gPacketCur;
    void *start;
    u64 *gif;
    PacketReg *reg;
    s32 isBlend;

    gPacketCur += sizeof(PacketSprite);
    order = z >> 8;
    z = order << 8;
    Emit_SetHead(sprite, context, tex0);
    sprite->r = r;
    sprite->g = g;
    sprite->b = b;
    sprite->a = a;
    sprite->q = 1.0f;
    sprite->vtx[0].s = s0;
    sprite->vtx[0].t = t0;
    sprite->vtx[1].s = s0;
    sprite->vtx[1].t = t1;
    sprite->vtx[2].s = s1;
    sprite->vtx[2].t = t0;
    sprite->vtx[3].s = s1;
    sprite->vtx[3].t = t1;
    sprite->vtx[0].x = x0;
    sprite->vtx[0].y = y0;
    sprite->vtx[0].z = z;
    sprite->vtx[0].f = 0xFF;
    sprite->vtx[1].x = x1;
    sprite->vtx[1].y = y1;
    sprite->vtx[1].z = z;
    sprite->vtx[1].f = 0xFF;
    sprite->vtx[2].x = x2;
    sprite->vtx[2].y = y2;
    sprite->vtx[2].z = z;
    sprite->vtx[2].f = 0xFF;
    sprite->vtx[3].x = x3;
    sprite->vtx[3].y = y3;
    sprite->vtx[3].z = z;
    sprite->vtx[3].f = 0xFF;
    start = gPacketCur;
    gPacketCur += sizeof(PacketReg);
    gif = (u64 *)start + 2;
    reg = start;
    reg->tag = PACKET_TAG(2);
    gif[0] = PACKET_GIF_REG;
    reg->gifRegs = 0xE;
    reg->reg = 0x42;
    switch (layer) {
    case 2:
        reg->value = 0x42;
        layer = 1;
        isBlend = 1;
        Packet_Add(start, (order << 8) >> 8, 1);
        break;
    case 3:
        reg->value = 0x49;
        layer = 1;
        isBlend = 1;
        Packet_Add(start, (order << 8) >> 8, 1);
        break;
    default:
        isBlend = 0;
        break;
    }
    Packet_Add(sprite, (order << 8) >> 8, layer);
    if (isBlend) {
        ADD_REG(reg, 0x48, 0x42, (order << 8) >> 8, 1);
    }
}

s32 Emit_IsOffScreen(s32 x, s32 y, s32 z) {
    if (z <= 0) {
        return 1;
    }
    if (x > 0xFFEF) {
        return 1;
    }
    if (x <= 0) {
        return 1;
    }
    if (y > 0xFFEF) {
        return 1;
    }
    if (y <= 0) {
        return 1;
    }
    return 0;
}

void Emit_SetTex(EmitWork *work, EmitTexSet *tex, s32 image, s32 clut) {
    work->texIdx = clut;
    work->tex = tex;
    work->image = ((TexEntry *)tex)[image];
    work->clut = ((TexEntry *)tex)[clut];
}

void Emit_SendTex(EmitWork *work) {
    s32 bit;

    if (work->tex == NULL) {
        return;
    }
    bit = 1;
    if (!(work->tex->isSent & (bit << work->texIdx))) {
        work->tex0 = func_001F3918(&work->image, 1, 0);
        work->tex0 |= func_001F39D8(&work->clut) << 37;
        work->tex->entry[work->texIdx].tex0 = work->tex0;
        work->tex->isSent |= bit << work->texIdx;
    } else {
        work->tex0 = work->tex->entry[work->texIdx].tex0;
    }
}

void Emit_ClampColor(f32 *color, f32 min, f32 max) {
    Vec4_Set(color, max < color[0] ? max : color[0], max < color[1] ? max : color[1], max < color[2] ? max : color[2],
             max < color[3] ? max : color[3]);
    Vec4_Set(color, color[0] < min ? min : color[0], color[1] < min ? min : color[1], color[2] < min ? min : color[2],
             color[3] < min ? min : color[3]);
}

EftTask *Emit_Start(EmitDesc *desc, EmitColor *color, EmitTexSet *tex, EmitVec pos, EmitVec from, EmitVec to, f32 scale,
                    f32 time, s32 texIdx) {
    EmitParam param;

    memset(&param, 0, sizeof(EmitParam));
    if (gEmit == NULL) {
        return NULL;
    }
    param.desc = desc;
    param.color = color;
    param.tex = tex;
    param.pos = pos;
    param.from = from;
    param.to = to;
    param.scale = scale;
    param.time = time;
    param.texIdx = texIdx;
    return func_001F3398(gEmit->group, &gEmitClass, &param);
}

EftTask *Emit_Create(EmitParam *param) {
    if (gEmit == NULL) {
        return NULL;
    }
    return func_001F3398(gEmit->group, &gEmitClass, param);
}

/* Sends out no more; what is there runs on. */
void Emit_Stop(EftTask *task) {
    EmitWork *work;

    if (gEmit == NULL || task == NULL) {
        return;
    }
    work = task->work;
    if (work != NULL && (work->flags & EMIT_READY)) {
        work->flags |= EMIT_STOPS;
    }
}

void Emit_End(EftTask *task) {
    EmitWork *work;

    if (gEmit == NULL || task == NULL) {
        return;
    }
    work = task->work;
    if (work != NULL && (work->flags & EMIT_READY)) {
        work->flags |= EMIT_ENDS | EMIT_CLEAR;
    }
}

void Emit_SetPos(EftTask *task, EmitVec pos) {
    EmitWork *work;

    if (gEmit == NULL || task == NULL) {
        return;
    }
    work = task->work;
    if (work == NULL) {
        return;
    }
    if (pos.w != 1.0f) {
        pos.w = 1.0f;
    }
    if (work->flags & EMIT_READY) {
        work->pos = pos;
    }
}

/* Sets the point, or the end of the line, and brings the parts there at once. */
void Emit_MoveTo(EftTask *task, EmitVec pos) {
    EmitWork *work;
    EmitDesc *desc;
    EmitPart *part;
    EmitMtx mtx;
    f32 num;
    s32 i;

    memset(&mtx, 0, sizeof(EmitMtx));
    if (gEmit == NULL || task == NULL) {
        return;
    }
    work = task->work;
    if (work == NULL || !(work->flags & EMIT_READY)) {
        return;
    }
    desc = work->desc;
    if (pos.w != 1.0f) {
        pos.w = 1.0f;
    }
    Mtx_StoreIdentity(mtx.m);
    if (desc->flags & DESC_POINT) {
        work->pos = pos;
        for (part = work->first; part != NULL; part = part->next) {
            if (desc->flags & DESC_OUTWARD) {
                EmitPart_SetOutwardQuad(part, mtx, work->pos, work->scale, desc->offsetX, desc->offsetY);
            }
        }
    }
    if (desc->flags & DESC_LINE) {
        work->to = pos;
        Vec3_Sub(&work->dir.x, &work->to.x, &work->from.x);
        work->length = Vec3_Length(&work->dir.x);
        Vec3_Normalize(&work->dir.x, &work->dir.x);
        num = work->length / desc->step;
        if (num < 1.0f) {
            return;
        }
        part = work->first;
        if (part == NULL) {
            return;
        }
        for (i = 0; i < (s32)num; i++) {
            part = part->next;
            if (part == NULL) {
                return;
            }
        }
        while (part != NULL) {
            part->flags = 0;
            EmitPart_Remove(&work->first, &work->last, part);
            part = part->next;
        }
    }
}

void Emit_SetFrom(EftTask *task, EmitVec pos) {
    EmitWork *work;

    if (gEmit == NULL || task == NULL) {
        return;
    }
    work = task->work;
    if (work == NULL) {
        return;
    }
    if (pos.w != 1.0f) {
        pos.w = 1.0f;
    }
    if (work->flags & EMIT_READY) {
        work->from = pos;
    }
}

void Emit_SetTo(EftTask *task, EmitVec pos) {
    EmitWork *work;

    if (gEmit == NULL || task == NULL) {
        return;
    }
    work = task->work;
    if (work == NULL) {
        return;
    }
    if (pos.w != 1.0f) {
        pos.w = 1.0f;
    }
    if (work->flags & EMIT_READY) {
        work->to = pos;
    }
}

void Emit_SetDir(EftTask *task, EmitVec dir) {
    EmitWork *work;

    if (gEmit == NULL || task == NULL) {
        return;
    }
    work = task->work;
    if (work != NULL && (work->flags & EMIT_READY)) {
        work->dir = dir;
    }
}

void Emit_SetScale(EftTask *task, f32 scale) {
    EmitWork *work;

    if (gEmit == NULL || task == NULL) {
        return;
    }
    work = task->work;
    if (work != NULL && (work->flags & EMIT_READY)) {
        work->scale = scale;
    }
}

void Emit_SetTime(EftTask *task, f32 time) {
    EmitWork *work;

    if (gEmit == NULL || task == NULL) {
        return;
    }
    work = task->work;
    if (work != NULL && (work->flags & EMIT_READY)) {
        work->time = time * 30.0f;
    }
}

void Emit_ChangeTex(EftTask *task, EmitTexSet *tex, s32 image, s32 clut) {
    EmitWork *work;

    if (gEmit != NULL && task != NULL) {
        work = task->work;
        if (work != NULL && (work->flags & EMIT_READY)) {
            Emit_SetTex(work, tex, image, clut);
        }
    }
}

void Emit_SetDelay(EftTask *task, s32 delay) {
    EmitWork *work;

    if (gEmit == NULL || task == NULL) {
        return;
    }
    work = task->work;
    if (work != NULL && (work->flags & EMIT_READY)) {
        work->delay = delay;
    }
}

void Emit_SetRest(EftTask *task, s32 rest) {
    EmitWork *work;

    if (gEmit == NULL || task == NULL) {
        return;
    }
    work = task->work;
    if (work != NULL && (work->flags & EMIT_READY)) {
        work->rest = rest;
    }
}

s32 Emit_SetOneView(EftTask *task) {
    EmitWork *work;

    if (gEmit == NULL) {
        return 0;
    }
    if (task == NULL) {
        return 0;
    }
    work = task->work;
    if (work == NULL) {
        return 0;
    }
    if (!(work->flags & EMIT_READY)) {
        return 0;
    }
    work->flags |= EMIT_ONE_VIEW;
    return 1;
}

s32 Emit_SetKind(EftTask *task, s32 kind) {
    EmitWork *work;

    if (gEmit == NULL) {
        return 0;
    }
    if (task == NULL) {
        return 0;
    }
    work = task->work;
    if (work == NULL) {
        return 0;
    }
    if (!(work->flags & EMIT_READY)) {
        return 0;
    }
    work->kind = kind;
    return 1;
}

s32 Emit_IsReady(EftTask *task) {
    EmitWork *work;

    if (gEmit == NULL) {
        return 0;
    }
    if (task == NULL) {
        return 0;
    }
    work = task->work;
    if (work == NULL) {
        return 0;
    }
    if (!(work->flags & EMIT_READY)) {
        return 0;
    }
    return 1;
}
