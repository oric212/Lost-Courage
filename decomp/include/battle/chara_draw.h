#ifndef BATTLE_CHARA_DRAW_H
#define BATTLE_CHARA_DRAW_H

#include "battle/chara.h"
#include "gfx/camera.h"
#include "sys/vu0.h"

/*
 * The models of fighters and things as the code behind their poses sees them: drawing, mouths, shadows, parts, chains.
 * The same structures as CharaModel and CharaModelWork in battle/chara_model.h, with other fields.
 */

/* A picture of a set, see ModelTexEntry. */
typedef struct {
    u8 unk0[0x30];
    u64 tex0; /* 0x30 */
    u8 *pixels;
    u8 *clut;
} DrawTexEntry; /* 0x40 */

typedef struct {
    u32 num;
    s32 unk4[3];
    DrawTexEntry *entry; /* 0x10 */
} DrawTex;

/* The model in the file, see ModelData. */
typedef struct {
    s32 flags;
    s32 mesh;
    u8 unk8[0x1B];
    u8 tex2; /* 0x23: a picture with a second layer (guess) */
    u8 texFirst;
    u8 texNum;
    u8 unk26;
    u8 unk27;
    u8 tex2Idx; /* 0x28 */
    u8 tex2Num;
} DrawFile;

#define DRAW_FILE_FOG 0x1 /* a second layer that fades with the distance (guess) */
#define DRAW_FILE_NO_NODE_2E 0x200000
#define DRAW_FILE_FACES 0xC00000 /* the mouth is a turn of the jaw, not a picture (guess) */
#define DRAW_FILE_FACES_WIDE 0x400000
#define DRAW_FILE_1000000 0x1000000

/* A part of the model in the file, see ModelPart. */
typedef struct {
    s32 size;
    u16 popNum;
    u16 isLast;
    u16 hasMesh;
    u16 id;
    u16 flags; /* 1: it has a second layer (guess) */
    u8 unkE[2];
    VuVec unk10;
    VuVec unk20;
    u8 unk30[0x30];
    u32 mesh[4]; /* 0x60 */
} DrawPart;

#define NEXT_DRAW_PART(part) ((DrawPart *)((u8 *)(part) + (part)->size))

/* A part of the model in play, see ModelNode. */
typedef struct DrawNode {
    VuMtx mtx;
    VuMtx unk40;
    VuVec pos; /* 0x80 */
    VuVec turn;
    u8 unkA0[0x30];
    s32 flags; /* 0xD0 */
    s32 id;
    struct DrawNode *prev;
    struct DrawNode *next;
} DrawNode; /* 0xE0 */

typedef struct {
    DrawNode *first;
    DrawNode *cur;
} DrawNodeList;

/* A mouth that moves: which picture is shown, or how far it is turned. */
typedef struct {
    f32 x;
    f32 y;
    f32 z;
    u32 time;
} FaceTurn;

typedef struct {
    s16 time;
    s16 pic;
} FacePic;

/* The mouth moves of a voice: when they begin. */
typedef struct {
    u16 time;
    u16 kind; /* 0: talks, 1 and 3: closed (guess) */
} VoiceMark;

typedef struct {
    u8 unk0[8];
    u16 num;
    u8 unkA[6];
    VoiceMark mark[1]; /* 0x10 */
} VoiceMarks;

#define CHAIN_LINKS 12
#define LIMB_LINKS 8

/*
 * Settings of the parts that hang down and swing: the chains (gfx/chara_chain.c), one value for each link, and the limbs
 * (chara_limb.c). Angles are in degrees.
 */
typedef struct {
    u8 chainNode[CHAIN_LINKS];
    f32 restX[CHAIN_LINKS]; /* 0xC: the direction it hangs in when nothing pulls */
    f32 restY[CHAIN_LINKS];
    f32 restZ[CHAIN_LINKS];
    u8 axis[CHAIN_LINKS]; /* 0x9C: 0 to 2, the axis it bends around when it may bend only one way (guess) */
    s16 axisAngle[CHAIN_LINKS];
    u8 axisLimit[CHAIN_LINKS]; /* 0xC0: 0: no such limit */
    f32 pull[CHAIN_LINKS];     /* 0xCC: how much of its movement it keeps */
    f32 pullRate[CHAIN_LINKS];
    s8 windSpeed[CHAIN_LINKS]; /* 0x12C */
    s16 windAngle[CHAIN_LINKS];
    u8 swingLimit[CHAIN_LINKS]; /* 0x150 */
    f32 swing[CHAIN_LINKS];
    f32 bend[CHAIN_LINKS]; /* 0x18C */
    u8 bendLimit[CHAIN_LINKS];
    f32 stiff[CHAIN_LINKS]; /* 0x1C8 */
    f32 weight[CHAIN_LINKS];
    u8 slow[CHAIN_LINKS]; /* 0x228: percent */
    u8 limbNode[LIMB_LINKS]; /* 0x234 */
    s8 limbAngle[LIMB_LINKS];
    f32 limbWeight[LIMB_LINKS]; /* 0x244 */
    f32 limbSwing[LIMB_LINKS];
    s8 limbMin[LIMB_LINKS]; /* 0x284 */
    s8 limbMax[LIMB_LINKS];
} ChainSettings;

