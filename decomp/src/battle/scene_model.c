#include "common.h"
#include "game/story.h"
#include "battle/battle_work.h"
#include "battle/cam_anim.h"
#include "battle/scene_model.h"
#include "gfx/stage.h"
#include "sys/file.h"

/*
 * What the scripts of the scenes call for a model (it does nothing while SCENE_OFF is set), and the files that are
 * loaded for models and fighters.
 */


#define SCENE_OFF 0x100 /* guess */

extern u8 gBattleFlagA8; /* the queue of files starts anew */

#ifdef BT2_PC
void CharaDraw_SetA8(PoseChara *chara, f32 value);
#else
void CharaDraw_SetA8(PoseChara *chara);
#endif
void CharaDraw_SetLightKind(PoseChara *chara, s32 kind);
void CharaFace_Set(PoseChara *chara, s32 kind, s32 arg2);
void CharaFace_SetFixed(PoseChara *chara, s32 kind);

PoseChara *SceneModel_Get(u16 idx) {
    return (PoseChara *)&gCharaModels->model[idx];
}

void SceneModel_LoadFile(u16 idx, s32 fileId, s32 motionId) {
    if (!(gStory.run.flags & SCENE_OFF)) {
        ModelLoad_Start(gBattleFlagA8, 0, idx, fileId, motionId, -1);
        if (gBattleFlagA8) {
            gBattleFlagA8 = 0;
        }
    }
}

void SceneModel_FreeFiles(void) {
    if (!(gStory.run.flags & SCENE_OFF)) {
        ModelLoad_FreeDescs();
    }
}

void SceneModel_Start(u16 desc, u16 idx) {
    if (gStory.run.flags & SCENE_OFF) {
        return;
    }
    SceneModel_Create(1, idx, desc);
    if (!(gBattle->flags & 0x800000000)) {
        SceneMotion_FixAll(SceneModel_Get(idx));
    }
}

void SceneModel_SetDraw2(u16 idx, u8 isOn) {
    if (!(gStory.run.flags & SCENE_OFF)) {
        if (isOn) {
            SceneModel_Get(idx)->draw.flags |= 2;
        } else {
            SceneModel_Get(idx)->draw.flags &= ~2;
        }
    }
}

/* The same as the one before. */
void SceneModel_SetDraw2B(u16 idx, u8 isOn) {
    if (!(gStory.run.flags & SCENE_OFF)) {
        if (isOn) {
            SceneModel_Get(idx)->draw.flags |= 2;
        } else {
            SceneModel_Get(idx)->draw.flags &= ~2;
        }
    }
}

void SceneModel_SetDraw10(u16 idx, u8 isOn) {
    if (!(gStory.run.flags & SCENE_OFF)) {
        if (isOn) {
            SceneModel_Get(idx)->draw.flags |= 0x10;
        } else {
            SceneModel_Get(idx)->draw.flags &= ~0x10;
        }
    }
}

void SceneModel_SetLightKind(u16 idx, s32 kind) {
    if (!(gStory.run.flags & SCENE_OFF)) {
        CharaDraw_SetLightKind(SceneModel_Get(idx), kind);
    }
}

void SceneModel_SetDraw10000000(u16 idx, s32 isOn) {
    if (!(gStory.run.flags & SCENE_OFF)) {
        if (isOn) {
            SceneModel_Get(idx)->draw.flags |= 0x10000000;
        } else {
            SceneModel_Get(idx)->draw.flags &= ~0x10000000;
        }
    }
}

void SceneModel_SetPos(u16 idx, f32 *pos) {
    if (!(gStory.run.flags & SCENE_OFF)) {
        PoseChara *model = SceneModel_Get(idx);

        sceVu0CopyVector(model->coord.pos, pos);
        sceVu0CopyVector(model->coord.nodePos, pos);
        CharaPose_MakeMatrix(model);
    }
}

