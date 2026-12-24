#include "common.h"
#include "battle/battle_work.h"
#include "gfx/snow.h"
#include "gfx/tex_set.h"
#include "gfx/weather.h"
#include "sys/file.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/*
 * Snow: flakes that fall in a box around the camera, and flakes that drift over the places given in the stage's file.
 */

#define FLAKE_NUM 512
#define DRIFT_NUM 2304
#define DRIFT_PER_PLACE 32
#define BOX_SIZE 500.0f
#define SPEED_MAX 0.4f

/* Registers of the graphics chip. */
#define REG_PACKED_AD 0xE
#define GS_TEX0_1 0x06
#define GS_ALPHA_1 0x42
#define GS_TEST_1 0x47
#define GS_ZBUF_1 0x4E

typedef struct {
    VuVec pos;
    VuVec size;
    u8 unk20[0x10];
    s32 kind; /* 0x30: 0: a light, 1: snow drifts here */
    s32 area; /* index of the place that the flakes stay in */
    u8 unk38[8];
} SnowPlace; /* 0x40 */

typedef struct {
    VuVec min;
    VuVec max;
} SnowBox;

/* In the stage's file; the pointers start as offsets. */
typedef struct {
    u8 unk0[8];
    s32 placeNum;
    SnowPlace *place;
    s32 isFalling; /* 0x10 */
    SnowBox *box; /* where flakes are visible */
    s32 isReady;
} StageSnow;

typedef struct {
    VuVec pos;
    VuVec speed;
    u64 color; /* 0x20 */
    s32 state; /* below 0: unused */
    u8 unk2C[4];
    SnowPlace *area; /* 0x30 */
    f32 brightness;
    u8 unk38[8];
} Flake; /* 0x40 */

typedef struct {
    Flake flake[FLAKE_NUM];
    Flake drift[DRIFT_NUM]; /* 0x8000 */
    TexSet tex; /* 0x2C000 */
    u8 unk2C208[4];
    void *texFile;
    StageSnow *stage; /* 0x2C210 */
    u8 unk2C214[0xC];
} Snow; /* 0x2C220 */

u64 *func_0028B1A8(void);
void func_0028B1C0(u64 *packet);
void Break_Project(s32 *out, f32 *in);

extern VuMtx *D_00387A34;

void Snow_Init(EftTask *task, void *param);
void Snow_Term(EftTask *task);
void Snow_Update(EftTask *task);
void Snow_Stub(EftTask *task);
void Snow_Stub2(EftTask *task);
void Snow_Draw(EftTask *task);

EftClass gSnowClass = { Snow_Update, Snow_Init, Snow_Term, Snow_Stub, Snow_Stub2, Snow_Draw };
Snow *gSnow = NULL;

void Snow_Init(EftTask *task, void *param) {
    VuVec dir;
    u32 *file;
    Snow *snow;
    StageSnow *stage;
    SnowPlace *place;
    SnowPlace *places;
    Flake *flake;
    f32 dist;
    s32 light;
    s32 num;
    s32 i;

    gSnow = Mem_Alloc(sizeof(Snow));
    memset(gSnow, 0, sizeof(Snow));
    snow = gSnow;
    if (gBattle->flags & 0x4000000000000000) {
        file = gBattle->unk4;
        file += 0x10;
    } else {
        file = gBattle->unk4;
    }
    snow->stage = (StageSnow *)(file + (file[15] >> 2));
    file += file[8] >> 2;
    gSnow->texFile = file;
    func_001F3DC8(&gSnow->tex, gSnow->texFile);
    memset(&gStageLights, 0, sizeof(gStageLights));
    stage = gSnow->stage;
    if (!stage->isReady) {
        stage->place = (SnowPlace *)((s32)stage->place + (s32)stage);
        stage->box = (SnowBox *)((s32)stage->box + (s32)gSnow->stage);
        stage->isReady = 1;
    }
    places = stage->place;
    place = places;
    flake = gSnow->flake;
    for (i = 0; i < FLAKE_NUM; i++, flake++) {
        flake->pos[0] = ((rand() & 0x1FFF) - 0xFFF) * 0.1f;
        flake->pos[1] = ((rand() & 0x1FFF) - 0xFFF) * 0.1f;
        flake->pos[2] = ((rand() & 0x1FFF) - 0xFFF) * 0.1f;
        flake->pos[3] = 1.0f;
        flake->speed[0] = 0.0f;
        flake->speed[1] = 0.6533332f;
        flake->speed[2] = 0.0f;
        flake->speed[3] = 0.0f;
    }
    flake = gSnow->drift;
    for (num = stage->placeNum; num != 0; num--, place++) {
        if (place->kind == 0) {
            light = gStageLights.num;
            if (light < STAGE_LIGHT_MAX) {
                sceVu0CopyVector(gStageLights.pos[light], place->pos);
                gStageLights.pos[light][3] = place->size[0];
                gStageLights.num++;
            }
        }
        if (place->kind == 1) {
            for (i = 0; i < DRIFT_PER_PLACE; i++, flake++) {
                dir[0] = ((rand() & 0x1FFF) - 0xFFF) * 0.02f;
                dir[1] = ((rand() & 0x1FFF) - 0xFFF) * 0.001f;
                dir[2] = ((rand() & 0x1FFF) - 0xFFF) * 0.02f;
                dir[3] = 0.0f;
                sceVu0Normalize(dir, dir);
                dist = ((rand() & 0x1F) - 0xF) * 1.1f + (1.0f - i * i / 1024.0f) * 30.0f + 4.0f;
                sceVu0ScaleVector(dir, dir, dist);
                sceVu0CopyVector(flake->pos, place->pos);
                sceVu0AddVector(flake->pos, flake->pos, dir);
                flake->pos[3] = 1.0f;
                flake->speed[0] = 0.0f;
                flake->speed[1] = 0.0f;
                flake->speed[2] = 0.0f;
                flake->speed[3] = 0.0f;
                flake->area = &places[place->area];
                if (rand() & 1) {
                    flake->state = 1;
                } else {
                    flake->state = 0;
                }
            }
        }
    }
    if (flake - gSnow->drift <= DRIFT_NUM) {
        while (flake - gSnow->drift < DRIFT_NUM) {
            flake->state = -1;
            flake++;
        }
    }
}

