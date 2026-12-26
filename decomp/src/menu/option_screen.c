#include "common.h"
#include "menu/option_screens.h"

/* The options of the screen: its type, vibration, and the place of the picture on the television. */

#define TEXTURES 19
#define ENTRIES 4
#define TYPES 3
#define ICONS 3

/* OptionScreen.cursor */
#define ENTRY_TYPE 0
#define ENTRY_VIBRATION 1
#define ENTRY_LAYOUT 2
#define ENTRY_DEFAULTS 3

#define LAYOUT_MAX 16
#define FADE_STEP 0.075f

/* Texts of the guide. */
#define TEXT_ENTRY 0x16
#define TEXT_TYPE 0x19
#define TEXT_DEFAULTS 0xC

typedef struct {
    u32 *file;
    u32 *archive;
    u32 *texts;
    u32 *voiceTexts;
    Movie movie;              /* 0x10 */
    ScreenTex *tex[TEXTURES]; /* 0x38 */
    MoviePic *picture[26];    /* 0x84 */
    s32 text;                 /* 0xEC */
    s32 flags;                /* 0xF0 */
    s32 cursor;
    s32 choice; /* the value of the open entry */
    Option option;    /* 0xFC */
    u8 unk1A8[0x154]; /* as if the copy was meant to be larger */
    s32 iconTime;     /* 0x2FC */
    s32 iconCell;
    s32 lastChoice; /* while its picture disappears */
    f32 pictureAlpha;
    f32 windowAlpha;
    s32 eye; /* 0x310 */
    s32 mouth;
    s32 isGreeted;
    s32 ask; /* ASK_* */
    s32 wait; /* 0x320 */
    s32 answer;
} OptionScreen; /* 0x328 */

/* OptionScreen.flags */
#define SCREEN_LEAVE 1
#define SCREEN_TYPE 2
#define SCREEN_VIBRATION 4
#define SCREEN_LAYOUT 8
#define SCREEN_OPEN (SCREEN_TYPE | SCREEN_VIBRATION | SCREEN_LAYOUT)
#define SCREEN_PICTURE_OUT 0x10
#define SCREEN_ASKS 0x20

OptionScreen *gOptionScreen = NULL;

/* Shows and speaks the text of the entry or of the type. */
void OptionScreen_Say(void) {
    gOptionScreen->iconTime = 0;
    gOptionScreen->iconCell = 0;
    if (gOptionScreen->flags & SCREEN_TYPE) {
        gOptionScreen->text = gOptionScreen->choice + TEXT_TYPE;
    } else if (gOptionScreen->cursor == ENTRY_DEFAULTS) {
        gOptionScreen->text = TEXT_DEFAULTS;
    } else {
        gOptionScreen->text = gOptionScreen->cursor + TEXT_ENTRY;
    }
    ScreenVoice_Play(gOptionScreen->voiceTexts, OPTION_VOICE, OPTION_VOICE_2ND, 0, gOptionScreen->text);
}

#define SET_PICTURE(idx, texture, clut) gOptionScreen->picture[idx] = TEX_PICTURE(gOptionScreen->tex[texture], clut)

