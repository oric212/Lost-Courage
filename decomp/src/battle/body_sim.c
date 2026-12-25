#include "common.h"
#include "battle/battle_work.h"
#include "battle/chara.h"
#include "battle/stg_col.h"
#include "sys/file.h"
#include "sys/vu0.h"
#include "common.h"
#include "battle/battle_work.h"
#include "battle/stg_col.h"
#include "gfx/collision.h"
#include "sys/file.h"
#include "sys/vu0.h"

/* Bodies that fall, bounce and roll over the stage: thrown items and the pieces of broken objects (guess). */

#define BODY_NUM 128
#define BODY_MAX 127 /* so many are given out */
#define RAND_RANGE 2147483600.0f
#define RAND_FLOAT() ((f32)rand() / RAND_RANGE)
#define SPEED_MAX 1200.0f
#define DRAG_AIR 0.0015f
#define DRAG_WATER 0.1115f

/* The state of one body, for the library at 0x296398. */
typedef struct {
    u8 unk0[0x40];
    VuVec pos;
    VuMtx mtx; /* 0x50 */
    VuVec unk90;
    VuVec speed; /* 0xA0 */
    u8 unkB0[0x20];
    VuVec spin; /* 0xD0 */
    s32 unkE0;
    StgColList *contacts; /* triangles of the stage around it */
    u8 unkE8[0x58];
    f32 fall; /* 0x140 */
    u8 unk144[0x8C];
    ColSphere sphere; /* 0x1D0 */
    u8 unk1F0[0x30];
} RigidBody; /* 0x220 */

typedef struct SimBody {
    struct SimBody *prev;
    struct SimBody *next;
    f32 drag;
    s32 id;
    RigidBody body;
    s32 isAtRest; /* 0x230 */
    s32 unk234[3];
} SimBody; /* 0x240 */

typedef struct {
    SimBody body[BODY_NUM];
    SimBody *free; /* 0x12000: were in use */
    SimBody *used;
    s32 num; /* 0x12008: places taken from `body` */
    s32 usedNum;
} SimWork; /* 0x12010 */

SimWork *gSimWork = NULL;
f32 gSimBounce = 0.25f;
f32 gSimFriction = 0.7f;
f32 gSimDensity = 200.0f;
const f32 gSimStep = 0.016676665f;
const f32 gSimTime = 0.16666666f; /* passes in each picture */

extern VuMtx D_00344BF0; /* unit */

s32 Stage_IsUsed(void);
f32 Stage_GetInnerRadius(void); /* radius of the stage */
s32 Stage_GetWater(f32 *height); /* of the water */
void RigidBody_GetMtx(VuMtx mtx, RigidBody *body);
void RigidBody_AddGravity(RigidBody *body); /* gravity */
void RigidBody_Slow(RigidBody *body, f32 drag);
void RigidBody_UpdateCenter(RigidBody *body);
void RigidBody_AddContact(RigidBody *body, f32 *point, f32 *normal, f32 bounce, f32 friction, f32 depth);
void RigidBody_Step(RigidBody *body, f32 step);
void RigidBody_SetPlace(RigidBody *body, f32 *pos, VuMtx mtx);
void RigidBody_KeepPlace(RigidBody *body);
void RigidBody_Throw(RigidBody *body, f32 *speed, f32 *offset);
s32 RigidBody_Rest(RigidBody *body); /* it does not move any more (guess) */
void RigidBody_UpdateSphere(RigidBody *body);
void RigidBody_InitSphere(RigidBody *body, StgColList *contacts, f32 radius, f32 density);
void *memset(void *dst, s32 value, u32 size);

s32 SimList_Count(SimBody *list) {
    SimBody **link;
    SimBody *body;
    s32 num = 0;

    for (link = &list; *link != NULL; link = &body->next) {
        body = *link;
        num++;
    }
    return num;
}

