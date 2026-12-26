#include "common.h"
#include "battle/screen_fade.h"
#include "gfx/gfx_frame.h"
#include "menu/menu_files.h"
#include "menu/tour.h"
#include "screen/screen_line.h"
#include "sys/file.h"
#include "sys/lib.h"
#include "sys/pad.h"
#include "sys/sound.h"
#include "sys/vif_list.h"

/* The menu of the tournaments: which one, how hard, how many players. It also shows what was won so far. */

#define KINDS 3
#define LEVELS 4
#define PLAYERS_MAX 8
#define NAME_SIZE 0xFF

/* The moving pictures. */
enum { ANIM_BACK, ANIM_1, ANIM_TITLE, ANIM_MENU, ANIMS };

typedef struct {
    u32 *file;
    u32 *archive;
    u32 *voiceTexts;
    u32 *texts;
    Movie movie[ANIMS];        /* 0x10 */
    MoviePic *pictureMenu[25]; /* 0xB0 */
    MoviePic *pictureBack[3];  /* 0x114 */
    MoviePic *pictureTitle[2]; /* 0x120 */
    MoviePic *picture[3];      /* 0x128 */
    s32 flags;                 /* 0x134 */
    s32 kind;                  /* TOUR_..., the cursor */
    s32 level;
    s32 players; /* 0x140 */
    s32 text;
    s32 leaveStep; /* LEAVE_... */
    s32 kinds;     /* how many there are to choose from */
    s32 levels;    /* 0x150 */
    s32 time;
    s32 isGreeted;
    f32 scroll;
    s32 eye; /* 0x160 */
    s32 mouth;
    s32 playersX; /* where the number and its arrows are */
    s32 arrowX;
    SaveTour save; /* 0x170 */
} TourMenu; /* 0x370 */

/* TourMenu.flags */
#define MENU_CHOSEN 1 /* guess */
#define MENU_LEAVE 2
#define MENU_LEVEL 4   /* the level is being chosen */
#define MENU_PLAYERS 8 /* the number of players */
#define MENU_HAS_KIND(n) (0x10 << (n))
#define MENU_RECORD 0x100 /* what was won is shown */
#define MENU_SAY_RECORD 0x200
#define MENU_HAS_LEVEL(n) (0x400 << (n))
#define MENU_FADE 0x4000 /* the last movie has ended */
#define MENU_NO_ARROWS 0x8000

/* TourMenu.leaveStep */
#define LEAVE_NOT 0
#define LEAVE_SPEAK 1
#define LEAVE_WAIT 2
#define LEAVE_GO 3

/* Texts of the guide. */
#define TEXT_KIND 2
#define TEXT_PLAYERS 5
#define TEXT_START 6
#define TEXT_RECORD 14
#define TEXT_ZENI 15 /* three, by the money that was won */

/* The save data's entries that open the further tournaments and levels. */
#define SAVE_KINDS 203
#define SAVE_LEVELS 205

#define SE_MOVE 0
#define SE_OK 1
#define SE_BACK 2
#define PLAY_SE(se) Sound_Play(0, se, 0x40, 0x40, 1)

TourMenu *gTourMenu = NULL;

s64 func_00339410(void);
void Text_Draw(void);
void Bgm_FadeOut(void);
void Voice_FadeOut(void);
s32 Voice_GetStat(void);
void ScreenVoice_Play(u32 *archive, s32 voice, s32 voice2, s32 part, s32 idx);
void ScreenEye_Update(Movie *movie, MovieRef *ref, s32 *frame, s32 first);
void ScreenMouth_Update(Movie *movie, MovieRef *ref, s32 *frame, s32 first);
void ScreenText_DrawLines(Movie *movie, MovieRef *ref, s32 dx, s32 dy, u32 *archive, s32 idx, s32 isWide);
void ScreenText_DrawNumber(Movie *movie, MovieRef *ref, s32 dx, s32 dy, s32 value, s32 align);

#define LOAD_TEX(part)                                          \
    tex = (ScreenTex *)ARCHIVE_PART(gTourMenu->archive, part); \
    TexFile_Fix(&tex, (u32 *)tex, (u32 *)tex)

