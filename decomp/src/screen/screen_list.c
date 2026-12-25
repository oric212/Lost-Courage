#include "common.h"
#include "battle/battle_work.h"
#include "game/game_work.h"
#include "game/save_data.h"
#include "screen/anim.h"
#include "screen/voice_text.h"

/* Helpers that the menu screens share: the list of characters, voices, drawing of texts and numbers. */

/* Special ids of a list's entries. */
#define CHARA_RANDOM 0x7C /* guess */
#define CHARA_82 0x82
#define CHARA_NONE 0x83
#define CHARA_84 0x84
#define CHARA_LOCKED 0x85

#define LIST_COLUMNS 7
#define LIST_MAX 140
#define LIST_OWN 74 /* the first of the player's own characters */
#define LIST_OWN_NUM 10

#define DIGIT_BLANK 10
#define DIGIT_END 0xFF

typedef struct {
    s32 id;
    s32 num; /* of its shapes; 0: only the one */
    s32 list[9];
} CharaEntry; /* 0x2C */

typedef struct {
    s32 flags; /* 0x10: grows with experience (guess) */
    u8 unk4[0x10];
    s32 unk14; /* one bit of the character's mask, from 1 on */
    u8 unk18[0x10];
    s32 param;  /* number of its values, negative: none */
    s32 expMax; /* until the next one */
} Item; /* 0x30 */

/* What an item changes in the character's values. */
typedef struct {
    u32 flags[2];
    s32 value[8];
    s32 unk28;
} ItemParam; /* 0x2C */

typedef struct {
    u8 unk0[0x1C];
    f32 rate[8]; /* by the number of items */
} ExpTable;

/* File 0x3C2C, one for each character. */
typedef struct {
    u8 unk0[9];
    u8 unk9;
    u16 items; /* bits: which it can carry */
    u8 partner[4]; /* 0xFF: none */
} CharaInfo; /* 0x10 */

typedef struct {
    s32 kind;
    u8 unk4[0x34];
} ScreenGoal; /* 0x38 */

void Voice_Play(s32 id, s32 volume);
void Voice_Stop(void);
void Map_Play(s32 id);
void Map_Stop(void);
void Map_SetVolume(s32 volume);
void Bgm_UpdateVolume(void);
s32 rand(void);
void func_002979F0(s32 isStereo);

s32 func_002A0D58(u32 *text);                      /* its width */
s32 func_002A0EA8(u32 *text);                      /* its lines */
void func_002A0F68(s32 x, s32 y, u32 *text);
void func_002A1098(s32 x, s32 y, s32 a, s32 b);
void func_002A1340(void);
void func_002A13E8(void);
void func_002A14D0(f32 x, f32 y);
void func_002A1590(s32 align);
void func_002A15D0(s32 a);
void func_002A15F0(u32 color);
void func_002A1610(s32 x, s32 y);
void func_002A1648(u8 r, u8 g, u8 b, u8 a);

#define CHARA_INFO ((CharaInfo *)gBattle->files.unk4)

s32 CharaList_FindId(s32 id, s32 num, CharaEntry *entry);

static inline SaveSkill *Save_GetChara(struct SaveData *save, s32 id) {
    s32 n;

    if (id < 98) {
        n = id * 4 + 0x25E8;
    } else {
        n = id * 4 + 0x25E4;
    }
    return (SaveSkill *)((u32)save + n);
}

static inline s32 CharaList_IsNone(CharaEntry *entry) {
    return (u32)(entry->id - CHARA_NONE) < 3;
}

