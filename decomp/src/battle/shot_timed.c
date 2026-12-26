#include "common.h"
#include "battle/battle_scene.h"
#include "battle/effect.h"
#include "battle/focus_lines.h"
#include "battle/shot_fx.h"
#include "gfx/collision.h"
#include "gfx/poly.h"
#include "sys/math3d.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/*
 * Two attack kinds of a long beam that is held for over a thousand frames. What happens beside it (particles, white
 * picture, the end) follows a timetable. It keeps a copy of its own of the code that follows the fighter's points,
 * because it raises them in some scenes.
 */

#define KIND_SHORT 0x172
#define KIND_LONG 0x173

#define PI 3.1415927f
#define TWO_PI 6.2831853f
#define RAND_FLOAT() ((f32)rand() / 2147483600.0f)
#define PARTICLE_NUM 15
#define BEAM_LENGTH 60.0f
#define HIGH_UP 200.0f
#define NODE_AHEAD 3 /* guess */
#define NODE_FLASH 0x30
#define NODES_ENDED 0x1000

#define FLAG_FIRED 0x10
#define FLAG_BLOCKED 0x20
#define FLAG_HAND 0x40
#define FLAG_STARTED 0x80
#define FLAG_RESET 0x100
#define FLAG_THIN 0x200
#define FLAG_TIME_UP 0x400
#define FLAG_COVER 0x800

typedef struct {
    ShotFxGroup fx;
} ShotTimedSlotWork; /* 0x1E80 */

typedef struct {
    s32 flags;
    s32 holdNode;
    s32 fireNode;
    s32 handNode;
    f32 speed; /* 0x10 */
    f32 baseSize;
    f32 size;
    f32 hitSize;
    f32 charge; /* 0x20 */
    VuVec dir; /* 0x30 */
    VuVec hold;
    VuVec from;
    VuVec hand;
    VuVec path;
    VuVec pos;
    VuVec prevPos;
    VuVec move;
    ShotSlot *slot; /* 0xB0 */
    ShotFx fx;
    ShotNodes nodes; /* 0x860 */
    f32 blur; /* 0xAB0: 0 to 1 */
    s32 time;
} ShotTimedWork; /* 0xAC0 */

typedef struct {
    u64 tag;
    u64 vif;
    u64 gifTag;
    u64 gifRegs;
    u64 prim; /* 0x20 */
    u8 r;
    u8 g;
    u8 b;
    u8 a;
    f32 q;
    struct {
        u64 x : 16;
        u64 y : 16;
        u64 z : 24;
        u64 f : 8;
    } pos[2]; /* 0x30 */
} PacketRect; /* 0x40 */

typedef struct {
    s64 unk0[8];
} EffectPath; /* where the effect is, was and goes */

extern PacketLink *gPacketList;

void HitSpark_Emit2(f32 *pos, s32 arg1);
f32 Struggle_StartAt(f32 *pos);
void Struggle_End(void);
void Struggle_SetPos(f32 *pos);
s32 Swarm_SetClips(EftTask *task, u8 isOn);
s32 Comet_SetClips(EftTask *task, u8 isOn);
s32 Trail_SetStart(EftTask *task, f32 *pos);
s32 Trail_SetPos(EftTask *task, f32 *pos, u8 movesFirst);
#ifdef BT2_PC
/* Its own order: a PC passes the later arguments in one row, the PS2 numbers and floats apart. */
void StageFx_AddB(s32 arg0, f32 *pos, f32 *dir, f32 *colorA, f32 *colorB, f32 speed, f32 arg6, f32 sizeA, f32 sizeB,
                  f32 arg9, f32 angle, f32 turn, f32 arg12, s32 arg17, s32 arg18, s32 arg19, f32 arg13, f32 arg14,
                  f32 arg15, f32 arg16);
#define StageFx_AddB(a, pos, dir, from, to, b, c, d, e, f, g, h, i, j, k, l, m, n, o, p) \
    StageFx_AddB(a, pos, dir, from, to, b, c, d, e, f, g, h, i, n, o, p, j, k, l, m)
