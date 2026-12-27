# A renderer of our own

Decided by the user, 2026-12-27. Aim: fights at a 4K screen's real resolution, and as many pictures a second as the screen shows (120, 144), while the game keeps its 30 steps a second.

## Rules

- **The original renderer stays, whole** (the user, 2026-12-27). paraLLEl-GS and its passes draw the films, online battles and everything the new one does not cover, and are the reference every picture is compared with. The new renderer stands beside it, in `runtime/scene/`, behind the setting "Native resolution" (`BT2_SCENE`), off at first; without it nothing changes.
- **The fight itself never changes:** the game's memory is the same as with the original at 60 fps (3,377 fields of a fight compared, 2026-12-27).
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

## What it draws

- **Fights** of every stage, split screen, and the story's map and scenes.
- **Menus,** at the game's own 60 a second, nothing in between (the user, 2026-12-27). A step that draws nothing (a film, a black screen) is shown by the original, which rests at one sample meanwhile.
- **HD textures and text, blast lighting, soft shadows, vivid colours, finer smoke** as the original has them.
- **Smoke is shaded once for each 2 x 2 pixels** where the card can (`BT2_SCENE_COARSE=0`: every pixel), its edges and depth by pixel. A scene with thick smoke went from 6.5 to 5.0 ms at 4K, the pictures alike.
- **Smooth edges** by a pass of its own (`shaders/smooth.frag`) after the last model, before effects and display.
- **The game blurs what is far away.** The original loses that blur at 4x and more; here it shows, as on the console. "Background blur: Light" weakens it.
- **Pictures a second:** 60, 90 (at first; the user, 2026-12-27), 120 or the screen's own. When the card has no time for them the pictures get smaller first (90, 80, 70 % each way) and larger again after ten roomy seconds; only then are some left out, evenly.

## Measured (RX 9070 XT, 3840 x 2160, in a window, 2026-12-27)

| At 120 pictures a second | Within 1 ms of their time | Graphics card a picture |
| --- | --- | --- |
| Fight, plain | 98.8% | 5.1 ms |
| Fight, HD textures and all looks | 99.2% (at 90: 99.6%) | 5.2 ms |
| The same drawn at 6000 x 3376, too much for the card | 96.3% | |
| Story scenes | 97 to 100% in most seconds | 5.3 ms |
| Story fight with thick smoke (episode 0, part 16) | 96.7% with its opening scenes; in the fight 98 to 100% in nearly every second, a third of it at 90 or 80 % of the size | 5.3 ms, up to 6.9 |

| From a step's field to its own picture | Median |
| --- | --- |
| Original, 30 | 15 ms |
| Original, 60 | 36 ms |
| New, 60 | 42 ms |
| New, 120 | 49 ms |
| New, 144 | 55 ms |

More pictures a step mean that its own, the last of them, comes later: 25 ms after the first at 120. That is the price of pictures in between.

## Rules learnt

- **Code for a few draws goes into pipelines of its own** (a specialization constant). The smoke's, unused in the common shader, cost every picture 0.65 ms.
- **What reads the picture it draws into needs a copy of it,** at 4K 0.03 ms each. The story's stages needed 300, for colours that wrap: only where alpha exceeds 1, which theirs never does.
- **A new pipeline** is listed in `scene_ways.inc` (`BT2_SCENE_WAYS=1` prints what is missing), or it is made while drawing.
- **Upright rectangles begin at whole game pixels,** lines lie half a pixel to each side, and an alpha above 1 needs the picture's own pixels: each was wrong and seen in the menus.
- **The game's last line is never seen:** the original shows the one before it twice.
- **A cut piece can carry the mark that it is not drawn.** The shadow's program sends the pieces of its strips' connecting triangles so; drawn, they stood as dark walls where a shadow's ground reaches behind the camera. The check now looks at the mark.
- **Pace is measured with nothing else running:** another run beside it made 120 look like 70.
- **Measure the pace before committing** anything in `runtime/scene/shaders/`.

## Checks

- `bt2-scene-check <folder> <flip> <count> [WxH]`: a recorded list's vertices against the vector unit's, and its picture. `BT2_SCENE_REPEAT=<n>` times it.
- `BT2_SCENE_SNAPSHOT` and `BT2_GPU_GS_SNAPSHOT`, the same flips: both renderers' pictures of one run (`BT2_SCENE_REST=0`).
- `BT2_SETTINGS_TEST` changes the setting while the game runs.

## Steps

| Step | State |
| --- | --- |
| 1. Read the list; the programs' vertices | done: all nine programs that draw, within 0.005 pixel after the vector unit's own rounding |
| 2. Stage and fighters at 4K, any number of pictures a step | done: about 1 ms of processor and 5 to 7 ms of graphics card a picture |
| 3. Shadows, outline, blur, bloom | done |
| 4. Shown in the running game, evenly | done in a window. Not measured: full screen |
| 5. Every stage, fighter and effect | nothing undrawable in 8 long fights and 16 story parts; not every fighter and effect was seen |
| 6. Split screen, scenes, HD textures, looks, smooth edges | done |
| 7. A setting in the menu | built, off at first. *Done when* the user has played with it |

## Open

- **A fight begins** with one longer still, about 0.2 s, before its first picture: the original is set to rest there.
- **Blast lighting** was compared with the original in one blast only.
- **The opening film** is shown 30 times a second, with the original alone 60, and begins with a pause of 0.14 s in place of 0.04.
- **The encyclopedia's models** have darker outlines than the original's at 4K.
- **Not looked at:** full screen, buying in the shop, saving and loading, a tournament's tables, the menu screens that did not start by themselves (12, 26, 34, 64).
