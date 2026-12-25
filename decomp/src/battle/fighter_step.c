#include "common.h"
#include "battle/battle_work.h"
#include "battle/chara.h"
#include "battle/fighter.h"
#include "battle/fighter_states.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/* What a fighter does: every state has its functions, which are called here, and what runs along in every picture. */

#define PI 3.1415926f
#define HALF_PI 1.5707963f

#define HOVER_STEP 0.10471975f /* once around in two seconds */
#define NO_STATE -1
#define STATES_KEPT 256
#define SECOND 30
#define KI_UNIT 100000 /* one bar */

#define BATTLE_FLAGS_NO_TIME 0x3800 /* the clock of the fight stands still (guess) */
#define FIGHTERS_FLAG_10 0x10 /* FighterSys.flags */

#define MOTION_100000 0x100000

/* CharaState.asked: how the ki is filled up (guess) */
#define ASKED_ALL 0x3E00
#define ITEM_BIT 0x40000000000 /* guess */

/* Another view of FighterBody. */
typedef struct {
    VuVec pos;
    VuVec angle;
    VuVec dir;     /* where it goes */
    VuVec moveDir; /* 0x30: the same, after the last change */
    VuVec move;    /* 0x40: the way of the last picture (guess) */
    VuVec unk50;
    f32 shake[3]; /* 0x60: beside its place, only for the eye */
    u8 unk6C[0x28];
    f32 turn; /* 0x94: of the motion, taken over at its end (guess) */
    u8 unk98[0x18];
    f32 pitch; /* 0xB0: where it is to look */
    f32 yaw;
    f32 pitchAdd; /* 0xB8: of the controller */
    f32 yawAdd;
    f32 speed; /* 0xC0 */
    f32 fall;
    f32 hover; /* 0xC8: angle of the wave */
    u8 unkCC[0x10];
    s32 airTime; /* 0xDC: pictures in the air */
} StateBody; /* 0xE0 */

#define PLACE(fighter) ((StateBody *)Fighter_GetBody(fighter))

/* The functions of a state, all may be missing. */
typedef struct {
    void (*start)(Fighter *fighter);
    void (*update)(Fighter *fighter);
    s32 (*getNext)(Fighter *fighter); /* the state that follows, or NO_STATE */
    void (*end)(Fighter *fighter, s32 next);
} FighterState; /* 0x10 */

/* Another view of Fighter. */
typedef struct {
    u8 unk0[0x8C0];
    s32 unk8C0[3];
    s32 stateTime; /* 0x8CC: pictures in the state */
    s32 unk8D0[4];
    u8 unk8E0[0xB8];
    s32 unk998;
    s32 unk99C;
    s32 unk9A0;
    s32 unk9A4;
    s32 unk9A8;
    s32 unk9AC;
    s32 unk9B0;
    s32 unk9B4;
    s32 unk9B8[2];
    s32 unk9C0; /* a button that has to stay pressed, or -1 (guess) */
    u8 unk9C4[0x4C];
    s32 unkA10;
    s32 unkA14;
    s32 unkA18;
    s32 unkA1C;
    s32 unkA20[5];
    s32 unkA34;
    s32 unkA38;
    s32 unkA3C;
    s32 unkA40;
    s32 unkA44;
    f32 unkA48;
    s32 unkA4C;
    u8 unkA50[0x134];
    s32 unkB84;
    u8 unkB88[0xC];
    s32 unkB94;
    u8 unkB98[40];
    s32 unkBC0;
    s32 unkBC4;
    s32 unkBC8;
    u8 unkBCC[0x34];
    s32 state; /* 0xC00 */
    s32 unkC04;
    s32 unkC08;
    s32 subState;
    s32 oldState[STATES_KEPT]; /* 0xC10 */
    s32 oldStateNum;
    u8 isKept; /* 0x1014: the state is not left (guess) */
    u8 unk1015[0x4FB];
    s32 frame; /* 0x1510 */
    s32 timer[5]; /* 0x1514 */
    s32 unk1528;
} StateFighter;

#define STATE(fighter) ((StateFighter *)(fighter))

/* Another view of Chara. */
typedef struct {
    u8 unk0[0xAF0];
    s32 asked;
    u8 unkAF4[0xF8];
    f32 motionTime; /* 0xBEC (guess) */
    f32 motionStep;
} StateChara;

#define CHARA(fighter) ((StateChara *)(fighter)->chara)

