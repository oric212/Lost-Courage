#include "common.h"
#include "battle/battle_work.h"
#include "battle/chara_pose.h"
#include "sys/file.h"

/*
 * Motions of the fighters' and other models: taking a motion, its keys, its marks, the places of the parts, and the
 * shapes for the hit tests. It goes on from chara_model.c, probably in the same original file.
 */

#define PIC_TIME 0.0166666666f /* a picture (guess) */

extern VuVec D_00344BE0; /* 0, 0, 0, 1 */

s32 func_00325098(void *a, void *b, u32 size); /* memcmp (guess) */
void CharaShadow_Init(void);
void CharaShadow_Term(void);
PosePart *CharaModel_FindPart(PoseChara *chara, s32 id);
PoseNode *CharaModel_GetNode(PoseChara *chara, s32 id);
void TexFile_Fix(ModelTex **out, void *file, void *base);
void ColBox_Clear(ColBox *box); /* empties it */
void ColBox_AddPointW1(ColBox *box, f32 *pos);
void ColBox_AddSphere(ColBox *box, ColSphere *sphere); /* adds a sphere */
void Quat_Unpack64(f32 *turn, u64 packed);
void Quat_Slerp(f32 *out, f32 *a, f32 *b, f32 rate); /* between two turns */
void func_002B24C8(void *file, void *out, s32 *size);   /* unpacks */
void func_0029DEB8(f32 *out, VuMtx mtx, f32 *in);       /* turns a vector */
void Quat_Mul(f32 *out, f32 *a, f32 *b); /* two turns one after the other (guess) */
void Quat_ToMtx(VuMtx out, f32 *turn);
void Quat_FromEuler(f32 *out, f32 *angle); /* the turn from an angle */
void func_0029C8A8(void);                 /* the current matrix becomes the unit matrix */
void func_0029D2D8(f32 *pos, f32 *angle);
void func_0029D540(void);
void func_0029D548(void); /* keeps the matrix */
void func_0029D580(s32 num);
void func_0029D5B0(VuMtx mtx); /* stores it */
void func_0029D5C8(VuMtx mtx);
void func_0029D5E0(f32 x, f32 y, f32 z);
s32 func_002ADF38(PoseChara *chara);
s32 CharaFace_IsJawMoving(PoseChara *chara);
void CharaSway_Update(PoseChara *chara);

void CharaPose_MakeDrawBox(PoseChara *chara);

/* 0: a battle, 1: scenes (guess). */
void CharaWork_Init(s32 kind) {
    s32 num[4][2] = { { 2, 16 }, { 0, 16 }, { 0, 16 }, { 1, 16 } };
    BattleFiles *files = &gBattle->files;
    s32 n;
    s32 i;

    gCharaModels = Mem_Alloc(sizeof(CharaModelWork));
    memset(gCharaModels, 0, sizeof(CharaModelWork));
    if (num[kind][0]) {
        gCharaModels->charaNum = num[kind][0];
        gCharaModels->chara = Mem_Alloc(gCharaModels->charaNum * CHARA_SIZE);
        memset(gCharaModels->chara, 0, gCharaModels->charaNum * CHARA_SIZE);
    }
    if (num[kind][1]) {
        gCharaModels->modelNum = num[kind][1];
        gCharaModels->model = Mem_Alloc(gCharaModels->modelNum * sizeof(CharaModel));
        memset(gCharaModels->model, 0, gCharaModels->modelNum * sizeof(CharaModel));
    }
    n = 0;
    for (i = 0; i < gCharaModels->charaNum; i++) {
        gCharaModels->view[n++] = (CharaModel *)gCharaModels->chara[i];
    }
    for (i = 0; i < gCharaModels->modelNum; i++, n++) {
        gCharaModels->view[n] = &gCharaModels->model[i];
    }
    POSE_WORK->freeNodes = NULL;
    POSE_WORK->nodeNum = 0;
    POSE_WORK->light[0] = -0.856f;
    POSE_WORK->light[1] = -0.5f;
    POSE_WORK->light[2] = 0.129f;
    POSE_WORK->light[3] = 1.0f;
    POSE_WORK->tex = (ModelTex *)((u32 *)files->unk8 + (((u32 *)files->unk8)[1] >> 2));
    TexFile_Fix(&POSE_WORK->tex, POSE_WORK->tex, POSE_WORK->tex);
    POSE_WORK->still = (u8 *)((u32 *)files->unk8 + (((u32 *)files->unk8)[2] >> 2));
    POSE_WORK->restPos = (f32 (*)[3])((u32 *)files->unk8 + (((u32 *)files->unk8)[4] >> 2));
    CharaShadow_Init();
}

void CharaWork_Term(void) {
    CharaShadow_Term();
    if (gCharaModels->model != NULL) {
        Mem_Free(gCharaModels->model);
    }
    if (gCharaModels->chara != NULL) {
        Mem_Free(gCharaModels->chara);
    }
    Mem_Free(gCharaModels);
    gCharaModels = NULL;
}

#define NEXT_PART(part) ((PosePart *)((u8 *)(part) + (part)->size))
#define GET_TRACK(file, idx) ((MotionTrack *)((u32 *)(file) + (idx)))

static inline u16 Track_IsTurn(MotionTrack *track) {
    return track->flags & 1;
}

/* A motion of another fighter: the moves are fitted to the height and the parts of this one. */
void CharaMotion_FitChara(PoseChara *chara, PoseChara *other) {
    CharaMotion *motion = &chara->motion;
    f32 scale = ((PoseSize *)chara->files.unk93C)->height / ((PoseSize *)other->files.unk93C)->height;
    PosePart *part = (PosePart *)chara->files.mesh;

    for (;;) {
        u32 id = part->id;

        if (id < POSE_NODES) {
            PosePart *from;

            CharaModel_GetNode(chara, id);
            from = CharaModel_FindPart(other, id);
            if (from != NULL) {
                MotionFile *file = motion->file;
                if (file->track[id] != 0) {
                    MotionTrack *track = GET_TRACK(file, file->track[id]);

                    if (!Track_IsTurn(track)) {
                        s32 i;
                        s32 num = track->num;
                        MotionKey *key = track->key;

                        for (i = 0; i < num; i++) {
                            key->x -= from->pos[0];
                            key->y -= from->pos[1];
                            key->z -= from->pos[2];
                            key->y *= scale;
                            key->x += part->pos[0];
                            key->y += part->pos[1];
                            key->z += part->pos[2];
                            key++;
                        }
                    }
                }
            }
        }
        if (part->isLast) {
            break;
        }
        part = NEXT_PART(part);
    }
}

