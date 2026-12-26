#include "common.h"
#include "battle/battle_scene.h"
#include "battle/shot.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/*
 * The attacks of the fighters. Each fighter has slots for them (the first two for energy balls, the others for
 * techniques); a slot holds the settings from the attack's file and the task that belongs to it all the time.
 * Firing creates a second task below that one.
 */

#define SHOT_FILE_NUM 5
#define SHOT_FPS 30.0f
#define SHOT_KIND_NUM 375

#define SHOT_KIND_DEFAULT 0x11

#define SHOT_ATTR_1 0x10000
#define SHOT_ATTR_2 0x20000
#define SHOT_ATTR_3 0x40000

typedef struct {
    s32 side;
    s32 unk4;
} ShotCharParam;

typedef struct {
    ShotSlot slot[SHOT_SLOT_NUM];
    ShotState state[SHOT_SLOT_NUM]; /* 0x1E0 */
    EftGroup *group; /* 0x258 */
    EftTask *task;
    s32 curSlot; /* 0x260 */
    u8 unk264[0xC];
} ShotChar; /* 0x270 */

typedef struct {
    EftGroup *group;
    ShotChar *chara;
    s32 num;
} ShotWork; /* 0xC */

typedef struct {
    EftClass *slotClass;
    EftClass *fireClass;
    void *unk8;
} ShotKind; /* 0xC */

void *EftHeap_Alloc(s32 heap, s32 size);
void EftHeap_Free(s32 heap, void *ptr);
void EftHeap_Reset(s32 heap);
void EftHeap_SetCur(s32 heap);
s32 EftHeap_GetCur(void);
s32 ShotEvent_Get(s32 id);
EftTask *ShotEvent_Start(ShotSlot *slot, s32 holdTime, s32 fireTime);
s32 EftDemo_GetSide(void);
void EftTask_DeleteGroup(EftTask *task);
void EftTask_Free(EftTask *task);
u32 *Side_GetShotFile(s32 side, s32 idx);
s32 Side_HasMotionMark(s32 side, u64 mask);
s32 Side_GetMarkNodes(s32 side, u64 mask);
s32 Side_GetMarkNode(s32 side, u64 mask);
s32 Side_IsUsingBlast(s32 side);
s32 Side_IsUsingSkill(s32 side);
void Side_EndFire(s32 side);
void Side_EndFollow(s32 side);

extern EftClass gShotNullSlotClass, gShotNullClass, gShotLinkSlotClass, gShotLinkClass, gShotVolleySlotClass;
extern EftClass gShotVolleyClass, gShotBallSlotClass, gShotBallClass, gShotRingSlotClass, gShotRingClass;
extern EftClass gShotRushSlotClass, gShotRushClass, gShotEchoSlotClass, gShotEchoClass, gShotStickSlotClass;
extern EftClass gShotStickClass, gShotFanSlotClass, gShotFanClass, gShotBurstSlotClass, gShotBurstClass;
extern EftClass gShotLobSlotClass, gShotLobClass, gShotRopeSlotClass, gShotRopeClass, gShotCineSlotClass;
extern EftClass gShotCineClass, gShotTwinSlotClass, gShotTwinClass, gShotRowSlotClass, gShotRowClass;
extern EftClass gShotSweepSlotClass, gShotSweepClass, gShotGatherSlotClass, gShotGatherClass, gShotPressSlotClass, gShotPressClass;
extern EftClass gShotOrbsSlotClass, gShotOrbsClass, gShotFlashSlotClass, gShotFlashClass, gShotThrowSlotClass, gShotThrowClass, gShotThrow2SlotClass, gShotThrow2Class;
extern EftClass gShotRelaySlotClass, gShotRelayClass, gShotModelSlotClass, gShotModelClass, gShotStaySlotClass, gShotStayClass, gShotPropSlotClass, gShotPropClass;
extern EftClass gShotTimedSlotClass, gShotTimedClass, gShotTossSlotClass, gShotTossClass, gShotToss2SlotClass, gShotToss2Class, gShotSalvoSlotClass, gShotSalvoClass;
extern EftClass gShotSurroundSlotClass, gShotSurroundClass, gShotShowSlotClass, gShotShowClass, gShotMainSlotClass, gShotMainClass, gShotHandSlotClass, gShotHandClass;
extern EftClass gShotDebrisSlotClass, gShotDebrisClass, gShotPieceSlotClass, gShotPieceClass, gShotSceneSlotClass, gShotSceneClass, gShotBeamsSlotClass, gShotBeamsClass;
extern EftClass gShotSplitSlotClass, gShotSplitClass, gShotGrabSlotClass, gShotGrabClass, gShotFallSlotClass, gShotFallClass, gShotStabSlotClass, gShotStabClass;
extern EftClass gShotOrbitSlotClass, gShotOrbitClass, gShotShakeSlotClass, gShotShakeClass, gShotEventMainClass, gShotStreamSlotClass, gShotStreamClass, gShotDropSlotClass;
extern EftClass gShotDropClass;