#else
void StageFx_AddB(s32 arg0, f32 *pos, f32 *dir, f32 *colorA, f32 *colorB, f32 speed, f32 arg6, f32 sizeA, f32 sizeB,
                   f32 arg9, f32 angle, f32 turn, f32 arg12, f32 arg13, f32 arg14, f32 arg15, f32 arg16, s32 arg17,
                   s32 arg18, s32 arg19); /* a particle */
#endif
void EftDemo_SetBlur(f32 blur);
void EftDemo_SetDir(f32 *dir);
f32 Side_GetCharge(s32 side); /* how long the attack was held (guess) */
s32 Side_IsHidden(s32 side); /* the scene is higher up (guess) */

void ShotTimed_Init(EftTask *task, void *param);
void ShotTimed_Term(EftTask *task);
void ShotTimed_Update(EftTask *task);
void ShotTimed_PostUpdate(EftTask *task);
void ShotTimed_Reset(EftTask *task);
void ShotTimed_Draw(EftTask *task);
void ShotTimedSlot_Init(EftTask *task, void *param);
void ShotTimedSlot_Term(EftTask *task);
void ShotTimedSlot_Update(EftTask *task);
void ShotTimedSlot_Reset(EftTask *task);

void ShotTimed_UpdateNodes(ShotSlot *slot, ShotNodes *nodes);
void ShotTimed_FollowNodes(ShotSlot *slot, ShotNodes *nodes, s32 events);
void ShotTimed_RunLong(EftTask *task);
void ShotTimed_RunShort(EftTask *task);

EftClass gShotTimedSlotClass = { ShotTimedSlot_Update, ShotTimedSlot_Init, ShotTimedSlot_Term, NULL, ShotTimedSlot_Reset };
EftClass gShotTimedClass = { ShotTimed_Update, ShotTimed_Init, ShotTimed_Term, ShotTimed_PostUpdate, ShotTimed_Reset, ShotTimed_Draw };

void ShotTimed_AddHit(EftTask *task) {
    ShotTimedWork *work = task->work;
    Effect *effect = EftHit_GetNew();
    f32 radius = work->hitSize * ShotFx_GetHitScale(&work->fx);

    *(EffectPath *)effect->from = *(EffectPath *)work->path;
    effect->task = task;
    effect->data = (EffectData *)work->slot;
    switch (work->slot->def->shape) {
    case 1: {
        ColCapsule *cur = EftHitArena_AllocBeam();
        ColCapsule *prev = EftHitArena_AllocBeam();

        ColCapsule_Set(cur, work->from, work->pos, radius);
        ColCapsule_Set(prev, work->from, work->prevPos, radius);
        EftHit_SetShapeBeams(effect, cur, prev);
        break;
    }
    case 0: {
        ColSphere *cur = EftHitArena_AllocSphere();
        ColSphere *prev = EftHitArena_AllocSphere();

        ColSphere_Set(cur, work->pos, radius);
        ColSphere_Set(prev, work->prevPos, radius);
        EftHit_SetShapeSpheres(effect, cur, prev);
        break;
    }
    default: {
        ColCapsule *cur = EftHitArena_AllocBeam();
        ColCapsule *prev = EftHitArena_AllocBeam();

        ColCapsule_Set(cur, work->from, work->pos, radius);
        ColCapsule_Set(prev, work->from, work->prevPos, radius);
        EftHit_SetShapeBeams(effect, cur, prev);
        break;
    }
    }
    EftHit_Add(effect);
}