void SceneModel_SetAngle(u16 idx, f32 *angle) {
    if (!(gStory.run.flags & SCENE_OFF)) {
        PoseChara *model = SceneModel_Get(idx);

        sceVu0CopyVector(model->coord.angle, angle);
        CharaPose_MakeMatrix(model);
    }
}

void SceneModel_Play(u16 idx, s32 motion, s32 mode) {
    if (!(gStory.run.flags & SCENE_OFF)) {
        CharaMotion_Play(SceneModel_Get(idx), motion, mode, 1, 0);
    }
}

void SceneModel_PlayB(u16 idx, s32 motion, s32 mode) {
    if (!(gStory.run.flags & SCENE_OFF)) {
        CharaMotion_Play(SceneModel_Get(idx), motion, mode, 1, 1);
    }
}

void SceneModel_SetMotionMode(u16 idx, s32 mode) {
    if (!(gStory.run.flags & SCENE_OFF)) {
        CharaMotion_SetMode(SceneModel_Get(idx), mode);
    }
}

s32 SceneModel_IsMoving(u16 idx) {
    if (gStory.run.flags & SCENE_OFF) {
        return 0;
    }
    return SceneModel_Get(idx)->motion.mode != MOTION_STOP;
}

void SceneModel_SetFace(u16 idx, s32 kind) {
    s32 face;

    if (gStory.run.flags & SCENE_OFF) {
        return;
    }
    switch (kind) {
        case 0:
            face = 0;
            break;
        case 1:
        case 2:
            face = 3;
            break;
        case 3:
            face = 4;
            break;
        case 4:
            face = 7;
            break;
        case 5:
            face = 13;
            break;
        case 6:
            face = 14;
            break;
        case 7:
            face = 15;
            break;
        case 8:
            face = 16;
            break;
        case 9:
            face = 17;
            break;
        case 10:
            face = 18;
            break;
        default:
            return;
    }
    CharaFace_Set(SceneModel_Get(idx), face, 0);
}

#define DEG_PI 3.1415926f

/* Puts all models side by side in front of the camera (guess: a test). */
void SceneModel_LineUp(void) {
    VuVec pos;
    VuVec angle;
    VuVec camPos;
    VuVec camAngle;
    PoseCoord *coord;
    StoryRun *work = &gStory.run;
    s32 i;

    memset(pos, 0, sizeof(VuVec));
    pos[3] = 1.0f;
    memset(angle, 0, sizeof(VuVec));
    angle[3] = 1.0f;
    memset(camPos, 0, sizeof(VuVec));
    camPos[3] = 1.0f;
    memset(camAngle, 0, sizeof(VuVec));
    camAngle[3] = 1.0f;
    if (work->oldPoint >= 0 && Stage_GetView(work->oldPoint, pos, angle) < 0) {
        return;
    }
    pos[1] = -170.0f;
    sceVu0CopyVector(camPos, pos);
    sceVu0CopyVector(camAngle, angle);
    for (i = 0; i < gCharaModels->modelNum; i++) {
        PoseChara *model = (PoseChara *)&gCharaModels->model[i];

        if (model->isUsed) {
            SceneModel_Get(i)->draw.flags |= 2;
            model = SceneModel_Get(i);
            sceVu0CopyVector(model->coord.pos, pos);
            sceVu0CopyVector(model->coord.nodePos, pos);
            sceVu0CopyVector(model->coord.angle, angle);
            CharaPose_MakeMatrix(model);
            CharaMotion_Play(SceneModel_Get(i), 23, 2, 1, 0);
            if (i == 0) {
                pos[0] += 15.0f;
                pos[2] -= 10.0f;
            }
            if (i == 1) {
                pos[0] -= 30.0f;
            }
        }
    }
    coord = &SceneModel_Get(0)->coord;
    camPos[0] += coord->mtx[2][0] * 30.0f;
    camPos[1] -= 20.0f;
    camPos[2] += coord->mtx[2][2] * 30.0f;
    camAngle[0] = camAngle[0] * 180.0f / DEG_PI;
    camAngle[1] = camAngle[1] * 180.0f / DEG_PI;
    camAngle[2] = camAngle[2] * 180.0f / DEG_PI;
    CamAnim_SetFixed(camPos, camAngle);
}

