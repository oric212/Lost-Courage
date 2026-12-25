# Roadmap

1. **Open functions.** Written, but not matching yet; eight functions, and thousands of shapes were tried; they need a new idea ([open_questions.md](open_questions.md)).
2. **Better names.** The functions still called `func_...` (about 80; most are empty or never called), and names marked `// guess`; BT3's names help where both games share code.
3. **Shared structures.** Some screens reach `GameWork` and `SaveData` through structures of their own, because the arrays there have another shape for the compiler: `DuelGame` and `DuelSave` (`menu/duel.h`), `UltimateGame` and `UltimateSave` (`menu/ultimate.h`), `TourGame` and `SaveTour` (`menu/tour.h`), `TRAINING` (`menu/training.h`), `SaveBlock` (`menu/save_block.h`).
4. **Native version from this C.** To be planned with the user when the matching work is done (2026-12-25). Until then `port/` stays as it is upstream; its rules forbid copying decompiled code. The port already plays the whole game with recompiled code. For a build from this C it would need, group by group, each compared with the original:
   - structures and saved data that hold 32-bit addresses, made to work with 64-bit pointers
   - replacements for what only the PS2 has: vector math in assembly, packets for the graphics chip, the Sony and CRI libraries; the user suggests emulating them in part, by the approach of the BT3 project (its method, not its code). The runtime of `port/` already draws the packets and stands in for the libraries
   - links to the port's graphics, sound, disc, save and controller code
   - prototypes that agree with the definitions everywhere, and values that the C leaves unset ([open_questions.md](open_questions.md), [original_bugs.md](original_bugs.md))
   - a check of the functions that do not match yet, since their C would run in place of the assembly

Done: all of the game's own code is written in C, in the main executable and in the menu overlay ([status.md](status.md)).

Library code (CRI, Sony, C library) is named but not decompiled: it stays assembly and does not count in the progress figures.
