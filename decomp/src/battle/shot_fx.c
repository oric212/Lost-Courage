#include "include_asm.h"
#include "common.h"
#include "battle/battle_scene.h"
#include "battle/shot_fx.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/*
 * The pictures of the attacks: loads them for a slot, decides for each part when it appears and ends, and hands it to
 * the module that draws its sort. Also follows the points of the fighter where an attack begins and ends.
 */

#define PI 3.1415927f
#define TWO_PI 6.2831853f
#define RAND_RANGE 2147483600.0f

#define PERCENT 0.01f

#define NODES_ENDED 0x1000

typedef struct {
    VuVec pos;
    s32 color[4]; /* 0x10 */
    f32 rate; /* 0x20 */
    f32 radius;
    f32 size;
    f32 unk2C;
    f32 unk30;
    s32 unk34;
    s32 unk38;
    s32 side;
    s32 unk40;
    s32 unk44;
    s32 unk48;
    s32 unk4C;
    u8 unk50;
} GlowParam; /* 0x60 */

typedef struct {
    VuVec pos;
    VuVec color;
    f32 size; /* 0x20 */
    s32 unk24;
    s32 time;
    s32 side;
    s32 unk30;
} FlareParam; /* 0x40 */

typedef struct {
    u8 unk0;
    s32 side;
    s32 unk8;
    void *file;
    void *tex; /* 0x10 */
} BodyParam; /* 0x14 */

typedef struct {
    s32 side;
    s32 unk4;
    s32 unk8;
    f32 size;
    VuVec pos; /* 0x10 */
    VuVec dir;
    void *tex; /* 0x30 */
    void *fileA;
    void *fileB;
} Fx1Param; /* 0x40 */

typedef struct {
    u8 unk0;
    s32 side;
    s32 unk8;
    f32 size;
    VuVec pos; /* 0x10 */
    VuVec dir;
    s32 unk30;
    void *tex;
    void *fileA;
    void *fileB;
} Fx2Param; /* 0x40 */

typedef struct {
    s32 side;
    f32 size;
    VuVec pos; /* 0x10 */
    VuVec dir;
    s32 unk30;
    void *tex;
    void *fileA;
    void *fileB;
} Fx3Param; /* 0x40 */

typedef struct {
    f32 rate;
    f32 size;
    VuVec pos; /* 0x10 */
    VuVec dir;
    s32 unk30;
    void *tex;
    void *fileA;
    void *fileB;
    s32 side; /* 0x40 */
} Fx4Param; /* 0x50 */

typedef struct {
    void *fileA;
    void *fileB;
    void *tex;
    VuVec pos; /* 0x10 */
    VuVec dir;
    f32 size; /* 0x30 */
    f32 rate;
    s32 side;
} Fx6Param; /* 0x40 */

typedef struct {
    s32 side;
    s32 unk4;
    f32 rate;
    f32 size;
    VuVec pos; /* 0x10 */
    VuVec dir;
    s32 unk30;
    void *tex;
    void *fileA;
    void *fileB;
} Fx7Param; /* 0x40 */

typedef struct {
    void *fileA;
    void *fileB;
    void *tex;
    VuVec pos; /* 0x10 */
    VuVec prevPos;
    VuVec from; /* 0x30 */
    VuVec dir;
    f32 size; /* 0x50 */
    f32 rate;
    s32 unk58;
    s32 side;
} Fx12Param; /* 0x60 */

typedef struct {
    void *tex;
    void *fileA;
    void *fileB;
    VuVec pos; /* 0x10 */
    VuVec dir;
    f32 rate; /* 0x30 */
    f32 size;
    s32 unk38;
    s32 side;
    u8 unk40;
} Fx14Param; /* 0x50 */

void func_00181758(void **body);
void func_00181760(void **body, BodyParam *param);
void func_001817A8(void **body, s32 time);
void func_001817D0(void **body);
void func_001817F8(void **body, f32 *pos);
void func_00181828(void **body, f32 size);
void * func_0018BA90(Fx12Param *param);
void func_0018BAD0(void *task);
void func_0018BB10(void *task);
void func_0018BB50(void *task, f32 *pos);
void func_0018BDE0(void *task, f32 *pos);
void func_0018BE48(void *task, f32 *pos);
void func_0018BF08(void *task, f32 size);
void func_0018BFD8(void *task, u8 time);
void func_0018C020(void *task, u8 time);
void func_0018C068(void *task);
void func_0018C0B0(void *task, s32 isOn);
s32 func_0018C0F0(void *task);
void * func_0018E030(Fx6Param *param);
void func_0018E098(void *task);
void func_0018E1A8(void *task, f32 *pos);
void func_0018E2F8(void *task, f32 *dir);
void func_0018E350(void *task, f32 size);
void func_0018E480(void *task, u8 time);
void func_0018E4C8(void *task, u8 time);
s32 func_0018E558(void *task);
void func_0018E5E0(void *task, s32 isOn);
void * func_00190510(Fx6Param *param);
void func_00190570(void *task);
void func_00190680(void *task, f32 *pos);
void func_001907D0(void *task, f32 *dir);
void func_00190828(void *task, f32 size);
void func_00190958(void *task, u8 time);
void func_001909A0(void *task, u8 time);
void func_00190A30(void *task, s32 isOn);
s32 func_00190A70(void *task);
void * func_00194D18(Fx4Param *param);
void func_00194D90(void *task);
void func_00194DE0(void *task);
s32 func_00194E30(void *task);
void func_00194E70(void *task, f32 *pos);
void func_00194EC8(void *task, f32 *pos);
void func_00194F60(void *task, f32 size);
void func_00194FA8(void *task, f32 *dir);
s32 func_00195098(void *task, f32 time);
s32 func_001950E0(void *task, f32 time);
void func_00195180(void *task);
void func_001951D0(void *task, s32 isOn);
void * func_001A4818(Fx3Param *param);
void func_001A4888(void *task);
void func_001A48C0(void *task);
s32 func_001A48F8(void *task);
void func_001A4920(void *task, f32 *pos);
void func_001A4968(void *task, f32 *dir);
void func_001A4A20(void *task, f32 size);
s32 func_001A4A58(void *task, f32 time);
void func_001A4A90(void *task, f32 time);
void func_001A4B20(void *task, s32 isOn);
void * func_001B3378(Fx7Param *param);
void func_001B33E8(void *task);
void func_001B3440(void *task);
s32 func_001B3498(void *task);
void func_001B34E0(void *task, f32 *pos);
void func_001B3538(void *task, f32 *pos);
void func_001B3630(void *task, f32 size);
s32 func_001B3678(void *task, u8 arg1);
s32 func_001B36E8(void *task, f32 time);
s32 func_001B3730(void *task, f32 time);
void func_001B37D0(void *task);
void func_001B3828(void *task, s32 isOn);
void *func_001B3880(GlowParam *param);
void func_001B38F0(void *task, f32 *pos);
void func_001B3970(void *task);
void func_001B39D0(void *task, s32 isOn);
s32 func_001B3A28(void *task);
void *func_001B3C98(GlowParam *param);
void *func_001B5550(FlareParam *param);
void func_001B55C8(void *task, f32 *pos);
void func_001B5630(void *task);
void * func_001BC440(Fx4Param *param);
void func_001BC4B8(void *task);
void func_001BC508(void *task);
s32 func_001BC558(void *task);
void func_001BC598(void *task, f32 *pos);
void func_001BC5F0(void *task, f32 *pos);
void func_001BC778(void *task, f32 *dir);
void func_001BC840(void *task, f32 size);
s32 func_001BC888(void *task, f32 time);
s32 func_001BC8D0(void *task, f32 time);
void func_001BC970(void *task);
void func_001BC9C0(void *task, s32 isOn);
void func_001BCA90(void *task, s32 isOn);
void func_001BCAE0(void *task, s32 isOn);
void * func_001C08B8(Fx4Param *param);
void func_001C0930(void *task);
void func_001C0980(void *task);
s32 func_001C09D0(void *task);
void func_001C0A10(void *task, f32 *pos);
void func_001C0A68(void *task, f32 *dir);
void func_001C0B30(void *task, f32 size);
s32 func_001C0B78(void *task, f32 time);
s32 func_001C0BC0(void *task, f32 time);
void func_001C0C08(void *task, s32 side);
void func_001C0C60(void *task, s32 isOn);
void * func_001C7150(Fx2Param *param);
void func_001C71C0(void *task);
void func_001C71F0(void *task);
s32 func_001C7250(void *task);
void func_001C7290(void *task, f32 *pos);
void func_001C72E8(void *task, f32 *from, s32 isJump);
void func_001C73A0(void *task, f32 size);
void func_001C7438(void *task, u8 time);
void func_001C74F8(void *task, s32 arg1);
void * func_001CC978(Fx1Param *param);
void func_001CC9E8(void *task);
void func_001CCA38(void *task);
s32 func_001CCA88(void *task);
void func_001CCAC8(void *task, f32 *pos);
void func_001CCB20(void *task, f32 *dir);
void func_001CCB90(void *task, f32 size);
s32 func_001CCBD8(void *task, f32 time);
s32 func_001CCC20(void *task, f32 time);
void func_001CCCC0(void *task);
void func_001CCD10(void *task, s32 isOn);
void func_001E7070(s32 *model);
void func_001E7078(s32 *model);
void func_001E70B0(s32 *model, void *file, f32 scale, s32 arg2, s32 arg3, s32 type, f32 *pos, FxTexC *tex, s32 side);
s32 func_001E7178(s32 *model);
void func_001E71D8(s32 *model, s32 time);
void func_001E7208(s32 *model, s32 isOn);
void func_001E7238(s32 *model, f32 *pos);
void func_001E7268(s32 *model, f32 scale);
void func_001E72F8(s32 *model, f32 *dir);
void * func_001EB7F0(Fx14Param *param);
void func_001EB830(void *task);
void func_001EB880(void *task);
void func_001EB8D0(void *task, f32 *pos);
void func_001EB930(void *task, f32 *pos);
void func_001EB9C0(void *task, f32 *dir);
void func_001EBA20(void *task, f32 size);
void func_001EBAB8(void *task, f32 time);
void func_001EBB00(void *task, f32 time);
void func_001EBB48(void *task);

