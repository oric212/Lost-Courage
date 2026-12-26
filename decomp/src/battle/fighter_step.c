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
    s32 step[3];
    s32 stateTime; /* 0x8CC: pictures in the state */
    s32 unk8D0[4];
    u8 unk8E0[0xB8];
    s32 comboNum;
    s32 rowNum;
    s32 longDashNum;
    s32 longDashMax;
    s32 vanishNum;
    s32 vanishMax;
    s32 chargeRate;
    s32 powerUp;
    s32 comboViewYaw[2];
    s32 cancelButton; /* a button that has to stay pressed, or -1 (guess) */
    u8 unk9C4[0x4C];
    s32 unkA10;
    s32 unkA14;
    s32 unkA18;
    s32 unkA1C;
    s32 shotNode[5];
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
    s32 nextState;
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
    /* 0x00 */ { NULL, NULL, FighterStart_GetNext, NULL },
    /* 0x01 */ { NULL, NULL, FighterReset_GetNext, NULL },
    /* 0x02 */ { NULL, NULL, FighterRestart_GetNext, NULL },
    /* 0x03 */ { FighterTalkPose_Begin, FighterTalkPose_Update, FighterTalkPose_GetNext, FighterTalkPose_End },
    /* 0x04 */ { FighterWinPose_Begin, FighterWinPose_Update, FighterWinPose_GetNext, FighterWinPose_End },
    /* 0x05 */ { FighterLosePose_Begin, FighterLosePose_Update, FighterLosePose_GetNext, FighterLosePose_End },
    /* 0x06 */ { FighterIdle_Begin, FighterIdle_Update, FighterIdle_GetNext, FighterIdle_End },
    /* 0x07 */ { FighterFreeMove_Begin, FighterFreeMove_Update, FighterFreeMove_GetNext, FighterFreeMove_End },
    /* 0x08 */ { FighterTargetMove_Begin, FighterTargetMove_Update, FighterTargetMove_GetNext, FighterTargetMove_End },
    /* 0x09 */ { FighterJump_Begin, FighterJump_Update, FighterJump_GetNext, FighterJump_End },
    /* 0x0A */ { FighterJumpFall_Begin, FighterJumpFall_Update, FighterJumpFall_GetNext, FighterJumpFall_End },
    /* 0x0B */ { FighterLiftChase_Begin, FighterLiftChase_Update, FighterLiftChase_GetNext, FighterLiftChase_End },
    /* 0x0C */ { FighterHighJump_Begin, FighterHighJump_Update, FighterHighJump_GetNext, FighterHighJump_End },
    /* 0x0D */ { FighterShortDash_Begin, FighterShortDash_Update, FighterShortDash_GetNext, FighterShortDash_End },
    /* 0x0E */ { FighterShortDash_Begin, FighterShortDash_Update, FighterShortDash_GetNext, FighterShortDash_End },
    /* 0x0F */ { FighterLongDash_Begin, FighterLongDash_Update, FighterLongDash_GetNext, FighterLongDash_End },
    /* 0x10 */ { FighterLongDash_Begin, FighterLongDash_Update, FighterLongDash_GetNext, FighterLongDash_End },
    /* 0x11 */ { FighterAscend_Begin, FighterAscend_Update, FighterAscend_GetNext, FighterAscend_End },
    /* 0x12 */ { FighterDescend_Begin, FighterDescend_Update, FighterDescend_GetNext, FighterDescend_End },
    /* 0x13 */ { FighterDashUp_Begin, FighterDashUp_Update, FighterDashUp_GetNext, FighterDashUp_End },
    /* 0x14 */ { FighterDashDown_Begin, FighterDashDown_Update, FighterDashDown_GetNext, FighterDashDown_End },
    /* 0x15 */ { FighterSidestep_Begin, FighterSidestep_Update, FighterSidestep_GetNext, FighterSidestep_End },
    /* 0x16 */ { FighterSidestep_Begin, FighterSidestep_Update, FighterSidestep_GetNext, FighterSidestep_End },
    /* 0x17 */ { FighterLeapOver_Begin, FighterLeapOver_Update, FighterLeapOver_GetNext, FighterLeapOver_End },
    /* 0x18 */ { FighterSidestep_Begin, FighterSidestep_Update, FighterSidestep_GetNext, FighterSidestep_End },
    /* 0x19 */ { FighterSidestep_Begin, FighterSidestep_Update, FighterSidestep_GetNext, FighterSidestep_End },
    /* 0x1A */ { FighterSidestep_Begin, FighterSidestep_Update, FighterSidestep_GetNext, FighterSidestep_End },
    /* 0x1B */ { FighterDuck_Begin, FighterDuck_Update, FighterDuck_GetNext, FighterDuck_End },
    /* 0x1C */ { FighterVanish_Begin, FighterVanish_Update, FighterVanish_GetNext, FighterVanish_End },
    /* 0x1D */ { FighterVanish_Begin, FighterVanish_Update, FighterVanish_GetNext, FighterVanish_End },
    /* 0x1E */ { FighterVanish_Begin, FighterVanish_Update, FighterVanish_GetNext, FighterVanish_End },
    /* 0x1F */ { FighterVanish_Begin, FighterVanish_Update, FighterVanish_GetNext, FighterVanish_End },
    /* 0x20 */ { FighterLie_Begin, FighterLie_Update, FighterLie_GetNext, FighterLie_End },
    /* 0x21 */ { FighterTumble_Begin, FighterTumble_Update, FighterTumble_GetNext, FighterTumble_End },
    /* 0x22 */ { FighterGetUp_Begin, FighterGetUp_Update, FighterGetUp_GetNext, FighterGetUp_End },
    /* 0x23 */ { FighterGetUp_Begin, FighterGetUp_Update, FighterGetUp_GetNext, FighterGetUp_End },
    /* 0x24 */ { FighterGetUp_Begin, FighterGetUp_Update, FighterGetUp_GetNext, FighterGetUp_End },
    /* 0x25 */ { FighterGetUp_Begin, FighterGetUp_Update, FighterGetUp_GetNext, FighterGetUp_End },
    /* 0x26 */ { FighterAirRecover_Begin, FighterAirRecover_Update, FighterAirRecover_GetNext, FighterAirRecover_End },
    /* 0x27 */ { FighterBreakfall_Begin, FighterBreakfall_Update, FighterBreakfall_GetNext, FighterBreakfall_End },
    /* 0x28 */ { FighterBreakfall_Begin, FighterBreakfall_Update, FighterBreakfall_GetNext, FighterBreakfall_End },
    /* 0x29 */ { FighterBreakfall_Begin, FighterBreakfall_Update, FighterBreakfall_GetNext, FighterBreakfall_End },
    /* 0x2A */ { FighterBreakfall_Begin, FighterBreakfall_Update, FighterBreakfall_GetNext, FighterBreakfall_End },
    /* 0x2B */ { FighterBreakfall_Begin, FighterBreakfall_Update, FighterBreakfall_GetNext, FighterBreakfall_End },
    /* 0x2C */ { FighterBreakfall_Begin, FighterBreakfall_Update, FighterBreakfall_GetNext, FighterBreakfall_End },
    /* 0x2D */ { FighterKiCharge_Begin, FighterKiCharge_Update, FighterKiCharge_GetNext, FighterKiCharge_End },
    /* 0x2E */ { FighterTransform_Begin, FighterTransform_Update, FighterTransform_GetNext, FighterTransform_End },
    /* 0x2F */ { FighterTransform_Begin, FighterTransform_Update, FighterTransform_GetNext, FighterTransform_End },
    /* 0x30 */ { FighterTransform_Begin, FighterTransform_Update, FighterTransform_GetNext, FighterTransform_End },
    /* 0x31 */ { FighterTransform_Begin, FighterTransform_Update, FighterTransform_GetNext, FighterTransform_End },
    /* 0x32 */ { FighterSwitchOut_Begin, FighterSwitchOut_Update, FighterSwitchOut_GetNext, FighterSwitchOut_End },
    /* 0x33 */ { FighterSwitchIn_Begin, FighterSwitchIn_Update, FighterSwitchIn_GetNext, FighterSwitchIn_End },
    /* 0x34 */ { FighterFusion_Begin, FighterFusion_Update, FighterFusion_GetNext, FighterFusion_End },
    /* 0x35 */ { FighterFusion_Begin, FighterFusion_Update, FighterFusion_GetNext, FighterFusion_End },
    /* 0x36 */ { FighterFusion_Begin, FighterFusion_Update, FighterFusion_GetNext, FighterFusion_End },
    /* 0x37 */ { FighterFusion_Begin, FighterFusion_Update, FighterFusion_GetNext, FighterFusion_End },
    /* 0x38 */ { FighterFusion_Begin, FighterFusion_Update, FighterFusion_GetNext, FighterFusion_End },
    /* 0x39 */ { FighterFusion_Begin, FighterFusion_Update, FighterFusion_GetNext, FighterFusion_End },
    /* 0x3A */ { FighterGuard_Begin, FighterGuard_Update, FighterGuard_GetNext, FighterGuard_End },
    /* 0x3B */ { FighterGuard_Begin, FighterGuard_Update, FighterGuard_GetNext, FighterGuard_End },
    /* 0x3C */ { FighterGuard_Begin, FighterGuard_Update, FighterGuard_GetNext, FighterGuard_End },
    /* 0x3D */ { FighterGuard_Begin, FighterGuard_Update, FighterGuard_GetNext, FighterGuard_End },
    /* 0x3E */ { FighterGuard_Begin, FighterGuard_Update, FighterGuard_GetNext, FighterGuard_End },
    /* 0x3F */ { FighterGuard_Begin, FighterGuard_Update, FighterGuard_GetNext, FighterGuard_End },
    /* 0x40 */ { FighterGuard_Begin, FighterGuard_Update, FighterGuard_GetNext, FighterGuard_End },
    /* 0x41 */ { FighterTurnToOther_Begin, FighterTurnToOther_Update, FighterTurnToOther_GetNext, FighterTurnToOther_End },
    /* 0x42 */ { FighterSearch_Begin, FighterSearch_Update, FighterSearch_GetNext, FighterSearch_End },
    /* 0x43 */ { FighterDeflect_Begin, FighterDeflect_Update, FighterDeflect_GetNext, FighterDeflect_End },
    /* 0x44 */ { FighterReflect_Begin, FighterReflect_Update, FighterReflect_GetNext, FighterReflect_End },
    /* 0x45 */ { FighterDashDeflect_Begin, FighterDashDeflect_Update, FighterDashDeflect_GetNext, FighterDashDeflect_End },
    /* 0x46 */ { FighterJumpDeflect_Begin, FighterJumpDeflect_Update, FighterJumpDeflect_GetNext, FighterJumpDeflect_End },
    /* 0x47 */ { FighterAbsorb_Begin, FighterAbsorb_Update, FighterAbsorb_GetNext, FighterAbsorb_End },
    /* 0x48 */ { FighterTaunt_Begin, FighterTaunt_Update, FighterTaunt_GetNext, FighterTaunt_End },
    /* 0x49 */ { FighterCombo_Begin, FighterCombo_Update, FighterCombo_GetNext, FighterCombo_End },
    /* 0x4A */ { FighterSmash_Begin, FighterSmash_Update, FighterSmash_GetNext, FighterSmash_End },
    /* 0x4B */ { FighterSmash_Begin, FighterSmash_Update, FighterSmash_GetNext, FighterSmash_End },
    /* 0x4C */ { FighterSmash_Begin, FighterSmash_Update, FighterSmash_GetNext, FighterSmash_End },
    /* 0x4D */ { FighterSmash_Begin, FighterSmash_Update, FighterSmash_GetNext, FighterSmash_End },
    /* 0x4E */ { FighterSmash_Begin, FighterSmash_Update, FighterSmash_GetNext, FighterSmash_End },
    /* 0x4F */ { FighterSmash_Begin, FighterSmash_Update, FighterSmash_GetNext, FighterSmash_End },
    /* 0x50 */ { FighterBigSmash_Begin, FighterBigSmash_Update, FighterBigSmash_GetNext, FighterBigSmash_End },
    /* 0x51 */ { FighterBigSmash_Begin, FighterBigSmash_Update, FighterBigSmash_GetNext, FighterBigSmash_End },
    /* 0x52 */ { FighterBigSmash_Begin, FighterBigSmash_Update, FighterBigSmash_GetNext, FighterBigSmash_End },
    /* 0x53 */ { FighterBigSmash_Begin, FighterBigSmash_Update, FighterBigSmash_GetNext, FighterBigSmash_End },
    /* 0x54 */ { FighterBigSmash_Begin, FighterBigSmash_Update, FighterBigSmash_GetNext, FighterBigSmash_End },
    /* 0x55 */ { FighterBigSmash_Begin, FighterBigSmash_Update, FighterBigSmash_GetNext, FighterBigSmash_End },
    /* 0x56 */ { FighterLiftSmash_Begin, FighterLiftSmash_Update, FighterLiftSmash_GetNext, FighterLiftSmash_End },
    /* 0x57 */ { FighterGroundSmash_Begin, FighterGroundSmash_Update, FighterGroundSmash_GetNext, FighterGroundSmash_End },
    /* 0x58 */ { FighterGroundSmash_Begin, FighterGroundSmash_Update, FighterGroundSmash_GetNext, FighterGroundSmash_End },
    /* 0x59 */ { FighterAirCombo_Begin, FighterAirCombo_Update, FighterAirCombo_GetNext, FighterAirCombo_End },
    /* 0x5A */ { FighterAirFinish_Begin, FighterAirFinish_Update, FighterAirFinish_GetNext, FighterAirFinish_End },
    /* 0x5B */ { FighterQuickSmash_Begin, FighterQuickSmash_Update, FighterQuickSmash_GetNext, FighterQuickSmash_End },
    /* 0x5C */ { FighterQuickSmash_Begin, FighterQuickSmash_Update, FighterQuickSmash_GetNext, FighterQuickSmash_End },
    /* 0x5D */ { FighterQuickSmash_Begin, FighterQuickSmash_Update, FighterQuickSmash_GetNext, FighterQuickSmash_End },
    /* 0x5E */ { FighterLongDashSmash_Begin, FighterLongDashSmash_Update, FighterLongDashSmash_GetNext, FighterLongDashSmash_End },
    /* 0x5F */ { FighterLongDashSmash_Begin, FighterLongDashSmash_Update, FighterLongDashSmash_GetNext, FighterLongDashSmash_End },
    /* 0x60 */ { FighterLongDashSmash_Begin, FighterLongDashSmash_Update, FighterLongDashSmash_GetNext, FighterLongDashSmash_End },
    /* 0x61 */ { FighterLongDashSmash_Begin, FighterLongDashSmash_Update, FighterLongDashSmash_GetNext, FighterLongDashSmash_End },
    /* 0x62 */ { FighterLongDashSmash_Begin, FighterLongDashSmash_Update, FighterLongDashSmash_GetNext, FighterLongDashSmash_End },
    /* 0x63 */ { FighterShortDashSmash_Begin, FighterShortDashSmash_Update, FighterShortDashSmash_GetNext, FighterShortDashSmash_End },
    /* 0x64 */ { FighterDartHit_Begin, FighterDartHit_Update, FighterDartHit_GetNext, FighterDartHit_End },
    /* 0x65 */ { FighterJumpSmash_Begin, FighterJumpSmash_Update, FighterJumpSmash_GetNext, FighterJumpSmash_End },
    /* 0x66 */ { FighterCounterStance_Begin, FighterCounterStance_Update, FighterCounterStance_GetNext, FighterCounterStance_End },
    /* 0x67 */ { FighterCounterStance_Begin, FighterCounterStance_Update, FighterCounterStance_GetNext, FighterCounterStance_End },
    /* 0x68 */ { FighterCounterStance_Begin, FighterCounterStance_Update, FighterCounterStance_GetNext, FighterCounterStance_End },
    /* 0x69 */ { FighterCounterHit_Begin, FighterCounterHit_Update, FighterCounterHit_GetNext, FighterCounterHit_End },
    /* 0x6A */ { FighterSlideSmash_Begin, FighterSlideSmash_Update, FighterSlideSmash_GetNext, FighterSlideSmash_End },
    /* 0x6B */ { FighterVanishDash_Begin, FighterVanishDash_Update, FighterVanishDash_GetNext, FighterVanishDash_End },
    /* 0x6C */ { FighterStunSmash_Begin, FighterStunSmash_Update, FighterStunSmash_GetNext, FighterStunSmash_End },
    /* 0x6D */ { FighterAirCharge_Begin, FighterAirCharge_Update, FighterAirCharge_GetNext, FighterAirCharge_End },
    /* 0x6E */ { FighterPowerDashHit_Begin, FighterPowerDashHit_Update, FighterPowerDashHit_GetNext, FighterPowerDashHit_End },
    /* 0x6F */ { FighterPowerCombo_Begin, FighterPowerCombo_Update, FighterPowerCombo_GetNext, FighterPowerCombo_End },
    /* 0x70 */ { FighterVanishSmash_Begin, FighterVanishSmash_Update, FighterVanishSmash_GetNext, FighterVanishSmash_End },
    /* 0x71 */ { FighterComboLink_Begin, FighterComboLink_Update, FighterComboLink_GetNext, FighterComboLink_End },
    /* 0x72 */ { FighterVanishDash_Begin, FighterVanishDash_Update, FighterVanishDash_GetNext, FighterVanishDash_End },
    /* 0x73 */ { FighterThrowReach_Begin, FighterThrowReach_Update, FighterThrowReach_GetNext, FighterThrowReach_End },
    /* 0x74 */ { FighterSideSmash_Begin, FighterSideSmash_Update, FighterSideSmash_GetNext, FighterSideSmash_End },
    /* 0x75 */ { FighterSideSmash_Begin, FighterSideSmash_Update, FighterSideSmash_GetNext, FighterSideSmash_End },
    /* 0x76 */ { FighterQuickSmash_Begin, FighterQuickSmash_Update, FighterQuickSmash_GetNext, FighterQuickSmash_End },
    /* 0x77 */ { FighterQuickSmash_Begin, FighterQuickSmash_Update, FighterQuickSmash_GetNext, FighterQuickSmash_End },
    /* 0x78 */ { FighterGroundFollow_Begin, FighterGroundFollow_Update, FighterGroundFollow_GetNext, FighterGroundFollow_End },
    /* 0x79 */ { FighterVanishDash_Begin, FighterVanishDash_Update, FighterVanishDash_GetNext, FighterVanishDash_End },
    /* 0x7A */ { FighterVanishDash_Begin, FighterVanishDash_Update, FighterVanishDash_GetNext, FighterVanishDash_End },
    /* 0x7B */ { FighterQuickSmash_Begin, FighterQuickSmash_Update, FighterQuickSmash_GetNext, FighterQuickSmash_End },
    /* 0x7C */ { FighterQuickSmash_Begin, FighterQuickSmash_Update, FighterQuickSmash_GetNext, FighterQuickSmash_End },
    /* 0x7D */ { FighterQuickSmash_Begin, FighterQuickSmash_Update, FighterQuickSmash_GetNext, FighterQuickSmash_End },
    /* 0x7E */ { FighterThrowReach_Begin, FighterThrowReach_Update, FighterThrowReach_GetNext, FighterThrowReach_End },
    /* 0x7F */ { FighterThrow_Begin, FighterThrow_Update, FighterThrow_GetNext, FighterThrow_End },
    /* 0x80 */ { FighterThrown_Begin, FighterThrown_Update, FighterThrown_GetNext, FighterThrown_End },
    /* 0x81 */ { FighterDaze_Begin, FighterDaze_Update, FighterDaze_GetNext, FighterDaze_End },
    /* 0x82 */ { FighterThrowReach_Begin, FighterThrowReach_Update, FighterThrowReach_GetNext, FighterThrowReach_End },
    /* 0x83 */ { FighterThrow_Begin, FighterThrow_Update, FighterThrow_GetNext, FighterThrow_End },
    /* 0x84 */ { FighterThrown_Begin, FighterThrown_Update, FighterThrown_GetNext, FighterThrown_End },
    /* 0x85 */ { FighterDropThrow_Begin, FighterDropThrow_Update, FighterDropThrow_GetNext, FighterDropThrow_End },
    /* 0x86 */ { FighterThrownDown_Begin, FighterThrownDown_Update, FighterThrownDown_GetNext, FighterThrownDown_End },
    /* 0x87 */ { FighterKiShot_Begin, FighterKiShot_Update, FighterKiShot_GetNext, FighterKiShot_End },
    /* 0x88 */ { FighterChargedShot_Begin, FighterChargedShot_Update, FighterChargedShot_GetNext, FighterChargedShot_End },
    /* 0x89 */ { FighterJumpShot_Begin, FighterJumpShot_Update, FighterJumpShot_GetNext, FighterJumpShot_End },
    /* 0x8A */ { FighterJumpChargedShot_Begin, FighterJumpChargedShot_Update, FighterJumpChargedShot_GetNext, FighterJumpChargedShot_End },
    /* 0x8B */ { FighterDashShot_Begin, FighterDashShot_Update, FighterDashShot_GetNext, FighterDashShot_End },
    /* 0x8C */ { FighterDashChargedShot_Begin, FighterDashChargedShot_Update, FighterDashChargedShot_GetNext, FighterDashChargedShot_End },
    /* 0x8D */ { FighterRapidShot_Begin, FighterRapidShot_Update, FighterRapidShot_GetNext, FighterRapidShot_End },
    /* 0x8E */ { FighterFlinch_Begin, FighterFlinch_Update, FighterFlinch_GetNext, FighterFlinch_End },
    /* 0x8F */ { FighterFlinch_Begin, FighterFlinch_Update, FighterFlinch_GetNext, FighterFlinch_End },
    /* 0x90 */ { FighterFlinch_Begin, FighterFlinch_Update, FighterFlinch_GetNext, FighterFlinch_End },
    /* 0x91 */ { FighterFlinch_Begin, FighterFlinch_Update, FighterFlinch_GetNext, FighterFlinch_End },
    /* 0x92 */ { FighterFlinch_Begin, FighterFlinch_Update, FighterFlinch_GetNext, FighterFlinch_End },
    /* 0x93 */ { FighterFlinch_Begin, FighterFlinch_Update, FighterFlinch_GetNext, FighterFlinch_End },
    /* 0x94 */ { FighterFlinch_Begin, FighterFlinch_Update, FighterFlinch_GetNext, FighterFlinch_End },
    /* 0x95 */ { FighterLaunch_Begin, FighterLaunch_Update, FighterLaunch_GetNext, FighterLaunch_End },
    /* 0x96 */ { FighterCrumple_Begin, FighterCrumple_Update, FighterCrumple_GetNext, FighterCrumple_End },
    /* 0x97 */ { FighterKnockBack_Begin, FighterKnockBack_Update, FighterKnockBack_GetNext, FighterKnockBack_End },
    /* 0x98 */ { FighterKnockBack_Begin, FighterKnockBack_Update, FighterKnockBack_GetNext, FighterKnockBack_End },
    /* 0x99 */ { FighterBlowAway_Begin, FighterBlowAway_Update, FighterBlowAway_GetNext, FighterBlowAway_End },
    /* 0x9A */ { FighterSlide_Begin, FighterSlide_Update, FighterSlide_GetNext, FighterSlide_End },
    /* 0x9B */ { FighterHitBorder_Begin, FighterHitBorder_Update, FighterHitBorder_GetNext, FighterHitBorder_End },
    /* 0x9C */ { FighterDaze_Begin, FighterDaze_Update, FighterDaze_GetNext, FighterDaze_End },
    /* 0x9D */ { FighterDaze_Begin, FighterDaze_Update, FighterDaze_GetNext, FighterDaze_End },
    /* 0x9E */ { FighterFlinch_Begin, FighterFlinch_Update, FighterFlinch_GetNext, FighterFlinch_End },
    /* 0x9F */ { FighterStun_Begin, FighterStun_Update, FighterStun_GetNext, FighterStun_End },
    /* 0xA0 */ { FighterCollapse_Begin, FighterCollapse_Update, FighterCollapse_GetNext, FighterCollapse_End },
    /* 0xA1 */ { FighterExhausted_Begin, FighterExhausted_Update, FighterExhausted_GetNext, FighterExhausted_End },
    /* 0xA2 */ { FighterFlinch_Begin, FighterFlinch_Update, FighterFlinch_GetNext, FighterFlinch_End },
    /* 0xA3 */ { FighterFlinch_Begin, FighterFlinch_Update, FighterFlinch_GetNext, FighterFlinch_End },
    /* 0xA4 */ { FighterKnockBack_Begin, FighterKnockBack_Update, FighterKnockBack_GetNext, FighterKnockBack_End },
    /* 0xA5 */ { FighterHitGround_Begin, FighterHitGround_Update, FighterHitGround_GetNext, FighterHitGround_End },
    /* 0xA6 */ { FighterHitGround_Begin, FighterHitGround_Update, FighterHitGround_GetNext, FighterHitGround_End },
    /* 0xA7 */ { FighterHitGround_Begin, FighterHitGround_Update, FighterHitGround_GetNext, FighterHitGround_End },
    /* 0xA8 */ { FighterHitGround_Begin, FighterHitGround_Update, FighterHitGround_GetNext, FighterHitGround_End },
    /* 0xA9 */ { FighterHitWall_Begin, FighterHitWall_Update, FighterHitWall_GetNext, FighterHitWall_End },
    /* 0xAA */ { FighterStunLying_Begin, FighterStunLying_Update, FighterStunLying_GetNext, FighterStunLying_End },
    /* 0xAB */ { FighterHurl_Begin, FighterHurl_Update, FighterHurl_GetNext, FighterHurl_End },
    /* 0xAC */ { FighterBlast_Begin, FighterBlast_Update, FighterBlast_GetNext, FighterBlast_End },
    /* 0xAD */ { FighterBlast_Begin, FighterBlast_Update, FighterBlast_GetNext, FighterBlast_End },
    /* 0xAE */ { FighterBlast_Begin, FighterBlast_Update, FighterBlast_GetNext, FighterBlast_End },
    /* 0xAF */ { FighterChargedBlast_Begin, FighterChargedBlast_Update, FighterChargedBlast_GetNext, FighterChargedBlast_End },
    /* 0xB0 */ { FighterChargedBlast_Begin, FighterChargedBlast_Update, FighterChargedBlast_GetNext, FighterChargedBlast_End },
    /* 0xB1 */ { FighterChargedBlast_Begin, FighterChargedBlast_Update, FighterChargedBlast_GetNext, FighterChargedBlast_End },
    /* 0xB2 */ { FighterLateBlast_Begin, FighterLateBlast_Update, FighterLateBlast_GetNext, FighterLateBlast_End },
    /* 0xB3 */ { FighterLateBlast_Begin, FighterLateBlast_Update, FighterLateBlast_GetNext, FighterLateBlast_End },
    /* 0xB4 */ { FighterLateBlast_Begin, FighterLateBlast_Update, FighterLateBlast_GetNext, FighterLateBlast_End },
    /* 0xB5 */ { FighterRepeatBlast_Begin, FighterRepeatBlast_Update, FighterRepeatBlast_GetNext, FighterRepeatBlast_End },
    /* 0xB6 */ { FighterRepeatBlast_Begin, FighterRepeatBlast_Update, FighterRepeatBlast_GetNext, FighterRepeatBlast_End },
    /* 0xB7 */ { FighterRepeatBlast_Begin, FighterRepeatBlast_Update, FighterRepeatBlast_GetNext, FighterRepeatBlast_End },
    /* 0xB8 */ { FighterRushFlight_Begin, FighterRushFlight_Update, FighterRushFlight_GetNext, FighterRushFlight_End },
    /* 0xB9 */ { FighterRushFlight_Begin, FighterRushFlight_Update, FighterRushFlight_GetNext, FighterRushFlight_End },
    /* 0xBA */ { FighterRushFlight_Begin, FighterRushFlight_Update, FighterRushFlight_GetNext, FighterRushFlight_End },
    /* 0xBB */ { FighterRushLeap_Begin, FighterRushLeap_Update, FighterRushLeap_GetNext, FighterRushLeap_End },
    /* 0xBC */ { FighterRushLeap_Begin, FighterRushLeap_Update, FighterRushLeap_GetNext, FighterRushLeap_End },
    /* 0xBD */ { FighterRushLeap_Begin, FighterRushLeap_Update, FighterRushLeap_GetNext, FighterRushLeap_End },
    /* 0xBE */ { FighterRushFlight_Begin, FighterRushFlight_Update, FighterRushFlight_GetNext, FighterRushFlight_End },
    /* 0xBF */ { FighterRushFlight_Begin, FighterRushFlight_Update, FighterRushFlight_GetNext, FighterRushFlight_End },
    /* 0xC0 */ { FighterRushFlight_Begin, FighterRushFlight_Update, FighterRushFlight_GetNext, FighterRushFlight_End },
    /* 0xC1 */ { FighterRushScene_Begin, FighterRushScene_Update, FighterRushScene_GetNext, FighterRushScene_End },
    /* 0xC2 */ { FighterRushScene_Begin, FighterRushScene_Update, FighterRushScene_GetNext, FighterRushScene_End },
    /* 0xC3 */ { FighterRushScene_Begin, FighterRushScene_Update, FighterRushScene_GetNext, FighterRushScene_End },
    /* 0xC4 */ { FighterRushScene_Begin, FighterRushScene_Update, FighterRushScene_GetNext, FighterRushScene_End },
    /* 0xC5 */ { FighterRushScene_Begin, FighterRushScene_Update, FighterRushScene_GetNext, FighterRushScene_End },
    /* 0xC6 */ { FighterRushScene_Begin, FighterRushScene_Update, FighterRushScene_GetNext, FighterRushScene_End },
    /* 0xC7 */ { FighterRushBlown_Begin, FighterRushBlown_Update, FighterRushBlown_GetNext, FighterRushBlown_End },
    /* 0xC8 */ { FighterRushBlown_Begin, FighterRushBlown_Update, FighterRushBlown_GetNext, FighterRushBlown_End },
    /* 0xC9 */ { FighterRushBlown_Begin, FighterRushBlown_Update, FighterRushBlown_GetNext, FighterRushBlown_End },
    /* 0xCA */ { FighterSteeredRush_Begin, FighterSteeredRush_Update, FighterSteeredRush_GetNext, FighterSteeredRush_End },
    /* 0xCB */ { FighterSteeredRush_Begin, FighterSteeredRush_Update, FighterSteeredRush_GetNext, FighterSteeredRush_End },
    /* 0xCC */ { FighterSteeredRush_Begin, FighterSteeredRush_Update, FighterSteeredRush_GetNext, FighterSteeredRush_End },
    /* 0xCD */ { FighterBlastCatch_Begin, FighterBlastCatch_Update, FighterBlastCatch_GetNext, FighterBlastCatch_End },
    /* 0xCE */ { FighterBlastCatch_Begin, FighterBlastCatch_Update, FighterBlastCatch_GetNext, FighterBlastCatch_End },
    /* 0xCF */ { FighterBlastCatch_Begin, FighterBlastCatch_Update, FighterBlastCatch_GetNext, FighterBlastCatch_End },
    /* 0xD0 */ { FighterBlastCaught_Begin, FighterBlastCaught_Update, FighterBlastCaught_GetNext, FighterBlastCaught_End },
    /* 0xD1 */ { FighterBlastCaught_Begin, FighterBlastCaught_Update, FighterBlastCaught_GetNext, FighterBlastCaught_End },
    /* 0xD2 */ { FighterBlastCaught_Begin, FighterBlastCaught_Update, FighterBlastCaught_GetNext, FighterBlastCaught_End },
    /* 0xD3 */ { FighterBlastCaught_Begin, FighterBlastCaught_Update, FighterBlastCaught_GetNext, FighterBlastCaught_End },
    /* 0xD4 */ { FighterBlastCaught_Begin, FighterBlastCaught_Update, FighterBlastCaught_GetNext, FighterBlastCaught_End },
    /* 0xD5 */ { FighterBlastCaught_Begin, FighterBlastCaught_Update, FighterBlastCaught_GetNext, FighterBlastCaught_End },
    /* 0xD6 */ { FighterRushLifted_Begin, FighterRushLifted_Update, FighterRushLifted_GetNext, FighterRushLifted_End },
    /* 0xD7 */ { FighterRushLifted_Begin, FighterRushLifted_Update, FighterRushLifted_GetNext, FighterRushLifted_End },
    /* 0xD8 */ { FighterRushLifted_Begin, FighterRushLifted_Update, FighterRushLifted_GetNext, FighterRushLifted_End },
    /* 0xD9 */ { FighterWarpAway_Begin, FighterWarpAway_Update, FighterWarpAway_GetNext, FighterWarpAway_End },
    /* 0xDA */ { FighterSkill_Begin, FighterSkill_Update, FighterSkill_GetNext, FighterSkill_End },
    /* 0xDB */ { FighterSkill_Begin, FighterSkill_Update, FighterSkill_GetNext, FighterSkill_End },
    /* 0xDC */ { FighterSkillWarp_Begin, FighterSkillWarp_Update, FighterSkillWarp_GetNext, FighterSkillWarp_End },
    /* 0xDD */ { FighterSkillWarp_Begin, FighterSkillWarp_Update, FighterSkillWarp_GetNext, FighterSkillWarp_End },
    /* 0xDE */ { FighterSkillInstant_Begin, FighterSkillInstant_Update, FighterSkillInstant_GetNext, FighterSkillInstant_End },
    /* 0xDF */ { FighterSkillInstant_Begin, FighterSkillInstant_Update, FighterSkillInstant_GetNext, FighterSkillInstant_End },
    /* 0xE0 */ { FighterBeamStruggle_Begin, FighterBeamStruggle_Update, FighterBeamStruggle_GetNext, FighterBeamStruggle_End },
    /* 0xE1 */ { FighterBeamStruggle_Begin, FighterBeamStruggle_Update, FighterBeamStruggle_GetNext, FighterBeamStruggle_End },
    /* 0xE2 */ { FighterBeamStruggle_Begin, FighterBeamStruggle_Update, FighterBeamStruggle_GetNext, FighterBeamStruggle_End },
    /* 0xE3 */ { FighterBeamLoss_Begin, FighterBeamLoss_Update, FighterBeamLoss_GetNext, FighterBeamLoss_End },
    /* 0xE4 */ { FighterRushClash_Begin, FighterRushClash_Update, FighterRushClash_GetNext, FighterRushClash_End },
};