FighterState gFighterStates[] = {
    /* 0x00 */ { NULL, NULL, func_0021F9E8, NULL },
    /* 0x01 */ { NULL, NULL, func_0021F9F0, NULL },
    /* 0x02 */ { NULL, NULL, func_0021FA20, NULL },
    /* 0x03 */ { func_00224DD0, func_00224DE8, func_00224EA0, func_00224ED0 },
    /* 0x04 */ { func_00224ED8, func_00224F48, func_00225098, func_002250C8 },
    /* 0x05 */ { func_002250D0, func_00225138, func_00225258, func_00225288 },
    /* 0x06 */ { func_00227E30, func_00227E60, func_00228118, func_002282B0 },
    /* 0x07 */ { func_002282B8, func_00228398, func_002287F8, func_002289C8 },
    /* 0x08 */ { func_002289D0, func_00228AC0, func_00229240, func_00229460 },
    /* 0x09 */ { func_00229468, func_002294D8, func_00229678, func_002298B0 },
    /* 0x0A */ { func_002298B8, func_00229968, func_00229CE0, func_0022A128 },
    /* 0x0B */ { func_0022A130, func_0022A178, func_0022A2D8, func_0022A380 },
    /* 0x0C */ { func_0022A388, func_0022A3D8, func_0022A568, func_0022A5C8 },
    /* 0x0D */ { func_0022A5D0, func_0022A6D0, func_0022AE78, func_0022B210 },
    /* 0x0E */ { func_0022A5D0, func_0022A6D0, func_0022AE78, func_0022B210 },
    /* 0x0F */ { func_0022B218, func_0022B3A8, func_0022BBE0, func_0022BEF8 },
    /* 0x10 */ { func_0022B218, func_0022B3A8, func_0022BBE0, func_0022BEF8 },
    /* 0x11 */ { func_0022BF00, func_0022BF50, func_0022C090, func_0022C0E8 },
    /* 0x12 */ { func_0022C0F0, func_0022C140, func_0022C450, func_0022C528 },
    /* 0x13 */ { func_0022C530, func_0022C588, func_0022C8B0, func_0022C9B0 },
    /* 0x14 */ { func_0022C9B8, func_0022CA10, func_0022CD70, func_0022CE70 },
    /* 0x15 */ { func_0022CE78, func_0022D200, func_0022D550, func_0022D8D8 },
    /* 0x16 */ { func_0022CE78, func_0022D200, func_0022D550, func_0022D8D8 },
    /* 0x17 */ { func_0022D8E0, func_0022D980, func_0022DB30, func_0022DCE0 },
    /* 0x18 */ { func_0022CE78, func_0022D200, func_0022D550, func_0022D8D8 },
    /* 0x19 */ { func_0022CE78, func_0022D200, func_0022D550, func_0022D8D8 },
    /* 0x1A */ { func_0022CE78, func_0022D200, func_0022D550, func_0022D8D8 },
    /* 0x1B */ { func_0022DCE8, func_0022DD18, func_0022DE68, func_0022DF10 },
    /* 0x1C */ { func_0022DF18, func_0022E308, func_0022E5F8, func_0022E6C0 },
    /* 0x1D */ { func_0022DF18, func_0022E308, func_0022E5F8, func_0022E6C0 },
    /* 0x1E */ { func_0022DF18, func_0022E308, func_0022E5F8, func_0022E6C0 },
    /* 0x1F */ { func_0022DF18, func_0022E308, func_0022E5F8, func_0022E6C0 },
    /* 0x20 */ { func_0022E6C8, func_0022E748, func_0022EA20, func_0022EBF0 },
    /* 0x21 */ { func_0022EBF8, func_0022EC48, func_0022EDB0, func_0022F0C8 },
    /* 0x22 */ { func_0022F0D0, func_0022F280, func_0022F320, func_0022F420 },
    /* 0x23 */ { func_0022F0D0, func_0022F280, func_0022F320, func_0022F420 },
    /* 0x24 */ { func_0022F0D0, func_0022F280, func_0022F320, func_0022F420 },
    /* 0x25 */ { func_0022F0D0, func_0022F280, func_0022F320, func_0022F420 },
    /* 0x26 */ { func_0022F428, func_0022F4F8, func_0022F5A8, func_0022F690 },
    /* 0x27 */ { func_0022F6B0, func_0022F850, func_0022F900, func_0022F9F0 },
    /* 0x28 */ { func_0022F6B0, func_0022F850, func_0022F900, func_0022F9F0 },
    /* 0x29 */ { func_0022F6B0, func_0022F850, func_0022F900, func_0022F9F0 },
    /* 0x2A */ { func_0022F6B0, func_0022F850, func_0022F900, func_0022F9F0 },
    /* 0x2B */ { func_0022F6B0, func_0022F850, func_0022F900, func_0022F9F0 },
    /* 0x2C */ { func_0022F6B0, func_0022F850, func_0022F900, func_0022F9F0 },
    /* 0x2D */ { func_00223A90, func_00223AA8, func_00223F00, func_00224000 },
    /* 0x2E */ { func_00238718, func_00238908, func_00238DB0, func_00238E18 },
    /* 0x2F */ { func_00238718, func_00238908, func_00238DB0, func_00238E18 },
    /* 0x30 */ { func_00238718, func_00238908, func_00238DB0, func_00238E18 },
    /* 0x31 */ { func_00238718, func_00238908, func_00238DB0, func_00238E18 },
    /* 0x32 */ { func_00238E80, func_00239088, func_00239698, func_002396E8 },
    /* 0x33 */ { func_00239750, func_00239B48, func_0023A248, func_0023A250 },
    /* 0x34 */ { func_0023A258, func_0023A490, func_0023A9A0, func_0023A9F8 },
    /* 0x35 */ { func_0023A258, func_0023A490, func_0023A9A0, func_0023A9F8 },
    /* 0x36 */ { func_0023A258, func_0023A490, func_0023A9A0, func_0023A9F8 },
    /* 0x37 */ { func_0023A258, func_0023A490, func_0023A9A0, func_0023A9F8 },
    /* 0x38 */ { func_0023A258, func_0023A490, func_0023A9A0, func_0023A9F8 },
    /* 0x39 */ { func_0023A258, func_0023A490, func_0023A9A0, func_0023A9F8 },
    /* 0x3A */ { func_00224008, func_00224130, func_002247D8, func_002248D8 },
    /* 0x3B */ { func_00224008, func_00224130, func_002247D8, func_002248D8 },
    /* 0x3C */ { func_00224008, func_00224130, func_002247D8, func_002248D8 },
    /* 0x3D */ { func_00224008, func_00224130, func_002247D8, func_002248D8 },
    /* 0x3E */ { func_00224008, func_00224130, func_002247D8, func_002248D8 },
    /* 0x3F */ { func_00224008, func_00224130, func_002247D8, func_002248D8 },
    /* 0x40 */ { func_00224008, func_00224130, func_002247D8, func_002248D8 },
    /* 0x41 */ { func_002248E0, func_00224950, func_00224A28, func_00224AA8 },
    /* 0x42 */ { func_00224AC8, func_00224B30, func_00224D20, func_00224DB0 },
    /* 0x43 */ { func_00225290, func_002252A8, func_00225508, func_002255B8 },
    /* 0x44 */ { func_002255C0, func_002255F0, func_002256B8, func_00225750 },
    /* 0x45 */ { func_00225758, func_002257A0, func_00225A50, func_00225AB0 },
    /* 0x46 */ { func_00225AB8, func_00225B00, func_00225BE0, func_00225C70 },
    /* 0x47 */ { func_00225C78, func_00225CA8, func_00225DB0, func_00225E08 },
    /* 0x48 */ { func_00225E10, func_00225E50, func_00225F00, func_00225FF0 },
    /* 0x49 */ { func_00218948, func_00218A38, func_00218C18, func_002190D8 },
    /* 0x4A */ { func_00219128, func_00219220, func_00219558, func_002198A8 },
    /* 0x4B */ { func_00219128, func_00219220, func_00219558, func_002198A8 },
    /* 0x4C */ { func_00219128, func_00219220, func_00219558, func_002198A8 },
    /* 0x4D */ { func_00219128, func_00219220, func_00219558, func_002198A8 },
    /* 0x4E */ { func_00219128, func_00219220, func_00219558, func_002198A8 },
    /* 0x4F */ { func_00219128, func_00219220, func_00219558, func_002198A8 },
    /* 0x50 */ { func_00219908, func_00219B38, func_00219D68, func_00219F18 },
    /* 0x51 */ { func_00219908, func_00219B38, func_00219D68, func_00219F18 },
    /* 0x52 */ { func_00219908, func_00219B38, func_00219D68, func_00219F18 },
    /* 0x53 */ { func_00219908, func_00219B38, func_00219D68, func_00219F18 },
    /* 0x54 */ { func_00219908, func_00219B38, func_00219D68, func_00219F18 },
    /* 0x55 */ { func_00219908, func_00219B38, func_00219D68, func_00219F18 },
    /* 0x56 */ { func_00219F58, func_00219FC8, func_0021A2A8, func_0021A3E0 },
    /* 0x57 */ { func_0021A3E8, func_0021A450, func_0021A730, func_0021A880 },
    /* 0x58 */ { func_0021A3E8, func_0021A450, func_0021A730, func_0021A880 },
    /* 0x59 */ { func_0021A888, func_0021A958, func_0021AAE0, func_0021AC60 },
    /* 0x5A */ { func_0021AC68, func_0021ACA8, func_0021ADD8, func_0021AE30 },
    /* 0x5B */ { func_0021AE38, func_0021AEE0, func_0021B048, func_0021B3C0 },
    /* 0x5C */ { func_0021AE38, func_0021AEE0, func_0021B048, func_0021B3C0 },
    /* 0x5D */ { func_0021AE38, func_0021AEE0, func_0021B048, func_0021B3C0 },
    /* 0x5E */ { func_0021B608, func_0021B6A0, func_0021BAA0, func_0021BC98 },
    /* 0x5F */ { func_0021B608, func_0021B6A0, func_0021BAA0, func_0021BC98 },
    /* 0x60 */ { func_0021B608, func_0021B6A0, func_0021BAA0, func_0021BC98 },
    /* 0x61 */ { func_0021B608, func_0021B6A0, func_0021BAA0, func_0021BC98 },
    /* 0x62 */ { func_0021B608, func_0021B6A0, func_0021BAA0, func_0021BC98 },
    /* 0x63 */ { func_0021BCD8, func_0021BD30, func_0021C100, func_0021C2A0 },
    /* 0x64 */ { func_0021C2A8, func_0021C2E8, func_0021C3C0, func_0021C4A0 },
    /* 0x65 */ { func_0021C4A8, func_0021C5F8, func_0021C938, func_0021CAE8 },
    /* 0x66 */ { func_0021CAF0, func_0021CB08, func_0021CC08, func_0021CD18 },
    /* 0x67 */ { func_0021CAF0, func_0021CB08, func_0021CC08, func_0021CD18 },
    /* 0x68 */ { func_0021CAF0, func_0021CB08, func_0021CC08, func_0021CD18 },
    /* 0x69 */ { func_0021CD20, func_0021CD58, func_0021CE10, func_0021CE70 },
    /* 0x6A */ { func_0021CE78, func_0021CEE8, func_0021D1C0, func_0021D338 },
    /* 0x6B */ { func_0021EF80, func_0021F098, func_0021F490, func_0021F590 },
    /* 0x6C */ { func_0021D340, func_0021D3A8, func_0021D688, func_0021D808 },
    /* 0x6D */ { func_0021D810, func_0021D850, func_0021D960, func_0021DA48 },
    /* 0x6E */ { func_0021DA50, func_0021DA88, func_0021DEB0, func_0021DFC0 },
    /* 0x6F */ { func_0021DFC8, func_0021E0D0, func_0021E428, func_0021E5E8 },
    /* 0x70 */ { func_0021E608, func_0021E718, func_0021EBE8, func_0021ED80 },
    /* 0x71 */ { func_0021EDC0, func_0021EDF0, func_0021EEB8, func_0021EF78 },
    /* 0x72 */ { func_0021EF80, func_0021F098, func_0021F490, func_0021F590 },
    /* 0x73 */ { func_00237138, func_002371B8, func_002373E8, func_002374D8 },
    /* 0x74 */ { func_0021F598, func_0021F618, func_0021F8F0, func_0021F9E0 },
    /* 0x75 */ { func_0021F598, func_0021F618, func_0021F8F0, func_0021F9E0 },
    /* 0x76 */ { func_0021AE38, func_0021AEE0, func_0021B048, func_0021B3C0 },
    /* 0x77 */ { func_0021AE38, func_0021AEE0, func_0021B048, func_0021B3C0 },
    /* 0x78 */ { func_0021B3C8, func_0021B408, func_0021B520, func_0021B600 },
    /* 0x79 */ { func_0021EF80, func_0021F098, func_0021F490, func_0021F590 },
    /* 0x7A */ { func_0021EF80, func_0021F098, func_0021F490, func_0021F590 },
    /* 0x7B */ { func_0021AE38, func_0021AEE0, func_0021B048, func_0021B3C0 },
    /* 0x7C */ { func_0021AE38, func_0021AEE0, func_0021B048, func_0021B3C0 },
    /* 0x7D */ { func_0021AE38, func_0021AEE0, func_0021B048, func_0021B3C0 },
    /* 0x7E */ { func_00237138, func_002371B8, func_002373E8, func_002374D8 },
    /* 0x7F */ { func_002374E0, func_00237870, func_002379B8, func_00237A28 },
    /* 0x80 */ { func_00237A48, func_00237B90, func_00237D40, func_00237DD0 },
    /* 0x81 */ { func_002202D0, func_00220390, func_002205D0, func_00220668 },
    /* 0x82 */ { func_00237138, func_002371B8, func_002373E8, func_002374D8 },
    /* 0x83 */ { func_002374E0, func_00237870, func_002379B8, func_00237A28 },
    /* 0x84 */ { func_00237A48, func_00237B90, func_00237D40, func_00237DD0 },
    /* 0x85 */ { func_00237E20, func_00237EC0, func_00238198, func_002381F8 },
    /* 0x86 */ { func_00238200, func_00238310, func_00238538, func_002386F8 },
    /* 0x87 */ { func_00225FF8, func_002260A0, func_002262F0, func_00226480 },
    /* 0x88 */ { func_00226488, func_00226510, func_002267D8, func_00226830 },
    /* 0x89 */ { func_00226838, func_00226898, func_002269D0, func_00226A20 },
    /* 0x8A */ { func_00226A28, func_00226AA0, func_00226CD0, func_00226D20 },
    /* 0x8B */ { func_00226D28, func_00226E40, func_002272B8, func_00227310 },
    /* 0x8C */ { func_00227318, func_00227460, func_00227A18, func_00227A70 },
    /* 0x8D */ { func_00227A78, func_00227A90, func_00227D38, func_00227D98 },
    /* 0x8E */ { func_0021FEB8, func_00220040, func_00220200, func_00220298 },
    /* 0x8F */ { func_0021FEB8, func_00220040, func_00220200, func_00220298 },
    /* 0x90 */ { func_0021FEB8, func_00220040, func_00220200, func_00220298 },
    /* 0x91 */ { func_0021FEB8, func_00220040, func_00220200, func_00220298 },
    /* 0x92 */ { func_0021FEB8, func_00220040, func_00220200, func_00220298 },
    /* 0x93 */ { func_0021FEB8, func_00220040, func_00220200, func_00220298 },
    /* 0x94 */ { func_0021FEB8, func_00220040, func_00220200, func_00220298 },
    /* 0x95 */ { func_00220B80, func_00220BF0, func_00220D30, func_00221070 },
    /* 0x96 */ { func_00221078, func_002210F0, func_00221300, func_00221460 },
    /* 0x97 */ { func_00220678, func_002207E0, func_00220978, func_00220B78 },
    /* 0x98 */ { func_00220678, func_002207E0, func_00220978, func_00220B78 },
    /* 0x99 */ { func_00221468, func_00221520, func_00221A40, func_00221EE8 },
    /* 0x9A */ { func_00221F10, func_00221FE0, func_00222308, func_00222578 },
    /* 0x9B */ { func_00222CE0, func_00222DF8, func_00222E90, func_00222EF0 },
    /* 0x9C */ { func_002202D0, func_00220390, func_002205D0, func_00220668 },
    /* 0x9D */ { func_002202D0, func_00220390, func_002205D0, func_00220668 },
    /* 0x9E */ { func_0021FEB8, func_00220040, func_00220200, func_00220298 },
    /* 0x9F */ { func_00222EF8, func_00222F10, func_00222FE8, func_00223038 },
    /* 0xA0 */ { func_002237F0, func_00223808, func_002238A0, func_00223930 },
    /* 0xA1 */ { func_00223938, func_00223950, func_00223A28, func_00223A88 },
    /* 0xA2 */ { func_0021FEB8, func_00220040, func_00220200, func_00220298 },
    /* 0xA3 */ { func_0021FEB8, func_00220040, func_00220200, func_00220298 },
    /* 0xA4 */ { func_00220678, func_002207E0, func_00220978, func_00220B78 },
    /* 0xA5 */ { func_00222598, func_00222778, func_00222850, func_002229E8 },
    /* 0xA6 */ { func_00222598, func_00222778, func_00222850, func_002229E8 },
    /* 0xA7 */ { func_00222598, func_00222778, func_00222850, func_002229E8 },
    /* 0xA8 */ { func_00222598, func_00222778, func_00222850, func_002229E8 },
    /* 0xA9 */ { func_002229F0, func_00222A78, func_00222C08, func_00222CD8 },
    /* 0xAA */ { func_00223040, func_00223078, func_002231A0, func_002231F0 },
    /* 0xAB */ { func_002231F8, func_00223288, func_00223478, func_002237E8 },
    /* 0xAC */ { func_00231300, func_002314F8, func_00231B58, func_00231C90 },
    /* 0xAD */ { func_00231300, func_002314F8, func_00231B58, func_00231C90 },
    /* 0xAE */ { func_00231300, func_002314F8, func_00231B58, func_00231C90 },
    /* 0xAF */ { func_00231D48, func_00231F40, func_00232638, func_00232770 },
    /* 0xB0 */ { func_00231D48, func_00231F40, func_00232638, func_00232770 },
    /* 0xB1 */ { func_00231D48, func_00231F40, func_00232638, func_00232770 },
    /* 0xB2 */ { func_002327E8, func_002329E0, func_00232ED0, func_00232F90 },
    /* 0xB3 */ { func_002327E8, func_002329E0, func_00232ED0, func_00232F90 },
    /* 0xB4 */ { func_002327E8, func_002329E0, func_00232ED0, func_00232F90 },
    /* 0xB5 */ { func_00233008, func_00233200, func_002338B8, func_002339F0 },
    /* 0xB6 */ { func_00233008, func_00233200, func_002338B8, func_002339F0 },
    /* 0xB7 */ { func_00233008, func_00233200, func_002338B8, func_002339F0 },
    /* 0xB8 */ { func_002344F0, func_00234720, func_00234D78, func_00234E90 },
    /* 0xB9 */ { func_002344F0, func_00234720, func_00234D78, func_00234E90 },
    /* 0xBA */ { func_002344F0, func_00234720, func_00234D78, func_00234E90 },
    /* 0xBB */ { func_00234F50, func_002350E0, func_00235438, func_00235530 },
    /* 0xBC */ { func_00234F50, func_002350E0, func_00235438, func_00235530 },
    /* 0xBD */ { func_00234F50, func_002350E0, func_00235438, func_00235530 },
    /* 0xBE */ { func_002344F0, func_00234720, func_00234D78, func_00234E90 },
    /* 0xBF */ { func_002344F0, func_00234720, func_00234D78, func_00234E90 },
    /* 0xC0 */ { func_002344F0, func_00234720, func_00234D78, func_00234E90 },
    /* 0xC1 */ { func_00235568, func_00235990, func_00235F38, func_00236310 },
    /* 0xC2 */ { func_00235568, func_00235990, func_00235F38, func_00236310 },
    /* 0xC3 */ { func_00235568, func_00235990, func_00235F38, func_00236310 },
    /* 0xC4 */ { func_00235568, func_00235990, func_00235F38, func_00236310 },
    /* 0xC5 */ { func_00235568, func_00235990, func_00235F38, func_00236310 },
    /* 0xC6 */ { func_00235568, func_00235990, func_00235F38, func_00236310 },
    /* 0xC7 */ { func_00236438, func_002364B8, func_002365E0, func_002366E8 },
    /* 0xC8 */ { func_00236438, func_002364B8, func_002365E0, func_002366E8 },
    /* 0xC9 */ { func_00236438, func_002364B8, func_002365E0, func_002366E8 },
    /* 0xCA */ { func_002366F0, func_00236900, func_00236E10, func_00236E70 },
    /* 0xCB */ { func_002366F0, func_00236900, func_00236E10, func_00236E70 },
    /* 0xCC */ { func_002366F0, func_00236900, func_00236E10, func_00236E70 },
    /* 0xCD */ { func_00233A90, func_00233D20, func_00233EF8, func_00233F70 },
    /* 0xCE */ { func_00233A90, func_00233D20, func_00233EF8, func_00233F70 },
    /* 0xCF */ { func_00233A90, func_00233D20, func_00233EF8, func_00233F70 },
    /* 0xD0 */ { func_00233FE8, func_002340F0, func_002342B8, func_002344E8 },
    /* 0xD1 */ { func_00233FE8, func_002340F0, func_002342B8, func_002344E8 },
    /* 0xD2 */ { func_00233FE8, func_002340F0, func_002342B8, func_002344E8 },
    /* 0xD3 */ { func_00233FE8, func_002340F0, func_002342B8, func_002344E8 },
    /* 0xD4 */ { func_00233FE8, func_002340F0, func_002342B8, func_002344E8 },
    /* 0xD5 */ { func_00233FE8, func_002340F0, func_002342B8, func_002344E8 },
    /* 0xD6 */ { func_00236EE8, func_00236F68, func_00237030, func_00237080 },
    /* 0xD7 */ { func_00236EE8, func_00236F68, func_00237030, func_00237080 },
    /* 0xD8 */ { func_00236EE8, func_00236F68, func_00237030, func_00237080 },
    /* 0xD9 */ { func_0022FA10, func_0022FA88, func_0022FEA0, func_0022FF10 },
    /* 0xDA */ { func_0023B1B8, func_0023B330, func_0023B5C0, func_0023B648 },
    /* 0xDB */ { func_0023B1B8, func_0023B330, func_0023B5C0, func_0023B648 },
    /* 0xDC */ { func_0023B6D0, func_0023B7E8, func_0023BBD8, func_0023BC28 },
    /* 0xDD */ { func_0023B6D0, func_0023B7E8, func_0023BBD8, func_0023BC28 },
    /* 0xDE */ { func_0023BC30, func_0023BC60, func_0023BCF8, func_0023BD28 },
    /* 0xDF */ { func_0023BC30, func_0023BC60, func_0023BCF8, func_0023BD28 },
    /* 0xE0 */ { func_0022FF18, func_0022FFC8, func_002303F0, func_00230488 },
    /* 0xE1 */ { func_0022FF18, func_0022FFC8, func_002303F0, func_00230488 },
    /* 0xE2 */ { func_0022FF18, func_0022FFC8, func_002303F0, func_00230488 },
    /* 0xE3 */ { func_002304A8, func_002304C0, func_002305F0, func_002306F0 },
    /* 0xE4 */ { func_002306F8, func_00230768, func_00230AC0, func_00230BA8 },
};

