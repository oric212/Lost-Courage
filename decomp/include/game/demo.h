#ifndef GAME_DEMO_H
#define GAME_DEMO_H

#include "gfx/tex_file.h"
#include "gfx/text.h"
#include "sys/vu0.h"

/* What the story's scripts show in a scene: talk with faces, sprites, a camera on a path. demo_cmd.c has the commands. */

#define DEMO_MODELS 16
#define DEMO_LINES 32
#define DEMO_PLACES 8
#define DEMO_PICTURES 8
#define DEMO_CAM_POINTS 9
#define DEMO_LAYERS 16

/* Numbers of sprites that belong to the talk. */
#define DEMO_SPRITE_FRAME 25
#define DEMO_SPRITE_FACE 26
#define DEMO_SPRITE_WINDOW 27 /* three */
#define DEMO_SPRITE_NEXT 30
#define DEMO_SPRITES 34

typedef struct {
    TextStyle text;
    s32 pos[3][2]; /* 0x40: in the middle, on the right, on the left */
} DemoStyle; /* 0x58 */

typedef struct {
    s8 isUsed;
    s8 text;   /* number in the scene's texts; negative: none */
    s8 window; /* negative: none */
    s8 side;   /* 0: middle (guess), 1: right, -1: left; negative: nobody's face */
    s8 picture;
    s8 face;
    s8 mood;  /* that the one who talks shows, for SceneModel_SetFace */
    s8 model; /* who talks; negative: nobody in the picture */
    s32 voice;
    u8 isShown;      /* 0xC */
    DemoStyle style; /* 0x10 */
} DemoLine; /* 0x68 */

typedef struct {
    s32 isUsed; /* bit 0 */
    f32 time;   /* 4: from the point before, in seconds */
    s32 unk8[2];
    VuVec pos; /* 0x10 */
    VuVec angle;
} DemoCamPoint; /* 0x30 */

typedef struct {
    u8 isOn;
    s32 time; /* 300 are a second */
    s32 idx;
    s32 unkC;
    DemoCamPoint point[DEMO_CAM_POINTS]; /* 0x10 */
} DemoCam; /* 0x1C0 */

/* DemoSprite.fade */
#define DEMO_FADE_IN 1
#define DEMO_FADE_OUT 2

typedef struct {
    s16 x0;
    s16 y0;
    s16 x1;
    s16 y1;
    u8 r; /* 8 */
    u8 g;
    u8 b;
    u8 a;
    s16 u0; /* 0xC */
    s16 v0;
    s16 u1;
    s16 v1;
    s32 kind; /* 0x14: 0: one colour, 1: a picture */
    s8 isUsed;
    s8 layer;
    s8 picture; /* 0x1A: number in the file */
    TexFile *tex; /* 0x1C */
    s32 fade;     /* 0x20 */
    s16 fadeLen;
    s16 fadeTime;
} DemoSprite; /* 0x28 */

typedef struct {
    s32 id;
    s32 bank;
    s32 loop;
} DemoSound;

typedef struct {
    u32 *texts;
    u32 *picture[DEMO_PICTURES]; /* 4: files with faces */
    u32 *windowTex;              /* 0x24 */
    u32 *spriteTex;
    u32 *effects; /* 0x2C: for EftDemo_SetFile */
    u32 *wish;    /* 0x30: for ItemWish_Init */
    void *wishWork;
    s32 lineNum; /* 0x38 */
    DemoLine line[DEMO_LINES];
    VuVec pos[DEMO_PLACES]; /* 0xD40 */
    VuVec angle[DEMO_PLACES];
    DemoCam cam;       /* 0xE40 */
    DemoStyle usual;   /* 0x1000 */
    DemoStyle style;   /* 0x1058: for the next lines */
    DemoSprite sprite[DEMO_SPRITES]; /* 0x10B0 */
    s32 lastPicture;   /* 0x1600: the face that is shown; -1: none */
    s32 lastSide;
    s32 value[16]; /* 0x1608 */
    u8 isShaded[DEMO_MODELS]; /* 0x1648 */
    f32 shade[DEMO_MODELS];
    u8 isSe24Played[DEMO_MODELS]; /* 0x1698: a sound of motion 27 */
    u8 isSe48Played[DEMO_MODELS]; /* 0x16A8: of motion 29 */
    s32 bgm; /* 0x16B8 */
} DemoWork; /* 0x16C0 */

extern DemoWork gDemo;

void Demo_Reset(void);
void Demo_Init(void);
void Demo_FinishLoad(void);
void Demo_Free(void);
void Demo_Update(void);
void Demo_Draw(void);
void Demo_Term(void);
void Demo_LoadTexts(s32 file);
u32 *Demo_GetText(s32 idx);
void Demo_SetPlace(s32 idx, f32 *pos, f32 *angle);
void Demo_GetPlace(s32 idx, f32 *pos, f32 *angle);
void Demo_LoadPicture(s32 idx, s32 file);
TexFile *Demo_GetPicture(s32 idx);
void Demo_LoadWindowTex(s32 file);
TexFile *Demo_GetWindowTex(void);
void Demo_LoadSpriteTex(s32 file);
TexFile *Demo_GetSpriteTex(void);
void Demo_LoadEffects(s32 file);
u32 *Demo_GetEffects(void);
void Demo_LoadWish(s32 file);
u32 *Demo_GetWish(void);
void Demo_SetShade(s32 idx, u8 isOn, f32 value);
DemoSprite *Demo_GetSprite(s32 idx);
void Demo_SetLine(s32 idx, s32 text, s32 window, s32 picture, s32 face, s32 side, s32 voice, s32 mood, s32 model);
void Demo_SetLineNum(s32 num);
s32 Demo_GetLineNum(void);
DemoLine *Demo_AddLine(void);
DemoLine *Demo_GetLine(s32 idx);
s32 Demo_StepLine(s32 idx, s32 time);
void Demo_HideLine(s32 idx);
DemoStyle *Demo_GetUsualStyle(void);
DemoStyle *Demo_GetStyle(void);
void Demo_SetValue(s32 idx, s32 value);
s32 Demo_GetValue(s32 idx);
void Demo_StepFace(s32 side, s32 picture, s32 face, s32 time);
void Demo_StepFrame(s32 side, s32 time);
void Demo_StepWindow(s32 side, s32 kind, s32 time);
s32 Demo_IsWindowShown(s32 time);
s32 Demo_IsWindowOpen(s32 time);
void Demo_StepNext(s32 side, s32 time);
void DemoSprite_Draw(DemoSprite *sprite);
/* flip: 1: left and right, 2: top and bottom */
DemoSprite *Demo_SetSprite(s32 idx, s8 layer, TexFile *tex, s32 picture, s32 x0, s32 y0, s32 x1, s32 y1, s32 r, s32 g, s32 b, s32 a, s32 u0,
                    s32 v0, s32 u1, s32 v1, s32 flip);
DemoSprite *Demo_SetBox(s32 idx, s8 layer, s32 x0, s32 y0, s32 x1, s32 y1, s32 r, s32 g, s32 b, s32 a, s32 flip);
void Demo_ShowSprite(s32 idx, u8 isUsed);
void Demo_PlayBgm(void);

#endif
