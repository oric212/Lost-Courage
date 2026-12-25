#include "common.h"
#include "battle/battle_scene.h"
#include "battle/eft_task.h"
#include "sys/lib.h"
#include "sys/math3d.h"
#include "sys/vu0.h"

/* The sparks that fly out in all directions where a blow or a blast hits. */

#define SPARK_FILE_NUM 13
#define SPARK_SET_NUM 7
#define SPARK_KEY_NUM 3
#define FILE_TEX 0x5D
#define FILE_COLORS 0x98
#define PI 3.1415927f
#define TWO_PI 6.2831853f
#define HALF_PI 1.5707964f
#define DIST_NEAR 24000.0f
#define DIST_MIDDLE 260000.0f

#define SPARK_UNK1 0x1
#define SPARK_MAYBE_10 0x2
#define SPARK_MAYBE_20 0x4
#define SPARK_UNK8 0x8
#define SPARK_RANDOM_ANGLE 0x10
#define SPARK_RANDOM_TURN 0x20
#define SPARK_SHAKE 0x80 /* guess */
#define SPARK_BLINK 0x100

/* A particle of the particle system at 0x1C1000 (guess). */
typedef struct {
    u8 unk0;
    u8 flags;
    u8 unk2;
    u8 image;
    s16 time; /* in pictures */
    s16 unk6;
    void *tex;
    u8 unkC;
    u8 unkD;
    u8 unkE;
    u8 unkF;
    f32 size; /* 0x10 */
    f32 angle;
    u8 color[4];
    f32 unk1C;
    VuVec pos; /* 0x20 */
    u8 unk30[0xA4];
    s32 unkD4;
    s32 unkD8;
} Particle;

typedef struct {
    u8 base[4];
    u8 range[4];
    u8 bright; /* at most this is added to red, green and blue */
} SparkColor; /* 9 */

typedef struct {
    SparkColor color[SPARK_SET_NUM];
} SparkSet; /* 0x3F */

typedef struct {
    SparkSet set[SPARK_SET_NUM];
} SparkColors; /* 0x1B9 */

typedef struct {
    void *tex;
    SparkColors colors;
    void *file[SPARK_FILE_NUM]; /* 0x1C0 */
} HitSpark; /* 0x1F4 */

/* A value from `time` on (in hundredths of the particle's time). */
typedef struct {
    u8 time;
    s8 value;
    u8 range;
} SparkKey;

typedef struct {
    u8 time;
    u8 value;
    u8 range;
} SparkUKey;

/* Sparks that change once. */
typedef struct {
    u16 flags;
    u8 image;
    u8 time;
    u8 timeRange;
    u8 wait; /* guess */
    u8 waitRange;
    u8 size;
    u8 sizeRange;
    u8 radius;
    u8 radiusRange;
    u8 num; /* on a circle */
    u8 count[7]; /* of each ring of the sphere */
    u8 sizeFrom;
    u8 sizeTo;
    s8 sizeStep; /* 0x15 */
    s8 sizeStepRange;
    u8 pushFrom;
    u8 pushTo;
    s8 push;
    s8 push2;
    u8 flyFrom;
    u8 flyTo;
    u8 fly;
    u8 flyRange;
    u8 slideFrom;
    u8 slideTo;
    u8 slide;
    u8 slideRange;
    u8 riseFrom;
    u8 riseTo;
    s8 rise;
    s8 riseRange;
    u8 riseRing;
    u8 turn;
    u8 fadeIn;
    u8 fadeOut;
} SparkDef;

