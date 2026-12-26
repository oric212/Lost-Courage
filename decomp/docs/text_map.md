# Code map

Read from the executables on 2026-12-24 by static analysis. Ends are exclusive. Function counts come from BT2-Recomp's function map (Ghidra plus call targets).

## Main executable (`SLUS_214.41`)

| Start | End | Functions | What | Evidence |
| --- | --- | ---: | --- | --- |
| 0x100000 | 0x100258 | 3 | Sony's startup code | Entry point 0x100008 |
| 0x100258 | 0x2B24C8 | 7,043 | The game's own code | All 2,981 functions that use `$gp` lie here |
| 0x2B24C8 | 0x2B30E0 | 27 | Not known: end of the game or start of CRI | No `$gp`, no strings |
| 0x2B30E0 | about 0x30C930 | about 3,138 | CRI: Sofdec, ADXT 9.71, ADXF 7.44 and their file layers | Version and error strings |
| about 0x30C930 | 0x33B67C | about 928 | Sony's libraries, C library, compiler runtime | Error and semaphore names, call patterns |
| 0x33B680 | 0x33F350 | | VU1 microprograms (`.vutext`) | Section table |

Data: `.data` 0x33F400, `.rodata` 0x36C180, `.lit4` 0x383E00, `.sdata` 0x387680, `.sbss` 0x387E80, `.bss` 0x387F80 to 0x3B3038. `$gp` is 0x38BDF0.

Inside the game's code, 0x26BB48 to 0x2712B0 is the only run of more than 0x3000 bytes without `$gp`.

## Menu overlay (`BIN/DBZP.BIN`)

Internal name `PROGRESS`. `Overlay_Load` (0x1002D8) reads it to 0x3B3100. Code runs to 0x421300 (494 functions, none using `$gp`), data to 0x43058F.

It was linked from 12 files, perhaps several objects joined to one (the same text occurs again for each screen). Each has its variables and behind them its constants, so `config/DBZP.yaml` has one data segment for each:

| Code | Variables | Constants |
| --- | --- | --- |
| 0x3B3100 to 0x3BB2A8 | 0x421380 | 0x4213C0 |
| 0x3BB2A8 to 0x3BC6A0 | 0x421C00 | 0x421C10 |
| 0x3BC6A0 to 0x3C6408 | 0x421C94 | 0x421CF8 |
| 0x3C6408 to 0x3D1928 | 0x423114 | 0x423130 |
| 0x3D1928 to 0x3D84C8 | none | 0x424F20 |
| 0x3D84C8 to 0x3DC7A8 | 0x4263E8 | 0x4263F0 |
| 0x3DC7A8 to 0x3E1AE0 | 0x42732C | 0x427340 |
| 0x3E1AE0 to 0x3EA1C8 | 0x4279C8 | 0x4279E0 |
| 0x3EA1C8 to 0x3F0748 | 0x428F48 | 0x428F50 |
| 0x3F0748 to 0x402E58 | 0x42A570 | 0x42A5A0 |
| 0x402E58 to 0x41BF08 | 0x42BB70 | 0x42BB90 |
| 0x41BF08 to 0x421300 | 0x42FD70 | 0x42FD80 |

## Source files

Boundaries proven by matching code and by the data each file emits.

### Start-up and battle frame

| Start | End | File |
| --- | --- | --- |
| 0x100258 | 0x1006D8 | `src/main.c` |
| 0x1006D8 | 0x1012D0 | `src/sys/file.c` |
| 0x1012D0 | 0x101A10 | `src/sys/adx.c` (the end is a guess: no data proves it) |
| 0x101A10 | 0x103168 | `src/battle/battle_main.c` (the end is a guess) |
| 0x103168 | 0x104E90 | `src/battle/battle_task.c` (both ends are guesses) |
| 0x104E90 | 0x1061B8 | `src/battle/battle_state.c` (both ends are guesses) |
| 0x1061B8 | 0x1081F0 | `src/battle/battle_menu.c`; the original file goes on behind it |
| 0x1081F0 | 0x109BC8 | `src/battle/menu_text.c` (skill list, scroll bar, names; the same original file) |
| 0x109BC8 | 0x10ACE0 | `src/battle/battle_phase.c` (the functions behind the phase tables; both ends are guesses) |

### On-screen display

| Start | End | File |
| --- | --- | --- |
| 0x10ACE0 | 0x10B938 | `src/battle/battle_hud.c`; what is drawn over a battle. The drawing of the single parts follows behind it |
| 0x10B938 | 0x10CD18 | `src/battle/hud_env.c` (settings of the graphics chip for it; perhaps the same original file) |
| 0x10CD18 | 0x10E268 | `src/battle/hud_gauge.c` (clock, health and energy bars; the original file goes on behind it) |
| 0x10E268 | 0x111328 | `src/battle/hud_parts.c` (energy, blast gauge, frame, portraits, team, signs; the same original file) |
| 0x111328 | 0x112818 | `src/battle/hud_combo.c` (counters and messages; a new original file, seen from the padding of its tables) |
| 0x112850 | 0x114570 | `src/gfx/sprite.c` (flat pictures: textures, drawing, moving; the vector-unit loop at 0x112818 in front of it is hand-written) |
| 0x114570 | 0x1174B8 | `src/battle/hud_radar.c` (the radar of each side; the padding of the next tables proves the end) |
| 0x1174B8 | 0x11A620 | `src/battle/hud_center.c` (large messages in the middle of the screen, warning signs) |

### Hits, stage and computer opponent

| Start | End | File |
| --- | --- | --- |
| 0x11A620 | 0x11C6E8 | `src/battle/effect_hit.c` (hit tests: fighters; blasts and beams against fighters, each other, the stage) |
| 0x11C6E8 | 0x11D978 | `src/battle/stg_col.c` (the stage: ground below a fighter, pushing fighters out) |
| 0x11D978 | 0x11E688 | `src/battle/stg_trace.c` (sight lines, triangles for shadows; the calls of `StgCol_FirstBit` prove that it is another file) |
| 0x11E688 | 0x11EC10 | `src/battle/com.c` (the opponent controlled by the console: set-up, one frame; the calls of `Com_GetMotion` prove the end) |
| 0x11EC10 | 0x11FF78 | `src/battle/com_seq.c` (the player of its button sequences; the end is a guess) |
| 0x11FF78 | 0x120FF0 | `src/battle/com_think.c` (the rules the opponent decides by; the padding of the next tables proves the end) |
| 0x120FF0 | 0x121550 | `src/battle/com_pad.c` (its controller: stick towards a place, turning, mashing; the borders are a guess) |
| 0x121550 | 0x123140 | `src/battle/com_move.c` (how the opponent follows its path; starts with its own copies of the distance functions) |
| 0x123140 | 0x124768 | `src/battle/com_path.c` (its search for a way through the stage; a second copy of the distance function marks the start) |
| 0x124768 | 0x126098 | `src/battle/com_state.c` (what the opponent knows of the fight; accessors of the opponent) |
| 0x126098 | 0x126D40 | `src/battle/battle_scene.c` (the scene that holds the effects: layers, what stands still or is hidden, change of the stage) |
| 0x126D40 | 0x127018 | `src/battle/effect_cam.c` (camera cut of an attack; the border is a guess) |
| 0x127018 | 0x128570 | `src/battle/effect_list.c` (the effects that can hit something in this frame, their shapes, results and impacts) |

