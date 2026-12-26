#include "common.h"
#include "menu/duel_rule.h"

/*
 * The rules of a duel: time, strength of the computer, items, referee and transformations. The left part of the screen
 * is the menu, the right part shows the values of the entry under the cursor.
 */

#define TEXTURES 17
#define ENTRIES 6

/* DuelRule.cursor */
#define ENTRY_TIME 0
#define ENTRY_LEVEL 1
#define ENTRY_ITEM 2
#define ENTRY_REFEREE 3
#define ENTRY_TRANSFORM 4
#define ENTRY_DEFAULTS 5

#define TIMES 5
#define LEVELS 5
#define REFEREES 6
#define PLAYERS 2
#define LEAVES 3

/* DuelRule.time, .cell */
#define ANIM_LINE 1
#define ANIM_SWORD 2
#define ANIM_LEAF 3
#define ANIMS 6

typedef struct {
    u32 *file;
    u32 *archive;
    u32 *voices;
    u32 *texts;
    Movie movie[2];           /* 0x10: behind, in front */
    ScreenTex *tex[TEXTURES]; /* 0x60 */
    MoviePic *picture[24];    /* 0xA4 */
    MoviePic *backPicture[2]; /* 0x104 */
    s32 flags;                /* 0x10C */
    s32 cursor;               /* 0x110 */
    s32 text;
    s32 rule;   /* 0x118: RULE_* of the entry */
    s32 choice; /* its value */
    s32 num;    /* 0x120: of its values */
    s32 wait;
    s32 isGreeted; /* 0x128 */
    s32 eye;
    s32 mouth;       /* 0x130 */
    s32 time[ANIMS]; /* 0x134 */
    s32 cell[ANIMS]; /* 0x14C */
    DuelRules rules; /* 0x164 */
    s32 ask;         /* 0x364: ASK_* */
    s32 askWait;
    s32 answer;
} DuelRule; /* 0x370 */

/* DuelRule.flags */
#define DUEL_RULE_LEAVE 2 /* never set (guess) */
#define DUEL_RULE_OPEN 4 /* the values of an entry take the buttons */
#define DUEL_RULE_PLAYERS 8 /* up and down choose the player */
#define DUEL_RULE_ASKS 0x10
#define DUEL_RULE_UPRIGHT 0x20 /* the values stand below each other */

/* The state of the window with a question. */
#define ASK_OVER 0
#define ASK_OPEN 1
#define ASK_CLOSE 2
#define ASK_CLOSING 3

#define ASK_WAIT 120
#define ASK_WAIT_ANSWER 12

#define MSG_DEFAULTS 0xF /* back to the values at the start? */

DuelRule *gDuelRule = NULL;

#define SET_PICTURE(idx, texture, clut) gDuelRule->picture[idx] = TEX_PICTURE(gDuelRule->tex[texture], clut)