#define SAY() ScreenVoice_Play(gTourMenu->voiceTexts, 0x342E, 0x3847, 0, gTourMenu->text)

void TourMenu_Init(s32 part) {
    ScreenTex *tex = NULL;
    s32 i;

    gTourMenu = Mem_Alloc(sizeof(TourMenu));
    memset(gTourMenu, 0, sizeof(TourMenu));
    gTourMenu->file = ARCHIVE_PART(gTourFile, part);
    gTourMenu->archive = func_002B24C8(gTourMenu->file, NULL, 0);
    LOAD_TEX(22);
    gTourMenu->pictureMenu[22] = TEX_PICTURE(tex, 0);
    LOAD_TEX(21);
    gTourMenu->pictureMenu[21] = TEX_PICTURE(tex, 0);
    gTourMenu->pictureMenu[23] = TEX_PICTURE(tex, 1);
    LOAD_TEX(20);
    gTourMenu->pictureMenu[20] = TEX_PICTURE(tex, 0);
    LOAD_TEX(6);
    gTourMenu->pictureMenu[16] = TEX_PICTURE(tex, 0);
    gTourMenu->pictureMenu[18] = TEX_PICTURE(tex, 1);
    LOAD_TEX(5);
    gTourMenu->pictureMenu[19] = TEX_PICTURE(tex, 0);
    gTourMenu->pictureMenu[17] = TEX_PICTURE(tex, 1);
    LOAD_TEX(16);
    gTourMenu->pictureMenu[14] = TEX_PICTURE(tex, 0);
    LOAD_TEX(15);
    gTourMenu->pictureMenu[15] = TEX_PICTURE(tex, 0);
    LOAD_TEX(9);
    gTourMenu->pictureMenu[10] = TEX_PICTURE(tex, 0);
    LOAD_TEX(8);
    gTourMenu->pictureMenu[12] = TEX_PICTURE(tex, 0);
    gTourMenu->pictureMenu[11] = TEX_PICTURE(tex, 1);
    LOAD_TEX(4);
    gTourMenu->pictureMenu[4] = TEX_PICTURE(tex, 0);
    LOAD_TEX(17);
    gTourMenu->pictureMenu[3] = TEX_PICTURE(tex, 0);
    gTourMenu->pictureMenu[2] = TEX_PICTURE(tex, 1);
    LOAD_TEX(18);
    ScreenLine_Init(ARCHIVE_PART(gTourMenu->archive, 38), TEX_PICTURE(tex, 0));
    LOAD_TEX(12);
    gTourMenu->pictureMenu[0] = TEX_PICTURE(tex, 0);
    LOAD_TEX(10);
    gTourMenu->pictureMenu[1] = TEX_PICTURE(tex, 0);
    LOAD_TEX(11);
    gTourMenu->pictureMenu[5] = TEX_PICTURE(tex, 0);
    gTourMenu->pictureMenu[6] = TEX_PICTURE(tex, 1);
    LOAD_TEX(7);
    gTourMenu->pictureMenu[7] = TEX_PICTURE(tex, 0);
    gTourMenu->pictureMenu[8] = TEX_PICTURE(tex, 0);
    gTourMenu->pictureMenu[9] = TEX_PICTURE(tex, 0);
    LOAD_TEX(39);
    gTourMenu->pictureMenu[13] = TEX_PICTURE(tex, 0);
    Movie_Open(&gTourMenu->movie[ANIM_MENU], (u8 *)ARCHIVE_PART(gTourMenu->archive, 1), gTourMenu->pictureMenu);
    Movie_SetRate(&gTourMenu->movie[ANIM_MENU], 60);
    LOAD_TEX(2);
    gTourMenu->pictureBack[1] = TEX_PICTURE(tex, 0);
    gTourMenu->pictureBack[2] = TEX_PICTURE(tex, 1);
    gTourMenu->pictureBack[0] = TEX_PICTURE(tex, 2);
    Movie_Open(&gTourMenu->movie[ANIM_BACK], (u8 *)ARCHIVE_PART(gTourMenu->archive, 3), gTourMenu->pictureBack);
    Movie_SetRate(&gTourMenu->movie[ANIM_BACK], 60);
    LOAD_TEX(13);
    gTourMenu->pictureTitle[0] = TEX_PICTURE(tex, 0);
    gTourMenu->pictureTitle[1] = TEX_PICTURE(tex, 1);
    Movie_Open(&gTourMenu->movie[ANIM_TITLE], (u8 *)ARCHIVE_PART(gTourMenu->archive, 14), gTourMenu->pictureTitle);
    Movie_SetRate(&gTourMenu->movie[ANIM_TITLE], 60);
    LOAD_TEX(31);
    gTourMenu->picture[0] = TEX_PICTURE(tex, 0);
    gTourMenu->picture[1] = TEX_PICTURE(tex, 2);
    gTourMenu->picture[2] = TEX_PICTURE(tex, 1);
    Movie_Open(&gTourMenu->movie[ANIM_1], (u8 *)ARCHIVE_PART(gTourMenu->archive, 32), gTourMenu->picture);
    Movie_SetRate(&gTourMenu->movie[ANIM_1], 60);
    gTourMenu->voiceTexts = ARCHIVE_PART(gTourMenu->archive, 19);
    gTourMenu->texts = ARCHIVE_PART(gTourMenu->archive, 33);
    if (SAVE_TOUR.rank >= 4) {
        srand((s32)func_00339410());
        if (rand() & 1) {
            gTourMenu->text = 1;
        } else {
            gTourMenu->text = 0;
        }
    } else {
        gTourMenu->text = 0;
    }
    gTourMenu->players = 1;
    gTourMenu->kind = TOUR->kind;
    gTourMenu->save = SAVE_TOUR;
    gTourMenu->flags |= MENU_HAS_KIND(0);
    for (i = 0; i < KINDS - 1; i++) {
        if (gSaveData->unk24C0[SAVE_KINDS + i].unk2 != 0) {
            gTourMenu->flags |= MENU_HAS_KIND(1) << i;
        }
    }
    for (i = 0; i < KINDS; i++) {
        if (gTourMenu->flags & MENU_HAS_KIND(i)) {
            gTourMenu->kinds++;
        }
    }
    gTourMenu->flags |= MENU_HAS_LEVEL(0) | MENU_HAS_LEVEL(1);
    for (i = 0; i < LEVELS - 2; i++) {
        if (gSaveData->unk24C0[SAVE_LEVELS + i].unk2 != 0) {
            gTourMenu->flags |= MENU_HAS_LEVEL(2) << i;
        }
    }
    for (i = 0; i < LEVELS; i++) {
        if (gTourMenu->flags & MENU_HAS_LEVEL(i)) {
            gTourMenu->levels++;
        }
    }
    gTourMenu->playersX = -50;
    gTourMenu->arrowX = 20;
}

