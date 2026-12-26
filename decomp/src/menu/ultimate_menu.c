#include "common.h"
#include "menu/ultimate.h"
#include "screen/screen_line.h"

/* Ultimate Battle: its first menu, to begin a course or to look at the best scores, with five pages of explanation. */

#define MENU_MOVIES 3
#define ENTRIES 2
#define PAGES 5
#define TEXT_PAGE 0x4D /* the first page of the explanation */
#define LEAVE_WAIT 15

typedef struct {
    void *file;
    u32 *archive;
    u32 *lines; /* 8: what the guide says */
    u32 *voices;
    u32 *texts;                    /* 0x10 */
    Movie movie[MENU_MOVIES];      /* 0x14: behind, in front, the menu */
    PictureTex *back;              /* 0x8C */
    MoviePic *picture[11];         /* 0x90 */
    MoviePic *backPicture[4];      /* 0xBC */
    MoviePic *frontPicture[1];     /* 0xCC */
    s32 flags;                     /* 0xD0 */
    s32 cursor;
    s32 line;
    s32 page;
    s32 wait; /* 0xE0: until the screen gets dark */
    s32 isGreeted;
    s32 step;
    s32 mouth;
    f32 scroll; /* 0xF0: of the clouds */
} UltimateMenu; /* 0xF4 */

/* UltimateMenu.flags */
#define MENU_CHOSEN 1
#define MENU_LEAVE 2
#define MENU_DETAILS 4 /* the explanation is open */

/* UltimateMenu.step: the first one of each part. */
#define STEP_CONTROL 0
#define STEP_GREET 1 /* nothing starts it */
#define STEP_BACK 51
#define STEP_DETAILS 101

UltimateMenu *gUltimateMenu = NULL;

#define SAY() PLAY_LINE(gUltimateMenu->voices, gUltimateMenu->line)

#define LOAD_TEX(part)                                             \
    tex = (ScreenTex *)ARCHIVE_PART(gUltimateMenu->archive, part); \
    TexFile_Fix(&tex, (u32 *)tex, (u32 *)tex)

/* The entry that was chosen last. */
#define LAST_CURSOR (*(s32 *)ULTIMATE.unk14)

void UltimateMenu_Init(s32 part) {
    ScreenTex *tex = NULL;
    Movie *movie;

    gUltimateMenu = Mem_Alloc(sizeof(UltimateMenu));
    memset(gUltimateMenu, 0, sizeof(UltimateMenu));
    gUltimateMenu->file = ARCHIVE_PART(gUltimateFile, part);
    gUltimateMenu->archive = func_002B24C8(gUltimateMenu->file, NULL, 0);
    LOAD_TEX(2);
    gUltimateMenu->back = (PictureTex *)tex;
    LOAD_TEX(6);
    gUltimateMenu->picture[9] = TEX_PICTURE(tex, 0);
    LOAD_TEX(3);
    gUltimateMenu->picture[5] = TEX_PICTURE(tex, 0);
    LOAD_TEX(10);
    gUltimateMenu->picture[6] = TEX_PICTURE(tex, 0);
    gUltimateMenu->picture[8] = TEX_PICTURE(tex, 1);
    LOAD_TEX(11);
    gUltimateMenu->picture[2] = TEX_PICTURE(tex, 0);
    gUltimateMenu->picture[7] = TEX_PICTURE(tex, 0);
    LOAD_TEX(13);
    gUltimateMenu->picture[1] = TEX_PICTURE(tex, 0);
    gUltimateMenu->picture[0] = TEX_PICTURE(tex, 1);
    LOAD_TEX(9);
    gUltimateMenu->picture[3] = TEX_PICTURE(tex, 0);
    gUltimateMenu->picture[4] = TEX_PICTURE(tex, 0);
    movie = &gUltimateMenu->movie[2];
    Movie_Open(movie, (u8 *)ARCHIVE_PART(gUltimateMenu->archive, 1), gUltimateMenu->picture);
    Movie_SetRate(movie, 60);
    LOAD_TEX(4);
    gUltimateMenu->backPicture[3] = TEX_PICTURE(tex, 0);
    LOAD_TEX(12);
    gUltimateMenu->backPicture[1] = TEX_PICTURE(tex, 0);
    gUltimateMenu->backPicture[0] = TEX_PICTURE(tex, 1);
    LOAD_TEX(15);
    gUltimateMenu->backPicture[2] = TEX_PICTURE(tex, 0);
    movie = &gUltimateMenu->movie[0];
    Movie_Open(movie, (u8 *)ARCHIVE_PART(gUltimateMenu->archive, 5), gUltimateMenu->backPicture);
    Movie_SetRate(movie, 60);
    LOAD_TEX(7);
    gUltimateMenu->frontPicture[0] = TEX_PICTURE(tex, 0);
    movie = &gUltimateMenu->movie[1];
    Movie_Open(movie, (u8 *)ARCHIVE_PART(gUltimateMenu->archive, 8), gUltimateMenu->frontPicture);
    Movie_SetRate(movie, 60);
    gUltimateMenu->voices = ARCHIVE_PART(gUltimateMenu->archive, 18);
    gUltimateMenu->lines = ARCHIVE_PART(gUltimateMenu->archive, 16);
    gUltimateMenu->texts = ARCHIVE_PART(gUltimateMenu->archive, 17);
    LOAD_TEX(14);
    ScreenLine_Init(ARCHIVE_PART(gUltimateMenu->archive, 19), TEX_PICTURE(tex, 0));
    gUltimateMenu->line = -1;
    gUltimateMenu->cursor = LAST_CURSOR;
    ULTIMATE.flags = 0;
    ULTIMATE.chara[0] = 0;
    ULTIMATE.chara[1] = 0;
    ULTIMATE.idx[0] = 0;
    ULTIMATE.idx[1] = 0;
    ULTIMATE.level = 0;
    *(s32 *)ULTIMATE.unk1C = 0; /* the floor */
    ULTIMATE.score = 0;
    ULTIMATE.course = 0;
}

