#include "common.h"
#include "battle/battle_scene.h"
#include "battle/battle_work.h"
#include "battle/eft_root.h"
#include "gfx/poly.h"
#include "gfx/spray.h"
#include "gfx/tex_set.h"
#include "sys/lib.h"
#include "sys/math3d.h"
#include "sys/vu0.h"

/* Drops that fly up from a place and fall: at the foot of the columns from the ground, and where the stage has them. */

#define DROP_NUM 32
#define PI 3.1415927f
#define PI_2 6.2831852f
#define SCREEN_MAX 0xFFEF

#define SPRAY_IS_PAUSED 0x1
#define SPRAY_IS_STOPPED 0x2
#define SPRAY_IS_MOVED 0x4 /* once in this picture; set after the first one */

typedef struct {
    EftGroup *group;
    s32 unk4;
    TexSet tex;
} SpraySet; /* 0x210 */

typedef struct {
    VuVec pos;
    VuVec dir;
    VuVec color;
    VuVec move; /* 0x30 */
    f32 speed;  /* 0x40 */
    f32 gravity;
    f32 size;
    f32 angle;
    s32 life; /* 0x50 */
} Drop; /* 0x60 */

typedef struct {
    SprayParam param;
    TexSet *tex; /* 0x60 */
    Drop drop[DROP_NUM]; /* 0x70 */
    s32 flags; /* 0xC70 */
    s32 num;
} Spray; /* 0xC80 */

typedef struct {
    u8 isUsed;
    u8 num;
    u8 unk2[0x1E];
} StageEffect; /* 0x20 */

typedef struct {
    f32 pos[3];
    f32 speed;
    f32 gravity; /* 0x10 */
    f32 size;
    u16 life;
    u8 color[4]; /* 0x1A */
    u8 unk1E[0x12];
} StageSpray; /* 0x30 */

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
    struct {
        f32 s;
        f32 t;
        u64 x : 16;
        u64 y : 16;
        u64 z : 24;
        u64 f : 8;
    } vtx[4]; /* 0x38 */
    u64 unused;
} PacketSprite; /* 0x80 */

typedef struct {
    u8 unk0[0x100];
    VuMtx mtx;
    u8 unk140[0xB0];
    VuVec pos;
} SprayCamera;

void *EftHeap_Alloc(s32 heap, s32 size);
void EftHeap_Free(s32 heap, void *ptr);
s32 EftHeap_GetCur(void);
StageEffect *func_002768D8(s32 kind);
StageSpray *func_00276A28(void);

extern SprayCamera *D_00387A34;

void Spray_LoadTexture(EftTask *task);
void Spray_Init(EftTask *parent, void *param);
void Spray_Term(EftTask *task);
void Spray_TaskUpdate(EftTask *task);
void Spray_TaskInit(EftTask *task, void *param);
void Spray_TaskTerm(EftTask *task);
void Spray_TaskStub(EftTask *task);
void Spray_TaskDraw(EftTask *task);
Drop *Spray_FindFree(Drop *drop);
void Spray_AddDrop(Spray *spray);
void Spray_MoveDrops(Spray *spray);
void Spray_DrawDrops(Spray *spray, u64 tex0);
void Spray_DrawSprite(f32 *color, f32 *pos, f32 width, f32 height, f32 left, f32 top, f32 right, f32 bottom, f32 size,
                      f32 angle, s32 layer, u64 tex0);

EftClass gSpraySetClass = { Spray_LoadTexture, Spray_Init, Spray_Term };
EftClass gSprayClass = { Spray_TaskUpdate, Spray_TaskInit, Spray_TaskTerm, NULL, Spray_TaskStub, Spray_TaskDraw };
SpraySet *gSpray = NULL;

EftTask *Spray_Create(SprayParam *param) {
    return func_001F3398(gSpray->group, &gSprayClass, param);
}