void func_001F3E78(FxTexA *tex, void *file);
void func_001F3F28(FxTexB *tex, void *file);
void func_001F3FD8(FxTexD *tex, void *file);
s32 func_001F4588(void);
void func_0020D408(s32 side, s32 value);
f32 func_0030D610(f32 x); /* arc sine (guess) */

static inline s32 ShotNodes_Has(ShotNodes *nodes, s32 bit) {
    return nodes->flags & (1 << bit);
}

static inline s32 ShotNodes_HasPoint(ShotNodes *nodes, s32 bit) {
    return nodes->pointFlags & (1 << bit);
}

/* Takes several files in a row out of the attack's file. */
void ShotFx_GetFiles(ShotSlot *slot, void **out, s32 num, s32 first) {
    s32 i;

    for (i = 0; i < num; i++) {
        out[i] = BtlScene_GetPackEntry(slot->file, first++);
    }
}

void ShotFx_FreeFiles(void **file, s32 num) {
}

/* Loads what the slot's attack needs; gives the number of the first file after it. */
s32 ShotFx_Load(ShotSlot *slot, ShotFxGroup *group) {
    s32 file = 5;
    s32 i;

    group->slot = slot;
    group->sort = (ShotFxSort *)BtlScene_GetPackEntry(slot->file, 4);
    if (group->sort[0].num) {
        file = 7;
        group->fx0.texFile = BtlScene_GetPackEntry(slot->file, 5);
        func_001F3E78(&group->fx0.tex, group->fx0.texFile);
        group->fx0File = BtlScene_GetPackEntry(slot->file, 6);
    }
    if (group->sort[1].num) {
        group->fx1.texFile = BtlScene_GetPackEntry(slot->file, file++);
        func_001F3FD8(&group->fx1.tex, group->fx1.texFile);
        for (i = 0; i < group->sort[1].num; i++) {
            group->fx1A[i] = BtlScene_GetPackEntry(slot->file, file++);
            group->fx1B[i] = BtlScene_GetPackEntry(slot->file, file++);
        }
    }
    if (group->sort[2].num) {
        group->fx2.texFile = BtlScene_GetPackEntry(slot->file, file++);
        func_001F3FD8(&group->fx2.tex, group->fx2.texFile);
        group->fx2A = BtlScene_GetPackEntry(slot->file, file++);
        group->fx2B = BtlScene_GetPackEntry(slot->file, file++);
    }
    if (group->sort[3].num) {
        group->fx3.texFile = BtlScene_GetPackEntry(slot->file, file++);
        func_001F3FD8(&group->fx3.tex, group->fx3.texFile);
        group->fx3A = BtlScene_GetPackEntry(slot->file, file++);
        group->fx3B = BtlScene_GetPackEntry(slot->file, file++);
    }
    if (group->sort[4].num) {
        group->fx4.texFile = BtlScene_GetPackEntry(slot->file, file++);
        func_001F3DC8((TexSet *)&group->fx4.tex, group->fx4.texFile);
        for (i = 0; i < group->sort[4].num; i++) {
            group->fx4A[i] = BtlScene_GetPackEntry(slot->file, file++);
            group->fx4B[i] = BtlScene_GetPackEntry(slot->file, file++);
        }
    }
    if (group->sort[5].num) {
        for (i = 0; i < group->sort[5].texNum; i++) {
            group->fx5.tex[i].file = BtlScene_GetPackEntry(slot->file, file++);
            func_001F3DC8((TexSet *)&group->fx5.tex[i].tex, group->fx5.tex[i].file);
        }
        for (i = 0; i < group->sort[5].num; i++) {
            group->fx5.file[i] = BtlScene_GetPackEntry(slot->file, file++);
        }
    }
    if (group->sort[6].num) {
        group->fx6.texFile = BtlScene_GetPackEntry(slot->file, file++);
        func_001F3F28(&group->fx6.tex, group->fx6.texFile);
        for (i = 0; i < group->sort[6].num; i++) {
            group->fx6A[i] = BtlScene_GetPackEntry(slot->file, file++);
            group->fx6B[i] = BtlScene_GetPackEntry(slot->file, file++);
        }
    }
    if (group->sort[7].num) {
        group->fx7.texFile = BtlScene_GetPackEntry(slot->file, file++);
        func_001F3FD8(&group->fx7.tex, group->fx7.texFile);
        for (i = 0; i < group->sort[7].num; i++) {
            group->fx7A[i] = BtlScene_GetPackEntry(slot->file, file++);
            group->fx7B[i] = BtlScene_GetPackEntry(slot->file, file++);
        }
    }
    if (group->sort[9].num) {
        group->fx9.texFile = BtlScene_GetPackEntry(slot->file, file++);
        func_001F3F28(&group->fx9.tex, group->fx9.texFile);
        for (i = 0; i < group->sort[6].num; i++) {
            group->fx9A[i] = BtlScene_GetPackEntry(slot->file, file++);
            group->fx9B[i] = BtlScene_GetPackEntry(slot->file, file++);
        }
    }
    if (group->sort[10].num) {
        group->fx10.texFile = BtlScene_GetPackEntry(slot->file, file++);
        func_001F3FD8(&group->fx10.tex, group->fx10.texFile);
        for (i = 0; i < group->sort[10].num; i++) {
            group->fx10A[i] = BtlScene_GetPackEntry(slot->file, file++);
            group->fx10B[i] = BtlScene_GetPackEntry(slot->file, file++);
        }
    }
    if (group->sort[11].num) {
        group->fx11.texFile = BtlScene_GetPackEntry(slot->file, file++);
        func_001F3FD8(&group->fx11.tex, group->fx11.texFile);
        for (i = 0; i < group->sort[11].num; i++) {
            group->fx11A[i] = BtlScene_GetPackEntry(slot->file, file++);
            group->fx11B[i] = BtlScene_GetPackEntry(slot->file, file++);
        }
    }
    if (group->sort[12].num) {
        group->fx12.texFile = BtlScene_GetPackEntry(slot->file, file++);
        func_001F3FD8(&group->fx12.tex, group->fx12.texFile);
        for (i = 0; i < group->sort[12].num; i++) {
            group->fx12A[i] = BtlScene_GetPackEntry(slot->file, file++);
            group->fx12B[i] = BtlScene_GetPackEntry(slot->file, file++);
        }
    }
    if (group->sort[13].num) {
        group->fx13.texFile = BtlScene_GetPackEntry(slot->file, file++);
        func_001F3FD8(&group->fx13.tex, group->fx13.texFile);
        for (i = 0; i < group->sort[13].num; i++) {
            group->fx13A[i] = BtlScene_GetPackEntry(slot->file, file++);
            group->fx13B[i] = BtlScene_GetPackEntry(slot->file, file++);
        }
    }
    if (group->sort[14].num) {
        group->fx14.texFile = BtlScene_GetPackEntry(slot->file, file++);
        func_001F3FD8(&group->fx14.tex, group->fx14.texFile);
        for (i = 0; i < group->sort[14].num; i++) {
            group->fx14A[i] = BtlScene_GetPackEntry(slot->file, file++);
            group->fx14B[i] = BtlScene_GetPackEntry(slot->file, file++);
        }
    }
    return file;
}

