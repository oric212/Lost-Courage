#include "common.h"
#include "battle/battle_main.h"
#include "battle/battle_menu.h"
#include "battle/battle_state.h"
#include "battle/battle_work.h"
#include "battle/menu_text.h"
#include "gfx/sprite.h"
#include "sys/gs.h"
#include "sys/adx.h"
#include "sys/file.h"
#include "sys/pad.h"
#include "pc_settings.h"

/* The menus of a battle: pause and end. The Menu_ functions know nothing of the battle. */

typedef struct {
    u8 unk0[0x5C];
    s32 unk5C;
    u8 unk60[0x18520];
} MenuChar; /* 0x18580, see BattleChar */

extern MenuChar **gCharaModels;

s32 Menu_GetScrollMax(void);
void TexFile_Fix(void *a, void *b, void *c);
s32 Pad_GetMissing(void);
void Sound_Play(s32 a, s32 b, s32 c, s32 d, s32 e);
s32 Text_GetLineHeight(void);
void TexFile_PlaceAll(void *archive, s32 addr, s32 clutAddr);
u64 *VifList_Begin(void);
void VifList_End(u64 *end);
void Text_DrawFrom(s32 value);
s32 Text_GetNum(void);
void Text_Print(void *text);
void Text_PushPos(void);
void Text_PopPos(void);
void Text_SetPos(s32 x, s32 y);
void Text_NewLine(void);
void Text_PushStyle(void);
void Text_PopStyle(void);
void Text_SetScale(f32 scale);
void Text_SetSpace(s32 a, s32 b);
void Text_SetAlign(s32 align);
void Text_SetEdge(s32 a);
void Text_SetEdgeSize(s32 a, s32 b);
void Text_SetColorRgba(u8 r, u8 g, u8 b, u8 a);
void Text_SetEdgeColorRgba(u8 r, u8 g, u8 b, u8 a);
s32 Text_GetWidth(void *text);

MenuItem *Menu_FindItem(Menu *menu, s32 id);
MenuItem *Menu_FindChosen(Menu *parent, Menu *menu);
MenuWork *Menu_GetWork(void);
s32 Menu_GetChosen(Menu *menu, s32 id);
s32 Menu_Update(s32 which, Menu *parent, Menu *menu, s32 player);
void Menu_Exit(void);
void Menu_Init(void);
void Menu_Reset(Menu *menu);
void Menu_SetChecked(Menu *menu, s32 id, u8 on);
void Menu_SetChosen(Menu *menu, s32 id, u8 on);
void Menu_SetMenu(Menu *menu);
void Menu_SetUnk18(s32 value);
s32 BattleMenu_ResetOptions(MenuCall *call);
s32 BattleMenu_ScrollSkills(MenuCall *call);
s32 BattleMenu_SetCpu(MenuCall *call);

s32 sMenuWhich = 0; /* 0: pause, 1: the end of the battle */
MenuWork *gMenuWork = NULL;

/* text, id, sub, func, arg, kind, isChecked, isTitle */
MenuItem sMenuConfirmItems[] = {
    { {-3, -3}, 1, NULL, NULL, 0, 2, 0, 1 },
    { {3, 3}, 0, NULL, NULL, 0, 1 },
    { {4, 4}, 1, NULL, NULL, 0, 2 },
};
Menu sMenuConfirm = { sMenuConfirmItems, 3, 1.0f, 32, 24, 2, -1 };

MenuItem sMenuSkillsItems[] = {
    { {0, 0}, 1, NULL, NULL, 0, 3, 0, 1 },
};
Menu sMenuSkills = { sMenuSkillsItems, 1, 1.0f, 15, 15, 2, -1 };

MenuItem sMenuPicture4Items[] = {
    { {0, 0}, 1, NULL, NULL, 0, 4, 0, 1 },
};
Menu sMenuPicture4 = { sMenuPicture4Items, 1, 1.0f, 8, 16, 2, -1 };

MenuItem sMenuPicture5Items[] = {
    { {0, 0}, 1, NULL, NULL, 0, 5, 0, 1 },
};
Menu sMenuPicture5 = { sMenuPicture5Items, 1, 1.0f, 8, 16, 2, -1 };

MenuItem sMenuCpuItems[] = {
    { {-4, -4}, 1, NULL, NULL, 0, 2, 0, 1 },
    { {33, 33}, 2, NULL, NULL, 0, 2 },
    { {34, 34}, 3, NULL, NULL, 0, 2 },
    { {35, 35}, 4, NULL, NULL, 0, 2 },
    { {36, 36}, 5, NULL, NULL, 0, 2 },
    { {37, 37}, 6, NULL, NULL, 0, 2 },
    { {38, 38}, 7, NULL, NULL, 0, 2 },
};
Menu sMenuCpu = { sMenuCpuItems, 7, 1.0f, 32, 24, 2, -1 };