void Shot_Init(EftTask *task, void *param);
void Shot_Term(EftTask *task);
void Shot_Update(EftTask *task);
void ShotChar_Init(EftTask *task, void *param);
void ShotChar_Term(EftTask *task);
void ShotChar_Update(EftTask *task);

EftClass gShotClass = { Shot_Update, Shot_Init, Shot_Term };
EftClass gShotCharClass = { ShotChar_Update, ShotChar_Init, ShotChar_Term };
ShotKind gShotKind[SHOT_KIND_NUM] = {
    { &gShotNullSlotClass, &gShotNullClass }, { &gShotMainSlotClass, &gShotMainClass }, { &gShotEchoSlotClass, &gShotEchoClass },
    { &gShotEchoSlotClass, &gShotEchoClass }, { &gShotEchoSlotClass, &gShotEchoClass }, { &gShotShakeSlotClass, &gShotShakeClass },
    { &gShotShakeSlotClass, &gShotShakeClass }, { &gShotEchoSlotClass, &gShotEchoClass }, { &gShotEchoSlotClass, &gShotEchoClass },
    { &gShotLobSlotClass, &gShotLobClass }, { &gShotNullSlotClass, &gShotNullClass }, { &gShotMainSlotClass, &gShotMainClass },
    { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass },
    { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass },
    { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass },
    { &gShotNullSlotClass, &gShotNullClass }, { &gShotMainSlotClass, &gShotMainClass }, { &gShotNullSlotClass, &gShotNullClass },
    { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass },
    { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass },
    { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass },
    { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass },
    { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass },
    { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass },
    { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass },
    { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass },
    { &gShotNullSlotClass, &gShotNullClass }, { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass },
    { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass },
    { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass },
    { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass },
    { &gShotMainSlotClass, &gShotMainClass }, { &gShotSalvoSlotClass, &gShotSalvoClass }, { &gShotSceneSlotClass, &gShotSceneClass },
    { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass },
    { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass },
    { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass },
    { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass },
    { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass },
    { &gShotMainSlotClass, &gShotMainClass }, { &gShotStreamSlotClass, &gShotStreamClass }, { &gShotMainSlotClass, &gShotMainClass },
    { &gShotBallSlotClass, &gShotBallClass }, { &gShotMainSlotClass, &gShotMainClass }, { &gShotRushSlotClass, &gShotRushClass },
    { &gShotBurstSlotClass, &gShotBurstClass }, { &gShotTossSlotClass, &gShotTossClass },
    { &gShotNullSlotClass, &gShotNullClass }, { &gShotThrow2SlotClass, &gShotThrow2Class }, { &gShotSplitSlotClass, &gShotSplitClass },
    { &gShotRushSlotClass, &gShotRushClass }, { &gShotRushSlotClass, &gShotRushClass },
    { &gShotRushSlotClass, &gShotRushClass }, { &gShotRushSlotClass, &gShotRushClass },
    { &gShotRushSlotClass, &gShotRushClass }, { &gShotRushSlotClass, &gShotRushClass },
    { &gShotRushSlotClass, &gShotRushClass }, { &gShotRushSlotClass, &gShotRushClass }, { &gShotSceneSlotClass, &gShotSceneClass },
    { &gShotSceneSlotClass, &gShotSceneClass }, { &gShotNullSlotClass, &gShotNullClass }, { &gShotSceneSlotClass, &gShotSceneClass },
    { &gShotHandSlotClass, &gShotHandClass }, { &gShotSceneSlotClass, &gShotSceneClass }, { &gShotSceneSlotClass, &gShotSceneClass },
    { &gShotPieceSlotClass, &gShotPieceClass }, { &gShotPieceSlotClass, &gShotPieceClass }, { &gShotRopeSlotClass, &gShotRopeClass },
    { &gShotRopeSlotClass, &gShotRopeClass }, { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass },
    { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass },
    { &gShotRushSlotClass, &gShotRushClass }, { &gShotMainSlotClass, &gShotMainClass }, { &gShotSceneSlotClass, &gShotSceneClass },
    { &gShotSceneSlotClass, &gShotSceneClass }, { &gShotStreamSlotClass, &gShotStreamClass }, { &gShotMainSlotClass, &gShotMainClass },
    { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass },
    { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass },
    { &gShotSalvoSlotClass, &gShotSalvoClass }, { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass },
    { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass },
    { &gShotMainSlotClass, &gShotMainClass }, { &gShotSceneSlotClass, &gShotSceneClass }, { &gShotGatherSlotClass, &gShotGatherClass },
    { &gShotNullSlotClass, &gShotNullClass }, { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass },
    { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass },
    { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass }, { &gShotBallSlotClass, &gShotBallClass },
    { &gShotMainSlotClass, &gShotMainClass }, { &gShotSurroundSlotClass, &gShotSurroundClass }, { &gShotOrbsSlotClass, &gShotOrbsClass },
    { &gShotOrbsSlotClass, &gShotOrbsClass }, { &gShotNullSlotClass, &gShotNullClass }, { &gShotRushSlotClass, &gShotRushClass },
    { &gShotSceneSlotClass, &gShotSceneClass }, { &gShotTwinSlotClass, &gShotTwinClass }, { &gShotSceneSlotClass, &gShotSceneClass },
    { &gShotSceneSlotClass, &gShotSceneClass }, { &gShotSceneSlotClass, &gShotSceneClass }, { &gShotSceneSlotClass, &gShotSceneClass },
    { &gShotSceneSlotClass, &gShotSceneClass }, { &gShotSceneSlotClass, &gShotSceneClass }, { &gShotSceneSlotClass, &gShotSceneClass },
    { &gShotSceneSlotClass, &gShotSceneClass }, { &gShotSceneSlotClass, &gShotSceneClass }, { &gShotSceneSlotClass, &gShotSceneClass },
    { &gShotSceneSlotClass, &gShotSceneClass }, { &gShotSceneSlotClass, &gShotSceneClass }, { &gShotSceneSlotClass, &gShotSceneClass },
    { &gShotSceneSlotClass, &gShotSceneClass }, { &gShotDropSlotClass, &gShotDropClass }, { &gShotNullSlotClass, &gShotNullClass },
    { &gShotBeamsSlotClass, &gShotBeamsClass }, { &gShotLinkSlotClass, &gShotLinkClass }, { &gShotRelaySlotClass, &gShotRelayClass },
    { &gShotStabSlotClass, &gShotStabClass }, { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass },
    { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass },
    { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass },
    { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass },
    { &gShotPropSlotClass, &gShotPropClass }, { &gShotSceneSlotClass, &gShotSceneClass }, { &gShotSceneSlotClass, &gShotSceneClass },
    { &gShotMainSlotClass, &gShotMainClass }, { &gShotEchoSlotClass, &gShotEchoClass }, { &gShotEchoSlotClass, &gShotEchoClass },
    { &gShotEchoSlotClass, &gShotEchoClass }, { &gShotShakeSlotClass, &gShotShakeClass }, { &gShotNullSlotClass, &gShotNullClass },
    { &gShotMainSlotClass, &gShotMainClass }, { &gShotNullSlotClass, &gShotNullClass }, { &gShotMainSlotClass, &gShotMainClass },
    { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass }, { &gShotNullSlotClass, &gShotNullClass },
    { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass },
    { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass },
    { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass },
    { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass },
    { &gShotMainSlotClass, &gShotMainClass }, { &gShotGatherSlotClass, &gShotGatherClass }, { &gShotMainSlotClass, &gShotMainClass },
    { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass },
    { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass }, { &gShotStaySlotClass, &gShotStayClass },
    { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass },
    { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass },
    { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass },
    { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass },
    { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass },
    { &gShotMainSlotClass, &gShotMainClass }, { &gShotRushSlotClass, &gShotRushClass }, { &gShotFlashSlotClass, &gShotFlashClass },
    { &gShotRushSlotClass, &gShotRushClass }, { &gShotRushSlotClass, &gShotRushClass },
    { &gShotRushSlotClass, &gShotRushClass }, { &gShotRushSlotClass, &gShotRushClass },
    { &gShotRushSlotClass, &gShotRushClass }, { &gShotRushSlotClass, &gShotRushClass }, { &gShotToss2SlotClass, &gShotToss2Class },
    { &gShotRushSlotClass, &gShotRushClass }, { &gShotNullSlotClass, &gShotNullClass }, { &gShotStreamSlotClass, &gShotStreamClass },
    { &gShotStreamSlotClass, &gShotStreamClass }, { &gShotRushSlotClass, &gShotRushClass }, { &gShotRushSlotClass, &gShotRushClass },
    { &gShotRushSlotClass, &gShotRushClass }, { &gShotVolleySlotClass, &gShotVolleyClass },
    { &gShotRingSlotClass, &gShotRingClass }, { &gShotRushSlotClass, &gShotRushClass },
    { &gShotRushSlotClass, &gShotRushClass }, { &gShotRushSlotClass, &gShotRushClass },
    { &gShotRushSlotClass, &gShotRushClass }, { &gShotFanSlotClass, &gShotFanClass }, { &gShotTossSlotClass, &gShotTossClass },
    { &gShotTossSlotClass, &gShotTossClass }, { &gShotRushSlotClass, &gShotRushClass }, { &gShotRushSlotClass, &gShotRushClass },
    { &gShotRowSlotClass, &gShotRowClass }, { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass },
    { &gShotRowSlotClass, &gShotRowClass }, { &gShotOrbitSlotClass, &gShotOrbitClass }, { &gShotModelSlotClass, &gShotModelClass },
    { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass }, { &gShotDebrisSlotClass, &gShotDebrisClass },
    { &gShotSweepSlotClass, &gShotSweepClass }, { &gShotSweepSlotClass, &gShotSweepClass },
    { &gShotSweepSlotClass, &gShotSweepClass }, { &gShotSweepSlotClass, &gShotSweepClass },
    { &gShotMainSlotClass, &gShotMainClass }, { &gShotThrowSlotClass, &gShotThrowClass }, { &gShotMainSlotClass, &gShotMainClass },
    { &gShotSceneSlotClass, &gShotSceneClass }, { &gShotSceneSlotClass, &gShotSceneClass }, { &gShotSceneSlotClass, &gShotSceneClass },
    { &gShotSceneSlotClass, &gShotSceneClass }, { &gShotSceneSlotClass, &gShotSceneClass }, { &gShotSceneSlotClass, &gShotSceneClass },
    { &gShotSceneSlotClass, &gShotSceneClass }, { &gShotSceneSlotClass, &gShotSceneClass }, { &gShotSceneSlotClass, &gShotSceneClass },
    { &gShotSceneSlotClass, &gShotSceneClass }, { &gShotSceneSlotClass, &gShotSceneClass }, { &gShotSceneSlotClass, &gShotSceneClass },
    { &gShotSceneSlotClass, &gShotSceneClass }, { &gShotSceneSlotClass, &gShotSceneClass }, { &gShotSceneSlotClass, &gShotSceneClass },
    { &gShotSceneSlotClass, &gShotSceneClass }, { &gShotSceneSlotClass, &gShotSceneClass }, { &gShotSceneSlotClass, &gShotSceneClass },
    { &gShotSceneSlotClass, &gShotSceneClass }, { &gShotSceneSlotClass, &gShotSceneClass }, { &gShotSceneSlotClass, &gShotSceneClass },
    { &gShotSceneSlotClass, &gShotSceneClass }, { &gShotSceneSlotClass, &gShotSceneClass }, { &gShotSceneSlotClass, &gShotSceneClass },
    { &gShotSceneSlotClass, &gShotSceneClass }, { &gShotSceneSlotClass, &gShotSceneClass }, { &gShotSceneSlotClass, &gShotSceneClass },
    { &gShotSceneSlotClass, &gShotSceneClass }, { &gShotSceneSlotClass, &gShotSceneClass }, { &gShotSceneSlotClass, &gShotSceneClass },
    { &gShotSceneSlotClass, &gShotSceneClass }, { &gShotSceneSlotClass, &gShotSceneClass }, { &gShotSceneSlotClass, &gShotSceneClass },
    { &gShotSceneSlotClass, &gShotSceneClass }, { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass },
    { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass },
    { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass },
    { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass },
    { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass },
    { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass },
    { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass }, { &gShotStreamSlotClass, &gShotStreamClass },
    { &gShotRushSlotClass, &gShotRushClass }, { &gShotMainSlotClass, &gShotMainClass }, { &gShotRowSlotClass, &gShotRowClass },
    { &gShotRowSlotClass, &gShotRowClass }, { &gShotMainSlotClass, &gShotMainClass }, { &gShotGrabSlotClass, &gShotGrabClass },
    { &gShotStickSlotClass, &gShotStickClass }, { &gShotMainSlotClass, &gShotMainClass },
    { &gShotRushSlotClass, &gShotRushClass }, { &gShotSweepSlotClass, &gShotSweepClass },
    { &gShotSweepSlotClass, &gShotSweepClass }, { &gShotSceneSlotClass, &gShotSceneClass }, { &gShotBeamsSlotClass, &gShotBeamsClass },
    { &gShotSceneSlotClass, &gShotSceneClass }, { &gShotSceneSlotClass, &gShotSceneClass }, { &gShotSceneSlotClass, &gShotSceneClass },
    { &gShotSceneSlotClass, &gShotSceneClass }, { &gShotSceneSlotClass, &gShotSceneClass }, { &gShotLinkSlotClass, &gShotLinkClass },
    { &gShotSceneSlotClass, &gShotSceneClass }, { &gShotNullSlotClass, &gShotNullClass }, { &gShotSceneSlotClass, &gShotSceneClass },
    { &gShotSceneSlotClass, &gShotSceneClass }, { &gShotSceneSlotClass, &gShotSceneClass }, { &gShotSceneSlotClass, &gShotSceneClass },
    { &gShotSceneSlotClass, &gShotSceneClass }, { &gShotSceneSlotClass, &gShotSceneClass }, { &gShotCineSlotClass, &gShotCineClass },
    { &gShotBeamsSlotClass, &gShotBeamsClass }, { &gShotBeamsSlotClass, &gShotBeamsClass }, { &gShotMainSlotClass, &gShotMainClass },
    { &gShotNullSlotClass, &gShotNullClass }, { &gShotNullSlotClass, &gShotNullClass },
    { &gShotNullSlotClass, &gShotNullClass }, { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass },
    { &gShotMainSlotClass, &gShotMainClass }, { &gShotMainSlotClass, &gShotMainClass }, { &gShotPressSlotClass, &gShotPressClass },
    { &gShotTimedSlotClass, &gShotTimedClass }, { &gShotTimedSlotClass, &gShotTimedClass }, { &gShotFallSlotClass, &gShotFallClass },
    { &gShotFallSlotClass, &gShotFallClass }, { &gShotShowSlotClass, &gShotShowClass },
};
ShotWork *gShot = NULL;
extern u32 *gShotFile[7][SHOT_SLOT_NUM];

