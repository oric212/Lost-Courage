#include "common.h"
#include "battle/battle_scene.h"
#include "battle/battle_work.h"
#include "battle/eft_root.h"
#include "battle/stg_col.h"
#include "gfx/poly.h"
#include "gfx/tex_set.h"
#include "gfx/weather.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/*
 * Particles that drift with the wind around the camera, such as snow or dust. They live in a box in front of the
 * camera: one that leaves it on one side comes back in on the other.
 */

#define PTCL_NUM 30
#define PTCL_FADE 3 /* pictures until one that came back in is fully visible */
#define VIEW_TIME 30.0f
#define BOX_DIST 55.0f
#define BOX_HALF 40.0f
#define SPEED_MAX 0.4f

#define WEATHER_ON_GROUND 0x1 /* fades out below the height 0 */
#define WEATHER_NO_HEIGHT 0x2 /* visible the same at every height */

/* Registers of the graphics chip. */
#define GS_PRIM 0
#define GS_RGBAQ 1
#define GS_ST 2
#define GS_XYZF2 4
#define GS_TEX0_1 6
#define REG_RGBAQ(r, g, b, a) \
    ((u64)(r) | ((u64)(g) << 8) | ((u64)(b) << 16) | ((a) << 24) | ((u64)0x3F800000 << 32))

typedef struct {
    VuVec pos;
    VuVec speed;
    u64 color; /* 0x20 */
    s32 fade;
    s32 tex;
} WeatherPtcl; /* 0x30 */

/* The camera's place in the picture before, for each side. */
typedef struct {
    VuVec eye[2];
    s32 time[2]; /* 0x20: how long it has been moving */
    u8 unk28[8];
} WeatherView; /* 0x30 */

typedef struct {
    EftGroup *group;
    u8 unk4[4];
    TexSet tex; /* 0x8 */
    s32 color[4]; /* 0x210 */
    VuVec wind; /* 0x220 */
    VuVec curWind; /* 0x230: with the swing */
    WeatherView view; /* 0x240 */
    u8 unk270[0x30];
    s32 angle; /* 0x2A0: of the swing, in degrees */
    s32 num;
    s32 flags;
    f32 size;
    u8 isEnabled; /* 0x2B0 */
} Weather; /* 0x2C0 */

/* The settings in a stage's file. */
typedef struct {
    u8 unk0;
    u8 flags;
    u8 num;
    u8 unk3;
    f32 wind[3];
    f32 size; /* 0x10 */
} StageWeather;

typedef struct {
    u64 value;
    u64 reg;
} GsReg;

typedef struct {
    u64 tag;
    u64 vif;
    u64 gifTag;
    u64 gifRegs;
    GsReg reg[8];
} PacketPtcl; /* 0xA0 */

typedef struct {
    u32 s;
    u32 t;
} StBits;

/* The stage's lights: `pos[i][3]` is how far one reaches. */
typedef struct {
    VuVec pos[16];
    s32 num;
} StageLights;

void *func_001EBEB8(s32 heap, s32 size);
void func_001EBF50(s32 heap, void *ptr);
s32 func_001EBFD8(void);
StageWeather *func_002768D8(s32 kind);
s32 func_00276AC8(void);
s32 func_00276D00(void);
void func_00282468(s32 *color);
void func_0029D920(VuMtx mtx);

extern VuMtx *D_00387A34;
extern StageLights D_003B0580;

void Weather_Init(EftTask *task, void *param);
void Weather_Term(EftTask *task);
void Weather_Update(EftTask *task);
void WeatherPtcl_Init(EftTask *task, void *param);
void WeatherPtcl_Term(EftTask *task);
void WeatherPtcl_Update(EftTask *task);
void WeatherPtcl_Stub(EftTask *task);
void WeatherPtcl_Reset(EftTask *task);
void WeatherPtcl_Draw(EftTask *task);

