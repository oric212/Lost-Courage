# Roadmap

1. **Rest of the main executable,** drawing from 0x2806E0, and the story from 0x2A8D90.
2. **The menu overlay** `DBZP.BIN`, 476 functions; three screens are done.
3. **Better names.** Functions still called `func_...`, and names marked `// guess`; BT3's names help where both games share code.
4. **Open functions,** 93 so far, when a new idea or a finished neighbour helps ([open_questions.md](open_questions.md)).
5. **Use in the port.** Replace recompiled functions in `port/` by decompiled ones where that helps, checked with its state comparison.

Done: start-up and files, the battle with its effects, the fighters ([status.md](status.md)).

Library code (CRI, Sony, C library) is named but not decompiled: it stays assembly and does not count in the progress figures.

For scale: the game's own code is about 7,000 functions in the main executable and 500 in the overlay. This is long-term work, done module by module.
