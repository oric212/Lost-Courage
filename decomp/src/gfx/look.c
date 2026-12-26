#ifdef BT2_PC
#include "common.h"
#include "battle/battle_view.h"
#include "battle/battle_work.h"
#include "battle/cam_anim.h"
#include "battle/effect.h"
#include "gfx/look.h"
#include "gfx/screen_fx.h"
#include "pc_settings.h"

/*
 * Only in the PC version, not in the original game. The PC version draws this look (runtime/gs/gpu/native/look.cpp); what
 * it needs to know stands here: how each view was projected, and where the blasts and beams are. It is sent as sprites
 * that write the picture's own colour back (LOOK_ALPHA; 0xB7 in bits the PS2 does not use marks them), their numbers in
 * place of texture coordinates and what they are in place of a depth. Nothing is sent while all three settings are off.
 */
#define LOOK_LIGHTS 16 /* in one picture */
#define LOOK_ALPHA 0x800000B7A9 /* picture * 0x80 / 0x80 */
#define LOOK_VIEW 1
#define LOOK_LIGHT 2
#define LOOK_FADE_IN 0.25f
#define LOOK_FADE_OUT 0.2f
#define LOOK_FOLLOW 0.12f

/* A blast that shines. It outlives the blast by some pictures, so that its light does not end at once. */
typedef struct {
    EftTask *task; /* whose it is; NULL: free */
    s32 isSeen;
    f32 level; /* 0 to 1 */
    f32 radius;
    VuVec from; /* a beam's beginning; behind a ball, which it follows: many fast ones would flicker else */
    VuVec to;
} LookLight;

static LookLight sLights[LOOK_LIGHTS];

static u64 Look_Bits(f32 value) {
    union {
        f32 f;
        u32 u;
    } bits;

    bits.f = value;
    return bits.u;
}

/* A sprite of the whole picture that carries eight numbers: a and b at its corners. */
static u64 *Look_Put(u64 *pkt, u32 kind, f32 *a, f32 *b) {
    PUT(Look_Bits(a[0]) | (Look_Bits(a[1]) << 32), 0x02);
    PUT(Look_Bits(a[3]) | (Look_Bits(a[2]) << 32), GS_RGBAQ_REG);
    PUT(((u64)kind << 32) | 0x72007000, 0x05);
    PUT(Look_Bits(b[0]) | (Look_Bits(b[1]) << 32), 0x02);
    PUT(Look_Bits(b[3]) | (Look_Bits(b[2]) << 32), GS_RGBAQ_REG);
    PUT(((u64)kind << 32) | 0x8E009000, 0x05);
    return pkt;
}

static LookLight *Look_Find(EftTask *task) {
    LookLight *free = NULL;
    s32 i;

    for (i = 0; i < LOOK_LIGHTS; i++) {
        if (sLights[i].task == task) {
            return &sLights[i];
        }
        if (sLights[i].task == NULL && free == NULL) {
            free = &sLights[i];
        }
    }
    if (free != NULL) {
        free->task = task;
        free->level = 0.0f;
    }
    return free;
}

static void Look_UpdateLights(void) {
    EffectWork *work = EftHit_GetList();
    LookLight *light;
    Effect *effect;
    s32 axis;
    s32 i;

    for (i = 0; i < LOOK_LIGHTS; i++) {
        sLights[i].isSeen = 0;
    }
    for (i = 0; work != NULL && i < work->num; i++) {
        effect = &work->effect[i];
        /* 0x600: a rock or the like that was thrown. */
        if (effect->task == NULL || (effect->flags & 0x600) || effect->hit.cur.any == NULL ||
            (effect->hit.shape != 0 && effect->hit.shape != 1)) {
            continue;
        }
        light = Look_Find(effect->task);
        if (light == NULL || light->isSeen) {
            continue;
        }
        light->isSeen = 1;
        if (effect->hit.shape == 1) {
            sceVu0CopyVector(light->from, effect->hit.cur.beam->from);
            sceVu0CopyVector(light->to, effect->hit.cur.beam->to);
            light->radius = effect->hit.cur.beam->radius;
        } else {
            sceVu0CopyVector(light->to, effect->hit.cur.sphere->pos);
            if (light->level == 0.0f) {
                sceVu0CopyVector(light->from, light->to);
            } else {
                for (axis = 0; axis < 3; axis++) {
                    light->from[axis] += (light->to[axis] - light->from[axis]) * LOOK_FOLLOW;
                }
            }
            light->radius = effect->hit.cur.sphere->radius;
        }
    }
    if (gBattle->flags & BATTLE_FLAG_100) {
        return; /* time stands still */
    }
    for (i = 0; i < LOOK_LIGHTS; i++) {
        light = &sLights[i];
        if (light->task == NULL) {
            continue;
        }
        light->level += light->isSeen ? LOOK_FADE_IN : -LOOK_FADE_OUT;
        if (light->level > 1.0f) {
            light->level = 1.0f;
        }
        if (light->level <= 0.0f) {
            light->task = NULL;
        }
    }
}

