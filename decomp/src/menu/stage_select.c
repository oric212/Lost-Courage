#include "common.h"
#include "battle/battle_main.h"
#include "gfx/gfx_reg.h"
#include "gfx/screen_fx.h"
#include "menu/duel.h"
#include "menu/duel_rule.h"
#include "menu/film_tex.h"
#include "sys/gs.h"

/*
 * The choice of the stage and of the music for a duel or a training. A film of the chosen stage runs in a small window
 * and, darkened, behind everything; until it is loaded a picture takes its place.
 */

#define STAGES 16
#define STAGE_SINGLE_ONLY 7 /* not for tags and teams, and never found by chance */
#define ICONS 7
#define ICON_CURSOR 3 /* the icon in the middle */
#define ANIMS 2
#define FILE_FILM 0x55B
#define FILM_WAIT 20 /* pictures until the film of another stage is loaded */
#define FILM_WAIT_MIN 8
#define LEAVE_TIME 15
#define BGM_MENU 0x3E29
#define BGM_BATTLE 0x3E1E
#define TRAINING_STAGE 0x40 /* game's unk1C */
#define TEXT_LINES 8

/* The pictures' places in the graphics chip's memory. */
#define BLOCK_MASK 0x3000
#define BLOCK_MASK_CLUT 0x3040
#define BLOCK_PICTURE 0x3041
#define BLOCK_PICTURE_CLUT 0x30C1

#define ANIM_BACK 0
#define ANIM_MENU 1

typedef struct {
    s32 id;
    s32 name; /* from 1 */
} StageBgm;

typedef struct {
    u32 *file;
    u32 *archive;
    Movie movie[ANIMS];       /* 8 */
    ScreenTex *back;          /* 0x58 */
    MoviePic *picture[23];    /* 0x5C */
    MoviePic *pictureBack[2]; /* 0xB8 */
    FilmTexPlayer *film;      /* 0xC0 */
    s32 filmStat;
    s32 wait;
    PictureTex *preview; /* the mask of the window, then a picture of each stage */
    s32 flags;        /* 0xD0 */
    s32 cursor;
    s32 bgm; /* 0: any */
    s32 iconTop;
    s32 isBreak; /* 0xE0: guess: the stage can be destroyed */
    s32 unkE4;
    s32 time;
    s32 unkEC[4];
    s32 stage[STAGES]; /* 0xFC: those that can be chosen */
    s32 stageNum;      /* 0x13C */
    StageBgm *bgmList;
    s32 bgmNum;
} StageSelect; /* 0x148 */

/* StageSelect.flags */
#define STAGE_CHOSEN 1
#define STAGE_LEAVE 2
#define STAGE_WAIT 4 /* another film is to be loaded */
#define STAGE_RANDOM 8

StageSelect *gStageSelect = NULL;

s32 StageList_GetStage(u32 idx); /* the battle's number of a stage */
void TexFile_SendOne(PictureTex *tex, s32 idx, s32 block, s32 clutBlock);
s64 func_00339410(void);    /* the time (guess) */

#define ANIM(i) (&gStageSelect->movie[i])

u64 *StageSelect_WriteSprite(u64 *pkt, PicSprite *sprite, s32 x, s32 y, f32 alpha) {
    PUT(0x6400000000008001, 0x535310);
    PUT(0x156, GS_RGBAQ(sprite->color[0], sprite->color[1], sprite->color[2], (s32)(sprite->color[3] * alpha), 0));
    PUT(GS_UV(sprite->u0 << 4, sprite->v0 << 4),
        GS_XYZ(GS_X(sprite->x0 + x), GS_Y(Picture_GetY(sprite->y0 + y)), 0));
    PUT(GS_UV(sprite->u1 << 4, sprite->v1 << 4),
        GS_XYZ(GS_X(sprite->x1 + x), GS_Y(Picture_GetY(sprite->y1 + y)), 0));
    return pkt;
}