/* The same for a motion that is made for the usual model. */
void CharaMotion_Fit(PoseChara *chara, MotionFile *file) {
    f32 scale = ((PoseSize *)chara->files.unk93C)->height / 1.1f;
    PosePart *part = (PosePart *)chara->files.mesh;

    while (1) {
        u32 id = part->id;

        if (id < POSE_NODES) {
            CharaModel_GetNode(chara, id);
            if (file->track[id] != 0) {
                MotionTrack *track = GET_TRACK(file, file->track[id]);

                if (!Track_IsTurn(track)) {
                    s32 i;
                    s32 num = track->num;
                    MotionKey *key = track->key;

                    for (i = 0; i < num; i++) {
                        key[i].x -= POSE_WORK->restPos[id][0];
                        key[i].y -= POSE_WORK->restPos[id][1];
                        key[i].z -= POSE_WORK->restPos[id][2];
                        key[i].y *= scale;
                        key[i].x += part->pos[0];
                        key[i].y += part->pos[1];
                        key[i].z += part->pos[2];
                    }
                }
            }
        }
        if (part->isLast) {
            break;
        }
        part = NEXT_PART(part);
    }
}

static inline f32 Key_GetTime(MotionKey *key) {
    return key->time;
}

static inline u32 Key_GetFrame(MotionKey *key) {
    return key->time;
}

#define KEY_TURN(key) ((u64)(key).turnLo + ((u64)(key).turnHi << 32))

/* Place and turn of a part at a time. `key` is the place where the last search ended. */
void MotionTrack_Get(MotionTrack *track, f32 *pos, f32 *turn, u16 *key, f32 time) {
    s32 num = track->num;
    MotionKey *b;

    if (num == 1) {
        b = track->key;
        pos[0] = b->x;
        pos[1] = b->y;
        pos[2] = b->z;
        pos[3] = 1.0f;
        Quat_Unpack64(turn, KEY_TURN(*b));
    } else {
        MotionKey *list;
        s32 isFound;
        s32 first = *key;
        s32 i;

        if (first >= num - 1) {
            *key = 0;
            first = 0;
        }
        list = track->key;
        isFound = 0;
        for (;;) {
            b = &list[first];
            for (i = first + 1; i < num; i++) {
                MotionKey *a;

                b++;
                a = b - 1;
                if (Key_GetTime(b - 1) == time) {
                    pos[0] = a->x;
                    pos[1] = a->y;
                    pos[2] = a->z;
                    pos[3] = 1.0f;
                    Quat_Unpack64(turn, KEY_TURN(b[-1]));
                    *key = i - 1;
                    isFound = 1;
                    break;
                } else if (Key_GetTime(b - 1) < time && time < Key_GetTime(b)) {
                    VuVec turnB;
                    VuVec turnA;
                    f32 rate = (time - Key_GetTime(b - 1)) / (f32)(b->time - Key_GetFrame(b - 1));
                    u64 packedA;
                    u64 packedB;

                    pos[0] = (b->x - a->x) * rate + a->x;
                    pos[1] = (b->y - a->y) * rate + a->y;
                    pos[2] = (b->z - a->z) * rate + a->z;
                    pos[3] = 1.0f;
                    packedB = KEY_TURN(*b);
                    packedA = KEY_TURN(b[-1]);
                    Quat_Unpack64(turnB, packedB);
                    Quat_Unpack64(turnA, packedA);
                    Quat_Slerp(turn, turnA, turnB, rate);
                    *key = i - 1;
                    isFound = 1;
                    break;
                } else if (Key_GetTime(b) == time) {
                    pos[0] = b->x;
                    pos[1] = b->y;
                    pos[2] = b->z;
                    pos[3] = 1.0f;
                    Quat_Unpack64(turn, KEY_TURN(*b));
                    *key = i - 1;
                    isFound = 1;
                    break;
                }
            }
            if (isFound) {
                break;
            }
            if (*key == 0) {
                sceVu0CopyVector(turn, D_00344BE0);
                sceVu0CopyVector(pos, D_00344BE0);
                break;
            }
            *key = 0;
            first = 0;
        }
    }
}

#define TURN_BITS(turn) ((u64)(turn).lo + ((u64)(turn).hi << 32))

static inline u16 *Track_GetTimes(MotionTrack *track) {
    s32 num = track->num;

    if (Track_IsTurn(track)) {
        return (u16 *)((u8 *)track + num * sizeof(MotionTurn) + 4);
    } else {
        return (u16 *)((u8 *)track + num * sizeof(MotionKey) + 4);
    }
}

void MotionTrack_GetTurn(MotionTrack *track, f32 *turn, u16 *key, f32 time) {
    s32 num = track->num;
    u16 *times = Track_GetTimes(track);
    MotionTurn *b;

    if (num == 1) {
        b = (MotionTurn *)track->key;
        Quat_Unpack64(turn, TURN_BITS(*b));
    } else {
        MotionTurn *list;
        s32 isFound;
        s32 first = *key;
        s32 i;

        if (first >= num - 1) {
            *key = 0;
            first = 0;
        }
        list = (MotionTurn *)track->key;
        isFound = 0;
        for (;;) {
            b = &list[first];
            for (i = first + 1; i < num; i++) {
                b++;
                if ((f32)times[i - 1] == time) {
                    Quat_Unpack64(turn, TURN_BITS(b[-1]));
                    *key = i - 1;
                    isFound = 1;
                    break;
                } else if ((f32)times[i - 1] < time && time < (f32)times[i]) {
                    VuVec turnB;
                    VuVec turnA;
                    f32 rate = (time - (f32)times[i - 1]) / (f32)(times[i] - times[i - 1]);
                    u64 packedA;
                    u64 packedB;

                    packedB = TURN_BITS(*b);
                    packedA = TURN_BITS(b[-1]);
                    Quat_Unpack64(turnB, packedB);
                    Quat_Unpack64(turnA, packedA);
                    Quat_Slerp(turn, turnA, turnB, rate);
                    *key = i - 1;
                    isFound = 1;
                    break;
                } else if ((f32)times[i] == time) {
                    Quat_Unpack64(turn, TURN_BITS(*b));
                    *key = i - 1;
                    isFound = 1;
                    break;
                }
            }
            if (isFound) {
                break;
            }
            if (*key == 0) {
                sceVu0CopyVector(turn, D_00344BE0);
                break;
            }
            *key = 0;
            first = 0;
        }
    }
}

