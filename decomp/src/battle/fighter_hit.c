#include "common.h"
#include "battle/battle_work.h"
#include "battle/chara.h"
#include "battle/fighter.h"
#include "sys/lib.h"
#include "sys/vu0.h"

/* What a hit does to the two fighters: who is hit, what stands against it, how the one that is hit reacts. */

#define PI 3.1415926f
#define HALF_PI 1.5707963f

#define HIT_DAMAGE 20000
#define KI_UNIT 100000 /* one bar */

#define FIGHTERS_FLAG_4 0x4 /* FighterSys.flags */

/* Bits of a motion, func_001FA3A8. */
#define MOTION_GUARDS 0x10031 /* guess */

/* Numbers of attacks, func_0023E520. */
#define IS_BETWEEN(num, first, last) ((num) >= (first) && (num) <= (last))

/* The part of Fighter from 0xBE0 on. */
typedef struct {
    VuVec unk0;
    s32 side;   /* of the one it has hit at the same time as that one hit it, or -1 (guess) */
    s32 attack; /* the last picture's CharaAttack.unk1D */
} FighterHit;

#define HIT(fighter) ((FighterHit *)&(fighter)->unkBE0)

/* Another view of Chara. */
typedef struct {
    u8 unk0[8];
    s32 unk8;
} CharaHead;

f32 func_00207EE8(s32 side);
void func_00208DE8(s32 side, f32 *pos, s32 node);
f32 func_002111E8(f32 angle); /* brings it between -pi and pi */
f32 func_0029DFD0(f32 *v); /* length */
void func_001FBE80(Fighter *fighter, f32 power, f32 time);
void func_00203310(Fighter *fighter, s32 arg1, s32 arg2);
s32 func_00203888(Fighter *fighter, s32 value, s32 arg2); /* takes ki away */
void func_00203968(Fighter *fighter, s32 value);
void func_00203A10(Fighter *fighter, s32 value);
s32 func_00203C08(Fighter *fighter); /* no ki left */
void func_00206958(Fighter *fighter, u64 bits);
s32 func_00207C30(Fighter *fighter, s32 button);
void func_0020E4B0(Fighter *fighter, f32 yaw, f32 speed); /* pushes it away */
void func_0020FC38(Fighter *fighter, s32 num);
f32 func_00210A98(Fighter *fighter);
s32 func_00210DD8(Fighter *fighter); /* side of the other one */
void func_00211418(Fighter *fighter, s32 bits);
s32 func_00212320(Fighter *fighter);
s32 func_002127F8(Fighter *fighter); /* no health left */
s32 func_00212820(Fighter *fighter);
void func_00212890(s32 time);
s32 func_002129F0(s32 num);
void func_00212AA0(Fighter *fighter, f32 power, f32 time); /* shakes the controller (guess) */
void func_00212DD8(Fighter *fighter, s32 arg1);
s32 func_00217BD0(Fighter *fighter);
s32 func_0023E520(Fighter *fighter); /* number of its attack, or -1 */
s32 func_0023EAC0(Fighter *fighter);
s32 func_0023EBD8(Fighter *fighter);
s32 func_0023ED70(Fighter *fighter);
s32 func_0023EFB8(Fighter *fighter); /* bits of its attack */
f32 func_0023F010(Fighter *fighter);
f32 func_0023F238(Fighter *fighter);
f32 func_0023F258(Fighter *fighter);
s32 func_0023F330(Fighter *fighter);
s32 func_0023F350(Fighter *fighter);
s32 func_0023F370(Fighter *fighter);
s32 func_0023F390(Fighter *fighter);
s32 func_0023F3B0(Fighter *fighter);
s32 func_0023F3D0(Fighter *fighter);
s32 func_0023F3F0(Fighter *fighter);
s32 func_0023F410(Fighter *fighter);
s32 func_0023F420(Fighter *fighter);
s32 func_0023F430(Fighter *fighter);
s32 func_0023F440(Fighter *fighter);
s32 func_0023FB20(Fighter *fighter);
s32 func_00241050(Fighter *fighter, s32 arg1);
s32 func_002411E0(Fighter *fighter, s32 arg1);
s32 func_002418E8(Fighter *fighter, s32 arg1);
s32 func_00241990(Fighter *fighter, s32 arg1);
f32 func_00241A00(Fighter *fighter, s32 arg1);
f32 func_00241A58(Fighter *fighter, s32 arg1);
s32 func_00241BE0(Fighter *fighter, s32 arg1);
s32 func_00241C98(Fighter *fighter, s32 arg1);
f32 fabsf(f32 x); /* built in */