/* Copies the characters that can be chosen, first for one player, then the same again for the other. */
void CharaList_Build(s32 *num, CharaEntry *out, s32 *srcNum, CharaEntry **src) {
    struct SaveData *save[2];
    s32 flags = 0;
    s32 i;
    s32 j;
    s32 rest;
    s32 idx;

    save[0] = gGameWork->save[0];
    save[1] = gGameWork->save[1];
    if (gGameWork->unk1C >= 10 && gGameWork->unk1C <= 21) {
        flags |= 2;
        flags |= 4;
    }
    if (gGameWork->unk1C >= 53 && gGameWork->unk1C <= 58) {
        flags |= 6;
        if (gGameWork->unk1C == 0x37) {
            flags |= 0x10;
        } else {
            flags |= 8;
        }
    }
    if (gGameWork->unk1C >= 38 && gGameWork->unk1C <= 41) {
        flags |= 4;
        flags |= 8;
    }
    *num = 0;
    for (i = 0; i < *srcNum; i++) {
        if ((*src)[i].num != 0) {
            out[*num].num = 0;
            for (j = 0; j < (*src)[i].num; j++) {
                if (flags & 0x10) {
                    out[*num].list[out[*num].num] = (*src)[i].list[j];
                    out[*num].num++;
                } else {
                    if (Save_GetChara(gSaveData, (*src)[i].list[j])->unk2 != 0) {
                        out[*num].list[out[*num].num] = (*src)[i].list[j];
                        out[*num].num++;
                    } else {
                        if (gGameWork->save[0] != NULL && gGameWork->save[1] != NULL) {
                            if (Save_GetChara(save[0], (*src)[i].list[j])->unk2 != 0) {
                                out[*num].list[out[*num].num] = (*src)[i].list[j];
                                out[*num].num++;
                            } else if (Save_GetChara(save[1], (*src)[i].list[j])->unk2 != 0) {
                                out[*num].list[out[*num].num] = (*src)[i].list[j];
                                out[*num].num++;
                            }
                        }
                    }
                }
            }
            if (out[*num].num >= 2) {
                if (flags & 8) {
                    out[*num].num = 0;
                    out[*num].id = out[*num].list[0];
                    (*num)++;
                } else {
                    out[*num].id = out[*num].list[0];
                    (*num)++;
                }
            } else if (out[*num].num == 1) {
                out[*num].num = 0;
                out[*num].id = out[*num].list[0];
                (*num)++;
            } else {
                out[*num].id = CHARA_NONE;
                (*num)++;
            }
        } else {
            switch ((*src)[i].id) {
            case CHARA_84:
                if (flags & 2) {
                    out[*num].id = CHARA_LOCKED;
                    (*num)++;
                } else {
                    out[*num] = (*src)[i];
                    (*num)++;
                }
                break;
            case CHARA_82:
                if (flags & 4) {
                    out[*num].id = CHARA_LOCKED;
                    (*num)++;
                } else {
                    out[*num] = (*src)[i];
                    (*num)++;
                }
                break;
            default:
                if (flags & 0x10) {
                    out[*num] = (*src)[i];
                    (*num)++;
                } else if (Save_GetChara(gSaveData, (*src)[i].id)->unk2 != 0) {
                    out[*num] = (*src)[i];
                    (*num)++;
                } else if (gGameWork->save[0] != NULL && gGameWork->save[1] != NULL) {
                    if (Save_GetChara(save[0], (*src)[i].id)->unk2 != 0 ||
                        Save_GetChara(save[1], (*src)[i].id)->unk2 != 0) {
                        out[*num] = (*src)[i];
                        (*num)++;
                    } else {
                        out[*num].id = CHARA_NONE;
                        (*num)++;
                    }
                } else {
                    out[*num].id = CHARA_NONE;
                    (*num)++;
                }
                break;
            }
            if ((*src)[i].id == CHARA_RANDOM && (flags & 1)) {
                out[*num - 1].id = CHARA_LOCKED;
            }
        }
    }
    rest = *num % LIST_COLUMNS;
    if (rest != 0) {
        rest = LIST_COLUMNS - rest;
        for (i = 0; i < rest; i++) {
            out[*num].id = CHARA_NONE;
            out[*num].num = 0;
            (*num)++;
        }
    }
    for (i = 0; i < *num; i++) {
        out[LIST_MAX + i] = out[i];
    }
    if (!(flags & 2)) {
        for (i = LIST_OWN; i < LIST_OWN + LIST_OWN_NUM; i++) {
            if (gGameWork->save[0] != NULL && gGameWork->save[1] != NULL) {
                if (save[0]->chara[i].flags & 1) {
                    idx = CharaList_FindId(save[0]->chara[i].chara, *srcNum, *src);

                    out[i] = out[idx];
                    out[i].id = save[0]->chara[i].chara;
                    out[i].list[0] = save[0]->chara[i].chara;
                    if (out[i].id == CHARA_RANDOM && (flags & 1)) {
                        out[i].id = CHARA_LOCKED;
                        out[i].num = 0;
                    }
                }
                if (save[1]->chara[i].flags & 1) {
                    idx = CharaList_FindId(save[1]->chara[i].chara, *srcNum, *src);

                    out[LIST_MAX + i] = out[LIST_MAX + idx];
                    out[LIST_MAX + i].id = save[1]->chara[i].chara;
                    out[LIST_MAX + i].list[0] = save[1]->chara[i].chara;
                    if (out[LIST_MAX + i].id == CHARA_RANDOM && (flags & 1)) {
                        out[LIST_MAX + i].id = CHARA_LOCKED;
                        out[LIST_MAX + i].num = 0;
                    }
                }
            } else if (gSaveData->chara[i].flags & 1) {
                idx = CharaList_FindId(gSaveData->chara[i].chara, *srcNum, *src);

                out[i] = out[idx];
                out[LIST_MAX + i] = out[LIST_MAX + idx];
                out[i].id = gSaveData->chara[i].chara;
                out[i].list[0] = gSaveData->chara[i].chara;
                out[LIST_MAX + i].id = gSaveData->chara[i].chara;
                out[LIST_MAX + i].list[0] = gSaveData->chara[i].chara;
                if (gSaveData->chara[i].chara == CHARA_RANDOM && (flags & 1)) {
                    out[i].id = CHARA_LOCKED;
                    out[i].num = 0;
                    out[LIST_MAX + i].id = CHARA_LOCKED;
                    out[LIST_MAX + i].num = 0;
                }
            }
        }
    }
}

