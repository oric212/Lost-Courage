#include "common.h"
#include "sys/lib.h"
#include "sys/pad.h"

/* Sony's libpad2 and libdbc; the names in the symbol files are still the addresses. */

typedef struct {
    s32 option;
    s32 port;
    s32 slot;
    s32 number;
    u8 unk10[16];
} scePad2SocketParam;

s32 sceDbcInit(void);
s32 scePad2Init(s32 mode);
s32 scePad2CreateSocket(scePad2SocketParam *param, void *buf);
s32 scePad2Read(s32 socket, void *data);
s32 scePad2GetButtonProfile(s32 socket, u8 *profile);
s32 scePad2GetState(s32 socket);

void PadVib_Init(void); /* asks both controllers for their motors */
void PadVib_Update(void); /* moves the motors */

s32 gPadUnused = 1;

#define STATE_READY 1 /* scePad2StateStable */
#define REPEAT_FIRST 10
#define REPEAT_FIRST_SLOW 15

void Pad_Init(void) {
    scePad2SocketParam param;

    sceDbcInit();
    scePad2Init(0);
    memset(gPad, 0, sizeof(gPad));
    memset(&param, 0, sizeof(param));
    param.option = 2;
    param.slot = 0;
    param.port = 0;
    gPad[0].socket = scePad2CreateSocket(&param, &gPad[0]);
    memset(&param, 0, sizeof(param));
    param.option = 2;
    param.port = 1;
    param.slot = 0;
    gPad[1].socket = scePad2CreateSocket(&param, &gPad[1]);
}

/* Nothing pressed, sticks in the middle. */
#define PAD_CLEAR_DATA(i) \
    memset(gPad[i].data, 0, sizeof(gPad[i].data)); \
    memset(gPad[i].wait, 0, sizeof(gPad[i].wait)); \
    gPad[i].data[0] = 0xFF; \
    gPad[i].data[1] = 0xFF; \
    gPad[i].data[2] = 0x80; \
    gPad[i].data[3] = 0x80; \
    gPad[i].data[4] = 0x80; \
    gPad[i].data[5] = 0x80; \
    gPad[i].now = 0; \
    gPad[i].last = 0; \
    gPad[i].pressed = 0; \
    gPad[i].held = 0; \
    gPad[i].repeat = 0

/*
 * Reads both controllers. A button that is held is given out again and again in `repeat`: first after `first` pictures,
 * then every second one.
 */
#define PAD_UPDATE(first) \
    s32 i; \
\
    for (i = 0; i < 2; i++) { \
        gPad[i].state = scePad2GetState(gPad[i].socket); \
        if (gPad[i].state == STATE_READY) { \
            switch (gPad[i].step) { \
            case 0: \
                PadVib_Init(); \
                /* fallthrough */ \
            case 1: \
                gPad[i].ret = scePad2GetButtonProfile(gPad[i].socket, gPad[i].profile); \
                if (gPad[i].ret >= 0) { \
                    gPad[i].step++; \
                } \
                break; \
            case 2: \
                gPad[i].size = scePad2Read(gPad[i].socket, gPad[i].data); \
                gPad[i].now = ((gPad[i].data[1] << 8) | gPad[i].data[0]) ^ 0xFFFF; \
                gPad[i].pressed = gPad[i].now & ~gPad[i].last; \
                gPad[i].last = gPad[i].now; \
                if (gPad[i].held == gPad[i].now && gPad[i].held != 0) { \
                    if (gPad[i].wait[0] == 0) { \
                        if (gPad[i].wait[1] == 0) { \
                            gPad[i].repeat = gPad[i].held; \
                            gPad[i].wait[1] = 1; \
                        } else { \
                            gPad[i].wait[1]--; \
                            gPad[i].repeat = 0; \
                        } \
                    } else { \
                        gPad[i].wait[0]--; \
                        gPad[i].repeat = 0; \
                    } \
                } else { \
                    gPad[i].held = 0; \
                    gPad[i].repeat = 0; \
                } \
                if (gPad[i].pressed != 0) { \
                    gPad[i].held = gPad[i].pressed; \
                    gPad[i].repeat = gPad[i].pressed; \
                    gPad[i].wait[0] = first; \
                    gPad[i].wait[1] = 1; \
                } \
                if (Pad_IsDigital(i)) { \
                    PAD_CLEAR_DATA(i); \
                } \
                break; \
            } \
        } else { \
            gPad[i].step = 0; \
            PAD_CLEAR_DATA(i); \
        } \
    } \
    PadVib_Update()

#ifdef BT2_PC
#define KEEP_PICTURES 24 /* a press waits no longer than this */
#define PAD_DIRECTIONS (PAD_UP | PAD_DOWN | PAD_LEFT | PAD_RIGHT)

static s32 sPadIsLate; /* a menu asked for the buttons since the last wait */
static s32 sPadIsFresh; /* read after the last wait for a picture */
static s32 sPadPicture;
static void *sPadMenu; /* the menu whose presses are kept */
static s32 sPadKept[2];
static s32 sPadKeptAt[2];
static s32 sPadTakenAt[2];
static s32 sPadIsBlocked; /* the menu took no buttons when it asked last */
static s32 sPadAskedAt;
static s32 sPadIsMove[2]; /* the last press the menu took was only a direction */

/* As the original reads them: for fights. */
void Pad_UpdateNow(void) {
    PAD_UPDATE(REPEAT_FIRST);
}

static void Pad_UpdateNowSlow(void) {
    PAD_UPDATE(REPEAT_FIRST_SLOW);
}

