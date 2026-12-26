#include "common.h"
#include "battle/battle_work.h"
#include "battle/chara.h"
#include "battle/stg_col.h"
#include "sys/file.h"
#include "sys/vu0.h"

/*
 * The thing that falls out of a fighter who is hit hard (guess): a Dragon Ball (kinds 1 to 7), or one of four others
 * that shine in a colour (8 to 11). It bounces around as a body (body_sim.c); the fighter who touches it gets it.
 */

#define ITEM_BALLS 8 /* kinds below it are Dragon Balls */
#define ITEM_FILE_BALL 0x3DD9 /* and the ball's number */
#define ITEM_FILE_OTHER 0x3DE5
#define ITEM_RADIUS 5.0f /* in which a fighter takes it */
#define ITEM_MODELS 16
#define SIDE_NONE -1

/* DropItem.state */
#define ITEM_FREE 0
#define ITEM_LIES 1
#define ITEM_TAKEN 2
#define ITEM_LOST 3

/* DropChara.flags: what the fighter took. */
#define TOOK_BALL 0x200
#define TOOK_8 0x400
#define TOOK_9 0x800
#define TOOK_10 0x1000
#define TOOK_11 0x2000

typedef struct {
    s32 state;
    s32 file;
    s32 model;
    s32 body;
    u32 kind;
    s32 unk14[3];
    VuMtx mtx;
    StgColList contacts; /* 0x60: the stage around it */
} DropItem; /* 0x1070 */

typedef struct {
    s32 unk0[3];
    s32 fileId;
    u8 unk10[0x14];
    void *file;
    u8 unk28[8];
} DropModelDesc; /* 0x30 */

typedef struct {
    void *file;
    DropModelDesc desc;
    DropItem item; /* 0x40 */
} DropWork; /* 0x10B0 */

typedef struct {
    u8 unk0[0x1520];
} DropModel;

typedef struct {
    u8 unk0[0x9C0];
    VuVec pos;
    u8 unk9D0[0x120];
    s32 flags; /* 0xAF0 */
    u8 unkAF4[0x3FC];
    CharaBody body; /* 0xEF0 */
    u8 unkFC0[0x175C0];
} DropChara; /* 0x18580 */

typedef struct {
    DropChara *chara;
    s32 unk4;
    DropModel *model;
} DropScene;

extern DropScene *gCharaModels;

DropWork *gDropWork = NULL;

s32 Battle_GetSetup18(void);
s32 CharaModel_FindFree(void); /* a free model */
void CharaModel_Load(s32 idx, DropModel *model, DropModelDesc *desc);
void CharaModel_Free(DropModel *model, s32 arg1);
void CharaPose_SetMatrix(DropModel *model, VuMtx mtx); /* places it */
void CharaDraw_SetLightKind(DropModel *model, s32 kind);
void CharaModel_SetColor(DropModel *model, f32 *color);
s32 Stage_IsUsed(void);
f32 Stage_GetBottom(void); /* the lowest place of the stage */
void *memset(void *dst, s32 value, u32 size);

s32 Sim_Add(f32 *pos, StgColList *contacts, f32 radius);
void Sim_ThrowAt(s32 id, f32 *speed, f32 *spin);
void Sim_Remove(s32 id);
s32 Sim_GetMtx(VuMtx mtx, s32 id);
ColSphere *Sim_GetSphere(s32 id);

/* The side of the fighter who touches the item, or -1. */
s32 DropItem_FindTaker(DropItem *item) {
    ColSphere near;
    ColSphere sphere;
    ColBox box;
    VuVec normal;
    VuVec point;
    f32 depth;
    ColSphere *body = Sim_GetSphere(item->body);
    s32 i;

    if (body == NULL) {
        return 0; /* not SIDE_NONE */
    }
    sphere = *body;
    ColBox_FromSphere(&box, &sphere);
    for (i = 0; i < BATTLE_SIDES; i++) {
        DropChara *chara = &gCharaModels->chara[i];
        CharaBody *hit = &chara->body;

        if (ColBox_VsBox(&box, &chara->body.box)) {
            CharaPart *part;

            ColSphere_Set(&near, chara->pos, ITEM_RADIUS);
            if (ColSphere_VsSphere(&sphere, &near)) {
                return i;
            }
            part = hit->part;
            do {
                if (ColSphere_VsObb(&sphere, &part->obb, normal, point, &depth)) {
                    return i;
                }
            } while (!(part++->flags & 1));
        }
    }
    return SIDE_NONE;
}

/* Takes the item away; one that is no ball can come again, as another kind. */
void DropItem_Lose(DropItem *item) {
    item->state = ITEM_LOST;
    CharaModel_Free(&gCharaModels->model[item->model], 0);
    Sim_Remove(item->body);
    if (item->kind >= ITEM_BALLS) {
        item->state = ITEM_FREE;
        item->kind = rand() % 4 + ITEM_BALLS;
    }
}

/* The fighter of a side has it. A ball that the first side takes is kept for after the fight. */
void DropItem_Take(DropItem *item, s32 side) {
    item->state = ITEM_TAKEN;
    CharaModel_Free(&gCharaModels->model[item->model], 0);
    Sim_Remove(item->body);
    if (item->kind >= ITEM_BALLS) {
        item->state = ITEM_FREE;
        item->kind = rand() % 4 + ITEM_BALLS;
    } else if (side == 0) {
        *(s32 *)gBattle->result.unk48 = item->kind;
    }
}

