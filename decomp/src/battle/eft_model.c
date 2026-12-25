#include "common.h"
#include "battle/battle_scene.h"
#include "battle/eft_task.h"
#include "battle/emitter.h"
#include "gfx/poly.h"
#include "sys/file.h"
#include "sys/lib.h"
#include "sys/math3d.h"
#include "sys/vu0.h"

/* The settings of an effect's model, see include/gfx/eft_model.h. */

#define MODEL_FLAG_1 0x1
#define MODEL_FLAG_2 0x2
#define MODEL_FLAG_4 0x4
#define MODEL_FLAG_8 0x8 /* drawn by the other two functions */

typedef struct {
    u8 unk0[8];
    s32 ofsA;
    s32 ofsB;
    u8 data[1]; /* 0x10 */
} EftModelFile;

typedef struct {
    VuMtx mtx;
    u8 r; /* 0x40 */
    u8 g;
    u8 b;
    u8 a;
    s32 unk44;
    TexSet *tex;
    s32 unk4C;
    VuVec scroll; /* 0x50 */
    f32 range; /* 0x60 */
    s32 unk64;
    s32 flags;
    s32 unk6C;
    EftModelFile *file; /* 0x70 */
    void *data;
    void *dataA;
    void *dataB;
} EftModel; /* 0x80 */

void func_001EC4C0(EftModel *model);
void func_001EC818(EftModel *model, u8 arg1);
void func_001ECB18(EftModel *model);
void func_001ECF40(EftModel *model, u8 arg1);

void func_001EC288(EftModel *model, void *arg) {
    EftModelFile *file = arg;

    memset(model, 0, sizeof(EftModel));
    model->file = file;
    model->data = file->data;
    model->dataA = (u8 *)file + file->ofsA;
    model->dataB = (u8 *)file + file->ofsB;
    model->r = 0x80;
    model->g = 0x80;
    model->b = 0x80;
    model->a = 0x80;
    model->range = 1.0f;
    sceVu0UnitMatrix(model->mtx);
}

void func_001EC308(EftModel *model, TexSet *tex) {
    model->tex = tex;
}

void func_001EC310(EftModel *model, VuMtx mtx) {
    sceVu0CopyMatrix(model->mtx, mtx);
}

void func_001EC328(EftModel *model, EftModel *from) {
    *model = *from;
}

void func_001EC368(EftModel *model, s32 value) {
    model->unk44 = value;
}

void func_001EC370(EftModel *model, s32 value) {
    model->unk64 = value;
}

void func_001EC378(EftModel *model, u8 isOn) {
    model->flags &= ~MODEL_FLAG_8;
    if (isOn) {
        model->flags |= MODEL_FLAG_8;
    }
}

void func_001EC3A0(EftModel *model, u8 isOn) {
    model->flags &= ~MODEL_FLAG_1;
    if (isOn) {
        model->flags |= MODEL_FLAG_1;
    }
}

void func_001EC3C8(EftModel *model, u8 isOn) {
    model->flags &= ~MODEL_FLAG_2;
    if (isOn) {
        model->flags |= MODEL_FLAG_2;
    }
}

void func_001EC3F0(EftModel *model, u8 isOn) {
    model->flags &= ~MODEL_FLAG_4;
    if (isOn) {
        model->flags |= MODEL_FLAG_4;
    }
}

void func_001EC418(EftModel *model, s32 value) {
    model->unk6C = value;
}

void func_001EC420(EftModel *model, f32 s, f32 t) {
    model->scroll[0] = s;
    model->scroll[1] = t;
    model->scroll[2] = 1.0f;
    model->scroll[3] = 0.0f;
}

void func_001EC440(EftModel *model, f32 range) {
    model->range = range;
}

void func_001EC448(EftModel *model, u8 r, u8 g, u8 b, u8 a) {
    model->r = r;
    model->g = g;
    model->b = b;
    model->a = a;
}

void func_001EC460(EftModel *model) {
    if (model->flags & MODEL_FLAG_8) {
        func_001EC4C0(model);
    } else {
        func_001ECB18(model);
    }
}

void func_001EC488(EftModel *model, u8 arg1) {
    if (model->flags & MODEL_FLAG_8) {
        func_001EC818(model, arg1);
    } else {
        func_001ECF40(model, arg1);
    }
}
