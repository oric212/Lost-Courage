#include "common.h"
#include "battle/battle_scene.h"
#include "battle/battle_work.h"
#include "battle/eft_task.h"
#include "gfx/geyser.h"
#include "gfx/poly.h"
#include "gfx/tex_set.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/*
 * Columns that shoot up from the ground of a stage again and again (guess: geysers). Each one waits, stands for a
 * while, falls and pauses; a flat strip that faces the camera, with two further effects at its foot.
 */

#define STRIP_NUM 3
#define RAND_FLOAT() ((f32)rand() / 2147483647.0f)

typedef struct {
    EftGroup *group;
    s32 unk4;
    TexSet tex;
} GeyserSet; /* 0x210 */

enum {
    STATE_DELAY,
    STATE_START,
    STATE_RISE,
    STATE_STAY,
    STATE_FALL,
    STATE_PAUSE
};

typedef struct {
    GeyserParam param;
    GeyserParam cur;
    f32 fadeSpeed; /* 0xE0 */
    f32 scroll;    /* 0xE4: of the texture, 0 to 1 */
    TexSet *tex;
    EftTask *smoke; /* 0xEC: guess */
    EftTask *spray; /* 0xF0: guess */
    s32 delay;
} Geyser; /* 0x100 */

/* The stage's settings; the first table says how many there are. */
typedef struct {
    u8 isUsed;
    u8 num;
    u8 unk2[0x1E];
} StageEffect; /* 0x20 */

typedef struct {
    f32 pos[3];
    f32 width;
    f32 height; /* 0x10 */
    f32 scrollSpeed;
    u16 stayTime;
    u16 fadeTime;
    u16 pauseTime;
    u8 color[4]; /* 0x1E */
    u8 unk22[0xE];
} StageGeyser; /* 0x30 */

typedef struct {
    u8 unk0[0x1C];
    u8 colorA[4];
    u8 colorB[4];
} StageSmoke;

typedef struct {
    u8 unk0[0x1A];
    u8 color[4];
} StageSpray;

/* A vector as the effects' settings hold it. */
typedef union {
    f32 f[4];
    struct {
        f32 x;
        f32 y;
        f32 z;
        f32 w;
    } v;
} __attribute__((aligned(16))) EftVec;

typedef struct {
    EftVec pos;
    EftVec colorA;
    EftVec colorB;
    f32 unk30;
    f32 unk34;
    f32 unk38;
    f32 unk3C;
    s32 unk40;
    s32 unk44;
    s32 unk48;
} SmokeParam; /* 0x50 */

typedef struct {
    EftVec pos;
    EftVec unk10;
    EftVec color;
    f32 unk30;
    f32 unk34;
    f32 unk38;
    s32 unk3C;
    f32 unk40;
    f32 unk44;
    f32 unk48;
    f32 unk4C;
    s32 unk50;
} SprayParam; /* 0x60 */

typedef struct {
    u64 tag;
    u64 vif;
    u64 gifTag;
    u64 gifRegs;
    u64 prim;
    u64 tex0;
    PacketVtx vtx[4];
} PacketStrip; /* 0x90 */

typedef struct {
    u8 unk0[0x100];
    VuMtx mtx;
    u8 unk140[0xB0];
    VuVec pos;
} GeyserCamera;

s32 func_00132980(void);
f32 func_00132D00(void);
EftTask *func_0013A438(SprayParam *param);
void func_0013A460(EftTask *task);
void func_0013A4B0(EftTask *task, u8 isOn);
void *func_0013A518(EftTask *task);
void func_0013A558(EftTask *task, f32 *pos);
EftTask *func_001437A8(SmokeParam *param);
void func_001437D0(EftTask *task);
void *func_00143820(EftTask *task);
void func_00143868(EftTask *task, f32 *pos);
void *func_001EBEB8(s32 heap, s32 size);
void func_001EBF50(s32 heap, void *ptr);
s32 func_001EBFD8(void);
StageEffect *func_002768D8(s32 kind);
StageGeyser *func_002769B8(void);
StageSmoke *func_002769F0(void);
StageSpray *func_00276A28(void);

extern GeyserCamera *D_00387A34;

