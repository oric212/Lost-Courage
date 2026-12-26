#include "common.h"
#include "battle/chara_draw.h"

/* What makes the hanging parts of a model swing: its own movement and pushes. */

#define PUSH_KEEP 0.85f /* what is left of a push in the next picture */

f32 Vec_Length(f32 *v);
void Chain_Init(DrawChara *chara);
void Chain_Step(DrawChara *chara);
void Limb_Init(DrawChara *chara);
void Limb_Step(DrawChara *chara);

/* How light the ground under it is (guess). */
f32 CharaModel_GetLightRate(DrawChara *chara) {
    if (chara->shadow.out != NULL) {
        return chara->shadow.out->rate;
    }
    return 1.0f;
}

void CharaModel_SetColor(DrawChara *chara, f32 *color) {
    if (chara != NULL) {
        sceVu0CopyVector(chara->draw.color, color);
    }
}

void CharaSway_Fade(DrawChara *chara) {
    if (chara->isPushed) {
        chara->isPushed = 0;
    } else {
        sceVu0ScaleVector(chara->push, chara->push, PUSH_KEEP);
    }
}

void CharaSway_Push(DrawChara *chara, f32 *push, f32 max) {
    f32 length;

    if (max <= 0.0f) {
        return;
    }
    length = Vec_Length(chara->push);
    if (length < max) {
        sceVu0AddVector(chara->push, chara->push, push);
        length = Vec_Length(chara->push);
        if (length > max) {
            sceVu0ScaleVector(chara->push, chara->push, max / length);
        }
    }
    chara->isPushed = 1;
}

void CharaSway_SetMove(DrawChara *chara, f32 *move) {
    sceVu0CopyVector(chara->move, move);
}

void CharaSway_Init(DrawChara *chara) {
    chara->rand = 0.5f;
    Chain_Init(chara);
    Limb_Init(chara);
}

void CharaSway_Update(DrawChara *chara) {
    Chain_Step(chara);
    Limb_Step(chara);
    CharaSway_Fade(chara);
}
