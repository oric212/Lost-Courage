// The game's memory at the PS2's own addresses (docs/plan.md). The decompiled C holds plain 32-bit pointers, so main
// RAM is mapped twice: where the runtime wants it, and at its PS2 address (from 64 KB up; Windows gives out nothing below).
#pragma once
#include <cstddef>

namespace low_memory {
// 32 MB of zeroed main RAM, also visible at 0x00010000 to 0x02000000 and at the uncached aliases 0x20000000 and
// 0x30000000. Null when an address is taken or main RAM was already given out: then the C cannot run.
void* allocateMainRam(std::size_t bytes);
bool release(void* pointer); // False: not from here.
bool mapped();
}
