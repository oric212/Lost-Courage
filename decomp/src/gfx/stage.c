#include "common.h"
#include "gfx/stage.h"

/* The stage of the battle: begin and end. */

void TexFile_Fix(void *out, void *file, void *base);
void ColMesh_SetData(s32 *file);

StageWork *gStage = NULL;

s32 Stage_IsUsed(void) {
    if (gStage == NULL) {
        return 0;
    }
    if (gBattle->flags & BATTLE_FLAG_2000) {
        return 0;
    }
    return 1;
}

/* Everything is whole again. */
void Stage_Reset(void) {
    gStage->flags = 0;
    Stage_FindInfo(gStage);
    StageObj_ResetAll(0);
    StageItem_ResetTimes();
    StageSound_Start();
}

void Stage_Init(StageWork *stage, s32 *file) {
    gStage = stage;
    gStage->file = file;
    TexFile_Fix(&gStage->tex, file, gStage->file + gStage->texFile);
    ColMesh_SetData(gStage->file);
    gStage->flags = 0;
    Stage_FindInfo(gStage);
    StageItem_Init();
    Stage_Reset();
}

void Stage_InitFile(void) {
    u32 *file;
    StageWork *stage;

    if (gBattle->flags & 0x4000000000000000) {
        file = (u32 *)gBattle->unk4 + 0x10;
        stage = (StageWork *)(file + (file[1] >> 2));
    } else {
        file = gBattle->unk4;
        stage = (StageWork *)(file + (file[1] >> 2));
    }
    Stage_Init(stage, (s32 *)stage);
}

void Stage_Term(void) {
    gStage = NULL;
    StageSound_Term();
    StageItem_Term();
}
