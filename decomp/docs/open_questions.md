# Open questions

## Functions that do not match

These are written in C, but the compiler gives other code than the original; the build uses their original assembly. Do not try one again without a new idea.

How to read an entry: "8 of 270" means that 8 of the function's 270 instructions differ. "Shapes" are variants of the C that were compared; the number says how much was tried.

### Mathematics and drawing

- **`Camera_MakeField`** (`src/gfx/camera.c`): 4 of 178 instructions; the first square root is in `$f1`, in the original in `$f2`: the compiler always merges the copy back. Several hundred shapes were tried.

### Attack kinds

- **`ShotCine_Flash`** (`src/battle/shot_cine.c`): 23 of 52 instructions. The burst struct is built as in `ShotCine_UpdateFlashes`, which matches, but its fields are stored later than ours. About 600 shapes were tried.

### Effects of attacks and fighters

- **Lightning** (`src/battle/lightning.c`):
  - **`Bolt_SetPoints`**: 305 of 453. The sign is compared but never branched on, and the sideways and upward steps are scheduled as if a loop note stood between them; `do { } while (0)` brings its constants close. About 500 more shapes, with `VuPoint` for each vector, changed nothing. Its constants stay in the piece `cod/284A60`.
  - **`Lightning_Add`**: about 20 of 545. The original makes the address of the bolt's parameters twice, as in `ShotOrbit_AddBurst`, and `$v1` and `$a1` are exchanged in the loops that shuffle. About 10,000 shapes were tried. Its constants stand as words in the C file.

### Drawing over the whole screen

- **`Bloom_Draw`** (`src/gfx/bloom.c`): 20 of 1212 instructions; the constants 14, 66 and 1 have each other's register. About 1,250 shapes were tried.

### Overlay

- **`ItemFusion_BuildList`** (`src/menu/item_fusion.c`): 165 of 176, nearly all of it shift: the original saves `$s6` and never uses it. A test with equal arms on a variable without a value gives that, but exchanges other registers. About 2,400 shapes were tried.

### Further effects

- **`Swirl_Step`** (`src/battle/swirl.c`): `half` is in `$s0` instead of `$s3` and two float registers are exchanged; the shifted lines make it 182 of 186. About 440 shapes were tried; where `half` lives longer the registers are right, but a branch is not.

### Shared parts of the effects

- **`Prim_SetBlendList`** (`src/battle/eft_prim.c`): `$t4` and `$t5` are exchanged in two of 53 instructions. About 1,400 shapes were tried.

## Prototypes that differ from the definition

In these places the matching code needs another prototype than the function's definition has. On the PS2 this does no harm; a native build has to settle each one.

- **Another number of arguments:** `Battle_Main`, `CharaDraw_SetA8`, `CharaList_GetColorNum`, `EftAim_TurnTo`, `EftDemo_StartLines`, `Fight_IsRingStage`, `Overlay_Main`, `PowerFx_BurstScene`, `SceneCam_Follow`, `SceneModel_Get`, `SceneModel_SetDrawA8`, `Side_IsAnyFrozen`, `StageFx_SetLimbDustLit`, `StageFx_SetWakeLit`, `StageFx_StartTimerLit`, `Story_Begin`, `Story_Main`, `EftMath_GetFighterDistSq`, `Gsc_FindPart`.
- **Another type, and the code depends on it:** `CharaMotion_GetMark` and `CharaMotion_HasMark` (32 or 64 bits), `DashBlur_SetColorEdge`, `DashBlur_SetColorMiddle`, `DashBlur_SetColorRing`, `Fighter_IsBit`, `Fighter_SlideAlongBorder`, `Fighter_TurnAround`, `FxFade_Start`, `Pad_GetMissing`, `Side_IsInView`, `TexSize_GetLog2`, `genrand_int32`, `init_genrand`.
- **Structures passed under another type:** `Jet_SetDir`, `Jet_SetPos`, `PicRef_Create`, `ShotHit_Create`, `Sim_Add`, `StageFx_AddB`, `StageFx_AddFastSwirl`, `StageFx_AddSwirl`, `StageFx_DrawSprite`, `Whirl_SetPos`, `Cur_MoveTurnZ`, `Spiral_SetDir`, `Spiral_SetPos`, `Whirl_SetFrom`, `Whirl_SetTo`.
- **A result that the function does not return:** `Bgm_FadeOut`, `Story_End`.

## The executables

- **End of the game's code.** Between 0x2B24C8 and 0x2B30E0.
- **Data of `DBZP.BIN`.** Its first non-zero byte is at 0x4213C8; where its data section starts and whether read-only data lies apart is open.
- **Names marked `// guess`** in `config/symbols/boot.txt`.