/* isBlast: only the pictures that begin when it hits. */
void ShotTimed_UpdateFx(s32 side, EftTask *task, ShotFxGroup *group, u8 isBlast) {
    ShotTimedWork *work = task->work;
    ShotSlot *slot = work->slot;
    ShotFxSort *sort;
    ShotFxSet *set;
    VuVec below = { 0.0f, 50.0f, 0.0f, 1.0f };
    s32 what;
    s32 i;
    s32 j;

    for (i = 0; i < SHOT_FX_SORT_NUM; i++) {
        sort = &group->sort[i];
        for (j = 0; j < sort->num; j++) {
            if (!isBlast) {
                what = ShotFx_GetAction(side, group, &work->fx, i, j, work->flags & SHOT_FLAG_OVER,
                                        work->flags & SHOT_FLAG_ENDED);
            } else {
                what = ShotFx_GetHitAction(group, &work->fx, i, j);
            }
            if (work->flags & FLAG_RESET) {
                what = 2;
            }
            if (what) {
                ShotFx_UpdatePart(slot, group, &work->fx, &work->nodes, work->pos, work->dir, i, j, work->size, j, what);
            }
            set = &work->fx.set[0];
            if (i == 2) {
                if (set->fx2 != NULL && (work->flags & FLAG_THIN)) {
                    Trail_SetStart(set->fx2, below);
                    Trail_SetPos(set->fx2, below, 0);
                }
            }
            if (i == 4) {
                if (set->fx4[j] != NULL) {
                    Comet_SetClips(set->fx4[j], 1);
                }
            }
            if (i == 11) {
                if (set->fx11[j] != NULL) {
                    Swarm_SetClips(set->fx11[j], 1);
                }
            }
            if (i == 10) {
                if (set->fx10[j] != NULL) {
                    Swarm_SetClips(set->fx10[j], 1);
                }
            }
        }
    }
}

void ShotTimed_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    EftTask *owner = EftTask_GetOwner(task);
    ShotTimedWork *work = task->work;
    ShotTimedSlotWork *group = owner->work;
    ShotState *state;

    memset(work, 0, sizeof(ShotTimedWork));
    work->slot = slot;
    state = slot->state;
    work->speed = state->speed;
    work->baseSize = state->size;
    work->size = state->size;
    work->hitSize = work->baseSize;
    ShotFx_Init(&group->fx, &work->fx);
}

void ShotTimed_Term(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotTimedWork *work = task->work;
    ShotTimedSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;

    ShotFx_Term(&group->fx, &work->fx);
    if (slot->def->unk4) {
        Shot_SetHeldFlagA(slot->req.side);
    }
}

