#ifndef BATTLE_SCENE_MODEL_H
#define BATTLE_SCENE_MODEL_H

#include "battle/chara_pose.h"

#define LOAD_DESCS 16
#define LOAD_FILE_SIZE 0xE9800 /* a fighter's files: the model, the motions, a third one */
#define LOAD_MOTION_SIZE 0x120000
#define LOAD_EXTRA_SIZE 0x7B000

/* Files that are loaded for a model, see ModelDesc. */
typedef struct {
    s32 flags; /* 1: used */
    s32 unk4[2];
    s32 fileId; /* 0xC; -1: none */
    s32 motionId;
    s32 extraId;
    s32 unk18;
    s32 unk1C[2];
    void *file; /* 0x24 */
    void *motions;
    void *extra;
} LoadDesc; /* 0x30 */

typedef struct {
    void *file;
    s32 unk4;
    s32 fileId;
    void *alloc; /* what file was at first, to free it */
} LoadBuf; /* 0x10 */

/* The files of the fighters: one buffer more than there are fighters, for the change of one in play. */
typedef struct {
    LoadBuf *buf;
    LoadDesc *desc;
    LoadBuf *spare;
    s32 num;
    s32 cur; /* 0x10: whose files go to the spare buffer */
} LoadSlots;

typedef struct {
    LoadDesc desc[LOAD_DESCS]; /* of the models of scenes and things */
    LoadSlots slots;           /* 0x300 */
    s32 unk314[3];
} LoadWork; /* 0x320 */

extern LoadWork gSceneLoad;

PoseChara *SceneModel_Get(u16 idx);
void ModelLoad_FreeDescs(void);
void ModelLoad_FreeSlots(void);
void ModelLoad_Start(u8 restart, u8 kind, u16 idx, s32 fileId, s32 motionId, s32 extraId);
void SceneModel_Create(u16 kind, u16 idx, u16 desc);

#endif
