#ifndef MENU_FILM_TEX_H
#define MENU_FILM_TEX_H

#include "sys/vu0.h"

/*
 * Films (CRI Sofdec) as a texture: each picture is sent to the graphics chip's memory and drawn as a quad on the screen
 * or in the scene, so that a menu stays around it.
 */

/* From CRI's library, as in src/screen/film.c. */
typedef struct {
    f32 vhz;
    s32 disp_cycle;
    s32 disp_latency;
    s32 dec_svr;
    s32 reserve[4];
} MWS_PLY_INIT_SFD; /* 0x20 */

typedef struct {
    s32 ftype;
    s32 max_bps;
    s32 max_width;
    s32 max_height;
    s32 nfrm_pool_wk;
    s32 max_stm;
    void *work;
    s32 wksize;
    s32 compo_mode;
    s32 reserve[3];
} MWS_PLY_CPRM_SFD; /* 0x30 */

typedef struct {
    u8 *bufadr;
    s32 unk4;
    s32 unk8;
    s32 width;
    s32 height;
    u8 unk14[0x7C];
} MWS_PLY_FRM; /* 0x90 */

typedef struct MwPlyObj *MWPLY;

#define MWSFD_STAT_STOP 0
#define MWSFD_STAT_PLAYING 2
#define MWSFD_STAT_PLAYEND 3
#define MWSFD_STAT_ERROR 4

#define FILM_TEX_NUM 1 /* films at the same time */

/* FilmTexParam.shape */
#define FILM_TEX_SPRITE 0 /* turned to the camera, around the first corner */
#define FILM_TEX_QUAD 1   /* four corners in the scene */
#define FILM_TEX_SCREEN 2 /* four corners on the screen */

typedef struct {
    s32 file;
    s32 volume; /* 0 to -960 */
    s32 unk8;
    s32 isLoop;
    s32 addr;   /* in the graphics chip's memory, in blocks */
    s32 shape;
} FilmTexParam; /* 0x18 */

typedef struct {
    MWS_PLY_FRM frm;
    MWS_PLY_CPRM_SFD cprm; /* 0x90 */
    MWPLY ply;             /* 0xC0 */
    s32 part;              /* 0xC4: of the file: which of the two archives */
    s32 state;             /* 0xC8: 1: starts, 2: runs */
    s32 wait;              /* pictures until the film runs */
    s32 stripSize;         /* 0xD0: of the packet for 16 columns */
    VuVec st[4];           /* 0xE0: the corners in the texture, in pixels / 1024 (guess) */
    VuVec pos[4];          /* 0x120 */
    VuVec color[4];        /* 0x160 */
    s32 width;             /* 0x1A0: of the sprite */
    s32 height;
    s32 unk1A8;
    FilmTexParam param;    /* 0x1AC */
} __attribute__((aligned(16))) FilmTexPlayer; /* 0x1D0 */

typedef struct {
    MWS_PLY_INIT_SFD init;
    FilmTexPlayer player[FILM_TEX_NUM]; /* 0x20 */
} FilmTex; /* 0x1F0 */

void FilmTex_Init(void);
void FilmTex_Term(void);
void FilmTex_InitB(void);
void FilmTex_TermB(void);
void FilmTex_Update(void); /* once a picture */
void FilmTex_ShowFrame(void);
void FilmTex_WaitVsync(void);
void FilmTex_Draw(void);
FilmTexPlayer *FilmTex_Prepare(FilmTexParam *param);
FilmTexPlayer *FilmTex_PrepareB(FilmTexParam *param);
FilmTexPlayer *FilmTex_GetPlayer(void);
s32 FilmTex_Send(FilmTexPlayer *player, s32 addr); /* the picture of this moment; 0: there is none */
s32 FilmTex_SendAlways(FilmTexPlayer *player, s32 addr);
void FilmTex_Start(FilmTexPlayer *player);
void FilmTex_Stop(FilmTexPlayer *player);
void FilmTex_SetVolume(FilmTexPlayer *player, s32 volume);
s32 FilmTex_GetVolume(FilmTexPlayer *player);
s32 FilmTex_GetStat(FilmTexPlayer *player);
void FilmTex_SetSt(FilmTexPlayer *player, f32 *a, f32 *b, f32 *c, f32 *d);
void FilmTex_SetPos(FilmTexPlayer *player, f32 *a, f32 *b, f32 *c, f32 *d);
void FilmTex_SetColor(FilmTexPlayer *player, f32 *a, f32 *b, f32 *c, f32 *d);
void FilmTex_LockDepth(void);
void FilmTex_ResetDraw(void);

#endif
