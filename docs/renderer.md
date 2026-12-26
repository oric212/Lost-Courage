# A renderer of our own for fights

Decided by the user, 2026-12-27. Aim: fights at a 4K screen's real resolution, and as many pictures a second as the screen shows (120, 144), while the game keeps its 30 steps a second.

## Rules

- **The original renderer stays, whole** (the user, 2026-12-27). paraLLEl-GS and its passes draw menus, movies and everything the new one does not cover, and are the reference every picture is compared with. The new renderer stands beside it, in `runtime/scene/`, behind `BT2_SCENE`; without that switch nothing changes.
- **The fight itself never changes:** the game's memory is the same with and without.
- **All or nothing:** a picture comes from one renderer only. A fight picture with something the new one does not know is counted and named, not half drawn.
- **Runs for testing are silent** and, where possible, without a window (the user, 2026-12-27).

## Why

| Per game step (33.3 ms) | Graphics card | Processor, pictures in between |
| --- | --- | --- |
| 60 fps, 16x (measured) | 10.2 ms | 8.4 ms for one |
| 120 fps, 16x (estimated) | 20 ms | 25 ms for three |
| 60 fps, 32x (measured) | 22.8 ms, 432 long gaps | |

- **Processor:** each picture in between runs the vector unit and the emulated graphics chip's input again.
- **Graphics card:** the emulated chip shades every full-screen layer for every sample.
- **120 fps was tried in BT2-Recomp and removed** (2026-12-14): what the blend did not move stood still for three pictures.

## How it works

1. **The game's drawing list is the recording.** Each fight step sends one list: which program of the vector unit, which model, each part's matrices, and small packets for all else. In the frame looked at (1,017,338 words) nearly all is model data and texture uploads; the rest is about 1,000 small packets. It is read once a step, not once a picture.
2. **Models stay on the graphics card,** found again by their content. Shaders do what the vector unit's programs do.
3. **Pictures at any moment between two steps** blend only the matrices, the camera and the packets' corners, then draw.
4. **Named in the C** (`#ifdef BT2_PC`): whose part, whose effect, where a full-screen effect starts and ends. The renderer never guesses what the C can say.
5. **Everything else is drawn as the game sends it,** with the card's rasterizer at the picture's real resolution: blur, bloom, shadows, display. Only what the higher resolution breaks is replaced: the outline is found from the parts' numbers in one pass.
6. **One renderer** draws all pictures in the order they are due.

## Steps

| Step | Done when | State |
| --- | --- | --- |
| 1. Read the list; the programs' vertices | every program's vertices within 1/16 pixel of the vector unit's | done for the programs of the recorded fight (within 0.001 pixel after the unit's own rounding, and the same triangles left out); Over, StillMtx, Stage, Moving not yet compared |
| 2. Stage and fighters drawn, 4K, any number of pictures a step | at most 2 ms of processor and 4 ms of graphics card a picture | done at 0.6 ms of processor; 4.7 ms of graphics card at 3840 x 2160, over the limit set but inside the 8.3 ms of 120 |
| 3. Shadows, outline, blur, bloom | pictures beside the original's look the same | done for the recorded fight |
| 4. Shown in the running game | over 99% of the pictures within 1 ms of their time, at 4K | done in a window: 99.4% at 120, 99.2% at 144. Open: full screen, the first pictures of a fight (up to 140 ms late) |
| 5. Every stage, fighter and effect | no step the renderer cannot draw; nothing jumps or stands still | under way |
| 6. Split screen, scenes, HD textures, looks, smooth edges | whole fights without the original renderer | open |
| 7. A setting in the menu | the user has played with it | open |