/* A link in play, see ChainLink in gfx/chara_chain.c. */
typedef struct SwayLink {
    VuVec turn; /* of the last picture */
    VuVec last; /* 0x10: chains: how it moved; limbs: the turn of the link above */
    s8 part;    /* 0x20: place in the settings, -1: unused */
    s8 node;
    s8 unk22;
    s8 depth;
    struct SwayLink *parent; /* 0x24 */
    f32 wind[3];             /* 0x28: angles that run on, for the strength of the wind */
    f32 swing[3];            /* 0x34: the same for the swinging to and fro */
} SwayLink; /* 0x40 */

typedef struct {
    SwayLink link[CHAIN_LINKS];
    s32 num; /* 0x300 */
    s32 unk304[3];
} SwayChain;

typedef struct {
    SwayLink link[LIMB_LINKS];
    s32 num; /* 0x200 */
    s32 unk204[3];
} SwayLimb;

typedef struct {
    u8 unk0[0x28];
    DrawFile *data;
    DrawPart *mesh;
    DrawTex *tex; /* 0x30 */
    DrawTex *texB;
    DrawTex *texC; /* the mouths */
    DrawTex *texD;
    u8 unk40[0x6F8];
    u32 *unk738[11]; /* meshes with another mouth (guess) */
    VoiceMarks *voice[100]; /* 0x764 */
    u8 unk8F4[0x4C];
    ChainSettings *chain; /* 0x940 */
    u8 unk944[0x34];
} DrawFiles; /* 0x978 */

typedef union {
    s32 all;
    struct {
        u32 bit0 : 1;
        u32 bit1 : 1;
        u32 bit2 : 1;
        u32 bit3 : 1;
        u32 bit4 : 1;
        u32 bit5 : 1;
        u32 bit6 : 1;
        u32 bit7 : 1;
        u32 bit8 : 1;
        u32 bit9 : 12;
        u32 bit21 : 1;
        u32 bit22 : 2;
        u32 bit24 : 1;
        u32 bit25 : 3;
        u32 bit28 : 1;
        u32 bit29 : 3;
    } b;
} DrawFlags;

/* DrawFlags */
#define DRAW_2 0x2 /* it is seen */
#define DRAW_8 0x8 /* its second layer is drawn */
#define DRAW_10 0x10 /* it throws a shadow */
#define DRAW_LIGHT_STAGE 0x10000 /* where its light comes from and its colour, see CharaDraw_SetLight */
#define DRAW_LIGHT_EYE 0x20000
#define DRAW_LIGHT_FADE 0x40000
#define DRAW_LIGHT_SIDE 0x80000
#define DRAW_LIGHT_100000 0x100000
#define DRAW_LIGHT_200000 0x200000
#define DRAW_LIGHT_COLOR 0x400000
#define DRAW_LIGHTS 0xFF0000
#define DRAW_1000000 0x1000000
#define DRAW_2000000 0x2000000
#define DRAW_4000000 0x4000000 /* the eyes' picture is that of CharaFace_SetFixed */
#define DRAW_8000000 0x8000000 /* the eyes don't blink */
#define DRAW_20000000 0x20000000
#define DRAW_40000000 0x40000000
#define DRAW_80000000 0x80000000

/* How a model is drawn in one view. */
typedef struct {
    DrawFlags flags;
    s32 unk4[3];
    VuVec light; /* 0x10: direction */
    VuVec color; /* 0x20 */
    f32 unk30;   /* 0x30: 1 near, 0 far away */
    f32 fog;     /* 0 to 128 */
    f32 layer;   /* 0x38: strength of the second layer, 0 to 128 */
    f32 depth;
} DrawView; /* 0x40 */

typedef struct {
    DrawFlags flags;
    s32 slot;
    s32 viewFlags; /* 0x8: those of all views together */
    s32 unkC;
    DrawView view[2]; /* 0x10 */
    DrawView *cur;    /* 0x90 */
    u8 unk94[0x14];
    f32 unkA8;
    f32 fogNear;
    f32 fogFar;
    f32 layerNear;
    f32 layerFar; /* 0xB8 */
    s32 vramA;
    s32 vramB; /* 0xC0 */
    s32 vramC;
    s32 vramD;
    s32 vramE;
    VuVec color; /* 0xD0 */
} CharaDraw; /* 0xE0 */