u64 Shot_GetAttrMask(s32 bits) {
    u64 mask = 0;

    if (bits & 2) {
        mask |= 0x200;
    }
    if (bits & 4) {
        mask |= 0x400;
    }
    if (bits & 8) {
        mask |= 0x800;
    }
    if (bits & 0x10) {
        mask |= 0x1000;
    }
    if (bits & 0x20) {
        mask |= 0x2000;
    }
    if (bits & 0x40) {
        mask |= 0x4000;
    }
    return mask;
}

s32 Shot_TestBits(s32 id, s32 bits) {
    return (ShotEvent_Get(id) & bits) != 0;
}

s32 Shot_GetAttrValue(s32 side, s32 bits) {
    u64 mask = Shot_GetAttrMask(bits);

    if (Side_HasMotionMark(side, mask)) {
        return Side_GetMarkNodes(side, mask);
    }
    return 0;
}

s32 Shot_GetAttrKind(s32 side, s32 bits) {
    s32 idx = Shot_GetCurSlot(side);
    u64 mask;

    if (idx < 0) {
        return SHOT_KIND_DEFAULT;
    }
    if (Shot_HasTwoAttrs(side, bits)) {
        return SHOT_KIND_DEFAULT;
    }
    if (Shot_IsSlotFlag2000(side, idx)) {
        return 0x36;
    }
    mask = Shot_GetAttrMask(bits);
    if (Side_HasMotionMark(side, mask)) {
        return Side_GetMarkNode(side, mask);
    }
    return 0;
}

