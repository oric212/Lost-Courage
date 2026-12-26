#include "common.h"
#include "gfx/movie_parts.h"
#include "menu/option_screens.h"
#include "sys/adx.h"
#include "sys/spu_mem.h"

/* The options of the buttons: for each of two players what the buttons do, and the vibration. */

#define PLAYERS 2
#define TEXTURES 14
#define TYPES 5         /* the ready ones */
#define TYPE_CUSTOM 5   /* the player's own */
#define ENTRIES 3
#define NO_BUTTON (-1)

/* OptionButton.cursor */
#define ENTRY_TYPE 0
#define ENTRY_VIBRATION 1
#define ENTRY_DEFAULTS 2

/* Texts of the guide. */
#define TEXT_PLAYER 8
#define TEXT_ENTRY 10
#define TEXT_TYPE 13
#define TEXT_CUSTOM (TEXT_TYPE + TYPE_CUSTOM) /* this one is not spoken */
#define TEXT_VIBRATION 0x13
#define TEXT_NO_VIBRATION 0x14

#define OPTION_KIND_BUTTON 0x31 /* game's unk1C */

/* The buttons that can be set. */
enum { B_CIRCLE, B_CROSS, B_SQUARE, B_TRIANGLE, B_L1, B_L2, B_R1, B_R2, BUTTONS };

/* What each button does; the actions have the numbers of the buttons in some type (guess). */
typedef struct {
    s32 action[BUTTONS];
} ButtonSet; /* 0x20 */

/* The same part of the save data as Option (option_screens.h). */
typedef struct {
    s32 flags;                 /* OPTION_NO_VIBRATION_* */
    ButtonSet buttons[PLAYERS]; /* 0x04: the sets of the chosen types */
    ButtonSet custom[PLAYERS]; /* 0x44 */
    s32 type[PLAYERS];         /* 0x84 */
    s32 unk8C[8];
} ButtonOption; /* 0xAC */

/* Option.flags */
#define OPTION_NO_VIBRATION_1P 2
#define OPTION_NO_VIBRATION_2P 4

#undef SAVED_OPTION
#define SAVED_OPTION ((ButtonOption *)&gSaveData->flags)

typedef struct {
    u32 *file;
    u32 *archive;
    u32 *texts;
    u32 *voiceTexts;
    Movie movie;              /* 0x10 */
    ScreenTex *tex[TEXTURES]; /* 0x38 */
    MoviePic *picture[19];    /* 0x70 */
    s32 text;                 /* 0xBC */
    s32 flags;                /* 0xC0 */
    s32 player;
    s32 cursor;
    s32 types[TYPES][BUTTONS]; /* 0xCC */
    ButtonOption option;       /* 0x16C */
    u8 unk218[0x154];          /* as if the copy was meant to be larger */
    s32 button;                /* 0x36C: the one that is held to change it */
    s32 lastAction;            /* 0x370: what it did before */
    s32 isGreeted;
    s32 ask;  /* ASK_* */
    s32 wait;
    s32 answer; /* 0x380 */
} OptionButton; /* 0x384 */

/* OptionButton.flags */
#define BUTTON_OPEN 1 /* the player is chosen */
#define BUTTON_ASKS 2

OptionButton *gOptionButton = NULL;

#define SAY()                                                                                               \
    if (gOptionButton->text != TEXT_CUSTOM) {                                                               \
        ScreenVoice_Play(gOptionButton->voiceTexts, OPTION_VOICE, OPTION_VOICE_2ND, 0, gOptionButton->text); \
    } else {                                                                                                \
        ScreenVoice_Stop();                                                                                 \
    }

/* Shows and speaks the text of the player or of the entry. */
void OptionButton_Say(void) {
    if (gOptionButton->flags & BUTTON_OPEN) {
        gOptionButton->text = gOptionButton->cursor + TEXT_ENTRY;
    } else {
        gOptionButton->text = gOptionButton->player + TEXT_PLAYER;
    }
    SAY();
}

#define PART(n) ARCHIVE_PART(gOptionButton->archive, n)
#define SET_PICTURE(idx, texture, clut) \
    gOptionButton->picture[idx] = TEX_PICTURE(gOptionButton->tex[texture], clut)
#define SET_ACTION(button, value)            \
    case button:                             \
        gOptionButton->types[i][j] = value;  \
        break