static u64 *Look_PutView(u64 *pkt, Camera *camera, s32 parts) {
    f32 a[4];
    f32 b[4];
    VuVec from;
    VuVec to;
    s32 i;

    /* From the view to the screen: x = a0 * X / Z + a2, y alike, and depth = b0 / Z + b1. */
    a[0] = camera->proj[0][0];
    a[1] = camera->proj[1][1];
    a[2] = camera->proj[2][0] - 1792.0f;
    a[3] = camera->proj[2][1] - 1824.0f;
    b[0] = camera->proj[3][2];
    b[1] = camera->proj[2][2];
    b[2] = (f32)parts;
    b[3] = (f32)(camera->left | (camera->right << 10));
    pkt = Look_Put(pkt, LOOK_VIEW, a, b);
    for (i = 0; i < LOOK_LIGHTS; i++) {
        if (!(parts & 1) || sLights[i].task == NULL) {
            continue;
        }
        sceVu0ApplyMatrix(from, camera->view, sLights[i].from);
        sceVu0ApplyMatrix(to, camera->view, sLights[i].to);
        from[3] = sLights[i].radius;
        to[3] = sLights[i].level;
        pkt = Look_Put(pkt, LOOK_LIGHT, from, to);
    }
    return pkt;
}

void Look_Draw(void) {
    s32 parts = (PC_SETTINGS->isEnergyLight ? 1 : 0) | (PC_SETTINGS->hasContactShadows ? 2 : 0) |
                (PC_SETTINGS->hasRichColors ? 4 : 0);
    s32 isSplit = (gBattle->flags & BATTLE_FLAG_SPLIT) && !CamAnim_CheckOn() && gBattleView->cur->isHalf;
    s32 num = 0;
    u64 *pkt;
    s32 i;

    if (parts == 0) {
        return;
    }
    Look_UpdateLights();
    for (i = 0; i < LOOK_LIGHTS; i++) {
        if ((parts & 1) && sLights[i].task != NULL) {
            num++;
        }
    }
    num = (num + 1) * (isSplit ? 2 : 1);
    pkt = VifList_Begin();
    PUT(0x1000000000000000 | (u64)(9 + num * 6 + 5) | 0x8000, PKT_AD);
    PUT(1, GS_COLCLAMP);
    PUT(0, GS_FBA_1);
    PUT((!(gGfxState.frame & 1) ? 0x80070 : 0x80000) | 0xFF00000000000000, GS_FRAME_1);
    PUT(0x1310000E0, GS_ZBUF_1);
    PUT(0x720000007000, GS_XYOFFSET_1);
    PUT(0x1BF000001FF0000, GS_SCISSOR_1);
    PUT(0x30000, GS_TEST_1);
    PUT(LOOK_ALPHA, GS_ALPHA_1);
    PUT(0x46, GS_PRIM);
    if (isSplit) {
        pkt = Look_PutView(pkt, &gBattleView->view[0].camera, parts);
        pkt = Look_PutView(pkt, &gBattleView->view[1].camera, parts);
    } else {
        pkt = Look_PutView(pkt, gCamera, parts);
    }
    /* As the packets of the game leave it. */
    PUT(!(gGfxState.frame & 1) ? 0x80070 : 0x80000, GS_FRAME_1);
    PUT(0x8000000068, GS_ALPHA_1);
    PUT(0x3F80000080808080, GS_RGBAQ_REG);
    PUT(0x70000, GS_TEST_1);
    PUT(0, GS_TEXFLUSH);
    VifList_End(pkt);
}
#endif