MenuItem sMenuMode0Items[] = {
    { {-1, -2}, 1, NULL, NULL, 0, 2, 0, 1 },
    { {5, 5}, 8, NULL, NULL, 0, 2 },
    { {10, 10}, 9, &sMenuSkills, BattleMenu_ScrollSkills, 0, 0 },
    { {13, 13}, 15, &sMenuConfirm, BattleMenu_ResetOptions, 0, 0 },
    { {15, 15}, 17, &sMenuConfirm, BattleMenu_ResetOptions, 0, 0 },
};
Menu sMenuMode0 = { sMenuMode0Items, 5, 1.0f, 32, 24, 2, -1 };

MenuItem sMenuMode1Items[] = {
    { {-1, -2}, 1, NULL, NULL, 0, 2, 0, 1 },
    { {31, 31}, 10, &sMenuPicture4, NULL, 0, 0 },
    { {10, 10}, 9, &sMenuSkills, BattleMenu_ScrollSkills, 0, 0 },
    { {21, 21}, 24, &sMenuConfirm, BattleMenu_ResetOptions, 0, 0 },
};
Menu sMenuMode1 = { sMenuMode1Items, 4, 1.0f, 32, 24, 2, -1 };

MenuItem sMenuEndItems[] = {
    { {-1, -2}, 1, NULL, NULL, 0, 2, 0, 1 },
    { {7, 7}, 23, NULL, NULL, 0, 1 },
    { {13, 13}, 15, &sMenuConfirm, BattleMenu_ResetOptions, 0, 0 },
    { {16, 16}, 16, &sMenuConfirm, BattleMenu_ResetOptions, 0, 0 },
    { {15, 15}, 17, &sMenuConfirm, BattleMenu_ResetOptions, 0, 0 },
};
Menu sMenuEnd = { sMenuEndItems, 5, 1.0f, 32, 24, 2, -1 };

MenuItem sMenuMode2Items[] = {
    { {-1, -2}, 1, NULL, NULL, 0, 2, 0, 1 },
    { {5, 5}, 8, NULL, NULL, 0, 2 },
    { {10, 10}, 9, &sMenuSkills, BattleMenu_ScrollSkills, 0, 0 },
    { {21, 21}, 24, &sMenuConfirm, BattleMenu_ResetOptions, 0, 0 },
};
Menu sMenuMode2 = { sMenuMode2Items, 4, 1.0f, 32, 24, 2, -1 };

MenuItem sMenuMode3Items[] = {
    { {-1, -2}, 1, NULL, NULL, 0, 2, 0, 1 },
    { {5, 5}, 8, NULL, NULL, 0, 2 },
    { {10, 10}, 9, &sMenuSkills, BattleMenu_ScrollSkills, 0, 0 },
    { {21, 21}, 24, &sMenuConfirm, BattleMenu_ResetOptions, 0, 0 },
    { {15, 15}, 17, &sMenuConfirm, BattleMenu_ResetOptions, 0, 0 },
};
Menu sMenuMode3 = { sMenuMode3Items, 5, 1.0f, 32, 24, 2, -1 };

MenuItem sMenuMode4Items[] = {
    { {-1, -2}, 1, NULL, NULL, 0, 2, 0, 1 },
    { {25, 25}, 8, NULL, NULL, 0, 2 },
    { {10, 10}, 9, &sMenuSkills, BattleMenu_ScrollSkills, 0, 0 },
    { {22, 22}, 11, &sMenuPicture5, NULL, 0, 0 },
    { {26, 26}, 20, &sMenuConfirm, BattleMenu_ResetOptions, 0, 0 },
};
Menu sMenuMode4 = { sMenuMode4Items, 5, 1.0f, 32, 24, 2, -1 };

MenuItem sMenuMode7Items[] = {
    { {-1, -2}, 1, NULL, NULL, 0, 2, 0, 1 },
    { {15, 15}, 17, &sMenuConfirm, BattleMenu_ResetOptions, 0, 0 },
    { {29, 29}, 21, &sMenuConfirm, BattleMenu_ResetOptions, 0, 0 },
};
Menu sMenuMode7 = { sMenuMode7Items, 3, 1.0f, 32, 24, 2, -1 };

MenuItem sMenuMode8Items[] = {
    { {-1, -2}, 1, NULL, NULL, 0, 2, 0, 1 },
    { {15, 15}, 17, &sMenuConfirm, BattleMenu_ResetOptions, 0, 0 },
    { {29, 29}, 21, &sMenuConfirm, BattleMenu_ResetOptions, 0, 0 },
    { {30, 30}, 22, &sMenuConfirm, BattleMenu_ResetOptions, 0, 0 },
};
Menu sMenuMode8 = { sMenuMode8Items, 4, 1.0f, 32, 24, 2, -1 };

MenuItem sMenuMode5Items[] = {
    { {-1, -2}, 1, NULL, NULL, 0, 2, 0, 1 },
    { {5, 5}, 8, NULL, NULL, 0, 2 },
    { {10, 10}, 9, &sMenuSkills, BattleMenu_ScrollSkills, 0, 0 },
    { {32, 32}, 12, &sMenuCpu, BattleMenu_SetCpu, 0, 0 },
    { {39, 39}, 13, &sMenuConfirm, BattleMenu_ResetOptions, 0, 0 },
    { {13, 13}, 15, &sMenuConfirm, BattleMenu_ResetOptions, 0, 0 },
    { {15, 15}, 17, &sMenuConfirm, BattleMenu_ResetOptions, 0, 0 },
};
Menu sMenuMode5 = { sMenuMode5Items, 7, 1.0f, 32, 24, 2, -1 };

