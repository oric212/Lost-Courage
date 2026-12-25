#include "common.h"
#include "battle/battle_work.h"
#include "battle/chara.h"
#include "battle/fighter.h"
#include "battle/com.h"
#include "game/save_data.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/* The buttons of a controller, as a fighter gets them. */

#define ACTIONS 8 /* those that can be put on other buttons in the options */
#define BUTTONS 32
#define TIME_MAX 100
#define PUSH_SHORT 7 /* pictures */
#define PUSH_LONG 6

#define BATTLE_FLAG_200 0x200
#define BATTLE_FLAG_400 0x400
#define BATTLE_FLAGS_NO_TIME 0x3800 /* the clock of the fight stands still (guess) */

/* Buttons from 0x10000 on: the sticks, each direction and any of them. */
#define PAD_UP 0x10
#define PAD_RIGHT 0x20
#define PAD_DOWN 0x40
#define PAD_LEFT 0x80
#define PAD_CROSS (PAD_UP | PAD_RIGHT | PAD_DOWN | PAD_LEFT)
#define LEFT_UP 0x10000
#define LEFT_DOWN 0x20000
#define LEFT_LEFT 0x40000
#define LEFT_RIGHT 0x80000
#define LEFT_STICK 0xF0000
#define RIGHT_UP 0x100000
#define RIGHT_DOWN 0x200000
#define RIGHT_LEFT 0x400000
#define RIGHT_RIGHT 0x800000
#define RIGHT_STICK 0xF00000
#define ANY_LEFT 0x1000000
#define ANY_RIGHT 0x2000000
#define ANY_CROSS 0x4000000

#define STICK_DEAD 50
#define STICK_MIN 0.1f

typedef struct {
    f32 x; /* the way to go, from the left stick or the buttons */
    f32 y;
    f32 leftX; /* the sticks, -1 to 1 */
    f32 leftY;
    f32 rightX; /* 0x10 */
    f32 rightY;
    f32 size;
    f32 rightSize;
    s32 buttons; /* 0x20 */
} FighterPadState; /* 0x24 */

/* The start of Fighter. */
typedef struct {
    FighterPadState now;
    FighterPadState old;
    s32 held; /* 0x48 */
    s32 pressed;
    s32 released;
    s32 allowed;
    s32 map[33];          /* 0x58: which buttons do what */
    s8 heldTime[BUTTONS]; /* 0xDC: in pictures */
    s8 idleTime[BUTTONS];
    s8 pressTime[BUTTONS]; /* since it was pressed */
} FighterPad; /* 0x13C */

#define PAD(fighter) ((FighterPad *)(fighter))

typedef struct {
    u8 unk0[0x100C];
    s32 action[BATTLE_SIDES][ACTIONS];
} SaveDataButtons;

/* Another view of Pad. */
typedef struct {
    u8 unk0[0x108];
    s32 isReady; /* guess */
    u8 unk10C[0x20];
    s32 held; /* 0x12C */
    u8 unk130[0x50];
} PadView; /* 0x180 */

extern PadView gPad[];

s32 Fighter_IsDown(Fighter *fighter); /* no health left */
u8 Pad_GetStick(s32 port, s32 direction);
f32 Pad_ScaleStick(u8 value, s32 dead); /* from a stick's byte to -1..1 */

/* The number of the highest bit. */
s32 FighterPad_GetBitNum(s32 bits) {
    s32 num = 0;

    while (bits >>= 1) {
        num++;
    }
    return num;
}

/* The button that the player has put an action on. */
s32 FighterPad_GetButton(Fighter *fighter, s32 action) {
    s32 button[ACTIONS] = { 0x2000, 0x4000, 0x8000, 0x1000, 0x400, 0x100, 0x800, 0x200 };
    s32 i;

    for (i = 0; i < ACTIONS; i++) {
        if (((SaveDataButtons *)gSaveData)->action[fighter->side][i] == action) {
            return button[i];
        }
    }
    return 0;
}

