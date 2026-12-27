// The in-game menu's Import save and Export save (Game tab; host/save_files.h): a list of the save files found, to choose
// from with the controller, and the system's own file window for any other.
#pragma once
#include "host/flight_recorder.h"
#include "host/menu_host.h"
#include "host/save_files.h"
#ifdef _WIN32
#include <windows.h>
#include <commdlg.h>
#include <shlobj.h>
#else
#include "linux/desktop.h"
#endif

namespace save_screens {
// `card`: the memory card folder the game plays with; `saves`: where exports and backups go (saves/, beside the cards).
struct Places {std::filesystem::path card,saves;};

#ifdef _WIN32
inline std::filesystem::path known(const KNOWNFOLDERID& id) {
    PWSTR text=nullptr;std::filesystem::path path;
    if(SUCCEEDED(SHGetKnownFolderPath(id,0,nullptr,&text)))path=text;
    CoTaskMemFree(text);return path;
}
inline std::filesystem::path downloads() {return known(FOLDERID_Downloads);}
// The usual folders of PCSX2's memory cards.
inline std::vector<std::filesystem::path> emulatorCards() {
    const auto documents=known(FOLDERID_Documents);
    return documents.empty()?std::vector<std::filesystem::path>{}:std::vector{documents/"PCSX2"/"memcards"};
}
#else
inline std::filesystem::path downloads() {return desktop::downloads();}
inline std::vector<std::filesystem::path> emulatorCards() {
    std::vector<std::filesystem::path> all;
    const char* const home=std::getenv("HOME");
    if(const char* const config=std::getenv("XDG_CONFIG_HOME");config && *config)all.push_back(std::filesystem::path(config)/"PCSX2/memcards");
    else if(home)all.push_back(std::filesystem::path(home)/".config/PCSX2/memcards");
    if(home)all.push_back(std::filesystem::path(home)/".var/app/net.pcsx2.PCSX2/config/PCSX2/memcards"); // As a Flatpak.
    return all;
}
#endif
// Where the list looks: our own folder, the downloads, and PCSX2's.
inline std::vector<std::filesystem::path> folders(const Places& places) {
    std::vector<std::filesystem::path> all{places.saves};
    if(const auto p=downloads();!p.empty())all.push_back(p);
    for(const auto& p:emulatorCards())all.push_back(p);
    return all;
}
inline std::string name(const std::filesystem::path& path) {return FlightRecorder::pathText(path.filename());}
inline std::string whole(std::filesystem::path path) {return FlightRecorder::pathText(path.make_preferred());} // For the player.

inline void message(MenuHost& host,std::string title,std::string text) {
    MenuScreen screen;screen.title=std::move(title);
    screen.entries.push_back(menuAction("Back",[&host]{host.menu.close();},std::move(text)));
    host.menu.open(std::move(screen));
}
#ifdef _WIN32
// Windows' file window; empty when the player closed it. Its folder is not kept as the program's.
inline std::filesystem::path browse(HWND owner,const std::filesystem::path& start) {
    wchar_t file[4096]{};OPENFILENAMEW ask{};ask.lStructSize=sizeof ask;ask.hwndOwner=owner;ask.lpstrFile=file;ask.nMaxFile=DWORD(std::size(file));
    ask.lpstrFilter=L"PS2 saves (*.ps2, *.cbs, *.psu)\0*.ps2;*.cbs;*.psu\0";ask.lpstrInitialDir=start.c_str();ask.lpstrTitle=L"Import save";
    ask.Flags=OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR|OFN_HIDEREADONLY;
    return GetOpenFileNameW(&ask)?std::filesystem::path(file):std::filesystem::path();
}
#else
inline std::filesystem::path browse(void* window,const std::filesystem::path& start) {
    return desktop::chooseFile(window,start,"PS2 saves (*.ps2, *.cbs, *.psu)","ps2;cbs;psu");
}
#endif
// The file is read and checked before the question, so that a Yes only has to write. `imported` runs after it: the game
// must start again, since it would write its own state over the save.
inline void ask(MenuHost& host,const Places& places,const std::filesystem::path& file,std::function<void()> imported) {
    save_files::Save save;
    try {save=save_files::read(file);} catch(const std::exception& e) {message(host,"Not imported",e.what());return;}
    MenuScreen screen;screen.title="Import this save?";
    screen.entries.push_back(menuAction("No, go back",[&host]{host.menu.close();},name(file)));
    screen.entries.push_back(menuAction("Yes",[&host,places,save,imported] {
        try {
            const auto backup=save_files::importTo(places.card,save,places.saves);
            std::fprintf(stderr,"Save imported; the one before it: %s\n",backup.empty()?"none":FlightRecorder::pathText(backup).c_str());
        } catch(const std::exception& e) {message(host,"Not imported",e.what());return;}
        imported();
    },"The save you have now is kept as a file in the saves folder. The game then starts again with the imported one."));
    host.menu.open(std::move(screen));
}
inline MenuScreen importScreen(MenuHost& host,const Places& places,std::function<void()> imported) {
    MenuScreen screen;screen.title="Import save";
    std::vector<std::filesystem::path> files; // Without the list there is still the file window.
    try {files=save_files::find(folders(places),12);} catch(const std::exception& e) {std::fprintf(stderr,"Import save: no list of files: %s\n",e.what());}
    for(const auto& file:files)
        screen.entries.push_back(menuAction(name(file),[&host,places,file,imported]{ask(host,places,file,imported);},"In "+whole(file.parent_path())));
    screen.entries.push_back(menuAction("Another file...",[&host,places,imported] {
        std::filesystem::path file;
        try {file=browse(host.window().handle(),places.saves);} catch(const std::exception& e) {message(host,"Not imported",e.what());return;}
        if(!file.empty())ask(host,places,file,imported);
    },std::string(files.empty()?"No save files found in the saves folder or the downloads. ":"")+"Opens a file window. Reads .ps2 memory cards of PCSX2, .cbs and .psu."));
    return screen;
}
// The two entries of the Game tab.
inline std::vector<MenuEntry> entries(MenuHost& host,const Places& places,std::function<void()> imported) {
    return {
        menuAction("Import save",[&host,places,imported]{host.menu.open(importScreen(host,places,imported));},"From a PCSX2 memory card (.ps2), .cbs or .psu file."),
        menuAction("Export save",[&host,places] {
            try {
                const auto file=save_files::exportFrom(places.card,places.saves);
                std::fprintf(stderr,"Save exported: %s\n",FlightRecorder::pathText(file).c_str());
                message(host,"Save exported",whole(file));
            } catch(const std::exception& e) {message(host,"Not exported",e.what());}
        },"Your save as a .psu file in the saves folder, for PCSX2 or another computer."),
    };
}
}
