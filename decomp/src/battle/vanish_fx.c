#include "common.h"
#include "battle/battle_scene.h"
#include "battle/battle_work.h"
#include "battle/eft_root.h"
#include "battle/eft_task.h"
#include "battle/emitter.h"
#include "gfx/poly.h"
#include "gfx/tex_set.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/*
 * A fighter vanishes (guess): a jet, three swarms, a picture and arcs around it. When it is told to end, the stage and
 * the fighter are hidden, a light flashes on the screen, and a second jet, two swarms and a picture follow.
 */

#define VANISH_TASK_MAX 2
#define VANISH_JET_NUM 2
#define VANISH_JET_FIRST 1 /* how many of them at the start */
#define VANISH_SWARM_NUM 5
#define VANISH_SWARM_FIRST 3
#define VANISH_PIC_NUM 2
#define VANISH_STOP_KIND 2
#define VANISH_HEIGHT 19.35f /* of the fighter that the sizes are made for */
#define VANISH_RAND_RANGE 2147483600.0f
#define VANISH_RAND() (rand() / VANISH_RAND_RANGE)
#define VANISH_BATTLE_STOPPED 0x100

/* VanishWork.flags */
#define VANISH_LOW_SET 0x1
#define VANISH_FLASHES 0x2
#define VANISH_SECOND 0x4
#define VANISH_SECOND_DONE 0x8
#define VANISH_ENDS 0x10

typedef struct {
    u8 unk0[0xB4];
} VanishJetDesc;

typedef struct {
    u8 unk0[0x40];
} VanishJetColor;

typedef struct {
    u8 unk0[0x164];
} VanishSwarmDesc;

typedef struct {
    u8 unk0[0x50];
} VanishSwarmColor;

typedef struct {
    TexEntry entry[8];
    s32 num;
    s32 isSent;
    u64 unk88;
} VanishTexB; /* 0x90 */

typedef struct {
    TexEntry entry[16];
    s32 num;
    s32 isSent;
    u64 unk108;
} VanishTexD; /* 0x110 */

typedef struct {
    void *file;
    TexSet tex; /* 0x8 */
    u64 unk210;
} VanishPicTex; /* 0x218 */

/* From a file, for a fighter of the usual height. */
typedef struct {
    f32 jetRest;
    f32 swarmRestA;
    f32 jetTime; /* 0x8: of the second one */
    f32 swarmTimeA;
    f32 picScaleB; /* 0x10 */
    f32 picYB;
    f32 swarmRestB; /* 0x18 */
    f32 picRest;
    f32 swarmTimeB; /* 0x20 */
    f32 swarmY[4];
    f32 jetY[VANISH_JET_NUM]; /* 0x34 */
    f32 picY; /* 0x3C */
    f32 picScale; /* 0x40 */
    f32 unk44;
    f32 arcY; /* 0x48 */
    f32 swarmYLast;
} VanishDesc; /* 0x50 */

typedef struct {
    void *jetFile;
    VanishTexB jetTex; /* 0x8 */
    VanishJetDesc *jetDesc; /* 0x98 */
    VanishJetColor *jetColor;
    u8 unkA0[0x120];
    void *swarmFile; /* 0x1C0 */
    VanishTexD swarmTex;
    VanishSwarmDesc *swarmDesc; /* 0x2D8 */
    VanishSwarmColor *swarmColor;
    VanishPicTex picTex[VANISH_PIC_NUM]; /* 0x2E0 */
    void *picAnim[VANISH_PIC_NUM]; /* 0x710 */
    s32 unk718[2];
    void *arcFile; /* 0x720 */
    VanishTexD arcTex;
    void *arcDesc; /* 0x838 */
    void *arcColor;
} VanishFiles; /* 0x840 */

typedef struct {
    VanishDesc *desc;
    VanishFiles files[2]; /* 0x8: only the first one is filled */
} VanishSet; /* 0x1088 */

typedef struct {
    EftGroup *group;
    EftTask *task;
    TexSet tex; /* 0x8 */
    VanishSet set; /* 0x210 */
} VanishMain; /* 0x1298 */

typedef struct {
    s32 x;
    s32 y;
    s32 z;
    s32 w;
    f32 scale; /* 0x10 */
    f32 step;
    f32 time;
    u8 isOn; /* 0x1C */
} VanishLight; /* 0x20 */

