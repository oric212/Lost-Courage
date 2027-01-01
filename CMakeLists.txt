cmake_minimum_required(VERSION 3.21)
project(LostCourage VERSION 0.1 LANGUAGES CXX) # The version: the release's name (tools/build/package.py) and the first line of a run's messages.

if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8 OR NOT (MSVC OR (CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_SYSTEM_PROCESSOR STREQUAL "x86_64")))
    message(FATAL_ERROR "Lost Courage needs MSVC (Visual Studio 2022) for x64, or GCC or Clang on 64-bit x86 Linux.")
endif()
if(MSVC)
    enable_language(ASM_MASM)
else()
    enable_language(ASM)
    set(CMAKE_POSITION_INDEPENDENT_CODE ON) # The C lies at a fixed address (docs/plan.md): this program must not.
    find_package(Threads REQUIRED)
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(SDL3 REQUIRED IMPORTED_TARGET sdl3)
    set_property(TARGET PkgConfig::SDL3 PROPERTY INTERFACE_LINK_OPTIONS "") # Its place on the building PC would come before a release's lib/.
    if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
        set(CMAKE_BUILD_TYPE Release)
    endif()
    set(CMAKE_CXX_FLAGS_RELEASE "-O2 -g1") # Names and lines for the crash reports' offsets.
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

if(MSVC)
    string(REPLACE "/RTC1" "" CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG}")
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")
    set(BT2_COMPILE_OPTIONS $<$<COMPILE_LANGUAGE:CXX>:/W4 /permissive- /utf-8>)
    set(BT2_DEBUG_SPEED /O2 /Ob2) # The debug build too: unoptimized, the game would be far below its speed.
else()
    # What MSVC does by itself: no fused operations, reads through other types, integers that wrap.
    set(BT2_COMPILE_OPTIONS -march=x86-64-v2 $<$<COMPILE_LANGUAGE:CXX>:-Wall -ffp-contract=off -fno-strict-aliasing -fwrapv>)
    set(BT2_DEBUG_SPEED -O2)
endif()
function(bt2_target target)
    target_compile_features(${target} PRIVATE cxx_std_20)
    target_compile_options(${target} PRIVATE ${BT2_COMPILE_OPTIONS})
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
    runtime/ee/gs_downloads_later.cpp
    runtime/ee/guest_image.cpp
    runtime/ee/guest_interface.cpp
    runtime/ee/ipu_block.cpp
    runtime/ee/ipu_csc.cpp
    runtime/ee/ipu_device.cpp
    runtime/ee/ipu_input.cpp
    runtime/ee/ipu_vlc.cpp
    runtime/ee/native_functions.cpp
    runtime/ee/ps2_fpu.cpp
    runtime/ee/ps2_runtime_dispatch.cpp
    runtime/ee/ps2_runtime_memory.cpp
    runtime/ee/ps2_runtime_services.cpp
    runtime/ee/ps2_runtime_syscalls.cpp
    runtime/ee/retained_ee_stack.cpp
    runtime/ee/sofdec_picture.cpp
    runtime/ee/start_code_scan.cpp
    runtime/ee/state_hash.cpp
    runtime/ee/vu0_macro.cpp
    runtime/ee/watched_memory.cpp
    runtime/gs/cpu/gs_command_sink.cpp
    runtime/gs/textures/gs_texture_names.cpp
    runtime/scene/scene_between.cpp
    runtime/scene/scene_place.cpp
    runtime/scene/list_pairing.cpp
    runtime/scene/scene_reader.cpp
    runtime/gs/textures/loaded_textures.cpp
    runtime/gs/textures/loaded_portraits.cpp
    runtime/gs/textures/palette_painter.cpp
    runtime/gs/textures/texture_colours.cpp
    runtime/gs/textures/picture_sharpener.cpp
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
    runtime/services/whole_file.cpp
    runtime/vu/gs_packet_blend.cpp
    runtime/vu/vif1.cpp
    runtime/vu/vif1_blend.cpp
    runtime/vu/vu1.cpp
    runtime/vu/vu1_handwritten_registry.cpp
    runtime/vu/vu1_skinned_vertex_programs.cpp
    runtime/vu/vu1_triangle_clipper.cpp
    runtime/vu/vu1_triangle_strip_program.cpp)
