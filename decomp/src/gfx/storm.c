#include "common.h"
#include "battle/battle_scene.h"
#include "battle/battle_work.h"
#include "battle/eft_root.h"
#include "gfx/poly.h"
#include "gfx/storm.h"
#include "gfx/tex_set.h"
#include "sys/lib.h"
#include "sys/math3d.h"
#include "sys/vu0.h"

/*
 * A thunderstorm: up to four flashes of lightning far away, and rain around the camera.
 */

#define BOLT_NUM 4
#define BOLT_DIST 5000.0f
#define DROP_NUM 64

#define SCREEN_MAX 0xFFFF

/* Registers of the graphics chip. */
#define GS_PRIM 0
#define GS_RGBAQ 1
#define GS_ST 2
#define GS_XYZF2 4
#define GS_TEX0_1 6
#define GS_ALPHA_1 0x42

typedef struct {
    VuVec pos;
    s32 time; /* 0x10: pictures left */
    s32 duration;
    s32 cloudTex;
    s32 tex;
    s32 delay; /* 0x20 */
    s32 isAlone; /* without the lit cloud above it */
} Bolt; /* 0x30 */

typedef struct {
    VuVec pos;
    VuVec speed;
} RainDrop; /* 0x20 */

typedef struct {
    TexSet tex;
    u8 unk208[8];
    Bolt bolt[BOLT_NUM]; /* 0x210 */
    u8 unk2D0[0x8400];
    RainDrop drop[DROP_NUM]; /* 0x86D0: with two views, half of them for each */
    VuVec eye[2]; /* 0x8ED0: the camera's place in the picture before */
} Storm; /* 0x8EF0 */

typedef struct {
    u64 value;
    u64 reg;
} GsReg;

typedef struct {
    u64 tag;
    u64 vif;
    u64 gifTag;
    u64 gifRegs;
    GsReg reg[15];
} PacketBolt; /* 0x110 */

typedef struct {
    u32 s;
    u32 t;
} StBits;

typedef struct {
    u8 unk0[0x250];
    s32 view;
} StormView;

typedef struct {
    u8 unk0[0x600];
    StormView *view;
} StormViewWork;

void *EftHeap_Alloc(s32 heap, s32 size);
void EftHeap_Free(s32 heap, void *ptr);
s32 EftHeap_GetCur(void);
void *VifList_Begin(void);
void VifList_End(void *packet);
void Mtx24_Get(VuMtx mtx);
void func_00312518(VuMtx out, VuMtx in);

extern VuMtx *gCamera;
extern StormViewWork *gBattleView;

void Storm_Init(EftTask *task, void *param);
void Storm_Term(EftTask *task);
void Storm_Update(EftTask *task);
void Storm_Draw(EftTask *task);
void Storm_LoadTexture(void);
void Bolt_Init(EftTask *task);
void Bolt_Start(Bolt *bolt);
void Rain_Init(void);
void Rain_Update(void);
void Rain_Draw(void);
void Storm_InitMore(void);
void Storm_UpdateMore(void);
void Storm_DrawMore(void);

EftClass gStormClass = { Storm_Update, Storm_Init, Storm_Term, Storm_LoadTexture, Bolt_Init, Storm_Draw };
Storm *gStorm = NULL;

void Storm_Project(s32 *out, VuMtx mtx, f32 *in) {
    __asm__ volatile(
        ".set noreorder\n"
        "lqc2 $vf1,0(%1)\n"
        "lqc2 $vf2,16(%1)\n"
        "lqc2 $vf3,32(%1)\n"
        "lqc2 $vf4,48(%1)\n"
        "lqc2 $vf5,0(%2)\n"
        "vmulax.xyzw $ACC,$vf1,$vf5x\n"
        "vmadday.xyzw $ACC,$vf2,$vf5y\n"
        "vmaddaz.xyzw $ACC,$vf3,$vf5z\n"
        "vmaddw.xyzw $vf6,$vf4,$vf0w\n"
        "vdiv $Q,$vf0w,$vf6w\n"
        "vwaitq\n"
        "vmulq.xyz $vf6,$vf6,$Q\n"
        "vftoi4.xy $vf7,$vf6\n"
        "vftoi0.zw $vf7,$vf6\n"
        ".align 2\n"
        ".set reorder\n"
        "sqc2 $vf7,0(%0)\n"
        :
        : "r"(out), "r"(mtx), "r"(in)
        : "memory");
}

