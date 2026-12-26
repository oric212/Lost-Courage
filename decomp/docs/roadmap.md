# Roadmap

1. **Better names.** The functions still called `func_...` (about 80; most are empty or never called), and names marked `// guess`; BT3's names help where both games share code.
2. **Shared structures.** Some screens reach `GameWork` and `SaveData` through structures of their own, because the arrays there have another shape for the compiler: `DuelGame` and `DuelSave` (`menu/duel.h`), `UltimateGame` and `UltimateSave` (`menu/ultimate.h`), `TourGame` and `SaveTour` (`menu/tour.h`), `TRAINING` (`menu/training.h`), `SaveBlock` (`menu/save_block.h`).
3. **Native PC version.** [Lost Courage](https://github.com/oric212/Lost-Courage) compiles this C, and takes the libraries and the PS2's system functions as recompiled code. Its plan is `docs/plan.md` there. What it needs changed in the C is changed here, and both images stay byte-identical.

Done: all of the game's own code is written in matching C, in the main executable and in the menu overlay ([status.md](status.md)).

Library code (CRI, Sony, C library) is named but not decompiled: it stays assembly and does not count in the progress figures.
