#include "common.h"
#include "game/game_work.h"
#include "game/save_data.h"
#include "gfx/movie.h"
#include "screen/item_text.h"
#include "screen/screen_list.h"
#include "sys/file.h"
#include "sys/pad.h"

/* The player chooses one or more of seven items, picked at random: probably the wish to the dragon. */

#define WISH_ITEMS 7
#define DRAGON_BALLS 7  /* guess: the first entries of SaveData.unk24C0 */
#define WISH_TICKET 25  /* guess */

typedef struct {
    u32 *texts;
    Movie movie;          /* 4 */
    MoviePic *picture[8]; /* 0x2C */
    s32 flags;            /* 0x4C */
    s32 cursor;
    s32 shown; /* whose text the window shows while it closes */
    Item *item;
    s32 num;    /* 0x5C: how many may be chosen */
    u32 chosen; /* bits */
    s32 id[WISH_ITEMS];
    s32 num1; /* 0x80: the list for one item */
    s32 *list1;
    s32 num2; /* 0x88: the list for more than one */
    s32 *list2;
    s32 listNum; /* 0x90 */
    s32 *list;
} ItemWish; /* 0x98 */

/* ItemWish.flags */
#define WISH_CONTROL 1
#define WISH_SHOWN 2
#define WISH_OVER 4
#define WISH_ASK 8 /* the window with the item's text is open */

ItemWish *gItemWish = NULL;

void func_00297FE0(s32 a, s32 se, s32 volume, s32 pan, s32 e); /* plays a sound */
void func_00298460(s32 id, s32 max, s32 num);                  /* gives the player an item */
void func_002A0800(void);
s32 func_00325830(char *dst, const char *format, ...);

#define SE_MOVE 0
#define SE_OK 1
#define SE_BACK 2
#define PLAY_SE(se) func_00297FE0(0, se, 0x40, 0x40, 1)

#define LOAD_TEX(part)                              \
    tex = (ScreenTex *)ARCHIVE_PART(archive, part); \
    func_00286568(&tex, (u32 *)tex, (u32 *)tex)

#define LOAD_LIST(part, num, list)                    \
    {                                                 \
        s32 *data = (s32 *)ARCHIVE_PART(archive, part); \
                                                      \
        gItemWish->num = *data++;                     \
        gItemWish->list = data;                       \
    }

void ItemWish_Init(void *file, u32 *archive) {
    ScreenTex *tex = NULL;

    gItemWish = Mem_Alloc(sizeof(ItemWish));
    memset(gItemWish, 0, sizeof(ItemWish));
    func_002B24C8(file, archive, 0);
    LOAD_TEX(5);
    gItemWish->picture[1] = TEX_PICTURE(tex, 0);
    gItemWish->picture[0] = TEX_PICTURE(tex, 1);
    LOAD_TEX(4);
    gItemWish->picture[7] = TEX_PICTURE(tex, 0);
    LOAD_TEX(8);
    gItemWish->picture[2] = TEX_PICTURE(tex, 0);
    LOAD_TEX(9);
    gItemWish->picture[5] = TEX_PICTURE(tex, 0);
    LOAD_TEX(7);
    gItemWish->picture[3] = TEX_PICTURE(tex, 0);
    Movie_Open(&gItemWish->movie, (u8 *)ARCHIVE_PART(archive, 3), gItemWish->picture);
    LOAD_LIST(6, num1, list1);
    LOAD_LIST(11, num2, list2);
    gItemWish->texts = ARCHIVE_PART(archive, 2);
    gItemWish->item = (Item *)(ARCHIVE_PART(archive, 1) + 1);
    ItemText_Init(ARCHIVE_PART(archive, 10));
}

void ItemWish_Term(void) {
    ItemText_Term();
    Movie_Close(&gItemWish->movie);
    Mem_Free(gItemWish);
}

void ItemWish_Step(void) {
    s32 i;

    for (i = 0; i < 1; i++) {
        Movie_Step(&gItemWish->movie);
    }
}

void ItemWish_Draw(void) {
    MovieRef ref;
    MovieRect rect;
    char name[128];
    Movie *movie;
    s32 i;

    if (gItemWish == NULL) {
        return;
    }
    movie = &gItemWish->movie;
    for (i = 0; i < WISH_ITEMS; i++) {
        func_00325830(name, "mc_item_plate%d", i + 1);
        Movie_FindClip(movie, name, &ref);
        if (gItemWish->cursor == i) {
            Movie_SetClipClut(movie, &ref, 1);
        } else if (gItemWish->chosen & (1 << i)) {
            Movie_SetClipClut(movie, &ref, 4);
        } else {
            Movie_SetClipClut(movie, &ref, 0);
        }
        rect.left = gItemWish->item[gItemWish->id[i]].icon * 64;
        rect.top = 0;
        rect.right = rect.left + 64;
        rect.bottom = 64;
        func_00325830(name, "mc_potara_%d", i + 1);
        Movie_FindClip(movie, name, &ref);
        Movie_SetClipRect(movie, &ref, &rect);
        func_00325830(name, "mc_dummy_text_%d", i + 1);
        Movie_FindClip(movie, name, &ref);
        ScreenText_DrawFit(movie, &ref, 2, 0, gItemWish->texts, gItemWish->id[i] + 1, 0, 0x160);
    }
    Movie_FindClip(movie, "mc_cursor", &ref);
    Movie_SetClipPos(movie, &ref, -2, gItemWish->cursor * 45 - 1);
    rect.left = 0;
    rect.top = 32;
    rect.right = 0x100;
    rect.bottom = 64;
    Movie_FindClip(movie, "mc_button_icon2", &ref);
    Movie_SetClipRect(movie, &ref, &rect);
    if (gItemWish->flags & WISH_ASK) {
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
    } else {
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
    }
    Movie_Draw(&gItemWish->movie);
    func_002A0800();
    if (gItemWish->flags & WISH_SHOWN) {
        s32 idx;

        ItemText_Step();
        idx = gItemWish->flags & WISH_ASK ? gItemWish->cursor : gItemWish->shown;
        ItemText_Draw(gItemWish->id[idx]);
        func_002A0800();
    }
}

