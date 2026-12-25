#include "common.h"
#include "game/save_data.h"
#include "gfx/movie.h"
#include "screen/map_info.h"
#include "screen/screen_list.h"
#include "sys/file.h"

/* The windows over the story's map: money, dragon balls and buttons; the place's name; something found. */

#define MAP_MOVIES 3
#define MAP_MAIN 0
#define MAP_POINT 1
#define MAP_GIFT 2

#define ZENI_DIGITS 7
#define DRAGON_BALLS 7
#define MAP_CARDS 4        /* guess: the four entries behind the dragon balls */
#define GIFT_ZENI 1000     /* instead of an item's number: money */
#define ICON_CAPSULE 4     /* guess: items with this picture have one of their own */
#define ITEM_CAPSULE 0x164 /* the first of them */

typedef struct {
    u32 *texts;
    Movie movie[MAP_MOVIES]; /* 4 */
    MoviePic *picture0[5];   /* 0x7C */
    MoviePic *picture1[3];   /* 0x90 */
    MoviePic *picture2[4];   /* 0x9C */
    s32 flags;               /* 0xAC */
    s32 point;
    s32 icon;
    s32 help;
    s32 gift;
    s32 zeni; /* 0xC0 */
    Item *item;
    MovieRect *font;
} MapInfo; /* 0xCC */

/* MapInfo.flags */
#define MAP_HELP 1
#define MAP_BUTTON 2

MapInfo *gMapInfo = NULL;

void SaveData_AddItem(s32 id, s32 max, s32 num); /* gives the player an item */
void SaveData_AddZeni(s32 zeni);                 /* and money */
void func_002A0800(void);
s32 func_00325830(char *dst, const char *format, ...);

#define LOAD_TEX(part)                              \
    tex = (ScreenTex *)ARCHIVE_PART(archive, part); \
    TexFile_Fix(&tex, (u32 *)tex, (u32 *)tex)

void MapInfo_Init(void *file, u32 *archive) {
    ScreenTex *tex = NULL;

    gMapInfo = Mem_Alloc(sizeof(MapInfo));
    memset(gMapInfo, 0, sizeof(MapInfo));
    func_002B24C8(file, archive, 0);
    LOAD_TEX(10);
    gMapInfo->picture0[4] = TEX_PICTURE(tex, 0);
    LOAD_TEX(9);
    gMapInfo->picture0[1] = TEX_PICTURE(tex, 0);
    LOAD_TEX(7);
    gMapInfo->picture0[3] = TEX_PICTURE(tex, 0);
    LOAD_TEX(3);
    gMapInfo->picture0[2] = TEX_PICTURE(tex, 0);
    LOAD_TEX(2);
    gMapInfo->picture0[0] = TEX_PICTURE(tex, 0);
    LOAD_TEX(2);
    gMapInfo->picture0[0] = TEX_PICTURE(tex, 0);
    Movie_Open(&gMapInfo->movie[MAP_MAIN], (u8 *)ARCHIVE_PART(archive, 1), gMapInfo->picture0);
    LOAD_TEX(4);
    gMapInfo->picture1[1] = TEX_PICTURE(tex, 0);
    LOAD_TEX(6);
    gMapInfo->picture1[0] = TEX_PICTURE(tex, 0);
    LOAD_TEX(5);
    gMapInfo->picture1[2] = TEX_PICTURE(tex, 0);
    Movie_Open(&gMapInfo->movie[MAP_POINT], (u8 *)ARCHIVE_PART(archive, 11), gMapInfo->picture1);
    LOAD_TEX(13);
    gMapInfo->picture2[0] = TEX_PICTURE(tex, 0);
    LOAD_TEX(15);
    gMapInfo->picture2[1] = TEX_PICTURE(tex, 0);
    LOAD_TEX(14);
    gMapInfo->picture2[2] = TEX_PICTURE(tex, 0);
    Movie_Open(&gMapInfo->movie[MAP_GIFT], (u8 *)ARCHIVE_PART(archive, 12), gMapInfo->picture2);
    gMapInfo->font = (MovieRect *)ARCHIVE_PART(archive, 8);
    gMapInfo->texts = ARCHIVE_PART(archive, 17);
    gMapInfo->item = (Item *)(ARCHIVE_PART(archive, 16) + 1);
}