void Fighter_ClearBonus6(Fighter *fighter);
void Fighter_ClearBonus8(Fighter *fighter);
void Fighter_UpdateBonus(Fighter *fighter);
s32 Fighter_GetOldMotion(Fighter *fighter);
void Fighter_StartMotion(Fighter *fighter, s32 motion);
void Fighter_ReplaceMotion(Fighter *fighter, s32 motion);
void Fighter_UseMixMotion(Fighter *fighter);
f32 func_001FA370(Fighter *fighter);
void func_001FA380(Fighter *fighter, f32 speed);
void FighterView_EndFlight(Fighter *fighter);
s32 Fighter_CountLiving(Fighter *fighter);
void Fighter_ChooseNextMember(Fighter *fighter);
void Fighter_ChoosePrevMember(Fighter *fighter);
s32 Fighter_TakeHealth(Fighter *fighter, s32 value, s32 bits); /* gives the damage */
void Fighter_AddHealth(Fighter *fighter, s32 value);
void Fighter_AddKi(Fighter *fighter, s32 value); /* gives ki */
s32 Fighter_HasKi(Fighter *fighter, s32 value); /* it has that much ki */
s32 Fighter_TakeKi(Fighter *fighter, s32 value, s32 arg2); /* takes ki away */
void Fighter_AddStock(Fighter *fighter, s32 value);
void Fighter_AddMaxPower(Fighter *fighter, s32 value);
void Fighter_TakeMaxPower(Fighter *fighter, s32 value);
s32 Fighter_IsKiEmpty(Fighter *fighter); /* no ki left */
s32 Fighter_IsMaxPowerEmpty(Fighter *fighter);
void FighterFx_SetBits(Fighter *fighter, u64 bits);
s32 FighterPad_IsPressed(Fighter *fighter, s32 button);
s32 FighterPad_IsHeld(Fighter *fighter, s32 button);
s32 Side_IsUsingBlast(s32 side);
s32 Side_BreaksObjects(s32 side);
f32 Angle_Wrap(f32 angle); /* brings it between -pi and pi */
s32 Fighter_WasBit(Fighter *fighter, s32 word, s32 bit); /* set in the last picture */
s32 Fighter_IsDown(Fighter *fighter); /* no health left */
void Fighter_ShakeSmall(Fighter *fighter, f32 time);
void Fighter_ApplyPush(Fighter *fighter);
void FighterState_Split(s32 value, s32 *state, s32 *subState); /* takes the two halves */
s32 Fighter_HasMaxPowerSkill(Fighter *fighter, s32 arg1);
void Fighter_TakeAskedAngles(Fighter *fighter);
void Fighter_OnStateUpdate(Fighter *fighter);
s32 Fighter_GetForcedState(Fighter *fighter); /* the state it is forced into, or NO_STATE */
void Fighter_OnStateBegin(Fighter *fighter, s32 state);
void Fighter_CountSkillTimes(Fighter *fighter);
s32 CharaInfo_GetFlags38(Fighter *fighter);
s32 CharaInfo_GetSize(Fighter *fighter);
s32 CharaInfo_GetKiRest(Fighter *fighter); /* values of the character */
s32 CharaInfo_GetTiredEnd(Fighter *fighter);
s32 CharaInfo_GetKiRefill(Fighter *fighter);
s32 CharaInfo_GetTiredKiGain(Fighter *fighter);
s32 CharaInfo_GetStockGain(Fighter *fighter);
s32 CharaInfo_GetMaxPowerDrain(Fighter *fighter);
f32 CharaInfo_GetSwitchTime(Fighter *fighter);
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
void Fighter_UpdateMoveBits(Fighter *fighter) {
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
    if (fighter->hitShakeTime > 0) {
        f32 size = ((fighter->hitShakeTime & 1) - 0.5f) * 0.5f;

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
        STATE(fighter)->comboNum = 0;
        if (!(Motion_GetFlags(Fighter_GetMotion(fighter)) & 2)) {
            Fighter_SetBit(fighter, 5, 0x200, 0);
        }
    }
    if (!Fighter_IsBit(fighter, 5, 0x40)) {
        STATE(fighter)->longDashNum = 0;
        STATE(fighter)->vanishNum = 0;
    }
    if (!Fighter_IsBit(fighter, 6, 4)) {
        STATE(fighter)->unkBC0 = 0;
        STATE(fighter)->unkBC4 = 0;
        if (STATE(fighter)->unkBC8 > 0) {
            STATE(fighter)->unkBC8--;
        }
        if (Fighter_WasBit(fighter, 6, 4)) {
            for (i = 0; i < 40; i++) {
                STATE(fighter)->unkB98[i] = 0;
            }
        }
    }
    if (fighter->stunTime > 0) {
        if (!Fighter_IsBit(fighter, 13, 8)) {
            fighter->stunTime--;
            Fighter_ShakeSmall(fighter, 0.1f);
            Fighter_SetBit(fighter, 15, 1, 1);
            if (FighterPad_IsPressed(fighter, 24)) {
                fighter->stunTime -= 2;
                if (fighter->stunTime < 0) {
                    fighter->stunTime = 0;
                }
            }
        }
        if (Fighter_IsDown(fighter)) {
            fighter->stunTime = 0;
        }
    }
    if (fighter->dazzledTime > 0) {
        fighter->dazzledTime--;
        Fighter_SetBit(fighter, 9, 0x20000000, 1);
        Fighter_SetBit(fighter, 6, 8, 1);
    }
    if (fighter->blindTime > 0) {
        fighter->blindTime--;
    }
    if (fighter->hitShakeTime > 0) {
        fighter->hitShakeTime--;
        if (Fighter_IsDown(fighter)) {
            fighter->hitShakeTime = 0;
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
        if (Fighter_HasItemFlag(fighter, 0x2000000000)) {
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
    if ((Motion_GetFlags(Fighter_GetMotion(fighter)) & MOTION_100000) && Fighter_GetGauge(fighter)->isWeak) {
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
void Fighter_TakeItems(Fighter *fighter) {
    if (CHARA(fighter)->asked & 0x400) {
        CHARA(fighter)->asked &= ~ASKED_ALL;
        FighterFx_SetBits(fighter, ITEM_BIT);
        Fighter_AddHealth(fighter, 10000);
    }
    if (CHARA(fighter)->asked & 0x800) {
        CHARA(fighter)->asked &= ~ASKED_ALL;
        FighterFx_SetBits(fighter, ITEM_BIT);
        Fighter_SetBit(fighter, 0, 0x800, 1);
        Fighter_AddMaxPower(fighter, 30000);
        Fighter_AddKi(fighter, Fighter_GetGauge(fighter)->kiMax);
    }
    if (CHARA(fighter)->asked & 0x1000) {
        CHARA(fighter)->asked &= ~ASKED_ALL;
        FighterFx_SetBits(fighter, ITEM_BIT);
        Fighter_SetBit(fighter, 13, 0x20, 1);
        Fighter_AddKi(fighter, Fighter_GetGauge(fighter)->kiMax);
    }
    if (CHARA(fighter)->asked & 0x2000) {
        CHARA(fighter)->asked &= ~ASKED_ALL;
        FighterFx_SetBits(fighter, ITEM_BIT);
        Fighter_AddStock(fighter, Fighter_GetGauge(fighter)->stockMax);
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
        value = CharaInfo_GetMaxPowerDrain(fighter);
        if (Fighter_IsBit(fighter, 13, 4)) {
            value *= 3;
        } else if (Fighter_IsBit(fighter, 13, 2)) {
            value *= 2;
        } else if (Fighter_HasItemFlag(fighter, 0x2000)) {
            s32 part = 3;

            value = value * 2 / part;
        }
        Fighter_TakeMaxPower(fighter, value);
        if (Fighter_IsMaxPowerEmpty(fighter)) {
            Fighter_SetBit(fighter, 0, 0x800, 0);
            Fighter_ClearBonus6(fighter);
        }
    }
    if (Fighter_IsBit(fighter, 8, 1) && !Fighter_IsBit(fighter, 8, 2) && !Side_IsUsingBlast(fighter->side)) {
        Fighter_TakeKi(fighter, fighter->unkAC4[4], 0);
        if (Fighter_IsKiEmpty(fighter)) {
            Fighter_SetBit(fighter, 8, 1, 0);
            CHARA(fighter)->asked &= 0xFF00FFFF;
            CHARA(fighter)->asked |= 0x10000;
            Fighter_ClearBonus8(fighter);
        }
    }
    if (Fighter_IsBit(fighter, 7, 0x20000) && !Side_IsUsingBlast(fighter->side)) {
        Fighter_SetBit(fighter, 7, 0x20000, 0);
    }
    if (!Fighter_IsDown(fighter)) {
        if (!Fighter_IsBit(fighter, 13, 8)) {
            if (Fighter_IsBit(fighter, 0, 0x4000)) {
                Fighter_AddKi(fighter, CharaInfo_GetTiredKiGain(fighter));
                Fighter_SetBit(fighter, 15, 1, 1);
                if (FighterPad_IsPressed(fighter, 24)) {
                    Fighter_AddKi(fighter, 1000);
                }
                if (Fighter_HasKi(fighter, CharaInfo_GetTiredEnd(fighter))) {
                    Fighter_SetBit(fighter, 0, 0x4000, 0);
                }
            } else if (!Fighter_IsBit(fighter, 8, 1)) {
                if (!Fighter_HasKi(fighter, CharaInfo_GetKiRest(fighter)) && fighter->unkAC4[11] <= 0) {
                    value = CharaInfo_GetKiRefill(fighter);
                    if (Fighter_IsBit(fighter, 0, 0x1000)) {
                        value /= 2;
                    }
                    Fighter_AddKi(fighter, value);
                }
            }
            if (gBattle->setup.mode == 5 && !Fighter_IsBit(fighter, 8, 1)) {
                Fighter_AddKi(fighter, 1000);
            }
            if (Fighter_HasItemFlag(fighter, 0x80000000000)) {
                STATE(fighter)->timer[1]++;
                if (STATE(fighter)->timer[1] >= SECOND) {
                    STATE(fighter)->timer[1] = 0;
                    Fighter_AddKi(fighter, 1000);
                }
            } else if (Fighter_HasItemFlag(fighter, 0x20)) {
                STATE(fighter)->timer[1]++;
                if (STATE(fighter)->timer[1] >= SECOND) {
                    STATE(fighter)->timer[1] = 0;
                    Fighter_AddKi(fighter, 500);
                }
            }
        }
        if (!Fighter_IsBit(fighter, 13, 0x10)) {
            Fighter_AddStock(fighter, CharaInfo_GetStockGain(fighter));
            if (gBattle->setup.mode == 5) {
                Fighter_AddStock(fighter, 3333);
            }
        }
        if ((gFighterSys->flags & FIGHTERS_FLAG_10) && !(CharaInfo_GetFlags38(fighter) & 0x80)) {
            value = Fighter_GetGauge(fighter)->ki - CharaInfo_GetKiRest(fighter);
            if (value > 1000) {
                value = 1000;
            }
            if (value > 0 && Fighter_GetGauge(fighter)->maxPower == 0) {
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
    Fighter_CountSkillTimes(fighter);
    fighter->powerUp -= 200;
    min = Fighter_HasMaxPowerSkill(fighter, 0) ? 50000 : 0;
    if (fighter->unkAC4[8] > 0 && min < fighter->unkAC4[8]) {
        min = fighter->unkAC4[8];
    }
    if (fighter->powerUp < min) {
        fighter->powerUp = min;
    }
    if (!(gBattle->setup.flags & 1)) {
        fighter->switchGauge += (s32)(100000.0f / (CharaInfo_GetSwitchTime(fighter) * 30.0f));
        if (gBattle->setup.mode == 4 || gBattle->setup.mode == 5) {
            fighter->switchGauge += 1111;
        }
        if (fighter->switchGauge > KI_UNIT) {
            fighter->switchGauge = KI_UNIT;
        }
    }
    if ((gBattle->setup.mode == 4 || gBattle->setup.mode == 5) && !Fighter_IsBit(fighter, 6, 4)) {
        Fighter_AddHealth(fighter, 200);
    }
    if (!Fighter_IsDown(fighter)) {
        if (Fighter_HasItemFlag(fighter, 0x10)) {
            STATE(fighter)->timer[0]++;
            if (STATE(fighter)->timer[0] >= SECOND) {
                STATE(fighter)->timer[0] = 0;
                Fighter_AddHealth(fighter, 100);
            }
        } else if (Fighter_HasItemFlag(fighter, 8)) {
            STATE(fighter)->timer[0]++;
            if (STATE(fighter)->timer[0] >= SECOND * 3) {
                STATE(fighter)->timer[0] = 0;
                Fighter_AddHealth(fighter, 100);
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

        if (i == fighter->curMember) {
            continue;
        }
        member = Fighter_GetMember(fighter, i);
        gauge = &member->gauge;
        if (gauge->health <= 0) {
            continue;
        }
        if ((member->itemFlags & 0x200000000) && STATE(fighter)->timer[3] == 0) {
            gauge->health += 100;
            if (gauge->health > gauge->healthMax) {
                gauge->health = gauge->healthMax;
            }
        }
        if ((member->itemFlags & 0x400000000) && STATE(fighter)->timer[4] == 0) {
            gauge->kiToAdd += 1000;
            if (gauge->kiToAdd > KI_UNIT) {
                gauge->kiToAdd = KI_UNIT;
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
        FighterState_Split(next, &next, &subState);
        Fighter_OnStateBegin(fighter, next);
        Fighter_TakeMotionTurn(fighter);
        FighterView_EndFlight(fighter);
        STATE(fighter)->nextState = NO_STATE;
        STATE(fighter)->state = next;
        STATE(fighter)->subState = subState;
        STATE(fighter)->oldState[STATE(fighter)->oldStateNum] = state;
        STATE(fighter)->oldStateNum++;
        if (STATE(fighter)->oldStateNum >= STATES_KEPT) {
            STATE(fighter)->oldStateNum = 0;
        }
        memset(STATE(fighter)->step, 0, 0x20);
        STATE(fighter)->chargeRate = 0;
        STATE(fighter)->unkA1C = 0;
        STATE(fighter)->cancelButton = 0;
        STATE(fighter)->unkA44 = 0;
        STATE(fighter)->unkA48 = 0.0f;
        STATE(fighter)->unkA4C = 0;
        Fighter_SetBit(fighter, 0, 0x80, 1);
        Fighter_SetBit(fighter, 5, 6, 0);
        Fighter_SetBit(fighter, 2, 0x70, 0);
        Fighter_TakeAskedAngles(fighter);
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
                Fighter_ReplaceMotion(fighter, fighter->nextMotion);
            }
        } else if (Fighter_IsBit(fighter, 2, 0x40)) {
            if (fighter->mixMotion >= 0) {
                Fighter_UseMixMotion(fighter);
            }
        }
        Fighter_SetBit(fighter, 0, 0x80, 0);
    }
    if (Fighter_IsBit(fighter, 2, 8)) {
        CharaMotion_StartBlend(fighter->chara, fighter->blendTime);
        Fighter_SetBit(fighter, 2, 8, 0);
        fighter->blendTime = 0.0f;
        CHARA(fighter)->motionTime -= CHARA(fighter)->motionStep;
        if (CHARA(fighter)->motionTime < 0.0f) {
            CHARA(fighter)->motionTime = 0.0f;
        }
    }
    STATE(fighter)->isKept = 0;
    Fighter_SetBit(fighter, 1, 0x1C000, 0);
    Fighter_OnStateUpdate(fighter);
    if (gFighterStates[Fighter_GetState(fighter)].update != NULL) {
        gFighterStates[Fighter_GetState(fighter)].update(fighter);
    }
    STATE(fighter)->stateTime++;
    Fighter_ApplyPush(fighter);
    Fighter_UpdateHover(fighter);
    Fighter_CountTimes(fighter);
    if (Fighter_IsBit(fighter, 5, 0x20)) {
        sceVu0AddVector(PLACE(fighter)->pos, PLACE(fighter)->pos, fighter->unkBE0);
    }
    if (!Fighter_IsBit(fighter, 5, 2)) {
        Fighter_SetBit(fighter, 5, 8, 0);
    }
    Fighter_UpdateGauges(fighter);
    Fighter_TakeItems(fighter);
    if (Side_BreaksObjects(fighter->side)) {
        if (fighter->chara->contact.unk4[0] & 0x80) {
            Fighter_TakeHealth(fighter, 300, 0);
        }
        if (fighter->chara->contact.unk4[0] & 0x100) {
            Fighter_TakeHealth(fighter, 1000, 0);
        }
        if (fighter->chara->contact.unk4[0] & 0x200) {
            Fighter_TakeHealth(fighter, 1600, 0);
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
        if (CharaInfo_GetSize(fighter) == 4) {
            func_001FA380(fighter, func_001FA370(fighter) * 2.0f);
        } else {
            func_001FA380(fighter, func_001FA370(fighter) * 3.0f);
        }
    }
    if (STATE(fighter)->cancelButton >= 0 && !FighterPad_IsHeld(fighter, STATE(fighter)->cancelButton)) {
        STATE(fighter)->cancelButton = -1;
    }
    Fighter_UpdateMoveBits(fighter);
    CharaMotion_UpdateMarks(fighter->chara);
    if (!(gBattle->setup.flags & 1) && !Fighter_IsBit(fighter, 9, 0x8000000) && Fighter_CountLiving(fighter) >= 3) {
        if (FighterPad_IsHeld(fighter, 7) && FighterPad_IsPressed(fighter, 14)) {
            Fighter_ChoosePrevMember(fighter);
            Fighter_SetBit(fighter, 15, 0x200000, 1);
        }
        if (FighterPad_IsHeld(fighter, 7) && FighterPad_IsPressed(fighter, 15)) {
            Fighter_ChooseNextMember(fighter);
            Fighter_SetBit(fighter, 15, 0x400000, 1);
        }
    }
}