void OptionScreen_Init(s32 part) {
    s32 i;

    gOptionScreen = Mem_Alloc(sizeof(OptionScreen));
    memset(gOptionScreen, 0, sizeof(OptionScreen));
    gOptionScreen->file = ARCHIVE_PART(gOptionFile, part);
    gOptionScreen->archive = func_002B24C8(gOptionScreen->file, NULL, 0);
    for (i = 0; i < TEXTURES; i++) {
        s32 parts[TEXTURES] = { 16, 8, 9, 10, 11, 12, 13, 1, 2, 3, 4, 5, 6, 18, 15, 17, 19, 14, 22 };

        TexFile_Fix(&gOptionScreen->tex[i], ARCHIVE_PART(gOptionScreen->archive, parts[i]),
                    ARCHIVE_PART(gOptionScreen->archive, parts[i]));
    }
    SET_PICTURE(0, 10, 0);
    SET_PICTURE(1, 18, 0);
    SET_PICTURE(2, 18, 0);
    SET_PICTURE(3, 18, 0);
    SET_PICTURE(4, 13, 0);
    SET_PICTURE(5, 13, 1);
    SET_PICTURE(6, 14, 0);
    SET_PICTURE(7, 15, 0);
    SET_PICTURE(8, 1, 0);
    SET_PICTURE(9, 4, 0);
    SET_PICTURE(10, 15, 1);
    SET_PICTURE(11, 4, 1);
    SET_PICTURE(12, 5, 0);
    SET_PICTURE(13, 9, 0);
    SET_PICTURE(14, 11, 0);
    SET_PICTURE(15, 7, 0);
    SET_PICTURE(16, 12, 0);
    SET_PICTURE(17, 17, 0);
    SET_PICTURE(18, 16, 0);
    SET_PICTURE(19, 6, 0);
    SET_PICTURE(20, 16, 1);
    SET_PICTURE(21, 6, 1);
    SET_PICTURE(22, 2, 0);
    SET_PICTURE(23, 2, 1);
    SET_PICTURE(24, 8, 0);
    SET_PICTURE(25, 3, 0);
    Movie_Open(&gOptionScreen->movie, (u8 *)ARCHIVE_PART(gOptionScreen->archive, 7), gOptionScreen->picture);
    Movie_SetRate(&gOptionScreen->movie, 60);
    gOptionScreen->texts = ARCHIVE_PART(gOptionScreen->archive, 20);
    gOptionScreen->voiceTexts = ARCHIVE_PART(gOptionScreen->archive, 21);
    YesNo_Init(ARCHIVE_PART(gOptionScreen->archive, 23), gOptionScreen->texts);
    gOptionScreen->option = *SAVED_OPTION;
    gOptionScreen->text = -1;
    gOptionScreen->windowAlpha = 1.0f;
}

void OptionScreen_Term(void) {
    s32 i;

    YesNo_Term();
    for (i = 0; i < 1; i++) {
        Movie_Close(&gOptionScreen->movie);
    }
    Mem_Free(gOptionScreen->archive);
    Mem_Free(gOptionScreen);
}