#define COUNT_ATTACK(count, num) \
    if (IS_BETWEEN(num, 0, 9)) { \
        (count)->unk0++; \
    } \
    if (IS_BETWEEN(num, 0xA, 0xF)) { \
        (count)->unk10++; \
    } \
    if (IS_BETWEEN(num, 0x11, 0x1F)) { \
        (count)->unk4++; \
    } \
    if (IS_BETWEEN(num, 0x20, 0x22)) { \
        (count)->unk24++; \
    } \
    if (IS_BETWEEN(num, 0x23, 0x25)) { \
        (count)->unk20++; \
    } \
    if (IS_BETWEEN(num, 0x26, 0x28)) { \
        (count)->unk14++; \
    } \
    if (IS_BETWEEN(num, 0x3D, 0x3F)) { \
        (count)->unk8++; \
    } \
    if (IS_BETWEEN(num, 0x40, 0x42)) { \
        (count)->unkC++; \
    } \
    if ((num) == 0x4A) { \
        (count)->unk1C++; \
    }

/* Counts an attack that begins. */
void func_001FCE88(Fighter *fighter, s32 num) {
    COUNT_ATTACK(&fighter->hitCount[0], num)
}

/* Counts an attack that hit the fighter. */
void func_001FCF88(Fighter *fighter, s32 num) {
    COUNT_ATTACK(&fighter->hitCount[1], num)
}

void func_001FD088(Fighter *fighter, s32 num) {
    if (IS_BETWEEN(num, 0, 9)) {
        func_00211418(fighter, 0x400);
    }
    if (IS_BETWEEN(num, 0x11, 0x25)) {
        func_00211418(fighter, 0x1000);
    }
    if (IS_BETWEEN(num, 0x33, 0x37)) {
        func_00211418(fighter, 0x4000);
    }
    if (IS_BETWEEN(num, 0x47, 0x48)) {
        func_00211418(fighter, 0x20000);
    }
    if (num == 0x4A) {
        func_00211418(fighter, 0x800);
    }
}

/* The time that the fight slows down for an attack that hits (guess). */
void func_001FD138(s32 num) {
    switch (num) {
    case 0x4:
    case 0x9:
    case 0xA:
    case 0xB:
    case 0xD:
    case 0xE:
    case 0x16:
    case 0x17:
    case 0x18:
    case 0x19:
    case 0x1A:
    case 0x20:
    case 0x21:
    case 0x22:
    case 0x23:
    case 0x24:
    case 0x25:
    case 0x26:
    case 0x2E:
    case 0x2F:
    case 0x30:
    case 0x31:
    case 0x32:
    case 0x3D:
    case 0x3E:
    case 0x3F:
    case 0x40:
    case 0x41:
    case 0x42:
    case 0x47:
    case 0x4A:
    case 0x4C:
    case 0x50:
    case 0x51:
    case 0x52:
    case 0x53:
    case 0x54:
    case 0x55:
    case 0x5B:
    case 0x5E:
    case 0x5F:
        func_00212890(30);
        break;
    case 0xC:
    case 0xF:
    case 0x1B:
    case 0x1C:
    case 0x1D:
    case 0x1E:
    case 0x1F:
    case 0x27:
    case 0x28:
    case 0x33:
    case 0x34:
    case 0x35:
    case 0x36:
    case 0x37:
    case 0x38:
    case 0x39:
    case 0x3A:
    case 0x3B:
    case 0x3C:
    case 0x48:
    case 0x49:
    case 0x4D:
    case 0x4E:
    case 0x4F:
    case 0x5C:
    case 0x5D:
    case 0x60:
    case 0x61:
    case 0x67:
        func_00212890(45);
        break;
    case 0x62:
    case 0x63:
    case 0x64:
    case 0x65:
    case 0x66:
        func_00212890(60);
        break;
    }
}

/* Turns the kind of a reaction into a number from 0 to 4 (guess). */
s32 func_001FD1A8(s32 kind) {
    switch (kind) {
    case 0xE:
    case 0xF:
        return 4;
    case 0x5:
    case 0x6:
    case 0x7:
    case 0x8:
    case 0x9:
    case 0xA:
    case 0x10:
    case 0x11:
        return 1;
    case 0x3:
    case 0x4:
    case 0xB:
    case 0x12:
    case 0x13:
    case 0x14:
        return 0;
    }
    return 0;
}

/* The state in which the fighter meets a hit: 0 none, 1 to 6 by its guard, 7 to 9 (guess). */
s32 func_001FD1F0(Fighter *fighter) {
    if (fighter->unk1514[5] > 0) {
        return 9;
    }
    if (func_00211310(fighter, 3, 0x200000)) {
        return 8;
    }
    switch (func_001FA390(fighter)) {
    case 0x100:
    case 0x101:
    case 0x10B:
        return 1;
    case 0x106:
    case 0x107:
        return 2;
    case 0x108:
    case 0x109:
        return 3;
    case 0x102:
    case 0x103:
        return 4;
    case 0x104:
    case 0x105:
        return 5;
    case 0xFD:
        return 6;
    case 0x192:
        return 8;
    case 0x10D:
        switch (func_00217488(fighter)) {
        case 0x66:
        case 0x67:
            return 7;
        }
        return 0;
    }
    return 0;
}