void DuelRule_Init(s32 part) {
    s32 i;

    gDuelRule = Mem_Alloc(sizeof(DuelRule));
    memset(gDuelRule, 0, sizeof(DuelRule));
    gDuelRule->file = ARCHIVE_PART(gDuelFile, part);
    gDuelRule->archive = func_002B24C8(gDuelRule->file, NULL, 0);
    for (i = 0; i < TEXTURES; i++) {
        s32 parts[TEXTURES] = { 12, 16, 7, 5, 28, 23, 6, 13, 3, 22, 21, 26, 27, 20, 19, 24, 25 };

        TexFile_Fix(&gDuelRule->tex[i], ARCHIVE_PART(gDuelRule->archive, parts[i]),
                    ARCHIVE_PART(gDuelRule->archive, parts[i]));
    }
    SET_PICTURE(7, 4, 1);
    SET_PICTURE(0, 5, 0);
    SET_PICTURE(1, 6, 5);
    SET_PICTURE(2, 6, 0);
    SET_PICTURE(3, 6, 0);
    SET_PICTURE(4, 7, 0);
    SET_PICTURE(5, 7, 1);
    SET_PICTURE(6, 8, 0);
    SET_PICTURE(8, 9, 0);
    SET_PICTURE(9, 10, 0);
    SET_PICTURE(10, 9, 1);
    SET_PICTURE(11, 10, 1);
    SET_PICTURE(12, 11, 0);
    SET_PICTURE(13, 12, 0);
    SET_PICTURE(14, 12, 1);
    SET_PICTURE(15, 11, 1);
    SET_PICTURE(18, 11, 2);
    SET_PICTURE(19, 14, 2);
    SET_PICTURE(20, 14, 0);
    SET_PICTURE(21, 14, 1);
    SET_PICTURE(22, 15, 0);
    SET_PICTURE(23, 15, 1);
    gDuelRule->backPicture[0] = TEX_PICTURE(gDuelRule->tex[1], 0);
    gDuelRule->backPicture[1] = TEX_PICTURE(gDuelRule->tex[2], 0);
    Movie_Open(&gDuelRule->movie[1], (u8 *)ARCHIVE_PART(gDuelRule->archive, 18), gDuelRule->picture);
    Movie_SetRate(&gDuelRule->movie[1], 60);
    Movie_Open(&gDuelRule->movie[0], (u8 *)ARCHIVE_PART(gDuelRule->archive, 2), gDuelRule->backPicture);
    Movie_SetRate(&gDuelRule->movie[0], 60);
    gDuelRule->voices = ARCHIVE_PART(gDuelRule->archive, 17);
    gDuelRule->texts = ARCHIVE_PART(gDuelRule->archive, 30);
    YesNo_Init(ARCHIVE_PART(gDuelRule->archive, 33), gDuelRule->texts);
    gDuelRule->rules = *SAVED_RULES;
    gDuelRule->num = TIMES;
    gDuelRule->rule = RULE_TIME;
    gDuelRule->choice = gDuelRule->rules.value[gDuelRule->rule];
    for (i = 0; i < LEAVES; i++) {
        gDuelRule->time[ANIM_LEAF + i] = rand() % 4;
    }
    gDuelRule->text = 8;
}

void DuelRule_Term(void) {
    s32 i;

    YesNo_Term();
    for (i = 0; i < 2; i++) {
        Movie_Close(&gDuelRule->movie[i]);
    }
    Mem_Free(gDuelRule->archive);
    Mem_Free(gDuelRule);
}

/* Shows the value in the picture of the clip that marks the chosen one, as visible as the clip itself. */
#define MARK_VALUE(name)                    \
    Movie_FindClip(movie, name, &on);       \
    Movie_SetClipRect(movie, &on, &cell);   \
    Movie_SetClipAlpha(movie, &on, Movie_GetClipAlpha(movie, &ref))

