# Status

Written 2026-12-24. Rewrite this file when the state changes.

## Done

- The project stands on BT2-Recomp, moved to `port/` with its history. Its 434 Python tests pass there; its native build has not been run from the new place.
- `extract.py` checks the executables and writes the flat image that the split works on.
- Code map ([text_map.md](text_map.md)) and names for 268 functions: 254 library functions from their own error messages, 14 from the startup code.
- Both images split and rebuild byte-identical from assembly (`configure.py`, `ninja`).

- The compiler and its flags are settled: ee-gcc 2.96 with `-O2 -fno-strict-aliasing -G8` reproduces the first modules.
- Linked as C: `src/main.c` (start-up), `src/sys/file.c` (file layer), `src/sys/adx.c` (streamed sound), `src/battle/battle_main.c` (battle set-up, main loop, shutdown), `src/battle/battle_task.c` (changing fighters and stage during a battle), `src/battle/battle_state.c` (phases of a battle, clock, result) and `src/battle/battle_menu.c` (pause and end menus with their tables; two drawing functions still in assembly), `src/battle/menu_text.c` (texts that fill a whole menu: skill list, scroll bar, names), `src/battle/hud_radar.c` (the radar of each side; one function still in assembly), `src/battle/hud_center.c` (the large messages in the middle, warning signs; one function still in assembly), `src/battle/effect_hit.c` (hit tests between fighters, blasts and the stage), `src/battle/stg_col.c` (the stage against fighters and blasts; one function still in assembly), `src/battle/stg_trace.c` (sight lines and shadows on the stage), `src/battle/com.c` (the opponent controlled by the console: set-up, one frame), `src/battle/com_seq.c` (the player of its button sequences), `src/battle/com_think.c` (the rules it decides by, with their 163 tests), `src/battle/com_pad.c` (its controller), `src/battle/com_path.c` (its search for a way through the stage), `src/battle/com_move.c` (how it follows that way; one function still in assembly), `src/battle/com_state.c` (what it knows of the fight: the other fighter, blasts, surroundings), `src/battle/battle_scene.c` (the scene that holds the effects), `src/battle/effect_cam.c` (camera cut of an attack), `src/battle/effect_list.c` (the effects that can hit something, and what a hit does to them), `src/sys/rand.c`, `src/sys/vu0.c`, `src/sys/mathf.c` (random numbers, vectors, matrices, fast sine; about 100 of these functions are hand-written vector-unit code inside a C function, as in the original), `src/sys/math3d.c` (light calculated into palettes, matrices from directions, curves), `src/gfx/poly.c`, `src/gfx/poly_prim.c` (polygons cut off at the edges of the view, single triangles as packets), `src/battle/effect_aim.c` (directions from an effect to its target), `src/gfx/screen_tex.c` (the small copy of the picture, laid over the view), `src/gfx/bubble.c` (air bubbles under water), `src/gfx/cloud.c` (a drifting layer around the camera, guess: clouds), `src/gfx/geyser.c` (columns that shoot up from the ground), `src/battle/eft_root.c` (which effects a stage has), `src/battle/stg_break.c` (the cut scene in which a stage breaks), `src/gfx/surface.c` (surfaces of a stage that move or are lit), `src/gfx/spray.c` (drops that fly up and fall), `src/gfx/water.c` (splashes, wakes and trails on the water of a stage), `src/gfx/storm.c` (lightning and rain; one function still in assembly), `src/gfx/smoke.c` (smoke that rises from places of a stage), `src/gfx/edge_wall.c` (the edge of a stage, lit up near a fighter; one function still in assembly), `src/battle/battle_phase.c` (what each phase of a battle does), `src/battle/battle_hud.c` (frame of the on-screen display), `src/battle/hud_env.c` (its drawing settings), `src/battle/hud_gauge.c` (clock, health and energy bars; one function still in assembly), `src/battle/hud_parts.c` (its other parts for each side; four functions still in assembly), `src/battle/hud_combo.c` (hit and damage counters, messages of an attack) and `src/gfx/sprite.c` (flat pictures on the screen; three functions still in assembly). `python scripts/progress.py` gives the figures.

## Open

- `main` differs in one instruction; the reason is known ([open_questions.md](open_questions.md)); the build uses its original assembly.

## Decided by the user

- The project lives in `D:\Cs\Cpp\bt2-decomp` (2026-12-24).
- From Tenkaichi3Decomp only names and notes, no C code (2026-12-24).
- Work goes on along the roadmap until the user says stop; commits are the checkpoints; pushing only on request (2026-12-24).