void Storm_Init(EftTask *task, void *param) {
    u32 *file;

    if (gBattle->flags & 0x4000000000000000) {
        file = (u32 *)((u8 *)gBattle->unk4 + 0x40);
    } else {
        file = gBattle->unk4;
    }
    if (gStorm != NULL) {
        EftHeap_Free(EftHeap_GetCur(), gStorm);
        gStorm = NULL;
    }
    gStorm = EftHeap_Alloc(EftHeap_GetCur(), sizeof(Storm));
    memset(gStorm, 0, sizeof(Storm));
    TexSet_Read(&gStorm->tex, file + (file[0xE] >> 2));
    Bolt_Init(task);
    Rain_Init();
    Storm_InitMore();
}

void Storm_Term(EftTask *task) {
    EftHeap_Free(EftHeap_GetCur(), gStorm);
}

void Storm_Update(EftTask *task) {
    Bolt *bolt = gStorm->bolt;
    s32 i;

    TexSet_Send(&gStorm->tex, 1, 0);
    if (gBattle->flags & BATTLE_FLAG_100) {
        return;
    }
    for (i = 0; i < BOLT_NUM; i++, bolt++) {
        if (bolt->delay != 0) {
            bolt->delay--;
        } else if (bolt->time != 0) {
            bolt->time--;
        } else {
            Bolt_Start(bolt);
        }
    }
    Rain_Update();
    Storm_UpdateMore();
}

static __inline__ s32 Storm_IsOnScreen(s32 *pos) {
    if (pos[2] <= 0) {
        return 0;
    } else if (pos[0] > SCREEN_MAX) {
        return 0;
    } else if (pos[0] <= 0) {
        return 0;
    } else if (pos[1] > SCREEN_MAX) {
        return 0;
    } else if (pos[1] <= 0) {
        return 0;
    }
    return 1;
}

#define SET_REG(i, r, v) \
    packet->reg[i].reg = r; \
    packet->reg[i].value = v
#define ST_BITS(i) (st[i].s | ((u64)st[i].t << 32))
#define POS_BITS(p, zPos) ((s64)(p)[0] | (((s64)(zPos)[2] << 32) | ((s64)(p)[1] << 16)) | 0xFF00000000000000)

void Bolt_Draw(Bolt *bolt) {
    VuMtx facing;
    VuMtx view;
    StBits st[2] = { { 0, 0 }, { 0x3F800000, 0x3F800000 } };
    VuVec corner[4] = { /* two corners of the cloud, two of the bolt */
        { -4.0f, -1.5f, 0.0f, 0.0f },
        { 4.0f, 8.0f, 0.0f, 0.0f },
        { -8.0f, -3.0f, 0.0f, 0.0f },
        { 8.0f, -0.0f, 0.0f, 0.0f },
    };
    VuVec world[4];
    IVec4 out[4];
    Storm *storm = gStorm;
    s32 i;
    s32 j;
    f32 brightness;
    u64 light;
    u64 base;
    u64 color;
    PacketBolt *packet;

    brightness = Stage_GetBrightness() * 128.0f;
    sceVu0ScaleVector(corner[0], corner[0], 150.0f);
    sceVu0ScaleVector(corner[1], corner[1], 150.0f);
    sceVu0ScaleVector(corner[2], corner[2], 150.0f);
    sceVu0ScaleVector(corner[3], corner[3], 150.0f);
    sceVu0UnitMatrix(facing);
    if (gCamera != NULL) {
        func_00312518(facing, *gCamera);
    }
    Mtx24_Get(view);
    sceVu0ApplyMatrix(corner[0], facing, corner[0]);
    sceVu0ApplyMatrix(corner[1], facing, corner[1]);
    sceVu0ApplyMatrix(corner[2], facing, corner[2]);
    sceVu0ApplyMatrix(corner[3], facing, corner[3]);
    light = brightness;
    base = light | 0x3F80000000000000;
    base |= (light << 16) | (light << 8);
    for (i = 0; i < BOLT_NUM; i++, bolt++) {
        if (bolt->time == 0 || bolt->delay != 0) {
            continue;
        }
        color = base | ((s64)(bolt->time * 128 / bolt->duration) << 24);
        for (j = 0; j < 4; j++) {
            sceVu0AddVector(world[j], corner[j], bolt->pos);
            Storm_Project(out[j], view, world[j]);
            if (!Storm_IsOnScreen(out[j])) {
                break;
            }
        }
        if (j != 4) {
            continue;
        }
        if (bolt->isAlone) {
            PacketBolt *p = (PacketBolt *)gPacketCur;
            u64 *st1;

            gPacketCur += 0xA0;
            st1 = &p->reg[6].value;
            packet = p;
            packet->tag = PACKET_TAG(9);
            packet->gifTag = 0x1000000000008008;
            packet->gifRegs = 0xE;
            SET_REG(0, GS_PRIM, 0x5E);
            SET_REG(1, GS_TEX0_1, storm->tex.entry[bolt->tex].tex0);
            SET_REG(2, GS_RGBAQ, color);
            SET_REG(3, GS_ST, ST_BITS(0));
            SET_REG(4, GS_XYZF2, POS_BITS(out[2], out[2]));
            SET_REG(5, GS_RGBAQ, color);
            packet->reg[6].reg = GS_ST;
            *st1 = ST_BITS(1);
            SET_REG(7, GS_XYZF2, POS_BITS(out[3], out[3]));
            Packet_Add(p, out[0][2] >> 8, 1);
            packet = NULL; /* has no effect, but without it the compiler makes one of `p` and `packet` */
        } else {
            PacketBolt *packet = (PacketBolt *)gPacketCur;

            gPacketCur += 0x110;
            packet->tag = PACKET_TAG(16);
            packet->gifTag = 0x100000000000800F;
            packet->gifRegs = 0xE;
            SET_REG(0, GS_PRIM, 0x5E);
            SET_REG(1, GS_TEX0_1, storm->tex.entry[bolt->cloudTex].tex0);
            SET_REG(2, GS_RGBAQ, color);
            SET_REG(3, GS_ST, ST_BITS(0));
            SET_REG(4, GS_XYZF2, POS_BITS(out[0], out[0]));
            SET_REG(5, GS_RGBAQ, color);
            SET_REG(6, GS_ST, ST_BITS(1));
            SET_REG(7, GS_XYZF2, POS_BITS(out[1], out[0]));
            SET_REG(8, GS_TEX0_1, storm->tex.entry[bolt->tex].tex0);
            SET_REG(9, GS_RGBAQ, color);
            SET_REG(10, GS_ST, ST_BITS(0));
            SET_REG(11, GS_XYZF2, POS_BITS(out[2], out[2]));
            SET_REG(12, GS_RGBAQ, color);
            SET_REG(13, GS_ST, ST_BITS(1));
            SET_REG(14, GS_XYZF2, POS_BITS(out[3], out[3]));
            Packet_Add(packet, out[0][2] >> 8, 1);
        }
    }
}

