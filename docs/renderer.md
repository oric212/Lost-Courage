# A renderer of our own

Decided by the user, 2026-12-27. Aim: fights at a 4K screen's real resolution, and as many pictures a second as the screen shows (120, 144), while the game keeps its 30 steps a second.

## Rules

- **The original renderer stays, whole** (the user, 2026-12-27). paraLLEl-GS and its passes draw the films and everything the new one does not cover, and are the reference every picture is compared with. The new renderer stands beside it, in `runtime/scene/`, and draws for every player (`BT2_SCENE`; `BT2_SCENE_LINES`: the most lines it draws); `original_renderer = 1` in the settings file leaves the original alone.
- **The original is the fallback, and each time is logged** (the user, 2026-12-27): `user/renderer-fallbacks.log` ([fallback_log.h](../runtime/host/fallback_log.h)) gets the date, where, the flip, how many pictures and what could not be drawn, or what stopped the new renderer; then the original goes on alone, with its 60, until a renderer setting changes. Films and black screens are the original's always and not logged. `BT2_SCENE_FALLBACK_TEST` forces both kinds.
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
- **Online battles,** each player with a renderer and a rate of their own. Their steps are taken where the game shows them, as the scenes' are, not by the run-ahead, which reads the controllers at another moment; so a press shows later than offline (not measured). The other player's view is left out by its scissor's first line, as the original does. The settings stay closed during a battle (the user, 2026-12-27).
- **Menus,** at the game's own 60 a second, nothing in between (the user, 2026-12-27). A step that draws nothing (a film, a black screen) is shown by the original, which rests at one sample meanwhile.
- **HD textures and text, blast lighting, soft shadows, vivid colours, finer smoke** as the original has them.
- **Smoke is shaded once for each 2 x 2 pixels** where the card can (`BT2_SCENE_COARSE=0`: every pixel), its edges and depth by pixel. A scene with thick smoke went from 6.5 to 5.0 ms at 4K, the pictures alike.
- **A pixel that fails the alpha test may still draw its colour, without depth** (leaves of a breaking tree): such models are drawn twice, the passing pixels first.
- **The console stops a light at 1 only after it was multiplied,** the card before: what goes above 1 is added in a second draw (Cell's armour).
- **Smooth edges** by a pass of its own (`shaders/smooth.frag`) after the last model, before effects and display. "Edge smoothing: High" (`BT2_FINE_EDGES`, off until chosen) adds, at the chosen resolution and never above it:
  - lines inside a surface, such as the borders of the fighters' shading;
  - leaves, crowds and other cut-outs by how much of a pixel they cover (`cutOut` in `scene.frag`, eight places a pixel). Whole pixels are drawn in their turn; those covered in part after the stage, without depth, before the blur of the distance, or what is drawn later behind them is missing in them.
  - Against pictures of twice the size each way: differences over 16 of 255 fell from 0.92 to 0.69 % (arena) and 0.30 to 0.24 % (plains); two scenes without leaves stayed as they were. Cost at 3840 x 2160: at most 0.2 ms of the card; pace at 60, 90 and 120 as without.
- **The game blurs what is far away.** The original loses that blur at 4x and more; here it shows, as on the console. "Background blur" weakens it (Light) or leaves it out (Off).
- **Pictures a second:** 60, 90 (at first; the user, 2026-12-27), 120 or the screen's own. When the card has no time for them the pictures get smaller first (90, 80, 70 % each way) and larger again after two roomy seconds (ten if they had just grown); only then are some left out, evenly. It has none when it still draws a step's pictures as the next begins, two steps in a row, though its drawing had not waited by choice for as long as a picture takes, and more than the last one was left or that one was due, or when they take over 80 % of the step. (Without that condition the pacing itself counted as too much work: at 3840 x 2160 two test fights were drawn smaller in 60 to 360 of 949 steps at 90 and in about 860 to 900 at 120, with the card half idle.)

## Measured (one fast card, 3840 x 2160, in a window, 2026-12-27)

| At 120 pictures a second | Within 1 ms of their time | Graphics card a picture |
| --- | --- | --- |
| Fight, plain | 98.8% | 5.1 ms |
| Fight, HD textures and all looks | 98.5 to 99.5% (at 90: 99.0 to 99.4%) | 5.2 ms |
| The same drawn at 6000 x 3376, too much for the card | 96.3% | |
| Story scenes | 97 to 100% in most seconds | 5.3 ms |
| Story fight with thick smoke (episode 0, part 16) | 96.7% with its opening scenes; in the fight 98 to 100% in nearly every second, a third of it at 90 or 80 % of the size | 5.3 ms, up to 6.9 |
| Online fight at 90, both games on this PC, drawn smaller | 97.3% | |
| The same story fight at 90 | 93.6% with its opening scenes, which have fewer pictures; the fight even, never smaller | 6.0 ms |

| From a step's field to its own picture, HD textures and all looks | Median (slowest tenth from) | Before the changes below |
| --- | --- | --- |
| Original, 60 at 16x | 39 ms (40) | |
| New, 60 | 38 ms (39) | 42 ms (51) |
| New, 90 | 42 ms (44) | 48 ms (68) |
| New, 120 | 45 ms (46) | 53 ms (66) |

The original at 30 needs about 15 ms (measured earlier). Since then (2026-12-27, evening) a step is read in 3.0 ms, not 6.5: its models are paired with the last step's beside the reading, on the thread `scene-pair` ("reading" in the summary includes the wait for it). At 90 with HD textures and all looks a step's first picture is shown 13.1 ms after its field, not 16.2 (one run each).

**Dropped pictures** (2026-12-28; HD textures and all looks, a silent window outside the screens, two runs each; late: more than 1 ms). A drop is a picture never shown, or one with a gap of over 1.5 periods before it:

| Fight | 60 at 3186 x 1792 | 60 at 3840 x 2160 | 90 at 3840 x 2160 | At 90 before |
| --- | --- | --- | --- | --- |
| 0,1,0 | 0, 0 | 0, 2 | 0, 0 | 5, 8 |
| Team fight 23,106,7 with a giant | 1, 1 | 0, 0 | 0, 0 | 44, 28 |
| Story 0:16, thick smoke | 0, 0 | | 1, 1 | 2, 2 |
| 1,12,1 | | | 0, 2 | 0, 0 |
| 2,127,2; 22,107,6; 20,109,4 | | | 0, 0; 0, 1; 0, 0 | |

In all 9 of 51,810, and 238 late. The two of the story fight come at the same scene change, where 587 models and 53 textures are new. The card takes 4.9 ms a picture in 0,1,0 at 90 (5.9 before), in its heaviest moment 6.8 (9.9). The first start after the shaders changed compiles them for about 9 s beside the game and may drop a picture. **Open:** in fullscreen at 60 the pictures reached the screen 0.9 or 4.4 ms after they were handed over, by turns, for ten seconds of a light scene; perhaps the card saves power between them (not proven).

**Full size at 3840 x 2160** (2026-12-30, off-screen, fights 44,12,6 and 7,23,4): none of 949 steps smaller at 90 and 120, no picture dropped; on the user's display at 120 still 372 of 4,208 after four reductions, as a last picture that was in time counted; since that is left out, none in 1,498 steps off-screen (44,12,6 and the dusty 0,1,0), and at 7680 x 4320 they still get smaller. The blur's small pictures are read with 16 filtered readings a pixel, not 64 single ones (`soft` in `scene.frag`): 0.3 to 1 ms less of 4.2 to 6.6 a picture. **Open:** at 120 the card is still drawing as another picture is due in 0.3 to 18 % of them, as there is little room at the full size; off-screen they were in time all the same, on the user's display not seen.

**On the player's own display** (`host/pace_log.h`, always on): the run's messages name each place where a picture stood over 1.5 times its time, by cause (planned so, the card not done, handed over late, late on the display itself), and how long pictures took from handed over to shown. Off-screen the display's part says nothing: Windows mixes such a window into the desktop at 144 a second. A display time from before the picture was handed over is the refresh before it, and not counted. On the user's display (2 minutes at 120 in 4K) two pictures of the fight stood too long, 26 ms at its start (the game's first step comes 22 ms late) and 19 ms at a camera change with 210 new models; 2.4 % reached the screen 2 to 4.5 ms after they were handed over.

Before that, at 120 with HD textures and all looks, the first 2,100 flips of the computer's fight 0,1,0 with thick dust (about 8,100 pictures): at 3840 x 2159 881 were drawn smaller, 6 or 7 left out, 9 or 11 handed over late (two runs); at 16x, 3186 x 1792, none smaller, 1 left out, 8 late. The puffs drawn once more for the look ([visuals.md](visuals.md)) change none of it, nor did making the pictures smaller sooner (tried, taken out).

Another frame rate or resolution chosen in a fight costs 3 to 4 ms while the new renderer stays; the original rests on meanwhile (it took 0.3 s when it did not).

More pictures a step mean that its own, the last of them, comes later: 25 ms after the first at 120. That is the price of pictures in between.

**How a step's pictures are timed** (`scene_live.cpp`): the first is begun as soon as the list is read, about 4 ms after the field, and shown at one usual moment that covers reading and drawing; two waits, one for each, cost about 5 ms more. The usual moment has 3.5 ms spare: a card with little to do slows down, and takes 7 to 9 ms for some pictures in place of 4. The others are drawn right behind it, before the original renderer starts on the next step, and wait in the presenter for their time. A drawing waits (3 ms at most) until the presenter has sent the picture before to the window, or that copy waits behind it; not where that copy cannot come yet. The images of the next smaller size are made before they are needed. A fight's first half second does not count for the usual moment. The memory of the lists and what is known of the last one are used again.

## Rules learnt

- **Code for a few draws goes into pipelines of its own** (a specialization constant). The smoke's, unused in the common shader, cost every picture 0.65 ms.
- **A draw whose blending is known goes without the shader's second colour,** and none writes only some of the channels: half the time for a full-screen draw, and no new pass.
- **The mean of 4 x 4 pixels is `precise`:** without it the heaviest step takes 6.0 ms, not 6.5, but one value in 200 differs.
- **What reads the picture it draws into needs a copy of it,** at 4K 0.03 ms each. The story's stages needed 300, for colours that wrap: only where alpha exceeds 1, which theirs never does.
- **A new pipeline** is listed in `scene_ways.inc` (`BT2_SCENE_WAYS=1` prints what is missing), or it is made while drawing.
- **Upright rectangles begin at whole game pixels,** lines lie half a pixel to each side, and an alpha above 1 needs the picture's own pixels: each was wrong and seen in the menus.
- **The game's last line is never seen:** the original shows the one before it twice.
- **A picture squeezed to an eighth of its height or less** is read as the game reads it, one of its rows for each of the game's lines (`Renderer::squeezed`): the mean of the rows lost the memory card window's white lines while it unrolls. Not from a sixth on: with the HD pack the bottom line was then lost instead.
- **The outline has as much darkness as the original's** at every size (0.94 to 1.08 times; it had 1.2 to 1.4), but is finer and deeper: a line at 4K is. Its places are read between pixels, or its width jumps with the picture's size.
- **The fight display's bars are cut to length by a mark** drawn with their own texture. The HD pack's soft borders and faint stray texels set it too and bit steps out of the bars' ends: from the pack, alpha below 32 sets none (`scene.frag`).
- **Colours go to the pixels times w,** and `scene.frag` takes it out again: even across the screen, as the chip mixes them. With `noperspective` Mesa's software driver (23.2, llvmpipe) lost ordinary triangles that it cuts at the screen's edge. On a real card the pictures and the time stayed the same.
- **A cut piece can carry the mark that it is not drawn.** The shadow's program sends the pieces of its strips' connecting triangles so; drawn, they stood as dark walls where a shadow's ground reaches behind the camera. The check now looks at the mark.
- **No `wait_idle` in a running game:** 0.1 s and more, and the next picture is slow too. It was the still at a fight's beginning.
- **What the drawing thread reads is never a static that is destroyed:** at the program's end it may still be at a picture (a crash when the game closed).
- **What is kept is dropped only when a complete step comes** (`Step::fresh`), never in the middle of steps that rely on it.
- **Effects may be drawn before their textures are sent:** those draws are left out for that step.
- **A model that fails its alpha test everywhere writes no depth,** or a fading building hides who stands behind it.
- **Hair needs the corners' mean as the game has it:** a normal made one long again for each pixel darkens whole spikes.
- **Pace is measured with nothing else running:** another run beside it made 120 look like 70.
- **Measure the pace before committing** anything in `runtime/scene/shaders/`.

## Checks

- `bt2-scene-check <folder> <flip> <count> [WxH]`: a recorded list's vertices against the vector unit's, and its picture. `BT2_SCENE_REPEAT=<n>` times it.
- `BT2_SCENE_SNAPSHOT` and `BT2_GPU_GS_SNAPSHOT`, the same flips: both renderers' pictures of one run (`BT2_SCENE_REST=0`).
- `tools/check/scene_sweep.py screens|towns|fights|story [--looks]`: both renderers over all scenes, every 150th picture compared, what cannot be drawn listed. After a build with `--fresh`.
- `BT2_SCENE_SIZE=<w>x<h>;<flip>:<w>x<h>...`: a window that changes; `BT2_SCENE_KEEP=<blocks>,<MB>,<palettes>`: small limits; `BT2_SCENE_FAIL=<n>`: the nth picture or buffer has no room; `BT2_SCENE_NO_DUAL`: a card without two-colour blending. In the last two the original takes over.
- `BT2_SCENE_LOG=<file>`: a line for each picture shown, with its times on the processor and the card, for finding what made one late.
- `BT2_SAMPLES_LOG=1`: what a change of the original's samples costs.
- `BT2_SETTINGS_TEST` changes the setting while the game runs.

## Steps

| Step | State |
| --- | --- |
| 1. Read the list; the programs' vertices | done: all nine programs that draw, within 0.005 pixel after the vector unit's own rounding |
| 2. Stage and fighters at 4K, any number of pictures a step | done: about 1 ms of processor and 5 to 7 ms of graphics card a picture |
| 3. Shadows, outline, blur, bloom | done |
| 4. Shown in the running game, evenly | done in a window. Not measured: full screen |
| 5. Every stage, fighter and effect | the sweep of 365 scenes (menus, towns, 65 fights, 200 story parts) ran without a crash; in four an effect is left out for one step, its texture not there yet. Not every fighter and effect was looked at |
| 6. Split screen, scenes, HD textures, looks, smooth edges | done |
| 7. A setting in the menu | built; the usual renderer since 2026-12-27. *Done when* the user has played with it |

## Open

- **Into a fight nothing visible stands any more** (2026-12-30; silent window outside the screens, 3840 x 2160, 60 and 90). The gap before a fight's or scene's first picture is 36 to 42 ms (about 70 on 2026-12-27), as its list is ready only 28 to 35 ms after its field. It falls into the loading screen, which stands still for its last 0.57 s anyway: seen in the pictures shown of fight 0,1,0 and story 0:16; in story 0:6 by the times alone. From a fight's opening to the fight (0,1,0) no gap is over 35 ms. **Left:** the loading screen's first two or three pictures as it fades in stand 35 to 54 ms, the others 33.
- **To be tried in a window:** a fight that falls back to the original.
- **The menu over a fight and minimising work** (2026-12-30; fight 0,1,0, silent, outside the screens, what the window shows taken from outside): in a window and in fullscreen, in fullscreen with the original renderer too; minimised with the menu open and in the fight; the frame rate changed from 60 to 90 in the menu (new renderer). The menu shows no picture of the game, so no old one either. The fight goes on while the window is minimised, and stays so (the user, 2026-12-30). Not seen: Alt+Tab and the taskbar on the display.
- **Blast lighting** was compared with the original in one blast only.
- **Not looked at:** full screen; online between two PCs. Buying, saving, loading, a tournament from its tables to a lost match or to the champion's prize and bonus item, the password screens and a cleared course of Ultimate Battle Z look as the original's. Selling, the Cell Games, the Big Tournament and the windows about a missing, full, damaged or overwritten memory card were seen in the new renderer alone and look right.
