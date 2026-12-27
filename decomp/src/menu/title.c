#include "common.h"
#include "battle/battle_main.h"
#include "battle/screen_fade.h"
#include "game/game_work.h"
#include "game/save_data.h"
#include "gfx/gfx_frame.h"
#include "gfx/movie.h"
#include "gfx/picture.h"
#include "menu/menu_files.h"
#include "menu/title.h"
#include "screen/screen_list.h"
#include "screen/yes_no.h"
#include "sys/file.h"
#include "sys/lib.h"
#include "sys/mc.h"
#include "sys/pad.h"
#include "sys/sound.h"
#include "sys/vif_list.h"

/*
 * The title: a new game, loading a save, or going on; the window with which a save is made or loaded. After half a
 * minute without a button it sets up a battle as a demo, or lets the opening film run.
 */

#define BOLTS 5
#define SAVE_CLUSTERS 75 /* what a new save needs */
#define SAVE_ICON_SIZE 0xD74E
#define CARD_PS2 2
#define SKILLS 579

/* The moving pictures. */
enum { ANIM_BACK, ANIM_MENU, ANIMS };

/* Title.cursor */
enum { ENTRY_NEW, ENTRY_LOAD, ENTRY_GO_ON };

/* What the file on the card holds. */
typedef struct {
    SaveData save;
    u8 rest[0x4000 - sizeof(SaveData)];
} SaveFile; /* 0x4000 */

typedef struct {
    s32 chara[2];
    s32 form[2];
    s32 bgm; /* from 1 on */
    s32 stage;
} TitleDemo; /* 0x18 */

typedef struct {
    void *file;
    u32 *archive;
    u32 *texts; /* 8 */
    u32 *skill; /* what a new save's list of items starts with (guess) */
    Movie movie[ANIMS];       /* 0x10 */
    ScreenTex *back;          /* 0x60 */
    MoviePic *pictureBack[20]; /* 0x64 */
    MoviePic *pictureMenu[5]; /* 0xB4 */
    ScreenTex *notice;        /* 0xC8: shown in front of the title */
    s32 flags;                /* 0xCC */
    s32 cursor;               /* 0xD0 */
    s32 entries;
    s32 text;                 /* 0xD8 */
    s32 time;
    s32 isGreeted;            /* 0xE0 */
    PicSprite *sprite;        /* of the notice */
    s32 state;                /* 0xE8 */
    s32 message;
    s32 wait;                 /* 0xF0 */
    s32 answer;               /* 1 yes, below 0 no */
    SaveFile data;            /* 0xF8 */
    McSave save;              /* 0x40F8 */
    s32 idle;                 /* 0x4518: pictures without a button */
    s32 ballTime[2];          /* 0x451C */
    s32 ballCell[2];          /* 0x4524 */
    s32 boltFlip[BOLTS * 2]; /* 0x452C */
    s32 boltTime[BOLTS];      /* 0x4554 */
    s32 boltCell[BOLTS];      /* 0x4568 */
    f32 boltScale[BOLTS];     /* 0x457C */
    s32 boltPos[BOLTS][2];    /* 0x4590 */
    s32 frame;                /* 0x45B8 */
    f32 scale;                /* 0x45BC: of the balls */
    TitleDemo *demo;          /* 0x45C0 */
    s32 demoNum;
} Title; /* 0x45C8 */

/* Title.flags */
#define TITLE_DONE 1 /* guess */
#define TITLE_LEAVE 2
#define TITLE_READY 4 /* waits for START */
#define TITLE_MENU 8
#define TITLE_UP 0x10
#define TITLE_DOWN 0x20
#define TITLE_GROWS 0x40
#define TITLE_LOADED 0x80 /* there is a save to go on with */

/* Title.state, the window */
#define TITLE_IDLE 0
#define TITLE_NO_CARD 1
#define TITLE_NOT_OURS 2 /* guess */
#define TITLE_NO_SPACE 3
#define TITLE_CHECK_LOAD 4
#define TITLE_FIND_LOAD 6
#define TITLE_ASK_NEW 7
#define TITLE_READ 8
#define TITLE_READ_OVER 9
#define TITLE_READ_FAILED 0xA
#define TITLE_NO_SAVE 0xB
#define TITLE_ASK_LOAD 0xC
#define TITLE_CLOSE 0xD
#define TITLE_CLOSING 0xF
#define TITLE_ASK_NO_SAVE 0x10
#define TITLE_START 0x11
#define TITLE_ASK_SAVE 0x12
#define TITLE_CHECK 0x13
#define TITLE_FIND 0x14
#define TITLE_ASK_OVERWRITE 0x15
#define TITLE_CREATE 0x16
#define TITLE_WRITE 0x17
#define TITLE_WRITTEN 0x18
#define TITLE_FAILED 0x19
#define TITLE_ASK_FORMAT 0x1A
#define TITLE_FORMAT 0x1B
#define TITLE_FORMATTED 0x1C
#define TITLE_NOT_FORMATTED 0x1D
#define TITLE_NEEDED 0x1E
#define TITLE_ASK_REPAIR 0x1F /* guess */
#define TITLE_REPAIR 0x20

#define TITLE_WAIT 120
#define TITLE_WAIT_MESSAGE 180
#define TITLE_WAIT_ANSWER 12
#define TITLE_IDLE_MAX 1800
#define NOTICE_TIME 120

/* "DBZ-BUDOKAI-TENKAICHI2" in the wide letters of Shift JIS. */
#define SAVE_TITLE                                                                           \
    "\202c\202a\202y\201|\202a\202t\202c\202n\202j\202`\202h\201|\202s\202d\202m\202j\202`\202h" \
    "\202b\202g\202h\202Q"

/* gGameWork->unk20: the demos in front of the title. */
typedef struct {
    s32 last;  /* the one shown last */
    s32 count; /* since the opening film */
} GameDemo;

