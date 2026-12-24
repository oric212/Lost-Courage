#include "common.h"
#include "battle/battle_menu.h"
#include "battle/battle_work.h"
#include "battle/menu_text.h"
#include "game/game_work.h"
#include "game/save_data.h"
#include "gfx/sprite.h"
#include "sys/gs.h"

/*
 * Pictures and texts that fill a whole menu, above all the list of a fighter's skills.
 * That list is one long text: every line starts with a sign that says what it is.
 */

#define TEXT_NAME '$'   /* "$n": name of a skill of kind n */
#define TEXT_LINE '%'   /* "%n": a line in style n */
#define TEXT_BUTTONS '#' /* the buttons to press */
#define TEXT_SAVE '&'   /* "&nnn": only bright if the save data has it */
#define TEXT_END '@'

/* offset, width */
s8 sMenuButtons[19][2] = {
    { -9, 16 }, { -10, 10 }, { -11, 9 }, { -11, 9 }, { -8, 16 }, { -8, 16 }, { -8, 16 }, { -8, 16 }, { -6, 20 },
    { -6, 20 }, { -6, 20 }, { -6, 20 }, { -1, 29 }, { -1, 29 }, { -3, 26 }, { -1, 29 }, { -1, 29 }, { -3, 26 },
    { -6, 54 },
};

f32 sMenuLight = 1.0f;

u64 *func_00106DC0(u64 *pkt, s32 x, s32 y, s32 width, s32 height, s32 idx, s32 a, s32 b);
s32 func_0020C360(s32 fighter);
s32 func_0020C3B8(s32 fighter);
s32 func_0020C410(s32 fighter);
s32 func_0020C468(s32 fighter);
s32 func_0020C4C0(s32 fighter);
s32 func_0020C518(s32 fighter);
void func_002716B8(s32 a, s32 b);
void func_002A0818(s32 value);
s32 func_002A0C10(void);
s32 func_002A0C40(void);                               /* lines of the text (guess) */
void func_002A0F68(s32 x, s32 y, void *text);          /* draws a text */
void func_002A1340(void);                              /* keeps the settings (guess) */
void func_002A13E8(void);                              /* gives them back (guess) */
void func_002A14B0(f32 scale);
void func_002A14D0(f32 x, f32 y);
void func_002A1508(s32 a, s32 b);
void func_002A1540(s32 x0, s32 y0, s32 x1, s32 y1);    /* cuts off what is outside */
void func_002A1590(s32 align);
void func_002A15B0(s32 a);
void func_002A15D0(s32 a);
void func_002A1648(u8 r, u8 g, u8 b, u8 a);            /* color */
void func_002A1678(u8 r, u8 g, u8 b, u8 a);            /* color of the edge (guess) */
void func_002A16A8(void *func);
void func_002A16B8(void *func);
void func_002A2E08(void *archive);
void func_002A2E10(void);
void func_002A2E40(void);

void *Menu_DrawPicture4(void *pkt, s32 x0, s32 x1, s32 y) {
    s32 mode = gBattle->setup.unk10;
    s32 lines = func_002A0C40();

    func_002A1340();
    func_002A15D0(2);
    func_002A1508(1, 2);
    pkt = func_00106DC0(pkt, x0, y, x1 - x0, 32, 20, 0, 0);
    func_002A14B0(1.2f);
    func_002A1648(252, 245, 222, 128);
    func_002A1678(135, 79, 20, 128);
    func_002A0F68(x0 + 26, y + 2, Menu_GetPictureText(0, 0));
    func_002A14B0(1.0f);
    func_002A1648(255, 255, 255, 128);
    func_002A1678(0, 16, 16, 64);
    func_002A0F68(x0 + 32, y + 37, Menu_GetPictureText(0, mode + 1));
    pkt = func_00106DC0(pkt, x0, y + lines * 4 + 42, x1 - x0, 32, 21, 0, 0);
    func_002A14B0(1.2f);
    func_002A1648(252, 245, 222, 128);
    func_002A1678(135, 79, 20, 128);
    func_002A0F68(x0 + 26, y + lines * 4 + 44, Menu_GetPictureText(1, 0));
    func_002A14B0(1.0f);
    func_002A1648(255, 255, 255, 128);
    func_002A1678(0, 16, 16, 64);
    func_002A0F68(x0 + 32, y + lines * 4 + 79, Menu_GetPictureText(1, mode + 1));
    func_002A13E8();
    return pkt;
}