void FighterPad_InitMap(Fighter *fighter, s32 side) {
    FighterPad *pad = PAD(fighter);
    s32 allowed;

    memset(pad->map, 0, sizeof(pad->map));
    if (gBattle->side[fighter->side].unk1C4) {
        pad->map[0] = 0x8000;
        pad->map[1] = 0x1000;
        pad->map[2] = 0x2000;
        pad->map[3] = 0x4000;
        pad->map[4] = 0x800;
        pad->map[5] = 0x200;
        pad->map[6] = 0x400;
        pad->map[7] = 0x100;
    } else {
        pad->map[0] = FighterPad_GetButton(fighter, 0);
        pad->map[1] = FighterPad_GetButton(fighter, 3);
        pad->map[2] = FighterPad_GetButton(fighter, 2);
        pad->map[3] = FighterPad_GetButton(fighter, 1);
        pad->map[4] = FighterPad_GetButton(fighter, 6);
        pad->map[5] = FighterPad_GetButton(fighter, 7);
        pad->map[6] = FighterPad_GetButton(fighter, 4);
        pad->map[7] = FighterPad_GetButton(fighter, 5);
    }
    pad->map[8] = ANY_LEFT | ANY_CROSS;
    pad->map[9] = 0x4;
    pad->map[10] = ANY_LEFT | ANY_CROSS | 0xFF00;
    pad->map[11] = 0xF000;
    pad->map[24] = 0x2000;
    pad->map[25] = 0x4000;
    pad->map[27] = 0x8000;
    pad->map[26] = 0x1000;
    pad->map[28] = 0x2;
    pad->map[29] = 0x4;
    pad->map[30] = LEFT_STICK;
    pad->map[31] = RIGHT_STICK;
    pad->map[32] = 0x1;
    pad->map[12] |= LEFT_UP;
    pad->map[12] |= PAD_UP;
    pad->map[13] |= LEFT_DOWN;
    pad->map[13] |= PAD_DOWN;
    pad->map[14] |= LEFT_LEFT;
    pad->map[14] |= PAD_LEFT;
    pad->map[15] |= LEFT_RIGHT;
    pad->map[15] |= PAD_RIGHT;
    if (!(pad->map[12] & LEFT_UP)) {
        pad->map[16] = LEFT_UP;
    }
    if (!(pad->map[13] & LEFT_DOWN)) {
        pad->map[17] = LEFT_DOWN;
    }
    if (!(pad->map[14] & LEFT_LEFT)) {
        pad->map[18] = LEFT_LEFT;
    }
    if (!(pad->map[15] & LEFT_RIGHT)) {
        pad->map[19] = LEFT_RIGHT;
    }
    if (!(pad->map[12] & PAD_UP)) {
        pad->map[16] = PAD_UP;
    }
    if (!(pad->map[13] & PAD_DOWN)) {
        pad->map[17] = PAD_DOWN;
    }
    if (!(pad->map[14] & PAD_LEFT)) {
        pad->map[18] = PAD_LEFT;
    }
    if (!(pad->map[15] & PAD_RIGHT)) {
        pad->map[19] = PAD_RIGHT;
    }
    pad->map[20] = RIGHT_UP;
    pad->map[21] = RIGHT_DOWN;
    pad->map[22] = RIGHT_LEFT;
    pad->map[23] = RIGHT_RIGHT;
    allowed = pad->map[12] | pad->map[13];
    allowed |= pad->map[14];
    allowed |= pad->map[15];
    allowed |= pad->map[2];
    allowed |= pad->map[3];
    allowed |= pad->map[4];
    allowed |= pad->map[5];
    allowed |= pad->map[32];
    pad->allowed = allowed;
}

