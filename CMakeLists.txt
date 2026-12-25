cmake_minimum_required(VERSION 3.21)
project(BT2Native LANGUAGES CXX ASM_MASM)

if(NOT MSVC OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "BT2 Native needs MSVC (Visual Studio 2022) for x64.")
endif()

# A checkout of BT2-Recomp in which the game's code was recompiled and the open-source parts were fetched
# (its docs/guides/BUILDING.md, steps 3 to 5). Only generated code and dependencies are read from it.
set(BT2_RECOMP "${CMAKE_CURRENT_SOURCE_DIR}/../BT2-Recomp" CACHE PATH "BT2-Recomp checkout with generated code")
set(BT2_GENERATED "${BT2_RECOMP}/game/generated")
set(BT2_GENERATED_DIR "${BT2_GENERATED}/bt2")            # The name the generated lists use.
set(BT2_LISTS "${BT2_RECOMP}/work/bt2-generation")
set(BT2_XXHASH_DIR "${BT2_RECOMP}/work/dependencies/xxhash-e626a72bc232")
set(BT2_PARALLEL_GS_DIR "${BT2_RECOMP}/work/dependencies/parallel-gs-cc6184af7e0c")
foreach(needed "${BT2_GENERATED_DIR}" "${BT2_LISTS}/extra-startup.cmake" "${BT2_LISTS}/overlays.cmake" "${BT2_XXHASH_DIR}/xxhash.h" "${BT2_PARALLEL_GS_DIR}/gs/gs_interface.hpp")
    if(NOT EXISTS "${needed}")
        message(FATAL_ERROR "Missing: ${needed}. Prepare BT2-Recomp first, or set BT2_RECOMP.")
    endif()
endforeach()

string(REPLACE "/RTC1" "" CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG}")
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")
function(bt2_target target)
    target_compile_features(${target} PRIVATE cxx_std_20)
    target_compile_options(${target} PRIVATE $<$<COMPILE_LANGUAGE:CXX>:/W4 /permissive- /utf-8>)
    target_include_directories(${target} PRIVATE runtime runtime/ee "${BT2_GENERATED_DIR}")
endfunction()

# The stand-in for the PS2: memory, system calls, the vector units, the services in place of its second processor.
set(BT2_RUNTIME_SOURCES
    runtime/ee/dma_chain.cpp
    runtime/ee/ee_gs_privileged.cpp
    runtime/ee/ee_gs_readback.cpp
    runtime/ee/ee_hardware_registers.cpp
    runtime/ee/ee_interpreter.cpp
    runtime/ee/ee_sound_dispatch.cpp
    runtime/ee/ee_thread_scheduler.cpp
    runtime/ee/frame_save.cpp
    runtime/ee/game_patches.cpp
    runtime/ee/gs_downloads_later.cpp
    runtime/ee/guest_image.cpp
    runtime/ee/guest_interface.cpp
    runtime/ee/hud_widescreen.cpp
    runtime/ee/ipu_block.cpp
    runtime/ee/ipu_csc.cpp
    runtime/ee/ipu_device.cpp
    runtime/ee/ipu_input.cpp
    runtime/ee/ipu_vlc.cpp
    runtime/ee/native_functions.cpp
    runtime/ee/online_lock_on.cpp
    runtime/ee/online_menus.cpp
    runtime/ee/online_view.cpp
    runtime/ee/ps2_fpu.cpp
    runtime/ee/ps2_runtime_dispatch.cpp
    runtime/ee/ps2_runtime_memory.cpp
    runtime/ee/ps2_runtime_services.cpp
    runtime/ee/ps2_runtime_syscalls.cpp
    runtime/ee/retained_ee_stack.cpp
    runtime/ee/sofdec_picture.cpp
    runtime/ee/start_code_scan.cpp
    runtime/ee/state_hash.cpp
    runtime/ee/struggle_buttons.cpp
    runtime/ee/voice_lines.cpp
    runtime/ee/vu0_macro.cpp
    runtime/ee/watched_memory.cpp
    runtime/gs/cpu/gs_command_sink.cpp
    runtime/gs/textures/gs_texture_names.cpp
    runtime/gs/textures/loaded_textures.cpp
    runtime/gs/textures/palette_painter.cpp
    runtime/gs/textures/texture_colours.cpp
    runtime/services/cri_service.cpp
    runtime/services/disc_service.cpp
    runtime/services/fileio_service.cpp
    runtime/services/iop_memory_service.cpp
    runtime/services/memory_card_service.cpp
    runtime/services/module_service.cpp
    runtime/services/pad_service.cpp
    runtime/services/sif_rpc.cpp
    runtime/services/sif_system.cpp
    runtime/services/sound_service.cpp
    runtime/vu/gs_packet_blend.cpp
    runtime/vu/vif1.cpp
    runtime/vu/vif1_blend.cpp
    runtime/vu/vu1.cpp
    runtime/vu/vu1_handwritten_registry.cpp
    runtime/vu/vu1_skinned_vertex_programs.cpp
    runtime/vu/vu1_triangle_clipper.cpp
    runtime/vu/vu1_triangle_strip_program.cpp)