s32 Shot_IsSlotFlag2000(s32 side, s32 idx) {
    ShotChar *chara = &gShot->chara[side];
    ShotSlot *slot = &chara->slot[idx];

    if (slot->def->flags & 0x2000) {
        return 1;
    }
    return 0;
}

s32 Shot_HasTwoAttrs(s32 side, s32 bits) {
    s32 value = Shot_GetAttrValue(side, bits);
    s32 num = 0;

    if (value & SHOT_ATTR_2) {
        num++;
    }
    if (value & SHOT_ATTR_1) {
        num++;
    }
    if (value & SHOT_ATTR_3) {
        num++;
    }
    if (num >= 2) {
        return 1;
    }
    return 0;
}

s32 Shot_GetAttrPair(s32 side, s32 bits, s32 *kindA, s32 *kindB) {
    s32 value = Shot_GetAttrValue(side, bits);

    *kindA = SHOT_KIND_DEFAULT;
    *kindB = SHOT_KIND_DEFAULT;
    if (!(value & (SHOT_ATTR_1 | SHOT_ATTR_2 | SHOT_ATTR_3))) {
        return 0;
    }
    if (value & SHOT_ATTR_2) {
        *kindA = 0x2D;
    }
    if (value & SHOT_ATTR_1) {
        *kindB = 0x1F;
    }
    if (value & SHOT_ATTR_3) {
        if (value & SHOT_ATTR_2) {
            *kindB = 0x36;
        }
        if (value & SHOT_ATTR_1) {
            *kindA = 0x36;
        }
    }
    return 1;
}