void OptionButton_Init(s32 part) {
    s32 i;
    s32 j;

    gOptionButton = Mem_Alloc(sizeof(OptionButton));
    memset(gOptionButton, 0, sizeof(OptionButton));
    for (i = 0; i < TYPES; i++) {
        for (j = 0; j < BUTTONS; j++) {
            switch (i) {
                case 0:
                    switch (j) {
                        SET_ACTION(0, 2);
                        SET_ACTION(1, 1);
                        SET_ACTION(2, 0);
                        SET_ACTION(3, 3);
                        SET_ACTION(4, 4);
                        SET_ACTION(5, 5);
                        SET_ACTION(6, 6);
                        SET_ACTION(7, 7);
                    }
                    break;
                case 1:
                    switch (j) {
                        SET_ACTION(0, 3);
                        SET_ACTION(1, 2);
                        SET_ACTION(2, 0);
                        SET_ACTION(3, 1);
                        SET_ACTION(4, 4);
                        SET_ACTION(5, 5);
                        SET_ACTION(6, 6);
                        SET_ACTION(7, 7);
                    }
                    break;
                case 2:
                    switch (j) {
                        SET_ACTION(0, 2);
                        SET_ACTION(1, 0);
                        SET_ACTION(2, 1);
                        SET_ACTION(3, 3);
                        SET_ACTION(4, 6);
                        SET_ACTION(5, 7);
                        SET_ACTION(6, 4);
                        SET_ACTION(7, 5);
                    }
                    break;
                case 3:
                    switch (j) {
                        SET_ACTION(0, 3);
                        SET_ACTION(1, 2);
                        SET_ACTION(2, 0);
                        SET_ACTION(3, 1);
                        SET_ACTION(4, 6);
                        SET_ACTION(5, 4);
                        SET_ACTION(6, 7);
                        SET_ACTION(7, 5);
                    }
                    break;
                case 4:
                    switch (j) {
                        SET_ACTION(0, 5);
                        SET_ACTION(1, 7);
                        SET_ACTION(2, 4);
                        SET_ACTION(3, 6);
                        SET_ACTION(4, 2);
                        SET_ACTION(5, 1);
                        SET_ACTION(6, 0);
                        SET_ACTION(7, 3);
                    }
                    break;
            }
        }
    }
    gOptionButton->file = ARCHIVE_PART(gOptionFile, part);
    gOptionButton->archive = func_002B24C8(gOptionButton->file, NULL, 0);
    for (i = 0; i < TEXTURES; i++) {
        s32 parts[TEXTURES] = { 14, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 15 };

        TexFile_Fix(&gOptionButton->tex[i], PART(parts[i]), PART(parts[i]));
    }
    SET_PICTURE(0, 11, 0);
    SET_PICTURE(1, 13, 0);
    SET_PICTURE(2, 13, 1);
    SET_PICTURE(3, 3, 0);
    SET_PICTURE(4, 8, 0);
    SET_PICTURE(5, 4, 0);
    SET_PICTURE(6, 2, 0);
    SET_PICTURE(7, 9, 0);
    SET_PICTURE(8, 8, 1);
    SET_PICTURE(9, 9, 1);
    SET_PICTURE(10, 6, 0);
    SET_PICTURE(11, 5, 0);
    SET_PICTURE(12, 7, 0);
    SET_PICTURE(13, 12, 0);
    SET_PICTURE(14, 10, 0);
    SET_PICTURE(15, 10, 1);
    SET_PICTURE(16, 2, 1);
    SET_PICTURE(17, 12, 1);
    SET_PICTURE(18, 1, 0);
    Movie_Open(&gOptionButton->movie, (u8 *)PART(1), gOptionButton->picture);
    Movie_SetRate(&gOptionButton->movie, 60);
    gOptionButton->texts = PART(16);
    gOptionButton->voiceTexts = PART(17);
    YesNo_Init(PART(18), gOptionButton->texts);
    gOptionButton->button = NO_BUTTON;
    gOptionButton->option = *SAVED_OPTION;
    gOptionButton->text = -1;
}

void OptionButton_Term(void) {
    s32 i;

    YesNo_Term();
    for (i = 0; i < 1; i++) {
        Movie_Close(&gOptionButton->movie);
    }
    Mem_Free(gOptionButton->archive);
    Mem_Free(gOptionButton);
}