void DuelRule_Draw(void) {
    MovieRef ref;
    Movie *movie;
    s32 i;
    s32 j; /* player */

    Picture_Draw((PictureTex *)gDuelRule->tex[0], 0, 0x80);
    movie = &gDuelRule->movie[1];
    Movie_FindClip(movie, "mcGuideEye", &ref);
    ScreenEye_Update(movie, &ref, &gDuelRule->eye, 1);
    Movie_FindClip(movie, "mcGuideMouth", &ref);
    ScreenMouth_Update(movie, &ref, &gDuelRule->mouth, 3);
    Movie_FindClip(movie, "mc_textwindow", &ref);
    ScreenText_DrawLines(movie, &ref, 0, 0, gDuelRule->texts, gDuelRule->text, 0);
    {
        s32 x[ENTRIES] = { 0, -2, 7, 14, 28, 0 };
        s32 y[ENTRIES] = { 0, 34, 67, 104, 138, 209 };

        Movie_FindClip(movie, "mc_menutext_onanime", &ref);
        Movie_SetClipPos(movie, &ref, x[gDuelRule->cursor], y[gDuelRule->cursor]);
        if (gDuelRule->flags & DUEL_RULE_OPEN) {
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_STOP);
            Movie_SetClipAlpha(movie, &ref, 0.85f);
        } else {
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_PLAY);
        }
    }
    {
        MovieRect rect = { 0, 0, 512, 32, 0 };

        rect.top = gDuelRule->cursor * 32;
        rect.bottom = gDuelRule->cursor * 32 + 32;
        Movie_FindClip(movie, "mc_menutext_on", &ref);
        Movie_SetClipRect(movie, &ref, &rect);
        {
            MovieRect rect = { 0, 0, 512, 32, 0 };

            Movie_FindClip(movie, "mc_menulineanime", &ref);
            Movie_ChangeClip(movie, &ref, gDuelRule->cursor == ENTRY_DEFAULTS ? MOVIE_CLIP_HIDE : MOVIE_CLIP_SHOW);
            if (!(gDuelRule->flags & DUEL_RULE_OPEN)) {
                Movie_StepClipRect(movie, &ref, &gDuelRule->time[ANIM_LINE], &gDuelRule->cell[ANIM_LINE], &rect, 1, 6, 2);
            }
        }
        {
            MovieRect rect = { 0, 0, 64, 64, 0 };

            Movie_FindClip(movie, "mc_sword", &ref);
            if (!(gDuelRule->flags & DUEL_RULE_OPEN)) {
                Movie_StepClipRect(movie, &ref, &gDuelRule->time[ANIM_SWORD], &gDuelRule->cell[ANIM_SWORD], &rect, 6, 1, 4);
            }
        }
        Movie_FindClip(movie, "mc_menu_plate_trun", &ref);
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_FLIP_X);
        rect = (MovieRect){ 0, 0, 512, 32, 0 };
        {
            char name[ENTRIES][255] = { "mc_menutext_time", "mc_menutext_level", "mc_menutext_item",
                                        "mc_menutext_referee", "mc_menutext_transform", "mc_menutext_default" };

            for (i = 0; i < ENTRIES; i++) {
                rect.top = i * 32;
                rect.bottom = i * 32 + 32;
                Movie_FindClip(movie, name[i], &ref);
                Movie_SetClipRect(movie, &ref, &rect);
                if (i == gDuelRule->cursor) {
                    Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
                    if (!(gDuelRule->flags & DUEL_RULE_OPEN)) {
                        MovieRef on;

                        Movie_FindClip(movie, "mc_menutext_onanime", &on);
                        Movie_SetClipAlpha(movie, &on, Movie_GetClipAlpha(movie, &ref));
                    }
                } else {
                    Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
                }
            }
        }
        {
            MovieRect cell;

            Movie_FindClip(movie, "mc_timemenu_onanime", &ref);
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
            Movie_FindClip(movie, "level_menu_on_anime", &ref);
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
            Movie_FindClip(movie, "mc_gauge_onanime", &ref);
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
            Movie_FindClip(movie, "mc_gauge_menu_on_stop", &ref);
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
            Movie_FindClip(movie, "mc_item_menu_onon", &ref);
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
            switch (gDuelRule->cursor) {
                case ENTRY_TIME: {
                    char name[TIMES][255] = { "mc_time_60", "mc_time_90", "mc_time_120", "mc_time_150", "mc_time_mugen" };

                    for (i = 0; i < gDuelRule->num; i++) {
                        cell.left = i * 64;
                        cell.top = 0;
                        cell.right = i * 64 + 64;
                        cell.bottom = 32;
                        Movie_FindClip(movie, name[i], &ref);
                        Movie_SetClipRect(movie, &ref, &cell);
                        if (i == gDuelRule->choice) {
                            MovieRef on;

                            MARK_VALUE("mc_timemenu_on");
                        }
                    }
                    Movie_FindClip(movie, "mc_timemenu_onanime", &ref);
                    Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
                    Movie_SetClipPos(movie, &ref, gDuelRule->choice * 40, 0);
                    break;
                }
                case ENTRY_LEVEL:
                case ENTRY_REFEREE: {
                    char name[REFEREES][255] = { "level_menu_off_veryeasy", "level_menu_off_easy", "level_menu_off_normal",
                                                 "level_menu_off_hard", "level_menu_off_veryhard",
                                                 "mc_referee_menu_off_ana3" };

                    for (i = 0; i < gDuelRule->num; i++) {
                        cell.left = 0;
                        cell.top = i * 32;
                        cell.right = 512;
                        cell.bottom = i * 32 + 32;
                        Movie_FindClip(movie, name[i], &ref);
                        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
                        Movie_SetClipRect(movie, &ref, &cell);
                        if (i == gDuelRule->choice) {
                            MovieRef on;

                            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
                            MARK_VALUE("level_menu_on");
                        }
                    }
                    Movie_FindClip(movie, "level_menu_on_anime", &ref);
                    Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
                    if (gDuelRule->cursor == ENTRY_REFEREE) {
                        Movie_SetClipPos(movie, &ref, -6, gDuelRule->choice * 40 - 20);
                    } else if (gDuelRule->cursor == ENTRY_LEVEL) {
                        Movie_SetClipPos(movie, &ref, 0, gDuelRule->choice * 40);
                    }
                    break;
                }
                case ENTRY_ITEM: {
                    char name[2][255] = { "item_menu_on", "item_menu_off" };

                    for (i = 0; i < gDuelRule->num; i++) {
                        cell.left = i * 64;
                        cell.top = 0;
                        cell.right = i * 64 + 64;
                        cell.bottom = 32;
                        Movie_FindClip(movie, name[i], &ref);
                        Movie_SetClipRect(movie, &ref, &cell);
                        if (i == gDuelRule->choice) {
                            MovieRef on;

                            MARK_VALUE("mc_item_menu_onon");
                        }
                    }
                    Movie_FindClip(movie, "mc_item_menu_onon", &ref);
                    Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
                    Movie_SetClipPos(movie, &ref, gDuelRule->choice * 80, 0);
                    break;
                }
                case ENTRY_TRANSFORM: {
                    char name1[2][255] = { "mc_transform_menu_on1", "mc_transform_menu_off1" };
                    char name2[2][255] = { "mc_transform_menu_on2", "mc_transform_menu_off2" };
                    s32 other = gDuelRule->rules.value[gDuelRule->rule == RULE_TRANSFORM_1 ? RULE_TRANSFORM_2
                                                                                            : RULE_TRANSFORM_1];

                    for (j = 0; j < PLAYERS; j++) {
                        for (i = 0; i < gDuelRule->num; i++) {
                            MovieRef on;

                            cell.left = i * 64;
                            cell.top = 0;
                            cell.right = i * 64 + 64;
                            cell.bottom = 32;
                            Movie_FindClip(movie, j != 0 ? name2[i] : name1[i], &ref);
                            Movie_SetClipRect(movie, &ref, &cell);
                            if (i == gDuelRule->choice && j == gDuelRule->rule - RULE_TRANSFORM_1) {
                                MARK_VALUE("mc_transform_menu_on");
                            }
                            if (i == other && j != gDuelRule->rule - RULE_TRANSFORM_1) {
                                MARK_VALUE("mc_item_menu_on_stop");
                            }
                        }
                        if (j == gDuelRule->rule - RULE_TRANSFORM_1) {
                            Movie_FindClip(movie, "mc_transform_menu_on", &ref);
                            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
                            Movie_SetClipPos(movie, &ref, gDuelRule->choice * 80, j * 73);
                        } else {
                            Movie_FindClip(movie, "mc_item_menu_on_stop", &ref);
                            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
                            Movie_SetClipPos(movie, &ref, other * 80, j * 73);
                        }
                        cell.left = 0;
                        cell.top = j * 64;
                        cell.right = 128;
                        cell.bottom = j * 64 + 64;
                        Movie_FindClip(movie, j != 0 ? "mc_gaugeplayer_2p" : "mc_gaugeplayer_1p", &ref);
                        Movie_SetClipRect(movie, &ref, &cell);
                    }
                    break;
                }
            }
        }
        movie = &gDuelRule->movie[0];
        {
            MovieRect rect = { 0, 0, 64, 64, 0 };
            char name[LEAVES][255] = { "mc_hapa_anime1", "mc_hapa_anime2", "mc_hapa_anime3" };

            for (i = 0; i < LEAVES; i++) {
                Movie_FindClip(movie, name[i], &ref);
                Movie_StepClipRect(movie, &ref, &gDuelRule->time[ANIM_LEAF + i], &gDuelRule->cell[ANIM_LEAF + i], &rect, 6,
                                   1, 4);
            }
        }
    }
    for (i = 0; i < 2; i++) {
        Movie_Draw(&gDuelRule->movie[i]);
    }
}

