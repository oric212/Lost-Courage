#include "common.h"
#include "battle/battle_scene.h"
#include "battle/battle_work.h"
#include "battle/effect.h"
#include "battle/eft_task.h"
#include "battle/shot_fx.h"
#include "gfx/collision.h"
#include "gfx/tex_set.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/*
 * The small energy blasts of a fighter: a glowing picture that flies, with a trail, a ring and a flash where it
 * started; other looks have a model and a light instead. Some looks have a jet or another ring besides.
 */

#define BLAST_MAX 20
#define BLAST_MAX_ALONE 30 /* guess */

#define SPRITE_NUM 2
#define JET_NUM 3
#define RING_NUM 4
#define MODEL_NUM 1
#define COLOR_NUM 7
#define FRAME_NUM 8

#define BATTLE_FLAG_2 0x2

/* KiBlastWork.flags */
#define BLAST_IS_SHOWN 0x1
#define BLAST_HAS_MOVED 0x2
#define BLAST_AIMS 0x4
#define BLAST_TURNED_BACK 0x8
#define BLAST_ENDS 0x10
#define BLAST_STOPPED 0x20
#define BLAST_OVER 0x40
#define BLAST_IS_MODEL 0x80
#define BLAST_HAS_HIT 0x100
#define BLAST_IS_RETURNED 0x200
#define BLAST_FREED 0x400

/* KiBlastWork.parts */
#define PART_JET 0x1
#define PART_RING 0x2

/* EftTask.hit */
#define HIT_ANY 0x3F
#define HIT_TURNED_BACK 0x40
#define HIT_REFLECTED 0x80

typedef struct {
    u8 unk0[0xB4];
} JetDesc;

typedef struct {
    u8 unk0[0x40];
} JetColor;

typedef struct {
    u8 unk0[0x164];
} RingDesc;

typedef struct {
    u8 unk0[0x50];
} RingColor;

/* From a file. The sizes are for a blast of size 1. */
typedef struct {
    f32 frameTime;
    f32 spriteSize;
    f32 unk8[2];
    VuVec color[COLOR_NUM]; /* 0x10 */
    u8 unk80[0x20];
    f32 flashRate; /* 0xA0 */
    f32 flashSize;
    f32 trailSize;
    f32 modelSize;
    f32 lightSize; /* 0xB0 */
    u8 unkB4[0xC];
    f32 ringSize; /* 0xC0 */
    u8 unkC4[0xC];
    f32 glowRate; /* 0xD0 */
} BlastData;

typedef struct {
    void *texFile;
    FxTexD tex;
    u64 tex0; /* 0x118: of the image */
} BlastSprite; /* 0x120 */

typedef struct {
    u8 unk0[0x20];
} TrailColor;

typedef struct {
    u8 unk0[0x80];
} FlashColor;

typedef struct {
    u8 unk0[0x40];
} LightColor;

typedef struct {
    u8 unk0[0x10];
} GlowColor;

typedef struct {
    BlastData *data;
    BlastSprite sprite[SPRITE_NUM]; /* 0x8 */
    ShotFxTexD trail; /* 0x248 */
    void *trailDesc; /* 0x360 */
    TrailColor *trailColor;
    void *flashDesc; /* 0x368 */
    FlashColor *flashColor;
    ShotFxTexB jet[JET_NUM]; /* 0x370 */
    JetDesc *jetDesc[JET_NUM]; /* 0x538 */
    JetColor *jetColor[JET_NUM];
    JetDesc *jetDescModel[JET_NUM]; /* 0x550 */
    JetColor *jetColorModel[JET_NUM];
    ShotFxTexD ring[RING_NUM]; /* 0x568 */
    RingDesc *ringDesc[RING_NUM]; /* 0x9C8 */
    RingColor *ringColor[RING_NUM];
    RingDesc *ringDescModel[RING_NUM]; /* 0x9E8 */
    RingColor *ringColorModel[RING_NUM];
    void *modelFile[MODEL_NUM][COLOR_NUM]; /* 0xA08 */
    ShotFxTexC model[MODEL_NUM]; /* 0xA28 */
    ShotFxTexD light; /* 0xC40 */
    void *lightDesc; /* 0xD58 */
    LightColor *lightColor;
    ShotFxTexD glow; /* 0xD60 */
    void *glowDesc; /* 0xE78 */
    GlowColor *glowColor;
} BlastFiles; /* 0xE80 */

typedef struct {
    EftGroup *group;
    BlastFiles files; /* 0x8 */
} KiBlastSet; /* 0xE88 */