void Shot_SetHeldFlagA(s32 side) {
    Side_EndFire(side);
}

void Shot_SetHeldFlagB(s32 side) {
    Side_EndFollow(side);
}

void Shot_Request(ShotRequest *req) {
    ShotSlot_Fire(req);
}

void Shot_Stub(s32 size) {
}

void Shot_SetCurSlot(s32 side, s32 idx) {
    ShotChar *chara = &gShot->chara[side];

    chara->curSlot = idx;
}

s32 Shot_GetCurSlot(s32 side) {
    ShotChar *chara = &gShot->chara[side];

    return chara->curSlot;
}

void Shot_Init(EftTask *task, void *param) {
    s32 size;

    EftHeap_SetCur(3);
    gShot = EftHeap_Alloc(EftHeap_GetCur(), sizeof(ShotWork));
    memset(gShot, 0, sizeof(ShotWork));
    gShot->num = BtlScene_GetCharCount();
    size = gShot->num * sizeof(ShotChar);
    gShot->chara = EftHeap_Alloc(EftHeap_GetCur(), size);
    memset(gShot->chara, 0, size);
    gShot->group = EftTask_MakeGroup(task, gShot->num + 1, 0);
    EftTask_Add(gShot->group, &gShotEventMainClass, NULL);
    {
        ShotCharParam first = { 0, 0 };
        ShotCharParam second = { 1, 0 };

        ShotChar *chara;

        chara = &gShot->chara[0];
        chara->task = EftTask_Add(gShot->group, &gShotCharClass, &first);
        chara = &gShot->chara[1];
        chara->task = EftTask_Add(gShot->group, &gShotCharClass, &second);
    }
}

