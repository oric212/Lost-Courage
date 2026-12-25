// The game's own code from the decompiled C: one block of machine code for a fixed address (game/build.py makes it),
// whose functions take the place of the recompiled ones (docs/plan.md).
#pragma once
#include <filesystem>
#include <vector>
#include "ee/native_functions.h"

class EeRuntime;

// Loads game.bin and game.txt from `folder` and installs their functions, except those named in BT2_GAME_OFF
// (comma-separated names, or "all"). Returns the replacements, for BT2_NATIVE_CHECK.
std::vector<NativeReplacement> installGameBlock(EeRuntime& runtime, const std::filesystem::path& folder);
