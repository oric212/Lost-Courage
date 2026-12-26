#include "common.h"
#include "pc_settings.h"
#include "battle/cam_anim.h"
#include "gfx/camera.h"
#include "gfx/draw_prog.h"
#include "sys/lib.h"
#include "sys/mtx_stack.h"
#include "sys/vif_list.h"

/*
 * The programs of the second vector unit that draw models, and the packets with which they are called: values that go
 * into the unit's memory, then its call. A packet with a model has only the values of that model and goes on with the
 * list of commands that stands in the model's file.
 *
 * The packets are not filled completely here: who asks for one writes the rest of the values himself.
 */

#ifdef BT2_PC
extern CamAnimWork *gCamAnim;
#endif

/* The programs with the packets that load them; each ends where the next one begins. */
extern u8 gProgFighter[];
extern u8 gProgOver[];
extern u8 gProgPlainA[];
extern u8 gProgPlainB[];
extern u8 gProgStill[];
extern u8 gProgStillMtx[];
extern u8 gProgShadow[];
extern u8 gProgStage[];
extern u8 gProgMoving[];
extern u8 gProgEnd[];

#define ADD_PROGRAM(start, end) VifList_AddRef(start, (u32)end - (u32)start)

#define DMA_CNT(num) (0x10000000 | (num))  /* `num` * 16 bytes follow, then the next packet */
#define DMA_CALL(num) (0x50000000 | (num)) /* the same, but first the list at an address */
#define VIF_STCYCL 0x01000000              /* guess */
#define VIF_BASE(addr) (0x03000000 | (addr))
#define VIF_OFFSET(addr) (0x02000000 | (addr))
#define VIF_FLUSH 0x10000000
#define VIF_MSCALF 0x15000000
#define VIF_UNPACK_V4_32(num) (0x6C000000 | ((num) << 16))

/* The first and the last words of a packet with `num` * 16 bytes of values. */
#define SET_HEAD(packet, tag, addr, num)          \
    (packet)[0] = tag;                             \
    (packet)[1] = addr;                            \
    (packet)[2] = VIF_FLUSH;                       \
    (packet)[3] = num

#define SET_TAIL(packet, call, base, offset)      \
    (packet)[0] = call;                            \
    (packet)[1] = VIF_BASE(base);                  \
    (packet)[2] = VIF_OFFSET(offset);              \
    (packet)[3] = 0

#define CALL_PACKET(packet, model, num, base, offset)                                              \
    SET_HEAD(packet, DMA_CALL(num + 1), (u32)(model) & 0xFFFFFFF, VIF_UNPACK_V4_32(num));           \
    SET_TAIL(&(packet)[(num + 1) * 4], VIF_MSCALF, base, offset)

#define CNT_PACKET(packet, num, base, offset)                                \
    SET_HEAD(packet, DMA_CNT(num + 1), 0, VIF_UNPACK_V4_32(num));             \
    SET_TAIL(&(packet)[(num + 1) * 4], 0, base, offset)

#define PACKET_SIZE(num) (((num) + 2) * 16)
#define VALUES(packet, idx) ((void *)&(packet)[(idx) * 4 + 4])

/* A part of a model that moves; the next one follows it. */
typedef struct {
    s32 size;
    s32 popNum; /* how many matrices of the stack end with it */
    s32 isLast;
    s32 hasMesh;
    VuVec pos;    /* 0x10 */
    VuVec angle;  /* 0x20 */
    VuVec unk30;  /* the same as unkD0 */
    VuVec unk40;  /* and unkE0 */
    VuMtx parent; /* 0x50 */
    VuMtx mtx;    /* 0x90 */
    VuVec unkD0;
    VuVec unkE0;
    u32 mesh[1]; /* 0xF0: the commands that draw it */
} MovePart;

typedef struct {
    f32 pos[3];
    u32 time;
    VuVec angle;
} MoveKey; /* 0x20 */

/* The movement of one part; the next one follows it. */
typedef struct {
    u8 unk0[8];
    u16 order; /* of the turns: MTX_ORDER_* */
    u16 keyNum;
    u16 length; /* 0xC, only of the first */
    u16 unkE;
    MoveKey key[1]; /* 0x10 */
} MoveTrack;

