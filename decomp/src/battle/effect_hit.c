/* Hit tests: fighters against each other; blasts and beams against fighters, each other and the stage. */
#include "common.h"
#include "battle/battle_state.h"
#include "battle/battle_work.h"
#include "battle/chara.h"
#include "battle/effect.h"
#include "gfx/collision.h"
#include "sys/lib.h"

#define PART_LAST 1
#define HIT_FAR 3.4028233e38f /* the distance to what was not hit */
#define POLY_UNK8000000 0x8000000

/* What a search in the stage found. */
typedef struct {
    u8 isFound;
    u8 unk1;
    u8 unk2;
    u8 hasObject;
    u64 parts;
    u64 objects;
} StageHit; /* 0x18 */

/* For EffectHit_StageCb. */
typedef struct {
    ColSweep sweep;
    EffectHit *hit;
    f32 time; /* of the nearest one */
    u8 isFound;
} EffectStageCtx; /* 0x90 */

typedef s32 (*StageCb)(ColNode *node, void *ctx);

void func_0011CB00(void);
void func_0011CB08(void);
s32 func_0011CB18(StageHit *out, void *zone, ColBox *box, void *ctx, StageCb cb);
s32 func_0011CD00(u64 mask);
void func_001A6028(f32 *pos, s32 side, s32 arg2, f32 scale, f32 *arg4, f32 *arg5);
void func_001A7840(f32 *pos, Effect *a, Effect *b);
s32 func_001A7AA8(void);
s32 func_00202088(s32 side, Effect *effect);
s32 func_002023D0(s32 side, Effect *effect);
s32 func_00202630(s32 side, Effect *effect);
s32 func_00202798(s32 side, Effect *effect);
s32 func_002029C8(s32 side, Effect *effect);
s32 func_00202AA8(s32 side, Effect *effect);
s32 func_0020B158(void);
void func_0020CD70(s32 side);
void func_0020D048(f32 *pos, f32 near, f32 far, f32 arg3, f32 arg4);
void func_0020D240(f32 *pos, f32 near, f32 far, f32 arg3, f32 arg4);
void func_00210000(f32 *pos, s32 id);
s32 func_00211288(s32 side);
void func_002113C0(s32 arg0, s32 arg1, s32 arg2, s32 arg3);
void func_002605A0(Chara *chara, s32 arg1);
f32 (*func_00269B80(Chara *chara, s32 part))[4];
s32 func_00273090(s32 zone, f32 *pos);
void *func_00273248(s32 zone);
void func_00274338(s32 object, f32 *move);
s32 func_00274630(s32 object, s32 damage);
s32 rand(void);

extern CharaWork *D_00387A40;
extern void *D_00387F28; /* mesh that is searched */

s32 BodyHit_Test(Chara *chara, CharaBody *body) {
    CharaPart *part;
    VuVec normal;
    VuVec point;
    f32 depth;
    s32 i;

    for (i = 0; i < chara->attackSphereNum; i++) {
        part = body->part;
        do {
            if (func_002930D0(&chara->attackSphere[i], &part->obb, normal, point, &depth)) {
                return 1;
            }
        } while (!(part++->flags & PART_LAST));
    }
    for (i = 0; i < chara->attackObbNum; i++) {
        part = body->part;
        do {
            if (func_0028DD28(&chara->attackObb[i], &part->obb)) {
                return 1;
            }
        } while (!(part++->flags & PART_LAST));
    }
    return 0;
}