/* Sparks whose values follow keys. */
typedef struct {
    u8 unk0;
    u8 scale;
    u16 flags;
    u8 unk4[9];
    u8 image;
    u8 time;
    u8 timeRange;
    u8 wait; /* 0x10 */
    u8 waitRange;
    s8 heightScale;
    s8 heightScaleTo;
    u8 unk14[3];
    u8 fadeIn;
    u8 fadeOut;
    SparkKey axis[SPARK_KEY_NUM + 1]; /* 0x19 */
    SparkKey height[SPARK_KEY_NUM + 1]; /* 0x25 */
    SparkUKey size[SPARK_KEY_NUM + 1]; /* 0x31 */
    SparkKey turn[SPARK_KEY_NUM + 1]; /* 0x3D */
    SparkUKey flat[SPARK_KEY_NUM + 1]; /* 0x49 */
    u8 radius; /* 0x55 */
    u8 radiusRange;
    u8 num;
    u8 count[7];
    u8 circleTime; /* 0x5F */
    u8 circleFrom;
    u8 circleTo;
    SparkUKey out[SPARK_KEY_NUM + 1]; /* 0x62 */
} SparkKeyDef;

s32 EftHeap_GetCur(void);
void *EftHeap_Alloc(s32 heap, s32 size);
void EftHeap_Free(s32 heap, void *ptr);
f32 EftMath_GetFighterDistSq(f32 *pos); /* square of the distance to the camera (guess) */
f32 EftMath_Lerp(f32 a, f32 b, f32 t);
void *Particle_AddFile(void *file); /* takes a file of pictures */
Particle *Particle_New(void); /* a new one */
void Particle_InitFlat(Particle *part);
void Particle_InitTurned(Particle *part);
/* These make a value of a particle change between two times. */
void Track_AddStep(Particle *part, f32 *target, s16 from, s16 to, f32 step);
void Track_AddStepVec(Particle *part, f32 *target, s16 from, s16 to, f32 *step);
void Track_AddBlendByte(Particle *part, u8 *target, s16 from, s16 to, u8 begin, u8 end);
void Track_AddBlend(Particle *part, f32 *target, s16 from, s16 to, f32 begin, f32 end);
void Track_AddBlendVec(Particle *part, f32 *target, s16 from, s16 to, f32 *begin, const f32 *end);
void Track_AddSine(Particle *part, f32 *target, s16 from, s16 to, f32 begin, f32 end, f32 angle, f32 angleTo);
void Track_AddFlip(Particle *part, u8 *target, s16 from, s16 to, s16 step, u8 *table, s32 num);
void Track_AddFollow(Particle *part, f32 *target, s16 from, s16 to, s8 arg4, u8 arg5, f32 *center, f32 a, f32 b);

void HitSpark_Update(EftTask *task);
void HitSpark_Init(EftTask *task, void *param);
void HitSpark_Term(EftTask *task);
void HitSpark_Reset(EftTask *task);
void HitSpark_Emit(SparkDef *def, SparkColor *color, s32 image, f32 *pos, f32 *dir, f32 scale);
void HitSpark_EmitKeys(SparkKeyDef *def, SparkColor *color, f32 *pos, s32 arg3, void *tex, f32 scale);

EftClass gHitSparkClass = { HitSpark_Update, HitSpark_Init, HitSpark_Term, NULL, HitSpark_Reset };
s32 gHitSparkFiles[SPARK_FILE_NUM] = { 0x9A, 0x99, 0x92, 0x91, 0xA2, 0xA1, 0xA3, 0x9F, 0x9E, 0xA0, 0x9C, 0x9B, 0x9D };

HitSpark *gHitSpark = NULL;
u8 gHitSparkBlink[4] = { 0xB5, 0x19, 0x19, 0x19 };

void HitSpark_Nop(void) {
}

void HitSpark_SetTex(Particle *part, void *tex, s32 image, u8 isLow) {
    part->tex = tex;
    part->image = image;
    if (isLow) {
        part->unkC = 0;
        part->unkD = 0;
        part->unkE = 0x19;
        part->unkF = 0x19;
    } else {
        part->unkC = 0;
        part->unkD = 0;
        part->unkE = 0x64;
        part->unkF = 0x64;
    }
}