void Shot_Term(EftTask *task) {
    s32 i;

    EftHeap_SetCur(3);
    EftHeap_Free(EftHeap_GetCur(), gShot->chara);
    EftHeap_Free(EftHeap_GetCur(), gShot);
    gShot = NULL;
    EftHeap_Reset(3);
    EftHeap_Reset(4);
    EftHeap_Reset(5);
    for (i = 0; i < SHOT_FILE_NUM; i++) {
        ShotFile_Set(0, i, NULL);
        ShotFile_Set(1, i, NULL);
    }
}

void Shot_Update(EftTask *task) {
}

void ShotChar_Init(EftTask *task, void *param_) {
    ShotCharParam *param = param_;
    ShotChar *chara = &gShot->chara[param->side];
    s32 i;

    task->state = param->side;
    ShotChar_SetHeap(param->side);
    chara->group = EftTask_MakeGroup(task, SHOT_SLOT_NUM, 0x2000);
    for (i = 0; i < SHOT_FILE_NUM; i++) {
        if (ShotSlot_Init(param->side, i, ShotFile_Get(param->side, i))) {
            ShotSlot_Start(param->side, i);
        }
    }
}

void ShotChar_Term(EftTask *task) {
    ShotChar_ResetHeap(task->state);
}

void ShotChar_Update(EftTask *task) {
    ShotChar *chara;
    s32 i;

    if (BtlScene_IsWholeScreen()) {
        return;
    }
    for (i = 0; i < gShot->num; i++) {
        chara = &gShot->chara[i];
        if (!Side_IsUsingBlast(i) && !Side_IsUsingSkill(i)) {
            chara->curSlot = -1;
        }
    }
}

