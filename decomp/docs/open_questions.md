# Open questions

## Functions that do not match

These are written in C, but the compiler gives other code than the original; the build uses their original assembly. Do not try one again without a new idea.

How to read an entry: "8 of 270" means that 8 of the function's 270 instructions differ. "Shapes" are variants of the C that were compared; the number says how much was tried.

### Start-up and battle frame

- **`Menu_DrawPart`, `Menu_DrawBoard`** (`src/battle/battle_menu.c`): they do the same, but 46 of 98 and 66 of 108 instructions stand in another order or use other registers. About 200 shapes were tried.
- **`main`** (`src/main.c`): one of 212 instructions, `bnez` where ours has `bnezl`, in front of the call of `Gfx_InitBuffers`. It matches when that function, or an empty one of the same name, is defined earlier in the same file: the compiler then notes that it throws nothing. One shared file is unlikely, since the data of `main` stands at the very start of `.data` and `.rodata` and that of `Gfx_InitBuffers` at 0x376908.
- **`ModelTest_Load`, `Battle_CheckEnd`** (`src/battle/battle_state.c`). Same instructions, other order. For the first, every order of the assignments was tried; for the second, about 60 shapes of the exits.
- **`Battle_CheckSwitchMember`** (`src/battle/battle_task.c`). Two neighbouring stores (`task.state`, `task.unkC`) are swapped. Every order of the five assignments, the division at every position, inline helpers and chained assignments were tried.

### On-screen display

- **`HudRadar_WriteField`** (`src/battle/hud_radar.c`): 10 of 689 instructions use other registers for the two coordinates of the middle. Its constants stay in the piece `cod/283EFC`.
- **`HudWarning_Update`** (`src/battle/hud_center.c`): two neighbouring instructions (`wait = 1`, storing the kind) are swapped. About 150 orders and shapes were tried. Its constants stay in the piece `cod/284030`.
- **`Sprite_Write`, `Sprite_Transform`, `Sprite_ClearScreenAlpha`** (`src/gfx/sprite.c`): 22 of 348, 16 of 80 and 6 of 79 instructions differ, all of them registers or neighbouring stores. For the second, every order of the assignments was tried.
- **`HudHealth_Update`** (`src/battle/hud_gauge.c`): 5 of 330 instructions differ, the order in which two pointers of its last loop are set and stepped.
- **`HudKi_Update`, `HudBlast_Update`, `HudFrame_SetFlames`, `HudFrame_Update`** (`src/battle/hud_parts.c`): 25 of 521, 8 of 224, 4 of 292 and 4 of 221 instructions differ. In the first and third only registers; in the second and fourth the loop counts from `signPos[].x` where the original counts from `.y`.

### Hits, stage and computer opponent

- **`StgCol_MoveFighter`** (`src/battle/stg_col.c`): 25 of 180 instructions differ; `contact` and the object's kind have each other's register. About 900 shapes were tried.
- **`Com_CheckHeight`** (`src/battle/com_move.c`): 46 of 588 instructions differ; the lowest floor and the highest ceiling have the registers of the two angles, and one address is calculated a step earlier. About 1,700 shapes were tried. Its constants stand in front of it as assembly.
- **`EftHit_RearmImpact`** (`src/battle/effect_list.c`): 4 of 14 instructions differ; the original has the 1 to compare with in `v1` and copies it to the result. About 120 shapes were tried.

### Mathematics and drawing

- **`ClipPoly_DrawMtx`, `ClipPoly_DrawCur`** (`src/gfx/poly.c`): 66 of 136 each. The loop keeps the address of the corner before the current one, ours that of the current one; the rest follows from it. The same text matches in `PolyVtx_Draw`. About 150 forms tried: start of the loop, types of the positions, order of the sum and the clamps.
- **`Camera_MakeField`** (`src/gfx/camera.c`): 4 of 178 instructions; the first square root is in `$f1`, in the original in `$f2`. Several hundred shapes were tried.
- **`ModelNode_Alloc`** (`src/battle/chara_model.c`): 2 of 34 instructions; the original ends with `move $v0,$a0; jr $ra; nop`, ours has the move in the delay slot. About 4,000 shapes were tried.
- **`Mtx_MakeFromDirDown`** (`src/sys/math3d.c`): 6 of 90. Two argument moves and two registers are swapped; the same text matches in `Mtx_MakeFromDir`. Tried: order of stores and variables, return types of the called functions, forms of the test.

### Effects of the stages

