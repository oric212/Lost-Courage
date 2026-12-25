#include "common.h"
#include "battle/battle_scene.h"
#include "battle/battle_work.h"
#include "battle/eft_root.h"
#include "battle/eft_task.h"
#include "battle/emitter.h"
#include "gfx/poly.h"
#include "gfx/tex_set.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/* Sparks at the other fighter while one of two certain fighters does something to it (guess). */

#define SPARK_NODE 0x30
#define SPARK_CHARA_A 0x74
#define SPARK_CHARA_B 0x75
#define SPARK_BATTLE_FLAGS 0x3

typedef struct {
    s32 time[2];
} CharaSpark; /* 0x8 */

s32 Side_GetCharaId(s32 side); /* who the fighter is */
void Side_GetNodePos(s32 side, f32 *pos, s32 node);
s32 Side_HasMotionMark(s32 side, u64 mask);
s32 Side_IsThrowing(s32 side);
s32 Side_GetOther(s32 side); /* the other side */
void HitSpark_Emit2(f32 *pos, s32 idx);

void CharaSpark_Init(EftTask *task, void *param);
void CharaSpark_Term(EftTask *task);
void CharaSpark_Update(EftTask *task);
s32 CharaSpark_IsChara(s32 side);

EftClass gCharaSparkClass = { CharaSpark_Update, CharaSpark_Init, CharaSpark_Term };

CharaSpark *gCharaSpark = NULL;

void CharaSpark_Init(EftTask *task, void *param) {
    gCharaSpark = EftHeap_Alloc(EftHeap_GetCur(), sizeof(CharaSpark));
    memset(gCharaSpark, 0, sizeof(CharaSpark));
}

void CharaSpark_Term(EftTask *task) {
    EftHeap_Free(EftHeap_GetCur(), gCharaSpark);
    gCharaSpark = NULL;
}

/* Every fourth picture. */
void CharaSpark_Update(EftTask *task) {
    s32 i;

    if (gBattle->flags & SPARK_BATTLE_FLAGS) {
        for (i = 0; i < 2; i++) {
            if (CharaSpark_IsChara(i)) {
                if (Side_IsThrowing(i)) {
                    s32 isOn = 0;

                    if (Side_HasMotionMark(i, 0x80)) {
                        isOn = 1;
                    }
                    if (Side_HasMotionMark(i, 0x100)) {
                        isOn = 1;
                    }
                    if (isOn) {
                        VuVec pos;

                        Side_GetNodePos(Side_GetOther(i), pos, SPARK_NODE);
                        if (!(gCharaSpark->time[i] & 3)) {
                            HitSpark_Emit2(pos, 0);
                        }
                        gCharaSpark->time[i]++;
                    }
                } else {
                    gCharaSpark->time[i] = 0;
                }
            }
        }
    }
}

s32 CharaSpark_IsChara(s32 side) {
    s32 isChara = 0;

    switch (Side_GetCharaId(side)) {
    case SPARK_CHARA_A:
    case SPARK_CHARA_B:
        isChara = 1;
        break;
    }
    return isChara;
}