#define GAME_DEMO ((GameDemo *)gGameWork->unk20)

Title *gTitle = NULL;

char *strcpy(char *dst, const char *src);
s32 sprintf(char *out, const char *format, ...);
s64 func_00339410(void);
s32 StageList_GetStage(s32 stage);
void GameWork_Reset(void);
void SaveData_Reset(SaveData *data);
void ScreenOption_Apply(void);
void ScreenVoice_Play(u32 *archive, s32 voice, s32 voice2, s32 part, s32 idx);
void Bgm_FadeOut(void);
void Voice_FadeOut(void);

#define SE_MOVE 0
#define SE_OK 1
#define PLAY_SE(se) Sound_Play(0, se, 0x40, 0x40, 1)

#define IS_BUTTON() (gPad[0].pressed & (PAD_CROSS | PAD_START))
#define SAY() ScreenVoice_Play(NULL, 0x36DC, 0x3AF5, 0, gTitle->text)

#define LOAD_TEX(part)                                       \
    tex = (ScreenTex *)ARCHIVE_PART(gTitle->archive, part); \
    TexFile_Fix(&tex, (u32 *)tex, (u32 *)tex)

void Title_Init(s32 part) {
    ScreenTex *tex = NULL;
    Movie *movie;

    gTitle = Mem_Alloc(sizeof(Title));
    memset(gTitle, 0, sizeof(Title));
    gTitle->file = ARCHIVE_PART(gMenuFile, part);
    gTitle->archive = func_002B24C8(gTitle->file, NULL, 0);
    srand(func_00339410());
    LOAD_TEX(5);
    gTitle->back = tex;
    LOAD_TEX(18);
    gTitle->pictureBack[0] = TEX_PICTURE(tex, 0);
    gTitle->pictureBack[1] = TEX_PICTURE(tex, 1);
    gTitle->pictureBack[2] = TEX_PICTURE(tex, 2);
    LOAD_TEX(17);
    gTitle->pictureBack[3] = TEX_PICTURE(tex, 0);
    LOAD_TEX(4);
    gTitle->pictureBack[4] = TEX_PICTURE(tex, 0);
    gTitle->pictureBack[5] = TEX_PICTURE(tex, 1);
    LOAD_TEX(10);
    gTitle->pictureBack[6] = TEX_PICTURE(tex, 0);
    LOAD_TEX(20);
    gTitle->pictureBack[7] = TEX_PICTURE(tex, 0);
    LOAD_TEX(15);
    gTitle->pictureBack[8] = TEX_PICTURE(tex, 0);
    LOAD_TEX(19);
    gTitle->pictureBack[9] = TEX_PICTURE(tex, 0);
    LOAD_TEX(11);
    gTitle->pictureBack[10] = TEX_PICTURE(tex, 0);
    LOAD_TEX(6);
    gTitle->pictureBack[11] = TEX_PICTURE(tex, 0);
    LOAD_TEX(9);
    gTitle->pictureBack[12] = TEX_PICTURE(tex, 0);
    LOAD_TEX(7);
    gTitle->pictureBack[13] = TEX_PICTURE(tex, 0);
    LOAD_TEX(11);
    gTitle->pictureBack[10] = TEX_PICTURE(tex, 0);
    LOAD_TEX(27);
    gTitle->pictureBack[15] = TEX_PICTURE(tex, 0);
    gTitle->pictureBack[14] = TEX_PICTURE(tex, 1);
    gTitle->pictureBack[16] = TEX_PICTURE(tex, 2);
    LOAD_TEX(26);
    gTitle->pictureBack[18] = TEX_PICTURE(tex, 0);
    gTitle->pictureBack[17] = TEX_PICTURE(tex, 1);
    gTitle->pictureBack[19] = TEX_PICTURE(tex, 2);
    movie = &gTitle->movie[ANIM_BACK];
    Movie_Open(movie, (u8 *)ARCHIVE_PART(gTitle->archive, 2), gTitle->pictureBack);
    Movie_SetRate(movie, 60);
    LOAD_TEX(14);
    gTitle->pictureMenu[2] = TEX_PICTURE(tex, 0);
    LOAD_TEX(16);
    gTitle->pictureMenu[1] = TEX_PICTURE(tex, 0);
    LOAD_TEX(3);
    gTitle->pictureMenu[3] = TEX_PICTURE(tex, 0);
    LOAD_TEX(13);
    gTitle->pictureMenu[4] = TEX_PICTURE(tex, 0);
    movie = &gTitle->movie[ANIM_MENU];
    Movie_Open(movie, (u8 *)ARCHIVE_PART(gTitle->archive, 12), gTitle->pictureMenu);
    Movie_SetRate(movie, 60);
    gTitle->demo = (TitleDemo *)(ARCHIVE_PART(gTitle->archive, 33) + 1);
    gTitle->demoNum = *ARCHIVE_PART(gTitle->archive, 33);
    gTitle->texts = ARCHIVE_PART(gTitle->archive, 25);
    YesNo_Init(ARCHIVE_PART(gTitle->archive, 24), gTitle->texts);
    gTitle->skill = ARCHIVE_PART(gTitle->archive, 23);
    gTitle->save.icon[0] = ARCHIVE_PART(gTitle->archive, 30);
    gTitle->save.iconSize[0] = SAVE_ICON_SIZE;
    strcpy(gTitle->save.title, SAVE_TITLE);
    gTitle->save.titleBreak = 24;
    Mc_SetNames(&gTitle->save, "DBZT2", -1, -1, 1);
    LOAD_TEX(8);
    gTitle->notice = tex;
    gTitle->sprite = (PicSprite *)ARCHIVE_PART(gTitle->archive, 1);
    if (gGameWork->flags & 8) {
        gTitle->entries = 3;
        gTitle->cursor = ENTRY_GO_ON;
    } else if (gGameWork->flags & 0x800) {
        gTitle->entries = 3;
        gTitle->cursor = ENTRY_GO_ON;
    } else {
        gTitle->entries = 2;
    }
}