typedef struct {
    s32 side;
} VanishParam;

typedef struct {
    TexSet *tex;
    s32 unk4[3];
    VanishLight light; /* 0x10 */
    s32 timer; /* 0x30 */
    f32 wait;
    s32 flags; /* 0x38 */
    VuVec center; /* 0x40 */
    VuVec foot; /* 0x50 */
    f32 scale; /* 0x60 */
    s32 look; /* always 0: which files */
    VanishParam param; /* 0x68 */
    EftTask *jet[VANISH_JET_NUM]; /* 0x6C */
    EftTask *swarm[VANISH_SWARM_NUM]; /* 0x74 */
    EftTask *pic[VANISH_PIC_NUM]; /* 0x88 */
    EftTask *arc; /* 0x90 */
} VanishWork; /* 0xA0 */

typedef struct {
    VanishJetDesc *desc;
    VanishJetColor *color;
    void *tex;
    VuVec pos; /* 0x10 */
    VuPoint dir;
    f32 scale; /* 0x30 */
    f32 time;
    s32 side;
} VanishJetParam; /* 0x40 */

typedef struct {
    f32 time;
    f32 size;
    VuVec pos; /* 0x10 */
    VuVec dir;
    s32 texIdx; /* 0x30 */
    void *tex;
    VanishSwarmDesc *desc;
    VanishSwarmColor *color;
    s32 side; /* 0x40 */
} VanishSwarmParam; /* 0x50 */

typedef struct {
    s32 side;
    s32 texIdx;
    f32 time;
    f32 size;
    VuVec pos; /* 0x10 */
    VuVec dir;
    s32 clutIdx; /* 0x30 */
    void *tex;
    void *desc;
    void *color;
} VanishArcParam; /* 0x40 */

typedef struct {
    u64 tag;
    u64 vif;
    u64 gifTag;
    u64 gifRegs;
    u64 prim; /* 0x20 */
    u64 tex0;
    u8 r; /* 0x30 */
    u8 g;
    u8 b;
    u8 a;
    f32 q;
    struct {
        u16 u;
        u16 v;
        u32 pad;
        u16 x;
        u16 y;
        u64 z : 24;
        u64 f : 8;
    } vtx[2]; /* 0x38 */
    u64 unused;
} VanishPacket; /* 0x60 */

extern PacketLink *gPacketList;

s32 BtlScene_IsSideStopped(s32 side);
void TexSet_Read8(VanishTexB *tex, void *file);
void TexSet_Read16(VanishTexD *tex, void *file);
f32 Side_GetHeight(s32 side); /* the height of the fighter */
void Side_SetSideLight(s32 side, u8 isOn); /* guess */
void Side_ShowOnly(s32 side);
void Side_ShowAll(void);
s32 WarpRing_Add(s32 side, f32 *pos, f32 seconds, f32 radius, f32 speed, f32 width, f32 noise);
void FxFade_Start(s32 a, f32 b, s32 c);

/* pic_fx.c */
void PicRef_Init(EftTask **pic);
void PicRef_Free(EftTask **pic);
s32 PicRef_Create(EftTask **pic, void *animFile, void *playerFile, s32 idx, s32 type, f32 scale, f32 *pos, TexSet *tex,
                  s32 side);
void PicRef_SetStopKind(EftTask **pic, s32 kind);
void PicRef_SetRest(EftTask **pic, s32 time);
void PicRef_SetPos(EftTask **pic, f32 *pos);
s32 PicRef_Update(EftTask **pic);

EftTask *Jet_Create(VanishJetParam *param);
void Jet_Stop(EftTask *task);
void Jet_SetPos(EftTask *task, f32 *pos);
void Jet_SetRest(EftTask *task, s32 rest);
void Jet_SetKind(EftTask *task, s32 kind);
EftTask *Swarm_Create(VanishSwarmParam *param);
s32 Swarm_Stop(EftTask *task);
s32 Swarm_SetPos(EftTask *task, f32 *pos);
s32 Swarm_SetRest(EftTask *task, f32 rest);
s32 Swarm_SetKind(EftTask *task, s32 kind);
EftTask *ArcFx_Add(VanishArcParam *param);
s32 ArcFx_Stop(EftTask *task);
s32 ArcFx_SetPos(EftTask *task, f32 *pos);
s32 ArcFx_SetKind(EftTask *task, s32 kind);