void *Menu_DrawPicture5(void *pkt, s32 x0, s32 x1, s32 y) {
    s32 mode = gGameWork->unk478.unkC;
    s32 lines = func_002A0C40();

    func_002A1340();
    func_002A15D0(2);
    func_002A1508(1, 2);
    pkt = func_00106DC0(pkt, x0, y, x1 - x0, 32, 20, 0, 0);
    func_002A14B0(1.2f);
    func_002A1648(252, 245, 222, 128);
    func_002A1678(135, 79, 20, 128);
    func_002A0F68(x0 + 26, y + 2, Menu_GetPictureText2(0, 0));
    func_002A14B0(1.0f);
    func_002A1648(255, 255, 255, 128);
    func_002A1678(0, 16, 16, 64);
    func_002A0F68(x0 + 12, y + 37, Menu_GetPictureText2(0, mode + 1));
    pkt = func_00106DC0(pkt, x0, y + lines * 5 + 42, x1 - x0, 32, 21, 0, 0);
    func_002A14B0(1.2f);
    func_002A1648(252, 245, 222, 128);
    func_002A1678(135, 79, 20, 128);
    func_002A0F68(x0 + 26, y + lines * 5 + 44, Menu_GetPictureText2(1, 0));
    func_002A14B0(1.0f);
    func_002A2E08(gMenuWork->archive);
    func_002A16A8(func_002A2E10);
    func_002A16B8(func_002A2E40);
    func_002A1648(255, 255, 255, 128);
    func_002A1678(0, 16, 16, 64);
    func_002A0F68(x0 + 12, y + lines * 5 + 79, Menu_GetPictureText2(1, mode + 1));
    func_002A13E8();
    return pkt;
}

s32 MenuText_IsLineEnd(u16 c) {
    s32 isEnd = 0;

    if (c == '\n' || c == '\r') {
        isEnd = 1;
    }
    return isEnd;
}

u16 *MenuText_SkipLine(u16 *text) {
    while (*text != 0) {
        if (MenuText_IsLineEnd(*text)) {
            text++;
            break;
        }
        text++;
    }
    return text;
}

u64 Menu_GetPictureTex(s32 idx) {
    MenuWork *work = Menu_GetWork();
    SpriteTexEntry *pic = &((SpriteTex *)work->archive)->entry[idx];

    s32 clut = pic->clutAddr;
    s32 addr = pic->addr;
    u64 tex0 = pic->tex0;

    clut += 0x2A00;
    tex0 |= (u64)clut << 37;
    addr += 0x2A40;
    tex0 |= addr;
    tex0 |= (u64)1 << 34;
    return tex0;
}

u64 *Menu_DrawPicture(u64 *pkt, s32 x, s32 y, s32 width, s32 height, s32 idx) {
    s32 x0 = (x + 0x700) << 4;
    s32 y0 = (y + 0x720) << 4;
    s32 x1 = (x + width + 0x700) << 4;
    s32 y1 = (y + height + 0x720) << 4;
    s32 u;
    s32 v;
    s32 c;

    if (height < 0) {
        height = -height;
    }
    u = width << 4;
    v = height << 4;
    if (x0 > 0 && x1 <= 0xFFFF && y0 > 0 && y1 <= 0xFFFF) {
        pkt[0] = 0x8400000000008001;
        pkt[1] = 0x535316F0;
        pkt += 2;
        pkt[0] = 0x156;
        pkt[1] = 0;
        pkt += 2;
        pkt[0] = Menu_GetPictureTex(idx);
        c = sMenuLight * 128.0f;
        pkt[1] = (u64)c | ((u64)c << 8) | ((u64)c << 16) | ((u64)0x80 << 24) | ((u64)0x3F800000 << 32);
        pkt += 2;
        pkt[0] = 0;
        pkt[1] = (u64)x0 | ((u64)y0 << 16) | 0x0FFFFFFF00000000;
        pkt += 2;
        pkt[0] = (u64)u | ((u64)v << 16);
        pkt[1] = (u64)x1 | ((u64)y1 << 16) | 0x0FFFFFFF00000000;
        pkt += 2;
    }
    return pkt;
}