void OptionButton_Draw(void) {
    MovieRef ref;
    MovieRect rect;
    Movie *movie;
    s32 i;

    Picture_Draw((PictureTex *)gOptionButton->tex[0], 0, 0x80);
    movie = &gOptionButton->movie;
    Movie_FindClip(movie, "mc_textwindow", &ref);
    ScreenText_DrawLines(movie, &ref, 0, 0, gOptionButton->texts, gOptionButton->text, 0);
    for (i = 0; i < PLAYERS; i++) {
        char name[0x20];

        rect.left = 0;
        rect.top = i * 32;
        rect.right = 64;
        rect.bottom = rect.top + 32;
        sprintf(name, "mc_select_player_off_%dp", i + 1);
        Movie_FindClip(movie, name, &ref);
        if (gOptionButton->player == i) {
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
        } else {
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
            Movie_SetClipRect(movie, &ref, &rect);
        }
    }
    rect.left = gOptionButton->player * 64;
    rect.top = 0;
    rect.right = rect.left + 64;
    rect.bottom = 64;
    Movie_FindClip(movie, "mc_select_player_on", &ref);
    Movie_SetClipRect(movie, &ref, &rect);
    Movie_SetClipPos(movie, &ref, gOptionButton->player * 60, 0);
    if (gOptionButton->flags & BUTTON_OPEN) {
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_STOP);
    } else {
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_PLAY);
    }
    for (i = 0; i < ENTRIES; i++) {
        char name[0x20];

        rect.left = 0;
        rect.top = i * 32;
        rect.right = 256;
        rect.bottom = rect.top + 32;
        sprintf(name, "mc_text_%d", i + 1);
        Movie_FindClip(movie, name, &ref);
        if (gOptionButton->cursor == i && (gOptionButton->flags & BUTTON_OPEN)) {
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
        } else {
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
            Movie_SetClipRect(movie, &ref, &rect);
        }
    }
    rect.left = 0;
    rect.top = gOptionButton->cursor * 32;
    rect.right = 256;
    rect.bottom = rect.top + 32;
    Movie_FindClip(movie, "mc_menu_text_on", &ref);
    Movie_SetClipRect(movie, &ref, &rect);
    Movie_FindClip(movie, "mc_menu_on", &ref);
    if (gOptionButton->flags & BUTTON_OPEN) {
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
        Movie_SetClipPos(movie, &ref, gOptionButton->cursor == ENTRY_DEFAULTS ? 106 : 0, gOptionButton->cursor * 38);
    } else {
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
    }
    rect.left = 16;
    rect.top = 0;
    rect.right = 32;
    rect.bottom = 32;
    Movie_FindClip(movie, "mc_select_yajirushi_l", &ref);
    Movie_SetClipRect(movie, &ref, &rect);
    Movie_FindClip(movie, "mc_select_yajirushi_anime", &ref);
    if ((gOptionButton->flags & BUTTON_OPEN) && gOptionButton->cursor == ENTRY_TYPE) {
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
        Movie_SetClipPos(movie, &ref, 0, 0);
    } else if ((gOptionButton->flags & BUTTON_OPEN) && gOptionButton->cursor == ENTRY_VIBRATION) {
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
        Movie_SetClipPos(movie, &ref, 0, 38);
    } else {
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
    }
    rect.left = 0;
    rect.top = gOptionButton->option.type[gOptionButton->player] * 32;
    rect.right = 128;
    rect.bottom = rect.top + 32;
    Movie_FindClip(movie, "mc_controller_type", &ref);
    Movie_SetClipRect(movie, &ref, &rect);
    switch (gOptionButton->player) {
        case 0:
            rect.top = gOptionButton->option.flags & OPTION_NO_VIBRATION_1P ? 32 : 0;
            break;
        case 1:
            rect.top = gOptionButton->option.flags & OPTION_NO_VIBRATION_2P ? 32 : 0;
            break;
        default:
            rect.top = 0;
            break;
    }
    rect.left = 0;
    rect.right = 64;
    rect.bottom = rect.top + 32;
    if ((gOptionButton->flags & BUTTON_OPEN) && gOptionButton->cursor == ENTRY_VIBRATION) {
        Movie_FindClip(movie, "mc_vib_onoff", &ref);
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
        Movie_FindClip(movie, "mc_vib_onoff_on", &ref);
        Movie_SetClipRect(movie, &ref, &rect);
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
    } else {
        Movie_FindClip(movie, "mc_vib_onoff_on", &ref);
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
        Movie_FindClip(movie, "mc_vib_onoff", &ref);
        Movie_SetClipRect(movie, &ref, &rect);
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
    }
    rect.left = 48;
    rect.top = 0;
    rect.right = 96;
    rect.bottom = 160;
    Movie_FindClip(movie, "mc_button_mark", &ref);
    Movie_SetClipRect(movie, &ref, &rect);
    Movie_FindClip(movie, "mc_button_mark_on", &ref);
    if ((gOptionButton->flags & BUTTON_OPEN) && gOptionButton->cursor == ENTRY_TYPE &&
        gOptionButton->option.type[gOptionButton->player] == TYPE_CUSTOM) {
        if (gOptionButton->button != NO_BUTTON) {
            switch (gOptionButton->button) {
                case B_L2:
                    rect.left = 0;
                    rect.top = 0;
                    break;
                case B_L1:
                    rect.left = 0;
                    rect.top = 40;
                    break;
                case B_R2:
                    rect.left = 48;
                    rect.top = 0;
                    break;
                case B_R1:
                    rect.left = 48;
                    rect.top = 40;
                    break;
                case B_TRIANGLE:
                    rect.left = 0;
                    rect.top = 80;
                    break;
                case B_SQUARE:
                    rect.left = 0;
                    rect.top = 120;
                    break;
                case B_CIRCLE:
                    rect.left = 48;
                    rect.top = 80;
                    break;
                case B_CROSS:
                    rect.left = 48;
                    rect.top = 120;
                    break;
            }
            rect.right = rect.left + 48;
            rect.bottom = rect.top + 40;
            Movie_SetClipPos(movie, &ref, rect.left > 0 ? 180 : 0, rect.top);
            Movie_SetClipRect(movie, &ref, &rect);
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
            Movie_FindClip(movie, "mc_select_yajirushi_anime", &ref);
            Movie_SetClipPos(movie, &ref, rect.left > 0 ? 26 : -154, rect.top - 159);
        } else {
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
        }
    } else {
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
    }
    for (i = 0; i < BUTTONS; i++) {
        char name[0x20];
        s32 button;
        s32 action;

        sprintf(name, "mc_button_text%d", i);
        Movie_FindClip(movie, name, &ref);
        switch (i) {
            case 0:
                button = B_L2;
                break;
            case 1:
                button = B_L1;
                break;
            case 2:
                button = B_R2;
                break;
            case 3:
                button = B_R1;
                break;
            case 4:
                button = B_TRIANGLE;
                break;
            case 5:
                button = B_SQUARE;
                break;
            case 7:
                button = B_CROSS;
                break;
            case 6:
            default:
                button = B_CIRCLE;
                break;
        }
        if (gOptionButton->option.type[gOptionButton->player] == TYPE_CUSTOM) {
            action = gOptionButton->option.custom[gOptionButton->player].action[button];
        } else {
            action = gOptionButton->types[gOptionButton->option.type[gOptionButton->player]][button];
        }
        switch (action) {
            case 3:
                rect.left = 128;
                rect.top = 0;
                break;
            case 0:
                rect.left = 128;
                rect.top = 40;
                break;
            case 2:
                rect.left = 128;
                rect.top = 80;
                break;
            case 1:
                rect.left = 128;
                rect.top = 120;
                break;
            case 5:
                rect.left = 0;
                rect.top = 40;
                break;
            case 6:
                rect.left = 0;
                rect.top = 80;
                break;
            case 7:
                rect.left = 0;
                rect.top = 120;
                break;
            case 4:
            default:
                rect.left = 0;
                rect.top = 0;
                break;
        }
        rect.right = rect.left + 128;
        rect.bottom = rect.top + 40;
        Movie_SetClipRect(movie, &ref, &rect);
    }
    if ((gOptionButton->flags & BUTTON_OPEN) && gOptionButton->cursor == ENTRY_TYPE &&
        gOptionButton->option.type[gOptionButton->player] == TYPE_CUSTOM) {
        gOptionButton->picture[3] = NULL;
    } else {
        SET_PICTURE(3, 3, 0);
    }
    Movie_Draw(&gOptionButton->movie);
}