void ShotChar_SetHeap(s32 side) {
    EftHeap_SetCur(side == 0 ? 4 : 5);
}

void ShotChar_ResetHeap(s32 side) {
    EftHeap_Reset(side == 0 ? 4 : 5);
}

s32 ShotSlot_Init(s32 side, s32 idx, u32 *file) {
    ShotChar *chara = &gShot->chara[side];
    ShotSlot *slot = &chara->slot[idx];
    ShotDef *def;
    ShotState *state;

    memset(slot, 0, sizeof(ShotSlot));
    state = &chara->state[idx];
    if (file == NULL) {
        return 0;
    }
    slot->state = state;
    slot->file = file;
    def = (ShotDef *)(file + (file[1] >> 2));
    if ((s32)(file[2] - file[1]) <= 0) {
        slot->file = NULL;
        return 0;
    }
    slot->def = def;
    if (def->unk18 != 0.0f) {
        def->unk18 = def->unk18 / SHOT_FPS;
    }
    return 1;
}

ShotSlot *ShotSlot_Get(s32 side, s32 idx) {
    ShotChar *chara = &gShot->chara[side];

    return &chara->slot[idx];
}

void ShotSlot_Start(s32 side, s32 idx) {
    ShotChar *chara = &gShot->chara[side];
    ShotSlot *slot = &chara->slot[idx];
    EftClass *cls;

    if (slot->file != NULL) {
        cls = gShotKind[slot->def->kind].slotClass;
        if (cls != NULL) {
            slot->task = EftTask_Add(chara->group, cls, slot);
        }
    }
}