void Spray_Stop(EftTask *task) {
    if (task != NULL && task->cls->update == Spray_TaskUpdate && !(u8)(task->flags & 1)) {
        ((Spray *)task->work)->flags |= SPRAY_IS_STOPPED;
    }
}

void Spray_SetPaused(EftTask *task, u8 isPaused) {
    if (task != NULL && task->cls->update == Spray_TaskUpdate && !(u8)(task->flags & 1)) {
        Spray *spray = task->work;

        if (isPaused) {
            spray->flags |= SPRAY_IS_PAUSED;
        } else {
            spray->flags &= ~SPRAY_IS_PAUSED;
        }
    }
}

void *Spray_GetWork(EftTask *task) {
    if (task == NULL) {
        return NULL;
    }
    if (task->cls->update != Spray_TaskUpdate) {
        return NULL;
    }
    if ((u8)(task->flags & 1)) {
        return NULL;
    }
    return task->work;
}

void Spray_SetPos(EftTask *task, f32 *pos) {
    if (task != NULL && task->cls->update == Spray_TaskUpdate && !(u8)(task->flags & 1)) {
        Vec4_Copy(((Spray *)task->work)->param.pos.f, pos);
    }
}

void Spray_Init(EftTask *parent, void *param) {
    SprayParam spray;
    u32 *file = gBattle->unk4;
    StageEffect *effect;
    StageSpray *stage;
    StageSpray *src;
    s32 i;

    gSpray = EftHeap_Alloc(EftHeap_GetCur(), sizeof(SpraySet));
    memset(gSpray, 0, sizeof(SpraySet));
    gSpray->group = func_001F3048(parent, 11, sizeof(Spray));
    if (gBattle->flags & 0x4000000000000000) {
        file = (u32 *)((u8 *)gBattle->unk4 + 0x40);
    }
    func_001F3DC8(&gSpray->tex, file + (file[0x12] >> 2));
    effect = func_002768D8(12);
    if (effect == NULL) {
        return;
    }
    stage = func_00276A28();
    for (i = 0; i < effect->num; i++) {
        src = &stage[i];
        memset(&spray, 0, sizeof(spray));
        spray.pos.f[0] = src->pos[0];
        spray.pos.f[1] = src->pos[1];
        spray.pos.f[2] = src->pos[2];
        spray.pos.f[3] = 1.0f;
        spray.dir.f[0] = 0.0f;
        spray.dir.f[1] = -1.0f;
        spray.dir.f[2] = 0.0f;
        spray.dir.f[3] = 1.0f;
        spray.color.f[0] = src->color[0];
        spray.color.f[1] = src->color[1];
        spray.color.f[2] = src->color[2];
        spray.color.f[3] = src->color[3];
        spray.speed = src->speed;
        spray.gravity = src->gravity;
        spray.size = src->size;
        spray.life = src->life;
        spray.posRange = 1.0f;
        spray.dirRange = 0.3f;
        spray.speedRange = 1.0f;
        spray.sizeRange = 0.5f;
        spray.lifeRange = 5;
        Spray_Create(&spray);
    }
}

void Spray_Term(EftTask *task) {
    EftHeap_Free(EftHeap_GetCur(), gSpray);
    gSpray = NULL;
}

void Spray_LoadTexture(EftTask *task) {
    if (gSpray->group->first != NULL) {
        gSpray->tex.entry[3].tex0 = func_001F3830(&gSpray->tex.entry[3], 1, 0);
    }
}

void Spray_TaskInit(EftTask *task, void *param) {
    Spray *spray = task->work;

    memset(spray, 0, sizeof(Spray));
    spray->param = *(SprayParam *)param;
    spray->tex = &gSpray->tex;
}

void Spray_TaskTerm(EftTask *task) {
}

void Spray_TaskStub(EftTask *task) {
}

