#include "common.h"
#include "battle/screen_fade.h"
#include "game/game_work.h"
#include "game/save_data.h"
#include "gfx/gfx_frame.h"
#include "gfx/movie.h"
#include "gfx/picture.h"
#include "menu/edit_menu.h"
#include "menu/menu_files.h"
#include "screen/screen_line.h"
#include "screen/screen_list.h"
#include "sys/file.h"
#include "sys/lib.h"
#include "sys/pad.h"
#include "sys/sound.h"
#include "sys/vif_list.h"

/* The menu of the mode for items: the characters, the list of items and, once the player has found it, their fusion. */

#define ENTRIES 3
#define ENTRIES_FIRST 2 /* without the fusion */

/* Values of game's unk1C that belong to the entries. */
#define EDIT_KIND_CHARA 0x36
#define EDIT_KIND_ITEMS 0x39
#define EDIT_KIND_FUSION 0x3A

/* Texts of the guide; behind the greeting one for each entry. */
#define TEXT_GREETING 0
#define TEXT_ENTRY 1
#define TEXT_HELP 5   /* to 8 */
#define TEXT_IDLE 9
#define TEXT_FUSION 10 /* to 14 */

#define IDLE_TIME 3600

typedef struct {
    u32 *file;
    u32 *archive;
    u32 *texts;
    u32 *voiceTexts;
    Movie movie;          /* 0x10 */
    PictureTex *back;     /* 0x38 */
    MoviePic *picture[9]; /* 0x3C */
    s32 flags;            /* 0x60 */
    s32 cursor;
    s32 text;
    s32 entries;
    s32 time; /* 0x70 */
    s32 isGreeted;
    s32 step; /* an explanation, two for each text: HELP_*, FUSION_* */
    s32 mouth;
    s32 idle; /* 0x80: how long no button was pressed */
} EditMenu; /* 0x84 */

/* EditMenu.flags */
#define MENU_CHOSEN 1 /* guess */
#define MENU_LEAVE 2
#define MENU_EXPLAINS 4 /* the button's picture is another one */

/* EditMenu.step: the player asked what the characters' items are; the fusion is new. */
#define HELP_START 1
#define HELP_END 9
#define FUSION_START 51
#define FUSION_END 59

/* In the save data: the fusion was explained, the item that brings it (guess). */
#define SAVE_BITS_A08 (*(s32 *)&gSaveData->unk820[0x1E8])
#define SAVE_KNOWS_FUSION 1
#define ITEM_FUSION 265

#define SE_MOVE 0
#define SE_OK 1
#define SE_BACK 2
#define PLAY_SE(se) Sound_Play(0, se, 0x40, 0x40, 1)

EditMenu *gEditMenu = NULL;

extern s32 gFileLoadStep;

void Text_Draw(void);
void Bgm_FadeOut(void);
void Voice_FadeOut(void);
s32 Voice_GetStat(void);
void ScreenVoice_Play(u32 *archive, s32 voice, s32 voice2, s32 part, s32 idx);
void ScreenMouth_Update(Movie *movie, MovieRef *ref, s32 *frame, s32 first);
void ScreenText_DrawLines(Movie *movie, MovieRef *ref, s32 dx, s32 dy, u32 *archive, s32 idx, s32 isWide);

#define LOAD_TEX(part)                                          \
    tex = (ScreenTex *)ARCHIVE_PART(gEditMenu->archive, part); \
    TexFile_Fix(&tex, (u32 *)tex, (u32 *)tex)

#define SAY() ScreenVoice_Play(gEditMenu->voiceTexts, 0x36B2, 0x3ACB, 0, gEditMenu->text)

#define SAY_ENTRY()                                   \
    gEditMenu->text = gEditMenu->cursor + TEXT_ENTRY; \
    SAY()

