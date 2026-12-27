#include "common.h"
#include "pc_settings.h"
#include "battle/battle_work.h"
#include "battle/battle_view.h"
#include "battle/cam_anim.h"
#include "sys/file.h"

/* Plays recorded cameras: scenes, talks and attacks. It takes the whole screen while one runs. */

#define PI 3.1415926f
#define TWO_PI 6.2831853f

/* Another view of Chara. */
typedef struct {
    u8 unk0[0x748];
    CamAnim *anim[122]; /* 0x748 */
    CamAnim *unk930;
    CamAnim *unk934;
    CamAnim *unk938;
    u8 unk93C[0xC4];
    u8 unkA00[0x40]; /* a matrix */
    u8 unkA40[0x17B40];
} CamChara; /* 0x18580 */

typedef struct {
    CamChara *chara;
} CamCharaWork;

typedef struct {
    u8 unk0[0x40];
    f32 height;
} CamCharaSize;

#define CHARA_ROOT(chara) (((CamChara *)(chara))->unkA00)
#define CHARA_SIZE(chara) ((CamCharaSize *)(chara)->stageSize)

extern CamCharaWork *gCharaModels;
extern VuVec gVecZeroPoint; /* 0, 0, 0, 1 */

CamAnimWork *gCamAnim = NULL;

void sceVu0RotMatrixX(VuMtx out, VuMtx in, f32 angle);
s32 Side_IsBodyChanged(s32 side);
void Side_GetCenter(s32 side, f32 *pos);
void Cur_Set(VuMtx mtx);
f32 (*CharaModel_GetNode(Chara *chara, s32 node))[4];
CamAnim *StageFile_GetPart(s32 idx); /* one of the stage's recordings (guess) */

void CamAnim_InitCamera(Camera *camera) {
    VuVec size;

    camera->unk220 = 1.1666667f;
    size[0] = 2047.0f;
    size[1] = 2047.0f;
    size[2] = 0.1f;
    size[3] = 16777215.0f;
    Camera_SetProj(camera, size, WIDE_OR(577.33191f, 433.0f), 1.0f, camera->unk220, 2048.0f, 2048.0f, 1.0f,
                   10877000.0f, 0.3f, 65536.0f, 1.0f);
    camera->left = 0;
    camera->right = 511;
    camera->top = 0;
    camera->bottom = 447;
}

void CamAnim_FixOffsets(CamAnim *anim) {
    s32 i;
    CamTrack *track;

    if (anim->hasOffsets) {
        anim->track = (CamTrack *)((s32)anim->track + (s32)anim);
        anim->start = (CamValues *)((s32)anim->start + (s32)anim);
        if (anim->unk1C != NULL) {
            anim->unk1C = (void *)((s32)anim->unk1C + (s32)anim);
        }
        if (anim->version < 2) {
            anim->unk1C = NULL;
        }
        track = anim->track;
        for (i = 0; i < anim->trackNum; i++) {
            track->key = (CamKey *)((s32)track->key + (s32)anim);
            track++;
        }
        anim->hasOffsets = 0;
    }
}

void CamAnim_GetValues(CamValues *values, f32 time) {
    CamAnim *anim = gCamAnim->anim;
    CamTrack *track = anim->track;
    s32 i;

    *values = *anim->start;
    for (i = 0; i < anim->trackNum; i++, track++) {
        CamKey *key = track->key;
        CamKey *prev = NULL;
        CamKey *next = NULL;
        s32 j;

        for (j = 0; j < track->keyNum; j++, key++) {
            if (key->time == time) {
                values->keyTime = key->time;
                prev = key;
                break;
            }
            if (key->time < time) {
                prev = key;
            }
            if (key->time > time) {
                next = key;
                break;
            }
        }
        if (next != NULL && prev != NULL) {
            if (prev->flags & CAM_KEY_HOLD) {
                values->pos[track->channel] = prev->value;
            } else {
                values->pos[track->channel] =
                    (next->value - prev->value) * ((time - prev->time) / (next->time - prev->time)) + prev->value;
            }
        } else if (prev != NULL) {
            values->pos[track->channel] = prev->value;
        } else if (next != NULL) {
            values->pos[track->channel] = next->value;
        }
    }
}

CamAnimWork *CamAnim_GetWork(void) {
    return gCamAnim;
}

