#include "common.h"
#include "battle/scene_model.h"
#include "game/demo.h"
#include "game/gsc.h"
#include "game/gsc_arg.h"
#include "game/story.h"
#include "gfx/stage.h"
#include "screen/map_info.h"
#include "sys/adx.h"
#include "sys/lib.h"
#include "sys/pad.h"
#include "sys/sound.h"

/*
 * The commands of the story's scripts. Each is a function (GscFunc) that is called when the command starts, in every
 * picture until it is over, for drawing, and at its end. `isOver` is what it returns. The option 'w' lets the script go
 * on only when the command is over.
 */

#define TO_RADIANS(degrees) ((degrees) / 180.0f * 3.1415927f)
#define TO_TIME(seconds) ((s32)((seconds) * 300.0f))

#define DEMO_FADE_SPRITE 31  /* the picture becomes one colour */
#define DEMO_CLEAR_SPRITE 32 /* and is seen again */
#define DEMO_DARK_SPRITE 33

#define VOICE_LANGUAGE 0x13F6 /* the voices of the second language lie behind those of the first */
#define VOICE_OVER 3          /* Voice_GetStat (guess) */
#define BGM_OVER 5            /* Bgm_GetStat (guess) */
#define BGM_FIRST 0x3E1F

#define VOICE_ITEM 0x854
#define VOICE_ZENI 0x852

s32 Aura_Command(s32 side, s32 command);
s32 BodySpark_Start(s32 side, u8 kind);
void EftDemo_AddRings(s32 side);
void EftDemo_AddShock(s32 side);
void EftDemo_AddSwirl(s32 side);
void EftDemo_Fire(s32 side, s32 idx);
void EftDemo_StartLines(s32 side);
void EftDemo_StopLines(void);
s32 PowerFx_StartScene(s32 side);
void PowerFx_BurstScene(s32 side);
void SolarFlare_StartScene(s32 side);
void SolarFlare_EndScene(void);
void VanishFx_Begin(s32 side);
void VanishFx_Finish(s32 side);

void SceneCam_Load(u16 id);
void SceneCam_FinishLoad(void);
void SceneCam_Play(s32 idx, s32 stays);
void SceneCam_Stop(void);
void SceneCam_Follow(u16 idx);
s32 SceneCam_IsOver(void);
s32 SceneCam_Shake(f32 time);
void SceneCam_SetFixed(f32 *pos, f32 *angle);
void SceneCam_GetFixed(f32 *pos, f32 *angle);

void SceneModel_LoadFile(u16 idx, s32 fileId, s32 motionId);
void SceneModel_Start(u16 desc, u16 idx);
void SceneModel_LineUp(void);
void SceneModel_SetDraw2B(u16 idx, u8 isOn);
void SceneModel_SetDraw10(u16 idx, u8 isOn);
void SceneModel_SetDraw80(u16 idx);
void SceneModel_SetDraw4000000(u16 idx);
void SceneModel_SetDraw10000000(u16 idx, s32 isOn);
void SceneModel_SetLightKind(u16 idx, s32 kind);
void SceneModel_SetPos(u16 idx, f32 *pos);
void SceneModel_SetAngle(u16 idx, f32 *angle);
void SceneModel_Play(u16 idx, s32 motion, s32 mode);
void SceneModel_SetMotionMode(u16 idx, s32 mode);
s32 SceneModel_IsMoving(u16 idx);
void SceneModel_SetFace(u16 idx, s32 kind);
void SceneModel_SetFace2(u16 idx, s32 kind);
void SceneModel_SetFixedFace(u16 idx, s32 kind);

void ItemWish_Start(s32 num);
void ItemWish_Step(void);
s32 ItemWish_IsOver(void);
void ItemWish_Draw(void);

void StageFile_GetView(s32 idx, f32 *pos, f32 *angle);
void StageFile_Request(s32 id);
void StageFile_Start(void);
void StageFile_GetStoryView(f32 *pos, f32 *angle); /* a place by what the player has done last */
void StageFile_GetRandomView(f32 *pos, f32 *angle); /* one of six places at random */

void StoryItem_SetFound(s32 item);
s32 StoryItem_IsFound(s32 item, s32 num);
void Story_SetCamFree(u8 isFree);
s32 StorySound_FindFile(s32 stage);
void StoryWindows_HideHelp(void);
void StoryWindows_ShowMapButton(void);
void StoryWindows_HideMapButton(void);

void Bgm_FadeOut(void);
s32 Bgm_GetStat(void);
void Voice_Play(s32 id, s32 volume);
void Voice_Stop(void);
s32 Voice_GetStat(void);
void Voice2_Play(s32 id, s32 volume);
void Voice2_Stop(void);

#define PLAY_VOICE(voice) Voice_Play((gSaveData->flags & 1) ? (voice) + VOICE_LANGUAGE : (voice), 0)

/* The camera's recordings. */

u8 DemoCmd_LoadCam(u32 call, void *arg) {
    if (call == GSC_CALL_START) {
        SceneCam_Load(Gsc_GetInt());
    }
    return 1;
}

u8 DemoCmd_FinishCam(u32 call, void *arg) {
    if (call == GSC_CALL_START) {
        SceneCam_FinishLoad();
    }
    return 1;
}

/* How many of each option are done. */
typedef struct {
    s8 shake;
    s8 line;
    s8 start;
    s8 stop;
    s8 light;
    s8 fadeOut;
    s8 fadeIn;
    s8 show;
    s8 sound; /* 8 */
    s8 voice;
    s8 voiceStop;
    s8 shade;
    s8 fixedFace; /* 0xC */
    s8 face;
    s8 unkE;
    s8 unkF;
    s32 voiceTime; /* 0x10 */
    s32 isVoiceOver;
    s32 lineVoice; /* 0x18: negative: none */
} CmdPlayCam; /* 0x1C */

/* The options of this command have a time (30 are a second); each is done once when it has come. */
#define IS_DUE(letter, num) (Gsc_FindOption(letter, num) && time >= Gsc_GetInt() * 10)