void OptionScreen_Draw(void) {
    MovieRef ref;
    MovieRect rect;
    Movie *movie;
    s32 i;

    Picture_Draw((PictureTex *)gOptionScreen->tex[0], 0, 0x80);
    movie = &gOptionScreen->movie;
    Movie_FindClip(movie, "mc_textwindow", &ref);
    Movie_SetClipAlpha(movie, &ref, gOptionScreen->windowAlpha);
    ScreenText_DrawLines(movie, &ref, 0, 0, gOptionScreen->texts, gOptionScreen->text, 0);
    Movie_FindClip(movie, "mc_Guide_eye_b", &ref);
    ScreenEye_Update(movie, &ref, &gOptionScreen->eye, 1);
    Movie_FindClip(movie, "mc_Guide_mouth_b", &ref);
    ScreenMouth_Update(movie, &ref, &gOptionScreen->mouth, 3);
    for (i = 0; i < ENTRIES; i++) {
        char name[32];

        sprintf(name, "mc_text_%d", i + 1);
        Movie_FindClip(movie, name, &ref);
        rect.left = 0;
        rect.top = i * 32;
        rect.right = 512;
        rect.bottom = rect.top + 32;
        Movie_SetClipRect(movie, &ref, &rect);
        if (gOptionScreen->cursor == i) {
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
        } else {
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
        }
    }
    {
        s32 x[ENTRIES] = { 0, -42, 0, 64 };
        s32 y[ENTRIES] = { 0, 38, 76, 210 };

        rect.left = 0;
        rect.top = gOptionScreen->cursor * 32;
        rect.right = 512;
        rect.bottom = rect.top + 32;
        Movie_FindClip(movie, "mc_menu_text_on", &ref);
        Movie_SetClipRect(movie, &ref, &rect);
        Movie_FindClip(movie, "mc_menu_on", &ref);
        Movie_SetClipPos(movie, &ref, x[gOptionScreen->cursor], y[gOptionScreen->cursor]);
        if (gOptionScreen->flags & SCREEN_OPEN) {
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_STOP);
        } else {
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_PLAY);
        }
    }
    {
        char icons[ICONS][32] = { "mc_icon_type", "mc_icon_vibration", "mc_icon_layout" };

        for (i = 0; i < ICONS; i++) {
            rect.left = 0;
            rect.top = i * 64;
            rect.right = 64;
            rect.bottom = rect.top + 64;
            Movie_FindClip(movie, icons[i], &ref);
            if (!(gOptionScreen->flags & SCREEN_OPEN) && gOptionScreen->cursor == i) {
                Movie_StepClipRect(movie, &ref, &gOptionScreen->iconTime, &gOptionScreen->iconCell, &rect, 4, 1, 6);
            } else {
                Movie_SetClipRect(movie, &ref, &rect);
            }
        }
    }
    rect.left = 16;
    rect.top = 0;
    rect.right = 32;
    rect.bottom = 32;
    Movie_FindClip(movie, "mc_select_yajirushi_l", &ref);
    Movie_SetClipRect(movie, &ref, &rect);
    rect.left = 0;
    rect.top = gOptionScreen->choice * 40;
    rect.right = 512;
    rect.bottom = rect.top + 40;
    Movie_FindClip(movie, "mc_type_text", &ref);
    Movie_SetClipRect(movie, &ref, &rect);
    Movie_FindClip(movie, "mc_type_screenshot", &ref);
    Movie_SetClipAlpha(movie, &ref, gOptionScreen->pictureAlpha);
    if (gOptionScreen->flags & SCREEN_PICTURE_OUT) {
        Movie_SetClipClut(movie, &ref, gOptionScreen->lastChoice);
    } else {
        Movie_SetClipClut(movie, &ref, gOptionScreen->choice);
    }
    {
        char names[2][32] = { "mc_onoff_off_text_save", "mc_onoff_off_text_load" };

        for (i = 0; i < 2; i++) {
            rect.left = 0;
            rect.top = i * 64;
            rect.right = 256;
            rect.bottom = rect.top + 64;
            Movie_FindClip(movie, names[i], &ref);
            Movie_SetClipRect(movie, &ref, &rect);
            if (gOptionScreen->choice == i) {
                Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
                if (!(gOptionScreen->flags & SCREEN_VIBRATION)) {
                    f32 alpha = Movie_GetClipAlpha(movie, &ref);

                    Movie_FindClip(movie, "mc_onoff_on", &ref);
                    Movie_SetClipAlpha(movie, &ref, alpha);
                }
            } else {
                Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
            }
        }
    }
    rect.left = 0;
    rect.top = gOptionScreen->choice * 64;
    rect.right = 256;
    rect.bottom = rect.top + 64;
    Movie_FindClip(movie, "mc_onoff_on_text", &ref);
    Movie_SetClipRect(movie, &ref, &rect);
    Movie_FindClip(movie, "mc_onoff_on", &ref);
    Movie_SetClipPos(movie, &ref, gOptionScreen->choice == 1 ? 182 : 0, 0);
    {
        s32 left[TYPES] = { 0, 64, 0 };
        s32 top[TYPES] = { 32, 32, 64 };

        rect.left = left[gOptionScreen->option.screen.type];
        rect.top = top[gOptionScreen->option.screen.type];
        rect.right = rect.left + 64;
        rect.bottom = rect.top + 32;
        Movie_FindClip(movie, "mc_mini_icon_type", &ref);
        Movie_SetClipRect(movie, &ref, &rect);
    }
    rect.left = gOptionScreen->option.screen.vibration * 64;
    rect.top = 0;
    rect.right = rect.left + 64;
    rect.bottom = 32;
    Movie_FindClip(movie, "mc_mini_icon_vib", &ref);
    Movie_SetClipRect(movie, &ref, &rect);
    for (i = 0; i < 1; i++) {
        Movie_Draw(&gOptionScreen->movie);
    }
}