/* The window: its form is written to the picture's alpha before. */
#define WRITE_MASK()                                                                                    \
    PUT(0x1000000000008006, 0xE);                                                                       \
    PUT(!(D_003B0850.frame & 1) ? 0xFFFFFF00080070 : 0xFFFFFF00080000, GS_FRAME_1);                     \
    PUT(0x50000, GS_TEST_1);                                                                            \
    PUT(0x44, GS_ALPHA_1);                                                                              \
    PUT(0, 0x3F);                                                                                       \
    PUT(0x60, GS_TEX1_1);                                                                               \
    PUT(gStageSelect->preview->entry[0].tex0 | 0x6080400003000, GS_TEX0_1);                             \
    pkt = StageSelect_WriteSprite(pkt, sprite + 1, x, y, alpha)

#define WRITE_PICTURE_BEGIN()                                                                           \
    PUT(0x1000000000008004, 0xE);                                                                       \
    PUT(!(D_003B0850.frame & 1) ? 0x80070 : 0x80000, GS_FRAME_1);                                       \
    PUT(isWindow ? 0x54 : 0x44, GS_ALPHA_1);                                                            \
    PUT(0, 0x3F)

u64 *StageSelect_WriteStill(u64 *pkt, PicSprite *sprite, s32 x, s32 y, f32 alpha, s32 isWindow) {
    if (isWindow) {
        WRITE_MASK();
    }
    WRITE_PICTURE_BEGIN();
    if (isWindow) {
        pkt[0] = gStageSelect->preview->entry[gStageSelect->stage[gStageSelect->cursor] + 1].tex0 | 0x6182C00003041;
    } else {
        pkt[0] = gStageSelect->preview->entry[gStageSelect->stage[gStageSelect->cursor] + 1].tex0 | 0x6182400003041;
    }
    pkt[1] = GS_TEX0_1;
    pkt += 2;
    return StageSelect_WriteSprite(pkt, sprite, x, y, alpha);
}

u64 *StageSelect_WriteFilm(u64 *pkt, PicSprite *sprite, s32 x, s32 y, f32 alpha, s32 isWindow) {
    if (isWindow) {
        WRITE_MASK();
    }
    WRITE_PICTURE_BEGIN();
    if (isWindow) {
        pkt[0] = ((u64)(gStageSelect->film->frm.width / 64) << 14) | 0xE24003041;
    } else {
        pkt[0] = ((u64)(gStageSelect->film->frm.width / 64) << 14) | 0x624003041;
    }
    pkt[1] = GS_TEX0_1;
    pkt += 2;
    return StageSelect_WriteSprite(pkt, sprite, x, y, alpha);
}

void StageSelect_DrawFilm(void) {
    PicSprite sprite[3] = {
        { PIC_SPRITE_USED, 0, 0, 512, 256, 0, 0, 512, 256, 0, { 128, 128, 128, 72 } },
        { PIC_SPRITE_USED, 0, 64, 256, 192, 0, 0, 512, 256, 0, { 128, 128, 128, 128 } },
        { PIC_SPRITE_USED, 0, 64, 256, 192, 0, 0, 256, 128, 0, { 128, 128, 128, 128 } },
    };
    Movie *movie = ANIM(ANIM_MENU);
    MovieRef ref;
    s32 x;
    s32 y;
    f32 alpha;
    u64 *pkt;

    Movie_FindClip(movie, "mc_map_preview", &ref);
    Movie_GetClipPos(movie, &ref, &x, &y);
    alpha = Movie_GetClipAlpha(movie, &ref);
    TexFile_SendOne(gStageSelect->preview, 0, BLOCK_MASK, BLOCK_MASK_CLUT);
    FilmTex_Send(gStageSelect->film, BLOCK_PICTURE);
    pkt = VifList_Begin();
    pkt = StageSelect_WriteFilm(pkt, &sprite[0], x, y, alpha, 0);
    pkt = StageSelect_WriteFilm(pkt, &sprite[1], x, y, alpha, 1);
    VifList_End(pkt);
}