s32 CharaList_FindId(s32 id, s32 num, CharaEntry *entry) {
    s32 found = -1;
    s32 i;

    for (i = 0; i < num; i++) {
        if (entry[i].id == id) {
            found = i;
            break;
        }
    }
    return found;
}

s32 CharaList_FindChara(s32 id, s32 num, CharaEntry *entry, s32 isSpecial) {
    s32 found = -1;
    s32 i;
    s32 j;

    if (isSpecial) {
        switch (id) {
        case 0x38:
        case 0x39:
        case 0x3A:
            found = 14;
            break;
        case 0x41:
        case 0x42:
        case 0x44:
            found = 0;
            break;
        case 0x4D:
            found = 63;
            break;
        }
        if (found >= 0) {
            return found;
        }
    }
    for (i = 0; i < num; i++) {
        if (entry[i].num != 0) {
            for (j = 0; j < entry[i].num; j++) {
                if (entry[i].list[j] == id) {
                    found = i;
                    break;
                }
            }
            if (found >= 0) {
                break;
            }
        } else if (entry[i].id == id) {
            found = i;
            break;
        }
    }
    return found;
}

/* Plays a voice in the chosen language, with the times for the mouth if there are any. */
void ScreenVoice_Play(u32 *archive, s32 voice, s32 voice2, s32 part, s32 idx) {
    if (gSaveData->flags & 1) {
        Voice_Play(voice2 + idx, 0);
        if (archive != NULL) {
            VoiceText_Start(ARCHIVE_PART(archive, part + idx * 2 + 2));
        }
    } else {
        Voice_Play(voice + idx, 0);
        if (archive != NULL) {
            VoiceText_Start(ARCHIVE_PART(archive, part + idx * 2 + 1));
        }
    }
}

void ScreenVoice_Stop(void) {
    Voice_Stop();
    VoiceText_Stop();
}

s32 ScreenBgm_GetVolume(f32 volume) {
    f32 result;

    if (gSaveData->seVolume == 0) {
        return -960;
    }
    result = -80.0f;
    if (gSaveData->seVolume != 9) {
        result = (gSaveData->seVolume - 9) * 24.0f + volume;
    }
    return result;
}

void ScreenBgm_Play(s32 id, s32 volume) {
    Map_Play(id + 3);
    Map_SetVolume(ScreenBgm_GetVolume(volume));
}

void ScreenBgm_Stop(void) {
    Map_Stop();
}

void ScreenEye_Init(s32 *frame) {
    *frame = rand() % 32;
}

/* Eyes that blink from time to time. */
void ScreenEye_Update(Anim *anim, AnimPart *part, s32 *frame, s32 first) {
    if (part->id < 0) {
        return;
    }
    switch (*frame) {
    case 36:
        func_0026EFC8(anim, part, ANIM_SHOW);
        func_0026EC18(anim, part, first);
        (*frame)++;
        break;
    case 40:
        func_0026EFC8(anim, part, ANIM_SHOW);
        func_0026EC18(anim, part, first + 1);
        (*frame)++;
        break;
    case 44:
        func_0026EFC8(anim, part, ANIM_SHOW);
        func_0026EC18(anim, part, first);
        (*frame)++;
        break;
    case 32:
        func_0026EFC8(anim, part, ANIM_HIDE);
        (*frame)++;
        break;
    case 48:
        func_0026EFC8(anim, part, ANIM_HIDE);
        (*frame)++;
        break;
    default:
        (*frame)++;
        if (*frame >= 136) {
            if (rand() % 12 >= 8) {
                *frame = 0;
            }
        }
        if (*frame > 300) {
            *frame = 0;
        }
        break;
    }
}

void ScreenEye_Reset(Anim *anim, AnimPart *part, s32 first) {
    if (part->id >= 0) {
        func_0026EFC8(anim, part, ANIM_SHOW);
        func_0026EC18(anim, part, first + 1);
    }
}

/* A mouth that moves while a voice is heard. */
void ScreenMouth_Update(Anim *anim, AnimPart *part, s32 *frame, s32 first) {
    if (part->id < 0) {
        return;
    }
    VoiceText_Update();
    if (VoiceText_IsOpen()) {
        (*frame)++;
        if (*frame % 6 == 0) {
            switch (rand() % 3) {
            case 0:
                func_0026EFC8(anim, part, ANIM_SHOW);
                func_0026EC18(anim, part, first);
                break;
            case 1:
                func_0026EFC8(anim, part, ANIM_SHOW);
                func_0026EC18(anim, part, first + 1);
                break;
            case 2:
                func_0026EFC8(anim, part, ANIM_HIDE);
                func_0026EC18(anim, part, first);
                break;
            }
        }
    } else {
        func_0026EFC8(anim, part, ANIM_SHOW);
        func_0026EC18(anim, part, first + 1);
    }
}