void HitSpark_InitPart(Particle *part, SparkKeyDef *def, SparkColor *color, f32 *pos, void *tex) {
    u8 bright;

    part->time = def->time + Rand_IntRange(0, def->timeRange);
    part->unk6 = ~(def->wait + Rand_IntRange(0, def->waitRange));
    Vec4_Copy(part->pos, pos);
    part->unk2 = def->flags & SPARK_UNK1;
    if (def->flags & SPARK_MAYBE_10) {
        if (Rand_IntRange(0, 1) == 1) {
            part->flags |= 0x10;
        }
    }
    if (def->flags & SPARK_MAYBE_20) {
        if (Rand_IntRange(0, 1) == 1) {
            part->flags |= 0x20;
        }
    }
    if (def->flags & SPARK_UNK8) {
        part->flags |= 1;
    }
    if (def->flags & SPARK_RANDOM_ANGLE) {
        part->angle = Rand_FloatRange(-PI, PI);
    }
    bright = Rand_IntRange(0, color->bright);
    part->color[0] = bright + (color->base[0] + Rand_IntRange(0, color->range[0]));
    part->color[1] = bright + (color->base[1] + Rand_IntRange(0, color->range[1]));
    part->color[2] = bright + (color->base[2] + Rand_IntRange(0, color->range[2]));
    part->color[3] = color->base[3] + Rand_IntRange(0, color->range[3]);
    part->unk1C = 1.0f;
    HitSpark_SetTex(part, tex, def->image, (def->flags >> 8) & 1);
}

static inline void Blink(Particle *part) {
    s16 time = part->time;
    s32 step;
    s32 num;
    s32 one = 1;
    u8 *table = gHitSparkBlink;

    num = time / 16;
    step = one;
    if (num) {
        step = num;
    }
    Track_AddFlip(part, &part->unkC, 1, time, step, table, 4);
    num = part->time / 4;
    step = one;
    if (num) {
        step = num;
    }
    Track_AddFlip(part, &part->unkD, 1, time, step, table, 4);
}