set_source_files_properties(runtime/scene/scene_reader.cpp runtime/gs/textures/gs_texture_names.cpp runtime/gs/textures/loaded_textures.cpp runtime/gs/textures/loaded_portraits.cpp runtime/gs/gpu/same_output.cpp
    PROPERTIES INCLUDE_DIRECTORIES "${BT2_XXHASH_DIR}")
if(EXISTS "${BT2_GENERATED}/vu1/vu1_native.cpp")
    list(APPEND BT2_RUNTIME_SOURCES "${BT2_GENERATED}/vu1/vu1_native.cpp")
else()
    list(APPEND BT2_RUNTIME_SOURCES runtime/vu/vu1_native_none.cpp) # Interprets the vector unit's programs.
endif()
list(APPEND BT2_RUNTIME_SOURCES runtime/native/low_memory.cpp runtime/native/game_block.cpp) # The C (docs/plan.md).
if(MSVC)
    list(APPEND BT2_RUNTIME_SOURCES runtime/native/bridge.asm)
else()
    list(APPEND BT2_RUNTIME_SOURCES runtime/native/bridge_linux.S)
    set_source_files_properties(runtime/ee/ps2_fpu.cpp runtime/vu/vu1.cpp PROPERTIES COMPILE_OPTIONS -frounding-math)
endif()
add_library(bt2-runtime STATIC ${BT2_RUNTIME_SOURCES})
bt2_target(bt2-runtime)
target_compile_options(bt2-runtime PRIVATE $<$<AND:$<COMPILE_LANGUAGE:CXX>,$<CONFIG:Debug>>:${BT2_DEBUG_SPEED}>)
if(MSVC)
    target_compile_options(bt2-runtime PRIVATE $<$<AND:$<COMPILE_LANGUAGE:CXX>,$<CONFIG:Release>>:/Z7>)
endif()

# The picture: paraLLEl-GS on the graphics card.
set(PARALLEL_GS_STANDALONE ON CACHE BOOL "" FORCE)
# Built from a copy of BT2-Recomp's, with this project's own changes (tools/build/renderer_patch.py): 32 samples a pixel.
set(BT2_RENDERER_DIR "${CMAKE_CURRENT_SOURCE_DIR}/build/renderer")
set(BT2_RENDERER_PATCH "${CMAKE_CURRENT_SOURCE_DIR}/cmake/parallel-gs.patch")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${BT2_RENDERER_PATCH}")
file(SHA256 "${BT2_RENDERER_PATCH}" BT2_RENDERER_STATE)
set(BT2_RENDERER_DONE "")
if(EXISTS "${BT2_RENDERER_DIR}/patched.txt")
    file(READ "${BT2_RENDERER_DIR}/patched.txt" BT2_RENDERER_DONE)
endif()
if(NOT BT2_RENDERER_DONE STREQUAL BT2_RENDERER_STATE)
    file(COPY "${BT2_PARALLEL_GS_DIR}/" DESTINATION "${BT2_RENDERER_DIR}" PATTERN ".git" EXCLUDE)
    find_package(Git REQUIRED)
    # autocrlf: the copy's files may have Windows' line ends, which git allows for by itself only inside a clone.
    execute_process(COMMAND "${GIT_EXECUTABLE}" -c core.autocrlf=input apply --whitespace=nowarn --directory=build/renderer "${BT2_RENDERER_PATCH}"
        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}" COMMAND_ERROR_IS_FATAL ANY)
    file(WRITE "${BT2_RENDERER_DIR}/patched.txt" "${BT2_RENDERER_STATE}")