MotionFile *CharaMotion_Unpack(PoseChara *chara, u8 *buf, s32 motion, s32 *out) {
    MotionFile *file;

    if (motion >= MODEL_MOTIONS) {
        file = (MotionFile *)chara->files.motion[motion];
        *out = 1;
    } else if (chara->files.motion[motion] != NULL) {
        func_002B24C8(chara->files.motion[motion], buf, out);
        file = (MotionFile *)buf;
    } else {
        file = NULL;
    }
    return file;
}

/* All parts as they stand in the file. */
void CharaPose_Reset(PoseChara *chara) {
    PosePart *part = (PosePart *)chara->files.mesh;

    for (;;) {
        PoseNode *node = CharaModel_GetNode(chara, part->id);

        sceVu0CopyVector(node->pos, part->pos);
        node->turn[0] = 0.0f;
        node->turn[1] = 0.0f;
        node->turn[2] = 0.0f;
        node->turn[3] = 1.0f;
        if (part->isLast) {
            break;
        }
        part = NEXT_PART(part);
    }
}

/* The next motion begins with the present place of the parts and leaves it within `time` seconds. */
void CharaMotion_StartBlend(PoseChara *chara, f32 time) {
    CharaMotion *motion = &chara->motion;

    if (!(time > 0.0333333333f)) {
        motion->blend = 0.0f;
        motion->blendStep = 1.0f;
    } else {
        PosePart *part;

        motion->blend = 1.0f;
        motion->blendStep = 1.0f / (time * 30.0f);
        part = (PosePart *)chara->files.mesh;
        for (;;) {
            PoseNode *node = CharaModel_GetNode(chara, part->id);

            node->oldPos[0] = node->pos[0];
            node->oldPos[1] = node->pos[1];
            node->oldPos[2] = node->pos[2];
            node->oldPos[3] = node->pos[3];
            node->oldTurn[0] = node->turn[0];
            node->oldTurn[1] = node->turn[1];
            node->oldTurn[2] = node->turn[2];
            node->oldTurn[3] = node->turn[3];
            if (part->isLast) {
                break;
            }
            part = NEXT_PART(part);
        }
    }
}

/* The first part does not leave its place in the chosen directions. */
void MotionFile_ClearMove(MotionFile *file, u8 isX, u8 isY, u8 isZ) {
    if (file->track[0] != 0) {
        MotionTrack *track = GET_TRACK(file, file->track[0]);

        if (!Track_IsTurn(track)) {
            s32 num = track->num;
            MotionKey *key = track->key;
            s32 i;

            if (isX) {
                for (i = 0; i < num; i++) {
                    key[i].x = 0.0f;
                }
            }
            if (isY) {
                for (i = 0; i < num; i++) {
                    key[i].y = 0.0f;
                }
            }
            if (isZ) {
                for (i = 0; i < num; i++) {
                    key[i].z = 0.0f;
                }
            }
        }
    }
}

/* The way of the first part begins at 0. */
void MotionFile_MoveToStart(MotionFile *file) {
    if (file->track[0] != 0) {
        MotionTrack *track = GET_TRACK(file, file->track[0]);

        if (!Track_IsTurn(track)) {
            MotionKey *key = track->key;
            s32 num = track->num;
            VuVec start;
            s32 i;

            start[0] = key->x;
            start[1] = key->y;
            start[2] = key->z;
            for (i = 0; i < num; i++) {
                key[i].x -= start[0];
                key[i].y -= start[1];
                key[i].z -= start[2];
            }
        }
    }
}

/* The places of the parts from the motion. */
void CharaPose_Update(PoseChara *chara) {
    CharaMotion *motion = &chara->motion;

    if (motion->file == NULL) {
        CharaPose_Reset(chara);
    } else {
        PosePart *part = (PosePart *)chara->files.mesh;
        VuVec turn;
        VuVec pos;

        while (1) {
            u32 id = part->id;
            PoseNode *node = CharaModel_GetNode(chara, id);

            node->flags &= ~1;
            if (id < POSE_NODES) {
                MotionFile *file = motion->file;
                if (file->track[id] != 0) {
                    MotionTrack *track = GET_TRACK(file, file->track[id]);

                    if (Track_IsTurn(track)) {
                        MotionTrack_GetTurn(track, node->turn, &motion->key[id], motion->time);
                        sceVu0CopyVector(node->pos, part->pos);
                    } else {
                        MotionTrack_Get(track, node->pos, node->turn, &motion->key[id], motion->time);
                    }
                } else {
                    sceVu0CopyVector(node->pos, part->pos);
                    node->turn[0] = 0.0f;
                    node->turn[1] = 0.0f;
                    node->turn[2] = 0.0f;
                    node->turn[3] = 1.0f;
                }
                file = motion->mixFile;
                if (file != NULL && motion->mix > 0.0f) {
                    s32 time = motion->time;

                    if (motion->end != motion->mixEnd) {
                        time = (f32)time * (motion->mixEnd / motion->end);
                        if ((f32)time > motion->mixEnd) {
                            time = motion->mixEnd;
                        }
                    }
                    if (file->track[id] != 0) {
                        MotionTrack *track = GET_TRACK(file, file->track[id]);

                        if (Track_IsTurn(track)) {
                            MotionTrack_GetTurn(track, turn, &motion->mixKey[id], time);
                            sceVu0CopyVector(pos, part->pos);
                        } else {
                            MotionTrack_Get(track, pos, turn, &motion->mixKey[id], time);
                        }
                        sceVu0InterVector(node->pos, pos, node->pos, motion->mix);
                        node->pos[3] = 1.0f;
                        Quat_Slerp(node->turn, node->turn, turn, motion->mix);
                    }
                }
                if (id != 0 && motion->blend > 0.0f) {
                    node->pos[0] = (node->oldPos[0] - node->pos[0]) * motion->blend + node->pos[0];
                    node->pos[1] = (node->oldPos[1] - node->pos[1]) * motion->blend + node->pos[1];
                    node->pos[2] = (node->oldPos[2] - node->pos[2]) * motion->blend + node->pos[2];
                    node->pos[3] = 1.0f;
                    Quat_Slerp(node->turn, node->turn, node->oldTurn, motion->blend);
                }
            } else {
                sceVu0CopyVector(node->pos, part->pos);
                node->turn[0] = 0.0f;
                node->turn[1] = 0.0f;
                node->turn[2] = 0.0f;
                node->turn[3] = 1.0f;
            }
            if (part->isLast) {
                break;
            }
            part = NEXT_PART(part);
        }
    }
}