void ShotTimed_Update(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotTimedWork *work = task->work;
    ShotTimedSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;
    s32 isNext = 0;
    s32 isShown;

    if (BtlScene_IsSideStopped(slot->req.side)) {
        return;
    }
    if (slot->def->unk4 == 0) {
        ShotFx_TellFighter(slot->req.side, slot);
    }
    ShotTimed_UpdateNodes(slot, &work->nodes);
    if (!(work->flags & FLAG_STARTED)) {
        if (Shot_TestBits(slot->req.side, 2)) {
            task->state = 0;
            work->flags |= FLAG_STARTED;
        } else if (Shot_TestBits(slot->req.side, 4)) {
            task->state = 2;
            work->flags |= FLAG_STARTED;
        }
    }
    if (work->flags & FLAG_STARTED) {
        switch (task->state) {
        case 0:
            if (Shot_TestBits(slot->req.side, 2)) {
                work->holdNode = work->nodes.line[0].at[0].node;
                Side_GetNodePos(slot->req.side, work->hold, work->holdNode);
                EftAim_GetDir(work->dir, work->hold, slot->req.side);
                task->state = 1;
            }
            break;
        case 1:
            isNext = 1;
            break;
        case 2:
            work->charge = Side_GetCharge(slot->req.side);
            work->size = work->baseSize * (work->charge * 0.5f + 1.0f);
            Side_GetNodePos(slot->req.side, work->hold, work->holdNode);
            if (Shot_TestBits(slot->req.side, 0x40)) {
                work->handNode = work->nodes.line[5].at[0].node;
                Side_GetNodePos(slot->req.side, work->hand, work->handNode);
                work->flags |= FLAG_HAND;
            }
            if (Shot_TestBits(slot->req.side, 4)) {
                work->fireNode = work->nodes.line[1].at[0].node;
                work->flags |= FLAG_FIRED;
                Side_GetNodePos(slot->req.side, work->from, work->fireNode);
                Vec4_Copy(work->path, work->from);
                Vec4_Copy(work->pos, work->path);
                Side_GetNodePos(slot->req.side, work->prevPos, NODE_FRONT);
                EftAim_GetDir(work->dir, work->pos, slot->req.side);
                Vec3_Scale(work->move, work->dir, work->speed);
                task->state = 3;
            }
            break;
        case 3:
            isNext = 1;
            break;
        case 4:
            Vec4_Copy(work->prevPos, work->pos);
            Side_GetNodePos(slot->req.side, work->from, work->fireNode);
            Vec3_Normalize(work->move, work->move);
            Vec3_Scale(work->move, work->move, BEAM_LENGTH);
            Vec3_Add(work->pos, work->from, work->move);
            if (slot->def->kind == KIND_LONG) {
                ShotTimed_RunLong(task);
            } else {
                ShotTimed_RunShort(task);
            }
            if (Shot_TestBits(slot->req.side, 8)) {
                work->flags |= SHOT_FLAG_OVER | SHOT_FLAG_HIT;
                task->state = 5;
            }
            break;
        case 5:
            isNext = 1;
            break;
        }
    }
    if (slot->def->kind == KIND_LONG) {
        s32 a = work->blur * 8.0f;
        s32 b = work->blur * 64.0f;
        s32 c = work->blur * 128.0f;

        DashBlur_SetColorMiddle(0, 0x80, 0x80, 0x80, (u8)a);
        DashBlur_SetColorRing(0, 0x80, 0x80, 0x80, (u8)b);
        DashBlur_SetColorEdge(0, 0x80, 0x80, 0x80, (u8)c);
        DashBlur_SetDir(0, work->dir, 0);
    }
    if (Shot_TestBits(slot->req.side, 0x80) || (work->flags & FLAG_TIME_UP)) {
        if (!(work->flags & SHOT_FLAG_HIT)) {
            work->flags |= SHOT_FLAG_ENDED;
        }
        work->flags |= SHOT_FLAG_OVER;
    }
    ShotFx_CheckEnd(&work->fx);
    ShotTimed_UpdateFx(slot->req.side, task, &group->fx, 0);
    isShown = ShotFx_IsShown(&group->fx, &work->fx) != 0;
    if (isNext) {
        task->state++;
    }
    if (!isShown && (work->flags & SHOT_FLAG_FREE)) {
        EftTask_End(task);
    } else if (work->flags & SHOT_FLAG_OVER) {
        work->flags |= SHOT_FLAG_FREE;
    } else if ((slot->def->flags & 1) && (work->flags & FLAG_FIRED)) {
        ShotFx_GrowHit(&group->fx, &work->fx);
        ShotTimed_AddHit(task);
    }
}

void ShotTimed_PostUpdate(EftTask *task) {
    ShotTimedWork *work = task->work;

    if (BtlScene_IsSideStopped(work->slot->req.side)) {
        return;
    }
    if ((u16)task->result & 1) {
        Vec3_Copy(work->pos, task->pos);
        if (!(work->flags & FLAG_BLOCKED)) {
            work->flags |= FLAG_BLOCKED;
        }
    } else {
        work->flags &= ~FLAG_BLOCKED;
    }
    if ((u16)task->result & 4) {
        work->flags |= SHOT_FLAG_OVER;
    }
}

void ShotTimed_Reset(EftTask *task) {
    EftTask *owner = EftTask_GetOwner(task);
    ShotTimedWork *work = task->work;
    ShotTimedSlotWork *group = owner->work;
    ShotSlot *slot = work->slot;

    if (!(work->flags & FLAG_RESET)) {
        work->flags |= FLAG_RESET;
        ShotTimed_UpdateFx(slot->req.side, task, &group->fx, 0);
    }
    EftTask_End(task);
}

