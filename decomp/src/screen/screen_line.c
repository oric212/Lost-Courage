#include "common.h"
#include "screen/screen_line.h"
#include "screen/screen_list.h"
#include "sys/file.h"
#include "sys/lib.h"

/* The moving line of a menu screen: a flip-book of six pictures in the part "mc_line". */

#define LINE_ANIMS 1

typedef struct {
    u32 *archive;
    Movie anim[LINE_ANIMS];
    ScreenTex *tex[3]; /* 0x2C */
    MoviePic *picture[5];  /* 0x38 */
    s32 unk4C;       /* pictures drawn with the present one */
    s32 unk50; /* which picture of the flip-book */
} ScreenLine; /* 0x54 */

ScreenLine *gScreenLine = NULL;

void ScreenLine_Init(void *file, MoviePic *sheet) {
    s32 i;

    gScreenLine = Mem_Alloc(sizeof(ScreenLine));
    memset(gScreenLine, 0, sizeof(ScreenLine));
    gScreenLine->archive = func_002B24C8(file, 0, 0);
    for (i = 0; i < 3; i++) {
        s32 parts[3] = { 4, 2, 3 };

        func_00286568(&gScreenLine->tex[i], ARCHIVE_PART(gScreenLine->archive, parts[i]),
                      ARCHIVE_PART(gScreenLine->archive, parts[i]));
    }
    gScreenLine->picture[0] = TEX_PICTURE(gScreenLine->tex[0], 0);
    gScreenLine->picture[1] = TEX_PICTURE(gScreenLine->tex[1], 0);
    gScreenLine->picture[2] = TEX_PICTURE(gScreenLine->tex[1], 1);
    gScreenLine->picture[3] = TEX_PICTURE(gScreenLine->tex[2], 0);
    gScreenLine->picture[4] = sheet;
    Movie_Open(&gScreenLine->anim[0], (u8 *)ARCHIVE_PART(gScreenLine->archive, 1), gScreenLine->picture);
    Movie_SetRate(&gScreenLine->anim[0], 60);
}

void ScreenLine_Term(void) {
    Movie_Close(&gScreenLine->anim[0]);
    Mem_Free(gScreenLine->archive);
    Mem_Free(gScreenLine);
}

void ScreenLine_Step(void) {
    Movie_Step(&gScreenLine->anim[0]);
    {
        MovieRef part;
        MovieRect rect;
        s32 h = 0x28, w = 0x200;
        Movie *anim = &gScreenLine->anim[0];

        rect.left = 0;
        rect.top = 0;
        rect.right = w;
        rect.bottom = h;
        Movie_FindClip(anim, "mc_line", &part);
        Movie_StepClipRect(anim, &part, &gScreenLine->unk4C, &gScreenLine->unk50, &rect, 1, 6, 4);
    }
    Movie_Draw(&gScreenLine->anim[0]);
}

void ScreenLine_Open(void) {
    s32 i;

    gScreenLine->unk4C = 0;
    gScreenLine->unk50 = 0;
    for (i = 0; i < LINE_ANIMS; i++) {
        Movie_Reset(&gScreenLine->anim[i]);
    }
}

void ScreenLine_Close(void) {
    Movie_GotoLabel(&gScreenLine->anim[0], "fr_out");
}