/* Begins a new hit when the motion has come to its next attack. */
void func_001FD300(Fighter *fighter) {
    FighterHit *hit = HIT(fighter);

    fighter->unkB48 = 1;
    if (func_00211310(fighter, 0, 0x80)) {
        func_002113C0(fighter, 4, 2, 0);
        func_002113C0(fighter, 4, 8, 0);
        func_002113C0(fighter, 4, 4, 0);
    }
    if (func_00211310(fighter, 2, 2)) {
        func_002113C0(fighter, 4, 1, 0);
    }
    if (fighter->chara->attack.unk1D >= 0) {
        if (hit->attack != fighter->chara->attack.unk1D) {
            func_002113C0(fighter, 4, 1, 0);
            fighter->unk1438++;
        }
    } else {
        if (hit->attack >= 0 && !func_00211310(fighter, 4, 1) && !func_00211310(fighter, 2, 2) &&
            fighter->chara->attack.unk1D == ~(s8)fighter->chara->attack.unk1C) {
            func_002113C0(fighter, 4, 8, 1);
        }
        func_002113C0(fighter, 4, 1, 0);
    }
    hit->attack = fighter->chara->attack.unk1D;
}

/* Marks the fighter when it is near enough to the other one. */
s32 func_001FD460(Fighter *fighter, Fighter *other) {
    VuVec pos;
    VuVec otherPos;
    VuVec way;
    f32 range;

    if (!func_00211310(fighter, 3, 0x10000)) {
        return 0;
    }
    func_00208DE8(fighter->side, pos, 3);
    func_00208DE8(other->side, otherPos, 3);
    range = func_00207EE8(fighter->side) * 5.0f;
    if (range < 20.0f) {
        range = 20.0f;
    }
    if (range > 150.0f) {
        range = 150.0f;
    }
    sceVu0SubVector(way, pos, otherPos);
    if (func_0029DFD0(way) < range) {
        func_002113C0(fighter, 4, 0x40, 1);
    }
    return 0;
}

/* The other fighter is dazzled when it is near and looks this way (guess). */
s32 func_001FD548(Fighter *fighter, Fighter *other) {
    VuVec pos;
    VuVec otherPos;
    VuVec way;
    f32 range;
    s32 flags;
    u32 kind;
    s32 time;

    if (!func_00211310(fighter, 3, 0x80000)) {
        return 0;
    }
    if (func_0023F410(other) & 0x20000) {
        return 0;
    }
    if ((func_0023F410(other) & 0x10000) && ((CharaHead *)other->chara)->unk8 == 0 &&
        !func_00202E80(other)->unk28) {
        return 0;
    }
    range = 100.0f;
    func_00208DE8(fighter->side, pos, 3);
    func_00208DE8(other->side, otherPos, 3);
    sceVu0SubVector(way, pos, otherPos);
    if (func_0029DFD0(way) > range) {
        return 0;
    }
    flags = func_001FA3A8(func_001FA390(other));
    if (flags & 0x100000) {
        if (flags & 0x1000000) {
            return 0;
        }
    } else {
        if (fabsf(func_002111E8(func_002112C8(fighter)->unkB4 - func_002112C8(other)->unkB4)) < HALF_PI) {
            return 0;
        }
    }
    time = 150;
    kind = func_00212320(fighter);
    switch (kind) {
    case 0:
    case 1:
        time = func_00241C98(fighter, kind);
        break;
    }
    other->unkB8C = time;
    other->unkB90 = time * 2;
    func_00212DD8(other, 0);
    if (flags & 0x100000) {
        other->unkB48 = 13;
    } else {
        other->unkB48 = 3;
    }
    return 1;
}

/* Takes levels away from the other fighter. */
s32 func_001FD718(Fighter *fighter, Fighter *other) {
    if (!func_00211310(fighter, 3, 0x100000)) {
        return 0;
    }
    if (!func_00211310(other, 0, 1)) {
        return 0;
    }
    if (!func_00211310(fighter, 1, 1)) {
        return 0;
    }
    if (func_00211310(fighter, 0, 0x400)) {
        return 0;
    }
    if (!func_00211310(other, 0, 0x4000) && !(func_0023F430(other) & 0x80)) {
        if (func_0023F420(fighter) & 0x100000) {
            func_00203888(other, 20000, 0);
        }
        if (func_00203C58(fighter, 0x400000)) {
            func_00203888(other, 20000, 0);
        }
    }
    if (func_00203C58(fighter, 0x1000000)) {
        other->unk1188 = 0;
    }
    if (func_00203C58(fighter, 0x100000000000)) {
        s32 value = other->unk1188 - 50000;

        if (value < 0) {
            value = 0;
        }
        other->unk1188 = value;
    }
    if (func_00203C58(fighter, 0x4000000)) {
        func_00203A10(other, KI_UNIT);
    }
    return 1;
}

/* The same for every pair of fighters. */
void func_001FD870(void) {
    s32 i;
    s32 j;

    for (i = 0; i < func_00211270(); i++) {
        for (j = 0; j < func_00211270(); j++) {
            if (i != j) {
                func_001FD460(func_00211288(i), func_00211288(j));
                func_001FD548(func_00211288(i), func_00211288(j));
                func_001FD718(func_00211288(i), func_00211288(j));
            }
        }
    }
}