void ScreenMouth_Reset(Anim *anim, AnimPart *part, s32 first) {
    if (part->id >= 0) {
        func_0026EFC8(anim, part, ANIM_SHOW);
        func_0026EC18(anim, part, first + 1);
    }
}

void ScreenMouth_UpdateHidden(Anim *anim, AnimPart *part, s32 *frame, s32 first) {
    if (part->id < 0) {
        return;
    }
    VoiceText_Update();
    if (VoiceText_IsOpen()) {
        (*frame)++;
        if (*frame % 6 == 0) {
            switch (rand() % 3) {
            case 0:
                func_0026EFC8(anim, part, ANIM_SHOW);
                func_0026EC18(anim, part, first);
                break;
            case 1:
                func_0026EFC8(anim, part, ANIM_SHOW);
                func_0026EC18(anim, part, first + 1);
                break;
            case 2:
                func_0026EFC8(anim, part, ANIM_HIDE);
                func_0026EC18(anim, part, first);
                break;
            }
        }
    } else {
        func_0026EFC8(anim, part, ANIM_HIDE);
    }
}

/* Draws a number at a part of an animation. */
void ScreenText_DrawNumber(Anim *anim, AnimPart *part, s32 dx, s32 dy, s32 number, s32 align) {
    s32 x;
    s32 y;
    f32 alpha;

    if (part->id < 0) {
        return;
    }
    func_0026F118(anim, part, &x, &y);
    alpha = func_0026F148(anim, part);
    func_002A1340();
    func_002A1590(align);
    func_002A1648(0xFF, 0xFF, 0xFF, (s32)(alpha * 128.0f));
    func_002A15D0(2);
    func_002A1610(1, 2);
    func_002A15F0(((s32)(alpha * 64.0f) << 24) | 0x202020);
    func_002A1098(x + dx, y + dy, number, 0);
    func_002A13E8();
}

/* Draws a text of an archive at a part of an animation, pressed together if it is too wide. */
void ScreenText_DrawFit225(Anim *anim, AnimPart *part, s32 dx, s32 dy, u32 *archive, s32 idx, s32 align) {
    s32 x;
    s32 y;
    f32 alpha;
    f32 scale;
    s32 width;
    s32 max = 225;

    if (part->id < 0) {
        return;
    }
    func_0026F118(anim, part, &x, &y);
    alpha = func_0026F148(anim, part);
    width = func_002A0D58(ARCHIVE_PART(archive, idx + 1));
    if (width > max) {
        scale = (f32)max / (f32)width;
    } else {
        scale = 1.0f;
    }
    func_002A1340();
    func_002A1590(align);
    func_002A14D0(scale, 1.0f);
    func_002A1648(0xFF, 0xFF, 0xFF, (s32)(alpha * 128.0f));
    func_002A15D0(2);
    func_002A1610(1, 2);
    func_002A15F0(((s32)(alpha * 64.0f) << 24) | 0x202020);
    if (align == 2) {
        func_002A0F68(x + dx + 246, y + dy, ARCHIVE_PART(archive, idx + 1));
    } else {
        func_002A0F68(x + dx + 10, y + dy, ARCHIVE_PART(archive, idx + 1));
    }
    func_002A13E8();
}

/* The same in yellow, a little smaller. */
void ScreenText_DrawFit212(Anim *anim, AnimPart *part, s32 dx, s32 dy, u32 *archive, s32 idx, s32 align) {
    s32 x;
    s32 y;
    f32 alpha;
    f32 scale;
    s32 width;
    s32 max = 212;

    if (part->id < 0) {
        return;
    }
    func_0026F118(anim, part, &x, &y);
    alpha = func_0026F148(anim, part);
    width = func_002A0D58(ARCHIVE_PART(archive, idx + 1));
    if (width > max) {
        scale = (f32)max / (f32)width;
    } else {
        scale = 1.0f;
    }
    func_002A1340();
    func_002A1590(align);
    func_002A14D0(scale, 1.0f);
    func_002A1648(0xFF, 0xFF, 0, (s32)(alpha * 128.0f));
    func_002A15D0(2);
    func_002A1610(1, 2);
    func_002A15F0(((s32)(alpha * 64.0f) << 24) | 0x202020);
    if (align == 2) {
        func_002A0F68(x + dx + 248, y + dy + 1, ARCHIVE_PART(archive, idx + 1));
    } else {
        func_002A0F68(x + dx + 10, y + dy + 1, ARCHIVE_PART(archive, idx + 1));
    }
    func_002A13E8();
}