/* The menu to show, by the mode of the battle. */
Menu *BattleMenu_Get(s32 which) {
    Menu *menu;

    menu = NULL;
    switch (which) {
    case 0:
        switch (gBattle->setup.mode) {
        case 1:
            menu = &sMenuMode1;
            break;
        case 2:
            menu = &sMenuMode2;
            break;
        case 3:
            menu = &sMenuMode3;
            break;
        case 4:
            menu = &sMenuMode4;
            break;
        case 5:
            menu = &sMenuMode5;
            break;
        case 0:
        case 6:
            menu = &sMenuMode0;
            break;
        case 7:
            menu = &sMenuMode7;
            break;
        case 8:
            menu = &sMenuMode8;
            break;
        }
        break;
    case 1:
        if (gBattle->setup.mode == 0) {
            menu = &sMenuEnd;
        }
        break;
    }
#ifdef BT2_PC
    /* An online battle is left through the PC version's own menu: no "Return to Main Menu". */
    if (PC_SETTINGS->onlineSide && menu != NULL && menu->items[menu->itemNum - 1].id == 17) {
        menu->itemNum--;
    }
#endif
    return menu;
}

s32 BattleMenu_ResetOptions(MenuCall *call) {
    Menu *menu;

    if (call->isEntered) {
        menu = BattleMenu_Get(sMenuWhich);
        Menu_SetChecked(menu, 1, 0);
        Menu_SetChecked(menu, 0, 0);
        sMenuConfirm.cursor = 2;
    }
    return 0;
}

/* The stick and the shoulder buttons move the list of skills. */
s32 BattleMenu_ScrollSkills(MenuCall *call) {
    MenuWork *work;
    s32 line;
    s32 max;
    s32 pad;
    s32 pos;
    s32 move;

    work = Menu_GetWork();
    line = Text_GetLineHeight() * 18;
    if (call->menu->state == MENU_STATE_READY) {
        move = 0;
        max = Menu_GetScrollMax();
        pad = gPad[work->player].repeat;
        pos = work->scroll[work->player];
        if (Pad_GetMissing()) {
            pad = 0;
        }
        if (pad & 0x10) {
            move = -32;
        }
        if (pad & 0x40) {
            move += 32;
        }
        if (pad & 0x20) {
            move += line;
        }
        if (pad & 0x80) {
            move -= line;
        }
        if (pad & 0x800) {
            move += line;
        }
        if (pad & 0x400) {
            move -= line;
        }
        if (pad & 0x200) {
            move += 10000;
        }
        if (pad & 0x100) {
            move -= 10000;
        }
        if (move != 0) {
            if (move < 0) {
                if (pos != 0) {
                    Sound_Play(0, 0, 0x40, 0x40, 1);
                }
            } else if (pos != max) {
                Sound_Play(0, 0, 0x40, 0x40, 1);
            }
            pos += move;
        }
        if (pos < 0) {
            pos = 0;
        }
        if (max < pos) {
            pos = max;
        }
        work->scroll[work->player] = pos;
    }
    return 0;
}

/* Training: line 1 stops the opponent, the others set how well it fights. */
s32 BattleMenu_SetCpu(MenuCall *call) {
    Menu *menu;
    u8 isCpu;
    s32 level;

    if (call->isEntered) {
        menu = BattleMenu_Get(sMenuWhich);
        Menu_SetChecked(menu, 2, 0);
        Menu_SetChecked(menu, 3, 0);
        Menu_SetChecked(menu, 4, 0);
        Menu_SetChecked(menu, 5, 0);
        Menu_SetChecked(menu, 6, 0);
        Menu_SetChecked(menu, 7, 0);
        Menu_SetChosen(menu, 2, 0);
        Menu_SetChosen(menu, 3, 0);
        Menu_SetChosen(menu, 4, 0);
        Menu_SetChosen(menu, 5, 0);
        Menu_SetChosen(menu, 6, 0);
        Menu_SetChosen(menu, 7, 0);
        Battle_GetSideCpu(1, &isCpu, &level);
        if (!isCpu) {
            sMenuCpu.cursor = 1;
        } else {
            sMenuCpu.cursor = level + 2;
        }
    }
    if (call->menu->state == MENU_STATE_READY) {
        menu = BattleMenu_Get(sMenuWhich);
        Menu_GetChosen(menu, 2);
        Menu_GetChosen(menu, 3);
        Menu_GetChosen(menu, 4);
        Menu_GetChosen(menu, 5);
        Menu_GetChosen(menu, 6);
        Menu_GetChosen(menu, 7);
        if (sMenuCpu.cursor == 1) {
            isCpu = 0;
            level = 0;
        } else {
            isCpu = 1;
            level = sMenuCpu.cursor - 2;
        }
        Battle_SetSideCpu(1, isCpu, level);
    }
    return 0;
}

void BattleMenu_Reset(void) {
    Menu_Reset(BattleMenu_Get(0));
    Menu_Reset(BattleMenu_Get(1));
    sMenuWhich = 0;
}