/* The fighters that try to grab the other one: says whether one has got it (guess). */
s32 func_001FD940(void) {
    Fighter *fighter;
    Fighter *other;
    s32 value;
    s32 flags;
    s32 otherFlags;
    s32 bits;
    s32 isRandom;
    s32 has8000;
    s32 isOn;
    s32 i;

    for (i = 0; i < func_00211270(); i++) {
        fighter = func_00211288(i);
        other = func_00211288(func_00210DD8(fighter));
        if (func_00211310(fighter, 7, 0x80000) && func_00211310(other, 7, 0x80000) &&
            (func_00217BD0(fighter) || func_00217BD0(other)) && func_00211310(fighter, 0, 0x400000) &&
            func_00211310(other, 0, 0x400000)) {
            func_002113C0(fighter, 7, 0x4000, 1);
            func_002113C0(other, 7, 0x4000, 1);
            func_002113C0(fighter, 3, 0xE, 1);
            func_002113C0(other, 3, 0xE, 1);
            fighter->nextDelay = 6;
            other->nextDelay = 6;
            fighter->unk98C = 0;
            other->unk98C = 0;
            func_0020FC38(fighter, 0x4F);
            func_0020FC38(other, 0x4B);
            return 1;
        }
        if (!func_00211310(fighter, 3, 0x200)) {
            continue;
        }
        if (!func_00217BD0(fighter)) {
            continue;
        }
        value = 0;
        flags = func_001FA3A8(func_001FA390(fighter));
        otherFlags = func_001FA3A8(func_001FA390(other));
        if (flags & 0x4000000) {
            value = 20000;
            fighter->unkA70 = 2;
        }
        if (flags & 0x8000000) {
            value = 20000;
            fighter->unkA70 = 3;
        }
        if (flags & 0x10000000) {
            value = 40000;
            fighter->unkA70 = 4;
        }
        bits = func_002411E0(fighter, fighter->unkA70);
        if (func_00211310(other, 3, 1) || (otherFlags & 0x100000)) {
            func_002113C0(fighter, 4, 0x1000000, 1);
            continue;
        }
        if (func_0023F440(other) == 4 && !(bits & 0x100000)) {
            func_002113C0(fighter, 4, 0x2000000, 1);
            func_002113C0(fighter, 9, 0x4000000, 1);
            func_00206958(fighter, 0x8000000);
            continue;
        }
        if (func_001FD1F0(other) == 8 &&
            fabsf(func_002111E8(func_002112C8(fighter)->unkB4 - func_002112C8(other)->unkB4)) > HALF_PI &&
            !(bits & 1) && !func_00203C58(fighter, 0x10000000)) {
            func_002113C0(fighter, 4, 0x2000000, 1);
            func_002113C0(fighter, 9, 0x4000000, 1);
            func_00206958(other, 0x1000000);
            func_002113C0(other, 4, 0x2000, 1);
            func_002113C0(other, 6, 1, 1);
            other->unkB64 = func_002111E8(func_002112C8(fighter)->unkB4 + PI);
            other->unkB68 = 0.0f;
            func_00203888(other, value, 0);
            if (func_00203C08(other)) {
                func_002113C0(other, 0, 0x4000, 1);
            }
            continue;
        }
        if (other->unk1178 > 0 && (otherFlags & MOTION_GUARDS)) {
            func_002113C0(fighter, 4, 0x1000000, 1);
            func_002113C0(other, 4, 0x80000000, 1);
            func_00203968(other, 50000);
            continue;
        }
        if (other->unkAC4[1] > 0 && (otherFlags & MOTION_GUARDS)) {
            other->unkAC4[1]--;
            func_002113C0(fighter, 4, 0x1000000, 1);
            func_002113C0(other, 4, 0x80000000, 1);
            switch (other->unkAC4[3]) {
            case 0:
                func_002113C0(other, 15, 0x400, 1);
                break;
            case 1:
                func_002113C0(other, 15, 0x800, 1);
                break;
            }
            continue;
        }
        if (other->unkAC4[2] > 0 && (otherFlags & MOTION_GUARDS)) {
            other->unkAC4[2]--;
            func_002113C0(fighter, 4, 0x1000000, 1);
            func_002113C0(other, 4, 0x40000000, 1);
            switch (other->unkAC4[3]) {
            case 0:
                func_002113C0(other, 15, 0x400, 1);
                break;
            case 1:
                func_002113C0(other, 15, 0x800, 1);
                break;
            }
            continue;
        }
        if (func_00203C58(other, 0x100000000) && !func_002127F8(other) && func_00211310(other, 0, 0x4000) &&
            func_00202E80(other)->unk2B) {
            func_002113C0(fighter, 4, 0x1000000, 1);
            func_002113C0(other, 4, 0x20000000, 1);
            func_002113C0(other, 0, 0x4000, 0);
            continue;
        }
        if (!func_00211310(fighter, 0, 0x400000)) {
            func_002113C0(fighter, 4, 0x1000000, 1);
            continue;
        }
        isRandom = 0;
        isOn = 1;
        func_002113C0(fighter, 4, 0x800000, 1);
        fighter->unkA74 = func_00241050(fighter, fighter->unkA70);
        fighter->unkA80 = func_00241BE0(fighter, fighter->unkA70);
        fighter->unkA7C = func_00241990(fighter, fighter->unkA70);
        func_002113C0(fighter, 6, 1, 1);
        fighter->unkB64 = func_002112C8(fighter)->unkB4;
        fighter->unkB68 = 0.0f;
        if (bits & 0x8000) {
            has8000 = 1;
        } else {
            has8000 = 0;
        }
        if (bits & 0x80) {
            isRandom = func_002129F0(2) != 0;
        }
        fighter->unkA85 = isRandom;
        fighter->unkA78 = func_002418E8(fighter, fighter->unkA70);
        if (bits & 0x800) {
            fighter->unkA84 = isOn;
            fighter->unkA88 = func_00241A00(fighter, fighter->unkA70);
            fighter->unkA8C = func_00241A58(fighter, fighter->unkA70);
        } else {
            fighter->unkA84 = 0;
            fighter->unkA88 = 0.0f;
            fighter->unkA8C = 0.0f;
        }
        other->unkB48 = 0x20;
        other->unkA70 = fighter->unkA70;
        other->unkA74 = fighter->unkA74;
        other->unkA80 = -1;
        other->unkA7C = fighter->unkA7C;
        other->unkA78 = fighter->unkA78;
        other->unkA84 = fighter->unkA84;
        other->unkA88 = fighter->unkA88;
        other->unkA8C = fighter->unkA8C;
        other->unkA85 = fighter->unkA85;
        func_002113C0(other, 6, 1, 1);
other->unkB64 = fighter->unkB64;
other->unkB68 = fighter->unkB68;
other->unkB5C = other->unkB64;
other->unkB54 = has8000;
        func_002113C0(fighter, 3, 0xE, 1);
        func_002113C0(other, 3, 0xE, 1);
        if (!(D_00387930->flags & FIGHTERS_FLAG_4)) {
            D_00387930->flags |= FIGHTERS_FLAG_4;
            func_002113C0(fighter, 16, 0x4000000, 1);
        }
        func_002113C0(fighter, 9, 0x200000, 1);
        return 1;
    }
    return 0;
}

