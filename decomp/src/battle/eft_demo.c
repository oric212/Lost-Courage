#include "common.h"
#include "battle/eft_task.h"
#include "battle/focus_lines.h"
#include "battle/shot.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/* The effects of the scenes that show an attack (guess): which side is shown, whom it aims at, the attacks to fire. */

#define DEMO_FIRST 0x28E
#define DEMO_LAST 0x297
#define DEMO_SHOT_MAX 10

#define DEMO_ON 0x2 /* gEftDemoFlags: one of these scenes runs */

/* An attack of a scene. */
typedef struct {
    EftClass *slotCls; /* prepares it */
    EftClass *shotCls; /* fires it */
    s32 demo;          /* the scene it belongs to */
} DemoShot; /* 0xC */

typedef struct {
    EftGroup *group;
    EftTask *slot[DEMO_SHOT_MAX];
    s32 side; /* 0x2C */
    s32 target[2]; /* of each side */
    u8 unk38[0xC];
    s32 flags; /* 0x44 */
    f32 blur;
    VuVec dir; /* 0x50 */
    EftTask *lines; /* 0x60 */
} EftDemoWork; /* 0x70 */

void StageFx_AddRingsLit(f32 *pos, f32 *dir, s32 side, f32 light);
void StageFx_AddSwirl(f32 *pos, f32 scale, s32 num, f32 sizeFrom, f32 sizeEnd);
void EftHeap_SetCur(s32 heap);
s32 EftHeap_GetCur(void);
void *EftHeap_Alloc(s32 heap, s32 size);
void EftHeap_Free(s32 heap, void *ptr);
void Vec4_Copy(f32 *out, f32 *in);
void Side_GetNodePos(s32 side, f32 *pos, s32 node);
void func_0027BCC0(s32 side, f32 *pos, f32 a, f32 b, f32 c, f32 d, f32 e);
void func_00283770(s32 a, f32 *dir, s32 b);
void func_002837C0(s32 a, s32 r, s32 g, s32 b, s32 alpha);
void func_00283800(s32 a, s32 r, s32 g, s32 b, s32 alpha);
void func_00283840(s32 a, s32 r, s32 g, s32 b, s32 alpha);

DemoShot *EftDemo_GetList(s32 demo, s32 *num);
void EftDemo_Update(EftTask *task);
void EftDemo_Init(EftTask *task, void *param);
void EftDemo_Term(EftTask *task);
void EftDemo_Reset(EftTask *task);

extern EftClass gDemoSlotAClass, gDemoShotAClass, gDemoSlotBClass, gDemoShotBClass, gDemoSlotCClass, gDemoShotCClass;
extern EftClass gDemoSlotDClass, gDemoShotDClass, gDemoSlotEClass, gDemoShotEClass, gDemoSlotFClass, gDemoShotFClass;
extern EftClass gDemoSlotGClass, gDemoShotGClass, gDemoSlotHClass, gDemoShotHClass, gDemoSlotIClass, gDemoShotIClass;
extern EftClass gDemoSlotJClass, gDemoShotJClass, gDemoSlotKClass, gDemoShotKClass;

EftDemoWork *gEftDemo = NULL;
u32 *gEftDemoFile = NULL;
s32 gEftDemoId = 0;
s32 gEftDemoFlags = 0;

EftClass gEftDemoClass = { EftDemo_Update, EftDemo_Init, EftDemo_Term, NULL, EftDemo_Reset };

DemoShot gDemoList1[] = { { &gDemoSlotAClass, &gDemoShotAClass, 0x28E } };
DemoShot gDemoList2[] = {
    { &gDemoSlotEClass, &gDemoShotEClass, 0x28F },
    { &gDemoSlotFClass, &gDemoShotFClass, 0x28F },
};
DemoShot gDemoList3[] = {
    { &gDemoSlotGClass, &gDemoShotGClass, 0x290 },
    { &gDemoSlotHClass, &gDemoShotHClass, 0x290 },
};
DemoShot gDemoList4[] = {
    { &gDemoSlotBClass, &gDemoShotBClass, 0x291 },
    { &gDemoSlotCClass, &gDemoShotCClass, 0x291 },
};
DemoShot gDemoList5[] = { { &gDemoSlotDClass, &gDemoShotDClass, 0x292 } };
DemoShot gDemoList6[] = {
    { &gDemoSlotIClass, &gDemoShotIClass, 0x293 },
    { &gDemoSlotJClass, &gDemoShotJClass, 0x293 },
};
DemoShot gDemoList8[] = { { &gDemoSlotKClass, &gDemoShotKClass, 0x295 } };

