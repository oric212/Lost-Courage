// Where this program's own file lies: its folder holds `game` (the compiled C), and online battles compare the file.
#pragma once
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <filesystem>
#include <stdexcept>
#include <string>

inline std::filesystem::path programPath() {
    // The length is not told beforehand: the buffer grows until the name fits.
    for(std::wstring name(256,L'\0');name.size()<=32768;name.resize(name.size()*2)) {
        const DWORD used=GetModuleFileNameW(nullptr,name.data(),DWORD(name.size()));
        if(used==0)break;
        if(used<name.size()) {name.resize(used);return name;}
    }
    throw std::runtime_error("Windows does not name this program's file");
}
#else
#include <filesystem>

inline std::filesystem::path programPath() {return std::filesystem::read_symlink("/proc/self/exe");}
#endif
