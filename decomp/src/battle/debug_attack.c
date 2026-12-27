#ifdef BT2_PC
#include "common.h"
#include "battle/fighter.h"
#include "pc_settings.h"

/*
 * Only in the PC version, not in the original game: a debug option for tool runs (BT2_DEBUG_ATTACK), off in a player's
 * game. The fighter of side 0 begins a chosen state again and again, wherever it stands and whatever ki it has: 0xAC to
 * 0xAE are its three large attacks as blasts, 0xB8 to 0xBA the same three as attacks in which it flies at the other one.
 * -1: all six in turn. The original game's code hangs with some of them too (character 5: thrown so far that the search
 * for the stage's walls does not end).
 */

#define FIRST 200 /* pictures until the first one */
#define EVERY 420

s32 Fighter_GetState(Fighter *fighter);

/* The state to begin now, or -1. */
s32 DebugAttack_GetState(Fighter *fighter) {
    static s32 count;
    s32 state = PC_SETTINGS->debugAttack;
    s32 turn;

    if (state == 0 || fighter->side != 0) {
        return -1;
    }
    if (++count % EVERY != FIRST) {
        return -1;
    }
    if (Fighter_GetState(fighter) >= 0x81) {
        count--; /* It is hit, thrown or attacks: it waits. */
        return -1;
    }
    if (state == -1) {
        turn = count / EVERY % 6;
        state = turn < 3 ? 0xB8 + turn : 0xAC + turn - 3;
    }
    return state;
}
#endif
