#ifndef BATTLE_BATTLE_MENU_H
#define BATTLE_BATTLE_MENU_H

#include "types.h"

typedef struct Menu Menu;

typedef struct {
    Menu *menu;
    s32 id;
    s32 arg;
    u8 isFirst;   /* the first call since the menu was opened */
    u8 isEntered; /* the player has just entered the line */
} MenuCall;

/* What a line does. The kinds 3 to 5 fill a whole menu with their own picture. */
#define MENU_KIND_TOGGLE 0
#define MENU_KIND_DECIDE 1
#define MENU_KIND_CLOSE 2
#define MENU_KIND_SKILLS 3 /* guess */
#define MENU_KIND_4 4
#define MENU_KIND_5 5

typedef struct {
    s16 text[2]; /* one for each player; negative: a picture */
    s32 id;
    Menu *sub;
    s32 (*func)(MenuCall *call); /* called every frame until it returns 1 */
    s32 arg;
    s32 kind;
    u8 isChecked;
    u8 isTitle;
    u8 isRunning;
    u8 wasCalled;
    u8 isEntered;
    u8 isChosen;
} MenuItem; /* 0x20 */

#define MENU_STATE_OPEN 0
#define MENU_STATE_OPENING 1
#define MENU_STATE_CLOSE 2
#define MENU_STATE_CLOSING 3
#define MENU_STATE_READY 4

struct Menu {
    MenuItem *items;
    s32 itemNum;
    f32 scale;
    s16 marginX;
    s16 marginY;
    s32 toggleMode; /* 1: one line stays checked, 2: at most one */
    s32 open;       /* the line whose menu is open, or -1 */
    s32 cursor;
    u32 state;
    f32 width;
    f32 height;
    f32 widthStep;
    f32 heightStep;
    s32 frame;
}; /* 0x34 */

typedef struct {
    u32 *archive;
    u8 isDirty; /* guess */
    s32 player;
    Menu *menu;
    s32 scroll[2]; /* the list of skills, one for each player */
    s32 unk18;
    s32 unk1C;
} MenuWork; /* 0x20 */

extern MenuWork *gMenuWork;

MenuWork *Menu_GetWork(void);
s32 Menu_GetUnk18(void);
s32 Menu_GetUnk1C(void);
void *Menu_GetPictureText(s32 isTitle, s32 idx);
void *Menu_GetPictureText2(s32 isTitle, s32 idx);
void BattleMenu_Reset(void);
void BattleMenu_Init(s32 unused);
void BattleMenu_Exit(void);
s32 BattleMenu_Update(s32 player, s32 which);
void Menu_Draw(void);
s32 Menu_IsDirty(void);

#endif
