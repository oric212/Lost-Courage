#include "common.h"
#include "menu/guide.h"

/* The list of the game's music: a line for each piece, with play and stop beside each other above it. */

#define LINES 8 /* on the screen */
#define COLUMNS 2
#define MOVIES 2
#define TEXTURES 13
#define BGM_FIRST 0x3E1E

/* The moving pictures; the second one is somebody who dances to the music. */
enum { MOVIE_LIST, MOVIE_DANCE };

typedef struct {
    s32 bgm;
    s32 name; /* its place in the pictures with the names, from 1 */
} SoundTestEntry; /* 8 */

typedef struct {
    u32 *file;
    u32 *archive;
    Movie movie[MOVIES];      /* 0x08 */
    ScreenTex *tex[TEXTURES]; /* 0x58 */
    MoviePic *picture[10];    /* 0x8C */
    MoviePic *pictureDance[6]; /* 0xB4 */
    s32 flags;                /* 0xCC */
    s32 top;                  /* 0xD0: the first line on the screen */
    s32 cursor;
    s32 column; /* 0: play, 1: stop */
    s32 time;
    s32 eye; /* 0xE0 */
    SoundTestEntry *list;
    s32 num;
} SoundTest; /* 0xEC */

/* SoundTest.flags */
#define SOUND_LEAVE 2
#define SOUND_PLAYS 4
#define SOUND_DANCED 0x10 /* the dance has begun once */
#define SOUND_STOP 0x20   /* the music fades out */

SoundTest *gSoundTest = NULL;

#define PART(n) ARCHIVE_PART(gSoundTest->archive, n)
#define TEX(i, clut) TEX_PICTURE(gSoundTest->tex[i], clut)

/* No sound effects while music plays. */
#define PLAY_SE_QUIET(se)                       \
    if (!(gSoundTest->flags & SOUND_PLAYS)) {   \
        PLAY_SE(se);                            \
    }

void SoundTest_Init(s32 part) {
    Movie *movie;
    u32 *table;
    s32 i;

    gSoundTest = Mem_Alloc(sizeof(SoundTest));
    memset(gSoundTest, 0, sizeof(SoundTest));
    gSoundTest->file = ARCHIVE_PART(gGuideFile, part);
    gSoundTest->archive = func_002B24C8(gSoundTest->file, NULL, 0);
    for (i = 0; i < TEXTURES; i++) {
        s32 parts[TEXTURES] = { 2, 3, 6, 7, 8, 11, 12, 13, 14, 15, 16, 9, 4 };
        u32 *tex = PART(parts[i]);

        TexFile_Fix(&gSoundTest->tex[i], tex, tex);
    }
    gSoundTest->picture[0] = TEX(5, 0);
    gSoundTest->picture[1] = TEX(4, 1);
    gSoundTest->picture[2] = TEX(4, 0);
    gSoundTest->picture[3] = TEX(3, 0);
    gSoundTest->picture[4] = TEX(2, 0);
    gSoundTest->picture[5] = TEX(2, 1);
    gSoundTest->picture[6] = TEX(3, 1);
    gSoundTest->picture[7] = TEX(12, 0);
    gSoundTest->picture[8] = TEX(0, 0);
    gSoundTest->picture[9] = TEX(1, 0);
    gSoundTest->pictureDance[0] = TEX(8, 0);
    gSoundTest->pictureDance[1] = TEX(8, 0);
    gSoundTest->pictureDance[2] = TEX(8, 0);
    gSoundTest->pictureDance[3] = TEX(11, 0);
    gSoundTest->pictureDance[4] = TEX(11, 1);
    gSoundTest->pictureDance[5] = TEX(11, 2);
    movie = &gSoundTest->movie[MOVIE_LIST];
    Movie_Open(movie, (u8 *)PART(1), gSoundTest->picture);
    Movie_SetRate(movie, 60);
    movie = &gSoundTest->movie[MOVIE_DANCE];
    Movie_Open(movie, (u8 *)PART(5), gSoundTest->pictureDance);
    Movie_SetRate(movie, 60);
    table = PART(10);
    gSoundTest->num = *table++;
    gSoundTest->list = (SoundTestEntry *)table;
}

void SoundTest_Term(void) {
    s32 i;

    for (i = 0; i < MOVIES; i++) {
        Movie_Close(&gSoundTest->movie[i]);
    }
    Mem_Free(gSoundTest->archive);
    Mem_Free(gSoundTest);
}