void TourMenu_Term(void) {
    s32 i;

    ScreenLine_Term();
    for (i = 0; i < ANIMS; i++) {
        Movie_Close(&gTourMenu->movie[i]);
    }
    Mem_Free(gTourMenu->archive);
    Mem_Free(gTourMenu);
}

#define SET_RECT(l, t, w, h)       \
    rect.top = (t);                \
    rect.bottom = rect.top + (h);  \
    rect.left = (l);               \
    rect.right = rect.left + (w)

/* A clip that shows the chosen entry gets the brightness of the entry's own, which is hidden. */
#define SHOW_CHOSEN(isChosen, name)                                        \
    if (isChosen) {                                                        \
        MovieRef chosen;                                                   \
                                                                           \
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);                    \
        Movie_FindClip(movie, name, &chosen);                              \
        Movie_SetClipAlpha(movie, &chosen, Movie_GetClipAlpha(movie, &ref)); \
    } else {                                                               \
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);                    \
    }

void TourMenu_Draw(void) {
    MovieRef ref;
    MovieRect rect;
    Movie *movie;
    s32 i;

    movie = &gTourMenu->movie[ANIM_MENU];
    Movie_FindClip(movie, "mc_Guide_Eye", &ref);
    ScreenEye_Update(movie, &ref, &gTourMenu->eye, 1);
    Movie_FindClip(movie, "mc_Guide_Mouth", &ref);
    ScreenMouth_Update(movie, &ref, &gTourMenu->mouth, 3);
    Movie_FindClip(movie, "mc_textwindow", &ref);
    ScreenText_DrawLines(movie, &ref, 0, 0, gTourMenu->texts, gTourMenu->text, 1);
    {
        char names[KINDS][NAME_SIZE] = { "mc_tenkaiti", "mc_cellgame", "mc_tenkaiti_dai" };

        for (i = 0; i < KINDS; i++) {
            Movie_FindClip(movie, names[i], &ref);
            if (gTourMenu->flags & MENU_HAS_KIND(i)) {
                SET_RECT(0, i * 32, 256, 32);
            } else {
                SET_RECT(0, 96, 256, 32);
            }
            Movie_SetClipRect(movie, &ref, &rect);
            SHOW_CHOSEN(i == gTourMenu->kind, "mc_som_moji_on");
        }
    }
    {
        char names[KINDS][NAME_SIZE] = { "mc_image_t", "mc_image_c", "mc_image_t_d" };

        for (i = 0; i < KINDS; i++) {
            Movie_FindClip(movie, names[i], &ref);
            if (gTourMenu->flags & MENU_HAS_KIND(i)) {
                SET_RECT(i % 2 * 128, i / 2 * 64, 128, 64);
            } else {
                SET_RECT(128, 64, 128, 64);
            }
            Movie_SetClipRect(movie, &ref, &rect);
        }
    }
    SET_RECT(0, gTourMenu->kind * 32, 256, 32);
    Movie_FindClip(movie, "mc_com_moji_on", &ref);
    Movie_SetClipRect(movie, &ref, &rect);
    Movie_FindClip(movie, "mc_som_moji_on", &ref);
    Movie_SetClipPos(movie, &ref, 0, gTourMenu->kind * 60);
    if (gTourMenu->flags & MENU_LEVEL) {
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
    } else {
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
    }
    SET_RECT(gTourMenu->kind % 2 * 128, gTourMenu->kind / 2 * 64, 128, 64);
    Movie_FindClip(movie, "mc_image_select", &ref);
    Movie_SetClipRect(movie, &ref, &rect);
    SET_RECT(0, gTourMenu->kind * 32, 256, 32);
    Movie_FindClip(movie, "mc_select_text", &ref);
    Movie_SetClipRect(movie, &ref, &rect);
    {
        char names[LEVELS][NAME_SIZE] = { "mc_clear_mark_1", "mc_clear_mark_2", "mc_clear_mark_3", "mc_clear_mark_4" };

        for (i = 0; i < LEVELS; i++) {
            s32 bit;

            Movie_FindClip(movie, names[i], &ref);
            bit = 1 << (gTourMenu->kind * 4 + i);
            if (SAVE_TOUR.won & bit) {
                Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
            } else {
                Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
            }
        }
    }
    {
        char names[LEVELS][NAME_SIZE] = { "mc_syokyuu_t", "mc_tyuukyuu_t", "mc_joukyuu_t", "mc_tyoukyuu_t" };

        for (i = 0; i < LEVELS; i++) {
            if (gTourMenu->flags & MENU_HAS_LEVEL(i)) {
                SET_RECT(0, i * 32, 256, 32);
            } else {
                SET_RECT(0, 128, 256, 32);
            }
            Movie_FindClip(movie, names[i], &ref);
            Movie_SetClipRect(movie, &ref, &rect);
            SHOW_CHOSEN(i == gTourMenu->level, "mc_kaiq_plate_on");
        }
    }
    SET_RECT(0, gTourMenu->level * 32, 256, 32);
    Movie_FindClip(movie, "mc_kaiq_on", &ref);
    Movie_SetClipRect(movie, &ref, &rect);
    Movie_FindClip(movie, "mc_kaiq_plate_on", &ref);
    Movie_SetClipPos(movie, &ref, gTourMenu->level * 17, gTourMenu->level * 33);
    SET_RECT(0, (gTourMenu->level < 3 ? gTourMenu->level : 2) * 32, 256, 32);
    Movie_FindClip(movie, "mc_kaisen_t", &ref);
    Movie_SetClipRect(movie, &ref, &rect);
    if (gPad[1].state == 1 && !Pad_IsDigital(1)) {
        Movie_FindClip(movie, "mc_yazirusi_anime", &ref);
        if (gTourMenu->flags & MENU_NO_ARROWS) {
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
        } else {
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
        }
        Movie_SetClipPos(movie, &ref, gTourMenu->arrowX, 0);
        SET_RECT(32, 0, 32, 32);
        Movie_FindClip(movie, "mc_yazirusi_l", &ref);
        Movie_SetClipRect(movie, &ref, &rect);
        Movie_SetClipPos(movie, &ref, -(gTourMenu->arrowX * 2), 0);
    } else {
        Movie_FindClip(movie, "mc_yazirusi_anime", &ref);
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
        gTourMenu->players = 1;
    }
    SET_RECT((gTourMenu->players - 1) % 4 * 32, (gTourMenu->players - 1) / 4 * 32, 32, 32);
    Movie_FindClip(movie, "mc_ninnzuu", &ref);
    Movie_SetClipRect(movie, &ref, &rect);
    Movie_SetClipPos(movie, &ref, gTourMenu->playersX, 0);
    SET_RECT(0, 32, 512, 32);
    Movie_FindClip(movie, "mc_tornamentrecord", &ref);
    Movie_SetClipRect(movie, &ref, &rect);
    {
        char names[3][NAME_SIZE] = { "mc_record_picture_0", "mc_record_picture_1", "mc_record_picture_2" };

        for (i = 0; i < 3; i++) {
            SET_RECT(0, i * 32, 256, 32);
            Movie_FindClip(movie, names[i], &ref);
            Movie_SetClipRect(movie, &ref, &rect);
        }
    }
    SET_RECT(0, 32, 128, 32);
    Movie_FindClip(movie, "mc_record_text_3", &ref);
    Movie_SetClipRect(movie, &ref, &rect);
    {
        char names[3][NAME_SIZE] = { "mc_record_number_0", "mc_record_number_1", "mc_record_number_2" };

        for (i = 0; i < 3; i++) {
            Movie_FindClip(movie, names[i], &ref);
            switch (i) {
                case 0:
                    ScreenText_DrawNumber(movie, &ref, 22, 2, gTourMenu->save.firsts[gTourMenu->kind], 2);
                    break;
                case 1:
                    ScreenText_DrawNumber(movie, &ref, 22, 2, gTourMenu->save.seconds[gTourMenu->kind], 2);
                    break;
                case 2:
                    ScreenText_DrawNumber(movie, &ref, 22, 2, gTourMenu->save.zeni[gTourMenu->kind], 2);
                    break;
            }
        }
    }
    movie = &gTourMenu->movie[ANIM_BACK];
    SET_RECT(0, 0, 512, 256);
    Movie_FindClip(movie, "mc_bg", &ref);
    Movie_ScrollClipRect(movie, &ref, &rect, &gTourMenu->scroll, NULL, -0.25f, 0.0f);
    for (i = 0; i < ANIMS; i++) {
        Movie_Draw(&gTourMenu->movie[i]);
    }
    ScreenLine_Step();
}