void StageSelect_DrawStill(void) {
    PicSprite sprite[3] = {
        { PIC_SPRITE_USED, 0, 0, 512, 256, 0, 0, 256, 128, 0, { 128, 128, 128, 72 } },
        { PIC_SPRITE_USED, 0, 64, 256, 192, 0, 0, 256, 128, 0, { 128, 128, 128, 128 } },
        { PIC_SPRITE_USED, 0, 64, 256, 192, 0, 0, 256, 128, 0, { 128, 128, 128, 128 } },
    };
    Movie *movie = ANIM(ANIM_MENU);
    MovieRef ref;
    s32 x;
    s32 y;
    f32 alpha;
    u64 *pkt;

    Movie_FindClip(movie, "mc_map_preview", &ref);
    Movie_GetClipPos(movie, &ref, &x, &y);
    alpha = Movie_GetClipAlpha(movie, &ref);
    TexFile_SendOne(gStageSelect->preview, 0, BLOCK_MASK, BLOCK_MASK_CLUT);
    TexFile_SendOne(gStageSelect->preview, gStageSelect->stage[gStageSelect->cursor] + 1, BLOCK_PICTURE,
                    BLOCK_PICTURE_CLUT);
    pkt = VifList_Begin();
    pkt = StageSelect_WriteStill(pkt, &sprite[0], x, y, alpha, 0);
    pkt = StageSelect_WriteStill(pkt, &sprite[1], x, y, alpha, 1);
    VifList_End(pkt);
}

void StageSelect_StartFilm(void) {
    FilmTexParam param;

    param.file = gStageSelect->stage[gStageSelect->cursor] + FILE_FILM;
    param.volume = 0;
    param.unk8 = 0;
    param.isLoop = 1;
    param.shape = FILM_TEX_SCREEN;
    param.addr = BLOCK_MASK;
    gStageSelect->film = FilmTex_Prepare(&param);
    FilmTex_Start(gStageSelect->film);
}

void StageSelect_PlayBgm(void) {
    if (gStageSelect->bgm == 0) {
        Bgm_Play(BGM_MENU);
    } else {
        Bgm_Play(gStageSelect->bgmList[gStageSelect->bgm - 1].id + BGM_BATTLE);
    }
}

#define LOAD_TEX(part)                                                                            \
    tex = (ScreenTex *)ARCHIVE_PART(gStageSelect->archive, part);                                 \
    TexFile_Fix(&tex, (u32 *)tex, (u32 *)tex)

#define SET_ICON_TOP()                                                                            \
    gStageSelect->iconTop = gStageSelect->cursor - ICON_CURSOR;                                   \
    if (gStageSelect->iconTop < 0) {                                                              \
        gStageSelect->iconTop += gStageSelect->stageNum;                                          \
    }