/* Plays a recording of the camera, and with it all that happens in the scene. */
u8 DemoCmd_PlayCam(u32 call, void *arg) {
    CmdPlayCam *work = arg;
    u8 isOver = 0;
    s32 num;
    s32 kind;
    s32 side;

    switch (call) {
    case GSC_CALL_START: {
        s32 idx;

        memset(work, 0, sizeof(CmdPlayCam));
        work->lineVoice = -1;
        idx = Gsc_GetInt();
        SceneCam_Play(idx, !Gsc_HasOption('S'));
        if (!Gsc_HasOption('w')) {
            isOver = 1;
        }
        break;
    }
    case GSC_CALL_STEP: {
        s32 time = Gsc_GetCurTime();
        s32 isAgain;

        do {
            isAgain = 0;
            if (IS_DUE('j', work->shake)) {
                SceneCam_Shake(Gsc_GetFloat());
                work->shake++;
                isAgain = 1;
            }
            if (IS_DUE('m', work->line)) {
                DemoLine *line;

                num = Demo_GetLineNum();
                if (num > 0) {
                    Demo_HideLine(num - 1);
                }
                Demo_StepLine(num, 0);
                line = Demo_AddLine();
                work->voiceTime = 0;
                work->lineVoice = -1;
                work->isVoiceOver = 0;
                if (line->voice >= 0) {
                    work->lineVoice = line->voice;
                    PLAY_VOICE(line->voice);
                    if (line->model >= 0 && line->mood >= 0) {
                        SceneModel_SetFace2(line->model, line->mood);
                    }
                    if (line->picture >= 0 && line->face >= 0) {
                        SceneModel_SetFace2(line->picture, line->face);
                    }
                }
                work->line++;
                isAgain = 1;
            }
            if (IS_DUE('e', work->start)) {
                kind = Gsc_GetInt();
                side = Gsc_GetInt();
                switch (kind) {
                case -1:
                    EftDemo_Fire(side, 0);
                    break;
                case -2:
                    EftDemo_Fire(side, 1);
                    break;
                case 1:
                    PowerFx_StartScene(side);
                    break;
                case 2:
                    BodySpark_Start(side, 0);
                    break;
                case 3:
                    SolarFlare_StartScene(side);
                    break;
                case 4:
                    VanishFx_Begin(side);
                    break;
                case 5:
                    EftDemo_AddRings(side);
                    break;
                case 6:
                    EftDemo_AddShock(side);
                    break;
                case 7:
                    EftDemo_StartLines(side);
                    break;
                case 8:
                    EftDemo_AddSwirl(side);
                    break;
                case 0:
                    Aura_Command(side, 0);
                    switch (Gsc_GetInt()) {
                    case 0:
                        break;
                    case 1:
                        Aura_Command(side, 2);
                        break;
                    case 2:
                        Aura_Command(side, 4);
                        break;
                    }
                    break;
                }
                work->start++;
                isAgain = 1;
            }
            if (IS_DUE('E', work->stop)) {
                kind = Gsc_GetInt();
                side = Gsc_GetInt();
                switch (kind) {
                case 0:
                    Aura_Command(side, 7);
                    break;
                case 1:
                    PowerFx_BurstScene(side);
                    break;
                case 2:
                    BodySpark_Start(side, 1);
                    break;
                case 3:
                    SolarFlare_EndScene();
                    break;
                case 4:
                    VanishFx_Finish(side);
                    break;
                case 5:
                    EftDemo_AddRings(side);
                    break;
                case 6:
                    EftDemo_AddShock(side);
                    break;
                case 7:
                    EftDemo_StopLines();
                    break;
                case 8:
                    break;
                }
                work->stop++;
                isAgain = 1;
            }
            if (IS_DUE('s', work->light)) {
                u16 model = Gsc_GetInt();

                SceneModel_SetLightKind(model, Gsc_GetInt());
                work->light++;
                isAgain = 1;
            }
            if (IS_DUE('f', work->fadeOut)) {
                DemoSprite *sprite;

                Demo_GetSprite(DEMO_CLEAR_SPRITE)->isUsed = 0;
                sprite = Demo_SetBox(DEMO_FADE_SPRITE, 14, 0, 0, 512, 448, 255, 255, 255, 0, 0);
                sprite->fadeLen = TO_TIME(Gsc_GetFloat());
                sprite->fade = DEMO_FADE_OUT;
                work->fadeOut++;
                isAgain = 1;
            }
            if (IS_DUE('F', work->fadeIn)) {
                DemoSprite *sprite;

                Demo_GetSprite(DEMO_FADE_SPRITE)->isUsed = 0;
                sprite = Demo_SetBox(DEMO_CLEAR_SPRITE, 14, 0, 0, 512, 448, 255, 255, 255, 0, 0);
                sprite->fadeLen = TO_TIME(Gsc_GetFloat());
                sprite->fade = DEMO_FADE_IN;
                work->fadeIn++;
                isAgain = 1;
            }
            if (IS_DUE('c', work->show)) {
                u16 model = Gsc_GetInt();

                SceneModel_SetDraw2B(model, Gsc_GetInt());
                work->show++;
                isAgain = 1;
            }
            if (Gsc_FindOption('v', work->voice)) {
                s32 start = Gsc_GetInt() - 10; /* a voice needs some time until it is heard */

                if (start < 0) {
                    start = 0;
                }
                if (time >= start * 10) {
                    Voice2_Play(Gsc_GetInt(), 0);
                    work->voice++;
                    isAgain = 1;
                }
            }
            if (IS_DUE('V', work->voiceStop)) {
                Voice2_Stop();
                work->voiceStop++;
                isAgain = 1;
            }
            if (IS_DUE('x', work->sound)) {
                Sound_Play(1, Gsc_GetInt(), 0x40, 0x40, 0);
                work->sound++;
                isAgain = 1;
            }
            if (IS_DUE('y', work->fixedFace)) {
                u16 model = Gsc_GetInt();

                SceneModel_SetFixedFace(model, Gsc_GetInt());
                work->fixedFace++;
                isAgain = 1;
            }
            if (IS_DUE('z', work->face)) {
                u16 model = Gsc_GetInt();

                SceneModel_SetFace(model, 0);
                SceneModel_SetFace(model, Gsc_GetInt());
                work->face++;
                isAgain = 1;
            }
            if (IS_DUE('p', work->unkE)) {
                work->unkE++;
                isAgain = 1;
            }
            if (IS_DUE('P', work->unkF)) {
                work->unkF++;
                isAgain = 1;
            }
            if (IS_DUE('g', work->shade)) {
                s32 model;

                model = Gsc_GetInt();
                Demo_SetShade(model, 1, Gsc_GetFloat());
                work->shade++;
                isAgain = 1;
            }
        } while (isAgain);

        /* the line stays for two seconds after its voice */
        if (work->lineVoice >= 0) {
            if (Voice_GetStat() == VOICE_OVER) {
                work->isVoiceOver = 1;
            } else {
                if (work->isVoiceOver && work->voiceTime >= 600) {
                    num = Demo_GetLineNum();
                    if (num > 0) {
                        Demo_HideLine(num - 1);
                    }
                    work->voiceTime = 0;
                    work->lineVoice = -1;
                }
                work->voiceTime += 10;
            }
        }
        if (SceneCam_IsOver()) {
            isOver = 1;
        }
        break;
    }
    case GSC_CALL_END:
        num = Demo_GetLineNum();
        if (num > 0) {
            Demo_HideLine(num - 1);
        }
        break;
    }
    return isOver;
}

u8 DemoCmd_StopCam(u32 call, void *arg) {
    if (call == GSC_CALL_START) {
        SceneCam_Stop();
    }
    return 1;
}

/* Puts the camera to a place, with option 'l' in so many seconds. */
u8 DemoCmd_SetCam(u32 call, void *arg) {
    DemoCam *cam = &gDemo.cam;
    u8 isOver = 0;

    switch (call) {
    case GSC_CALL_START: {
        VuVec pos;
        VuVec angle;

        pos[0] = Gsc_GetFloat();
        pos[1] = Gsc_GetFloat();
        pos[2] = Gsc_GetFloat();
        angle[0] = TO_RADIANS(Gsc_GetFloat());
        angle[1] = TO_RADIANS(Gsc_GetFloat());
        angle[2] = TO_RADIANS(Gsc_GetFloat());
        cam->isOn = 0;
        cam->time = 0;
        cam->idx = 0;
        if (Gsc_HasOption('l')) {
            VuVec oldPos;
            VuVec oldAngle;
            f32 time;
            s32 i;

            for (i = 0; i < DEMO_CAM_POINTS; i++) {
                cam->point[i].isUsed = 0;
            }
            time = Gsc_GetFloat();
            SceneCam_GetFixed(oldPos, oldAngle);
            sceVu0CopyVector(cam->point[0].pos, oldPos);
            sceVu0CopyVector(cam->point[0].angle, oldAngle);
            cam->point[0].isUsed = 1;
            cam->point[0].time = 0.0f;
            sceVu0CopyVector(cam->point[1].pos, pos);
            sceVu0CopyVector(cam->point[1].angle, angle);
            cam->point[1].isUsed = 1;
            cam->point[1].time = time;
            cam->isOn = 1;
        } else {
            SceneCam_SetFixed(pos, angle);
            isOver = 1;
        }
        if (!Gsc_HasOption('w')) {
            isOver = 1;
        }
        break;
    }
    case GSC_CALL_STEP:
        isOver = cam->isOn == 0;
        break;
    case GSC_CALL_END:
        break;
    }
    return isOver;
}

