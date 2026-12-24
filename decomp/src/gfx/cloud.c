#include "common.h"
#include "battle/battle_work.h"
#include "battle/eft_root.h"
#include "gfx/cloud.h"
#include "gfx/poly.h"
#include "gfx/tex_set.h"
#include "sys/lib.h"
#include "sys/math3d.h"
#include "sys/vu0.h"

/*
 * A model of the stage that goes along with the camera while its texture drifts in one direction (guess: the clouds).
 * It comes from parts 6 and 7 of the stage's file.
 */

#define RAND_FLOAT() ((f32)rand() / 2147483647.0f)

#define TEX_BLOCK 0x2A20
#define TEX_CLUT_BLOCK 0x2A00

typedef struct {
    u8 unk0[0x80];
} CloudModel;

typedef struct {
    s32 unk0[2];
    TexSet tex;
    CloudModel model; /* 0x210 */
    f32 dir[2];       /* 0x290 */
    f32 s;            /* 0x298: how far the texture has moved */
    f32 t;
    f32 speed; /* 0x2A0 */
    f32 range; /* 0x2A4 */
    f32 unk2A8;
    f32 angle; /* 0x2AC: degrees; below 0: any */
    u8 isUsed; /* 0x2B0 */
    u8 unk2B1[0xF];
} CloudWork; /* 0x2C0 */

typedef struct {
    VuMtx mtx;
    u8 unk40[0x1B0];
    VuVec pos;
} CloudCamera;

void *func_001EBEB8(s32 heap, s32 size);
void func_001EBF50(s32 heap, void *ptr);
s32 func_001EBFD8(void);
void func_001EC288(CloudModel *model, void *file);
void func_001EC308(CloudModel *model, TexSet *tex);
void func_001EC310(CloudModel *model, VuMtx mtx);
void func_001EC378(CloudModel *model, u8 isOn);
void func_001EC3A0(CloudModel *model, u8 isOn);
void func_001EC420(CloudModel *model, f32 s, f32 t);
void func_001EC440(CloudModel *model, f32 range);
void func_001EC488(CloudModel *model, u8 arg1);
s32 func_00276D00(void);
u64 *func_0028B1A8(void);
void func_0028B1C0(u64 *end);

extern CloudCamera *D_00387A34;

EftClass gCloudClass = { Cloud_Update, Cloud_Init, Cloud_Term, NULL, Cloud_Reset, Cloud_Stub };
CloudWork *gCloud = NULL;

void Cloud_SendTextures(s32 hasAlpha, s32 func);
void Cloud_Load(void);

void Cloud_Init(EftTask *task, void *param) {
    gCloud = func_001EBEB8(func_001EBFD8(), sizeof(CloudWork));
    memset(gCloud, 0, sizeof(CloudWork));
    Cloud_Load();
}

void Cloud_Term(EftTask *task) {
    func_001EBF50(func_001EBFD8(), gCloud);
    gCloud = NULL;
}

void Cloud_Update(EftTask *task) {
    if (gBattle->flags & BATTLE_FLAG_100) {
        return;
    }
    if (gBattle->flags & 0x2000) {
        return;
    }
    if (gCloud->isUsed) {
        gCloud->s += gCloud->dir[0] * gCloud->speed;
        gCloud->t += gCloud->dir[1] * gCloud->speed;
        if (gCloud->s > gCloud->range) {
            gCloud->s -= gCloud->range;
        } else if (gCloud->s < -gCloud->range) {
            gCloud->s += gCloud->range;
        }
        if (gCloud->t > gCloud->range) {
            gCloud->t -= gCloud->range;
        } else if (gCloud->t < -gCloud->range) {
            gCloud->t += gCloud->range;
        }
    }
}

void Cloud_Reset(EftTask *task) {
    Cloud_Load();
}

void Cloud_Stub(EftTask *task) {
}