void Title_Term(void) {
    s32 i;

    YesNo_Term();
    for (i = 0; i < ANIMS; i++) {
        Movie_Close(&gTitle->movie[i]);
    }
    Mem_Free(gTitle->archive);
    Mem_Free(gTitle);
}

void Title_Step(void) {
    s32 i;

    for (i = 0; i < ANIMS; i++) {
        Movie_Step(&gTitle->movie[i]);
    }
    if (Movie_GetFlags(&gTitle->movie[ANIM_BACK]) & MOVIE_SOUND) {
        Sound_Play(2, 1, 0x20, 0x20, 1);
    }
    if (Movie_GetFlags(&gTitle->movie[ANIM_BACK]) & MOVIE_SOUND_N(0)) {
        Sound_Play(2, 0, 0x40, 0x40, 1);
    }
    if (Movie_GetFlags(&gTitle->movie[ANIM_BACK]) & MOVIE_SOUND_N(1)) {
        Sound_Play(2, 2, 0x40, 0x40, 1);
    }
    if ((gTitle->flags & (TITLE_UP | TITLE_DOWN)) && (Movie_GetFlags(&gTitle->movie[ANIM_MENU]) & MOVIE_END)) {
        if (gTitle->flags & TITLE_UP) {
            gTitle->cursor--;
            if (gTitle->cursor < 0) {
                gTitle->cursor = gTitle->entries - 1;
            }
            gTitle->flags ^= TITLE_UP;
        } else if (gTitle->flags & TITLE_DOWN) {
            gTitle->cursor++;
            if (gTitle->cursor > gTitle->entries - 1) {
                gTitle->cursor = 0;
            }
            gTitle->flags ^= TITLE_DOWN;
        }
    }
}

#define SCALE_MIN 0.9f
#define SCALE_MAX 1.1f
#define SCALE_TIME 8
#define RAND_MAX_F 2147483647.0f

/* 8 or -8, up to 7 more or less. */
static __inline__ s32 Title_GetShift(void) {
    s32 value = rand() % 8;
    s32 from = 8;

    if (rand() % 2 == 0) {
        from = -8;
    }
    if (rand() % 2 == 0) {
        from -= value;
        return from;
    }
    from += value;
    return from;
}

/* The place it is stored in is worked out before the call, as the original does. */
#define GET_SHIFT()                     \
    ({                                  \
        s32 value = Title_GetShift();   \
        value;                          \
    })

#define CHANGE_CLIP(name, change)          \
    Movie_FindClip(movie, name, &ref);     \
    Movie_ChangeClip(movie, &ref, change)

#define DRAW_BALL(name)                                            \
    CHANGE_CLIP(name, MOVIE_CLIP_ADD);                             \
    Movie_SetClipScale(movie, &ref, gTitle->scale, gTitle->scale); \
    Movie_SetClipPos(movie, &ref, shift, shift)

#define DRAW_BOLT(format)                                                                       \
    sprintf(name, format, i + 1);                                                               \
    CHANGE_CLIP(name, MOVIE_CLIP_ADD);                                                          \
    Movie_SetClipRect(movie, &ref, &rect);                                                      \
    Movie_SetClipScale(movie, &ref, gTitle->boltScale[i], gTitle->boltScale[i]);                \
    Movie_SetClipPos(movie, &ref, gTitle->boltPos[i][0] + shift, gTitle->boltPos[i][1] + shift); \
    if (gTitle->boltTime[i] < 8) {                                                              \
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);                                         \
    } else {                                                                                    \
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);                                         \
    }