/* Places the shapes that hit. */
void BodyHit_Prepare(void) {
    s32 i;
    s32 j;

    for (i = 0; i < D_00387A40->num; i++) {
        Chara *chara = &D_00387A40->chara[i];
        CharaContact *contact = &chara->contact;

        chara->attackSphereNum = 0;
        chara->attackObbNum = 0;
        contact->flags &= 0xFFFFFF;
        func_002605A0(chara, 1);
        if (chara->attack.unk1D >= 0) {
            CharaAttack *attack = &chara->attack;

            func_0028CEE8(&chara->attackBox);
            for (j = 0; j < 19; j++) {
                if ((1 << j) & attack->nodes) {
                    f32 (*mtx)[4] = func_00269B80(chara, j);
                    ColBox box;
                    VuVec offset;
                    VuVec center;
                    VuMtx place;

                    if (attack->isSphere == 1) {
                        offset[0] = attack->offset[0];
                        offset[1] = attack->offset[1];
                        offset[2] = attack->offset[2];
                        offset[3] = 1.0f;
                        sceVu0ApplyMatrix(center, mtx, offset);
                        func_00295D70(&chara->attackSphere[chara->attackSphereNum], center, attack->size[0]);
                        func_00294890(&box, &chara->attackSphere[chara->attackSphereNum]);
                        chara->attackSphereNum++;
                        func_0028D010(&chara->attackBox, box.min);
                        func_0028D010(&chara->attackBox, box.max);
                    } else {
                        offset[0] = attack->offset[0];
                        offset[1] = attack->offset[1];
                        offset[2] = attack->offset[2];
                        offset[3] = 1.0f;
                        sceVu0ApplyMatrix(center, mtx, offset);
                        sceVu0CopyMatrix(place, mtx);
                        sceVu0CopyVector(place[3], center);
                        func_0028D348(&chara->attackObb[chara->attackObbNum], center, attack->size[0], attack->size[1], attack->size[2]);
                        func_0028D410(&chara->attackObb[chara->attackObbNum], place);
                        func_00294A38(&box, &chara->attackObb[chara->attackObbNum]);
                        chara->attackObbNum++;
                        func_0028D010(&chara->attackBox, box.min);
                        func_0028D010(&chara->attackBox, box.max);
                    }
                }
            }
        }
    }
}

void BodyHit_Update(void) {
    s32 i;
    s32 j;

    BodyHit_Prepare();
    for (i = 0; i < D_00387A40->num; i++) {
        Chara *chara = &D_00387A40->chara[i];

        CharaContact *contact = &chara->contact;

        if (chara->attack.unk1D >= 0) {
            for (j = 0; j < D_00387A40->num; j++) {
                if (j != i) {
                    Chara *other = &D_00387A40->chara[j];
                    CharaContact *otherContact = &other->contact;
                    CharaBody *body = &other->body;

                    if (func_0028D520(&chara->attackBox, &body->box) && BodyHit_Test(chara, body)) {
                        contact->flags |= 1 << (j + 24);
                        otherContact->flags |= 1 << (i + 28);
                    }
                }
            }
        }
    }
}

s32 EffectHit_PrepareSphere(EffectHit *hit) {
    ColSphere *cur = hit->cur.sphere;
    ColSphere *prev = hit->prev.sphere;
    ColCapsule path;

    func_00295988(&path, prev->pos, cur->pos, cur->radius);
    func_00294788(&hit->box, &path);
    sceVu0SubVector(hit->move, cur->pos, prev->pos);
    sceVu0Normalize(hit->dir, hit->move);
    hit->zone = func_00273090(hit->zone, cur->pos);
    return 1;
}

s32 EffectHit_PrepareBeam(EffectHit *hit) {
    ColCapsule *beam = hit->cur.beam;

    func_00294788(&hit->box, beam);
    sceVu0SubVector(hit->move, beam->to, beam->from);
    sceVu0Normalize(hit->dir, hit->move);
    hit->zone = func_00273090(hit->zone, beam->to);
    return 1;
}

s32 EffectHit_PrepareNone(EffectHit *hit) {
    return 1;
}

void EffectHit_PrepareAll(void) {
    s32 (*prepare[])(EffectHit *) = {
        EffectHit_PrepareSphere, EffectHit_PrepareBeam, EffectHit_PrepareNone, EffectHit_PrepareNone,
        EffectHit_PrepareNone,   EffectHit_PrepareNone, EffectHit_PrepareNone,
    };
    EffectWork *work = func_001272E0();
    s32 i;

    for (i = 0; i < work->num; i++) {
        work->effect[i].hit.flags = 0;
        work->effect[i].hit.stageDist = HIT_FAR;
        work->effect[i].hit.dist = HIT_FAR;
        prepare[work->effect[i].hit.shape](&work->effect[i].hit);
    }
}

void EffectHit_ClashPass(void);
void EffectHit_StagePass(void);
void EffectHit_CharaPass(void);

void EffectHit_Update(void) {
    if (!(gBattle->flags & 0x100)) {
        EffectHit_PrepareAll();
        EffectHit_ClashPass();
        EffectHit_StagePass();
        EffectHit_CharaPass();
    }
}