DemoShot *gDemoList[] = {
    gDemoList1, gDemoList2, gDemoList3, gDemoList4, gDemoList5, gDemoList6, NULL, gDemoList8, NULL, NULL,
};

void EftDemo_SetFile(u32 *file) {
    gEftDemoFile = file;
}

u32 *EftDemo_GetFile(s32 demo) {
    return gEftDemoFile;
}

void EftDemo_SetSide(s32 side) {
    if (gEftDemo != NULL) {
        gEftDemo->side = side;
    }
}

s32 EftDemo_GetSide(void) {
    if (gEftDemo == NULL) {
        return 0;
    }
    return gEftDemo->side;
}

void EftDemo_SetTarget(s32 side, s32 target) {
    if (gEftDemo != NULL) {
        gEftDemo->target[side] = target;
    }
}

s32 EftDemo_GetTarget(s32 side) {
    if (gEftDemo == NULL) {
        return 0;
    }
    return gEftDemo->target[side];
}

void EftDemo_SetId(s32 demo) {
    gEftDemoId = demo;
}

s32 EftDemo_GetId(void) {
    return gEftDemoId;
}

/* Fires an attack of the scene. */
void EftDemo_Fire(s32 side, s32 idx) {
    s32 num = 0;
    DemoShot *list = EftDemo_GetList(EftDemo_GetId(), &num);

    if (list != NULL && gEftDemo->slot[idx] != NULL && list[idx].shotCls != NULL) {
        EftGroup *group = gEftDemo->slot[idx]->group;

        if (group != NULL) {
            EftTask_Add(group, list[idx].shotCls, (void *)side);
        }
    }
}

/* Rings on the ground below the fighter. */
void EftDemo_AddRings(s32 side) {
    VuVec dir = { 0.0f, -1.0f, 0.0f, 1.0f };
    VuVec pos = { 0.0f, 0.0f, 0.0f, 1.0f };

    Side_GetNodePos(side, pos, 11);
    StageFx_AddRingsLit(pos, dir, side, 1.0f);
}

void EftDemo_AddShock(s32 side) {
    VuVec pos = { 0.0f, 0.0f, 0.0f, 1.0f };

    Side_GetNodePos(side, pos, 3);
    func_0027BCC0(side, pos, 0.8f, 10.0f, 50.0f, 10.0f, 0.5f);
}

/* Swirls between the fighter's feet (guess). */
void EftDemo_AddSwirl(s32 side) {
    VuVec a = { 0.0f, 0.0f, 0.0f, 1.0f };
    VuVec b = { 0.0f, 0.0f, 0.0f, 1.0f };
    VuVec mid = { 0.0f, 0.0f, 0.0f, 1.0f };

    Side_GetNodePos(side, a, 15);
    Side_GetNodePos(side, b, 11);
    sceVu0AddVector(mid, b, a);
    sceVu0ScaleVectorXYZ(mid, mid, 0.5f);
    StageFx_AddSwirl(mid, 1.0f, 16, 5.0f, 10.0f);
}

s32 EftDemo_IsOn(void) {
    if (gEftDemoFlags & DEMO_ON) {
        return 1;
    }
    return 0;
}

s32 EftDemo_IsDemo(u32 demo) {
    switch (demo) {
    case DEMO_FIRST ... DEMO_LAST:
        return 1;
    }
    return 0;
}

void EftDemo_SetBlur(f32 blur) {
    if (gEftDemo != NULL) {
        gEftDemo->blur = blur;
    }
}

void EftDemo_SetDir(f32 *dir) {
    if (gEftDemo != NULL) {
        Vec4_Copy(gEftDemo->dir, dir);
    }
}

