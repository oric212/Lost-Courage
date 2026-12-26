#include "common.h"
#include "game/save_data.h"
#include "gfx/camera.h"
#include "gfx/stage.h"

/* The sound of the stage's surroundings, played in place of music (adx.c). */

#define VOLUME_OFF -960
#define COAST_POINT_NUM 8

typedef struct {
    s32 unk0[3];
    s32 timer; /* until the next cry */
    s32 unk10[3];
    void (*update)(void);
} StageSound; /* 0x20 */

void Sound_Play(s32 kind, s32 id, s32 volume, s32 pan, s32 pitch);
f32 Side_GetWaitRate(void);
void Map_Play(s32 id);
void Map_Stop(void);
void Map_SetVolume(s32 volume);
s32 rand(void);

extern StageSound gStageSound;
#define SOUND (&gStageSound)

/* 1 up to min, 0 from max on. */
f32 StageSound_GetFade(f32 value, f32 min, f32 max) {
    f32 ret = 0.0f;

    if (value > max) {
        return ret;
    }
    if (value > min) {
        ret = 1.0f - (value - min) / (max - min);
    } else {
        ret = 1.0f;
    }
    return ret;
}

void StageSound_SetVolume(f32 volume) {
    f32 level = -300.0f;
    f32 scale;

    if (gSaveData->seVolume == 0) {
        Map_SetVolume(VOLUME_OFF);
        return;
    }
    scale = gSaveData->seVolume / 9.0f;
    if (volume != 0.0f) {
        level = (1.0f - volume * scale) * level;
    }
    Map_SetVolume(level);
}

void StageSound_Update0(void) {
    StageSound_SetVolume(0.25f);
}

void StageSound_Update1(void) {
    StageSound_SetVolume(0.6f);
}

/* The sea, heard above and below the water. */
void StageSound_Update2(void) {
    VuMtx mtx;
    f32 water;
    f32 y;
    f32 fade;

    if (Stage_HasFlag10() == 1) {
        StageSound_SetVolume(0.6f);
        return;
    }
    if (gBattle->flags & 2) {
        StageSound_SetVolume(-64.0f);
        return;
    }
    sceVu0InversMatrix(mtx, gCamera->view);
    if (Stage_GetWater(&water)) {
        y = mtx[3][1];
        if (y < water) {
            y = -y;
            fade = StageSound_GetFade(y + water, 20.0f, 150.0f);
        } else {
            fade = StageSound_GetFade(y - water, 0.0f, 10.0f);
        }
        StageSound_SetVolume(fade);
    }
}

#define UPDATE_CRY(range, low, shift)                                                             \
    if (SOUND->timer == 0) {                                                                      \
        SOUND->timer = rand() % 90 + 90;                                                          \
    }                                                                                             \
    SOUND->timer--;                                                                               \
    if (SOUND->timer <= 0) {                                                                      \
        SOUND->timer = rand() % 90 + 90;                                                          \
        volume = (s32)(rand() / 2147483647.0f * (range)) + (low);                                 \
        Sound_Play(2, 10, volume shift, rand() % 127, 0);                                      \
    }

void StageSound_Update3(void) {
    VuMtx mtx;
    s32 volume;
    f32 fade;

    UPDATE_CRY(62.0f, 63, )
    if (gBattle->flags & 2) {
        StageSound_SetVolume(0.6f);
        return;
    }
    sceVu0InversMatrix(mtx, gCamera->view);
    if (mtx[3][1] < 0.0f) {
        fade = StageSound_GetFade(-mtx[3][1], 0.0f, 700.0f);
    } else {
        fade = 1.0f;
    }
    StageSound_SetVolume(fade * 0.65f);
}

void StageSound_Update4(void) {
    s32 volume;
    f32 level;

    UPDATE_CRY(62.0f, 63, >> 2)
    if (gBattle->flags & 8) {
        StageSound_SetVolume(0.2f);
        return;
    }
    level = Side_GetWaitRate() * 1.25f;
    level += 0.3f;
    if (level > 1.0f) {
        level = 1.0f;
    }
    StageSound_SetVolume(level);
}