SimBody *Sim_Alloc(void) {
    SimBody *body;

    if (gSimWork->free != NULL) {
        body = gSimWork->free;
        gSimWork->free = body->next;
    } else if (gSimWork->num < BODY_MAX) {
        body = &gSimWork->body[gSimWork->num++];
    } else {
        return NULL;
    }
    body->isAtRest = 0;
    return body;
}

SimBody *SimList_GetLast(SimBody *list) {
    SimBody **link;
    SimBody *body;
    SimBody *last = NULL;

    for (link = &list; *link != NULL; link = &body->next) {
        body = *link;
        last = body;
    }
    return last;
}

SimBody *Sim_Find(s32 id) {
    SimBody *list = gSimWork->used;
    SimBody **link;
    SimBody *body;

    for (link = &list; *link != NULL; link = &body->next) {
        body = *link;
        if (body->id == id) {
            return body;
        }
    }
    return NULL;
}

/* Holds a body inside the stage; there it loses half of its speed. */
void Sim_KeepInStage(RigidBody *body) {
    VuVec pos;
    f32 dist;
    f32 max;

    pos[0] = body->pos[0];
    pos[1] = 0.0f;
    pos[2] = body->pos[2];
    dist = sqrtf(pos[0] * pos[0] + pos[2] * pos[2]) + body->sphere.radius;
    max = Stage_GetInnerRadius();
    if (max < dist) {
        f32 rate = max / dist;

        body->pos[0] *= rate;
        body->pos[2] *= rate;
        body->speed[0] *= 0.5f;
        body->speed[1] *= 0.5f;
        body->speed[2] *= 0.5f;
        body->spin[0] *= 0.5f;
        body->spin[1] *= 0.5f;
        body->spin[2] *= 0.5f;
        RigidBody_UpdateSphere(body);
    }
}

/* Finds the triangles of the stage near each body, and what slows it down. */
void Sim_Collect(SimBody *list) {
    ColSphere sphere;
    f32 height;
    SimBody **link;
    SimBody *cur;
    s32 hasWater = Stage_GetWater(&height);

    for (link = &list; *link != NULL; link = &cur->next) {
        cur = *link;

        RigidBody_KeepPlace(&cur->body);
        RigidBody_UpdateSphere(&cur->body);
        if (!cur->isAtRest) {
            if (cur->body.contacts != NULL && Stage_IsUsed()) {
                ColSphere_Set(&sphere, cur->body.sphere.pos, cur->body.sphere.radius + cur->body.fall + 0.1f);
                StgCol_CollectSphere(&sphere, cur->body.contacts);
            }
            cur->drag = DRAG_AIR;
            if (Stage_IsUsed() && hasWater && cur->body.contacts != NULL && height < cur->body.sphere.pos[1]) {
                cur->drag = DRAG_WATER;
            }
        }
    }
}

void Sim_Begin(SimBody *list) {
    SimBody **link;
    SimBody *cur;

    for (link = &list; *link != NULL; link = &cur->next) {
        cur = *link;

        if (!cur->isAtRest) {
            RigidBody_UpdateCenter(&cur->body);
            RigidBody_UpdateSphere(&cur->body);
        }
    }
}

void Sim_Collide(SimBody *list) {
    SimBody **link;
    SimBody *cur;
    s32 i;

    for (link = &list; *link != NULL; link = &cur->next) {
        cur = *link;

        if (Stage_IsUsed() && !cur->isAtRest && cur->body.contacts != NULL) {
            for (i = 0; i < cur->body.contacts->num; i++) {
                VuVec point;
                VuVec diff;
                VuVec pos;

                if (ColSphere_VsTri(point, &cur->body.sphere, &cur->body.contacts->tri[i])) {
                    f32 dist;
                    f32 depth;

                    sceVu0SubVector(diff, cur->body.sphere.pos, point);
                    dist = sqrtf(sceVu0InnerProduct(diff, diff));
                    depth = cur->body.sphere.radius - dist;
                    pos[0] = cur->body.sphere.pos[0] + -cur->body.contacts->tri[i].normal[0] * cur->body.sphere.radius;
                    pos[1] = cur->body.sphere.pos[1] + -cur->body.contacts->tri[i].normal[1] * cur->body.sphere.radius;
                    pos[2] = cur->body.sphere.pos[2] + -cur->body.contacts->tri[i].normal[2] * cur->body.sphere.radius;
                    pos[3] = 1.0f;
                    RigidBody_AddContact(&cur->body, pos, cur->body.contacts->tri[i].normal, gSimBounce, gSimFriction,
                                  depth);
                }
            }
        }
    }
}

