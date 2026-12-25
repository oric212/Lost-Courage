#include "common.h"
#include "battle/battle_work.h"
#include "battle/com.h"
#include "game/game_work.h"
#include "sys/lib.h"

/* How the opponent controlled by the console decides what to do: a list of rules, the first that holds is taken. */

#define PI 3.1415926f

typedef struct {
    u8 unk0[0xB8C];
    s32 dazzledTime;
    u8 unkB90[0x980];
    s32 unk1510;
} ComChara;

typedef struct {
    u8 unk0[0x14];
    s32 unk14;
} ComGauge;

typedef struct {
    u8 unk0[0x20];
    s32 frame;
} ComClock;

ComGauge *Fighter_GetGauge(ComChara *chara);
f32 Fighter_GetHealthRate(ComChara *chara);
f32 Fighter_GetKiRate(ComChara *chara);
s32 Side_GetAttackBonus(s32 side);
s32 Side_GetDefenseBonus(s32 side);
s32 Side_GetSpeedBonus(s32 side);
s32 Side_GetBlastBonus(s32 side);
s32 Fighter_IsBit(ComChara *chara, s32 word, s32 bit);
s32 Fight_IsRingStage(ComChara *chara);
f32 Fighter_GetGroundDist(ComChara *chara);
s32 Fighter_CanSwitch(ComChara *chara);
s32 Fighter_CanBlast(ComChara *chara, s32 arg1);
s32 Fighter_CanUseSkill(ComChara *chara, s32 arg1);
s32 Fighter_CanTransform(ComChara *chara, s32 arg1);
s32 Fighter_CanFuse(ComChara *chara, s32 arg1);
s32 Tech_GetKind(ComChara *chara, s32 arg1);

extern ComClock *gFighterSys;

s32 Is4(s32 kind) {
    return kind == 4;
}

s32 Is3(s32 kind) {
    return kind == 3;
}

s32 Is2(s32 kind) {
    return kind == 2;
}

s32 Is6Or7(s32 kind) {
    switch (kind) {
    case 6:
    case 7:
        return 1;
    }
    return 0;
}

/* A test without a number: `arg` says whether it has to be true or false. */
#define BOOL(test)            \
    if (test) {               \
        if (arg) {            \
            return 1;         \
        }                     \
    } else {                  \
        if (!arg) {           \
            return 1;         \
        }                     \
    }                         \
    return 0

