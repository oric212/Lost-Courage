# Open questions

## Functions that do not match

These are written in C, but the compiler gives other code than the original; the build uses their original assembly. Do not try one again without a new idea.

How to read an entry: "8 of 270" means that 8 of the function's 270 instructions differ. "Shapes" are variants of the C that were compared; the number says how much was tried.

### Start-up and battle frame

- **`Menu_DrawBoard`** (`src/battle/battle_menu.c`): 66 of 108 instructions, mostly their order. `Menu_DrawPart` matched when the texture word was put together in steps.

### On-screen display

- **`HudRadar_WriteField`** (`src/battle/hud_radar.c`): 10 of 689 instructions use other registers for the two coordinates of the middle. Its constants stay in the piece `cod/283EFC`.
- **`Sprite_Write`, `Sprite_ClearScreenAlpha`** (`src/gfx/sprite.c`): 22 of 348 and 6 of 79 instructions differ, registers or neighbouring stores. In the second the counter and the constant of an address are exchanged; 322 forms of the loop were tried.
- **`HudHealth_Update`** (`src/battle/hud_gauge.c`): 2 of 330 instructions, the order in which two pointers of its last loop are stepped.
- **`HudKi_Update`, `HudBlast_Update`** (`src/battle/hud_parts.c`): 25 of 521 (registers) and 8 of 224. The second counts from `signPos[].x` where the original counts from `.y`, reached from `state + 8`; about 3,400 forms were tried.

### Hits, stage and computer opponent

- **`Com_CheckHeight`** (`src/battle/com_move.c`): 46 of 588 instructions differ; the lowest floor and the highest ceiling have the registers of the two angles, and one address is calculated a step earlier. About 1,700 shapes were tried. Its constants stand in front of it as assembly.

### Mathematics and drawing

- **`Camera_MakeField`** (`src/gfx/camera.c`): 4 of 178 instructions; the first square root is in `$f1`, in the original in `$f2`. Several hundred shapes were tried.

### Effects of the stages

- **`Bolt_Draw`** (`src/gfx/storm.c`): 27 of 403 instructions differ. One store of the first packet goes through the pointer that the packet's address was read into, all others through its copy; the copy's register follows from that. About 200 shapes were tried.
- **`EdgeWall_Build`** (`src/gfx/edge_wall.c`): 96 of 407 instructions, all after the number of quads is stored: the original reads it from memory again for the first loop, ours takes the register. About 1,700 shapes were tried. Its constants stay in the piece `cod/284518`.

### Attack kinds

- **`ShotFx_GetHitAction`** (`src/battle/shot_fx.c`): one instruction of 26 stands elsewhere; the part's offset is calculated after the constant 0x18.
- **`ShotCine_Flash`** (`src/battle/shot_cine.c`): 23 of 52 instructions. The burst struct is built as in `ShotCine_UpdateFlashes`, which matches, but its fields are stored later than ours. About 160 shapes were tried.
- **`ShotRow_Fire`** (`src/battle/shot_row.c`): 9 lines of 241 instructions. In the loop that adds up the sizes, the original jumps over the halving with a branch of its own where ours inverts the test; two float registers follow from it. About 70 shapes were tried.

### Effects of attacks and fighters

- **Lightning** (`src/battle/lightning.c`), about 350 shapes in all:
  - **`Bolt_SetPoints`**: 305 of 453. The sign is compared but never branched on, and the sideways and upward steps are scheduled as if a loop note stood between them; `do { } while (0)` brings its constants close. Its constants stay in the piece `cod/284A60`.
  - **`Lightning_Add`**: about 20 of 545. The original makes the address of the bolt's parameters twice, as in `ShotOrbit_AddBurst`. Its constants stand as words in the C file.
- **`Corona_DrawSprite`** (`src/battle/corona.c`): about 165 of 393. About 160 shapes.
  - The original copies the eight corner coordinates into registers of their own before the packet is tested; ours uses them where they are. 64-bit parameters of the inline helper bring the copies, but also an `andi` for each.
  - `Swarm_DrawSprite` (`swarm.c`), `Comet_DrawSprite` (`comet.c`) and `Glow_DrawSprite` (`glow.c`, 172 of 394) are the same function: what matches one will match all.
- **`HitSpark_Emit`, `HitSpark_EmitKeys`** (`src/battle/hit_spark.c`): four and five instructions, the same place in both. Of the two products `out * turnCos` and `out * turnSin` the original calculates the second one first. Writing the first one back into `out` gives that order, but then the ring's step and `out` change registers. Several hundred shapes were tried (order, reused variables, inline products).
- **Streaks** (`src/battle/streak.c`), about 370 shapes:
  - **`Streak_DrawStreaks`**: three tests that each end in `break`, as in `Comet_DrawRibbon`, give the original's loop. What is left: the original makes one address for `y` and `z` and another for `w`.
  - **`Streak_DrawGlows`**: registers and constants that are taken out of the loop, as in `Corona_DrawSprite`.
  - **`Streak_Draw`** matches, but only when `Streak_DrawStreaks` is C.
- **`Flash_Emit`** (`src/battle/flash.c`): three instructions; the original stores the wrapped angle in both arms, ours shares the store.
- **`Flash_AddPart`** (`src/battle/flash.c`): the saved registers of `line`, `part` and the direction are exchanged, and one address comes later.
- **Focus lines** (`src/battle/focus_lines.c`), about 75 shapes:
  - **`FocusLine_DrawClipped`**: 8 of 94. Two float registers are exchanged (red of the first colour, alpha of the second).

