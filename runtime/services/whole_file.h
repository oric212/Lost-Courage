// Writes a file whole or not at all: under a temporary name beside it (".bt2-new"), closed, checked and on the disk before
// it takes the old file's place. A full disk, a crash or a power cut leaves the old file as it was.
#pragma once
#include <cstdint>
#include <filesystem>
#include <span>
#include <string>

namespace whole_file {
inline constexpr const char* fresh=".bt2-new";  // A file being written; one left over is worth nothing.
inline constexpr const char* backup=".bt2-bak"; // The file as it was before.
// `keep`: the file that was there stays under the name with `backup`, in place of an older one; if that cannot be made, the
// file is written all the same. `to_disk`: waits for the disk (some milliseconds, on a busy one a tenth of a second and
// more); without it a power cut may still take the new file, a crash of this program cannot.
struct Way {bool keep=false,to_disk=true;};
// Empty when it is written, else why not, for the player.
std::string write(const std::filesystem::path& file,std::span<const std::uint8_t> data,Way way={});
// The same for a game that must not stand still: the new file is written and checked, so a full disk is told at once; the
// disk is waited for, and the old file replaced, on another thread. One at a time; the end of the program waits for it.
std::string writeLater(const std::filesystem::path& file,std::span<const std::uint8_t> data,bool keep);
// Waits for that thread. To be called, from the thread that writes, before such a file is read, moved or deleted.
void finish();
// Why the last one did not take the old file's place, once; empty when it did.
std::string takeFailure();
}
