#include "services/whole_file.h"
#include <cerrno>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <system_error>
#include <thread>
#include <utility>
#ifdef _WIN32
#include <io.h>
#else
#include <fcntl.h>
#include <unistd.h>
#endif

namespace fs=std::filesystem;
namespace whole_file {
namespace {
std::FILE* openNew(const fs::path& path) {
#ifdef _WIN32
    std::FILE* file=nullptr;
    return _wfopen_s(&file,path.c_str(),L"wbN")?nullptr:file; // N: programs started from here do not hold it.
#else
    return std::fopen(path.c_str(),"wbe");
#endif
}
bool toDisk(std::FILE* file) {
#ifdef _WIN32
    return !_commit(_fileno(file)); // FlushFileBuffers.
#else
    return !fsync(fileno(file));
#endif
}
std::string why(const char* what,int code) {return std::string(what)+" ("+std::generic_category().message(code)+").";}

// The new file under its temporary name, closed and checked.
std::string writeFresh(const fs::path& temporary,std::span<const std::uint8_t> data,bool to_disk) {
    std::FILE* const out=openNew(temporary);
    if(!out)return why("The file cannot be written",errno);
    errno=0;
    bool good=std::fwrite(data.data(),1,data.size(),out)==data.size() && !std::fflush(out) && (!to_disk || toDisk(out));
    int code=errno;
    if(std::fclose(out) && good) {good=false;code=errno;} // Also closed after an error.
    if(good)return {};
    std::error_code error;fs::remove(temporary,error);
    return why("The file cannot be written",code);
}
// It takes the old one's place. A virus scanner or a program that copies the folder may hold the old one for a moment.
std::string replace(const fs::path& temporary,const fs::path& file,bool keep,bool to_disk,[[maybe_unused]] unsigned tries) {
    std::error_code error;
    if(keep && fs::is_regular_file(file,error) && fs::file_size(file,error)) {
        // A second name for the old file, so that there is a whole file under its own name at every moment.
        auto old=file;old+=backup;
        fs::remove(old,error);
        fs::create_hard_link(file,old,error);
        if(error)fs::copy_file(file,old,fs::copy_options::overwrite_existing,error); // A disk without them (exFAT).
    }
    fs::rename(temporary,file,error);
#ifdef _WIN32
    for(;error && tries;--tries) {std::this_thread::sleep_for(std::chrono::milliseconds(10));fs::rename(temporary,file,error);}
#else
    if(const int folder=!error && to_disk?::open(file.has_parent_path()?file.parent_path().c_str():".",O_RDONLY|O_DIRECTORY|O_CLOEXEC):-1;folder>=0) {
        fsync(folder);::close(folder); // The new name too.
    }
#endif
    if(!error)return {};
    const auto reason=error.message();
    fs::remove(temporary,error);
    return "The file cannot be replaced ("+reason+").";
}

struct Later {
    std::thread thread;std::string failure;
    void wait() {if(thread.joinable())thread.join();}
    ~Later() {wait();}
} later;
}

std::string write(const fs::path& file,std::span<const std::uint8_t> data,Way way) {
    auto temporary=file;temporary+=fresh;
    auto wrong=writeFresh(temporary,data,way.to_disk);
    return wrong.empty()?replace(temporary,file,way.keep,way.to_disk,5):wrong;
}

std::string writeLater(const fs::path& file,std::span<const std::uint8_t> data,bool keep) {
    finish();
#ifdef _WIN32
    // A write-protected one cannot be replaced (on Linux it can): told now, not at the next save.
    if(std::error_code error;fs::exists(file,error) && (fs::status(file,error).permissions()&fs::perms::owner_write)==fs::perms::none)return "The file is write-protected.";
#endif
    auto temporary=file;temporary+=fresh;
    if(auto wrong=writeFresh(temporary,data,false);!wrong.empty())return wrong;
    later.thread=std::thread([temporary,file,keep] {
        // Opened anew: what is flushed is the file, not what one opening wrote.
#ifdef _WIN32
        std::FILE* out=nullptr;_wfopen_s(&out,temporary.c_str(),L"r+bN");
#else
        std::FILE* const out=std::fopen(temporary.c_str(),"r+be");
#endif
        if(out) {toDisk(out);std::fclose(out);}
        later.failure=replace(temporary,file,keep,true,200);
        if(!later.failure.empty())std::fprintf(stderr,"%s\n",later.failure.c_str());
    });
    return {};
}
void finish() {later.wait();}
std::string takeFailure() {finish();return std::exchange(later.failure,{});}
}