/* Draws a text of up to four lines in the middle of a window. */
void ScreenText_DrawLines(Anim *anim, AnimPart *part, s32 dx, s32 dy, u32 *archive, s32 idx, s32 isWide) {
    s32 x;
    s32 y;
    f32 alpha;

    if (idx < 0 || part->id < 0) {
        return;
    }
    func_0026F118(anim, part, &x, &y);
    alpha = func_0026F148(anim, part);
    if (isWide == 0) {
        x += 16;
    } else {
        x += 128;
    }
    switch (func_002A0EA8(ARCHIVE_PART(archive, idx + 1))) {
    case 1:
        y += 36;
        break;
    case 2:
        y += 28;
        break;
    case 3:
        y += 16;
        break;
    case 4:
        y += 6;
        break;
    }
    func_002A1340();
    func_002A1648(0xFF, 0xFF, 0xFF, (s32)(alpha * 128.0f));
    func_002A15D0(2);
    func_002A1610(1, 2);
    func_002A15F0(((s32)(alpha * 64.0f) << 24) | 0x202020);
    func_002A0F68(x + dx, y + dy, ARCHIVE_PART(archive, idx + 1));
    func_002A13E8();
}

void ScreenText_DrawFit(Anim *anim, AnimPart *part, s32 dx, s32 dy, u32 *archive, s32 idx, s32 align, s32 max) {
    s32 x;
    s32 y;
    f32 alpha;
    f32 scale;
    s32 width;

    if (idx < 0 || part->id < 0) {
        return;
    }
    func_0026F118(anim, part, &x, &y);
    alpha = func_0026F148(anim, part);
    width = func_002A0D58(ARCHIVE_PART(archive, idx));
    if (width > max) {
        scale = (f32)max / (f32)width;
    } else {
        scale = 1.0f;
    }
    func_002A1340();
    func_002A1590(align);
    func_002A14D0(scale, 1.0f);
    func_002A1648(0xFF, 0xFF, 0xFF, (s32)(alpha * 128.0f));
    func_002A15D0(2);
    func_002A1610(1, 2);
    func_002A15F0(((s32)(alpha * 64.0f) << 24) | 0x202020);
    func_002A0F68(x + dx, y + dy, ARCHIVE_PART(archive, idx));
    func_002A13E8();
}

/* Colours: red, green, blue, alpha from the highest byte down. */
void ScreenText_DrawFitColor(Anim *anim, AnimPart *part, s32 dx, s32 dy, u32 *archive, s32 idx, s32 align, s32 max, u32 color,
                   u32 shadow) {
    s32 pos[4];
    f32 alpha;
    f32 scale;
    s32 width;

    if (idx < 0 || part->id < 0) {
        return;
    }
    func_0026F118(anim, part, &pos[0], &pos[1]);
    alpha = func_0026F148(anim, part);
    width = func_002A0D58(ARCHIVE_PART(archive, idx));
    if (width > max) {
        scale = (f32)max / (f32)width;
    } else {
        scale = 1.0f;
    }
    func_002A1340();
    func_002A1590(align);
    func_002A14D0(scale, 1.0f);
    func_002A1648(color >> 24, color >> 16, color >> 8, (s32)((color & 0xFF) * alpha));
    func_002A15D0(2);
    func_002A1610(1, 2);
    func_002A15F0((shadow >> 24) | (((shadow >> 16) & 0xFF) << 8) | (((shadow >> 8) & 0xFF) << 16) | ((s32)((shadow & 0xFF) * alpha) << 24));
    func_002A0F68(pos[0] + dx, pos[1] + dy, ARCHIVE_PART(archive, idx));
    func_002A13E8();
}

void ScreenText_Draw(Anim *anim, AnimPart *part, s32 dx, s32 dy, u32 *archive, s32 idx, s32 align) {
    s32 x;
    s32 y;
    f32 alpha;

    if (idx < 0 || part->id < 0) {
        return;
    }
    func_0026F118(anim, part, &x, &y);
    alpha = func_0026F148(anim, part);
    func_002A1340();
    func_002A1590(align);
    func_002A1648(0xFF, 0xFF, 0xFF, (s32)(alpha * 128.0f));
    func_002A15D0(2);
    func_002A1610(1, 2);
    func_002A15F0(((s32)(alpha * 64.0f) << 24) | 0x202020);
    func_002A0F68(x + dx, y + dy, ARCHIVE_PART(archive, idx));
    func_002A13E8();
}