s32 EffectHit_SphereVsChara(Chara *chara, EffectHit *hit) {
    CharaBody *body = &chara->body;
    CharaPart *part;
    ColSphere *sphere = hit->prev.sphere;
    f32 time;
    f32 nearest = 1.0f;
    s32 num = 0;

    if (!func_0028D520(&hit->box, &body->moveBox)) {
        return 0;
    }
    part = body->part;
    for (;; part++) {
        if (func_00293DD8(sphere, &part->sphere, hit->move, D_00344BE0, &time)) {
            if (time <= 0.000001f || time >= 1.0f) {
                if (func_00293C00(sphere, &part->sphere)) {
                    sceVu0CopyVector(hit->pos, sphere->pos);
                    sceVu0CopyVector(hit->contact, sphere->pos);
                    num++;
                    break;
                }
            } else if (time < nearest) {
                hit->pos[0] = sphere->pos[0] + time * hit->move[0];
                hit->pos[1] = sphere->pos[1] + time * hit->move[1];
                hit->pos[2] = sphere->pos[2] + time * hit->move[2];
                hit->pos[3] = 1.0f;
                hit->contact[0] = hit->pos[0] + sphere->radius * hit->dir[0];
                hit->contact[1] = hit->pos[1] + sphere->radius * hit->dir[1];
                hit->contact[2] = hit->pos[2] + sphere->radius * hit->dir[2];
                nearest = time;
                num++;
            }
        }
        if (part->flags & PART_LAST) {
            break;
        }
    }
    if (num) {
        hit->dist = func_0029E000(sphere->pos, hit->pos);
        return 1;
    }
    return 0;
}

s32 EffectHit_BeamVsChara(Chara *chara, EffectHit *hit) {
    CharaBody *body = &chara->body;
    CharaPart *part;
    ColCapsule *beam = hit->cur.beam;
    ColSphere start;
    f32 time;
    f32 nearest = 1.0f;
    s32 num = 0;

    if (!func_0028D520(&hit->box, &body->moveBox)) {
        return 0;
    }
    func_00295D70(&start, beam->from, beam->radius);
    part = body->part;
    for (;; part++) {
        if (func_00293DD8(&start, &part->sphere, hit->move, D_00344BE0, &time)) {
            if (time <= 0.000001f || time >= 1.0f) {
                if (func_00293C00(&start, &part->sphere)) {
                    sceVu0CopyVector(hit->pos, start.pos);
                    num++;
                    sceVu0CopyVector(hit->contact, start.pos);
                    break;
                }
            } else if (time < nearest) {
                hit->pos[0] = start.pos[0] + time * hit->move[0];
                hit->pos[1] = start.pos[1] + time * hit->move[1];
                hit->pos[2] = start.pos[2] + time * hit->move[2];
                hit->pos[3] = 1.0f;
                hit->contact[0] = hit->pos[0] + start.radius * hit->dir[0];
                hit->contact[1] = hit->pos[1] + start.radius * hit->dir[1];
                hit->contact[2] = hit->pos[2] + start.radius * hit->dir[2];
                hit->contact[3] = 1.0f;
                nearest = time;
                num++;
            }
        }
        if (part->flags & PART_LAST) {
            break;
        }
    }
    if (num) {
        hit->dist = func_0029E000(beam->from, hit->pos);
        return 1;
    }
    return 0;
}

s32 EffectHit_NoneVsChara(Chara *chara, EffectHit *hit) {
    return 0;
}

void EffectHit_HitChara(Effect *effect, s32 side, s32 idx) {
    if (func_002029C8(side, effect)) {
        if (func_00127600(effect)) {
            func_00127320(idx, 2, effect->hit.contact);
        }
    } else if (func_00202AA8(side, effect)) {
        if (func_00127600(effect)) {
            func_00127320(idx, 1, effect->hit.contact);
        }
    }
}