void VanishFx_Command(VanishParam *param, s32 command);
void VanishFx_Create(s32 side);
void VanishFx_End(s32 side);
void VanishFx_Forget(s32 side);
void VanishFx_Begin(s32 side);
void VanishFx_Finish(s32 side);
void VanishMain_Init(EftTask *task, void *param);
void VanishMain_Term(EftTask *task);
void VanishMain_Update(EftTask *task);
void VanishFx_Init(EftTask *task, void *param);
void VanishFx_Term(EftTask *task);
void VanishFx_Reset(EftTask *task);
void VanishFx_Update(EftTask *task);
void VanishFx_Draw(EftTask *task);
void VanishFx_StartLight(VanishWork *work);
void VanishFx_StepLight(VanishWork *work);
void VanishFx_DrawLight(VanishWork *work);
void VanishFx_AddParts(EftTask *task);
void VanishFx_StopParts(EftTask *task);
void VanishFx_UpdateParts(EftTask *task);
void VanishSet_ClearSent(void);
void VanishSet_Load(void);

EftClass gVanishMainClass = { VanishMain_Update, VanishMain_Init, VanishMain_Term };
EftClass gVanishFxClass = { VanishFx_Update, VanishFx_Init, VanishFx_Term, NULL, VanishFx_Reset, VanishFx_Draw };

VanishMain *gVanish = NULL;

static __inline__ u8 VanishFx_HasFlag1(EftTask *task) {
    return task->flags & 1;
}

/* 0: begin, 1: end, 2: forget it; nothing calls it. */
void VanishFx_Command(VanishParam *param, s32 command) {
    EftTask *task;

    switch (command) {
    case 0:
        if (gVanish->task == NULL) {
            gVanish->task = EftTask_Add(gVanish->group, &gVanishFxClass, param);
        }
        break;
    case 1:
        task = gVanish->task;
        if (task != NULL) {
            u8 isOn = VanishFx_HasFlag1(task);
            VanishWork *work = task->work;

            if (isOn) {
                work->flags |= VANISH_ENDS;
            }
        }
        break;
    case 2:
        if (gVanish->task != NULL) {
            gVanish->task = NULL;
        }
        break;
    }
}

void VanishFx_Create(s32 side) {
    if (gVanish->task == NULL) {
        VanishParam param;

        param.side = side;
        gVanish->task = EftTask_Add(gVanish->group, &gVanishFxClass, &param);
    }
}

void VanishFx_End(s32 side) {
    EftTask *task = gVanish->task;

    if (task != NULL) {
        u8 isOn = VanishFx_HasFlag1(task);
        VanishWork *work = task->work;

        if (!isOn) {
            work->flags |= VANISH_ENDS;
        }
    }
}

void VanishFx_Forget(s32 side) {
    if (gVanish->task != NULL) {
        gVanish->task = NULL;
    }
}

void VanishFx_Begin(s32 side) {
    VanishFx_Create(side);
}

void VanishFx_Finish(s32 side) {
    VanishFx_End(side);
    VanishFx_Forget(side);
}

void VanishMain_Init(EftTask *task, void *param) {
    gVanish = EftHeap_Alloc(EftHeap_GetCur(), sizeof(VanishMain));
    memset(gVanish, 0, sizeof(VanishMain));
    TexSet_Read(&gVanish->tex, BtlScene_GetCommonEntry(1));
    gVanish->group = EftTask_MakeGroup(task, VANISH_TASK_MAX, sizeof(VanishWork));
    VanishSet_Load();
}

void VanishMain_Term(EftTask *task) {
    EftHeap_Free(EftHeap_GetCur(), gVanish);
    gVanish = NULL;
}

void VanishMain_Update(EftTask *task) {
    VanishSet_ClearSent();
    if (task->group->first != NULL) {
        TexSet_Send(&gVanish->tex, 1, 0);
    }
}

void VanishFx_Init(EftTask *task, void *param) {
    VanishWork *work = task->work;

    memset(work, 0, sizeof(VanishWork));
    work->param = *(VanishParam *)param;
    work->tex = &gVanish->tex;
    VanishFx_AddParts(task);
}