s32 CharaMotion_HasMark(PoseChara *chara, u64 mark);
s32 CharaMotion_GetMarkNodes(PoseChara *chara, u64 mark);
s32 NodeMask_GetNode(s32 mask);

#define MARK_BITS(mark) ((u64)(mark)->bitsLo + ((u64)(mark)->bitsHi << 32))
#define MARK_BEGIN 1
#define MARK_END 2
#define MARK_NODE 0x400000000 /* names a part */

/* The marks that the motion passed in this picture. */
#ifdef NON_MATCHING
/* The original has the test for the sphere in front of the load of `to`, here it is behind it. */
void CharaMotion_UpdateMarks(PoseChara *chara) {
    PoseAttack *attack = &chara->attack;
    CharaMotion *motion = &chara->motion;
    s32 from = 0;
    s32 to = 0;
    s32 nodes = 0;
    s32 beginNum = 0;
    s32 endNum = 0;
    s32 isSphere = 0;
    MotionFile *file;

    attack->current = -1;
    attack->num = 0;
    file = motion->file;
    if (file != NULL) {
        MotionMark *mark = file->mark;
        s32 now = motion->time + PIC_TIME;
        s32 old = motion->oldTime + PIC_TIME;
        u64 bits;
        s32 num;
        s32 i;
        s32 j;

        if (now == old) {
            old--;
        }
        for (i = 0; i < file->markNum; i++) {
            bits = MARK_BITS(&mark[i]);
            if ((s32)(bits & MARK_BEGIN)) {
                from = mark[i].from;
                isSphere = (s32)(bits >> 32) & 1;
                to = mark[i].to;
                nodes = mark[i].nodes;
                beginNum++;
            }
            if (bits & MARK_END) {
                s32 end = mark[i].from;

                endNum++;
                if (beginNum == endNum) {
                    attack->num++;
                    if (attack->current < 0 && now >= from && old < end) {
                        f32 *size = (f32 *)file + to;

                        attack->offset[0] = size[0];
                        attack->offset[1] = size[1];
                        attack->offset[2] = size[2];
                        attack->size[0] = size[4] * attack->scale;
                        attack->size[1] = size[5] * attack->scale;
                        attack->size[2] = size[6] * attack->scale;
                        attack->nodes = nodes;
                        attack->isSphere = isSphere;
                        attack->current = endNum - 1;
                    }
                }
            }
        }
        if (attack->num > 0 && attack->current < 0) {
            attack->current = -1;
            for (i = 0; i < file->markNum; i++) {
                bits = MARK_BITS(&mark[i]);
                if ((s32)(bits & MARK_BEGIN)) {
                    if (now < mark[i].from) {
                        break;
                    }
                    attack->current--;
                }
            }
        }
        num = 0;
        for (i = 0; i < file->markNum; i++) {
            bits = MARK_BITS(&mark[i]);
            if (bits & ~(u64)MARK_BEGIN) {
                if ((old > 0 && now >= mark[i].from && old < mark[i].from) ||
                    (old <= 0 && now >= mark[i].from && mark[i].from >= old)) {
                    if (num < POSE_MARKS) {
                        for (j = 0; j < num; j++) {
                            if (attack->mark[j] == bits) {
                                attack->markNodes[j] |= mark[i].nodes;
                                break;
                            }
                        }
                        if (j == num) {
                            attack->mark[num] = bits;
                            attack->markNodes[num] = mark[i].nodes;
                            num++;
                        }
                    }
                }
            }
        }
        attack->markNum = num;
        if (CharaMotion_HasMark(chara, MARK_NODE)) {
            attack->node = NodeMask_GetNode(CharaMotion_GetMarkNodes(chara, MARK_NODE));
        }
    }
}
#else
/* PIC_TIME, which only this function uses */
__asm__(".section .lit4\n"
        ".globl D_00386E84\nD_00386E84: .word 0x3C888888\n"
        ".section .text");
INCLUDE_ASM("asm/nonmatchings/battle/chara_pose", CharaMotion_UpdateMarks);
#endif

/* `isFromStart`: 0 keeps the time, up to the end of the new one. */
void CharaMotion_Set(PoseChara *chara, s32 id, u8 isFromStart) {
    CharaMotion *motion = &chara->motion;
    s32 size[4];

    motion->file = CharaMotion_Unpack(chara, chara->motionBuf, id, size);
    if (motion->file != NULL) {
        motion->id = id;
        motion->end = motion->file->end;
        if (isFromStart) {
            motion->time = 0.0f;
            motion->oldTime = 0.0f;
        } else {
            if (motion->time > motion->end) {
                motion->time = motion->end;
            }
            if (motion->oldTime > motion->end) {
                motion->oldTime = motion->end;
            }
        }
        memset(motion->key, 0, sizeof(motion->key));
        if (chara->isBorrowed) {
            CharaMotion_Fit(chara, motion->file);
        }
    }
}

void CharaMotion_SetMix(PoseChara *chara, s32 id) {
    CharaMotion *motion = &chara->motion;
    s32 size[4];

    motion->mixFile = CharaMotion_Unpack(chara, chara->mixBuf, id, size);
    if (motion->mixFile != NULL) {
        motion->mixId = id;
        motion->mixEnd = motion->mixFile->end;
        memset(motion->mixKey, 0, sizeof(motion->mixKey));
        if (chara->isBorrowed) {
            CharaMotion_Fit(chara, motion->mixFile);
        }
    }
}

