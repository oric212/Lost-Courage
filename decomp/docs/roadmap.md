# Roadmap

1. **Open functions.** Written, but not matching yet; they need a new idea or a finished neighbour ([open_questions.md](open_questions.md)).
2. **Better names.** Functions still called `func_...`, and names marked `// guess`; BT3's names help where both games share code.
3. **Shared structures.** Some screens reach `GameWork` and `SaveData` through structures of their own, because the arrays there have another shape for the compiler: `DuelGame` and `DuelSave` (`menu/duel.h`), `UltimateGame` and `UltimateSave` (`menu/ultimate.h`), `TourGame` and `SaveTour` (`menu/tour.h`), `TRAINING` (`menu/training.h`), `SaveBlock` (`menu/save_block.h`).
4. **Use in the port.** Replace recompiled functions in `port/` by decompiled ones where that helps, checked with its state comparison.

Done: all of the game's own code is written in C, in the main executable and in the menu overlay ([status.md](status.md)).

Library code (CRI, Sony, C library) is named but not decompiled: it stays assembly and does not count in the progress figures.