typedef struct {
    s32 flags;
    s32 parts;
    s32 modelIdx; /* 0x8 */
    s32 time;
    s32 color; /* 0x10 */
    s32 sprite;
    s32 jetIdx; /* 0x18 */
    s32 ringIdx;
    s32 frame; /* 0x20 */
    f32 rest; /* how long it stays when it has ended */
    f32 frameTime; /* 0x28 */
    f32 size;
    f32 grown; /* 0x30: from 0 to 1 */
    f32 alpha;
    f32 trailTime; /* 0x38 */
    EffectBlast blast; /* 0x40 */
    VuVec from; /* 0x80 */
    VuVec pos;
    VuVec prevPos; /* 0xA0 */
    VuVec dir;
    f32 uv[4]; /* 0xC0 */
    void *flash; /* 0xD0 */
    void *trail;
    void *jet; /* 0xD8 */
    void *ring;
    void *startRing; /* 0xE0 */
    void *glow;
    s32 model[MODEL_NUM]; /* 0xE8 */
    void *light;
} KiBlastWork; /* 0xF0 */

typedef struct {
    JetDesc *desc;
    JetColor *colors;
    void *tex;
    VuPoint pos; /* 0x10 */
    VuPoint dir;
    f32 size; /* 0x30 */
    f32 time;
    s32 side;
} JetParam; /* 0x40 */

typedef struct {
    f32 rate;
    f32 size;
    VuPoint pos; /* 0x10 */
    VuPoint dir;
    s32 texIdx; /* 0x30 */
    void *tex;
    RingDesc *desc;
    RingColor *colors;
    s32 side; /* 0x40 */
} RingParam; /* 0x50 */

typedef struct {
    s32 side;
    s32 color;
    f32 rate;
    f32 size;
    VuVec pos; /* 0x10 */
    VuVec dir;
    s32 unk30;
    void *tex;
    void *desc;
    void *colors;
} LightParam; /* 0x40 */

typedef struct {
    s32 side;
    s32 texIdx;
    f32 rate;
    f32 size;
    VuVec pos; /* 0x10 */
    VuVec dir;
    void *tex; /* 0x30 */
    void *desc;
    void *colors;
} GlowParam; /* 0x40 */

typedef struct {
    u8 unk0;
    s32 side;
    f32 unk8;
    f32 size;
    VuVec pos; /* 0x10 */
    VuVec dir;
    s32 color; /* 0x30 */
    void *tex;
    void *desc;
    void *colors;
} TrailParam; /* 0x40 */

typedef struct {
    s64 unk0[8];
} EffectPath; /* where the effect is, was and goes */

