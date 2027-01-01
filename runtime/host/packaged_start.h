// A release's folder (tools/build/package.py): the program with `game` beside it, and the player's folders. Started by
// itself it needs no Python: it finds the disc image, memory card and texture pack, and starts itself again with them, so
// that a crash is still told and the menu's "Title screen" can begin anew. In a checkout tools/run.py --play does this, with
// the same rules (tools/player_folders.py).
#pragma once
#include "ee/guest_image.h"
#include "host/environment.h"
#include "host/player_session.h"
#include "host/program_path.h"
#include "host/stop_reasons.h"
#include "host/utf8.h"
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <fstream>
#include <optional>
#include <string>
#include <tuple>
#include <vector>
#ifndef _WIN32
#include "linux/desktop.h"
#include <cerrno>
#include <csignal>
#include <fcntl.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace packaged_start {
namespace fs=std::filesystem;

inline bool here() {
    std::error_code error;
    return fs::is_regular_file(fs::path(programPath()).parent_path()/"game"/"game.txt",error);
}

// On Windows a box, in a terminal a line; on Linux both, as nobody may see the terminal.
inline int say(const std::string& text,bool terminal) {
#ifdef _WIN32
    if(!terminal) {MessageBoxW(nullptr,wideFromUtf8(text).c_str(),L"Lost Courage",MB_OK|MB_ICONERROR);return 1;}
#endif
    std::fprintf(stderr,"%s\n",text.c_str());
#ifndef _WIN32
    if(!terminal)desktop::tell("Lost Courage",text);
#endif
    return 1;
}

inline std::vector<fs::path> entries(const fs::path& folder) {
    std::vector<fs::path> found;std::error_code error;
    for(fs::directory_iterator at(folder,error),end;!error && at!=end;at.increment(error))found.push_back(at->path());
    std::sort(found.begin(),found.end());
    return found;
}
inline bool isFolder(const fs::path& path) {std::error_code error;return fs::is_directory(path,error);}

inline std::string setting(const fs::path& file,const std::string& name) {
    std::ifstream in(file,std::ios::binary);
    const auto trimmed=[](std::string text) {
        const auto from=text.find_first_not_of(" \t\r");
        return from==std::string::npos?std::string():text.substr(from,text.find_last_not_of(" \t\r")-from+1);
    };
    std::string value; // A later line counts, as in the program.
    for(std::string line;std::getline(in,line);)
        if(const auto equals=line.find('=');equals!=std::string::npos && trimmed(line.substr(0,equals))==name)value=trimmed(line.substr(equals+1));
    return value;
}

// The game's disc image: the one the settings name first. Throws what the player can do.
inline fs::path disc(const fs::path& data,const fs::path& settings) {
    const auto chosen=setting(settings,"disc");
    std::vector<fs::path> images;std::string others,refused;
    for(const auto& file:entries(data)) {
        auto ending=utf8(file.extension());
        for(auto& c:ending)c=char(std::tolower(static_cast<unsigned char>(c)));
        if(ending==".iso")images.push_back(file);
        for(const char* other:{".bin",".cue",".chd",".cso",".zso",".gz",".zip",".7z",".rar"})
            if(ending==other)others+=(others.empty()?"":", ")+utf8(file.filename());
    }
    std::stable_partition(images.begin(),images.end(),[&](const auto& image){return utf8(image.filename())==chosen;});
    for(const auto& image:images) {
        try {gameExecutableFromDisc(image.string());return image;}
        catch(const std::exception& error) {
            const std::string why=error.what();
            refused+="\n  "+utf8(image.filename())+": "+(why.starts_with("This disc image")?why:"not a disc image, or a damaged one ("+why+")");
        }
    }
    if(!refused.empty())throw std::runtime_error("None of the disc images is the game's USA version (SLUS-21441):"+refused+"\n\nPut the right .iso into "+utf8(data));
    throw std::runtime_error("No disc image. Put the .iso of your own copy of the game (USA, SLUS-21441) into\n"+utf8(data)+
        (others.empty()?"":"\n\nIt has to be an .iso. Found there: "+others));
}