void Title_Draw(void) {
    MovieRef ref;
    MovieRect rect;
    char name[0x20];
    Movie *movie;
    s32 shift;
    s32 i;

    Picture_Draw((PictureTex *)gTitle->back, 0, 0x80);
    movie = &gTitle->movie[ANIM_BACK];
    if (++gTitle->frame >= SCALE_TIME) {
        gTitle->frame = 0;
        gTitle->flags ^= TITLE_GROWS;
    }
    if (gTitle->flags & TITLE_GROWS) {
        gTitle->scale = SCALE_MIN + gTitle->frame / (f32)SCALE_TIME * (SCALE_MAX - SCALE_MIN);
    } else {
        gTitle->scale = SCALE_MAX - gTitle->frame / (f32)SCALE_TIME * (SCALE_MAX - SCALE_MIN);
    }
    for (i = 0; i < BOLTS; i++) {
        if (--gTitle->boltTime[i] < 0) {
            s32 axis = rand() % 2;

            gTitle->boltFlip[i * 2 + axis] = !gTitle->boltFlip[i * 2 + axis];
            gTitle->boltTime[i] = rand() % 24 + 8;
            gTitle->boltScale[i] = rand() / RAND_MAX_F * 0.3f + 0.6f;
            gTitle->boltPos[i][0] = GET_SHIFT();
            gTitle->boltPos[i][1] = GET_SHIFT();
        }
        gTitle->boltCell[i] = 3 - gTitle->boltTime[i] / 2 % 4;
    }
    rect.top = 0;
    rect.bottom = 64;
    rect.left = 0;
    rect.right = 64;
    Movie_FindClip(movie, "mc_trunks_ball", &ref);
    Movie_StepClipRect(movie, &ref, &gTitle->ballTime[0], &gTitle->ballCell[0], &rect, 4, 2, 2);
    Movie_FindClip(movie, "mc_piccoro_ball", &ref);
    Movie_StepClipRect(movie, &ref, &gTitle->ballTime[1], &gTitle->ballCell[1], &rect, 4, 2, 2);
    CHANGE_CLIP("mc_trunks_effect", MOVIE_CLIP_ADD);
    CHANGE_CLIP("mc_piccolo_effect", MOVIE_CLIP_ADD);
    shift = (1.0f - gTitle->scale) * 32.0f;
    DRAW_BALL("mc_trunks_ball");
    DRAW_BALL("mc_piccoro_ball");
    CHANGE_CLIP("mc_trunks_light", MOVIE_CLIP_ADD);
    CHANGE_CLIP("mc_piccoro_light", MOVIE_CLIP_ADD);
    for (i = 0; i < BOLTS; i++) {
        rect.left = (gTitle->boltCell[i] % 2 + gTitle->boltFlip[i * 2]) * 32;
        rect.top = (gTitle->boltCell[i] / 2 + gTitle->boltFlip[i * 2 + 1]) * 32;
        rect.right = gTitle->boltFlip[i * 2] ? gTitle->boltCell[i] % 2 * 32 : gTitle->boltCell[i] % 2 * 32 + 32;
        rect.bottom = gTitle->boltFlip[i * 2 + 1] ? gTitle->boltCell[i] / 2 * 32 : gTitle->boltCell[i] / 2 * 32 + 32;
        shift = (1.0f - gTitle->boltScale[i]) * 32.0f;
        DRAW_BOLT("mc_trunks_lightening%d")
        DRAW_BOLT("mc_piccoro_lightning%d")
    }
    movie = &gTitle->movie[ANIM_MENU];
    rect.top = gTitle->cursor * 32;
    rect.bottom = rect.top + 32;
    rect.left = 0;
    rect.right = 512;
    Movie_FindClip(movie, "mc_title_menu", &ref);
    Movie_SetClipRect(movie, &ref, &rect);
    rect.top = 32;
    rect.bottom = 64;
    rect.left = 0;
    rect.right = 32;
    Movie_FindClip(movie, "mc_title_yajirushi_down", &ref);
    Movie_SetClipRect(movie, &ref, &rect);
    for (i = 0; i < ANIMS; i++) {
        Movie_Draw(&gTitle->movie[i]);
    }
}

/* Sets `ret` when the title is over: 0 to the main menu, 1 a demo is set up, 2 the opening film. */
#ifdef BT2_PC
void Title_MakeSave(void);
#endif

void Title_Control(s32 *ret) {
    s32 chara[2];
    s32 form[2];
    s32 bgm;
    s32 stage;
    s32 n;
    s32 i;

    if (gTitle->flags & TITLE_MENU) {
        if (!Movie_TakesPad(&gTitle->movie[ANIM_MENU])) {
            return;
        }
        if (gPad[0].repeat & PAD_UP) {
            gTitle->idle = 0;
            Movie_GotoLabel(&gTitle->movie[ANIM_MENU], "fr_menu_change");
            gTitle->flags |= TITLE_UP;
            PLAY_SE(SE_MOVE);
        } else if (gPad[0].repeat & PAD_DOWN) {
            gTitle->idle = 0;
            Movie_GotoLabel(&gTitle->movie[ANIM_MENU], "fr_menu_change");
            gTitle->flags |= TITLE_DOWN;
            PLAY_SE(SE_MOVE);
        } else if (gPad[0].pressed & PAD_CROSS) {
            gTitle->idle = 0;
            *ret = 0;
            if (gTitle->cursor == ENTRY_GO_ON) {
#ifdef BT2_PC
                if (gGameWork->flags & GAME_FLAG_ON_CARD) {
                    Mc_RestoreIcon(&gTitle->save); /* a PS2 finds no save without them */
                }
#endif
                gTitle->flags |= TITLE_DONE;
                gTitle->flags |= TITLE_LEAVE;
                gTitle->time = 15;
            } else {
#ifdef BT2_PC
                /* A new game asks only before it writes over a save. */
                if (gTitle->cursor == ENTRY_NEW && !Mc_HasSave(&gTitle->save)) {
                    Title_MakeSave();
                    if (Mc_SaveQuietly(&gTitle->save)) {
                        gTitle->flags |= TITLE_DONE;
                        gTitle->flags |= TITLE_LEAVE;
                        gTitle->time = 15;
                        PLAY_SE(SE_OK);
                        return;
                    }
                }
                if (gTitle->cursor == ENTRY_NEW) {
                    gTitle->state = TITLE_CHECK;
                    gTitle->wait = 0;
                    gTitle->answer = 0;
                    Mc_ResetStep();
                } else
#endif
                if (gTitle->cursor == ENTRY_NEW) {
                    gTitle->state = gGameWork->flags & 0x808 ? TITLE_ASK_NEW : TITLE_ASK_SAVE;
                } else {
                    gTitle->state = TITLE_ASK_LOAD;
                }
                YesNo_SetSmall(1);
                YesNo_SetTitle(0);
                YesNo_SetQuestion(1);
                YesNo_Move(0);
                YesNo_SetChoice(1);
            }
            PLAY_SE(SE_OK);
        }
    } else if (gTitle->flags & TITLE_READY) {
        if (gPad[0].pressed & PAD_START) {
            gTitle->idle = 0;
            Movie_GotoLabel(&gTitle->movie[ANIM_MENU], "fr_menu_in");
            gTitle->flags |= TITLE_MENU;
            Sound_Play(2, 3, 0x40, 0x40, 1);
            gTitle->text++;
            SAY();
        }
    } else {
        gTitle->idle = 0;
        if (gPad[0].pressed & PAD_START) {
            Movie_GotoLabel(&gTitle->movie[ANIM_BACK], "fr_skip");
            Movie_GotoLabel(&gTitle->movie[ANIM_MENU], "fr_skip");
            gTitle->flags |= TITLE_READY;
        }
        if (Movie_TakesPad(&gTitle->movie[ANIM_MENU])) {
            gTitle->flags |= TITLE_READY;
        }
    }
    if (++gTitle->idle > TITLE_IDLE_MAX) {
        srand(func_00339410());
        stage = 0;
        bgm = 0;
        switch (GAME_DEMO->count) {
        case 0:
        case 1:
            while (1) {
                n = rand() % gTitle->demoNum;
                if (GAME_DEMO->last != n) {
                    GAME_DEMO->last = n;
                    break;
                }
            }
            switch (n) { /* 2, 3 and 4 do not follow the list */
            case 2:
                chara[0] = gTitle->demo[6].chara[0];
                chara[1] = gTitle->demo[6].chara[1];
                form[0] = gTitle->demo[6].form[0];
                form[1] = gTitle->demo[6].form[1];
                bgm = gTitle->demo[6].bgm - 1;
                stage = gTitle->demo[6].stage;
                break;
            case 3:
                chara[0] = 7;
                chara[1] = 0x2C;
                form[0] = gTitle->demo[3].form[0];
                form[1] = gTitle->demo[3].form[1];
                bgm = gTitle->demo[n].bgm - 1;
                stage = gTitle->demo[n].stage;
                break;
            case 4:
                chara[0] = 0x22;
                chara[1] = gTitle->demo[4].chara[1];
                form[0] = 1;
                form[1] = gTitle->demo[4].form[1];
                bgm = gTitle->demo[n].bgm - 1;
                stage = gTitle->demo[n].stage;
                break;
            default:
                chara[0] = gTitle->demo[n].chara[0];
                chara[1] = gTitle->demo[n].chara[1];
                form[0] = gTitle->demo[n].form[0];
                form[1] = gTitle->demo[n].form[1];
                bgm = gTitle->demo[n].bgm - 1;
                stage = gTitle->demo[n].stage;
                break;
            }
            *ret = 1;
            GAME_DEMO->count++;
            break;
        default:
            *ret = 2;
            GAME_DEMO->count = 0;
            break;
        }
        if (*ret == 1) {
            CharaInfo *info = gBattle->files.unk4;

            Battle_ClearSetup();
            gBattle->flags = 0;
            Battle_SetSide(0, 1, 1, 0);
            Battle_SetSide(1, 1, 1, 0);
            for (i = 0; i < 2; i++) {
                BattleSide *side = Battle_GetSide(i);

                Battle_SetMember(side->member, chara[i] * 9 + form[i], 0, 2, 0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 0,
                                 info[chara[i]].unk0, info[chara[i]].unk0, info[chara[i]].unk4);
            }
            Battle_SetSetup(6, bgm, 5, 3, 4, StageList_GetStage(stage));
        }
        gTitle->flags |= TITLE_DONE;
        gTitle->flags |= TITLE_LEAVE;
        gTitle->time = 15;
    }
}