void BattleMenu_Init(s32 unused) {
    Menu_Init();
}

void BattleMenu_Exit(void) {
    Menu_Exit();
}

/* Steps the menu. Returns 0 when it is not open. */
s32 BattleMenu_Update(s32 player, s32 which) {
    Menu *menu;
    MenuItem *item;
    MenuChar *chara;
    void (*setResult)(s32 flags, s32 flags2);

    if (which == 0 && !(gBattle->flags & 0x100)) {
        return 0;
    }
    sMenuWhich = which;
    menu = BattleMenu_Get(which);
    if (gBattle->setup.mode != 7 && gBattle->setup.mode != 8) {
        chara = &(*gCharaModels)[player];
        Menu_SetUnk18(chara->unk5C);
        setResult = Battle_SetWinner;
    } else {
        setResult = Battle_SetResult;
    }
    if (Menu_Update(which, NULL, menu, player)) {
        gBattle->flags ^= 0x100;
        Adx_ResumeVoices();
        return 0;
    }
    Menu_SetMenu(menu);
    item = Menu_FindChosen(NULL, menu);
    if (item != NULL) {
        Sound_Play(0, 1, 0x40, 0x40, 1);
        switch (item->id) {
        case 13:
        case 23:
            setResult(8, 0x8000);
            break;
        case 15:
            setResult(8, 0x20);
            break;
        case 16:
            setResult(8, 0x100);
            break;
        case 17:
            setResult(8, 0x10);
            break;
        case 18:
            setResult(8, 0x200);
            break;
        case 20:
            setResult(8, 0x400);
            break;
        case 19:
            setResult(8, 0x800);
            break;
        case 21:
            setResult(8, 0x1000);
            break;
        case 22:
            setResult(8, 0x4000);
            break;
        case 24:
            if (player == 0) {
                setResult(8, 0x40);
            } else {
                setResult(8, 0x80);
            }
            break;
        case 14:
            break;
        }
    }
    return 1;
}

s32 Menu_IsSkills(Menu *menu) {
    return menu->items->kind == MENU_KIND_SKILLS;
}

s32 Menu_IsKind4(Menu *menu) {
    return menu->items->kind == MENU_KIND_4;
}

s32 Menu_IsKind5(Menu *menu) {
    return menu->items->kind == MENU_KIND_5;
}

void *Menu_GetText(s32 idx) {
    u32 *archive;

    archive = gBattle->unk24;
    return archive + (archive[idx] >> 2);
}

void *Menu_GetLineText(s32 idx) {
    return Menu_GetText(idx + 22);
}

void *Menu_GetPictureText(s32 isTitle, s32 idx) {
    s32 base;

    base = 62;
    if (isTitle) {
        base = 7;
    }
    return Menu_GetText(base + idx);
}

void *Menu_GetPictureText2(s32 isTitle, s32 idx) {
    s32 base;

    base = 99;
    if (isTitle) {
        base = 77;
    }
    return Menu_GetText(base + idx);
}

MenuItem *Menu_FindItem(Menu *menu, s32 id) {
    MenuItem *found;
    s32 i;

    found = NULL;
    for (i = 0; i < menu->itemNum; i++) {
        if (id == menu->items[i].id) {
            found = &menu->items[i];
            break;
        }
        if (menu->items[i].sub != NULL) {
            found = Menu_FindItem(menu->items[i].sub, id);
            if (found != NULL) {
                break;
            }
        }
    }
    return found;
}

/* The menu that holds the line. */
Menu *Menu_FindMenu(Menu *menu, s32 id) {
    Menu *found;
    s32 i;

    found = NULL;
    i = 0;
    while (i < menu->itemNum) {
        if (id == menu->items[i].id) {
            found = menu;
            break;
        }
        if (menu->items[i].sub != NULL) {
            found = Menu_FindMenu(menu->items[i].sub, id);
            if (found != NULL) {
                break;
            }
        }
        i++;
    }
    return found;
}

s32 Menu_GetWidth(Menu *menu) {
    s32 player;
    s32 width;
    s32 w;
    s32 i;

    player = gMenuWork->player;
    width = 0;
    if (menu == NULL) {
        return 0;
    }
    if (Menu_IsSkills(menu)) {
        width = Text_GetLineHeight() * 20;
    } else if (Menu_IsKind4(menu)) {
        width = Text_GetLineHeight() * 16;
    } else if (Menu_IsKind5(menu)) {
        width = Text_GetLineHeight() * 22;
    } else {
        for (i = 0; i < menu->itemNum; i++) {
            w = Text_GetWidth(Menu_GetLineText(menu->items[i].text[player]));
            if (width < w) {
                width = w;
            }
        }
        if (width < 128) {
            width = 128;
        }
    }
    return (s32)(width * menu->scale) + menu->marginX * 2;
}

s32 Menu_GetHeight(Menu *menu) {
    s32 height;

    if (menu == NULL) {
        return 0;
    }
    if (Menu_IsSkills(menu)) {
        height = Text_GetLineHeight() * 18;
    } else if (Menu_IsKind4(menu)) {
        height = Text_GetLineHeight() * 12;
    } else if (Menu_IsKind5(menu)) {
        height = Text_GetLineHeight() * 15;
    } else {
        height = menu->itemNum * 28;
    }
    return (s32)(height * menu->scale) + menu->marginY * 2;
}

