#include "common.h"
#include "menu/ultimate.h"
#include "screen/loading.h"
#include "sys/spu_mem.h"

/* Ultimate Battle: runs its screens one after the other. */

#define ULTIMATE_FILE 0x15
#define ULTIMATE_BANK 0x33E6
#define ULTIMATE_BGM 0x3E21
#define ULTIMATE_BGM_CHARA 0x3E28

#define PLAY_BGM(id)     \
    if (!isPlaying) {    \
        Bgm_Play(id);    \
        isPlaying = 1;   \
    }

/* Returns 0 if the player goes back to the main menu. */
s32 Ultimate_Run(void) {
    s32 isPlaying = 0;
    s32 isDone = 0;
    s32 ret = 1;

    if (gUltimateFile == NULL) {
        gUltimateFile = File_QueueAdd(gGameWork->fileBase + ULTIMATE_FILE, NULL, 1);
        Loading_Run();
    }
    func_00298158(0);
    SpuMem_Push();
    Sound_LoadBank(ULTIMATE_BANK, NULL);
    do {
        switch (gGameWork->unk1C) {
            case ULTIMATE_MODE_MENU:
                PLAY_BGM(ULTIMATE_BGM);
                if (!UltimateMenu_Run(2)) {
                    Adx_StopAll();
                    isPlaying = 0;
                    gGameWork->unk1C = MENU_MODE_MAIN;
                    ret = 0;
                    isDone = 1;
                }
                break;
            case ULTIMATE_MODE_RANKING:
                UltimateRanking_Run(3);
                gGameWork->unk1C = ULTIMATE_MODE_MENU;
                break;
            case ULTIMATE_MODE_TOWER:
                PLAY_BGM(ULTIMATE_BGM);
                if (UltimateTower_Run(1)) {
                    Adx_StopAll();
                    isPlaying = 0;
                    gGameWork->unk1C = ULTIMATE_MODE_CHARA;
                } else {
                    gGameWork->unk1C = ULTIMATE_MODE_MENU;
                }
                break;
            case ULTIMATE_MODE_CHARA:
                PLAY_BGM(ULTIMATE_BGM_CHARA);
                if (UltimateChara_Run(4)) {
                    Adx_StopAll();
                    isPlaying = 0;
                    gGameWork->unk1C = ULTIMATE_MODE_10;
                } else {
                    Adx_StopAll();
                    isPlaying = 0;
                    gGameWork->unk1C = ULTIMATE_MODE_TOWER;
                }
                break;
            case ULTIMATE_MODE_10:
                PLAY_BGM(ULTIMATE_BGM);
                if (UltimateClimb_Run(5)) {
                    Adx_StopAll();
                    isPlaying = 0;
                    gGameWork->unk1C = ULTIMATE_MODE_C;
                    isDone = 1;
                } else {
                    gGameWork->unk1C = ULTIMATE_MODE_RESULT;
                }
                break;
            case ULTIMATE_MODE_C:
                PLAY_BGM(ULTIMATE_BGM);
                if (UltimateRating_Run(6)) {
                    Adx_StopAll();
                    isPlaying = 0;
                    gGameWork->unk1C = ULTIMATE_MODE_C;
                    isDone = 1;
                }
                break;
            case ULTIMATE_MODE_EXP:
                if (UltimateExp_Run(6)) {
                    gGameWork->unk1C = ULTIMATE_MODE_RESULT;
                } else {
                    gGameWork->unk1C = ULTIMATE_MODE_10;
                }
                break;
            case ULTIMATE_MODE_RESULT:
                UltimateResult_Run(7);
                break;
            case ULTIMATE_MODE_ALL_CLEAR:
                UltimateResult_Run(7);
                gGameWork->unk1C = ULTIMATE_MODE_12;
                break;
            case ULTIMATE_MODE_GAME_OVER:
                UltimateResult_Run(7);
                gGameWork->unk1C = ULTIMATE_MODE_MENU;
                memset(&ULTIMATE, 0, sizeof(UltimateWork));
                break;
            case ULTIMATE_MODE_12:
                PLAY_BGM(ULTIMATE_BGM);
                UltimateSave_Run(6);
                gGameWork->unk1C = ULTIMATE_MODE_MENU;
                memset(&ULTIMATE, 0, sizeof(UltimateWork));
                break;
            case ULTIMATE_MODE_15:
                gGameWork->unk1C = ULTIMATE_MODE_12;
                break;
        }
    } while (!isDone);
    Sound_FreeBank();
    SpuMem_Pop();
    Mem_Free(gUltimateFile);
    gUltimateFile = NULL;
    return ret;
}
