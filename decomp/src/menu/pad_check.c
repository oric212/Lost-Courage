#include "common.h"
#include "game/game_work.h"
#include "gfx/gfx_frame.h"
#include "gfx/picture.h"
#include "menu/pad_check.h"
#include "screen/screen_list.h"
#include "sys/file.h"
#include "sys/lib.h"
#include "sys/pad.h"
#include "sys/sound.h"
#include "sys/vif_list.h"

/* The message in front of everything else as long as no controller with sticks is there. */

typedef struct {
    void *file;
    u32 *archive;
    ScreenTex *tex;
    PicSprite *sprite;
} PadCheck; /* 0x10 */

PadCheck *gPadCheck = NULL;

#define IS_MISSING() (gPad[0].state != 1 || Pad_IsDigital(0))

void PadCheck_Init(void) {
    ScreenTex *tex = NULL;

    gPadCheck = Mem_Alloc(sizeof(PadCheck));
    memset(gPadCheck, 0, sizeof(PadCheck));
    if (gPadCheck->file == NULL) {
        File_LoadStep(gGameWork->fileBase + 0x13, NULL, 1);
        while ((gPadCheck->file = (void *)File_LoadStep(0, NULL, 0)) == NULL) {
        }
    }
    gPadCheck->archive = func_002B24C8(gPadCheck->file, NULL, 0);
    tex = (ScreenTex *)ARCHIVE_PART(gPadCheck->archive, 1);
    TexFile_Fix(&tex, (u32 *)tex, (u32 *)tex);
    gPadCheck->tex = tex;
    gPadCheck->sprite = (PicSprite *)ARCHIVE_PART(gPadCheck->archive, 2);
}

void PadCheck_Term(void) {
    Mem_Free(gPadCheck->archive);
    Mem_Free(gPadCheck->file);
    Mem_Free(gPadCheck);
}

s32 PadCheck_Run(void) {
    if (IS_MISSING()) {
        PadCheck_Init();
        do {
            Gfx_ShowFrame();
            VifList_Send();
            Pad_Update();
            Sound_Update();
            if (IS_MISSING()) {
                gPadCheck->sprite[0].tex = 0;
                PicSprite_DrawTex((PictureTex *)gPadCheck->tex, gPadCheck->sprite);
            }
            Gfx_WaitFrame();
        } while (IS_MISSING());
        PadCheck_Term();
        VifList_Reset();
    }
    return 1;
}