void OptionScreen_Step(void) {
    s32 i;

    if (gOptionScreen->flags & SCREEN_LAYOUT) {
        gOptionScreen->windowAlpha -= FADE_STEP;
        if (gOptionScreen->windowAlpha < 0.0f) {
            gOptionScreen->windowAlpha = 0.0f;
        }
    } else {
        gOptionScreen->windowAlpha += FADE_STEP;
        if (gOptionScreen->windowAlpha > 1.0f) {
            gOptionScreen->windowAlpha = 1.0f;
        }
    }
    if (gOptionScreen->flags & SCREEN_PICTURE_OUT) {
        gOptionScreen->pictureAlpha -= FADE_STEP;
        if (gOptionScreen->pictureAlpha < 0.0f) {
            gOptionScreen->pictureAlpha = 0.0f;
            gOptionScreen->flags &= ~SCREEN_PICTURE_OUT;
        }
    } else {
        gOptionScreen->pictureAlpha += FADE_STEP;
        if (gOptionScreen->pictureAlpha > 1.0f) {
            gOptionScreen->pictureAlpha = 1.0f;
        }
    }
    for (i = 0; i < 1; i++) {
        Movie_Step(&gOptionScreen->movie);
    }
}

/* The picture's place on the television changes at once. */
#define KEEP_CHANGE()                          \
    gGameWork->flags |= GAME_FLAG_UNSAVED;     \
    SAVED_OPTION->screen = gOptionScreen->option.screen

#define START_PICTURE_OUT()                              \
    if (!(gOptionScreen->flags & SCREEN_PICTURE_OUT)) {        \
        gOptionScreen->lastChoice = gOptionScreen->choice;     \
    }                                                    \
    gOptionScreen->flags |= SCREEN_PICTURE_OUT