void UltimateMenu_Term(void) {
    s32 i;

    ScreenLine_Term();
    for (i = 0; i < MENU_MOVIES; i++) {
        Movie_Close(&gUltimateMenu->movie[i]);
    }
    Mem_Free(gUltimateMenu->archive);
    Mem_Free(gUltimateMenu);
}

void UltimateMenu_Draw(void) {
    MovieRef ref;
    MovieRect rect;
    Movie *movie;
    s32 i;

    Picture_Draw(gUltimateMenu->back, 0, 0x80);
    movie = &gUltimateMenu->movie[2];
    Movie_FindClip(movie, "mcGuideMouth", &ref);
    ScreenMouth_Update(movie, &ref, &gUltimateMenu->mouth, 1);
    Movie_FindClip(movie, "mc_textwindow", &ref);
    ScreenText_DrawLines(movie, &ref, 0, 0, gUltimateMenu->lines, gUltimateMenu->line, 1);
    Movie_FindClip(movie, "mc_dummy_text", &ref);
    ScreenText_Draw(movie, &ref, 0, 16, gUltimateMenu->texts, gUltimateMenu->page + TEXT_PAGE, 1);
    for (i = 0; i < ENTRIES; i++) {
        rect.top = i * 32;
        rect.bottom = rect.top + 32;
        rect.left = 0;
        rect.right = 0x200;
        Movie_FindClip(movie, i ? "mc_menutext_continue" : "mc_menutext_start", &ref);
        Movie_SetClipRect(movie, &ref, &rect);
    }
    rect.top = gUltimateMenu->cursor * 32;
    rect.bottom = rect.top + 32;
    rect.left = 0;
    rect.right = 0x200;
    Movie_FindClip(movie, "mc_menutext_on", &ref);
    Movie_SetClipRect(movie, &ref, &rect);
    Movie_FindClip(movie, "mc_menutext_onanime", &ref);
    Movie_SetClipPos(movie, &ref, 0, gUltimateMenu->cursor * 70);
    Movie_SetClipClut(movie, &ref, 1);
    if (gUltimateMenu->flags & MENU_DETAILS) {
        rect.top = 0;
        rect.bottom = 0x20;
        rect.left = 0;
        rect.right = 0x100;
    } else {
        rect.top = 0x20;
        rect.bottom = 0x40;
        rect.left = 0;
        rect.right = 0x100;
    }
    Movie_FindClip(movie, "mc_button_icon_circle", &ref);
    Movie_SetClipRect(movie, &ref, &rect);
    rect.top = 0x40;
    rect.bottom = 0x60;
    rect.left = 0;
    rect.right = 0x100;
    Movie_FindClip(movie, "mc_button_icon_box", &ref);
    Movie_SetClipRect(movie, &ref, &rect);
    if (gUltimateMenu->flags & MENU_DETAILS) {
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
    } else {
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
    }
    movie = &gUltimateMenu->movie[0];
    rect.top = 0;
    rect.bottom = 0x80;
    rect.left = 0;
    rect.right = 0x200;
    Movie_FindClip(movie, "mc_kumoanime", &ref);
    Movie_ScrollClipRect(movie, &ref, &rect, &gUltimateMenu->scroll, NULL, 1.0f, 0.0f);
    Movie_FindClip(movie, "mc_halo", &ref);
    Movie_ChangeClip(movie, &ref, MOVIE_CLIP_ADD);
    for (i = 0; i < MENU_MOVIES; i++) {
        Movie_Draw(&gUltimateMenu->movie[i]);
    }
    ScreenLine_Step();
}