void ShotFx_Unload(ShotFxGroup *group) {
}

/* The textures have to be sent again. */
void ShotFx_ResetTex(ShotFxGroup *group) {
    s32 i;

    if (group->sort[0].num && group->sort[0].texNum) {
        group->fx0.tex.isSent = 0;
    }
    if (group->sort[1].num && group->sort[1].texNum) {
        group->fx1.tex.isSent = 0;
    }
    if (group->sort[2].num && group->sort[2].texNum) {
        group->fx2.tex.isSent = 0;
    }
    if (group->sort[3].num && group->sort[3].texNum) {
        group->fx3.tex.isSent = 0;
    }
    if (group->sort[4].num && group->sort[4].texNum) {
        group->fx4.tex.isSent = 0;
    }
    if (group->sort[5].num) {
        for (i = 0; i < group->sort[5].texNum; i++) {
            group->fx5.tex[i].tex.isSent = 0;
        }
    }
    if (group->sort[6].num && group->sort[6].texNum) {
        group->fx6.tex.isSent = 0;
    }
    if (group->sort[7].num && group->sort[7].texNum) {
        group->fx7.tex.isSent = 0;
    }
    if (group->sort[10].num && group->sort[10].texNum) {
        group->fx10.tex.isSent = 0;
    }
    if (group->sort[11].num && group->sort[11].texNum) {
        group->fx11.tex.isSent = 0;
    }
    if (group->sort[12].num && group->sort[12].texNum) {
        group->fx12.tex.isSent = 0;
    }
    if (group->sort[13].num && group->sort[13].texNum) {
        group->fx13.tex.isSent = 0;
    }
    if (group->sort[14].num && group->sort[14].texNum) {
        group->fx14.tex.isSent = 0;
    }
}

u8 ShotFx_GetSpread(ShotFxGroup *group) {
    return group->sort[0].spread;
}

void ShotFx_Init(ShotFxGroup *group, ShotFx *fx) {
    ShotSlot *slot = group->slot;
    s32 i;
    s32 j;
    s32 k;

    for (i = 0; i < SHOT_FX_SORT_NUM; i++) {
        for (j = 0; j < group->sort[i].num; j++) {
            fx->shown[i][j] = 0;
        }
    }
    for (j = 0; j < group->sort[5].num; j++) {
        fx->unk80[j] = 0.0f;
        fx->unkA0[j] = 0.0f;
    }
    for (j = 0; j < group->sort[5].num; j++) {
        fx->startSize[j] = 1.0f;
    }
    fx->scale = group->sort[0].hitScale * PERCENT;
    if (slot->def->flags & 1) {
        if (fx->scale <= 0.0f) {
            fx->scale = 10.0f;
        }
    }
    for (k = 0; k < 2; k++) {
        ShotFxSet *set = &fx->set[k];

        for (i = 0; i < SHOT_FX_SORT_NUM; i++) {
            for (j = 0; j < group->sort[i].num; j++) {
                set->scale[i][j] = group->sort[i].part[j].scale;
            }
        }
        for (j = 0; j < 8; j++) {
            set->fx8[j].kind = -1;
            set->fx8[j].task = NULL;
        }
        if (group->sort[0].num) {
            func_00181758(&set->fx0);
        }
        for (j = 0; j < 8; j++) {
            set->fx1[j] = NULL;
        }
        set->fx2 = NULL;
        set->fx3 = NULL;
        for (j = 0; j < 8; j++) {
            set->fx4[j] = NULL;
        }
        for (j = 0; j < 7; j++) {
            func_001E7070(&set->fx5[j]);
        }
        for (j = 0; j < 5; j++) {
            set->fx6[j] = NULL;
        }
        for (j = 0; j < 5; j++) {
            set->fx7[j] = NULL;
        }
        for (j = 0; j < 5; j++) {
            set->fx9[j] = NULL;
        }
        for (j = 0; j < 8; j++) {
            set->fx10[j] = NULL;
        }
        for (j = 0; j < 8; j++) {
            set->fx11[j] = NULL;
        }
        for (j = 0; j < 4; j++) {
            set->fx12[j] = NULL;
        }
        for (j = 0; j < 8; j++) {
            set->fx13[j] = NULL;
        }
        for (j = 0; j < 4; j++) {
            set->fx14[j] = NULL;
        }
    }
}

void ShotFx_Term(ShotFxGroup *group, ShotFx *fx) {
    s32 i;
    s32 j;

    for (i = 0; i < 2; i++) {
        ShotFxSet *set = &fx->set[i];

        if (group->sort[0].num) {
            func_001817D0(&set->fx0);
        }
        for (j = 0; j < group->sort[5].num; j++) {
            func_001E7078(&set->fx5[j]);
        }
    }
}

/* What a part has to do in this picture (FX_*). */
s32 ShotFx_GetAction(s32 side, ShotFxGroup *group, ShotFx *fx, s32 sort, s32 part, s32 isHit, s32 isOver) {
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
    return ShotFx_FindAction(side, group, fx, sort, part, isHit, isOver, events);
}