u8 Com_Test(ComWork *com, s32 kind, s32 arg) {
    ComState *state = &com->state;
    ComChara *chara = Com_GetChara(com);
    f32 ten = arg * 10.0f;
    f32 rate = arg * 0.01f;
    s32 num;

    switch (kind) {
    case 0:
    case 2:
        return 1;
    case 1:
        if (rand() % 100 < arg) {
            return 1;
        }
        return 0;
    case 3:
        if (gBattle->setup.stageLoaded == arg) {
            return 1;
        }
        return 0;
    case 4:
        if (gFighterSys->frame >= arg * 30) {
            return 1;
        }
        return 0;
    case 5:
        if (gFighterSys->frame < arg * 30) {
            return 1;
        }
        return 0;
    case 6:
        if (state->target.dist >= ten) {
            return 1;
        }
        return 0;
    case 7:
        if (state->target.dist < ten) {
            return 1;
        }
        return 0;
    case 8:
        if (state->target.upAngle >= arg / 180.0f * PI) {
            return 1;
        }
        return 0;
    case 9:
        if (state->target.upAngle < arg / 180.0f * PI) {
            return 1;
        }
        return 0;
    case 10:
        if (state->target.height >= ten) {
            return 1;
        }
        return 0;
    case 11:
        if (state->target.height < ten) {
            return 1;
        }
        return 0;
    case 12:
        if (Fighter_GetGroundDist(chara) >= ten) {
            return 1;
        }
        return 0;
    case 13:
        if (Fighter_GetGroundDist(chara) < ten) {
            return 1;
        }
        return 0;
    case 14:
        if (Fighter_GetHealthRate(chara) >= rate) {
            return 1;
        }
        return 0;
    case 15:
        if (Fighter_GetHealthRate(chara) < rate) {
            return 1;
        }
        return 0;
    case 16:
        if (Fighter_GetKiRate(chara) >= rate) {
            return 1;
        }
        return 0;
    case 17:
        if (Fighter_GetKiRate(chara) < rate) {
            return 1;
        }
        return 0;
    case 18:
        if (Fighter_GetGauge(chara)->unk14 >= arg * 100000) {
            return 1;
        }
        return 0;
    case 19:
        if (Fighter_GetGauge(chara)->unk14 < arg * 100000) {
            return 1;
        }
        return 0;
    case 20:
        if (state->target.health >= rate) {
            return 1;
        }
        return 0;
    case 21:
        if (state->target.health < rate) {
            return 1;
        }
        return 0;
    case 22:
        if (state->target.ki >= rate) {
            return 1;
        }
        return 0;
    case 23:
        if (state->target.ki < rate) {
            return 1;
        }
        return 0;
    case 24:
        if (state->target.blast >= arg * 100000) {
            return 1;
        }
        return 0;
    case 25:
        if (state->target.blast < arg * 100000) {
            return 1;
        }
        return 0;
    case 26:
        if (Fighter_GetHealthRate(chara) >= state->target.health) {
            return 1;
        }
        return 0;
    case 27:
        if (Fighter_GetHealthRate(chara) < state->target.health) {
            return 1;
        }
        return 0;
    case 28:
        if (com->speed >= arg) {
            return 1;
        }
        return 0;
    case 29:
        if (com->speed < arg) {
            return 1;
        }
        return 0;
    case 30:
        if (state->action == arg) {
            return 1;
        }
        return 0;
    case 31:
        if (state->action != arg) {
            return 1;
        }
        return 0;
    case 32:
        if (Com_GetMotion(com) == arg) {
            return 1;
        }
        return 0;
    case 33:
        if (Com_GetMotion(com) != arg) {
            return 1;
        }
        return 0;
    case 34:
        if (Com_GetMotionRate(com) >= rate) {
            return 1;
        }
        return 0;
    case 35:
        if (Com_GetMotionRate(com) < rate) {
            return 1;
        }
        return 0;
    case 36:
        if (state->target.action == arg) {
            return 1;
        }
        return 0;
    case 37:
        if (state->target.action != arg) {
            return 1;
        }
        return 0;
    case 39:
        if (state->target.motion == arg) {
            return 1;
        }
        return 0;
    case 40:
        if (state->target.motion != arg) {
            return 1;
        }
        return 0;
    case 41:
        if (state->target.motionRate >= rate) {
            return 1;
        }
        return 0;
    case 42:
        if (state->target.motionRate < rate) {
            return 1;
        }
        return 0;
    case 38:
        BOOL(state->target.isAttack || state->target.isBlast);
    case 43:
        if (state->target.unk88[0] >= rate) {
            return 1;
        }
        return 0;
    case 44:
        if (state->target.unk88[0] < rate) {
            return 1;
        }
        return 0;
    case 45:
        if (state->target.unk88[1] >= rate) {
            return 1;
        }
        return 0;
    case 46:
        if (state->target.unk88[1] < rate) {
            return 1;
        }
        return 0;
    case 47:
        if (state->target.unk88[2] >= rate) {
            return 1;
        }
        return 0;
    case 48:
        if (state->target.unk88[2] < rate) {
            return 1;
        }
        return 0;
    case 49:
        if (com->unk11D8 >= arg) {
            return 1;
        }
        return 0;
    case 50:
        if (com->unk11D8 < arg) {
            return 1;
        }
        return 0;
    case 51:
        if (com->unk11DC >= arg) {
            return 1;
        }
        return 0;
    case 52:
        if (com->unk11DC < arg) {
            return 1;
        }
        return 0;
    case 53:
        if (com->unk11E0 >= arg) {
            return 1;
        }
        return 0;
    case 54:
        if (com->unk11E0 < arg) {
            return 1;
        }
        return 0;
    case 55:
        if (com->unk11E4 >= arg) {
            return 1;
        }
        return 0;
    case 56:
        if (com->unk11E4 < arg) {
            return 1;
        }
        return 0;
    case 57:
        if (com->unk11E8 >= arg) {
            return 1;
        }
        return 0;
    case 58:
        if (com->unk11E8 < arg) {
            return 1;
        }
        return 0;
    case 59:
        if (state->target.unk94[0] >= rate) {
            return 1;
        }
        return 0;
    case 60:
        if (state->target.unk94[0] < rate) {
            return 1;
        }
        return 0;
    case 61:
        if (state->target.unk94[1] >= rate) {
            return 1;
        }
        return 0;
    case 62:
        if (state->target.unk94[1] < rate) {
            return 1;
        }
        return 0;
    case 63:
        if (state->target.unk94[2] >= rate) {
            return 1;
        }
        return 0;
    case 64:
        if (state->target.unk94[2] < rate) {
            return 1;
        }
        return 0;
    case 65:
        if (state->target.unk94[3] >= rate) {
            return 1;
        }
        return 0;
    case 66:
        if (state->target.unk94[3] < rate) {
            return 1;
        }
        return 0;
    case 67:
        if (state->target.unk94[4] >= rate) {
            return 1;
        }
        return 0;
    case 68:
        if (state->target.unk94[4] < rate) {
            return 1;
        }
        return 0;
    case 69:
        if (state->target.unk94[5] >= rate) {
            return 1;
        }
        return 0;
    case 70:
        if (state->target.unk94[5] < rate) {
            return 1;
        }
        return 0;
    case 71:
        if (state->target.unk94[6] >= rate) {
            return 1;
        }
        return 0;
    case 72:
        if (state->target.unk94[6] < rate) {
            return 1;
        }
        return 0;
    case 73:
        if (state->target.unk94[7] >= rate) {
            return 1;
        }
        return 0;
    case 74:
        if (state->target.unk94[7] < rate) {
            return 1;
        }
        return 0;
    case 75:
        if (state->target.unkB4 >= rate) {
            return 1;
        }
        return 0;
    case 76:
        if (state->target.unkB4 < rate) {
            return 1;
        }
        return 0;
    case 77:
        if (state->target.unkB8 >= rate) {
            return 1;
        }
        return 0;
    case 78:
        if (state->target.unkB8 < rate) {
            return 1;
        }
        return 0;
    case 79:
        if (state->target.unkBC[0] >= rate) {
            return 1;
        }
        return 0;
    case 80:
        if (state->target.unkBC[0] < rate) {
            return 1;
        }
        return 0;
    case 81:
        if (state->target.unkBC[1] >= rate) {
            return 1;
        }
        return 0;
    case 82:
        if (state->target.unkBC[1] < rate) {
            return 1;
        }
        return 0;
    case 83:
        if (state->target.unkBC[2] >= rate) {
            return 1;
        }
        return 0;
    case 84:
        if (state->target.unkBC[2] < rate) {
            return 1;
        }
        return 0;
    case 85:
        if (state->target.unkBC[3] >= rate) {
            return 1;
        }
        return 0;
    case 86:
        if (state->target.unkBC[3] < rate) {
            return 1;
        }
        return 0;
    case 87:
        if (state->target.unkBC[4] >= rate) {
            return 1;
        }
        return 0;
    case 88:
        if (state->target.unkBC[4] < rate) {
            return 1;
        }
        return 0;
    case 89:
        if (state->target.unkBC[5] >= rate) {
            return 1;
        }
        return 0;
    case 90:
        if (state->target.unkBC[5] < rate) {
            return 1;
        }
        return 0;
    case 91:
        if (state->target.unkBC[6] >= rate) {
            return 1;
        }
        return 0;
    case 92:
        if (state->target.unkBC[6] < rate) {
            return 1;
        }
        return 0;
    case 93:
        if (state->target.unkBC[7] >= rate) {
            return 1;
        }
        return 0;
    case 94:
        if (state->target.unkBC[7] < rate) {
            return 1;
        }
        return 0;
    case 95:
        if (state->target.unkE4[0] >= rate) {
            return 1;
        }
        return 0;
    case 96:
        if (state->target.unkE4[0] < rate) {
            return 1;
        }
        return 0;
    case 97:
        if (state->target.unkE4[1] >= rate) {
            return 1;
        }
        return 0;
    case 98:
        if (state->target.unkE4[1] < rate) {
            return 1;
        }
        return 0;
    case 99:
        if (state->target.unkE4[2] >= rate) {
            return 1;
        }
        return 0;
    case 100:
        if (state->target.unkE4[2] < rate) {
            return 1;
        }
        return 0;
    case 101:
        if (state->target.unkE4[3] >= rate) {
            return 1;
        }
        return 0;
    case 102:
        if (state->target.unkE4[3] < rate) {
            return 1;
        }
        return 0;
    case 103:
        if (state->target.unkE4[4] >= rate) {
            return 1;
        }
        return 0;
    case 104:
        if (state->target.unkE4[4] < rate) {
            return 1;
        }
        return 0;
    case 105:
        if (chara->unk1510 >= arg) {
            return 1;
        }
        return 0;
    case 106:
        if (chara->unk1510 < arg) {
            return 1;
        }
        return 0;
    case 107:
        if (state->target.unkF8 >= arg) {
            return 1;
        }
        return 0;
    case 108:
        if (state->target.unkF8 < arg) {
            return 1;
        }
        return 0;
    case 109:
        BOOL(Fight_IsRingStage(chara));
    case 110:
        BOOL(Com_CheckFlag(com, 0, 0x400000));
    case 111:
        if (gGameWork->unk478.unkC == arg) {
            return 1;
        }
        return 0;
    case 112:
        if (gGameWork->unk478.unkC >= arg) {
            return 1;
        }
        return 0;
    case 113:
        if (gGameWork->unk478.unkC <= arg) {
            return 1;
        }
        return 0;
    case 114:
        BOOL(Fighter_CanUseSkill(chara, 0));
    case 115:
        BOOL(Fighter_CanUseSkill(chara, 1));
    case 116:
        BOOL(Fighter_CanBlast(chara, 2));
    case 117:
        BOOL(Fighter_CanBlast(chara, 3));
    case 118:
        BOOL(Fighter_CanBlast(chara, 4));
    case 119:
        BOOL(Is4(Tech_GetKind(chara, 0)));
    case 120:
        BOOL(Is4(Tech_GetKind(chara, 1)));
    case 121:
        BOOL(Is3(Tech_GetKind(chara, 0)));
    case 122:
        BOOL(Is3(Tech_GetKind(chara, 1)));
    case 123:
        BOOL(Is2(Tech_GetKind(chara, 0)));
    case 124:
        BOOL(Is2(Tech_GetKind(chara, 1)));
    case 125:
        BOOL(Is6Or7(Tech_GetKind(chara, 0)));
    case 126:
        BOOL(Is6Or7(Tech_GetKind(chara, 1)));
    case 127:
        BOOL(state->around[0] & 0xA);
    case 128:
        BOOL(state->around[1] & 0xA);
    case 129:
        BOOL(state->around[2] & 0xA);
    case 130:
        BOOL(state->around[3] & 0xA);
    case 131:
        BOOL(state->around[4] & 0xA);
    case 132:
        BOOL(state->around[5] & 0xA);
    case 133:
        BOOL(state->around[6] & 0xA);
    case 134:
        BOOL(state->threat.isAny);
    case 135:
        BOOL(state->threat.blast + state->threat.smallBlast > 0);
    case 136:
        BOOL(state->threat.unk10 + state->threat.beam > 0);
    case 137:
        BOOL(Fighter_CanSwitch(chara));
    case 138:
        BOOL(Fighter_CanTransform(chara, 0));
    case 139:
        BOOL(Fighter_CanTransform(chara, 1));
    case 140:
        BOOL(Fighter_CanTransform(chara, 2));
    case 141:
        BOOL(Fighter_CanTransform(chara, 3));
    case 142:
        BOOL(Fighter_CanFuse(chara, 0));
    case 143:
        BOOL(Fighter_CanFuse(chara, 1));
    case 144:
        BOOL(Fighter_CanFuse(chara, 2));
    case 145:
        BOOL(Com_CheckFlag(com, 0, 0x800));
    case 146:
        BOOL(state->target.flags & 1);
    case 147:
        num = Side_GetAttackBonus(com->side);
        num += Side_GetDefenseBonus(com->side);
        num += Side_GetSpeedBonus(com->side);
        num += Side_GetBlastBonus(com->side);
        BOOL(num > 0);
    case 148:
        BOOL(state->target.flags & 2);
    case 149:
        BOOL(state->target.isSeen);
    case 150:
        BOOL(Com_CheckFlag(com, 0, 1));
    case 151:
        BOOL(chara->dazzledTime <= 0 && !Fighter_IsBit(chara, 0, 1));
    case 152:
        BOOL(Com_CheckFlag(com, 0, 2));
    case 153:
        BOOL(state->target.flags & 4);
    case 154:
        BOOL(Com_CheckFlag(com, 0, 4));
    case 155:
        BOOL(state->target.flags & 8);
    case 156:
        BOOL(Com_CheckFlag(com, 0, 0x4000));
    case 157:
        BOOL(state->target.flags & 0x10);
    case 158:
        BOOL(Com_CheckFlag(com, 0, 0x400));
    case 159:
        BOOL(Com_CheckFlag(com, 1, 1));
    case 160:
        if (state->target.unkFC >= arg * 30) {
            return 1;
        }
        return 0;
    case 161:
        if (state->target.unkFC < arg * 30) {
            return 1;
        }
        return 0;
    case 162:
        BOOL(Com_CheckFlag(com, 15, 1));
    }
    return 0;
}