/* For an effect that hits several times. */
void EffectHit_HitCharaMulti(Effect *effect, s32 side, s32 idx) {
    s32 interval;
    s32 max;
    s32 count;
    s32 num;

    func_00127938(effect);
    interval = func_00127908(effect);
    max = func_001278D8(effect);
    count = func_00127970(effect);
    num = func_001278C0(effect);
    if (max < num) {
        func_00127320(idx, 1, effect->hit.contact);
        return;
    }
    if (num > 0 && count < interval) {
        if (!func_00127988(effect)) {
            func_00127320(idx, 0x8000, effect->hit.contact);
        }
    } else if (func_002029C8(side, effect)) {
        func_001278A8(effect);
        func_00127958(effect, 0);
        if (!func_00127988(effect)) {
            func_00127320(idx, 0x8000, effect->hit.contact);
        }
        if (func_00127600(effect)) {
            func_00127320(idx, 2, effect->hit.contact);
        }
    } else if (func_00202AA8(side, effect)) {
        func_001278A8(effect);
        func_00127958(effect, 0);
        if (!func_00127988(effect)) {
            func_00127320(idx, 0x8000, effect->hit.contact);
        }
        if (func_00127600(effect)) {
            func_00127320(idx, 1, effect->hit.contact);
        }
    }
}

void EffectHit_CharaPass(void) {
    s32 (*test[])(Chara *, EffectHit *) = {
        EffectHit_SphereVsChara, EffectHit_BeamVsChara, EffectHit_NoneVsChara, EffectHit_NoneVsChara,
        EffectHit_NoneVsChara,   EffectHit_NoneVsChara, EffectHit_NoneVsChara,
    };
    EffectWork *work = func_001272E0();
    s32 i;

    for (i = 0; i < work->num; i++) {
        Effect *effect = &work->effect[i];
        f32 *contact = work->effect[i].hit.contact;

        if (func_00127480(&work->effect[i], 1)) {
            s32 side = effect->side ^ 1;

            if (test[effect->hit.shape](&D_00387A40->chara[side], &work->effect[i].hit)) {
                s32 isNear = !(work->effect[i].hit.flags & 1) || effect->hit.dist < effect->hit.stageDist;

                if (isNear) {
                    work->effect[i].hit.flags |= 2;
                    if (func_00202088(side, effect)) {
                        continue;
                    }
                    if (func_002023D0(side, effect)) {
                        func_00127320(i, 0x40, work->effect[i].hit.contact);
                        func_001A6028(work->effect[i].hit.contact, side, effect->unk4, 1.0f, effect->pos, effect->dir);
                    } else if (func_00202630(side, effect)) {
                        func_00127320(i, 0x80, contact);
                        func_001A6028(contact, side, effect->unk4, 1.0f, effect->pos, effect->dir);
                    } else if (func_00202798(side, effect)) {
                        func_00127320(i, 0x20, contact);
                    } else if (func_00127888(effect)) {
                        EffectHit_HitCharaMulti(effect, side, i);
                    } else {
                        EffectHit_HitChara(effect, side, i);
                    }
                }
            }
        }
    }
}

s32 EffectHit_SphereVsSphere(EffectHit *a, EffectHit *b) {
    ColSphere *sphereA = a->prev.sphere;
    ColSphere *sphereB = b->prev.sphere;
    VuVec normal;
    f32 time;

    if (!func_0028D520(&a->box, &b->box)) {
        return 0;
    }
    if (func_00293DD8(sphereA, sphereB, a->move, b->move, &time)) {
        if (time <= 0.000001f || time >= 1.0f) {
            if (func_00293F38(sphereA, sphereB, a->pos, b->pos, normal)) {
                a->contact[0] = a->pos[0] + normal[0] * sphereA->radius;
                a->contact[1] = a->pos[1] + normal[1] * sphereA->radius;
                a->contact[2] = a->pos[2] + normal[2] * sphereA->radius;
                a->contact[3] = 1.0f;
                sceVu0CopyVector(b->contact, a->contact);
                return 1;
            }
        } else {
            a->pos[0] = sphereA->pos[0] + time * a->move[0];
            a->pos[1] = sphereA->pos[1] + time * a->move[1];
            a->pos[2] = sphereA->pos[2] + time * a->move[2];
            a->pos[3] = 1.0f;
            a->contact[0] = a->pos[0] + sphereA->radius * a->dir[0];
            a->contact[1] = a->pos[1] + sphereA->radius * a->dir[1];
            a->contact[2] = a->pos[2] + sphereA->radius * a->dir[2];
            a->contact[3] = 1.0f;
            b->pos[0] = sphereB->pos[0] + time * b->move[0];
            b->pos[1] = sphereB->pos[1] + time * b->move[1];
            b->pos[2] = sphereB->pos[2] + time * b->move[2];
            b->pos[3] = 1.0f;
            b->contact[0] = b->pos[0] + sphereB->radius * b->dir[0];
            b->contact[1] = b->pos[1] + sphereB->radius * b->dir[1];
            b->contact[2] = b->pos[2] + sphereB->radius * b->dir[2];
            b->contact[3] = 1.0f;
            return 1;
        }
    }
    return 0;
}