/* dir: may be NULL; flatDir: used without its height. */
void HitSpark_SetTracks(Particle *part, SparkKeyDef *def, f32 *center, f32 *dir, f32 *flatDir, s32 arg5, f32 scale,
                        f32 heightScale) {
    VuVec push;
    VuVec vec;
    VuVec move;
    VuVec step;

    if (def->flags & SPARK_BLINK) {
        Blink(part);
    }
    if (dir != NULL) {
        f32 rate;
        f32 value;
        s32 i;

        rate = Rand_FloatRange(0.0f, 1.0f);
        value = (def->axis[0].value + def->axis[0].range * rate) * scale * 0.1f;
        if (value != 0.0f) {
            Vec3_Scale(push, dir, value);
            Vec3_Add(part->pos, part->pos, push);
        }
        for (i = 0; i < SPARK_KEY_NUM; i++) {
            f32 next = (def->axis[i + 1].value + def->axis[i + 1].range * rate) * scale * 0.1f;
            f32 diff = next - value;

            if (diff != 0.0f) {
                f32 begin = part->time * def->axis[i].time * 0.01f;
                f32 end = part->time * def->axis[i + 1].time * 0.01f;
                s16 from = begin;
                s32 whole = (s16)end;
                s16 to = end == whole ? whole : (s16)(end + 1.0f);

                if (from != to) {
                    value = next;
                    Vec3_Scale(vec, dir, diff / (to - from + 1));
                    Track_AddStepVec(part, part->pos, from, to, vec);
                }
            }
        }
    }
    {
        f32 rate;
        f32 first;
        f32 value;
        s32 i;

        rate = Rand_FloatRange(0.0f, 1.0f);
        first = (def->height[0].value + def->height[0].range * rate) * scale;
        part->pos[1] += first;
        if (heightScale != 0.0f) {
            heightScale *= def->heightScale * 0.01f;
            part->pos[1] += part->pos[1] * heightScale;
        }
        value = first;
        for (i = 0; i < SPARK_KEY_NUM; i++) {
            f32 next = (def->height[i + 1].value + def->height[i + 1].range * rate) * scale;
            f32 diff = next - value;

            if (diff != 0.0f) {
                f32 begin = part->time * def->height[i].time * 0.01f;
                f32 end = part->time * def->height[i + 1].time * 0.01f;
                s16 from = begin;
                s32 whole = (s16)end;
                s16 to = end == whole ? whole : (s16)(end + 1.0f);

                if (from != to) {
                    f32 change = diff / (to - from + 1);

                    if (heightScale != 0.0f) {
                        heightScale *= EftMath_Lerp(def->heightScale, def->heightScaleTo, to / (f32)part->time) * 0.01f;
                        change += change * heightScale;
                    }
                    Track_AddStep(part, &part->pos[1], from, to, change);
                    value = next;
                }
            }
        }
    }
    {
        f32 rate;
        f32 first;
        f32 value;
        s32 i;

        rate = Rand_FloatRange(0.0f, 1.0f);
        first = (def->size[0].value + def->size[0].range * rate) * scale;
        part->size = first;
        value = first;
        for (i = 0; i < SPARK_KEY_NUM; i++) {
            f32 next = (def->size[i + 1].value + def->size[i + 1].range * rate) * scale;
            if (value != next) {
                f32 begin = part->time * def->size[i].time * 0.01f;
                f32 end = part->time * def->size[i + 1].time * 0.01f;
                s16 from = begin;
                s32 whole = (s16)end;
                s16 to = end == whole ? whole : (s16)(end + 1.0f);

                if (from != to) {
                    Track_AddStep(part, &part->size, from, to, (next - value) / (to - from + 1));
                    value = next;
                }
            }
        }
    }
    {
        f32 rate;
        f32 value;
        f32 unit;
        s32 i;

        rate = Rand_FloatRange(0.0f, 1.0f);
        value = def->turn[0].value + def->turn[0].range * rate;
        if (def->flags & SPARK_RANDOM_TURN) {
            unit = (Rand_IntRange(0, 1) * 2 - 1) * 0.01f;
        } else {
            unit = 0.01f;
        }
        for (i = 0; i < SPARK_KEY_NUM; i++) {
            f32 next = def->turn[i + 1].value + def->turn[i + 1].range * rate;
            if (value != 0.0f || next != 0.0f) {
                f32 begin = part->time * def->turn[i].time * 0.01f;
                f32 end = part->time * def->turn[i + 1].time * 0.01f;
                s16 from = begin;
                s32 whole = (s16)end;
                s16 to = end == whole ? whole : (s16)(end + 1.0f);

                if (from != to) {
                    f32 a = value * unit;
                    f32 c = next * unit;

                    if (value == next) {
                        Track_AddStep(part, &part->angle, from, to, a);
                    } else {
                        Track_AddBlend(part, &part->angle, from, to, a, c);
                        value = next;
                    }
                }
            }
        }
    }
    {
        f32 rate;
        f32 value;
        s32 i;

        rate = Rand_FloatRange(0.0f, 1.0f);
        Vec4_Copy(vec, flatDir);
        value = (def->flat[0].value + def->flat[0].range * rate) * scale * 0.1f;
        vec[1] = 0.0f;
        if (value != 0.0f) {
            Vec3_Scale(move, vec, value);
            move[1] = 0.0f;
            Vec3_Add(part->pos, part->pos, move);
        }
        for (i = 0; i < SPARK_KEY_NUM; i++) {
            f32 next = (def->flat[i + 1].value + def->flat[i + 1].range * rate) * scale * 0.1f;
            if (value != next) {
                f32 begin = part->time * def->flat[i].time * 0.01f;
                f32 end = part->time * def->flat[i + 1].time * 0.01f;
                s16 from = begin;
                s32 whole = (s16)end;
                s16 to = end == whole ? whole : (s16)(end + 1.0f);

                if (from != to) {
                    Vec3_Scale(step, vec, (next - value) / (to - from + 1));
                    value = next;
                    step[1] = 0.0f;
                    Track_AddStepVec(part, part->pos, from, to, step);
                }
            }
        }
    }
    if (def->fadeIn != 0) {
        u8 alpha = part->color[3];

        Track_AddBlendByte(part, &part->color[3], 0, def->fadeIn, 0, alpha);
    }
    if (def->fadeOut != 0) {
        u8 alpha = part->color[3];

        Track_AddBlendByte(part, &part->color[3], part->time - def->fadeOut, part->time, alpha, 0);
    }
    if (def->flags & SPARK_SHAKE) {
        s16 time = part->time;
        f32 a = Rand_FloatRange(0.0f, 0.2f) + 1.0f;
        f32 b = Rand_FloatRange(-0.2f, 0.0f) + 0.0f;

        Track_AddFollow(part, part->pos, 0, time, arg5, 1, center, a, b);
    }
}