void Fighter_ClearBonus6(Fighter *fighter);
void Fighter_ClearBonus8(Fighter *fighter);
void Fighter_UpdateBonus(Fighter *fighter);
s32 Fighter_GetOldMotion(Fighter *fighter);
void Fighter_StartMotion(Fighter *fighter, s32 motion);
void func_001F9C10(Fighter *fighter, s32 motion);
void func_001F9C90(Fighter *fighter);
f32 func_001FA370(Fighter *fighter);
void func_001FA380(Fighter *fighter, f32 speed);
void FighterView_EndFlight(Fighter *fighter);
s32 func_00203118(Fighter *fighter);
void func_002031E0(Fighter *fighter);
void func_00203280(Fighter *fighter);
s32 func_00203310(Fighter *fighter, s32 value, s32 bits); /* gives the damage */
void func_002037C8(Fighter *fighter, s32 value);
void func_00203810(Fighter *fighter, s32 value); /* gives ki */
s32 Fighter_HasKi(Fighter *fighter, s32 value); /* it has that much ki */
s32 Fighter_TakeKi(Fighter *fighter, s32 value, s32 arg2); /* takes ki away */
void func_00203968(Fighter *fighter, s32 value);
void func_00203A48(Fighter *fighter, s32 value);
void func_00203A90(Fighter *fighter, s32 value);
s32 func_00203C08(Fighter *fighter); /* no ki left */
s32 func_00203C30(Fighter *fighter);
void FighterFx_SetBits(Fighter *fighter, u64 bits);
s32 FighterPad_IsPressed(Fighter *fighter, s32 button);
s32 FighterPad_IsHeld(Fighter *fighter, s32 button);
s32 func_0020A700(s32 side);
s32 func_0020AB00(s32 side);
f32 Angle_Wrap(f32 angle); /* brings it between -pi and pi */
s32 func_00211328(Fighter *fighter, s32 word, s32 bit); /* set in the last picture */
s32 Fighter_IsDown(Fighter *fighter); /* no health left */
void func_00212A70(Fighter *fighter, f32 time);
void func_00217128(Fighter *fighter);
void func_002174F0(s32 value, s32 *state, s32 *subState); /* takes the two halves */
s32 func_00218128(Fighter *fighter, s32 arg1);
void func_0021FAA8(Fighter *fighter);
void func_0021FAF8(Fighter *fighter);
s32 Fighter_GetForcedState(Fighter *fighter); /* the state it is forced into, or NO_STATE */
void Fighter_OnStateBegin(Fighter *fighter, s32 state);
void func_0023B0C8(Fighter *fighter);
s32 func_0023F430(Fighter *fighter);
s32 func_0023F440(Fighter *fighter);
s32 func_0023F990(Fighter *fighter); /* values of the character */
s32 func_0023F9A0(Fighter *fighter);
s32 CharaInfo_GetKiRefill(Fighter *fighter);
s32 func_0023FAB8(Fighter *fighter);
s32 func_0023FB90(Fighter *fighter);
s32 func_0023FC18(Fighter *fighter);
f32 func_0023FCD8(Fighter *fighter);
void CharaMotion_StartBlend(Chara *chara, f32 time);
void CharaMotion_UpdateMarks(Chara *chara);