/* Says whether the attack can hit the other fighter; one kind of attack has no effect from behind (guess). */
s32 func_001FE0F8(Fighter *fighter, s32 side) {
    Fighter *other = func_00211288(side);
    s32 isBehind = 0;
    f32 yaw;
    s32 flags;

    yaw = func_002111E8(func_002112C8(other)->unk10[1] + func_002112C8(other)->unk94);
    if (fabsf(func_002111E8(yaw - func_002112C8(fighter)->unkB4)) < HALF_PI) {
        isBehind = 1;
    }
    flags = func_001FA3A8(func_001FA390(other));
    if (func_0023E520(fighter) == 0x4C) {
        if (flags & 0x100000) {
            if (flags & 0x1000000) {
                return 0;
            }
        }
        if (isBehind) {
            return 0;
        }
    }
    return 1;
}

/* The same for what the other fighter has against it; 0: it was stopped. */
s32 func_001FE1E8(Fighter *fighter, s32 side) {
    Fighter *other = func_00211288(side);

    if (func_00203C58(other, 0x100000000) && !func_002127F8(other) && func_00211310(other, 0, 0x4000) &&
        func_00202E80(other)->unk2B) {
        func_002113C0(other, 4, 0x20000000, 1);
        func_002113C0(other, 0, 0x4000, 0);
        return 0;
    }
    if (!func_00212820(other)) {
        return 1;
    }
    if (func_001FA3A8(func_001FA390(other)) & MOTION_GUARDS) {
        if (other->unk1164 > 0 && (func_0023EFB8(fighter) & 1)) {
            func_002113C0(other, 4, 0x20000000, 1);
            func_00203968(other, 20000);
            func_002113C0(other, 16, 0x800000, 1);
            other->unk14A8++;
            return 0;
        }
        if (other->unkAC4[1] > 0) {
            other->unkAC4[1]--;
            func_002113C0(other, 4, 0x20000000, 1);
            switch (other->unkAC4[3]) {
            case 0:
                func_002113C0(other, 15, 0x400, 1);
                break;
            case 1:
                func_002113C0(other, 15, 0x800, 1);
                break;
            }
            return 0;
        }
        if (other->unkAC4[2] > 0) {
            other->unkAC4[2]--;
            func_002113C0(other, 4, 0x40000000, 1);
            switch (other->unkAC4[3]) {
            case 0:
                func_002113C0(other, 15, 0x400, 1);
                break;
            case 1:
                func_002113C0(other, 15, 0x800, 1);
                break;
            }
            return 0;
        }
    }
    if (func_00211310(other, 3, 0x8000) && func_0023F3D0(fighter) == 4) {
        func_002113C0(other, 4, 0x20000000, 1);
        func_002113C0(other, 16, 0x400000, 1);
        func_00203888(other, func_0023FB20(other), 0);
        return 0;
    }
    return 1;
}