void Sim_AddForces(SimBody *list) {
    SimBody **link;
    SimBody *cur;

    for (link = &list; *link != NULL; link = &cur->next) {
        cur = *link;

        if (!cur->isAtRest) {
            RigidBody_AddGravity(&cur->body);
            RigidBody_Slow(&cur->body, cur->drag);
        }
    }
}

void Sim_Move(SimBody *list) {
    SimBody **link;
    SimBody *cur;

    for (link = &list; *link != NULL; link = &cur->next) {
        cur = *link;

        if (!cur->isAtRest) {
            RigidBody_Step(&cur->body, gSimStep);
        }
    }
}

void Sim_End(SimBody *list) {
    SimBody **link;
    SimBody *cur;

    for (link = &list; *link != NULL; link = &cur->next) {
        cur = *link;

        if (!cur->isAtRest) {
            Sim_KeepInStage(&cur->body);
            if (cur->body.contacts != NULL) {
                cur->isAtRest = RigidBody_Rest(&cur->body);
            } else {
                cur->isAtRest = 0;
            }
        }
    }
}

void Sim_Reset(void) {
    gSimWork->num = 0;
    gSimWork->free = NULL;
    gSimWork->used = NULL;
}

void Sim_Init(void) {
    s32 i;

    gSimWork = Mem_Alloc(sizeof(SimWork));
    memset(gSimWork, 0, sizeof(SimWork));
    for (i = 0; i < BODY_NUM; i++) {
        gSimWork->body[i].id = i + 1;
    }
    Sim_Reset();
}

void Sim_Term(void) {
    Mem_Free(gSimWork);
    gSimWork = NULL;
}

/* A new body, a ball; returns its number, or -1. */
s32 Sim_Add(f32 *pos, StgColList *contacts, f32 radius) {
    SimBody *cur = Sim_Alloc();
    SimBody *last;

    if (cur == NULL) {
        return -1;
    }
    last = SimList_GetLast(gSimWork->used);
    if (last == NULL) {
        gSimWork->used = cur;
        cur->prev = NULL;
    } else {
        last->next = cur;
        cur->prev = last;
    }
    cur->next = NULL;
    RigidBody_InitSphere(&cur->body, contacts, radius, gSimDensity);
    RigidBody_SetPlace(&cur->body, pos, D_00344BF0);
    RigidBody_UpdateSphere(&cur->body);
    cur->drag = DRAG_AIR;
    return cur->id;
}