- **`Bolt_Draw`** (`src/gfx/storm.c`): 27 of 403 instructions differ. One store of the first packet goes through the pointer that the packet's address was read into, all others through its copy; the copy's register follows from that. About 200 shapes were tried.
- **`EdgeWall_Build`** (`src/gfx/edge_wall.c`): 96 of 407 instructions, all after the number of quads is stored: the original reads it from memory again for the first loop, ours takes the register. About 1,700 shapes were tried. Its constants stay in the piece `cod/284518`.

### Attack kinds

- **`ShotFx_GetHitAction`** (`src/battle/shot_fx.c`): one instruction of 26 stands elsewhere; the part's offset is calculated after the constant 0x18.
- **`ShotCine_Flash`** (`src/battle/shot_cine.c`): 23 of 52 instructions. The burst struct is built as in `ShotCine_UpdateFlashes`, which matches, but its fields are stored later than ours. About 160 shapes were tried.
- **`ShotRow_Fire`** (`src/battle/shot_row.c`): 9 lines of 241 instructions. In the loop that adds up the sizes, the original jumps over the halving with a branch of its own where ours inverts the test; two float registers follow from it. About 70 shapes were tried.
- **`ShotSweep_AddMark`** (`src/battle/shot_sweep.c`): 20 lines of 89 instructions. The original loads two constants inside the loop that ours loads before it. About 90 shapes were tried.
- **`ShotOrbit_AddBurst`** (`src/battle/shot_orbit.c`): 34 of 73 instructions. The original keeps the address of a burst and that of its place side by side; ours makes them in the other order. About 300 shapes were tried.

### Effects of attacks and fighters

- **Lightning** (`src/battle/lightning.c`), about 350 shapes in all:
  - **`Bolt_SetPoints`**: 305 of 453. The sign is compared but never branched on, and the sideways and upward steps are scheduled as if a loop note stood between them; `do { } while (0)` brings its constants close. Its constants stay in the piece `cod/284A60`.
  - **`Lightning_Add`**: about 20 of 545. The original makes the address of the bolt's parameters twice, as in `ShotOrbit_AddBurst`. Its constants stand as words in the C file.
  - **`Lightning_SendTex`** (3 of 70) and **`Lightning_Start`** (4 of 28).
- **`RushBall_PostUpdate`** (`src/battle/rush_ball.c`): 4 of 51 instructions; the constant 1 and the tested flags have each other's register. About 100 shapes were tried.
- **`Emit_DrawSprites`** (`src/battle/emitter.c`) and **`Whirl_DrawSprites`** (`src/battle/whirl.c`): 8 of 270 and 4 of 261, all registers of arguments that live through the loop. About 330 shapes.
  - Known from the register allocator's dump: both would match if these arguments lived one instruction longer. So one instruction that later vanishes is missing.
  - Writing the unmirrored case twice also sets them right, but exchanges two others.
- **`Corona_DrawSprite`** (`src/battle/corona.c`): about 165 of 393. About 160 shapes.
  - The original copies the eight corner coordinates into registers of their own before the packet is tested; ours uses them where they are. 64-bit parameters of the inline helper bring the copies, but also an `andi` for each.
  - `Swarm_DrawSprite` (`swarm.c`), `Comet_DrawSprite` (`comet.c`) and `Glow_DrawSprite` (`glow.c`, 172 of 394) are the same function: what matches one will match all.
- **`HitSpark_Emit`, `HitSpark_EmitKeys`** (`src/battle/hit_spark.c`): four and five instructions, the same place in both. Of the two products `out * turnCos` and `out * turnSin` the original calculates the second one first. Writing the first one back into `out` gives that order, but then the ring's step and `out` change registers. Several hundred shapes were tried (order, reused variables, inline products).
- **`SolarFlare_AddModel`** (`src/battle/solar_flare.c`): two instructions. The original calculates the address of the model's slot before it loads the model's file, ours after. About 60 shapes were tried (locals for each argument, order of the parameters and of the declarations).
- **Streaks** (`src/battle/streak.c`), about 370 shapes:
  - **`Streak_DrawStreaks`**: three tests that each end in `break`, as in `Comet_DrawRibbon`, give the original's loop. What is left: the original makes one address for `y` and `z` and another for `w`.
  - **`Streak_DrawGlows`**: registers and constants that are taken out of the loop, as in `Corona_DrawSprite`.
  - **`Streak_Draw`** matches, but only when `Streak_DrawStreaks` is C.
