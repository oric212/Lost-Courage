# Where the code comes from

## Taken from BT2-Recomp

`assets/banner.png` (there `BT2 Recomp Banner.png`), `runtime/`, `tools/build/`, `tools/check/compare_state_hash.py` and `tools/check/story_scenes.py` (there in `tools/ps2recomp/`) and the list in `cmake/start_functions.cmake` (there in `CMakeLists.txt`): from [BT2-Recomp](https://github.com/oric212/BT2-Recomp) at commit `202f276` (December 2026), by oric212, under the GPL-3.0. Only the files this program needs were taken.

Changed here since (December 2026):

| Folder | Files |
| --- | --- |
| `runtime/ee/` | `ee_runtime.h`, `native_functions.h`, `ps2_fpu.cpp`, `ps2_runtime_dispatch.cpp`, `retained_ee_stack.cpp`, `state_hash.*`, `watched_memory.cpp` |
| `runtime/gs/cpu/` | `gs_command_sink.*` |
| `runtime/gs/gpu/` | `gpu_gs_backend.*`, `gpu_gs_mirror.*`, `gpu_window_presenter.*`, `gs_render_thread.cpp`, `hd_texture_pack.*`, `in_between_frames.h`, `pipeline_list.inc`, `pipeline_warmup.cpp` |
| `runtime/gs/gpu/native/` | `fighters.cpp`, `filtered_layers.cpp`, `glow.cpp`, `ink_band.cpp`, `ink_edges.cpp`, `native_pass.h`, `native_passes.*`, `screen_layers.cpp`, `underwater.cpp`; in `shaders/`: `alpha_fill*`, `fighters*`, `filtered_layers*`, `glow*`, `ink_band*`, `ink_edges*`, `layer_shading.glsl`, `screen_layers*`, `underwater*` |
| `runtime/gs/textures/` | `gs_texture_names.*`, `palette_painter.cpp`, `texture_colours.*` |
| `runtime/host/` | `audio_device.h`, `clipboard.h`, `connection_code.h`, `crash_handler.h`, `flight_recorder.h`, `frame_pacer.h`, `hid_gamepads.h`, `host_input.h`, `logo_image.h`, `menu_host.h`, `menu_input.h`, `menu_model.h`, `menu_renderer.h`, `net_lockstep.cpp`, `online_screens.h`, `overlay.h`, `player_session.h`, `power_throttling.h`, `program_path.h`, `sample_profiler.h`, `settings.h`, `stall_watchdog.h`, `stop_reasons.h`, `thread_priority.h`, `thread_time.h`, `upnp_port.cpp`, `usual_moment.h`, `utf8.h`, `viewer_window.h` |
| `runtime/probe/` | `entry_probe.cpp`, `game_starter.*`, `native_check.cpp`, `online_session.*`, `probe_state.h`, `quick_start.cpp`, `run_ahead.h`, `run_ahead_measure.cpp` |
| `runtime/services/` | `cri_audio.h`, `native_pad_state.h`, `pad_service.cpp` |
| `runtime/vu/` | `vif1_blend.*`, `vu1.cpp` |
| `tools/build/` | `make_icons.py`, `msvc.py` |
| `tools/check/` | `compare_state_hash.py`, `story_scenes.py` |

## Written for this project

- `decomp/`: the game's code in C, written from the PS2's disassembly. Working method, compiler findings and names from [Tenkaichi3Decomp](https://github.com/z3xox/Tenkaichi3Decomp); none of its C code is used
- `runtime/native/`, `runtime/linux/`, `runtime/scene/`, and in `runtime/host/`: `lost_courage.rc`, `environment.h`, `live_settings.*`, `local_time.h`, `packaged_start.h`, `painter.h`, `picture_layout.h`, `save_files.*`, `save_screens.h`, `sockets.h`, `waiting.h`
- In `runtime/gs/gpu/native/`: `bloom.cpp`, `look.cpp`, `sample_grid.h` and `shaders/`: `bloom*`, `look*`, `sample_grid.glsl`
- `tools/build/native_shaders.py`, `tools/build/package.py` (after BT2-Recomp's, as the guides in `docs/guides/release/`), `tools/build/renderer_patch.py`, `tools/build/take_recompiled.py`
- `game/`, `CMakeLists.txt`
- `tools/run.py`, `tools/player_folders.py`, `tools/perf/`, `tools/check/call_order.py`, `tools/check/compare_memory.py`, `tools/check/sweep.py`, `tools/check/player_folders_test.py`
- `assets/icons/lost-courage.ico`, drawn by `tools/build/make_icons.py`

## Not in this repository, but part of the built program

- [paraLLEl-GS](https://github.com/Arntzen-Software/parallel-gs) and [xxHash](https://github.com/Cyan4973/xxHash), fetched by BT2-Recomp's build. This project changes paraLLEl-GS (LGPL-3.0) with `cmake/parallel-gs.patch`: 32 samples a pixel, and the depth of flat triangles for every sample
- On Linux: [SDL 3](https://github.com/libsdl-org/SDL), the system's, or the one a release brings along
- The game's own code, made from your copy of the game