endif()
add_subdirectory("${BT2_RENDERER_DIR}" parallel-gs EXCLUDE_FROM_ALL)
set(BT2_GPU_SOURCES
    runtime/scene/scene_live.cpp
    runtime/scene/scene_look.cpp
    runtime/scene/effect_textures.cpp
    runtime/scene/scene_renderer.cpp
    runtime/gs/gpu/gpu_busy_work.cpp
    runtime/gs/gpu/gpu_gs_backend.cpp
    runtime/gs/gpu/gpu_gs_mirror.cpp
    runtime/gs/gpu/gpu_memory_reserve.cpp
    runtime/gs/gpu/gpu_when_log.cpp
    runtime/gs/gpu/gpu_window_presenter.cpp
    runtime/gs/gpu/gs_render_thread.cpp
    runtime/gs/gpu/hd_texture_pack.cpp
    runtime/gs/gpu/native/alpha_fill.cpp
    runtime/gs/gpu/native/bloom.cpp
    runtime/gs/gpu/native/fighters.cpp
    runtime/gs/gpu/native/filtered_layers.cpp
    runtime/gs/gpu/native/glow.cpp
    runtime/gs/gpu/native/ink_band.cpp
    runtime/gs/gpu/native/ink_edges.cpp
    runtime/gs/gpu/native/look.cpp
    runtime/gs/gpu/native/native_passes.cpp
    runtime/gs/gpu/native/screen_layers.cpp
    runtime/gs/gpu/native/underwater.cpp
    runtime/gs/gpu/pipeline_warmup.cpp)
add_library(bt2-gpu STATIC ${BT2_GPU_SOURCES})
bt2_target(bt2-gpu)
target_link_libraries(bt2-gpu PRIVATE parallel-gs)
if(MSVC)
    target_link_libraries(bt2-gpu PRIVATE dwmapi PUBLIC winmm)
else()
    # The Linux desktop (runtime/linux).
    add_library(bt2-desktop STATIC runtime/linux/desktop.cpp runtime/linux/truetype.cpp)
    bt2_target(bt2-desktop)
    target_link_libraries(bt2-desktop PUBLIC PkgConfig::SDL3 Threads::Threads ${CMAKE_DL_LIBS})
    target_link_libraries(bt2-gpu PUBLIC bt2-desktop PRIVATE bt2-runtime) # The order counts for the linker here.
    foreach(target bt2-runtime bt2-gpu) # Their functions are not replaced from outside: calls inside a file may be inlined.
        target_compile_options(${target} PRIVATE -fno-semantic-interposition)
    endforeach()
endif()

# Checks of runtime/host without the game: ninja bt2-host-tests, then run it.
add_executable(bt2-host-tests EXCLUDE_FROM_ALL runtime/host/tests.cpp runtime/host/net_lockstep.cpp)
bt2_target(bt2-host-tests)
if(NOT MSVC)
    target_link_libraries(bt2-host-tests PRIVATE Threads::Threads)
endif()

# The recompiled game.
include(cmake/start_functions.cmake)
add_library(bt2-recompiled OBJECT ${BT2_START_FUNCTIONS})

# The new renderer against the original on a recorded step (docs/renderer.md); not part of the program.
add_executable(bt2-scene-check EXCLUDE_FROM_ALL runtime/scene/scene_check.cpp)
bt2_target(bt2-scene-check)
target_link_libraries(bt2-scene-check PRIVATE bt2-gpu bt2-runtime parallel-gs)

# Checks of saves and settings (its first lines say how); not part of the program.
add_executable(bt2-save-tests EXCLUDE_FROM_ALL runtime/host/save_tests.cpp runtime/host/save_files.cpp)
bt2_target(bt2-save-tests)
target_link_libraries(bt2-save-tests PRIVATE bt2-runtime)

