#include "common.h"
#include "menu/duel.h"
#include "sys/spu_mem.h"

/* Runs the screens of the duel, one after the other, until a fight begins or the player goes back. */

#define BANK_DUEL 0x33CF
#define BGM_MENU 0x3E27
#define BGM_CHARA 0x3E28
#define BGM_STAGE 0x3E29

#define PLAY_BGM(id)      \
    if (!isBgmOn) {       \
        Bgm_Play(id);     \
        isBgmOn = 1;      \
    }

#define STOP_BGM() \
    Adx_StopAll(); \
    isBgmOn = 0

s32 Duel_Run(void) {
    s32 isBgmOn = 0;
    s32 isDone = 0;
    s32 ret = 1;

    if (gDuelFile == NULL) {
        File_LoadStep(gGameWork->fileBase + 2, NULL, 1);
        while ((gDuelFile = (u32 *)File_LoadStep(0, NULL, 0)) == NULL) {
        }
    }
    func_00298158(0);
    SpuMem_Push();
    Sound_LoadBank(BANK_DUEL, NULL);
    do {
        switch (gGameWork->unk1C) {
            case DUEL_STEP_MENU:
                PLAY_BGM(BGM_MENU)
                if (!DuelMenu_Run(3)) {
                    STOP_BGM();
                    gGameWork->unk1C = MENU_MODE_MAIN;
                    ret = 0;
                    isDone = 1;
                }
                break;
            case DUEL_STEP_SETTING:
                DuelRule_Run(3);
                gGameWork->unk1C = DUEL_STEP_MENU;
                break;
            case DUEL_STEP_SINGLE:
                PLAY_BGM(BGM_CHARA)
                if (SingleSelect_Run(1)) {
                    STOP_BGM();
                    gGameWork->unk1C = DUEL_STEP_STAGE;
                } else {
                    gGameWork->unk1C = DUEL_STEP_MENU;
                }
                break;
            case DUEL_STEP_TAG:
                PLAY_BGM(BGM_CHARA)
                if (TagSelect_Run(1)) {
                    STOP_BGM();
                    gGameWork->unk1C = DUEL_STEP_STAGE;
                } else {
                    gGameWork->unk1C = DUEL_STEP_MENU;
                }
                break;
            case DUEL_STEP_TEAM:
                PLAY_BGM(BGM_CHARA)
                if (DuelChara_Run(1)) {
                    STOP_BGM();
                    gGameWork->unk1C = DUEL_STEP_STAGE;
                } else {
                    gGameWork->unk1C = DUEL_STEP_MENU;
                }
                break;
            case DUEL_STEP_STAGE:
                PLAY_BGM(BGM_STAGE)
                if (StageSelect_Run(2)) {
                    STOP_BGM();
                    isDone = 1;
                    switch (DUEL->kind) {
                        case DUEL_SINGLE:
                            gGameWork->unk1C = DUEL_STEP_SINGLE;
                            break;
                        case DUEL_TAG:
                            gGameWork->unk1C = DUEL_STEP_TAG;
                            break;
                        case DUEL_TEAM:
                            gGameWork->unk1C = DUEL_STEP_TEAM;
                            break;
                    }
                } else {
                    STOP_BGM();
                    switch (DUEL->kind) {
                        case DUEL_SINGLE:
                            gGameWork->unk1C = DUEL_STEP_SINGLE;
                            break;
                        case DUEL_TAG:
                            gGameWork->unk1C = DUEL_STEP_TAG;
                            break;
                        case DUEL_TEAM:
                            gGameWork->unk1C = DUEL_STEP_TEAM;
                            break;
                    }
                }
                break;
        }
    } while (!isDone);
    Sound_FreeBank();
    SpuMem_Pop();
    Mem_Free(gDuelFile);
    gDuelFile = NULL;
    return ret;
}