void MapInfo_Term(void) {
    s32 i;

    for (i = 0; i < MAP_MOVIES; i++) {
        Movie_Close(&gMapInfo->movie[i]);
    }
    Mem_Free(gMapInfo);
}

void MapInfo_Draw(void) {
    MovieRef ref;
    MovieRect rect;
    char zeni[32];
    MovieRef zeniRef[ZENI_DIGITS + 1];
    u8 digit[16];
    char ball[32];
    Movie *movie;
    s32 hasCard;
    s32 i;

    for (i = 0; i < MAP_MOVIES; i++) {
        Movie_Step(&gMapInfo->movie[i]);
    }
    movie = &gMapInfo->movie[MAP_MAIN];
    Movie_FindClip(movie, "mc_map_button", &ref);
    if (gMapInfo->flags & MAP_BUTTON) {
        rect.top = 64;
        rect.bottom = 96;
        rect.left = 0;
        rect.right = 256;
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
        Movie_SetClipRect(movie, &ref, &rect);
    } else {
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
    }
    Movie_FindClip(movie, "mc_help_button", &ref);
    if (gMapInfo->flags & MAP_HELP) {
        rect.top = gMapInfo->help * 32;
        rect.bottom = rect.top + 32;
        rect.left = 0;
        rect.right = 256;
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
        Movie_SetClipRect(movie, &ref, &rect);
    } else {
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
    }
    for (i = 0; i < ZENI_DIGITS; i++) {
        func_00325830(zeni, "mc_zeni_%d", ZENI_DIGITS - 1 - i);
        Movie_FindClip(movie, zeni, &zeniRef[i]);
    }
    Digits_Set(digit, gSaveData->zeni, ZENI_DIGITS);
    Digits_Draw(movie, zeniRef, 0, 0, gMapInfo->font, digit);
    hasCard = 0;
    for (i = 0; i < MAP_CARDS; i++) {
        if (gSaveData->unk24C0[DRAGON_BALLS + i].unk2) {
            hasCard = 1;
            rect.top = 0;
            rect.bottom = 64;
            rect.left = i * 64;
            rect.right = rect.left + 64;
        }
    }
    Movie_FindClip(movie, "mc_card", &ref);
    if (hasCard) {
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
        Movie_SetClipRect(movie, &ref, &rect);
    } else {
        Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
    }
    for (i = 0; i < DRAGON_BALLS; i++) {
        func_00325830(ball, "mc_db_%d", DRAGON_BALLS - 1 - i);
        Movie_FindClip(movie, ball, &ref);
        if (gSaveData->unk24C0[i].unk2) {
            rect.top = i / 4 * 32;
            rect.bottom = rect.top + 32;
            rect.left = i % 4 * 32;
            rect.right = rect.left + 32;
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_SHOW);
            Movie_SetClipRect(movie, &ref, &rect);
        } else {
            Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
        }
    }
    movie = &gMapInfo->movie[MAP_POINT];
    rect.top = gMapInfo->icon * 64;
    rect.bottom = rect.top + 64;
    rect.left = 0;
    rect.right = 128;
    Movie_FindClip(movie, "mc_mappoint_icon", &ref);
    Movie_SetClipRect(movie, &ref, &rect);
    rect.top = gMapInfo->point % 16 / 2 * 32;
    rect.bottom = rect.top + 32;
    rect.left = gMapInfo->point % 2 * 256;
    rect.right = rect.left + 256;
    Movie_FindClip(movie, "mc_mappoint_text", &ref);
    Movie_SetClipRect(movie, &ref, &rect);
    Movie_SetClipClut(movie, &ref, gMapInfo->point / 16);
    movie = &gMapInfo->movie[MAP_GIFT];
    if (gMapInfo->gift == GIFT_ZENI) {
        rect.top = 32;
        rect.bottom = 64;
        rect.left = 64;
        rect.right = 128;
        Movie_FindClip(movie, "mc_icon", &ref);
        Movie_SetClipRect(movie, &ref, &rect);
        Movie_FindClip(movie, "mc_dummy_font", &ref);
        ScreenText_DrawNumber(movie, &ref, 0, 0, gMapInfo->zeni, 0);
    } else {
        Movie_FindClip(movie, "mc_icon", &ref);
        if (gMapInfo->item[gMapInfo->gift].icon == ICON_CAPSULE) {
            rect.top = (gMapInfo->gift - ITEM_CAPSULE) / 4 * 32;
            rect.bottom = rect.top + 32;
            rect.left = (gMapInfo->gift - ITEM_CAPSULE) % 4 * 64;
            rect.right = rect.left + 64;
            Movie_SetClipClut(movie, &ref, 1);
        } else {
            rect.top = gMapInfo->item[gMapInfo->gift].icon / 4 * 32;
            rect.bottom = rect.top + 32;
            rect.left = gMapInfo->item[gMapInfo->gift].icon % 4 * 64;
            rect.right = rect.left + 64;
            Movie_SetClipClut(movie, &ref, 0);
        }
        Movie_SetClipRect(movie, &ref, &rect);
        Movie_FindClip(movie, "mc_dummy_font", &ref);
        ScreenText_Draw(movie, &ref, 0, 0, gMapInfo->texts, gMapInfo->gift + 1, 0);
    }
    for (i = 0; i < MAP_MOVIES; i++) {
        Movie_Draw(&gMapInfo->movie[i]);
    }
    func_002A0800();
}