typedef struct {
    s32 blinkTime; /* until the eyes open or close */
    s32 blinkPic;
    s32 pic;      /* 0x8 */
    s32 fixedPic; /* 0xC */
    s32 mode;     /* 0x10: FACE_* */
    s32 mouth;    /* 0x14: a picture, 0: the usual one */
    f32 end;
    f32 time; /* 0x1C */
    f32 speed;
    s32 num; /* 0x24 */
    FacePic *pics;
    FaceTurn *turns; /* four rows */
    u8 isTalking; /* 0x30 */
    VoiceMark *mark;
    s32 voice; /* 0x38 */
    u16 cur;
    u16 markNum;
    f32 voiceTime; /* 0x40 */
    f32 voiceEnd;
    u8 unk48[8];
    VuVec turn; /* 0x50 */
} CharaFace; /* 0x60 */

/* What a model needs for its shadow. */
typedef struct {
    u32 *packet[2]; /* one for each picture */
    f32 height;     /* 0x8 */
    u8 isUsed;
    u8 isSplit; /* 0xD (guess) */
    u32 num;    /* 0x10: triangles of the stage under it */
    f32 rate;
    s32 unk18;
    s32 unk1C;
    VuVec eye;   /* 0x20: where the light is */
    f32 alpha;   /* 0x30 */
    s32 unk34[3];
    VuMtx view;  /* 0x40 */
    VuMtx proj;  /* 0x80 */
    ColTri tri[0x80]; /* 0xC0 */
} CharaShadow; /* 0x20C0 */

/* See StgShadow. */
typedef struct {
    CharaShadow *out;
    ColBox box;
    ColBox area; /* 0x1C */
} CharaShadowBox;

/* Where it stands, see CharaCoord. */
typedef struct {
    VuVec pos;
    VuVec angle;
    VuVec unk20;
    VuVec unk30;
    VuVec unk40;
    s32 zone; /* 0x50 */
    f32 scale;
    u8 unk58[8];
} DrawPlace; /* 0x60 */

typedef struct {
    s32 idx;
    s32 chara;
    s32 variant;
    s32 isUsed;
    s32 view; /* 0x10 */
    s32 unk14;
    void *desc;
    DrawFiles files; /* 0x1C */
    u8 unk994[0xC];
    DrawPlace place; /* 0x9A0 */
    VuMtx mtx;     /* 0xA00 */
    VuMtx inverse; /* 0xA40 */
    u8 unkA80[0x70];
    CharaDraw draw; /* 0xAF0 */
    u8 unkBD0[0x218];
    DrawNodeList nodes; /* 0xDE8 */
    CharaFace face;     /* 0xDF0 */
    s32 unkE50;
    s32 unkE54;
    f32 white; /* 0xE58: how white it glows */
    u8 unkE5C[0x34];
    CharaShadowBox shadow; /* 0xE90 */
    u8 unkEC4[0xCC];
    ColBox box; /* 0xF90: around the parts */
    f32 unkFA8;
    f32 unkFAC; /* height above the ground (guess) */
    u8 unkFB0[0x10];
    f32 flash; /* 0xFC0 (guess) */
    u8 unkFC4[0xC];
    SwayChain chain; /* 0xFD0 */
    SwayLimb limb;   /* 0x12E0 */
    VuVec move;   /* 0x14F0: how it moved in this picture */
    VuVec push;   /* 0x1500: a push that gets weaker */
    f32 rand;     /* 0x1510: a number between 0 and 1 */
    u8 isPushed;  /* 0x1514: pushed in this picture */
    u8 unk1515[0xB];
} DrawChara; /* 0x1520 */

#define SHADOW_NUM 7

/* Memory of chara_shadow.c. */
typedef struct {
    CharaShadow shadow[SHADOW_NUM];
    VuVec light; /* 0xE540: a point the light goes through (guess) */
    u8 buffer;   /* which of a shadow's two packets is filled */
} CharaShadowWork; /* 0xE560 */

/* A fighter. */
typedef struct {
    DrawChara model;
    u8 unk1520[0x17060];
} DrawFighter; /* 0x18580 */

/* CharaModelWork. */
typedef struct {
    DrawFighter *chara;
    s32 charaNum;
    DrawChara *model;
    s32 modelNum;
    DrawNode node[0x400];
    DrawNode *freeNodes; /* 0x38010 */
    s32 nodeNum;
    Camera *camera[2]; /* 0x38018: of the views */
    s32 slotMask;
    s32 unk38024[3];
    VuVec light; /* 0x38030: a direction */
    u8 unk38040[0x40];
    DrawTex *tex; /* 0x38080 */
} DrawWork;

extern DrawWork *gCharaModels;
extern VuVec gVecZeroPoint; /* 0, 0, 0, 1 */

#define GET_CHARA(i) (&gCharaModels->chara[i].model)

#define BATTLE_FLAG_NO_FOG 0x2000000000000000 /* guess */

#endif