void CamAnim_Reset(void) {
    VuVec size = {2047.0f, 2047.0f, 0.1f, 16777215.0f};

    memset(gCamAnim->parent, 0, sizeof(CamAnimWork) - 0x250);
    Camera_SetProj(&gCamAnim->camera, size, WIDE_OR(577.33191f, 433.0f), 1.0f, WIDE_OR(1.5555522f, 1.1666667f), 2048.0f,
                   2048.0f, 1.0f, 10877000.0f, 0.3f, 65536.0f, 1.0f);
    gCamAnim->camera.left = 0;
    gCamAnim->camera.right = 511;
    gCamAnim->camera.top = 0;
    gCamAnim->camera.bottom = 447;
    sceVu0UnitMatrix(gCamAnim->parent);
    sceVu0CopyVector(gCamAnim->pos, gVecZeroPoint);
    sceVu0CopyVector(gCamAnim->angle, gVecZeroPoint);
}

void CamAnim_Init(void) {
    gCamAnim = Mem_Alloc(sizeof(CamAnimWork));
    memset(gCamAnim, 0, sizeof(CamAnimWork));
    CamAnim_InitCamera(&gCamAnim->camera);
    CamAnim_Reset();
    Camera_SetView(&gCamAnim->camera, gVecZeroPoint, gVecZeroPoint);
    Camera_Use(&gCamAnim->camera, gVecZeroPoint);
}

void CamAnim_Term(void) {
    Mem_Free(gCamAnim);
    gCamAnim = NULL;
}

void CamAnim_Set(CamAnim *anim) {
#ifdef BT2_PC
    PC_SETTINGS->shot++;
#endif
    gCamAnim->anim = anim;
    CamAnim_FixOffsets(gCamAnim->anim);
    gCamAnim->unk2E8 = 0;
    gCamAnim->unk2EC = 0;
    gCamAnim->chara = NULL;
    gCamAnim->charaRoot = NULL;
    sceVu0UnitMatrix(gCamAnim->parent);
}

#ifdef BT2_PC
/* How far the camera goes between two moments of a recording; a turn of 0.1 counts as much as 1 of the way. */
static f32 CamAnim_GetWay(CamValues *a, CamValues *b) {
    f32 way = 0.0f;
    s32 i;

    for (i = 0; i < 3; i++) {
        f32 turn = b->angle[i] - a->angle[i];

        /* No loop: it would not end with a value too large to change. */
        turn -= TWO_PI * __builtin_floorf(turn / TWO_PI + 0.5f);
        way += __builtin_fabsf(b->pos[i] - a->pos[i]) + 10.0f * __builtin_fabsf(turn);
    }
    return way;
}

/*
 * A recording holds several shots, one after the other. Between two pictures it goes to the next one when the way is far
 * longer than just before and just after, where it has something there. The pictures in between must not show a camera halfway from one to the other.
 */
static void CamAnim_FindCut(f32 from, f32 to) {
    CamValues values[4];
    f32 step = to - from;
    f32 way;

    if (step <= 0.0f) {
        return;
    }
    CamAnim_GetValues(&values[1], from);
    CamAnim_GetValues(&values[2], to);
    way = CamAnim_GetWay(&values[1], &values[2]);
    if (!(way > 1.0f)) {
        return;
    }
    if (from - step >= 0.0f) {
        CamAnim_GetValues(&values[0], from - step);
        if (way <= 4.0f * CamAnim_GetWay(&values[0], &values[1])) {
            return;
        }
    }
    if (to + step <= CamAnim_GetEnd()) {
        CamAnim_GetValues(&values[3], to + step);
        if (way <= 4.0f * CamAnim_GetWay(&values[2], &values[3])) {
            return;
        }
    }
    PC_SETTINGS->shot++;
}
#endif