void MapInfo_Reset(void) {
    s32 i;

    gMapInfo->flags = 0;
    for (i = 0; i < MAP_MOVIES; i++) {
        Movie_Reset(&gMapInfo->movie[i]);
        Movie_Pause(&gMapInfo->movie[i]);
    }
}

void MapInfo_Open(void) {
    Movie_SetRate(&gMapInfo->movie[MAP_MAIN], 30);
    Movie_Reset(&gMapInfo->movie[MAP_MAIN]);
}

void MapInfo_Close(void) {
    Movie_GotoLabel(&gMapInfo->movie[MAP_MAIN], "fr_out");
}

void MapInfo_OpenPoint(s32 point, s32 icon) {
    gMapInfo->point = point;
    gMapInfo->icon = icon;
    Movie_SetRate(&gMapInfo->movie[MAP_POINT], 30);
    Movie_Reset(&gMapInfo->movie[MAP_POINT]);
}

void MapInfo_ClosePoint(void) {
    Movie_GotoLabel(&gMapInfo->movie[MAP_POINT], "fr_out");
}

void MapInfo_SetPoint(s32 point, s32 icon) {
    gMapInfo->point = point;
    gMapInfo->icon = icon;
}

void MapInfo_ShowHelp(s32 help) {
    gMapInfo->help = help;
    gMapInfo->flags |= MAP_HELP;
}

void MapInfo_HideHelp(void) {
    gMapInfo->flags &= ~MAP_HELP;
}

void MapInfo_SetHelp(s32 help) {
    gMapInfo->help = help;
}

void MapInfo_ShowMapButton(void) {
    gMapInfo->flags |= MAP_BUTTON;
}

void MapInfo_HideMapButton(void) {
    gMapInfo->flags &= ~MAP_BUTTON;
}

void MapInfo_OpenGift(s32 item, s32 zeni) {
    gMapInfo->gift = item;
    gMapInfo->zeni = zeni;
    Movie_SetRate(&gMapInfo->movie[MAP_GIFT], 30);
    Movie_Reset(&gMapInfo->movie[MAP_GIFT]);
    if (item == GIFT_ZENI) {
        SaveData_AddZeni(zeni);
    } else {
        SaveData_AddItem(item, gMapInfo->item[item].max, 1);
    }
}

void MapInfo_CloseGift(void) {
    Movie_GotoLabel(&gMapInfo->movie[MAP_GIFT], "fr_out");
}
