/* Hit tests: fighters against each other; blasts and beams against fighters, each other and the stage. */
#include "common.h"
#include "battle/battle_state.h"
#include "battle/battle_work.h"
#include "battle/chara.h"
#include "battle/effect.h"
#include "battle/stg_col.h"
#include "gfx/collision.h"
#include "sys/lib.h"

#define PART_LAST 1
#define HIT_FAR 3.4028233e38f /* the distance to what was not hit */
#define POLY_UNK8000000 0x8000000

/* For EffectHit_StageCb. */
typedef struct {
    ColSweep sweep;
    EffectHit *hit;
    f32 time; /* of the nearest one */
    u8 isFound;
} EffectStageCtx; /* 0x90 */

s32 CharaBurst_StartGuard(f32 *pos, s32 side, s32 colorIdx, f32 scale, f32 *to, f32 *from);
f32 Struggle_Start(f32 *pos, Effect *a, Effect *b);
s32 Struggle_IsOn(void);
s32 FighterHit_EvadeEffect(s32 side, Effect *effect);
s32 FighterHit_DeflectEffect(s32 side, Effect *effect);
s32 FighterHit_ReflectEffect(s32 side, Effect *effect);
s32 FighterHit_AbsorbEffect(s32 side, Effect *effect);
s32 FighterHit_GuardEffect(s32 side, Effect *effect);
s32 FighterHit_TakeEffect(s32 side, Effect *effect);
s32 Side_IsStageBetween(void);
void Side_StartBeamStruggle(s32 side);
void Side_ShakeViewNear(f32 *pos, f32 near, f32 far, f32 arg3, f32 arg4);
void Side_ShakePadNear(f32 *pos, f32 near, f32 far, f32 arg3, f32 arg4);
void Sound_PlayAt(f32 *pos, s32 id);
void *Fighter_Get(s32 side);
void Fighter_SetBit(void *fighter, s32 arg1, s32 arg2, s32 arg3);
void PoseBody_Place(Chara *chara, s32 arg1);
f32 (*CharaModel_GetHitNode(Chara *chara, s32 part))[4];
s32 rand(void);

extern CharaWork *gCharaModels;
extern void *gStgColMesh; /* mesh that is searched */

