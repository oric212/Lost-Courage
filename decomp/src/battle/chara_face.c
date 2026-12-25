#include "common.h"
#include "battle/battle_work.h"
#include "battle/chara_draw.h"
#include "sys/lib.h"

/*
 * Eyes and mouths of the models: a picture on the face for the eyes; for the mouth one of eleven meshes, or, with some
 * models, a turn of the jaw. The mouth follows the marks of a voice.
 */

#define FACE_STOP 0
#define FACE_CLOSE 1 /* goes on to the end of the turn */
#define FACE_VOICE 2
#define FACE_TALK 3
#define FACE_WAIT 4
#define FACE_SHOUT 5
#define FACE_ONCE 6
#define FACE_KEEP 7

FacePic gFacePicsTalk[7] = { { 0, 0 }, { 3, 1 }, { 6, 2 }, { 9, 3 }, { 15, 2 }, { 18, 1 }, { 21, 0 } };
FacePic gFacePicsTalkB[5] = { { 0, 0 }, { 5, 1 }, { 9, 2 }, { 17, 1 }, { 21, 0 } };
FacePic gFacePicsOnce[10] = { { 0, 0 },  { 2, 1 },  { 4, 2 },  { 6, 3 },  { 8, 4 },
                           { 10, 5 }, { 12, 3 }, { 14, 2 }, { 16, 1 }, { 18, 0 } };
FacePic gFacePicsShout[10] = { { 0, 0 },  { 2, 1 },  { 4, 2 },  { 6, 3 },  { 8, 4 },
                           { 10, 5 }, { 12, 3 }, { 14, 2 }, { 16, 1 }, { 18, 0 } };
FacePic gFacePicsShoutB[10] = { { 0, 0 },  { 2, 1 },  { 4, 2 },  { 6, 3 },  { 8, 4 },
                           { 10, 5 }, { 12, 3 }, { 14, 2 }, { 16, 1 }, { 18, 0 } };

FaceTurn gJawTurns0[4] = {
    { 0.0f, 0.0f, 0.0f, 0 },
    { 0.17453291f, 0.0f, 0.0f, 16 },
    { 0.17453291f, 0.0f, 0.0f, 18 },
    { 0.08726646f, 0.0f, 0.0f, 29 },
};
FaceTurn gJawTurns1[4] = {
    { 0.08726646f, 0.0f, 0.0f, 0 },
    { 0.2094395f, 0.0f, 0.0f, 14 },
    { 0.2094395f, 0.0f, 0.0f, 16 },
    { 0.034906583f, 0.0f, 0.0f, 28 },
};
FaceTurn gJawTurns2[4] = {
    { 0.08726646f, 0.0f, 0.0f, 0 },
    { 0.17453291f, 0.0f, 0.0f, 16 },
    { 0.17453291f, 0.0f, 0.0f, 18 },
    { 0.0f, 0.0f, 0.0f, 29 },
};
FaceTurn gJawTurns3[4] = {
    { 0.0f, 0.0f, 0.0f, 0 },
    { 0.17453291f, 0.0f, 0.0f, 14 },
    { 0.17453291f, 0.0f, 0.0f, 18 },
    { 0.08726646f, 0.0f, 0.0f, 28 },
};
FaceTurn gJawTurnsWide0[4] = {
    { 0.0f, 0.0f, 0.0f, 0 },
    { 0.34906583f, 0.0f, 0.0f, 16 },
    { 0.34906583f, 0.0f, 0.0f, 16 },
    { 0.0f, 0.0f, 0.0f, 26 },
};
FaceTurn gJawTurnsWide1[4] = {
    { 0.0f, 0.0f, 0.0f, 0 },
    { 0.17453291f, 0.0f, 0.0f, 16 },
    { 0.17453291f, 0.0f, 0.0f, 16 },
    { 0.0f, 0.0f, 0.0f, 24 },
};
FaceTurn gJawTurnsWide2[4] = {
    { 0.0f, 0.0f, 0.0f, 0 },
    { 0.26179935f, 0.0f, 0.0f, 16 },
    { 0.26179935f, 0.0f, 0.0f, 16 },
    { 0.0f, 0.0f, 0.0f, 24 },
};
FaceTurn gJawTurnsWide3[4] = {
    { 0.0f, 0.0f, 0.0f, 0 },
    { 0.34906583f, 0.0f, 0.0f, 16 },
    { 0.34906583f, 0.0f, 0.0f, 16 },
    { 0.0f, 0.0f, 0.0f, 28 },
};