s32 ShotFx_FindAction(s32 side, ShotFxGroup *group, ShotFx *fx, s32 sort, s32 part, s32 isHit, s32 isOver, s32 events) {
    s32 what = 0;
    ShotFxSort *s = &group->sort[sort];

    for (; !isOver;) {
        if (events & 2) {
            if (s->part[part].start == 0) {
                what = FX_BEGIN;
            }
        }
        if (events & 0x4) {
            if (s->part[part].start == 2) {
                what |= FX_BEGIN;
            }
            if (s->part[part].end == 2) {
                what |= FX_END;
            }
        }
        if (events & 0x10) {
            if (s->part[part].start == 4) {
                what |= FX_BEGIN;
            }
            if (s->part[part].end == 4) {
                what |= FX_END;
            }
        }
        if (events & 0x20) {
            if (s->part[part].start == 5) {
                what |= FX_BEGIN;
            }
            if (s->part[part].end == 5) {
                what |= FX_END;
            }
        }
        if (events & 0x40) {
            if (s->part[part].start == 1) {
                what |= FX_BEGIN;
            }
            if (s->part[part].end == 1) {
                what |= FX_END;
            }
        }
        break;
    }
    if (isOver) {
        what = FX_END;
        goto skip;
    }
    if (isHit) {
        if (s->part[part].start == SHOT_FX_ON_HIT) {
            what |= FX_BEGIN;
        } else if (sort == 5) {
            if (!(s->part[part].flags & 0x10)) {
                what |= FX_END;
            }
        } else {
            what |= FX_END;
        }
    }
skip:
    if (fx->shown[sort][part] & 2) {
        what &= ~FX_BEGIN;
    }
    if (fx->shown[sort][part] & 4) {
        what &= ~FX_END;
    }
    if (s->part[part].flags & 2) {
        what &= ~FX_MOVE;
    } else if (fx->shown[sort][part] & 2) {
        if (s->part[part].start != SHOT_FX_ON_HIT) {
            what |= FX_MOVE;
        }
    }
    if ((fx->shown[sort][part] & 2) && !(fx->shown[sort][part] & 4)) {
        what |= FX_SIZE;
    }
    if ((fx->shown[sort][part] & 2) && !(fx->shown[sort][part] & 4)) {
        if (s->part[part].kind == 2) {
            what |= FX_TURN;
        }
    }
    return what;
}

/* The same in the picture in which the shot is held up. */
#ifdef NON_MATCHING
s32 ShotFx_GetHitAction(ShotFxGroup *group, ShotFx *fx, s32 sort, s32 part) {
    ShotFxSort *s = &group->sort[sort];
    s32 shown = fx->shown[sort][part];
    s32 what = 0;

    if (shown & 2) {
        if (!(shown & 4)) {
            if (sort != 2) {
                what = s->part[part].kind == 2 ? FX_MOVE | FX_JUMP : 0;
            }
        }
    }
    return what;
}
#else
INCLUDE_ASM("asm/nonmatchings/battle/shot_fx", ShotFx_GetHitAction);
#endif

/* Glowing balls (sort 8). */
void ShotFx_Update8(ShotSlot *slot, ShotFxPart *part, ShotFxSet *set, s32 idx, s32 what, s32 side, f32 rate, f32 size,
                    f32 *pos, f32 scale) {
    f32 x = part->ofs * PERCENT;
    f32 y = part->ofsB * PERCENT;
    GlowParam param;

    switch (part->type) {
    case 0:
        if (what & FX_BEGIN) {
            param = (GlowParam){ { 0.0f }, { 0xC0, 0xC0, 0xC0, 0x70 }, rate, scale * 100.0f, size, x * scale,
                     y * scale, 1,
                                 part->unk14, side, 1, 0, (f32)part->fadeIn, (f32)part->fadeOut, 0 };
            if (part->start == SHOT_FX_ON_HIT) {
                param.unk50 = 1;
            }
            Vec4_Copy(param.pos, pos);
            set->fx8[idx].task = func_001B3880(&param);
            func_001B39D0(set->fx8[idx].task, 1);
            set->fx8[idx].kind = 0;
        }
        if (what & (FX_MOVE | FX_END)) {
            func_001B38F0(set->fx8[idx].task, pos);
        }
        if (what & FX_END) {
            func_001B3970(set->fx8[idx].task);
            set->fx8[idx].task = NULL;
        }
        break;
    case 1: {
        GlowParam param;

        if (what & FX_BEGIN) {
            param = (GlowParam){ { 0.0f, 0.0f, 0.0f, 1.0f }, { 0x80, 0x80, 0x80, 0x80 }, rate, scale * 800.0f, 2.0f,
                                 x * scale, y * scale, 3, part->unk14, side, 1, 1, (f32)part->fadeIn,
                                 (f32)part->fadeOut, 1 };
            Vec4_Copy(param.pos, pos);
            set->fx8[idx].task = func_001B3C98(&param);
            func_001B39D0(set->fx8[idx].task, 1);
            set->fx8[idx].kind = 1;
        }
        if (what & (FX_MOVE | FX_END)) {
            func_001B38F0(set->fx8[idx].task, pos);
        }
        if (what & FX_END) {
            func_001B3970(set->fx8[idx].task);
            set->fx8[idx].task = NULL;
        }
        break;
    }
    case 2: {
        if (what & FX_BEGIN) {
            VuVec color = { 128.0f, 128.0f, 128.0f, 128.0f };
            s32 time = rate * 30.0f;
            FlareParam param = { { 0.0f }, { 0.0f }, size, 1, time, side, 1 };

            Vec4_Copy(param.pos, pos);
            Vec4_Copy(param.color, color);
            set->fx8[idx].task = func_001B5550(&param);
        }
        if (what & (FX_MOVE | FX_END)) {
            func_001B55C8(set->fx8[idx].task, pos);
        }
        if (what & FX_END) {
            func_001B5630(set->fx8[idx].task);
            set->fx8[idx].task = NULL;
        }
        break;
    }
    }
}

void ShotFx_Update0(ShotFxGroup *group, ShotFxPart *part, void *file, void **body, s32 what, s32 side, f32 rate,
                    f32 size, f32 *pos) {
    if (what & FX_BEGIN) {
        BodyParam param;

        param = (BodyParam){ 1, side, part->texIdx, file, &group->fx0.tex };
        func_00181760(body, &param);
        func_00181828(body, size);
        func_001817F8(body, pos);
    }
    if (what & (FX_MOVE | FX_END)) {
        func_001817F8(body, pos);
    }
    if (what & FX_SIZE) {
        func_00181828(body, size);
    }
    if (what & FX_END) {
        func_001817A8(body, part->fadeOut);
    }
}

void ShotFx_Update1(ShotFxGroup *group, ShotFxPart *part, void *fileA, void *fileB, void **task, s32 what, s32 side,
                    f32 rate, f32 size, f32 *pos, f32 scale, f32 *dir) {
    VuVec at;

    if ((what & FX_BEGIN) && *task == NULL) {
        Fx1Param param;

        param = (Fx1Param){ side, part->texIdx, 0, size, { 0.0f }, { 0.0f }, &group->fx1.tex, fileA, fileB };
        Vec3_ScaleAdd(param.pos, dir, part->ofs * PERCENT * scale, pos);
        param.pos[3] = 1.0f;
        Vec4_Copy(param.dir, dir);
        *task = func_001CC978(&param);
        func_001CCBD8(*task, part->fadeIn);
        func_001CCC20(*task, part->fadeOut);
        if (part->flags & 0x20) {
            func_001CCCC0(*task);
        }
        func_001CCD10(*task, 1);
    }
    if (*task != NULL) {
        if (what & FX_MOVE) {
            Vec3_ScaleAdd(at, dir, part->ofs * PERCENT * scale, pos);
            at[3] = 1.0f;
            func_001CCAC8(*task, at);
        }
        if (what & FX_SIZE) {
            func_001CCB90(*task, size);
        }
        if (what & FX_TURN) {
            func_001CCB20(*task, dir);
        }
        if (what & FX_FREE) {
            func_001CCA38(*task);
            *task = NULL;
        } else if (what & FX_END) {
            func_001CC9E8(*task);
        }
    }
}