void Geyser_TaskUpdate(EftTask *task);
void Geyser_TaskInit(EftTask *task, void *param);
void Geyser_TaskTerm(EftTask *task);
void Geyser_TaskStub(EftTask *task);
void Geyser_TaskDraw(EftTask *task);
void Geyser_Start(EftTask *task, Geyser *geyser);
void Geyser_Draw(EftTask *task);
void Geyser_CreateSmoke(EftTask *task);
void Geyser_CreateSpray(EftTask *task);

EftClass gGeyserSetClass = { Geyser_LoadTexture, Geyser_Init, Geyser_Term };
EftClass gGeyserClass = { Geyser_TaskUpdate, Geyser_TaskInit, Geyser_TaskTerm, NULL, Geyser_TaskStub, Geyser_TaskDraw };
GeyserSet *gGeyser = NULL;

EftTask *Geyser_Create(GeyserParam *param) {
    return func_001F3398(gGeyser->group, &gGeyserClass, param);
}

void *Geyser_GetWork(EftTask *task) {
    if (task == NULL) {
        return NULL;
    }
    if (task->cls->update != Geyser_TaskUpdate) {
        return NULL;
    }
    if ((u8)(task->flags & 1)) {
        return NULL;
    }
    return task->work;
}

void Geyser_Free(EftTask *task) {
    if (task != NULL && task->cls->update == Geyser_TaskUpdate && !(u8)(task->flags & 1)) {
        func_001F3638(task);
    }
}

void Geyser_Init(EftTask *parent, void *param) {
    GeyserParam geyser;
    u32 *file = gBattle->unk4;
    StageEffect *effect;
    StageGeyser *stage;
    StageGeyser *src;
    s32 i;

    gGeyser = func_001EBEB8(func_001EBFD8(), sizeof(GeyserSet));
    memset(gGeyser, 0, sizeof(GeyserSet));
    gGeyser->group = func_001F3048(parent, 10, sizeof(Geyser));
    if (gBattle->flags & 0x4000000000000000) {
        file = (u32 *)((u8 *)gBattle->unk4 + 0x40);
    }
    func_001F3DC8(&gGeyser->tex, file + (file[0x12] >> 2));
    effect = func_002768D8(10);
    if (effect == NULL) {
        return;
    }
    stage = func_002769B8();
    for (i = 0; i < effect->num; i++) {
        src = &stage[i];
        memset(&geyser, 0, sizeof(geyser));
        Vec4_Set(geyser.color, src->color[0], src->color[1], src->color[2], src->color[3]);
        Vec4_Copy(geyser.topColor, geyser.color);
        geyser.width = src->width;
        geyser.height = src->height;
        geyser.unk48 = 1.0f;
        geyser.unk4C = 1.0f;
        geyser.fallSpeed = 2.0f;
        geyser.scrollSpeed = src->scrollSpeed;
        geyser.stayTime = src->stayTime;
        geyser.fadeTime = src->fadeTime;
        geyser.pauseTime = src->pauseTime;
        geyser.pos[0] = src->pos[0];
        geyser.pos[1] = src->pos[1];
        geyser.pos[2] = src->pos[2];
        geyser.pos[3] = 1.0f;
        Vec4_Copy(geyser.top, geyser.pos);
        geyser.top[1] = geyser.pos[1] + geyser.height;
        Geyser_Create(&geyser);
    }
}

void Geyser_Term(EftTask *task) {
    func_001EBF50(func_001EBFD8(), gGeyser);
    gGeyser = NULL;
}

void Geyser_LoadTexture(EftTask *task) {
    if (gGeyser->group->first != NULL) {
        gGeyser->tex.entry[1].tex0 = func_001F3830(&gGeyser->tex.entry[1], 1, 0);
    }
}

void Geyser_TaskInit(EftTask *task, void *param) {
    Geyser *geyser = task->work;

    memset(geyser, 0, sizeof(Geyser));
    geyser->param = *(GeyserParam *)param;
    geyser->cur = *(GeyserParam *)param;
    geyser->tex = &gGeyser->tex;
    geyser->delay = rand() % 180;
    Geyser_Start(task, geyser);
    Geyser_CreateSmoke(task);
    Geyser_CreateSpray(task);
}