s32 EftHeap_GetCur(void);
void *EftHeap_Alloc(s32 heap, s32 size);
void EftHeap_Free(s32 heap, void *ptr);
/* A picture that faces the camera. */
void Prim_DrawFacing(u8 r, u8 g, u8 b, u8 a, f32 x, f32 y, f32 z, u32 width, u32 height, f32 s0, f32 t0, f32 s1, f32 t1, s32 unused, u32 scale, s32 ctx, f32 angle, s32 layer, TexEntry *tex);
void EftTask_SetResetKind(EftTask *task, s32 flags);
u64 EftTex_AddImage(FxTexD *tex, s32 arg1, s32 arg2);
u64 EftTex_AddClut(TexEntry *entry);
void TexSet_Read8(FxTexB *tex, void *file);
void TexSet_Read16(FxTexD *tex, void *file);
s32 Side_GetCharaId(s32 side);
void Side_GetNodePos(s32 side, f32 *pos, s32 node);
void Side_GetDeflectDir(s32 side, f32 *dir);
s32 Side_IsLockedOn(s32 side); /* sees the other side */
s32 Side_IsCharaChanging(s32 side);
void EftAim_TurnTo(f32 *out, f32 *pos, f32 *dir, f32 speed, f32 maxTurn, s32 side);
void *Jet_Create(JetParam *param);
void Jet_Stop(void *task);
void Jet_End(void *task);
s32 Jet_IsReady(void *task);
void Jet_SetPos(void *task, f32 *pos);
void Jet_SetDir(void *task, f32 *dir);
void Jet_UseTex(void *task, FxTexB *tex, s32 image, s32 clutOffset);
void Jet_SetStay(void *task, u8 isOn);
void Jet_SetDelay(EftTask *task, s32 delay);
void Jet_SetKind(void *task, s32 kind);
void *Swarm_Create(RingParam *param);
s32 Swarm_Stop(void *task);
s32 Swarm_End(void *task);
s32 Swarm_IsReady(void *task);
s32 Swarm_SetPos(void *task, f32 *pos);
s32 Swarm_SetDir(void *task, f32 *dir);
s32 Swarm_SetDelay(void *task, f32 time);
s32 Swarm_SetTex(void *task, FxTexD *tex, s32 texIdx, s32 color);
s32 Swarm_SetLeaves(EftTask *task, u8 isOn);
s32 Swarm_SetKind(void *task, s32 kind);
void *ArcFx_Add(LightParam *param);
s32 ArcFx_Stop(EftTask *task);
s32 ArcFx_Free(EftTask *task);
s32 ArcFx_IsAlive(void *task);
s32 ArcFx_SetPos(EftTask *task, f32 *pos);
s32 ArcFx_SetKind(EftTask *task, s32 kind);
void *Trail_Create(TrailParam *param);
s32 Trail_End(EftTask *task);
s32 Trail_Stop(EftTask *task);
s32 Trail_EndNow(EftTask *task);
s32 Trail_SetPos(EftTask *task, f32 *pos, u8 movesFirst);
s32 Trail_SetPointMax(EftTask *task, s32 num);
s32 Trail_ChangeTex(void *task, s32 arg1, FxTexD *tex, s32 image, s32 color);
void *Flash_Create(LightParam *param);
s32 Flash_SetPos(void *task, f32 *pos);
s32 Flash_SetKind(void *task, s32 kind);
void *Glow_Create(GlowParam *param);
s32 Glow_Stop(EftTask *task);
s32 Glow_End(EftTask *task);
s32 Glow_IsReady(void *task);
s32 Glow_SetKind(EftTask *task, s32 kind);
void PicRef_Init(s32 *model);
void PicRef_Free(s32 *model);
s32 PicRef_Create(EftTask **pic, void *animFile, void *playerFile, s32 idx, s32 type, f32 scale, f32 *pos, TexSet *tex, s32 side);
s32 PicRef_Update(s32 *model);
void PicRef_SetRest(s32 *model, s32 time);
void PicRef_SetStopKind(s32 *model, s32 kind);
void PicRef_SetPos(s32 *model, f32 *pos);

void KiBlast_Update(EftTask *task);
void KiBlast_Init(EftTask *task, void *param);
void KiBlast_Term(EftTask *task);
void KiBlast_PostUpdate(EftTask *task);
void KiBlast_Reset(EftTask *task);
void KiBlast_Draw(EftTask *task);
void KiBlastSet_Update(EftTask *task);
void KiBlastSet_Init(EftTask *task, void *param);
void KiBlastSet_Term(EftTask *task);

EftClass gKiBlastSetClass = { KiBlastSet_Update, KiBlastSet_Init, KiBlastSet_Term };
EftClass gKiBlastClass = {
    KiBlast_Update, KiBlast_Init, KiBlast_Term, KiBlast_PostUpdate, KiBlast_Reset, KiBlast_Draw,
};

KiBlastSet *gKiBlast = NULL;

void KiBlast_DrawSprite(EftTask *task) {
    BlastFiles *files = &gKiBlast->files;
    KiBlastWork *work = task->work;
    BlastData *data = files->data;
    s32 sprite = work->sprite;
    f32 size = data->spriteSize * 32.0f * work->size * work->grown;

    Prim_DrawFacing((u8)(u32)data->color[work->color][0], (u8)(u32)data->color[work->color][1],
                  (u8)(u32)data->color[work->color][2], (u8)(u32)(data->color[work->color][3] * work->alpha),
                  work->pos[0], work->pos[1], work->pos[2], (u32)size, (u32)size, work->uv[0], work->uv[1], work->uv[2],
                  work->uv[3], 0, 0x1000, 0, 0.0f, 1, &files->sprite[sprite].tex.entry[work->color]);
}

void KiBlast_StartTrail(EftTask *task) {
    KiBlastWork *work = task->work;
    BlastFiles *files = &gKiBlast->files;
    FxTexD *tex = &files->trail.tex;
    TrailParam p;
    s32 num;

    if (work->blast.trailTime <= 0.0f) {
        return;
    }
    p = (TrailParam){ 0, work->blast.side, 0.0f, files->data->trailSize * work->size, { 0.0f }, { 0.0f },
                      work->color, tex, files->trailDesc, &files->trailColor[work->color] };
    Vec4_Copy(p.pos, work->pos);
    Vec4_Copy(p.dir, work->dir);
    work->trail = Trail_Create(&p);
    Trail_ChangeTex(work->trail, 0, tex, 0, work->color);
    num = work->blast.trailTime * 0.8f;
    if (!(gBattle->flags & BATTLE_FLAG_2)) {
        if (num < 3) {
            num = 3;
        } else if (num > 16) {
            num = 16;
        }
        Trail_SetPointMax(work->trail, num);
    }
}