void ShotFx_Update2(ShotFxGroup *group, ShotFxPart *part, void *fileA, void *fileB, void **task, s32 what, s32 side,
                    f32 rate, f32 size, f32 *pos, f32 *from, f32 *dir, s32 arg) {
    VuVec at;

    Vec3_ScaleAdd(at, dir, 1.0f, pos);
    if ((what & FX_BEGIN) && *task == NULL) {
        Fx2Param param;

        param = (Fx2Param){ 1, side, 0, size, { 0.0f }, { 0.0f }, part->texIdx, &group->fx2.tex, fileA, fileB };
        Vec4_Copy(param.dir, dir);
        Vec4_Copy(param.pos, at);
        *task = func_001C7150(&param);
        func_001C74F8(*task, arg);
        func_001C7438(*task, part->fadeOut);
    }
    if (*task != NULL) {
        if (what & FX_MOVE) {
            s32 isJump;

            if (what & FX_JUMP) {
                isJump = 1;
            } else {
                isJump = 0;
            }
            func_001C7290(*task, at);
            func_001C72E8(*task, from, isJump);
        }
        if (what & FX_SIZE) {
            func_001C73A0(*task, size);
        }
        if (what & FX_FREE) {
            func_001C71F0(*task);
            *task = NULL;
        } else if (what & FX_END) {
            func_001C71C0(*task);
        }
    }
}

void ShotFx_Update3(ShotFxGroup *group, ShotFxPart *part, void *fileA, void *fileB, void **task, s32 what, s32 side,
                    f32 rate, f32 *pos, f32 scale, f32 size, f32 *dir) {
    VuVec at;

    if ((what & FX_BEGIN) && *task == NULL) {
        Fx3Param param;

        param = (Fx3Param){ side, size, { 0.0f }, { 0.0f }, part->texIdx, &group->fx3.tex, fileA, fileB };
        Vec4_Copy(param.pos, pos);
        Vec4_Copy(param.dir, dir);
        *task = func_001A4818(&param);
        func_001A4A58(*task, part->fadeIn);
        func_001A4A90(*task, part->fadeOut);
        func_001A4B20(*task, 1);
    }
    if (*task != NULL) {
        if (what & FX_MOVE) {
            Vec3_ScaleAdd(at, dir, part->ofs * PERCENT * scale + 1.0f, pos);
            at[3] = 1.0f;
            func_001A4920(*task, at);
        }
        if (what & FX_SIZE) {
            func_001A4A20(*task, size);
        }
        if (what & FX_TURN) {
            func_001A4968(*task, dir);
        }
        if (what & FX_FREE) {
            func_001A48C0(*task);
            *task = NULL;
        } else if (what & FX_END) {
            func_001A4888(*task);
        }
    }
}

void ShotFx_Update4(ShotFxGroup *group, ShotFxPart *part, void *fileA, void *fileB, void **task, s32 what, s32 side,
                    f32 rate, f32 size, f32 *pos, f32 *dir) {
    if ((what & FX_BEGIN) && *task == NULL) {
        Fx4Param param;

        param = (Fx4Param){ rate, size, { 0.0f }, { 0.0f }, part->texIdx, &group->fx4.tex, fileA, fileB, side };
        Vec4_Copy(param.pos, pos);
        Vec4_Copy(param.dir, dir);
        if (part->dirMode == 1) {
            Vec3_Scale(param.dir, param.dir, -1.0f);
        }
        *task = func_001C08B8(&param);
        func_001C0B78(*task, part->fadeIn);
        func_001C0BC0(*task, part->fadeOut);
        if (part->flags & 0x20) {
            func_001C0C08(*task, side);
        }
        func_001C0C60(*task, 1);
    }
    if (*task != NULL) {
        if (what & FX_MOVE) {
            func_001C0A10(*task, pos);
        }
        if (what & FX_SIZE) {
            func_001C0B30(*task, size);
        }
        if (what & FX_TURN) {
            func_001C0A68(*task, dir);
        }
        if (what & FX_FREE) {
            func_001C0980(*task);
            *task = NULL;
        } else if (what & FX_END) {
            func_001C0930(*task);
        }
    }
}

/* Models (sort 5). */
void ShotFx_Update5(ShotFxGroup *group, ShotFxPart *part, void *file, s32 *model, s32 what, s32 side,
                    f32 rate, f32 startSize, f32 *pos, f32 size, f32 scale, f32 *dir, f32 *curScale) {
    VuVec at;

    if ((what & FX_BEGIN) && *model == 0) {
        s32 texIdx = part->texIdx;

        Vec3_ScaleAdd(at, dir, part->ofs * PERCENT * size, pos);
        at[3] = 1.0f;
        func_001E70B0(model, file, scale, 0, 0, part->type, at, &group->fx5.tex[texIdx].tex, side);
        func_001E72F8(model, dir);
        func_001E7208(model, 1);
        *curScale = 1.0f;
    }
    if (*model != 0) {
        if (what & FX_MOVE) {
            Vec3_ScaleAdd(at, dir, part->ofs * PERCENT * size, pos);
            at[3] = 1.0f;
            func_001E7238(model, at);
        }
        if (what & FX_SIZE) {
            f32 grow = part->grow / part->scale;

            func_001E7268(model, *curScale * (size / startSize));
            *curScale += grow * size;
        }
        if (what & FX_TURN) {
            func_001E72F8(model, dir);
        }
        if (what & FX_END) {
            func_001E71D8(model, part->fadeOut);
        }
    }
}

void ShotFx_Update6(ShotFxGroup *group, ShotFxPart *part, void *fileA, void *fileB, void **task, s32 what, s32 side,
                    f32 rate, f32 size, f32 *pos, f32 *dir) {
    if ((what & FX_BEGIN) && *task == NULL) {
        Fx6Param param = { fileA, fileB, &group->fx6.tex, { 0.0f }, { 0.0f }, size, rate, side };

        Vec4_Copy(param.dir, dir);
        Vec4_Copy(param.pos, pos);
        *task = func_0018E030(&param);
        func_0018E480(*task, part->fadeIn);
        func_0018E4C8(*task, part->fadeOut);
        func_0018E5E0(*task, 1);
    }
    if (*task != NULL) {
        if (what & FX_MOVE) {
            func_0018E1A8(*task, pos);
        }
        if (what & FX_SIZE) {
            func_0018E350(*task, size);
        }
        if (what & FX_TURN) {
            func_0018E2F8(*task, dir);
        }
        if (what & FX_END) {
            func_0018E098(*task);
        }
    }
}

void ShotFx_Update9(ShotFxGroup *group, ShotFxPart *part, void *fileA, void *fileB, void **task, s32 what, s32 side,
                    f32 rate, f32 size, f32 *pos, f32 *dir) {
    if ((what & FX_BEGIN) && *task == NULL) {
        Fx6Param param = { fileA, fileB, &group->fx9.tex, { 0.0f }, { 0.0f }, size, rate, side };

        Vec4_Copy(param.dir, dir);
        Vec4_Copy(param.pos, pos);
        *task = func_00190510(&param);
        func_00190958(*task, part->fadeIn);
        func_001909A0(*task, part->fadeOut);
        func_00190A30(*task, 1);
    }
    if (*task != NULL) {
        if (what & FX_MOVE) {
            func_00190680(*task, pos);
        }
        if (what & FX_SIZE) {
            func_00190828(*task, size);
        }
        if (what & FX_TURN) {
            func_001907D0(*task, dir);
        }
        if (what & FX_END) {
            func_00190570(*task);
        }
    }
}