/* Returns 1 if nothing is played. */
s32 CamAnim_Update(void) {
    if (gCamAnim->isFixed) {
        VuVec shakePos = {0.0f, 0.0f, 0.0f, 1.0f};
        VuVec shakeAngle = {0.0f, 0.0f, 0.0f, 1.0f};
        VuVec pos = {0.0f, 0.0f, 0.0f, 1.0f};
        VuVec angle = {0.0f, 0.0f, 0.0f, 1.0f};

        sceVu0CopyVector(pos, gCamAnim->pos);
        sceVu0CopyVector(angle, gCamAnim->angle);
        CamShake_GetOffset(&gCamAnim->shake, shakePos, shakeAngle);
        pos[0] += shakePos[0];
        pos[1] += shakePos[1];
        pos[2] += shakePos[2];
        angle[0] += shakeAngle[0];
        angle[1] += shakeAngle[1];
        angle[2] += shakeAngle[2];
        CamShake_Step(&gCamAnim->shake);
        Camera_SetView(&gCamAnim->camera, pos, angle);
#ifdef BT2_PC
        Camera_FollowShape(&gCamAnim->camera, WIDE_OR(1.5555522f, 1.1666667f));
#endif
        Camera_Use(&gCamAnim->camera, pos);
        return 0;
    } else {
        VuMtx inverse;
        VuMtx turn;
        VuPoint angle;
        CamValues *values;
        Chara *chara;
        s32 i;

        if (gCamAnim->anim == NULL) {
            return 1;
        }
        if ((gCamAnim->flags & CAM_ANIM_AUTO) && !(gBattle->flags & BATTLE_FLAG_100)) {
            f32 time = CamAnim_GetTime() + 2.0f;

            if (CamAnim_GetEnd() < time) {
                if (gCamAnim->flags & CAM_ANIM_ONCE) {
                    CamAnim_Stop();
                }
                CamAnim_SetTime(CamAnim_GetEnd());
            } else {
                CamAnim_SetTime(time);
            }
        }
        if (gCamAnim->chara != NULL) {
            CamAnim_SetParent(CharaModel_GetNode(gCamAnim->chara, 0));
        } else if (gCamAnim->charaRoot != NULL) {
            CamAnim_SetParent((f32(*)[4])CHARA_ROOT(gCamAnim->charaRoot));
        }
        values = &gCamAnim->values;
        CamAnim_GetValues(values, gCamAnim->time);
#ifdef BT2_PC
        {
            static CamAnim *last;
            static f32 lastTime;
            static f32 lastPlace[3];
            static f32 lastWay;
            static s32 isFirst;
            f32 way = 0.0f;

            /* The camera goes with a fighter. The game may put it elsewhere a picture after the recording has begun. */
            for (i = 0; i < 3; i++) {
                way += __builtin_fabsf(gCamAnim->parent[3][i] - lastPlace[i]);
                lastPlace[i] = gCamAnim->parent[3][i];
            }
            if (last != gCamAnim->anim || gCamAnim->time < lastTime) {
                way = 0.0f;
                isFirst = 1;
            } else {
                CamAnim_FindCut(lastTime, gCamAnim->time);
                if (way > (isFirst ? 1.0f : 10.0f) && way > 4.0f * lastWay) {
                    PC_SETTINGS->shot++;
                }
                isFirst = 0;
            }
            last = gCamAnim->anim;
            lastTime = gCamAnim->time;
            lastWay = way;
        }
#endif
        {
            VuPoint start;

            start.f[0] = values->angle[0];
            start.f[1] = values->angle[1];
            start.f[2] = values->angle[2];
            start.f[3] = 0.0f;
            angle = start;
        }
        {
            VuVec shakePos = {0.0f, 0.0f, 0.0f, 1.0f};
            VuVec shakeAngle;

            CamShake_GetOffset(&gCamAnim->shake, shakePos, shakeAngle);
            angle.f[0] += shakeAngle[0];
            angle.f[1] += shakeAngle[1];
            angle.f[2] += shakeAngle[2];
            CamShake_Step(&gCamAnim->shake);
            for (i = 0; i < 3; i++) {
                if (angle.f[i] > PI) {
                    angle.f[i] -= TWO_PI;
                }
                if (angle.f[i] < -PI) {
                    angle.f[i] += TWO_PI;
                }
            }
            sceVu0UnitMatrix(gCamAnim->camera.view);
            sceVu0UnitMatrix(turn);
            sceVu0RotMatrixX(turn, turn, angle.f[0]);
            sceVu0MulMatrix(gCamAnim->camera.view, turn, gCamAnim->camera.view);
            sceVu0UnitMatrix(turn);
            sceVu0RotMatrixY(turn, turn, angle.f[1]);
            sceVu0MulMatrix(gCamAnim->camera.view, turn, gCamAnim->camera.view);
            sceVu0UnitMatrix(turn);
            sceVu0RotMatrixZ(turn, turn, angle.f[2]);
            sceVu0MulMatrix(gCamAnim->camera.view, turn, gCamAnim->camera.view);
            if (gCamAnim->chara != NULL) {
                chara = gCamAnim->chara;
            } else {
                chara = gCamAnim->charaRoot;
            }
            if (chara != NULL && Side_IsBodyChanged(chara->idx) && gCamAnim->isScaled) {
                f32 scale = CHARA_SIZE(chara)->height / 1.1f;

                gCamAnim->camera.view[3][0] = values->pos[0] + shakePos[0];
                gCamAnim->camera.view[3][1] = values->pos[1] * scale + shakePos[1];
                gCamAnim->camera.view[3][2] = values->pos[2] + shakePos[2];
            } else {
                gCamAnim->camera.view[3][0] = values->pos[0] + shakePos[0];
                gCamAnim->camera.view[3][1] = values->pos[1] + shakePos[1];
                gCamAnim->camera.view[3][2] = values->pos[2] + shakePos[2];
            }
        }
        sceVu0MulMatrix(gCamAnim->camera.view, gCamAnim->parent, gCamAnim->camera.view);
        sceVu0InversMatrix(gCamAnim->camera.view, gCamAnim->camera.view);
        Cur_Set(gCamAnim->camera.view);
        sceVu0InversMatrix(inverse, gCamAnim->camera.view);
        if ((gCamAnim->chara != NULL || gCamAnim->charaRoot != NULL) && !(gBattle->flags & 0x2000) &&
            (gBattle->flags & 3)) {
            VuVec from;
            VuVec to;
            VuVec hit;
            f32 time;

            sceVu0CopyVector(from, inverse[3]);
            if (gCamAnim->chara != NULL) {
                Side_GetCenter(gCamAnim->chara->idx, to);
            } else {
                Side_GetCenter(gCamAnim->charaRoot->idx, to);
            }
            if (Camera_TraceStage(hit, from, to, &time, NULL)) {
                gBattleView->view[0].unk2C4 = 1.0f;
                gBattleView->view[1].unk2C4 = 1.0f;
                sceVu0CopyVector(inverse[3], hit);
                sceVu0InversMatrix(gCamAnim->camera.view, inverse);
                Cur_Set(gCamAnim->camera.view);
            } else {
                gBattleView->view[0].unk2C4 = 1.0f;
                gBattleView->view[1].unk2C4 = 1.0f;
            }
        }
#ifdef BT2_PC
        Camera_FollowShape(&gCamAnim->camera, WIDE_OR(1.5555522f, 1.1666667f));
#endif
        Camera_Use(&gCamAnim->camera, inverse[3]);
    }
    return 0;
}