#define SAY_KIND()                                  \
    gTourMenu->text = gTourMenu->kind + TEXT_KIND; \
    SAY()

/* The guide speaks about the chosen tournament. */
void TourMenu_Say(void) {
    SAY_KIND();
}

void TourMenu_Step(void) {
    s32 i;

    if ((u32)gTourMenu->text < TEXT_KIND && gTourMenu->isGreeted && Voice_GetStat() == 5) {
        SAY_KIND();
    }
    if ((gTourMenu->flags & MENU_SAY_RECORD) && Voice_GetStat() == 5) {
        if (gTourMenu->save.zeni[gTourMenu->kind] < 500000) {
            gTourMenu->text = TEXT_ZENI;
        } else if (gTourMenu->save.zeni[gTourMenu->kind] < 1000000) {
            gTourMenu->text = TEXT_ZENI + 1;
        } else {
            gTourMenu->text = TEXT_ZENI + 2;
        }
        SAY();
        gTourMenu->flags ^= MENU_SAY_RECORD;
    }
    for (i = 0; i < ANIMS; i++) {
        Movie_Step(&gTourMenu->movie[i]);
    }
    if (Movie_GetFlags(&gTourMenu->movie[ANIM_1]) & MOVIE_END) {
        gTourMenu->flags |= MENU_FADE;
    }
    if (gTourMenu->leaveStep == LEAVE_NOT) {
        return;
    }
    switch (gTourMenu->leaveStep) {
        case LEAVE_SPEAK:
            gTourMenu->text = TEXT_START;
            SAY();
            gTourMenu->leaveStep++;
            gTourMenu->flags |= MENU_NO_ARROWS;
            break;
        case LEAVE_WAIT:
            if (Voice_GetStat() == 5) {
                gTourMenu->leaveStep++;
            } else if (gPad[0].pressed & PAD_CROSS) {
                gTourMenu->leaveStep = LEAVE_GO;
                PLAY_SE(SE_OK);
            } else if (gPad[0].pressed & PAD_TRIANGLE) {
                gTourMenu->leaveStep = LEAVE_NOT;
                gTourMenu->text = TEXT_PLAYERS;
                SAY();
                PLAY_SE(SE_BACK);
            }
            break;
        case LEAVE_GO:
            gTourMenu->leaveStep = LEAVE_NOT;
            gTourMenu->flags |= MENU_CHOSEN;
            gTourMenu->flags |= MENU_LEAVE;
            gTourMenu->time = MENU_LEAVE_TIME;
            Sound_Play(2, 11, 0x40, 0x40, 1);
            Movie_GotoLabel(&gTourMenu->movie[ANIM_1], "fr_out");
            gTourMenu->pictureMenu[4] = NULL;
            break;
    }
}