void Storm_Draw(EftTask *task) {
    Bolt_Draw(gStorm->bolt);
    Rain_Draw();
    Storm_DrawMore();
}

void Storm_LoadTexture(void) {
}

void Bolt_Init(EftTask *task) {
    Bolt *bolt = gStorm->bolt;
    s32 i;

    for (i = 0; i < BOLT_NUM; i++, bolt++) {
        Bolt_Start(bolt);
    }
}

void Bolt_Start(Bolt *bolt) {
    VuVec diff;
    Bolt *other;
    f32 dist;
    s32 i;

    dist = ((rand() & 0x3FF) - 0x1FF) + BOLT_DIST;
    bolt->pos[0] = (rand() & 0x1FF) - 0xFF;
    bolt->pos[1] = 0.0f;
    bolt->pos[2] = (rand() & 0xFF) - 0x1F;
    bolt->pos[3] = 1.0f;
    if (bolt->pos[0] == 0.0f && bolt->pos[2] == 0.0f) {
        bolt->pos[0] = 1.0f;
    }
    sceVu0Normalize(bolt->pos, bolt->pos);
    sceVu0ScaleVector(bolt->pos, bolt->pos, dist);
    bolt->duration = bolt->time = ((rand() & 0x1F) + 0x20U) / 2;
    bolt->cloudTex = (u32)rand() % 3;
    bolt->tex = (rand() & 1) + (rand() & 1) + 3;
    bolt->pos[1] = -700.0f;
    bolt->delay = (rand() & 1) / 2 + 1; /* always 1 */
    if (dist < BOLT_DIST) {
        bolt->isAlone = 1;
    } else {
        bolt->isAlone = rand() & 1;
    }
    /* None too near to another. */
    other = gStorm->bolt;
    for (i = 0; i < BOLT_NUM; i++, other++) {
        if (other != bolt && other->time != 0) {
            sceVu0SubVector(diff, other->pos, bolt->pos);
            if (sceVu0InnerProduct(diff, diff) < 490000.0f) {
                bolt->time = 0;
                break;
            }
        }
    }
}

void Rain_Init(void) {
    RainDrop *drop = gStorm->drop;
    s32 i;

    for (i = 0; i < DROP_NUM; i++, drop++) {
        drop->pos[0] = ((rand() & 0x3FF) - 0x1FF) + 0.0f;
        drop->pos[1] = ((rand() & 0x3FF) - 0x1FF) + 0.0f;
        drop->pos[2] = ((rand() & 0x3FF) - 0x1FF) + 0.0f;
        drop->pos[3] = 1.0f;
        drop->speed[0] = 0.0f;
        drop->speed[1] = 19.6f;
        drop->speed[2] = 0.0f;
        drop->speed[3] = 0.0f;
    }
}

