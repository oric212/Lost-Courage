#include "native/low_memory.h"
#ifdef _WIN32
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#else
#include <sys/mman.h>
#include <unistd.h>
#endif
#include <array>

namespace low_memory {
namespace {
constexpr std::size_t ram_size = 32 * 1024 * 1024, unmapped = 0x10000;
struct View {std::size_t address, offset;};
constexpr std::array<View, 3> views{{{unmapped, unmapped}, {0x20000000, 0}, {0x30000000, 0}}};
void* ram = nullptr;
}

#ifdef _WIN32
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
void unmap(void* at, std::size_t) {UnmapViewOfFile(at);}
#else
void unmap(void* at, std::size_t bytes) {munmap(at, bytes);}
void* allocateMainRam(std::size_t bytes) {
    if (ram || bytes != ram_size) return nullptr;
    const int file = memfd_create("bt2-main-ram", MFD_CLOEXEC); // Memory with a handle, to be mapped more than once.
    if (file < 0) return nullptr;
    void* base = ftruncate(file, off_t(bytes)) ? MAP_FAILED : mmap(nullptr, bytes, PROT_READ | PROT_WRITE, MAP_SHARED, file, 0);
    std::size_t done = 0;
    while (base != MAP_FAILED && done < views.size()) {
        void* const wanted = reinterpret_cast<void*>(views[done].address);
        const std::size_t size = bytes - views[done].offset;
        void* const at = mmap(wanted, size, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_FIXED_NOREPLACE, file, off_t(views[done].offset));
        if (at == MAP_FAILED) break;
        if (at != wanted) {munmap(at, size);break;} // A kernel before 4.17 takes the address for a wish.
        ++done;
    }
    close(file); // The views keep it.
    if (done == views.size()) return ram = base;
    while (done) {--done;unmap(reinterpret_cast<void*>(views[done].address), bytes - views[done].offset);}
    if (base != MAP_FAILED) unmap(base, bytes);
    return nullptr;
}
#endif

bool release(void* pointer) {
    if (!pointer || pointer != ram) return false;
    for (const auto& view : views) unmap(reinterpret_cast<void*>(view.address), ram_size - view.offset);
    unmap(ram, ram_size);
    ram = nullptr;
    return true;
}

bool mapped() {return ram != nullptr;}
}