#ifdef NON_MATCHING
/* Two products of the start position are calculated in the other order. */
void HitSpark_Emit(SparkDef *def, SparkColor *color, s32 image, f32 *pos, f32 *dir, f32 scale) {
    f32 ringStep = 360.0f / def->num;
    s32 i;
    s32 j;

    for (i = 1; i < def->num / 2; i++) {
        for (j = 0; j < def->count[i - 1]; j++) {
            f32 step = 360.0f;
            VuVec start;
            VuVec begin;
            VuVec end;
            VuVec fly;
            VuVec slide;
            Particle *part;
            f32 radius;
            f32 angle;
            f32 turn;
            f32 sine;
            f32 cosine;
            u8 bright;

            radius = (def->radius + Rand_IntRange(0, def->radiusRange)) * 0.1f;
            angle = i * ringStep + Rand_FloatRange(ringStep * -0.3f, ringStep * 0.3f);
            angle /= 180.0f;
            angle *= PI;
            sine = sinf(angle);
            cosine = cosf(angle);
            step = step / def->count[i - 1];
            turn = (j + i % 2 * 0.5f) * step + Rand_FloatRange(step * -0.3f, step * 0.3f);
            turn /= 180.0f;
            turn *= PI;
            {
                f32 out = radius * sine;
                f32 turnCos = cosf(turn);
                f32 turnSin = sinf(turn);

                Vec4_Set(start, out * turnCos + pos[0], radius * cosine + pos[1],
                         out * turnSin + pos[2], 1.0f);
            }
            part = Particle_New();
            if (part == NULL) {
                continue;
            }
            Particle_InitTurned(part);
            part->time = def->time + Rand_IntRange(0, def->timeRange);
            part->unk6 = ~(def->wait + Rand_IntRange(0, def->waitRange));
            Vec4_Copy(part->pos, start);
            part->unk2 = def->flags & SPARK_UNK1;
            if (def->flags & SPARK_MAYBE_10) {
                if (Rand_IntRange(0, 1) == 1) {
                    part->flags |= 0x10;
                }
            }
            if (def->flags & SPARK_MAYBE_20) {
                if (Rand_IntRange(0, 1) == 1) {
                    part->flags |= 0x20;
                }
            }
            if (def->flags & SPARK_UNK8) {
                part->flags |= 1;
            }
            bright = Rand_IntRange(0, color->bright);
            part->color[0] = bright + (color->base[0] + Rand_IntRange(0, color->range[0]));
            part->color[1] = bright + (color->base[1] + Rand_IntRange(0, color->range[1]));
            part->color[2] = bright + (color->base[2] + Rand_IntRange(0, color->range[2]));
            part->color[3] = color->base[3] + Rand_IntRange(0, color->range[3]);
            part->unk1C = 1.0f;
            HitSpark_SetTex(part, gHitSpark->tex, def->image + image, (def->flags >> 8) & 1);
            if (def->flags & SPARK_RANDOM_ANGLE) {
                part->angle = Rand_FloatRange(-PI, PI);
            }
            part->size = (def->size + Rand_IntRange(0, def->sizeRange)) * 5.0f;
            if (def->sizeFrom < def->sizeTo) {
                s16 from = def->sizeFrom;
                s16 to = def->sizeTo;

                Track_AddStep(part, &part->size, from, to,
                              (def->sizeStep + Rand_IntRange(0, def->sizeStepRange)) * 0.3f);
            }
            if (def->pushFrom < def->pushTo) {
                if (dir != NULL) {
                    s16 from = def->pushFrom;
                    s16 to = def->pushTo;

                    Vec3_Scale(begin, dir, def->push * 0.1f);
                    Vec3_Scale(end, dir, def->push2 * 0.1f);
                    Track_AddBlendVec(part, part->pos, from, to, begin, end);
                }
            }
            if (def->flyFrom < def->flyTo) {
                s16 from = def->flyFrom;
                s16 to = def->flyTo;

                Vec4_Sub(fly, start, pos);
                Vec3_Scale(fly, fly, (def->fly + Rand_IntRange(0, def->flyRange)) * 0.2f);
                Track_AddBlendVec(part, part->pos, from, to, fly, gVecZero);
            }
            if (def->slideFrom < def->slideTo) {
                s16 from = def->slideFrom;
                s16 to = def->slideTo;

                Vec4_Sub(slide, start, pos);
                Vec3_Scale(slide, slide, (def->slide + Rand_IntRange(0, def->slideRange)) * 0.2f);
                slide[1] = 0.0f;
                Track_AddBlendVec(part, part->pos, from, to, slide, gVecZero);
            }
            if (def->riseFrom < def->riseTo) {
                s16 from = def->riseFrom;
                s16 to = def->riseTo;
                f32 begin = (def->rise + Rand_IntRange(0, def->riseRange)) * 0.1f;
                f32 end = (Rand_IntRange(0, -2) - (def->num / 2 - i - 1) * def->riseRing) * 0.1f;

                Track_AddBlend(part, &part->pos[1], from, to, begin, end);
            }
            if (def->flags & SPARK_BLINK) {
                Blink(part);
            }
            {
                s16 time = part->time;
                s32 sign = Rand_IntRange(0, 1) * 2 - 1;

                Track_AddBlend(part, &part->angle, 0, time, def->turn * 0.0001f * sign, 0.0f);
            }
            if (def->fadeIn != 0) {
                u8 alpha = part->color[3];

                Track_AddBlendByte(part, &part->color[3], 0, def->fadeIn, 0, alpha);
            }
            if (def->fadeOut != 0) {
                u8 alpha = part->color[3];

                Track_AddBlendByte(part, &part->color[3], part->time - def->fadeOut, part->time, alpha, 0);
            }
        }
    }
}
#else
__asm__(".section .lit4\n"
        ".globl D_00384DB4\nD_00384DB4: .word 0x3DCCCCCC\n"
        ".globl D_00384DB8\nD_00384DB8: .word 0xBE999999\n"
        ".globl D_00384DBC\nD_00384DBC: .word 0x3E999999\n"
        ".globl D_00384DC0\nD_00384DC0: .word 0x40490FDA\n"
        ".globl D_00384DC4\nD_00384DC4: .word 0xC0490FDA\n"
        ".globl D_00384DC8\nD_00384DC8: .word 0x40490FDA\n"
        ".globl D_00384DCC\nD_00384DCC: .word 0x3E4CCCCC\n"
        ".globl D_00384DD0\nD_00384DD0: .word 0x3E4CCCCC\n"
        ".globl D_00384DD4\nD_00384DD4: .word 0x38D1B717\n"
        ".section .text");