s32 EffectHit_BeamVsBeam(EffectHit *a, EffectHit *b) {
    ColCapsule *beamA = a->cur.beam;
    ColCapsule *beamB = b->cur.beam;
    ColSphere startA;
    ColSphere startB;
    VuVec normal;
    f32 time;

    func_00295D70(&startA, beamA->from, beamA->radius);
    func_00295D70(&startB, beamB->from, beamB->radius);
    if (!func_0028D520(&a->box, &b->box)) {
        return 0;
    }
    if (func_00293DD8(&startA, &startB, a->move, b->move, &time)) {
        if (time <= 0.000001f || time >= 1.0f) {
            if (func_00293F38(&startA, &startB, a->pos, b->pos, normal)) {
                a->contact[0] = a->pos[0] + normal[0] * startA.radius;
                a->contact[1] = a->pos[1] + normal[1] * startA.radius;
                a->contact[2] = a->pos[2] + normal[2] * startA.radius;
                a->contact[3] = 1.0f;
                sceVu0CopyVector(b->contact, a->contact);
                return 1;
            }
        } else {
            a->pos[0] = startA.pos[0] + time * a->move[0];
            a->pos[1] = startA.pos[1] + time * a->move[1];
            a->pos[2] = startA.pos[2] + time * a->move[2];
            a->pos[3] = 1.0f;
            a->contact[0] = a->pos[0] + startA.radius * a->dir[0];
            a->contact[1] = a->pos[1] + startA.radius * a->dir[1];
            a->contact[2] = a->pos[2] + startA.radius * a->dir[2];
            a->contact[3] = 1.0f;
            b->pos[0] = startB.pos[0] + time * b->move[0];
            b->pos[1] = startB.pos[1] + time * b->move[1];
            b->pos[2] = startB.pos[2] + time * b->move[2];
            b->pos[3] = 1.0f;
            b->contact[0] = b->pos[0] + startB.radius * b->dir[0];
            b->contact[1] = b->pos[1] + startB.radius * b->dir[1];
            b->contact[2] = b->pos[2] + startB.radius * b->dir[2];
            b->contact[3] = 1.0f;
            return 1;
        }
    }
    return 0;
}

s32 EffectHit_BeamVsSphere(EffectHit *a, EffectHit *b) {
    ColCapsule *beam = a->cur.beam;
    ColSphere *sphere = b->prev.sphere;
    ColSphere start;
    VuVec normal;
    f32 time;

    func_00295D70(&start, beam->from, beam->radius);
    if (!func_0028D520(&a->box, &b->box)) {
        return 0;
    }
    if (func_00293DD8(&start, sphere, a->move, b->move, &time)) {
        if (time <= 0.000001f || time >= 1.0f) {
            if (func_00293F38(&start, sphere, a->pos, b->pos, normal)) {
                a->contact[0] = a->pos[0] + normal[0] * start.radius;
                a->contact[1] = a->pos[1] + normal[1] * start.radius;
                a->contact[2] = a->pos[2] + normal[2] * start.radius;
                a->contact[3] = 1.0f;
                sceVu0CopyVector(b->contact, a->contact);
                return 1;
            }
        } else {
            a->pos[0] = start.pos[0] + time * a->move[0];
            a->pos[1] = start.pos[1] + time * a->move[1];
            a->pos[2] = start.pos[2] + time * a->move[2];
            a->pos[3] = 1.0f;
            a->contact[0] = a->pos[0] + start.radius * a->dir[0];
            a->contact[1] = a->pos[1] + start.radius * a->dir[1];
            a->contact[2] = a->pos[2] + start.radius * a->dir[2];
            a->contact[3] = 1.0f;
            b->pos[0] = sphere->pos[0] + time * b->move[0];
            b->pos[1] = sphere->pos[1] + time * b->move[1];
            b->pos[2] = sphere->pos[2] + time * b->move[2];
            b->pos[3] = 1.0f;
            b->contact[0] = b->pos[0] + sphere->radius * b->dir[0];
            b->contact[1] = b->pos[1] + sphere->radius * b->dir[1];
            b->contact[2] = b->pos[2] + sphere->radius * b->dir[2];
            b->contact[3] = 1.0f;
            return 1;
        }
    }
    return 0;
}