void FighterPad_Update(Fighter *fighter, s32 port) {
    FighterPad *pad = PAD(fighter);
    s32 isCpu = gBattle->side[fighter->side].unk1C4 != 0;
    s32 isOff = 0;
    s32 i;

    if (Fighter_IsDown(fighter)) {
        isOff = 1;
    }
    if (Fighter_IsBit(fighter, 10, 0x40)) {
        isOff = 1;
    }
    if (gBattle->flags & BATTLE_FLAG_200) {
        isOff = 1;
    }
    pad->old = pad->now;
    memset(&pad->now, 0, sizeof(pad->now));
    if (!Fighter_IsBit(fighter, 0, 0x100000) && !(gBattle->flags & BATTLE_FLAGS_NO_TIME)) {
        u8 stick[4] = { 0x80, 0x80, 0x80, 0x80 };
        s32 buttons = 0;

        if (!isOff) {
            if (isCpu) {
                buttons = Com_GetPadState(fighter->side, stick);
            } else if (gPad[port].isReady) {
                stick[0] = Pad_GetStick(port, LEFT_LEFT);
                stick[1] = Pad_GetStick(port, LEFT_RIGHT);
                stick[2] = Pad_GetStick(port, LEFT_UP);
                stick[3] = Pad_GetStick(port, LEFT_DOWN);
                buttons = gPad[port].held;
            }
            if (gBattle->flags & BATTLE_FLAG_400) {
                buttons &= pad->allowed;
            }
        }
        pad->now.leftX = Pad_ScaleStick(stick[0], STICK_DEAD);
        pad->now.leftY = Pad_ScaleStick(stick[1], STICK_DEAD);
        pad->now.rightX = Pad_ScaleStick(stick[2], STICK_DEAD);
        pad->now.rightY = Pad_ScaleStick(stick[3], STICK_DEAD);
        pad->now.buttons = buttons;
    }
    pad->now.x = 0.0f;
    pad->now.y = 0.0f;
    if (pad->map[8] & ANY_LEFT) {
        pad->now.x = pad->now.leftX;
        pad->now.y = pad->now.leftY;
    }
    if (pad->map[8] & ANY_CROSS) {
        if (pad->now.buttons & PAD_LEFT) {
            pad->now.x = -1.0f;
        }
        if (pad->now.buttons & PAD_RIGHT) {
            pad->now.x = 1.0f;
        }
        if (pad->now.buttons & PAD_UP) {
            pad->now.y = -1.0f;
        }
        if (pad->now.buttons & PAD_DOWN) {
            pad->now.y = 1.0f;
        }
    }
    pad->now.size = sqrtf(pad->now.x * pad->now.x + pad->now.y * pad->now.y);
    if (pad->now.size > 1.0f) {
        pad->now.x /= pad->now.size;
        pad->now.y /= pad->now.size;
        pad->now.size = 1.0f;
    }
    pad->now.rightSize = sqrtf(pad->now.rightX * pad->now.rightX + pad->now.rightY * pad->now.rightY);
    if (pad->now.rightSize > 1.0f) {
        pad->now.rightX /= pad->now.rightSize;
        pad->now.rightY /= pad->now.rightSize;
        pad->now.rightSize = 1.0f;
    }
    if (pad->now.leftX < -STICK_MIN) {
        pad->now.buttons |= LEFT_LEFT;
    }
    if (pad->now.leftX > STICK_MIN) {
        pad->now.buttons |= LEFT_RIGHT;
    }
    if (pad->now.leftY < -STICK_MIN) {
        pad->now.buttons |= LEFT_UP;
    }
    if (pad->now.leftY > STICK_MIN) {
        pad->now.buttons |= LEFT_DOWN;
    }
    if (pad->now.rightX < -STICK_MIN) {
        pad->now.buttons |= RIGHT_LEFT;
    }
    if (pad->now.rightX > STICK_MIN) {
        pad->now.buttons |= RIGHT_RIGHT;
    }
    if (pad->now.rightY < -STICK_MIN) {
        pad->now.buttons |= RIGHT_UP;
    }
    if (pad->now.rightY > STICK_MIN) {
        pad->now.buttons |= RIGHT_DOWN;
    }
    if (pad->now.buttons & LEFT_STICK) {
        pad->now.buttons |= ANY_LEFT;
    }
    if (pad->now.buttons & RIGHT_STICK) {
        pad->now.buttons |= ANY_RIGHT;
    }
    if (pad->now.buttons & PAD_CROSS) {
        pad->now.buttons |= ANY_CROSS;
    }
    pad->held = pad->now.buttons;
    pad->pressed = pad->now.buttons & ~pad->old.buttons;
    pad->released = pad->old.buttons & ~pad->now.buttons;
    if (!(gBattle->flags & BATTLE_FLAGS_NO_TIME)) {
        for (i = 0; i < BUTTONS; i++) {
            s32 bit = 1 << i;

            if (pad->held & bit) {
                if (pad->heldTime[i] < TIME_MAX) {
                    pad->heldTime[i]++;
                }
            } else {
                pad->heldTime[i] = 0;
            }
            if (pad->held & bit) {
                pad->idleTime[i] = 0;
            } else if (pad->idleTime[i] < TIME_MAX) {
                pad->idleTime[i]++;
            }
            if (pad->pressed & bit) {
                pad->pressTime[i] = 0;
            } else if (pad->pressTime[i] < TIME_MAX) {
                pad->pressTime[i]++;
            }
        }
    }
}