u64 *Menu_DrawPower(u64 *pkt, s32 x, s32 y, u16 kind) {
    s32 idx = 0;
    s32 width = func_002A0C40() * 20;

    switch (kind) {
    case '0':
        idx = 0;
        break;
    case '1':
        idx = 1;
        break;
    case '2':
        idx = 2;
        break;
    case '3':
        idx = 3;
        break;
    case '4':
        idx = 4;
        break;
    case '5':
        idx = 5;
        break;
    case '6':
        idx = 6;
        break;
    case '7':
    case '8':
        idx = 7;
        break;
    }
    pkt = Menu_DrawPicture(pkt, x, y, width, 32, idx + 20);
    switch (kind) {
    case '7':
        pkt = Menu_DrawPicture(pkt, x + width - 128, y - 16, 128, 64, 28);
        break;
    case '8':
        pkt = Menu_DrawPicture(pkt, x + width - 128, y - 16, 128, 64, 29);
        break;
    }
    return pkt;
}

u64 *Menu_DrawButtons(u64 *pkt, s32 x, s32 y, u16 *text, s32 unused) {
    s32 idx = 0;
    s32 width;
    s32 step;
    s32 c;

    while (*text != 0 && !MenuText_IsLineEnd(c = *text)) {
        width = 32;
        switch (c) {
        case 0xFF0B: /* plus */
            idx = 0;
            break;
        case 0xFF0F: /* slash */
            idx = 1;
            break;
        case 0xFF08: /* brackets */
            idx = 2;
            break;
        case 0xFF09:
            idx = 3;
            break;
        case 0x2191: /* arrows */
            idx = 4;
            break;
        case 0x2193:
            idx = 5;
            break;
        case 0x2190:
            idx = 6;
            break;
        case 0x2192:
            idx = 7;
            break;
        case 0x25CB: /* circle */
            idx = 8;
            break;
        case 0x25A1: /* square */
            idx = 9;
            if (text[1] == '*' || text[1] == 0xFF0A) {
                idx = 18;
                width = 64;
                text++;
            }
            break;
        case 0xD7: /* cross */
            idx = 10;
            break;
        case 0x25B3: /* triangle */
            idx = 11;
            break;
        case 'L':
        case 0xFF2C:
            switch (text[1]) {
            case '1':
            case 0xFF11:
                idx = 12;
                break;
            case '2':
            case 0xFF12:
                idx = 13;
                break;
            case '3':
            case 0xFF13:
                idx = 14;
                break;
            }
            text++;
            break;
        case 'R':
        case 0xFF32:
            switch (text[1]) {
            case '1':
            case 0xFF11:
                idx = 15;
                break;
            case '2':
            case 0xFF12:
                idx = 16;
                break;
            case '3':
            case 0xFF13:
                idx = 17;
                break;
            }
            text++;
            break;
        }
        pkt = Menu_DrawPicture(pkt, x + sMenuButtons[idx][0], y, width, 32, idx);
        step = sMenuButtons[idx][1] + 3;
        x += step;
        text++;
    }
    return pkt;
}

s32 Menu_IsSkillLocked(s32 kind, s32 num, s32 fighter) {
    s32 isLocked = 0;

    switch (kind) {
    case 0:
        switch (num) {
        case 0:
            isLocked = func_0020C360(fighter);
            break;
        case 1:
            isLocked = func_0020C3B8(fighter);
            break;
        }
        break;
    case 1:
        switch (num) {
        case 0:
            isLocked = func_0020C410(fighter);
            break;
        case 1:
            isLocked = func_0020C468(fighter);
            break;
        }
        break;
    case 2:
        isLocked = func_0020C4C0(fighter);
        break;
    case 7:
        isLocked = func_0020C518(fighter);
        break;
    case 3:
    case 4:
    case 5:
    case 6:
        break;
    }
    return isLocked;
}

#define IS_VISIBLE(y) (y0 < (y) + 32 && (y) < y1)