void ScreenText_DrawColor(Anim *anim, AnimPart *part, s32 dx, s32 dy, u32 *archive, s32 idx, s32 align, u32 color,
                   u32 shadow) {
    s32 x;
    s32 y;
    f32 alpha;

    if (idx < 0 || part->id < 0) {
        return;
    }
    func_0026F118(anim, part, &x, &y);
    alpha = func_0026F148(anim, part);
    func_002A1340();
    func_002A1590(align);
    func_002A1648(color >> 24, color >> 16, color >> 8, (s32)((color & 0xFF) * alpha));
    func_002A15D0(2);
    func_002A1610(1, 2);
    func_002A15F0((shadow >> 24) | (((shadow >> 16) & 0xFF) << 8) | (((shadow >> 8) & 0xFF) << 16) | ((s32)((shadow & 0xFF) * alpha) << 24));
    func_002A0F68(x + dx, y + dy, ARCHIVE_PART(archive, idx));
    func_002A13E8();
}

/* The digits of a number, blanks in front. */
void Digits_Set(u8 *digit, s32 value, s32 num) {
    u32 power[8] = { 1, 10, 100, 1000, 10000, 100000, 1000000, 10000000 };
    s32 isBegun = 0;
    s32 i;

    if (value == 0) {
        for (i = 0; i < num - 1; i++) {
            *digit++ = DIGIT_BLANK;
        }
        *digit = 0;
        digit[1] = DIGIT_END;
        return;
    }
    value = value < 0 ? -value : value;
    for (i = num - 1; i > 0; i--) {
        s32 n = value / power[i];

        if (n == 0 && isBegun) {
            *digit++ = 0;
        } else if (n != 0) {
            *digit++ = n;
            value -= n * power[i];
            isBegun = 1;
        } else {
            *digit++ = DIGIT_BLANK;
        }
    }
    *digit = value;
    digit[1] = DIGIT_END;
}

/* The same, with zeros in front if wished. */
void Digits_SetZeros(u8 *digit, s32 value, s32 num, s32 isZeros) {
    u32 power[8] = { 1, 10, 100, 1000, 10000, 100000, 1000000, 10000000 };
    s32 isBegun = 0;
    s32 i;

    if (value == 0) {
        for (i = 0; i < num - 1; i++) {
            if (isZeros) {
                *digit = 0;
            } else {
                *digit = DIGIT_BLANK;
            }
            digit++;
        }
        *digit = 0;
        digit[1] = DIGIT_END;
        return;
    }
    value = value < 0 ? -value : value;
    for (i = num - 1; i > 0; i--) {
        s32 n = value / power[i];

        if (n == 0 && isBegun) {
            *digit++ = 0;
        } else if (n != 0) {
            *digit++ = n;
            value -= n * power[i];
            isBegun = 1;
        } else {
            if (isZeros) {
                *digit++ = 0;
            } else {
                *digit++ = DIGIT_BLANK;
            }
        }
    }
    *digit = value;
    digit[1] = DIGIT_END;
}

/* Puts digits into parts of an animation. */
void Digits_Draw(Anim *anim, AnimPart *part, s32 x, s32 y, AnimUv *font, u8 *digit) {
    s32 i;

    for (i = 0; *digit != DIGIT_END; i++) {
        if (*digit != DIGIT_BLANK) {
            func_0026EC48(anim, &part[i], &font[*digit]);
            func_0026EFC8(anim, &part[i], ANIM_SHOW);
        } else {
            func_0026EFC8(anim, &part[i], ANIM_HIDE);
        }
        func_0026EEC8(anim, &part[i], x, y);
        digit++;
    }
}

/* How many digits a number has. */
s32 Digits_Count(s32 value) {
    s32 num = 1;
    s32 n = value < 0 ? -value : value;

    if (n < 10) {
        num = 1;
    } else if (n < 100) {
        num = 2;
    } else if (n < 1000) {
        num = 3;
    } else if (n < 10000) {
        num = 4;
    } else if (n < 100000) {
        num = 5;
    } else if (n < 1000000) {
        num = 6;
    } else if (n < 10000000) {
        num = 7;
    } else if (n < 100000000) {
        num = 8;
    }
    return num;
}

s32 CharaList_IsChara(CharaEntry *entry, s32 idx) {
    return !CharaList_IsNone(&entry[idx]);
}

/* Moves to the next column with a character; false if there is no other. */
s32 CharaList_MoveRight(CharaEntry *entry, s32 *column, s32 row) {
    s32 start = *column;
    s32 isFound = 1;

    do {
        (*column)++;
        if (*column >= LIST_COLUMNS) {
            *column = 0;
        }
        if (start == *column) {
            isFound = 0;
            break;
        }
    } while (CharaList_IsNone(&entry[row * LIST_COLUMNS + *column]));
    return isFound;
}

s32 CharaList_MoveLeft(CharaEntry *entry, s32 *column, s32 row) {
    s32 start = *column;
    s32 isFound = 1;

    do {
        (*column)--;
        if (*column < 0) {
            *column = LIST_COLUMNS - 1;
        }
        if (start == *column) {
            isFound = 0;
            break;
        }
    } while (CharaList_IsNone(&entry[row * LIST_COLUMNS + *column]));
    return isFound;
}