void VanishFx_Term(EftTask *task) {
    VuVec pos;
    VanishWork *work = task->work;
    VanishParam *param = &work->param;
    s32 i;

    Side_SetSideLight(param->side, 0);
    FxFade_Start(1, 0.0f, 1);
    Side_ShowAll();
    StageEft_SetVisible(1);
    Side_GetNodePos(param->side, pos, 3);
    WarpRing_Add(param->side, pos, 0.6f, 10.0f, 50.0f, 10.0f, 0.4f);
    WarpRing_Add(param->side, pos, 0.6f, 10.0f, 50.0f, 10.0f, 0.4f);
    for (i = 0; i < VANISH_PIC_NUM; i++) {
        PicRef_Free(&work->pic[i]);
    }
}

void VanishFx_Reset(EftTask *task) {
    EftTask_End(task);
}

void VanishFx_Update(EftTask *task) {
    VuVec low;
    VuVec near;
    VuVec pos;
    VanishWork *work = task->work;
    VanishParam *param = &work->param;

    if (gBattle->flags & VANISH_BATTLE_STOPPED) {
        return;
    }
    Side_GetNodePos(param->side, pos, 3);
    switch (task->state) {
    case 0:
        task->state++;
        break;
    case 1:
        if (!(work->timer & 3)) {
            Vec4_Set(near, pos[0] + VANISH_RAND() * 8.0f - 4.0f, pos[1] + VANISH_RAND() * 8.0f - 4.0f - 6.0f,
                     pos[2] + VANISH_RAND() * 8.0f - 4.0f, 1.0f);
        }
        if (work->timer >= 25 && !(work->flags & VANISH_LOW_SET)) {
            Vec4_Set(low, pos[0], pos[1] - 4.0f, pos[2], 1.0f);
            work->flags |= VANISH_LOW_SET;
        }
        if (work->flags & VANISH_ENDS) {
            VanishFx_StopParts(task);
            StageEft_SetVisible(0);
            FxFade_Start(1, 0.0f, 0);
            Side_ShowOnly(param->side);
            Side_SetSideLight(param->side, 1);
            VanishFx_StartLight(work);
            task->state++;
        }
        break;
    case 2:
        work->wait += 1.0f;
        if (work->wait > 10.0f) {
            work->flags |= VANISH_SECOND;
            task->state++;
        }
        break;
    case 3:
        EftTask_End(task);
        break;
    }
    VanishFx_UpdateParts(task);
    VanishFx_StepLight(work);
    work->timer++;
}

void VanishFx_Draw(EftTask *task) {
    VanishFx_DrawLight(task->work);
}

#define VANISH_LIGHT_LIFE 9.0f
#define VANISH_LIGHT_SCALE_MAX 10.0f

/* Where the fighter is seen. */
void VanishFx_StartLight(VanishWork *work) {
    VuVec pos;
    IVec4 screen;
    VanishLight *light = &work->light;

    Side_GetNodePos(work->param.side, pos, 3);
    ((s32 (*)(s32 *, VuMtx, f32 *, s32))Mtx_ProjectPoint)(screen, gCamera->toScreen, pos, 1);
    if (BtlScene_IsWholeScreen()) {
        light->x = (screen[0] - 0x7000) >> 4;
        light->y = (screen[1] - 0x7200) >> 4;
    } else {
        light->x = 256;
        light->y = 224;
    }
    light->z = 0;
    light->w = 0;
    light->scale = 4.0f;
    light->step = 1.5f;
    light->time = 0.0f;
    work->flags |= VANISH_FLASHES;
}

void VanishFx_StepLight(VanishWork *work) {
    if (work->flags & VANISH_FLASHES) {
        VanishLight *light = &work->light;

        light->time += 1.0f;
        if (light->time < VANISH_LIGHT_LIFE) {
            return;
        }
        light->isOn = 1;
        light->scale += light->step;
        light->step *= 0.9f;
        if (light->scale > VANISH_LIGHT_SCALE_MAX) {
            light->scale = VANISH_LIGHT_SCALE_MAX;
        }
    }
}

