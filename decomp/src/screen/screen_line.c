#include "common.h"
#include "screen/anim.h"
#include "sys/file.h"
#include "sys/lib.h"

/* The moving line of a menu screen: a flip-book of six pictures in the part "mc_line". */

#define LINE_ANIMS 1

typedef struct {
    u32 *archive;
    Anim anim[LINE_ANIMS];
    AnimTex *tex[3]; /* 0x2C */
    u8 *picture[5];  /* 0x38 */
    s32 unk4C;       /* pictures drawn with the present one */
    s32 unk50; /* which picture of the flip-book */
} ScreenLine; /* 0x54 */

typedef struct {
    s32 x, y, w, h;
} ScreenRect;

ScreenLine *gScreenLine = NULL;

/* Shows the next picture of a sheet of c x d pictures every e pictures. */
void func_0026EC78(Anim *anim, AnimPart *part, s32 *a, s32 *b, ScreenRect *rect, s32 c, s32 d, s32 e);

void ScreenLine_Init(void *file, u8 *sheet) {
    s32 i;

    gScreenLine = Mem_Alloc(sizeof(ScreenLine));
    memset(gScreenLine, 0, sizeof(ScreenLine));
    gScreenLine->archive = func_002B24C8(file, 0, 0);
    for (i = 0; i < 3; i++) {
        s32 parts[3] = { 4, 2, 3 };

        func_00286568(&gScreenLine->tex[i], ARCHIVE_PART(gScreenLine->archive, parts[i]),
                      ARCHIVE_PART(gScreenLine->archive, parts[i]));
    }
    gScreenLine->picture[0] = gScreenLine->tex[0]->data;
    gScreenLine->picture[1] = gScreenLine->tex[1]->data;
    gScreenLine->picture[2] = gScreenLine->tex[1]->data + 0x40;
    gScreenLine->picture[3] = gScreenLine->tex[2]->data;
    gScreenLine->picture[4] = sheet;
    func_0026E7F0(&gScreenLine->anim[0], ARCHIVE_PART(gScreenLine->archive, 1), gScreenLine->picture);
    func_0026EAE0(&gScreenLine->anim[0], 60);
}

void ScreenLine_Term(void) {
    func_0026E908(&gScreenLine->anim[0]);
    Mem_Free(gScreenLine->archive);
    Mem_Free(gScreenLine);
}

void ScreenLine_Step(void) {
    func_0026E9E8(&gScreenLine->anim[0]);
    {
        AnimPart part;
        ScreenRect rect;
        s32 unused[4];
        s32 h = 0x28, w = 0x200;
        Anim *anim = &gScreenLine->anim[0];

        rect.x = 0;
        rect.y = 0;
        rect.w = w;
        rect.h = h;
        func_0026EBC0(anim, "mc_line", &part);
        func_0026EC78(anim, &part, &gScreenLine->unk4C, &gScreenLine->unk50, &rect, 1, 6, 4);
    }
    func_0026EA58(&gScreenLine->anim[0]);
}

void ScreenLine_Open(void) {
    s32 i;

    gScreenLine->unk4C = 0;
    gScreenLine->unk50 = 0;
    for (i = 0; i < LINE_ANIMS; i++) {
        func_0026EA88(&gScreenLine->anim[i]);
    }
}

void ScreenLine_Close(void) {
    func_0026EB78(&gScreenLine->anim[0], "fr_out");
}