INCLUDE_ASM("asm/nonmatchings/battle/hit_spark", HitSpark_Emit);
#endif

#ifdef NON_MATCHING
/* As in `HitSpark_Emit`. */
void HitSpark_EmitKeys(SparkKeyDef *def, SparkColor *color, f32 *pos, s32 arg3, void *tex, f32 scale) {
    f32 ringStep;
    s32 i;
    s32 j;

    scale = scale * (def->scale * 0.1f);
    ringStep = 360.0f / def->num;
    for (i = 1; i < def->num / 2; i++) {
        for (j = 0; j < def->count[i - 1]; j++) {
            f32 step = 360.0f;
            VuVec start;
            VuVec dir;
            VuVec first;
            VuVec move;
            Particle *part;
            f32 radius;
            f32 angle;
            f32 turn;
            f32 sine;
            f32 cosine;
            f32 rate;
            f32 value;
            s32 k;

            radius = (def->radius + Rand_IntRange(0, def->radiusRange)) * 0.01f;
            angle = i * ringStep + Rand_FloatRange(ringStep * -0.3f, ringStep * 0.3f);
            angle /= 180.0f;
            angle *= PI;
            sine = sinf(angle);
            cosine = cosf(angle);
            step = step / def->count[i - 1];
            turn = (j + i % 2 * 0.5f) * step + Rand_FloatRange(step * -0.3f, step * 0.3f);
            turn /= 180.0f;
            turn *= PI;
            {
                f32 out = radius * sine;
                f32 turnCos = cosf(turn);
                f32 turnSin = sinf(turn);

                Vec4_Set(start, out * turnCos + pos[0], radius * cosine + pos[1],
                         out * turnSin + pos[2], 1.0f);
            }
            part = Particle_New();
            if (part == NULL) {
                continue;
            }
            Particle_InitFlat(part);
            HitSpark_InitPart(part, def, color, start, tex);
            part->unkD8 = part->unkD4 = 0x20;
            rate = Rand_FloatRange(0.0f, 1.0f);
            value = (def->out[0].value + def->out[0].range * rate) * scale;
            Vec4_Sub(dir, start, pos);
            Vec3_Normalize(dir, dir);
            if (value != 0.0f) {
                Vec3_Scale(first, dir, value);
                Vec3_Add(part->pos, part->pos, first);
            }
            for (k = 0; k < SPARK_KEY_NUM; k++) {
                f32 next = (def->out[k + 1].value + def->out[k + 1].range * rate) * scale;

                if (value != next) {
                    f32 begin = part->time * def->out[k].time * 0.01f;
                    f32 end = part->time * def->out[k + 1].time * 0.01f;
                    s16 from = begin;
                    s32 whole = (s16)end;
                    s16 to = end == whole ? whole : (s16)(end + 1.0f);

                    if (from != to) {
                        f32 diff = next - value;

                        value = next;
                        Vec3_Scale(move, dir, diff);
                        Track_AddBlendVec(part, part->pos, from, to, move, gVecZero);
                    }
                }
            }
            if (def->circleTime != 0) {
                f32 phase = Rand_FloatRange(0.0f, TWO_PI);
                s16 from = part->time - def->circleTime;
                s16 to = part->time;
                f32 a = def->circleFrom * scale * 0.01f;
                f32 b = def->circleTo * scale * 0.01f;

                Track_AddSine(part, &part->pos[0], from, to, a, b, phase, phase + TWO_PI);
                phase += HALF_PI;
                Track_AddSine(part, &part->pos[2], from, to, a, b, phase, phase + TWO_PI);
            }
            Vec4_Sub(move, part->pos, pos);
            Vec3_Normalize(move, move);
            HitSpark_SetTracks(part, def, pos, NULL, move, arg3, scale, 0.0f);
        }
    }
}
#else
__asm__(".section .lit4\n"
        ".globl D_00384DD8\nD_00384DD8: .word 0x3DCCCCCC\n"
        ".globl D_00384DDC\nD_00384DDC: .word 0x3C23D70A\n"
        ".globl D_00384DE0\nD_00384DE0: .word 0x40490FDA\n"
        ".globl D_00384DE4\nD_00384DE4: .word 0x40C90FDA\n"
        ".globl D_00384DE8\nD_00384DE8: .word 0xBE999999\n"
        ".globl D_00384DEC\nD_00384DEC: .word 0x3E999999\n"
        ".globl D_00384DF0\nD_00384DF0: .word 0xBE999999\n"
        ".globl D_00384DF4\nD_00384DF4: .word 0x3E999999\n"
        ".globl D_00384DF8\nD_00384DF8: .word 0x3C23D70A\n"
        ".globl D_00384DFC\nD_00384DFC: .word 0x3FC90FDA\n"
        ".section .text");