/* Moves the camera through several places. */
u8 DemoCmd_MoveCam(u32 call, void *arg) {
    DemoCam *cam = &gDemo.cam;
    u8 isOver = 0;

    switch (call) {
    case GSC_CALL_START: {
        s32 i;

        cam->isOn = 0;
        cam->time = 0;
        cam->idx = 0;
        for (i = 0; i < DEMO_CAM_POINTS; i++) {
            cam->point[i].isUsed = 0;
        }
        if (Gsc_HasOption('l')) {
            VuVec pos;
            VuVec angle;
            VuVec oldPos;
            VuVec oldAngle;

            SceneCam_GetFixed(oldPos, oldAngle);
            sceVu0CopyVector(cam->point[0].pos, oldPos);
            sceVu0CopyVector(cam->point[0].angle, oldAngle);
            cam->point[0].isUsed = 1;
            cam->point[0].time = 0.0f;
            for (i = 0; Gsc_FindOption('l', i) && i < DEMO_CAM_POINTS - 1; i++) {
                DemoCamPoint *point = &cam->point[i + 1];
                f32 time = Gsc_GetFloat();

                pos[0] = Gsc_GetFloat();
                pos[1] = Gsc_GetFloat();
                pos[2] = Gsc_GetFloat();
                angle[0] = TO_RADIANS(Gsc_GetFloat());
                angle[1] = TO_RADIANS(Gsc_GetFloat());
                angle[2] = TO_RADIANS(Gsc_GetFloat());
                sceVu0CopyVector(point->pos, pos);
                sceVu0CopyVector(point->angle, angle);
                point->isUsed = 1;
                point->time = time;
            }
            cam->isOn = 1;
        }
        if (!Gsc_HasOption('w')) {
            isOver = 1;
        }
        break;
    }
    case GSC_CALL_STEP:
        isOver = cam->isOn == 0;
        break;
    case GSC_CALL_END:
        break;
    }
    return isOver;
}

u8 DemoCmd_SetPlaces(u32 call, void *arg) {
    if (call == GSC_CALL_START) {
        VuVec pos;
        VuVec angle;
        s32 i;

        for (i = 0; Gsc_FindOption('p', i); i++) {
            pos[0] = Gsc_GetFloat();
            pos[1] = Gsc_GetFloat();
            pos[2] = Gsc_GetFloat();
            angle[0] = TO_RADIANS(Gsc_GetFloat());
            angle[1] = TO_RADIANS(Gsc_GetFloat());
            angle[2] = TO_RADIANS(Gsc_GetFloat());
            Demo_SetPlace(i, pos, angle);
        }
    }
    return 1;
}

u8 DemoCmd_SetCamPlace(u32 call, void *arg) {
    if (call == GSC_CALL_START) {
        VuVec pos;
        VuVec angle;
        s32 idx = Gsc_GetInt();

        if (idx >= 0) {
            Demo_GetPlace(idx, pos, angle);
            SceneCam_SetFixed(pos, angle);
        }
    }
    return 1;
}

u8 DemoCmd_FollowCam(u32 call, void *arg) {
    if (call == GSC_CALL_START) {
        SceneCam_Follow(Gsc_GetInt());
    }
    return 1;
}

u8 DemoCmd_ShakeCam(u32 call, void *arg) {
    if (call == GSC_CALL_START) {
        SceneCam_Shake(Gsc_GetFloat());
    }
    return 1;
}

u8 DemoCmd_FreeCam(u32 call, void *arg) {
    if (call == GSC_CALL_START) {
        Story_SetCamFree(1);
    }
    return 1;
}

u8 DemoCmd_HoldCam(u32 call, void *arg) {
    if (call == GSC_CALL_START) {
        Story_SetCamFree(0);
    }
    return 1;
}

/* The models. */

u8 DemoCmd_LoadModel(u32 call, void *arg) {
    if (call == GSC_CALL_START) {
        s32 idx = Gsc_GetInt();
        s32 file = Gsc_GetInt();
        s32 motionFile = Gsc_GetInt();

        if (idx >= 0) {
            if (idx == 0) {
                gStory.run.voiceChara = file;
            }
            SceneModel_LoadFile(idx, file, motionFile);
        }
    }
    return 1;
}

u8 DemoCmd_LineUp(u32 call, void *arg) {
    if (call == GSC_CALL_START) {
        SceneModel_LineUp();
    }
    return 1;
}

u8 DemoCmd_StartModel(u32 call, void *arg) {
    StoryScene *scene = &gStory.scene;

    if (call == GSC_CALL_START) {
        VuVec pos;
        VuVec angle;
        s32 isThere = 1;
        s32 idx = Gsc_GetInt();
        s32 desc = Gsc_GetInt();
        s32 item;
        s32 num;

        Gsc_HasOption('z');
        item = Gsc_GetIntOr(1000);
        num = Gsc_GetIntOr(1001);
        /* not if that character is the player's */
        if (Gsc_HasOption('f')) {
            s32 chara = Gsc_GetInt();
            s32 i;

            for (i = 0; i < 5; i++) {
                if (scene->own[i].unk0 == chara) {
                    isThere = 0;
                    break;
                }
            }
        }
        if (idx >= 0 && !StoryItem_IsFound(item, num) && isThere) {
            u16 model = idx;

            SceneModel_Start(desc, model);
            if (Gsc_HasOption('P')) {
                s32 place = Gsc_GetInt();

                switch (place) {
                case 0x21:
                case 0x22:
                    StageFile_GetRandomView(pos, angle);
                    SceneModel_SetPos(model, pos);
                    SceneModel_SetAngle(model, angle);
                    break;
                case 0x20:
                    StageFile_GetStoryView(pos, angle);
                    SceneModel_SetPos(model, pos);
                    SceneModel_SetAngle(model, angle);
                    break;
                default:
                    StageFile_GetView(place, pos, angle);
                    SceneModel_SetPos(model, pos);
                    SceneModel_SetAngle(model, angle);
                    break;
                }
            }
            if (Gsc_HasOption('p')) {
                pos[0] = Gsc_GetFloat();
                pos[1] = Gsc_GetFloat();
                pos[2] = Gsc_GetFloat();
                pos[3] = 1.0f;
                SceneModel_SetPos(model, pos);
            }
            if (Gsc_HasOption('r')) {
                angle[0] = TO_RADIANS(Gsc_GetFloat());
                angle[1] = TO_RADIANS(Gsc_GetFloat());
                angle[2] = TO_RADIANS(Gsc_GetFloat());
                angle[3] = 1.0f;
                SceneModel_SetAngle(model, angle);
            }
            if (Gsc_HasOption('m')) {
                s32 motion = Gsc_GetInt();
                s32 mode = Gsc_GetInt();

                SceneModel_Play(model, motion, mode + 1);
            }
            if (Gsc_HasOption('d')) {
                SceneModel_SetDraw2B(model, 0);
            }
            if (Gsc_HasOption('s')) {
                SceneModel_SetDraw10(model, 0);
            }
            Gsc_HasOption('H');
            if (Gsc_HasOption('t')) {
                SceneModel_SetDraw10000000(model, 1);
            }
            if (Gsc_HasOption('a')) {
                Demo_SetValue(idx, Gsc_GetInt());
            } else {
                Demo_SetValue(idx, -1000);
            }
            if (Gsc_HasOption('e')) {
                SceneModel_SetDraw4000000(model);
            }
            if (Gsc_HasOption('g')) {
                Demo_SetShade(idx, 1, Gsc_GetFloat());
            } else {
                Demo_SetShade(idx, 0, 0.0f);
            }
        }
    }
    return 1;
}

u8 DemoCmd_ShowModel(u32 call, void *arg) {
    if (call == GSC_CALL_START) {
        s32 idx = Gsc_GetInt();

        if (idx >= 0) {
            SceneModel_SetDraw2B(idx, Gsc_GetInt());
        }
    }
    return 1;
}

u8 DemoCmd_SetModelPos(u32 call, void *arg) {
    if (call == GSC_CALL_START) {
        VuVec pos;
        s32 idx = Gsc_GetInt();

        if (idx >= 0) {
            pos[0] = Gsc_GetFloat();
            pos[1] = Gsc_GetFloat();
            pos[2] = Gsc_GetFloat();
            pos[3] = 1.0f;
            SceneModel_SetPos(idx, pos);
        }
    }
    return 1;
}

u8 DemoCmd_SetModelAngle(u32 call, void *arg) {
    if (call == GSC_CALL_START) {
        VuVec angle;
        s32 idx = Gsc_GetInt();

        if (idx >= 0) {
            angle[0] = TO_RADIANS(Gsc_GetFloat());
            angle[1] = TO_RADIANS(Gsc_GetFloat());
            angle[2] = TO_RADIANS(Gsc_GetFloat());
            angle[3] = 1.0f;
            SceneModel_SetAngle(idx, angle);
        }
    }
    return 1;
}