void ShotFx_Update7(ShotFxGroup *group, ShotFxPart *part, void *fileA, void *fileB, void **task, s32 what, s32 side,
                    f32 rate, f32 size, s32 arg, f32 *pos, f32 scale, f32 *dir) {
    VuVec at;

    if ((what & FX_BEGIN) && *task == NULL) {
        Fx7Param param;

        param = (Fx7Param){ side, arg, rate, size, { 0.0f }, { 0.0f }, part->texIdx, &group->fx7.tex, fileA, fileB };
        Vec4_Copy(param.dir, dir);
        Vec3_ScaleAdd(at, dir, part->ofs * PERCENT * scale, pos);
        at[3] = 1.0f;
        Vec4_Copy(param.pos, at);
        *task = func_001B3378(&param);
        func_001B3678(*task, part->unk14);
        func_001B36E8(*task, part->fadeIn);
        func_001B3730(*task, part->fadeOut);
        if (part->flags & 0x20) {
            func_001B37D0(*task);
        }
        func_001B3828(*task, 1);
    }
    if (*task != NULL) {
        if (what & FX_MOVE) {
            Vec3_ScaleAdd(at, dir, part->ofs * PERCENT * scale, pos);
            at[3] = 1.0f;
            if (what & FX_JUMP) {
                func_001B3538(*task, at);
            } else {
                func_001B34E0(*task, at);
            }
        }
        if (what & FX_SIZE) {
            func_001B3630(*task, size);
        }
        if (what & FX_FREE) {
            func_001B3440(*task);
            *task = NULL;
        } else if (what & FX_END) {
            func_001B33E8(*task);
        }
    }
}

void ShotFx_Update10(ShotFxPart *part, ShotFxTexD *fx, void *fileA, void *fileB, void **task, s32 what, s32 side,
                     f32 rate, f32 size, f32 *pos, f32 scale, f32 *dir) {
    VuVec at;

    if ((what & FX_BEGIN) && *task == NULL) {
        Fx4Param param;

        param = (Fx4Param){ rate, size, { 0.0f }, { 0.0f }, part->texIdx, &fx->tex, fileA, fileB, side };
        Vec3_ScaleAdd(param.pos, dir, part->ofs * PERCENT * scale, pos);
        param.pos[3] = 1.0f;
        Vec4_Copy(param.dir, dir);
        *task = func_001BC440(&param);
        func_001BC888(*task, part->fadeIn);
        func_001BC8D0(*task, part->fadeOut);
        if (part->flags & 0x20) {
            func_001BC970(*task);
        }
        if (what & 0x80) {
            func_001BC9C0(*task, 1);
        }
        func_001BCA90(*task, 1);
        if (func_001F4588()) {
            func_001BCAE0(*task, 1);
        }
    }
    if (*task != NULL) {
        if (what & FX_MOVE) {
            Vec3_ScaleAdd(at, dir, part->ofs * PERCENT * scale, pos);
            at[3] = 1.0f;
            if (what & FX_JUMP) {
                func_001BC5F0(*task, at);
            } else {
                func_001BC598(*task, at);
            }
        }
        if (what & FX_SIZE) {
            func_001BC840(*task, size);
        }
        if (what & FX_TURN) {
            func_001BC778(*task, dir);
        }
        if (what & FX_FREE) {
            func_001BC508(*task);
            *task = NULL;
        } else if (what & FX_END) {
            func_001BC4B8(*task);
        }
    }
}

void ShotFx_Update12(ShotFxGroup *group, ShotFxPart *part, void *fileA, void *fileB, void **task, s32 what, s32 side,
                     f32 rate, f32 size, f32 *pos, f32 *from, f32 *dir) {
    if ((what & FX_BEGIN) && *task == NULL) {
        Fx12Param param;

        param = (Fx12Param){ fileA, fileB, &group->fx12.tex, { 0.0f }, { 0.0f }, { 0.0f }, { 0.0f }, size, rate,
                 part->texIdx, side };
        Vec4_Copy(param.dir, dir);
        Vec4_Copy(param.pos, pos);
        Vec4_Copy(param.prevPos, pos);
        Vec4_Copy(param.from, from);
        *task = func_0018BA90(&param);
        func_0018BFD8(*task, part->fadeIn);
        func_0018C020(*task, part->fadeOut);
        if (part->flags & 0x20) {
            func_0018C068(*task);
        }
        func_0018C0B0(*task, 1);
    }
    if (*task != NULL) {
        if (what & FX_MOVE) {
            func_0018BB50(*task, pos);
            func_0018BDE0(*task, pos);
            func_0018BE48(*task, from);
        }
        if (what & FX_SIZE) {
            func_0018BF08(*task, size);
        }
        if (what & FX_FREE) {
            func_0018BB10(*task);
            *task = NULL;
        } else if (what & FX_END) {
            func_0018BAD0(*task);
        }
    }
}

void ShotFx_Update13(ShotFxPart *part, ShotFxTexD *fx, void *fileA, void *fileB, void **task, s32 what, s32 side,
                     f32 rate, f32 size, f32 *pos, f32 scale, f32 *dir) {
    VuVec at;

    if ((what & FX_BEGIN) && *task == NULL) {
        Fx4Param param;

        param = (Fx4Param){ rate, size, { 0.0f }, { 0.0f }, part->texIdx, &fx->tex, fileA, fileB, side };
        Vec3_ScaleAdd(param.pos, dir, part->ofs * PERCENT * scale, pos);
        param.pos[3] = 1.0f;
        Vec4_Copy(param.dir, dir);
        *task = func_00194D18(&param);
        func_00195098(*task, part->fadeIn);
        func_001950E0(*task, part->fadeOut);
        if (part->flags & 0x20) {
            func_00195180(*task);
        }
        func_001951D0(*task, 1);
    }
    if (*task != NULL) {
        if (what & FX_MOVE) {
            Vec3_ScaleAdd(at, dir, part->ofs * PERCENT * scale, pos);
            at[3] = 1.0f;
            if (what & FX_JUMP) {
                func_00194EC8(*task, at);
            } else {
                func_00194E70(*task, at);
            }
        }
        if (what & FX_SIZE) {
            func_00194F60(*task, size);
        }
        if (what & FX_TURN) {
            func_00194FA8(*task, dir);
        }
        if (what & FX_FREE) {
            func_00194DE0(*task);
            *task = NULL;
        } else if (what & FX_END) {
            func_00194D90(*task);
        }
    }
}