#define NEW_SKILL(i) gTitle->data.save.unk1F30[i]

/* The save of a new game, also as the present one. */
void Title_MakeSave(void) {
    s32 i;

    SaveData_Reset(&gTitle->data.save);
    for (i = 0; i < SKILLS; i++) {
        NEW_SKILL(i).unk2 = gTitle->skill[i];
        if (NEW_SKILL(i).unk2 != 0) {
            NEW_SKILL(i).unk0 |= 1;
            NEW_SKILL(i).unk0 |= 2;
        } else {
            NEW_SKILL(i).unk0 &= ~1;
            NEW_SKILL(i).unk0 &= ~2;
        }
    }
    Mc_Checksum((u32 *)&gTitle->data, sizeof(SaveFile), 1);
    *(SaveFile *)gSaveData = gTitle->data;
}

#define SET_STATE(next, time) \
    gTitle->state = (next);   \
    gTitle->wait = (time)

#define SET_ERROR(next) SET_STATE(next, TITLE_WAIT_MESSAGE)

#define IS_CARD_ERROR() Mc_IsError(gMcPort[0].result)

#define GET_ANSWER()                      \
    gTitle->answer = YesNo_Control(0);    \
    gTitle->wait = TITLE_WAIT_ANSWER

#define ASK_NO_SAVE()                  \
    YesNo_SetChoice(1);                \
    gTitle->state = TITLE_ASK_NO_SAVE; \
    gTitle->answer = 0

/* Waits for the answer; after "no" the player is asked whether to go on without a save. */
#define ASK_REST()              \
    if (gTitle->answer < 0) {   \
        ASK_NO_SAVE();          \
    } else {                    \
        GET_ANSWER();           \
    }

/* The same, "no" closes the window. */
#define ASK_REST_CLOSE()             \
    if (gTitle->answer < 0) {        \
        gTitle->state = TITLE_CLOSE; \
        gTitle->answer = 0;          \
    } else {                         \
        GET_ANSWER();                \
    }

#define ASK_FORMAT()                  \
    gTitle->state = TITLE_ASK_FORMAT; \
    YesNo_SetChoice(1)