u8 DemoCmd_SetModelDraw10(u32 call, void *arg) {
    if (call == GSC_CALL_START) {
        u16 idx = Gsc_GetInt();

        SceneModel_SetDraw10(idx, Gsc_GetInt());
    }
    return 1;
}

u8 DemoCmd_SetModelLight(u32 call, void *arg) {
    if (call == GSC_CALL_START) {
        u16 idx = Gsc_GetInt();

        SceneModel_SetLightKind(idx, Gsc_GetInt());
    }
    return 1;
}

u8 DemoCmd_SetModelDraw10000000(u32 call, void *arg) {
    if (call == GSC_CALL_START) {
        u16 idx = Gsc_GetInt();

        SceneModel_SetDraw10000000(idx, Gsc_GetInt());
    }
    return 1;
}

u8 DemoCmd_SetModelDraw80(u32 call, void *arg) {
    if (call == GSC_CALL_START) {
        s32 idx = Gsc_GetInt();

        if (idx >= 0) {
            SceneModel_SetDraw80(idx);
        }
    }
    return 1;
}

u8 DemoCmd_PlaceModel(u32 call, void *arg) {
    if (call == GSC_CALL_START) {
        VuVec pos;
        VuVec angle;
        s32 idx = Gsc_GetInt();

        if (idx >= 0) {
            u16 model = idx;

            pos[0] = Gsc_GetFloat();
            pos[1] = Gsc_GetFloat();
            pos[2] = Gsc_GetFloat();
            pos[3] = 1.0f;
            angle[0] = TO_RADIANS(Gsc_GetFloat());
            angle[1] = TO_RADIANS(Gsc_GetFloat());
            angle[2] = TO_RADIANS(Gsc_GetFloat());
            angle[3] = 1.0f;
            SceneModel_SetPos(model, pos);
            SceneModel_SetAngle(model, angle);
        }
    }
    return 1;
}

u8 DemoCmd_SetModelFace(u32 call, void *arg) {
    if (call == GSC_CALL_START) {
        s32 idx = Gsc_GetInt();

        if (idx >= 0) {
            SceneModel_SetFace(idx, Gsc_GetInt());
        }
    }
    return 1;
}

u8 DemoCmd_ShadeModel(u32 call, void *arg) {
    if (call == GSC_CALL_START) {
        s32 idx = Gsc_GetInt();

        if (idx >= 0) {
            u8 isOn = Gsc_GetInt();

            Demo_SetShade(idx, isOn, Gsc_GetFloat());
        }
    }
    return 1;
}

/* Plays a motion; option 'l': again and again. */
u8 DemoCmd_PlayMotion(u32 call, void *arg) {
    s32 *work = arg;
    u8 isOver = 0;

    switch (call) {
    case GSC_CALL_START: {
        s32 mode = 1;
        s32 idx = Gsc_GetInt();
        s32 motion = Gsc_GetInt();
        u16 model = idx;

        SceneModel_SetDraw2B(model, 1);
        if (Gsc_HasOption('l')) {
            mode = 2;
            isOver = 1;
        }
        if (!Gsc_HasOption('w')) {
            isOver = 1;
        }
        *work = idx;
        SceneModel_Play(model, motion, mode);
        break;
    }
    case GSC_CALL_STEP:
        isOver = !SceneModel_IsMoving(*work);
        break;
    case GSC_CALL_END:
        break;
    }
    return isOver;
}

u8 DemoCmd_StopMotion(u32 call, void *arg) {
    if (call == GSC_CALL_START) {
        SceneModel_SetMotionMode(Gsc_GetInt(), 0);
    }
    return 1;
}

/* Lets a motion run to its end. */
u8 DemoCmd_EndMotion(u32 call, void *arg) {
    s32 *work = arg;
    u8 isOver = 0;

    switch (call) {
    case GSC_CALL_START: {
        s32 idx = Gsc_GetInt();

        isOver = !Gsc_HasOption('w');
        *work = idx;
        SceneModel_SetMotionMode(idx, 1);
        break;
    }
    case GSC_CALL_STEP:
        isOver = !SceneModel_IsMoving(*work);
        break;
    case GSC_CALL_END:
        break;
    }
    return isOver;
}

/* Effects. */

u8 DemoCmd_LoadEffects(u32 call, void *arg) {
    if (call == GSC_CALL_START) {
        Demo_LoadEffects(Gsc_GetInt());
    }
    return 1;
}

u8 DemoCmd_10001(u32 call, void *arg) {
    return 1;
}

u8 DemoCmd_Fire(u32 call, void *arg) {
    if (call == GSC_CALL_START) {
        s32 idx = Gsc_GetInt();
        s32 side = Gsc_GetInt();

        EftDemo_Fire(side, idx);
    }
    return 1;
}

u8 DemoCmd_10003(u32 call, void *arg) {
    return 1;
}

u8 DemoCmd_StartEffects(u32 call, void *arg) {
    if (call == GSC_CALL_START) {
        if (Gsc_HasOption('a')) {
            s32 side = Gsc_GetInt();

            Aura_Command(side, 0);
            switch (Gsc_GetInt()) {
            case 0:
                break;
            case 1:
                Aura_Command(side, 2);
                break;
            case 2:
                Aura_Command(side, 4);
                break;
            }
        }
        if (Gsc_HasOption('k')) {
            PowerFx_StartScene(Gsc_GetInt());
        }
        if (Gsc_HasOption('t')) {
            BodySpark_Start(Gsc_GetInt(), 0);
        }
        if (Gsc_HasOption('T')) {
            VanishFx_Begin(Gsc_GetInt());
        }
        Gsc_HasOption('f');
    }
    return 1;
}

u8 DemoCmd_StopEffects(u32 call, void *arg) {
    if (call == GSC_CALL_START) {
        if (Gsc_HasOption('a')) {
            Aura_Command(Gsc_GetInt(), 7);
        }
        if (Gsc_HasOption('k')) {
            PowerFx_BurstScene(Gsc_GetInt());
        }
        if (Gsc_HasOption('t')) {
            BodySpark_Start(Gsc_GetInt(), 1);
        }
        if (Gsc_HasOption('T')) {
            VanishFx_Finish(Gsc_GetInt());
        }
        Gsc_HasOption('f');
    }
    return 1;
}

/* The picture fades from or to black (option 'W': white). */

typedef struct {
    s32 time; /* pictures since the end */
    u8 isWaiting;
} CmdFade;

typedef struct {
    u8 r;
    u8 g;
    u8 b;
    u8 a;
} CmdColor;

u8 DemoCmd_FadeOut(u32 call, void *arg) {
    CmdFade *work = arg;
    u8 isOver = 0;

    switch (call) {
    case GSC_CALL_START: {
        s32 layer = 14;
        CmdColor color;
        s8 isWaiting;
        DemoSprite *sprite;

        if (Gsc_HasOption('p')) {
            layer = Gsc_GetInt();
        }
        *(u32 *)&color = 0;
        if (Gsc_HasOption('W')) {
            *(u32 *)&color = 0xFFFFFF;
        }
        Gsc_Rewind();
        sprite = Demo_SetBox(DEMO_FADE_SPRITE, layer, 0, 0, 512, 448, color.r, color.g, color.b, color.a, 0);
        sprite->fadeLen = TO_TIME(Gsc_GetFloat());
        sprite->fade = DEMO_FADE_OUT;
        work->time = 0;
        isWaiting = Gsc_HasOption('w');
        work->isWaiting = isWaiting;
        if (!isWaiting) {
            isOver = 1;
        }
        break;
    }
    case GSC_CALL_STEP:
        if (Demo_GetSprite(DEMO_FADE_SPRITE)->fade == 0) {
            s32 time = work->time;

            isOver = time > 0;
            work->time = time + 1;
        }
        break;
    case GSC_CALL_END:
        if (work->isWaiting) {
            Demo_GetSprite(DEMO_FADE_SPRITE)->isUsed = 0;
        }
        break;
    }
    return isOver;
}