- **`Flash_Emit`** (`src/battle/flash.c`): three instructions; the original stores the wrapped angle in both arms, ours shares the store.
- **`Flash_AddPart`** (`src/battle/flash.c`): the saved registers of `line`, `part` and the direction are exchanged, and one address comes later.
- **`SideSlot_Remove`** (`src/battle/side_swarm.c`): three instructions; the next slot sits in `$a0` in the original, in `$a2` in ours. `LimbPoint_Remove` in `limb_swarm.c` is a matching relative.
- **`CharaBurst_Start`** (`src/battle/chara_burst.c`): 17 lines of 76, the original has the 0 and the angle in registers earlier. About 130 shapes were tried.
- **`Thrown_Init`** (`src/battle/thrown.c`): the original computes `&param->info` twice, once into a saved register at the start and once into `a0` just before the structure is copied; ours uses the first for both, and the scratch registers of the later copies follow from that. The global common-subexpression pass joins them. About 160 shapes were tried (own locals, inline helper, casts, `memcpy`).
- **`ChargeFx_Init`** (`src/battle/charge_fx.c`): 60 of 259 instructions, nearly all registers for addresses on the stack, from the first ring on. The compiler hands these registers out in turn, and ours is one step ahead of the original. About 130 shapes were tried: types of the parameter structures, return values of the called functions, order of the lines in front of the loop.
- **Arcs** (`src/battle/arc_fx.c`), about 40 shapes each:
  - **`ArcFx_Init`**: 8 of 66. The original loads the angle π before it copies the parameters, ours in the middle of the copy.
  - **`ArcFx_Jump`**: 29 of 61. The original calculates `work->param.pos` anew in front of the inner loop, ours keeps the first result.
- **Focus lines** (`src/battle/focus_lines.c`), about 75 shapes:
  - **`FocusLine_DrawClipped`**: 8 of 94. Two float registers are exchanged (red of the first colour, alpha of the second).
  - **`FocusLine_DrawTris`**: 9 of 98. The original walks a pointer from the corner before the current one, ours from the current one. Adding the depths from last to first gives the right pointer, but exchanges the loads.
- **`Rope_PlaceModel`, `Rope_PlaceModelHeld`** (`src/battle/rope.c`): the three lines that scale the matrix, the same in both. The original copies the scale it has read into a second register and reads it from memory again for the third line; ours keeps the first one, and the saved registers follow from that. About 100 shapes were tried.

### Models

- **`CharaMotion_UpdateMarks`** (`src/battle/chara_pose.c`): 2 of 230 instructions; the loads of `isSphere` and `to` are exchanged. Orders, types, bit tests and inline helpers were tried.

### Drawing over the whole screen

- **`Bloom_Draw`** (`src/gfx/bloom.c`): 31 of 1212 instructions; three constants have each other's register. About 700 shapes were tried.
- **`Ripple_DrawNet`** (`src/gfx/ripple.c`): 306 of 469. The packet's address is in `$t1` instead of `$t2`, and all else follows. About 270 shapes were tried.

### Rotations and scripts

- **`Quat_Slerp`, `Quat_PackDir32`, `Quat_PackDir64`** (`src/sys/quat.c`): 9 instructions each; the clamped cosine is in `$f12` instead of `$f0`. Inline helpers, ternaries, shared variables and orders were tried.
- **`GscThread_Run`** (`src/game/gsc.c`): 13 of 116; the command and its kind have each other's register. About 60 shapes were tried.
- **`Gsc_PrintCmd`** (`src/game/gsc.c`): 7 of 25; the original keeps a test `kind - 1 < 10` that has no effect. About 45 shapes were tried.

### Overlay

- **`FilmTex_BuildStrips`** (`src/menu/film_tex.c`): 4 of 179; the order of three stores into the head. About 35
  shapes were tried.
- **`ItemFusion_BuildList`** (`src/menu/item_fusion.c`): 165 of 176, nearly all of it shift: the original saves `$s6`
  and never uses it. About 400 shapes were tried.

### Shadows, hair and scenes

- **`CharaShadow_DrawFrame`** (`src/battle/chara_shadow.c`): 1 of 143; the strips' left edge is counted with `daddiu` instead of `addiu`.
- **`CharaModel_MoveTex`** (`src/battle/chara_node.c`): 10 of 176; the order of some reads and masks.
- **`Limb_StepLink`** (`src/battle/chara_limb.c`): 1 of 578; the original reads -0.1 and leaves the place behind `sinf` empty, ours negates 0.1 there.
- **`Chain_StepLink`** (`src/battle/chara_chain_link.c`): 2 of 696; the order of two reads.
- **`Demo_Draw`** (`src/game/demo.c`): 2 of 111; a 1 and the address of `gDemo.line` are exchanged. About 180 shapes were tried.