void EffectHit_ClashPass(void) {
    EffectWork *work = func_001272E0();
    s32 i;
    s32 j;

    for (i = 0; i < work->num - 1; i++) {
        if (func_00127480(&work->effect[i], 2)) {
            for (j = i; j < work->num; j++) {
                s32 isHit = 0;

                if (work->effect[i].side != work->effect[j].side) {
                    if (func_00127480(&work->effect[j], 2)) {
                        s32 result;

                        if (work->effect[i].hit.shape == 0 && work->effect[j].hit.shape == 0) {
                            if (EffectHit_SphereVsSphere(&work->effect[i].hit, &work->effect[j].hit)) {
                                func_00210000(work->effect[i].pos, 0x34);
                                isHit = 1;
                            }
                        } else if (work->effect[i].hit.shape == 1 && work->effect[j].hit.shape == 1) {
                            if (EffectHit_BeamVsBeam(&work->effect[i].hit, &work->effect[j].hit)) {
                                func_00210000(work->effect[i].pos, 0x35);
                                isHit = 1;
                            }
                        } else if ((work->effect[i].hit.shape == 1 && work->effect[j].hit.shape == 0) ||
                                   (work->effect[j].hit.shape == 0 && work->effect[i].hit.shape == 1)) {
                            if (work->effect[i].hit.shape == 1) {
                                if (EffectHit_BeamVsSphere(&work->effect[i].hit, &work->effect[j].hit)) {
                                    func_00210000(work->effect[i].pos, 0x34);
                                    isHit = 1;
                                }
                            } else {
                                if (EffectHit_BeamVsSphere(&work->effect[j].hit, &work->effect[i].hit)) {
                                    isHit = 1;
                                    func_00210000(work->effect[i].pos, 0x34);
                                }
                            }
                        }
                        result = func_00127828(&work->effect[i], &work->effect[j]);
                        if (isHit) {
                            work->effect[i].hit.flags |= 4;
                            if (result & 1) {
                                func_00127320(i, 8, work->effect[i].hit.pos);
                            }
                            if (result & 2) {
                                func_00127320(j, 8, work->effect[j].hit.pos);
                            }
                            if (result & 4) {
                                if (func_0020B158()) {
                                    func_00127320(i, 8, work->effect[i].hit.pos);
                                    func_00127320(j, 8, work->effect[j].hit.pos);
                                } else if (BattleState_GetPhase() >= 4) {
                                    func_00127320(i, 8, work->effect[i].hit.pos);
                                    func_00127320(j, 8, work->effect[j].hit.pos);
                                } else {
                                    func_0020CD70(0);
                                    func_0020CD70(1);
                                    if (!func_001A7AA8()) {
                                        func_00127320(i, 0x100, work->effect[i].hit.pos);
                                        func_00127320(j, 0x100, work->effect[j].hit.pos);
                                        func_001A7840(work->effect[i].hit.pos, &work->effect[i], &work->effect[j]);
                                    }
                                }
                            }
                            if ((result & 3) && work->effect[i].type == 0 && work->effect[j].type == 0) {
                                func_002113C0(func_00211288(0), 0x10, 0x10000000, 1);
                                func_002113C0(func_00211288(1), 0x10, 0x10000000, 1);
                            }
                        }
                    }
                }
            }
        }
    }
}

/* Called for each polygon of the stage near the way of an effect. */
s32 EffectHit_StageCb(ColNode *node, EffectStageCtx *ctx) {
    ColTri tri;
    VuVec point = { 0.0f, 0.0f, 0.0f, 1.0f };
    f32 time;
    ColPoly *poly = func_0028D320(D_00387F28, node->poly);

    if (poly->flags & POLY_UNK8000000) {
        return 0;
    }
    func_0028D298(D_00387F28, poly, tri.vert[0], tri.vert[1], tri.vert[2]);
    sceVu0CopyVector(tri.normal, poly->normal);
    if (func_002927E8(&ctx->sweep, &tri, point, &time)) {
        if (time < ctx->time) {
            ctx->time = time;
            ctx->isFound = 1;
            sceVu0CopyVector(ctx->hit->pos, point);
            ctx->hit->tri = tri;
            if (ctx->time < 0.01f) {
                sceVu0CopyVector(ctx->hit->contact, point);
            } else {
                ctx->hit->contact[0] = point[0] - tri.normal[0] * ctx->sweep.path.radius;
                ctx->hit->contact[1] = point[1] - tri.normal[1] * ctx->sweep.path.radius;
                ctx->hit->contact[2] = point[2] - tri.normal[2] * ctx->sweep.path.radius;
                ctx->hit->contact[3] = 1.0f;
            }
            return 1;
        }
    }
    return 0;
}