# The program.
set(BT2_PROGRAM_SOURCES
    runtime/gs/gpu/in_between_frames.cpp
    runtime/gs/gpu/same_output.cpp
    runtime/host/live_settings.cpp
    runtime/host/net_lockstep.cpp
    runtime/host/save_files.cpp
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
if(MSVC)
    list(APPEND BT2_PROGRAM_SOURCES runtime/host/lost_courage.rc runtime/host/lost_courage.manifest runtime/host/upnp_port.cpp)
else()
    list(APPEND BT2_PROGRAM_SOURCES runtime/linux/upnp_port.cpp)
endif()
add_executable(lost-courage ${BT2_PROGRAM_SOURCES})
bt2_target(lost-courage)
if(WIN32)
    set_target_properties(lost-courage PROPERTIES OUTPUT_NAME LostCourage)
endif()
target_include_directories(lost-courage PRIVATE "${BT2_LISTS}")
set_source_files_properties(runtime/probe/entry_probe.cpp PROPERTIES COMPILE_DEFINITIONS LOST_COURAGE_VERSION="v${PROJECT_VERSION}")
target_compile_definitions(lost-courage PRIVATE BT2_GPU_GS=1 BT2_EXTRA_STARTUP_BINDINGS=1 BT2_OVERLAY_BINDINGS=1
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
    _target_sources(lost-courage PRIVATE runtime/probe/interpreter_handlers_none.cpp)
endif()
set(BT2_KERNEL "${BT2_GENERATED}/bt2-kernel-runtime" "${BT2_GENERATED}/bt2-kernel-runtime-startup")
_target_sources(bt2-recompiled PRIVATE "${BT2_GENERATED}/bt2-kernel-runtime/FUN_80076000_0x80076000.cpp"
    "${BT2_GENERATED}/bt2-kernel-runtime-startup/FUN_80075000_0x80075000.cpp")
bt2_target(bt2-recompiled)
target_include_directories(bt2-recompiled PRIVATE "${BT2_LISTS}" ${BT2_KERNEL})
target_include_directories(lost-courage PRIVATE ${BT2_KERNEL})
target_compile_definitions(bt2-recompiled PRIVATE $<TARGET_PROPERTY:lost-courage,COMPILE_DEFINITIONS>)
target_compile_options(bt2-recompiled PRIVATE $<$<CONFIG:Debug>:${BT2_DEBUG_SPEED}>)
target_precompile_headers(bt2-recompiled PRIVATE <array> <bit> <cstdint> <cstring> <stdexcept> <immintrin.h>)
target_precompile_headers(lost-courage PRIVATE
    <algorithm> <array> <bit> <cstdint> <cstdlib> <cstring> <functional> <iostream> <map> <memory>
    <optional> <set> <span> <stdexcept> <string> <unordered_map> <vector> <immintrin.h>)

# BT2_RECOMPILED_OBJECTS: the recompiled game's objects of another checkout's build (its bt2-recompiled.dir/Release), linked as
# they are: a second checkout is built in a minute. Only while runtime/ee's headers are the same in both.
set(BT2_RECOMPILED_OBJECTS "" CACHE PATH "Built objects of the recompiled game to link in place of compiling them")
if(BT2_RECOMPILED_OBJECTS)
    file(GLOB_RECURSE BT2_BUILT_OBJECTS "${BT2_RECOMPILED_OBJECTS}/*.obj" "${BT2_RECOMPILED_OBJECTS}/*.o")
    target_sources(lost-courage PRIVATE ${BT2_BUILT_OBJECTS})
    set_source_files_properties(${BT2_BUILT_OBJECTS} PROPERTIES EXTERNAL_OBJECT TRUE GENERATED FALSE)
    set_target_properties(bt2-recompiled PROPERTIES EXCLUDE_FROM_ALL TRUE)
    target_link_libraries(lost-courage PRIVATE bt2-runtime bt2-gpu)
else()
    target_link_libraries(lost-courage PRIVATE bt2-recompiled bt2-runtime bt2-gpu)
endif()
if(MSVC)
    target_link_libraries(lost-courage PRIVATE winmm xinput hid setupapi comdlg32 shell32 ole32)
    # A windowed program, so that no command window flashes up with it (host/double_click.h). Linked whole each time: an
    # incremental link once left a program that crashed before main (2026-12-27).
    target_link_options(lost-courage PRIVATE /SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup /PDBALTPATH:%_PDB% /MAP $<$<CONFIG:Release>:/DEBUG /INCREMENTAL:NO /OPT:NOREF /OPT:NOICF>)
else()
    # Parts of the C++ library that a system may have older than the one compiled with come along.
    target_link_options(lost-courage PRIVATE -static-libstdc++ -static-libgcc)
    # A release brings SDL along in lib/, which comes before the system's.
    set_target_properties(lost-courage PROPERTIES BUILD_WITH_INSTALL_RPATH ON INSTALL_RPATH "$ORIGIN/lib")

    # Checks of runtime/linux and of the ways into the C, without the game: ninja bt2-linux-tests, then run it.
    add_executable(bt2-linux-tests EXCLUDE_FROM_ALL runtime/linux/tests.cpp runtime/linux/upnp_port.cpp)
    bt2_target(bt2-linux-tests)
    target_link_libraries(bt2-linux-tests PRIVATE bt2-runtime bt2-desktop)
endif()