void KiBlast_SendTex(EftTask *task) {
    BlastFiles *files = &gKiBlast->files;
    KiBlastWork *work = task->work;
    BlastSprite *sprite = &files->sprite[work->sprite];
    s32 color = work->color;

    if (sprite->tex.isSent == 0) {
        sprite->tex0 = EftTex_AddImage(&sprite->tex, 1, 0);
        sprite->tex.entry[color].tex0 = sprite->tex0 | ((u64)EftTex_AddClut(&sprite->tex.entry[color]) << 37);
        sprite->tex.isSent |= 1 << color;
    } else {
        s32 bit = 1 << color;

        if (!(sprite->tex.isSent & bit)) {
            sprite->tex.entry[color].tex0 = sprite->tex0 | ((u64)EftTex_AddClut(&sprite->tex.entry[color]) << 37);
            sprite->tex.isSent |= bit;
        }
    }
}

void KiBlast_AddHit(EftTask *task) {
    KiBlastWork *work = task->work;
    BlastFiles *files = &gKiBlast->files;
    Effect *effect = EftHit_GetNew();
    ColSphere *cur;
    ColSphere *prev;
    f32 radius;

    effect->task = task;
    *(EffectPath *)effect->from = *(EffectPath *)work->from;
    effect->unk54 = 0;
    effect->isTurnedBack = (work->flags >> 9) & 1;
    effect->blast = &work->blast;
    radius = work->size * files->data->spriteSize;
    cur = EftHitArena_AllocSphere();
    prev = EftHitArena_AllocSphere();
    ColSphere_Set(cur, work->pos, radius);
    ColSphere_Set(prev, work->prevPos, radius);
    EftHit_SetShapeSpheres(effect, cur, prev);
    EftHit_Add(effect);
}

/* It was hit back, and belongs to the other side from now on. */
void KiBlast_TurnBack(EftTask *task, KiBlastWork *work) {
    VuVec dir;

    Vec3_Lerp(work->pos, task->pos, work->prevPos, 0.7f);
    if (task->hit & HIT_TURNED_BACK) {
        Side_GetDeflectDir(work->blast.side ^ 1, dir);
        Vec4_Copy(work->dir, dir);
        work->blast.side ^= 1;
        work->flags = (work->flags & ~BLAST_AIMS) | BLAST_TURNED_BACK;
    } else if (task->hit & HIT_REFLECTED) {
        Side_GetDeflectDir(work->blast.side ^ 1, dir);
        Vec4_Copy(work->dir, dir);
        work->blast.side ^= 1;
        work->time = work->blast.time;
    }
}

/* What is there fades out. */
void KiBlast_Stop(EftTask *task) {
    KiBlastWork *work = task->work;

    if (work->parts & PART_JET) {
        Jet_Stop(work->jet);
    }
    if (work->parts & PART_RING) {
        Swarm_Stop(work->ring);
        work->ring = NULL;
    }
    if (work->flags & BLAST_IS_MODEL) {
        PicRef_SetRest(&work->model[work->modelIdx], 5);
        ArcFx_Stop(work->light);
        work->light = NULL;
    } else {
        Trail_EndNow(work->trail);
        work->trail = NULL;
        Swarm_Stop(work->startRing);
        work->startRing = NULL;
        Glow_Stop(work->glow);
        work->glow = NULL;
    }
}

void KiBlast_Free(EftTask *task) {
    KiBlastWork *work = task->work;

    if (work->parts & PART_JET) {
        Jet_End(work->jet);
        work->jet = NULL;
    }
    if (work->parts & PART_RING) {
        Swarm_End(work->ring);
        work->ring = NULL;
    }
    if (work->flags & BLAST_IS_MODEL) {
        PicRef_SetRest(&work->model[work->modelIdx], 0);
        ArcFx_Free(work->light);
        work->light = NULL;
    } else {
        Trail_Stop(work->trail);
        work->trail = NULL;
        Swarm_End(work->startRing);
        work->startRing = NULL;
        Glow_End(work->glow);
        work->glow = NULL;
    }
}

