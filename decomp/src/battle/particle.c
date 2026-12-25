#include "common.h"
#include "battle/battle_scene.h"
#include "battle/battle_work.h"
#include "battle/emitter.h"
#include "battle/eft_task.h"
#include "gfx/poly.h"
#include "sys/lib.h"
#include "sys/math3d.h"

/*
 * The particle system: sprites on the screen, each with a list of tracks that change its values over its time. The
 * sparks of hits (hit_spark.c) make most of them.
 */

#define PARTICLE_MAX 256
#define TRACK_MAX 1800 /* of all particles */
#define PARTICLE_TRACK_MAX 40
#define PARTICLE_FILE_MAX 1
#define SCREEN_MAX 0xFFEF
#define ID_MAX 0xFFFE

/* What a track does with its target. */
enum { TRACK_ADD, TRACK_ADD_VEC, TRACK_BLEND_BYTE, TRACK_BLEND, TRACK_BLEND_VEC, TRACK_SINE, TRACK_FLIP, TRACK_FOLLOW };

enum { PARTICLE_FLAT, PARTICLE_TURNED, PARTICLE_SLANTED, PARTICLE_CARD };

/* What an entry of a file of pictures is. */
enum { TEX_WITH_CLUT, TEX_CLUT, TEX_ALONE, TEX_END };

/* Particle.flags */
#define PARTICLE_LIT 0x1
#define PARTICLE_ABOVE 0x2 /* stands on its place, not around it */
#define PARTICLE_MIRROR_S 0x10
#define PARTICLE_MIRROR_T 0x20

typedef struct {
    f32 x;
    f32 y;
    f32 z;
} TrackVec;

typedef struct {
    u8 kind;
    s16 unk2;
    s16 from; /* in pictures */
    s16 to;
    void *target; /* 0x8 */
    union {
        f32 step;
        TrackVec stepVec;
        struct {
            u8 begin;
            u8 end;
        } byte;
        struct {
            f32 begin;
            f32 end;
            f32 angle;
            f32 angleTo;
        } blend;
        struct {
            TrackVec begin;
            TrackVec end;
        } vec;
        struct {
            s16 time; /* of each picture */
            u8 *table;
            s32 num;
        } flip;
        struct {
            s8 side;
            u8 onGround; /* guess */
            f32 begin;
            f32 end;
            TrackVec last; /* where the fighter was */
        } follow;
    } u; /* 0xC */
} Track; /* 0x24 */

typedef struct {
    u8 kind;
    u8 flags;
    u8 layer;
    u8 image;
    s16 time; /* in pictures */
    s16 age;  /* below 0: waits */
    TexEntry *tex;
    s8 s0; /* 0xC: of the picture, in hundredths */
    s8 t0;
    s8 s1;
    s8 t1;
    f32 size; /* 0x10 */
    f32 angle;
    u8 color[4];
    f32 q;
    VuVec pos; /* 0x20 */
    Track *track[PARTICLE_TRACK_MAX];
    u8 trackNum; /* 0xD0 */
    u8 isEndless;
    u16 id;
    union {
        struct {
            u32 texW; /* of the whole picture, in pixels */
            u32 texH;
        } flat;
        struct {
            f32 upright; /* 1: not slanted, less: the corners are shifted */
        } slanted;
        struct {
            f32 yaw;
            f32 drop; /* so much further down */
        } card;
    } u; /* 0xD4 */
} Particle; /* 0xE0 */

typedef struct {
    Particle base;
    VuVec vec; /* 0xE0: the centre of the light, or a direction */
} ParticleEx; /* 0xF0 */

/* A list of the elements in use, followed by the free ones. */
typedef struct {
    void **slot;
    s16 max;
    s16 num;
} Pool;

typedef struct {
    ParticleEx part[PARTICLE_MAX];
    void *partSlot[PARTICLE_MAX]; /* 0xF000 */
    Pool partPool;                /* 0xF400 */
    Track track[TRACK_MAX];
    void *trackSlot[TRACK_MAX]; /* 0x1F128 */
    Pool trackPool;             /* 0x20D48 */
} ParticleWork;                 /* 0x20D50 */

/* The picture along the screen's axes: two corners. */
typedef struct {
    u64 tag;
    u64 vif;
    u64 gifTag;
    u64 gifRegs;
    u64 prim;
    u64 tex0;
    u8 r; /* 0x30 */
    u8 g;
    u8 b;
    u8 a;
    f32 q;
    struct {
        u16 u;
        u16 v;
        u32 unused;
        u64 x : 16;
        u64 y : 16;
        u64 z : 24;
        u64 f : 8;
    } vtx[2];
    u64 unused;
} PacketFlat; /* 0x60 */

typedef struct {
    u64 tag;
    u64 vif;
    u64 gifTag;
    u64 gifRegs;
    u64 prim;
    u64 tex0;
    PacketVtx vtx[4];
} PacketQuad; /* 0x90 */

#define PACKET_GIF_FLAT 0x8400000000008001
#define PACKET_FLAT_REGS 0xF4343160 /* PRIM, TEX0, RGBAQ, then UV, XYZF2 of each corner */
#define PACKET_GIF_QUAD 0xE400000000008001
#define PACKET_QUAD_REGS 0x42142142142160 /* PRIM, TEX0, then RGBAQ, ST, XYZF2 of each corner */