void CamAnim_SetParent(VuMtx mtx) {
    if (gCamAnim->anim != NULL) {
        sceVu0CopyMatrix(gCamAnim->parent, mtx);
    }
}

f32 CamAnim_GetEnd(void) {
    f32 end = 0.0f;

    if (gCamAnim->anim != NULL) {
        end = gCamAnim->anim->end;
    }
    return end;
}

f32 CamAnim_GetTime(void) {
    f32 time = 0.0f;

    if (gCamAnim->anim != NULL) {
        time = gCamAnim->time;
    }
    return time;
}

void CamAnim_SetTime(f32 time) {
    if (gCamAnim->anim != NULL) {
        if (!(gCamAnim->time <= time)) {
            gCamAnim->oldTime = time;
        } else {
            gCamAnim->oldTime = gCamAnim->time;
        }
        gCamAnim->time = time;
    }
}

/* Whether it has the screen; clears the work when it was told to end. */
s32 CamAnim_CheckOn(void) {
    s32 isOn;
    s32 isOff;

    if (!gCamAnim->isFixed) {
        if (gCamAnim->anim != NULL) {
            isOff = gCamAnim->flags;
            isOn = isOff & CAM_ANIM_ON;
            isOff &= CAM_ANIM_OFF;
            if (isOff) {
                CamAnim_Reset();
            }
            if (isOff || !isOn) {
                return 0;
            }
            return 1;
        } else {
            return 0;
        }
    }
    return 1;
}

