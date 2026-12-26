#include "gs/textures/loaded_portraits.h"
#include <cstring>
#define XXH_INLINE_ALL
#include "xxhash.h"

namespace {
constexpr std::uint32_t ram_mask=0x01FFFFFF,commands=16,head=80; // Two VIF commands; the packet's A+D tag, its three registers and the IMAGE tag.
constexpr unsigned palette_block=0x2000;
}

bool LoadedPortraits::send(std::span<const std::uint8_t> ram,std::uint32_t address,std::uint32_t size,std::uint32_t format,unsigned block) {
    const auto word=[&](std::size_t at) {std::uint64_t v;std::memcpy(&v,ram.data()+at,8);return v;};
    if(size<=commands+head)return false;
    address+=commands;
    if(word(address)!=0x1000000000008003ull || word(address+24)!=0x51 || word(address+40)!=0x52 || word(address+56)!=0x53)return false;
    names_.reg(0x50,std::uint64_t(block)<<32|std::uint64_t(format)<<48);
    names_.reg(0x51,word(address+16));names_.reg(0x52,word(address+32));names_.reg(0x53,word(address+48));
    const std::size_t bytes=std::size_t(word(address+64)&0x7FFF)*16;
    if(commands+head+bytes>size)return false;
    names_.image(ram.subspan(address+head,bytes));
    return true;
}

void LoadedPortraits::scan(std::span<const std::uint8_t> ram,const std::function<void(const GsTextureNames::Name&,std::vector<std::uint32_t>)>& found) {
    std::unordered_map<std::size_t,std::uint64_t> seen;
    for(std::size_t at=0;at+64<=ram.size();at+=16) {
        std::uint64_t tex0;std::memcpy(&tex0,ram.data()+at+0x30,8);
        if(!is(tex0))continue;
        std::uint32_t entry[16];std::memcpy(entry,ram.data()+at,sizeof entry);
        const std::uint32_t image=entry[14]&ram_mask,palette=entry[15]&ram_mask,image_size=entry[2],palette_size=entry[3];
        if(image_size<128*256 || image_size>128*256+1024 || palette_size<1024 || palette_size>4096 || (image|palette)&15 || !image || !palette
           || image+std::size_t(image_size)>ram.size() || palette+std::size_t(palette_size)>ram.size())continue;
        const auto hash=XXH3_64bits_withSeed(ram.data()+image,image_size,XXH3_64bits(ram.data()+palette,palette_size));
        seen[at]=hash;
        if(const auto before=seen_.find(at);before!=seen_.end() && before->second==hash)continue;
        if(!send(ram,image,image_size,entry[6],0) || !send(ram,palette,palette_size,entry[7],palette_block))continue;
        // The picture and the palette where they were just put, and the palette taken in.
        tex0=(tex0&~(0x3FFFull|0x3FFFull<<37|7ull<<61))|std::uint64_t(palette_block)<<37|1ull<<61;
        names_.reg(0x06,tex0);
        if(const auto name=names_.name(tex0,0);name && name->has_palette)found(*name,names_.pixels(tex0));
    }
    seen_=std::move(seen);
}