// The memory card's folder: the settings' one. The first time the best in `saves` (with the game's save first, then
// "Card 1", "Card 2", ...), else a new one; the settings name it from then on.
inline fs::path card(const fs::path& saves,const fs::path& settings) {
    auto name=setting(settings,"memory_card");
    if(name.empty() || name=="." || name==".." || name.find_first_of("/\\:*?\"<>|")!=std::string::npos) {
        const auto likely=[](const fs::path& card) {
            const auto text=utf8(card.filename());
            const bool numbered=text.size()>5 && text.size()<12 && text.starts_with("Card ") && std::all_of(text.begin()+5,text.end(),[](char c){return c>='0' && c<='9';});
            const bool save=isFolder(card/"BASLUS-21441DBZT2") || isFolder(card/"BASLUS-21441DBZT2.bt2-old"); // The second: an import cut short.
            return std::make_tuple(!save,!numbered,numbered?std::stoi(text.substr(5)):0,text);
        };
        auto cards=entries(saves);
        std::erase_if(cards,[](const auto& card){return !isFolder(card) || card.extension()==".part";});
        const auto best=std::min_element(cards.begin(),cards.end(),[&](const auto& a,const auto& b){return likely(a)<likely(b);});
        name=best==cards.end()?"Card 1":utf8(best->filename());
        std::string text;
        {std::ifstream in(settings,std::ios::binary);text.assign(std::istreambuf_iterator<char>(in),{});}
        if(!text.empty() && text.back()!='\n')text+='\n';
        std::ofstream(settings,std::ios::binary)<<text<<"memory_card = "<<name<<'\n';
    }
    const auto folder=saves/pathFromUtf8(name);
    fs::create_directories(folder);
    return folder;
}

// The first HD texture pack: a folder with a `replacements` folder, however deep its archive put it; else any folder.
inline std::optional<fs::path> texturePack(const fs::path& textures) {
    std::vector<fs::path> level{textures};
    for(unsigned deep=0;deep<4;++deep) {
        std::vector<fs::path> next;
        for(const auto& folder:level) {
            if(isFolder(folder/"replacements"))return folder;
            for(const auto& inside:entries(folder))if(isFolder(inside))next.push_back(inside);
        }
        level=std::move(next);
    }
    for(const auto& folder:entries(textures))if(isFolder(folder))return folder;
    return std::nullopt;
}

