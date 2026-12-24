# Roadmap

1. **Toolchain.** `setup_tools.py --go`, then split both images and rebuild them byte-identical from assembly alone. Everything later depends on this check.
2. **Prove the compiler.** Match a handful of small game functions, first `Overlay_Load` and its neighbours from 0x100258. This settles the flags for BT2.
3. **Boot and system layer,** 0x100258 onward: display lists, files and archives, pads, sound, memory.
4. **Names from BT3.** Recognise functions that both games share by their structure, and carry the names over as guesses.
5. **Battle code,** the largest part of the 1.78 MB of game code: fighter, actions, hits, effects, stage, CPU opponent.
6. **Menus:** the screens around 0x244708 and the overlay `DBZP.BIN`.
7. **Use in the port.** Replace recompiled functions in `port/` by decompiled ones where that helps, checked with its state comparison.

Library code (CRI, Sony, C library) is named but not decompiled: it stays assembly and does not count in the progress figures.

For scale: the game's own code is about 7,000 functions in the main executable and 500 in the overlay. This is long-term work, done module by module.