void Rain_Update(void) {
    RainDrop *drop = gStorm->drop;
    s32 i;

    for (i = 0; i < DROP_NUM; i++, drop++) {
        sceVu0AddVector(drop->pos, drop->pos, drop->speed);
    }
}

/* Writes the drops as lines that are `move` long; returns the end of the packet. */
u64 *Rain_Write(u64 *packet, VuMtx mtx, RainDrop *drop, s32 num, f32 *move) {
    IVec4 outA;
    IVec4 outB;
    VuVec a;
    VuVec b;
    s32 i;

    for (i = 0; i < num; i++, drop++) {
        sceVu0CopyVector(a, drop->pos);
        sceVu0AddVector(b, drop->pos, move);
        Storm_Project(outA, mtx, a);
        Storm_Project(outB, mtx, b);
        if (Storm_IsOnScreen(outA) || Storm_IsOnScreen(outB)) {
            packet[0] = 0x4400000000000001;
            packet[1] = 0x5510;
            packet += 2;
            packet[0] = 0x41;
            packet[1] = 0x3F80000010606060;
            packet += 2;
            packet[0] = (s64)outA[0] | ((s64)outA[1] << 16) | ((s64)outA[2] << 32);
            packet[1] = (s64)outB[0] | ((s64)outB[1] << 16) | ((s64)outB[2] << 32);
            packet += 2;
        }
    }
    return packet;
}

/* Drops that are too far from the camera come back in on the other side. */
void Rain_Wrap(f32 *eye, RainDrop *drop, s32 num) {
    s32 i;

    for (i = 0; i < num; i++, drop++) {
        if (drop->pos[0] > eye[0] + 100.0f) {
            drop->pos[0] -= 200.0f;
        }
        if (drop->pos[0] < eye[0] - 100.0f) {
            drop->pos[0] += 200.0f;
        }
        if (drop->pos[1] > eye[1] + 100.0f) {
            drop->pos[0] = eye[0] + ((rand() & 0x3FF) - 0x1FF) * 0.25f;
            drop->pos[1] -= 200.0f;
            drop->pos[2] = eye[2] + ((rand() & 0x3FF) - 0x1FF) * 0.25f;
        }
        if (drop->pos[1] < eye[1] - 100.0f) {
            drop->pos[0] = eye[0] + ((rand() & 0x3FF) - 0x1FF) * 0.25f;
            drop->pos[1] += 200.0f;
            drop->pos[2] = eye[2] + ((rand() & 0x3FF) - 0x1FF) * 0.25f;
        }
        if (drop->pos[2] > eye[2] + 100.0f) {
            drop->pos[2] -= 200.0f;
        }
        if (drop->pos[2] < eye[2] - 100.0f) {
            drop->pos[2] += 200.0f;
        }
    }
}

void Rain_Draw(void) {
    VuMtx view;
    s32 side = gBattleView->view->view;
    VuVec eye = { 0.0f, 0.0f, 150.0f, 1.0f }; /* the middle of the rain, seen from the camera */
    VuVec move;
    VuVec diff;
    VuMtx inverse;
    u64 *packet;

    memset(move, 0, sizeof(move));
    move[1] = 100.0f;
    packet = VifList_Begin();
    packet[0] = PACKET_GIF_REG;
    packet[1] = 0xE;
    packet += 2;
    packet[0] = 0x44;
    packet[1] = GS_ALPHA_1;
    packet += 2;
    sceVu0InversMatrix(inverse, *gCamera);
    sceVu0ApplyMatrix(eye, inverse, eye);
    sceVu0SubVector(diff, gStorm->eye[side], inverse[3]);
    sceVu0AddVector(move, move, diff);
    sceVu0Normalize(move, move);
    sceVu0ScaleVector(move, move, 20.0f);
    sceVu0CopyVector(gStorm->eye[side], inverse[3]);
    Mtx24_Get(view);
    if (!(gBattle->flags & BATTLE_FLAG_SPLIT)) {
        Rain_Wrap(eye, gStorm->drop, DROP_NUM);
        packet = Rain_Write(packet, view, gStorm->drop, DROP_NUM, move);
    } else if (side != 0) {
        Rain_Wrap(eye, gStorm->drop, DROP_NUM / 2);
        packet = Rain_Write(packet, view, gStorm->drop, DROP_NUM / 2, move);
    } else {
        Rain_Wrap(eye, &gStorm->drop[DROP_NUM / 2], DROP_NUM / 2);
        packet = Rain_Write(packet, view, &gStorm->drop[DROP_NUM / 2], DROP_NUM / 2, move);
    }
    VifList_End(packet);
}

void Storm_InitMore(void) {
}

void Storm_UpdateMore(void) {
}

void Storm_DrawMore(void) {
}