### Mathematics and drawing

| Start | End | File |
| --- | --- | --- |
| 0x128570 | 0x1286B8 | `src/sys/rand.c` (random numbers) |
| 0x1286B8 | 0x12A3F8 | `src/sys/vu0.c` (vectors and matrices; its table and constants at 0x36D8E0 to 0x36D990 prove that it is one file) |
| 0x12A3F8 | 0x12A4B0 | `src/sys/mathf.c` (fast sine and cosine; it has its own copy of the table) |
| 0x12A4B0 | 0x12B9B0 | `src/sys/math3d.c` (light calculated into palettes, matrices from directions, curves; compiled C that calls libvu0) |
| 0x12B9B0 | 0x12D390 | `src/gfx/poly.c` (polygons cut off at the edges of the view; the end is a guess) |
| 0x12D390 | 0x12D868 | `src/battle/effect_aim.c` (where an effect flies; both ends are guesses) |
| 0x12D868 | 0x12E888 | `src/gfx/poly_prim.c` (projection of those polygons, single triangles as packets) |
| 0x12E888 | 0x12F208 | `src/gfx/screen_tex.c` (small copy of the picture as a texture) |

### Effects of the stages

| Start | End | File |
| --- | --- | --- |
| 0x12F208 | 0x130CC8 | `src/gfx/bubble.c` (air bubbles under water) |
| 0x130CC8 | 0x1312A0 | `src/gfx/cloud.c` (a drifting layer around the camera) |
| 0x1312A0 | 0x132938 | `src/gfx/geyser.c` (columns that shoot up from the ground) |
| 0x132938 | 0x132D78 | `src/battle/eft_root.c` (which effects a stage has) |
| 0x132D78 | 0x135F50 | `src/battle/stg_break.c` (the cut scene in which a stage breaks) |
| 0x135F50 | 0x13A438 | `src/gfx/surface.c` (surfaces of a stage that move or are lit) |
| 0x13A438 | 0x13B350 | `src/gfx/spray.c` (drops that fly up and fall) |
| 0x13B350 | 0x142608 | `src/gfx/water.c` (splashes, wakes and trails on the water of a stage) |
| 0x142608 | 0x1437A8 | `src/gfx/storm.c` (lightning and rain) |
| 0x1437A8 | 0x144200 | `src/gfx/smoke.c` (smoke that rises from places of a stage) |
| 0x144200 | 0x145A30 | `src/gfx/edge_wall.c` (the edge of a stage, lit up near a fighter; the end is a guess) |
| 0x145A30 | 0x146D78 | `src/gfx/weather.c` (particles that drift around the camera; its two vector helpers are also used by the next module, so both may have been one file) |
| 0x146D78 | 0x147CB0 | `src/gfx/snow.c` (falling and drifting snow; the name is a guess) |

### Attack kinds