void TourMenu_Control(s32 *isOn) {
    if (!Movie_TakesPad(&gTourMenu->movie[ANIM_MENU])) {
        return;
    }
    if (gTourMenu->flags & MENU_PLAYERS) {
        if ((gPad[0].repeat & PAD_LEFT) && gPad[1].state == 1 && !Pad_IsDigital(1)) {
            gTourMenu->players--;
            if (gTourMenu->players <= 0) {
                gTourMenu->players = PLAYERS_MAX;
            }
            PLAY_SE(SE_MOVE);
        } else if ((gPad[0].repeat & PAD_RIGHT) && gPad[1].state == 1 && !Pad_IsDigital(1)) {
            gTourMenu->players++;
            if (gTourMenu->players > PLAYERS_MAX) {
                gTourMenu->players = 1;
            }
            PLAY_SE(SE_MOVE);
        } else if (gPad[0].pressed & PAD_CROSS) {
            gTourMenu->leaveStep = LEAVE_SPEAK;
            PLAY_SE(SE_OK);
        } else if (gPad[0].pressed & PAD_TRIANGLE) {
            if (gTourMenu->flags & MENU_NO_ARROWS) {
                gTourMenu->flags &= ~MENU_NO_ARROWS;
            } else {
                Movie_GotoLabel(&gTourMenu->movie[ANIM_MENU], "fr_ninzu_out");
                gTourMenu->flags ^= MENU_PLAYERS;
                PLAY_SE(SE_BACK);
            }
        }
    } else if (gTourMenu->flags & MENU_RECORD) {
        if (gPad[0].pressed & (PAD_CROSS | PAD_TRIANGLE | PAD_SQUARE)) {
            gTourMenu->flags ^= MENU_RECORD;
            gTourMenu->flags &= ~MENU_SAY_RECORD;
            Movie_GotoLabel(&gTourMenu->movie[ANIM_MENU], "fr_record_out");
            PLAY_SE(SE_BACK);
        }
    } else if (gTourMenu->flags & MENU_LEVEL) {
        if (gPad[0].repeat & PAD_UP) {
            gTourMenu->level--;
            if (gTourMenu->level < 0) {
                gTourMenu->level = gTourMenu->levels - 1;
            }
            PLAY_SE(SE_MOVE);
        } else if (gPad[0].repeat & PAD_DOWN) {
            gTourMenu->level++;
            if (gTourMenu->level >= gTourMenu->levels) {
                gTourMenu->level = 0;
            }
            PLAY_SE(SE_MOVE);
        } else if (gPad[0].pressed & PAD_SQUARE) {
            gTourMenu->flags |= MENU_RECORD | MENU_SAY_RECORD;
            Movie_GotoLabel(&gTourMenu->movie[ANIM_MENU], "fr_record_in");
            gTourMenu->text = TEXT_RECORD;
            SAY();
            PLAY_SE(SE_OK);
        } else if (gPad[0].pressed & PAD_CROSS) {
            Movie_GotoLabel(&gTourMenu->movie[ANIM_MENU], "fr_ninzu");
            gTourMenu->flags |= MENU_PLAYERS;
            PLAY_SE(SE_OK);
            gTourMenu->text = TEXT_PLAYERS;
            SAY();
        } else if (gPad[0].pressed & PAD_TRIANGLE) {
            switch (gTourMenu->kind) {
                case TOUR_TENKAICHI:
                    Movie_GotoLabel(&gTourMenu->movie[ANIM_MENU], "fr_tenkaiti_out");
                    break;
                case TOUR_CELL:
                    Movie_GotoLabel(&gTourMenu->movie[ANIM_MENU], "fr_cellgame_out");
                    break;
                case TOUR_DAI_TENKAICHI:
                    Movie_GotoLabel(&gTourMenu->movie[ANIM_MENU], "fr_tenkaiti_dai_out");
                    break;
            }
            gTourMenu->flags ^= MENU_LEVEL;
            PLAY_SE(SE_BACK);
        }
    } else if (gPad[0].repeat & PAD_UP) {
        gTourMenu->kind--;
        if (gTourMenu->kind < 0) {
            gTourMenu->kind = gTourMenu->kinds - 1;
        }
        TourMenu_Say();
        PLAY_SE(SE_MOVE);
    } else if (gPad[0].repeat & PAD_DOWN) {
        gTourMenu->kind++;
        if (gTourMenu->kind >= gTourMenu->kinds) {
            gTourMenu->kind = 0;
        }
        TourMenu_Say();
        PLAY_SE(SE_MOVE);
    } else if (gPad[0].pressed & PAD_CROSS) {
        switch (gTourMenu->kind) {
            case TOUR_TENKAICHI:
                Movie_GotoLabel(&gTourMenu->movie[ANIM_MENU], "fr_tenkaiti");
                break;
            case TOUR_CELL:
                Movie_GotoLabel(&gTourMenu->movie[ANIM_MENU], "fr_cellgame");
                break;
            case TOUR_DAI_TENKAICHI:
                Movie_GotoLabel(&gTourMenu->movie[ANIM_MENU], "fr_tenkaiti_dai");
                break;
        }
        gTourMenu->flags |= MENU_LEVEL;
        PLAY_SE(SE_OK);
    } else if (gPad[0].pressed & PAD_TRIANGLE) {
        ScreenFade_Out(0, 0, 0);
        *isOn = 0;
        PLAY_SE(SE_BACK);
    }
}

