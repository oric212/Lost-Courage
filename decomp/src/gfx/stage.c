#include "common.h"
#include "gfx/stage.h"

/* The stage of the battle: begin and end. */

void func_00286568(void *out, void *file, void *base);
void func_0028D340(s32 *file);

StageWork *D_00387AB0 = NULL;

s32 Stage_IsUsed(void) {
    if (D_00387AB0 == NULL) {
        return 0;
    }
    if (gBattle->flags & BATTLE_FLAG_2000) {
        return 0;
    }
    return 1;
}

/* Everything is whole again. */
void Stage_Reset(void) {
    D_00387AB0->flags = 0;
    Stage_FindInfo(D_00387AB0);
    StageObj_ResetAll(0);
    StageItem_ResetTimes();
    StageSound_Start();
}

void Stage_Init(StageWork *stage, s32 *file) {
    D_00387AB0 = stage;
    D_00387AB0->file = file;
    func_00286568(&D_00387AB0->tex, file, D_00387AB0->file + D_00387AB0->texFile);
    func_0028D340(D_00387AB0->file);
    D_00387AB0->flags = 0;
    Stage_FindInfo(D_00387AB0);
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
    D_00387AB0 = NULL;
    StageSound_Term();
    StageItem_Term();
}