/* The cursor stands on another entry: says its text and shows its values. */
void DuelRule_SetEntry(void) {
    gDuelRule->text = gDuelRule->cursor + 8;
    if (gDuelRule->text >= 10) {
        gDuelRule->text++;
    }
    ScreenVoice_Play(gDuelRule->voices, DUEL_VOICE, DUEL_VOICE_2, 0, gDuelRule->text);
    switch (gDuelRule->cursor) {
        case ENTRY_TIME:
            gDuelRule->num = TIMES;
            gDuelRule->rule = RULE_TIME;
            gDuelRule->choice = gDuelRule->rules.value[gDuelRule->rule];
            break;
        case ENTRY_LEVEL:
            gDuelRule->num = LEVELS;
            gDuelRule->rule = RULE_LEVEL;
            gDuelRule->choice = gDuelRule->rules.value[gDuelRule->rule];
            SET_PICTURE(16, 13, 0);
            SET_PICTURE(17, 13, 1);
            break;
        case ENTRY_ITEM:
            gDuelRule->num = 2;
            gDuelRule->rule = RULE_ITEM;
            gDuelRule->choice = gDuelRule->rules.value[gDuelRule->rule];
            break;
        case ENTRY_REFEREE:
            gDuelRule->num = REFEREES;
            gDuelRule->rule = RULE_REFEREE;
            gDuelRule->choice = gDuelRule->rules.value[gDuelRule->rule];
            SET_PICTURE(16, 16, 0);
            SET_PICTURE(17, 16, 1);
            break;
        case ENTRY_TRANSFORM:
            gDuelRule->num = 2;
            gDuelRule->rule = RULE_TRANSFORM_1;
            gDuelRule->choice = gDuelRule->rules.value[gDuelRule->rule];
            break;
    }
}