/* Covers the picture. */
void ShotTimed_Draw(EftTask *task) {
    ShotTimedWork *work = task->work;
    PacketRect *packet;
    PacketLink *list;
    u8 *cur;

    if (work->slot->def->kind == KIND_SHORT && (work->flags & FLAG_COVER)) {
        cur = gPacketCur;
        packet = (PacketRect *)cur;
        cur += sizeof(PacketRect);
        gPacketCur = cur;
        packet->pos[0].x = 0x7000;
        packet->pos[0].y = 0x7200;
        packet->pos[1].x = 0x9000;
        packet->pos[1].y = 0x8E00;
        packet->pos[0].z = 0xFFFFFF;
        packet->pos[1].z = 0xFFFFFF;
        packet->prim = 0x46;
        packet->tag = PACKET_TAG(3);
        packet->gifTag = 0x4400000000008001;
        packet->gifRegs = 0x4410;
        packet->r = 0xFF;
        packet->g = 0xFF;
        packet->b = 0xFF;
        packet->a = 0x40;
        packet->q = 1.0f;
        packet->pos[0].f = 0xFF;
        packet->pos[1].f = 0xFF;
        list = &gPacketList[1];
        list->next->next = (PacketLink *)packet;
        list->next = (PacketLink *)packet;
    }
}

void ShotTimedSlot_Init(EftTask *task, void *param) {
    ShotSlot *slot = param;
    ShotTimedSlotWork *group = task->work;

    Shot_Stub(sizeof(ShotTimedSlotWork));
    memset(group, 0, sizeof(ShotTimedSlotWork));
    ShotFx_Load(slot, &group->fx);
    EftTask_MakeGroup(task, 2, sizeof(ShotTimedWork));
}

void ShotTimedSlot_Term(EftTask *task) {
    ShotTimedSlotWork *group = task->work;

    ShotFx_Unload(&group->fx);
}

void ShotTimedSlot_Update(EftTask *task) {
    ShotTimedSlotWork *group = task->work;

    ShotFx_ResetTex(&group->fx);
}

void ShotTimedSlot_Reset(EftTask *task) {
}

/* `end`: 0 where the line begins, 1 where it ends. */
static inline s32 ShotNodes_Has(ShotNodes *nodes, s32 line, s32 end) {
    return nodes->flags & (1 << (line * 2 + end));
}

static inline s32 ShotNodes_HasPoint(ShotNodes *nodes, s32 bit) {
    return nodes->pointFlags & (1 << bit);
}

/* Puts all points at one place. */
void ShotTimed_SetNodes(s32 side, ShotNodes *nodes, f32 *pos) {
    s32 i;

    if (nodes->flags & NODES_ENDED) {
        return;
    }
    for (i = 0; i < 6; i++) {
        if (ShotNodes_Has(nodes, i, 0)) {
            Vec4_Copy(nodes->line[i].at[0].pos.f, pos);
        } else if (nodes->flags & 1) {
            Vec4_Copy(nodes->line[i].at[0].pos.f, pos);
        }
        if (ShotNodes_Has(nodes, i, 1)) {
            Vec4_Copy(nodes->line[i].at[1].pos.f, pos);
        } else if (nodes->flags & 1) {
            Vec4_Copy(nodes->line[i].at[1].pos.f, pos);
        }
    }
}

void ShotTimed_FollowEvents(s32 side, ShotNodes *nodes, s32 events) {
    s32 bits[6] = { 2, 4, 8, 0x10, 0x20, 0x40 };
    s32 isHigh = Side_IsHidden(side);
    s32 i;

    if (events & 0x80) {
        nodes->flags |= NODES_ENDED;
    }
    if (nodes->flags & NODES_ENDED) {
        return;
    }
    for (i = 0; i < 6; i++) {
        if (!ShotNodes_Has(nodes, i, 0)) {
            if (events & bits[i]) {
                nodes->flags |= 1 << (i * 2);
                if (Shot_HasTwoAttrs(side, bits[i])) {
                    nodes->flags |= 1 << (i * 2 + 1);
                    Shot_GetAttrPair(side, bits[i], &nodes->line[i].at[0].node, &nodes->line[i].at[1].node);
                } else {
                    nodes->line[i].at[0].node = Shot_GetAttrKind(side, bits[i]);
                }
            }
        }
        if (ShotNodes_Has(nodes, i, 0)) {
            Side_GetNodePos(side, nodes->line[i].at[0].pos.f, nodes->line[i].at[0].node);
            if (isHigh) {
                nodes->line[i].at[0].pos.v.y += HIGH_UP;
            }
        } else if (nodes->flags & 1) {
            Side_GetNodePos(side, nodes->line[i].at[0].pos.f, nodes->line[0].at[0].node);
            if (isHigh) {
                nodes->line[i].at[0].pos.v.y += HIGH_UP;
            }
        }
        if (ShotNodes_Has(nodes, i, 1)) {
            Side_GetNodePos(side, nodes->line[i].at[1].pos.f, nodes->line[i].at[1].node);
            if (isHigh) {
                nodes->line[i].at[1].pos.v.y += HIGH_UP;
            }
        } else if (nodes->flags & 1) {
            Side_GetNodePos(side, nodes->line[i].at[1].pos.f, nodes->line[0].at[0].node);
            if (isHigh) {
                nodes->line[i].at[1].pos.v.y += HIGH_UP;
            }
        }
    }
}