s32 FighterPad_TestMap(s32 action, s32 buttons, s32 *map) {
    return buttons & map[action];
}

/* Whether the button of an action was pressed in this picture. */
s32 FighterPad_IsPressed(Fighter *fighter, s32 action) {
    return FighterPad_TestMap(action, PAD(fighter)->pressed, PAD(fighter)->map);
}

/* Whether it is held. */
s32 FighterPad_IsHeld(Fighter *fighter, s32 action) {
    return FighterPad_TestMap(action, PAD(fighter)->held, PAD(fighter)->map);
}

/* Whether it was let go. */
s32 FighterPad_IsReleased(Fighter *fighter, s32 action) {
    return FighterPad_TestMap(action, PAD(fighter)->released, PAD(fighter)->map);
}

/* The buttons of an action. */
s32 FighterPad_GetButtons(Fighter *fighter, s32 action) {
    return PAD(fighter)->map[action];
}

s32 FighterPad_GetTime(s32 action, s8 *time, s32 *map) {
    return time[FighterPad_GetBitNum(map[action])];
}

s32 FighterPad_GetHeldTime(Fighter *fighter, s32 action) {
    return FighterPad_GetTime(action, PAD(fighter)->heldTime, PAD(fighter)->map);
}

s32 FighterPad_GetIdleTime(Fighter *fighter, s32 action) {
    return FighterPad_GetTime(action, PAD(fighter)->idleTime, PAD(fighter)->map);
}

s32 FighterPad_GetPressTime(Fighter *fighter, s32 action) {
    return FighterPad_GetTime(action, PAD(fighter)->pressTime, PAD(fighter)->map);
}

/* Whether a button was pushed for a short or a long time. */
s32 FighterPad_IsPushed(Fighter *fighter, s32 kind) {
    switch (kind) {
        case 0:
            if (!FighterPad_IsReleased(fighter, 0) || FighterPad_GetPressTime(fighter, 0) >= PUSH_SHORT) {
                return 0;
            }
            return 1;
        case 1:
            if (!FighterPad_IsHeld(fighter, 0) || FighterPad_GetPressTime(fighter, 0) != PUSH_LONG) {
                return 0;
            }
            return 1;
        case 2:
            if (!FighterPad_IsReleased(fighter, 1) || FighterPad_GetPressTime(fighter, 1) >= PUSH_SHORT || FighterPad_IsHeld(fighter, 7)) {
                return 0;
            }
            return 1;
        case 3:
            if (!FighterPad_IsHeld(fighter, 1) || FighterPad_GetPressTime(fighter, 1) != PUSH_LONG || FighterPad_IsHeld(fighter, 7)) {
                return 0;
            }
            return 1;
        case 9:
            break;
    }
    return 0;
}

f32 FighterPad_GetLeftX(Fighter *fighter) {
    return PAD(fighter)->now.leftX;
}

f32 FighterPad_GetLeftY(Fighter *fighter) {
    return PAD(fighter)->now.leftY;
}

f32 FighterPad_GetRightX(Fighter *fighter) {
    return PAD(fighter)->now.rightX;
}

f32 FighterPad_GetRightY(Fighter *fighter) {
    return PAD(fighter)->now.rightY;
}

f32 FighterPad_GetMoveX(Fighter *fighter) {
    return PAD(fighter)->now.x;
}

f32 FighterPad_GetMoveY(Fighter *fighter) {
    return PAD(fighter)->now.y;
}

f32 FighterPad_GetMoveSize(Fighter *fighter) {
    return PAD(fighter)->now.size;
}

f32 FighterPad_GetRightSize(Fighter *fighter) {
    return PAD(fighter)->now.rightSize;
}