void CharaList_MoveDown(CharaEntry *entry, s32 *column, s32 *row, s32 rows) {
    for (;;) {
        (*row)++;
        if (*row > rows - 1) {
            *row = 0;
        }
        if (!CharaList_IsNone(&entry[*row * LIST_COLUMNS + *column])) {
            break;
        }
        if (CharaList_MoveRight(entry, column, *row)) {
            break;
        }
    }
}

void CharaList_MoveUp(CharaEntry *entry, s32 *column, s32 *row, s32 rows) {
    for (;;) {
        (*row)--;
        if (*row < 0) {
            *row = rows - 1;
        }
        if (!CharaList_IsNone(&entry[*row * LIST_COLUMNS + *column])) {
            break;
        }
        if (CharaList_MoveRight(entry, column, *row)) {
            break;
        }
    }
}

s32 func_0024AF50(u32 idx) {
    s32 result = 0;

    switch (idx) {
    case 0:
        result = 0;
        break;
    case 1:
        result = 1;
        break;
    case 2:
        result = 9;
        break;
    case 3:
        result = 10;
        break;
    case 4:
        result = 11;
        break;
    case 5:
        result = 12;
        break;
    case 6:
        result = 14;
        break;
    case 7:
        result = 4;
        break;
    case 8:
        result = 6;
        break;
    case 9:
        result = 15;
        break;
    case 10:
        result = 5;
        break;
    case 11:
        result = 8;
        break;
    case 12:
        result = 7;
        break;
    case 13:
        result = 13;
        break;
    case 14:
        result = 2;
        break;
    case 15:
        result = 3;
        break;
    }
    return result;
}

s32 func_0024B000(s32 a, s32 b) {
    return a == b;
}

/* Adds up what a character's items change; the result says which abilities they give. */
u64 Items_AddParams(Item *item, ItemParam *param, SaveSlot *slot, s32 *value, s32 max) {
    u64 flags = 0;
    s32 i;
    s32 j;

    for (i = 0; i < 8; i++) {
        value[i] = 1;
    }
    for (i = 0; i < 7; i++) {
        if (slot[i].id != 0 && item[slot[i].id - 1].param >= 0) {
            ItemParam *cur = (ItemParam *)(item[slot[i].id - 1].param * sizeof(ItemParam) + (u32)param);

            for (j = 0; j < 8; j++) {
                value[j] += cur->value[j];
                flags |= cur->flags[0];
                flags |= (u64)cur->flags[1] << 32;
            }
        }
    }
    for (j = 0; j < 8; j++) {
        if (value[j] > max) {
            value[j] = max;
        }
    }
    return flags;
}

u64 Items_AddParamsById(Item *item, ItemParam *param, s32 *slot, s32 *value, s32 max) {
    u64 flags = 0;
    s32 i;
    s32 j;

    for (i = 0; i < 8; i++) {
        value[i] = 1;
    }
    for (i = 0; i < 7; i++) {
        if (slot[i] != 0 && item[slot[i] - 1].param >= 0) {
            ItemParam *cur = (ItemParam *)(item[slot[i] - 1].param * sizeof(ItemParam) + (u32)param);

            for (j = 0; j < 8; j++) {
                value[j] += cur->value[j];
                flags |= cur->flags[0];
                flags |= (u64)cur->flags[1] << 32;
            }
        }
    }
    for (j = 0; j < 8; j++) {
        if (value[j] > max) {
            value[j] = max;
        }
    }
    return flags;
}

/* The sum of a character's values, at most 999. */
s32 Items_SumParams(s32 *value) {
    s32 sum = 0;
    s32 i;

    for (i = 0; i < 8; i++) {
        sum += value[i];
    }
    return sum < 1000 ? sum : 999;
}

/* Gives experience to a character's items; one that is full becomes the next item, which the player then knows. */
void Items_AddExp(Item *item, SaveSlot *slot, ExpTable *table, s32 exp) {
    s32 gain = 0;
    s32 i;

    if (table != NULL) {
        s32 num = 0;

        for (i = 0; i < 7; i++) {
            if (slot[i].id != 0) {
                num++;
            }
        }
        gain = (f32)exp * table->rate[num];
    }
    for (i = 0; i < 7; i++) {
        if (slot[i].id == 0 || !(item[slot[i].id - 1].flags & 0x10)) {
            continue;
        }
        slot[i].exp += gain;
        while (slot[i].exp >= item[slot[i].id - 1].expMax) {
            slot[i].exp -= item[slot[i].id - 1].expMax;
            slot[i].id++;
            if (!(gSaveData->unk1F30[slot[i].id - 1].unk0 & 1)) {
                gSaveData->unk1F30[slot[i].id - 1].unk0 |= 1;
                gSaveData->unk1F30[slot[i].id - 1].unk0 |= 2;
            }
            if (!(item[slot[i].id - 1].flags & 0x10)) {
                slot[i].exp = 0;
                break;
            }
        }
    }
}