void DuelRule_Step(void) {
    s32 i;

    for (i = 0; i < 2; i++) {
        Movie_Step(&gDuelRule->movie[i]);
    }
}

/* The values of the entry go away. */
#define CLOSE_ENTRY()                                                        \
    switch (gDuelRule->cursor) {                                             \
        case ENTRY_TIME:                                                     \
            Movie_GotoLabel(&gDuelRule->movie[1], "fr_time_out");            \
            break;                                                           \
        case ENTRY_LEVEL:                                                    \
            Movie_GotoLabel(&gDuelRule->movie[1], "fr_level_out");           \
            break;                                                           \
        case ENTRY_REFEREE:                                                  \
            Movie_GotoLabel(&gDuelRule->movie[1], "fr_referee_out");         \
            break;                                                           \
        case ENTRY_ITEM:                                                     \
            Movie_GotoLabel(&gDuelRule->movie[1], "fr_item_out");            \
            break;                                                           \
        case ENTRY_TRANSFORM:                                                \
            Movie_GotoLabel(&gDuelRule->movie[1], "fr_transform_out");       \
            break;                                                           \
    }

#define CLEAR_OPEN(se)                                                       \
    if (gDuelRule->flags & DUEL_RULE_PLAYERS) {                              \
        gDuelRule->flags ^= DUEL_RULE_PLAYERS;                               \
    }                                                                        \
    if (gDuelRule->flags & DUEL_RULE_UPRIGHT) {                              \
        gDuelRule->flags ^= DUEL_RULE_UPRIGHT;                               \
    }                                                                        \
    gDuelRule->flags ^= DUEL_RULE_OPEN;                                      \
    PLAY_SE(se)