void OptionScreen_Control(s32 *isOn) {
    if (!Movie_TakesPad(&gOptionScreen->movie)) {
        return;
    }
    if (gOptionScreen->flags & SCREEN_ASKS) {
        if (gOptionScreen->ask != ASK_OVER) {
            return;
        }
        if (gOptionScreen->answer > 0) {
            if (gOptionScreen->flags & SCREEN_LAYOUT) {
                gOptionScreen->option.screen.x = 0;
                gOptionScreen->option.screen.y = 0;
                KEEP_CHANGE();
            } else {
                gOptionScreen->option.screen.type = 0;
                gOptionScreen->option.screen.vibration = 0;
                gOptionScreen->option.screen.x = 0;
                gOptionScreen->option.screen.y = 0;
                KEEP_CHANGE();
            }
            gOptionScreen->flags ^= SCREEN_ASKS;
        } else {
            gOptionScreen->flags ^= SCREEN_ASKS;
        }
    } else if (gOptionScreen->flags & SCREEN_LAYOUT) {
        if (gPad[0].repeat & PAD_UP) {
            if (--gOptionScreen->option.screen.y < -LAYOUT_MAX) {
                gOptionScreen->option.screen.y = -LAYOUT_MAX;
            } else {
                PLAY_SE(SE_MOVE);
            }
            KEEP_CHANGE();
        } else if (gPad[0].repeat & PAD_DOWN) {
            if (++gOptionScreen->option.screen.y > LAYOUT_MAX) {
                gOptionScreen->option.screen.y = LAYOUT_MAX;
            } else {
                PLAY_SE(SE_MOVE);
            }
            KEEP_CHANGE();
        } else if (gPad[0].repeat & PAD_LEFT) {
            if (--gOptionScreen->option.screen.x < -LAYOUT_MAX) {
                gOptionScreen->option.screen.x = -LAYOUT_MAX;
            } else {
                PLAY_SE(SE_MOVE);
            }
            KEEP_CHANGE();
        } else if (gPad[0].repeat & PAD_RIGHT) {
            if (++gOptionScreen->option.screen.x > LAYOUT_MAX) {
                gOptionScreen->option.screen.x = LAYOUT_MAX;
            } else {
                PLAY_SE(SE_MOVE);
            }
            KEEP_CHANGE();
        } else if (gPad[0].pressed & PAD_START) {
            gOptionScreen->flags |= SCREEN_ASKS;
            gOptionScreen->ask = ASK_OPEN;
            YesNo_SetSmall(0);
            YesNo_Move(0);
            YesNo_SetChoice(1);
            gOptionScreen->answer = 0;
        } else if (gPad[0].pressed & PAD_TRIANGLE) {
            gOptionScreen->flags &= ~SCREEN_LAYOUT;
            Movie_GotoLabel(&gOptionScreen->movie, "fr_layout_out");
            PLAY_SE(SE_BACK);
            gOptionScreen->option.screen = SAVED_OPTION->screen;
        }
    } else if (gOptionScreen->flags & SCREEN_TYPE) {
        if (gPad[0].repeat & PAD_RIGHT) {
            START_PICTURE_OUT();
            if (++gOptionScreen->choice >= TYPES) {
                gOptionScreen->choice = 0;
            }
            PLAY_SE(SE_MOVE);
            OptionScreen_Say();
        } else if (gPad[0].repeat & PAD_LEFT) {
            START_PICTURE_OUT();
            if (--gOptionScreen->choice < 0) {
                gOptionScreen->choice = TYPES - 1;
            }
            PLAY_SE(SE_MOVE);
            OptionScreen_Say();
        } else if (gPad[0].pressed & PAD_CROSS) {
            gOptionScreen->option.screen.type = gOptionScreen->choice;
            gGameWork->flags |= GAME_FLAG_UNSAVED;
            gOptionScreen->flags &= ~SCREEN_TYPE;
            PLAY_SE(SE_OK);
            Movie_GotoLabel(&gOptionScreen->movie, "fr_type_out");
            OptionScreen_Say();
            SAVED_OPTION->screen = gOptionScreen->option.screen;
        } else if (gPad[0].pressed & PAD_TRIANGLE) {
            gOptionScreen->option.screen = SAVED_OPTION->screen;
            gOptionScreen->flags &= ~SCREEN_TYPE;
            Movie_GotoLabel(&gOptionScreen->movie, "fr_type_out");
            PLAY_SE(SE_BACK);
            OptionScreen_Say();
        }
    } else if (gOptionScreen->flags & SCREEN_VIBRATION) {
        if (gPad[0].repeat & PAD_RIGHT) {
            if (++gOptionScreen->choice >= 2) {
                gOptionScreen->choice = 0;
            }
            PLAY_SE(SE_MOVE);
        } else if (gPad[0].repeat & PAD_LEFT) {
            if (--gOptionScreen->choice < 0) {
                gOptionScreen->choice = 1;
            }
            PLAY_SE(SE_MOVE);
        } else if (gPad[0].pressed & PAD_CROSS) {
            gOptionScreen->option.screen.vibration = gOptionScreen->choice;
            gGameWork->flags |= GAME_FLAG_UNSAVED;
            gOptionScreen->flags &= ~SCREEN_VIBRATION;
            PLAY_SE(SE_OK);
            Movie_GotoLabel(&gOptionScreen->movie, "fr_vibration_out");
            OptionScreen_Say();
            SAVED_OPTION->screen = gOptionScreen->option.screen;
        } else if (gPad[0].pressed & PAD_TRIANGLE) {
            gOptionScreen->option.screen = SAVED_OPTION->screen;
            gOptionScreen->flags &= ~SCREEN_VIBRATION;
            Movie_GotoLabel(&gOptionScreen->movie, "fr_vibration_out");
            PLAY_SE(SE_BACK);
            OptionScreen_Say();
        }
    } else if (gPad[0].repeat & PAD_UP) {
        if (--gOptionScreen->cursor < 0) {
            gOptionScreen->cursor = ENTRIES - 1;
        }
        PLAY_SE(SE_MOVE);
        OptionScreen_Say();
    } else if (gPad[0].repeat & PAD_DOWN) {
        if (++gOptionScreen->cursor >= ENTRIES) {
            gOptionScreen->cursor = 0;
        }
        PLAY_SE(SE_MOVE);
        OptionScreen_Say();
    } else if (gPad[0].pressed & PAD_CROSS) {
        if (gOptionScreen->cursor == ENTRY_TYPE) {
            gOptionScreen->flags |= SCREEN_TYPE;
            gOptionScreen->choice = gOptionScreen->option.screen.type;
            Movie_GotoLabel(&gOptionScreen->movie, "fr_type_in");
            OptionScreen_Say();
        } else if (gOptionScreen->cursor == ENTRY_VIBRATION) {
            gOptionScreen->flags |= SCREEN_VIBRATION;
            gOptionScreen->choice = gOptionScreen->option.screen.vibration;
            Movie_GotoLabel(&gOptionScreen->movie, "fr_vibration_in");
        } else if (gOptionScreen->cursor == ENTRY_LAYOUT) {
            gOptionScreen->flags |= SCREEN_LAYOUT;
            Movie_GotoLabel(&gOptionScreen->movie, "fr_layout_in");
        } else if (gOptionScreen->cursor == ENTRY_DEFAULTS) {
            gOptionScreen->flags |= SCREEN_ASKS;
            gOptionScreen->ask = ASK_OPEN;
            YesNo_SetSmall(0);
            YesNo_Move(0);
            YesNo_SetChoice(1);
            gOptionScreen->answer = 0;
        }
        PLAY_SE(SE_OK);
    } else if (gPad[0].pressed & PAD_TRIANGLE) {
        *SAVED_OPTION = gOptionScreen->option;
        gOptionScreen->flags |= SCREEN_LEAVE;
        *isOn = 0;
        ScreenFade_Out(0, 0, 0);
        PLAY_SE(SE_BACK);
    }
}