void KiBlast_Init(EftTask *task, void *arg) {
    EffectBlast *param = arg;
    BlastFiles *files = &gKiBlast->files;
    KiBlastWork *work = task->work;
    VuVec back;
    LightParam p;
    s32 look;
    s32 i;

    memset(work, 0, sizeof(KiBlastWork));
    work->blast = *param;
    work->blast.from = param->side;
    Side_GetNodePos(param->side, work->from, param->node);
    Side_GetNodePos(param->side, work->pos, param->node);
    Side_GetNodePos(param->side, work->prevPos, NODE_FRONT);
    Vec4_Copy(work->dir, (f32 *)param);
    work->size = param->size;
    work->trailTime = param->trailTime;
    work->time = param->time;
    work->color = param->color;
    work->sprite = 0;
    work->modelIdx = 0;
    if (Side_IsLockedOn(work->blast.side)) {
        work->flags |= BLAST_AIMS;
    }
    for (i = 0; i < MODEL_NUM; i++) {
        PicRef_Init(&work->model[i]);
    }
    look = work->blast.look;
    if (look < 14) {
        if (look >= 7) {
            work->flags |= BLAST_IS_MODEL;
        }
    }
    switch (work->blast.look) {
        case 1:
        case 2:
        case 3:
            work->jetIdx = look - 1;
            work->parts |= PART_JET;
            break;
        case 8:
        case 9:
        case 10:
            work->jetIdx = look - 8;
            work->parts |= PART_JET;
            break;
        case 4:
        case 5:
        case 6:
            work->ringIdx = look - 3;
            work->parts |= PART_RING;
            break;
        case 11:
        case 12:
        case 13:
            work->ringIdx = look - 10;
            work->parts |= PART_RING;
            break;
    }
    if ((gBattle->flags & BATTLE_FLAG_2) && Side_GetCharaId(work->blast.side) == 0x42 &&
        (work->flags & BLAST_IS_MODEL)) {
        work->parts &= ~PART_JET;
    }
    if (work->flags & BLAST_IS_MODEL) {
        s32 idx = work->modelIdx;
        f32 size = work->size * files->data->modelSize;

        if (size <= 0.0f) {
            size = work->size * 20.0f;
        }
        PicRef_Create(&work->model[idx], files->modelFile[idx][work->color], 0, 0, 0, size, work->pos,
                      &files->model[idx].tex, work->blast.side);
        PicRef_SetStopKind(&work->model[idx], 0);
        {
            f32 size = work->size * files->data->lightSize;

            if (size <= 0.0f) {
                size = work->size * 1.3f;
            }
            p = (LightParam){ work->blast.side, work->color, 0.0f, size, { 0.0f }, { 0.0f }, 0, &files->light.tex,
                              files->lightDesc, &files->lightColor[work->color] };
            Vec4_Copy(p.dir, work->dir);
            Vec4_Copy(p.pos, work->pos);
            work->light = ArcFx_Add(&p);
            ArcFx_SetKind(work->light, 0);
        }
    } else {
        work->rest = 5.0f;
        {
            p = (LightParam){ work->blast.side, work->color, files->data->flashRate,
                              files->data->flashSize * work->size, { 0.0f }, { 0.0f }, 0, NULL, files->flashDesc,
                              &files->flashColor[work->color] };
            Vec4_Copy(p.pos, work->pos);
            Vec4_Copy(p.dir, work->dir);
            work->flash = Flash_Create(&p);
            Flash_SetKind(work->flash, 0);
        }
        {
        {
            f32 size = work->size * files->data->ringSize;
            RingParam p;

            p = (RingParam){ files->data->flashRate, size, { { 0.0f } }, { { 0.0f } },
                             0, &files->ring[0].tex, files->ringDesc[0], &files->ringColor[0][work->color],
                             work->blast.side };
            Vec4_Copy(p.pos.f, work->pos);
            Vec4_Copy(p.dir.f, work->dir);
            work->startRing = Swarm_Create(&p);
            Swarm_SetTex(work->startRing, &files->ring[0].tex, 0, work->color);
            Swarm_SetKind(work->startRing, 0);
        }
        }
        KiBlast_StartTrail(task);
        {
            f32 size = work->size;
            GlowParam p;

            p = (GlowParam){ work->blast.side, 0, files->data->glowRate, size, { 0.0f }, { 0.0f }, &files->glow.tex,
                              files->glowDesc, &files->glowColor[work->color] };
            Vec4_Copy(p.pos, work->pos);
            Vec4_Copy(p.dir, work->dir);
            work->glow = Glow_Create(&p);
            Glow_SetKind(work->glow, 0);
        }
    }
    if (work->parts & PART_JET) {
        JetDesc *desc = files->jetDesc[work->jetIdx];
        JetColor *colors = &files->jetColor[work->jetIdx][work->color];
        f32 size = work->size;

        if (work->flags & BLAST_IS_MODEL) {
            desc = files->jetDescModel[work->jetIdx];
            colors = &files->jetColorModel[work->jetIdx][work->color];
        }
        {
            JetParam p;

            p = (JetParam){ desc, colors, &files->jet[work->jetIdx].tex, { { 0.0f } }, { { 0.0f } }, size, 0,
                            work->blast.side };
            Vec4_Copy(p.dir.f, work->dir);
            Vec4_Copy(p.pos.f, work->pos);
            work->jet = Jet_Create(&p);
            Jet_UseTex(work->jet, &files->jet[work->jetIdx].tex, 0, work->color);
            if (!(work->flags & BLAST_IS_MODEL)) {
                Jet_SetStay(work->jet, 1);
            }
            Jet_SetDelay(work->jet, 3);
            Jet_SetKind(work->jet, 0);
        }
    }
    if (work->parts & PART_RING) {
        RingDesc *desc = files->ringDesc[work->ringIdx];
        RingColor *colors = &files->ringColor[work->ringIdx][work->color];
        f32 size = work->size;
        RingParam p;

        if (work->flags & BLAST_IS_MODEL) {
            desc = files->ringDescModel[work->ringIdx];
            colors = &files->ringColorModel[work->ringIdx][work->color];
        }
        p = (RingParam){ 0.0f, size, { { 0.0f } }, { { 0.0f } }, 0, &files->ring[work->ringIdx].tex, desc, colors,
                         work->blast.side };
        Vec4_Copy(p.pos.f, work->pos);
        Vec3_Scale(back, work->dir, -1.0f);
        back[3] = 1.0f;
        Vec4_Copy(p.dir.f, back);
        work->ring = Swarm_Create(&p);
        Swarm_SetTex(work->ring, &files->ring[work->ringIdx].tex, 0, work->color);
        if (!(work->flags & BLAST_IS_MODEL) && work->ringIdx != 3) {
            Swarm_SetLeaves(work->ring, 1);
        }
        Swarm_SetDelay(work->ring, 3.0f);
        Swarm_SetKind(work->ring, 0);
    }
    EftTask_SetResetKind(task, 0x2000);
}