void StageSelect_Init(s32 part) {
    ScreenTex *tex = NULL;
    s32 i;

    gStageSelect = Mem_Alloc(sizeof(StageSelect));
    memset(gStageSelect, 0, sizeof(StageSelect));
    if (gGameWork->unk1C == TRAINING_STAGE) {
        gStageSelect->file = ARCHIVE_PART(gTrainingFile, part);
    } else {
        gStageSelect->file = ARCHIVE_PART(gDuelFile, part);
    }
    gStageSelect->archive = func_002B24C8(gStageSelect->file, NULL, 0);
    gStageSelect->back = (ScreenTex *)ARCHIVE_PART(gStageSelect->archive, 4);
    TexFile_Fix(&gStageSelect->back, (u32 *)gStageSelect->back, (u32 *)gStageSelect->back);
    gStageSelect->preview = (PictureTex *)ARCHIVE_PART(gStageSelect->archive, 15);
    TexFile_Fix((ScreenTex **)&gStageSelect->preview, (u32 *)gStageSelect->preview, (u32 *)gStageSelect->preview);
    LOAD_TEX(18);
    gStageSelect->picture[11] = TEX_PICTURE(tex, 0);
    LOAD_TEX(14);
    gStageSelect->picture[15] = TEX_PICTURE(tex, 0);
    LOAD_TEX(20);
    gStageSelect->picture[12] = TEX_PICTURE(tex, 0);
    LOAD_TEX(16);
    gStageSelect->picture[2] = TEX_PICTURE(tex, 0);
    gStageSelect->picture[20] = TEX_PICTURE(tex, 1);
    LOAD_TEX(9);
    gStageSelect->picture[1] = TEX_PICTURE(tex, 0);
    gStageSelect->picture[3] = TEX_PICTURE(tex, 1);
    gStageSelect->picture[14] = TEX_PICTURE(tex, 2);
    LOAD_TEX(10);
    gStageSelect->picture[13] = TEX_PICTURE(tex, 0);
    LOAD_TEX(12);
    gStageSelect->picture[17] = TEX_PICTURE(tex, 0);
    gStageSelect->picture[18] = TEX_PICTURE(tex, 1);
    LOAD_TEX(17);
    gStageSelect->picture[19] = TEX_PICTURE(tex, 0);
    gStageSelect->picture[21] = TEX_PICTURE(tex, 1);
    gStageSelect->picture[22] = TEX_PICTURE(tex, 2);
    LOAD_TEX(21);
    gStageSelect->picture[16] = TEX_PICTURE(tex, 0);
    LOAD_TEX(13);
    for (i = 0; i < ICONS; i++) {
        gStageSelect->picture[4 + i] = TEX_PICTURE(tex, 0);
    }
    Movie_Open(ANIM(ANIM_MENU), (u8 *)ARCHIVE_PART(gStageSelect->archive, 1), gStageSelect->picture);
    Movie_SetRate(ANIM(ANIM_MENU), 60);
    LOAD_TEX(3);
    gStageSelect->pictureBack[0] = TEX_PICTURE(tex, 0);
    LOAD_TEX(11);
    gStageSelect->pictureBack[1] = TEX_PICTURE(tex, 0);
    Movie_Open(ANIM(ANIM_BACK), (u8 *)ARCHIVE_PART(gStageSelect->archive, 2), gStageSelect->pictureBack);
    Movie_SetRate(ANIM(ANIM_BACK), 60);
    {
        s32 item[STAGES] = { 415, 416, 419, 420, 421, 427, 429, 418, 422, 565, 423, 424, 425, 428, 417, 426 };

        for (i = 0; i < STAGES; i++) {
            if (i == STAGE_SINGLE_ONLY && DUEL->kind != DUEL_SINGLE) {
                continue;
            }
            if (gSaveData->unk1F30[item[i]].unk2 != 0) {
                gStageSelect->stage[gStageSelect->stageNum++] = i;
            }
        }
    }
    {
        s32 *list = (s32 *)ARCHIVE_PART(gStageSelect->archive, 19);

        gStageSelect->bgmNum = *list++;
        gStageSelect->bgmList = (StageBgm *)list;
    }
    if (gStageSelect->stageNum <= DUEL->stage) {
        DUEL->stage = 0;
    }
    gStageSelect->cursor = DUEL->stage;
    gStageSelect->bgm = DUEL->bgm;
    SET_ICON_TOP();
    gStageSelect->isBreak = SAVED_RULES->unk0 & 1;
    FilmTex_Init();
    StageSelect_PlayBgm();
}

void StageSelect_Term(void) {
    s32 i;

    FilmTex_Term();
    for (i = 0; i < ANIMS; i++) {
        Movie_Close(ANIM(i));
    }
    Mem_Free(gStageSelect->archive);
    Mem_Free(gStageSelect);
}