typedef struct {
    EftGroup *group;
    EftTask *task;
    EmitTexSet tex[PARTICLE_FILE_MAX]; /* 0x8 */
    u8 texKind[PARTICLE_FILE_MAX][EMIT_TEX_MAX]; /* 0x110 */
    s32 fileNum; /* 0x120 */
    u16 nextId;
} ParticleSet; /* 0x128 */

void func_001EBC70(Pool *pool, void *item, void **slot, s16 max);
void *func_001EBC80(Pool *pool);
void func_001EBD08(Pool *pool, void *item);
void func_001EBD88(Pool *pool);
void *func_001EBD90(Pool *pool, s16 idx);
void func_001F3FD8(EmitTexSet *tex, void *file);
u64 func_001F3830(TexEntry *entry, s32 arg1, s32 arg2);
f32 func_001EEF18(f32 a, f32 b, f32 t);
void func_00208860(s32 side, f32 *pos);
f32 func_00208DC0(s32 side);
void func_001EEEF0(f32 *out, f32 *in); /* a quarter turn around y */
void func_00276828(f32 *dir); /* the direction of the light */

void Particle_InitSet(EftTask *parent, void *param);
void Particle_TermSet(EftTask *parent);
void Particle_UpdateSet(EftTask *parent);
void Particle_TaskUpdate(EftTask *task);
void Particle_TaskInit(EftTask *task, void *param);
void Particle_TaskTerm(EftTask *task);
void Particle_TaskReset(EftTask *task);
void Particle_TaskDraw(EftTask *task);

EftClass gParticleSetClass = { Particle_UpdateSet, Particle_InitSet, Particle_TermSet };
EftClass gParticleClass = { Particle_TaskUpdate, Particle_TaskInit, Particle_TaskTerm, NULL, Particle_TaskReset, Particle_TaskDraw };

ParticleSet *gParticleSet = NULL;

/* The library's function takes a number of points here, which it does not use (vu0.h has it without). */
#define PROJECT_POINT(out, mtx, in) ((s32 (*)(s32 *, VuMtx, f32 *, s32))Mtx_ProjectPoint)(out, mtx, in, 1)

#define CAMERA_MTX ((f32(*)[4])D_00387A34)
#define GET_WORK() ((ParticleWork *)gParticleSet->task->work)

Track *Track_Add(Particle *part, void *target, s16 from, s16 to, u8 kind) {
    ParticleWork *work = GET_WORK();
    Track *track;

    if (part->trackNum >= PARTICLE_TRACK_MAX) {
        return NULL;
    }
    track = func_001EBC80(&work->trackPool);
    if (track == NULL) {
        return NULL;
    }
    part->track[part->trackNum] = track;
    part->trackNum++;
    track->kind = kind;
    track->target = target;
    track->from = from;
    track->to = to;
    return track;
}

void Track_AddStep(Particle *part, f32 *target, s16 from, s16 to, f32 step) {
    Track *track = Track_Add(part, target, from, to, TRACK_ADD);

    if (track != NULL) {
        track->u.step = step;
    }
}

void Track_AddStepVec(Particle *part, f32 *target, s16 from, s16 to, f32 *step) {
    Track *track = Track_Add(part, target, from, to, TRACK_ADD_VEC);

    if (track != NULL) {
        track->u.stepVec.x = step[0];
        track->u.stepVec.y = step[1];
        track->u.stepVec.z = step[2];
    }
}

void Track_AddBlendByte(Particle *part, u8 *target, s16 from, s16 to, u8 begin, u8 end) {
    Track *track = Track_Add(part, target, from, to, TRACK_BLEND_BYTE);

    if (track != NULL) {
        track->u.byte.begin = begin;
        track->u.byte.end = end;
    }
}

void Track_AddBlend(Particle *part, f32 *target, s16 from, s16 to, f32 begin, f32 end) {
    Track *track = Track_Add(part, target, from, to, TRACK_BLEND);

    if (track != NULL) {
        track->u.blend.begin = begin;
        track->u.blend.end = end;
    }
}

void Track_AddBlendVec(Particle *part, f32 *target, s16 from, s16 to, f32 *begin, const f32 *end) {
    Track *track = Track_Add(part, target, from, to, TRACK_BLEND_VEC);

    if (track != NULL) {
        track->u.vec.begin.x = begin[0];
        track->u.vec.begin.y = begin[1];
        track->u.vec.begin.z = begin[2];
        track->u.vec.end.x = end[0];
        track->u.vec.end.y = end[1];
        track->u.vec.end.z = end[2];
    }
}

void Track_AddSine(Particle *part, f32 *target, s16 from, s16 to, f32 begin, f32 end, f32 angle, f32 angleTo) {
    Track *track = Track_Add(part, target, from, to, TRACK_SINE);

    if (track != NULL) {
        track->u.blend.begin = begin;
        track->u.blend.end = end;
        track->u.blend.angle = angle;
        track->u.blend.angleTo = angleTo;
    }
}