set_source_files_properties(runtime/gs/textures/gs_texture_names.cpp runtime/gs/textures/loaded_textures.cpp runtime/gs/gpu/same_output.cpp
    PROPERTIES INCLUDE_DIRECTORIES "${BT2_XXHASH_DIR}")
if(EXISTS "${BT2_GENERATED}/vu1/vu1_native.cpp")
    list(APPEND BT2_RUNTIME_SOURCES "${BT2_GENERATED}/vu1/vu1_native.cpp")
else()
    list(APPEND BT2_RUNTIME_SOURCES runtime/vu/vu1_native_none.cpp) # Interprets the vector unit's programs.
endif()
list(APPEND BT2_RUNTIME_SOURCES runtime/native/low_memory.cpp runtime/native/game_block.cpp runtime/native/bridge.asm) # The C (docs/plan.md).
add_library(bt2-runtime STATIC ${BT2_RUNTIME_SOURCES})
bt2_target(bt2-runtime)
target_compile_options(bt2-runtime PRIVATE $<$<AND:$<COMPILE_LANGUAGE:CXX>,$<CONFIG:Debug>>:/O2 /Ob2> $<$<AND:$<COMPILE_LANGUAGE:CXX>,$<CONFIG:Release>>:/Z7>)

# The picture: paraLLEl-GS on the graphics card.
set(PARALLEL_GS_STANDALONE ON CACHE BOOL "" FORCE)
add_subdirectory("${BT2_PARALLEL_GS_DIR}" parallel-gs EXCLUDE_FROM_ALL)
set(BT2_GPU_SOURCES
    runtime/gs/gpu/gpu_busy_work.cpp
    runtime/gs/gpu/gpu_gs_backend.cpp
    runtime/gs/gpu/gpu_gs_mirror.cpp
    runtime/gs/gpu/gpu_memory_reserve.cpp
    runtime/gs/gpu/gpu_when_log.cpp
    runtime/gs/gpu/gpu_window_presenter.cpp
    runtime/gs/gpu/gs_render_thread.cpp
    runtime/gs/gpu/hd_texture_pack.cpp
    runtime/gs/gpu/native/alpha_fill.cpp
    runtime/gs/gpu/native/dof_weight.cpp
    runtime/gs/gpu/native/fighters.cpp
    runtime/gs/gpu/native/filtered_layers.cpp
    runtime/gs/gpu/native/glow.cpp
    runtime/gs/gpu/native/ink_band.cpp
    runtime/gs/gpu/native/ink_edges.cpp
    runtime/gs/gpu/native/native_passes.cpp
    runtime/gs/gpu/native/screen_layers.cpp
    runtime/gs/gpu/native/underwater.cpp
    runtime/gs/gpu/pipeline_warmup.cpp)
add_library(bt2-gpu STATIC ${BT2_GPU_SOURCES})
bt2_target(bt2-gpu)
target_link_libraries(bt2-gpu PRIVATE parallel-gs dwmapi PUBLIC winmm)

# The recompiled game.
include(cmake/start_functions.cmake)
add_library(bt2-recompiled OBJECT ${BT2_START_FUNCTIONS})