### Drawing over the whole screen

- **`Bloom_Draw`** (`src/gfx/bloom.c`): 31 of 1212 instructions; three constants have each other's register. About 700 shapes were tried.
- **`Ripple_DrawNet`** (`src/gfx/ripple.c`): 306 of 469. The packet's address is in `$t1` instead of `$t2`, and all else follows. About 270 shapes were tried.

### Rotations and scripts

- **`GscThread_Run`** (`src/game/gsc.c`): 13 of 116; the command and its kind have each other's register. About 60 shapes were tried.
- **`Gsc_PrintCmd`** (`src/game/gsc.c`): 7 of 25; the original keeps a test `kind - 1 < 10` that has no effect, so its branch vanished only after the registers were given out. About 350 shapes were tried.

### Overlay

- **`FilmTex_BuildStrips`** (`src/menu/film_tex.c`): 3 of 179; the store of `head.word[0]` comes first in the original. About 700 shapes were tried.
- **`ItemFusion_BuildList`** (`src/menu/item_fusion.c`): 165 of 176, nearly all of it shift: the original saves `$s6` and never uses it. A test with equal arms on a variable without a value gives that, but exchanges other registers. About 1,000 shapes were tried.

### Shadows, hair and scenes

- **`CharaModel_MoveTex`** (`src/battle/chara_node.c`): 10 of 176; the order of some reads and masks.

### Drawing over the whole screen, second part

- **`ShockWave_CopyScreen`** (`src/gfx/shock_wave.c`): 33 of 310, registers. About 3,800 shapes were tried.

### Drawing of the stage

- **`GsReg_DrawVeil`** (`src/gfx/gfx_reg.c`): 6 of 74 instructions; the counter and the right edge have each other's register. About 2,300 shapes were tried.

### Further effects

- **`Blade_CopyColor`** (`src/battle/blade_trail.c`): 17 of 31 instructions; the original loads the pointer into `$v0`, tests it and copies it to `$a1`, ours loads it into `$a1`. About 50 shapes were tried, also inline helpers and reading the pointer twice.
- **`Swirl_DrawBand`** (`src/battle/swirl.c`): 34 of 550 instructions; only the order of the start values between the `memset` calls.
- **`Swirl_Step`** (`src/battle/swirl.c`): `half` is in `$s0` instead of `$s3` and two float registers are exchanged; the shifted lines make it 182 of 186.

### Shared parts of the effects

- **`Prim_SetBlendList`** (`src/battle/eft_prim.c`): `$t4` and `$t5` are exchanged in two of 53 instructions. About 95 shapes were tried.

### Fighters

- **`Fighter_FillResult`** (`src/battle/fighter.c`, fills in the results of a fight): 64 of 580 instructions; the original steps a pointer through `flags`.
- **`FighterView_GetBoth`** (`src/battle/fighter_view.c`): 17 of 356 instructions; the original multiplies by a 1.0 that ours folds, and float registers differ.
- **`Large_GetReactB`, `Large_GetReact100000B`, `Small_GetReact100000`** (`src/battle/fighter_param.c`): one cause for all three. They return a value, or another one when it is 0. The original copies the address to a second register behind `bnez`; ours has `beqzl`. About 120 shapes were tried.

## Prototypes that differ from the definition

In these places the matching code needs another prototype than the function's definition has. On the PS2 this does no harm; a native build has to settle each one.

- **Another number of arguments:** `Battle_Main`, `CharaDraw_SetA8`, `CharaList_GetColorNum`, `EftAim_TurnTo`, `EftDemo_StartLines`, `Fight_IsRingStage`, `Overlay_Main`, `PowerFx_BurstScene`, `SceneCam_Follow`, `SceneModel_Get`, `SceneModel_SetDrawA8`, `Side_IsAnyFrozen`, `StageFx_SetLimbDustLit`, `StageFx_SetWakeLit`, `StageFx_StartTimerLit`, `Story_Begin`, `Story_Main`.
- **Another type, and the code depends on it:** `CharaMotion_GetMark` and `CharaMotion_HasMark` (32 or 64 bits), `DashBlur_SetColorEdge`, `DashBlur_SetColorMiddle`, `DashBlur_SetColorRing`, `Fighter_IsBit`, `Fighter_SlideAlongBorder`, `Fighter_TurnAround`, `FxFade_Start`, `Pad_GetMissing`, `Side_IsInView`, `TexSize_GetLog2`, `genrand_int32`, `init_genrand`.
- **Structures passed under another type:** `Jet_SetDir`, `Jet_SetPos`, `PicRef_Create`, `ShotHit_Create`, `Sim_Add`, `StageFx_AddB`, `StageFx_AddFastSwirl`, `StageFx_AddSwirl`, `StageFx_DrawSprite`, `Whirl_SetPos`.
- **A result that the function does not return:** `Bgm_FadeOut`, `Story_End`.

## The executables

- **End of the game's code.** Between 0x2B24C8 and 0x2B30E0.
- **Data of `DBZP.BIN`.** Its first non-zero byte is at 0x4213C8; where its data section starts and whether read-only data lies apart is open.
- **Names marked `// guess`** in `config/symbols/boot.txt`.