void Track_AddFlip(Particle *part, u8 *target, s16 from, s16 to, s16 time, u8 *table, s32 num) {
    Track *track = Track_Add(part, target, from, to, TRACK_FLIP);

    if (track != NULL) {
        track->u.flip.time = time;
        track->u.flip.table = table;
        track->u.flip.num = num;
    }
}

void Track_AddFollow(Particle *part, f32 *target, s16 from, s16 to, s8 side, u8 onGround, f32 *last, f32 begin, f32 end) {
    Track *track = Track_Add(part, target, from, to, TRACK_FOLLOW);

    if (track != NULL) {
        track->u.follow.side = side;
        track->u.follow.onGround = onGround;
        track->u.follow.begin = begin;
        track->u.follow.end = end;
        track->u.follow.last.x = last[0];
        track->u.follow.last.y = last[1];
        track->u.follow.last.z = last[2];
    }
}

/* Returns 1 when its time is over. */
s32 Track_Update(Track *track, s16 time) {
    if (time < track->from) {
        return 0;
    }
    if (time > track->to) {
        return 1;
    }
    switch (track->kind) {
        case TRACK_ADD:
            *(f32 *)track->target += track->u.step;
            break;
        case TRACK_ADD_VEC:
            ((f32 *)track->target)[0] += track->u.stepVec.x;
            ((f32 *)track->target)[1] += track->u.stepVec.y;
            ((f32 *)track->target)[2] += track->u.stepVec.z;
            break;
        case TRACK_BLEND_BYTE:
            *(u8 *)track->target = func_001EEF18(track->u.byte.begin, track->u.byte.end,
                                                 (f32)(time - track->from) / (track->to - track->from));
            break;
        case TRACK_BLEND:
            *(f32 *)track->target += func_001EEF18(track->u.blend.begin, track->u.blend.end,
                                                   (f32)(time - track->from) / (track->to - track->from));
            break;
        case TRACK_BLEND_VEC: {
            f32 rate = (f32)(time - track->from) / (track->to - track->from);

            ((f32 *)track->target)[0] += func_001EEF18(track->u.vec.begin.x, track->u.vec.end.x, rate);
            ((f32 *)track->target)[1] += func_001EEF18(track->u.vec.begin.y, track->u.vec.end.y, rate);
            ((f32 *)track->target)[2] += func_001EEF18(track->u.vec.begin.z, track->u.vec.end.z, rate);
            break;
        }
        case TRACK_SINE: {
            f32 rate = (f32)time / (track->to - track->from);
            f32 height = func_001EEF18(track->u.blend.begin, track->u.blend.end, rate);
            f32 angle = func_001EEF18(track->u.blend.angle, track->u.blend.angleTo, rate);

            *(f32 *)track->target += height * sinf(angle);
            break;
        }
        case TRACK_FLIP:
            if (time % track->u.flip.time == 0) {
                s32 idx = time / track->u.flip.time;

                idx %= track->u.flip.num;
                *(u8 *)track->target += track->u.flip.table[idx];
            }
            break;
        case TRACK_FOLLOW: {
            Track *follow = track; /* a pointer of its own: `from` and `to` are read again */
            f32 rate = func_001EEF18(follow->u.follow.begin, follow->u.follow.end, (f32)time / (follow->to - follow->from));

            if (rate != 0.0f) {
                VuVec pos;
                VuVec move;

                func_00208860(follow->u.follow.side, pos);
                if (follow->u.follow.onGround) {
                    pos[1] = func_00208DC0(follow->u.follow.side);
                }
                move[0] = pos[0] - follow->u.follow.last.x;
                move[1] = pos[1] - follow->u.follow.last.y;
                move[2] = pos[2] - follow->u.follow.last.z;
                Vec3_Scale(move, move, rate);
                Vec3_Add(follow->target, follow->target, move);
                follow->u.follow.last.x = pos[0];
                follow->u.follow.last.y = pos[1];
                follow->u.follow.last.z = pos[2];
            }
            break;
        }
    }
    return 0;
}

void Particle_InitSet(EftTask *parent, void *param) {
    gParticleSet = func_001EBEB8(func_001EBFD8(), sizeof(ParticleSet));
    memset(gParticleSet, 0, sizeof(ParticleSet));
    gParticleSet->group = func_001F3048(parent, 1, sizeof(ParticleWork));
    gParticleSet->task = func_001F3398(gParticleSet->group, &gParticleClass, NULL);
}

void Particle_TermSet(EftTask *parent) {
    func_001EBF50(func_001EBFD8(), gParticleSet);
    gParticleSet = NULL;
}

void Particle_UpdateSet(EftTask *parent) {
}