s32 Menu_IsSubOpen(Menu *menu) {
    s32 i;

    for (i = 0; i < menu->itemNum; i++) {
        if (menu->items[i].sub != NULL && menu->open == i) {
            return 1;
        }
    }
    return 0;
}

/* A picture of the menu archive; `row`: which of several below each other. */
u64 *Menu_DrawPart(u64 *pkt, s32 x, s32 y, s32 width, s32 height, s32 idx, s32 row, s32 isCentered) {
    SpriteTexEntry *pic = &((SpriteTex *)gMenuWork->archive)->entry[idx];
    s32 addr = pic->addr + 0x2A40;
    s32 clut = pic->clutAddr + 0x2A00;
    s32 x0;
    s32 y0;
    s32 x1;
    s32 y1;
    u64 uv0;
    u64 uv1;
    u64 tex0;

    if (!isCentered) {
        x0 = GS_X(x);
        y0 = GS_Y(y);
        x1 = GS_X(x + width);
        y1 = GS_Y(y + height);
    } else {
        x0 = GS_X(x - (width >> 1));
        y0 = GS_Y(y - (height >> 1));
        x1 = GS_X(x + (width >> 1));
        y1 = GS_Y(y + (height >> 1));
    }
    uv1 = GS_UV(width << 4, ((row + 1) * height) << 4);
    uv0 = GS_UV(0, (height * row) << 4);
    pkt[0] = 0x8400000000008001;
    pkt[1] = 0x535316F0;
    pkt += 2;
    pkt[0] = 0x156;
    pkt[1] = 0;
    pkt += 2;
    tex0 = pic->tex0;
    tex0 |= (u64)clut << 37;
    tex0 |= addr;
    tex0 |= (u64)1 << 34;
    pkt[0] = tex0;
    pkt[1] = GS_RGBAQ(0x80, 0x80, 0x80, 0x80, 0x3F800000);
    pkt += 2;
    pkt[0] = uv0;
    pkt[1] = GS_XYZ(x0, y0, 0x0FFFFFFF);
    pkt += 2;
    pkt[0] = uv1;
    pkt[1] = GS_XYZ(x1, y1, 0x0FFFFFFF);
    pkt += 2;
    return pkt;
}

/* The board behind a menu: a quarter of it is drawn four times, mirrored about the middle. The middle takes `x` for its
   height too, which is right only for a board in the middle of the screen, where both are 0x8000. */
u64 *Menu_DrawBoard(u64 *pkt, s32 left, s32 right, s32 top, s32 bottom, s32 idx) {
    SpriteTexEntry *pic = &((SpriteTex *)gMenuWork->archive)->entry[35 + idx];
    s32 width = (right - left) / 2;
    s32 height = (bottom - top) / 2;
    s32 addr = pic->addr + 0x2A40;
    s32 clut = pic->clutAddr + 0x2A00;
    s32 x = left + width;
    s32 y = top + height;
    u64 tex0;

    pkt[0] = 0x4400000000008001;
    pkt[1] = 0x16F0;
    pkt += 2;
    pkt[0] = 0x156;
    pkt[1] = 0;
    pkt += 2;
    x = GS_X(x);
    y = GS_Y(y);
    tex0 = pic->tex0 | ((u64)clut << 37) | addr;
    tex0 |= (u64)1 << 34;
    pkt[0] = tex0;
    pkt[1] = 0x3F80000080808080;
    pkt += 2;
    pkt[0] = 0x4400000000008004;
    pkt[1] = 0x5353;
    pkt += 2;
    pkt[0] = 0;
    pkt[1] = GS_XYZ(x - (width << 4), y - (height << 4), 0x0FFFFFFF);
    pkt += 2;
    pkt[0] = GS_UV(width << 4, height << 4);
    pkt[1] = GS_XYZ(x, x, 0x0FFFFFFF);
    pkt += 2;
    pkt[0] = 0;
    pkt[1] = GS_XYZ(x + (width << 4), y - (height << 4), 0x0FFFFFFF);
    pkt += 2;
    pkt[0] = GS_UV(width << 4, height << 4);
    pkt[1] = GS_XYZ(x, x, 0x0FFFFFFF);
    pkt += 2;
    pkt[0] = 0;
    pkt[1] = GS_XYZ(x - (width << 4), y + (height << 4), 0x0FFFFFFF);
    pkt += 2;
    pkt[0] = GS_UV(width << 4, height << 4);
    pkt[1] = GS_XYZ(x, x, 0x0FFFFFFF);
    pkt += 2;
    pkt[0] = 0;
    pkt[1] = GS_XYZ(x + (width << 4), y + (height << 4), 0x0FFFFFFF);
    pkt += 2;
    pkt[0] = GS_UV(width << 4, height << 4);
    pkt[1] = GS_XYZ(x, x, 0x0FFFFFFF);
    pkt += 2;
    return pkt;
}