# The program.
set(BT2_PROGRAM_SOURCES
    runtime/gs/gpu/in_between_frames.cpp
    runtime/gs/gpu/same_output.cpp
    runtime/host/net_lockstep.cpp
    runtime/host/upnp_port.cpp
    runtime/probe/call_ram.cpp
    runtime/probe/call_replay.cpp
    runtime/probe/call_set.cpp
    runtime/probe/call_sums.cpp
    runtime/probe/checkpoint_checks.cpp
    runtime/probe/entry_probe.cpp
    runtime/probe/game_starter.cpp
    runtime/probe/ipu_trace.cpp
    runtime/probe/native_check.cpp
    runtime/probe/online_session.cpp
    runtime/probe/overlay_bindings.cpp
    runtime/probe/probe_inputs.cpp
    runtime/probe/probe_reports.cpp
    runtime/probe/quick_start.cpp
    runtime/probe/rerun_check.cpp
    runtime/probe/rpc_log.cpp
    runtime/probe/run_ahead.cpp
    runtime/probe/run_ahead_measure.cpp
    runtime/probe/selected_bindings.cpp
    runtime/probe/sofdec_diff.cpp
    runtime/probe/startup_bindings.cpp)
add_executable(bt2-native ${BT2_PROGRAM_SOURCES})
bt2_target(bt2-native)
target_include_directories(bt2-native PRIVATE "${BT2_LISTS}")
target_compile_definitions(bt2-native PRIVATE BT2_GPU_GS=1 BT2_EXTRA_STARTUP_BINDINGS=1 BT2_OVERLAY_BINDINGS=1
    BT2_KERNEL_PAYLOAD=1 BT2_STARTUP_KERNEL_PAYLOAD=1 PS2X_STRICT_RETURN_DIAGNOSTICS=1)

# The generated lists add their files to a target of BT2-Recomp's name; an interface target collects them.
add_library(bt2-entry-probe INTERFACE)
function(target_sources target scope)
    if(target STREQUAL "bt2-entry-probe")
        _target_sources(bt2-recompiled PRIVATE ${ARGN})
    else()
        _target_sources(${target} ${scope} ${ARGN})
    endif()
endfunction()
include("${BT2_LISTS}/extra-startup.cmake")
include("${BT2_LISTS}/overlays.cmake")
file(GLOB BT2_INTERPRETER "${BT2_GENERATED}/ee-interpreter/*.cpp")
if(BT2_INTERPRETER)
    _target_sources(bt2-recompiled PRIVATE ${BT2_INTERPRETER})
else()
    _target_sources(bt2-native PRIVATE runtime/probe/interpreter_handlers_none.cpp)
endif()
set(BT2_KERNEL "${BT2_GENERATED}/bt2-kernel-runtime" "${BT2_GENERATED}/bt2-kernel-runtime-startup")
_target_sources(bt2-recompiled PRIVATE "${BT2_GENERATED}/bt2-kernel-runtime/FUN_80076000_0x80076000.cpp"
    "${BT2_GENERATED}/bt2-kernel-runtime-startup/FUN_80075000_0x80075000.cpp")
bt2_target(bt2-recompiled)
target_include_directories(bt2-recompiled PRIVATE "${BT2_LISTS}" ${BT2_KERNEL})
target_include_directories(bt2-native PRIVATE ${BT2_KERNEL})
target_compile_definitions(bt2-recompiled PRIVATE $<TARGET_PROPERTY:bt2-native,COMPILE_DEFINITIONS>)
target_compile_options(bt2-recompiled PRIVATE $<$<CONFIG:Debug>:/O2 /Ob2>)
target_precompile_headers(bt2-recompiled PRIVATE <array> <bit> <cstdint> <cstring> <stdexcept> <immintrin.h>)
target_precompile_headers(bt2-native PRIVATE
    <algorithm> <array> <bit> <cstdint> <cstdlib> <cstring> <functional> <iostream> <map> <memory>
    <optional> <set> <span> <stdexcept> <string> <unordered_map> <vector> <immintrin.h>)

target_link_libraries(bt2-native PRIVATE bt2-recompiled bt2-runtime bt2-gpu winmm xinput hid setupapi)
target_link_options(bt2-native PRIVATE /MAP $<$<CONFIG:Release>:/DEBUG /INCREMENTAL /OPT:NOREF /OPT:NOICF>)