void SoundTest_Draw(void) {
    MovieRef ref;
    MovieRect rect;
    Movie *movie;
    s32 i;

    Picture_Draw((PictureTex *)gSoundTest->tex[6], 0, 0x80);
    movie = &gSoundTest->movie[MOVIE_LIST];
    Movie_FindClip(movie, "mc_csr_on", &ref);
    Movie_SetClipPos(movie, &ref, 0, (gSoundTest->cursor - gSoundTest->top) * 34);
    rect.left = 32;
    rect.top = 0;
    rect.right = 64;
    rect.bottom = 32;
    Movie_FindClip(movie, "mc_yazirusi_l", &ref);
    Movie_SetClipRect(movie, &ref, &rect);
    if (gSoundTest->top >= gSoundTest->num - LINES) {
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
    } else {
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
    }
    Movie_FindClip(movie, "mc_yazirusi_t", &ref);
    if (gSoundTest->top <= 0) {
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
    } else {
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
    }
    for (i = 0; i < COLUMNS; i++) {
        char name[0x20];

        rect.left = 0;
        rect.top = i * 32;
        rect.right = 256;
        rect.bottom = rect.top + 32;
        sprintf(name, "mc_item_off_%d", i);
        Movie_FindClip(movie, name, &ref);
        Movie_SetClipRect(movie, &ref, &rect);
        if (gSoundTest->column == i) {
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
        } else {
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
        }
    }
    rect.left = 0;
    rect.top = gSoundTest->column * 32;
    rect.right = 256;
    rect.bottom = rect.top + 32;
    Movie_FindClip(movie, "mc_item_on", &ref);
    Movie_SetClipRect(movie, &ref, &rect);
    Movie_SetClipPos(movie, &ref, gSoundTest->column * 175, 0);
    for (i = 0; i < LINES; i++) {
        char name[0x20];

        rect.left = 0;
        rect.top = (gSoundTest->list[gSoundTest->top + i].name - 1) % 8 * 32;
        rect.right = 512;
        rect.bottom = rect.top + 32;
        sprintf(name, "mc_musicprogram_%d", i);
        Movie_FindClip(movie, name, &ref);
        Movie_SetClipPos(movie, &ref, -16, -8);
        if (gSoundTest->cursor - gSoundTest->top == i) {
            Movie_SetClipClut(movie, &ref,
                              (gSoundTest->list[gSoundTest->top + i].name - 1) / 8 + (gSoundTest->num + 1) / 8 +
                                  ((gSoundTest->num + 1) % 8 != 0));
        } else {
            Movie_SetClipClut(movie, &ref, (gSoundTest->list[gSoundTest->top + i].name - 1) / 8);
        }
        Movie_SetClipRect(movie, &ref, &rect);
    }
    {
        f32 size = 8.0f / (f32)gSoundTest->num * 9.25f;
        u32 y = (f32)gSoundTest->top * 296.0f / (f32)gSoundTest->num;

        Movie_FindClip(movie, "mc_ber", &ref);
        Movie_SetClipScale(movie, &ref, 1.0f, size);
        Movie_SetClipPos(movie, &ref, 0, y);
    }
    movie = &gSoundTest->movie[MOVIE_DANCE];
    Movie_FindClip(movie, "mcGuideEye", &ref);
    if ((gSoundTest->flags & SOUND_PLAYS) && gSoundTest->eye > 40) {
        gSoundTest->eye = 40;
    }
    ScreenEye_Update(movie, &ref, &gSoundTest->eye, 1);
    Movie_FindClip(movie, "mcGuideMouth", &ref);
    ScreenMouth_Reset(movie, &ref, 3);
    for (i = 0; i < MOVIES; i++) {
        Movie_Draw(&gSoundTest->movie[i]);
    }
}

void SoundTest_Step(void) {
    s32 i;

    if (gSoundTest->flags & SOUND_PLAYS) {
        if (!(Movie_GetFlags(&gSoundTest->movie[MOVIE_DANCE]) & MOVIE_ON)) {
            Movie_GotoLabel(&gSoundTest->movie[MOVIE_DANCE], "fr_dancingTOP");
            Movie_SetRate(&gSoundTest->movie[MOVIE_DANCE], 60);
        }
    }
    if (Movie_GetFlags(&gSoundTest->movie[MOVIE_DANCE]) & MOVIE_END) {
        if (!(gSoundTest->flags & SOUND_PLAYS)) {
            Movie_Pause(&gSoundTest->movie[MOVIE_DANCE]);
        }
    }
    for (i = 0; i < MOVIES; i++) {
        Movie_Step(&gSoundTest->movie[i]);
    }
}

