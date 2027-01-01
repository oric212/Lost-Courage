# Plan: the game from its C

## Goal

The game's own code runs from the decompiled C. The recompiled code started as the whole game and is replaced group by group, so there is a playable game at every step. The libraries (Sony, CRI, the C library) and the PS2's system functions stay recompiled (the user, 2026-12-25).

## State

| Step | State |
| --- | --- |
| 1. Trial | done |
| 2. Vector math | done |
| 3. All files | they run, all of the game's own code from C (7,550 functions, 2026-12-27); compared over all 200 story parts, 73 towns, 65 fights and the ten menu screens. Next: playing by hand |
| 4. What is left of the game's code | open |
| 5. Extras | bloom, outline, glow and the pictures in between use what the C knows ([Speed](#speed)); widescreen, 60 fps, HD textures, struggle buttons and online battles work; the settings and "Online battle" are in a menu in the game. There is no launcher |
| Release | v0.1, 2027-01-01, for Windows and Linux ([notes](guides/release/RELEASE_NOTES_v0.1.md), [how to make one](guides/BUILDING.md#make-a-release)) |

## How it works

1. **Compile the C as it is.** GCC's x32 mode (`-mx32`) makes 64-bit code with 4-byte pointers, so every structure keeps its PS2 layout. The matching C stays the only source; what the PC needs differently stands behind `#ifdef`.
2. **Use the PS2's addresses.** The runtime's 32 MB of game memory lie at 0x00100000 and up in the PC program too. A pointer then has the same value in the C and in the recompiled code, and the variables come from `config/symbols`.
3. **Link the C into one block of its own,** loaded at a fixed address below 4 GB. The port's own compiler never sees the C.
4. **Connect both sides with generated stubs:**
   - recompiled code calls C: the port's `replaceFunction` puts a stub at the function's address
   - C calls recompiled code: a stub copies the argument registers into the port's CPU context
   - C calls C through a slot, a jump that the runtime can turn to another function; so its hooks (the fight starter, online battles) and the switches still work
   - the library's small functions that the C calls most (vectors, matrices, `memcpy`, `strcmp`, `rand`) are part of the block too: `game/library.c`
   - C calls through a pointer: the compiler sends these calls to a lookup by PS2 address (`-mindirect-branch=thunk-extern`)
5. **Every function has a switch,** C or recompiled: `BT2_GAME_OFF=<names, @file or all>`. When something breaks, halving the list finds the function. Functions that take a whole structure can only be switched all together.
6. **Unnamed constants** (strings, tables) lie at 0x00190000, over PS2 code that nothing runs any more, where recompiled code and transfers can read them.

The bridge is in `runtime/native/`: `low_memory` (main RAM at the PS2's addresses), `game_block` (loads the block, passes arguments and results) and `bridge.asm`, on Linux `bridge_linux.S` (changes stack and float mode). While C runs it uses the game's own stack.

`game/build.py` adapts what the PS2 and its compiler do differently:

| Difference | What the build does |
| --- | --- |
| Adding and subtracting drop low bits of the smaller number | the compiler's `addss` and `subss` are replaced in its assembly |
| Multiplying rounds toward zero; no denormals | the processor's float mode while C runs |
| Dividing and square roots round to nearest; dividing by zero gives the largest number | replaced, as above |
| Converting to a whole number stops at the limits | replaced, as above |
| Constants are cut off, not rounded, also calculated ones (`1.0f / 511.0f`) | written into the preprocessed C as exact numbers; 159 of the 552 constants would be wrong |
| The compiler must not work out `acosf(1.0f)` itself | its own math functions are off |
| Assembly for the PS2 inside the C | `game/ps2_asm.py` translates it, instruction by instruction; the vector unit's registers are the runtime's, so recompiled code sees the same ones. The compiler is told that it reads and writes memory; without that it dropped values stored for it |
| Arguments are worked out from left to right (`f(rand(), rand())`) | `game/arguments.py` puts them into variables first. `tools/check/call_order.py` compares the order of all calls with the PS2's code: 4 of 7,518 functions differ, none in a way that matters |
| A structure as an argument or result travels by its address | small C functions between the two sides, written by the build; also for files that declare it as a pointer |
| A function's address as a value | the PS2's address, which tables and recompiled code know |

Not handled, and reported by the script: 64-bit floats, and floats converted to 64-bit numbers.

## Settings and extras

- **A release starts by itself:** without Python and a checkout, `runtime/host/packaged_start.h` finds the disc, card and texture pack (when `game/` lies beside the program) and starts the program again with them, as `tools/run.py --play` does. `BT2_SILENT=1`: without sound, for tests.
- **The menu** (`runtime/host/overlay.h`, `menu_host.h`) lies over the standing game. What a change needs is done before the next picture (`follow_settings` in `runtime/probe/entry_probe.cpp`).
- **From the settings to the program:** `runtime/host/live_settings.cpp` turns them into the `BT2_...` switches. A switch set by hand at the start keeps its value.
- **The Graphics tab has eight rows** (the user, 2026-12-27: too many options). "Resolution" is the new renderer's size: 1, 2, 4, 8 or 16 pixels for each of the game's, or the window's own, each shown exactly, with "32x" before it from 32 pixels for one of the game's on, as at 4K; "(now 90%)" after it while it draws smaller to keep up. "Frame rate" has 30, 60, 90, 120 and the screen's at every one of them. `original_renderer = 1` in the settings file: the original alone, for comparisons. "Edge smoothing" has Normal and High ([renderer.md](renderer.md)). "Enhanced lighting" switches blast lighting, soft shadows and vivid colours; "Anime shading" the two-tone shading, the edge light and the smooth effects. In the settings file each keeps a line of its own; set apart there, the row says "Partly".
- **Always on, no settings:** low input lag, fast loading (not online) and edge smoothing. Setting `BT2_LOW_INPUT_LAG`, `BT2_FAST_LOADING` or `BT2_EDGE_FILTER` to 0 turns them off for comparisons.
- **In the game's own C** (`#ifdef BT2_PC` in `decomp/`), told by the few numbers of `decomp/include/pc_settings.h`, which `live_settings::toGame` writes. Without the C these do nothing:

| Extra | Where in the C |
| --- | --- |
| Widescreen: the picture | `WIDE_OR` in the cameras' files; `Camera_FollowShape` for a fight that is running |
| Widescreen: the fight display keeps its shape | `sprite.c`, `text.c`, `battle_main.c` |
| Background blur: Original, Light (a quarter of the game's), Off | `depth_blur.c`: its palette; not drawn |
| Widescreen: the turning stick of the prompt stays in its star (a mirrored piece belongs to the right side, so it jumped) | `hud_center.c` |
| Under water and in hot air the picture stays sharp: its bent copy, half the size on the PS2, is marked (`PC_SHARP_COPY`) and the new renderer keeps it as fine as the picture | `water_warp.c`, `ripple.c` |
| Widescreen: a team's lower arrow stays beside its next fighter (turned round, not mirrored: it was put on the right) | `sprite.c` |
| Blast lighting, soft shadows, vivid colours ([visuals.md](visuals.md)) | `look.c` |
| The pressure ring without blocks | `warp_ring.c` |
| Struggle buttons: Square in beam struggles and clashes | `fighter_land.c`, the prompt in `hud_center.c` |
| Saving without questions, and the memory card icon | `Mc_AutoSave` in `mc.c`, called by the menus' and the story's save screens; `SaveIcon_Draw` in `screen_fade.c` |
| Story menus: hold up or down to scroll, faster with time, no wrapping | `story_select.c` |
| Menus keep a button pressed while an entry still moves (the original loses it for 16 pictures), but not after a confirm, nor when nothing was held for less than 3 pictures before it | `Pad_Keep` in `pad.c`; fights read the controllers as before |
| Menu artwork moves evenly: placed to a sixteenth of a PS2 pixel, not to whole ones | `CORNER_XYZ` in `movie_draw.c` |
| Scrolling artwork moves by parts of its pixels too; texts move with the panel they stand on | `Movie_ScrollClipRect` in `movie.c`, `Text_SetFraction` in `text.c` |
| Low input lag and the pictures in between (both renderers): the loops of fights and of the story say that they run, and the wait at a step's end tells the program (`Pc_WaitStep`). Without the C both are off | `Battle_Loop` and `Battle_LoopSplit` in `battle_main.c`, `Story_RunScene` in `story.c`, `LineTimer_Wait` in `line_timer.c` |
| Looping menu animations without a repeated picture at each round | `MovieSprite_Step` in `movie_sprite.c` |
| New screens without standing still: the archives' unpacker in C | `func_002B24C8` in `file.c` |
| Widescreen on a split screen: the left player's radar keeps its parts together at the middle line | `sprite.c`, `hud_radar.c` |
| Online: the own view on the whole screen, own radar and prompt | `battle_view.c`, `hud_radar.c`, `hud_center.c` |
| Online: each round starts locked on; no "Return to Main Menu" | `fighter.c`, `battle_menu.c` |
| The right English win lines for Super Saiyan 2 Goku | `adx.c` |
| A damaged save is refused (the original takes it unless both numbers of its checksum are wrong); no half save on a full card | `mc.c` |
| The shop's button does nothing in an empty list (the original goes on with item -1, a part of the last own character) | `shop.c` |

- **Saving.** The game saves by itself where it used to ask, and only when something changed. It still asks before a new game overwrites a save, also one without its icon files, which is loaded and saved to like any other and gets them again. A save is written beside the old one, checked, and only then takes its place, so a full disk or a power cut leaves the old one (`services/whole_file.*`); the one before stays as `.bt2-bak`, which the game never sees. The wait for the disk is on another thread. Seen: a new game, an option changed, the end of a story chapter (and that save loaded again), Options > Save, the shop (money and items bought and sold), all three tournaments won (money, points, bonus item), a cleared course of Ultimate Battle Z (course, ranking, item), a character from a password put into an empty and a used place and deleted again. Not seen: second place in a tournament, a password of the first Budokai Tenkaichi. An online battle never saves.
- **A card that cannot be used** (each tried): without one, on a full one and with a damaged or write-protected save the game says so, a new game can go on without saving, and nothing on the card changes. A save that fails between two screens is only named in the log and tried again at the next one. The card is always formatted, so the game's formatting is never reached.
- **Import and export** (`save_files.cpp`): reads `.ps2` memory cards, `.cbs` and `.psu`, writes `.psu`; a save is taken only when its size and checksum are right. The save it replaces is kept in `saves`; an import cut short is put right at the next start.
- **Settings** that cannot be written or read never end the game: damaged lines are left out, and the menu says when they were not saved. The memory card is chosen once (a folder with the save, then "Card N") and named there. Paths with any letters work (`lost_courage.manifest`; Windows 10 1903 or later).
- **Struggle buttons, measured** (forced struggles, presses 15 % uneven as a thumb's, 2026-12-30). The user's wish: harder than before, the computer as in the original, every level winnable by hand. In a beam struggle a press pushes 0.6, and 1.0 once they come fast (0.8 before; 0.6 alone needed about 13 a second at level 7); in a clash it counts 4 (6 before). Turning the sticks is as it was. The player loses below and wins above about:

| Level of the computer | Beam struggle | Clash |
| --- | --- | --- |
| 3 | 5 to 6 presses a second | 5 to 6 |
| 5 | 7 to 8 | 6.5 to 7.5 |
| 7 | 8 to 8.5 | 7 (it counts as at level 5) |

  99 hits in a clash, the most, take about 10 presses a second (about 7 before).

- **HD textures** are found by the names that PCSX2 gives them, made from the texture's data; the packs are named that way. The C knows a texture's file and number, but not that name: using them would need a table made from the disc, and the pictures are already read ahead when the game loads a file (907 of 979 in the recorded fight). So it stays as it is.
- **Still outside the C:** quick start, fast loading, low input lag, the in-between pictures, volumes.

## What was found (2026-12-26)

- **Float operations:** 20 million random cases give the same bits as the runtime's model of the PS2 (`runtime/ee/ps2_fpu.cpp`).
- **Single functions:** 1,612 were compared on their own calls in a fight. None differs in a way that matters: `Aura_TaskUpdate` (numbers that are never set), `Fighter_ClearBonuses` (a result that is never set), `Mem_Init` and `SceneModel_Create` (the library's own bookkeeping).
- **Checks over many scenes** go through `tools/quiet.py`: one at a time, the lowest priority, a quarter of the processors. Three at once at full speed froze the user's computer (2026-12-27).
- **Everything run both ways** (`tools/check/sweep.py`, the computer plays both sides): the 200 story parts from map to results, the 73 towns, 65 fights with every fighter and stage, the ten menu screens. All reach the same end with the same fights, results and rewards. What differs in memory is what the game copies from unused stack into drawing lists, and counters of sound and loading.
- **Breakable objects of a stage were mixed up** from the 32nd on: `1L << n` has 64 bits on the PS2 and 32 on the PC (`StgCol_QueryZone`). It showed in fight 18 against 111. No other `long` in the C does harm.
- **Story part 3,2** draws a piece of a trail at another depth for eight pictures: a bug of the original that reads unset corners (`decomp/docs/original_bugs.md`), not one of the C.
- **A recorded session** of the user: over its seven fights (24,000 pictures, plain graphics, 4:3) 227 of 228 pictures compared are identical to the recompiled game's, the last one all but identical.
- **60 fps switched on in the menu** froze the game, unless super-sampling changed too: the second renderer waited for the first one's unfinished work (`GpuGsMirror::attachShared`).
- **Mistakes found that way:** the old C of `Bolt_SetPoints` had wrong values (it matches the PS2's bytes since); the build script had sent `EdgeWall_DrawTri`'s calls to the wrong place, which ended two fights.
- **The planet that blows up** when a stage is destroyed was a narrow strip (seen by the user): the dropped values of the table above. Of the blocks of PS2 assembly, 17 that use memory were at risk; all are covered since.
- **Address 0.** The original reads through an empty pointer in places (`GscThread_Run` in episode 23). `game_block.cpp` catches that and gives the PS2's low memory; the log names the function.
- **Online:** the menu's "Online battle" starts the program again for it (`online_menu.h`), and its end leads back to the title screen; host, join and return were tried with two copies on one PC (2027-01-01). Two copies on one PC stayed alike through a fight with a beam struggle (4,810 fields, 81 checks) with every pairing of the two renderers tried, at different rates, and while both changed renderer in the fight; the memory of both differed only in drawing. A beam struggle used to end the battle: two unset words in the controllers' requests differed, which nothing reads (`sif_rpc.cpp` leaves them out of the check). Two players with different builds or "Struggle buttons" do not start, and a screen says why. When a battle ends by itself, a screen gives the reason (the other player left, the connection was lost, the games no longer matched) and the program closes after ten seconds; a player who crashes is noticed after five, one who has not sent anything yet after 120. Every packet carries a secret number of the session, so strangers change nothing: a whole battle ran through 1.3 million made-up packets, and one on a simulated bad line (20 ms, 5 % lost) through 505,000 (2026-12-27). A restarted player cannot rejoin. While the window is dragged a timer keeps the connection (tried with made-up messages only). The router's port closes when the battle ends; on Windows it stays open when the program is ended from outside. Seen with a crash in the menus, in a fight and during a pause, with "End online battle", with a closed window in the menus and in a fight, and while minimized: no window and no program stayed. Before, addresses of the PC had leaked through unset values into the sound requests; `bridge.asm` clears them. Both players need the same build of the C, which is checked when they connect.
- **One field less while loading:** the runtime tells time by counting calls, and the C makes others. So whole runs are compared by their memory at the end, no longer field by field.
- **Straight cuts through the light of beams:** the game's own drawing. Large glows stand at one single depth, so the ground hides them from one line on. The C, the recompiled code and BT2-Recomp draw the same picture; it was not compared with a PS2 or an emulator.
- **Not played by hand yet.**

## Known difficulties

- **Stack.** The C needs more of the game's stack than the PS2 code did; the small stacks of side threads have to be watched.
- **Game time.** The slots count the calls between C functions; loops in C are not counted.
- **Prototypes that disagree.** Three needed another C for the PC (`SceneModel_SetDrawA8`, `SpriteMtx_SetPos`, `StageFx_AddB`); the rest are harmless on the PC.
- **Hardware.** The C reaches the PS2's registers through `sys/hw.h`; on the PC the runtime's model of the hardware answers, the one the recompiled code uses. The game never calls six of these functions; what four of them ask for, that model refuses.
- **Values that the C leaves unset** (`decomp/docs/original_bugs.md`) need a value on the PC.
- **Two test tools** (`BT2_RERUN_CHECK`, `BT2_RUN_AHEAD_MEASURE`) watch the game's memory in a way that excludes the PS2's addresses and do not run with the C.

## Menus

Measured in the recorded session (2026-12-26). BT2-Recomp has the original's behaviour in all of them.

| | Before | Now |
| --- | --- | --- |
| Standing still at new screens | 8, 17 and 6 pictures | none |
| The main menu's background, pixels moved per picture (1280 wide) | 5, 7.5, 5, 5, 7.5 | 5.9, 5.9, 6.0, 6.0 |
| The main menu's background stands still | one picture in 120 | never |

- **The standing still was unpacking** (`func_002B24C8`, a library function that ran recompiled): the runtime counts its loops as time of the PS2. The C one gives the same bytes for 19,904 archives of the disc.
- **And waiting for files:** CRI's library takes one step at each picture's end. With fast loading it takes them at once (`EeRuntime::fileWait`; `BT2_FILES_AT_ONCE=0` turns it off; not online).
- **Scrolling artwork** stands still in 22% of the pictures in the Data Center (50% before), in 24% in the tournament menu (48%).
- **Not the cause of stutters, measured:** the times pictures are presented (even to about 0.5 ms), HD textures read late (nearly all before the main menu, 30 ms at most). The title bar's flame and the talking mouths change every fourth picture by design.
- **Animations run at the original's speed** (six screens compared with the recompiled game). The title bar's flame, the icons, the eyes and the mouths are flip-books of a few drawings; they stay as they are (the user, 2026-12-26).
- **Tried and taken out:**
  - Menu animations three times as fast with shorter fades. The user found it odd, and the stutters stayed.
  - Keeping a press made while a menu still moves. The original loses it, and so does this version (the user, 2026-12-26).
  - Reading the buttons after the wait for the picture, one picture sooner. Windows look at the buttons before their menu does, so a press could count for both.
- **One press counted twice, in menus and fights (fixed, `press_latch.h`):** a press made just before a field was found by the field's own reading, and reported once more by the thread that samples between fields: about 1 press in 30. The slow answers of empty controller slots had hidden it until they were asked less often. In a simulation of 18,000 presses: 586 too many before, none after.

## Story map and scenes at 60 fps

The original draws them at 30 pictures a second, like the fights; the pictures in between now cover them too, with the same setting (`Story_RunScene`, `EeRuntime::scene_step`; `BT2_SIXTY_FPS_STORY=0` leaves them at 30).

- **At real speed, the user's settings, 39 s of flying:** 1,138 pictures in between, none late; 16.7 ms from picture to picture in place of 33.4; 6 gaps more than 2 ms off, the longest 23.7 ms.
- **The game itself is unchanged:** the same pictures of its own and the same memory with and without, but for leftovers on the stack.
- **Fighters' flat shadows** (city stages) are blended with the ground they lie on (`blendFlatShadow`, `vif1_blend.cpp`); before, they vanished in the pictures in between while the camera moved.
- **Looked at:** the maps of episodes 0, 4 and 10, a scene before a fight, and the scenes of episode 20, part 3. Towns and the other maps were not.

## Portraits and minimap

- **Minimap of the story map:** the original draws it into a picture 256 pixels wide and pastes that onto the screen, so it stayed blurred at any setting. The PC version draws it straight onto the screen, with the pack's texture (`StoryMap_WriteDirect`, `story.c`). The glow around the land, which the original blends twice, is darkened to match: 0.7 of 255 from the original on average.
- **Speaking portraits:** the texture pack lacks some, such as Super Saiyan 4 Goku's. These are the game's own, enlarged four times with clean lines (`picture_sharpener.h`); no detail is added. The pack's own files always come first.
- **When:** right after the dialogue is loaded, found by their entries in its files (`loaded_portraits.h`), so they are sharp from their first picture. About 0.2 s each, on a loader thread. Only with HD textures on.

## Speed

**The benchmark** (`python tools/perf/bench.py`) replays the user's recorded session: button presses by field, made with BT2-Recomp. They fit only while menus and loading take as long as there. Since new screens no longer stand still (2026-12-26, 15:15) the main menu came 23 fields sooner, the presses chose the training, and no fight was reached. The script now switches those two savings off for its runs (`BT2_FILES_AT_ONCE=0`, the recompiled `func_002B24C8`), so loading is timed as the original's. It counts the pictures of fights (3,384 of the first 5,300; 18,000 in all seven fights, as in BT2-Recomp) and ends with an error when they are missing or others.

The first fight, 5,300 pictures, one program at a time:

| | With the C | BT2-Recomp |
| --- | --- | --- |
| Plain graphics (1x), pictures a second | 277 | 163 |
| The user's settings (16x, HD, 60 fps), pictures a second | 139 | 114 |
| Processor time at the user's settings | 83 s | 109 s |
| In a window at real speed, 4,300 pictures: more than 2 ms off their time | 0 in one run, 10 in another | 0 |
| The longest gap between two pictures in the even run (16.7 ms is even) | 17.9 ms | 17.5 ms |

BT2-Recomp ran in 4:3 and with the game's full distance blur in these runs: the script gave it this program's names for the two settings (corrected since, not run again).

**A pair in a fight,** the game's picture and the one in between, from one to the next (2026-12-26). No speed limit, no window, every enhancement on in both, 1,344 pairs a fight, two runs each:

| Fight | With the C | BT2-Recomp |
| --- | --- | --- |
| 48,81,0 | 9.5 ms | 10.8 ms |
| 24,105,8 | 9.6 ms | 11.5 ms |
| 0,76,75 | 8.9 ms | 10.7 ms |
| **All, mean** | **9.3 ms** | **11.0 ms** |
| 99% within | 11.5 to 13.2 ms | 13.5 to 14.7 ms |
| Processor time of a run, loading included | 35.4 s | 45.5 s |

At real speed a pair has 33.4 ms. About five pairs a fight took 30 to 100 ms, at nearly the same places in both programs; the cause is not known (not the reads from the disc image). At real speed no picture was late.

At the user's settings the processor sets the speed, not the graphics card: less work for the card helps weaker cards and heavy moments.

**Drawn from what the C knows (2026-12-26),** measured the same way, two runs each, before the direct calls below:

| | Pictures a second | Graphics card, per picture | One in-between picture |
| --- | --- | --- | --- |
| Before | 112 | 6.6 ms | 11.4 ms |
| Bloom from its parameters (`gs/gpu/native/bloom.cpp`) | 126 | 5.4 ms | 10.3 ms |
| And the outline searched only near edges (`ink_edges.comp`, `ink_band.comp`) | 129 | 5.2 ms | 10.2 ms |
| And the glow and smoke (`glow.cpp`) | 127 | 4.9 ms | 10.4 ms |

- **Glow and smoke:** the most expensive of the native passes, 1 ms a picture in a fight and up to 4 ms. Pictures 2,620 to 2,700: 2.16 to 1.65 ms. It took 8 textures at once and so read and wrote all samples up to 14 times a call; now 28, or 8 on a card that takes fewer (`BT2_GLOW_SLOTS=8` tries it). Triangles are prepared on the processor, clear smoke is skipped. At most 500 of 1.1 million pixels differ, 6 by more than 8 of 255. Tried without gain: fewer texture reads, summing the layers.
- **Bloom:** about 1.3 of 255 from the picture before, and nearer to the 1x picture in all 12 compared. `BT2_NATIVE_BLOOM=0`: the game's own sprites. Its trail feeds itself: any rounding other than the GS's shows many times larger.
- **Outline:** the same picture exactly.
- **In-between pictures:** the C names each fighter's part in its packet (`NAME_PART`, `chara_draw.c`), so parts are found by name. A fighter that spins too fast to blend keeps the newer pose and moves to halfway as a whole. `BT2_NAMED_PARTS=0`: without.
- **Fast camera swings:** a turn over 25 degrees was taken for a cut and got no in-between picture: 11 of 50 "cuts" in the first two recorded fights were the fight's camera swinging. The C now sends the shot's number with the camera (`DrawProg_BeginStill`); it changes when the camera jumps. Within a shot, turns up to 90 degrees are blended, the camera as a place, a turn and a lens. `BT2_SWINGS=0`: without.
- **Camera cuts in attacks:** a cut that hardly turned the camera was blended, so the pictures in between showed an angle that is in neither shot (Dragon Fist: two of its eight cuts, 15 and 21 degrees). The C now also counts the shot up where a recording goes to its next shot, where the game puts the fighter that a recorded camera follows elsewhere (`CamAnim_Update`), and at the end of a camera's flight (`FighterView_EndFlight`). With another shot, a camera that went further than 1 or turned more than 3 degrees has jumped (`jumped`, `vif1_blend.cpp`). `tools/check/camera_cuts.py` lets every fighter do its large attacks (`BT2_DEBUG_ATTACK`, `debug_attack.c`) and reports jumps not taken for a cut.
- **Ki blasts and the HUD:** a ki blast that flies at the camera grows too fast for its corners to be matched, and jumped from step to step behind the clear HUD; it is now matched by its shape. A piece of the HUD follows only itself: a health bar was stretched to where another had been (`gs_packet_blend.cpp`).
- **What stays unblended** in the lists is right so: 98% of it is standing scenery, compared with another piece of the same shape.
- **The fighters' light** is a strip of 256 shades, laid on by one value a corner (the second layer of `CharaDraw_DrawParts`): its edges are straight in each triangle, at any resolution. `CharaDraw_PaintShade` mixes palettes; filtering them gives wrong colours. Cloth and skin mostly have four bands (from about 0, 48, 128 and 208 of 256), hair three (0, 200, 232).

**Finding the HD textures (2026-12-26).** To name a texture, each graphics thread follows everything the game uploads; that was 37% of the in-between thread's work. A texture's hash is now kept by what its memory blocks hold (`block_content_` in `gs_texture_names.h`), uploads are no longer copied first, and small textures are unpacked by blocks:

| The user's settings, 5,300 pictures | Before | After |
| --- | --- | --- |
| One in-between picture | 9.1 ms | 8.4 ms |
| Processor time | 88.7 s | 83.0 s |

- The same names as before in six of seven runs. The seventh had 29 of 945,750 uses under another texture; not explained, not seen again. `BT2_TEXTURE_HASH_CHECK=1` hashes each remembered texture again: 128,397 compared, none wrong.
- Corrected with it: a texture hashed for the first time gave a wrong range of used palette entries, so its HD picture could be missed (113 textures in a fight).
- Without HD textures an in-between picture takes about 2 ms less still.
- Tried and left out: not sending the renderer uploads it holds already. Only 12 to 18% of them are, about 1% faster.

**Calls out of the C (2026-12-26).** The C went out through the runtime about 5,000 times a picture, mostly to library functions of a few instructions. With `game/library.c`, 3,700 pictures, runs in turn:

| | Before | After |
| --- | --- | --- |
| Plain graphics, pictures a second | 326 | 345 |
| Plain graphics, processor time | 18.4 s | 16.6 s |
| The user's settings, pictures a second | 167 | 166 |
| The user's settings, the bridge's share of the game thread | 6.8% | 2.3% |

At the user's settings the game's thread waits for the graphics about half of the time, so nothing is gained there but processor time. What still goes out: sine and cosine, sound and file status, the hardware. The other hooks run once a picture or only at the start.

**Shaders compiled before play.** `runtime/gs/gpu/pipeline_list.inc` names every one; one that is missing is compiled when first drawn and can freeze the picture for up to half a second. After any change to a shader: record with `BT2_PIPELINE_RECORD` at each super-sampling and add what is new. Record in a window too: it has two shaders of its own. Compare without the size fields where subgroup control is 0; the renderer ignores them there.

**What each part of a fight costs (2026-12-26, before the above).** The same fight at the user's settings, with one part's drawing commands taken out of the list again (`Battle_Draw`, `CharaDraw_Draw`); the fight itself stays the same. It is the most that another way of drawing could save, since that would have to draw the part too. The whole version ran three times: 112 to 113 pictures a second, 107 to 109 s, 6.6 to 6.7 ms.

| Left out | Pictures a second | Processor time | Graphics card, per picture | One in-between picture |
| --- | --- | --- | --- | --- |
| Nothing | 113 | 108 s | 6.7 ms | 11.2 ms |
| Stage | 142 | 82 s | 5.0 ms | 8.0 ms |
| Fighters and their layers | 127 | 77 s | 6.0 ms | 6.1 ms |
| Shadows | 119 | 97 s | 6.4 ms | 9.7 ms |
| Glow, auras, beams | 119 | 105 s | 6.1 ms | 10.8 ms |
| Full-screen effects (outline, bloom, blur) | 141 | 97 s | 3.4 ms | 9.3 ms |
| On-screen display | 117 | 105 s | 6.3 ms | 10.6 ms |
| All 3D models | 166 | 41 s | 2.8 ms | 2.5 ms |
| Everything | 371 | 22 s | 0.5 ms | 0.4 ms |
| 60 fps off | 130 | 62 s | 4.0 ms | |

**Input lag in fights.** Each picture waits a margin past the usual moment, so that they come evenly (`early_moment_` in `in_between_frames.h`, `BT2_EARLY_MARGIN_US`). The first fight in a window at the user's settings (2026-12-26):

| Margin | From the last controller reading to the picture | More than 2 ms off |
| --- | --- | --- |
| 8 ms | 22.2 ms | 0 |
| 5 ms | 19.0 ms | 0 |
| 3 ms | 17.8 ms | 2 |

**Voices** begin 27 ms after the game asks for them, not 111 to 127 (`EeRuntime::startStreams`; `BT2_STREAMS_AT_ONCE=0` turns it off; not online). CRI's library opened, read and started each file in steps of one field; it now takes them at once. The fight and its other sounds are unchanged.

**The fullscreen window.** Windows either hands a game's pictures straight to the display or mixes them into the desktop first; mixed, up to a quarter of the finished pictures were never shown at 60 on the user's 144 Hz display, which the program's own counters cannot see (PresentMon can). The program's window was mixed in most runs, the same fight in a plain window made for the pictures alone was not. So fullscreen has such a window (`picture_window.h`), for both renderers, and its swapchain says that it is opaque, as mpv's fix for the same problem does. Checked outside the screen: both renderers, windowed, switching during a fight, closing. While in front the window keeps itself above every other one, also above those that are always on top, and it is in front and on top before its first picture (`raise`, `takeFront`): seen on the user's display for both renderers and after switching away and back, 2026-12-30. With a launcher's transparent, always-on-top overlay open (Nexon), Windows still mixed every picture in, although the game lay above it. With the launcher closed, and the PC restarted in between, the same three runs went straight to the display with no picture lost, Wallpaper Engine and HDR on; only the first four pictures of a run and the time spent in another window were mixed. Three hours later, with nothing above the game, it was mixed again. **The mouse pointer** is what Windows' own record of its compositor (Dwm-Core events) names: every picture was refused ("overlapping content", reason 3), and the only thing drawn besides the game was a 128 x 128 picture at the pointer's place. An enlarged, coloured pointer is drawn by Windows and not by the display, so it lies over the game like a window; the test windows that went straight to the display hid it, the game's did not. So the picture window hides the pointer while it is in front (`setPointer`). **Seen on the user's display** (new renderer, 60, 16x, the pointer lying still in the middle of the game, one run each, 2026-12-30): without hiding it every picture was mixed, 20 of 316 never shown, 7% within 1 ms of their time; with it hidden they went straight to the display from 0.04 s on, none lost, 99% within 1 ms, 1.8 ms at most. With the pointer on another screen both renderers go straight either way. The original renderer with the pointer over the game (60, 2026-12-30): straight from 0.03 s on, none of 318 lost, 98% within 1 ms, 1.2 ms at most. **Open:** a launcher's overlay.

**Drawing apart from showing** (`keepApart` in `scene_live.cpp`). A drawing keeps the card from a picture's copy to the window and from its change on the screen until it is done. Pictures handed over in time came 2 to 5 ms late on the user's display, because the next one was drawn right behind them. So a drawing begins once the picture before is ready, and after the moment one is shown where it would run across it. It goes by what the running game measures (drawing, copy, when the steps' drawing begins), not by set times. A step's last picture is also done before the next step's drawing usually begins, but only where that one would not have to wait for it to be shown anyway: at 120 it was drawn across the moment of the one before it. Pictures due while the card was drawing, the same scenes without and with it, outside the screen:

| Scene | Rate, size | Without | With |
| --- | --- | --- | --- |
| Fight 7,23,4 | 60, 16x | 3.9% | 0 |
| Fight 60,3,9 | 60, 32x | 11.0% | 0 |
| Story 0:16 | 60, 16x | 38.7% | 0 |
| Fight 7,23,4 | 90, 16x | 23.6% | 0 |
| Fight 31,2,1 | 90, 32x | 40.7% | 2.4% |
| Story 1:3 | 90, 32x | 32.9% | 0 |
| Fight 44,12,6 | 120, 16x | 30.1% | 0.5 and 1.4% (two runs; 11.4 and 16.7% without the exception) |
| Fight 44,12,6 | 120, 32x | | 4.6% (16.0% without the exception) |
| Fight 7,23,4 | 120, 16x | | 3.0% (7.5%) |

Only the new renderer needs it: the original one's 60 pictures a second were handed over within 0.3 ms of even. On the user's display (straight, after 3 s, 2026-12-30) the longest error of a picture's time was 1.6 ms at 60 (317 pictures) and 1.5 ms at 90 (476) in the new renderer, 2.2 ms at 60 (319) in the original one; it had been 5.7 to 14 ms. **Left,** off the display: a single picture 2 to 4 ms late now and then at 120, among them the first of a scene that brings some 200 new models at once. In the story scenes 0:16 and 1:3 at 60 none was over 0.7 ms late (it had been 2.8 once).

**Evenness.** A picture comes late when a scene suddenly gets heavier: up to 65% more drawing data, 4 to 6 ms more processor work. Two rules keep that from showing twice (`follow` in `usual_moment.h`, `evenAfterLate` in `gpu_window_presenter.cpp`; `BT2_EVEN_AFTER_LATE=0` turns both off):

- the moment rises at once by what a picture was late, 1.5 ms at most;
- the pictures after a late one come at most 1 ms early each.

Three whole fights (4.2 minutes, 15,000 pictures), two runs without the rules and three with them, at the same moment, 19.2 ms after the field's start:

| | More than 2 ms off | Longest gap |
| --- | --- | --- |
| Without the rules | 10, 19 | 20.0, 42.3 ms |
| **With them** | 1, 4, 5 | 18.7, 19.7, 22.8 ms |

A margin of 6 ms gave no fewer (3). BT2-Recomp's margin is 11 ms; it had 1, the longest gap 33.1 ms (a camera cut).

**Scenes and fights have a moment each** (`early_moments_` in `in_between_frames.h`). A fight's list is ready about 2 ms after the field's end, a scene's 15 ms before it. With one moment for both, each fight began 10 ms too early and rose by half a millisecond a picture: 6 to 14 uneven pictures at the start of "Another Super Saiyan 4", now 3.

**9 ms since then,** measured against BT2-Recomp in the same three fights (2026-12-26), computer against computer, 47 s each, every enhancement on in both (`BT2_START_BATTLE` 48,81,0; 24,105,8; 0,76,75):

| | Lost Courage, 9 ms | BT2-Recomp, 11 ms |
| --- | --- | --- |
| Pictures on screen after the first one in between | 8,533 gaps | 8,531 gaps |
| More than 2 ms off, dropped, game frames late | 0, 0, 0 | 0, 0, 0 |
| 99% within, 99.9% within, the longest | 17.11, 17.48, 17.9 ms | 17.16, 17.56, 18.4 ms |
| The step into the first picture in between | 15.9, 28.6, 8.7 ms | 39.9, 25.5, 39.6 ms |
| The picture goes out after the refresh, median of each fight | 22.3 to 23.9 ms | 28.8 to 31.4 ms |

With 7 ms two of four fights had one more than 2 ms off after their start.

**The margin is grown into:** at a fight's start, and after any break without pictures in between, the first has 2 ms and each later one half a millisecond more (`UsualMoment::margin`). With all 9 at once the first waited though it was ready. The step before it, from the loading screen to the stage fading in, is 55 to 115 ms in both programs and stays.

**Scenes the player only watches wait longer:** 14 ms, not 9 (`watching`, `BT2_WATCHING_MARGIN_US`). Now and then one of their pictures takes the processor three times as long with the same data, up to 14 ms late; nobody feels the lag there. On the map, which the player steers (`isMapOpen`), it stays 9. In "Another Super Saiyan 4" no picture of the scene came late in two runs; what is left are the steps from 30 to 60 pictures a second.

**Memory for a fight** (`gpu_memory_reserve.cpp`) takes about 200 ms to set aside. It is made while the game loads and kept for one to two minutes after a fight or scene, so the next one finds it ready. Given back after 5 seconds, it was made again before every fight, and the game stood still for it.

**Tried without gain:** a core of their own for the two threads of the pictures in between (3 and 5 slow pictures on the map without, 14 and 4 with). Most of a picture's time (5 of 9 ms) is its GS thread, whose work is spread thin: no single step to cut.

## Steps

Each step ends with a playable game and a commit.

1. **Trial.** Done.
2. **Vector math.** Done.
3. **All files.**
   *Done when* fights, menus and story pass their comparison.
4. **The rest of the game's code.** Done (2026-12-27): in 28 scenes no word of memory differs with the last 17 functions from C or recompiled. Not seen: the logo and ending films, online battles.
5. **Extras,** one at a time, in the game's C where that is simpler (rule in [AGENTS.md](../AGENTS.md)). Better graphics: [visuals.md](visuals.md), five of six steps built.
6. **Linux** (the user, 2026-12-25). The game runs; see [Linux](#linux) for what was seen and what was not.
   *Done when* it was played on a Linux PC: picture, sound, controller.
7. **A renderer of our own for fights** (the user, 2026-12-27): 4K and 120 pictures a second. [renderer.md](renderer.md); the original renderer stays as the reference. Built; it draws everything, and the original is the fallback, with a log (the user, 2026-12-27).
   *Done when* the user has played with it.

## Linux

Our own code. What each system does differently stands behind one interface, so the game's side is the same:

| Part | Windows | Linux |
| --- | --- | --- |
| Into the C and back | `native/bridge.asm` | `native/bridge_linux.S` |
| The game's threads | fibers | stacks of our own (`ee/retained_ee_stack.cpp`) |
| Main RAM at the PS2's addresses; empty pointers | views of a section; exceptions | `memfd` mapped again; signals (`native/low_memory.cpp`, `native/game_block.cpp`) |
| Window, keys, gamepads, sound, file window | Windows' own | SDL 3, in `linux/desktop.cpp` only |
| Menus' text and shapes | GDI | `linux/truetype.cpp`, `linux/painter.h`; the font is the desktop's, or `BT2_FONT=<file>` |
| The router's port for online battles | Windows' UPnP | `linux/upnp_port.cpp` |
| Pictures without tearing | DXGI | Vulkan's MAILBOX, else its FIFO |

- **Same numbers as MSVC:** no fused operations, wrapping integers, no type-based aliasing; `-frounding-math` where the rounding mode changes (`CMakeLists.txt`).
- **Keys** keep Windows' numbers in the settings file, so the file works on both systems.
- **A crash** writes its call stack to `user/crash-<date>.txt`.
- **Not on Linux:** the sampling profiler (`perf` does it), a processor core kept for the game.
- **Tests:** `ninja -C build bt2-linux-tests`, then `build/Release/bt2-linux-tests`. They need no desktop and no game.
- **Without a graphics card:** `tools/run.py --battle 0,1,0 --no-pictures` runs the game and draws nothing, for comparisons.

**Seen** (Ubuntu 22.04 in a container, GCC 11, without a graphics card; the first and last on 2026-12-27):

- Two fights (600 pictures each) and the story parts 0,6 and 0,0 from marker 14 (4,000 each): the game's memory is equal to the Windows program's at every field, and so are all of the two parts' drawing lists.
- 800 functions compared on their own calls: only `Fighter_ClearBonuses`, `Mem_Init` and `SceneModel_Create` differ, as on Windows.
- Two copies online on one machine: 705 fields, 12 checks alike.
- The settings menu's picture: the same layout as on Windows.
- `bt2-linux-tests`, `bt2-host-tests` and `bt2-save-tests` pass. A crash at the end of every game with sound is gone.
- The v0.1 package (2027-01-01, Mesa's software driver llvmpipe, a virtual screen): it starts by itself, and the logos, the settings menu and a fight are drawn by both renderers. llvmpipe's memory grows by 4.4 MB for each set of textures: Mesa 23's gives each the full 16,384 places, not the few asked for (`allocate_bindless_set`), up to 17 GB. The game's own stays under 1 GB.

**Not seen:** a real graphics card, sound from a speaker, a real controller, Wayland, a real router, the speed.

## How it is checked

- **Single functions:** `tools/run.py --battle 0,1,0 --check <file> --calls 3 --part 0/4` (and 1/4 to 3/4 at the same time). Each call runs twice from the same state, C and recompiled; memory, registers and result are compared. It takes the functions that only compute, down to the last one they call (`build/game/pure.txt`). `--selftest` calls them with made-up arguments first; it suits `sys/`.
- **A whole run:** the same scene with the C and with `BT2_GAME_OFF=all`, both with `BT2_FIXED_CLOCK=1` (the same random numbers); then `tools/check/compare_memory.py`. `tools/check/sweep.py` does that for many scenes.
- **The new renderer over all scenes:** `tools/check/scene_sweep.py screens|towns|fights|story` draws them with both renderers and compares ([renderer.md](renderer.md)).
- **Saves, network, controls and the window's place, without the game:** `bt2-save-tests <empty folder>` and `bt2-host-tests` (build them by name).
- **By eye and ear:** the user, at the end of steps 3 to 5.
- **The decompilation:** both images stay byte-identical after every change to the C.