EftClass gWeatherClass = { Weather_Update, Weather_Init, Weather_Term };
EftClass gWeatherPtclClass = { WeatherPtcl_Update, WeatherPtcl_Init, WeatherPtcl_Term, WeatherPtcl_Stub,
                               WeatherPtcl_Reset, WeatherPtcl_Draw };
Weather *gWeather = NULL;

void Weather_Sub(f32 *out, f32 *a, f32 *b) {
    __asm__ volatile(
        ".set noreorder\n"
        "lqc2 $vf1,0(%1)\n"
        "lqc2 $vf2,0(%2)\n"
        "vsub.xyz $vf1,$vf1,$vf2\n"
        "vnop\n"
        "vnop\n"
        "vnop\n"
        "vnop\n"
        ".align 2\n"
        ".set reorder\n"
        "sqc2 $vf1,0(%0)\n"
        :
        : "r"(out), "r"(a), "r"(b)
        : "memory");
}

void Weather_Add(f32 *out, f32 *a, f32 *b) {
    __asm__ volatile(
        ".set noreorder\n"
        "lqc2 $vf1,0(%1)\n"
        "lqc2 $vf2,0(%2)\n"
        "vadd.xyz $vf1,$vf1,$vf2\n"
        "vnop\n"
        "vnop\n"
        "vnop\n"
        "vnop\n"
        ".align 2\n"
        ".set reorder\n"
        "sqc2 $vf1,0(%0)\n"
        :
        : "r"(out), "r"(a), "r"(b)
        : "memory");
}

/* Outside of which sides of the box from -w to w: two bits each for x, y, z, first the upper side. */
s32 Weather_ClipCode(f32 *pos) {
    s32 code;

    __asm__ volatile(
        ".set noreorder\n"
        "lqc2 $vf1,0(%1)\n"
        "vclipw.xyz $vf1,$vf1w\n"
        "vnop\n"
        "vnop\n"
        "vnop\n"
        "vnop\n"
        "vnop\n"
        "cfc2.ni %0,$vi18\n"
        ".set reorder\n"
        : "=r"(code)
        : "r"(pos));
    return code & 0x3F;
}

f32 Weather_GetDistance(f32 *a, f32 *b) {
    register f32 dist;

    __asm__ volatile(
        ".set noreorder\n"
        "lqc2 $vf1,0(%1)\n"
        "lqc2 $vf2,0(%2)\n"
        "vsub.xyz $vf2,$vf2,$vf1\n"
        "vmul.xyz $vf1,$vf2,$vf2\n"
        "vmr32.xy $vf2,$vf1\n"
        "vmr32.x $vf3,$vf2\n"
        "vadd.x $vf4,$vf1,$vf2\n"
        "vadd.x $vf2,$vf3,$vf4\n"
        ".word 0x4A2203BD\n" /* vsqrt $Q,$vf2x, with a bit set that the assembler leaves out */
        "vwaitq\n"
        "cfc2.ni $2,$vi22\n"
        "mtc1 $2,%0\n"
        ".set reorder\n"
        : "=f"(dist)
        : "r"(a), "r"(b)
        : "$2");
    return dist;
}

