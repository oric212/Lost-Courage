# Bugs in the original game

Mistakes of the original code that showed while it was decompiled. The C keeps them, because it must give the original bytes. Each entry says what the code does (seen in the matching code) and what was probably meant (a guess). Unused code and parameters without a use are not listed.

- **Guarding: the same bit is tested twice** (`func_00224130`, `src/battle/fighter_guard.c`, states 0x3A to 0x40). While a fighter shows that a hit met its guard, bit 0x200 of word 4 starts that motion again. The `else if` behind it tests bit 0x200 once more, so its motion 0x10B never starts there; 0x400 was probably meant. The effect is probably small: further down the same function tests 0x400 and starts motion 0x10B itself.
- **Restart of a battle: a shift instead of a test** (`Battle_Restart`, `src/battle/battle_main.c`). Whether fighter `i` is loaded anew depends, among other things, on `(gBattle->flags2 << (1 << i)) != 0`. That is true for both fighters with nearly any bit set; a test of one bit for each fighter was probably meant. The effect, as far as the code shows: a fighter can be loaded anew without need.
- **Ribbons: the chosen colour is lost** (`Ribbon_GetColor`, `src/battle/ribbon.c`). The function gets the colour by value, so the five colours that it sets never reach `Ribbon_Draw`, which then draws in grey. Nothing that creates such a ribbon has been found, so the game probably never shows it.
- **Repeated ki shots: a state asks for the wrong states** (`func_002338B8`, `src/battle/fighter_blast.c`, states 0xB5 to 0xB7). When bit 0x4000000 of word 4 is set, the state that follows is chosen by the fighter's own state, but the code compares it with 0xAC to 0xAE, which it never is here. So the change to 0xCD, 0xCE or 0xCF never happens; 0xB5 to 0xB7 were probably meant (the code looks copied from the states 0xAC to 0xAE).

## Possible bugs

Seen in the code, but it is not known whether the game can get there.

- **Coming back after vanishing: a motion without its case** (`func_0022FA88`, `src/battle/fighter_land.c`, state 0xD9). The motion that follows comes from `func_00217DC0`, which can also return 0x1A4 (for some characters in flight). The `switch` knows only 0, 1, 0x32 and 0x33, so with 0x1A4 the state would never say that it is over; a case 0x1A4 was probably meant.
