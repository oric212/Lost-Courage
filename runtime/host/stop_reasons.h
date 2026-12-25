// The codes the program ends with when it stops by itself; tools/run.py says in plain words what they mean.
#pragma once
#include <cstdint>

namespace stop_reasons {
constexpr std::uint32_t aborted_exit_code=9; // host/crash_handler.h
// The graphics card stopped answering (VK_ERROR_DEVICE_LOST; gs/gpu/gpu_gs_backend.cpp).
constexpr std::uint32_t device_lost_exit_code=10;
// The game thread made no progress for the watchdog's limit (host/stall_watchdog.h).
constexpr std::uint32_t stalled_exit_code=11;
}