void StageSelect_Draw(void) {
    MovieRef ref;
    Movie *movie;
    s32 i;

    Picture_Draw((PictureTex *)gStageSelect->back, 0, 0x80);
    movie = ANIM(ANIM_MENU);
    {
        {
            MovieRect rects[2] = { { 0, 0, 32, 32 }, { 0, 32, 32, 64 } };

            Movie_FindClip(movie, "mc_map_icon_yazirushi_up", &ref);
            Movie_SetClipRect(movie, &ref, &rects[0]);
            Movie_FindClip(movie, "mc_map_icon_yazirushi_down", &ref);
            Movie_SetClipRect(movie, &ref, &rects[1]);
        }
        {
            MovieRect rects[3] = { { 0, 0, 512, 32 }, { 0, 32, 512, 64 }, { 0, 64, 512, 96 } };

            Movie_FindClip(movie, "mc_button_icon_up", &ref);
            Movie_SetClipRect(movie, &ref, &rects[0]);
            Movie_FindClip(movie, "mc_button_icon_down", &ref);
            Movie_SetClipRect(movie, &ref, &rects[1]);
            Movie_FindClip(movie, "mc_button_icon_map", &ref);
            Movie_SetClipRect(movie, &ref, &rects[2]);
        }
    }
    {
        MovieRect rects[2] = { { 0, 0, 64, 32 }, { 0, 32, 64, 64 } };

        Movie_FindClip(movie, "mc_map_break_onoff", &ref);
        Movie_SetClipRect(movie, &ref, &rects[gStageSelect->isBreak]);
    }
    {
        MovieRect rects[TEXT_LINES] = { { 0, 0, 512, 32 },    { 0, 32, 512, 64 },   { 0, 64, 512, 96 },
                                        { 0, 96, 512, 128 },  { 0, 128, 512, 160 }, { 0, 160, 512, 192 },
                                        { 0, 192, 512, 224 }, { 0, 224, 512, 256 } };

        Movie_FindClip(movie, "mc_mapname_text", &ref);
        Movie_SetClipClut(movie, &ref, gStageSelect->stage[gStageSelect->cursor] / TEXT_LINES);
        Movie_SetClipRect(movie, &ref, &rects[gStageSelect->stage[gStageSelect->cursor] % TEXT_LINES]);
        Movie_FindClip(movie, "mc_bgmname_text", &ref);
        if (gStageSelect->bgm == 0) {
            Movie_SetClipClut(movie, &ref, 4);
            Movie_SetClipRect(movie, &ref, &rects[2]);
        } else {
            Movie_SetClipClut(movie, &ref, (gStageSelect->bgmList[gStageSelect->bgm - 1].name - 1) / TEXT_LINES);
            Movie_SetClipRect(movie, &ref,
                              &rects[(gStageSelect->bgmList[gStageSelect->bgm - 1].name - 1) % TEXT_LINES]);
        }
    }
    {
        char names[ICONS][0x80] = { "mc_map_icon00", "mc_map_icon01", "mc_map_icon02", "mc_map_icon03",
                                    "mc_map_icon04", "mc_map_icon05", "mc_map_icon06" };

        for (i = 0; i < ICONS; i++) {
            Movie_FindClip(movie, names[i], &ref);
            Movie_SetClipClut(movie, &ref,
                              gStageSelect->stage[(gStageSelect->iconTop + i) % gStageSelect->stageNum]);
        }
    }
    for (i = 0; i < ANIM_MENU; i++) {
        Movie_Draw(ANIM(i));
    }
    if (gStageSelect->filmStat == MWSFD_STAT_PLAYING && !(gStageSelect->flags & STAGE_WAIT)) {
        StageSelect_DrawFilm();
    } else {
        StageSelect_DrawStill();
    }
    Movie_Draw(ANIM(ANIM_MENU));
}