void KiBlast_Term(EftTask *task) {
    KiBlastWork *work = task->work;
    s32 i;

    KiBlast_Free(task);
    for (i = 0; i < MODEL_NUM; i++) {
        PicRef_Free(&work->model[i]);
    }
}

void KiBlast_Update(EftTask *task) {
    BlastFiles *files = &gKiBlast->files;
    KiBlastWork *work = task->work;
    EffectBlast *blast = &work->blast;

    if (Side_IsCharaChanging(blast->side)) {
        work->flags |= BLAST_FREED;
    }
    if (work->flags & BLAST_FREED) {
        if (!(work->flags & BLAST_OVER)) {
            work->flags |= BLAST_OVER;
        }
    } else if (!((s32 (*)(void))BtlScene_IsAnyStopped)()) {
        if (blast->isTied) {
            Side_GetNodePos(blast->side, work->from, blast->node);
        }
        if (!(work->flags & BLAST_ENDS)) {
            if (work->grown < 1.0f) {
                work->grown += 0.2f;
                if (work->grown > 1.0f) {
                    work->grown = 1.0f;
                }
            }
            if (work->alpha < 1.0f) {
                work->alpha += 0.2f;
                if (work->alpha > 1.0f) {
                    work->alpha = 1.0f;
                }
            }
        }
        if (!(work->flags & BLAST_HAS_HIT)) {
            if (work->flags & BLAST_AIMS) {
                VuVec dir;

                EftAim_TurnTo(dir, work->pos, work->dir, blast->speed, blast->turn, blast->side);
                Vec4_Copy(work->dir, dir);
            }
            if (work->flags & BLAST_IS_SHOWN) {
                VuVec move;

                if (work->flags & BLAST_HAS_MOVED) {
                    Vec4_Copy(work->prevPos, work->pos);
                }
                Vec3_Scale(move, work->dir, blast->speed);
                Vec3_Add(work->pos, work->pos, move);
                work->flags |= BLAST_HAS_MOVED;
            }
            work->flags |= BLAST_IS_SHOWN;
        }
        work->frameTime += 1.0f;
        if (work->frameTime >= files->data->frameTime) {
            work->frameTime = 0.0f;
            work->frame++;
            if (work->frame >= FRAME_NUM) {
                work->frame = 0;
            }
        }
        work->uv[0] = (work->frame % 4) * 0.25f;
        work->uv[1] = (work->frame / 4) * 0.5f;
        work->uv[2] = work->uv[0] + 0.25f;
        work->uv[3] = work->uv[1] + 0.5f;
        if (work->flags & BLAST_IS_MODEL) {
            PicRef_Update(&work->model[work->modelIdx]);
            PicRef_SetPos(&work->model[work->modelIdx], work->pos);
            ArcFx_SetPos(work->light, work->pos);
        } else {
            if (work->flash != NULL) {
                Flash_SetPos(work->flash, work->from);
            }
            if (work->trail != NULL) {
                Trail_SetPos(work->trail, work->pos, 0);
            }
            if (work->glow != NULL) {
                Flash_SetPos(work->glow, work->from);
            }
        }
        if (work->parts & PART_JET) {
            Jet_SetPos(work->jet, work->pos);
            Jet_SetDir(work->jet, work->dir);
        }
        if (work->parts & PART_RING) {
            VuVec back;

            Swarm_SetPos(work->ring, work->pos);
            Vec3_Scale(back, work->dir, -1.0f);
            back[3] = 1.0f;
            Swarm_SetDir(work->ring, back);
        }
        work->time -= 1.0f;
        if (work->time <= 0) {
            work->flags |= BLAST_ENDS;
        }
        if (!Swarm_IsReady(work->startRing)) {
            work->startRing = NULL;
        }
        if (!Swarm_IsReady(work->ring)) {
            work->ring = NULL;
        }
        if (!Jet_IsReady(work->jet)) {
            work->jet = NULL;
        }
        if (!ArcFx_IsAlive(work->light)) {
            work->light = NULL;
        }
        if (!Glow_IsReady(work->glow)) {
            work->glow = NULL;
        }
        if (work->flags & BLAST_ENDS) {
            if (!(work->flags & BLAST_STOPPED)) {
                KiBlast_Stop(task);
                work->flags |= BLAST_STOPPED;
            }
            if (!(work->rest <= 0.0f)) {
                work->rest -= 1.0f;
            } else {
                work->alpha -= 0.2f;
                if (work->alpha <= 0.0f) {
                    work->alpha = 0.0f;
                    work->flags |= BLAST_OVER;
                }
            }
        } else if (blast->hits) {
            KiBlast_AddHit(task);
        }
    }
    if (work->flags & BLAST_OVER) {
        EftTask_End(task);
    } else {
        KiBlast_SendTex(task);
    }
}