void Cloud_Draw(void) {
    VuMtx mtx;
    u64 *packet;

    if (gCloud == NULL || (gBattle->flags & 0x2000)) {
        return;
    }
    ViewClip_Init();
    if (!gCloud->isUsed) {
        return;
    }
    if (!StageEft_IsVisible()) {
        return;
    }
    Cloud_SendTextures(1, 0);
    packet = func_0028B1A8();
    packet[0] = 0x1000000000008003;
    packet[1] = 0xE;
    packet += 2;
    packet[0] = 0x44;
    packet[1] = 0x42;
    packet += 2;
    packet[0] = 0x50000;
    packet[1] = 0x47;
    packet += 2;
    packet[0] = 0;
    packet[1] = 8;
    packet += 2;
    func_0028B1C0(packet);
    sceVu0UnitMatrix(mtx);
    if (func_00276D00()) {
        mtx[3][0] = D_00387A34->pos[0];
        mtx[3][1] = 0.0f;
        mtx[3][2] = D_00387A34->pos[2];
    } else {
        mtx[3][0] = 0.0f;
        mtx[3][1] = 0.0f;
        mtx[3][2] = 0.0f;
    }
    func_001EC3A0(&gCloud->model, 1);
    func_001EC440(&gCloud->model, gCloud->range);
    func_001EC420(&gCloud->model, gCloud->s, gCloud->t);
    func_001EC310(&gCloud->model, mtx);
    func_001EC488(&gCloud->model, 1);
}

/* Puts the pictures one behind the other and writes their places into the registers. */
void Cloud_SendTextures(s32 hasAlpha, s32 func) {
    TexSet *set = &gCloud->tex;
    s32 block = TEX_BLOCK;
    s32 clut = TEX_CLUT_BLOCK;
    s32 i;

    for (i = 0; i < set->num; i++) {
        set->entry[i].tex0 = (set->entry[i].tex0 & 0xFFF80003FFFFC000) | (u64)(u32)block | ((u64)hasAlpha << 34) | ((u64)func << 35) | ((u64)clut << 37);
        func_002868A8(set->entry[i].image, block, clut);
        block += set->entry[i].image->blocks;
        clut += set->entry[i].image->clutBlocks;
    }
}

void Cloud_Load(void) {
    VuVec dir;
    s32 value;
    f32 degrees;
    f32 angle;
    u8 *data;
    void *tex;
    u32 *file;

    if (gBattle->flags & 0x4000000000000000) {
        file = (u32 *)((u8 *)gBattle->unk4 + 0x40);
    } else {
        file = gBattle->unk4;
    }
    if (file[7] == file[6] || file[8] == file[7]) {
        gCloud->isUsed = 0;
        return;
    }
    data = (u8 *)(file + (file[7] >> 2));
    tex = file + (file[6] >> 2);
    gCloud->isUsed = 1;
    memcpy(&value, data, 4);
    data += 4;
    gCloud->range = value;
    memcpy(&value, data, 4);
    data += 4;
    gCloud->unk2A8 = value;
    memcpy(&value, data, 4);
    data += 4;
    gCloud->speed = value * 0.00001f * gCloud->range;
    memcpy(&value, data, 4);
    data += 4;
    gCloud->angle = value;
    degrees = gCloud->angle < 0.0f ? RAND_FLOAT() * 360.0f : gCloud->angle;
    angle = Mathf_WrapAngle(degrees / 180.0f * 3.1415926f);
    dir[0] = cosf(angle);
    dir[1] = 0.0f;
    dir[2] = sinf(angle);
    dir[3] = 1.0f;
    gCloud->dir[0] = dir[0];
    gCloud->dir[1] = dir[2];
    func_001F3DC8(&gCloud->tex, tex);
    func_001EC288(&gCloud->model, data);
    func_001EC308(&gCloud->model, &gCloud->tex);
    func_001EC378(&gCloud->model, 1);
}