s32 EffectHit_TestStage(EffectHit *hit, u8 isWeak, u8 isBig) {
    EffectStageCtx ctx;
    StageHit found;
    ColBox box;
    ColCapsule path;
    void *zone;

    if (hit->zone < 0) {
        return 0;
    }
    memset(&ctx, 0, sizeof(ctx));
    ctx.hit = hit;
    switch (hit->shape) {
    case 0:
        func_00295988(&path, hit->prev.sphere->pos, hit->cur.sphere->pos, hit->cur.sphere->radius);
        if (!isBig) {
            path.radius *= hit->scale;
        }
        func_00295A20(&ctx.sweep, &path);
        func_00294788(&box, &path);
        if (ctx.sweep.length > path.radius) {
            ctx.time = ctx.sweep.length + 0.001f;
        } else {
            ctx.time = path.radius + 0.001f;
        }
        break;
    case 1:
        func_00295988(&path, hit->prev.beam->to, hit->cur.beam->to, hit->cur.beam->radius);
        path.radius *= hit->scale;
        func_00295A20(&ctx.sweep, &path);
        func_00294788(&box, &path);
        ctx.time = ctx.sweep.length + 0.001f;
        break;
    case 2:
        break;
    }
    zone = func_00273248(hit->zone);
    func_0011CB00();
    if (isBig) {
        func_0011CB08();
    }
    if (func_0011CB18(&found, zone, &box, &ctx, (StageCb)EffectHit_StageCb)) {
        if (found.hasObject) {
            s32 object = func_0011CD00(found.objects);

            if (object >= 0) {
                if (func_00274630(object, isWeak == 1 ? 1 : 999999)) {
                    func_00274338(object, ctx.sweep.move);
                    return 0;
                }
            }
        }
        hit->flags |= 1;
        switch (hit->shape) {
        case 0:
            hit->stageDist = func_0029E000(hit->prev.sphere->pos, hit->pos);
            break;
        case 1:
            hit->stageDist = func_0029E000(hit->cur.beam->from, hit->pos);
            break;
        case 2:
            break;
        }
        return 1;
    }
    return 0;
}

void EffectHit_PlayStageSound(Effect *effect) {
    s32 id;

    switch (effect->type) {
    case 0:
        id = (rand() & 2) ? 0x1B : 0x11;
        if (effect->flags & 0x200) {
            id = (rand() & 2) ? 0xC : 0xD;
        } else if (effect->flags & 0x400) {
            id = 0x42;
        }
        func_00210000(effect->pos, id);
        break;
    case 1:
        func_00210000(effect->pos, (rand() & 2) ? 0x1B : 0x11);
        break;
    }
}

void EffectHit_StagePass(void) {
    EffectWork *work = func_001272E0();
    s32 i;

    for (i = 0; i < work->num; i++) {
        Effect *effect = &work->effect[i];

        if (func_00127480(effect, 0)) {
            s32 isBig = 0;

            if (effect->data != NULL) {
                EffectParam *param = effect->data->param;

                if (param->unk4 == 0) {
                    if (param->kind == 4) {
                        isBig = 1;
                    }
                } else {
                    isBig = param->kind == 7;
                }
            }
            if (EffectHit_TestStage(&effect->hit, effect->type == 0, isBig)) {
                if (func_001275A0(effect)) {
                    func_00127320(i, 4, effect->hit.contact);
                    func_001279F8(i, &effect->hit.tri);
                    EffectHit_PlayStageSound(effect);
                    if (effect->type == 1) {
                        func_0020D048(effect->pos, 100.0f, 1500.0f, 3.0f, 0.5f);
                        func_0020D240(effect->pos, 100.0f, 1000.0f, 1.0f, 0.3f);
                    }
                }
            }
        }
    }
}