/* Takes over the turn of a motion that has ended. */
void Fighter_TakeMotionTurn(Fighter *fighter) {
    if (Fighter_IsBit(fighter, 2, 0x100)) {
        f32 turn = PLACE(fighter)->turn;
        f32 yaw = Angle_Wrap(turn + PLACE(fighter)->angle[1]);

        PLACE(fighter)->angle[1] = yaw;
        PLACE(fighter)->yaw = yaw;
        PLACE(fighter)->pitch *= cosf(turn);
        Fighter_SetBit(fighter, 2, 0x100, 0);
    }
}

/* What a fighter may do, by its state. */
void func_00213738(Fighter *fighter) {
    switch (Fighter_GetState(fighter)) {
    case 0x9:
    case 0xA:
    case 0x46:
    case 0x65:
    case 0x89:
    case 0x8A:
        break;
    case 0xD:
    case 0xE:
    case 0x45:
    case 0x63:
    case 0x8B:
    case 0x8C:
        Fighter_SetBit(fighter, 1, 2, 1);
        break;
    default:
        Fighter_SetBit(fighter, 1, 2, 0);
        break;
    }
    switch (Fighter_GetState(fighter)) {
    case 0x9:
    case 0xA:
    case 0x46:
    case 0x65:
    case 0x89:
    case 0x8A:
        Fighter_SetBit(fighter, 1, 4, 1);
        break;
    case 0xD:
    case 0xE:
    case 0x45:
    case 0x63:
    case 0x8B:
    case 0x8C:
        if (Fighter_IsBit(fighter, 0, 2)) {
            Fighter_SetBit(fighter, 1, 4, 0);
        }
        break;
    default:
        Fighter_SetBit(fighter, 1, 4, 0);
        break;
    }
    switch (Fighter_GetState(fighter)) {
    case 0xA:
    case 0x46:
    case 0x65:
    case 0x89:
    case 0x8A:
        break;
    case 0xD:
    case 0xE:
    case 0x45:
    case 0x63:
    case 0x8B:
    case 0x8C:
        Fighter_SetBit(fighter, 1, 8, 1);
        break;
    default:
        Fighter_SetBit(fighter, 1, 8, 0);
        break;
    }
    switch (Fighter_GetState(fighter)) {
    case 0xA:
    case 0xD:
    case 0xE:
    case 0x45:
    case 0x63:
    case 0x8B:
    case 0x8C:
        break;
    case 0x46:
    case 0x65:
    case 0x89:
    case 0x8A:
        Fighter_SetBit(fighter, 5, 0x10, 1);
        break;
    default:
        Fighter_SetBit(fighter, 5, 0x10, 0);
        break;
    }
    if (!(Motion_GetFlags(Fighter_GetMotion(fighter)) & 0x100010)) {
        Fighter_SetBit(fighter, 1, 0x40000, 0);
        Fighter_SetBit(fighter, 1, 0x80000, 0);
    }
}