/* Some motions are only touched by attacks with a bit of their own. */
s32 func_001FE498(Fighter *fighter, s32 side) {
    if (func_001FA3A8(func_001FA390(func_00211288(side))) & 0x40000) {
        if (func_0023EFB8(fighter) & 2) {
            return 0;
        }
        return 1;
    }
    return 1;
}

/* What the attack does by itself, whatever it meets. */
#define ADD_ATTACK_BITS(fighter) \
    if (func_0023EFB8(fighter) & 0x10000) { \
        func_00206958(fighter, 0x20000000); \
    } \
    if (func_0023EFB8(fighter) & 0x20000) { \
        func_00206958(fighter, 0x40000000); \
    } \
    if (func_0023EFB8(fighter) & 0x40000) { \
        func_00206958(fighter, 0x80000000); \
    }

#define PUSH_AWAY(fighter, other) func_0020E4B0(other, func_002112C8(fighter)->unkB4, func_0023F010(fighter))

/* The attack is guarded. */
void func_001FE4F8(Fighter *fighter, Fighter *other) {
    func_00206958(fighter, 0x400000);
    ADD_ATTACK_BITS(fighter)
    func_002113C0(fighter, 5, 8, 0);
    func_002113C0(fighter, 4, 4, 1);
    fighter->unk1440++;
    PUSH_AWAY(fighter, other);
    switch (func_0023F3F0(fighter)) {
    case 0:
        func_002113C0(other, 4, 0x200, 1);
        break;
    case 1:
        func_002113C0(other, 4, 0x400, 1);
        break;
    case 2:
        func_002113C0(other, 4, 0x400, 1);
        break;
    default:
        func_002113C0(other, 4, 0x200, 1);
        break;
    }
    func_001FCF88(other, func_0023E520(fighter));
    func_00211418(other, 0x800000);
}

/* Both attacks meet. */
void func_001FE698(Fighter *fighter, Fighter *other) {
    f32 power;
    f32 time;

    func_00206958(fighter, 0x4000000);
    ADD_ATTACK_BITS(fighter)
    func_002113C0(fighter, 5, 8, 0);
    func_002113C0(fighter, 4, 4, 1);
    func_002113C0(fighter, 16, 0x10000000, 1);
    func_002113C0(other, 16, 0x10000000, 1);
    func_001FCF88(other, func_0023E520(fighter));
    power = func_0023F238(fighter);
    time = func_0023F258(fighter);
    if (func_0023EFB8(fighter) & 0x800) {
        func_001FBE80(fighter, power, time);
    }
    func_001FBE80(other, power, time);
    func_00212AA0(fighter, power * 0.5f, time * 0.5f);
    func_00212AA0(other, power * 0.5f, time * 0.5f);
}

/* The other fighter has pressed something in time (guess). */
void func_001FE828(Fighter *fighter, Fighter *other) {
    func_00206958(fighter, 0x400000);
    ADD_ATTACK_BITS(fighter)
    func_002113C0(fighter, 5, 8, 0);
    func_002113C0(fighter, 4, 4, 1);
    fighter->unk1440++;
    PUSH_AWAY(fighter, other);
    if (func_00207C30(other, 12)) {
        func_002113C0(other, 4, 0x4000, 1);
    }
    if (func_00207C30(other, 13)) {
        func_002113C0(other, 4, 0x8000, 1);
    }
    if (func_00207C30(other, 14)) {
        func_002113C0(other, 4, 0x10000, 1);
    }
    if (func_00207C30(other, 15)) {
        func_002113C0(other, 4, 0x20000, 1);
    }
    if (!func_00207C30(other, 8)) {
        func_002113C0(other, 4, 0x40000, 1);
    }
    func_001FCF88(other, func_0023E520(fighter));
}

/* The attack is turned against the fighter itself (guess). */
void func_001FE9F0(Fighter *fighter, Fighter *other) {
    func_002113C0(fighter, 4, 0x1000, 1);
    func_002113C0(fighter, 5, 8, 0);
    func_002113C0(fighter, 5, 0x200, 1);
    fighter->unk9B4 += 30000;
    if (fighter->unk9B4 > KI_UNIT) {
        fighter->unk9B4 = KI_UNIT;
    }
    func_002113C0(fighter, 16, 0x2000, 1);
    func_00206958(other, 0x1000000);
    PUSH_AWAY(fighter, other);
    func_002113C0(other, 4, 0x2000, 1);
    func_00203888(other, func_0023ED70(fighter), 0);
    if (func_00203C08(other)) {
        func_002113C0(other, 0, 0x4000, 1);
    }
    func_001FCF88(other, func_0023E520(fighter));
}

