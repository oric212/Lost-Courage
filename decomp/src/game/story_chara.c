#include "common.h"
#include "battle/battle_work.h"
#include "battle/chara_pose.h"
#include "game/story.h"
#include "gfx/camera.h"
#include "sys/sound.h"

/* What the motions of the characters in a scene of the story ask for: sounds, sparks, whether they are shown. */

#define MARK(bit) ((u64)1 << (bit))

#define NODE_HIPS 0x11 /* guess */
#define MARK_NODES 19

f32 Vec_Length(f32 *v);
PoseNode *CharaModel_GetNode(PoseChara *chara, s32 id);
s32 CharaMotion_HasMark(PoseChara *chara, u64 mark);
s32 CharaMotion_GetMarkNodes(PoseChara *chara, u64 mark);
s32 NodeMask_GetNode(s32 mask);
void CharaPose_GetMove(PoseChara *chara, f32 *out, s32 id);
s32 EftStreak_AddBurst(s32 side, f32 *dir, s32 node);
void Side_GetNodePos(s32 side, f32 *pos, s32 node);
void *CharaBurst_Start(u8 kind, f32 *pos, s32 side);
s32 BodySpark_Start(s32 side, u8 kind);

/* How loud a sound at a place is for the camera, and from which side it comes; both 0 to 127. */
void StoryChara_GetSoundPan(f32 *pos, s32 *volume, s32 *pan) {
    f32 way[4] __attribute__((aligned(16)));
    f32 eye[4] __attribute__((aligned(16)));
    VuMtx mtx;
    f32 turn;
    f32 dist;
    f32 angle;
    f32 rate;
    s32 level;
    s32 side;

    sceVu0InversMatrix(mtx, gCamera->view);
    sceVu0CopyVector(eye, mtx[3]);
    turn = atan2f(mtx[2][0], mtx[2][2]);
    sceVu0SubVector(way, pos, eye);
    dist = Vec_Length(way);
    angle = Story_WrapAngle(atan2f(way[0], way[2]) - turn);
    rate = (dist - 200.0f) / 1300.0f;
    level = (1.0f - rate) * 127.0f;
    if (level < 0) {
        level = 0;
    }
    if (level > 127) {
        level = 127;
    }
    side = sinf(angle) * 64.0f + 64.0f;
    if (side < 0) {
        side = 0;
    }
    if (side > 127) {
        side = 127;
    }
    *volume = level;
    *pan = side;
}

void StoryChara_UpdateFlags(PoseChara *chara) {
    if (CharaMotion_HasMark(chara, 0x2000000)) {
        chara->draw.flags &= ~2;
    }
    if (CharaMotion_HasMark(chara, 0x4000000)) {
        chara->draw.flags |= 2;
    }
    if (CharaMotion_HasMark(chara, 0x20)) {
        chara->draw.flags |= 0x20;
    }
    if (CharaMotion_HasMark(chara, 0x40)) {
        chara->draw.flags &= ~0x20;
    }
    if (CharaMotion_HasMark(chara, MARK(43))) {
        chara->draw.flags |= 0x40;
    }
    if (CharaMotion_HasMark(chara, MARK(44))) {
        chara->draw.flags &= ~0x40;
    }
}

void StoryChara_StartFx(PoseChara *chara) {
    VuVec at;
    VuVec dir;
    VuVec landPos;
    VuVec burstPos;
    s32 volume;
    s32 pan;
    PoseNode *node;

    node = CharaModel_GetNode(chara, NODE_HIPS);
    if (node != NULL || (node = CharaModel_GetNode(chara, 0)) != NULL) {
        sceVu0CopyVector(at, node->mtx[3]);
    } else {
        sceVu0CopyVector(at, chara->coord.pos);
    }
    StoryChara_GetSoundPan(at, &volume, &pan);
    if (CharaMotion_HasMark(chara, 8)) {
        s32 nodes = CharaMotion_GetMarkNodes(chara, 8);
        s32 i;

        for (i = 0; i < MARK_NODES; i++) {
            s32 mask = nodes & (1 << i);

            if (mask) {
                s32 id = NodeMask_GetNode(mask);

                CharaPose_GetMove(chara, dir, id);
                dir[3] = 0.0f;
                sceVu0ApplyMatrix(dir, chara->coord.mtx, dir);
                EftStreak_AddBurst(chara->view, dir, id);
            }
        }
    }
    if (CharaMotion_HasMark(chara, 0x80)) {
        Side_GetNodePos(chara->view, landPos, NodeMask_GetNode(CharaMotion_GetMarkNodes(chara, 0x80)));
        CharaBurst_Start(6, landPos, chara->view);
        Sound_Play(1, rand() % 2 + 9, volume, pan, 0);
    }
    if (CharaMotion_HasMark(chara, 0x100)) {
        s32 nodes = CharaMotion_GetMarkNodes(chara, 0x100);
        s32 kind = 0;

        Side_GetNodePos(chara->view, burstPos, NodeMask_GetNode(nodes));
        switch (rand() % 6) {
            case 0:
                break;
            case 1:
                kind = 1;
                break;
            case 2:
                kind = 2;
                break;
            case 4:
                kind = 4;
                break;
        }
        CharaBurst_Start(kind, burstPos, chara->view);
        Sound_Play(1, rand() % 2 + 2, volume, pan, 0);
    }
    if (CharaMotion_HasMark(chara, MARK(42))) {
        BodySpark_Start(chara->view, 0);
    }
}