| Start | End | File |
| --- | --- | --- |
| 0x147CB0 | 0x148AE0 | `src/battle/shot.c` (the attacks a fighter can fire, one slot each; 375 kinds, whose classes follow in the modules behind it) |
| 0x148AE0 | 0x1497C8 | `src/battle/shot_link.c` (attack kinds: one that shows nothing; 0xA8 and 0x15D, which connect fighter and opponent) |
| 0x1497C8 | 0x14A508 | `src/battle/shot_volley.c` (attack kind 0xFA: five clouds one after the other) |
| 0x14A508 | 0x14B078 | `src/battle/shot_ball.c` (attack kinds 0x51 and 0x8E: flies on its own and turns to the opponent) |
| 0x14B078 | 0x14BF78 | `src/battle/shot_ring.c` (attack kind 0xFB: eight balls in a ring) |
| 0x14BF78 | 0x14D458 | `src/battle/shot_rush.c` (30 attack kinds: many balls one after the other, spread in nine ways) |
| 0x14D458 | 0x14E1E0 | `src/battle/shot_echo.c` (attack kinds that leave a train of pictures behind) |
| 0x14E1E0 | 0x152A00 | `src/battle/shot_fx.c` (pictures shared by all attack kinds; points of the fighter they follow) |
| 0x152A00 | 0x1533D8 | `src/battle/shot_stick.c` (attack kind that sticks to the opponent) |
| 0x1533D8 | 0x154098 | `src/battle/shot_fan.c` (attack kind of five shots side by side) |
| 0x154098 | 0x154D10 | `src/battle/shot_burst.c` (attack kind that bursts into eight shots) |
| 0x154D10 | 0x155868 | `src/battle/shot_lob.c` (attack kind that is thrown and falls) |
| 0x155868 | 0x1569D0 | `src/battle/shot_rope.c` (attack kinds that throw ropes and hold the opponent; guess) |
| 0x1569D0 | 0x157688 | `src/battle/shot_cine.c` (attack kind shown as a scene with its own camera) |
| 0x157688 | 0x1588E0 | `src/battle/shot_twin.c` (attack kind with a beam from each side) |
| 0x1588E0 | 0x159678 | `src/battle/shot_row.c` (attack kind that sets off blasts beside each other) |
| 0x159678 | 0x15A370 | `src/battle/shot_sweep.c` (attack kind whose beam sweeps over the stage) |
| 0x15A370 | 0x15AD08 | `src/battle/shot_gather.c` (attack kinds with a ball that is gathered, then thrown) |
| 0x15AD08 | 0x15C038 | `src/battle/shot_press.c` (long finishing attack that presses against the opponent; guess) |
| 0x15C038 | 0x15CCB0 | `src/battle/shot_orbs.c` (attack kind that brings out several objects and lets them go together) |
| 0x15CCB0 | 0x15D7C0 | `src/battle/shot_flash.c` (attack kind with a camera cut and a flash when it hits) |
| 0x15D7C0 | 0x15E4E0 | `src/battle/shot_throw.c` (attack kind that throws a model) |
| 0x15E4E0 | 0x15F260 | `src/battle/shot_throw2.c` (the same with two models) |
| 0x15F260 | 0x1601A0 | `src/battle/shot_relay.c` (attack kind of two shots: the second takes over when the first has hit) |
| 0x1601A0 | 0x160E20 | `src/battle/shot_model.c` (attack kind that is a model, held and then let go) |
| 0x160E20 | 0x161780 | `src/battle/shot_stay.c` (attack kind that stays at the fighter and points ahead) |
| 0x161780 | 0x162350 | `src/battle/shot_prop.c` (attack kind that shows a model at the fighter, with a camera cut) |
| 0x162350 | 0x164130 | `src/battle/shot_timed.c` (attack kinds 0x172 and 0x173: a long beam that follows a timetable) |
| 0x164130 | 0x164AA0 | `src/battle/shot_toss.c` (attack kinds that throw several things, one after the other) |
| 0x164AA0 | 0x1652C0 | `src/battle/shot_toss2.c` (attack kind that throws a thing from each hand) |
| 0x1652C0 | 0x165F60 | `src/battle/shot_salvo.c` (attack kinds that fire one shot after the other) |
| 0x165F60 | 0x166ED0 | `src/battle/shot_surround.c` (attack kind that sets orbs around the opponent, then sends them) |
| 0x166ED0 | 0x1676A8 | `src/battle/shot_show.c` (attack kind that is only to be seen) |
| 0x1676A8 | 0x168158 | `src/battle/shot_main.c` (the usual attack, used by most kinds) |
| 0x168158 | 0x168EE8 | `src/battle/shot_hand.c` (attack kind 0x65: a thing in the hand that goes to the opponent) |
| 0x168EE8 | 0x16A408 | `src/battle/shot_debris.c` (attack kind 0x10D: seven pieces float and fly) |
| 0x16A408 | 0x16B2D8 | `src/battle/shot_piece.c` (attack kinds 0x68, 0x69: one piece that floats and flies) |
| 0x16B2D8 | 0x16D7D8 | `src/battle/shot_scene.c` (attacks shown as a scene with a camera: over seventy kinds) |
| 0x16D7D8 | 0x16EF50 | `src/battle/shot_beams.c` (attack kinds 0xA7, 0x157, 0x167, 0x168: up to fourteen beams) |
| 0x16EF50 | 0x16FEC0 | `src/battle/shot_split.c` (attack kind 0x58: beams three at a time) |
| 0x16FEC0 | 0x170A10 | `src/battle/shot_grab.c` (attack kind 0x150: goes on at the opponent where the hand moves) |
| 0x170A10 | 0x171970 | `src/battle/shot_fall.c` (attack kinds 0x174, 0x175: a little down; from above) |
| 0x171970 | 0x172408 | `src/battle/shot_stab.c` (attack kind 0xAA: sticks to the opponent, can hit as a beam) |
| 0x172408 | 0x173100 | `src/battle/shot_orbit.c` (attack kind 0x109: beams to a point that goes round) |
| 0x173100 | 0x174010 | `src/battle/shot_shake.c` (attack kinds 5, 6, 0xBD: flies unsteadily) |
| 0x174010 | 0x174C78 | `src/battle/shot_event.c` (the events of an attack, read from the motion) |
| 0x174C78 | 0x175A50 | `src/battle/shot_stream.c` (attack kinds 0x4F, 0x75, 0xF5, 0xF6, 0x14A: up to thirty beams in a stream) |
| 0x175A50 | 0x176858 | `src/battle/shot_drop.c` (attack kind 0xA5: throws five models down, with its own camera) |

### Effects of attacks and fighters

