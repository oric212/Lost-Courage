# Open questions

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