/* The first rule that holds, -1: none. A test that the rule before has already passed is not made again. */
s32 Com_Choose(ComWork *com) {
    ComRule *rule;
    ComRule *prev;
    s32 mask;
    s32 bit;
    s32 num;
    s32 passed;
    s32 i;
    s32 j;

    if (com->rules == NULL) {
        return -1;
    }
    if (com->rule == NULL) {
        return -1;
    }
    mask = Com_GetMask(com);
    if (mask == 0) {
        return -1;
    }
    num = com->rules->num;
    passed = 0;
    rule = NULL;
    for (i = 0; i < num; i++) {
        prev = rule;
        rule = &com->rule[i];
        bit = 1 << rule->group;
        if (mask & bit) {
            if (prev != NULL) {
                if (rule->group == prev->group) {
                    if (rule->test[passed * 2] == prev->test[passed * 2] && rule->test[passed * 2 + 1] == prev->test[passed * 2 + 1]) {
                        continue;
                    }
                    if (passed > 0) {
                        for (j = passed - 1; j >= 0; j--) {
                            if (rule->test[j * 2] == prev->test[j * 2] && rule->test[j * 2 + 1] == prev->test[j * 2 + 1]) {
                                goto test;
                            }
                            passed--;
                        }
                    }
                } else {
                    passed = 0;
                }
            }
test:
            for (j = passed; j < 8; j++) {
                if (Com_Test(com, rule->test[j * 2], rule->test[j * 2 + 1])) {
                    passed++;
                } else {
                    break;
                }
            }
            if (passed == 8) {
                return i;
            }
        }
    }
    return -1;
}

void Com_StartRule(ComWork *com, s32 idx) {
    ComRule *rule;
    s32 i;

    if (com->rules == NULL) {
        return;
    }
    if (com->rule == NULL) {
        return;
    }
    if (idx < com->rules->num) {
        rule = &com->rule[idx];
        if (gBattle->setup.mode != 4) {
            switch (com->speed) {
            case 0:
                Com_Queue(com, 0x76, 0);
                Com_Queue(com, 0x76, 0);
                Com_Queue(com, 0x77, 0);
            case 1:
                Com_Queue(com, 0x77, 0);
            case 2:
                Com_Queue(com, 0x76, 0);
                Com_Queue(com, 0x76, 0);
                break;
            case 3:
                Com_Queue(com, 0x76, 0);
            case 4:
                break;
            }
        }
        for (i = 0; i < 8; i++) {
            if (rule->seq[i] != 0xFF) {
                Com_Queue(com, rule->seq[i], rule->mask);
            }
        }
    }
}