INCLUDE_ASM("asm/nonmatchings/battle/hit_spark", HitSpark_EmitKeys);
#endif

/* idx: of the set of colours, and of the picture. */
void HitSpark_Emit0(f32 *pos, s32 idx) {
    HitSpark_Emit(gHitSpark->file[0], &gHitSpark->colors.set[idx].color[0], idx, pos, NULL, 1.0f);
}

void HitSpark_Emit1(f32 *pos, s32 idx) {
    HitSpark_Emit(gHitSpark->file[1], &gHitSpark->colors.set[idx].color[1], idx, pos, NULL, 1.0f);
}

void HitSpark_Emit2(f32 *pos, s32 idx) {
    HitSpark_Emit(gHitSpark->file[2], &gHitSpark->colors.set[idx].color[2], idx, pos, NULL, 1.0f);
}

void HitSpark_Emit3(f32 *pos, s32 idx) {
    HitSpark_Emit(gHitSpark->file[3], &gHitSpark->colors.set[idx].color[3], idx, pos, NULL, 1.0f);
}

void HitSpark_EmitNear(f32 *pos, s32 idx) {
    HitSpark_Emit(gHitSpark->file[4], &gHitSpark->colors.set[idx].color[4], idx, pos, NULL, 1.0f);
    HitSpark_Emit(gHitSpark->file[5], &gHitSpark->colors.set[idx].color[5], idx, pos, NULL, 1.0f);
    HitSpark_EmitKeys(gHitSpark->file[6], &gHitSpark->colors.set[0].color[6], pos, 0, gHitSpark->tex, 1.0f);
}