static inline PoseChara *SceneModel_GetInline(u16 idx) {
    return (PoseChara *)&gCharaModels->model[idx];
}

void SceneModel_SetFace2(u16 idx, s32 arg1) {
    if (!(gStory.run.flags & SCENE_OFF)) {
        CharaFace_Set(SceneModel_Get(idx), 2, arg1);
    }
}

void SceneModel_SetDraw80(u16 idx) {
    if (!(gStory.run.flags & SCENE_OFF)) {
        SceneModel_GetInline(idx)->draw.flags |= 0x80;
    }
}

void SceneModel_SetDraw4000000(u16 idx) {
    if (!(gStory.run.flags & SCENE_OFF)) {
        SceneModel_GetInline(idx)->draw.flags |= 0x4000000;
    }
}

void SceneModel_SetFixedFace(u16 idx, s32 kind) {
    if (!(gStory.run.flags & SCENE_OFF)) {
        CharaFace_SetFixed(SceneModel_GetInline(idx), kind);
    }
}

/* The motion and its time, when it is one that stops at the end. */
s32 SceneModel_GetMotion(u16 idx, s32 *motion, f32 *time) {
    CharaMotion *play = &SceneModel_GetInline(idx)->motion;

    if (play->mode == MOTION_ONCE) {
        *motion = play->id;
        *time = play->time;
        return 1;
    }
    return 0;
}

/* The caller gives the value too; on the PS2 it is still in its register when CharaDraw_SetA8 is called. */
#ifdef BT2_PC
void SceneModel_SetDrawA8(u16 idx, f32 value) {
    CharaDraw_SetA8(SceneModel_GetInline(idx), value);
}
#else
void SceneModel_SetDrawA8(u16 idx) {
    CharaDraw_SetA8(SceneModel_GetInline(idx));
}
#endif

void ModelLoad_Clear(void) {
    memset(&gSceneLoad, 0, sizeof(LoadWork));
}

void ModelLoad_FreeDescs(void) {
    LoadDesc *desc = gSceneLoad.desc;
    s32 i;

    for (i = 0; i < LOAD_DESCS; i++, desc++) {
        if (desc->flags & 1) {
            if (desc->file != NULL) {
                Mem_Free(desc->file);
                desc->file = NULL;
            }
            if (desc->motions != NULL) {
                Mem_Free(desc->motions);
                desc->motions = NULL;
            }
            if (desc->extra != NULL) {
                Mem_Free(desc->extra);
                desc->extra = NULL;
            }
            desc->flags &= ~1;
        }
    }
}

void ModelLoad_FreeSlots(void) {
    LoadSlots *slots = &gSceneLoad.slots;
    s32 i;

    if (slots->num != 0) {
        for (i = 0; i < slots->num + 1; i++) {
            Mem_Free(slots->buf[i].alloc);
        }
        for (i = 0; i < slots->num; i++) {
            if (slots->desc[i].motions != NULL) {
                Mem_Free(slots->desc[i].motions);
                slots->desc[i].motions = NULL;
            }
            if (slots->desc[i].extra != NULL) {
                Mem_Free(slots->desc[i].extra);
                slots->desc[i].extra = NULL;
            }
        }
        if (slots->buf != NULL) {
            Mem_Free(slots->buf);
            slots->buf = NULL;
        }
        if (slots->desc != NULL) {
            Mem_Free(slots->desc);
            slots->desc = NULL;
        }
    }
}

void ModelLoad_Term(void) {
    ModelLoad_FreeDescs();
    ModelLoad_FreeSlots();
}