void func_003F9F30(void) {
}

/* The greeting, the way back and the pages of the explanation, one step after the other. */
void UltimateMenu_Talk(void) {
    if (gUltimateMenu->step == STEP_CONTROL) {
        return;
    }
    switch (gUltimateMenu->step) {
        case STEP_GREET:
            gUltimateMenu->line = 0;
            gUltimateMenu->step++;
            SAY();
            break;
        case STEP_GREET + 1:
            if (Voice_GetStat() == VOICE_IS_OVER) {
                gUltimateMenu->step++;
            } else if (gPad[0].pressed & PAD_CROSS) {
                gUltimateMenu->step = STEP_GREET + 2;
                PLAY_SE(SE_OK);
            }
            break;
        case STEP_GREET + 2:
            gUltimateMenu->line++;
            gUltimateMenu->step++;
            SAY();
            break;
        case STEP_GREET + 3:
            if (Voice_GetStat() == VOICE_IS_OVER) {
                gUltimateMenu->step++;
            } else if (gPad[0].pressed & PAD_CROSS) {
                gUltimateMenu->step = STEP_GREET + 4;
                PLAY_SE(SE_OK);
            }
            break;
        case STEP_BACK:
            gUltimateMenu->line = 0x12;
            gUltimateMenu->step++;
            SAY();
            break;
        case STEP_BACK + 1:
            if (Voice_GetStat() == VOICE_IS_OVER) {
                gUltimateMenu->step++;
            } else if (gPad[0].pressed & PAD_CROSS) {
                gUltimateMenu->step = STEP_BACK + 2;
                PLAY_SE(SE_OK);
            } else if (gPad[0].pressed & PAD_TRIANGLE) {
                gUltimateMenu->step = STEP_BACK + 2;
                PLAY_SE(SE_BACK);
            }
            break;
        case STEP_BACK + 2:
            ScreenFade_Out(0, 0, 0);
            gUltimateMenu->step = STEP_CONTROL;
            break;
        case STEP_DETAILS:
            ScreenVoice_Stop();
            gUltimateMenu->line = -1;
            gUltimateMenu->page = 0;
            Movie_GotoLabel(&gUltimateMenu->movie[2], "fr_details");
            gUltimateMenu->step++;
        case STEP_DETAILS + 1:
        case STEP_DETAILS + 4:
            if (Movie_GetFlags(&gUltimateMenu->movie[2]) & MOVIE_END) {
                if (gUltimateMenu->flags & MENU_DETAILS) {
                    gUltimateMenu->flags ^= MENU_DETAILS;
                } else {
                    gUltimateMenu->flags |= MENU_DETAILS;
                }
                gUltimateMenu->step++;
            }
            break;
        case STEP_DETAILS + 2:
        case STEP_DETAILS + 5:
            if (Movie_GetFlags(&gUltimateMenu->movie[2]) & MOVIE_END) {
                gUltimateMenu->step++;
            }
            break;
        case STEP_DETAILS + 3:
            if (gPad[0].pressed & PAD_CROSS) {
                if (gUltimateMenu->page < PAGES - 1) {
                    gUltimateMenu->page++;
                } else {
                    Movie_GotoLabel(&gUltimateMenu->movie[2], "fr_details_out");
                    gUltimateMenu->step++;
                }
                PLAY_SE(SE_OK);
            }
            break;
        case STEP_GREET + 4:
        case STEP_DETAILS + 6:
            gUltimateMenu->step = STEP_CONTROL;
            break;
    }
}