u8 DemoCmd_HideFadeOut(u32 call, void *arg) {
    if (call == GSC_CALL_START) {
        Demo_GetSprite(DEMO_FADE_SPRITE)->isUsed = 0;
    }
    return 1;
}

u8 DemoCmd_FadeIn(u32 call, void *arg) {
    CmdFade *work = arg;
    u8 isOver = 0;

    switch (call) {
    case GSC_CALL_START: {
        s32 layer = 14;
        CmdColor color;
        s8 isWaiting;
        DemoSprite *sprite;

        if (Gsc_HasOption('p')) {
            layer = Gsc_GetInt();
        }
        *(u32 *)&color = 0;
        if (Gsc_HasOption('W')) {
            *(u32 *)&color = 0xFFFFFF;
        }
        Gsc_Rewind();
        sprite = Demo_SetBox(DEMO_CLEAR_SPRITE, layer, 0, 0, 512, 448, color.r, color.g, color.b, color.a, 0);
        sprite->fadeLen = TO_TIME(Gsc_GetFloat());
        sprite->fade = DEMO_FADE_IN;
        work->time = 0;
        isWaiting = Gsc_HasOption('w');
        work->isWaiting = isWaiting;
        if (!isWaiting) {
            isOver = 1;
        }
        break;
    }
    case GSC_CALL_STEP:
        if (Demo_GetSprite(DEMO_CLEAR_SPRITE)->fade == 0) {
            s32 time = work->time;

            isOver = time > 0;
            work->time = time + 1;
        }
        break;
    case GSC_CALL_END:
        if (work->isWaiting) {
            Demo_GetSprite(DEMO_CLEAR_SPRITE)->isUsed = 0;
        }
        break;
    }
    return isOver;
}

u8 DemoCmd_HideFadeIn(u32 call, void *arg) {
    if (call == GSC_CALL_START) {
        Demo_GetSprite(DEMO_CLEAR_SPRITE)->isUsed = 0;
    }
    return 1;
}

u8 DemoCmd_Darken(u32 call, void *arg) {
    if (call == GSC_CALL_START) {
        DemoSprite *sprite = Demo_SetBox(DEMO_DARK_SPRITE, 1, 0, 0, 512, 448, 0, 0, 0, 0x80, 0);

        if (Gsc_GetInt()) {
            sprite->isUsed = 0;
        }
    }
    return 1;
}

/* Items. */

u8 DemoCmd_LoadWish(u32 call, void *arg) {
    if (call == GSC_CALL_START) {
        s32 file = Gsc_GetInt();

        if (file >= 0) {
            Demo_LoadWish(file);
        }
    }
    return 1;
}

u8 DemoCmd_Wish(u32 call, void *arg) {
    u8 isOver = 0;

    switch (call) {
    case GSC_CALL_START:
        ItemWish_Start(Gsc_GetInt());
        break;
    case GSC_CALL_STEP:
        ItemWish_Step();
        if (ItemWish_IsOver()) {
            isOver = 1;
        }
        break;
    case GSC_CALL_DRAW:
        ItemWish_Draw();
        break;
    case GSC_CALL_END:
        break;
    }
    return isOver;
}

/* Shows something found until the cross button is pressed. */
u8 DemoCmd_ShowGift(u32 call, void *arg) {
    s32 *isPressed = arg;
    u8 isOver = 0;

    switch (call) {
    case GSC_CALL_START: {
        s32 item;
        s32 zeni;

        *isPressed = 0;
        item = Gsc_GetInt();
        zeni = Gsc_GetInt();
        MapInfo_OpenGift(item, zeni);
        isOver = !Gsc_HasOption('w');
        switch (item) {
        case 0x164:
        case 0x165:
        case 0x166:
        case 0x167:
        case 0x168:
        case 0x169:
        case 0x16A:
            Voice2_Play(VOICE_ITEM, 0);
            break;
        case 1000:
            Voice2_Play(VOICE_ZENI, 0);
            break;
        default:
            Voice2_Play(VOICE_ITEM, 0);
            break;
        }
        break;
    }
    case GSC_CALL_STEP:
        if (!*isPressed) {
            if (gPad[0].pressed & PAD_CROSS) {
                *isPressed = 1;
            }
        } else {
            isOver = 1;
        }
        break;
    case GSC_CALL_END:
        MapInfo_CloseGift();
        break;
    }
    return isOver;
}

/* The scene ends with something found. */
u8 DemoCmd_FindItem(u32 call, void *arg) {
    StoryScene *scene = &gStory.scene;

    if (call == GSC_CALL_START) {
        scene->next = 1;
        scene->nextFile = Gsc_GetInt();
        scene->unkC = Gsc_GetInt();
        StoryItem_SetFound(scene->nextFile);
    }
    Gsc_Rewind();
    return DemoCmd_ShowGift(call, arg);
}

/* Texts. */

u8 DemoCmd_LoadTexts(u32 call, void *arg) {
    if (call == GSC_CALL_START) {
        Demo_LoadTexts(Gsc_GetInt());
    }
    return 1;
}

#define COLOR_PART(color, idx) ((u8 *)&(color))[idx]

u8 DemoCmd_SetStyle(u32 call, void *arg) {
    if (call == GSC_CALL_START) {
        DemoStyle *usual = Demo_GetUsualStyle();
        DemoStyle *style = Demo_GetStyle();

        Gsc_HasOption('d');
        style->pos[0][0] = Gsc_GetIntOr(usual->pos[0][0]);
        style->pos[0][1] = Gsc_GetIntOr(usual->pos[0][1]);
        style->pos[1][0] = Gsc_GetIntOr(usual->pos[1][0]);
        style->pos[1][1] = Gsc_GetIntOr(usual->pos[1][1]);
        style->pos[2][0] = Gsc_GetIntOr(usual->pos[2][0]);
        style->pos[2][1] = Gsc_GetIntOr(usual->pos[2][1]);
        Gsc_HasOption('a');
        style->text.scaleX = Gsc_GetFloatOr(usual->text.scaleX);
        style->text.scaleY = Gsc_GetFloatOr(usual->text.scaleY);
        Gsc_HasOption('s');
        style->text.scale = Gsc_GetFloatOr(usual->text.scale);
        Gsc_HasOption('c');
        COLOR_PART(style->text.color, 0) = Gsc_GetIntOr(COLOR_PART(usual->text.color, 0));
        COLOR_PART(style->text.color, 1) = Gsc_GetIntOr(COLOR_PART(usual->text.color, 1));
        COLOR_PART(style->text.color, 2) = Gsc_GetIntOr(COLOR_PART(usual->text.color, 2));
        COLOR_PART(style->text.color, 3) = Gsc_GetIntOr(COLOR_PART(usual->text.color, 3));
        Gsc_HasOption('p');
        style->text.spaceX = Gsc_GetIntOr(usual->text.spaceX);
        style->text.spaceY = Gsc_GetIntOr(usual->text.spaceY);
        Gsc_HasOption('w');
        style->text.align = Gsc_GetIntOr(usual->text.align);
        Gsc_HasOption('T');
        style->text.edge = Gsc_GetIntOr(usual->text.edge);
        Gsc_HasOption('O');
        style->text.edgeX = Gsc_GetIntOr(usual->text.edgeX);
        style->text.edgeY = Gsc_GetIntOr(usual->text.edgeY);
        Gsc_HasOption('C');
        COLOR_PART(style->text.edgeColor, 0) = Gsc_GetIntOr(COLOR_PART(usual->text.edgeColor, 0));
        COLOR_PART(style->text.edgeColor, 1) = Gsc_GetIntOr(COLOR_PART(usual->text.edgeColor, 1));
        COLOR_PART(style->text.edgeColor, 2) = Gsc_GetIntOr(COLOR_PART(usual->text.edgeColor, 2));
        COLOR_PART(style->text.edgeColor, 3) = Gsc_GetIntOr(COLOR_PART(usual->text.edgeColor, 3));
    }
    return 1;
}