EmitTexSet *Particle_AddFile(void *file) {
    s32 i;
    s32 j;

    for (i = 0; i < PARTICLE_FILE_MAX; i++) {
        if (gParticleSet->tex[i].num == 0) {
            break;
        }
    }
    func_001F3FD8(&gParticleSet->tex[i], file);
    for (j = 0; j < gParticleSet->tex[i].num; j++) {
        if (gParticleSet->tex[i].entry[j].tex0 == 0) {
            gParticleSet->texKind[i][j] = TEX_CLUT;
        } else {
            gParticleSet->texKind[i][j] = TEX_ALONE;
        }
    }
    gParticleSet->texKind[i][j] = TEX_END;
    for (j = 0; j < gParticleSet->tex[i].num - 1; j++) {
        if (gParticleSet->texKind[i][j] == TEX_ALONE && gParticleSet->texKind[i][j + 1] == TEX_CLUT) {
            gParticleSet->texKind[i][j] = TEX_WITH_CLUT;
        }
    }
    gParticleSet->fileNum++;
    return &gParticleSet->tex[i];
}

void Particle_RemoveFile(EmitTexSet *tex) {
    s32 i;

    for (i = 0; i < PARTICLE_FILE_MAX; i++) {
        if (&gParticleSet->tex[i] == tex) {
            gParticleSet->tex[i].num = 0;
            break;
        }
    }
    gParticleSet->fileNum--;
}

Particle *Particle_New(void) {
    ParticleWork *work = GET_WORK();

    return func_001EBC80(&work->partPool);
}

/* Macros: as inline functions they give other code. */
#define REMOVE_TRACK(work, part, idx, item) \
    { \
        s32 next; \
\
        func_001EBD08(&(work)->trackPool, item); \
        for (next = idx; next < (part)->trackNum - 1; next++) { \
            (part)->track[next] = (part)->track[next + 1]; \
        } \
        (part)->track[next] = NULL; \
        (part)->trackNum--; \
    }

#define FREE_PARTICLE(work, part, i) \
    { \
        for (i = (part)->trackNum - 1; i >= 0; i--) { \
            REMOVE_TRACK(work, part, i, (part)->track[i]); \
        } \
        func_001EBD08(&(work)->partPool, part); \
    }

void Particle_Free(Particle *part) {
    ParticleWork *work = GET_WORK();
    s32 i;

    FREE_PARTICLE(work, part, i);
}

Particle *Particle_Find(u16 id) {
    ParticleWork *work = GET_WORK();
    s16 i = work->partPool.num;
    Particle *part;

    while ((part = func_001EBD90(&work->partPool, --i)) != NULL) {
        if (part->id == id) {
            return part;
        }
    }
    return NULL;
}

void Particle_Setup(Particle *part, u8 kind) {
    part->kind = kind;
    part->flags = 0;
    part->layer = 0;
    part->image = 0;
    part->time = 60;
    part->age = -1;
    part->tex = NULL;
    part->s0 = 0;
    part->t0 = 0;
    part->s1 = 100;
    part->t1 = 100;
    part->size = 1.0f;
    part->angle = 0.0f;
    part->color[0] = 0x80;
    part->color[1] = 0x80;
    part->color[2] = 0x80;
    part->color[3] = 0x80;
    part->q = 1.0f;
    Vec4_SetZeroW1(part->pos);
    part->pos[3] = 1.0f;
    part->trackNum = 0;
    part->isEndless = 0;
    part->id = gParticleSet->nextId;
    if (gParticleSet->nextId > ID_MAX) {
        gParticleSet->nextId = 0;
    } else {
        gParticleSet->nextId++;
    }
}

void Particle_InitFlat(Particle *part) {
    memset(part, 0, sizeof(Particle));
    Particle_Setup(part, PARTICLE_FLAT);
}

void Particle_InitTurned(ParticleEx *part) {
    memset(part, 0, sizeof(ParticleEx));
    Particle_Setup(&part->base, PARTICLE_TURNED);
}

void Particle_InitSlanted(ParticleEx *part) {
    memset(part, 0, sizeof(ParticleEx));
    Particle_Setup(&part->base, PARTICLE_SLANTED);
    Vec4_SetZeroW1(part->vec);
}

void Particle_InitCard(ParticleEx *part) {
    memset(part, 0, sizeof(ParticleEx));
    Particle_Setup(&part->base, PARTICLE_CARD);
}

void Particle_TaskInit(EftTask *task, void *param) {
    ParticleWork *work = task->work;
    s32 i;

    memset(work, 0, sizeof(ParticleWork));
    func_001EBC70(&work->partPool, work->part, work->partSlot, PARTICLE_MAX);
    for (i = PARTICLE_MAX - 1; i >= 0; i--) {
        work->partSlot[i] = &work->part[i];
    }
    func_001EBC70(&work->trackPool, work->track, work->trackSlot, TRACK_MAX);
    for (i = TRACK_MAX - 1; i >= 0; i--) {
        work->trackSlot[i] = &work->track[i];
    }
    func_001EBC70(&work->partPool, work->part, work->partSlot, PARTICLE_MAX);
    func_001EBC70(&work->trackPool, work->track, work->trackSlot, TRACK_MAX);
}

void Particle_TaskTerm(EftTask *task) {
    ParticleWork *work = task->work;

    func_001EBD88(&work->partPool);
    func_001EBD88(&work->trackPool);
}

void Particle_TaskReset(EftTask *task) {
    ParticleWork *work = task->work;

    func_001EBD88(&work->partPool);
    func_001EBD88(&work->trackPool);
}