void Snow_Term(EftTask *task) {
    Mem_Free(gSnow);
    gSnow = NULL;
}

void Snow_Update(EftTask *task) {
    func_001F3B10(&gSnow->tex, 1, 0);
    if (!(gBattle->flags & 0x100)) {
        StageSnow *stage = gSnow->stage;
        VuVec wind = { 0.4f, 0.0f, 0.4f, 0.0f };
        VuVec diff;
        VuVec half;
        VuVec size;
        SnowPlace *area;
        Flake *flake;
        f32 *stageWind;
        f32 rate;
        s32 i;

        stageWind = Weather_GetWindPtr();
        if (stageWind != NULL) {
            sceVu0CopyVector(wind, stageWind);
            wind[3] = 0.0f;
        }
        if (stage->isFalling) {
            flake = gSnow->flake;
            for (i = 0; i < FLAKE_NUM; i++, flake++) {
                flake->speed[0] += ((rand() & 0x1FF) - 0xFF) * (1.0f / 255.0f) * 0.01f;
                flake->speed[2] += ((rand() & 0x1FF) - 0xFF) * (1.0f / 255.0f) * 0.01f;
                if (flake->speed[0] < -SPEED_MAX) {
                    flake->speed[0] = -SPEED_MAX;
                }
                if (flake->speed[0] > SPEED_MAX) {
                    flake->speed[0] = SPEED_MAX;
                }
                if (flake->speed[2] < -SPEED_MAX) {
                    flake->speed[2] = -SPEED_MAX;
                }
                if (flake->speed[2] > SPEED_MAX) {
                    flake->speed[2] = SPEED_MAX;
                }
                Weather_Add(flake->pos, flake->pos, flake->speed);
                Weather_Add(flake->pos, flake->pos, wind);
            }
        }
        flake = gSnow->drift;
        for (i = 0; i < DRIFT_NUM; i++, flake++) {
            if (flake->state < 0) {
                continue;
            }
            Weather_Add(flake->pos, flake->pos, flake->speed);
            sceVu0AddVector(flake->pos, flake->pos, wind);
            area = flake->area;
            Weather_Sub(diff, flake->pos, area->pos);
            sceVu0ScaleVector(half, area->size, 0.5f);
            sceVu0ScaleVector(size, area->size, 1.0f);
            rate = sqrtf(diff[0] * diff[0] + diff[2] * diff[2]) / (half[0] * 1.5f);
            if (rate < 1.0f) {
                flake->brightness = 1.0f - rate;
            } else {
                flake->brightness = 0.0f;
            }
            if (diff[0] > half[0]) {
                diff[0] -= size[0];
            }
            if (diff[0] < -half[0]) {
                diff[0] += size[0];
            }
            if (diff[2] > half[2]) {
                diff[2] -= size[2];
            }
            if (diff[2] < -half[2]) {
                diff[2] += size[2];
            }
            Weather_Add(flake->pos, diff, area->pos);
        }
    }
}

void Snow_Stub(EftTask *task) {
}

void Snow_Stub2(EftTask *task) {
}

/* A flake that is too far from the camera comes back in on the other side. */
void Snow_Wrap(Flake *flake, f32 *eye) {
    VuVec diff;
    s32 code;

    Weather_Sub(diff, flake->pos, eye);
    diff[3] = BOX_SIZE / 2.0f;
    code = Weather_ClipCode(diff);
    while (code != 0) {
        flake->state = 8;
        if (code & 1) {
            diff[0] += -BOX_SIZE;
        }
        if (code & 2) {
            diff[0] -= -BOX_SIZE;
        }
        if (code & 4) {
            diff[1] += -BOX_SIZE;
        }
        if (code & 8) {
            diff[1] -= -BOX_SIZE;
        }
        if (code & 0x10) {
            diff[2] += -BOX_SIZE;
        }
        if (code & 0x20) {
            diff[2] -= -BOX_SIZE;
        }
        code = Weather_ClipCode(diff);
    }
    Weather_Add(flake->pos, eye, diff);
}

