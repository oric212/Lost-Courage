#include "common.h"
#include "gfx/poly.h"
#include "gfx/tex_set.h"
#include "sys/gs.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/* Objects of the effects with a full model: they take a free place among the scene's characters. */

#define OBJ_IS_SHOWN 0x2
#define OBJ_FLAG_10 0x10

typedef struct {
    u8 unk0[0x24];
    void *file;
    u8 unk28[8];
} ObjDesc; /* 0x30 */

typedef struct {
    u8 unk0[0x9A0];
    VuVec pos;
    VuVec angles; /* 0x9B0 */
    u8 unk9C0[0x40];
    VuMtx mtx; /* 0xA00 */
    VuMtx inverse;
    u8 unkA80[0x6C];
    u8 needsMtx; /* 0xAEC */
    s32 flags; /* 0xAF0 */
    u8 unkAF4[0xA2C];
} Obj; /* 0x1520 */

typedef struct {
    s32 unk0[2];
    Obj *obj;
} ObjScene;

extern ObjScene *gCharaModels;

s32 SceneModel_FindFree(void); /* a free place, or -1 */
void CharaModel_Load(s32 idx, Obj *obj, ObjDesc *desc);
void CharaModel_Free(Obj *obj, s32 arg1);
void CharaPose_MakeMatrix(Obj *obj);
void SceneModel_SetMotionMode(u16 idx, s32 arg1);
void SceneModel_PlayB(u16 idx, s32 anim, s32 arg2);

void EftObj_SetFlag10(s32 idx, u8 isOn);

/* Gives the object's number. */
s32 EftObj_Create(ObjDesc *desc, void *file) {
    s32 idx;

    memset(desc, 0, sizeof(ObjDesc));
    desc->file = file;
    idx = SceneModel_FindFree();
    if (idx < 0) {
        return -1;
    }
    CharaModel_Load(idx, &gCharaModels->obj[idx], desc);
    SceneModel_SetMotionMode(idx, 0);
    EftObj_SetFlag10(idx, 0);
    return idx;
}

void EftObj_Delete(s32 idx) {
    CharaModel_Free(&gCharaModels->obj[idx], 0);
}

void EftObj_Show(s32 idx, u8 isShown) {
    Obj *obj = &gCharaModels->obj[idx];

    if (isShown) {
        obj->flags |= OBJ_IS_SHOWN;
    } else {
        obj->flags &= ~OBJ_IS_SHOWN;
    }
}

void EftObj_SetFlag10(s32 idx, u8 isOn) {
    Obj *obj = &gCharaModels->obj[idx];

    if (isOn) {
        obj->flags |= OBJ_FLAG_10;
    } else {
        obj->flags &= ~OBJ_FLAG_10;
    }
}

void EftObj_SetAnim(s32 idx, s32 anim, s32 arg2) {
    SceneModel_SetMotionMode(idx, 0);
    SceneModel_PlayB(idx, anim, arg2);
}

void EftObj_SetPos(s32 idx, f32 *pos) {
    sceVu0CopyVector(gCharaModels->obj[idx].pos, pos);
}

void EftObj_Update(s32 idx) {
    CharaPose_MakeMatrix(&gCharaModels->obj[idx]);
}

void EftObj_SetAngles(s32 idx, f32 *angles) {
    sceVu0CopyVector(gCharaModels->obj[idx].angles, angles);
}

/* Places it by a matrix instead of its position and angles. */
void EftObj_SetMtx(s32 idx, VuMtx mtx) {
    Obj *obj = &gCharaModels->obj[idx];

    Mtx_Copy(obj->mtx, mtx);
    Mtx_InverseRT(obj->inverse, obj->mtx);
    obj->needsMtx = 0;
}