u64 *Menu_DrawTree(u64 *pkt, Menu *menu) {
    s32 player = gMenuWork->player;
    s32 marginX = menu->marginX;
    s32 marginY = menu->marginY;
    s32 isSkills = Menu_IsSkills(menu);
    s32 width;
    s32 height;
    s32 x;
    s32 y;
    s32 line;
    s32 text;
    s32 i;

    switch ((s32)menu->state) {
    case MENU_STATE_OPEN:
    case MENU_STATE_OPENING:
    case MENU_STATE_CLOSE:
    case MENU_STATE_CLOSING:
        width = menu->width;
        height = menu->height;
        if (width < 4 && height >= 4) {
            width = 4;
        }
        if (height < 4 && width >= 4) {
            height = 4;
        }
        x = (512 - width) >> 1;
        y = (448 - height) >> 1;
        pkt = Menu_DrawBoard(pkt, x, x + width, y, y + height, isSkills != 0);
        break;
    case MENU_STATE_READY:
        if (!Menu_IsSubOpen(menu)) {
            width = Menu_GetWidth(menu);
            height = Menu_GetHeight(menu);
            x = (512 - Menu_GetWidth(menu)) >> 1;
            y = (448 - Menu_GetHeight(menu)) >> 1;
            pkt = Menu_DrawBoard(pkt, x, x + width, y, y + height, isSkills != 0);
            if (isSkills) {
                pkt = Menu_DrawSkills(pkt, x + marginX, x - marginX + width, y + marginY, y - marginY + height,
                                      gMenuWork->scroll[player], player);
                pkt = Menu_DrawScrollBar(pkt, x + marginX, x - marginX + width, y + marginY, y - marginY + height,
                                         gMenuWork->scroll[player]);
            } else if (Menu_IsKind4(menu)) {
                pkt = Menu_DrawPicture4(pkt, x + marginX, x - marginX + width, y + marginY, y - marginY + height);
            } else if (Menu_IsKind5(menu)) {
                pkt = Menu_DrawPicture5(pkt, x + marginX, x - marginX + width, y + marginY, y - marginY + height);
            } else {
                line = y + marginY;
                Text_PushStyle();
                Text_PushPos();
                Text_SetPos(256, line + 42);
                Text_SetScale(menu->scale);
                Text_SetSpace(0, 28 - Text_GetLineHeight());
                Text_SetAlign(1);
                Text_SetEdge(2);
                Text_SetEdgeColorRgba(0, 0, 0, 64);
                Text_SetEdgeSize(1, 2);
                for (i = 0; i < menu->itemNum; i++) {
                    if (menu->cursor == i) {
                        Text_SetColorRgba(255, 255, 255, 128);
                    } else {
                        Text_SetColorRgba(64, 64, 64, 128);
                    }
                    text = menu->items[i].text[player];
                    if (text >= 0) {
                        Text_Print(Menu_GetLineText(text));
                        Text_NewLine();
                    } else {
                        pkt = Menu_DrawPart(pkt, x + width / 2, line + 14, 256, 32, 19, ~text, 1);
                    }
                }
                Text_PopPos();
                Text_PopStyle();
            }
        }
        for (i = 0; i < menu->itemNum; i++) {
            if (menu->items[i].sub != NULL && menu->open == i) {
                pkt = Menu_DrawTree(pkt, menu->items[i].sub);
            }
        }
        break;
    }
    return pkt;
}

void Menu_Call(Menu *menu, s32 idx, u8 isActive) {
    MenuCall call;
    MenuItem *item;
    s32 result;

    item = &menu->items[idx];
    if (item->func != NULL && item->isRunning == 1) {
        call.menu = menu;
        call.id = item->id;
        call.arg = item->arg;
        call.isFirst = item->wasCalled == 0;
        call.isEntered = item->isEntered;
        result = item->func(&call);
        if (result == 1) {
            item->isRunning = 0;
        }
        item->wasCalled = 1;
        item->isEntered = 0;
        if (isActive) {
            gMenuWork->isDirty = result;
        }
    }
}

/* Moves the cursor from a title to the next line. */
void Menu_SkipTitles(Menu *menu) {
    s32 start;

    start = menu->cursor;
    if (Menu_IsSkills(menu) || Menu_IsKind4(menu) || Menu_IsKind5(menu)) {
        return;
    }
    while (1) {
        if (menu->cursor < 0) {
            menu->cursor = menu->itemNum - 1;
        }
        if (menu->cursor >= menu->itemNum) {
            menu->cursor = 0;
        }
        if (!menu->items[menu->cursor].isTitle) {
            break;
        }
        menu->cursor++;
        if (menu->cursor == start) {
            break;
        }
    }
}

void Menu_SetDirty(void) {
    gMenuWork->isDirty = 1;
}

void Menu_Init(void) {
    u32 *archive;

    gMenuWork = Mem_Alloc(sizeof(MenuWork));
    memset(gMenuWork, 0, sizeof(MenuWork));
    Menu_SetDirty();
    archive = gBattle->unk24;
    gMenuWork->archive = archive + (archive[6] >> 2);
    TexFile_Fix(gMenuWork, gMenuWork->archive, gMenuWork->archive);
}

void Menu_Exit(void) {
    Mem_Free(gMenuWork);
    gMenuWork = NULL;
}