void Particle_TaskUpdate(EftTask *task) {
    ParticleWork *work = task->work;
    Particle *part;
    s16 i;
    s32 k;
    s32 j;
    s32 last;
    s32 idx;

    for (k = 0; k < PARTICLE_FILE_MAX; k++) {
        if (gParticleSet->tex[k].num != 0) {
            u8 *kind = gParticleSet->texKind[k];
            s64 tex = -1;

            for (j = 0; *kind != TEX_END; j++) {
                switch (*kind++) {
                    case TEX_WITH_CLUT: {
                        u64 clut = func_001F39D8(&gParticleSet->tex[k].entry[j]);

                        tex = func_001F3918(&gParticleSet->tex[k].entry[j], 1, 0);
                        gParticleSet->tex[k].entry[j].tex0 = tex | (clut << 37);
                        break;
                    }
                    case TEX_CLUT:
                        gParticleSet->tex[k].entry[j].tex0 = tex | (func_001F39D8(&gParticleSet->tex[k].entry[j]) << 37);
                        break;
                    case TEX_ALONE:
                    default:
                        gParticleSet->tex[k].entry[j].tex0 = func_001F3830(&gParticleSet->tex[k].entry[j], 1, 0);
                        break;
                }
            }
        }
    }
    if (gBattle->flags & 0x100) {
        return;
    }
    i = work->partPool.num;
    while ((part = func_001EBD90(&work->partPool, --i)) != NULL) {
        part->age++;
        if (part->age < 0) {
            continue;
        }
        if (part->age >= part->time) {
            if (part->isEndless == 1) {
                part->age = 0;
            } else {
                FREE_PARTICLE(work, part, last);
                continue;
            }
        }
        for (idx = part->trackNum - 1; idx >= 0; idx--) {
            Track *track = part->track[idx];

            if (Track_Update(track, part->age) == 1 && part->isEndless != 1) {
                REMOVE_TRACK(work, part, idx, track);
            }
        }
    }
}

s32 Particle_IsOffScreen(s32 x, s32 y, s32 z) {
    if (z <= 0) {
        return 1;
    }
    if (x > SCREEN_MAX) {
        return 1;
    }
    if (x <= 0) {
        return 1;
    }
    if (y > SCREEN_MAX) {
        return 1;
    }
    if (y <= 0) {
        return 1;
    }
    return 0;
}

#define SET_VTX_COLOR(i) \
    { \
        packet->vtx[i].r = lit[0]; \
        packet->vtx[i].g = lit[1]; \
        packet->vtx[i].b = lit[2]; \
        packet->vtx[i].a = color[3]; \
        packet->vtx[i].q = 1.0f; \
    }

#define SET_VTX_PLAIN(i) \
    { \
        packet->vtx[i].r = part->color[0]; \
        packet->vtx[i].g = part->color[1]; \
        packet->vtx[i].b = part->color[2]; \
        packet->vtx[i].a = part->color[3]; \
        packet->vtx[i].q = 1.0f; \
    }

#define SET_VTX_SCREEN(i) \
    { \
        packet->vtx[i].x = screen[i][0]; \
        packet->vtx[i].y = screen[i][1]; \
        packet->vtx[i].z = screen[i][2]; \
        packet->vtx[i].f = 0xFF; \
    }

#define SET_VTX_POS(i) \
    { \
        packet->vtx[i].x = corner[i][0]; \
        packet->vtx[i].y = corner[i][1]; \
        packet->vtx[i].z = corner[i][2]; \
        packet->vtx[i].f = 0xFF; \
    }

static __inline__ void Particle_SetSt(PacketQuad *packet, Particle *part) {
    f32 s0;
    f32 t0;
    f32 s1;
    f32 t1;
    f32 tmp;
    TexEntry *tex;

    s0 = part->s0 * 0.01f;
    t0 = part->t0 * 0.01f;
    s1 = s0 + part->s1 * 0.01f;
    t1 = t0 + part->t1 * 0.01f;
    if (part->flags & PARTICLE_MIRROR_S) {
        tmp = s0;
        s0 = s1;
        s1 = tmp;
    }
    if (part->flags & PARTICLE_MIRROR_T) {
        tmp = t0;
        t0 = t1;
        t1 = tmp;
    }
    packet->vtx[0].s = s0;
    packet->vtx[0].t = t0;
    packet->vtx[1].s = s1;
    packet->vtx[1].t = t0;
    packet->vtx[2].s = s0;
    packet->vtx[2].t = t1;
    packet->vtx[3].s = s1;
    packet->vtx[3].t = t1;
    tex = &part->tex[part->image];
    packet->tex0 = tex->tex0;
}

void Particle_SetLight(PacketQuad *packet, f32 *center, f32 *pos, u8 *color) {
    VuVec dir;
    VuVec lit;
    VuVec light;
    VuVec diff;

    Vec4_Set(light, 64.0f, 64.0f, 64.0f, 0.0f);
    func_00276828(dir);
    Vec3_Normalize(dir, dir);
    Vec3_Sub(diff, pos, center);
    diff[1] *= 0.8f;
    Vec3_Normalize(diff, diff);
    Vec3_Scale(lit, light, Vec3_Dot(diff, dir));
    if (lit[0] < 0.0f) {
        lit[0] = 0.0f;
    }
    if (lit[1] < 0.0f) {
        lit[1] = 0.0f;
    }
    if (lit[2] < 0.0f) {
        lit[2] = 0.0f;
    }
    lit[0] += color[0];
    lit[1] += color[1];
    lit[2] += color[2];
    SET_VTX_COLOR(0);
    SET_VTX_COLOR(1);
    SET_VTX_COLOR(2);
    SET_VTX_COLOR(3);
}