void SoundTest_Control(s32 *isOn) {
    if (!Movie_TakesPad(&gSoundTest->movie[MOVIE_LIST])) {
        return;
    }
    if (gPad[0].repeat & (PAD_UP | PAD_DOWN)) {
        if (gPad[0].repeat & PAD_UP) {
            if (--gSoundTest->cursor < 0) {
                gSoundTest->cursor = 0;
            } else {
                PLAY_SE_QUIET(SE_MOVE);
            }
            if (gSoundTest->cursor < gSoundTest->top) {
                gSoundTest->top = gSoundTest->cursor;
            }
        } else if (gPad[0].repeat & PAD_DOWN) {
            if (++gSoundTest->cursor >= gSoundTest->num) {
                gSoundTest->cursor = gSoundTest->num - 1;
            } else {
                PLAY_SE_QUIET(SE_MOVE);
            }
            if (gSoundTest->cursor - LINES >= gSoundTest->top) {
                gSoundTest->top = gSoundTest->cursor - (LINES - 1);
            }
        }
    } else if (gPad[0].repeat & (PAD_LEFT | PAD_RIGHT)) {
        if (gPad[0].repeat & PAD_LEFT) {
            if (--gSoundTest->column < 0) {
                gSoundTest->column = COLUMNS - 1;
            }
        } else if (gPad[0].repeat & PAD_RIGHT) {
            if (++gSoundTest->column >= COLUMNS) {
                gSoundTest->column = 0;
            }
        }
        PLAY_SE_QUIET(SE_MOVE);
    } else if (gPad[0].repeat & (PAD_L1 | PAD_R1)) {
        s32 line = gSoundTest->cursor - gSoundTest->top;

        if (gPad[0].repeat & PAD_L1) {
            if (gSoundTest->top == 0) {
                if (gSoundTest->cursor != 0) {
                    gSoundTest->cursor = 0;
                    PLAY_SE_QUIET(SE_MOVE);
                }
            } else {
                gSoundTest->top -= LINES;
                if (gSoundTest->top < 0) {
                    gSoundTest->top = 0;
                }
                PLAY_SE_QUIET(SE_MOVE);
                gSoundTest->cursor = gSoundTest->top + line;
            }
        } else if (gPad[0].repeat & PAD_R1) {
            if (gSoundTest->top == gSoundTest->num - LINES) {
                if (gSoundTest->cursor != gSoundTest->num - 1) {
                    gSoundTest->cursor = gSoundTest->num - 1;
                    PLAY_SE_QUIET(SE_MOVE);
                }
            } else {
                gSoundTest->top += LINES;
                if (gSoundTest->top > gSoundTest->num - LINES) {
                    gSoundTest->top = gSoundTest->num - LINES;
                }
                PLAY_SE_QUIET(SE_MOVE);
                gSoundTest->cursor = gSoundTest->top + line;
            }
        }
    } else if (gPad[0].repeat & PAD_R2) {
        if (gSoundTest->top < gSoundTest->num - LINES) {
            gSoundTest->top = gSoundTest->num - LINES;
            gSoundTest->cursor = gSoundTest->num - 1;
            PLAY_SE_QUIET(SE_MOVE);
        }
    } else if (gPad[0].repeat & PAD_L2) {
        if (gSoundTest->top > 0) {
            gSoundTest->top = 0;
            gSoundTest->cursor = 0;
            PLAY_SE_QUIET(SE_MOVE);
        }
    } else if (gPad[0].pressed & PAD_CROSS) {
        if (gSoundTest->column == 0) {
            gSoundTest->flags |= SOUND_PLAYS;
            gSoundTest->flags &= ~SOUND_STOP;
            Bgm_Play(gSoundTest->list[gSoundTest->cursor].bgm + BGM_FIRST);
            if (gSoundTest->eye < 32 || gSoundTest->eye > 48) {
                gSoundTest->eye = 32;
            }
            if (!(gSoundTest->flags & SOUND_DANCED)) {
                Movie_GotoLabel(&gSoundTest->movie[MOVIE_DANCE], "fr_dancingTOP");
                gSoundTest->flags |= SOUND_DANCED;
            }
        } else {
            PLAY_SE_QUIET(SE_OK);
            gSoundTest->flags |= SOUND_STOP;
            gSoundTest->flags &= ~SOUND_PLAYS;
        }
    } else if (gPad[0].pressed & PAD_TRIANGLE) {
        gSoundTest->flags |= SOUND_LEAVE;
        *isOn = 0;
        PLAY_SE(SE_BACK);
    }
}

s32 SoundTest_Run(s32 part) {
    s32 isOn = 1;

    SoundTest_Init(part);
    ScreenFade_In(0, 0, 0);
    while (1) {
        Gfx_ShowFrame();
        VifList_Send();
        Pad_Update();
        Sound_Update();
        ScreenFade_Update();
        SoundTest_Step();
        SoundTest_Draw();
        Text_Draw();
        ScreenFade_Draw();
        Gfx_WaitVsync();
        if (ScreenFade_IsOut()) {
            Voice_FadeOut();
        } else if (ScreenFade_IsOutOver()) {
            break;
        } else if (gSoundTest->flags & SOUND_LEAVE) {
            if (gSoundTest->time-- == 0) {
                ScreenFade_Out(0, 0, 0);
            }
        } else {
            SoundTest_Control(&isOn);
            if (gSoundTest->flags & SOUND_STOP) {
                Bgm_FadeOut();
            }
        }
    }
    SoundTest_Term();
    VifList_Reset();
    return isOn;
}