void Spray_TaskUpdate(EftTask *task) {
    Spray *spray = task->work;
    s32 flags = spray->flags;
    s32 isMoved = flags & SPRAY_IS_MOVED;

    flags &= SPRAY_IS_PAUSED | SPRAY_IS_STOPPED;
    if (!flags && isMoved) {
        Spray_AddDrop(spray);
    }
    if ((spray->flags & SPRAY_IS_STOPPED) && spray->num <= 0) {
        func_001F3638(task);
        return;
    }
    Spray_MoveDrops(spray);
    spray->flags |= SPRAY_IS_MOVED;
}

void Spray_TaskDraw(EftTask *task) {
    Spray *spray = task->work;

    if (StageEft_IsVisible()) {
        Vu0Cur_Push();
        Vu0Cur_LoadMtx(D_00387A34->mtx);
        Spray_DrawDrops(spray, spray->tex->entry[3].tex0);
        Vu0Cur_Pop();
    }
}

Drop *Spray_FindFree(Drop *drop) {
    s32 i;

    for (i = 0; i < DROP_NUM; i++, drop++) {
        if (drop->life == 0) {
            return drop;
        }
    }
    return NULL;
}

void Spray_AddDrop(Spray *spray) {
    VuMtx view;
    VuVec dir;
    VuVec side;
    Drop *drop = Spray_FindFree(spray->drop);
    VuVec up = { 0.0f, -1.0f, 0.0f, 1.0f };

    if (drop == NULL) {
        return;
    }
    Mtx_InverseRT(view, *(VuMtx *)D_00387A34);
    Vec4_Sub(dir, view[3], spray->param.pos.f);
    Vec3_Normalize(dir, dir);
    Vec3_Cross(side, up, dir);
    Vec4_Copy(drop->pos, spray->param.pos.f);
    drop->pos[0] += side[0] * Rand_FloatRange(-spray->param.posRange, spray->param.posRange);
    drop->pos[2] += side[2] * Rand_FloatRange(-spray->param.posRange, spray->param.posRange);
    drop->pos[3] = 1.0f;
    dir[0] *= Rand_FloatRange(-spray->param.dirRange, spray->param.dirRange);
    dir[2] *= Rand_FloatRange(-spray->param.dirRange, spray->param.dirRange);
    Vec4_Set(drop->dir, dir[0], -1.0f, dir[2], 1.0f);
    Vec3_Normalize(drop->dir, drop->dir);
    Vec4_Copy(drop->color, spray->param.color.f);
    drop->gravity = spray->param.gravity;
    drop->speed = spray->param.speed + Rand_FloatRange(-spray->param.speedRange, spray->param.speedRange);
    drop->size = spray->param.size + Rand_FloatRange(-spray->param.sizeRange, spray->param.sizeRange);
    drop->life = spray->param.life + Rand_FloatRange(-spray->param.lifeRange, spray->param.lifeRange);
    drop->angle = Rand_FloatRange(0.0f, PI_2);
    Vec3_Scale(drop->move, drop->dir, drop->speed);
    spray->num++;
}

void Spray_MoveDrops(Spray *spray) {
    Drop *drop = spray->drop;
    s32 i;

    if (BtlScene_IsTimeStopped()) {
        return;
    }
    for (i = 0; i < DROP_NUM; i++, drop++) {
        if (drop->life != 0) {
            Vec3_Add(drop->pos, drop->pos, drop->move);
            drop->move[1] += drop->gravity;
            drop->life--;
            if (drop->life < 0) {
                drop->life = 0;
                spray->num--;
            }
        }
    }
}

void Spray_DrawDrops(Spray *spray, u64 tex0) {
    Drop *drop = spray->drop;
    s32 i;

    for (i = 0; i < DROP_NUM; i++, drop++) {
        if (drop->life != 0) {
            Spray_DrawSprite(drop->color, drop->pos, 32.0f, 32.0f, 0.0f, 0.0f, 1.0f, 1.0f, drop->size, drop->angle, 1,
                             tex0);
        }
    }
}

static __inline__ u8 Pos_IsOffScreen(s32 x, s32 y, s32 z) {
    if (z <= 0) {
        return 1;
    }
    if (x > SCREEN_MAX) {
        return 1;
    }
    if (x <= 0) {
        return 1;
    }
    if (y > SCREEN_MAX) {
        return 1;
    }
    if (y <= 0) {
        return 1;
    }
    return 0;
}

