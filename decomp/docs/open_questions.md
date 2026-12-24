# Open questions

- **`-G0` for the overlay.** Follows from its code never using `$gp`; no overlay function has been matched yet.
- **End of the game's code.** Between 0x2B2388 and 0x2B30E0.
- **Data of `DBZP.BIN`.** Its first non-zero byte is at 0x4213C8; where its data section starts and whether read-only data lies apart is open.
- **Overlay functions.** 494 are known, from call targets and analysis; functions reached only through pointers may be missing.
- **Names marked `// guess`** in `config/symbols/boot.txt`.
- **`Menu_DrawPart`, `Menu_DrawBoard`** (`src/battle/battle_menu.c`): they do the same, but 46 of 98 and 66 of 108 instructions stand in another order or use other registers. About 200 shapes were tried. The image uses the original assembly.
- **`HudRadar_WriteField`** (`src/battle/hud_radar.c`): 10 of 689 instructions use other registers for the two coordinates of the middle. Its constants stay in the piece `cod/283EFC`.
- **`main`** (`src/main.c`): one of 212 instructions, `bnez` where ours has `bnezl`, in front of the call of `func_00271078`. It matches when that function is defined earlier in the same file. So `main` and `Gfx_InitScreen` belong to the file around 0x271078, and only the linker put them at the start. To settle when that range is decompiled.
- **`StgCol_MoveFighter`** (`src/battle/stg_col.c`): 25 of 180 instructions differ; `contact` and the object's kind have each other's register. About 900 shapes were tried.
- **`Com_CheckHeight`** (`src/battle/com_move.c`): 46 of 588 instructions differ; the lowest floor and the highest ceiling have the registers of the two angles, and one address is calculated a step earlier. About 1,700 shapes were tried. Its constants stand in front of it as assembly.
- **`Mtx_AxisZToEuler`** matches, but it copies a matrix and then uses the uncopied one: a mistake in the original, kept.
- **`EftHit_RearmImpact`** (`src/battle/effect_list.c`): 4 of 14 instructions differ; the original has the 1 to compare with in `v1` and copies it to the result. About 120 shapes were tried.
- **`HudWarning_Update`** (`src/battle/hud_center.c`): two neighbouring instructions (`wait = 1`, storing the kind) are swapped. About 150 orders and shapes were tried. Its constants stay in the piece `cod/284030`.
- **`ModelTest_Load`, `Battle_CheckEnd`** (`src/battle/battle_state.c`). Same instructions, other order; the images use the original assembly. For the first, every order of the assignments was tried; for the second, about 60 shapes of the exits.
- **`Sprite_Write`, `Sprite_Transform`, `Sprite_ClearScreenAlpha`** (`src/gfx/sprite.c`): 22 of 348, 16 of 80 and 6 of 79 instructions differ, all of them registers or neighbouring stores. For the second, every order of the assignments was tried. The images use the original assembly.
- **`HudHealth_Update`** (`src/battle/hud_gauge.c`): 5 of 330 instructions differ, the order in which two pointers of its last loop are set and stepped. The image uses the original assembly.
- **`HudKi_Update`, `HudBlast_Update`, `HudFrame_SetFlames`, `HudFrame_Update`** (`src/battle/hud_parts.c`): 25 of 521, 8 of 224, 4 of 292 and 4 of 221 instructions differ. In the first and third only registers; in the second and fourth the loop counts from `signPos[].x` where the original counts from `.y`. The image uses the original assembly.
- **`Battle_CheckSwitchMember`** (`src/battle/battle_task.c`). Two neighbouring stores (`task.state`, `task.unkC`) are swapped. Every order of the five assignments, the division at every position, inline helpers and chained assignments were tried. The image uses the original assembly.