void CharaFace_Reset(DrawChara *chara);
void CharaFace_Set(DrawChara *chara, s32 mode, s32 voice);

/* The mouth is a jaw that turns. */
s32 CharaFace_HasJaw(DrawChara *chara) {
    return (chara->files.data->flags & DRAW_FILE_FACES) != 0;
}

void CharaFace_PickTurns(DrawChara *chara, CharaFace *face) {
    if (CharaFace_HasJaw(chara)) {
        if (chara->files.data->flags & DRAW_FILE_FACES_WIDE) {
            switch (rand() % 4) {
                case 0:
                    face->turns = gJawTurnsWide0;
                    break;
                case 1:
                    face->turns = gJawTurnsWide1;
                    break;
                case 2:
                    face->turns = gJawTurnsWide2;
                    break;
                default:
                    face->turns = gJawTurnsWide3;
                    break;
            }
        } else {
            switch (rand() % 4) {
                case 0:
                    face->turns = gJawTurns0;
                    break;
                case 1:
                    face->turns = gJawTurns1;
                    break;
                case 2:
                    face->turns = gJawTurns2;
                    break;
                default:
                    face->turns = gJawTurns3;
                    break;
            }
        }
    }
}

void CharaFace_ResetMove(CharaFace *face, u8 keepTime) {
    face->mode = FACE_STOP;
    face->mouth = 0;
    if (!keepTime) {
        face->time = 0.0f;
    }
    face->num = 0;
    face->speed = 2.0f;
    face->pics = NULL;
}

void CharaFace_ResetVoice(CharaFace *face) {
    face->isTalking = 0;
    face->cur = 0;
    face->markNum = 0;
    face->mark = NULL;
    face->voiceTime = 0.0f;
    face->voiceEnd = 0.0f;
}

void CharaFace_Blink(DrawChara *chara, CharaFace *face) {
    DrawFiles *files = &chara->files;

    if (chara->draw.flags.all & DRAW_4000000) {
        face->pic = face->fixedPic;
        return;
    }
    if (!(chara->draw.flags.all & DRAW_8000000)) {
        if (face->blinkTime-- < 0) {
            face->blinkPic = rand() % 3 + 3;
            face->blinkTime = rand() % 90 + 90;
        }
        if (face->blinkPic == 0) {
            goto closed;
        }
        if (face->blinkPic-- < 0) {
            face->blinkPic = 0;
            goto closed;
        }
    }
    if (chara->draw.flags.b.bit1 && chara->draw.flags.b.bit28 && files->texC->num >= 2) {
        face->pic = 2;
    } else {
        face->pic = 1;
    }
    return;

closed:
    face->pic = 0;
}

void CharaFace_StepVoice(DrawChara *chara, CharaFace *face) {
    if (face->isTalking) {
        if (face->voiceTime >= 0.0f) {
            s32 found = -1;
            u16 i;

            for (i = face->cur; i < face->markNum - 1; i++) {
                if (face->mark[i].time <= face->voiceTime && face->voiceTime < face->mark[i + 1].time) {
                    found = i;
                    face->cur = i;
                    break;
                }
            }
            if (face->voiceEnd < face->voiceTime || found == -1) {
                CharaFace_Set(chara, FACE_STOP, 0);
                return;
            }
            if (face->mark[found].kind != 0) {
                if (face->mark[found].kind == 1) {
                    if (face->mode != FACE_TALK) {
                        CharaFace_Set(chara, FACE_TALK, 0);
                    }
                } else if (face->mode != FACE_WAIT) {
                    CharaFace_Set(chara, FACE_WAIT, 0);
                }
            } else {
                CharaFace_Set(chara, FACE_CLOSE, 0);
            }
        }
        face->voiceTime += face->speed;
    }
}

