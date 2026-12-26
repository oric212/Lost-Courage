#include "common.h"
#include "battle/battle_main.h"
#include "game/game_work.h"
#include "menu/boot_logo.h"
#include "menu/main_menu.h"
#include "menu/menu_files.h"
#include "menu/title.h"
#include "screen/film.h"
#include "sys/adx.h"
#include "sys/file.h"
#include "sys/mc.h"
#include "sys/lib.h"
#include "sys/sound.h"
#include "sys/spu_mem.h"

/*
 * The overlay's main function: runs one part of the menu after the other until a battle or the story is to start.
 *
 * gGameWork->unk1C  starts                             then
 * 1                 the title (Title_Run)              4; or 2; or the overlay ends for a battle as a demo (still 1)
 * 2                 the opening film                   1
 * 4                 the main menu (MainMenu_Run)       what it chose; or 1
 * 5                 the shop (Shop_Run)                4
 * 6 to 8            GreetingMode_Run: the story        what it set; the overlay ends when it returns something
 * 0xA to 0x10       0x3F9300: Ultimate Battle Z        the same (all these names: guess)
 * 0x18 to 0x1B      0x3CB1D0: the tournament           the same
 * 0x1E to 0x23      0x418410: the duel                 the same
 * 0x26 to 0x29      PassMode_Run: the data             what it set
 * 0x2B to 0x2F      0x3DF9E8: characters, texts, music what it set
 * 0x30 to 0x33      0x3E3B98: the options              what it set
 * 0x35, 0x36, 0x38 to 0x3A  EditMode_Run: the items    what it set
 * 0x3D to 0x40      0x3EC690: the training             what it set; the overlay ends when it returns something
 * others            nothing: the loop would not end
 */

#define BANK_MENU 0x33D1
#define BANK_TITLE 0x33E5
#define BGM_TITLE 0x3E1F
#define BGM_MENU 0x3E20
#define BGM_SHOP 0x3E2C

u32 *gLogoFile = NULL;
u32 *gMenuFile = NULL;
u32 *gTourFile = NULL;
u32 *gDuelFile = NULL;
u32 *gOptionFile = NULL;
u32 *gUltimateFile = NULL;
u32 *gTrainingFile = NULL;
u32 *gGuideFile = NULL;
u32 *gDataFile = NULL;
u32 *gStoryFile = NULL;

extern s32 gFileLoadStep; /* the archive of the mode 0x35, file 9 */

void Battle_LoadFiles(void);
void Film_ClearScreen(void);
s32 EditMode_Run(void);
void Bgm_Play(s32 id);
s32 Shop_Run(void);
s32 GreetingMode_Run(void);
s32 PassMode_Run(void);
s32 Tour_Run(void);
s32 GuideMode_Run(void);
s32 OptionMode_Run(void);
s32 TrainingMode_Run(void);
s32 Ultimate_Run(void);
s32 Duel_Run(void);

#define LOAD_MENU_FILE()                                                 \
    if (gMenuFile == NULL) {                                             \
        File_LoadStep(gGameWork->fileBase + 1, NULL, 1);                 \
        while ((gMenuFile = (u32 *)File_LoadStep(0, NULL, 0)) == NULL) { \
        }                                                                \
    }

#define FREE_FILE(file) \
    Mem_Free(file);     \
    file = NULL

