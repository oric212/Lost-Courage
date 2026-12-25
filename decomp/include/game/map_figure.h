#ifndef GAME_MAP_FIGURE_H
#define GAME_MAP_FIGURE_H

#include "battle/chara_pose.h"
#include "sys/vu0.h"

/* The figures that fly over the map of the story, and the one that walks in a place: the player, followers, an enemy. */

#define FIGURE_PI 3.1415926f
#define FIGURE_TWO_PI 6.2831851f

/* MapFigure.kind */
#define FIGURE_PLAYER 0
#define FIGURE_FOLLOWER_A 1
#define FIGURE_FOLLOWER_B 2
#define FIGURE_ENEMY 3

/* FigurePad.now and the others, besides PAD_*: the sticks as buttons */
#define FIGURE_PAD_LY_LESS 0x10000
#define FIGURE_PAD_LY_MORE 0x20000
#define FIGURE_PAD_LX_LESS 0x40000
#define FIGURE_PAD_LX_MORE 0x80000
#define FIGURE_PAD_RY_LESS 0x100000
#define FIGURE_PAD_RY_MORE 0x200000
#define FIGURE_PAD_RX_LESS 0x400000
#define FIGURE_PAD_RX_MORE 0x800000
#define FIGURE_PAD_L 0x1000000
#define FIGURE_PAD_R 0x2000000
#define FIGURE_PAD_CROSS 0x4000000
#define FIGURE_PAD_MOVE (FIGURE_PAD_L | FIGURE_PAD_CROSS)

/* MapFigure.fx */
#define FIGURE_FX_DASH 1
#define FIGURE_FX_LINES 2
#define FIGURE_FX_SWARM 4

typedef struct {
    VuVec target;
    VuVec pos;   /* 0x10 */
    VuVec angle; /* 0x20 */
    f32 yaw;     /* 0x30 */
    f32 pitch;
    f32 rate;   /* 0x38: how fast it follows */
    u8 isReset; /* 0x3C */
    u8 isFixed; /* it looks at the same point */
} FigureCam;    /* 0x40 */

typedef struct {
    s32 now;
    s32 pressed;
    s32 released;
    f32 leftX; /* 0xC: -1 to 1 */
    f32 leftY;
    f32 rightX;
    f32 rightY;
    f32 moveX; /* 0x1C: the left stick or the cross */
    f32 moveY;
    f32 leftLen; /* 0x24 */
    f32 rightLen;
    f32 moveLen;
} FigurePad; /* 0x30 */

/* What the computer presses. */
typedef struct {
    s32 now;
    f32 leftX;
    f32 leftY;
    f32 rightX;
    f32 rightY;
} FigureInput; /* 0x14 */

typedef struct {
    PoseChara *model;
    s32 idx;
    s32 side;       /* 0x8: CharaModel.view */
    s32 player;     /* the controller, negative: none */
    s32 kind;       /* 0x10: FIGURE_* */
    s32 touchedMask; /* 0x14: characters it stands against, one bit for each */
    s32 facedMask;  /* those that it looks at and that look back */
    s32 point;      /* 0x1C: the place below, negative: none */
    u8 isUsed;      /* 0x20 */
    u8 canTalk;
    s32 fx; /* 0x24 */
    s32 oldFx;
    s32 sounds; /* 0x2C: one bit for each sound to be played */
    s32 voices;
    f32 glow;          /* 0x34 */
    FigureCam cam;     /* 0x40 */
    FigurePad pad;     /* 0x80 */
    FigureInput input; /* 0xB0 */
    VuVec pos;         /* 0xD0 */
    VuVec angle;
    VuVec offset; /* 0xF0: it sways */
    VuVec nodePos;
    VuVec nodeAngle; /* 0x110 */
    VuVec oldPos;
    VuVec move; /* 0x130: with the push */
    VuVec modelMove;
    f32 scale; /* 0x150 */
    f32 speed;
    f32 speedY;
    f32 yaw;      /* 0x15C: where it flies */
    f32 sway[3];  /* 0x160 */
    f32 speedRate; /* 0x16C */
    s32 figureMask; /* 0x170: figures that it touched */
    s32 unk174[3];
    s32 state; /* 0x180 */
    s32 stateTime;
    u8 isOver;  /* 0x188: the state is done */
    s32 motion; /* 0x18C */
    u8 isNew;   /* 0x190: the motion began in this picture */
    u8 isLooped;
} MapFigure; /* 0x1A0 */

typedef struct {
    MapFigure *list;
    s32 num;
    u8 isOver;    /* 0x8: gone from the picture */
    u8 isLeaving; /* 0x9 */
    u8 isEnemyTouched;
} MapFigures; /* 0xC */

extern MapFigures *gMapFigures;

void MapFigure_ResetAll(void);
void MapFigure_Init(s32 num);
void MapFigure_Term(void);
void MapFigure_Update(void);
s32 MapFigure_HasModel(PoseChara *model);
s32 MapFigure_GetState(MapFigure *figure);
s32 MapFigure_GetStateTime(MapFigure *figure);
MapFigure *MapFigure_Get(s32 idx);
s32 MapFigure_FindPoint(MapFigure *figure);
s32 MapFigure_GetPoint(void);

/* map_figure_voice.c */
void MapFigure_AddVoice(MapFigure *figure, s32 bits);
void MapFigure_PlayVoices(MapFigure *figure);

#endif
