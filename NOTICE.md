# Where the code comes from

- `runtime/`, `cmake/`, `tools/build/` and `tools/check/`: taken from [BT2-Recomp](https://github.com/oric212/BT2-Recomp) at commit `202f276` (December 2026), by oric212, under the GPL-3.0. Only the files this program needs were taken, and only oric212's own code in them: the Linux support of another contributor was left out. Changed here since: `runtime/ee/ee_runtime.h`, `runtime/ee/native_functions.h`, `runtime/ee/state_hash.*`, `runtime/ee/watched_memory.cpp`, `runtime/probe/native_check.cpp`, `runtime/probe/probe_state.h`, `runtime/probe/entry_probe.cpp`, `runtime/probe/online_session.cpp`.
- `runtime/native/`, `game/`, `CMakeLists.txt`, `tools/run.py`, `tools/perf/`, `tools/check/call_order.py`, `tools/check/compare_memory.py`: written for this project.

Not in this repository, but part of the built program: [paraLLEl-GS](https://github.com/Arntzen-Software/parallel-gs) and [xxHash](https://github.com/Cyan4973/xxHash), fetched by BT2-Recomp's build, and the game's own code, made from your copy of the game.
