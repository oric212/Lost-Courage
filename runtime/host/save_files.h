// Saves from and to files, for the menu's Import save and Export save. Reads a PS2 memory card image (.ps2, as PCSX2 keeps
// them), a CodeBreaker save (.cbs) and an EMS save (.psu); writes .psu, which PCSX2's card manager, mymc and the PS2's own file
// managers read. The card is a folder (services/card_folder.h). The same formats as BT2-Recomp's tools/saves, which checks it.
#pragma once
#include <array>
#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <vector>

namespace save_files {
using Stamp=std::array<std::uint8_t,8>;
struct File {std::string name;std::uint16_t mode=0;Stamp created{},modified{};std::vector<std::uint8_t> data;};
struct Save {std::string folder;std::uint16_t mode=0;Stamp created{},modified{};std::vector<File> files;};

inline constexpr const char* game_folder="BASLUS-21441DBZT2"; // The folder and the file in it have the same name.

// The game's save in a file of any of the formats, checked: whole, of this game, its checksum right. Throws
// std::runtime_error with a sentence for the player.
Save read(const std::filesystem::path& file);
Save readBytes(std::span<const std::uint8_t> bytes);
// The game's save on the folder card `card`; throws when there is none.
Save fromCard(const std::filesystem::path& card);
std::vector<std::uint8_t> toPsu(const Save& save);

// Puts the save on the card. One that is there already, damaged or not, is written to a new .psu in `backups` first, whose
// path is returned (empty: there was none). If anything fails, the card is as before.
std::filesystem::path importTo(const std::filesystem::path& card,const Save& save,const std::filesystem::path& backups);
// At the program's start: finishes what an import cut short left on the card. A save that was only moved aside goes back to
// its place; one left beside a newer save goes to a .psu in `backups`. Returns what was done, for the run's messages.
std::string recover(const std::filesystem::path& card,const std::filesystem::path& backups);
// Writes the card's save to a new .psu in `folder` and returns its path.
std::filesystem::path exportFrom(const std::filesystem::path& card,const std::filesystem::path& folder);
// The files of these formats in `folders`, the newest first, at most `most`.
std::vector<std::filesystem::path> find(const std::vector<std::filesystem::path>& folders,std::size_t most);
}