/* Moves the fighter up and down in the air, and makes it tremble. */
void Fighter_UpdateHover(Fighter *fighter) {
    PLACE(fighter)->shake[0] = 0.0f;
    PLACE(fighter)->shake[1] = 0.0f;
    PLACE(fighter)->shake[2] = 0.0f;
    if (gBattle->flags & BATTLE_FLAGS_NO_TIME) {
        return;
    }
    if (Fighter_IsBit(fighter, 0, 2) && Fighter_IsBit(fighter, 1, 0x400)) {
        PLACE(fighter)->hover = Angle_Wrap(PLACE(fighter)->hover + HOVER_STEP);
    } else {
        if (PLACE(fighter)->hover > HALF_PI) {
            PLACE(fighter)->hover = PI - PLACE(fighter)->hover;
        }
        if (PLACE(fighter)->hover < -HALF_PI) {
            PLACE(fighter)->hover = -PI - PLACE(fighter)->hover;
        }
        if (PLACE(fighter)->hover > 0.0f) {
            PLACE(fighter)->hover -= HOVER_STEP;
            if (PLACE(fighter)->hover < 0.0f) {
                PLACE(fighter)->hover = 0.0f;
            }
        }
        if (PLACE(fighter)->hover < 0.0f) {
            PLACE(fighter)->hover += HOVER_STEP;
            if (PLACE(fighter)->hover > 0.0f) {
                PLACE(fighter)->hover = 0.0f;
            }
        }
    }
    PLACE(fighter)->shake[1] = sinf(PLACE(fighter)->hover);
    if (fighter->unkB7C > 0) {
        f32 size = ((fighter->unkB7C & 1) - 0.5f) * 0.5f;

        PLACE(fighter)->shake[0] = -cosf(PLACE(fighter)->yaw) * size;
        PLACE(fighter)->shake[2] = sinf(PLACE(fighter)->yaw) * size;
    }
}