/* A motion of another fighter. */
void CharaMotion_Borrow(PoseChara *chara, PoseChara *other, s32 id) {
    CharaMotion *motion = &chara->motion;
    u8 *buf = chara->motionBuf;
    s32 size[4];

    func_002B24C8(other->files.motion[id], buf, size);
    motion->file = (MotionFile *)buf;
    chara->attack.node = 3;
    if (motion->file != NULL) {
        motion->id = id;
        motion->end = motion->file->end;
        motion->time = 0.0f;
        motion->oldTime = 0.0f;
        memset(motion->key, 0, sizeof(motion->key));
        CharaMotion_FitChara(chara, other);
    }
}

/* The second motion takes the place of the first one. */
void CharaMotion_UseMix(PoseChara *chara) {
    CharaMotion *motion = &chara->motion;

    motion->file = motion->mixFile;
    motion->id = motion->mixId;
    motion->end = motion->mixEnd;
    memset(motion->key, 0, sizeof(motion->key));
}

s32 CharaMotion_HasMark(PoseChara *chara, u64 mark) {
    PoseAttack *attack = &chara->attack;
    u64 bits = 0;
    s32 i;

    for (i = 0; i < attack->markNum; i++) {
        bits |= attack->mark[i] & mark;
    }
    return bits != 0;
}

/* The parts of the body it is for, one bit for each. */
s32 CharaMotion_GetMarkNodes(PoseChara *chara, u64 mark) {
    PoseAttack *attack = &chara->attack;
    s32 nodes = 0;
    s32 i;

    for (i = 0; i < attack->markNum; i++) {
        if (attack->mark[i] & mark) {
            nodes |= attack->markNodes[i];
        }
    }
    return nodes;
}

/* From a part's bit to its number. */
s32 NodeMask_GetNode(s32 mask) {
    if (mask & 0x1) {
        return 3;
    }
    if (mask & 0x2) {
        return 4;
    }
    if (mask & 0x4) {
        return 10;
    }
    if (mask & 0x8) {
        return 11;
    }
    if (mask & 0x40) {
        return 19;
    }
    if (mask & 0x80) {
        return 20;
    }
    if (mask & 0x100) {
        return 21;
    }
    if (mask & 0x10) {
        return 14;
    }
    if (mask & 0x20) {
        return 15;
    }
    if (mask & 0x200) {
        return 33;
    }
    if (mask & 0x400) {
        return 34;
    }
    if (mask & 0x800) {
        return 35;
    }
    if (mask & 0x1000) {
        return 46;
    }
    if (mask & 0x2000) {
        return 64;
    }
    if (mask & 0x4000) {
        return 65;
    }
    if (mask & 0x8000) {
        return 0;
    }
    if (mask & 0x10000) {
        return 31;
    }
    if (mask & 0x20000) {
        return 45;
    }
    if (mask & 0x40000) {
        return 54;
    }
    return 0;
}

/* `which` 0: the motion, 1: the one mixed into it. `what` 0, 1: time of the first and the last such mark, 2: their
   number, 3, 4: parts of the first and the last one. */
s32 CharaMotion_GetMark(PoseChara *chara, u64 marks, s32 which, s32 what) {
    CharaMotion *motion = &chara->motion;
    MotionFile *file = NULL;
    MotionMark *mark;
    s32 first = -1;
    s32 last = -1;
    s32 firstNodes = 0;
    s32 lastNodes = 0;
    s32 num = 0;
    s32 i;

    if (which == 0) {
        file = motion->file;
    }
    if (which == 1) {
        file = motion->mixFile;
    }
    if (file == NULL) {
        return 0;
    }
    mark = file->mark;
    for (i = 0; i < file->markNum; i++) {
        if (MARK_BITS(&mark[i]) & marks) {
            if (first < 0) {
                first = mark[i].from;
                firstNodes = mark[i].nodes;
            }
            last = mark[i].from;
            lastNodes = mark[i].nodes;
            num++;
        }
    }
    switch (what) {
        case 0:
            return first;
        case 1:
            return last;
        case 2:
            return num;
        case 3:
            return firstNodes;
        case 4:
            return lastNodes;
    }
    return 0;
}

/* A motion that is used as it was loaded. */
void CharaMotion_SetLoaded(PoseChara *chara, s32 id) {
    CharaMotion *motion = &chara->motion;

    if (id >= MODEL_MOTIONS) {
        motion->file = (MotionFile *)chara->files.motion[id];
    } else {
        motion->file = (MotionFile *)chara->files.motion[id];
    }
    if (motion->file != NULL) {
        motion->id = id;
        motion->end = motion->file->end;
        motion->time = 0.0f;
        motion->oldTime = 0.0f;
        memset(motion->key, 0, sizeof(motion->key));
    }
}

/* `isExtra`: one of the eight in the model's own file. */
void CharaMotion_Play(PoseChara *chara, s32 id, s32 mode, u8 isFromStart, u8 isExtra) {
    CharaMotion *motion = &chara->motion;

    if (isExtra == 1) {
        if (id >= 8) {
            return;
        }
        if (id < 0) {
            return;
        }
        motion->file = (MotionFile *)chara->files.unk708[id];
    } else {
        motion->file = (MotionFile *)chara->files.motion[id];
    }
    if (motion->file != NULL) {
        motion->id = id;
        motion->end = motion->file->end;
        if (isFromStart) {
            motion->time = 0.0f;
            motion->oldTime = 0.0f;
        } else {
            if (motion->time > motion->end) {
                motion->time = motion->end;
            }
            if (motion->oldTime > motion->end) {
                motion->oldTime = motion->end;
            }
        }
        memset(motion->key, 0, sizeof(motion->key));
        motion->mode = mode;
    }
}

void CharaMotion_SetMode(PoseChara *chara, s32 mode) {
    chara->motion.mode = mode;
}

void CharaMotion_Step(PoseChara *chara) {
    CharaMotion *motion = &chara->motion;

    switch (motion->mode) {
        case MOTION_STOP:
            break;
        case MOTION_ONCE:
            motion->oldTime = motion->time;
            motion->time += motion->speed;
            if (motion->time >= motion->end) {
                motion->time = motion->end;
                motion->mode = MOTION_STOP;
            }
            break;
        case MOTION_LOOP:
            motion->oldTime = motion->time;
            motion->time += motion->speed;
            if (motion->time >= motion->end) {
                motion->time = 0.0f;
            }
            break;
    }
}

#define SCENE_MOTIONS 50

u8 SceneMotion_GetFlags(s32 motion) {
    if (motion >= SCENE_MOTIONS - 1) {
        return 0;
    }
    return POSE_WORK->still[motion];
}

