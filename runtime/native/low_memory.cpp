#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#include "native/low_memory.h"
#include <array>

namespace low_memory {
namespace {
constexpr std::size_t ram_size = 32 * 1024 * 1024, unmapped = 0x10000;
struct View {std::size_t address, offset;};
constexpr std::array<View, 3> views{{{unmapped, unmapped}, {0x20000000, 0}, {0x30000000, 0}}};
void* ram = nullptr;
}

void* allocateMainRam(std::size_t bytes) {
    if (ram || bytes != ram_size) return nullptr;
    const HANDLE section = CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, DWORD(bytes), nullptr);
    if (!section) return nullptr;
    void* const base = MapViewOfFile(section, FILE_MAP_ALL_ACCESS, 0, 0, bytes);
    std::size_t done = 0;
    while (base && done < views.size() && MapViewOfFileEx(section, FILE_MAP_ALL_ACCESS, 0, DWORD(views[done].offset),
                                                          bytes - views[done].offset, reinterpret_cast<void*>(views[done].address))) ++done;
    CloseHandle(section); // The views keep it.
    if (done == views.size()) return ram = base;
    while (done) UnmapViewOfFile(reinterpret_cast<void*>(views[--done].address));
    if (base) UnmapViewOfFile(base);
    return nullptr;
}

bool release(void* pointer) {
    if (!pointer || pointer != ram) return false;
    for (const auto& view : views) UnmapViewOfFile(reinterpret_cast<void*>(view.address));
    UnmapViewOfFile(ram);
    ram = nullptr;
    return true;
}

bool mapped() {return ram != nullptr;}
}