void CharaFace_Step(DrawChara *chara, CharaFace *face) {
    s32 i;

    switch (face->mode) {
        case FACE_STOP:
            CharaFace_Reset(chara);
            return;
        case FACE_CLOSE:
            if (CharaFace_HasJaw(chara)) {
                face->time += face->speed;
                if (face->turns[3].time <= face->time) {
                    face->time = face->turns[3].time;
                }
            } else {
                return;
            }
            break;
        case FACE_TALK:
            face->time += face->speed;
            if (CharaFace_HasJaw(chara)) {
                if (face->turns[3].time <= face->time) {
                    face->time = 0.0f;
                    face->mouth = 0;
                    CharaFace_PickTurns(chara, face);
                }
            } else if (face->time >= face->end) {
                if (rand() & 1) {
                    face->pics = gFacePicsTalk;
                    face->num = 7;
                } else {
                    face->pics = gFacePicsTalkB;
                    face->num = 5;
                }
                face->time = 0.0f;
                face->mouth = face->pics[0].pic;
            }
            break;
        case FACE_SHOUT:
            face->time += face->speed;
            if (CharaFace_HasJaw(chara)) {
                if (face->turns[3].time <= face->time) {
                    face->time = 0.0f;
                    face->mouth = 0;
                    CharaFace_PickTurns(chara, face);
                }
            } else if (face->time >= face->end) {
                if (rand() & 1) {
                    face->pics = gFacePicsShout;
                    face->num = 10;
                } else {
                    face->pics = gFacePicsShoutB;
                    face->num = 10;
                }
                face->time = 0.0f;
                face->mouth = face->pics[0].pic;
            }
            break;
        case FACE_VOICE:
            face->voiceTime = 0.0f;
            return;
        case FACE_ONCE:
            face->time += face->speed;
            if (CharaFace_HasJaw(chara) == 1) {
                if (face->turns[3].time <= face->time) {
                    CharaFace_Reset(chara);
                }
            } else if (face->time >= face->end) {
                CharaFace_Reset(chara);
            }
            break;
        case FACE_KEEP:
            break;
        case 8:
        case 9:
        case 10:
        case 11:
        case 12:
        case 13:
        case 14:
        case 15:
        case 16:
        case 17:
        case 18:
        default:
            return;
    }
    if (CharaFace_HasJaw(chara)) {
        for (i = 1; i < face->num; i++) {
            if (face->turns[i - 1].time == face->time) {
                face->turn[0] = face->turns[i - 1].x;
                face->turn[1] = face->turns[i - 1].y;
                face->turn[2] = face->turns[i - 1].z;
                face->turn[3] = 1.0f;
                break;
            }
            if (face->turns[i - 1].time < face->time && face->time < face->turns[i].time) {
                f32 rate = (face->time - face->turns[i - 1].time) / ((f32)face->turns[i].time - face->turns[i - 1].time);

                face->turn[0] = (face->turns[i].x - face->turns[i - 1].x) * rate + face->turns[i - 1].x;
                face->turn[1] = (face->turns[i].y - face->turns[i - 1].y) * rate + face->turns[i - 1].y;
                face->turn[2] = (face->turns[i].z - face->turns[i - 1].z) * rate + face->turns[i - 1].z;
                face->turn[3] = 1.0f;
                break;
            }
            if (face->turns[i].time == face->time) {
                face->turn[0] = face->turns[i].x;
                face->turn[1] = face->turns[i].y;
                face->turn[2] = face->turns[i].z;
                face->turn[3] = 1.0f;
                break;
            }
        }
        face->mouth = 0;
    } else {
        for (i = 1; i < face->num; i++) {
            if (face->pics[i - 1].time == face->time) {
                face->mouth = face->pics[i - 1].pic;
                return;
            }
            if (face->pics[i - 1].time <= face->time && face->time <= face->pics[i].time) {
                face->mouth = face->pics[i - 1].pic;
                return;
            }
            if (face->pics[i - 1].time == face->time) { /* never: probably face->pics[i] was meant */
                face->mouth = face->pics[i].pic;
                return;
            }
        }
    }
}

void CharaFace_Reset(DrawChara *chara) {
    CharaFace *face = &chara->face;

    CharaFace_ResetMove(face, 0);
    CharaFace_ResetVoice(face);
}

#define HAS_MOUTHS(chara) \
    ((chara)->files.unk738[0] != NULL && (chara)->files.unk738[1] != NULL && (chara)->files.unk738[2] != NULL)