/* The motions of a scene's model: some stay in place, others begin at 0. */
void SceneMotion_FixAll(PoseChara *chara) {
    s32 i;

    for (i = 0; i < SCENE_MOTIONS; i++) {
        MotionFile *file = (MotionFile *)chara->files.motion[i];

        if (file != NULL) {
            if (SceneMotion_GetFlags(i) & 1) {
                MotionFile_ClearMove(file, 1, 1, 1);
            }
            if (SceneMotion_GetFlags(i) & 2) {
                MotionFile_MoveToStart(file);
            }
        }
    }
}

void CharaMotion_SetSpeed(PoseChara *chara, f32 speed) {
    chara->motion.speed = speed;
}

/* The sphere against the stage of this picture and that of the last one change places. */
void PoseBody_SwapSphere(PoseBody *body) {
    s32 current = body->current;
    s32 last = current ^ 1;

    body->sphere = &body->stage[current];
    body->oldSphere = &body->stage[last];
    body->current = last;
}

/* The box goes where the matrix says. */
void PoseObb_Place(PoseObb *obb, VuMtx mtx) {
    sceVu0CopyMatrix(obb->mtx, mtx);
    obb->axis[0][0] = obb->mtx[0][0];
    obb->axis[0][1] = obb->mtx[0][1];
    obb->axis[0][2] = obb->mtx[0][2];
    obb->axis[1][0] = obb->mtx[1][0];
    obb->axis[1][1] = obb->mtx[1][1];
    obb->axis[1][2] = obb->mtx[1][2];
    obb->axis[2][0] = obb->mtx[2][0];
    obb->axis[2][1] = obb->mtx[2][1];
    obb->axis[2][2] = obb->mtx[2][2];
    obb->center[0] = obb->mtx[3][0];
    obb->center[1] = obb->mtx[3][1];
    obb->center[2] = obb->mtx[3][2];
    sceVu0ApplyMatrix(obb->point[0], obb->mtx, obb->corner[0]);
    sceVu0ApplyMatrix(obb->point[1], obb->mtx, obb->corner[1]);
    sceVu0ApplyMatrix(obb->point[2], obb->mtx, obb->corner[2]);
    sceVu0ApplyMatrix(obb->point[3], obb->mtx, obb->corner[3]);
    sceVu0ApplyMatrix(obb->point[4], obb->mtx, obb->corner[4]);
    sceVu0ApplyMatrix(obb->point[5], obb->mtx, obb->corner[5]);
    sceVu0ApplyMatrix(obb->point[6], obb->mtx, obb->corner[6]);
    sceVu0ApplyMatrix(obb->point[7], obb->mtx, obb->corner[7]);
}

void PoseSphere_SetPos(ColSphere *sphere, f32 *pos) {
    sceVu0CopyVector(sphere->pos, pos);
}

#define NODE_HEAD 17 /* guess */

/* The sphere against the stage: around the first part, between the head and the ground. */
void PoseBody_PlaceSphere(PoseChara *chara, PoseBody *body) {
    ColSphere *sphere = body->sphere;
    PoseNode *node = CharaModel_GetNode(chara, 0);

    if (node != NULL) {
        f32 y = node->mtx[3][1];

        sceVu0CopyVector(sphere->pos, node->mtx[3]);
        node = CharaModel_GetNode(chara, NODE_HEAD);
        if (node != NULL) {
            f32 radius = ((PoseSize *)chara->files.unk93C)->radius;

            if (radius < 0.0f) {
                f32 twice = body->radius * 2.0f;

                sphere->radius = twice;
                sphere->radiusSq = twice * twice;
            } else {
                sphere->radius = radius;
                sphere->radiusSq = radius * radius;
            }
            sphere->pos[1] = node->mtx[3][1] - 2.2f;
            if (sphere->pos[1] + sphere->radius > y) {
                sphere->pos[1] = y - sphere->radius - 2.2f;
            }
        }
    }
}

/* The shapes of the parts go where the parts are, and two boxes around all of them. */
void PoseBody_PlaceShapes(PoseBody *body) {
    PoseShape *shape = body->shape;
    ColBox *box = &body->box;
    ColBox *moveBox = &body->moveBox;
    ColBox_Clear(box);
    ColBox_Clear(moveBox);
    for (;; shape++) {
        VuVec offset;
        VuVec pos;
        VuMtx mtx;

        sceVu0SubVector(offset, shape->center, shape->part->boxPos);
        func_0029DEB8(pos, shape->node->mtx, offset);
        sceVu0CopyMatrix(mtx, shape->node->mtx);
        sceVu0CopyVector(mtx[3], pos);
        PoseObb_Place(&shape->obb, mtx);
        PoseSphere_SetPos(&shape->sphere, mtx[3]);
        ColBox_AddPointW1(box, shape->obb.point[0]);
        ColBox_AddPointW1(box, shape->obb.point[1]);
        ColBox_AddPointW1(box, shape->obb.point[2]);
        ColBox_AddPointW1(box, shape->obb.point[3]);
        ColBox_AddPointW1(box, shape->obb.point[4]);
        ColBox_AddPointW1(box, shape->obb.point[5]);
        ColBox_AddPointW1(box, shape->obb.point[6]);
        ColBox_AddPointW1(box, shape->obb.point[7]);
        ColBox_AddSphere(moveBox, &shape->sphere);
        if (shape->flags & 1) {
            break;
        }
    }
}

void PoseBody_PlaceDrawBox(PoseChara *chara) {
    CharaPose_MakeDrawBox(chara);
}

/* The shapes from the model's file. */
void PoseBody_Init(PoseChara *chara) {
    PoseBody *body = &chara->body;
    ModelFiles *files = &chara->files;

    memset(body, 0, sizeof(PoseBody));
    body->unkBC[0] = files->data->unk10[0];
    body->unkBC[1] = files->data->unk10[1];
    body->unkBC[2] = files->data->unk10[2];
    body->radius = files->data->unk10[3];
    if (chara->files.unk728 != NULL) {
        PoseShape *shape;

        body->height = ((PoseShapeFile *)files->unk728)->radius;
        body->stageRadius = 4.1f;
        body->shape = ((PoseShapeFile *)files->unk728)->shape;
        shape = body->shape;
        while (1) {
            shape->node = CharaModel_GetNode(chara, shape->id);
            shape->part = CharaModel_FindPart(chara, shape->id);
            if (shape->flags & 1) {
                break;
            }
            shape++;
        }
        {
            s32 current = body->current;

            body->current ^= 1;
            body->sphere = &body->stage[current];
        }
    }
}

