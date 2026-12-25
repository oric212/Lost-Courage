#include "common.h"
#include "battle/battle_work.h"
#include "battle/chara.h"
#include "battle/fighter.h"

/* The model that a fighter carries besides its own (guess), out of those of the scene. */

#define MODEL_FLAG_2 0x2
#define MODEL_FLAG_10 0x10
#define MOTION_NUM 433

typedef struct {
    u8 unk0[8];
    f32 end;
    u8 unkC[4];
    f32 time; /* 0x10 */
    f32 oldTime;
    f32 speed;
    u8 unk1C[0xC];
    u16 *unk28;
    u8 unk2C[0x14];
} ModelAnim; /* 0x40 */

/* A model as fighters use it, another view of Chara. */
typedef struct {
    u8 unk0[0x10];
    s32 unk10;
    u8 unk14[0x98C];
    VuVec pos; /* 0x9A0 */
    VuVec angles;
    u8 unk9C0[0x130];
    s32 flags; /* 0xAF0 */
    u8 unkAF4[0xDC];
    ModelAnim anim; /* 0xBD0 */
    u8 unkC10[0x910];
} FighterModel; /* 0x1520 */

typedef struct {
    Chara *chara;
    s32 charaNum;
    FighterModel *model;
    s32 modelNum;
} FighterModelWork;

extern FighterModelWork *gCharaModels;

void func_002070D8(Fighter *fighter, f32 *pos, f32 *angles);
void FighterFx_UpdateChara(FighterModel *model, Fighter *fighter);
void CharaModel_Free(FighterModel *model, s32 arg1);
void CharaMotion_SetLoaded(FighterModel *model, s32 motion);
void CharaPose_MakeMatrix(FighterModel *model);
void ModelLoad_Free(u8 arg0, u16 arg1);
void CharaFace_Set(FighterModel *model, s32 arg1, s32 arg2);

#define HAS_MODEL(fighter) ((fighter)->unk142C >= 0 && (fighter)->unk142C < gCharaModels->modelNum)
#define MODEL(fighter) (&gCharaModels->model[(fighter)->unk142C])

void func_00206E60(Fighter *fighter, s32 idx, s32 arg2) {
    if (fighter->unk142C < 0) {
        fighter->unk142C = idx;
        fighter->unk1424[1] = arg2;
        fighter->unk1430 = gCharaModels->model[idx].unk10;
        fighter->unk1434 = 1;
    }
}

void func_00206EA0(Fighter *fighter) {
    if (HAS_MODEL(fighter)) {
        CharaModel_Free(MODEL(fighter), 0);
        ModelLoad_Free(0, fighter->unk1424[1]);
        fighter->unk142C = -1;
        fighter->unk1424[1] = 0;
        fighter->unk1430 = 0;
        fighter->unk1434 = 0;
    }
}

void func_00206F18(Fighter *fighter) {
    if (HAS_MODEL(fighter)) {
        func_002070D8(fighter, fighter->chara->coord.pos, (f32 *)fighter->chara->coord.unk10);
        CharaPose_MakeMatrix(MODEL(fighter));
    }
}

void func_00206F90(Fighter *fighter) {
    if (HAS_MODEL(fighter)) {
        FighterFx_UpdateChara(MODEL(fighter), fighter);
    }
}

void func_00206FE0(Fighter *fighter, s32 motion) {
    if (HAS_MODEL(fighter)) {
        if (motion >= MOTION_NUM) {
            FighterModel *model = MODEL(fighter);

            CharaMotion_SetLoaded(model, motion);
            if (model->anim.unk28 == NULL || model->anim.unk28[1] == 0) {
                model->flags &= ~MODEL_FLAG_2;
            }
        }
    }
}

/* Moves its motion on; 1 at the end. */
s32 func_00207068(Fighter *fighter) {
    s32 isOver = 0;
    ModelAnim *anim;

    if (fighter->unk142C < 0) {
        return 0;
    }
    if (fighter->unk142C >= gCharaModels->modelNum) {
        return 1;
    }
    anim = &MODEL(fighter)->anim;
    anim->oldTime = anim->time;
    anim->time += anim->speed;
    if (anim->time >= anim->end) {
        anim->time = anim->end;
        isOver = 1;
    }
    return isOver;
}

void func_002070D8(Fighter *fighter, f32 *pos, f32 *angles) {
    if (HAS_MODEL(fighter)) {
        FighterModel *model = MODEL(fighter);

        sceVu0CopyVector(model->pos, pos);
        sceVu0CopyVector(model->angles, angles);
    }
}

void func_00207158(Fighter *fighter, u8 isOn) {
    if (HAS_MODEL(fighter)) {
        FighterModel *model = MODEL(fighter);

        if (isOn) {
            model->flags |= MODEL_FLAG_2;
        } else {
            model->flags &= ~MODEL_FLAG_2;
        }
    }
}

void func_002071B0(Fighter *fighter, u8 isOn) {
    if (HAS_MODEL(fighter)) {
        FighterModel *model = MODEL(fighter);

        if (isOn) {
            model->flags |= MODEL_FLAG_10;
        } else {
            model->flags &= ~MODEL_FLAG_10;
        }
    }
}

void func_00207208(Fighter *fighter, s32 arg1) {
    if (HAS_MODEL(fighter)) {
        CharaFace_Set(MODEL(fighter), 2, arg1);
    }
}