void ShotFx_Update14(ShotFxPart *part, ShotFxTexD *fx, void *fileA, void *fileB, void **task, s32 what, s32 side,
                     f32 rate, f32 size, f32 *pos, f32 scale, f32 *dir) {
    VuVec at;

    if ((what & FX_BEGIN) && *task == NULL) {
        Fx14Param param;

        param = (Fx14Param){ &fx->tex, fileA, fileB, { 0.0f }, { 0.0f }, rate, size, part->texIdx, side, 1 };
        Vec3_ScaleAdd(param.pos, dir, part->ofs * PERCENT * scale, pos);
        param.pos[3] = 1.0f;
        Vec4_Copy(param.dir, dir);
        *task = func_001EB7F0(&param);
        func_001EBAB8(*task, part->fadeIn);
        func_001EBB00(*task, part->fadeOut);
        if (part->flags & 0x20) {
            func_001EBB48(*task);
        }
    }
    if (*task != NULL) {
        if (what & FX_MOVE) {
            Vec3_ScaleAdd(at, dir, part->ofs * PERCENT * scale, pos);
            at[3] = 1.0f;
            if (what & FX_JUMP) {
                func_001EB930(*task, at);
            } else {
                func_001EB8D0(*task, at);
            }
        }
        if (what & FX_SIZE) {
            func_001EBA20(*task, size);
        }
        if (what & FX_TURN) {
            func_001EB9C0(*task, dir);
        }
        if (what & FX_FREE) {
            func_001EB880(*task);
            *task = NULL;
        } else if (what & FX_END) {
            func_001EB830(*task);
        }
    }
}

/* Does with a part of a shot's picture what has to be done in this picture (FX_*). */
void ShotFx_UpdatePart(ShotSlot *slot, ShotFxGroup *group, ShotFx *fx, ShotNodes *nodes, f32 *pos, f32 *dir, s32 sort,
                       s32 idx, f32 size, s32 idxB, s32 what) {
    VuVec at;
    VuVec ofs;
    VuVec way;
    VuVec up;
    ShotDef *def = slot->def;
    ShotFxSort *s = &group->sort[sort];
    ShotFxPart *part = &s->part[idx];
    s32 lineOfKind[6] = { 0, 1, -1, 5, 3, 4 };
    s32 i;
    s32 num = 1;
    s32 line = lineOfKind[part->kind];
    s32 side = slot->req.side;
    f32 rate = part->rate;
    s32 action = what;

    switch (part->dirMode) {
    case 0:
        Vec4_Copy(way, dir);
        break;
    case 1:
        Vec4_Copy(way, dir);
        Vec3_Scale(way, way, -1.0f);
        break;
    case 2:
        Vec4_Set(up, 0.0f, 1.0f, 0.0f, 1.0f);
        if (dir[1] == -1.0f) {
            Vec4_Set(up, 0.0f, 0.0f, 1.0f, 1.0f);
        }
        Vec3_Cross(way, dir, up);
        Vec3_Cross(way, dir, way);
        break;
    case 3:
        Vec4_Set(up, 0.0f, 1.0f, 0.0f, 1.0f);
        if (dir[1] == -1.0f) {
            Vec4_Set(up, 0.0f, 0.0f, 1.0f, 1.0f);
        }
        Vec3_Cross(way, dir, up);
        Vec3_Cross(way, dir, way);
        Vec3_Scale(way, way, -1.0f);
        break;
    case 4:
        Vec4_Set(way, 0.0f, -1.0f, 0.0f, 1.0f);
        break;
    case 5:
        Vec4_Set(way, 0.0f, 1.0f, 0.0f, 1.0f);
        break;
    }
    if (what & FX_BEGIN) {
        if (!(fx->shown[sort][idx] & 2)) {
            if (part->start == SHOT_FX_ON_HIT) {
                if (part->end != 0) {
                    return;
                }
                if (part->rate <= 0.0f) {
                    return;
                }
                fx->shown[sort][idx] |= 1;
            }
            if (part->end == 0) {
                if (part->rate <= 0.0f) {
                    return;
                }
            }
        }
    }
    if (what & FX_END) {
        if (part->start == SHOT_FX_ON_HIT) {
            action = what & ~FX_END;
        }
    }
    if (ShotNodes_Has(nodes, line * 2 + 1)) {
        num = 2;
    }
    for (i = 0; i < num; i++) {
        ShotFxSet *set = &fx->set[i];
        f32 curSize = set->scale[sort][idx] * size;

        if (line >= 0) {
            if (part->flags & 8) {
                Vec4_Copy(at, nodes->point[line].pos);
            } else {
                Vec4_Copy(at, nodes->line[line].at[i].pos);
            }
        } else {
            Vec4_Copy(at, pos);
        }
        if (what & FX_BEGIN) {
            f32 radius;

            Vec4_Set(ofs, 0.0f, 0.0f, 0.0f, 1.0f);
            radius = part->scatter;
            if (radius > 0.0f) {
                VuMtx m;
                f32 pitch;
                f32 yaw;
                f32 angle = rand() / RAND_RANGE * TWO_PI;

                if (angle >= PI) {
                    angle -= TWO_PI;
                }
                radius *= PERCENT;
                Vec3_Set(ofs, 0.0f, radius * (rand() / RAND_RANGE), 0.0f);
                Mtx_StoreIdentity(m);
                Mtx_RotateZ(m, m, angle);
                Mtx_MulVec4(ofs, m, ofs);
                pitch = func_0030D610(-dir[1]);
                yaw = atan2f(dir[0], dir[2]);
                Mtx_StoreIdentity(m);
                Mtx_RotateX(m, m, pitch);
                Mtx_RotateY(m, m, yaw);
                Mtx_MulVec4(ofs, m, ofs);
                Vec3_Add(at, at, ofs);
            }
        }
        switch (sort) {
        case 8:
            ShotFx_Update8(slot, part, set, idxB, action, side, rate, curSize, at, size);
            break;
        case 0:
            ShotFx_Update0(group, part, group->fx0File, &set->fx0, action, side, rate, curSize, at);
            break;
        case 1:
            ShotFx_Update1(group, part, group->fx1A[idx], group->fx1B[idx], &set->fx1[idxB], action, side, rate,
                           curSize, at, size, way);
            break;
        case 2:
            ShotFx_Update2(group, part, group->fx2A, group->fx2B, &set->fx2, action, side, rate, curSize,
                           at, pos, way, slot->def->unkC);
            break;
        case 3:
            ShotFx_Update3(group, part, group->fx3A, group->fx3B, &set->fx3, action, side, rate, at, size, curSize, way);
            break;
        case 4:
            ShotFx_Update4(group, part, group->fx4A[idx], group->fx4B[idx], &set->fx4[idxB], action, side,
                           rate, curSize, at, way);
            break;
        case 5:
            if ((s->texSkip >> part->texIdx) & 1) {
                return;
            }
            ShotFx_Update5(group, part, group->fx5.file[idx], &set->fx5[idxB], action, side, rate, fx->startSize[idx],
                           at, size, curSize, way, &set->scale[sort][idxB]);
            break;
        case 6:
            ShotFx_Update6(group, part, group->fx6A[idx], group->fx6B[idx], &set->fx6[idxB], action, side,
                           rate, curSize, at, way);
            break;
        case 7:
            ShotFx_Update7(group, part, group->fx7A[idx], group->fx7B[idx], &set->fx7[idxB], action, side, rate,
                           curSize, def->unkC, at, size, way);
            break;
        case 9:
            ShotFx_Update9(group, part, group->fx9A[idx], group->fx9B[idx], &set->fx6[idxB], action, side,
                           rate, curSize, at, way);
            break;
        case 10:
            ShotFx_Update10(part, &group->fx10, group->fx10A[idx], group->fx10B[idx], &set->fx10[idxB], action, side,
                            rate, curSize, at, size, way);
            break;
        case 11:
            ShotFx_Update10(part, &group->fx11, group->fx11A[idx], group->fx11B[idx], &set->fx11[idxB], action, side,
                            rate, curSize, at, size, way);
            break;
        case 12:
            ShotFx_Update12(group, part, group->fx12A[idx], group->fx12B[idx], &set->fx12[idxB], action,
                            side, rate, curSize, at, pos, way);
            break;
        case 13:
            ShotFx_Update13(part, &group->fx13, group->fx13A[idx], group->fx13B[idx], &set->fx13[idxB], action, side,
                            rate, curSize, at, size, way);
            break;
        case 14:
            ShotFx_Update14(part, &group->fx14, group->fx14A[idx], group->fx14B[idx], &set->fx14[idxB], action, side,
                            rate, curSize, at, size, way);
            break;
        }
        if (sort != 5) {
            if (action & FX_SIZE) {
                set->scale[sort][idxB] += part->grow * size;
            }
        }
    }
    if (what & FX_BEGIN) {
        if (sort == 5) {
            fx->startSize[idx] = size;
        }
        fx->shown[sort][idx] |= 2;
        fx->shown[sort][idx] &= ~4;
    }
    if (what & FX_END) {
        fx->shown[sort][idx] |= 4;
    }
}