/* Focus lines around the middle of the screen. Not matching yet: the stores of color[2] and color[3] come too late. */
#ifdef NON_MATCHING
void EftDemo_StartLines(void) {
    if (gEftDemo != NULL && gEftDemo->lines == NULL) {
        FocusParam param;

        memset(param.pos, 0, sizeof(param.pos));
        param.time = 10.0f;
        param.length = 600.0f;
        param.width = 7.0f;
        param.dist = 40.0f;
        param.distRange = 0.3f;
        param.color[0] = 192;
        param.color[1] = 192;
        param.color[2] = 192;
        param.color[3] = 112;
        param.kind = FOCUS_TURN;
        param.num = 36;
        param.side = 0;
        param.layer = 1;
        param.space = FOCUS_IN_SCREEN;
        param.delay = 0;
        param.fadeTime = 0;
        param.endsAlone = 0;
        param.pos[0] = 256.0f;
        param.pos[1] = 224.0f;
        param.pos[2] = 0.0f;
        param.pos[3] = 1.0f;
        gEftDemo->lines = FocusLines_Create(&param);
    }
}
#else
__asm__(".section .lit4\n"
        ".globl D_0038575C\nD_0038575C: .word 0x3E999999\n"
        ".section .text");
INCLUDE_ASM("asm/nonmatchings/battle/eft_demo", EftDemo_StartLines);
#endif

void EftDemo_StopLines(void) {
    if (gEftDemo != NULL && gEftDemo->lines != NULL) {
        FocusLines_Stop(gEftDemo->lines);
        gEftDemo->lines = NULL;
    }
}

void EftDemo_Init(EftTask *task, void *param) {
    s32 num = 0;
    DemoShot *list;
    u32 *file;
    s32 i;

    if (EftDemo_IsDemo(EftDemo_GetId())) {
        gEftDemoFlags |= DEMO_ON;
    }
    EftHeap_SetCur(0);
    gEftDemo = EftHeap_Alloc(EftHeap_GetCur(), sizeof(EftDemoWork));
    memset(gEftDemo, 0, sizeof(EftDemoWork));
    list = EftDemo_GetList(EftDemo_GetId(), &num);
    if (list != NULL) {
        gEftDemo->group = EftTask_MakeGroup(task, num, 0);
        ShotFile_Clear();
        file = NULL;
        file = EftDemo_GetFile(EftDemo_GetId());
        for (i = 0; i < num; i++, list++) {
            if (list->slotCls != NULL && EftDemo_GetId() == list->demo) {
                gEftDemo->slot[i] = EftTask_Add(gEftDemo->group, list->slotCls, &file);
            }
        }
    }
}

void EftDemo_Term(EftTask *task) {
    gEftDemo->flags |= 2;
    EftHeap_Free(EftHeap_GetCur(), gEftDemo);
    gEftDemo = NULL;
    EftDemo_SetFile(NULL);
    gEftDemoFlags &= ~DEMO_ON;
    func_002837C0(0, 128, 128, 128, 0);
    func_00283800(0, 128, 128, 128, 0);
    func_00283840(0, 128, 128, 128, 0);
}

void EftDemo_Update(EftTask *task) {
    if (gEftDemo != NULL && EftDemo_IsOn() == 1) {
        s32 a = gEftDemo->blur * 8.0f;
        s32 b = gEftDemo->blur * 32.0f;
        s32 c = gEftDemo->blur * 128.0f;

        func_002837C0(0, 128, 128, 128, a & 0xFF);
        func_00283800(0, 128, 128, 128, b & 0xFF);
        func_00283840(0, 128, 128, 128, c & 0xFF);
        func_00283770(0, gEftDemo->dir, 0);
    }
}

void EftDemo_Reset(EftTask *task) {
}

/* The attacks of a scene. */
DemoShot *EftDemo_GetList(s32 demo, s32 *num) {
    DemoShot *list = NULL;

    switch (demo) {
    case 0x28E:
        list = gDemoList[0];
        *num = 1;
        break;
    case 0x28F:
        list = gDemoList[1];
        *num = 2;
        break;
    case 0x290:
        list = gDemoList[2];
        *num = 2;
        break;
    case 0x291:
        list = gDemoList[3];
        *num = 2;
        break;
    case 0x292:
        list = gDemoList[4];
        *num = 1;
        break;
    case 0x293:
        list = gDemoList[5];
        *num = 2;
        break;
    case 0x294:
        list = gDemoList[6];
        *num = 0;
        break;
    case 0x295:
        list = gDemoList[7];
        *num = 1;
        break;
    case 0x296:
        list = gDemoList[8];
        *num = 0;
        break;
    case 0x297:
        list = gDemoList[9];
        *num = 0;
        break;
    }
    return list;
}
