// The speaking portraits in what the game has loaded, before the first is drawn: found by their entries in the texture files (TexFileEntry,
// decomp/include/gfx/tex_file.h), which name the picture, its palette and the register that chooses them.
#pragma once
#include "gs/textures/gs_texture_names.h"
#include <cstdint>
#include <functional>
#include <span>
#include <unordered_map>
#include <vector>

class LoadedPortraits {
public:
    // 128 x 256 with a palette of 256 colours.
    static bool is(std::uint64_t tex0) {return ((tex0>>20)&63)==0x13 && ((tex0>>26)&15)==7 && ((tex0>>30)&15)==8;}
    LoadedPortraits() {names_.count_drawn=false;}
    // `found` with each portrait that is new or changed since the last scan: its name as drawn, and its pixels. The game may be writing `ram`
    // meanwhile: an entry counts once the game has put addresses into it, which it does when the file is complete.
    void scan(std::span<const std::uint8_t> ram,const std::function<void(const GsTextureNames::Name&,std::vector<std::uint32_t>)>& found);

private:
    bool send(std::span<const std::uint8_t> ram,std::uint32_t address,std::uint32_t size,std::uint32_t format,unsigned block);
    GsTextureNames names_; // A GS memory of its own.
    std::unordered_map<std::size_t,std::uint64_t> seen_; // By the entry's address, the hash of its picture and palette.
};