| Start | End | File |
| --- | --- | --- |
| 0x176858 | 0x178940 | `src/battle/eft_streak.c` (streaks of light around a fighter that moves fast) |
| 0x178940 | 0x17D558 | `src/battle/aura.c` (the aura of a fighter: flames and sparks) |
| 0x17D558 | 0x180398 | `src/battle/lightning.c` (the lightning around a fighter) |
| 0x180398 | 0x181B10 | `src/battle/eft_ray.c` (light rays around a point) |
| 0x181B10 | 0x181F58 | `src/battle/eft_shock.c` (the blast a big energy ball leaves) |
| 0x181F58 | 0x182B38 | `src/battle/rush_ball.c` (balls in flight of the attacks that fire several) |
| 0x182B38 | 0x184000 | `src/battle/orb.c` (the homing orbs of `shot_orbs.c`) |
| 0x184000 | 0x187DF8 | `src/battle/emitter.c` (particles sent out from a point or along a line; one function still in assembly) |
| 0x187DF8 | 0x18C308 | `src/battle/whirl.c` (the same with size, density and turning that change while it runs; one function still in assembly) |
| 0x18C308 | 0x18E7D8 | `src/battle/jet.c` (pictures thrown out in a cone around a direction) |
| 0x18E7D8 | 0x190AB0 | `src/battle/spiral.c` (the same with parts that circle around the axis) |
| 0x190AB0 | 0x191A60 | `src/battle/shot_ray.c` (the single shots of an attack that fires several) |
| 0x191A60 | 0x195220 | `src/battle/corona.c` (parts that fly outwards from a ring) |
| 0x195220 | 0x195818 | `src/battle/body_fx.c` (an effect at the body of a fighter while a state lasts) |
| 0x195818 | 0x197108 | `src/battle/rope.c` (the ropes that `shot_rope.c` creates) |
| 0x197108 | 0x19A9A8 | `src/battle/dash_aura.c` (the aura of a fighter on the move: flames that stream back) |
| 0x19A9A8 | 0x19B650 | `src/battle/limb_fx.c` (an effect at an arm or leg of a fighter) |
| 0x19B650 | 0x19C3F8 | `src/battle/twin_fx.c` (the same at two limbs at once; nothing calls it) |
| 0x19C3F8 | 0x19D848 | `src/battle/thrown.c` (the models that attacks throw, and a small blast shown as a model) |
| 0x19D848 | 0x19F8D0 | `src/battle/hit_spark.c` (the sparks that fly out where a blow or a blast hits) |
| 0x19F8D0 | 0x19FDC8 | `src/battle/screen_flash.c` (a colour over the whole picture that fades in, stays and fades out) |
| 0x19FDC8 | 0x1A0CA8 | `src/battle/solar_flare.c` (the solar flare, a guess: a white picture and a growing light in front of the fighter) |
| 0x1A0CA8 | 0x1A13B8 | `src/battle/gather_ball.c` (the ball that shot_gather.c lets grow above a fighter) |
| 0x1A13B8 | 0x1A1780 | `src/battle/body_ring.c` (a ring at a fighter's body for half a second) |
| 0x1A1780 | 0x1A2208 | `src/battle/back_puff.c` (puffs that fly off behind a fighter) |
| 0x1A2208 | 0x1A4B58 | `src/battle/streak.c` (streaks that fly out of a point, or a glow there; used by ShotFx_Update3) |
| 0x1A4B58 | 0x1A5378 | `src/battle/screen_patch.c` (a piece of the picture shown again through a mask) |
| 0x1A5378 | 0x1A6358 | `src/battle/chara_burst.c` (a model with up to three rings that bursts out at a fighter) |
| 0x1A6358 | 0x1A7818 | `src/battle/light_tail.c` (a band of light that trails behind something) |
| 0x1A7818 | 0x1A9000 | `src/battle/struggle.c` (two attacks that push against each other) |
| 0x1A9000 | 0x1AA2B0 | `src/battle/power_fx.c` (what is seen around a fighter who gathers power) |
| 0x1AA2B0 | 0x1ABF78 | `src/battle/ki_blast.c` (the small energy blasts of a fighter) |
| 0x1ABF78 | 0x1AD848 | `src/battle/blast_obj.c` (the blasts that are solid objects) |
| 0x1AD848 | 0x1AE088 | `src/battle/charge_fx.c` (what is seen at the hand while an attack is prepared) |
| 0x1AE088 | 0x1B0CD0 | `src/battle/ki_disc.c` (the spinning disc of energy: held, thrown, homing, with the lights it sheds) |
| 0x1B0CD0 | 0x1B3880 | `src/battle/arc_fx.c` (arcs of electricity, guess: bands that grow out of a point) |
| 0x1B3880 | 0x1B52D8 | `src/battle/focus_lines.c` (focus lines, guess: narrow bands around a point, in the scene or flat on the screen) |
| 0x1B52D8 | 0x1B5688 | `src/battle/light_fx.c` (lights that belong to effects, guess: up to three, each with place, colour, size and time) |
| 0x1B5688 | 0x1B77B8 | `src/battle/body_spark.c` (short upright strokes out of a fighter's limbs and in rings around the body; started with 0 or 1 for a beginning and an end) |
| 0x1B77B8 | 0x1B8AA0 | `src/battle/soft_puff.c` (up to ten puffs drawn into the small copy of the picture: away from a place, towards it or around it; no caller found) |
| 0x1B8AA0 | 0x1BCB48 | `src/battle/swarm.c` (up to 40 swarms of small parts, 700 in all, that fly from a place or gather at it; used by the shots, the auras and the charging) |
| 0x1BCB48 | 0x1C0D18 | `src/battle/comet.c` (up to 10 groups of parts with tails, 200 parts and points in all; used by the shots, `ShotFx_Update4`) |
| 0x1C0D18 | 0x1C14A0 | `src/battle/shot_hit.c` (the object that carries what a thrown shot shows and hits; used by `shot_toss.c` and `shot_toss2.c`) |
| 0x1C14A0 | 0x1C4E08 | `src/battle/particle.c` (the particle system of the hit sparks: 256 particles, 1800 tracks that change their values over time) |
| 0x1C4E08 | 0x1C7548 | `src/battle/trail.c` (trails behind flying things, a straight and a bent kind; used by the blasts and shots) |
| 0x1C7548 | 0x1C7760 | `src/battle/drift_fx.c` (a drifting picture; nothing allocates its set) |
| 0x1C7760 | 0x1C8758 | `src/battle/ribbon.c` (ribbons that fly after a target; no caller found) |
| 0x1C8758 | 0x1C88E8 | `src/battle/eft_sets.c` (creates the 59 sets of effects of a battle) |
| 0x1C88E8 | 0x1C95C8 | `src/battle/side_swarm.c` (swarms at both sides of a fighter; no caller found) |
| 0x1C95C8 | 0x1CB5F0 | `src/battle/flash.c` (streaks of light where a blast begins) |
| 0x1CB5F0 | 0x1CCD60 | `src/battle/glow.c` (single glowing pictures of the blasts, the charging, the limbs and the shots) |
| 0x1CCD60 | 0x1CDE48 | `src/battle/limb_swarm.c` (swarms along the limbs; not among the sets that are created) |

### Effects on the ground

| Start | End | File |
| --- | --- | --- |
| 0x1CDE48 | 0x1D28A8 | `src/battle/stage_add.c` (creates the ground's dust, stones and rings for the events of a battle) |
| 0x1D28A8 | 0x1D3088 | `src/battle/stage_fx.c` (set-up of the ground's dust, stones and rings: nine lists of parts in one object; the functions around it, 0x1CDE48 to 0x1DBF28, create, move and draw them) |
| 0x1D3088 | 0x1D5E30 | `src/battle/stage_dust.c` (the ground's lists A to E: coloured dust, clouds, rings and stones) |
| 0x1D5E30 | 0x1D8AE8 | `src/battle/stage_rings.c` (its lists E to I, the wake behind a fighter and the dust at the limbs) |
| 0x1D8AE8 | 0x1DBF28 | `src/battle/stage_hit.c` (its clouds at the limbs and wakes, the drawing its lists share, the reset) |

### Further effects

| Start | End | File |
| --- | --- | --- |
| 0x1DBF28 | 0x1DC148 | `src/battle/se_repeat.c` (a sound that is played several times) |
| 0x1DC148 | 0x1DD1E8 | `src/battle/node_swarm.c` (swarms at nine places of a fighter's body) |
| 0x1DD1E8 | 0x1DDEA0 | `src/battle/flat_beam.c` (a flat beam that turns its flat side to the camera) |
| 0x1DDEA0 | 0x1DF458 | `src/battle/blade_trail.c` (the trail a blade draws) |
| 0x1DF458 | 0x1DF810 | `src/battle/view_veil.c` (a veil over each side's view) |
| 0x1DF810 | 0x1E4C08 | `src/battle/pic_anim.c` (pictures whose size, colour and angle run through three values) |
| 0x1E4C08 | 0x1E6640 | `src/battle/pic_tex.c` (sends the pictures of `pic_anim.c`, cuts quads at the edges of the view) |
| 0x1E6640 | 0x1E7328 | `src/battle/pic_fx.c` (an animated picture as an effect of its own) |
| 0x1E7328 | 0x1E74D8 | `src/battle/chara_spark.c` (sparks at the fighters 0x74 and 0x75) |
| 0x1E74D8 | 0x1E8C38 | `src/battle/vanish_fx.c` (jets, swarms and light around a fighter) |
| 0x1E8C38 | 0x1EB0F0 | `src/battle/swirl.c` (bands that turn around an axis or fly in a bend) |
| 0x1EB0F0 | 0x1EBC70 | `src/battle/swirl_set.c` (makes swirls at intervals) |

### Shared parts of the effects

| Start | End | File |
| --- | --- | --- |
| 0x1EBC70 | 0x1EBDC8 | `src/battle/eft_pool.c` (a list of free items) |
| 0x1EBDC8 | 0x1EC288 | `src/battle/eft_heap.c` (the memory of the effects) |
| 0x1EC288 | 0x1EDB20 | `src/battle/eft_model.c` (settings and drawing of an effect's model) |
| 0x1EDB20 | 0x1EDD98 | `src/battle/eft_obj.c` (objects of the effects among the scene's characters) |
| 0x1EDD98 | 0x1EEDB8 | `src/battle/eft_model_tri.c` (a model's triangles as packets) |
| 0x1EEDB8 | 0x1EEF28 | `src/battle/eft_math.c` (small calculations) |
| 0x1EEF28 | 0x1F2D18 | `src/battle/eft_prim.c` (register writes, lines, rectangles and pictures in the scene as packets) |
| 0x1F2D18 | 0x1F3768 | `src/battle/eft_task.c` (the tasks of the effects and their groups) |
| 0x1F3768 | 0x1F4278 | `src/battle/eft_tex.c` (the pictures of the effects on their way to the graphics chip) |
| 0x1F4278 | 0x1F4AF0 | `src/battle/eft_demo.c` (the effects of the scenes 0x28E to 0x297) |
| 0x1F4AF0 | 0x1F5958 | `src/battle/demo_shot.c` (the eleven attacks that these scenes show; perhaps a file for each) |

### Fighters

| Start | End | File |
| --- | --- | --- |
| 0x1F5958 | 0x1F9138 | `src/battle/fighter.c` (the fighters in play: set-up, update, end of a picture, results) |
| 0x1F9138 | 0x1F9A20 | `src/battle/fighter_level.c` (the levels of a fighter and what is added to them) |
| 0x1F9A20 | 0x1FA3D0 | `src/battle/fighter_motion.c` (the motions of a fighter) |
| 0x1FA3D0 | 0x1FCE88 | `src/battle/fighter_view.c` (the camera behind a fighter: place, shaking, flights) |
| 0x1FCE88 | 0x202DA0 | `src/battle/fighter_hit.c` (what a hit does to both fighters: guards, evading, reactions; its borders are guesses) |
| 0x202DA0 | 0x203E58 | `src/battle/fighter_member.c` (the members of a team, their health and ki) |
| 0x203E58 | 0x206E60 | `src/battle/fighter_fx.c` (starts and ends the effects of what the fighters do) |
| 0x206E60 | 0x207260 | `src/battle/fighter_model.c` (the model that a fighter carries, a guess; perhaps the end of the file in front) |
| 0x207260 | 0x207EA0 | `src/battle/fighter_pad.c` (the buttons of a fighter's controller) |
| 0x207EA0 | 0x20D450 | `src/battle/fighter_side.c` (questions about the fighter of a side, asked by its number) |
| 0x20D450 | 0x20EBD0 | `src/battle/fighter_move.c` (how the fighters move: ground, water, borders of the stage, places of before) |
| 0x20EBD0 | 0x20FAD0 | `src/battle/struggle_scene.c` (the camera and the winner when two fighters press against each other) |
| 0x20FAD0 | 0x2107B0 | `src/battle/fighter_sound.c` (sounds and voices of the fighters) |
| 0x2107B0 | 0x2111E8 | `src/battle/fighter_other.c` (questions about the other fighter: way, distance, size, what it does) |
| 0x2111E8 | 0x212320 | `src/battle/fighter_work.c` (access to the fighters and their bits; where they are put) |
| 0x212320 | 0x212C40 | `src/battle/fighter_state.c` (what a motion belongs to, the clock of the fight, random numbers, shaking of the controller) |
| 0x212C40 | 0x213660 | `src/battle/fighter_voice.c` (voices of the fighters) |
| 0x213660 | 0x215068 | `src/battle/fighter_step.c` (the step of a fighter through its states, its counters and gauges) |
| 0x215068 | 0x216990 | `src/battle/fighter_steer.c` (turning and moving of a fighter) |
| 0x216990 | 0x2175B0 | `src/battle/fighter_fly.c` (how the fighters fly and fall; access to their state; the end is a choice) |
| 0x2175B0 | 0x219908 | `src/battle/fighter_act.c` (helpers of the states, the states 0x49 to 0x4F) |
| 0x219908 | 0x21CAF0 | `src/battle/fighter_attack.c` (the states 0x50 to 0x65, 0x76 to 0x78, 0x7B to 0x7D: attacks from near and in flight) |
| 0x21CAF0 | 0x21FB00 | `src/battle/fighter_combo.c` (the states 0x66 to 0x72, 0x74, 0x75, 0x79, 0x7A: hits that follow others, charged ones) |
| 0x21FB00 | 0x223A90 | `src/battle/fighter_react.c` (the state a fighter is forced into; being hit: 0x81, 0x8E to 0xAB) |
| 0x223A90 | 0x225FF8 | `src/battle/fighter_guard.c` (the states 0x03 to 0x05, 0x2D, 0x3A to 0x48, among them guarding; its borders are guesses) |
| 0x225FF8 | 0x2289D0 | `src/battle/fighter_shoot.c` (the states 0x87 to 0x8D, ki shots by a guess, and 0x06 and 0x07: waiting, moving) |
| 0x2289D0 | 0x22BF00 | `src/battle/fighter_dash.c` (the states 0x08 to 0x10: flight, a walk, a jump, dashes) |
| 0x22BF00 | 0x22F0D0 | `src/battle/fighter_dodge.c` (the states 0x11 to 0x21: up and down, steps aside, darts, lying, falling) |
| 0x22F0D0 | 0x230BB0 | `src/battle/fighter_land.c` (the states 0x22 to 0x2C, 0xD9, 0xE0 to 0xE4: getting up, landing, blasts that meet, by a guess) |
| 0x230BB0 | 0x237088 | `src/battle/fighter_blast.c` (the states 0xAC to 0xD8: large attacks with ki, attacks in flight, by a guess) |
| 0x237088 | 0x238200 | `src/battle/fighter_throw.c` (the states 0x73, 0x7E to 0x85: throws, by a guess) |
| 0x238200 | 0x23BD30 | `src/battle/fighter_change.c` (the states 0x86, 0x2E to 0x39, 0xDA to 0xDF: changes of shape and place, joining, skills, by a guess) |
| 0x23BD30 | 0x23EAC0 | `src/battle/fighter_wish.c` (which state the buttons ask for; the eyes; the number of an attack, by a guess) |
| 0x23EAC0 | 0x242040 | `src/battle/fighter_param.c` (values of the characters: attacks, blasts, movement; no sign of a file border in front) |

### Items, bodies, fades, shop

| Start | End | File |
| --- | --- | --- |
| 0x242040 | 0x242878 | `src/battle/drop_item.c` (what a fighter drops when hit hard: a Dragon Ball or a coloured item, by a guess) |
| 0x242878 | 0x2437E8 | `src/battle/body_sim.c` (bodies that fall, bounce and roll over the stage) |
| 0x2437E8 | 0x243BD8 | `src/battle/screen_fade.c` (a rectangle over the whole screen; the menu screens use it) |
| 0x243BD8 | 0x247E80 | `src/battle/shop.c` (buying and selling items) |

The borders between these four are guesses, from their work variables and callers.

### Menu screens

| Start | End | File |
| --- | --- | --- |
| 0x247E80 | 0x248068 | `src/screen/voice_text.c` (the text that goes with a voice) |
| 0x248068 | 0x248708 | `src/screen/pass_view.c` (the window that shows a password) |
| 0x248708 | 0x24B7F0 | `src/screen/screen_list.c` (list of characters, voices, eyes and mouths, texts, numbers, items; perhaps several original files) |
| 0x24B7F0 | 0x24BED8 | `src/screen/film.c` (films from the disc, over the whole screen) |
| 0x24BED8 | 0x24C148 | `src/screen/screen_line.c` (the moving line "mc_line") |
| 0x24C148 | 0x250BF0 | `src/screen/chara_edit.c` (a character's items, fighting style and password) |
| 0x250BF0 | 0x251100 | `src/screen/item_text.c` (the window with an item's text) |
| 0x251100 | 0x253BE8 | `src/screen/item_list.c` (list of the items, also to choose one) |
| 0x253BE8 | 0x256360 | `src/screen/team_select.c` (putting a team together against a given one) |
| 0x256360 | 0x256E60 | `src/screen/item_wish.c` (choosing from seven items; takes the seven Dragon Balls) |
| 0x256E60 | 0x258418 | `src/screen/reward.c` (experience, money and items after a battle) |
| 0x258418 | 0x259378 | `src/screen/save_screen.c` (the window that saves the game) |
| 0x259378 | 0x25A060 | `src/screen/map_info.c` (the windows over the story's map) |

### Cameras and models

| Start | End | File |
| --- | --- | --- |
| 0x25A060 | 0x25AFE0 | `src/battle/cam_anim.c` (recorded cameras) |
| 0x25AFE0 | 0x25B860 | `src/gfx/camera.c` (matrices of a camera) |
| 0x25B860 | 0x25BB38 | `src/battle/scene_cam.c` (the camera of the scripted scenes) |
| 0x25BB38 | 0x25C228 | `src/battle/battle_view.c` (the two views, whole or split screen) |
| 0x25C228 | 0x25C618 | `src/battle/cam_shake.c` (shaking; its borders are a guess) |
| 0x25C618 | 0x25CC80 | `src/battle/free_cam.c` (a camera moved with the pad) |
| 0x25CC80 | 0x25E2D0 | `src/battle/chara_model.c` (takes a fighter's model file apart; the original file goes on) |
| 0x25E2D0 | 0x261060 | `src/battle/chara_pose.c` (motions, marks, matrices of the parts, hit shapes) |
| 0x261060 | 0x2625D0 | `src/battle/scene_model.c` (the models of the scenes; both ends are guesses) |
| 0x2625D0 | 0x2634F0 | `src/battle/chara_glow.c` (glow and pictures of a model; its original file probably goes on) |

### Drawing over the whole screen

| Start | End | File |
| --- | --- | --- |
| 0x278C80 | 0x2793F0 | `src/gfx/packet.c` (building packets for the graphics chip) |
| 0x2793F0 | 0x27A448 | `src/gfx/motion_blur.c` |
| 0x27A448 | 0x27AC38 | `src/gfx/cross_fade.c` |
| 0x27AC38 | 0x27BE68 | `src/gfx/warp_ring.c` |
| 0x27BE68 | 0x27C4C8 | `src/gfx/depth_blur.c` |
| 0x27C4C8 | 0x27DC10 | `src/gfx/bloom.c` |
| 0x27DC10 | 0x27E968 | `src/gfx/outline.c` |
| 0x27E968 | 0x27EDD0 | `src/gfx/sun_glare.c` |
| 0x27EDD0 | 0x27F2C8 | `src/gfx/tone_curve.c` |
| 0x27F2C8 | 0x27F7B0 | `src/gfx/part_glow.c` |
| 0x27F7B0 | 0x2806E0 | `src/gfx/ripple.c` |

### Drawing the fighters

| Start | End | File |
| --- | --- | --- |
| 0x2634F0 | 0x266938 | `src/battle/chara_draw.c` |
| 0x266938 | 0x267818 | `src/battle/chara_face.c` (eyes and mouth) |
| 0x267818 | 0x2684D0 | `src/battle/chara_reg.c` |
| 0x2684D0 | 0x2699C0 | `src/battle/chara_shadow.c` |
| 0x2699C0 | 0x26A220 | `src/battle/chara_node.c` (parts of a model by number) |
| 0x26A220 | 0x26A3E0 | `src/battle/chara_sway.c` (hair and clothes that move with the wind) |
| 0x26A3E0 | 0x26B030 | `src/battle/chara_limb.c` |
| 0x26B030 | 0x26BB48 | `src/battle/chara_chain_link.c` (probably the start of `chara_chain.c`) |

### Drawing over the whole screen, second part

| Start | End | File |
| --- | --- | --- |
| 0x2806E0 | 0x280BA0 | `src/gfx/depth_tint.c` |
| 0x280BA0 | 0x2813F0 | `src/gfx/post_fx.c` (what is drawn over the finished picture, in its order) |
| 0x2813F0 | 0x281CA0 | `src/gfx/depth_draw.c` |
| 0x281CA0 | 0x2824C8 | `src/gfx/fx_fade.c` |
| 0x2824C8 | 0x283880 | `src/gfx/dash_blur.c` |
| 0x283880 | 0x284758 | `src/gfx/shock_wave.c` |
| 0x284758 | 0x284888 | `src/gfx/depth_near.c` |
| 0x284888 | 0x284F88 | `src/gfx/curtain.c` (the picture gets dark or white) |
| 0x284F88 | 0x285A18 | `src/gfx/water_warp.c` |
| 0x285A18 | 0x285E78 | `src/gfx/depth_alpha.c` |
| 0x285E78 | 0x287110 | `src/gfx/tex_file.c` (textures of a file made ready) |
| 0x287110 | 0x288340 | `src/sys/password.c` (passwords for a fighter or an item) |

### Moving pictures of the menus

Converted Flash movies. The borders between the movie files are guesses.

| Start | End | File |
| --- | --- | --- |
| 0x26BB48 | 0x26BD80 | `src/gfx/chara_chain.c` (swinging chains of a model; probably the end of the model file in front) |
| 0x26BD80 | 0x26C4F8 | `src/gfx/movie_keys.c` (what a movie does when a button is pressed) |
| 0x26C4F8 | 0x26C9F0 | `src/gfx/movie_layer.c` (what lies on a movie's layers) |
| 0x26C9F0 | 0x26D090 | `src/gfx/movie_data.c` (reading of the file) |
| 0x26D090 | 0x26E310 | `src/gfx/movie_sprite.c` (frames, labels and actions) |
| 0x26E310 | 0x26E7F0 | `src/gfx/movie_draw.c` |
| 0x26E7F0 | 0x26F180 | `src/gfx/movie.c` (what the screens call) |
| 0x26F180 | 0x26FBD0 | `src/gfx/movie_shape.c` |
| 0x26FBD0 | 0x270FF0 | `src/gfx/movie_clip.c` (clips found by their name) |
| 0x270FF0 | 0x2712B0 | `src/gfx/gfx_frame.c` (start of the graphics chip, change of the two frame buffers) |

### Drawing of the stage

| Start | End | File |
| --- | --- | --- |
| 0x2712B0 | 0x271F30 | `src/gfx/gfx_reg.c` (single settings of the graphics chip, clearing) |
| 0x271F30 | 0x271FB0 | `src/gfx/pack.c` (files of several parts) |
| 0x271FB0 | 0x2720D8 | `src/gfx/stage.c` (begin and end) |
| 0x2720D8 | 0x272C60 | `src/gfx/stage_item.c` (things with a model that moves) |
| 0x272C60 | 0x272E98 | `src/gfx/stage_file.c` (which file, places of the camera) |
| 0x272E98 | 0x273868 | `src/gfx/stage_zone.c` (zones, size, what is seen) |
| 0x273868 | 0x273A60 | `src/gfx/stage_load.c` |
| 0x273A60 | 0x274E48 | `src/gfx/stage_obj.c` (things that can be broken) |
| 0x274E48 | 0x2762F0 | `src/gfx/stage_draw.c` (start is a guess: its first function can also end `stage_obj.c`) |
| 0x2762F0 | 0x276F80 | `src/gfx/stage_info.c` (light, colours and other values) |
| 0x276F80 | 0x277E68 | `src/gfx/stage_sound.c` |
| 0x277E68 | 0x278C80 | `src/gfx/picture.c` (pictures and rectangles on the screen) |

### Memory card, memory and controllers

| Start | End | File |
| --- | --- | --- |
| 0x288340 | 0x28AFA0 | `src/sys/mc.c` (the memory card, on Sony's libmc) |
| 0x28AFA0 | 0x28B290 | `src/sys/vif_list.c` (list of the packets of one picture) |
| 0x28B290 | 0x28BA70 | `src/sys/dma.c` (transfers to the graphics and sound chips) |
| 0x28BA70 | 0x28BC08 | `src/sys/mem.c` (allocation) |
| 0x28BC08 | 0x28BCF8 | `src/sys/spu_mem.c` (places in the sound chip's memory) |
| 0x28BCF8 | 0x28C648 | `src/sys/pad.c` (controllers) |

### Collision shapes and random numbers

| Start | End | File |
| --- | --- | --- |
| 0x28C648 | 0x28C718 | `src/sys/pad_ready.c` (probably the last function of `pad.c`) |
| 0x28C718 | 0x28C760 | `src/sys/rand_mt.c` |
| 0x28C760 | 0x28C7D8 | `src/sys/line_timer.c` |
| 0x28C7D8 | 0x28C948 | `src/sys/pad_vib.c` |
| 0x28C948 | 0x28CEE8 | `src/sys/mt19937.c` (the public random number generator of that name) |
| 0x28CEE8 | 0x28D260 | `src/gfx/col_box.c` |
| 0x28D260 | 0x28D348 | `src/gfx/col_mesh.c` |
| 0x28D348 | 0x28D520 | `src/gfx/col_obb.c` |
| 0x28D520 | 0x28D968 | `src/gfx/col_box_test.c` |
| 0x28D968 | 0x28DB98 | `src/gfx/col_tree.c` |
| 0x28DB98 | 0x292750 | `src/gfx/col_obb_test.c` |
| 0x292750 | 0x293BE0 | `src/gfx/col_sweep.c` |
| 0x293BE0 | 0x294788 | `src/gfx/col_sphere.c` |
| 0x294788 | 0x295F80 | `src/gfx/col_shape.c` |
| 0x295F80 | 0x297348 | `src/gfx/rigid_body.c` |
| 0x297348 | 0x297420 | `src/sys/hermite.c` |

### Sound, loading, matrices, scripts

| Start | End | File |
| --- | --- | --- |
| 0x297420 | 0x297908 | `src/sys/snd_rpc.c` (calls to the second processor) |
| 0x297908 | 0x2982E8 | `src/sys/sound.c` |
| 0x2982E8 | 0x298548 | `src/game/save_data.c` |
| 0x298548 | 0x299A58 | `src/screen/loading.c` |
| 0x299A58 | 0x29BAB0 | `src/sys/quat.c` |
| 0x29BAB0 | 0x29BB88 | `src/sys/timer.c` |
| 0x29BB88 | 0x29C848 | `src/screen/yes_no.c` |
| 0x29C848 | 0x29E318 | `src/sys/mtx_stack.c` |
| 0x29E318 | 0x29F080 | `src/gfx/draw_prog.c` (the programs of the vector unit) |
| 0x29F080 | 0x29FC58 | `src/game/gsc.c` (the player of the scripts) |
| 0x29FC58 | 0x29FEB0 | `src/sys/list.c` |

### Screens of the overlay

| Start | End | File |
| --- | --- | --- |
| 0x3B3100 | 0x3B43F0 | `src/menu/main_menu.c` |
| 0x3B43F0 | 0x3B6C30 | `src/menu/film_tex.c` (moving pictures from a film) |
| 0x3B6C30 | 0x3B7FA8 | `src/menu/sprite_anim.c` |
| 0x3B7FA8 | 0x3B84B8 | `src/menu/overlay_main.c` (loads the archives and runs one screen after the other) |
| 0x3B84B8 | 0x3BB2A8 | `src/menu/title.c` |
| 0x3BB2A8 | 0x3BBEF8 | `src/menu/boot_card.c` |
| 0x3BBEF8 | 0x3BC460 | `src/menu/boot_logo.c` |
| 0x3BC460 | 0x3BC6A0 | `src/menu/pad_check.c` |
| 0x3BC6A0 | 0x3BE778 | `src/menu/pass_old.c` (guess: a password of an older game) |
| 0x3BE778 | 0x3C0890 | `src/menu/pass_list.c` (the characters from passwords) |
| 0x3C0890 | 0x3C2840 | `src/menu/pass_menu.c` |
| 0x3C2840 | 0x3C6408 | `src/menu/pass_input.c` |
| 0x3C6408 | 0x3CB1D0 | `src/menu/tour_chara.c` (tournament: choice of the characters) |
| 0x3CB1D0 | 0x3CB420 | `src/menu/tour.c` |
| 0x3CB420 | 0x3CD988 | `src/menu/tour_menu.c` |
| 0x3CD988 | 0x3CFCD0 | `src/menu/tour_result.c` |
| 0x3CFCD0 | 0x3D1928 | `src/menu/tour_bracket.c` (the table of the fights) |
| 0x3D1928 | 0x3D84C8 | `src/menu/tour_table.c` (who fights whom, and the announcer) |
| 0x3D84C8 | 0x3DB828 | `src/menu/item_fusion.c` |
| 0x3DB828 | 0x3DC7A8 | `src/menu/edit_menu.c` |
| 0x3DC7A8 | 0x3DEA48 | `src/menu/chara_guide.c` (about the characters) |
| 0x3DEA48 | 0x3DF9E8 | `src/menu/text_guide.c` |
| 0x3DF9E8 | 0x3E0B48 | `src/menu/guide_menu.c` |
| 0x3E0B48 | 0x3E1AE0 | `src/menu/sound_test.c` |
| 0x3E1AE0 | 0x3E3D38 | `src/menu/option_button.c` |
| 0x3E3D38 | 0x3E6848 | `src/menu/option_menu.c` (options, saving and loading) |
| 0x3E6848 | 0x3E83D8 | `src/menu/option_screen.c` |
| 0x3E83D8 | 0x3EA1C8 | `src/menu/option_sound.c` |
| 0x3EA1C8 | 0x3EC690 | `src/menu/lesson.c` |
| 0x3EC690 | 0x3EC910 | `src/menu/training_mode.c` |
| 0x3EC910 | 0x3F0748 | `src/menu/training_menu.c` |
| 0x3F0748 | 0x3F3F90 | `src/menu/ultimate_chara.c` (Ultimate Battle) |
| 0x3F3F90 | 0x3F5750 | `src/menu/ultimate_result.c` |
| 0x3F5750 | 0x3F8160 | `src/menu/ultimate_tower.c` |
| 0x3F8160 | 0x3F9300 | `src/menu/ultimate_exp.c` |
| 0x3F9300 | 0x3F9608 | `src/menu/ultimate.c` |
| 0x3F9608 | 0x3FA6B0 | `src/menu/ultimate_menu.c` |
| 0x3FA6B0 | 0x3FB620 | `src/menu/ultimate_ranking.c` |
| 0x3FB620 | 0x3FE0C0 | `src/menu/ultimate_rating.c` |
| 0x3FE0C0 | 0x3FF150 | `src/menu/ultimate_save.c` |
| 0x3FF150 | 0x402E58 | `src/menu/ultimate_climb.c` (the tower between the fights) |
| 0x402E58 | 0x405500 | `src/menu/duel_rule.c` |
| 0x405500 | 0x40A710 | `src/menu/duel_single.c` (one character for each side) |
| 0x40A710 | 0x4120D0 | `src/menu/duel_chara.c` (duel: choice of the characters) |
| 0x4120D0 | 0x418410 | `src/menu/tag_select.c` |
| 0x418410 | 0x4186B8 | `src/menu/duel.c` |
| 0x4186B8 | 0x41A928 | `src/menu/stage_select.c` |
| 0x41A928 | 0x41BF08 | `src/menu/duel_menu.c` |
| 0x41BF08 | 0x41C1B8 | `src/menu/greeting_mode.c` |
| 0x41C1B8 | 0x41C8D8 | `src/menu/greeting.c` |
| 0x41C8D8 | 0x41FAD8 | `src/menu/story_select.c` | choice of story, chapter and difficulty |
| 0x41FAD8 | 0x421300 | `src/menu/scene_intro.c` (introduction to one of 25 scenes) |

### Texts, scenes, tasks

| Start | End | File |
| --- | --- | --- |
| 0x29FEB0 | 0x2A0610 | `src/game/gsc_arg.c` (probably the end of `gsc.c`) |
| 0x2A0610 | 0x2A2AF0 | `src/gfx/text.c` (texts in the game's fonts) |
| 0x2A2AF0 | 0x2A2C98 | `src/screen/pad_missing.c` |
| 0x2A2C98 | 0x2A3170 | `src/gfx/text_icon.c` (pictures of buttons in a text) |
| 0x2A3170 | 0x2A4EF8 | `src/game/demo.c` (scenes that a script plays) |
| 0x2A4EF8 | 0x2A85B0 | `src/game/demo_cmd.c` (the commands of those scripts) |
| 0x2A85B0 | 0x2A89E8 | `src/game/task_queue.c` |
| 0x2A89E8 | 0x2A8D90 | `src/game/story_state.c` (the state of the story, kept in the save data) |
| 0x2A8D90 | 0x2A9740 | `src/game/story_chara.c` |
| 0x2A9740 | 0x2AA098 | `src/game/story_visit.c` |
| 0x2AA098 | 0x2AD668 | `src/game/story.c` |
| 0x2AD668 | 0x2ADA80 | `src/game/story_field.c` |
| 0x2ADA80 | 0x2B2230 | `src/game/map_figure.c` (the figures on the map) |
| 0x2B2230 | 0x2B24C8 | `src/game/map_figure_voice.c` |

## Landmarks in the game's code

| Address | What | Evidence |
| --- | --- | --- |
| 0x100388 | `main`: IOP restart, IRX modules | Called by the entry point |
| 0x299380 | Loading screen | `now_loading` |