void Particle_DrawFlat(Particle *part) {
    s32 screen[4];
    f32 scale = D_00387A34->scale;
    u32 size = part->size;
    s32 x;
    s32 y;
    s32 z;
    u32 s0;
    u32 t0;
    u32 s1;
    u32 t1;
    PacketFlat *packet;

    if (size == 0) {
        return;
    }
    PROJECT_POINT(screen, D_00387A34->toScreen, part->pos);
    size = size * (u32)(scale * 4096.0f / screen[3]) >> 12;
    if (size < 2) {
        return;
    }
    x = screen[0];
    y = screen[1];
    z = screen[2];
    if (Particle_IsOffScreen(x - size, y - size, z)) {
        return;
    }
    if (Particle_IsOffScreen(x - size, y + size, z)) {
        return;
    }
    if (Particle_IsOffScreen(x + size, y + size, z)) {
        return;
    }
    if (Particle_IsOffScreen(x + size, y - size, z)) {
        return;
    }
    s0 = part->s0 * 0.01f * part->u.flat.texW;
    t0 = part->t0 * 0.01f * part->u.flat.texH;
    s1 = (part->s0 * 0.01f + part->s1 * 0.01f) * part->u.flat.texW;
    t1 = (part->t0 * 0.01f + part->t1 * 0.01f) * part->u.flat.texH;
    if (part->flags & PARTICLE_MIRROR_S) {
        u32 s = s0;

        s0 = s1;
        s1 = s;
    }
    if (part->flags & PARTICLE_MIRROR_T) {
        u32 t = t0;

        t0 = t1;
        t1 = t;
    }
    packet = (PacketFlat *)gPacketCur;
    gPacketCur += sizeof(PacketFlat);
    packet->tex0 = part->tex[part->image].tex0;
    packet->prim = 0x156;
    packet->tag = PACKET_TAG(5);
    packet->gifTag = PACKET_GIF_FLAT;
    packet->gifRegs = PACKET_FLAT_REGS;
    packet->r = part->color[0];
    packet->g = part->color[1];
    packet->b = part->color[2];
    packet->a = part->color[3];
    packet->q = 1.0f;
    packet->vtx[0].u = s0 << 4;
    packet->vtx[0].v = t0 << 4;
    packet->vtx[1].u = s1 << 4;
    packet->vtx[1].v = t1 << 4;
    packet->vtx[0].x = screen[0] - size;
    packet->vtx[0].y = screen[1] - size;
    packet->vtx[0].z = screen[2];
    packet->vtx[0].f = 0xFF;
    packet->vtx[1].x = screen[0] + size;
    packet->vtx[1].y = screen[1] + size;
    packet->vtx[1].z = screen[2];
    packet->vtx[1].f = 0xFF;
    Packet_Add(packet, screen[2] >> 8, part->layer);
}

void Particle_DrawTurned(ParticleEx *ex) {
    Particle *part = &ex->base;
    s32 screen[4];
    VuVec corner[4];
    f32 scale = D_00387A34->scale;
    u32 size = part->size;
    PacketQuad *packet;

    if (size == 0) {
        return;
    }
    PROJECT_POINT(screen, D_00387A34->toScreen, part->pos);
    size = size * (u32)(scale * 4096.0f / screen[3]) >> 12;
    if (size < 2) {
        return;
    }
    Vec4_Set(corner[0], -(f32)size, -(f32)size, 0.0f, 1.0f);
    Vec4_Set(corner[1], (f32)size, -(f32)size, 0.0f, 1.0f);
    Vec4_Set(corner[2], -(f32)size, (f32)size, 0.0f, 1.0f);
    Vec4_Set(corner[3], (f32)size, (f32)size, 0.0f, 1.0f);
    if (part->angle != 0.0f) {
        Vu0Cur_Push();
        Vu0Cur_LoadIdentity();
        part->angle = Mathf_WrapAngle(part->angle);
        Vu0Cur_RotateZ(part->angle);
        Vu0Cur_MulVec4(corner[0], corner[0]);
        Vu0Cur_MulVec4(corner[1], corner[1]);
        Vu0Cur_MulVec4(corner[2], corner[2]);
        Vu0Cur_MulVec4(corner[3], corner[3]);
        Vu0Cur_Pop();
    }
    Vec3_Set(corner[0], screen[0] + corner[0][0], screen[1] + corner[0][1], screen[2]);
    Vec3_Set(corner[1], screen[0] + corner[1][0], screen[1] + corner[1][1], screen[2]);
    Vec3_Set(corner[2], screen[0] + corner[2][0], screen[1] + corner[2][1], screen[2]);
    Vec3_Set(corner[3], screen[0] + corner[3][0], screen[1] + corner[3][1], screen[2]);
    if (Particle_IsOffScreen(corner[0][0], corner[0][1], corner[0][2])) {
        return;
    }
    if (Particle_IsOffScreen(corner[1][0], corner[1][1], corner[1][2])) {
        return;
    }
    if (Particle_IsOffScreen(corner[2][0], corner[2][1], corner[2][2])) {
        return;
    }
    if (Particle_IsOffScreen(corner[3][0], corner[3][1], corner[3][2])) {
        return;
    }
    packet = (PacketQuad *)gPacketCur;
    gPacketCur += sizeof(PacketQuad);
    packet->prim = 0x5C;
    packet->tag = PACKET_TAG(8);
    packet->gifTag = PACKET_GIF_QUAD;
    packet->gifRegs = PACKET_QUAD_REGS;
    if (part->flags & PARTICLE_LIT) {
        Particle_SetLight(packet, ex->vec, part->pos, part->color);
    } else {
        SET_VTX_PLAIN(0);
        SET_VTX_PLAIN(1);
        SET_VTX_PLAIN(2);
        SET_VTX_PLAIN(3);
    }
    SET_VTX_POS(0);
    SET_VTX_POS(1);
    SET_VTX_POS(2);
    SET_VTX_POS(3);
    Particle_SetSt(packet, part);
    Packet_Add(packet, screen[2] >> 8, part->layer);
}