void ShotTimed_UpdateNodes(ShotSlot *slot, ShotNodes *nodes) {
    s32 side = slot->req.side;
    s32 events = 0;

    if (Shot_TestBits(side, 0x2)) {
        events |= 0x2;
    }
    if (Shot_TestBits(side, 0x4)) {
        events |= 0x4;
    }
    if (Shot_TestBits(side, 0x8)) {
        events |= 0x8;
    }
    if (Shot_TestBits(side, 0x10)) {
        events |= 0x10;
    }
    if (Shot_TestBits(side, 0x20)) {
        events |= 0x20;
    }
    if (Shot_TestBits(side, 0x40)) {
        events |= 0x40;
    }
    if (Shot_TestBits(side, 0x80)) {
        events |= 0x80;
    }
    ShotTimed_FollowNodes(slot, nodes, events);
}

void ShotTimed_FollowNodes(ShotSlot *slot, ShotNodes *nodes, s32 events) {
    s32 side = slot->req.side;
    s32 bits[6] = { 2, 4, 8, 0x10, 0x20, 0x40 };
    s32 isHigh = Side_IsHidden(side);
    s32 i;

    if (events & 0x80) {
        nodes->flags |= NODES_ENDED;
    }
    if (nodes->flags & NODES_ENDED) {
        return;
    }
    if (slot->def->flags & 4) {
        for (i = 0; i < 6; i++) {
            s32 mask = 1 << (i * 2);

            if (!(nodes->flags & mask)) {
                if (events & bits[i]) {
                    nodes->flags |= 1 << (i * 2);
                    nodes->line[i].at[0].node = slot->def->node[i];
                }
            }
            if ((nodes->flags & mask)) {
                Side_GetNodePos(side, nodes->line[i].at[0].pos.f, nodes->line[i].at[0].node);
                if (isHigh) {
                    nodes->line[i].at[0].pos.v.y += HIGH_UP;
                }
            } else if (nodes->flags & 1) {
                Side_GetNodePos(side, nodes->line[i].at[0].pos.f, nodes->line[0].at[0].node);
                if (isHigh) {
                    nodes->line[i].at[0].pos.v.y += HIGH_UP;
                }
            }
            if (ShotNodes_Has(nodes, i, 1)) {
                Side_GetNodePos(side, nodes->line[i].at[1].pos.f, nodes->line[i].at[1].node);
                if (isHigh) {
                    nodes->line[i].at[1].pos.v.y += HIGH_UP;
                }
            } else if (nodes->flags & 1) {
                Side_GetNodePos(side, nodes->line[i].at[1].pos.f, nodes->line[0].at[0].node);
                if (isHigh) {
                    nodes->line[i].at[1].pos.v.y += HIGH_UP;
                }
            }
        }
    } else {
        ShotTimed_FollowEvents(side, nodes, events);
        if (slot->def->flags & 8) {
            for (i = 0; i < 6; i++) {
                if (!ShotNodes_HasPoint(nodes, i)) {
                    if (events & bits[i]) {
                        nodes->pointFlags |= 1 << i;
                        nodes->flags |= 1 << i;
                        nodes->point[i].node = slot->def->node[i];
                    }
                }
                if (ShotNodes_HasPoint(nodes, i)) {
                    Side_GetNodePos(side, nodes->point[i].pos.f, nodes->point[i].node);
                    if (isHigh) {
                        nodes->point[i].pos.v.y += HIGH_UP;
                    }
                } else if (nodes->pointFlags & 1) {
                    Side_GetNodePos(side, nodes->point[i].pos.f, nodes->point[0].node);
                    if (isHigh) {
                        nodes->point[i].pos.v.y += HIGH_UP;
                    }
                }
                if (ShotNodes_HasPoint(nodes, i)) {
                    Side_GetNodePos(side, nodes->point[i].pos.f, nodes->point[i].node);
                    if (isHigh) {
                        nodes->point[i].pos.v.y += HIGH_UP;
                    }
                } else if (nodes->pointFlags & 1) {
                    Side_GetNodePos(side, nodes->point[i].pos.f, nodes->point[0].node);
                    if (isHigh) {
                        nodes->point[i].pos.v.y += HIGH_UP;
                    }
                }
            }
        }
    }
}