void Menu_Draw(void) {
    s32 old;
    u64 *pkt;

    if (gMenuWork->isDirty && gMenuWork->menu != NULL) {
        TexFile_PlaceAll(gMenuWork->archive, 0x2A40, 0x2A00);
        old = Text_GetNum();
        pkt = VifList_Begin();
        pkt[0] = 0x1000000000008005;
        pkt[1] = 0xE;
        pkt += 2;
        pkt[0] = 0x44;
        pkt[1] = GS_ALPHA_1;
        pkt += 2;
        pkt[0] = 0x30000;
        pkt[1] = GS_TEST_1;
        pkt += 2;
        pkt[0] = 0;
        pkt[1] = GS_FBA_1;
        pkt += 2;
        pkt[0] = 0x1310000E0;
        pkt[1] = GS_ZBUF_1;
        pkt += 2;
        pkt[0] = 5;
        pkt[1] = GS_CLAMP_1;
        pkt += 2;
        VifList_End(Menu_DrawTree(pkt, gMenuWork->menu));
        Text_DrawFrom(old);
    }
}

MenuWork *Menu_GetWork(void) {
    return gMenuWork;
}

void Menu_SetMenu(Menu *menu) {
    gMenuWork->menu = menu;
}

/* Steps a menu and those opened from it. Returns 1 once it has closed. */
s32 Menu_Update(s32 which, Menu *parent, Menu *menu, s32 player) {
    MenuItem *item;
    s32 pad;
    s32 hasSound;
    s32 start;
    s32 move;
    s32 i;
    s32 w0;
    s32 h0;
    s32 w1;
    s32 h1;

    gMenuWork->isDirty = 1;
    gMenuWork->player = player;
    Menu_SkipTitles(menu);
    if (menu->open >= 0) {
        if (menu->items[menu->open].sub != NULL) {
            Menu_Call(menu, menu->open, 0);
            if (Menu_Update(which, menu, menu->items[menu->open].sub, player) == 1) {
                menu->items[menu->open].isRunning = 0;
                menu->open = -1;
            }
            return 0;
        }
        menu->open = -1;
    }
    if (menu->items[menu->cursor].func == NULL || !menu->items[menu->cursor].isRunning) {
        pad = gPad[player].pressed;
        if (Pad_GetMissing()) {
            pad = 0;
        }
        if (Menu_IsSkills(menu) || Menu_IsKind4(menu) || Menu_IsKind5(menu)) {
            hasSound = 0;
        } else {
            hasSound = 1;
        }
        switch (menu->state) {
        case MENU_STATE_OPEN:
            Sound_Play(0, 4, 0x40, 0x40, 1);
            menu->state = MENU_STATE_OPENING;
            w0 = Menu_GetWidth(parent);
            h0 = Menu_GetHeight(parent);
            w1 = Menu_GetWidth(menu);
            h1 = Menu_GetHeight(menu);
            menu->frame = 0;
            menu->width = w0;
            menu->height = h0;
            menu->widthStep = (w1 - w0) / 6.0f;
            menu->heightStep = (h1 - h0) / 6.0f;
            /* fallthrough */
        case MENU_STATE_OPENING:
            menu->width += menu->widthStep;
            menu->height += menu->heightStep;
            menu->frame++;
            if (menu->frame >= 6) {
                menu->width = Menu_GetWidth(menu);
                menu->height = Menu_GetHeight(menu);
                menu->state = MENU_STATE_READY;
            }
            break;
        case MENU_STATE_CLOSE:
            Sound_Play(0, 5, 0x40, 0x40, 1);
            menu->state = MENU_STATE_CLOSING;
            w0 = Menu_GetWidth(parent);
            h0 = Menu_GetHeight(parent);
            w1 = Menu_GetWidth(menu);
            h1 = Menu_GetHeight(menu);
            menu->frame = 0;
            menu->width = w1;
            menu->height = h1;
            menu->widthStep = (w0 - w1) / 6.0f;
            menu->heightStep = (h0 - h1) / 6.0f;
            /* fallthrough */
        case MENU_STATE_CLOSING:
            menu->width += menu->widthStep;
            menu->height += menu->heightStep;
            menu->frame++;
            if (menu->frame >= 6) {
                menu->width = Menu_GetWidth(parent);
                menu->height = Menu_GetHeight(parent);
                menu->state = MENU_STATE_OPEN;
                return 1;
            }
            break;
        case MENU_STATE_READY:
            if (player >= 0) {
                if (gMenuWork->menu != menu) {
                    if (pad & 0x1000) {
                        menu->state = MENU_STATE_CLOSE;
                        break;
                    }
                } else if ((pad & 0x1008) && which == 0) {
                    menu->state = MENU_STATE_CLOSE;
                    break;
                }
            }
            start = menu->cursor;
            move = 0;
            if (player >= 0) {
                if (pad & 0x10) {
                    if (hasSound) {
                        Sound_Play(0, 0, 0x40, 0x40, 1);
                    }
                    move = -1;
                }
                if (pad & 0x40) {
                    if (hasSound) {
                        Sound_Play(0, 0, 0x40, 0x40, 1);
                    }
                    move = 1;
                }
            }
            menu->cursor += move;
            while (1) {
                if (menu->cursor < 0) {
                    menu->cursor = menu->itemNum - 1;
                }
                if (menu->cursor >= menu->itemNum) {
                    menu->cursor = 0;
                }
                if (menu->cursor == start || !menu->items[menu->cursor].isTitle) {
                    break;
                }
                menu->cursor += move;
            }
            item = &menu->items[menu->cursor];
            if (player >= 0 && (pad & 0x4000)) {
                item->isChosen = 1;
                if (item->sub != NULL) {
                    menu->open = menu->cursor;
                    Menu_Update(which, menu, menu->items[menu->open].sub, player);
                    if (item->func != NULL) {
                        item->isRunning = 1;
                        item->isEntered = 1;
                    }
                } else if (item->func != NULL) {
                    item->isRunning = 1;
                    item->isEntered = 1;
                } else {
                    switch (item->kind) {
                    case MENU_KIND_CLOSE:
                        menu->state = MENU_STATE_CLOSE;
                        break;
                    case MENU_KIND_TOGGLE:
                        if (menu->toggleMode == 1) {
                            for (i = 0; i < menu->itemNum; i++) {
                                menu->items[i].isChecked = 0;
                            }
                            item->isChecked = 1;
                        } else if (menu->toggleMode == 2) {
                            item->isChecked ^= 1;
                            if (item->isChecked) {
                                for (i = 0; i < menu->itemNum; i++) {
                                    if (i != menu->cursor) {
                                        menu->items[i].isChecked = 0;
                                    }
                                }
                            }
                        } else if (menu->toggleMode == 0) {
                            item->isChecked ^= 1;
                        }
                        break;
                    }
                }
            }
            break;
        }
    }
    if (menu->items[menu->cursor].sub == NULL) {
        Menu_Call(menu, menu->cursor, 1);
    }
    return 0;
}