u64 *Menu_DrawSkills(u64 *pkt, s32 x0, s32 x1, s32 y0, s32 y1, s32 scroll, s32 fighter) {
    u16 *text = (u16 *)Menu_GetUnk18();
    s32 width;
    s32 y = y0 - scroll;
    s32 isOn;
    s32 num;
    s32 kind;
    s32 skill;
    s32 last;

    width = func_002A0C40() * 20;
    text++;
    isOn = 1;
    num = 0;
    last = 0;
    kind = -1;
    skill = 0;
    func_002A1340();
    func_002A15B0(1);
    func_002A14D0(1.0f, 1.0f);
    func_002A15D0(2);
    func_002A1648(255, 255, 255, 128);
    func_002A1678(0, 16, 16, 64);
    func_002A1540(x0, y0, x1 - 1, y1 - 1);
    pkt[0] = 0x1000000000008001;
    pkt[1] = 0xE;
    pkt += 2;
    pkt[0] = (u64)x0 | ((u64)(x1 - 1) << 16) | ((u64)y0 << 32) | ((u64)(y1 - 1) << 48);
    pkt[1] = GS_SCISSOR_1;
    pkt += 2;
    do {
        if (*text == TEXT_SAVE) {
            if (gSaveData->unk1F30[(text[1] - '0') * 100 + (text[2] - '0') * 10 + (text[3] - '0')].unk2 <= 0) {
                sMenuLight = 0.25f;
            }
            text += 4;
        }
        switch (*text) {
        case TEXT_NAME:
            kind = text[1] - '0';
            skill = -1;
            break;
        case TEXT_LINE:
            if (text[1] == '0') {
                skill++;
            }
            break;
        }
        if (*text != TEXT_NAME && Menu_IsSkillLocked(kind, skill, fighter)) {
            sMenuLight = 0.25f;
        }
        switch (*text) {
        case TEXT_NAME:
            y = num == 0 ? y + 6 : y + 12;
            if (IS_VISIBLE(y)) {
                pkt = Menu_DrawPower(pkt, x0, y - 3, text[1]);
                func_002A1648((s32)(sMenuLight * 252.0f), (s32)(sMenuLight * 245.0f), (s32)(sMenuLight * 222.0f), 128);
                func_002A1678((s32)(sMenuLight * 135.0f), (s32)(sMenuLight * 79.0f), (s32)(sMenuLight * 20.0f), 128);
                func_002A0F68(x0 + 26, y + 3, text + 2);
            }
            break;
        case TEXT_LINE:
            switch (text[1]) {
            case '0':
                y += 6;
                if (IS_VISIBLE(y)) {
                    func_002A1648((s32)(sMenuLight * 253.0f), (s32)(sMenuLight * 251.0f), (s32)(sMenuLight * 2.0f), 128);
                    func_002A1678((s32)(sMenuLight * 0.0f), (s32)(sMenuLight * 0.0f), (s32)(sMenuLight * 64.0f), 64);
                    func_002A0F68(x0 + 20, y + 3, text + 2);
                    pkt = Menu_DrawPicture(pkt, x0 + 9, y, width - 12, 28, 31);
                    pkt = Menu_DrawPicture(pkt, x0 - 6, y, width - 12, 28, 32);
                }
                break;
            case '1':
                if (last == TEXT_NAME) {
                    y += 6;
                }
                if (IS_VISIBLE(y)) {
                    func_002A1648((s32)(sMenuLight * 93.0f), (s32)(sMenuLight * 245.0f), (s32)(sMenuLight * 247.0f), 128);
                    func_002A1678((s32)(sMenuLight * 0.0f), (s32)(sMenuLight * 0.0f), (s32)(sMenuLight * 64.0f), 64);
                    func_002A0F68(x0 + 40, y + 3, text + 2);
                    pkt = Menu_DrawPicture(pkt, x0 + 29, y, width - 12, 28, 30);
                }
                break;
            case '2':
                if (last == TEXT_NAME) {
                    y += 6;
                }
                if (IS_VISIBLE(y)) {
                    func_002A1648((s32)(sMenuLight * 239.0f), (s32)(sMenuLight * 89.0f), (s32)(sMenuLight * 89.0f), 128);
                    func_002A1678((s32)(sMenuLight * 64.0f), (s32)(sMenuLight * 17.0f), (s32)(sMenuLight * 0.0f), 64);
                    func_002A0F68(x0 + 40, y + 3, text + 2);
                    pkt = Menu_DrawPicture(pkt, x0 + 29, y, width - 12, 28, 30);
                }
                break;
            case '3':
                if (last == TEXT_NAME) {
                    y += 6;
                }
                if (IS_VISIBLE(y)) {
                    func_002A1648((s32)(sMenuLight * 255.0f), (s32)(sMenuLight * 255.0f), (s32)(sMenuLight * 255.0f), 128);
                    func_002A1678((s32)(sMenuLight * 0.0f), (s32)(sMenuLight * 0.0f), (s32)(sMenuLight * 0.0f), 64);
                    func_002A0F68(x0 + 40, y + 3, text + 2);
                    pkt = Menu_DrawPicture(pkt, x0 + 29, y, width - 12, 28, 30);
                }
                break;
            }
            break;
        case TEXT_BUTTONS:
            if (IS_VISIBLE(y)) {
                if (text[1] != '0') {
                    pkt = Menu_DrawButtons(pkt, x0 + 24, y - 5, text + 1, num);
                }
            }
            break;
        case TEXT_END:
            isOn = 0;
            break;
        default:
            if (IS_VISIBLE(y)) {
                func_002A0F68(x0 + 20, y + 3, text);
            }
            break;
        }
        y += 25;
        num++;
        sMenuLight = 1.0f;
        last = *text;
        text = MenuText_SkipLine(text);
        if (*text == 0) {
            break;
        }
    } while (isOn);
    func_002A13E8();
    pkt[0] = 0x1000000000008001;
    pkt[1] = 0xE;
    pkt += 2;
    pkt[0] = ((u64)511 << 16) | ((u64)447 << 48);
    pkt[1] = GS_SCISSOR_1;
    pkt += 2;
    return pkt;
}