static __inline__ s32 Snow_IsInBox(SnowBox *box, f32 *pos) {
    if (box->min[0] < pos[0] && pos[0] < box->max[0] && box->min[2] < pos[2] && pos[2] < box->max[2]) {
        return 1;
    }
    return 0;
}

static __inline__ s32 Snow_IsOnScreen(s32 *pos) {
    if (pos[2] <= 0) {
        return 0;
    }
    if (pos[0] >= 0x9400) {
        return 0;
    }
    if (pos[0] <= 0x6C00) {
        return 0;
    }
    if (pos[1] >= 0x9180) {
        return 0;
    }
    if (pos[1] <= 0x6E80) {
        return 0;
    }
    return 1;
}

#define WRITE_REG(value, reg) \
    packet[0] = value; \
    packet[1] = reg; \
    packet += 2
#define ST_BITS(i) (((u32 *)st[i])[0] | ((u64)((u32 *)st[i])[1] << 32))
#define POS_BITS(p) ((s64)(p)[0] | ((s64)(p)[1] << 16) | ((s64)(p)[2] << 32))

void Snow_Draw(EftTask *task) {
    VuVec st[2] = { { 0.0f, 0.0f }, { 1.0f, 1.0f } };
    VuVec eye = { 0.0f, 0.0f, 500.0f, 1.0f }; /* the middle of the box, seen from the camera */
    VuVec corner = { 3.0f, 3.0f, 0.0f, 0.0f };
    VuVec pos;
    VuVec diff;
    VuMtx inverse;
    IVec4 outA;
    IVec4 outB;
    Flake *flake;
    f32 rate;
    s32 i;

    sceVu0InversMatrix(inverse, *D_00387A34);
    sceVu0ApplyMatrix(eye, inverse, eye);
    sceVu0ApplyMatrix(corner, inverse, corner);
    {
        u64 *packet = func_0028B1A8();

        WRITE_REG(0x1000000000008004, REG_PACKED_AD);
        WRITE_REG(0x1310000E0, GS_ZBUF_1);
        WRITE_REG(0x48, GS_ALPHA_1);
        WRITE_REG(gSnow->tex.entry[0].tex0, GS_TEX0_1);
        WRITE_REG(0x73003, GS_TEST_1);
        func_0028B1C0(packet);
    }
    flake = gSnow->flake;
    for (i = 0; i < FLAKE_NUM; i++, flake++) {
        Snow_Wrap(flake, eye);
        if (Snow_IsInBox(gSnow->stage->box, flake->pos)) {
            sceVu0SubVector(pos, flake->pos, corner);
            Break_Project(outA, pos);
            sceVu0AddVector(pos, flake->pos, corner);
            Break_Project(outB, pos);
            if (Snow_IsOnScreen(outA) || Snow_IsOnScreen(outB)) {
                {
                    u64 *packet = func_0028B1A8();

                    WRITE_REG(0x6400000000000001, 0x525210);
                    WRITE_REG(0x56, 0x3F80000040808080);
                    WRITE_REG(ST_BITS(0), POS_BITS(outA));
                    WRITE_REG(ST_BITS(1), POS_BITS(outB));
                    func_0028B1C0(packet);
                }
            }
        }
    }
    {
        u64 *packet = func_0028B1A8();

        WRITE_REG(0x1000000000008004, REG_PACKED_AD);
        WRITE_REG(0x1310000E0, GS_ZBUF_1);
        WRITE_REG(0x44, GS_ALPHA_1);
        WRITE_REG(gSnow->tex.entry[1].tex0, GS_TEX0_1);
        WRITE_REG(0x73003, GS_TEST_1);
        func_0028B1C0(packet);
    }
    sceVu0ScaleVector(corner, corner, 8.0f);
    flake = gSnow->drift;
    for (i = 0; i < DRIFT_NUM; i++, flake++) {
        if (flake->state < 0) {
            continue;
        }
        sceVu0SubVector(diff, flake->pos, inverse[3]);
        diff[3] = 1.0f;
        diff[1] = 1.0f;
        rate = 1.0f - sqrtf(sceVu0InnerProduct(diff, diff)) / 800.0f;
        if (rate > 0.0f && rate < 1.0f && flake->brightness > 0.0f) {
            flake->color = ((s64)(s32)(rate * 64.0f * flake->brightness) << 24) | 0x3F80000000808080;
            sceVu0SubVector(pos, flake->pos, corner);
            Break_Project(outA, pos);
            sceVu0AddVector(pos, flake->pos, corner);
            Break_Project(outB, pos);
            if (Snow_IsOnScreen(outA) || Snow_IsOnScreen(outB)) {
                {
                    u64 *packet = func_0028B1A8();

                    WRITE_REG(0x6400000000000001, 0x525210);
                    WRITE_REG(0x56, flake->color);
                    WRITE_REG(ST_BITS(0), POS_BITS(outA));
                    WRITE_REG(ST_BITS(1), POS_BITS(outB));
                    func_0028B1C0(packet);
                }
            }
        }
    }
}