/* Counts its times down. */
void Fighter_CountTimes(Fighter *fighter) {
    s32 i;

    if (gBattle->flags & BATTLE_FLAGS_NO_TIME) {
        return;
    }
    if (Fighter_IsBit(fighter, 0, 0x100000)) {
        return;
    }
    if (!Fighter_IsBit(fighter, 5, 1)) {
        STATE(fighter)->unk998 = 0;
        if (!(Motion_GetFlags(Fighter_GetMotion(fighter)) & 2)) {
            Fighter_SetBit(fighter, 5, 0x200, 0);
        }
    }
    if (!Fighter_IsBit(fighter, 5, 0x40)) {
        STATE(fighter)->unk9A0 = 0;
        STATE(fighter)->unk9A8 = 0;
    }
    if (!Fighter_IsBit(fighter, 6, 4)) {
        STATE(fighter)->unkBC0 = 0;
        STATE(fighter)->unkBC4 = 0;
        if (STATE(fighter)->unkBC8 > 0) {
            STATE(fighter)->unkBC8--;
        }
        if (func_00211328(fighter, 6, 4)) {
            for (i = 0; i < 40; i++) {
                STATE(fighter)->unkB98[i] = 0;
            }
        }
    }
    if (fighter->unkB74 > 0) {
        if (!Fighter_IsBit(fighter, 13, 8)) {
            fighter->unkB74--;
            func_00212A70(fighter, 0.1f);
            Fighter_SetBit(fighter, 15, 1, 1);
            if (FighterPad_IsPressed(fighter, 24)) {
                fighter->unkB74 -= 2;
                if (fighter->unkB74 < 0) {
                    fighter->unkB74 = 0;
                }
            }
        }
        if (Fighter_IsDown(fighter)) {
            fighter->unkB74 = 0;
        }
    }
    if (fighter->unkB8C > 0) {
        fighter->unkB8C--;
        Fighter_SetBit(fighter, 9, 0x20000000, 1);
        Fighter_SetBit(fighter, 6, 8, 1);
    }
    if (fighter->unkB90 > 0) {
        fighter->unkB90--;
    }
    if (fighter->unkB7C > 0) {
        fighter->unkB7C--;
        if (Fighter_IsDown(fighter)) {
            fighter->unkB7C = 0;
        }
    }
    if (fighter->unkB78 > 0) {
        fighter->unkB78--;
    }
    if (STATE(fighter)->unkA14 > 0) {
        STATE(fighter)->unkA14--;
    } else {
        STATE(fighter)->unkA10 = 0;
    }
    if (STATE(fighter)->unkA34 > 0) {
        STATE(fighter)->unkA34--;
        if (func_00203C58(fighter, 0x2000000000)) {
            if (STATE(fighter)->unkA34 > 0) {
                STATE(fighter)->unkA34--;
            }
        }
    }
    if (STATE(fighter)->unkB84 > 0) {
        STATE(fighter)->unkB84--;
    }
    if (!Fighter_IsBit(fighter, 1, 0x800000) && !Fighter_IsBit(fighter, 0, 0x120) && Fighter_IsBit(fighter, 0, 2)) {
        PLACE(fighter)->airTime++;
    } else {
        PLACE(fighter)->airTime = 0;
    }
    if (Fighter_GetState(fighter) != 0xE4) {
        STATE(fighter)->unkA40--;
        if (STATE(fighter)->unkA40 < 0) {
            STATE(fighter)->unkA40 = 0;
            STATE(fighter)->unkA3C = 0;
        }
    }
    if ((Motion_GetFlags(Fighter_GetMotion(fighter)) & MOTION_100000) && Fighter_GetGauge(fighter)->unk29) {
        if (!(Motion_GetFlags(Fighter_GetOldMotion(fighter)) & MOTION_100000)) {
            STATE(fighter)->unkB94 = 4;
        }
    } else {
        STATE(fighter)->unkB94 = 0;
    }
    STATE(fighter)->frame++;
    if (STATE(fighter)->unk1528 > 0) {
        STATE(fighter)->unk1528--;
    }
}

/* What the items on the ground give (guess). */
void func_00214128(Fighter *fighter) {
    if (CHARA(fighter)->asked & 0x400) {
        CHARA(fighter)->asked &= ~ASKED_ALL;
        FighterFx_SetBits(fighter, ITEM_BIT);
        func_002037C8(fighter, 10000);
    }
    if (CHARA(fighter)->asked & 0x800) {
        CHARA(fighter)->asked &= ~ASKED_ALL;
        FighterFx_SetBits(fighter, ITEM_BIT);
        Fighter_SetBit(fighter, 0, 0x800, 1);
        func_00203A48(fighter, 30000);
        func_00203810(fighter, Fighter_GetGauge(fighter)->kiMax);
    }
    if (CHARA(fighter)->asked & 0x1000) {
        CHARA(fighter)->asked &= ~ASKED_ALL;
        FighterFx_SetBits(fighter, ITEM_BIT);
        Fighter_SetBit(fighter, 13, 0x20, 1);
        func_00203810(fighter, Fighter_GetGauge(fighter)->kiMax);
    }
    if (CHARA(fighter)->asked & 0x2000) {
        CHARA(fighter)->asked &= ~ASKED_ALL;
        FighterFx_SetBits(fighter, ITEM_BIT);
        func_00203968(fighter, Fighter_GetGauge(fighter)->unk18);
    }
    if (CHARA(fighter)->asked & 0x200) {
        CHARA(fighter)->asked &= ~ASKED_ALL;
        FighterFx_SetBits(fighter, ITEM_BIT);
    }
}