void KiBlast_Reset(EftTask *task) {
    EftTask_End(task);
}

void KiBlast_PostUpdate(EftTask *task) {
    KiBlastWork *work = task->work;

    if (task->hit & HIT_ANY) {
        work->time = 0;
        work->flags |= BLAST_ENDS;
        if (!(work->flags & BLAST_HAS_HIT)) {
            Vec3_Copy(work->pos, task->pos);
            work->flags |= BLAST_HAS_HIT;
        }
        if (work->trail != NULL) {
            Trail_SetPos(work->trail, work->pos, 1);
            Trail_End(work->trail);
            work->trail = NULL;
        }
    } else if (task->hit & (HIT_TURNED_BACK | HIT_REFLECTED)) {
        if (!(work->flags & BLAST_TURNED_BACK)) {
            KiBlast_TurnBack(task, work);
            work->pos[0] = task->pos[0];
            work->pos[1] = task->pos[1];
            work->pos[2] = task->pos[2];
            if (!(work->flags & BLAST_IS_MODEL)) {
                if (work->trail != NULL) {
                    Trail_EndNow(work->trail);
                    work->trail = NULL;
                }
                KiBlast_StartTrail(task);
            }
            work->flags |= BLAST_IS_RETURNED;
            task->hit &= ~(HIT_TURNED_BACK | HIT_REFLECTED);
        }
    }
}

void KiBlast_Draw(EftTask *task) {
    KiBlastWork *work = task->work;

    if (BtlScene_IsEffectHidden(work->blast.side, 0)) {
        return;
    }
    if (!(work->flags & BLAST_IS_MODEL)) {
        KiBlast_DrawSprite(task);
    }
}

