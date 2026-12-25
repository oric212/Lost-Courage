#include "common.h"
#include "menu/training.h"
#include "sys/spu_mem.h"

/* Runs the screens of the training, one after the other, until a fight begins or the player goes back. */

s32 TrainingMode_Run(void) {
    s32 isBgmOn = 0;
    s32 isDone = 0;
    s32 ret = 1;

    if (gTrainingFile == NULL) {
        File_LoadStep(gGameWork->fileBase + 8, NULL, 1);
        while ((gTrainingFile = (u32 *)File_LoadStep(0, NULL, 0)) == NULL) {
        }
    }
    func_00298158(0);
    SpuMem_Push();
    Sound_LoadBank(0x33E6, NULL);
    do {
        switch (gGameWork->unk1C) {
            case TRAINING_KIND_MENU:
                if (!isBgmOn) {
                    Bgm_Play(0x3E2A);
                    isBgmOn = 1;
                }
                if (TrainingMenu_Run(1)) {
                    if (gGameWork->unk1C == TRAINING_KIND_FREE) {
                        Adx_StopAll();
                        isBgmOn = 0;
                    }
                } else {
                    Adx_StopAll();
                    isBgmOn = 0;
                    gGameWork->unk1C = 4;
                    ret = 0;
                    isDone = 1;
                }
                break;
            case TRAINING_KIND_LESSON:
                if (!isBgmOn) {
                    Bgm_Play(0x3E2A);
                    isBgmOn = 1;
                }
                if (Lesson_Run(2)) {
                    Adx_StopAll();
                    isDone = 1;
                    isBgmOn = 0;
                } else {
                    gGameWork->unk1C = TRAINING_KIND_MENU;
                }
                break;
            case TRAINING_KIND_FREE:
                if (!isBgmOn) {
                    Bgm_Play(0x3E28);
                    isBgmOn = 1;
                }
                if (SingleSelect_Run(3)) {
                    Adx_StopAll();
                    isBgmOn = 0;
                    gGameWork->unk1C = TRAINING_KIND_40;
                } else {
                    Adx_StopAll();
                    isBgmOn = 0;
                    gGameWork->unk1C = TRAINING_KIND_MENU;
                }
                break;
            case TRAINING_KIND_40:
                if (!isBgmOn) {
                    Bgm_Play(0x3E29);
                    isBgmOn = 1;
                }
                if (StageSelect_Run(4)) {
                    Adx_StopAll();
                    isBgmOn = 0;
                    isDone = 1;
                    gGameWork->unk1C = TRAINING_KIND_FREE;
                } else {
                    Adx_StopAll();
                    isBgmOn = 0;
                    gGameWork->unk1C = TRAINING_KIND_FREE;
                }
                break;
        }
    } while (!isDone);
    Sound_FreeBank();
    SpuMem_Pop();
    Mem_Free(gTrainingFile);
    gTrainingFile = NULL;
    return ret;
}