/* Health and ki that come and go by themselves. */
void Fighter_UpdateGauges(Fighter *fighter) {
    s32 value;
    s32 min;
    s32 i;

    if (gBattle->flags & BATTLE_FLAGS_NO_TIME) {
        return;
    }
    if (Fighter_IsBit(fighter, 0, 0x100000)) {
        return;
    }
    if (!Fighter_IsBit(fighter, 13, 1)) {
        value = func_0023FC18(fighter);
        if (Fighter_IsBit(fighter, 13, 4)) {
            value *= 3;
        } else if (Fighter_IsBit(fighter, 13, 2)) {
            value *= 2;
        } else if (func_00203C58(fighter, 0x2000)) {
            s32 part = 3;

            value = value * 2 / part;
        }
        func_00203A90(fighter, value);
        if (func_00203C30(fighter)) {
            Fighter_SetBit(fighter, 0, 0x800, 0);
            Fighter_ClearBonus6(fighter);
        }
    }
    if (Fighter_IsBit(fighter, 8, 1) && !Fighter_IsBit(fighter, 8, 2) && !func_0020A700(fighter->side)) {
        Fighter_TakeKi(fighter, fighter->unkAC4[4], 0);
        if (func_00203C08(fighter)) {
            Fighter_SetBit(fighter, 8, 1, 0);
            CHARA(fighter)->asked &= 0xFF00FFFF;
            CHARA(fighter)->asked |= 0x10000;
            Fighter_ClearBonus8(fighter);
        }
    }
    if (Fighter_IsBit(fighter, 7, 0x20000) && !func_0020A700(fighter->side)) {
        Fighter_SetBit(fighter, 7, 0x20000, 0);
    }
    if (!Fighter_IsDown(fighter)) {
        if (!Fighter_IsBit(fighter, 13, 8)) {
            if (Fighter_IsBit(fighter, 0, 0x4000)) {
                func_00203810(fighter, func_0023FAB8(fighter));
                Fighter_SetBit(fighter, 15, 1, 1);
                if (FighterPad_IsPressed(fighter, 24)) {
                    func_00203810(fighter, 1000);
                }
                if (Fighter_HasKi(fighter, func_0023F9A0(fighter))) {
                    Fighter_SetBit(fighter, 0, 0x4000, 0);
                }
            } else if (!Fighter_IsBit(fighter, 8, 1)) {
                if (!Fighter_HasKi(fighter, func_0023F990(fighter)) && fighter->unkAC4[11] <= 0) {
                    value = CharaInfo_GetKiRefill(fighter);
                    if (Fighter_IsBit(fighter, 0, 0x1000)) {
                        value /= 2;
                    }
                    func_00203810(fighter, value);
                }
            }
            if (gBattle->setup.mode == 5 && !Fighter_IsBit(fighter, 8, 1)) {
                func_00203810(fighter, 1000);
            }
            if (func_00203C58(fighter, 0x80000000000)) {
                STATE(fighter)->timer[1]++;
                if (STATE(fighter)->timer[1] >= SECOND) {
                    STATE(fighter)->timer[1] = 0;
                    func_00203810(fighter, 1000);
                }
            } else if (func_00203C58(fighter, 0x20)) {
                STATE(fighter)->timer[1]++;
                if (STATE(fighter)->timer[1] >= SECOND) {
                    STATE(fighter)->timer[1] = 0;
                    func_00203810(fighter, 500);
                }
            }
        }
        if (!Fighter_IsBit(fighter, 13, 0x10)) {
            func_00203968(fighter, func_0023FB90(fighter));
            if (gBattle->setup.mode == 5) {
                func_00203968(fighter, 3333);
            }
        }
        if ((gFighterSys->flags & FIGHTERS_FLAG_10) && !(func_0023F430(fighter) & 0x80)) {
            value = Fighter_GetGauge(fighter)->ki - func_0023F990(fighter);
            if (value > 1000) {
                value = 1000;
            }
            if (value > 0 && Fighter_GetGauge(fighter)->unk1C == 0) {
                STATE(fighter)->timer[2]++;
                if (STATE(fighter)->timer[2] >= SECOND) {
                    STATE(fighter)->timer[2] = 0;
                    Fighter_TakeKi(fighter, value, 0);
                }
            }
        }
    }
    if (Fighter_IsBit(fighter, 9, 0x200000)) {
        return;
    }
    Fighter_UpdateBonus(fighter);
    func_0023B0C8(fighter);
    fighter->unk9B4 -= 200;
    min = func_00218128(fighter, 0) ? 50000 : 0;
    if (fighter->unkAC4[8] > 0 && min < fighter->unkAC4[8]) {
        min = fighter->unkAC4[8];
    }
    if (fighter->unk9B4 < min) {
        fighter->unk9B4 = min;
    }
    if (!(gBattle->setup.flags & 1)) {
        fighter->unk1188 += (s32)(100000.0f / (func_0023FCD8(fighter) * 30.0f));
        if (gBattle->setup.mode == 4 || gBattle->setup.mode == 5) {
            fighter->unk1188 += 1111;
        }
        if (fighter->unk1188 > KI_UNIT) {
            fighter->unk1188 = KI_UNIT;
        }
    }
    if ((gBattle->setup.mode == 4 || gBattle->setup.mode == 5) && !Fighter_IsBit(fighter, 6, 4)) {
        func_002037C8(fighter, 200);
    }
    if (!Fighter_IsDown(fighter)) {
        if (func_00203C58(fighter, 0x10)) {
            STATE(fighter)->timer[0]++;
            if (STATE(fighter)->timer[0] >= SECOND) {
                STATE(fighter)->timer[0] = 0;
                func_002037C8(fighter, 100);
            }
        } else if (func_00203C58(fighter, 8)) {
            STATE(fighter)->timer[0]++;
            if (STATE(fighter)->timer[0] >= SECOND * 3) {
                STATE(fighter)->timer[0] = 0;
                func_002037C8(fighter, 100);
            }
        }
    }
    STATE(fighter)->timer[3]++;
    if (STATE(fighter)->timer[3] >= SECOND * 3) {
        STATE(fighter)->timer[3] = 0;
    }
    STATE(fighter)->timer[4]++;
    if (STATE(fighter)->timer[4] >= SECOND) {
        STATE(fighter)->timer[4] = 0;
    }
    for (i = 0; i < fighter->memberNum; i++) {
        FighterMember *member;
        FighterGauge *gauge;

        if (i == fighter->unk1180) {
            continue;
        }
        member = Fighter_GetMember(fighter, i);
        gauge = &member->gauge;
        if (gauge->health <= 0) {
            continue;
        }
        if ((member->unk28 & 0x200000000) && STATE(fighter)->timer[3] == 0) {
            gauge->health += 100;
            if (gauge->health > gauge->healthMax) {
                gauge->health = gauge->healthMax;
            }
        }
        if ((member->unk28 & 0x400000000) && STATE(fighter)->timer[4] == 0) {
            gauge->unk24 += 1000;
            if (gauge->unk24 > KI_UNIT) {
                gauge->unk24 = KI_UNIT;
            }
        }
    }
}

