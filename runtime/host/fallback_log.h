// Where the original renderer drew because the new one could not (docs/renderer.md): one line each time, in the run's
// messages and, in a player's run, at the end of user/renderer-fallbacks.log, which stays from run to run. Films and black
// screens are not among them: they are the original's always.
#pragma once
#include "host/utf8.h"
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <mutex>
#include <sstream>
#include <string>

namespace fallback_log {
constexpr std::uintmax_t most=256*1024; // Bytes; of a longer file the newer half stays.

inline void add(const std::filesystem::path& file,const std::string& line) {
    std::error_code none;
    if(std::filesystem::file_size(file,none)>most && !none) {
        std::ostringstream all;{std::ifstream in(file,std::ios::binary);all<<in.rdbuf();}
        const auto text=all.str();const auto from=text.find('\n',text.size()/2);
        std::ofstream(file,std::ios::binary|std::ios::trunc)<<(from==std::string::npos?std::string():text.substr(from+1));
    }
    std::ofstream(file,std::ios::binary|std::ios::app)<<line<<'\n';
}
// From any thread. It never stops the game: a file that cannot be written is left as it is.
inline void note(const std::string& what) {
    static std::mutex lock;std::lock_guard hold(lock);
    std::cerr<<"Fallback to the original renderer: "<<what<<std::endl;
    const char* settings=std::getenv("BT2_PLAYER_SETTINGS");
    if(!settings)return;
    try {
        const auto now=std::time(nullptr);std::tm t{};
#ifdef _WIN32
        localtime_s(&t,&now);
#else
        localtime_r(&now,&t);
#endif
        char when[32];std::strftime(when,sizeof when,"%Y-%m-%d %H:%M:%S",&t);
        add(std::filesystem::path(settings).parent_path()/"renderer-fallbacks.log",std::string(when)+"  "+what);
    } catch(const std::exception&) {}
}
}