void StageSound_Update5(void) {
    StageSound_SetVolume(0.6f);
}

void StageSound_Update6(void) {
    StageSound_SetVolume(0.2f);
}

void StageSound_Update7(void) {
    StageSound_SetVolume(0.4f);
}

void StageSound_Update9(void) {
    StageSound_SetVolume(0.6f);
}

/* How near a place is to the coast; the block has its own variables, so that both uses share their
   place on the stack. */
#define FIND_COAST(getPos)                                                                        \
    {                                                                                             \
        VuVec point[COAST_POINT_NUM] = {                                                          \
            { -986.8f, 0.0f, -199.5f, 1.0f }, { -652.5f, 0.0f, -100.6f, 1.0f },                   \
            { -412.8f, 0.0f, 174.4f, 1.0f },  { -84.31f, 0.0f, 308.1f, 1.0f },                    \
            { 284.91f, 0.0f, 305.2f, 1.0f },  { 549.46f, 0.0f, 98.8f, 1.0f },                     \
            { 793.67f, 0.0f, -139.5f, 1.0f }, { 1017.5f, 0.0f, -331.4f, 1.0f },                   \
        };                                                                                        \
        VuVec pos;                                                                                \
        VuMtx inv;                                                                                \
        f32 min = 3.4028233e38f;                                                                  \
                                                                                                  \
        getPos;                                                                                   \
        pos[1] = 0.0f;                                                                            \
        for (i = 0; i < COAST_POINT_NUM; i++) {                                                   \
            dist = Vec_GetDistance(point[i], pos);                                                  \
            if (dist < min) {                                                                     \
                min = dist;                                                                       \
            }                                                                                     \
        }                                                                                         \
        fade = StageSound_GetFade(min, 280.0f, 550.0f);                                           \
    }

/* A coast: the louder the nearer one of its points is. */
void StageSound_Update10(void) {
    VuMtx mtx;
    f32 water;
    f32 y;
    f32 near;
    f32 fade = 1.0f;
    s32 volume;
    s32 i;
    f32 dist;

    UPDATE_CRY(62.0f, 63, >> 2)
    if (gBattle->flags & 2) {
        StageSound_SetVolume(0.25f);
        return;
    }
    sceVu0InversMatrix(mtx, gCamera->view);
    if (Stage_GetWater(&water)) {
        y = mtx[3][1];
        if (y < water) {
            y = -y;
            near = StageSound_GetFade(y + water, 20.0f, 150.0f);
        } else {
            near = StageSound_GetFade(y - water, 0.0f, 10.0f);
        }
        near *= 0.8f;
        if (gBattle->flags & 2) {
            StageSound_SetVolume(0.25f);
        } else {
            FIND_COAST(sceVu0CopyVector(pos, mtx[3]))
        }
        StageSound_SetVolume((fade + near) * 0.5f * 0.8f);
    } else {
        FIND_COAST(sceVu0InversMatrix(inv, gCamera->view); sceVu0CopyVector(pos, inv[3]))
        StageSound_SetVolume(fade * 0.225f);
    }
}

void StageSound_Update11(void) {
    VuMtx mtx;
    f32 water;
    f32 y;
    f32 fade;

    if (gBattle->flags & 2) {
        StageSound_SetVolume(-64.0f);
        return;
    }
    sceVu0InversMatrix(mtx, gCamera->view);
    if (Stage_GetWater(&water)) {
        y = mtx[3][1];
        if (y < water) {
            y = -y;
            fade = StageSound_GetFade(y + water, 20.0f, 150.0f);
        } else {
            fade = StageSound_GetFade(y - water, 0.0f, 10.0f);
        }
        StageSound_SetVolume(fade);
    } else {
        StageSound_SetVolume(0.6f);
    }
}

void StageSound_Update13(void) {
    s64 flags = gBattle->flags;

    if (gBattle->flags & 3) {
        StageSound_SetVolume(0.25f);
    } else if (flags & 8) {
        Map_SetVolume(VOLUME_OFF);
    }
}