/* The guard is broken (guess). */
void func_001FEB28(Fighter *fighter, Fighter *other) {
    func_00206958(fighter, 0x2000000);
    ADD_ATTACK_BITS(fighter)
    func_002113C0(fighter, 4, 0x200000, 1);
    fighter->unk1440++;
    PUSH_AWAY(fighter, other);
    func_002113C0(other, 4, 0x100000, 1);
    func_00203968(other, 50000);
    func_001FCF88(other, func_0023E520(fighter));
    func_00211418(other, 0x800000);
}

void func_001FEC50(Fighter *fighter, Fighter *other) {
    func_00206958(fighter, 0x10000000);
    ADD_ATTACK_BITS(fighter)
    func_002113C0(fighter, 4, 0x200000, 1);
    fighter->nextDelay = 2;
    fighter->unk98C = 1;
    fighter->unk1440++;
    func_002113C0(other, 4, 0x10, 1);
    func_00212DD8(other, 0x12);
    other->nextDelay = 3;
    other->unk98C = 0;
    func_00203888(other, func_0023FB20(other), 0);
    func_002113C0(other, 16, 0x400000, 1);
    func_001FCF88(other, func_0023E520(fighter));
}

void func_001FED88(Fighter *fighter, Fighter *other) {
    func_00206958(fighter, 0x2000000);
    ADD_ATTACK_BITS(fighter)
    func_002113C0(fighter, 4, 0x200000, 1);
    fighter->nextDelay = 2;
    fighter->unk98C = 1;
    fighter->unk1440++;
    PUSH_AWAY(fighter, other);
    func_002113C0(other, 4, 0x400000, 1);
    func_002113C0(other, 16, 0x200000, 1);
    func_00203968(other, 50000);
    other->nextDelay = 3;
    other->unk98C = 0;
    func_001FCF88(other, func_0023E520(fighter));
}

void func_001FEED0(Fighter *fighter, Fighter *other) {
    f32 speed;

    func_00206958(fighter, 0x400000);
    ADD_ATTACK_BITS(fighter)
    func_002113C0(fighter, 5, 8, 0);
    func_002113C0(fighter, 4, 4, 1);
    fighter->unk1440++;
    speed = func_0023F010(fighter);
    if (speed < 2.7777775f) {
        speed = 2.7777775f;
    }
    func_0020E4B0(other, func_002112C8(fighter)->unkB4, speed);
    func_002113C0(other, 16, 0x1000000, 1);
    func_001FCF88(other, func_0023E520(fighter));
}

/* What the attack does to a fighter that guards or is in another special state; 0: it did something. */
s32 func_001FF008(Fighter *fighter, s32 side) {
    s32 kind = 0;
    Fighter *other = func_00211288(side);
    s32 state = func_001FD1F0(other);
    f32 power;
    f32 time;

    if (state != 9) {
        f32 yaw = func_002111E8(func_002112C8(other)->unk10[1] + func_002112C8(other)->unk94);

        if (fabsf(func_002111E8(yaw - func_002112C8(fighter)->unkB4)) < HALF_PI) {
            return 1;
        }
    }
    if (func_00211310(other, 3, 0x2000) && other->unk116C > 0 && func_00212820(other)) {
        func_001FED88(fighter, other);
        return 0;
    }
    if (func_00211310(other, 3, 0x40000) && (u32)func_0023E520(fighter) < 10) {
        func_001FE698(fighter, other);
        return 0;
    }
    if (func_00211310(other, 3, 0x4000) && (func_0023EFB8(fighter) & 0x10) && func_00212820(other) &&
        func_00207C30(other, 2)) {
        s32 isCaught = 0;
        s32 what;

        if (func_00207C30(other, 12)) {
            what = func_0023F350(fighter);
            if (what == 0 || what == 2) {
                isCaught = 1;
            }
        }
        if (func_00207C30(other, 13)) {
            what = func_0023F370(fighter);
            if (what == 0 || what == 2) {
                isCaught = 1;
            }
        }
        if (func_00207C30(other, 14)) {
            what = func_0023F390(fighter);
            if (what == 0 || what == 2) {
                isCaught = 1;
            }
        }
        if (func_00207C30(other, 15)) {
            what = func_0023F350(fighter);
            if (what == 0 || what == 2) {
                isCaught = 1;
            }
        }
        if (!func_00207C30(other, 8)) {
            what = func_0023F330(fighter);
            if (what == 0 || what == 2) {
                isCaught = 1;
            }
        }
        if (isCaught) {
            func_001FE828(fighter, other);
            return 0;
        }
    }
    if (state == 0) {
        return 1;
    }
    switch (state) {
    case 4:
        kind = func_0023F350(fighter);
        break;
    case 5:
        kind = func_0023F370(fighter);
        break;
    case 2:
        kind = func_0023F390(fighter);
        break;
    case 3:
        kind = func_0023F3B0(fighter);
        break;
    case 7:
        kind = func_0023F3D0(fighter);
        break;
    case 1:
    case 8:
        kind = func_0023F330(fighter);
        break;
    case 6:
    case 9:
        kind = 0;
        break;
    }
    if (kind == 3) {
        return 1;
    }
    switch (kind) {
    case 0:
        if (state == 8) {
            func_001FEED0(fighter, other);
        } else {
            func_001FE4F8(fighter, other);
        }
        break;
    case 1:
        func_001FE9F0(fighter, other);
        break;
    case 2:
        func_001FEB28(fighter, other);
        break;
    case 4:
        func_001FEC50(fighter, other);
        break;
    }
    power = func_0023F238(fighter);
    time = func_0023F258(fighter);
    if (func_0023EFB8(fighter) & 0x800) {
        func_001FBE80(fighter, power, time);
    }
    func_001FBE80(other, power, time);
    func_00212AA0(fighter, power * 0.5f, time * 0.5f);
    func_00212AA0(other, power * 0.5f, time * 0.5f);
    return 0;
}