s32 BodyHit_Test(Chara *chara, CharaBody *body) {
    CharaPart *part;
    VuVec normal;
    VuVec point;
    f32 depth;
    s32 i;

    for (i = 0; i < chara->attackSphereNum; i++) {
        part = body->part;
        do {
            if (ColSphere_VsObb(&chara->attackSphere[i], &part->obb, normal, point, &depth)) {
                return 1;
            }
        } while (!(part++->flags & PART_LAST));
    }
    for (i = 0; i < chara->attackObbNum; i++) {
        part = body->part;
        do {
            if (ColObb_VsObb(&chara->attackObb[i], &part->obb)) {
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

    for (i = 0; i < gCharaModels->num; i++) {
        Chara *chara = &gCharaModels->chara[i];
        CharaContact *contact = &chara->contact;

        chara->attackSphereNum = 0;
        chara->attackObbNum = 0;
        contact->flags &= 0xFFFFFF;
        PoseBody_Place(chara, 1);
        if (chara->attack.unk1D >= 0) {
            CharaAttack *attack = &chara->attack;

            ColBox_Clear(&chara->attackBox);
            for (j = 0; j < 19; j++) {
                if ((1 << j) & attack->nodes) {
                    f32 (*mtx)[4] = CharaModel_GetHitNode(chara, j);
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
                        ColSphere_Set(&chara->attackSphere[chara->attackSphereNum], center, attack->size[0]);
                        ColBox_FromSphere(&box, &chara->attackSphere[chara->attackSphereNum]);
                        chara->attackSphereNum++;
                        ColBox_AddPoint(&chara->attackBox, box.min);
                        ColBox_AddPoint(&chara->attackBox, box.max);
                    } else {
                        offset[0] = attack->offset[0];
                        offset[1] = attack->offset[1];
                        offset[2] = attack->offset[2];
                        offset[3] = 1.0f;
                        sceVu0ApplyMatrix(center, mtx, offset);
                        sceVu0CopyMatrix(place, mtx);
                        sceVu0CopyVector(place[3], center);
                        ColObb_Set(&chara->attackObb[chara->attackObbNum], center, attack->size[0], attack->size[1], attack->size[2]);
                        ColObb_Place(&chara->attackObb[chara->attackObbNum], place);
                        ColBox_FromObb(&box, &chara->attackObb[chara->attackObbNum]);
                        chara->attackObbNum++;
                        ColBox_AddPoint(&chara->attackBox, box.min);
                        ColBox_AddPoint(&chara->attackBox, box.max);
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
    for (i = 0; i < gCharaModels->num; i++) {
        Chara *chara = &gCharaModels->chara[i];

        CharaContact *contact = &chara->contact;

        if (chara->attack.unk1D >= 0) {
            for (j = 0; j < gCharaModels->num; j++) {
                if (j != i) {
                    Chara *other = &gCharaModels->chara[j];
                    CharaContact *otherContact = &other->contact;
                    CharaBody *body = &other->body;

                    if (ColBox_VsBox(&chara->attackBox, &body->box) && BodyHit_Test(chara, body)) {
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

    ColCapsule_Set(&path, prev->pos, cur->pos, cur->radius);
    ColBox_FromCapsule(&hit->box, &path);
    sceVu0SubVector(hit->move, cur->pos, prev->pos);
    sceVu0Normalize(hit->dir, hit->move);
    hit->zone = StageZone_FindNear(hit->zone, cur->pos);
    return 1;
}

s32 EffectHit_PrepareBeam(EffectHit *hit) {
    ColCapsule *beam = hit->cur.beam;

    ColBox_FromCapsule(&hit->box, beam);
    sceVu0SubVector(hit->move, beam->to, beam->from);
    sceVu0Normalize(hit->dir, hit->move);
    hit->zone = StageZone_FindNear(hit->zone, beam->to);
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
    EffectWork *work = EftHit_GetList();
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

    if (!ColBox_VsBox(&hit->box, &body->moveBox)) {
        return 0;
    }
    part = body->part;
    for (;; part++) {
        if (ColSphere_VsMovingSphere(sphere, &part->sphere, hit->move, gVecZeroPoint, &time)) {
            if (time <= 0.000001f || time >= 1.0f) {
                if (ColSphere_VsSphere(sphere, &part->sphere)) {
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
        hit->dist = Vec_GetDistance(sphere->pos, hit->pos);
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

    if (!ColBox_VsBox(&hit->box, &body->moveBox)) {
        return 0;
    }
    ColSphere_Set(&start, beam->from, beam->radius);
    part = body->part;
    for (;; part++) {
        if (ColSphere_VsMovingSphere(&start, &part->sphere, hit->move, gVecZeroPoint, &time)) {
            if (time <= 0.000001f || time >= 1.0f) {
                if (ColSphere_VsSphere(&start, &part->sphere)) {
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
        hit->dist = Vec_GetDistance(beam->from, hit->pos);
        return 1;
    }
    return 0;
}

s32 EffectHit_NoneVsChara(Chara *chara, EffectHit *hit) {
    return 0;
}

void EffectHit_HitChara(Effect *effect, s32 side, s32 idx) {
    if (FighterHit_GuardEffect(side, effect)) {
        if (EftHit_RearmImpact(effect)) {
            EftHit_SetTaskFlag(idx, 2, effect->hit.contact);
        }
    } else if (FighterHit_TakeEffect(side, effect)) {
        if (EftHit_RearmImpact(effect)) {
            EftHit_SetTaskFlag(idx, 1, effect->hit.contact);
        }
    }
}

/* For an effect that hits several times. */
void EffectHit_HitCharaMulti(Effect *effect, s32 side, s32 idx) {
    s32 interval;
    s32 max;
    s32 count;
    s32 num;

    EftHit_IncCountA(effect);
    interval = EftHit_GetDefUnk37(effect);
    max = EftHit_GetMaxHits(effect);
    count = EftHit_GetCountA(effect);
    num = EftHit_GetHitCount(effect);
    if (max < num) {
        EftHit_SetTaskFlag(idx, 1, effect->hit.contact);
        return;
    }
    if (num > 0 && count < interval) {
        if (!EftHit_HasDefFlag20(effect)) {
            EftHit_SetTaskFlag(idx, 0x8000, effect->hit.contact);
        }
    } else if (FighterHit_GuardEffect(side, effect)) {
        EftHit_IncHitCount(effect);
        EftHit_SetCountA(effect, 0);
        if (!EftHit_HasDefFlag20(effect)) {
            EftHit_SetTaskFlag(idx, 0x8000, effect->hit.contact);
        }
        if (EftHit_RearmImpact(effect)) {
            EftHit_SetTaskFlag(idx, 2, effect->hit.contact);
        }
    } else if (FighterHit_TakeEffect(side, effect)) {
        EftHit_IncHitCount(effect);
        EftHit_SetCountA(effect, 0);
        if (!EftHit_HasDefFlag20(effect)) {
            EftHit_SetTaskFlag(idx, 0x8000, effect->hit.contact);
        }
        if (EftHit_RearmImpact(effect)) {
            EftHit_SetTaskFlag(idx, 1, effect->hit.contact);
        }
    }
}

void EffectHit_CharaPass(void) {
    s32 (*test[])(Chara *, EffectHit *) = {
        EffectHit_SphereVsChara, EffectHit_BeamVsChara, EffectHit_NoneVsChara, EffectHit_NoneVsChara,
        EffectHit_NoneVsChara,   EffectHit_NoneVsChara, EffectHit_NoneVsChara,
    };
    EffectWork *work = EftHit_GetList();
    s32 i;

    for (i = 0; i < work->num; i++) {
        Effect *effect = &work->effect[i];
        f32 *contact = work->effect[i].hit.contact;

        if (EftHit_CanHit(&work->effect[i], 1)) {
            s32 side = effect->side ^ 1;

            if (test[effect->hit.shape](&gCharaModels->chara[side], &work->effect[i].hit)) {
                s32 isNear = !(work->effect[i].hit.flags & 1) || effect->hit.dist < effect->hit.stageDist;

                if (isNear) {
                    work->effect[i].hit.flags |= 2;
                    if (FighterHit_EvadeEffect(side, effect)) {
                        continue;
                    }
                    if (FighterHit_DeflectEffect(side, effect)) {
                        EftHit_SetTaskFlag(i, 0x40, work->effect[i].hit.contact);
                        CharaBurst_StartGuard(work->effect[i].hit.contact, side, effect->unk4, 1.0f, effect->pos, effect->prevPos);
                    } else if (FighterHit_ReflectEffect(side, effect)) {
                        EftHit_SetTaskFlag(i, 0x80, contact);
                        CharaBurst_StartGuard(contact, side, effect->unk4, 1.0f, effect->pos, effect->prevPos);
                    } else if (FighterHit_AbsorbEffect(side, effect)) {
                        EftHit_SetTaskFlag(i, 0x20, contact);
                    } else if (EftHit_IsMultiHit(effect)) {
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

    if (!ColBox_VsBox(&a->box, &b->box)) {
        return 0;
    }
    if (ColSphere_VsMovingSphere(sphereA, sphereB, a->move, b->move, &time)) {
        if (time <= 0.000001f || time >= 1.0f) {
            if (ColSphere_PushApart(sphereA, sphereB, a->pos, b->pos, normal)) {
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

    ColSphere_Set(&startA, beamA->from, beamA->radius);
    ColSphere_Set(&startB, beamB->from, beamB->radius);
    if (!ColBox_VsBox(&a->box, &b->box)) {
        return 0;
    }
    if (ColSphere_VsMovingSphere(&startA, &startB, a->move, b->move, &time)) {
        if (time <= 0.000001f || time >= 1.0f) {
            if (ColSphere_PushApart(&startA, &startB, a->pos, b->pos, normal)) {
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

    ColSphere_Set(&start, beam->from, beam->radius);
    if (!ColBox_VsBox(&a->box, &b->box)) {
        return 0;
    }
    if (ColSphere_VsMovingSphere(&start, sphere, a->move, b->move, &time)) {
        if (time <= 0.000001f || time >= 1.0f) {
            if (ColSphere_PushApart(&start, sphere, a->pos, b->pos, normal)) {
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
    EffectWork *work = EftHit_GetList();
    s32 i;
    s32 j;

    for (i = 0; i < work->num - 1; i++) {
        if (EftHit_CanHit(&work->effect[i], 2)) {
            for (j = i; j < work->num; j++) {
                s32 isHit = 0;

                if (work->effect[i].side != work->effect[j].side) {
                    if (EftHit_CanHit(&work->effect[j], 2)) {
                        s32 result;

                        if (work->effect[i].hit.shape == 0 && work->effect[j].hit.shape == 0) {
                            if (EffectHit_SphereVsSphere(&work->effect[i].hit, &work->effect[j].hit)) {
                                Sound_PlayAt(work->effect[i].pos, 0x34);
                                isHit = 1;
                            }
                        } else if (work->effect[i].hit.shape == 1 && work->effect[j].hit.shape == 1) {
                            if (EffectHit_BeamVsBeam(&work->effect[i].hit, &work->effect[j].hit)) {
                                Sound_PlayAt(work->effect[i].pos, 0x35);
                                isHit = 1;
                            }
                        } else if ((work->effect[i].hit.shape == 1 && work->effect[j].hit.shape == 0) ||
                                   (work->effect[j].hit.shape == 0 && work->effect[i].hit.shape == 1)) {
                            if (work->effect[i].hit.shape == 1) {
                                if (EffectHit_BeamVsSphere(&work->effect[i].hit, &work->effect[j].hit)) {
                                    Sound_PlayAt(work->effect[i].pos, 0x34);
                                    isHit = 1;
                                }
                            } else {
                                if (EffectHit_BeamVsSphere(&work->effect[j].hit, &work->effect[i].hit)) {
                                    isHit = 1;
                                    Sound_PlayAt(work->effect[i].pos, 0x34);
                                }
                            }
                        }
                        result = EftHit_Clash(&work->effect[i], &work->effect[j]);
                        if (isHit) {
                            work->effect[i].hit.flags |= 4;
                            if (result & 1) {
                                EftHit_SetTaskFlag(i, 8, work->effect[i].hit.pos);
                            }
                            if (result & 2) {
                                EftHit_SetTaskFlag(j, 8, work->effect[j].hit.pos);
                            }
                            if (result & 4) {
                                if (Side_IsStageBetween()) {
                                    EftHit_SetTaskFlag(i, 8, work->effect[i].hit.pos);
                                    EftHit_SetTaskFlag(j, 8, work->effect[j].hit.pos);
                                } else if (BattleState_GetPhase() >= 4) {
                                    EftHit_SetTaskFlag(i, 8, work->effect[i].hit.pos);
                                    EftHit_SetTaskFlag(j, 8, work->effect[j].hit.pos);
                                } else {
                                    Side_StartBeamStruggle(0);
                                    Side_StartBeamStruggle(1);
                                    if (!Struggle_IsOn()) {
                                        EftHit_SetTaskFlag(i, 0x100, work->effect[i].hit.pos);
                                        EftHit_SetTaskFlag(j, 0x100, work->effect[j].hit.pos);
                                        Struggle_Start(work->effect[i].hit.pos, &work->effect[i], &work->effect[j]);
                                    }
                                }
                            }
                            if ((result & 3) && work->effect[i].type == 0 && work->effect[j].type == 0) {
                                Fighter_SetBit(Fighter_Get(0), 0x10, 0x10000000, 1);
                                Fighter_SetBit(Fighter_Get(1), 0x10, 0x10000000, 1);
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
    ColPoly *poly = ColMesh_GetPoly(gStgColMesh, node->poly);

    if (poly->flags & POLY_UNK8000000) {
        return 0;
    }
    ColMesh_GetVerts(gStgColMesh, poly, tri.vert[0], tri.vert[1], tri.vert[2]);
    sceVu0CopyVector(tri.normal, poly->normal);
    if (ColSweep_VsTri(&ctx->sweep, &tri, point, &time)) {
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
    StgColResult found;
    ColBox box;
    ColCapsule path;
    StgZone *zone;

    if (hit->zone < 0) {
        return 0;
    }
    memset(&ctx, 0, sizeof(ctx));
    ctx.hit = hit;
    switch (hit->shape) {
    case 0:
        ColCapsule_Set(&path, hit->prev.sphere->pos, hit->cur.sphere->pos, hit->cur.sphere->radius);
        if (!isBig) {
            path.radius *= hit->scale;
        }
        ColSweep_Set(&ctx.sweep, &path);
        ColBox_FromCapsule(&box, &path);
        if (ctx.sweep.length > path.radius) {
            ctx.time = ctx.sweep.length + 0.001f;
        } else {
            ctx.time = path.radius + 0.001f;
        }
        break;
    case 1:
        ColCapsule_Set(&path, hit->prev.beam->to, hit->cur.beam->to, hit->cur.beam->radius);
        path.radius *= hit->scale;
        ColSweep_Set(&ctx.sweep, &path);
        ColBox_FromCapsule(&box, &path);
        ctx.time = ctx.sweep.length + 0.001f;
        break;
    case 2:
        break;
    }
    zone = StageZone_Get(hit->zone);
    StgCol_SetModeAll();
    if (isBig) {
        StgCol_SetModeObjects();
    }
    if (StgCol_QueryZone(&found, zone, &box, &ctx, (ColFunc)EffectHit_StageCb)) {
        if (found.isWholeObjHit) {
            s32 object = StgCol_FirstBit(found.objMask);

            if (object >= 0) {
                if (StageObj_Hit(object, isWeak == 1 ? 1 : 999999)) {
                    StageObj_Break(object, ctx.sweep.move);
                    return 0;
                }
            }
        }
        hit->flags |= 1;
        switch (hit->shape) {
        case 0:
            hit->stageDist = Vec_GetDistance(hit->prev.sphere->pos, hit->pos);
            break;
        case 1:
            hit->stageDist = Vec_GetDistance(hit->cur.beam->from, hit->pos);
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
        Sound_PlayAt(effect->pos, id);
        break;
    case 1:
        Sound_PlayAt(effect->pos, (rand() & 2) ? 0x1B : 0x11);
        break;
    }
}

void EffectHit_StagePass(void) {
    EffectWork *work = EftHit_GetList();
    s32 i;

    for (i = 0; i < work->num; i++) {
        Effect *effect = &work->effect[i];

        if (EftHit_CanHit(effect, 0)) {
            s32 isBig = 0;

            if (effect->data != NULL) {
                EffectParam *param = effect->data->param;

                if (param->class == 0) {
                    if (param->kind == 4) {
                        isBig = 1;
                    }
                } else {
                    isBig = param->kind == 7;
                }
            }
            if (EffectHit_TestStage(&effect->hit, effect->type == 0, isBig)) {
                if (EftHit_IsStoppedByHit(effect)) {
                    EftHit_SetTaskFlag(i, 4, effect->hit.contact);
                    EftHit_NotifyBlastTask(i, &effect->hit.tri);
                    EffectHit_PlayStageSound(effect);
                    if (effect->type == 1) {
                        Side_ShakeViewNear(effect->pos, 100.0f, 1500.0f, 3.0f, 0.5f);
                        Side_ShakePadNear(effect->pos, 100.0f, 1000.0f, 1.0f, 0.3f);
                    }
                }
            }
        }
    }
}