s32 TourMenu_Run(s32 part) {
    s32 isOn = 1;

    TourMenu_Init(part);
    ScreenFade_In(0, 0, 0);
    while (1) {
        Gfx_ShowFrame();
        VifList_Send();
        Pad_Update();
        Sound_Update();
        ScreenFade_Update();
        TourMenu_Step();
        TourMenu_Draw();
        Text_Draw();
        ScreenFade_Draw();
        Gfx_WaitVsync();
        if (ScreenFade_IsInOver() && !gTourMenu->isGreeted && Movie_TakesPad(&gTourMenu->movie[ANIM_MENU])) {
            gTourMenu->isGreeted = 1;
            SAY();
        }
        if (ScreenFade_IsOut()) {
            Voice_FadeOut();
            Bgm_FadeOut();
        } else if (ScreenFade_IsOutOver()) {
            break;
        } else if (gTourMenu->flags & MENU_LEAVE) {
            if ((gTourMenu->flags & MENU_FADE) && gTourMenu->time-- == 0) {
                ScreenFade_Out(0, 0, 0);
                TOUR->kind = gTourMenu->kind;
                TOUR_STATE.level = gTourMenu->level;
                TOUR_STATE.players = gTourMenu->players;
            }
        } else if (gTourMenu->leaveStep == LEAVE_NOT) {
            TourMenu_Control(&isOn);
        }
    }
    if (isOn) {
        gGameWork->flags |= 0x1000;
        gGameWork->flags &= ~0x2000;
    }
    TourMenu_Term();
    VifList_Reset();
    return isOn;
}
