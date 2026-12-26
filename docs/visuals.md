# Better graphics: what BT3's PC version teaches

Asked for by the user, 2026-12-26: graphics, textures, effects, text and menus. **Steps 1 and 6 are built** (2026-12-26); the others are proposed.
Studied: [Tenkaichi3Decomp](https://github.com/z3xox/Tenkaichi3Decomp) 0.1.39.6, its newest release, by reading its code and notes. Compared side by side on 2026-12-26: Super Saiyan Goku on the Rocky Area in both, BT3 as the user has it (8x, texture pack, Modern look off), ours at 16x with the pack, widescreen and the edge filter. Different moments of different fights, one stage.

- **Edges are the clearest difference of the port itself.** Ours show small stair steps on hair and clothes at a 4K screen's size, also with the edge filter; BT3's are smooth. On a 3,840 x 2,160 screen BT3 draws 1.07 x 1.66 samples a screen pixel, ours 0.53 x 0.83 (step 6).
- **The effects are the game's own:** BT3's fight had bigger auras, lightning and light trails.
- **The stage's colours are close.** Modern look does not explain the difference: it is off there.

## How BT3 does it

It does not upscale a finished picture, and no AI is involved. It draws the game's own models at a higher resolution and rebuilds the PS2's effects as shaders. Its "Modern look" mod then adds light and colour that the PS2 never had.

| Part | BT3's PC version | Here |
| --- | --- | --- |
| Resolution | 1x to 8x each way (2x unless changed), no edge smoothing | 4x each way at 16x super-sampling, 8x across at 32x, with edge smoothing |
| Outline, glow, blur | own shaders | own passes: bloom, outline, glow, blur layers |
| HD textures | PCSX2 packs; in 3D the smaller copies are used in the distance | PCSX2 packs, also fitted to the fighters' light; the smaller copies are **not** used |
| Textures without an HD version | filtered 2D art, not enlarged | five story portraits enlarged in the last session; the rest as on the PS2 |
| Colours, contact shadows, light from energy | **yes** (Modern look) | three settings, off (step 1) |
| Fighters: anime shading, light along the edges | **yes** (Modern look) | **no** |
| Text and menus | can be drawn again from a font | the pack's art; without a pack as on the PS2 |

**The weak spot in resolution is the width.** The game's picture is 512 pixels wide, so 16x gives 2,048 real columns for the 3,840 of a 4K screen in widescreen. The 1,792 lines nearly fill its 2,160.

## Plan

Each step is a setting, off until the user has chosen it from pictures of the same moment with and without. The fight itself never changes.

| Step | What you see | Work | Risk |
| --- | --- | --- | --- |
| 1. Light, shadows, colours | richer colours, soft contact shadows, ki lighting up the ground | **built** | |
| 2. Fighters | clean two-tone shading, a thin light along the edges | medium | medium |
| 3. Effects' textures | smoother beams, ki blasts, explosions | medium | medium |
| 4. HD textures in the distance | calmer ground and walls | small to medium | low |
| 5. Text and menus | sharp without a pack too | medium | low |
| 6. Full 4K width | finer edges everywhere | **built**, too slow for the user's settings | |

### 1. Light, shadows and colours (built)

Three settings: "Energy light", "Contact shadows", "Richer colours" (`BT2_ENERGY_LIGHT`, `BT2_CONTACT_SHADOWS`, `BT2_RICH_COLOURS`). They need 4x, 16x or 32x. Off until the user turns them on; the strength is the user's choice ("stronger but not too much").

- **In the C:** `decomp/src/gfx/look.c` sends the place and size of each beam and ki blast, once the fight's picture is finished and before the display is drawn over it.
- **In the renderer:** `gs/gpu/native/look.cpp` and `look.comp`, one pass from the picture and its depth. It uses no earlier picture, so the pictures in between match.
- **Contact shadows fall on the ground and the stage only.** On fighters they made black, blocky spots in every fold (seen by the user). A fighter is known by his material's number: the top byte of the depth's words, laid out as a picture of colours, not as depth.
- **Cost:** 0.1 to 0.2 ms of the graphics card a game step at 16x.

### 2. Fighters

- **Shading:** the game lays a strip of 256 shades over each fighter. BT3 redraws that strip with a short, soft step and cooler shadows. Here `CharaDraw_PaintShade` mixes it, together with fog, flashes and Kaio-ken; the step must come after those.
- **Light along the edges:** the same triangles once more, bright where they turn away from the camera. It needs the normals in the vector unit's program. Try it on one fighter first, because it adds drawing work to every fighter.

*Kept when* transformations, Kaio-ken, flashes and fog still look right.

### 3. Effects' textures

The pack has none for ki blasts, glows, explosions and lightning. BT2-Recomp has a [plan for this](../../BT2-Recomp/docs/plans/graphics/TEXTURE_UPSCALING_PLAN.md) that was never built; most parts it needs exist by now.

1. List what fights draw without an HD version.
2. Enlarge those four times in two ways: `picture_sharpener` (for lines) and a smooth filter (for glows). The user chooses from pictures.
3. Do it while loading, on the loader's thread, as for the portraits. The pack's files always come first.

This gives smooth shapes, not new detail. For new detail, the textures can be enlarged once with an AI tool and used as a pack; that tool would be a download to ask for first.

### 4. HD textures in the distance

The pack's files hold smaller copies for the distance, but only the full size is ever read, so far ground can shimmer. Choose the copy by distance and blend between two, for 3D only. In menus it would mix neighbouring pictures.

### 5. Text and menus

- **With the pack** the menus are nearly complete (97.6% of what they draw, measured in BT2-Recomp), so little changes there.
- **Without it:** enlarge the menus' art and the letters as in step 3.
- **A font of the player's choice,** as in BT3: `text.c` knows every letter's place, so letters can be drawn from a font at full resolution. Labels that are pictures need a list made from the disc. Only if the user wants another typeface.

### 6. Full 4K width (built)

32x super-sampling: 8 x 4 samples a pixel, 4,096 columns. The renderer's changes are `cmake/parallel-gs.patch`, made by `tools/build/renderer_patch.py`; the places of the samples for our own passes are in `sample_grid.glsl`.

**Too heavy for the user's settings.** Radeon RX 9070 XT, 60 fps, HD textures and everything on, the same fight of the computer against itself (Super Saiyan Goku and Chiaotzu):

| | 16x | 32x |
| --- | --- | --- |
| Graphics card, per game step (33.3 ms) | 10.2 ms | 22.8 ms |
| 3,000 game steps as fast as they go | 41 s | 82 s |
| In a window: gaps longer than 1.5 pictures, of about 5,800 | 0 | 432 |
| The longest gap | 24.5 ms | 102.7 ms |

So 16x is the highest in the menu (the user, 2026-12-26). 32x only by hand: `super_sampling = 32` in the settings file or `BT2_SUPER_SAMPLING=32`.

## Found on the way

- **Blocky steps around fighters** in front of bright effects: the depth of flat triangles was taken once a game pixel. Now for every sample.
- **Fighters lost their HD textures in some lights,** and a glow stood around Chiaotzu's head: a lit variant now carries the game's own material number (`texture_colours.*`).
- **The pressure ring** at the end of a transformation drew blocks over fighters. It is smooth and soft now (`warp_ring.c`). A sharp version showed a clear second face, which the user turned down; the original shows only a haze.
- **Against the original** (PS2 resolution, its own effects; the three settings of step 1 off): three moments of a fight and three of the ring show the same light, colours, shadows and effects, 3 to 4 of 255 apart with HD textures on.

## Rules for this work

- **Ideas, not code.** Tenkaichi3Decomp is AGPL-3.0 and this project GPL-3.0. None of its C is used so far ([NOTICE.md](../NOTICE.md)); it stays that way.
- **Speed:** each step is measured with `tools/perf/bench.py` at the user's settings. The pictures in between must get the same look, or the picture flickers.
- **Shaders** are added to `pipeline_list.inc`, or the first use freezes the picture.
