#include "common.h"
#include "battle/screen_fade.h"
#include "game/game_work.h"
#include "gfx/gfx_frame.h"
#include "gfx/gfx_reg.h"
#include "gfx/picture.h"
#include "menu/boot_card.h"
#include "menu/boot_logo.h"
#include "menu/menu_files.h"
#include "menu/pad_check.h"
#include "screen/film.h"
#include "screen/screen_list.h"
#include "sys/file.h"
#include "sys/lib.h"
#include "sys/pad.h"
#include "sys/sound.h"
#include "sys/vif_list.h"

/* The pictures and the film with the companies' signs, and the order of everything that is shown at the start. */

typedef struct {
    void *file;
    u32 *archive;
    ScreenTex *tex;
    s32 flags; /* 0xC: 1: it is faded in */
    s32 time;  /* 0x10: how long it stays */
    s32 count;
} BootLogo; /* 0x18 */

#define BLACK 0x3F80000000000000
#define WHITE 0x3F80000080FFFFFF
#define ZBUF 0xE0
#define FADE_TIME 30
#define FADE_TIME_SKIP 15

BootLogo *gBootLogo = NULL;

void Film_ClearScreen(void);
s32 File_LoadPartition1(s32 part);
s32 File_WaitPartition(s32 part);
void File_WaitPartitionTimeout(s32 part);

void BootLogo_Init(s32 part, s32 time) {
    ScreenTex *tex = NULL;

    gBootLogo = Mem_Alloc(sizeof(BootLogo));
    memset(gBootLogo, 0, sizeof(BootLogo));
    gBootLogo->file = ARCHIVE_PART(gLogoFile, part);
    gBootLogo->archive = func_002B24C8(gBootLogo->file, NULL, 0);
    tex = (ScreenTex *)gBootLogo->archive;
    TexFile_Fix(&tex, (u32 *)tex, (u32 *)tex);
    gBootLogo->tex = tex;
    gBootLogo->time = time;
}

void BootLogo_Term(void) {
    Mem_Free(gBootLogo->archive);
    Mem_Free(gBootLogo);
}

#define FADE_OUT(isBlack, time)                  \
    if (isBlack) {                               \
        ScreenFade_OutTime(0, 0, 0, time);       \
    } else {                                     \
        ScreenFade_OutTime(255, 255, 255, time); \
    }

#define FILL_SCREEN(color)                              \
    VifList_Reset();                                    \
    GsReg_SetZbuf(ZBUF, 1);                             \
    GsReg_FillRect(0x700, 0x720, 0x200, 0x1C0, 1, color); \
    GsReg_SetZbuf(ZBUF, 0)

/* `isAfter`: what is on the screen is faded out first. */
void BootLogo_Show(s32 part, s32 time, s32 canSkip, s32 isFromBlack, s32 isToBlack, s32 isAfter) {
    BootLogo_Init(part, time);
    if (isAfter) {
        FADE_OUT(isFromBlack, FADE_TIME)
        do {
            Gfx_ShowFrame();
            VifList_Send();
            Pad_Update();
            Sound_Update();
            ScreenFade_Update();
            File_WaitPartitionTimeout(1);
            ScreenFade_Draw();
            Gfx_WaitFrame();
        } while (ScreenFade_IsOut() || !ScreenFade_IsOutOver());
    }
    if (isFromBlack) {
        FILL_SCREEN(BLACK);
        ScreenFade_InTime(0, 0, 0, FADE_TIME);
    } else {
        FILL_SCREEN(WHITE);
        ScreenFade_InTime(255, 255, 255, FADE_TIME);
    }
    while (1) {
        Gfx_ShowFrame();
        VifList_Send();
        Pad_Update();
        Sound_Update();
        ScreenFade_Update();
        Picture_Draw((PictureTex *)gBootLogo->tex, 0, 0x80);
        File_WaitPartitionTimeout(1);
        ScreenFade_Draw();
        Gfx_WaitFrame();
        if (ScreenFade_IsInOver()) {
            gBootLogo->flags |= 1;
        }
        if (ScreenFade_IsOut()) {
            continue;
        }
        if (ScreenFade_IsOutOver()) {
            break;
        }
        if (gBootLogo->flags & 1) {
            gBootLogo->count++;
            if (gBootLogo->count >= gBootLogo->time + 2) {
                FADE_OUT(isToBlack, FADE_TIME)
            }
        }
        if (canSkip && (gPad[0].pressed & (PAD_CROSS | PAD_START))) {
            FADE_OUT(isToBlack, FADE_TIME_SKIP)
        }
    }
    BootLogo_Term();
    VifList_Reset();
}

void Boot_Run(void) {
    Film_ClearScreen();
    PadCheck_Run();
    Film_ClearScreen();
    BootCard_Run();
    if (gLogoFile == NULL) {
        File_LoadStep(gGameWork->fileBase + 7, NULL, 1);
        while ((gLogoFile = (u32 *)File_LoadStep(0, NULL, 0)) == NULL) {
        }
    }
    File_LoadPartition1(1);
    Film_ClearScreen();
    BootLogo_Show(5, 60, 1, 1, 1, 0);
    Film_ClearScreen();
    BootLogo_Show(4, 60, 1, 1, 1, 0);
    Film_ClearScreen();
    Film_Play("logo_o.sfd");
    Film_ClearScreen();
    BootLogo_Show(2, 60, 1, 0, 0, 1);
    BootLogo_Show(3, 60, 1, 0, 0, 0);
    BootLogo_Show(1, 60, 0, 0, 1, 0);
    File_WaitPartition(1);
    Mem_Free(gLogoFile); /* the pointer stays */
    Film_ClearScreen();
    Film_PlayOpening();
}