### Drawing over the whole screen, second part

- **`ShockWave_CopyScreen`** (`src/gfx/shock_wave.c`): 33 of 310, registers. About 1,300 shapes were tried.
- **`TexParts_Read`, `TexParts_ReadPair`** (`src/gfx/tex_file.c`): 3 of 96 and 16 of 124; `addiu` where ours has `addu`.
- **`Password_MakeChara`, `Password_MakeItem`** (`src/sys/password.c`): 11 of 110 and 1 of 108; a cut to 16 bits where ours has a copy. About 2,000 shapes were tried.

### Drawing of the stage

- **`GsReg_DrawVeil`** (`src/gfx/gfx_reg.c`): 6 of 74 instructions; the counter and the right edge have each other's register. About 2,300 shapes were tried.
- **`Stage_Draw`** (`src/gfx/stage_draw.c`): 4 of 691; in the second block that draws `list[3]`, `$v0` and `$v1` are exchanged. About 100 shapes were tried.

### Effects on the ground

- **`StageFx_AddColorBurst`** (`src/battle/stage_add.c`): 39 of 225 instructions; the last call takes 1.0 from a register that still holds it, the original loads it again. About 43 shapes were tried.

### Further effects

- **`Blade_CopyColor`** (`src/battle/blade_trail.c`): 17 of 31 instructions; the original loads the pointer into `$v0`, tests it and copies it to `$a1`, ours loads it into `$a1`. About 50 shapes were tried, also inline helpers and reading the pointer twice.
- **`Swirl_DrawBand`** (`src/battle/swirl.c`): 34 of 550 instructions; only the order of the start values between the `memset` calls.
- **`Swirl_Step`** (`src/battle/swirl.c`): `half` is in `$s0` instead of `$s3` and two float registers are exchanged; the shifted lines make it 182 of 186.

### Shared parts of the effects

- **`Prim_SetBlendList`** (`src/battle/eft_prim.c`): `$t4` and `$t5` are exchanged in two of 53 instructions. About 95 shapes were tried.
- **`EftDemo_StartLines`** (`src/battle/eft_demo.c`): 14 of 58 instructions; only the order of the stores. 66 shapes were tried.

### Fighters

- **`Fighter_Restart`** (`src/battle/fighter.c`): two of 96 instructions; `unkC0C` is stored before `unkC00`. 40 shapes were tried.
- **`Fighter_FillResult`** (`src/battle/fighter.c`, fills in the results of a fight): 96 of 578 instructions; the compiler steps the pointers into the results differently. About 77 shapes were tried.
- **`FighterView_GetBoth`** (`src/battle/fighter_view.c`): 17 of 356 instructions; the original multiplies by a 1.0 that ours folds, and float registers differ.
- **`func_00210670`** (`src/battle/fighter_sound.c`, plays the marked voice lines): 10 of 80 instructions; the original steps a pointer of its own through the older marks. About 68 shapes were tried.
- **`Fighter_Turn`** (7 of 313), **`Fighter_TurnAround`** (15 of 395), **`Fighter_TurnTo`** (7 of 98), all in `src/battle/fighter_steer.c`: the registers of a difference and of the constant 0.0314159 are exchanged, probably one cause for all three.
- **`Fighter_Move`** (`src/battle/fighter_steer.c`): one of 108 instructions; ours has a `move` in a delay slot where the original has a `nop`.
- **`func_002183F0`** (`src/battle/fighter_act.c`): two of 84 instructions; the original tests `x ^ 1` against 0 with `bnez`, ours tests `x` with `beqz`. About 250 shapes were tried.
- **`func_00241820`, `func_002418A0`, `func_00241ED0`** (`src/battle/fighter_param.c`): one cause for all three. They return a value, or another one when it is 0. The original copies the address to a second register behind `bnez`; ours has `beqzl`. About 120 shapes were tried.

## The executables

- **End of the game's code.** Between 0x2B24C8 and 0x2B30E0.
- **Data of `DBZP.BIN`.** Its first non-zero byte is at 0x4213C8; where its data section starts and whether read-only data lies apart is open.
- **Names marked `// guess`** in `config/symbols/boot.txt`.