/* Particles that leave an arc around a point. */
void ShotTimed_AddArc(f32 *pos, f32 start, f32 scale, f32 radius, f32 rise, f32 speed, f32 alpha) {
    VuVec at;
    VuVec dir;
    VuVec up = { 0.0f, -1.0f, 0.0f, 1.0f };
    VuVec colorA = { 128.0f, 128.0f, 128.0f, 0.0f };
    VuVec colorB = { 128.0f, 128.0f, 128.0f, 90.0f };
    f32 angle = 0.0f;
    f32 step = 0.14660765f;
    s32 i;

    colorB[3] *= alpha;
    for (i = 0; i < PARTICLE_NUM; i++) {
        f32 curSpeed;
        f32 sizeA;
        f32 sizeB;
        f32 fade;
        f32 turn;

        at[0] = pos[0] + sinf(angle) * radius;
        at[1] = pos[1];
        at[2] = pos[2] + cosf(angle) * radius;
        at[3] = 1.0f;
        at[0] += RAND_FLOAT() * 10.0f - 5.0f;
        at[1] += RAND_FLOAT() * 10.0f - 5.0f;
        at[2] += RAND_FLOAT() * 10.0f - 5.0f;
        Vec3_Sub(dir, at, pos);
        Vec3_Normalize(dir, dir);
        Vec3_Normalize(dir, dir);
        Vec3_Lerp(dir, dir, up, rise);
        angle = Mathf_WrapAngle(start + step * i);
        curSpeed = RAND_FLOAT() * 0.5f + 1.0f;
        curSpeed *= speed;
        sizeA = RAND_FLOAT() * 1.5f + 2.0f;
        sizeA *= scale;
        sizeB = RAND_FLOAT() * 0.3f + 0.5f;
        sizeB *= scale;
        fade = RAND_FLOAT() * 0.3f + 0.5f;
        turn = RAND_FLOAT() * 360.0f;
        StageFx_AddB(0, at, dir, colorA, colorB, curSpeed, 0.0f, sizeA, sizeB, sizeA * 1.2f, turn,
                      (rand() & 1) ? 0.3f : -0.3f, -0.07f, 0.0f, fade, 0.0f, 1.0f, 0, 0xB, 0);
    }
}

void ShotTimed_AddGlow(s32 side, f32 *pos, s32 fadeIn, s32 fadeOut, s32 arg4, f32 rate) {
    FocusParam param = { { 0.0f }, { 0xC0, 0xC0, 0xC0, 0x70 }, rate, 600.0f, 7.0f, 30.0f, 0.3f, 1, 0x24, side, 1, 1,
                        (f32)fadeIn, (f32)fadeOut, 1 };

    sceVu0CopyVector(param.pos, pos);
    FocusLines_Create(&param);
}