#define LIST_ADD_REG(regValue, regNum) \
    { \
        PacketReg *packet = (PacketReg *)gPacketCur; \
\
        gPacketCur += sizeof(PacketReg); \
        packet->tag = PACKET_TAG(2); \
        packet->gifTag = PACKET_GIF_REG; \
        packet->gifRegs = 0xE; \
        packet->value = regValue; \
        packet->reg = regNum; \
        PacketList_Add(packet); \
    }

static __inline__ void PacketList_Add(void *packet) {
    PacketLink *list = gPacketList;

    list->next->next = packet;
    list->next = packet;
}

#define LIGHT_X(x) ((x) * 16 + 0x7000)
#define LIGHT_Y(y) ((y) * 16 + 0x7200)

/* The first picture of the file, over everything. */
void VanishFx_DrawLight(VanishWork *work) {
    s32 width = 64;
    s32 height = 74;
    u64 tex0 = work->tex->entry[0].tex0;

    if (work->flags & VANISH_FLASHES) {
        VanishLight *light = &work->light;

        if (light->isOn) {
            s32 pos[4];
            s32 halfW;
            s32 halfH;

            width = light->scale * width;
            height = light->scale * height;
            halfW = width >> 1;
            halfH = height >> 1;
            pos[0] = light->x;
            pos[1] = light->y;
            pos[2] = 0;
            pos[3] = 0;
            LIST_ADD_REG(0x310000E0, 0x4E)
            {
                u8 *cur = gPacketCur;
                VanishPacket *packet = (VanishPacket *)cur;

                cur += sizeof(VanishPacket);
                gPacketCur = cur;
                packet->prim = 0x156;
                packet->tag = PACKET_TAG(5);
                packet->gifTag = 0x8400000000008001;
                packet->gifRegs = 0xF4343160;
                packet->tex0 = tex0;
                packet->r = 0;
                packet->g = 0;
                packet->b = 0;
                packet->a = 0x80;
                packet->q = 1.0f;
                packet->vtx[0].u = 16;
                packet->vtx[0].v = 16;
                packet->vtx[1].u = 0x7F0;
                packet->vtx[1].v = 0x7F0;
                packet->vtx[0].x = LIGHT_X((u16)pos[0] - halfW);
                packet->vtx[0].y = LIGHT_Y((u16)pos[1] - halfH);
                packet->vtx[0].z = 0xFFFFFF;
                packet->vtx[0].f = 0xFF;
                packet->vtx[1].x = LIGHT_X((u16)pos[0] + halfW);
                packet->vtx[1].y = LIGHT_Y((u16)pos[1] + halfH);
                packet->vtx[1].z = 0xFFFFFF;
                packet->vtx[1].f = 0xFF;
                PacketList_Add(packet);
            }
            LIST_ADD_REG(0x1310000E0, 0x4E)
        }
    }
}

void VanishFx_AddParts(EftTask *task) {
    VanishWork *work = task->work;
    VanishSet *set = &gVanish->set;
    VanishDesc *desc = set->desc;
    VanishParam *param = &work->param;
    VanishFiles *files;
    s32 i;

    work->scale = Side_GetHeight(param->side) / VANISH_HEIGHT;
    if (work->scale < 0.7f) {
        work->scale = 0.7f;
    }
    Side_GetNodePos(param->side, work->center, 3);
    Side_GetNodePos(param->side, work->foot, 0);
    files = &set->files[work->look];
    for (i = 0; i < VANISH_PIC_NUM; i++) {
        PicRef_Init(&work->pic[i]);
    }
    for (i = 0; i < VANISH_JET_FIRST; i++) {
        VanishJetParam p;

        p = (VanishJetParam){ &files->jetDesc[i], &files->jetColor[i], &files->jetTex, { 0.0f }, { { 0.0f } }, work->scale,
                              0.0f, param->side };
        Vec4_Set(p.dir.f, 0.0f, 1.0f, 0.0f, 1.0f);
        Vec4_Copy(p.pos, work->center);
        p.pos[1] += desc->jetY[i] * work->scale;
        work->jet[i] = Jet_Create(&p);
        Jet_SetKind(work->jet[i], VANISH_STOP_KIND);
    }
    for (i = 0; i < VANISH_SWARM_FIRST; i++) {
        VanishSwarmParam p;

        p = (VanishSwarmParam){ 0.0f, work->scale, { 0.0f }, { 0.0f }, i, &files->swarmTex, &files->swarmDesc[i],
                                &files->swarmColor[i], param->side };
        Vec4_Copy(p.pos, work->foot);
        p.pos[1] += desc->swarmY[i] * work->scale;
        Vec4_Set(p.dir, 0.0f, -1.0f, 0.0f, 1.0f);
        work->swarm[i] = Swarm_Create(&p);
        Swarm_SetKind(work->swarm[i], VANISH_STOP_KIND);
    }
    {
        VuVec pos;
        f32 scale = desc->picScale * work->scale;

        Vec4_Copy(pos, work->center);
        pos[1] += desc->picY * work->scale;
        PicRef_Create(&work->pic[0], files->picAnim[0], NULL, 0, 0, scale, pos, &files->picTex[0].tex, param->side);
        PicRef_SetStopKind(&work->pic[0], VANISH_STOP_KIND);
    }
    {
        VanishArcParam p;

        p = (VanishArcParam){ param->side, 0, 0.0f, work->scale, { 0.0f }, { 0.0f }, 0, &files->arcTex, files->arcDesc,
                              files->arcColor };
        Vec4_Copy(p.pos, work->center);
        p.pos[1] += desc->arcY * work->scale;
        Vec4_Set(p.dir, 0.0f, -1.0f, 0.0f, 1.0f);
        work->arc = ArcFx_Add(&p);
        ArcFx_SetKind(work->arc, VANISH_STOP_KIND);
    }
}