void Particle_DrawSlanted(ParticleEx *ex) {
    Particle *part = &ex->base;
    s32 screen[4];
    VuVec corner[4];
    VuVec side;
    VuVec view;
    f32 scale = D_00387A34->scale;
    u32 size = part->size;
    PacketQuad *packet;

    if (size == 0) {
        return;
    }
    PROJECT_POINT(screen, D_00387A34->toScreen, part->pos);
    size = size * (u32)(scale * 4096.0f / screen[3]) >> 12;
    if (size < 2) {
        return;
    }
    func_001EEEF0(side, ex->vec);
    view[0] = CAMERA_MTX[0][2];
    view[1] = CAMERA_MTX[1][2];
    view[2] = CAMERA_MTX[2][2];
    view[3] = 1.0f;
    if (Vec3_Dot(view, side) < 0.0f) {
        f32 half = size;
        f32 shift = half * 2.0f * (1.0f - part->u.slanted.upright);

        Vec4_Set(corner[0], -half - shift, -half, 0.0f, 1.0f);
        Vec4_Set(corner[1], half - shift * 2.0f, -half, 0.0f, 1.0f);
        Vec4_Set(corner[2], shift - half, half, 0.0f, 1.0f);
        Vec4_Set(corner[3], half + shift, half, 0.0f, 1.0f);
    } else {
        f32 half = size;
        f32 shift = half * 2.0f * (1.0f - part->u.slanted.upright);

        Vec4_Set(corner[0], shift * 2.0f - half, -half, 0.0f, 1.0f);
        Vec4_Set(corner[1], half + shift, -half, 0.0f, 1.0f);
        Vec4_Set(corner[2], -half - shift, half, 0.0f, 1.0f);
        Vec4_Set(corner[3], half - shift, half, 0.0f, 1.0f);
    }
    if (part->angle != 0.0f) {
        Vu0Cur_Push();
        Vu0Cur_LoadIdentity();
        part->angle = Mathf_WrapAngle(part->angle);
        Vu0Cur_RotateZ(part->angle);
        Vu0Cur_MulVec4(corner[0], corner[0]);
        Vu0Cur_MulVec4(corner[1], corner[1]);
        Vu0Cur_MulVec4(corner[2], corner[2]);
        Vu0Cur_MulVec4(corner[3], corner[3]);
        Vu0Cur_Pop();
    }
    if (part->flags & PARTICLE_ABOVE) {
        Vec3_Set(corner[0], screen[0] + corner[0][0], screen[1] + corner[0][1] - size, screen[2]);
        Vec3_Set(corner[1], screen[0] + corner[1][0], screen[1] + corner[1][1] - size, screen[2]);
        Vec3_Set(corner[2], screen[0] + corner[2][0], screen[1] + corner[2][1] - size, screen[2]);
        Vec3_Set(corner[3], screen[0] + corner[3][0], screen[1] + corner[3][1] - size, screen[2]);
    } else {
        Vec3_Set(corner[0], screen[0] + corner[0][0], screen[1] + corner[0][1], screen[2]);
        Vec3_Set(corner[1], screen[0] + corner[1][0], screen[1] + corner[1][1], screen[2]);
        Vec3_Set(corner[2], screen[0] + corner[2][0], screen[1] + corner[2][1], screen[2]);
        Vec3_Set(corner[3], screen[0] + corner[3][0], screen[1] + corner[3][1], screen[2]);
    }
    if (Particle_IsOffScreen(corner[0][0], corner[0][1], corner[0][2])) {
        return;
    }
    if (Particle_IsOffScreen(corner[1][0], corner[1][1], corner[1][2])) {
        return;
    }
    if (Particle_IsOffScreen(corner[2][0], corner[2][1], corner[2][2])) {
        return;
    }
    if (Particle_IsOffScreen(corner[3][0], corner[3][1], corner[3][2])) {
        return;
    }
    packet = (PacketQuad *)gPacketCur;
    gPacketCur += sizeof(PacketQuad);
    packet->prim = 0x5C;
    packet->tag = PACKET_TAG(8);
    packet->gifTag = PACKET_GIF_QUAD;
    packet->gifRegs = PACKET_QUAD_REGS;
    SET_VTX_PLAIN(0);
    SET_VTX_PLAIN(1);
    SET_VTX_PLAIN(2);
    SET_VTX_PLAIN(3);
    SET_VTX_POS(0);
    SET_VTX_POS(1);
    SET_VTX_POS(2);
    SET_VTX_POS(3);
    Particle_SetSt(packet, part);
    Packet_Add(packet, screen[2] >> 8, part->layer);
}