/* `kind` 0: a battle, 4: with one fighter (guess); 1 to 3: without. */
void ModelLoad_Init(s32 kind) {
    LoadSlots *slots = &gSceneLoad.slots;
    s32 num = 0;
    s32 i;

    switch (kind) {
        case 0:
            num = 2;
            break;
        case 1:
            num = 0;
            break;
        case 2:
            num = 0;
            break;
        case 3:
            num = 0;
            break;
        case 4:
            num = 1;
            break;
    }
    memset(&gSceneLoad, 0, sizeof(LoadWork));
    slots->num = num;
    if (num != 0) {
        slots->buf = Mem_Alloc((slots->num + 1) * sizeof(LoadBuf));
        slots->desc = Mem_Alloc(slots->num * sizeof(LoadDesc));
        memset(slots->buf, 0, (slots->num + 1) * sizeof(LoadBuf));
        memset(slots->desc, 0, slots->num * sizeof(LoadDesc));
        for (i = 0; i < slots->num + 1; i++) {
            slots->buf[i].file = Mem_Alloc(LOAD_FILE_SIZE);
            slots->buf[i].alloc = slots->buf[i].file;
            memset(slots->buf[i].file, 0, LOAD_FILE_SIZE);
        }
        for (i = 0; i < slots->num; i++) {
            slots->desc[i].motions = Mem_Alloc(LOAD_MOTION_SIZE);
            slots->desc[i].extra = Mem_Alloc(LOAD_EXTRA_SIZE);
            memset(slots->desc[i].motions, 0, LOAD_MOTION_SIZE);
            memset(slots->desc[i].extra, 0, LOAD_EXTRA_SIZE);
            slots->desc[i].file = slots->buf[i].file;
        }
        slots->spare = &slots->buf[slots->num];
    }
}

/* Puts the files into the queue; `kind` 1: into the buffers of a fighter, 0: into new ones for a model. */
void ModelLoad_Start(u8 restart, u8 kind, u16 idx, s32 fileId, s32 motionId, s32 extraId) {
    s32 isFirst = restart;
    LoadDesc *desc;

    if (kind == 1) {
        desc = &gSceneLoad.slots.desc[idx];
        desc->fileId = fileId;
        desc->motionId = motionId;
        desc->extraId = extraId;
        if (desc->fileId >= 0) {
            desc->file = File_QueueAdd(desc->fileId, desc->file, isFirst != 0);
            isFirst = 0;
        }
        if (desc->motionId >= 0) {
            desc->motions = File_QueueAdd(desc->motionId, desc->motions, isFirst != 0);
            isFirst = 0;
        }
        if (desc->extraId >= 0) {
            desc->extra = File_QueueAdd(desc->extraId, desc->extra, isFirst != 0);
        }
    } else {
        desc = &gSceneLoad.desc[idx];
        if (desc->fileId >= 0 && desc->file != NULL) {
            Mem_Free(desc->file);
            desc->file = NULL;
        }
        if (desc->motionId >= 0 && desc->motions != NULL) {
            Mem_Free(desc->motions);
            desc->motions = NULL;
        }
        if (desc->extraId >= 0 && desc->extra != NULL) {
            Mem_Free(desc->extra);
            desc->extra = NULL;
        }
        memset(desc, 0, sizeof(LoadDesc));
        desc->fileId = fileId;
        desc->motionId = motionId;
        desc->extraId = extraId;
        desc->flags |= 1;
        if (desc->fileId >= 0) {
            desc->file = File_QueueAdd(desc->fileId, NULL, restart != 0);
            isFirst = 0;
        }
        if (desc->motionId >= 0) {
            desc->motions = File_QueueAdd(desc->motionId, NULL, isFirst != 0);
            isFirst = 0;
        }
        if (desc->extraId >= 0) {
            desc->extra = File_QueueAdd(desc->extraId, NULL, isFirst != 0);
        }
    }
}

void ModelLoad_Free(u8 kind, u16 idx) {
    if (kind != 1) {
        LoadDesc *desc = &gSceneLoad.desc[idx];

        if (desc->file != NULL) {
            Mem_Free(desc->file);
        }
        if (desc->motions != NULL) {
            Mem_Free(desc->motions);
        }
        if (desc->extra != NULL) {
            Mem_Free(desc->extra);
        }
        memset(desc, 0, sizeof(LoadDesc));
    }
}