// Runs this program with its two arguments, its messages in `log`; its exit code (Linux: minus the signal that ended it).
inline std::int64_t run(const fs::path& report,const fs::path& disc,const fs::path& log) {
    const auto program=fs::path(programPath());
#ifdef _WIN32
    SECURITY_ATTRIBUTES inherit{sizeof inherit,nullptr,TRUE};
    const HANDLE file=CreateFileW(log.c_str(),GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,&inherit,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(file==INVALID_HANDLE_VALUE)throw std::runtime_error("This folder cannot be written to: "+utf8(log.parent_path())+"\nMove the game to another folder, such as Documents or Games.");
    STARTUPINFOW startup{};startup.cb=sizeof startup;startup.dwFlags=STARTF_USESTDHANDLES;startup.hStdOutput=startup.hStdError=file;
    PROCESS_INFORMATION process{};
    std::wstring command=L"\""+program.wstring()+L"\" \""+report.wstring()+L"\" \""+disc.wstring()+L"\"";
    const bool started=CreateProcessW(program.c_str(),command.data(),nullptr,nullptr,TRUE,0,nullptr,program.parent_path().c_str(),&startup,&process);
    CloseHandle(file);
    if(!started)throw std::runtime_error("Windows did not start the game (error "+std::to_string(GetLastError())+").");
    WaitForSingleObject(process.hProcess,INFINITE);
    DWORD code=1;GetExitCodeProcess(process.hProcess,&code);
    CloseHandle(process.hThread);CloseHandle(process.hProcess);
    return code;
#else
    const int file=open(log.c_str(),O_WRONLY|O_CREAT|O_TRUNC|O_CLOEXEC,0644);
    if(file<0)throw std::runtime_error("This folder cannot be written to: "+utf8(log.parent_path())+"\nMove the game into your home folder.");
    const pid_t child=fork();
    if(child==0) {
        dup2(file,1);dup2(file,2);
        execl(program.c_str(),program.c_str(),report.c_str(),disc.c_str(),static_cast<char*>(nullptr));
        _exit(127);
    }
    close(file);
    int status=0;
    if(child<0)throw std::runtime_error("The system did not start the game.");
    while(waitpid(child,&status,0)<0 && errno==EINTR) {}
    return WIFSIGNALED(status)?-WTERMSIG(status):WEXITSTATUS(status);
#endif
}

// What the run's end means, in plain words, with its last two messages of a failure.
inline std::string stopped(std::int64_t code,const fs::path& log) {
    std::string text="The game stopped (code "+std::to_string(code)+").";
    if(code==stop_reasons::aborted_exit_code)text="The game stopped on an internal error.";
    if(code==stop_reasons::device_lost_exit_code)text="The graphics card stopped answering. Try a lower resolution or no HD textures (Graphics), or a newer driver.";
    if(code==stop_reasons::stalled_exit_code)text="The game stopped making progress and was ended.";
    if(code<0 || code==0xC0000005)text="The game crashed.";
    std::vector<std::string> last;std::ifstream in(log);
    for(std::string line;std::getline(in,line);)
        if(line.find("failed")!=std::string::npos || line.find("rror")!=std::string::npos)last.push_back(line);
    for(std::size_t n=last.size()>2?last.size()-2:0;n<last.size();++n)text+="\n"+last[n];
    return text+"\n\nAll its messages: "+utf8(log);
}

inline int play(bool terminal) {
    const auto home=fs::path(programPath()).parent_path();
    const auto data=home/"data",saves=home/"saves",user=home/"user",settings=user/"settings",log=user/"last-run.log",report=user/"last-run.json";
    try {
        std::error_code error;
        for(const auto& folder:{data/"textures",saves,user})
            if(fs::create_directories(folder,error);error)
                throw std::runtime_error("The folder "+utf8(folder)+" cannot be made.\nMove the game to another folder, such as Documents or Games.");
        if(!fs::exists(settings))std::ofstream{settings};
        const auto image=disc(data,settings);
        const auto put=[](const char* name,const fs::path& value){if(!std::getenv(name))setVariable(name,utf8(value).c_str());}; // One set by hand stays.
        put("BT2_GPU_GS","on");put("BT2_HOST_INPUT","1");put("BT2_VIEWER","1");
        if(!std::getenv("BT2_SILENT"))put("BT2_AUDIO_DEVICE","1"); // BT2_SILENT (tests): no sound at all.
        put("BT2_PLAYER_SETTINGS",settings);put("BT2_CARD_FOLDER",card(saves,settings));
        if(const auto pack=texturePack(data/"textures"))put("BT2_TEXTURE_PACK",*pack);
        std::int64_t code;
        for(;;) {
            code=run(report,image,log);
            const bool online=std::getenv("BT2_ONLINE") || std::getenv("BT2_NET");
            const bool left=code==PlayerSession::left_online_exit_code || code==PlayerSession::online_ended_exit_code;
            const bool host=code==PlayerSession::host_online_exit_code,join=code==PlayerSession::join_online_exit_code;
            if(code!=PlayerSession::title_exit_code && !host && !join && !(online && code!=0))break;
            if(online && !left)say(stopped(code,log),terminal); // The battle could not start or broke: the game alone goes on.
            setVariable("BT2_NET",nullptr);
            setVariable("BT2_ONLINE",host?"host":join?"join":nullptr); // host/online_menu.h.
            setVariable("BT2_QUICK_TITLE","1");
        }
        for(const char* end:{"",".ee.bin",".iop.bin"})fs::remove(fs::path(report)+=end,error); // For the developers' comparisons only.
        if(code==0)return 0;
        say(stopped(code,log),terminal);
        return int(code);
    } catch(const std::exception& error) {return say(error.what(),terminal);}
}
}