void OptionButton_Step(void) {
    s32 i;

    for (i = 0; i < 1; i++) {
        Movie_Step(&gOptionButton->movie);
    }
}

#define CUSTOM(button) gOptionButton->option.custom[gOptionButton->player].action[button]
#define TYPE() gOptionButton->option.type[gOptionButton->player]

void OptionButton_Control(s32 *isOn) {
    s32 i;

    if (gOptionButton->flags & BUTTON_ASKS) {
        if (gOptionButton->ask == ASK_OVER) {
            if (gOptionButton->answer > 0) {
                s32 j;

                if (gOptionButton->player == 0) {
                    gOptionButton->option.flags &= ~OPTION_NO_VIBRATION_1P;
                } else {
                    gOptionButton->option.flags &= ~OPTION_NO_VIBRATION_2P;
                }
                TYPE() = 0;
                for (j = 0; j < BUTTONS; j++) {
                    CUSTOM(j) = gOptionButton->types[0][j];
                }
                gGameWork->flags |= GAME_FLAG_UNSAVED;
                gOptionButton->flags ^= BUTTON_ASKS;
            } else {
                gOptionButton->flags ^= BUTTON_ASKS;
            }
        }
    } else if (!(gOptionButton->flags & BUTTON_OPEN)) {
        if (gPad[0].repeat & PAD_RIGHT) {
            gOptionButton->player++;
            if (gOptionButton->player >= PLAYERS) {
                gOptionButton->player = 0;
            }
            PLAY_SE(SE_MOVE);
            OptionButton_Say();
        } else if (gPad[0].repeat & PAD_LEFT) {
            gOptionButton->player--;
            if (gOptionButton->player < 0) {
                gOptionButton->player = PLAYERS - 1;
            }
            PLAY_SE(SE_MOVE);
            OptionButton_Say();
        } else if (gPad[0].pressed & PAD_CROSS) {
            gOptionButton->flags |= BUTTON_OPEN;
            PLAY_SE(SE_OK);
            gOptionButton->cursor = 0;
            OptionButton_Say();
        } else if (gPad[0].pressed & PAD_TRIANGLE) {
            for (i = 0; i < PLAYERS; i++) {
                if (gOptionButton->option.type[i] == TYPE_CUSTOM) {
                    memcpy(&gOptionButton->option.buttons[i], &gOptionButton->option.custom[i], sizeof(ButtonSet));
                } else {
                    s32 j;

                    for (j = 0; j < BUTTONS; j++) {
                        gOptionButton->option.buttons[i].action[j] =
                            gOptionButton->types[gOptionButton->option.type[i]][j];
                    }
                }
            }
            *SAVED_OPTION = gOptionButton->option;
            *isOn = 0;
            ScreenFade_Out(0, 0, 0);
            PLAY_SE(SE_BACK);
        }
    } else {
        if (gOptionButton->cursor == ENTRY_TYPE) {
            if (TYPE() == TYPE_CUSTOM) {
                if (gOptionButton->button == NO_BUTTON) {
                    if (gPad[0].pressed & PAD_L2) {
                        gOptionButton->button = B_L2;
                    } else if (gPad[0].pressed & PAD_L1) {
                        gOptionButton->button = B_L1;
                    } else if (gPad[0].pressed & PAD_R2) {
                        gOptionButton->button = B_R2;
                    } else if (gPad[0].pressed & PAD_R1) {
                        gOptionButton->button = B_R1;
                    } else if (gPad[0].pressed & PAD_TRIANGLE) {
                        gOptionButton->button = B_TRIANGLE;
                    } else if (gPad[0].pressed & PAD_SQUARE) {
                        gOptionButton->button = B_SQUARE;
                    } else if (gPad[0].pressed & PAD_CIRCLE) {
                        gOptionButton->button = B_CIRCLE;
                    } else if (gPad[0].pressed & PAD_CROSS) {
                        gOptionButton->button = B_CROSS;
                    } else {
                        gOptionButton->button = NO_BUTTON;
                    }
                    if (gOptionButton->button != NO_BUTTON) {
                        gOptionButton->lastAction = CUSTOM(gOptionButton->button);
                        PLAY_SE(SE_OK);
                        return;
                    }
                } else {
                    s32 isHeld = 0;

                    switch (gOptionButton->button) {
                        case B_L2:
                            isHeld = gPad[0].now & PAD_L2;
                            break;
                        case B_L1:
                            isHeld = gPad[0].now & PAD_L1;
                            break;
                        case B_R2:
                            isHeld = gPad[0].now & PAD_R2;
                            break;
                        case B_R1:
                            isHeld = gPad[0].now & PAD_R1;
                            break;
                        case B_TRIANGLE:
                            isHeld = gPad[0].now & PAD_TRIANGLE;
                            break;
                        case B_SQUARE:
                            isHeld = gPad[0].now & PAD_SQUARE;
                            break;
                        case B_CIRCLE:
                            isHeld = gPad[0].now & PAD_CIRCLE;
                            break;
                        case B_CROSS:
                            isHeld = gPad[0].now & PAD_CROSS;
                            break;
                    }
                    if (!isHeld) {
                        /* The button that did this before gets what the changed one did. */
                        for (i = 0; i < BUTTONS; i++) {
                            if (i != gOptionButton->button && CUSTOM(i) == CUSTOM(gOptionButton->button)) {
                                CUSTOM(i) = gOptionButton->lastAction;
                                break;
                            }
                        }
                        PLAY_SE(SE_OK);
                        gOptionButton->button = NO_BUTTON;
                    } else if (gOptionButton->button >= 0) {
                        if (gPad[0].repeat & PAD_RIGHT) {
                            if (++CUSTOM(gOptionButton->button) >= BUTTONS) {
                                CUSTOM(gOptionButton->button) = 0;
                            }
                            gGameWork->flags |= GAME_FLAG_UNSAVED;
                            PLAY_SE(SE_MOVE);
                            return;
                        } else if (gPad[0].repeat & PAD_LEFT) {
                            if (--CUSTOM(gOptionButton->button) < 0) {
                                CUSTOM(gOptionButton->button) = BUTTONS - 1;
                            }
                            gGameWork->flags |= GAME_FLAG_UNSAVED;
                            PLAY_SE(SE_MOVE);
                            return;
                        }
                    }
                    return;
                }
            }
            if (gPad[0].repeat & PAD_RIGHT) {
                TYPE()++;
                if (TYPE() > TYPE_CUSTOM) {
                    TYPE() = 0;
                }
                PLAY_SE(SE_MOVE);
                gGameWork->flags |= GAME_FLAG_UNSAVED;
                gOptionButton->text = TYPE() + TEXT_TYPE;
                SAY();
            } else if (gPad[0].repeat & PAD_LEFT) {
                TYPE()--;
                if (TYPE() < 0) {
                    TYPE() = TYPE_CUSTOM;
                }
                PLAY_SE(SE_MOVE);
                gGameWork->flags |= GAME_FLAG_UNSAVED;
                gOptionButton->text = TYPE() + TEXT_TYPE;
                SAY();
            }
        } else if (gOptionButton->cursor == ENTRY_VIBRATION) {
            if (gPad[0].repeat & (PAD_LEFT | PAD_RIGHT)) {
                if (gOptionButton->player == 0) {
                    gOptionButton->option.flags ^= OPTION_NO_VIBRATION_1P;
                    gGameWork->flags |= GAME_FLAG_UNSAVED;
                    gOptionButton->text =
                        gOptionButton->option.flags & OPTION_NO_VIBRATION_1P ? TEXT_NO_VIBRATION : TEXT_VIBRATION;
                    SAY();
                } else {
                    gOptionButton->option.flags ^= OPTION_NO_VIBRATION_2P;
                    gGameWork->flags |= GAME_FLAG_UNSAVED;
                    gOptionButton->text =
                        gOptionButton->option.flags & OPTION_NO_VIBRATION_2P ? TEXT_NO_VIBRATION : TEXT_VIBRATION;
                    SAY();
                }
                SAVED_OPTION->flags = gOptionButton->option.flags;
                PLAY_SE(SE_MOVE);
            }
        } else if (gOptionButton->cursor == ENTRY_DEFAULTS) {
            if (gPad[0].pressed & PAD_CROSS) {
                gOptionButton->flags |= BUTTON_ASKS;
                gOptionButton->ask = ASK_OPEN;
                YesNo_SetSmall(0);
                YesNo_Move(0);
                YesNo_SetChoice(1);
                gOptionButton->answer = 0;
            }
        }
        if (gPad[0].repeat & PAD_UP) {
            gOptionButton->cursor--;
            if (gOptionButton->cursor < 0) {
                gOptionButton->cursor = ENTRIES - 1;
            }
            PLAY_SE(SE_MOVE);
            OptionButton_Say();
        } else if (gPad[0].repeat & PAD_DOWN) {
            gOptionButton->cursor++;
            if (gOptionButton->cursor >= ENTRIES) {
                gOptionButton->cursor = 0;
            }
            PLAY_SE(SE_MOVE);
            OptionButton_Say();
        } else if (gPad[0].pressed & PAD_TRIANGLE) {
            gOptionButton->flags &= ~BUTTON_OPEN;
            PLAY_SE(SE_BACK);
        }
    }
}