u8 DemoCmd_HideLines(u32 call, void *arg) {
    if (call == GSC_CALL_START) {
        DemoLine *line = gDemo.line;
        s32 i;

        for (i = 0; i < DEMO_LINES; i++, line++) {
            line->isShown = 0;
        }
    }
    return 1;
}

u8 DemoCmd_SetLines(u32 call, void *arg) {
    if (call == GSC_CALL_START) {
        s32 i;

        for (i = 0; Gsc_FindOption('d', i); i++) {
            s32 text = Gsc_GetInt();

            if (text >= 0) {
                s32 window = Gsc_GetInt();
                s32 picture = Gsc_GetInt();
                s32 face = Gsc_GetInt();
                s32 side = Gsc_GetInt();
                s32 voice = Gsc_GetInt();
                s32 mood = Gsc_GetInt();
                s32 model = Gsc_GetInt();

                Demo_SetLine(i, text, window, picture, face, side, voice, mood, model);
            }
        }
    }
    return 1;
}

typedef struct {
    s32 line;
    s32 model; /* negative: none */
    s32 voice; /* negative: none */
    s32 voiceTime;
    u8 isVoiceOver; /* 0x10 */
    s32 isPressed;
    u8 isHidden; /* 0x18: at the end */
    u8 isSame;   /* the face is there already */
} CmdTalk; /* 0x1C */

/* Shows the next line until the cross button is pressed. */
u8 DemoCmd_Talk(u32 call, void *arg) {
    CmdTalk *work = arg;
    u8 isOver = 0;

    switch (call) {
    case GSC_CALL_START: {
        DemoLine *line;
        s32 voice;

        if (Gsc_HasOption('s')) {
            Demo_SetLineNum(Gsc_GetInt());
        }
        work->line = Demo_GetLineNum();
        work->model = -1;
        work->voice = -1;
        work->isPressed = 0;
        work->isSame = 0;
        line = Demo_AddLine();
        gStory.scene.unk30C = work->line;
        work->isHidden = !Gsc_HasOption('n');
        voice = line->voice;
        if (voice >= 0) {
            work->voice = voice;
            work->voiceTime = 0;
            work->isVoiceOver = 0;
            PLAY_VOICE(voice);
        }
        if (line->mood >= 0 && line->model >= 0) {
            work->model = line->model;
            SceneModel_SetFace(work->model, line->mood);
        }
        if (gDemo.lastPicture != -1 && gDemo.lastPicture == line->picture && gDemo.lastSide == line->side) {
            work->isSame = 1;
        }
        break;
    }
    case GSC_CALL_STEP:
        if (!work->isPressed) {
            s32 time = Gsc_GetCurTime();

            if (Demo_StepLine(work->line, work->isSame ? time + 37 : time)) {
                if (gPad[0].pressed & PAD_CROSS) {
                    work->isPressed++;
                }
            }
        } else {
            isOver = 1;
        }
        if (work->model >= 0 && work->voice >= 0) {
            if (Voice_GetStat() == VOICE_OVER) {
                work->isVoiceOver = 1;
            } else {
                if (work->isVoiceOver && work->voiceTime >= 150) {
                    work->voice = -1;
                    SceneModel_SetFace(work->model, 0);
                }
                work->voiceTime += 10;
            }
        }
        break;
    case GSC_CALL_END:
        if (work->isHidden) {
            Demo_HideLine(work->line);
        }
        if (work->model >= 0) {
            SceneModel_SetFace(work->model, 0);
        }
        Voice_Stop();
        break;
    }
    return isOver;
}

typedef struct {
    s32 line;
    s32 isPressed;
    u8 isHidden;
    s32 first; /* 0xC */
} CmdTalkMore; /* 0x10 */

/* Shows the next line below those from `first` on. */
u8 DemoCmd_TalkMore(u32 call, void *arg) {
    CmdTalkMore *work = arg;
    u8 isOver = 0;
    s32 i;

    switch (call) {
    case GSC_CALL_START: {
        DemoLine *line;
        s32 row;

        work->line = Demo_GetLineNum();
        work->isPressed = 0;
        line = Demo_AddLine();
        gStory.scene.unk30C = work->line;
        work->isHidden = !Gsc_HasOption('n');
        Gsc_HasOption('s');
        work->first = Gsc_GetIntOr(0);
        if (line->voice >= 0) {
            PLAY_VOICE(line->voice);
        }
        row = 0;
        for (i = work->first; i <= work->line; i++) {
            TextStyle *style;
            DemoLine *shown;

            Demo_StepLine(i, 0);
            shown = Demo_GetLine(i);
            style = &shown->style.text;
            shown->style.pos[2][1] += (f32)row * ((f32)(Text_GetLineHeight() + style->spaceY) * (style->scaleY * style->scale));
            row += Text_CountLines(Demo_GetText(i)) + 1;
        }
        break;
    }
    case GSC_CALL_STEP:
        if (!work->isPressed) {
            if (gPad[0].pressed & PAD_CROSS) {
                work->isPressed = 1;
            }
        } else {
            isOver = 1;
        }
        break;
    case GSC_CALL_END:
        if (work->isHidden) {
    
            for (i = 0; i <= work->line; i++) {
                Demo_HideLine(i);
            }
        }
        break;
    }
    return isOver;
}

u8 DemoCmd_13007(u32 call, void *arg) {
    return 1;
}

/* Shows a text that stands in the script itself. */
u8 DemoCmd_ShowText(u32 call, void *arg) {
    s32 *isPressed = arg;
    u8 isOver = 0;

    switch (call) {
    case GSC_CALL_START:
        *isPressed = 0;
        break;
    case GSC_CALL_STEP:
        if (!*isPressed) {
            if (gPad[0].pressed & PAD_CROSS) {
                *isPressed = 1;
            }
        } else {
            isOver = 1;
        }
        break;
    case GSC_CALL_DRAW: {
        DemoStyle *style = Demo_GetStyle();
        u32 *text;

        Text_PushStyle();
        Text_SetStyle(&style->text);
        text = Gsc_GetText();
        Text_PrintAt(style->pos[2][0], style->pos[2][1], text);
        Text_PopStyle();
        break;
    }
    case GSC_CALL_END:
        break;
    }
    return isOver;
}

u8 DemoCmd_LoadPicture(u32 call, void *arg) {
    if (call == GSC_CALL_START) {
        s32 idx = Gsc_GetInt();

        if (idx >= 0) {
            Demo_LoadPicture(idx, Gsc_GetInt());
        }
    }
    return 1;
}

u8 DemoCmd_LoadWindowTex(u32 call, void *arg) {
    if (call == GSC_CALL_START) {
        s32 file = Gsc_GetInt();

        if (file >= 0) {
            Demo_LoadWindowTex(file);
        }
    }
    return 1;
}

/* The stage. */

u8 DemoCmd_LoadStage(u32 call, void *arg) {
    if (call == GSC_CALL_START) {
        s32 stage = Gsc_GetInt();

        StageFile_Request(stage);
        gStory.run.sound = StorySound_FindFile(stage);
    }
    return 1;
}

u8 DemoCmd_StartStage(u32 call, void *arg) {
    if (call == GSC_CALL_START) {
        StageFile_Start();
    }
    return 1;
}

/* Music and sounds. */

u8 DemoCmd_PlayBgm(u32 call, void *arg) {
    if (call == GSC_CALL_START) {
        gDemo.bgm = Gsc_GetInt() + BGM_FIRST;
        Bgm_Play(gDemo.bgm);
    }
    return 1;
}

u8 DemoCmd_StopBgm(u32 call, void *arg) {
    u8 isOver = 0;

    switch (call) {
    case GSC_CALL_START:
        Bgm_FadeOut();
        if (!Gsc_HasOption('w')) {
            isOver = 1;
        }
        break;
    case GSC_CALL_STEP:
        isOver = Bgm_GetStat() == BGM_OVER;
        break;
    case GSC_CALL_END:
        break;
    }
    return isOver;
}