void KiBlastSet_Init(EftTask *task, void *param) {
    KiBlastSet *set;
    BlastFiles *files;
    s32 i;

    gKiBlast = EftHeap_Alloc(EftHeap_GetCur(), sizeof(KiBlastSet));
    memset(gKiBlast, 0, sizeof(KiBlastSet));
    set = gKiBlast;
    files = &set->files;
    files->data = (BlastData *)BtlScene_GetCommonEntry(0xB4);
    files->sprite[0].texFile = BtlScene_GetCommonEntry(0xB5);
    TexSet_Read16(&files->sprite[0].tex, files->sprite[0].texFile);
    files->sprite[1].texFile = BtlScene_GetCommonEntry(0xB6);
    TexSet_Read16(&files->sprite[1].tex, files->sprite[1].texFile);
    files->flashDesc = BtlScene_GetCommonEntry(0xBA);
    files->flashColor = (FlashColor *)BtlScene_GetCommonEntry(0xBB);
    files->trail.texFile = BtlScene_GetCommonEntry(0xC7);
    TexSet_Read16(&files->trail.tex, files->trail.texFile);
    files->trailDesc = BtlScene_GetCommonEntry(0xC8);
    files->trailColor = (TrailColor *)BtlScene_GetCommonEntry(0xC9);
    for (i = 0; i < JET_NUM; i++) {
        files->jet[i].texFile = BtlScene_GetCommonEntry(0xDE + i);
        TexSet_Read8(&files->jet[i].tex, files->jet[i].texFile);
        files->jetDesc[i] = (JetDesc *)BtlScene_GetCommonEntry(0xE1 + i);
        files->jetColor[i] = (JetColor *)BtlScene_GetCommonEntry(0xE4 + i);
    }
    for (i = 0; i < JET_NUM; i++) {
        files->jetDescModel[i] = (JetDesc *)BtlScene_GetCommonEntry(0xE7 + i);
        files->jetColorModel[i] = (JetColor *)BtlScene_GetCommonEntry(0xEA + i);
    }
    for (i = 0; i < RING_NUM; i++) {
        files->ring[i].texFile = BtlScene_GetCommonEntry(0xCA + i);
        TexSet_Read16(&files->ring[i].tex, files->ring[i].texFile);
        files->ringDesc[i] = (RingDesc *)BtlScene_GetCommonEntry(0xCE + i);
        files->ringColor[i] = (RingColor *)BtlScene_GetCommonEntry(0xD2 + i);
    }
    for (i = 0; i < RING_NUM; i++) {
        files->ringDescModel[i] = (RingDesc *)BtlScene_GetCommonEntry(0xD6 + i);
        files->ringColorModel[i] = (RingColor *)BtlScene_GetCommonEntry(0xDA + i);
    }
    files->model[0].texFile = BtlScene_GetCommonEntry(0xBF);
    TexSet_Read((TexSet *)&files->model[0].tex, files->model[0].texFile);
    for (i = 0; i < COLOR_NUM; i++) {
        files->modelFile[0][i] = BtlScene_GetCommonEntry(0xC0 + i);
    }
    files->light.texFile = BtlScene_GetCommonEntry(0xB7);
    TexSet_Read16(&files->light.tex, files->light.texFile);
    files->lightDesc = BtlScene_GetCommonEntry(0xB8);
    files->lightColor = (LightColor *)BtlScene_GetCommonEntry(0xB9);
    files->glow.texFile = BtlScene_GetCommonEntry(0xBC);
    TexSet_Read16(&files->glow.tex, files->glow.texFile);
    files->glowDesc = BtlScene_GetCommonEntry(0xBD);
    files->glowColor = (GlowColor *)BtlScene_GetCommonEntry(0xBE);
    gKiBlast->group =
        EftTask_MakeGroup(task, gBattle->flags & BATTLE_FLAG_2 ? BLAST_MAX : BLAST_MAX_ALONE, sizeof(KiBlastWork));
}

void KiBlastSet_Term(EftTask *task) {
    EftHeap_Free(EftHeap_GetCur(), gKiBlast);
    gKiBlast = NULL;
}

void KiBlastSet_Update(EftTask *task) {
    BlastFiles *files = &gKiBlast->files;
    s32 i;

    for (i = 0; i < SPRITE_NUM; i++) {
        files->sprite[i].tex.isSent = 0;
    }
    files->trail.tex.isSent = 0;
    for (i = 0; i < JET_NUM; i++) {
        files->jet[i].tex.isSent = 0;
    }
    for (i = 0; i < RING_NUM; i++) {
        files->ring[i].tex.isSent = 0;
    }
    files->light.tex.isSent = 0;
    files->glow.tex.isSent = 0;
}

EftTask *KiBlast_Create(EffectBlast *param) {
    EffectBlast blast = *param;

    return EftTask_Add(gKiBlast->group, &gKiBlastClass, &blast);
}