void HitSpark_EmitMiddle(f32 *pos, s32 idx) {
    HitSpark_Emit(gHitSpark->file[7], &gHitSpark->colors.set[idx].color[4], idx, pos, NULL, 1.0f);
    HitSpark_Emit(gHitSpark->file[8], &gHitSpark->colors.set[idx].color[5], idx, pos, NULL, 1.0f);
    HitSpark_EmitKeys(gHitSpark->file[9], &gHitSpark->colors.set[0].color[6], pos, 0, gHitSpark->tex, 1.0f);
}

void HitSpark_EmitFar(f32 *pos, s32 idx) {
    HitSpark_Emit(gHitSpark->file[10], &gHitSpark->colors.set[idx].color[4], idx, pos, NULL, 1.0f);
    HitSpark_Emit(gHitSpark->file[11], &gHitSpark->colors.set[idx].color[5], idx, pos, NULL, 1.0f);
    HitSpark_EmitKeys(gHitSpark->file[12], &gHitSpark->colors.set[0].color[6], pos, 0, gHitSpark->tex, 1.0f);
}

void HitSpark_EmitByDist(f32 *pos, s32 idx) {
    f32 dist = EftMath_GetFighterDistSq(pos);

    if (dist < DIST_NEAR) {
        HitSpark_EmitNear(pos, idx);
    } else if (dist < DIST_MIDDLE) {
        HitSpark_EmitMiddle(pos, idx);
    } else {
        HitSpark_EmitFar(pos, idx);
    }
}

void HitSpark_Load(void) {
    s32 i;

    gHitSpark->tex = Particle_AddFile(BtlScene_GetCommonEntry(FILE_TEX));
    gHitSpark->colors = *(SparkColors *)BtlScene_GetCommonEntry(FILE_COLORS);
    for (i = 0; i < SPARK_FILE_NUM; i++) {
        gHitSpark->file[i] = BtlScene_GetCommonEntry(gHitSparkFiles[i]);
    }
}

void HitSpark_Unload(void) {
    s32 i;

    for (i = 0; i < SPARK_FILE_NUM; i++) {
        if (gHitSpark->file[i] != NULL) {
            gHitSpark->file[i] = NULL;
        }
    }
}

void HitSpark_Init(EftTask *task, void *param) {
    gHitSpark = EftHeap_Alloc(EftHeap_GetCur(), sizeof(HitSpark));
    memset(gHitSpark, 0, sizeof(HitSpark));
    HitSpark_Nop();
    HitSpark_Load();
}

void HitSpark_Term(EftTask *task) {
    HitSpark_Unload();
    EftHeap_Free(EftHeap_GetCur(), gHitSpark);
    gHitSpark = NULL;
}

void HitSpark_Update(EftTask *task) {
}

void HitSpark_Reset(EftTask *task) {
    HitSpark_Nop();
}