/* The attack 0x4A: a grab (guess); 0: it has got the other one or was thrown off. */
s32 func_001FF478(Fighter *fighter, s32 side) {
    Fighter *other = func_00211288(side);
    s32 flags;

    if (func_0023E520(fighter) != 0x4A) {
        return 1;
    }
    if (func_0023F440(other) == 4 || ((func_0023F410(other) & 0x4000) && (func_0023EFB8(fighter) & 0x4000))) {
        func_002113C0(fighter, 4, 0x8000000, 1);
        func_0020FC38(other, 0x44);
        func_00212DD8(fighter, 0);
        func_001FCF88(other, func_0023E520(fighter));
        return 0;
    }
    if (!func_00212820(other)) {
        return 1;
    }
    flags = func_001FA3A8(func_001FA390(other));
    if ((flags & 0x31) && !(flags & 0x100000) &&
        fabsf(func_002111E8(func_002112C8(fighter)->unkB4 - func_002112C8(other)->unkB4)) > HALF_PI &&
        other->unk1174 > 0) {
        func_002113C0(fighter, 4, 0x8000000, 1);
        func_002113C0(other, 4, 0x10000000, 1);
        func_0020FC38(other, 0x44);
        func_00212DD8(fighter, 0);
        func_00212DD8(other, 0x11);
        func_001FCF88(other, func_0023E520(fighter));
        func_00211418(other, 0x4000000);
        return 0;
    }
    return 1;
}

/* Looks whether the fighter's attack hits the other one and what comes of it. */
void func_001FF648(Fighter *fighter) {
    FighterHit *hit = HIT(fighter);
    Fighter *other;
    s32 side;
    s32 isHit;

    if (func_00211310(fighter, 4, 1)) {
        return;
    }
    if (func_0023E520(fighter) == -1) {
        return;
    }
    if (!(fighter->chara->contact.flags & 0xF000000) && !func_00211310(fighter, 4, 0x40)) {
        return;
    }
    side = func_00210DD8(fighter);
    other = func_00211288(side);
    if (!func_00211310(other, 3, 1)) {
        isHit = 0;
        if (fabsf(func_00210A98(fighter)) < HALF_PI) {
            isHit = 1;
        }
        if (func_0023EFB8(fighter) & 8) {
            isHit = 1;
        }
        if (isHit) {
            func_002113C0(fighter, 4, 1, 1);
            if (!func_001FE0F8(fighter, side) || !func_001FE1E8(fighter, side) || !func_001FE498(fighter, side)) {
                func_002113C0(fighter, 4, 8, 1);
            } else if (!func_001FF008(fighter, side)) {
                func_00203310(other, func_0023EBD8(fighter), 12);
            } else if (func_001FF478(fighter, side)) {
                hit->side = side;
            }
        }
    } else {
        func_002113C0(fighter, 4, 1, 1);
        func_002113C0(fighter, 4, 8, 1);
    }
}

/* Two fighters that hit each other in the same picture: the stronger attack counts, equal ones meet. */
void func_001FF818(void) {
    s32 i;
    s32 j;

    for (i = 0; i < func_00211270(); i++) {
        for (j = i + 1; j < func_00211270(); j++) {
            Fighter *fighter = func_00211288(i);
            Fighter *other = func_00211288(j);
            FighterHit *hit = HIT(fighter);
            FighterHit *otherHit = HIT(other);
            s32 power;
            s32 otherPower;

            if (hit->side != other->side || otherHit->side != fighter->side) {
                continue;
            }
            power = func_0023EAC0(fighter);
            otherPower = func_0023EAC0(other);
            if (power > otherPower) {
                otherHit->side = -1;
            } else if (power < otherPower) {
                hit->side = -1;
            } else {
                hit->side = -1;
                otherHit->side = -1;
                func_00206958(fighter, 0x4000000);
                func_00206958(other, 0x4000000);
                func_001FBE80(fighter, 2.0f, 0.3f);
                func_001FBE80(other, 2.0f, 0.3f);
                func_00212AA0(fighter, 1.0f, 0.1f);
                func_00212AA0(other, 1.0f, 0.1f);
                func_002113C0(fighter, 16, 0x10000000, 1);
                func_002113C0(other, 16, 0x10000000, 1);
            }
        }
    }
}