/* Another stage is about to be chosen. */
void StageSelect_Change(void) {
    SET_ICON_TOP();
    gStageSelect->flags |= STAGE_WAIT;
    gStageSelect->wait = FILM_WAIT;
}

void StageSelect_Step(void) {
    s32 i;

    for (i = 0; i < ANIMS; i++) {
        Movie_Step(ANIM(i));
    }
    if ((gStageSelect->flags & STAGE_WAIT) && gStageSelect->wait-- == 0) {
        gStageSelect->flags ^= STAGE_WAIT;
        gStageSelect->wait = 0;
        StageSelect_StartFilm();
    }
    FilmTex_Update();
    gStageSelect->filmStat = FilmTex_GetStat(gStageSelect->film);
    if (gStageSelect->filmStat == MWSFD_STAT_STOP) {
        FilmTex_Start(gStageSelect->film);
    }
}

/* The same for both players, apart from how the pictures go away. */
#define CONTROL_PAD(pad, toLabel)                                                                       \
    if ((gPad[pad].repeat & PAD_UP) && gStageSelect->wait < FILM_WAIT_MIN) {                            \
        StageSelect_Change();                                                                           \
        gStageSelect->cursor--;                                                                         \
        if (gStageSelect->cursor < 0) {                                                                 \
            gStageSelect->cursor = gStageSelect->stageNum - 1;                                          \
        }                                                                                               \
        Movie_GotoLabel(ANIM(ANIM_MENU), "fr_icon_down");                                               \
        PLAY_SE(SE_MOVE);                                                                               \
    } else if ((gPad[pad].repeat & PAD_DOWN) && gStageSelect->wait < FILM_WAIT_MIN) {                   \
        StageSelect_Change();                                                                           \
        gStageSelect->cursor++;                                                                         \
        if (gStageSelect->cursor >= gStageSelect->stageNum) {                                           \
            gStageSelect->cursor = 0;                                                                   \
        }                                                                                               \
        Movie_GotoLabel(ANIM(ANIM_MENU), "fr_icon_up");                                                 \
        PLAY_SE(SE_MOVE);                                                                               \
    } else if (gPad[pad].repeat & PAD_L1) {                                                             \
        gStageSelect->bgm--;                                                                            \
        if (gStageSelect->bgm < 0) {                                                                    \
            gStageSelect->bgm = gStageSelect->bgmNum;                                                   \
        }                                                                                               \
        StageSelect_PlayBgm();                                                                          \
        Sound_Play(1, 0, 0x40, 0x40, 1);                                                                \
    } else if (gPad[pad].repeat & PAD_R1) {                                                             \
        gStageSelect->bgm++;                                                                            \
        if (gStageSelect->bgm > gStageSelect->bgmNum) {                                                 \
            gStageSelect->bgm = 0;                                                                      \
        }                                                                                               \
        StageSelect_PlayBgm();                                                                          \
        Sound_Play(1, 0, 0x40, 0x40, 1);                                                                \
    } else if (gPad[pad].pressed & PAD_CIRCLE) {                                                        \
        gStageSelect->isBreak ^= 1;                                                                     \
        if (gStageSelect->isBreak) {                                                                    \
            SAVED_RULES->unk0 |= 1;                                                                     \
        } else {                                                                                        \
            SAVED_RULES->unk0 &= ~1;                                                                    \
        }                                                                                               \
        PLAY_SE(SE_OK);                                                                                 \
    } else if ((gPad[pad].pressed & (PAD_CROSS | PAD_SQUARE)) && gStageSelect->wait < FILM_WAIT_MIN) {  \
        if (gPad[pad].pressed & PAD_SQUARE) {                                                           \
            gStageSelect->flags |= STAGE_RANDOM;                                                        \
        }                                                                                               \
        gStageSelect->flags |= STAGE_CHOSEN;                                                            \
        gStageSelect->flags |= STAGE_LEAVE;                                                             \
        gStageSelect->time = LEAVE_TIME;                                                                \
        SET_ICON_TOP();                                                                                 \
        toLabel(ANIM(ANIM_MENU), "fr_out");                                                             \
        toLabel(ANIM(ANIM_BACK), "fr_out");                                                             \
        PLAY_SE(SE_OK);                                                                                 \
    } else if ((gPad[pad].pressed & PAD_TRIANGLE) && gStageSelect->wait < FILM_WAIT_MIN) {              \
        ScreenFade_Out(0, 0, 0);                                                                        \
        *isOn = 0;                                                                                      \
        PLAY_SE(SE_BACK);                                                                               \
    }