void StageSound_Update12(void) {
    VuMtx mtx;
    f32 water;
    f32 y;
    f32 fade;

    if (gBattle->flags & 2) {
        StageSound_SetVolume(-64.0f);
        return;
    }
    sceVu0InversMatrix(mtx, gCamera->view);
    if (Stage_GetWater(&water)) {
        y = mtx[3][1];
        if (y < water) {
            y = -y;
            fade = StageSound_GetFade(y + water, 20.0f, 300.0f);
        } else {
            fade = StageSound_GetFade(y - water, 0.0f, 10.0f);
        }
        StageSound_SetVolume(fade * 0.95f);
    } else {
        StageSound_SetVolume(0.6f);
    }
}

void StageSound_Update14(void) {
    VuMtx mtx;
    f32 water;
    f32 y;
    f32 volume;

    if (gBattle->flags & 2) {
        StageSound_SetVolume(-64.0f);
        return;
    }
    sceVu0InversMatrix(mtx, gCamera->view);
    if (Stage_GetWater(&water)) {
        y = mtx[3][1];
        if (y < water) {
            y = -y;
            volume = 1.0f - StageSound_GetFade(y + water, 20.0f, 1200.0f);
            volume += 0.65f;
            if (volume >= 1.0f) {
                volume = 1.0f;
            }
        } else {
            volume = StageSound_GetFade(y - water, 0.0f, 10.0f) * 0.5f;
        }
        StageSound_SetVolume(volume);
    } else {
        StageSound_SetVolume(0.6f);
    }
}

void StageSound_Update15(void) {
    s32 volume;

    UPDATE_CRY(30.0f, 94, )
    StageSound_SetVolume(0.9f);
}

void StageSound_Start(void) {
    s32 kind;

    memset(SOUND, 0, sizeof(StageSound));
    kind = Stage_GetKind();
    if (kind < 0) {
        return;
    }
    switch (kind) {
    case 0:
        SOUND->update = StageSound_Update0;
        break;
    case 1:
        SOUND->update = StageSound_Update1;
        break;
    case 2:
        SOUND->update = StageSound_Update2;
        if (Stage_HasFlag10() == 1) {
            kind = 1;
        }
        break;
    case 3:
        SOUND->update = StageSound_Update3;
        break;
    case 4:
        SOUND->update = StageSound_Update4;
        break;
    case 5:
        SOUND->update = StageSound_Update5;
        break;
    case 6:
        SOUND->update = StageSound_Update6;
        break;
    case 7:
        SOUND->update = StageSound_Update7;
        break;
    case 8:
        SOUND->update = NULL;
        break;
    case 9:
        SOUND->update = StageSound_Update9;
        break;
    case 10:
        SOUND->update = StageSound_Update10;
        break;
    case 11:
        SOUND->update = StageSound_Update11;
        break;
    case 12:
        SOUND->update = StageSound_Update12;
        break;
    case 13:
        SOUND->update = StageSound_Update13;
        break;
    case 14:
        SOUND->update = StageSound_Update14;
        break;
    case 15:
        SOUND->update = StageSound_Update15;
        break;
    default:
        Map_SetVolume(VOLUME_OFF);
        Map_Stop();
        return;
    }
    if (Stage_GetFileId() == 0x9B5 || SOUND->update == NULL) {
        SOUND->update = NULL;
        Map_SetVolume(VOLUME_OFF);
        Map_Stop();
    } else {
        Map_Play(kind + 0x3E0B);
    }
}

void StageSound_Update(void) {
    if (SOUND->update != NULL) {
        SOUND->update();
    }
}

void StageSound_Term(void) {
    Map_SetVolume(VOLUME_OFF);
    Map_Stop();
}

void StageSound_Stop(void) {
    SOUND->update = NULL;
    Map_SetVolume(VOLUME_OFF);
    Map_Stop();
}

void StageSound_Restart(void) {
    StageSound_Start();
}