void StoryChara_PlaySounds(PoseChara *chara) {
    VuVec at;
    s32 volume;
    s32 pan;
    PoseNode *node;

    node = CharaModel_GetNode(chara, NODE_HIPS);
    if (node != NULL || (node = CharaModel_GetNode(chara, 0)) != NULL) {
        sceVu0CopyVector(at, node->mtx[3]);
    } else {
        sceVu0CopyVector(at, chara->coord.pos);
    }
    StoryChara_GetSoundPan(at, &volume, &pan);
    if (CharaMotion_HasMark(chara, 0x10)) {
        Sound_Play(1, rand() % 3 + 0x28, volume, pan, 0);
    }
    if (CharaMotion_HasMark(chara, 0x10000000)) {
        Sound_Play(1, 0x1E, volume, pan, 0);
    }
    if (CharaMotion_HasMark(chara, 0x20000000)) {
        Sound_Play(1, rand() % 2, volume, pan, 0);
    }
    if (CharaMotion_HasMark(chara, 0x40000000)) {
        Sound_Play(1, rand() % 3 + 6, volume, pan, 0);
    }
    if (CharaMotion_HasMark(chara, MARK(35))) {
        Sound_Play(1, 0x20, volume, pan, 0);
    }
    if (CharaMotion_HasMark(chara, MARK(36))) {
        Sound_Play(1, 0x4D, volume, pan, 0);
    }
    if (CharaMotion_HasMark(chara, MARK(37))) {
        Sound_Play(1, 0x25, volume, pan, 0);
    }
    if (CharaMotion_HasMark(chara, MARK(38))) {
        s32 se = 0x33;

        if (chara->files.unk93C != NULL && (chara->files.unk93C[12] & 0x8000)) {
            se = 0xB;
        }
        Sound_Play(1, se, volume, pan, 0);
    }
    if (CharaMotion_HasMark(chara, MARK(40))) {
        s32 se = 0x30;

        if (chara->files.unk93C != NULL && (chara->files.unk93C[12] & 0x8000)) {
            se = 0xB;
        }
        Sound_Play(1, se, volume, pan, 0);
    }
    if (CharaMotion_HasMark(chara, MARK(47))) {
        Sound_Play(1, 0x48, volume, pan, 0);
    }
    if (CharaMotion_HasMark(chara, MARK(48))) {
        Sound_Play(1, 0x12, volume, pan, 0);
    }
    if (CharaMotion_HasMark(chara, MARK(49))) {
        Sound_Play(1, 0x18, volume, pan, 0);
    }
    if (CharaMotion_HasMark(chara, MARK(50))) {
        Sound_Play(1, 0x2C, volume, pan, 0);
    }
    if (CharaMotion_HasMark(chara, MARK(51))) {
        Sound_Play(1, 0x1F, volume, pan, 0);
    }
    if (CharaMotion_HasMark(chara, MARK(52))) {
        Sound_Play(1, 0x31, volume, pan, 0);
    }
    if (CharaMotion_HasMark(chara, MARK(53))) {
        Sound_Play(1, rand() % 2 + 4, volume, pan, 0);
    }
    if (CharaMotion_HasMark(chara, MARK(31))) {
        Sound_Play(2, rand() % 2, volume, pan, 0);
    }
}

void StoryChara_UpdateAll(void) {
    s32 i;

    if (gBattle->flags & BATTLE_FLAG_100) {
        return;
    }
    for (i = 0; i < gCharaModels->modelNum; i++) {
        CharaModel *model = &gCharaModels->model[i];

        if (model->isUsed) {
            StoryChara_UpdateFlags((PoseChara *)model);
            StoryChara_StartFx((PoseChara *)model);
            StoryChara_PlaySounds((PoseChara *)model);
        }
    }
}