void CharaFace_Update(DrawChara *chara) {
    CharaFace *face = &chara->face;

    if (gBattle->flags & BATTLE_FLAG_100) {
        return;
    }
    if (chara->files.texC != NULL) {
        CharaFace_Blink(chara, face);
    }
    if (HAS_MOUTHS(chara) || CharaFace_HasJaw(chara)) {
        CharaFace_StepVoice(chara, face);
        CharaFace_Step(chara, face);
    }
}

s32 CharaFace_GetPic(DrawChara *chara) {
    CharaFace *face = &chara->face;

    if (chara->files.texC != NULL) {
        return face->pic - 1;
    }
    return -1;
}

s32 CharaFace_GetMesh(DrawChara *chara) {
    CharaFace *face = &chara->face;

    if (chara->draw.flags.all & DRAW_2000000) {
        return chara->files.unk738[5] != NULL ? 5 : -1;
    }
    if (HAS_MOUTHS(chara)) {
        return face->mouth - 1;
    }
    return -1;
}

s32 CharaFace_IsMoving(DrawChara *chara) {
    return chara->face.mode != FACE_STOP;
}

s32 CharaFace_IsJawMoving(DrawChara *chara) {
    if (chara->face.mode != FACE_STOP && CharaFace_HasJaw(chara)) {
        return 1;
    }
    return 0;
}

#define FACE_START(kind, table, count)        \
    {                                         \
        face->mode = (kind);                  \
        face->num = (count);                  \
        face->pics = (table);                 \
        face->end = face->pics[(count)-1].time; \
        CharaFace_PickTurns(chara, face);           \
    }

#define FACE_FIX(kind, value)  \
    {                          \
        face->mode = (kind);   \
        face->mouth = (value); \
    }

void CharaFace_Set(DrawChara *chara, s32 mode, s32 voice) {
    DrawFiles *files;
    CharaFace *face;

    if (!HAS_MOUTHS(chara) && !CharaFace_HasJaw(chara)) {
        return;
    }
    face = &chara->face;
    files = &chara->files;
    switch (mode) {
        case FACE_STOP:
            CharaFace_Reset(chara);
            break;
        case FACE_CLOSE:
            CharaFace_ResetMove(face, 1);
            face->mode = FACE_CLOSE;
            break;
        case FACE_VOICE: {
            VoiceMarks *marks = files->voice[voice];

            if (marks != NULL) {
                face->isTalking = 1;
                face->mode = FACE_VOICE;
                face->cur = 0;
                face->markNum = marks->num;
                face->mark = marks->mark;
                face->voice = voice;
                face->voiceTime = 0.0f;
                face->voiceEnd = face->mark[face->markNum - 1].time;
                CharaFace_PickTurns(chara, face);
            }
            break;
        }
        case FACE_TALK:
            FACE_START(FACE_TALK, gFacePicsTalk, 7);
            break;
        case FACE_SHOUT:
            FACE_START(FACE_SHOUT, gFacePicsTalk, 7);
            break;
        case FACE_ONCE:
            FACE_START(FACE_ONCE, gFacePicsOnce, 10);
            break;
        case FACE_KEEP:
            FACE_FIX(12, 5);
            break;
        case 8:
            FACE_FIX(8, 1);
            break;
        case 9:
            FACE_FIX(9, 2);
            break;
        case 10:
            FACE_FIX(10, 3);
            break;
        case 11:
            FACE_FIX(11, 4);
            break;
        case 12:
            FACE_FIX(12, 5);
            break;
        case 13:
            FACE_FIX(13, 6);
            break;
        case 14:
            FACE_FIX(14, 7);
            break;
        case 15:
            FACE_FIX(15, 8);
            break;
        case 16:
            FACE_FIX(16, 9);
            break;
        case 17:
            FACE_FIX(17, 10);
            break;
        case 18:
            FACE_FIX(18, 11);
            break;
    }
}

void CharaFace_SetFixed(DrawChara *chara, u32 pic) {
    CharaFace *face = &chara->face;
    DrawTex *tex = chara->files.texC;

    chara->draw.flags.all |= DRAW_4000000;
    if (pic <= tex->num) {
        face->fixedPic = pic;
    }
}