/* The question whether to go back to the values at the start: the same as OptionScreen_Ask. */
void OptionButton_Ask(void) {
    if (gOptionButton->ask == ASK_OVER) {
        return;
    }
    switch (gOptionButton->ask) {
        case ASK_OPEN:
            YesNo_SetQuestion(1);
            YesNo_Move(0);
            if (gOptionButton->answer > 0) {
                if (--gOptionButton->wait < 0) {
                    gOptionButton->wait = ASK_WAIT;
                    gOptionButton->ask = ASK_CLOSE;
                }
            } else if (gOptionButton->answer < 0) {
                YesNo_SetChoice(1);
                gOptionButton->wait = ASK_WAIT;
                gOptionButton->ask = ASK_CLOSE;
            } else {
                gOptionButton->answer = YesNo_Control(0);
                gOptionButton->wait = ASK_WAIT_ANSWER;
            }
            break;
        case ASK_CLOSE:
            YesNo_SetQuestion(0);
            YesNo_Move(1);
            YesNo_Control(0);
            gOptionButton->ask = ASK_CLOSING;
            break;
        case ASK_CLOSING:
            YesNo_Control(0);
            if (YesNo_IsClosed()) {
                gOptionButton->ask = ASK_OVER;
            }
            break;
    }
    YesNo_SetMessage(MSG_DEFAULTS);
    YesNo_Draw(1);
}

