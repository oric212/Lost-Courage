# Roadmap

1. **Open functions.** Written, but not matching yet; eight functions, and thousands of shapes were tried; they need a new idea ([open_questions.md](open_questions.md)).
2. **Better names.** The functions still called `func_...` (about 80; most are empty or never called), and names marked `// guess`; BT3's names help where both games share code.
3. **Shared structures.** Some screens reach `GameWork` and `SaveData` through structures of their own, because the arrays there have another shape for the compiler: `DuelGame` and `DuelSave` (`menu/duel.h`), `UltimateGame` and `UltimateSave` (`menu/ultimate.h`), `TourGame` and `SaveTour` (`menu/tour.h`), `TRAINING` (`menu/training.h`), `SaveBlock` (`menu/save_block.h`).
4. **Native version from this C.** Planned in [native_plan.md](native_plan.md); its decisions wait for the user. `port/` stays as it is upstream; its rules forbid copying decompiled code.

Done: all of the game's own code is written in C, in the main executable and in the menu overlay ([status.md](status.md)).

Library code (CRI, Sony, C library) is named but not decompiled: it stays assembly and does not count in the progress figures.