/* Forgets the parts that have ended. */
void ShotFx_CheckEnd(ShotFx *fx) {
    s32 i;
    s32 k;

    for (k = 0; k < 2; k++) {
        ShotFxSet *set = &fx->set[k];

        for (i = 0; i < 8; i++) {
            if (set->fx8[i].kind >= 0) {
                switch (set->fx8[i].kind) {
                case 0:
                case 1:
                    if (!func_001B3A28(set->fx8[i].task)) {
                        set->fx8[i].task = NULL;
                    }
                    break;
                }
            }
        }
        for (i = 0; i < 8; i++) {
            if (!func_001CCA88(set->fx1[i])) {
                set->fx1[i] = NULL;
            }
        }
        if (!func_001C7250(set->fx2)) {
            set->fx2 = NULL;
        }
        if (!func_001A48F8(set->fx3)) {
            set->fx3 = NULL;
        }
        for (i = 0; i < 8; i++) {
            if (!func_001C09D0(set->fx4[i])) {
                set->fx4[i] = NULL;
            }
        }
        for (i = 0; i < 7; i++) {
            func_001E7178(&set->fx5[i]);
        }
        for (i = 0; i < 5; i++) {
            if (!func_0018E558(set->fx6[i])) {
                set->fx6[i] = NULL;
            }
        }
        for (i = 0; i < 5; i++) {
            if (!func_001B3498(set->fx7[i])) {
                set->fx7[i] = NULL;
            }
        }
        for (i = 0; i < 5; i++) {
            if (!func_00190A70(set->fx9[i])) {
                set->fx9[i] = NULL;
            }
        }
        for (i = 0; i < 8; i++) {
            if (!func_001BC558(set->fx10[i])) {
                set->fx10[i] = NULL;
            }
        }
        for (i = 0; i < 8; i++) {
            if (!func_001BC558(set->fx11[i])) {
                set->fx11[i] = NULL;
            }
        }
        for (i = 0; i < 4; i++) {
            if (!func_0018C0F0(set->fx12[i])) {
                set->fx12[i] = NULL;
            }
        }
        for (i = 0; i < 8; i++) {
            if (!func_00194E30(set->fx13[i])) {
                set->fx13[i] = NULL;
            }
        }
    }
}

/* Is a model of the shot still to be seen? */
s32 ShotFx_IsShown(ShotFxGroup *group, ShotFx *fx) {
    s32 isShown = 0;
    s32 i;
    s32 k;

    for (k = 0; k < 2; k++) {
        ShotFxSet *set = &fx->set[k];

        for (i = 0; i < group->sort[5].num; i++) {
            if (set->fx5[i] != 0) {
                isShown = 1;
            }
        }
    }
    return isShown;
}

void ShotNodes_UpdateSide(s32 side, ShotNodes *nodes) {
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
    ShotNodes_Follow(side, nodes, events);
}

/* Notes at each event of the motion which points it names, and keeps their positions up to date. */
#ifdef NON_MATCHING
void ShotNodes_Follow(s32 side, ShotNodes *nodes, s32 events) {
    s32 bits[6] = { 2, 4, 8, 0x10, 0x20, 0x40 };
    s32 i;

    if (events & 0x80) {
        nodes->flags |= NODES_ENDED;
    }
    if (nodes->flags & NODES_ENDED) {
        return;
    }
    for (i = 0; i < 6; i++) {
        if (!ShotNodes_Has(nodes, i * 2)) {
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
        if (ShotNodes_Has(nodes, i * 2)) {
            func_00208DE8(side, nodes->line[i].at[0].pos, nodes->line[i].at[0].node);
        } else if (nodes->flags & 1) {
            func_00208DE8(side, nodes->line[i].at[0].pos, nodes->line[0].at[0].node);
        }
        if (ShotNodes_Has(nodes, i * 2 + 1)) {
            func_00208DE8(side, nodes->line[i].at[1].pos, nodes->line[i].at[1].node);
        } else if (nodes->flags & 1) {
            func_00208DE8(side, nodes->line[i].at[1].pos, nodes->line[0].at[0].node);
        }
    }
}
#else
const s32 D_0036E0C0[6] = { 2, 4, 8, 0x10, 0x20, 0x40 }; /* the bits of the function below */
INCLUDE_ASM("asm/nonmatchings/battle/shot_fx", ShotNodes_Follow);
#endif

void ShotNodes_Update(ShotSlot *slot, ShotNodes *nodes) {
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
    ShotNodes_FollowSlot(slot, nodes, events);
}

/* The same, but the attack's settings may name the points. */
void ShotNodes_FollowSlot(ShotSlot *slot, ShotNodes *nodes, s32 events) {
    s32 side = slot->req.side;
    s32 bits[6] = { 2, 4, 8, 0x10, 0x20, 0x40 };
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
                func_00208DE8(side, nodes->line[i].at[0].pos, nodes->line[i].at[0].node);
            } else if (nodes->flags & 1) {
                func_00208DE8(side, nodes->line[i].at[0].pos, nodes->line[0].at[0].node);
            }
            if (ShotNodes_Has(nodes, i * 2 + 1)) {
                func_00208DE8(side, nodes->line[i].at[1].pos, nodes->line[i].at[1].node);
            } else if (nodes->flags & 1) {
                func_00208DE8(side, nodes->line[i].at[1].pos, nodes->line[0].at[0].node);
            }
        }
    } else {
        ShotNodes_Follow(side, nodes, events);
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
                    func_00208DE8(side, nodes->point[i].pos, nodes->point[i].node);
                } else if (nodes->pointFlags & 1) {
                    func_00208DE8(side, nodes->point[i].pos, nodes->point[0].node);
                }
                if (ShotNodes_HasPoint(nodes, i)) {
                    func_00208DE8(side, nodes->point[i].pos, nodes->point[i].node);
                } else if (nodes->pointFlags & 1) {
                    func_00208DE8(side, nodes->point[i].pos, nodes->point[0].node);
                }
            }
        }
    }
}

/* The radius that hits grows with each picture. */
void ShotFx_GrowHit(ShotFxGroup *group, ShotFx *fx) {
    fx->scale += group->sort[0].hitGrow * PERCENT;
}

f32 ShotFx_GetHitScale(ShotFx *fx) {
    return fx->scale;
}

void ShotFx_TellFighter(s32 side, ShotSlot *slot) {
    s32 value = -1;

    if (slot->def->unk4 == 0) {
        if (Shot_TestBits(side, 2)) {
            if (slot->def->kind != 0x23) {
                value = 0;
            }
        }
        if (Shot_TestBits(side, 4)) {
            value = 1;
        }
    }
    if (value >= 0) {
        func_0020D408(side, value);
    }
}