void ShotChar_StopSlots(s32 side) {
    ShotSlot *slot = gShot->chara[side].slot;
    s32 i;

    for (i = 0; i < SHOT_SLOT_NUM; i++, slot++) {
        if (slot->task != NULL) {
            EftTask_DeleteGroup(slot->task);
            EftTask_Free(slot->task);
            slot->task = NULL;
        }
    }
}

void ShotSlot_Fire(ShotRequest *req) {
    ShotSlot *slot = ShotSlot_Get(req->side, req->slot);
    EftClass *cls;
    EftTask *task;
    f32 frame;

    if (slot == NULL) {
        return;
    }
    task = slot->task;
    cls = gShotKind[slot->def->kind].fireClass;
    if (cls == NULL) {
        return;
    }
    slot->req = *req;
    slot->state->time = req->time * SHOT_FPS;
    slot->state->size = req->size;
    slot->state->speed = req->speed;
    slot->state->unk10 = req->unk18;
    slot->def->unk18 = req->unk18;
    if (slot->def->unk4 == 0) {
        slot->state->time = 60;
    }
    slot->unk40 = 0;
    frame = ShotSlot_GetFrame(slot);
    Shot_SetCurSlot(req->side, req->slot);
    if (BtlScene_IsWholeScreen()) {
        slot->req.side = EftDemo_GetSide();
    }
    ShotEvent_Start(slot, frame, slot->state->time);
    EftTask_Add(task->group, cls, slot);
}

void ShotChar_Stop(s32 side) {
    ShotChar *chara = &gShot->chara[side];

    if (chara->task != NULL) {
        BtlScene_Reset(side == 0 ? 2 : 3);
        ShotChar_SetHeap(side);
        EftTask_Free(chara->task);
        chara->task = NULL;
    }
}

void ShotChar_Start(s32 side) {
    ShotChar *chara = &gShot->chara[side];

    if (chara->task == NULL) {
        ShotCharParam param = { side, 0 };

        chara->task = EftTask_Add(gShot->group, &gShotCharClass, &param);
    }
}

/* The picture of the fighter's motion in which the attack leaves (guess). */
f32 ShotSlot_GetFrame(ShotSlot *slot) {
    f32 frame = 0.85f * SHOT_FPS;

    if (slot->def == NULL) {
        return frame;
    }
    switch (slot->def->unk4) {
    case 0:
        break;
    case 1:
        if (slot->def->unk8 == 4) {
            frame = 0.8f * SHOT_FPS;
        }
        break;
    case 2:
        if (slot->def->unk8 == 4) {
            frame = 0.8f * SHOT_FPS;
        } else {
            frame = 1.3f * SHOT_FPS;
        }
        if (slot->def->kind == 0x85) {
            frame = 0.7f * SHOT_FPS;
        }
        if (slot->def->kind == 0xB6) {
            frame = 0.0f;
        }
        break;
    }
    if (slot->def->kind == 0x83) {
        frame = 1.0f * SHOT_FPS;
    }
    return frame;
}

void ShotFile_Clear(void) {
    s32 i;
    s32 j;

    for (i = 0; i < 7; i++) {
        for (j = 0; j < SHOT_SLOT_NUM; j++) {
            gShotFile[i][j] = NULL;
        }
    }
}

u32 *ShotFile_Get(s32 side, s32 idx) {
    if (BtlScene_IsWholeScreen()) {
        return gShotFile[side][idx];
    }
    return Side_GetShotFile(side, idx);
}

void ShotFile_Set(s32 side, s32 idx, u32 *file) {
    if (BtlScene_IsWholeScreen()) {
        gShotFile[side][idx] = file;
    }
}