void Weather_Project(s32 *out, VuMtx mtx, f32 *in) {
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

void Weather_Setup(StageWeather *stage) {
    gWeather->size = stage->size;
    gWeather->num = stage->num;
    gWeather->wind[0] = stage->wind[0];
    gWeather->wind[1] = stage->wind[1];
    gWeather->wind[2] = stage->wind[2];
    gWeather->flags = stage->flags;
}

void Weather_Init(EftTask *task, void *param) {
    StageWeather *stage;
    u32 *file;

    gWeather = func_001EBEB8(func_001EBFD8(), sizeof(Weather));
    memset(gWeather, 0, sizeof(Weather));
    gWeather->group = NULL;
    gWeather->angle = 0;
    gWeather->color[0] = 0x80;
    gWeather->color[1] = 0x80;
    gWeather->color[2] = 0x80;
    gWeather->color[3] = 0x80;
    stage = func_002768D8(6);
    switch (func_00276AC8()) {
    case 1:
    case 5:
    case 8:
    case 14:
    case 15:
        Weather_Setup(stage);
        break;
    default:
        if (func_00276D00()) {
            Weather_Setup(stage);
        }
        break;
    }
    if (gBattle->flags & 0x4000000000000000) {
        file = (u32 *)((u8 *)gBattle->unk4 + 0x40);
    } else {
        file = gBattle->unk4;
    }
    func_001F3DC8(&gWeather->tex, file + (file[11] >> 2));
    gWeather->group = func_001F3048(task, 1, sizeof(WeatherPtcl) * PTCL_NUM);
    gWeather->isEnabled = 1;
    func_001F3398(gWeather->group, &gWeatherPtclClass, NULL);
}

void Weather_Term(EftTask *task) {
    if (gWeather != NULL) {
        func_001EBF50(func_001EBFD8(), gWeather);
        gWeather = NULL;
    }
}

void Weather_Update(EftTask *task) {
    f32 angle;

    if (gWeather == NULL) {
        return;
    }
    angle = gWeather->angle * 3.1415927f / 180.0f;
    Vec4_Copy(gWeather->curWind, gWeather->wind);
    gWeather->curWind[0] += sinf(angle) * 0.3f;
    gWeather->curWind[2] += sinf(angle) * 0.3f;
    gWeather->angle = (gWeather->angle + (rand() & 3)) % 360;
}

void WeatherPtcl_Init(EftTask *task, void *param) {
    WeatherPtcl_Reset(task);
}

void WeatherPtcl_Term(EftTask *task) {
}

void WeatherPtcl_Move(WeatherPtcl *ptcl, WeatherView *view, s32 num) {
    VuVec center;
    VuVec pos;
    VuVec eye;
    VuMtx mtx;
    VuMtx world;
    s32 fog[4];
    VuVec diff;
    s32 i;
    s32 side = BtlScene_IsSecondView();
    s32 jump = 0;
    s32 flags = gWeather->flags;
    f32 size = gWeather->size;
    f32 dist;
    f32 height;
    f32 alpha;
    f32 strength;
    f32 light;
    f32 rate;
    s32 code;
    s32 r;
    s32 g;
    s32 b;
    s32 j;

    Vec4_Set(center, 0.0f, 0.0f, BOX_DIST, 0.0f);
    Mtx_StoreIdentity(world);
    if (D_00387A34 != NULL) {
        Mtx_Copy(mtx, *D_00387A34);
        Mtx_InverseRT(world, mtx);
    }
    Vec4_Copy(eye, world[3]);
    dist = Weather_GetDistance(eye, view->eye[side]);
    if (dist > 15.0f) {
        jump = 2;
        view->time[side] = 0;
    } else if (dist > 4.0f) {
        jump = 1;
        if (view->time[side] < 15) {
            view->time[side]++;
        }
    } else if (view->time[side] != 0) {
        jump = 1;
        view->time[side]--;
    }
    Vec4_Copy(view->eye[side], eye);
    Weather_Sub(mtx[3], mtx[3], center);
    for (i = 0; i < num; i++, ptcl++) {
        ptcl->speed[0] += ((rand() & 0x1FF) - 0xFF) * (1.0f / 255.0f) * 0.02f;
        ptcl->speed[1] += ((rand() & 0x1FF) - 0xFF) * (1.0f / 255.0f) * 0.02f;
        ptcl->speed[2] += ((rand() & 0x1FF) - 0xFF) * (1.0f / 255.0f) * 0.02f;
        if (ptcl->speed[0] < -SPEED_MAX) {
            ptcl->speed[0] = -SPEED_MAX;
        }
        if (ptcl->speed[1] < -SPEED_MAX) {
            ptcl->speed[1] = -SPEED_MAX;
        }
        if (ptcl->speed[2] < -SPEED_MAX) {
            ptcl->speed[2] = -SPEED_MAX;
        }
        if (ptcl->speed[0] > SPEED_MAX) {
            ptcl->speed[0] = SPEED_MAX;
        }
        if (ptcl->speed[1] > SPEED_MAX) {
            ptcl->speed[1] = SPEED_MAX;
        }
        if (ptcl->speed[2] > SPEED_MAX) {
            ptcl->speed[2] = SPEED_MAX;
        }
        Vec4_Copy(pos, ptcl->pos);
        Vec4_Add(pos, pos, gWeather->curWind);
        Vec4_Add(pos, pos, ptcl->speed);
        Mtx_MulVec4(pos, mtx, pos);
        pos[3] = BOX_HALF;
        code = Weather_ClipCode(pos);
        while (code != 0) {
            ptcl->fade = PTCL_FADE;
            if (code & 1) {
                pos[0] += -2.0f * BOX_HALF;
            }
            if (code & 2) {
                pos[0] -= -2.0f * BOX_HALF;
            }
            if (code & 4) {
                pos[1] += -2.0f * BOX_HALF;
            }
            if (code & 8) {
                pos[1] -= -2.0f * BOX_HALF;
            }
            if (code & 0x10) {
                pos[2] += -2.0f * BOX_HALF;
            }
            if (code & 0x20) {
                pos[2] -= -2.0f * BOX_HALF;
            }
            code = Weather_ClipCode(pos);
        }
        if (jump == 2) {
            ptcl->fade = 0;
        }
        Weather_Add(pos, pos, center);
        pos[3] = 1.0f;
        Mtx_MulVec4(pos, world, pos);
        height = pos[1];
        if (flags & WEATHER_NO_HEIGHT) {
            if (height >= 0.0f) {
                height = -149.99999f;
            }
        }
        if (height < -500.0f) {
            height = -500.0f;
        }
        height = 1.0f - height / -500.0f;
        alpha = Weather_GetDistance(eye, pos) * (1.0f / 110.0f);
        if (alpha > 1.0f) {
            alpha = 0.0f;
        } else if (alpha < 0.5f) {
            if (alpha <= 0.1f) {
                alpha = 0.0f;
            } else {
                alpha = (alpha - 0.1f) * 2.5f;
            }
        } else {
            alpha = 1.0f - (alpha - 0.5f) * 2.0f;
        }
        if (ptcl->fade != 0) {
            alpha *= (PTCL_FADE - ptcl->fade) / 3.0f;
            ptcl->fade--;
        }
        if (jump == 1) {
            if (view->time[side] != 0) {
                alpha *= (30 - view->time[side]) / VIEW_TIME;
            }
        }
        alpha *= height;
        if (flags & WEATHER_ON_GROUND) {
            if (pos[1] + (size + 4.0f) > 0.0f) {
                if (pos[1] + size < 0.0f) {
                    alpha *= -((pos[1] + size) / 4.0f);
                } else {
                    alpha = 0.0f;
                }
            }
        }
        r = gWeather->color[0];
        g = gWeather->color[1];
        b = gWeather->color[2];
        strength = 1.0f;
        func_00282468(fog);
        if (fog[3] != 0) {
            r -= fog[3];
            g -= fog[3];
            b -= fog[3];
            if (r < 0) {
                r = 0;
            }
            if (g < 0) {
                g = 0;
            }
            if (b < 0) {
                b = 0;
            }
            strength = 1.0f - fog[3] / 100.0f;
        }
        ptcl->color = REG_RGBAQ(r, g, b, (u64)(u8)(alpha * 128.0f * strength));
        if (func_00276D00()) {
            /* Nothing is visible near a light. */
            light = 1.0f;
            for (j = 0; j < D_003B0580.num; j++) {
                sceVu0SubVector(diff, D_003B0580.pos[j], pos);
                diff[1] = 0.0f;
                diff[3] = 1.0f;
                rate = sceVu0InnerProduct(diff, diff) / (D_003B0580.pos[j][3] * D_003B0580.pos[j][3]);
                if (rate < light) {
                    light = rate;
                }
            }
            if (light < 1.0f) {
                if (light < 0.6f) {
                    ptcl->color = REG_RGBAQ(r, g, b, 0);
                } else {
                    ptcl->color = REG_RGBAQ(r, g, b, (s32)((light - 0.6f) * 2.5f * 128.0f * strength));
                }
            }
        }
        Vec4_Copy(ptcl->pos, pos);
    }
}

void WeatherPtcl_Update(EftTask *task) {
    func_001F3B10(&gWeather->tex, 1, 0);
}

void WeatherPtcl_Stub(EftTask *task) {
}

void WeatherPtcl_Reset(EftTask *task) {
    WeatherPtcl *ptcl = task->work;
    s32 i;

    for (i = 0; i < PTCL_NUM; i++, ptcl++) {
        ptcl->pos[0] = ((rand() & 0x3FF) - 0x1FF) * 0.1f;
        ptcl->pos[1] = ((rand() & 0x3FF) - 0x1FF) * 0.1f;
        ptcl->pos[2] = ((rand() & 0x3FF) - 0x1FF) * 0.1f;
        ptcl->pos[3] = 1.0f;
        ptcl->speed[0] = 0.0f;
        ptcl->speed[1] = 0.0f;
        ptcl->speed[2] = 0.0f;
        ptcl->speed[3] = 0.0f;
        ptcl->color = 0;
        ptcl->fade = 0;
        ptcl->tex = rand() % gWeather->tex.num;
    }
    gWeather->isEnabled = 1;
}

#define SET_REG(i, r, v) \
    packet->reg[i].reg = r; \
    packet->reg[i].value = v
#define ST_BITS(i) (st[i].s | ((u64)st[i].t << 32))
#define POS_BITS(p, zPos) ((s64)(p)[0] | (((s64)(zPos)[2] << 32) | ((s64)(p)[1] << 16)) | 0xFF00000000000000)

void WeatherPtcl_DrawAll(WeatherPtcl *ptcl, s32 num) {
    VuMtx facing;
    VuMtx view;
    StBits st[2] = { { 0, 0 }, { 0x3F800000, 0x3F800000 } };
    VuVec cornerA;
    VuVec cornerB;
    VuVec a;
    VuVec b;
    IVec4 outA;
    IVec4 outB;
    TexEntry *tex;
    PacketPtcl *packet;
    s32 i;

    Vec4_Set(cornerA, -1.0f, -1.0f, 0.0f, 0.0f);
    Vec4_Set(cornerB, 1.0f, 1.0f, 0.0f, 0.0f);
    Vec4_Scale(cornerA, cornerA, gWeather->size);
    Vec4_Scale(cornerB, cornerB, gWeather->size);
    Mtx_StoreIdentity(facing);
    if (D_00387A34 != NULL) {
        Mtx_Transpose(facing, *D_00387A34);
    }
    func_0029D920(view);
    Mtx_MulVec4(cornerA, facing, cornerA);
    Mtx_MulVec4(cornerB, facing, cornerB);
    tex = gWeather->tex.entry;
    for (i = 0; i < num; i++) {
        Vec4_Add(a, cornerA, ptcl->pos);
        Vec4_Add(b, cornerB, ptcl->pos);
        Weather_Project(outA, view, a);
        if (outA[2] <= 0) {
            continue;
        }
        Weather_Project(outB, view, b);
        if (outB[2] <= 0) {
            continue;
        }
        packet = (PacketPtcl *)gPacketCur;
        gPacketCur += sizeof(PacketPtcl);
        packet->tag = PACKET_TAG(9);
        packet->gifTag = 0x1000000000008008;
        packet->gifRegs = 0xE;
        SET_REG(0, GS_PRIM, 0x5E);
        SET_REG(1, GS_TEX0_1, tex[ptcl->tex].tex0);
        SET_REG(2, GS_RGBAQ, ptcl->color);
        SET_REG(3, GS_ST, ST_BITS(0));
        SET_REG(4, GS_XYZF2, POS_BITS(outA, outA));
        SET_REG(5, GS_RGBAQ, ptcl->color);
        SET_REG(6, GS_ST, ST_BITS(1));
        SET_REG(7, GS_XYZF2, POS_BITS(outB, outA));
        ptcl++; /* only behind one that was drawn */
        Packet_Add(packet, outA[2] >> 8, 0);
    }
}

void WeatherPtcl_Draw(EftTask *task) {
    s32 isSecond = BtlScene_IsSecondView();
    WeatherPtcl *ptcl = task->work;
    s32 num = gWeather->num;

    if (!gWeather->isEnabled) {
        return;
    }
    if (!(gBattle->flags & 0x100)) {
        if (gBattle->flags & 2) {
            num /= 2;
            if (isSecond) {
                ptcl += PTCL_NUM / 2;
                WeatherPtcl_Move(ptcl, &gWeather->view, num);
            } else {
                WeatherPtcl_Move(ptcl, &gWeather->view, num);
            }
        } else {
            WeatherPtcl_Move(ptcl, &gWeather->view, num);
        }
    }
    if (D_00387AB0->flags & 1) {
        return;
    }
    if (!StageEft_IsVisible()) {
        return;
    }
    WeatherPtcl_DrawAll(ptcl, num);
}

void Weather_SetNum(s32 num) {
    if (gWeather != NULL) {
        gWeather->num = num;
    }
}

s32 Weather_GetNum(void) {
    if (gWeather != NULL) {
        return gWeather->num;
    }
    return 0;
}

void Weather_SetFlags(s32 flags) {
    if (gWeather != NULL) {
        gWeather->flags = flags;
    }
}

s32 Weather_GetFlags(void) {
    if (gWeather != NULL) {
        return gWeather->flags;
    }
    return 0;
}

f32 *Weather_GetWindPtr(void) {
    if (gWeather == NULL) {
        return NULL;
    }
    return gWeather->wind;
}

void Weather_SetSize(f32 size) {
    if (gWeather != NULL) {
        gWeather->size = size;
    }
}

f32 Weather_GetSize(void) {
    if (gWeather != NULL) {
        return gWeather->size;
    }
    return 0.0f;
}

void Weather_SetColor(u8 r, u8 g, u8 b) {
    if (gWeather != NULL) {
        gWeather->color[0] = r;
        gWeather->color[1] = g;
        gWeather->color[2] = b;
    }
}

void Weather_GetColor(s32 *color) {
    if (gWeather != NULL) {
        color[0] = gWeather->color[0];
        color[1] = gWeather->color[1];
        color[2] = gWeather->color[2];
        color[3] = 0x80;
    }
}

void Weather_SetWind(f32 x, f32 y, f32 z) {
    if (gWeather != NULL) {
        gWeather->wind[0] = x;
        gWeather->wind[1] = y;
        gWeather->wind[2] = z;
    }
}

void Weather_GetWind(f32 *wind) {
    if (gWeather != NULL) {
        wind[0] = gWeather->wind[0];
        wind[1] = gWeather->wind[1];
        wind[2] = gWeather->wind[2];
        wind[3] = 1.0f;
    }
}

void Weather_SetNum2(s32 num) {
    if (gWeather != NULL) {
        gWeather->num = num;
    }
}

s32 Weather_GetNum2(void) {
    if (gWeather != NULL) {
        return gWeather->num;
    }
    return 0;
}

void Weather_SetFlags2(s32 flags) {
    if (gWeather != NULL) {
        gWeather->flags = flags;
    }
}

s32 Weather_GetFlags2(void) {
    if (gWeather != NULL) {
        return gWeather->flags;
    }
    return 0;
}

void Weather_SetEnabled(u8 isEnabled) {
    if (gWeather != NULL) {
        gWeather->isEnabled = isEnabled;
    }
}