u8 DemoCmd_PlaySound(u32 call, void *arg) {
    if (call == GSC_CALL_START) {
        Sound_Play(1, Gsc_GetInt(), 0x40, 0x40, 0);
    }
    return 1;
}

u8 DemoCmd_PlayVoice(u32 call, void *arg) {
    if (call == GSC_CALL_START) {
        Voice2_Play(Gsc_GetInt(), 0);
    }
    return 1;
}

/* Waiting. */

typedef struct {
    s32 isPressed;
    s32 button;
} CmdWaitButton;

u8 DemoCmd_WaitButton(u32 call, void *arg) {
    CmdWaitButton *work = arg;
    u8 isOver = 0;

    switch (call) {
    case GSC_CALL_START:
        work->button = Gsc_GetInt();
        work->isPressed = 0;
        break;
    case GSC_CALL_STEP:
        if (!work->isPressed) {
            s32 pressed = gPad[0].pressed;
            s32 button = 1 << work->button;

            if (pressed & button) {
                work->isPressed = 1;
            }
        } else {
            isOver = 1;
        }
        break;
    case GSC_CALL_END:
        break;
    }
    return isOver;
}

u8 DemoCmd_17002(u32 call, void *arg) {
    return 1;
}

u8 DemoCmd_17003(u32 call, void *arg) {
    return 1;
}

u8 DemoCmd_WaitTime(u32 call, void *arg) {
    u8 isOver = 0;

    if (call == GSC_CALL_STEP) {
        s32 time = Gsc_GetCurTime();

        if (time >= TO_TIME(Gsc_GetFloat())) {
            isOver = 1;
        }
    }
    return isOver;
}

/* Runs another part of the script. */
u8 DemoCmd_RunPart(u32 call, void *arg) {
    s32 *thread = arg;
    u8 isOver = 0;

    switch (call) {
    case GSC_CALL_START:
        *thread = Gsc_StartHere(Gsc_GetInt());
        break;
    case GSC_CALL_STEP:
        isOver = !Gsc_IsRunning(*thread);
        break;
    case GSC_CALL_END:
        break;
    }
    return isOver;
}

/* How the story goes on. */

u8 DemoCmd_SetPointFile(u32 call, void *arg) {
    StoryScene *scene = &gStory.scene;

    if (call == GSC_CALL_START) {
        scene->pointFile = Gsc_GetInt();
        if (Gsc_HasOption('o')) {
            scene->isMainPoint = 1;
        }
    }
    return 1;
}

u8 DemoCmd_SetRetry(u32 call, void *arg) {
    StoryScene *scene = &gStory.scene;

    if (call == GSC_CALL_START) {
        scene->retryKind = Gsc_GetInt();
        scene->retryFile = Gsc_GetInt();
        scene->retryNext = Gsc_GetInt();
    }
    return 1;
}

u8 DemoCmd_SetNext4(u32 call, void *arg) {
    StoryScene *scene = &gStory.scene;

    if (call == GSC_CALL_START) {
        scene->next = 4;
        scene->nextFile = Gsc_GetInt();
    }
    return 1;
}

u8 DemoCmd_SetNext5(u32 call, void *arg) {
    StoryScene *scene = &gStory.scene;

    if (call == GSC_CALL_START) {
        scene->next = 5;
        scene->nextFile = Gsc_GetInt();
    }
    return 1;
}

u8 DemoCmd_SetNext6(u32 call, void *arg) {
    StoryScene *scene = &gStory.scene;

    if (call == GSC_CALL_START) {
        scene->next = 6;
    }
    return 1;
}

u8 DemoCmd_SetNext4B(u32 call, void *arg) {
    StoryScene *scene = &gStory.scene;

    if (call == GSC_CALL_START) {
        scene->next = 4;
        scene->nextFile = Gsc_GetInt();
    }
    return 1;
}

u8 DemoCmd_SetNext7(u32 call, void *arg) {
    StoryScene *scene = &gStory.scene;

    if (call == GSC_CALL_START) {
        scene->next = 7;
    }
    return 1;
}

/* A character comes to the player's team. */
u8 DemoCmd_AddOwn(u32 call, void *arg) {
    StoryScene *scene = &gStory.scene;
    TeamOwn *own = scene->own;

    if (call == GSC_CALL_START) {
        s32 chara = Gsc_GetInt();
        s32 isThere = 0;
        s32 i;

        for (i = 0; i < 5; i++) {
            if (own[i].unk0 == chara) {
                isThere = 1;
                break;
            }
        }
        if (!isThere) {
            for (i = 0; i < 5; i++) {
                if (own[i].unk0 == 0) {
                    own[i].unk0 = chara;
                    break;
                }
            }
        }
    }
    return 1;
}

u8 DemoCmd_SetBattle(u32 call, void *arg) {
    StoryScene *scene = &gStory.scene;

    if (call == GSC_CALL_START) {
        TeamRule *rule = &scene->rule;
        TeamEnemy *enemy;
        s32 i;
        s32 j;
        s32 k;

        Gsc_HasOption('e');
        enemy = scene->enemy;
        rule->unk0 = Gsc_GetInt();
        rule->bgm = Gsc_GetInt();
        rule->unk8 = Gsc_GetInt();
        rule->rule = Gsc_GetInt();
        rule->num = Gsc_GetInt();
        Gsc_HasOption('i');
        rule->zeni = Gsc_GetInt();
        rule->item[0] = Gsc_GetInt();
        rule->item[1] = Gsc_GetInt();
        Gsc_CountOption('c');
        Gsc_CountOption('c');
        for (i = 0; Gsc_FindOption('c', i); enemy++, i++) {
            enemy->unk0 = Gsc_GetInt();
            enemy->unk4 = Gsc_GetInt();
            enemy->unk8 = Gsc_GetInt();
            for (j = 0; j < 3; j++) {
                enemy->unk14[j] = Gsc_GetInt();
                for (k = 0; k < 7; k++) {
                    enemy->item[j][k] = Gsc_GetInt();
                }
            }
        }
    }
    return 1;
}

u8 DemoCmd_SetNext2(u32 call, void *arg) {
    StoryScene *scene = &gStory.scene;

    if (call == GSC_CALL_START) {
        scene->next = 2;
        scene->nextFile = Gsc_GetInt();
    }
    return 1;
}

u8 DemoCmd_SetNext3(u32 call, void *arg) {
    StoryScene *scene = &gStory.scene;

    if (call == GSC_CALL_START) {
        scene->next = 3;
        scene->nextFile = Gsc_GetInt();
    }
    return 1;
}

u8 DemoCmd_TakeBalls(u32 call, void *arg) {
    if (call == GSC_CALL_START) {
        s32 i;

        for (i = 0; i < 7; i++) {
            gSaveData->unk24C0[i].unk2 = 0;
        }
    }
    return 1;
}

u8 DemoCmd_HideHelp(u32 call, void *arg) {
    if (call == GSC_CALL_START) {
        StoryWindows_HideHelp();
    }
    return 1;
}

u8 DemoCmd_ShowMapButton(u32 call, void *arg) {
    if (call == GSC_CALL_START) {
        if (Gsc_GetInt()) {
            StoryWindows_ShowMapButton();
        } else {
            StoryWindows_HideMapButton();
        }
    }
    return 1;
}

/* Sprites. */

/* Exponents of 2. */
static inline s32 Tex0_GetWidth(u64 tex0) {
    return (tex0 >> 26) & 0xF;
}

static inline s32 Tex0_GetHeight(u64 tex0) {
    return (tex0 >> 30) & 0xF;
}

u8 DemoCmd_LoadSpriteTex(u32 call, void *arg) {
    if (call == GSC_CALL_START) {
        s32 file = Gsc_GetInt();

        if (file >= 0) {
            Demo_LoadSpriteTex(file);
        }
    }
    return 1;
}