void DuelRule_Control(s32 *isOn) {
    if (!Movie_TakesPad(&gDuelRule->movie[1])) {
        return;
    }
    if (gDuelRule->flags & DUEL_RULE_ASKS) {
        if (gDuelRule->ask != ASK_OVER) {
            return;
        }
        if (gDuelRule->answer > 0) {
            gDuelRule->rules.value[RULE_TIME] = 4;
            gDuelRule->rules.value[RULE_LEVEL] = 2;
            gDuelRule->rules.value[RULE_TRANSFORM_1] = 0;
            gDuelRule->rules.value[RULE_TRANSFORM_2] = 0;
            gDuelRule->rules.value[RULE_ITEM] = 1;
            gDuelRule->rules.value[RULE_REFEREE] = 1;
            *SAVED_RULES = gDuelRule->rules;
            gGameWork->flags |= GAME_FLAG_UNSAVED;
            gDuelRule->flags ^= DUEL_RULE_ASKS;
        } else {
            gDuelRule->flags ^= DUEL_RULE_ASKS;
        }
    } else if (gDuelRule->flags & DUEL_RULE_OPEN) {
        if (gPad[0].repeat & (gDuelRule->flags & DUEL_RULE_UPRIGHT ? PAD_UP : PAD_LEFT)) {
            gDuelRule->choice--;
            if (gDuelRule->choice < 0) {
                gDuelRule->choice = gDuelRule->num - 1;
            }
            PLAY_SE(SE_MOVE);
        } else if (gPad[0].repeat & (gDuelRule->flags & DUEL_RULE_UPRIGHT ? PAD_DOWN : PAD_RIGHT)) {
            gDuelRule->choice++;
            if (gDuelRule->choice >= gDuelRule->num) {
                gDuelRule->choice = 0;
            }
            PLAY_SE(SE_MOVE);
        } else if (gPad[0].pressed & PAD_CROSS) {
            gDuelRule->rules.value[gDuelRule->rule] = gDuelRule->choice;
            *SAVED_RULES = gDuelRule->rules;
            CLOSE_ENTRY();
            CLEAR_OPEN(SE_OK);
        } else if (gPad[0].pressed & PAD_TRIANGLE) {
            CLOSE_ENTRY();
            gDuelRule->choice = gDuelRule->rules.value[gDuelRule->rule];
            CLEAR_OPEN(SE_BACK);
        } else if (gDuelRule->flags & DUEL_RULE_PLAYERS) {
            if (gPad[0].repeat & (PAD_UP | PAD_DOWN)) {
                gDuelRule->rules.value[gDuelRule->rule] = gDuelRule->choice;
                if (gDuelRule->rule == RULE_TRANSFORM_1) {
                    gDuelRule->rule = RULE_TRANSFORM_2;
                } else {
                    gDuelRule->rule--;
                }
                gDuelRule->choice = gDuelRule->rules.value[gDuelRule->rule];
                PLAY_SE(SE_MOVE);
            }
        }
    } else if (gPad[0].repeat & PAD_UP) {
        gDuelRule->cursor--;
        if (gDuelRule->cursor < 0) {
            gDuelRule->cursor = ENTRIES - 1;
        }
        DuelRule_SetEntry();
        PLAY_SE(SE_MOVE);
    } else if (gPad[0].repeat & PAD_DOWN) {
        gDuelRule->cursor++;
        if (gDuelRule->cursor >= ENTRIES) {
            gDuelRule->cursor = 0;
        }
        DuelRule_SetEntry();
        PLAY_SE(SE_MOVE);
    } else if (gPad[0].pressed & PAD_CROSS) {
        switch (gDuelRule->cursor) {
            case ENTRY_TIME:
                Movie_GotoLabel(&gDuelRule->movie[1], "fr_time_in");
                break;
            case ENTRY_LEVEL:
                Movie_GotoLabel(&gDuelRule->movie[1], "fr_level_in");
                gDuelRule->flags |= DUEL_RULE_UPRIGHT;
                break;
            case ENTRY_REFEREE:
                Movie_GotoLabel(&gDuelRule->movie[1], "fr_referee_in");
                gDuelRule->flags |= DUEL_RULE_UPRIGHT;
                break;
            case ENTRY_ITEM:
                Movie_GotoLabel(&gDuelRule->movie[1], "fr_item_in");
                break;
            case ENTRY_TRANSFORM:
                Movie_GotoLabel(&gDuelRule->movie[1], "fr_transform_in");
                break;
        }
        if (gDuelRule->cursor == ENTRY_DEFAULTS) {
            gDuelRule->flags |= DUEL_RULE_ASKS;
            gDuelRule->ask = ASK_OPEN;
            YesNo_SetSmall(0);
            YesNo_Move(0);
            YesNo_SetChoice(1);
            gDuelRule->answer = 0;
        } else {
            if (gDuelRule->cursor == ENTRY_TRANSFORM) {
                gDuelRule->flags |= DUEL_RULE_PLAYERS;
            }
            gDuelRule->flags |= DUEL_RULE_OPEN;
        }
        PLAY_SE(SE_OK);
    } else if (gPad[0].pressed & PAD_TRIANGLE) {
        ScreenFade_Out(0, 0, 0);
        *isOn = 0;
        PLAY_SE(SE_BACK);
    }
}