void UltimateMenu_Control(s32 *isOn) {
    if (!Movie_TakesPad(&gUltimateMenu->movie[2])) {
        return;
    }
    if (gPad[0].repeat & PAD_UP) {
        gUltimateMenu->cursor--;
        if (gUltimateMenu->cursor < 0) {
            gUltimateMenu->cursor = ENTRIES - 1;
        }
        PLAY_SE(SE_MOVE);
    } else if (gPad[0].repeat & PAD_DOWN) {
        gUltimateMenu->cursor++;
        if (gUltimateMenu->cursor >= ENTRIES) {
            gUltimateMenu->cursor = 0;
        }
        PLAY_SE(SE_MOVE);
    } else if (gPad[0].pressed & PAD_SQUARE) {
        gUltimateMenu->step = STEP_DETAILS;
        PLAY_SE(SE_OK);
    } else if (gPad[0].pressed & PAD_CROSS) {
        switch (gUltimateMenu->cursor) {
            case 0:
                gGameWork->unk1C = ULTIMATE_MODE_TOWER;
                break;
            case 1:
                gGameWork->unk1C = ULTIMATE_MODE_RANKING;
                break;
        }
        gUltimateMenu->flags |= MENU_CHOSEN;
        gUltimateMenu->flags |= MENU_LEAVE;
        gUltimateMenu->wait = LEAVE_WAIT;
        PLAY_SE(SE_OK);
    } else if (gPad[0].pressed & PAD_TRIANGLE) {
        gUltimateMenu->step = STEP_BACK;
        *isOn = 0;
        PLAY_SE(SE_BACK);
    }
}

void UltimateMenu_Step(void) {
    s32 i;

    if (gUltimateMenu->line == 0 && gUltimateMenu->isGreeted && Voice_GetStat() == VOICE_IS_OVER) {
        gUltimateMenu->line = 1;
        SAY();
    }
    for (i = 0; i < MENU_MOVIES; i++) {
        Movie_Step(&gUltimateMenu->movie[i]);
    }
}

s32 UltimateMenu_Run(s32 part) {
    s32 isOn = 1;

    UltimateMenu_Init(part);
    ScreenFade_In(0, 0, 0);
    while (1) {
        Gfx_ShowFrame();
        VifList_Send();
        Pad_Update();
        Sound_Update();
        ScreenFade_Update();
        UltimateMenu_Step();
        UltimateMenu_Talk();
        UltimateMenu_Draw();
        Text_Draw();
        ScreenFade_Draw();
        Gfx_WaitVsync();
        if (ScreenFade_IsInOver() && !gUltimateMenu->isGreeted && Movie_TakesPad(&gUltimateMenu->movie[2])) {
            gUltimateMenu->isGreeted = 1;
            gUltimateMenu->line = 0;
            SAY();
        }
        if (ScreenFade_IsOut()) {
            Voice_FadeOut();
            if (!isOn) {
                Bgm_FadeOut();
            }
        } else if (ScreenFade_IsOutOver()) {
            break;
        } else if (gUltimateMenu->flags & MENU_LEAVE) {
            if (gUltimateMenu->wait-- == 0) {
                ScreenFade_Out(0, 0, 0);
                LAST_CURSOR = gUltimateMenu->cursor;
            }
        } else if (gUltimateMenu->step == STEP_CONTROL) {
            UltimateMenu_Control(&isOn);
        }
    }
    UltimateMenu_Term();
    VifList_Reset();
    return isOn;
}