u8 DemoCmd_SetSprite(u32 call, void *arg) {
    if (call == GSC_CALL_START) {
        s32 idx = Gsc_GetInt();

        if (idx >= 0) {
            s32 x = Gsc_GetInt();
            s32 y = Gsc_GetInt();
            s32 picture = Gsc_GetInt();
            TexFile *tex = Demo_GetSpriteTex();
            u64 tex0 = tex->entry[picture].tex0;
            s32 width = 1 << Tex0_GetWidth(tex0);
            s32 height = 1 << Tex0_GetHeight(tex0);
            DemoSprite *sprite = Demo_SetSprite(idx, 12, tex, picture, x, y, x + width, y + height, 0x80, 0x80, 0x80, 0x80, 0, 0, width,
                                                height, 0);

            sprite->isUsed = 0;
            if (Gsc_HasOption('y')) { /* the place is that of the right side */
                sprite->x0 = x - width;
                sprite->x1 = x;
            }
            if (Gsc_HasOption('x')) { /* of the middle */
                sprite->x0 = x - width / 2;
                sprite->y0 = y - height / 2;
                sprite->x1 = x + width / 2;
                sprite->y1 = y + height / 2;
            }
            if (Gsc_HasOption('c')) {
                sprite->r = Gsc_GetInt();
                sprite->g = Gsc_GetInt();
                sprite->b = Gsc_GetInt();
                sprite->a = Gsc_GetInt();
            }
            if (Gsc_HasOption('w')) {
                sprite->x1 = sprite->x0 + Gsc_GetInt();
                sprite->y1 = sprite->y0 + Gsc_GetInt();
            }
            if (Gsc_HasOption('u')) {
                sprite->u0 = Gsc_GetInt();
                sprite->v0 = Gsc_GetInt();
                sprite->u1 = sprite->u0 + Gsc_GetInt();
                sprite->v1 = sprite->v0 + Gsc_GetInt();
            }
            if (Gsc_HasOption('p')) {
                sprite->layer = Gsc_GetInt();
            }
        }
    }
    return 1;
}

u8 DemoCmd_ShowSprite(u32 call, void *arg) {
    if (call == GSC_CALL_START) {
        s32 idx = Gsc_GetInt();

        if (idx >= 0) {
            DemoSprite *sprite = Demo_GetSprite(idx);

            sprite->isUsed = Gsc_GetInt();
        }
    }
    return 1;
}

u8 DemoCmd_FadeSpriteIn(u32 call, void *arg) {
    u8 isOver = 0;

    switch (call) {
    case GSC_CALL_START: {
        s32 idx = Gsc_GetInt();

        if (idx >= 0) {
            DemoSprite *sprite = Demo_GetSprite(idx);

            sprite->fadeLen = TO_TIME(Gsc_GetFloat());
            sprite->fade = DEMO_FADE_IN;
            sprite->fadeTime = 0;
            sprite->a = 0;
            sprite->isUsed = 1;
            if (!Gsc_HasOption('w')) {
                isOver = 1;
            }
        } else {
            isOver = 1;
        }
        break;
    }
    case GSC_CALL_STEP:
        isOver = Demo_GetSprite(Gsc_GetInt())->fade == 0;
        break;
    case GSC_CALL_END:
        break;
    }
    return isOver;
}

u8 DemoCmd_FadeSpriteOut(u32 call, void *arg) {
    u8 isOver = 0;

    switch (call) {
    case GSC_CALL_START: {
        s32 idx = Gsc_GetInt();

        if (idx >= 0) {
            DemoSprite *sprite = Demo_GetSprite(idx);

            sprite->fadeLen = TO_TIME(Gsc_GetFloat());
            sprite->fade = DEMO_FADE_OUT;
            sprite->fadeTime = 0;
            sprite->a = 0x80;
            sprite->isUsed = 1;
            if (!Gsc_HasOption('w')) {
                isOver = 1;
            }
        } else {
            isOver = 1;
        }
        break;
    }
    case GSC_CALL_STEP:
        isOver = Demo_GetSprite(Gsc_GetInt())->fade == 0;
        break;
    case GSC_CALL_END:
        break;
    }
    return isOver;
}

typedef struct {
    s32 id;
    u8 (*func)(u32 call, void *arg);
} GscCmd;

GscCmd gDemoCmds[] = {
    { 1, DemoCmd_WaitTime },
    { 1001, DemoCmd_RunPart },
    { 1002, DemoCmd_SetPointFile },
    { 1003, DemoCmd_SetRetry },
    { 1004, DemoCmd_SetNext4 },
    { 1005, DemoCmd_SetNext5 },
    { 1006, DemoCmd_SetNext6 },
    { 1007, DemoCmd_SetNext4B },
    { 1008, DemoCmd_SetNext7 },
    { 1009, DemoCmd_AddOwn },
    { 1010, DemoCmd_SetBattle },
    { 1011, DemoCmd_FindItem },
    { 1012, DemoCmd_SetNext2 },
    { 1013, DemoCmd_SetNext3 },
    { 1014, DemoCmd_TakeBalls },
    { 1015, DemoCmd_HideHelp },
    { 1016, DemoCmd_ShowMapButton },
    { 4001, DemoCmd_LoadModel },
    { 4002, DemoCmd_LoadStage },
    { 4003, DemoCmd_LoadCam },
    { 4004, DemoCmd_LoadTexts },
    { 4005, DemoCmd_LoadPicture },
    { 4006, DemoCmd_LoadWindowTex },
    { 4007, DemoCmd_LoadEffects },
    { 4008, DemoCmd_LoadSpriteTex },
    { 4009, DemoCmd_LoadWish },
    { 8002, DemoCmd_StartModel },
    { 8001, DemoCmd_LineUp },
    { 8003, DemoCmd_ShowModel },
    { 8004, DemoCmd_SetModelPos },
    { 8005, DemoCmd_SetModelAngle },
    { 8006, DemoCmd_SetModelDraw10 },
    { 8007, DemoCmd_SetModelLight },
    { 8008, DemoCmd_SetModelDraw10000000 },
    { 8009, DemoCmd_SetModelDraw80 },
    { 8010, DemoCmd_PlaceModel },
    { 8011, DemoCmd_SetModelFace },
    { 8012, DemoCmd_ShadeModel },
    { 9001, DemoCmd_PlayMotion },
    { 9002, DemoCmd_StopMotion },
    { 9003, DemoCmd_EndMotion },
    { 10001, DemoCmd_10001 },
    { 10002, DemoCmd_Fire },
    { 10003, DemoCmd_10003 },
    { 10004, DemoCmd_FadeOut },
    { 10005, DemoCmd_HideFadeOut },
    { 10006, DemoCmd_FadeIn },
    { 10007, DemoCmd_HideFadeIn },
    { 10008, DemoCmd_Darken },
    { 10009, DemoCmd_StartEffects },
    { 10010, DemoCmd_StopEffects },
    { 11001, DemoCmd_StartStage },
    { 12001, DemoCmd_FinishCam },
    { 12002, DemoCmd_PlayCam },
    { 12003, DemoCmd_StopCam },
    { 12004, DemoCmd_SetCam },
    { 12005, DemoCmd_SetPlaces },
    { 12006, DemoCmd_SetCamPlace },
    { 12007, DemoCmd_FollowCam },
    { 12008, DemoCmd_ShakeCam },
    { 12009, DemoCmd_MoveCam },
    { 12010, DemoCmd_FreeCam },
    { 12011, DemoCmd_HoldCam },
    { 13001, DemoCmd_SetStyle },
    { 13003, DemoCmd_HideLines },
    { 13002, DemoCmd_SetLines },
    { 13004, DemoCmd_Talk },
    { 13005, DemoCmd_TalkMore },
    { 13006, DemoCmd_ShowText },
    { 13007, DemoCmd_13007 },
    { 14001, DemoCmd_SetSprite },
    { 14002, DemoCmd_ShowSprite },
    { 14003, DemoCmd_FadeSpriteIn },
    { 14004, DemoCmd_FadeSpriteOut },
    { 15001, DemoCmd_PlayBgm },
    { 15002, DemoCmd_StopBgm },
    { 16001, DemoCmd_PlaySound },
    { 16002, DemoCmd_PlayVoice },
    { 17001, DemoCmd_WaitButton },
    { 17002, DemoCmd_17002 },
    { 17003, DemoCmd_17003 },
    { 18001, DemoCmd_Wish },
    { 0, NULL },
};