/* The question whether to go back to the values at the start. */
void DuelRule_Ask(void) {
    if (gDuelRule->ask == ASK_OVER) {
        return;
    }
    switch (gDuelRule->ask) {
        case ASK_OPEN:
            YesNo_SetQuestion(1);
            YesNo_Move(0);
            if (gDuelRule->answer > 0) {
                if (--gDuelRule->askWait < 0) {
                    gDuelRule->askWait = ASK_WAIT;
                    gDuelRule->ask = ASK_CLOSE;
                }
            } else if (gDuelRule->answer < 0) {
                YesNo_SetChoice(1);
                gDuelRule->askWait = ASK_WAIT;
                gDuelRule->ask = ASK_CLOSE;
            } else {
                gDuelRule->answer = YesNo_Control(0);
                gDuelRule->askWait = ASK_WAIT_ANSWER;
            }
            break;
        case ASK_CLOSE:
            YesNo_SetQuestion(0);
            YesNo_Move(1);
            YesNo_Control(0);
            gDuelRule->ask = ASK_CLOSING;
            break;
        case ASK_CLOSING:
            YesNo_Control(0);
            if (YesNo_IsClosed()) {
                gDuelRule->ask = ASK_OVER;
            }
            break;
    }
    YesNo_SetMessage(MSG_DEFAULTS);
    YesNo_Draw(1);
}

s32 DuelRule_Run(s32 part) {
    s32 isOn = 1;

    DuelRule_Init(part);
    ScreenFade_In(0, 0, 0);
    while (1) {
        Gfx_ShowFrame();
        VifList_Send();
        Pad_Update();
        Sound_Update();
        ScreenFade_Update();
        DuelRule_Step();
        DuelRule_Draw();
        Text_Draw();
        DuelRule_Ask();
        Text_Draw();
        ScreenFade_Draw();
        Gfx_WaitVsync();
        if (ScreenFade_IsInOver() && gDuelRule->isGreeted == 0 && Movie_TakesPad(&gDuelRule->movie[1])) {
            gDuelRule->isGreeted = 1;
            ScreenVoice_Play(gDuelRule->voices, DUEL_VOICE, DUEL_VOICE_2, 0, gDuelRule->text);
        }
        if (ScreenFade_IsOut()) {
            Voice_FadeOut();
        } else if (ScreenFade_IsOutOver()) {
            break;
        } else if (gDuelRule->flags & DUEL_RULE_LEAVE) {
            if (gDuelRule->wait-- == 0) {
                ScreenFade_Out(0, 0, 0);
            }
        } else if (gDuelRule->ask == ASK_OVER) {
            DuelRule_Control(&isOn);
        }
    }
    DuelRule_Term();
    VifList_Reset();
    return isOn;
}