void VanishFx_StopParts(EftTask *task) {
    VanishWork *work = task->work;
    VanishDesc *desc = gVanish->set.desc;
    s32 i;

    Jet_SetRest(work->jet[0], desc->jetRest);
    for (i = 0; i < VANISH_JET_FIRST; i++) {
        Jet_Stop(work->jet[i]);
        work->jet[i] = NULL;
    }
    Swarm_SetRest(work->swarm[0], desc->swarmRestA);
    Swarm_SetRest(work->swarm[1], desc->swarmRestB);
    for (i = 0; i < VANISH_SWARM_FIRST; i++) {
        Swarm_Stop(work->swarm[i]);
        work->swarm[i] = NULL;
    }
    PicRef_SetRest(&work->pic[0], desc->picRest);
    ArcFx_Stop(work->arc);
    work->arc = NULL;
}

/* The parts follow the fighter; the second half begins. */
void VanishFx_UpdateParts(EftTask *task) {
    VuVec pos;
    VanishWork *work = task->work;
    VanishSet *set = &gVanish->set;
    VanishDesc *desc = set->desc;
    VanishParam *param = &work->param;
    VanishFiles *files;
    s32 i;

    if (BtlScene_IsSideStopped(param->side)) {
        return;
    }
    files = &set->files[work->look];
    work->scale = Side_GetHeight(param->side) / VANISH_HEIGHT;
    Side_GetNodePos(param->side, work->center, 3);
    Side_GetNodePos(param->side, work->foot, 0);
    for (i = 0; i < VANISH_JET_NUM; i++) {
        Vec4_Copy(pos, work->center);
        pos[1] += desc->jetY[i] * work->scale;
        Jet_SetPos(work->jet[i], pos);
    }
    for (i = 0; i < VANISH_SWARM_FIRST; i++) {
        Vec4_Copy(pos, work->foot);
        pos[1] += desc->swarmY[i] * work->scale;
        Swarm_SetPos(work->swarm[i], pos);
    }
    Vec4_Copy(pos, work->center);
    pos[1] += desc->picY * work->scale;
    PicRef_SetPos(&work->pic[0], pos);
    Vec4_Copy(pos, work->center);
    pos[1] += desc->arcY * work->scale;
    ArcFx_SetPos(work->arc, pos);
    if (work->flags & VANISH_SECOND) {
        Side_GetNodePos(work->param.side, work->center, 3);
        if (!(work->flags & VANISH_SECOND_DONE)) {
            {
                VanishJetParam p;

                p = (VanishJetParam){ &files->jetDesc[1], &files->jetColor[1], &files->jetTex, { 0.0f }, { { 0.0f } },
                                      work->scale, desc->jetTime, param->side };
                Vec4_Set(p.dir.f, 0.0f, 1.0f, 0.0f, 1.0f);
                Vec4_Copy(p.pos, work->center);
                p.pos[1] += desc->jetY[1] * work->scale;
                work->jet[1] = Jet_Create(&p);
                Jet_SetKind(work->jet[1], VANISH_STOP_KIND);
            }
            {
                VanishSwarmParam p;
                s32 idx = 3;

                p = (VanishSwarmParam){ desc->swarmTimeA, work->scale, { 0.0f }, { 0.0f }, idx, &files->swarmTex,
                                        &files->swarmDesc[idx], &files->swarmColor[idx], param->side };
                Vec4_Copy(p.pos, work->center);
                p.pos[1] += desc->swarmY[3] * work->scale;
                Vec4_Set(p.dir, 0.0f, -1.0f, 0.0f, 1.0f);
                work->swarm[idx] = Swarm_Create(&p);
                Swarm_SetKind(work->swarm[idx], VANISH_STOP_KIND);
            }
            {
                VanishSwarmParam p;
                s32 idx = 4;

                p = (VanishSwarmParam){ desc->swarmTimeB, work->scale, { 0.0f }, { 0.0f }, idx, &files->swarmTex,
                                        &files->swarmDesc[idx], &files->swarmColor[idx], param->side };
                Vec4_Copy(p.pos, work->center);
                p.pos[1] += desc->swarmYLast * work->scale;
                Vec4_Set(p.dir, 0.0f, -1.0f, 0.0f, 1.0f);
                work->swarm[idx] = Swarm_Create(&p);
                Swarm_SetKind(work->swarm[idx], VANISH_STOP_KIND);
            }
            {
                VuVec picPos;
                f32 scale = desc->picScaleB * work->scale;

                Vec4_Copy(picPos, work->center);
                picPos[1] += desc->picYB * work->scale;
                PicRef_Create(&work->pic[1], files->picAnim[1], NULL, 0, 0, scale, picPos, &files->picTex[1].tex,
                              param->side);
                PicRef_SetStopKind(&work->pic[1], VANISH_STOP_KIND);
            }
            VanishFx_StopParts(task);
        }
        work->flags |= VANISH_SECOND_DONE;
    }
    for (i = 0; i < VANISH_PIC_NUM; i++) {
        PicRef_Update(&work->pic[i]);
    }
}