static __inline__ void CopyVec(void *out, void *in) {
    __asm__ volatile(
        "lq $7,0(%1)\n"
        "sq $7,0(%0)\n"
        : : "r"(out), "r"(in) : "$7", "memory");
}

/* The stage. */
u32 *DrawProg_CallStage(void *model, f32 alpha) {
    u32 *packet = VifList_Alloc(PACKET_SIZE(13));

    Cur_Store(VALUES(packet, 0));
    Mtx24_Get(VALUES(packet, 4));
    Mtx20_Get(VALUES(packet, 8));
    ((f32 *)packet)[55] = alpha;
    CALL_PACKET(packet, model, 13, 0xD, 0x1F9);
    return packet;
}

u32 *DrawProg_BeginStage(void) {
    u32 *packet;

    ADD_PROGRAM(gProgStage, gProgMoving);
    packet = VifList_Alloc(PACKET_SIZE(13));
    Mtx24_Get(VALUES(packet, 4));
    Mtx20_Get(VALUES(packet, 8));
    CNT_PACKET(packet, 13, 0xD, 0x1F9);
    return packet;
}

/* The fighters. */
u32 *DrawProg_CallChara(void *mesh) {
    u32 *packet = VifList_Alloc(PACKET_SIZE(34));

    CALL_PACKET(packet, mesh, 34, 0x22, 0x1EF);
    return packet;
}

u32 *DrawProg_BeginChara(void) {
    u32 *packet;

    ADD_PROGRAM(gProgFighter, gProgOver);
    packet = VifList_Alloc(PACKET_SIZE(34));
    CNT_PACKET(packet, 34, 0x22, 0x1EF);
    return packet;
}

/* A second picture over a part of a fighter. */
u32 *DrawProg_CallLayer(void *part) {
    u32 *packet = VifList_Alloc(PACKET_SIZE(34));

    CALL_PACKET(packet, (u8 *)part + 0x60, 34, 0x22, 0x1EF);
    return packet;
}

u32 *DrawProg_BeginLayer(void) {
    u32 *packet;

    ADD_PROGRAM(gProgOver, gProgPlainA);
    packet = VifList_Alloc(PACKET_SIZE(34));
    CNT_PACKET(packet, 34, 0x22, 0x1EF);
    return packet;
}

/* A part in one colour. */
u32 *DrawProg_CallFlat(void *part) {
    u32 *packet = VifList_Alloc(PACKET_SIZE(11));

    CALL_PACKET(packet, (u8 *)part + 0x60, 11, 0x13, 0x1F6);
    return packet;
}

u32 *DrawProg_BeginFlat(u8 kind) {
    u32 *packet;

    if (kind) {
        ADD_PROGRAM(gProgPlainB, gProgStill);
    } else {
        ADD_PROGRAM(gProgPlainA, gProgPlainB);
    }
    packet = VifList_Alloc(PACKET_SIZE(19));
    CNT_PACKET(packet, 19, 0x13, 0x1F6);
    return packet;
}

/* Models of the stage that do not move. */
void DrawProg_CallStill(void *model) {
    u32 *packet = VifList_Alloc(PACKET_SIZE(0));

    SET_HEAD(packet, DMA_CALL(1), (u32)model & 0xFFFFFFF, 0);
    SET_TAIL(&packet[4], VIF_MSCALF, 0x8D, 0x1B4);
}

void DrawProg_BeginStill(VuMtx toScreen) {
    u32 *packet;

    ADD_PROGRAM(gProgStill, gProgStillMtx);
    packet = VifList_Alloc(PACKET_SIZE(12));
    sceVu0CopyMatrix(VALUES(packet, 8), toScreen);
    Mtx24_Get(VALUES(packet, 0));
    Mtx20_Get(VALUES(packet, 4));
    CNT_PACKET(packet, 12, 0x8D, 0x1B4);
#ifdef BT2_PC
    /* The shot goes into the command after the values, one that does nothing: the pictures in between read it. */
    if (PC_SETTINGS->shotCamera != (s32)gCamera) {
        PC_SETTINGS->shotCamera = (s32)gCamera;
        PC_SETTINGS->shot++;
    }
    packet[13 * 4 + 3] = (PC_SETTINGS->shot & 0x3FFF) | 0x8000;
    if (gCamAnim == NULL || gCamera != &gCamAnim->camera) {
        packet[13 * 4 + 3] |= 0x4000; /* not a recording: those have cuts of their own */
    }
#endif
}