/* A picture that faces the camera, turned by `angle`. `size` 1.0 is a sixteenth of the width and height. */
typedef struct { f32 x, y, z, w; } FPos;
void Spray_DrawSprite(f32 *color, f32 *pos, f32 width, f32 height, f32 left, f32 top, f32 right, f32 bottom, f32 size,
                      f32 angle, s32 layer, u64 tex0) {
    IVec4 out[4];
    FPos corner[4];
    VuVec dir;
    VuMtx mtx;
    PacketSprite *packet;
    f32 bright = Stage_GetBrightness();
    f32 w;
    f32 h;
    s32 i;

    if (angle > PI) {
        angle -= PI_2;
    } else if (angle < -PI) {
        angle += PI_2;
    }
    w = width * size * 0.0625f;
    h = height * size * 0.0625f;
    Vec4_Sub(dir, D_00387A34->pos, pos);
    Vec3_Normalize(dir, dir);
    Mtx_MakeFromDirDown(mtx, dir, angle);
    Vec4_Set((f32 *)&corner[0], -w, -h, 0.0f, 1.0f);
    Vec4_Set((f32 *)&corner[1], w, -h, 0.0f, 1.0f);
    Vec4_Set((f32 *)&corner[2], -w, h, 0.0f, 1.0f);
    Vec4_Set((f32 *)&corner[3], w, h, 0.0f, 1.0f);
    for (i = 0; i < 4; i++) {
        Mtx_MulVec4((f32 *)&corner[i], mtx, (f32 *)&corner[i]);
        Vec3_Add((f32 *)&corner[i], (f32 *)&corner[i], pos);
        corner[i].w = 1.0f;
    }
    Vu0Cur_ProjectPoints(out[0], (VuVec *)corner, 4, 1);
    if (Pos_IsOffScreen(out[0][0], out[0][1], out[0][2]) || Pos_IsOffScreen(out[1][0], out[1][1], out[1][2]) || Pos_IsOffScreen(out[2][0], out[2][1], out[2][2]) || Pos_IsOffScreen(out[3][0], out[3][1], out[3][2])) {
        return;
    }
    packet = (PacketSprite *)gPacketCur;
    gPacketCur += sizeof(PacketSprite);
    packet->tex0 = tex0;
    packet->prim = 0x54;
    packet->tag = PACKET_TAG(7);
    packet->gifTag = PACKET_GIF_TRI;
    packet->gifRegs = 0xF42424242160;
    packet->r = color[0] * bright;
    packet->g = color[1] * bright;
    packet->b = color[2] * bright;
    packet->a = color[3];
    packet->q = 1.0f;
    packet->vtx[0].s = left;
    packet->vtx[0].t = top;
    packet->vtx[1].s = right;
    packet->vtx[1].t = top;
    packet->vtx[2].s = left;
    packet->vtx[2].t = bottom;
    packet->vtx[3].s = right;
    packet->vtx[3].t = bottom;
    packet->vtx[0].x = out[0][0];
    packet->vtx[0].y = out[0][1];
    packet->vtx[0].z = out[0][2];
    packet->vtx[0].f = 0xFF;
    packet->vtx[1].x = out[1][0];
    packet->vtx[1].y = out[1][1];
    packet->vtx[1].z = out[1][2];
    packet->vtx[1].f = 0xFF;
    packet->vtx[2].x = out[2][0];
    packet->vtx[2].y = out[2][1];
    packet->vtx[2].z = out[2][2];
    packet->vtx[2].f = 0xFF;
    packet->vtx[3].x = out[3][0];
    packet->vtx[3].y = out[3][1];
    packet->vtx[3].z = out[3][2];
    packet->vtx[3].f = 0xFF;
    Packet_Add(packet, out[0][2] >> 8, layer);
}
