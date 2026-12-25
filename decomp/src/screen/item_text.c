#include "common.h"
#include "screen/item_text.h"
#include "screen/screen_list.h"
#include "sys/file.h"

/* The window that tells what an item does: its name, three headlines and a text under each. */

#define TEXT_MOVIES 1

typedef struct {
    u32 *archive;
    u32 *names;
    u32 *heads;
    u32 *text1; /* 0xC */
    u32 *text2;
    u32 *text3;
    Item *item; /* 0x18 */
    Movie movie[TEXT_MOVIES];
    MoviePic *picture[9]; /* 0x44 */
    ScreenTex *tex[1];
    s32 flags; /* 0x6C */
} ItemText; /* 0x70 */

#define TEXT_OPEN 4
#define TEXT_CLOSED 8

#define COLOR_NAME 0xFFFFFF80
#define COLOR_HEAD 0xFFFF0080

ItemText *gItemText = NULL;

void func_002A0800(void);

void ItemText_Init(u32 *file) {
    s32 i;

    gItemText = Mem_Alloc(sizeof(ItemText));
    memset(gItemText, 0, sizeof(ItemText));
    gItemText->archive = func_002B24C8(file, NULL, 0);
    for (i = 0; i < 1; i++) {
        s32 parts[1] = { 1 };

        func_00286568(&gItemText->tex[i], ARCHIVE_PART(gItemText->archive, parts[i]),
                      ARCHIVE_PART(gItemText->archive, parts[i]));
    }
    gItemText->picture[0] = TEX_PICTURE(gItemText->tex[0], 0);
    gItemText->picture[1] = TEX_PICTURE(gItemText->tex[0], 2);
    gItemText->picture[2] = TEX_PICTURE(gItemText->tex[0], 1);
    gItemText->picture[3] = TEX_PICTURE(gItemText->tex[0], 3);
    Movie_Open(&gItemText->movie[0], (u8 *)ARCHIVE_PART(gItemText->archive, 2), gItemText->picture);
    gItemText->names = ARCHIVE_PART(gItemText->archive, 3);
    gItemText->heads = ARCHIVE_PART(gItemText->archive, 7);
    gItemText->text1 = ARCHIVE_PART(gItemText->archive, 4);
    gItemText->text2 = ARCHIVE_PART(gItemText->archive, 5);
    gItemText->text3 = ARCHIVE_PART(gItemText->archive, 6);
    gItemText->item = (Item *)(ARCHIVE_PART(gItemText->archive, 8) + 1);
}

void ItemText_Term(void) {
    Movie_Close(&gItemText->movie[0]);
    Mem_Free(gItemText->archive);
    Mem_Free(gItemText);
}

void ItemText_Draw(s32 item) {
    MovieRef ref;

    Movie_FindClip(&gItemText->movie[0], "mc_dammy_itemname_s", &ref);
    ScreenText_DrawFitColor(&gItemText->movie[0], &ref, 0, 0, gItemText->names, item + 1, 1, 0x17C, COLOR_NAME, 0x40);
    Movie_FindClip(&gItemText->movie[0], "mc_dammy_headname0", &ref);
    ScreenText_DrawColor(&gItemText->movie[0], &ref, 0, 0, gItemText->heads, 1, 0, COLOR_HEAD, 0x40);
    Movie_FindClip(&gItemText->movie[0], "mc_dammy_headname1", &ref);
    ScreenText_DrawColor(&gItemText->movie[0], &ref, 0, 0, gItemText->heads, 2, 0, COLOR_HEAD, 0x40);
    Movie_FindClip(&gItemText->movie[0], "mc_dammy_headname2", &ref);
    ScreenText_DrawColor(&gItemText->movie[0], &ref, 0, 0, gItemText->heads, 3, 0, COLOR_HEAD, 0x40);
    Movie_FindClip(&gItemText->movie[0], "mc_dammy_sentence1", &ref);
    ScreenText_DrawColor(&gItemText->movie[0], &ref, 0, 0, gItemText->text1, item + 1, 0, COLOR_NAME, 0x6040);
    Movie_FindClip(&gItemText->movie[0], "mc_dammy_sentence2", &ref);
    ScreenText_DrawColor(&gItemText->movie[0], &ref, 0, 0, gItemText->text2, gItemText->item[item].text2 + 1, 0,
                         COLOR_NAME, 0x6040);
    Movie_FindClip(&gItemText->movie[0], "mc_dammy_sentence3", &ref);
    ScreenText_DrawColor(&gItemText->movie[0], &ref, 0, 0, gItemText->text3, gItemText->item[item].text3 + 1, 0,
                         COLOR_NAME, 0x6040);
    Movie_Draw(&gItemText->movie[0]);
    func_002A0800();
}

void ItemText_Open(s32 rate) {
    if (gItemText->flags & TEXT_OPEN) {
        return;
    }
    gItemText->flags = TEXT_OPEN;
    Movie_SetRate(&gItemText->movie[0], rate);
    Movie_Reset(&gItemText->movie[0]);
}

void ItemText_Close(void) {
    if (gItemText->flags & TEXT_CLOSED) {
        return;
    }
    gItemText->flags |= TEXT_CLOSED;
    gItemText->flags &= ~TEXT_OPEN;
    Movie_GotoLabel(&gItemText->movie[0], "fr_out");
}

void ItemText_Step(void) {
    s32 i;

    for (i = 0; i < TEXT_MOVIES; i++) {
        Movie_Step(&gItemText->movie[i]);
    }
}