void VanishSet_ClearSent(void) {
    VanishFiles *files = &gVanish->set.files[0];

    files->jetTex.isSent = 0;
    files->swarmTex.isSent = 0;
    files->arcTex.isSent = 0;
}

void VanishSet_Load(void) {
    VanishSet *set = &gVanish->set;
    VanishFiles *files = &set->files[0];
    s32 i;

    set->desc = (VanishDesc *)BtlScene_GetCommonEntry(0x5C);
    files->jetFile = BtlScene_GetCommonEntry(0x3E);
    TexSet_Read8(&files->jetTex, files->jetFile);
    files->jetDesc = (VanishJetDesc *)BtlScene_GetCommonEntry(0x58);
    files->jetColor = (VanishJetColor *)BtlScene_GetCommonEntry(0x59);
    files->swarmFile = BtlScene_GetCommonEntry(0x55);
    TexSet_Read16(&files->swarmTex, files->swarmFile);
    files->swarmDesc = (VanishSwarmDesc *)BtlScene_GetCommonEntry(0x56);
    files->swarmColor = (VanishSwarmColor *)BtlScene_GetCommonEntry(0x57);
    i = 0;
    files->picTex[i].file = BtlScene_GetCommonEntry(0x4E);
    TexSet_Read(&files->picTex[i].tex, files->picTex[i].file);
    files->picAnim[i] = BtlScene_GetCommonEntry(0x5A);
    i = 1;
    files->picTex[i].file = BtlScene_GetCommonEntry(0x50);
    TexSet_Read(&files->picTex[i].tex, files->picTex[i].file);
    files->picAnim[i] = BtlScene_GetCommonEntry(0x5B);
    files->arcFile = BtlScene_GetCommonEntry(0x38);
    TexSet_Read16(&files->arcTex, files->arcFile);
    files->arcDesc = BtlScene_GetCommonEntry(0x53);
    files->arcColor = BtlScene_GetCommonEntry(0x54);
}