void Geyser_TaskTerm(EftTask *task) {
    Geyser *geyser = task->work;

    if (geyser->spray != NULL) {
        func_0013A460(geyser->spray);
        geyser->spray = NULL;
    }
    if (geyser->smoke != NULL) {
        func_001437D0(geyser->smoke);
        geyser->smoke = NULL;
    }
}

void Geyser_TaskStub(EftTask *task) {
}

void Geyser_TaskUpdate(EftTask *task) {
    Geyser *geyser = task->work;

    if (BtlScene_IsTimeStopped()) {
        return;
    }
    switch (task->state) {
        case STATE_DELAY:
            geyser->delay--;
            if (geyser->delay <= 0) {
                task->state = STATE_START;
            }
            break;
        case STATE_START:
            Geyser_Start(task, geyser);
            task->state++;
            /* fallthrough */
        case STATE_RISE:
            geyser->cur.top[1] = geyser->cur.pos[1];
            task->state++;
            break;
        case STATE_STAY:
            geyser->cur.topColor[3] += geyser->fadeSpeed;
            if (geyser->cur.topColor[3] > geyser->param.color[3]) {
                geyser->cur.topColor[3] = geyser->param.color[3];
            }
            geyser->cur.stayTime--;
            if (geyser->cur.stayTime <= 0) {
                func_0013A4B0(geyser->spray, 1);
                geyser->cur.stayTime = 0;
                task->state++;
            }
            break;
        case STATE_FALL:
            geyser->cur.topColor[3] -= geyser->fadeSpeed;
            geyser->cur.top[1] += geyser->cur.fallSpeed;
            if (geyser->cur.topColor[3] <= 0.0f) {
                geyser->cur.topColor[3] = 0.0f;
                task->state++;
            }
            break;
        case STATE_PAUSE:
            geyser->cur.pauseTime--;
            if (geyser->cur.pauseTime <= 0) {
                geyser->cur.pauseTime = 0;
                task->state = STATE_START;
            }
            break;
    }
    geyser->scroll -= geyser->cur.scrollSpeed;
    if (geyser->scroll > 1.0f) {
        geyser->scroll -= 1.0f;
    }
    if (geyser->scroll < 0.0f) {
        geyser->scroll += 1.0f;
    }
}

void Geyser_TaskDraw(EftTask *task) {
    if (func_00132980()) {
        Vu0Cur_Push();
        Vu0Cur_LoadMtx(D_00387A34->mtx);
        Geyser_Draw(task);
        Vu0Cur_Pop();
    }
}

void Geyser_Start(EftTask *task, Geyser *geyser) {
    geyser->cur = geyser->param;
    Vec4_Copy(geyser->cur.topColor, geyser->cur.color);
    geyser->cur.topColor[3] = 0.0f;
    geyser->fadeSpeed = geyser->param.color[3] / geyser->cur.fadeTime;
    func_0013A4B0(geyser->spray, 0);
    func_0013A558(geyser->spray, geyser->param.pos);
    func_00143868(geyser->smoke, geyser->param.pos);
}

static __inline__ void Geyser_AddClampReg(s32 z, s32 layer) {
    PacketReg *packet = (PacketReg *)gPacketCur;

    gPacketCur += sizeof(PacketReg);
    packet->tag = PACKET_TAG(2);
    packet->gifTag = PACKET_GIF_REG;
    packet->gifRegs = 0xE;
    packet->value = 0;
    packet->reg = 8;
    Packet_Add(packet, z, layer);
}

#define SET_COLOR(i) \
    packet->vtx[i].r = color[i][0]; \
    packet->vtx[i].g = color[i][1]; \
    packet->vtx[i].b = color[i][2]; \
    packet->vtx[i].a = color[i][3]; \
    packet->vtx[i].q = st[i][2]
#define SET_ST(i) \
    packet->vtx[i].s = st[i][0]; \
    packet->vtx[i].t = st[i][1]
#define SET_POS(i) \
    packet->vtx[i].x = pos[i][0]; \
    packet->vtx[i].y = pos[i][1]; \
    packet->vtx[i].z = pos[i][2]; \
    packet->vtx[i].f = 0xFF