/* `kind` 0: the sphere against the stage, 1: the shapes of the parts, 2: the box for drawing. */
void PoseBody_Place(PoseChara *chara, s32 kind) {
    if (chara->files.unk728 == NULL) {
        return;
    }
    {
        switch (kind) {
            case 0:
                PoseBody_PlaceSphere(chara, &chara->body);
                break;
            case 1:
                PoseBody_PlaceShapes(&chara->body);
                break;
            case 2:
                PoseBody_PlaceDrawBox(chara);
                break;
        }
    }
}

void PoseChara_SwapSphere(PoseChara *chara) {
    PoseBody_SwapSphere(&chara->body);
}

/* The box around the boxes of all parts of the model. */
void CharaPose_MakeDrawBox(PoseChara *chara) {
    PosePart *part = (PosePart *)chara->files.mesh;
    PoseBody *body = &chara->body;

    ColBox_Clear(&body->drawBox);
    while (1) {
        if (part->hasBox) {
            PoseNode *node = CharaModel_GetNode(chara, part->id);
            VuVec offset;
            VuVec pos;
            VuMtx mtx;
            PoseObb obb;

            sceVu0SubVector(offset, part->unk40, part->boxPos);
            func_0029DEB8(pos, node->mtx, offset);
            sceVu0CopyMatrix(mtx, node->mtx);
            sceVu0CopyVector(mtx[3], pos);
            obb.half[0] = part->half[0];
            obb.half[1] = part->half[1];
            obb.half[2] = part->half[2];
            obb.half[3] = 0.0f;
            obb.corner[0][0] = obb.half[0];
            obb.corner[0][1] = obb.half[1];
            obb.corner[0][2] = obb.half[2];
            obb.corner[0][3] = 1.0f;
            obb.corner[1][0] = -obb.half[0];
            obb.corner[1][1] = obb.half[1];
            obb.corner[1][2] = obb.half[2];
            obb.corner[1][3] = 1.0f;
            obb.corner[2][0] = obb.half[0];
            obb.corner[2][1] = -obb.half[1];
            obb.corner[2][2] = obb.half[2];
            obb.corner[2][3] = 1.0f;
            obb.corner[3][0] = -obb.half[0];
            obb.corner[3][1] = -obb.half[1];
            obb.corner[3][2] = obb.half[2];
            obb.corner[3][3] = 1.0f;
            obb.corner[4][0] = obb.half[0];
            obb.corner[4][1] = obb.half[1];
            obb.corner[4][2] = -obb.half[2];
            obb.corner[4][3] = 1.0f;
            obb.corner[5][0] = -obb.half[0];
            obb.corner[5][1] = obb.half[1];
            obb.corner[5][2] = -obb.half[2];
            obb.corner[5][3] = 1.0f;
            obb.corner[6][0] = obb.half[0];
            obb.corner[6][1] = -obb.half[1];
            obb.corner[6][2] = -obb.half[2];
            obb.corner[6][3] = 1.0f;
            obb.corner[7][0] = -obb.half[0];
            obb.corner[7][1] = -obb.half[1];
            obb.corner[7][2] = -obb.half[2];
            obb.corner[7][3] = 1.0f;
            sceVu0ApplyMatrix(obb.point[0], mtx, obb.corner[0]);
            sceVu0ApplyMatrix(obb.point[1], mtx, obb.corner[1]);
            sceVu0ApplyMatrix(obb.point[2], mtx, obb.corner[2]);
            sceVu0ApplyMatrix(obb.point[3], mtx, obb.corner[3]);
            sceVu0ApplyMatrix(obb.point[4], mtx, obb.corner[4]);
            sceVu0ApplyMatrix(obb.point[5], mtx, obb.corner[5]);
            sceVu0ApplyMatrix(obb.point[6], mtx, obb.corner[6]);
            sceVu0ApplyMatrix(obb.point[7], mtx, obb.corner[7]);
            ColBox_AddPointW1(&body->drawBox, obb.point[0]);
            ColBox_AddPointW1(&body->drawBox, obb.point[1]);
            ColBox_AddPointW1(&body->drawBox, obb.point[2]);
            ColBox_AddPointW1(&body->drawBox, obb.point[3]);
            ColBox_AddPointW1(&body->drawBox, obb.point[4]);
            ColBox_AddPointW1(&body->drawBox, obb.point[5]);
            ColBox_AddPointW1(&body->drawBox, obb.point[6]);
            ColBox_AddPointW1(&body->drawBox, obb.point[7]);
        }
        if (part->isLast) {
            break;
        }
        part = NEXT_PART(part);
    }
}

void PoseChara_ResetSphere(PoseChara *chara) {
    PoseBody *body = &chara->body;
    s32 current = body->current;

    body->oldSphere = NULL;
    body->current ^= 1;
    body->sphere = &body->stage[current];
}

void PoseChara_SetSpherePos(PoseChara *chara, f32 *pos) {
    sceVu0CopyVector(chara->body.sphere->pos, pos);
}

#define PART_TURN_A 2 /* the parts whose turn comes from PoseTurn too */
#define PART_TURN_B 0x2E
#define PART_TURN_C 0x2F
#define PART_JAW 0x31

/* The matrix of a part from its turn. */
void CharaPose_MakeTurn(PoseChara *chara, VuMtx out, PoseNode *node, PoseTurn *turn) {
    VuVec angle;

    switch ((u32)node->id) {
        case PART_TURN_A:
            Quat_Mul(angle, turn->turn[0], node->turn);
            break;
        case PART_TURN_B:
            Quat_Slerp(angle, node->turn, turn->turn[1], turn->rate[0]);
            break;
        case PART_TURN_C:
            Quat_Slerp(angle, node->turn, turn->turn[2], turn->rate[1]);
            break;
        case PART_JAW:
            if (CharaFace_IsJawMoving(chara)) {
                Quat_FromEuler(angle, chara->addTurn);
            } else {
                sceVu0CopyVector(angle, node->turn);
            }
            break;
        default:
            sceVu0CopyVector(angle, node->turn);
            break;
    }
    Quat_ToMtx(out, angle);
}