/* The window with which a save is made or loaded. */
void Title_StepCard(void) {
    gTitle->message = -1;
    switch (gTitle->state) {
    case TITLE_ASK_NEW:
        YesNo_SetQuestion(1);
        gTitle->message = 3;
        if (gTitle->answer > 0) {
            if (--gTitle->wait < 0) {
                SET_STATE(TITLE_ASK_SAVE, TITLE_WAIT);
                gTitle->answer = 0;
                YesNo_SetChoice(1);
            }
        } else ASK_REST_CLOSE();
        break;
    case TITLE_ASK_NO_SAVE:
        YesNo_SetQuestion(1);
        gTitle->message = 0x24;
        if (gTitle->answer > 0) {
            if (--gTitle->wait < 0) {
                SET_STATE(TITLE_START, TITLE_WAIT);
                gTitle->answer = 0;
                Title_MakeSave();
#ifdef BT2_PC
                gGameWork->flags &= ~GAME_FLAG_ON_CARD; /* the save on the card stays as it is */
#endif
            }
        } else ASK_REST_CLOSE();
        break;
    case TITLE_ASK_SAVE:
        YesNo_SetQuestion(1);
        gTitle->message = 0xB;
        if (gTitle->answer > 0) {
            if (--gTitle->wait < 0) {
                SET_STATE(TITLE_CHECK, TITLE_WAIT);
                gTitle->answer = 0;
                Mc_ResetStep();
            }
        } else ASK_REST();
        break;
    case TITLE_CHECK:
        YesNo_SetQuestion(0);
        if (--gTitle->wait >= 0) {
            gTitle->message = 0x22;
            if (Mc_GetInfo(0) && gTitle->wait <= 0) {
                if (gMcPort[0].type != CARD_PS2) {
                    SET_ERROR(TITLE_NO_CARD);
                } else if (IS_CARD_ERROR()) {
                    SET_ERROR(TITLE_NO_CARD);
                } else if (gMcPort[0].format == 0) {
                    ASK_FORMAT();
                }
            }
        } else {
            gTitle->message = 0x22;
            if (!Mc_CheckFiles(0, &gTitle->save)) {
                if (gMcPort[0].type != CARD_PS2) {
                    SET_ERROR(TITLE_NO_CARD);
                } else if (gMcPort[0].format == 0) {
                    ASK_FORMAT();
                } else if (IS_CARD_ERROR()) {
                    SET_ERROR(TITLE_NO_CARD);
                } else if (gMcPort[0].result < 0) {
                    if (gMcPort[0].free < SAVE_CLUSTERS) {
                        SET_ERROR(TITLE_NO_SPACE);
                    } else {
                        gTitle->state = TITLE_FIND;
                    }
                }
            } else {
                Mc_ResetStep();
                gTitle->state = TITLE_NEEDED;
            }
        }
        break;
    case TITLE_ASK_FORMAT:
        YesNo_SetQuestion(1);
        gTitle->message = 0xD;
        Mc_CheckWait(0);
        if (IS_CARD_ERROR()) {
            YesNo_SetQuestion(0);
            gTitle->message = 5;
            SET_ERROR(TITLE_NO_CARD);
        } else if (gTitle->answer > 0) {
            if (--gTitle->wait < 0) {
                SET_STATE(TITLE_FORMAT, TITLE_WAIT);
                gTitle->answer = 0;
            }
        } else ASK_REST();
        break;
    case TITLE_FORMAT:
        YesNo_SetQuestion(0);
        if (--gTitle->wait >= 0) {
            gTitle->message = 0xC;
            if (Mc_GetInfo(0) && gTitle->wait <= 0) {
                if (IS_CARD_ERROR()) {
                    SET_ERROR(TITLE_NOT_FORMATTED);
                }
            }
        } else {
            gTitle->message = 0xC;
            if (!Mc_Format(0)) {
                if (gMcPort[0].result < 0) {
                    SET_ERROR(TITLE_NOT_FORMATTED);
                }
            } else {
                SET_ERROR(TITLE_FORMATTED);
            }
        }
        break;
    case TITLE_ASK_OVERWRITE:
        YesNo_SetQuestion(1);
        gTitle->message = 0x15;
        Mc_CheckWait(0);
        if (IS_CARD_ERROR()) {
            SET_ERROR(TITLE_NO_CARD);
        } else if (gTitle->answer > 0) {
            if (--gTitle->wait < 0) {
                SET_STATE(TITLE_WRITE, TITLE_WAIT);
                gTitle->answer = 0;
                Title_MakeSave();
#ifdef BT2_PC
                if (Mc_SaveQuietly(&gTitle->save)) {
                    SET_STATE(TITLE_START, TITLE_WAIT);
                }
#endif
            }
        } else ASK_REST();
        break;
    case TITLE_CREATE:
        YesNo_SetQuestion(0);
        if (--gTitle->wait >= 0) {
            gTitle->message = 0x12;
            if (Mc_GetInfo(0) && gTitle->wait <= 0) {
                if (IS_CARD_ERROR()) {
                    SET_ERROR(TITLE_FAILED);
                }
            }
        } else {
            gTitle->message = 0x12;
            if (!Mc_CreateSave(0, &gTitle->save)) {
                if (gMcPort[0].result < 0) {
                    SET_ERROR(TITLE_FAILED);
                }
            } else {
                Title_MakeSave();
                gTitle->state = TITLE_WRITE;
            }
        }
        break;
    case TITLE_WRITE:
        YesNo_SetQuestion(0);
        if (--gTitle->wait >= 0) {
            gTitle->message = 0x1D;
            if (Mc_GetInfo(0) && gTitle->wait <= 0) {
                if (IS_CARD_ERROR()) {
                    SET_ERROR(TITLE_FAILED);
                }
            }
        } else {
            gTitle->message = 0x1D;
            if (!Mc_Write(0, &gTitle->data, sizeof(SaveFile), &gTitle->save)) {
                if (gMcPort[0].result < 0) {
                    SET_ERROR(TITLE_FAILED);
                }
            } else {
                SET_ERROR(TITLE_WRITTEN);
            }
        }
        break;
    case TITLE_FIND:
        YesNo_SetQuestion(0);
        gTitle->message = 0x22;
        if (!Mc_FindSave(0, 1)) {
            if (IS_CARD_ERROR()) {
                SET_ERROR(TITLE_NO_CARD);
            }
        } else if (gMcPort[0].result == 1) {
            SET_STATE(TITLE_CREATE, TITLE_WAIT);
        } else {
            SET_STATE(TITLE_CREATE, TITLE_WAIT);
        }
        break;
    case TITLE_WRITTEN:
        YesNo_SetQuestion(0);
        gTitle->message = 0x1E;
        if (IS_BUTTON()) {
            PLAY_SE(SE_OK);
        }
        if (--gTitle->wait <= 0 || IS_BUTTON()) {
            gTitle->state = TITLE_CLOSE;
            gGameWork->flags |= 0x400;
#ifdef BT2_PC
            Mc_SetOnCard();
#endif
            gTitle->flags |= TITLE_LOADED;
        }
        break;
    case TITLE_FAILED:
        YesNo_SetQuestion(0);
        gTitle->message = 0x1F;
        if (IS_BUTTON()) {
            PLAY_SE(SE_OK);
            ASK_NO_SAVE();
        }
        break;
    case TITLE_NO_SPACE:
        YesNo_SetQuestion(0);
        gTitle->message = 0x10;
        if (IS_BUTTON()) {
            PLAY_SE(SE_OK);
            ASK_NO_SAVE();
        }
        break;
    case TITLE_FORMATTED:
        YesNo_SetQuestion(0);
        Mc_CheckWait(0);
        if (IS_CARD_ERROR()) {
            SET_ERROR(TITLE_NO_CARD);
        } else if (--gTitle->wait >= 0) {
            gTitle->message = 0xE;
        } else {
            SET_STATE(TITLE_CREATE, TITLE_WAIT);
        }
        break;
    case TITLE_NOT_FORMATTED:
        YesNo_SetQuestion(0);
        gTitle->message = 0xF;
        if (IS_BUTTON()) {
            PLAY_SE(SE_OK);
            ASK_NO_SAVE();
        }
        break;
    case TITLE_ASK_LOAD:
        YesNo_SetQuestion(1);
        gTitle->message = 4;
        if (gTitle->answer > 0) {
            if (--gTitle->wait < 0) {
                SET_STATE(TITLE_CHECK_LOAD, TITLE_WAIT);
                gTitle->answer = 0;
                Mc_ResetStep();
            }
        } else ASK_REST_CLOSE();
        break;
    case TITLE_CHECK_LOAD:
        YesNo_SetQuestion(0);
        if (--gTitle->wait >= 0) {
            gTitle->message = 0x22;
            if (Mc_GetInfo(0) && gTitle->wait <= 0) {
                if (gMcPort[0].type != CARD_PS2) {
                    SET_ERROR(TITLE_NO_CARD);
                } else if (IS_CARD_ERROR()) {
                    SET_ERROR(TITLE_NO_CARD);
                }
            }
        } else {
            gTitle->message = 0x22;
            if (!Mc_CheckFiles(0, &gTitle->save)) {
                if (gMcPort[0].type != CARD_PS2) {
                    SET_ERROR(TITLE_NO_CARD);
                } else if (IS_CARD_ERROR()) {
                    SET_ERROR(TITLE_NO_CARD);
                } else if (gMcPort[0].result < 0) {
                    gTitle->state = TITLE_FIND_LOAD;
                }
            } else {
                gTitle->wait = TITLE_WAIT;
                gTitle->state = TITLE_READ;
            }
        }
        break;
    case TITLE_FIND_LOAD:
        YesNo_SetQuestion(0);
        gTitle->message = 0x22;
        if (!Mc_FindSave(0, 1)) {
            if (IS_CARD_ERROR()) {
                SET_ERROR(TITLE_NO_CARD);
            }
        } else if (gMcPort[0].result == 1) {
            SET_ERROR(TITLE_NO_SAVE);
        } else {
            SET_ERROR(TITLE_NOT_OURS);
        }
        break;
    case TITLE_READ:
        YesNo_SetQuestion(0);
        if (--gTitle->wait >= 0) {
            gTitle->message = 8;
            if (Mc_GetInfo(0)) {
                if (IS_CARD_ERROR()) {
                    SET_ERROR(TITLE_READ_FAILED);
                }
            }
        } else {
            gTitle->message = 8;
            if (!Mc_Read(0, &gTitle->data, sizeof(SaveFile), &gTitle->save)) {
                if (gMcPort[0].result < 0) {
                    SET_ERROR(TITLE_READ_FAILED);
                }
            } else if (gMcPort[0].flags & MC_SIZE_WRONG) {
                SET_ERROR(TITLE_NO_SAVE);
            } else if (Mc_Checksum((u32 *)&gTitle->data, sizeof(SaveFile), 0)) {
                SET_ERROR(TITLE_NO_SAVE);
            } else {
                *(SaveFile *)gSaveData = gTitle->data;
                ScreenOption_Apply();
                GameWork_Reset();
#ifdef BT2_PC
                Mc_RestoreIcon(&gTitle->save);
#endif
                SET_ERROR(TITLE_READ_OVER);
            }
        }
        break;
    case TITLE_READ_OVER:
        YesNo_SetQuestion(0);
        gTitle->message = 0xA;
#ifdef BT2_PC
        Mc_SetOnCard();
#endif
        if (IS_BUTTON()) {
            PLAY_SE(SE_OK);
        }
        if (--gTitle->wait <= 0 || IS_BUTTON()) {
            gTitle->state = TITLE_CLOSE;
            gTitle->flags |= TITLE_LOADED;
        }
        break;
    case TITLE_READ_FAILED:
        YesNo_SetQuestion(0);
        gTitle->message = 9;
        if (IS_BUTTON()) {
            PLAY_SE(SE_OK);
            gTitle->state = TITLE_CLOSE;
        }
        break;
    case TITLE_NO_SAVE:
        YesNo_SetQuestion(0);
        gTitle->message = 0x19;
        if (IS_BUTTON()) {
            PLAY_SE(SE_OK);
            gTitle->state = TITLE_CLOSE;
        }
        break;
    case TITLE_NO_CARD:
        YesNo_SetQuestion(0);
        gTitle->message = 5;
        if (IS_BUTTON()) {
            PLAY_SE(SE_OK);
            ASK_NO_SAVE();
        }
        break;
    case TITLE_NOT_OURS:
        YesNo_SetQuestion(0);
        gTitle->message = 7;
        if (IS_BUTTON()) {
            PLAY_SE(SE_OK);
            gTitle->state = TITLE_CLOSE;
        }
        break;
    case TITLE_START:
        YesNo_SetQuestion(0);
        gTitle->state = TITLE_CLOSE;
        gTitle->flags |= TITLE_LOADED;
        break;
    case TITLE_CLOSE:
        YesNo_SetQuestion(0);
        YesNo_Move(1);
        YesNo_Control(0);
        gTitle->state = TITLE_CLOSING;
        break;
    case TITLE_CLOSING:
        YesNo_SetQuestion(0);
        YesNo_Control(0);
        if (YesNo_IsClosed()) {
            gTitle->state = TITLE_IDLE;
            if (gTitle->flags & TITLE_LOADED) {
                gTitle->flags |= TITLE_DONE;
                gTitle->flags |= TITLE_LEAVE;
                gTitle->time = 0;
            }
        }
        break;
    case TITLE_NEEDED:
        YesNo_SetQuestion(0);
        gTitle->message = 0x22;
        if (!Mc_GetNeeded(0, &gTitle->save)) {
            if (gMcPort[0].type != CARD_PS2) {
                SET_ERROR(TITLE_NO_CARD);
            } else if (gMcPort[0].format == 0) {
                ASK_FORMAT();
            } else if (IS_CARD_ERROR()) {
                SET_ERROR(TITLE_NO_CARD);
            }
        } else if (gMcPort[0].size > 0) {
            if (gMcPort[0].free < gMcPort[0].size) {
                SET_ERROR(TITLE_NO_SPACE);
            } else {
                SET_STATE(TITLE_ASK_REPAIR, TITLE_WAIT);
                YesNo_SetChoice(1);
            }
        } else {
            SET_STATE(TITLE_ASK_OVERWRITE, TITLE_WAIT);
            YesNo_SetChoice(1);
        }
        break;
    case TITLE_ASK_REPAIR:
        YesNo_SetQuestion(1);
        gTitle->message = 0x15;
        Mc_CheckWait(0);
        if (IS_CARD_ERROR()) {
            SET_ERROR(TITLE_NO_CARD);
            gTitle->answer = 0;
        } else if (gTitle->answer > 0) {
            if (--gTitle->wait < 0) {
                SET_STATE(TITLE_REPAIR, TITLE_WAIT);
                gTitle->answer = 0;
            }
        } else ASK_REST();
        break;
    case TITLE_REPAIR:
        YesNo_SetQuestion(0);
        if (--gTitle->wait >= 0) {
            gTitle->message = 0x1D;
            if (Mc_GetInfo(0) && gTitle->wait <= 0) {
                if (IS_CARD_ERROR()) {
                    SET_ERROR(TITLE_FAILED);
                }
            }
        } else {
            gTitle->message = 0x1D;
            if (!Mc_CreateSave(0, &gTitle->save)) {
                if (gMcPort[0].result < 0) {
                    SET_ERROR(TITLE_FAILED);
                }
            } else {
                Title_MakeSave();
                gTitle->state = TITLE_WRITE;
            }
        }
        break;
    }
    YesNo_SetMessage(gTitle->message);
    YesNo_Draw(1);
}