/* Returns nothing, though it is declared as if it did: the calls at its end are no jumps. */
s32 StageSelect_Control(s32 *isOn) {
    if (Movie_TakesPad(ANIM(ANIM_MENU))) {
        CONTROL_PAD(0, Movie_SkipToLabel)
        else if (DUEL->mode == DUEL_1P_VS_2P) {
            CONTROL_PAD(1, Movie_GotoLabel)
        }
    }
}

s32 StageSelect_Run(s32 part) {
    s32 isOn = 1;

    StageSelect_Init(part);
    StageSelect_StartFilm();
    ScreenFade_In(0, 0, 0);
    while (1) {
        FilmTex_ShowFrame();
        VifList_Send();
        Pad_Update();
        Sound_Update();
        GsReg_SetOffset(0x700, 0x720);
        ScreenFade_Update();
        StageSelect_Step();
        StageSelect_Draw();
        ScreenFade_Draw();
        FilmTex_WaitVsync();
        if (ScreenFade_IsOut()) {
            Bgm_FadeOut();
        } else if (ScreenFade_IsOutOver()) {
            break;
        } else if (gStageSelect->flags & STAGE_LEAVE) {
            if (gStageSelect->time-- == 0) {
                ScreenFade_Out(0, 0, 0);
                DUEL->stage = gStageSelect->cursor;
                DUEL->bgm = gStageSelect->bgm;
            }
        } else {
            StageSelect_Control(&isOn);
        }
    }
    if (isOn) {
        s32 mode;
        s32 rule;
        s32 bgm;
        s32 stage;
        s32 time = 0;
        s32 idx;

        if (gGameWork->unk1C == DUEL_STEP_STAGE) {
            mode = 0;
            rule = 4;
        } else {
            mode = 5;
            rule = 5;
        }
        if (gStageSelect->bgm == 0) {
            srand((s32)func_00339410());
            while (1) {
                bgm = rand() % gStageSelect->bgmNum;
                if (bgm != 0 && bgm != 2) {
                    bgm = gStageSelect->bgmList[bgm].id - 1;
                    break;
                }
            }
        } else {
            bgm = gStageSelect->bgmList[gStageSelect->bgm - 1].id - 1;
        }
        if (gGameWork->unk1C == DUEL_STEP_STAGE) {
            switch (SAVED_RULES->value[RULE_TIME]) {
                case 0:
                    time = 1;
                    break;
                case 1:
                    time = 2;
                    break;
                case 2:
                    time = 3;
                    break;
                case 3:
                    time = 4;
                    break;
                case 4:
                    time = 0;
                    break;
            }
        }
        if (gStageSelect->flags & STAGE_RANDOM) {
            srand((s32)func_00339410());
            do {
                idx = rand() % gStageSelect->stageNum;
            } while (gStageSelect->stage[idx] == STAGE_SINGLE_ONLY);
            stage = StageList_GetStage(gStageSelect->stage[idx]);
        } else {
            stage = StageList_GetStage(gStageSelect->stage[gStageSelect->cursor]);
        }
        Battle_SetSetup(mode, bgm, time, SAVED_RULES->value[RULE_REFEREE], rule, stage);
    }
    StageSelect_Term();
    VifList_Reset();
    return isOn;
}
