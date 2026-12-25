// Text and paths as UTF-8 strings: what the settings file stores and the menus draw, so that a
// folder whose name is not in the system's code page still works.
#pragma once
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif
#include <filesystem>
#include <string>
#include <string_view>

inline std::filesystem::path pathFromUtf8(const std::string& text) {return std::filesystem::path(std::u8string(text.begin(),text.end()));}
inline std::string utf8(const std::filesystem::path& path) {const auto text=path.u8string();return std::string(text.begin(),text.end());}
#ifdef _WIN32
// For the system's wide-character calls. Bytes that are not UTF-8 become replacement characters.
inline std::wstring wideFromUtf8(const std::string& text) {
    if(text.empty())return {};
    std::wstring wide(std::size_t(MultiByteToWideChar(CP_UTF8,0,text.data(),int(text.size()),nullptr,0)),L'\0');
    MultiByteToWideChar(CP_UTF8,0,text.data(),int(text.size()),wide.data(),int(wide.size()));
    return wide;
}
#endif

// The characters of a UTF-8 text; a byte that is not UTF-8 becomes the replacement character.
inline std::u32string charactersOf(std::string_view text) {
    std::u32string out;
    for(std::size_t at=0;at<text.size();) {
        const auto byte=[&](std::size_t n){return n<text.size()?static_cast<unsigned char>(text[n]):0u;};
        const unsigned first=byte(at),more=first<0x80?0:first>=0xC2 && first<0xE0?1:first>=0xE0 && first<0xF0?2:first>=0xF0 && first<0xF5?3:4;
        char32_t c=more?first&(0x3Fu>>more):first;bool good=more<4;
        for(unsigned n=1;good && n<=more;++n) {good=(byte(at+n)&0xC0)==0x80;c=c<<6|(byte(at+n)&0x3F);}
        if(good && ((more==2 && c<0x800) || (more==3 && c<0x10000) || c>0x10FFFF || (c>=0xD800 && c<0xE000)))good=false;
        out+=good?c:U'\uFFFD';at+=good?more+1:1;
    }
    return out;
}