void Particle_DrawCard(ParticleEx *ex) {
    Particle *part = &ex->base;
    VuMtx mtx;
    VuVec quad[4];
    IVec4 screen[4];
    VuVec corner;
    VuVec move;
    VuVec diff;
    VuVec up;
    f32 yaw;
    PacketQuad *packet;

    Mtx_StoreIdentity(mtx);
    if (part->angle != 0.0f) {
        part->angle = Mathf_WrapAngle(part->angle);
        Mtx_RotateZ(mtx, mtx, part->angle);
    }
    yaw = atan2f(CAMERA_MTX[0][2], CAMERA_MTX[2][2]) + PI;
    if (yaw != 0.0f) {
        Mtx_RotateY(mtx, mtx, Mathf_WrapAngle(yaw));
    }
    Vec3_Sub(diff, part->pos, ex->vec);
    Vu0Cur_Push();
    Vu0Cur_LoadIdentity();
    part->u.card.yaw = Mathf_WrapAngle(part->u.card.yaw);
    Vu0Cur_RotateY(part->u.card.yaw);
    Vu0Cur_Translate(ex->vec);
    Vu0Cur_MulVec4(move, diff);
    Vu0Cur_Pop();
    Mtx_Translate(mtx, mtx, move);
    if (part->flags & PARTICLE_ABOVE) {
        Vec4_Set(up, 0.0f, -part->size, 0.0f, 1.0f);
        Mtx_Translate(mtx, mtx, up);
    }
    Vec4_Set(corner, -part->size, -part->size - part->u.card.drop, 0.0f, 1.0f);
    Mtx_MulVec4(quad[0], mtx, corner);
    Vec4_Set(corner, part->size, -part->size - part->u.card.drop, 0.0f, 1.0f);
    Mtx_MulVec4(quad[1], mtx, corner);
    Vec4_Set(corner, -part->size, part->size, 0.0f, 1.0f);
    Mtx_MulVec4(quad[2], mtx, corner);
    Vec4_Set(corner, part->size, part->size, 0.0f, 1.0f);
    Mtx_MulVec4(quad[3], mtx, corner);
    Mtx_ProjectPoints(screen[0], D_00387A34->toScreen, quad, 4, 1);
    if (Particle_IsOffScreen(screen[0][0], screen[0][1], screen[0][2])) {
        return;
    }
    if (Particle_IsOffScreen(screen[1][0], screen[1][1], screen[1][2])) {
        return;
    }
    if (Particle_IsOffScreen(screen[2][0], screen[2][1], screen[2][2])) {
        return;
    }
    if (Particle_IsOffScreen(screen[3][0], screen[3][1], screen[3][2])) {
        return;
    }
    packet = (PacketQuad *)gPacketCur;
    gPacketCur += sizeof(PacketQuad);
    packet->prim = 0x5C;
    packet->tag = PACKET_TAG(8);
    packet->gifTag = PACKET_GIF_QUAD;
    packet->gifRegs = PACKET_QUAD_REGS;
    if (part->flags & PARTICLE_LIT) {
        Particle_SetLight(packet, ex->vec, move, part->color);
    } else {
        SET_VTX_PLAIN(0);
        SET_VTX_PLAIN(1);
        SET_VTX_PLAIN(2);
        SET_VTX_PLAIN(3);
    }
    SET_VTX_SCREEN(0);
    SET_VTX_SCREEN(1);
    SET_VTX_SCREEN(2);
    SET_VTX_SCREEN(3);
    Particle_SetSt(packet, part);
    Packet_Add(packet, screen[0][2] >> 8, part->layer);
}

void Particle_TaskDraw(EftTask *task) {
    ParticleWork *work = task->work;
    s16 i = work->partPool.num;
    Particle *part;

    while ((part = func_001EBD90(&work->partPool, --i)) != NULL) {
        if (part->age < 0) {
            continue;
        }
        switch (part->kind) {
            case PARTICLE_FLAT:
                Particle_DrawFlat(part);
                break;
            case PARTICLE_TURNED:
                Particle_DrawTurned((ParticleEx *)part);
                break;
            case PARTICLE_SLANTED:
                Particle_DrawSlanted((ParticleEx *)part);
                break;
            case PARTICLE_CARD:
                Particle_DrawCard((ParticleEx *)part);
                break;
        }
    }
}