/*
 * PC: menus act on the buttons after they waited for the picture, a picture after they read them. So they are read again
 * after that wait, and not at the next picture's beginning.
 */
static void Pad_UpdateLate(void) {
    sPadIsLate = 1;
    if (sPadIsFresh) {
        sPadIsFresh = 0;
    } else {
        sPadPicture++;
        Pad_UpdateNowSlow(); /* everywhere: the shorter wait relied on the entries' slow moves */
    }
}

void Pad_Update(void) {
    Pad_UpdateLate();
}

void Pad_UpdateSlow(void) {
    Pad_UpdateLate();
}

/* After the wait for a picture. Only for a menu, which asked for the buttons since the last one. */
void Pad_UpdateAfterVsync(void) {
    sPadIsFresh = 0;
    if (sPadIsLate) {
        Pad_UpdateLate();
        sPadIsLate = 0;
        sPadIsFresh = 1;
    }
}

/*
 * PC: a button pressed while a menu still moves is kept until the menu takes buttons again; the original loses it. Not
 * after anything but a direction, so that a second press does not answer the question that the first one opened.
 */
void Pad_Keep(void *menu, s32 isTaking) {
    s32 i;

    if (sPadMenu != menu) {
        sPadMenu = menu;
        for (i = 0; i < 2; i++) {
            sPadKept[i] = 0;
            sPadIsMove[i] = 0;
        }
    }
    sPadIsBlocked = !isTaking;
    sPadAskedAt = sPadPicture;
    for (i = 0; i < 2; i++) {
        if (!isTaking) {
            if (sPadIsMove[i] && gPad[i].pressed != 0 && sPadTakenAt[i] != sPadPicture) {
                sPadKept[i] = gPad[i].pressed;
                sPadKeptAt[i] = sPadPicture;
            }
        } else {
            if (sPadKept[i] != 0 && sPadPicture - sPadKeptAt[i] <= KEEP_PICTURES) {
                gPad[i].pressed |= sPadKept[i];
                gPad[i].repeat |= sPadKept[i];
            }
            sPadKept[i] = 0;
            if ((gPad[i].pressed | gPad[i].repeat) != 0) {
                sPadIsMove[i] = ((gPad[i].pressed | gPad[i].repeat) & ~PAD_DIRECTIONS) == 0;
                sPadTakenAt[i] = sPadPicture;
            }
        }
    }
}

/* PC: the menu's animation keeps the player waiting. */
s32 Pad_IsBlocked(void *menu) {
    return sPadMenu == menu && sPadIsBlocked && sPadPicture - sPadAskedAt <= 1;
}
#else
void Pad_Update(void) {
    PAD_UPDATE(REPEAT_FIRST);
}

/* The same with a longer wait before a held button repeats. */
void Pad_UpdateSlow(void) {
    PAD_UPDATE(REPEAT_FIRST_SLOW);
}
#endif

void Pad_InitChoice(s32 player) {
    gPad[player].choice = 1;
}

/* A choice between two lines: 1 when it is taken, -1 when it is left, 0 while it goes on. */
s32 Pad_UpdateChoice(s32 player) {
    if (gPad[player].repeat & PAD_UP) {
        if (gPad[player].choice > 0) {
            gPad[player].choice--;
        }
    } else if (gPad[player].repeat & PAD_DOWN) {
        if (gPad[player].choice <= 0) {
            gPad[player].choice++;
        }
    } else {
        if (gPad[player].pressed & PAD_CROSS) {
            return 1;
        }
        if (gPad[player].pressed & PAD_TRIANGLE) {
            return -1;
        }
    }
    return 0;
}

s32 Pad_IsCrossPressed(s32 player) {
    if (gPad[player].pressed & PAD_CROSS) {
        return 1;
    }
    return 0;
}

s32 Pad_IsAnyPressed(s32 player) {
    if (gPad[player].pressed & (PAD_CROSS | PAD_TRIANGLE | PAD_R1)) {
        return 1;
    }
    return 0;
}

/* A controller without sticks: it has only plain buttons, and no L3 and R3. */
s32 Pad_IsDigital(s32 player) {
    if (gPad[player].profile[0] == 0xF9 && gPad[player].profile[1] == 0xFF && gPad[player].profile[2] == 0 &&
        gPad[player].profile[3] == 0) {
        return 1;
    }
    return 0;
}

/* Position of a stick, 0 to 255. */
u8 Pad_GetStick(s32 player, s32 axis) {
    s32 idx;

    switch (axis) {
    case PAD_AXIS_RX:
        idx = 2;
        break;
    case PAD_AXIS_RY:
        idx = 3;
        break;
    case PAD_AXIS_LX:
        idx = 4;
        break;
    case PAD_AXIS_LY:
        idx = 5;
        break;
    default:
        return 0;
    }
    return gPad[player].data[idx];
}

/* From -1 to 1; the `dead` steps around the middle count as 0. */
f32 Pad_ScaleStick(u8 value, s32 dead) {
    f32 pos = value - 127.5f;

    if (pos > 0.0f) {
        pos -= dead;
        if (pos < 0.0f) {
            pos = 0.0f;
        }
    } else {
        pos += dead;
        if (pos > 0.0f) {
            pos = 0.0f;
        }
    }
    return pos / (127.5f - dead);
}

f32 Pad_GetStickScaled(s32 player, s32 axis, s32 dead) {
    return Pad_ScaleStick(Pad_GetStick(player, axis), dead);
}

void func_0028C640(s32 value) {
    gPadUnused = value;
}