/* One picture of a fighter: changes its state when needed and runs it. */
void Fighter_UpdateState(Fighter *fighter) {
    s32 next = NO_STATE;
    s32 state = Fighter_GetState(fighter);

    fighter->oldMotion = fighter->motion;
    next = Fighter_GetForcedState(fighter);
    if (next == NO_STATE) {
        if (gFighterStates[state].getNext != NULL) {
            next = gFighterStates[state].getNext(fighter);
        }
    }
    if (next != NO_STATE) {
        s32 subState = NO_STATE;

        if (gFighterStates[state].end != NULL) {
            gFighterStates[state].end(fighter, next);
        }
        func_002174F0(next, &next, &subState);
        Fighter_OnStateBegin(fighter, next);
        Fighter_TakeMotionTurn(fighter);
        FighterView_EndFlight(fighter);
        STATE(fighter)->unkC08 = NO_STATE;
        STATE(fighter)->state = next;
        STATE(fighter)->subState = subState;
        STATE(fighter)->oldState[STATE(fighter)->oldStateNum] = state;
        STATE(fighter)->oldStateNum++;
        if (STATE(fighter)->oldStateNum >= STATES_KEPT) {
            STATE(fighter)->oldStateNum = 0;
        }
        memset(STATE(fighter)->unk8C0, 0, 0x20);
        STATE(fighter)->unk9B0 = 0;
        STATE(fighter)->unkA1C = 0;
        STATE(fighter)->unk9C0 = 0;
        STATE(fighter)->unkA44 = 0;
        STATE(fighter)->unkA48 = 0.0f;
        STATE(fighter)->unkA4C = 0;
        Fighter_SetBit(fighter, 0, 0x80, 1);
        Fighter_SetBit(fighter, 5, 6, 0);
        Fighter_SetBit(fighter, 2, 0x70, 0);
        func_0021FAA8(fighter);
        if (gFighterStates[Fighter_GetState(fighter)].start != NULL) {
            gFighterStates[Fighter_GetState(fighter)].start(fighter);
        }
    } else {
        if (Fighter_IsBit(fighter, 2, 0x10)) {
            Fighter_TakeMotionTurn(fighter);
            if (fighter->nextMotion >= 0) {
                Fighter_StartMotion(fighter, fighter->nextMotion);
            }
        } else if (Fighter_IsBit(fighter, 2, 0x20)) {
            if (fighter->nextMotion >= 0) {
                func_001F9C10(fighter, fighter->nextMotion);
            }
        } else if (Fighter_IsBit(fighter, 2, 0x40)) {
            if (fighter->unk8EC >= 0) {
                func_001F9C90(fighter);
            }
        }
        Fighter_SetBit(fighter, 0, 0x80, 0);
    }
    if (Fighter_IsBit(fighter, 2, 8)) {
        CharaMotion_StartBlend(fighter->chara, fighter->unk8F0);
        Fighter_SetBit(fighter, 2, 8, 0);
        fighter->unk8F0 = 0.0f;
        CHARA(fighter)->motionTime -= CHARA(fighter)->motionStep;
        if (CHARA(fighter)->motionTime < 0.0f) {
            CHARA(fighter)->motionTime = 0.0f;
        }
    }
    STATE(fighter)->isKept = 0;
    Fighter_SetBit(fighter, 1, 0x1C000, 0);
    func_0021FAF8(fighter);
    if (gFighterStates[Fighter_GetState(fighter)].update != NULL) {
        gFighterStates[Fighter_GetState(fighter)].update(fighter);
    }
    STATE(fighter)->stateTime++;
    func_00217128(fighter);
    Fighter_UpdateHover(fighter);
    Fighter_CountTimes(fighter);
    if (Fighter_IsBit(fighter, 5, 0x20)) {
        sceVu0AddVector(PLACE(fighter)->pos, PLACE(fighter)->pos, fighter->unkBE0);
    }
    if (!Fighter_IsBit(fighter, 5, 2)) {
        Fighter_SetBit(fighter, 5, 8, 0);
    }
    Fighter_UpdateGauges(fighter);
    func_00214128(fighter);
    if (func_0020AB00(fighter->side)) {
        if (fighter->chara->contact.unk4[0] & 0x80) {
            func_00203310(fighter, 300, 0);
        }
        if (fighter->chara->contact.unk4[0] & 0x100) {
            func_00203310(fighter, 1000, 0);
        }
        if (fighter->chara->contact.unk4[0] & 0x200) {
            func_00203310(fighter, 1600, 0);
        }
    }
    if (Fighter_IsBit(fighter, 12, 0x40000)) {
        Fighter_SetBit(fighter, 12, 0x8000, 0);
        Fighter_SetBit(fighter, 12, 0x10000, 0);
        Fighter_SetBit(fighter, 12, 0x20000, 0);
        Fighter_SetBit(fighter, 12, 0x40000, 0);
        Fighter_SetBit(fighter, 12, 0x80000, 1);
    } else {
        Fighter_SetBit(fighter, 12, 0x80000, 0);
    }
    if (Fighter_IsBit(fighter, 10, 0x20)) {
        if (func_0023F440(fighter) == 4) {
            func_001FA380(fighter, func_001FA370(fighter) * 2.0f);
        } else {
            func_001FA380(fighter, func_001FA370(fighter) * 3.0f);
        }
    }
    if (STATE(fighter)->unk9C0 >= 0 && !FighterPad_IsHeld(fighter, STATE(fighter)->unk9C0)) {
        STATE(fighter)->unk9C0 = -1;
    }
    func_00213738(fighter);
    CharaMotion_UpdateMarks(fighter->chara);
    if (!(gBattle->setup.flags & 1) && !Fighter_IsBit(fighter, 9, 0x8000000) && func_00203118(fighter) >= 3) {
        if (FighterPad_IsHeld(fighter, 7) && FighterPad_IsPressed(fighter, 14)) {
            func_00203280(fighter);
            Fighter_SetBit(fighter, 15, 0x200000, 1);
        }
        if (FighterPad_IsHeld(fighter, 7) && FighterPad_IsPressed(fighter, 15)) {
            func_002031E0(fighter);
            Fighter_SetBit(fighter, 15, 0x400000, 1);
        }
    }
}