s32 Overlay_Main(void) {
    s32 isOver = 0;
    s32 ret;
    BattleResult *result;

    if (gGameWork->flags & GAME_FLAG_40) {
        Boot_Run();
        Battle_LoadFiles();
        gGameWork->flags &= ~GAME_FLAG_40;
    }
    result = &gBattle->result;
    if (result->flags & 8) {
        if (result->flags2 & 0x10) {
            gGameWork->flags &= ~0x10;
            gGameWork->flags &= ~0x20;
            gGameWork->flags &= ~0x80;
            gGameWork->unk1C = MENU_MODE_MAIN;
        } else if (result->flags2 & 0x20) {
            if (gGameWork->unk1C >= MENU_MODE_DUEL && gGameWork->unk1C <= 0x23) {
                switch (*(s32 *)&gGameWork->unk444[0x20]) {
                case 0:
                    gGameWork->unk1C = 0x1F;
                    break;
                case 1:
                    gGameWork->unk1C = 0x20;
                    break;
                case 2:
                    gGameWork->unk1C = 0x21;
                    break;
                }
            } else if (gGameWork->unk1C >= MENU_MODE_TRAINING && gGameWork->unk1C <= 0x40) {
                gGameWork->unk1C = 0x3F;
            }
        } else if (result->flags2 & 0x400) {
        } else if (result->flags2 & 0x800) {
        } else if (result->flags2 & 0x100) {
            gGameWork->unk1C = MENU_MODE_DUEL;
        }
    }
    if (gGameWork->unk1C == MENU_MODE_TITLE || gGameWork->unk1C == MENU_MODE_MAIN) {
        LOAD_MENU_FILE()
        func_00298158(0);
    }
    SpuMem_Push();
    Sound_LoadBank(BANK_MENU, 0);
    do {
#ifdef BT2_PC
        Mc_AutoSave(); /* between two screens, also after a battle: what was won or bought is not lost */
#endif
        switch (gGameWork->unk1C) {
        case MENU_MODE_OPENING:
            Film_ClearScreen();
            Film_PlayOpening();
            gGameWork->unk1C = MENU_MODE_TITLE;
            break;
        case MENU_MODE_TITLE:
            LOAD_MENU_FILE()
            SpuMem_Push();
            Sound_LoadBank(BANK_TITLE, 0);
            Bgm_Play(BGM_TITLE);
            ret = Title_Run(2);
            if (ret) {
                Adx_StopAll();
                Sound_FreeBank();
                SpuMem_Pop();
                if (ret == 1) {
                    isOver = 1;
                    gGameWork->unk1C = MENU_MODE_TITLE;
                } else {
                    FREE_FILE(gMenuFile);
                    gGameWork->unk1C = MENU_MODE_OPENING;
                }
            } else {
                Adx_StopAll();
                Sound_FreeBank();
                SpuMem_Pop();
                gGameWork->unk1C = MENU_MODE_MAIN;
            }
            break;
        case MENU_MODE_MAIN:
            Bgm_Play(BGM_MENU);
            if (MainMenu_Run(1)) {
                Adx_StopAll();
                FREE_FILE(gMenuFile);
            } else {
                Adx_StopAll();
                gGameWork->unk1C = MENU_MODE_TITLE;
            }
            break;
        case MENU_MODE_SHOP:
            Bgm_Play(BGM_SHOP);
            Shop_Run();
            Adx_StopAll();
            gGameWork->unk1C = MENU_MODE_MAIN;
            break;
        case MENU_MODE_GREETING:
        case MENU_MODE_STORY:
        case 8:
            if (GreetingMode_Run()) {
                isOver = 1;
            }
            break;
        case MENU_MODE_TOUR:
        case 0x19:
        case 0x1A:
        case 0x1B:
            if (Tour_Run()) {
                isOver = 1;
            }
            break;
        case MENU_MODE_ULTIMATE:
        case 0xB:
        case 0xC:
        case 0xD:
        case 0xE:
        case 0xF:
        case 0x10:
            if (Ultimate_Run()) {
                isOver = 1;
            }
            break;
        case MENU_MODE_DUEL:
        case 0x1F:
        case 0x20:
        case 0x21:
        case 0x22:
        case 0x23:
            if (Duel_Run()) {
                isOver = 1;
            }
            break;
        case MENU_MODE_EDIT:
        case 0x36:
        case 0x38:
        case 0x39:
        case 0x3A:
            EditMode_Run();
            break;
        case MENU_MODE_TRAINING:
        case 0x3E:
        case 0x3F:
        case 0x40:
            if (TrainingMode_Run()) {
                isOver = 1;
            }
            break;
        case MENU_MODE_OPTION:
        case 0x31:
        case 0x32:
        case 0x33:
            OptionMode_Run();
            break;
        case MENU_MODE_GUIDE:
        case 0x2C:
        case 0x2D:
        case 0x2E:
        case 0x2F:
            GuideMode_Run();
            break;
        case MENU_MODE_DATA:
        case 0x27:
        case 0x28:
        case 0x29:
            PassMode_Run();
            break;
        }
    } while (!isOver);
    Sound_FreeBank();
    SpuMem_Pop();
    Sound_StopAll();
    FREE_FILE(gMenuFile);
    FREE_FILE(gUltimateFile);
    Mem_Free((void *)gFileLoadStep);
    gFileLoadStep = 0;
    FREE_FILE(gTourFile);
    FREE_FILE(gDuelFile);
    FREE_FILE(gOptionFile);
    FREE_FILE(gGuideFile);
    FREE_FILE(gTrainingFile);
    FREE_FILE(gDataFile);
    FREE_FILE(gStoryFile);
    return 0;
}