static __inline__ void Geyser_AddStrip(IVec4 *pos, VuVec *st, VuVec *color, u64 tex0, s32 z, u8 isBlended, s32 layer) {
    PacketStrip *packet = (PacketStrip *)gPacketCur;

    gPacketCur += sizeof(PacketStrip);
    packet->prim = ((u64)isBlended << 6) | 0x1C;
    packet->tag = PACKET_TAG(8);
    packet->gifTag = 0xE400000000008001;
    packet->gifRegs = 0x42142142142160;
    SET_COLOR(0);
    SET_COLOR(1);
    SET_COLOR(2);
    SET_COLOR(3);
    packet->tex0 = tex0;
    SET_ST(0);
    SET_ST(1);
    SET_ST(2);
    SET_ST(3);
    SET_POS(0);
    SET_POS(1);
    SET_POS(2);
    SET_POS(3);
    Packet_Add(packet, z, layer);
}

void Geyser_Draw(EftTask *task) {
    VuVec point[STRIP_NUM + 1];
    VuVec eye;
    VuVec toEye;
    VuVec color[4];
    VuVec side;
    VuVec last[2];
    IVec4 pos[4];
    VuVec quad[4];
    VuVec st[4];
    Geyser *geyser = task->work;
    f32 width = geyser->cur.width;
    f32 scroll = geyser->scroll;
    s32 isFirst = 1;
    f32 t1 = 1.0f / STRIP_NUM;
    f32 step = 1.0f / STRIP_NUM;
    f32 t0 = 0.0f;
    VuVec corner[4] = {
        { 0.0f, 0.0f, 1.0f, 1.0f },
        { 1.0f, 0.0f, 1.0f, 1.0f },
        { 0.0f, 1.0f, 1.0f, 1.0f },
        { 1.0f, 1.0f, 1.0f, 1.0f },
    };
    f32 bright = func_00132D00();
    u64 tex0;
    s32 z;
    s32 i;
    s32 j;
    f32 *cur;
    f32 *next;

    Vec4_Copy(eye, D_00387A34->pos);
    for (i = 0; i < 4; i++) {
        Vec4_Copy(st[i], corner[i]);
    }
    /* the address is put together by hand: otherwise the compiler steps a pointer through the points */
    for (i = 0; i < STRIP_NUM + 1; i++) {
        ((f32 *)((u32)point + (i << 4)))[0] = geyser->cur.top[0];
        ((f32 *)((u32)point + (i << 4)))[1] = geyser->cur.top[1] - geyser->cur.height * 0.25f * i;
        ((f32 *)((u32)point + (i << 4)))[2] = geyser->cur.top[2];
        ((f32 *)((u32)point + (i << 4)))[3] = 1.0f;
    }
    Vec3_Scale(color[0], geyser->cur.topColor, bright);
    Vec3_Scale(color[1], geyser->cur.topColor, bright);
    Vec3_Scale(color[2], geyser->cur.topColor, bright);
    Vec3_Scale(color[3], geyser->cur.topColor, bright);
    cur = point[0];
    for (j = 0; j < STRIP_NUM; j++, cur = next) {
        next = cur + 4;
        Vec4_Sub(side, next, cur);
        Vec4_Sub(toEye, cur, eye);
        Vec3_Cross(side, side, toEye);
        Vec3_Normalize(side, side);
        if (isFirst) {
            Vec3_ScaleAdd(quad[0], side, width, cur);
            Vec3_ScaleAdd(quad[1], side, -width, cur);
            isFirst = 0;
        } else {
            Vec4_Copy(quad[0], last[0]);
            Vec4_Copy(quad[1], last[1]);
        }
        Vec3_ScaleAdd(quad[2], side, width, next);
        Vec3_ScaleAdd(quad[3], side, -width, next);
        Vec4_Copy(last[0], quad[2]);
        Vec4_Copy(last[1], quad[3]);
        quad[0][3] = quad[1][3] = quad[2][3] = quad[3][3] = 1.0f;
        if (Vu0Cur_ProjectPoints(pos[0], quad, 4, 1)) {
            s32 layer = 0;
            u8 isBlended;

            z = (pos[0][2] + pos[1][2] + pos[2][2] + pos[3][2]) >> 10;
            st[0][1] = t0 + scroll;
            st[1][1] = t0 + scroll;
            st[2][1] = t1 + scroll;
            st[3][1] = t1 + scroll;
            if (j == STRIP_NUM - 1) {
                color[2][3] = 0.0f;
                color[3][3] = 0.0f;
            }
            isBlended = 1;
            tex0 = geyser->tex->entry[1].tex0;
            if (!(color[0][3] <= 0.0f && color[1][3] <= 0.0f && color[2][3] <= 0.0f)) {
                Geyser_AddClampReg(z, layer);
                Geyser_AddStrip(pos, st, color, tex0, z, isBlended, layer);
            }
            t0 += step;
            t1 += step;
            if (j >= STRIP_NUM - 1) {
                t1 = 1.0f;
            }
        }
    }
}