u64 *Menu_DrawScrollBar(u64 *pkt, s32 unused, s32 x, s32 y0, s32 y1, s32 scroll) {
    s32 view = func_002A0C40() * 18;
    s32 height = y1 - y0;
    s32 half = height / 2;
    f32 all;
    f32 size;

    pkt = Menu_DrawPicture(pkt, x, y0, 9, height - half, 33);
    pkt = Menu_DrawPicture(pkt, x, y1, 9, -half, 33);
    x += 2;
    y0 += 2;
    y1 -= 2;
    all = Menu_GetScrollMax() + view;
    height = y1 - y0;
    size = height;
    if (all > 0.0f) {
        y0 += (s32)(scroll * size / all);
        y1 = y0 + (s32)(view * size / all);
        height = y1 - y0;
    }
    half = height / 2;
    pkt = Menu_DrawPicture(pkt, x, y0 - 27, 5, height - half + 27, 34);
    return Menu_DrawPicture(pkt, x, y1 + 27, 5, -(half + 27), 34);
}

s32 Menu_GetScrollMax(void) {
    s32 y = 0;
    s32 last = 0;
    s32 num = 0;
    s32 isOn = 1;
    u16 *text = (u16 *)Menu_GetUnk18();
    s32 view;
    s32 c;

    view = func_002A0C40() * 18;
    text++;
    do {
        c = *text;
        switch (c) {
        case TEXT_NAME:
            y = num == 0 ? y + 6 : y + 12;
            break;
        case TEXT_LINE:
            if (text[1] == '0') {
                y += 6;
            } else if (last == TEXT_NAME) {
                y += 6;
            }
            break;
        case TEXT_END:
            isOn = 0;
            break;
        }
        last = c;
        text = MenuText_SkipLine(text);
        if (*text == 0) {
            break;
        }
        y += 25;
        num++;
    } while (isOn);
    y = y - view + 6;
    return y < 0 ? 0 : y;
}

u16 *Menu_FindName(s32 idx) {
    s32 isOn = 1;
    u16 *name = NULL;
    u16 *text = (u16 *)Menu_GetUnk1C();

    text++;
    while (isOn) {
        switch (*text) {
        case TEXT_LINE:
            if (text[1] == '0') {
                if (idx <= 0) {
                    isOn = 0;
                    name = text + 2;
                }
                idx--;
            }
            break;
        case TEXT_END:
            isOn = 0;
            break;
        }
        text = MenuText_SkipLine(text);
        if (*text == 0) {
            break;
        }
    }
    return name;
}

void Menu_DrawName(s32 x, s32 y, s32 idx, f32 alpha, s32 align) {
    u16 *text = Menu_FindName(idx);
    s32 old = func_002A0C10();

    func_002A1340();
    func_002A15B0(1);
    func_002A14B0(0.9f);
    func_002A14D0(0.95f, 1.0f);
    func_002A1648(255, 255, 255, (u32)(alpha * 128.0f));
    func_002A15D0(2);
    func_002A1678(32, 32, 255, (u32)(alpha * 64.0f));
    switch (align) {
    case 0:
        func_002A1590(0);
        break;
    case 1:
        func_002A1590(2);
        break;
    default:
        func_002A1590(1);
        break;
    }
    func_002A0F68(x, y, text);
    func_002A13E8();
    func_002A0818(old);
    func_002716B8(0xE0, 1);
}
