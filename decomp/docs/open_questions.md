# Open questions

- **`-G0` for the overlay.** Follows from its code never using `$gp`; no overlay function has been matched yet.
- **End of the game's code.** Between 0x2B2388 and 0x2B30E0.
- **Data of `DBZP.BIN`.** Its first non-zero byte is at 0x4213C8; where its data section starts and whether read-only data lies apart is open.
- **Overlay functions.** 494 are known, from call targets and analysis; functions reached only through pointers may be missing.
- **Names marked `// guess`** in `config/symbols/boot.txt`.
- **`Battle_CheckSwitchMember`** (`src/battle/battle_task.c`). Two neighbouring stores (`task.state`, `task.unkC`) are swapped. Every order of the five assignments, the division at every position, inline helpers and chained assignments were tried. The image uses the original assembly.