s32 func_0024B3D8(u32 idx) {
    s32 result = 0;

    switch (idx) {
    case 0:
        result = 17;
        break;
    case 4:
        result = 20;
        break;
    case 9:
        result = 24;
        break;
    case 1:
    case 2:
    case 3:
    case 5:
    case 8:
    case 12:
        result = 3;
        break;
    case 13:
        result = 8;
        break;
    case 14:
        result = 21;
        break;
    case 16:
        result = 11;
        break;
    case 7:
    case 11:
    case 17:
        result = 7;
        break;
    case 6:
    case 10:
    case 18:
        result = 5;
        break;
    case 15:
    case 19:
    case 20:
        result = 6;
        break;
    case 23:
        result = 0;
        break;
    case 21:
    case 22:
    case 24:
        result = 9;
        break;
    }
    return result;
}

s32 func_0024B468(s32 num) {
    s32 sum = 0;
    s32 i;

    for (i = 0; i < num; i++) {
        sum += func_0024B3D8(i);
    }
    return sum;
}

void ScreenOption_Apply(void) {
    Bgm_UpdateVolume();
    func_002979F0(gSaveData->mono ^ 1);
}

/* Whether a character can carry an item. */
s32 Items_CanCarry(s32 id, s32 chara, Item *item) {
    CharaInfo *info;
    s32 result = 1;

    if (item[id].flags & 0x41) {
        return 0;
    }
    if (!(item[id].flags & 0x20)) {
        return 0;
    }
    info = CHARA_INFO;
    if (id == 162) {
        if ((chara >= 0x24 && chara < 0x27) || chara == 0x53 || chara == 0x76 || chara == 0x77) {
            result = 0;
        }
    } else if (item[id].unk14 != 0) {
        result = ((u32)info[chara].items >> (item[id].unk14 - 1)) & 1;
    }
    return result;
}

#define SAVE_DONE(idx) (gSaveData->goal[idx])

/* Whether the player has done what an entry asks for. */
s32 func_0024B598(ScreenGoal *goal, s32 idx) {
    s32 result = 0;
    s32 i;

    switch (goal[idx].kind) {
    case 1:
        if (SAVE_DONE(0)) {
            result = 1;
        }
        break;
    case 2:
        if (SAVE_DONE(1) && SAVE_DONE(2)) {
            result = 1;
        }
        break;
    case 3:
        if (SAVE_DONE(3)) {
            result = 1;
        }
        break;
    case 4:
        if (SAVE_DONE(4) && SAVE_DONE(5)) {
            result = 1;
        }
        break;
    case 5:
        if (SAVE_DONE(7) && SAVE_DONE(8)) {
            result = 1;
        }
        break;
    case 6:
        if (SAVE_DONE(9) && SAVE_DONE(10)) {
            result = 1;
        }
        break;
    case 0:
        result = 1;
        break;
    case 7:
        if (SAVE_DONE(11)) {
            result = 1;
        }
        break;
    case 8:
        if (SAVE_DONE(12)) {
            result = 1;
        }
        break;
    case 9:
        result = 1;
        for (i = 0; i < 14; i++) {
            if (!SAVE_DONE(i)) {
                result = 0;
                break;
            }
        }
        break;
    }
    return result;
}

s32 func_0024B6C8(u32 chara, s32 unused) {
    s32 num;

    if (chara >= 131) {
        return 2;
    }
    num = 2;
    {
        if (gSaveData->unk24C0[35].unk2) {
            num++;
        }
        if (gSaveData->unk24C0[39].unk2) {
            num++;
        }
        if (gSaveData->unk24C0[44].unk2) {
            num++;
        }
        if (gSaveData->unk24C0[49].unk2) {
            num++;
        }
        if (CHARA_INFO[chara].unk9 < num) {
            num = CHARA_INFO[chara].unk9;
        }
    }
    return num;
}

/* Whether two characters are the same or belong together. */
s32 func_0024B730(s32 a, s32 b) {
    CharaInfo *infoA;
    CharaInfo *infoB;
    s32 i;

    if (a == 0xE || a == 0x2D || a == 0x5E || b == 0xE || b == 0x2D || b == 0x5E) {
        return 0;
    }
    infoA = (CharaInfo *)(a * sizeof(CharaInfo) + (u32)gBattle->files.unk4);
    infoB = (CharaInfo *)(b * sizeof(CharaInfo) + (u32)gBattle->files.unk4);
    if (a == b) {
        return 1;
    }
    for (i = 0; i < 4; i++) {
        if (infoA->partner[i] != 0xFF && infoA->partner[i] == b) {
            return 1;
        }
        if (infoB->partner[i] != 0xFF && infoB->partner[i] == a) {
            return 1;
        }
    }
    return 0;
}