s32 Title_Run(s32 part) {
    s32 ret = 1;
    s32 time = 0;

    Title_Init(part);
    gTitle->sprite->color[3] = 0x80;
    gTitle->sprite->y0 = 0x60;
    gTitle->sprite->y1 = gTitle->sprite->y0 + 0x100;
    ScreenFade_In(0, 0, 0);
    while (1) {
        Gfx_ShowFrame();
        VifList_Send();
        Pad_Update();
        Sound_Update();
        ScreenFade_Update();
        PicSprite_DrawTex((PictureTex *)gTitle->notice, gTitle->sprite);
        ScreenFade_Draw();
        Gfx_WaitVsync();
        if (ScreenFade_IsOut()) {
            continue;
        }
        if (ScreenFade_IsOutOver()) {
            break;
        }
        time++;
        if (time > NOTICE_TIME) {
            ScreenFade_Out(0, 0, 0);
        }
    }
    gTitle->sprite->color[3] = 0;
    ScreenFade_In(0, 0, 0);
    while (1) {
        Gfx_ShowFrame();
        VifList_Send();
        Pad_Update();
        Sound_Update();
        ScreenFade_Update();
        Title_Step();
        Title_Draw();
        Title_StepCard();
        ScreenFade_Draw();
        Gfx_WaitVsync();
        if (ScreenFade_IsInOver() && !gTitle->isGreeted && Movie_TakesPad(&gTitle->movie[ANIM_MENU])) {
            gTitle->isGreeted = 1;
            gTitle->text = rand() % 3 * 2 + 2;
            SAY();
        }
        if (ScreenFade_IsOut()) {
            Voice_FadeOut();
            Bgm_FadeOut();
        } else if (ScreenFade_IsOutOver()) {
            break;
        } else if (gTitle->flags & TITLE_LEAVE) {
            if (gTitle->time-- == 0) {
                ScreenFade_Out(0, 0, 0);
            }
        } else if (gTitle->state == TITLE_IDLE) {
            Title_Control(&ret);
        }
    }
    if (ret == 0) {
        gGameWork->flags |= 8;
        GAME_DEMO->count = 0;
    }
    Title_Term();
    VifList_Reset();
    return ret;
}