/* Throws a body away in a direction; `kind` chooses how high. */
void Sim_Throw(s32 id, f32 *dir, s32 kind) {
    VuPoint offset;
    VuPoint speed;
    SimBody *cur;
    f32 len;
    f32 up;

    speed.f[0] = RAND_FLOAT() * -0.3f;
    speed.f[1] = RAND_FLOAT() * -0.35f;
    speed.f[2] = RAND_FLOAT() * -0.25f;
    speed.f[3] = 1.0f;
    offset = speed;
    memset(&speed, 0, sizeof(speed));
    speed.f[3] = 1.0f;
    cur = Sim_Find(id);
    if (cur == NULL) {
        Stage_IsUsed();
        return;
    }
    sceVu0CopyVector(speed.f, dir);
    speed.f[1] = 0.0f;
    len = sceVu0InnerProduct(speed.f, speed.f);
    if (len > SPEED_MAX) {
        len = SPEED_MAX / len;
        speed.f[0] *= len;
        speed.f[2] *= len;
    }
    switch (kind) {
    case 0:
        up = -10.0f;
        break;
    case 1:
        up = -17.0f;
        break;
    case 2:
        up = -21.0f;
        break;
    case 3:
        up = -10.0f;
        offset.f[0] = offset.f[1] = offset.f[2] = 0.0f;
        break;
    default:
        up = -10.0f;
        break;
    }
    speed.f[1] = up * 0.5f * RAND_FLOAT() + up * 0.5f;
    if (rand() & 1) {
        offset.f[0] = -offset.f[0];
    }
    if (rand() & 1) {
        offset.f[1] = -offset.f[1];
    }
    if (rand() & 1) {
        offset.f[2] = -offset.f[2];
    }
    if (rand() & 1) {
        speed.f[0] += speed.f[0] * RAND_FLOAT();
    }
    if (rand() & 1) {
        speed.f[1] += speed.f[1] * RAND_FLOAT();
    }
    if (rand() & 1) {
        speed.f[2] += speed.f[2] * RAND_FLOAT();
    }
    RigidBody_Throw(&cur->body, speed.f, offset.f);
}

/* The same with a given place at which it is pushed. */
void Sim_ThrowAt(s32 id, f32 *dir, f32 *offset) {
    VuPoint speed;
    SimBody *cur;
    f32 len;

    memset(&speed, 0, sizeof(speed));
    speed.f[3] = 1.0f;
    cur = Sim_Find(id);
    if (cur == NULL) {
        Stage_IsUsed();
        return;
    }
    sceVu0CopyVector(speed.f, dir);
    speed.f[1] = 0.0f;
    len = sceVu0InnerProduct(speed.f, speed.f);
    if (len > SPEED_MAX) {
        len = SPEED_MAX / len;
        speed.f[0] *= len;
        speed.f[2] *= len;
    }
    speed.f[1] = RAND_FLOAT() * -5.0f + -5.0f;
    if (rand() & 1) {
        speed.f[0] += speed.f[0] * RAND_FLOAT();
    }
    if (rand() & 1) {
        speed.f[1] += speed.f[1] * RAND_FLOAT();
    }
    if (rand() & 1) {
        speed.f[2] += speed.f[2] * RAND_FLOAT();
    }
    RigidBody_Throw(&cur->body, speed.f, offset);
}

void Sim_Remove(s32 id) {
    SimBody *cur = Sim_Find(id);

    if (cur != NULL) {
        if (gSimWork->used == cur) {
            gSimWork->used = cur->next;
        } else {
            if (cur->prev != NULL) {
                cur->prev->next = cur->next;
            }
            if (cur->next != NULL) {
                cur->next->prev = cur->prev;
            }
        }
        cur->next = gSimWork->free;
        gSimWork->free = cur;
    }
}

/* All bodies, in every picture. */
void Sim_Update(void) {
    f32 time = 0.0f;

    if (!(gBattle->flags & BATTLE_FLAG_100)) {
        Sim_Collect(gSimWork->used);
        do {
            time += gSimStep;
            Sim_Begin(gSimWork->used);
            Sim_Collide(gSimWork->used);
            Sim_AddForces(gSimWork->used);
            Sim_Move(gSimWork->used);
        } while (time <= gSimTime);
        Sim_End(gSimWork->used);
        gSimWork->usedNum = SimList_Count(gSimWork->used);
    }
}

/* Place and turn of a body as a matrix. */
s32 Sim_GetMtx(VuMtx mtx, s32 id) {
    SimBody *cur = Sim_Find(id);

    if (cur == NULL) {
        return 0;
    }
    RigidBody_GetMtx(mtx, &cur->body);
    return 1;
}

ColSphere *Sim_GetSphere(s32 id) {
    SimBody *cur = Sim_Find(id);

    if (cur == NULL) {
        return NULL;
    }
    return &cur->body.sphere;
}