/* The same with a matrix for each. */
void DrawProg_CallPlaced(void *model, VuMtx mtx) {
    u32 *packet = VifList_Alloc(PACKET_SIZE(4));

    sceVu0CopyMatrix(VALUES(packet, 0), mtx);
    CALL_PACKET(packet, model, 4, 0x8D, 0x1B4);
}

void DrawProg_BeginPlaced(VuMtx toScreen) {
    u32 *packet;

    ADD_PROGRAM(gProgStillMtx, gProgShadow);
    packet = VifList_Alloc(PACKET_SIZE(16));
    sceVu0UnitMatrix(VALUES(packet, 0));
    Mtx24_Get(VALUES(packet, 4));
    sceVu0CopyMatrix(VALUES(packet, 12), toScreen);
    Mtx20_Get(VALUES(packet, 8));
    CNT_PACKET(packet, 16, 0x8D, 0x1B4);
}

#define VIF_DIRECT_TAG 0x6C038000
#define DMA_END 0x70000000

/* Writes the place of the picture and of its palette into the commands of all parts. */
void MovePart_SetTex(void *model, s32 block, s32 clutBlock) {
    MovePart *part = model;

    while (1) {
        if (part->hasMesh) {
            u32 *cur = part->mesh;

            while (*cur != DMA_END) {
                if (*cur == VIF_DIRECT_TAG) {
                    cur[5] |= block;
                    cur[6] |= clutBlock << 5;
                }
                cur++;
            }
        }
        if (part->isLast) {
            break;
        }
        part = (MovePart *)((u8 *)part + part->size);
    }
}

static __inline__ u32 MoveKey_GetTime(MoveKey *key) {
    return key->time;
}

#define COPY_KEY(outPos, outAngle, pos, angle) \
    __asm__ volatile(                           \
        "lq $7,0(%2)\n"                         \
        "sq $7,0(%0)\n"                         \
        "lq $7,0(%3)\n"                         \
        "sq $7,0(%1)\n"                         \
        : : "r"(outPos), "r"(outAngle), "r"(pos), "r"(angle) : "$7", "memory")

#define LERP_KEY(outPos, outAngle, posA, angleA, posB, angleB, rate) \
    __asm__ volatile( \
        "mfc1 $8,%0\n" \
        "qmtc2.ni $8,$vf1\n" \
        "lqc2 $vf2,0(%1)\n" \
        "lqc2 $vf3,0(%2)\n" \
        "lqc2 $vf4,0(%3)\n" \
        "lqc2 $vf5,0(%4)\n" \
        "vsub.xyz $vf6,$vf4,$vf2\n" \
        "vsub.xyz $vf7,$vf5,$vf3\n" \
        "vmulx.xyz $vf8,$vf6,$vf1x\n" \
        "vmulx.xyz $vf9,$vf7,$vf1x\n" \
        "vadd.xyz $vf6,$vf8,$vf2\n" \
        "vadd.xyz $vf7,$vf9,$vf3\n" \
        "sqc2 $vf6,0(%5)\n" \
        "sqc2 $vf7,0(%6)\n" \
        : : "f"(rate), "r"(posA), "r"(angleA), "r"(posB), "r"(angleB), "r"(outPos), "r"(outAngle) : "$8", "memory")