void EditMenu_Init(s32 part) {
    ScreenTex *tex = NULL;
    Movie *movie;

    gEditMenu = Mem_Alloc(sizeof(EditMenu));
    memset(gEditMenu, 0, sizeof(EditMenu));
    gEditMenu->file = ARCHIVE_PART((u32 *)gFileLoadStep, part);
    gEditMenu->archive = func_002B24C8(gEditMenu->file, NULL, 0);
    LOAD_TEX(2);
    gEditMenu->back = (PictureTex *)tex;
    LOAD_TEX(5);
    gEditMenu->picture[7] = TEX_PICTURE(tex, 0);
    LOAD_TEX(7);
    gEditMenu->picture[1] = TEX_PICTURE(tex, 0);
    LOAD_TEX(6);
    gEditMenu->picture[6] = TEX_PICTURE(tex, 0);
    gEditMenu->picture[8] = TEX_PICTURE(tex, 1);
    LOAD_TEX(3);
    gEditMenu->picture[3] = TEX_PICTURE(tex, 0);
    LOAD_TEX(9);
    ScreenLine_Init(ARCHIVE_PART(gEditMenu->archive, 13), TEX_PICTURE(tex, 0));
    LOAD_TEX(8);
    gEditMenu->picture[2] = TEX_PICTURE(tex, 0);
    gEditMenu->picture[0] = TEX_PICTURE(tex, 1);
    LOAD_TEX(4);
    gEditMenu->picture[4] = TEX_PICTURE(tex, 0);
    gEditMenu->picture[5] = TEX_PICTURE(tex, 0);
    movie = &gEditMenu->movie;
    Movie_Open(movie, (u8 *)ARCHIVE_PART(gEditMenu->archive, 1), gEditMenu->picture);
    Movie_SetRate(movie, 60);
    gEditMenu->voiceTexts = ARCHIVE_PART(gEditMenu->archive, 12);
    gEditMenu->texts = ARCHIVE_PART(gEditMenu->archive, 11);
    if (SAVE_BITS_A08 & SAVE_KNOWS_FUSION) {
        gEditMenu->entries = ENTRIES;
    } else {
        gEditMenu->entries = ENTRIES_FIRST;
        if (gSaveData->unk1F30[ITEM_FUSION].unk2) {
            gEditMenu->isGreeted = 1;
            gEditMenu->step = FUSION_START;
            SAVE_BITS_A08 |= SAVE_KNOWS_FUSION;
        }
    }
    gEditMenu->cursor = gGameWork->edit.unk4;
}

void EditMenu_Term(void) {
    s32 i;

    ScreenLine_Term();
    for (i = 0; i < 1; i++) {
        Movie_Close(&gEditMenu->movie);
    }
    Mem_Free(gEditMenu->archive);
    Mem_Free(gEditMenu);
}

void EditMenu_Draw(void) {
    MovieRef ref;
    MovieRect rect;
    Movie *movie;
    s32 i;

    Picture_Draw(gEditMenu->back, 0, 0x80);
    movie = &gEditMenu->movie;
    Movie_FindClip(movie, "mc_Guide_mouth", &ref);
    ScreenMouth_Update(movie, &ref, &gEditMenu->mouth, 1);
    Movie_FindClip(movie, "mc_textwindow", &ref);
    ScreenText_DrawLines(movie, &ref, 0, 0, gEditMenu->texts, gEditMenu->text, 1);
    {
        char names[ENTRIES][0xFF] = { "mc_text_off_1", "mc_text_off_2", "mc_text_off_3" };

        for (i = 0; i < ENTRIES; i++) {
            if (i < gEditMenu->entries) {
                rect.top = i * 32;
                rect.bottom = rect.top + 32;
                rect.left = 0;
                rect.right = 512;
            } else {
                rect.top = 96;
                rect.bottom = 128;
                rect.left = 0;
                rect.right = 512;
            }
            Movie_FindClip(movie, names[i], &ref);
            Movie_SetClipRect(movie, &ref, &rect);
            if (i == gEditMenu->cursor) {
                Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
            } else {
                Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
            }
        }
    }
    {
        s32 x[ENTRIES] = { 0, 2, 8 };

        Movie_FindClip(movie, "mc_menu_text_on", &ref);
        Movie_SetClipPos(movie, &ref, x[gEditMenu->cursor], gEditMenu->cursor * 54);
    }
    rect.top = gEditMenu->cursor * 32;
    rect.bottom = rect.top + 32;
    rect.left = 0;
    rect.right = 512;
    Movie_FindClip(movie, "mc_text_on", &ref);
    Movie_SetClipRect(movie, &ref, &rect);
    rect.top = 32;
    rect.bottom = 64;
    rect.left = 0;
    rect.right = 512;
    Movie_FindClip(movie, "mc_button_2", &ref);
    Movie_SetClipRect(movie, &ref, &rect);
    if (gEditMenu->step == 0 && gEditMenu->cursor == 0) {
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
    } else {
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
    }
    if (gEditMenu->flags & MENU_EXPLAINS) {
        rect.top = 64;
        rect.bottom = 96;
        rect.left = 0;
        rect.right = 512;
    } else {
        rect.top = 0;
        rect.bottom = 32;
        rect.left = 0;
        rect.right = 512;
    }
    Movie_FindClip(movie, "mc_button_1", &ref);
    Movie_SetClipRect(movie, &ref, &rect);
    for (i = 0; i < 1; i++) {
        Movie_Draw(&gEditMenu->movie);
    }
    ScreenLine_Step();
}

/* Shows and speaks the text of the chosen entry. */
void EditMenu_Say(void) {
    SAY_ENTRY();
}