void DropItem_Reset(void) {
    if (gDropWork == NULL) {
        return;
    }
    if (gDropWork->item.state == ITEM_LIES) {
        DropItem_Lose(&gDropWork->item);
    }
}

void DropItem_Init(void) {
    if (Battle_GetSetup18() != 0) {
        gDropWork = Mem_Alloc(sizeof(DropWork));
        memset(gDropWork, 0, sizeof(DropWork));
        if ((u32)Battle_GetSetup18() >= ITEM_BALLS) {
            gDropWork->file = File_Load(ITEM_FILE_OTHER);
            gDropWork->desc.fileId = ITEM_FILE_OTHER;
            gDropWork->desc.file = gDropWork->file;
        } else {
            gDropWork->file = File_Load(Battle_GetSetup18() + ITEM_FILE_BALL);
            gDropWork->desc.fileId = Battle_GetSetup18() + ITEM_FILE_BALL;
            gDropWork->desc.file = gDropWork->file;
        }
        gDropWork->item.state = ITEM_FREE;
        gDropWork->item.file = gDropWork->desc.fileId;
        gDropWork->item.kind = Battle_GetSetup18();
    }
}

void DropItem_Term(void) {
    if (gDropWork != NULL) {
        Mem_Free(gDropWork->file);
        Mem_Free(gDropWork);
        gDropWork = NULL;
    }
}

void DropItem_Update(void) {
    s32 side;

    if (gDropWork != NULL && gDropWork->item.state == ITEM_LIES) {
        if (!Stage_IsUsed()) {
            DropItem_Lose(&gDropWork->item);
            return;
        }
        Sim_GetMtx(gDropWork->item.mtx, gDropWork->item.body);
        if (gDropWork->item.model < ITEM_MODELS) {
            CharaPose_SetMatrix(&gCharaModels->model[gDropWork->item.model], gDropWork->item.mtx);
            if (gDropWork->item.mtx[3][1] > Stage_GetBottom() + 20.0f) {
                DropItem_Lose(&gDropWork->item);
                return;
            }
            side = DropItem_FindTaker(&gDropWork->item);
            if (side >= 0) {
                switch (gDropWork->item.kind) {
                case 1:
                case 2:
                case 3:
                case 4:
                case 5:
                case 6:
                case 7:
                    gCharaModels->chara[side].flags |= TOOK_BALL;
                    break;
                case 8:
                    gCharaModels->chara[side].flags |= TOOK_8;
                    break;
                case 9:
                    gCharaModels->chara[side].flags |= TOOK_9;
                    break;
                case 10:
                    gCharaModels->chara[side].flags |= TOOK_10;
                    break;
                case 11:
                    gCharaModels->chara[side].flags |= TOOK_11;
                    break;
                }
                DropItem_Take(&gDropWork->item, side);
            }
        }
    }
}

/* Throws the item, if there is one that does not lie around yet; a ball only one time in eight. */
void DropItem_Drop(f32 *pos, f32 *speed, f32 *spin) {
    VuVec color;
    DropItem *item = NULL;
    DropModel *model;

    if (gDropWork != NULL) {
        if (gDropWork->item.state == ITEM_FREE) {
            item = &gDropWork->item;
        }
        if (item != NULL) {
            if (item->kind < ITEM_BALLS && (rand() & 7)) {
                return;
            }
            item->model = CharaModel_FindFree();
            if (item->model < 0) {
                return;
            }
            item->body = Sim_Add(pos, &item->contacts, 2.25f);
            if (item->body < 0) {
                return;
            }
            CharaModel_Load(item->model, &gCharaModels->model[item->model], &gDropWork->desc);
            Sim_ThrowAt(item->body, speed, spin);
            Sim_GetMtx(item->mtx, item->body);
            model = &gCharaModels->model[item->model];
            CharaPose_SetMatrix(model, item->mtx);
            switch (item->kind) {
            case 1:
            case 2:
            case 3:
            case 4:
            case 5:
            case 6:
            case 7:
                break;
            case 8:
                color[0] = 0.0f;
                color[1] = 255.0f;
                color[2] = 78.0f;
                color[3] = 70.0f;
                CharaDraw_SetLightKind(model, 6);
                CharaModel_SetColor(model, color);
                break;
            case 9:
                color[0] = 0.0f;
                color[1] = 255.0f;
                color[2] = 246.0f;
                color[3] = 70.0f;
                CharaDraw_SetLightKind(model, 6);
                CharaModel_SetColor(model, color);
                break;
            case 10:
                color[0] = 255.0f;
                color[1] = 246.0f;
                color[2] = 0.0f;
                color[3] = 70.0f;
                CharaDraw_SetLightKind(model, 6);
                CharaModel_SetColor(model, color);
                break;
            case 11:
                color[0] = 179.0f;
                color[1] = 0.0f;
                color[2] = 1.0f;
                color[3] = 70.0f;
                CharaDraw_SetLightKind(model, 6);
                CharaModel_SetColor(model, color);
                break;
            }
            item->state = ITEM_LIES;
        }
    }
}

/* Where the item lies; returns its kind, or 0 if none does. The side makes no difference. */
u32 DropItem_GetPos(f32 *pos, s32 side) {
    DropItem *item = NULL;

    if (gDropWork == NULL) {
        return 0;
    }
    if (gDropWork->item.state == ITEM_LIES) {
        item = &gDropWork->item;
    }
    if (item == NULL) {
        return 0;
    }
    sceVu0CopyVector(pos, item->mtx[3]);
    return item->kind;
}