/* Places all parts as they stand at a time of their movement. Without one the order of the turns is read from address 8. */
void MovePart_Pose(void *model, void *anim, VuMtx mtx, f32 time) {
    MovePart *part = model;
    MoveTrack *track = anim;

    Cur_Set(mtx);
    while (1) {
        MtxStack_Push();
        if (track != NULL) {
            s32 num = track->keyNum;
            s32 i;
            MoveKey *key = track->key;

            for (i = 1; i < num; i++) {
                key++;
                if ((f32)MoveKey_GetTime(key - 1) == time) {
                    COPY_KEY(part->pos, part->angle, (key - 1)->pos, (key - 1)->angle);
                    break;
                }
                if ((f32)MoveKey_GetTime(key - 1) < time && time < (f32)MoveKey_GetTime(key)) {
                    f32 past = time - (f32)MoveKey_GetTime(key - 1);
                    f32 rate = past / (f32)(MoveKey_GetTime(key) - MoveKey_GetTime(key - 1));

                    LERP_KEY(part->pos, part->angle, (key - 1)->pos, (key - 1)->angle, key->pos, key->angle, rate);
                    break;
                }
                if ((f32)MoveKey_GetTime(key) == time) {
                    COPY_KEY(part->pos, part->angle, key->pos, key->angle);
                    break;
                }
            }
        }
        part->pos[3] = 1.0f;
        part->angle[3] = 1.0f;
        Cur_Store(part->parent);
        Cur_MoveTurnOrder(part->pos, part->angle, track->order);
        Cur_Store(part->mtx);
        CopyVec(part->unkD0, part->unk30);
        CopyVec(part->unkE0, part->unk40);
        if (part->popNum) {
            MtxStack_Pop(part->popNum);
        }
        if (part->isLast) {
            break;
        }
        part = (MovePart *)((u8 *)part + part->size);
        if (track != NULL) {
            track = (MoveTrack *)&track->key[track->keyNum];
        }
    }
}

void MovePart_Draw(void *model) {
    MovePart *part = model;

    while (1) {
        if (part->hasMesh) {
            u32 *packet = DrawProg_CallMoving(part);

            sceVu0CopyMatrix(VALUES(packet, 4), part->parent);
            sceVu0CopyMatrix(VALUES(packet, 0), part->mtx);
            sceVu0CopyVector(VALUES(packet, 8), part->unkD0);
            sceVu0CopyVector(VALUES(packet, 9), part->unkE0);
        }
        if (part->isLast) {
            break;
        }
        part = (MovePart *)((u8 *)part + part->size);
    }
}

/* The parts of a model that moves. */
u32 *DrawProg_CallMoving(void *part) {
    u32 *packet = VifList_Alloc(PACKET_SIZE(10));

    CALL_PACKET(packet, (u8 *)part + 0xF0, 10, 0x12, 0x1F7);
    return packet;
}

u32 *DrawProg_BeginMoving(void) {
    u32 *packet;

    ADD_PROGRAM(gProgMoving, gProgEnd);
    packet = VifList_Alloc(PACKET_SIZE(18));
    CNT_PACKET(packet, 18, 0x12, 0x1F7);
    return packet;
}

/* The shadows of the fighters on the stage. */
void DrawProg_CallShadow(void *model) {
    u32 *packet = VifList_Alloc(PACKET_SIZE(0));

    SET_HEAD(packet, DMA_CALL(1), (u32)model & 0xFFFFFFF, 0);
    SET_TAIL(&packet[4], VIF_MSCALF, 0x92, 0x1B2);
}

void DrawProg_BeginShadow(Camera *camera, VuMtx mtx, f32 *color) {
    u32 *packet;

    ADD_PROGRAM(gProgShadow, gProgStage);
    packet = VifList_Alloc(PACKET_SIZE(17));
    memset(packet, 0, PACKET_SIZE(17));
    sceVu0CopyMatrix(VALUES(packet, 8), camera->toGs);
    sceVu0MulMatrix(VALUES(packet, 0), camera->proj, camera->view);
    sceVu0MulMatrix(VALUES(packet, 4), camera->clip, camera->view);
    sceVu0CopyMatrix(VALUES(packet, 12), mtx);
    sceVu0CopyVector(VALUES(packet, 16), color);
    CNT_PACKET(packet, 17, 0x92, 0x1B2);
}
