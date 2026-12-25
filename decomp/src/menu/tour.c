#include "common.h"
#include "menu/menu_files.h"
#include "menu/tour.h"
#include "sys/adx.h"
#include "sys/file.h"
#include "sys/lib.h"
#include "sys/sound.h"
#include "sys/spu_mem.h"

/* The mode of the menu for the tournaments: runs their screens one after the other. */

#define FILE_TOUR 3
#define FILE_SOUND 0x33CE
#define BGM_MENU 0x3E23
#define BGM_MATCH 0x3E24 /* one for each tournament */
#define BGM_CHARA 0x3E28

/* Returns 0 if the player goes back to the main menu, 1 if a match begins. */
s32 Tour_Run(void) {
    s32 isDone = 0;
    s32 ret = 1;
    s32 isPlaying = 0;

    if (gTourFile == NULL) {
        File_LoadStep(gGameWork->fileBase + FILE_TOUR, 0, 1);
        while ((gTourFile = (u32 *)File_LoadStep(0, 0, 0)) == NULL) {
        }
    }
    func_00298158(0);
    SpuMem_Push();
    Sound_LoadBank(FILE_SOUND, 0);
    do {
        switch (gGameWork->unk1C) {
            case TOUR_MODE_MENU:
                if (!isPlaying) {
                    Bgm_Play(BGM_MENU);
                }
                if (TourMenu_Run(2)) {
                    Adx_StopAll();
                    isPlaying = 0;
                    gGameWork->unk1C = TOUR_MODE_CHARA;
                } else {
                    Adx_StopAll();
                    isPlaying = 0;
                    gGameWork->unk1C = MENU_MODE_MAIN;
                    ret = 0;
                    isDone = 1;
                }
                break;
            case TOUR_MODE_CHARA:
                if (!isPlaying) {
                    Bgm_Play(BGM_CHARA);
                }
                if (TourChara_Run(1)) {
                    Adx_StopAll();
                    isPlaying = 0;
                    gGameWork->unk1C = TOUR_MODE_BRACKET;
                } else {
                    Adx_StopAll();
                    isPlaying = 0;
                    gGameWork->unk1C = TOUR_MODE_MENU;
                }
                break;
            case TOUR_MODE_BRACKET:
                if (!isPlaying) {
                    Bgm_Play(TOUR->kind + BGM_MATCH);
                }
                if (TourBracket_Run(0)) {
                    Adx_StopAll();
                    isPlaying = 0;
                    isDone = 1;
                } else {
                    Adx_StopAll();
                    isPlaying = 0;
                }
                break;
            case TOUR_MODE_RESULT:
                if (!isPlaying) {
                    Bgm_Play(BGM_MENU);
                    isPlaying = 1;
                }
                TourResult_Run(2);
                gGameWork->unk1C = TOUR_MODE_MENU;
                break;
        }
    } while (!isDone);
    Sound_FreeBank();
    SpuMem_Pop();
    Mem_Free(gTourFile);
    gTourFile = NULL;
    return ret;
}