void EditMenu_Explain(void) {
    if (gEditMenu->step == 0) {
        return;
    }
    switch (gEditMenu->step) {
        case HELP_START:
            gEditMenu->flags |= MENU_EXPLAINS;
            gEditMenu->text = TEXT_HELP;
            gEditMenu->step++;
            SAY();
            break;
        case HELP_END:
            gEditMenu->flags &= ~MENU_EXPLAINS;
            SAY_ENTRY();
            gEditMenu->step = 0;
            break;
        case FUSION_START:
            gEditMenu->flags |= MENU_EXPLAINS;
            gEditMenu->text = TEXT_FUSION;
            gEditMenu->step++;
            SAY();
            break;
        case HELP_START + 1:
        case HELP_START + 3:
        case HELP_START + 5:
        case HELP_START + 7:
        case FUSION_START + 1:
        case FUSION_START + 3:
        case FUSION_START + 5:
        case FUSION_START + 7:
            if (gPad[0].pressed & PAD_CROSS) {
                gEditMenu->step++;
                PLAY_SE(SE_OK);
            }
            break;
        case HELP_START + 2:
        case HELP_START + 4:
        case HELP_START + 6:
        case FUSION_START + 2:
        case FUSION_START + 4:
        case FUSION_START + 6:
            gEditMenu->text++;
            gEditMenu->step++;
            SAY();
            break;
        case FUSION_END:
            gEditMenu->flags &= ~MENU_EXPLAINS;
            SAY_ENTRY();
            gEditMenu->step = 0;
            gEditMenu->entries = ENTRIES;
            break;
    }
}

void EditMenu_Step(void) {
    s32 i;

    if (gEditMenu->step == 0 && gEditMenu->isGreeted && gEditMenu->text == TEXT_GREETING && Voice_GetStat() == 5) {
        SAY_ENTRY();
    }
    for (i = 0; i < 1; i++) {
        Movie_Step(&gEditMenu->movie);
    }
}

void EditMenu_Control(s32 *isOn) {
    if (!Movie_TakesPad(&gEditMenu->movie)) {
        return;
    }
    if (gPad[0].repeat & PAD_UP) {
        gEditMenu->idle = 0;
        gEditMenu->cursor--;
        if (gEditMenu->cursor < 0) {
            gEditMenu->cursor = gEditMenu->entries - 1;
        }
        EditMenu_Say();
        PLAY_SE(SE_MOVE);
    } else if (gPad[0].repeat & PAD_DOWN) {
        gEditMenu->idle = 0;
        gEditMenu->cursor++;
        if (gEditMenu->cursor >= gEditMenu->entries) {
            gEditMenu->cursor = 0;
        }
        EditMenu_Say();
        PLAY_SE(SE_MOVE);
    } else if ((gPad[0].pressed & PAD_SQUARE) && gEditMenu->step == 0 && gEditMenu->cursor == 0) {
        gEditMenu->idle = 0;
        gEditMenu->step = HELP_START;
        PLAY_SE(SE_OK);
    } else if (gPad[0].pressed & PAD_CROSS) {
        gEditMenu->idle = 0;
        switch (gEditMenu->cursor) {
            case 0:
                gGameWork->unk1C = EDIT_KIND_CHARA;
                break;
            case 1:
                gGameWork->unk1C = EDIT_KIND_ITEMS;
                break;
            case 2:
                gGameWork->unk1C = EDIT_KIND_FUSION;
                break;
        }
        gEditMenu->flags |= MENU_CHOSEN;
        gEditMenu->flags |= MENU_LEAVE;
        gEditMenu->time = MENU_LEAVE_TIME;
        PLAY_SE(SE_OK);
    } else if (gPad[0].pressed & PAD_TRIANGLE) {
        gEditMenu->idle = 0;
        ScreenFade_Out(0, 0, 0);
        *isOn = 0;
        PLAY_SE(SE_BACK);
    } else {
        gEditMenu->idle++;
        if (gEditMenu->idle == IDLE_TIME) {
            gEditMenu->text = TEXT_IDLE;
            SAY();
            gEditMenu->idle = 0;
        }
    }
}

s32 EditMenu_Run(s32 part) {
    s32 isOn = 1;

    EditMenu_Init(part);
    ScreenFade_In(0, 0, 0);
    while (1) {
        Gfx_ShowFrame();
        VifList_Send();
        Pad_Update();
        Sound_Update();
        ScreenFade_Update();
        EditMenu_Explain();
        EditMenu_Step();
        EditMenu_Draw();
        Text_Draw();
        ScreenFade_Draw();
        Gfx_WaitVsync();
        if (ScreenFade_IsInOver() && !gEditMenu->isGreeted && Movie_TakesPad(&gEditMenu->movie)) {
            gEditMenu->isGreeted = 1;
            gEditMenu->text = TEXT_GREETING;
            SAY();
        }
        if (ScreenFade_IsOut()) {
            Voice_FadeOut();
            if (!isOn) {
                Bgm_FadeOut();
            }
        } else if (ScreenFade_IsOutOver()) {
            break;
        } else if (gEditMenu->flags & MENU_LEAVE) {
            if (gEditMenu->time-- == 0) {
                ScreenFade_Out(0, 0, 0);
                gGameWork->edit.unk4 = gEditMenu->cursor;
            }
        } else if (gEditMenu->step == 0) {
            EditMenu_Control(&isOn);
        }
    }
    EditMenu_Term();
    VifList_Reset();
    return isOn;
}