void *Geyser_GetSmokeWork(EftTask *task) {
    Geyser *geyser;

    if (task == NULL) {
        return NULL;
    }
    if (task->cls->update != Geyser_TaskUpdate) {
        return NULL;
    }
    if ((u8)(task->flags & 1)) {
        return NULL;
    }
    geyser = task->work;
    if (geyser->smoke == NULL) {
        return NULL;
    }
    return func_00143820(geyser->smoke);
}

void *Geyser_GetSprayWork(EftTask *task) {
    Geyser *geyser;

    if (task == NULL) {
        return NULL;
    }
    if (task->cls->update != Geyser_TaskUpdate) {
        return NULL;
    }
    if ((u8)(task->flags & 1)) {
        return NULL;
    }
    geyser = task->work;
    if (geyser->spray == NULL) {
        return NULL;
    }
    return func_0013A518(geyser->spray);
}

void Geyser_CreateSmoke(EftTask *task) {
    Geyser *geyser = task->work;
    f32 rnd = 0.0f;
    f32 *pos = geyser->cur.pos;
    SmokeParam param = {
        { { pos[0], pos[1], pos[2], 1.0f } },
        { { 32.0f, 32.0f, 32.0f, 0.0f } },
        { { 192.0f, 192.0f, 192.0f, 0.0f } },
        2.0f, 64.0f, 1.0f, 0.985f, 90, 30, 3,
    };
    StageSmoke *src;

    if (func_002768D8(11) == NULL) {
        return;
    }
    src = func_002769F0();
    param.colorA.f[0] = src->colorA[0];
    param.colorA.f[1] = src->colorA[1];
    param.colorA.f[2] = src->colorA[2];
    param.colorA.f[3] = src->colorA[3];
    param.colorB.f[0] = src->colorB[0];
    param.colorB.f[1] = src->colorB[1];
    param.colorB.f[2] = src->colorB[2];
    param.colorB.f[3] = src->colorB[3];
    rnd = RAND_FLOAT() * 5.0f - 2.5f;
    param.unk48 = rand() % 2 + 2;
    param.unk38 = geyser->cur.height / 150.0f + rnd;
    param.unk30 = geyser->cur.width / 10.0f * 2.0f;
    param.unk40 = geyser->cur.height / 150.0f + 90.0f;
    if (geyser->smoke == NULL) {
        geyser->smoke = func_001437A8(&param);
    }
}

void Geyser_CreateSpray(EftTask *task) {
    Geyser *geyser = task->work;
    f32 *pos = geyser->cur.pos;
    SprayParam param = {
        { { pos[0], pos[1], pos[2], 1.0f } },
        { { 0.0f, 0.0f, 0.0f, 1.0f } },
        { { 128.0f, 128.0f, 128.0f, 128.0f } },
        8.0f, 0.32666664f, 4.8f, 25, 15.0f, 0.5f, 2.0f, 0.5f, 5,
    };
    StageSpray *src;

    if (func_002768D8(12) == NULL) {
        return;
    }
    src = func_00276A28();
    param.color.f[0] = src->color[0];
    param.color.f[1] = src->color[1];
    param.color.f[2] = src->color[2];
    param.color.f[3] = src->color[3];
    param.unk30 = geyser->cur.height / 150.0f + 8.0f;
    param.unk38 = geyser->cur.width / 10.0f * 4.8f;
    param.unk3C = geyser->cur.height / 150.0f + 25.0f;
    if (geyser->spray == NULL) {
        geyser->spray = func_0013A438(&param);
        func_0013A4B0(geyser->spray, 1);
    }
}