s32 CamAnim_IsSet(void) {
    if (gCamAnim->anim != NULL) {
        return 1;
    }
    return gCamAnim->isFixed != 0;
}

void CamAnim_Show(void) {
    if (gCamAnim->anim != NULL) {
        gCamAnim->isFixed = 0;
        gCamAnim->flags = CAM_ANIM_ON;
    }
}

void CamAnim_Play(void) {
    if (gCamAnim->anim != NULL) {
        gCamAnim->isFixed = 0;
        gCamAnim->flags = CAM_ANIM_ON | CAM_ANIM_AUTO;
    }
}

void CamAnim_PlayOnce(void) {
    if (gCamAnim->anim != NULL) {
        gCamAnim->isFixed = 0;
        gCamAnim->flags = CAM_ANIM_ON | CAM_ANIM_AUTO | CAM_ANIM_ONCE;
    }
}

void CamAnim_Stop(void) {
    if (gCamAnim->anim != NULL) {
        gCamAnim->flags |= CAM_ANIM_OFF;
    }
}

void CamAnim_Follow(Chara *chara) {
    if (gCamAnim->anim != NULL) {
        gCamAnim->chara = chara;
        gCamAnim->charaRoot = NULL;
    }
}

void CamAnim_FollowRoot(Chara *chara) {
    if (gCamAnim->anim != NULL) {
        gCamAnim->charaRoot = chara;
        gCamAnim->chara = NULL;
    }
}

void CamAnim_Shake(f32 time) {
    if (gCamAnim->anim != NULL) {
        CamShake_Add(&gCamAnim->shake, 1.0f, time);
    }
}

void CamAnim_SetFixed(f32 *pos, f32 *angle) {
    if (gCamAnim->anim != NULL) {
        gCamAnim->flags |= CAM_ANIM_OFF;
    }
    gCamAnim->isFixed = 1;
    sceVu0CopyVector(gCamAnim->pos, pos);
    sceVu0CopyVector(gCamAnim->angle, angle);
    gCamAnim->pos[3] = 1.0f;
    gCamAnim->angle[3] = 1.0f;
}

void CamAnim_GetFixed(f32 *pos, f32 *angle) {
    sceVu0CopyVector(pos, gCamAnim->pos);
    sceVu0CopyVector(angle, gCamAnim->angle);
}

void CamAnim_SetScaled(u8 isOn) {
    gCamAnim->isScaled = isOn;
}

void CamAnim_ClearFixed(void) {
    gCamAnim->isFixed = 0;
}

void CamAnim_PlayChara(s32 side, s32 idx) {
    CamChara *chara = &gCharaModels->chara[side];

    if (chara->anim[idx] != NULL) {
        CamAnim_Set(chara->anim[idx]);
        CamAnim_Follow((Chara *)chara);
        CamAnim_SetTime(0.0f);
        CamAnim_Play();
    }
}

void CamAnim_PlayFusionHere(s32 side) {
    CamChara *chara = &gCharaModels->chara[side];

    if (chara->unk930 != NULL) {
        CamAnim_Set(chara->unk930);
        CamAnim_FollowRoot((Chara *)chara);
        CamAnim_SetTime(0.0f);
        CamAnim_Play();
    }
}

void CamAnim_PlayFusionThere(s32 side) {
    CamChara *chara = &gCharaModels->chara[side];

    if (chara->unk934 != NULL) {
        CamAnim_Set(chara->unk934);
        CamAnim_FollowRoot((Chara *)chara);
        CamAnim_SetTime(0.0f);
        CamAnim_Play();
    }
}

void CamAnim_PlayFusionEnd(s32 side) {
    CamChara *chara = &gCharaModels->chara[side];

    if (chara->unk938 != NULL) {
        CamAnim_Set(chara->unk938);
        CamAnim_Follow((Chara *)chara);
        CamAnim_SetTime(0.0f);
        CamAnim_Play();
    }
}

s32 CamAnim_PlayStage(s32 idx) {
    CamAnim *anim = StageFile_GetPart(idx);

    if (anim != NULL) {
        CamAnim_Set(anim);
        CamAnim_SetTime(0.0f);
        CamAnim_PlayOnce();
        return 1;
    }
    return 0;
}