s32 Menu_GetChecked(Menu *menu, s32 id) {
    MenuItem *item;

    item = Menu_FindItem(menu, id);
    if (item != NULL) {
        return item->isChecked;
    }
    return 0;
}

void Menu_SetChecked(Menu *menu, s32 id, u8 on) {
    MenuItem *item;

    item = Menu_FindItem(menu, id);
    if (item != NULL) {
        item->isChecked = on;
    }
}

s32 Menu_GetChosen(Menu *menu, s32 id) {
    MenuItem *item;

    item = Menu_FindItem(menu, id);
    if (item != NULL) {
        return item->isChosen;
    }
    return 0;
}

void Menu_SetChosen(Menu *menu, s32 id, u8 on) {
    MenuItem *item;

    item = Menu_FindItem(menu, id);
    if (item != NULL) {
        item->isChosen = on;
    }
}

void Menu_SetTitle(Menu *menu, s32 id, u8 on) {
    MenuItem *item;

    item = Menu_FindItem(menu, id);
    if (item != NULL) {
        item->isTitle = on;
    }
}

void Menu_Reset(Menu *menu) {
    s32 i;

    if (menu == NULL) {
        return;
    }
    menu->open = -1;
    menu->cursor = 0;
    menu->state = MENU_STATE_OPEN;
    for (i = 0; i < menu->itemNum; i++) {
        menu->items[i].isRunning = 0;
        menu->items[i].isChecked = 0;
        menu->items[i].isChosen = 0;
        if (menu->items[i].sub != NULL) {
            Menu_Reset(menu->items[i].sub);
        }
    }
    gMenuWork->isDirty = 0;
}

/* The line of the outer menu whose question was answered with yes. */
MenuItem *Menu_FindChosen(Menu *parent, Menu *menu) {
    MenuItem *found;
    s32 i;

    found = NULL;
    i = 0;
    while (i < menu->itemNum) {
        if (menu->items[i].kind == MENU_KIND_DECIDE && menu->items[i].isChosen) {
            if (parent == NULL) {
                found = &menu->items[i];
            } else {
                found = &parent->items[parent->cursor];
            }
            break;
        }
        if (menu->items[i].sub != NULL) {
            if (parent == NULL) {
                parent = menu;
            }
            found = Menu_FindChosen(parent, menu->items[i].sub);
            if (found != NULL) {
                break;
            }
        }
        i++;
    }
    return found;
}

/* Whether the menu opened from this line stands open. */
s32 Menu_IsOpen(Menu *menu, s32 id) {
    MenuItem *item;
    Menu *owner;

    item = Menu_FindItem(menu, id);
    if (item == NULL) {
        return 0;
    }
    if (item->sub == NULL) {
        return 0;
    }
    owner = Menu_FindMenu(menu, id);
    if (owner == NULL) {
        return 0;
    }
    return owner->items[owner->open].id == id;
}

void Menu_SetUnk18(s32 value) {
    gMenuWork->unk18 = value;
}

void Menu_SetUnk1C(s32 value) {
    gMenuWork->unk1C = value;
}

s32 Menu_GetUnk18(void) {
    return gMenuWork->unk18;
}

s32 Menu_GetUnk1C(void) {
    return gMenuWork->unk1C;
}

s32 Menu_IsDirty(void) {
    return gMenuWork->isDirty;
}