/* The question whether to go back to the values at the start. */
void OptionScreen_Ask(void) {
    if (gOptionScreen->ask == ASK_OVER) {
        return;
    }
    switch (gOptionScreen->ask) {
        case ASK_OPEN:
            YesNo_SetQuestion(1);
            YesNo_Move(0);
            if (gOptionScreen->answer > 0) {
                if (--gOptionScreen->wait < 0) {
                    gOptionScreen->wait = ASK_WAIT;
                    gOptionScreen->ask = ASK_CLOSE;
                }
            } else if (gOptionScreen->answer < 0) {
                YesNo_SetChoice(1);
                gOptionScreen->wait = ASK_WAIT;
                gOptionScreen->ask = ASK_CLOSE;
            } else {
                gOptionScreen->answer = YesNo_Control(0);
                gOptionScreen->wait = ASK_WAIT_ANSWER;
            }
            break;
        case ASK_CLOSE:
            YesNo_SetQuestion(0);
            YesNo_Move(1);
            YesNo_Control(0);
            gOptionScreen->ask = ASK_CLOSING;
            break;
        case ASK_CLOSING:
            YesNo_Control(0);
            if (YesNo_IsClosed()) {
                gOptionScreen->ask = ASK_OVER;
            }
            break;
    }
    YesNo_SetMessage(MSG_DEFAULTS);
    YesNo_Draw(1);
}

s32 OptionScreen_Run(s32 part) {
    s32 isOn = 1;

    OptionScreen_Init(part);
    ScreenFade_In(0, 0, 0);
    while (1) {
        Gfx_ShowFrame();
        VifList_Send();
        Pad_Update();
        Sound_Update();
        ScreenFade_Update();
        OptionScreen_Step();
        OptionScreen_Draw();
        Text_Draw();
        OptionScreen_Ask();
        Text_Draw();
        ScreenFade_Draw();
        Gfx_WaitVsync();
        if (ScreenFade_IsInOver() && gOptionScreen->isGreeted == 0 && Movie_TakesPad(&gOptionScreen->movie)) {
            gOptionScreen->isGreeted = 1;
            OptionScreen_Say();
        }
        if (ScreenFade_IsOut()) {
            Voice_FadeOut();
        } else if (ScreenFade_IsOutOver() && (gOptionScreen->flags & SCREEN_LEAVE)) {
            break;
        } else if (gOptionScreen->ask == ASK_OVER) {
            OptionScreen_Control(&isOn);
        }
    }
    OptionScreen_Term();
    VifList_Reset();
    return isOn;
}