s32 OptionButton_Run(s32 part) {
    s32 isOn = 1;

    OptionButton_Init(part);
    ScreenFade_In(0, 0, 0);
    while (1) {
        Gfx_ShowFrame();
        VifList_Send();
        Pad_Update();
        Sound_Update();
        ScreenFade_Update();
        OptionButton_Step();
        OptionButton_Draw();
        Text_Draw();
        OptionButton_Ask();
        Text_Draw();
        ScreenFade_Draw();
        Gfx_WaitVsync();
        if (ScreenFade_IsInOver() && !gOptionButton->isGreeted && Movie_TakesPad(&gOptionButton->movie)) {
            gOptionButton->isGreeted = 1;
            OptionButton_Say();
        }
        if (ScreenFade_IsOut()) {
            Voice_FadeOut();
        } else if (ScreenFade_IsOutOver()) {
            break;
        } else if (gOptionButton->ask == ASK_OVER) {
            OptionButton_Control(&isOn);
        }
    }
    OptionButton_Term();
    VifList_Reset();
    return isOn;
}

#define OPTION_FILE 12 /* number of the archive, counted from gGameWork->fileBase */
#define OPTION_BGM 0x3E2E
#define OPTION_BANK 0x33D2 /* sound effects */

/* Runs the screens of the options one after the other. */
s32 OptionMode_Run(void) {
    s32 isDone = 0;

    if (gOptionFile == NULL) {
        File_LoadStep(gGameWork->fileBase + OPTION_FILE, NULL, 1);
        while ((gOptionFile = (u32 *)File_LoadStep(0, NULL, 0)) == NULL) {
        }
    }
    func_00298158(0);
    Bgm_Play(OPTION_BGM);
    SpuMem_Push();
    Sound_LoadBank(OPTION_BANK, NULL);
    do {
        switch (gGameWork->unk1C) {
            case OPTION_KIND_MENU:
                if (!OptionMenu_Run(1)) {
                    isDone = 1;
                    gGameWork->unk1C = MENU_MODE_MAIN;
                }
                break;
            case OPTION_KIND_BUTTON:
                OptionButton_Run(2);
                gGameWork->unk1C = OPTION_KIND_MENU;
                break;
            case OPTION_KIND_SCREEN:
                OptionScreen_Run(3);
                gGameWork->unk1C = OPTION_KIND_MENU;
                break;
            case OPTION_KIND_SOUND:
                OptionSound_Run(4);
                gGameWork->unk1C = OPTION_KIND_MENU;
                break;
        }
    } while (!isDone);
    Adx_StopAll();
    Sound_FreeBank();
    SpuMem_Pop();
    Mem_Free(gOptionFile);
    gOptionFile = NULL;
    return 1;
}
