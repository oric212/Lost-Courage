# Roadmap

1. **Rest of the main executable,** the models from 0x25E2D0, the stage from 0x2712B0, then loading screen, drawing and sound.
2. **The menu overlay** `DBZP.BIN`, about 500 functions.
3. **Better names.** Functions still called `func_...`, and names marked `// guess`; BT3's names help where both games share code.
4. **Open functions,** 77 so far, when a new idea or a finished neighbour helps ([open_questions.md](open_questions.md)).
5. **Use in the port.** Replace recompiled functions in `port/` by decompiled ones where that helps, checked with its state comparison.

Done: start-up and files, the battle with its effects, the fighters ([status.md](status.md)).

Library code (CRI, Sony, C library) is named but not decompiled: it stays assembly and does not count in the progress figures.

For scale: the game's own code is about 7,000 functions in the main executable and 500 in the overlay. This is long-term work, done module by module.