void ItemWish_Control(void) {
    s32 left;
    s32 i;

    if (!(gItemWish->flags & WISH_CONTROL)) {
        return;
    }
    if (gItemWish->flags & WISH_ASK) {
        if (gPad[0].pressed & PAD_TRIANGLE) {
            gItemWish->shown = gItemWish->cursor;
            ItemText_Close();
            PLAY_SE(SE_BACK);
            gItemWish->flags &= ~WISH_ASK;
        } else if (gPad[0].pressed & PAD_CROSS) {
            ItemText_Close();
            PLAY_SE(SE_OK);
            gItemWish->flags &= ~WISH_ASK;
            gItemWish->chosen |= 1 << gItemWish->cursor;
            gItemWish->shown = gItemWish->cursor;
            left = gItemWish->num;
            for (i = 0; i < WISH_ITEMS; i++) {
                if (gItemWish->chosen & (1 << i)) {
                    left--;
                }
            }
            if (left == 0) {
                Movie_GotoLabel(&gItemWish->movie, "fr_out");
                gItemWish->flags &= ~WISH_CONTROL;
                if (gSaveData->unk24C0[WISH_TICKET].unk2) {
                    gSaveData->unk24C0[WISH_TICKET].unk2--;
                }
                for (i = 0; i < WISH_ITEMS; i++) {
                    if (gItemWish->chosen & (1 << i)) {
                        func_00298460(gItemWish->id[i], gItemWish->item[gItemWish->id[i]].max, 1);
                    }
                }
                for (i = 0; i < DRAGON_BALLS; i++) {
                    gSaveData->unk24C0[i].unk2 = 0;
                }
            } else {
                gItemWish->cursor = 0;
                while (gItemWish->chosen & (1 << gItemWish->cursor)) {
                    gItemWish->cursor++;
                    if (gItemWish->cursor > WISH_ITEMS - 1) {
                        gItemWish->cursor = 0;
                    }
                }
            }
        }
    } else if (gPad[0].repeat & PAD_UP) {
        do {
            gItemWish->cursor--;
            if (gItemWish->cursor < 0) {
                gItemWish->cursor = WISH_ITEMS - 1;
            }
        } while (gItemWish->chosen & (1 << gItemWish->cursor));
        PLAY_SE(SE_MOVE);
    } else if (gPad[0].repeat & PAD_DOWN) {
        do {
            gItemWish->cursor++;
            if (gItemWish->cursor > WISH_ITEMS - 1) {
                gItemWish->cursor = 0;
            }
        } while (gItemWish->chosen & (1 << gItemWish->cursor));
        PLAY_SE(SE_MOVE);
    } else if (gPad[0].pressed & PAD_CROSS) {
        gItemWish->flags |= WISH_ASK;
        ItemText_Open(30);
        PLAY_SE(SE_OK);
    }
}

void ItemWish_Start(s32 num) {
    u32 mask;
    u32 bit;
    s32 i;
    s32 j;

    if (gItemWish == NULL) {
        return;
    }
    gItemWish->flags = 0;
    gItemWish->num = 0;
    gItemWish->chosen = 0;
    gItemWish->cursor = 0;
    gItemWish->num = num;
    if (gItemWish->num >= 2) {
        gItemWish->listNum = gItemWish->num2;
        gItemWish->list = gItemWish->list2;
    } else {
        gItemWish->listNum = gItemWish->num1;
        gItemWish->list = gItemWish->list1;
    }
    mask = 0;
    for (i = 0; i < WISH_ITEMS;) {
        bit = 1 << (rand() % gItemWish->listNum);
        if (!(mask & bit)) {
            mask |= bit;
            i++;
        }
    }
    for (j = 0, i = 0; j < gItemWish->listNum && i < WISH_ITEMS; j++) {
        if (mask & (1 << j)) {
            gItemWish->id[i++] = gItemWish->list[j];
        }
    }
    if (gItemWish->num) {
        gItemWish->flags |= WISH_SHOWN;
        Movie_SetRate(&gItemWish->movie, 30);
        Movie_Reset(&gItemWish->movie);
    }
}

s32 ItemWish_IsOver(void) {
    if (gItemWish == NULL) {
        return 0;
    }
    if (gItemWish->num == 0) {
        return 0;
    }
    if (Movie_GetFlags(&gItemWish->movie) & MOVIE_END) {
        if (gItemWish->chosen) {
            gItemWish->flags |= WISH_OVER;
            gItemWish->flags &= ~WISH_SHOWN;
        } else {
            gItemWish->flags |= WISH_CONTROL;
        }
    }
    ItemWish_Control();
    if (gItemWish->flags & WISH_OVER) {
        return 1;
    }
    return 0;
}