/* One frame of the longer kind. */
void ShotTimed_RunLong(EftTask *task) {
    ShotTimedWork *work = task->work;
    ShotSlot *slot = work->slot;

    work->time++;
    Side_GetNodePos(slot->req.side, work->from, work->fireNode);
    Vec3_Normalize(work->move, work->move);
    Vec3_Scale(work->move, work->move, 3.5f);
    Vec3_Add(work->from, work->from, work->move);
    Vec3_Normalize(work->move, work->move);
    Vec3_Scale(work->move, work->move, BEAM_LENGTH);
    Vec3_Add(work->pos, work->from, work->move);
    if (Side_IsHidden(slot->req.side)) {
        work->from[1] += HIGH_UP;
        work->pos[1] += HIGH_UP;
    }
    ShotTimed_SetNodes(slot->req.side, &work->nodes, work->from);
    if (work->time == 50) {
        Struggle_StartAt(work->pos);
    }
    Struggle_SetPos(work->pos);
    if (work->time % 3 == 0) {
        VuVec at;

        Side_GetNodePos(slot->req.side, at, NODE_AHEAD);
        ShotTimed_AddArc(at, -0.78539816f, 5.0f, 45.0f, 0.8f, 4.0f, 0.3f);
        ShotTimed_AddArc(at, -0.78539816f, 5.0f, 15.0f, 0.8f, 4.0f, 0.3f);
    }
    if (Shot_TestBits(slot->req.side, 0x10)) {
        if (work->flags & FLAG_THIN) {
            work->flags &= ~FLAG_THIN;
        } else {
            work->flags |= FLAG_THIN;
        }
    }
    if (work->flags & FLAG_THIN) {
        work->size = 0.1f;
    } else {
        work->size = work->baseSize * (work->charge * 0.5f + 1.0f);
    }
    if (work->time >= 1008) {
        work->blur += 0.1f;
        if (work->blur > 1.0f) {
            work->blur = 1.0f;
        }
    }
    if (work->time == 1084) {
        work->blur = 0.0f;
        Struggle_End();
        work->flags |= FLAG_TIME_UP;
    }
    EftDemo_SetBlur(work->blur);
    EftDemo_SetDir(work->dir);
}

void ShotTimed_RunShort(EftTask *task) {
    ShotTimedWork *work = task->work;
    ShotSlot *slot = work->slot;

    work->time++;
    Side_GetNodePos(slot->req.side, work->from, work->fireNode);
    Vec3_Normalize(work->move, work->move);
    Vec3_Scale(work->move, work->move, BEAM_LENGTH);
    Vec3_Add(work->pos, work->from, work->move);
    if (Side_IsHidden(slot->req.side) || work->time > 1178) {
        work->from[1] += HIGH_UP;
        work->pos[1] += HIGH_UP;
    }
    if (work->time % 3 == 0) {
        VuVec at;

        Side_GetNodePos(slot->req.side, at, NODE_AHEAD);
        ShotTimed_AddArc(at, -3.9269907f, 5.0f, 45.0f, 0.8f, 4.0f, 0.3f);
        ShotTimed_AddArc(at, -3.9269907f, 5.0f, 15.0f, 0.8f, 4.0f, 0.3f);
    }
    if (work->time == 853) {
        VuVec at;

        Side_GetNodePos(slot->req.side, at, NODE_FLASH);
        HitSpark_Emit2(at, 0);
    }
    if (work->time >= 1149 && work->time <= 1299) {
        work->blur = 1.0f;
        EftDemo_SetBlur(work->blur);
        EftDemo_SetDir(work->dir);
        work->flags |= FLAG_COVER;
    }
    if (work->time == 1184) {
        VuVec center;

        center[0] = 256.0f;
        center[1] = 224.0f;
        center[2] = 0.0f;
        center[3] = 1.0f;
        ShotTimed_AddGlow(slot->req.side, center, 0, 0, 1, 3.8f);
    }
    if (work->time == 1300) {
        work->blur = 0.0f;
        EftDemo_SetBlur(work->blur);
        EftDemo_SetDir(work->dir);
        work->flags |= FLAG_TIME_UP;
    }
    ShotTimed_SetNodes(slot->req.side, &work->nodes, work->from);
}