/* The files of another fighter for `side`: the first one into the spare buffer. */
void ModelLoad_StartChange(u8 restart, u16 side, s32 fileId, s32 motionId, s32 extraId) {
    LoadSlots *slots = &gSceneLoad.slots;
    LoadDesc *desc = &slots->desc[side];
    LoadBuf *spare = slots->spare;
    s32 isFirst = restart;

    spare->fileId = fileId;
    desc->motionId = motionId;
    desc->extraId = extraId;
    if (spare->fileId >= 0) {
        spare->file = File_QueueAdd(spare->fileId, spare->file, isFirst != 0);
        isFirst = 0;
    }
    if (desc->motionId >= 0) {
        desc->motions = File_QueueAdd(desc->motionId, desc->motions, isFirst != 0);
        isFirst = 0;
    }
    if (desc->extraId >= 0) {
        desc->extra = File_QueueAdd(desc->extraId, desc->extra, isFirst != 0);
    }
    slots->cur = side;
}

/* The spare buffer and that of the fighter change places. */
void ModelLoad_SwapSpare(void) {
    LoadSlots *slots = &gSceneLoad.slots;
    LoadDesc *desc = &slots->desc[slots->cur];
    void *file = desc->file;
    s32 unk18;
    s32 fileId;

    desc->file = slots->spare->file;
    unk18 = desc->unk18;
    fileId = desc->fileId;
    desc->unk18 = slots->spare->unk4;
    desc->fileId = slots->spare->fileId;
    slots->spare->file = file;
    slots->spare->unk4 = unk18;
    slots->spare->fileId = fileId;
}

s32 ModelLoad_FindFree(void) {
    LoadDesc *desc = gSceneLoad.desc;
    s32 i;

    for (i = 0; i < LOAD_DESCS; i++, desc++) {
        if (!(desc->flags & 1)) {
            return i;
        }
    }
    return -1;
}

/* `kind` 0: a fighter from the files `desc`, 1: a model. */
void SceneModel_Create(u16 kind, u16 idx, u16 desc) {
    switch (kind) {
        case 0:
            Chara_Create(idx, (CharaModel *)gCharaModels->chara[idx], (ModelDesc *)&gSceneLoad.slots.desc[desc]);
            break;
        case 1:
            CharaModel_Load(idx, &gCharaModels->model[idx], (ModelDesc *)&gSceneLoad.desc[desc]);
            break;
    }
}

s32 SceneModel_FindFree(void) {
    s32 i;

    for (i = 0; i < gCharaModels->modelNum; i++) {
        if (!gCharaModels->model[i].isUsed) {
            return i;
        }
    }
    return -1;
}

void ModelLoad_FreeAll(void) {
    ModelLoad_FreeDescs();
}

LoadDesc *ModelLoad_GetSlot(u16 idx) {
    return &gSceneLoad.slots.desc[idx];
}

void ModelLoad_FreeDesc(s32 idx) {
    LoadDesc *desc = &gSceneLoad.desc[idx];

    if (desc->flags & 1) {
        if (desc->file != NULL) {
            Mem_Free(desc->file);
            desc->file = NULL;
        }
        if (desc->motions != NULL) {
            Mem_Free(desc->motions);
            desc->motions = NULL;
        }
        if (desc->extra != NULL) {
            Mem_Free(desc->extra);
            desc->extra = NULL;
        }
        desc->flags &= ~1;
    }
}

void ModelLoad_FreeFrom(s32 first) {
    s32 i;

    for (i = first; i < LOAD_DESCS; i++) {
        LoadDesc *desc = &gSceneLoad.desc[i];

        if (desc->flags & 1) {
            if (desc->file != NULL) {
                Mem_Free(desc->file);
                desc->file = NULL;
            }
            if (desc->motions != NULL) {
                Mem_Free(desc->motions);
                desc->motions = NULL;
            }
            if (desc->extra != NULL) {
                Mem_Free(desc->extra);
                desc->extra = NULL;
            }
            desc->flags &= ~1;
        }
    }
}