#define POSE_PI 3.1415926f

/* The matrix of the model from its place and angle. */
void CharaPose_MakeMatrix(PoseChara *chara) {
    PoseCoord *coord = &chara->coord;
    f32 scale = coord->scale;
    s32 isTurned = func_00325098(chara->coord.angle, chara->coord.oldAngle, sizeof(VuVec)) != 0;

    chara->coord.pos[3] = 1.0f;
    chara->coord.angle[3] = 0.0f;
    sceVu0CopyVector(chara->coord.oldPos, chara->coord.pos);
    sceVu0CopyVector(chara->coord.oldAngle, chara->coord.angle);
    coord->oldAngle[1] += POSE_PI;
    if (coord->oldAngle[1] > POSE_PI) {
        coord->oldAngle[1] -= 2.0f * POSE_PI;
    }
    func_0029C8A8();
    func_0029D2D8(chara->coord.oldPos, chara->coord.oldAngle);
    func_0029D5E0(scale, scale, scale);
    func_0029D5B0(chara->coord.mtx);
    sceVu0InversMatrix(chara->coord.inverse, chara->coord.mtx);
    chara->coord.old.isOn = ~isTurned;
}

void CharaPose_SetMatrix(PoseChara *chara, VuMtx mtx) {
    PoseCoord *coord = &chara->coord;

    sceVu0CopyMatrix(coord->mtx, mtx);
    sceVu0InversMatrix(coord->inverse, coord->mtx);
    chara->coord.old.isOn = 0;
}

/* The turn of part 1 as an angle. */
void CharaPose_SetWaist(PoseChara *chara, f32 *angle) {
    VuVec turn;
    PoseNode *node;

    Quat_FromEuler(turn, angle);
    node = CharaModel_GetNode(chara, 1);
    sceVu0CopyVector(node->turn, turn);
    node->flags &= ~1;
}

/* Keeps where the parts are in the space of the model, or against the place of the first part. */
void CharaPose_KeepRest(PoseChara *chara, u8 isRelative) {
    PosePart *part = (PosePart *)chara->files.mesh;
    PoseCoord *coord = &chara->coord;
    VuVec start;

    if (isRelative) {
        sceVu0CopyVector(start, CharaModel_GetNode(chara, part->id)->pos);
    } else {
        sceVu0CopyVector(start, D_00344BE0);
    }
    while (1) {
        PoseNode *node = CharaModel_GetNode(chara, part->id);

        sceVu0ApplyMatrix(node->restPos, coord->inverse, node->mtx[3]);
        sceVu0SubVector(node->restPos, node->restPos, start);
        if (part->isLast) {
            break;
        }
        part = NEXT_PART(part);
    }
}

/* How far the part is from there. */
void CharaPose_GetMove(PoseChara *chara, f32 *out, s32 id) {
    PoseNode *node = CharaModel_GetNode(chara, id);
    VuVec pos;

    if (node == NULL) {
        sceVu0CopyVector(out, D_00344BE0);
    } else {
        sceVu0ApplyMatrix(pos, chara->coord.inverse, node->mtx[3]);
        sceVu0SubVector(out, pos, node->restPos);
        out[3] = 1.0f;
    }
}

/* The matrices of all parts. One that did not turn, below others that did not, is only moved. */
void CharaPose_MakeNodes(PoseChara *chara) {
    PosePart *part = (PosePart *)chara->files.mesh;
    PoseCoord *coord = &chara->coord;
    s32 depth = 0;
    PoseTurn *turn = &chara->turn;
    u32 mask;
    VuVec move;
    VuMtx mtx;

    sceVu0SubVector(move, chara->coord.oldPos, chara->coord.old.pos);
    func_0029D540();
    func_0029C8A8();
    func_0029D5C8(chara->coord.mtx);
    mask = chara->coord.old.isOn != 0;
    while (1) {
        PoseNode *node = CharaModel_GetNode(chara, part->id);
        s32 isKept = 0;

        depth++;
        func_0029D548();
        mask &= ~(1 << depth);
        if ((node->flags & 1) && (mask & (1 << (depth - 1)))) {
            mask |= 1 << depth;
            isKept = 1;
        }
        func_0029D5B0(node->unk40);
        if (isKept) {
            node->mtx[3][0] += move[0];
            node->mtx[3][1] += move[1];
            node->mtx[3][2] += move[2];
        } else {
            CharaPose_MakeTurn(chara, mtx, node, turn);
            mtx[3][0] = node->pos[0];
            mtx[3][1] = node->pos[1];
            mtx[3][2] = node->pos[2];
            sceVu0MulMatrix(node->mtx, node->unk40, mtx);
        }
        func_0029D5C8(node->mtx);
        node->flags |= 1;
        if (part->popNum) {
            func_0029D580(part->popNum);
            depth -= part->popNum;
        }
        if (part->isLast) {
            break;
        }
        part = NEXT_PART(part);
    }
    sceVu0CopyVector(chara->coord.nodePos, CharaModel_GetNode(chara, 0)->mtx[3]);
    {
        PoseOld *old = &chara->coord.old;
        CharaMotion *motion = &chara->motion;

        sceVu0CopyMatrix(old->mtx, coord->mtx);
        sceVu0CopyVector(old->pos, coord->oldPos);
        sceVu0CopyVector(old->angle, coord->oldAngle);
        old->unk60 = motion->id;
        old->unk62 = motion->mixId;
        old->unk64 = motion->blend;
        old->unk68 = motion->mix;
        old->isOn = 1;
    }
}

/* The models of a scene, each picture. */
void SceneModel_UpdateAll(void) {
    s32 i;

    if (!(gBattle->flags & 0x100)) {
        for (i = 0; i < gCharaModels->modelNum; i++) {
            PoseChara *model = (PoseChara *)&gCharaModels->model[i];

            if (model->isUsed && !func_002ADF38(model)) {
                CharaPose_KeepRest(model, 0);
                CharaMotion_Step(model);
                CharaPose_Update(model);
                CharaMotion_UpdateMarks(model);
                CharaPose_MakeNodes(model);
                CharaSway_Update(model);
                CharaPose_MakeNodes(model);
                CharaPose_MakeDrawBox(model);
            }
        }
    }
}
