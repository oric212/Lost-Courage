// The in-game menu: shown over the dimmed game
// picture while the game stands still. Changes take effect and are saved at once.
#pragma once
#include "host/menu_host.h"
#include "host/online_menu.h"
#include "host/save_screens.h"
#include "host/stall_watchdog.h"
#include <utility>
#include <vector>

enum class OverlayResult {Resume,Title,EndOnline,Quit,Host,Join};

// For the pause test: the menu closes by itself after `close_after_ms`, `keys` are pressed in it meanwhile, and it hands
// back the last picture it drew.
struct OverlayTest {unsigned close_after_ms=0;std::vector<MenuKey> keys;DisplayFrame drawn;};

// Share with Options (and the PS button) close the menu as they opened it.
inline std::function<bool()> closedByItsButtons(HostInput& input) {
    OverlayTrigger again;again.swallow();
    return [&input,again]() mutable {return again.update(input.gamepad(),false);};
}

// An online battle's menu: both games stand still while it is open (`keep_alive`, run every 100 ms, keeps the session
// going and throws when it ends), and it only resumes or ends the battle (EndOnline: the other player is told).
inline OverlayResult runOnlineOverlay(ViewerWindow& window,HostInput& input,const DisplayFrame& picture,const std::function<void()>& keep_alive,OverlayTest* test=nullptr) {
    const stall_watchdog::Paused waiting; // The game stands still for the player (host/stall_watchdog.h).
    MenuHost host(window,input);
    if(test) {host.close_after_ms=test->close_after_ms;host.test_keys=test->keys;}
    OverlayResult result=OverlayResult::Resume;
    MenuScreen main;main.title="Paused (online battle)";
    main.entries.push_back(menuAction("Resume",[&]{host.finished=true;},"The other player's game waits meanwhile."));
    main.entries.push_back(menuAction("End online battle",[&] {
        MenuScreen screen;screen.title="End the online battle?";
        screen.entries.push_back(menuAction("No, go back",[&host]{host.menu.close();}));
        screen.entries.push_back(menuAction("Yes",[&host,&result]{result=OverlayResult::EndOnline;host.finished=true;},"The other player is told, and you return to the title screen."));
        host.menu.open(std::move(screen));
    },"Back to the title screen; the other player is told."));
    host.menu.open(std::move(main));
    host.menu.on_leave_root=[&]{host.finished=true;}; // Back resumes.
    host.close_when=closedByItsButtons(input);
    host.every(100,keep_alive);
    if(!host.run("Lost Courage - paused",&picture))return OverlayResult::EndOnline; // The window closed: leave the battle.
    return result;
}

// The menu opens on the settings, on the tab and the row it was left at: a value is changed with left and right, a tab with
// L1 and R1. Under every tab: Resume, Online battle, Title screen, Quit game. Circle on it resumes. `applied` runs after every change,
// after the settings were saved. `pack`: the HD texture pack's name for the setting (menu_screens::graphicsTab). `saves`: for
// Import save and Export save; without a card they are not there.
inline OverlayResult runOverlay(Settings& settings,const std::string& settings_path,ViewerWindow& window,HostInput& input,const DisplayFrame& picture,
                                const std::function<void()>& applied,std::function<std::optional<std::string>()> pack,const save_screens::Places& saves,OverlayTest* test=nullptr) {
    const stall_watchdog::Paused waiting; // The game stands still for the player (host/stall_watchdog.h).
    MenuHost host(window,input);
    if(test) {host.close_after_ms=test->close_after_ms;host.test_keys=test->keys;}
    OverlayResult result=OverlayResult::Resume;
    bool told=false; // Once for each time the menu is open.
    const std::function<void()> changed=[&] {
        const auto wrong=settings.save(settings_path);
        applied();
        if(wrong.empty())return;
        std::fprintf(stderr,"Settings not saved. %s\n",wrong.c_str());
        if(std::exchange(told,true))return;
        host.later([&host,wrong,settings_path] {
            save_screens::message(host,"Settings not saved","What you change counts until you close the game. "+wrong+" The file: "+save_screens::whole(settings_path));
        });
    };
    const auto confirmed=[&](const char* title,OverlayResult chosen) {
        MenuScreen screen;screen.title=title;
        screen.entries.push_back(menuAction("No, go back",[&host]{host.menu.close();}));
        screen.entries.push_back(menuAction("Yes",[&host,&result,chosen]{result=chosen;host.finished=true;},"The game saves by itself between its screens; what came after that is lost."));
        host.menu.open(std::move(screen));
    };
    const auto online=[&](bool join) { // The battle's start reads the settings from their file.
        if(const auto wrong=settings.save(settings_path);!wrong.empty()) {save_screens::message(host,"Settings not saved",wrong);return;}
        result=join?OverlayResult::Join:OverlayResult::Host;host.finished=true;
    };
    const std::vector<MenuEntry> actions{
        menuAction("Resume",[&]{host.finished=true;}),
        menuAction("Online battle",[&]{host.menu.open(online_menu::screen(host,settings,changed,online));},"Fight a friend on another PC. What came after the last save is lost."),
        menuAction("Title screen",[&]{confirmed("Return to the title screen?",OverlayResult::Title);},"Starts the game again; the logos and films pass in fast forward."),
        menuAction("Quit game",[&]{confirmed("Quit the game?",OverlayResult::Quit);}),
    };
    std::vector<MenuEntry> save_entries;
    if(!saves.card.empty())save_entries=save_screens::entries(host,saves,[&]{result=OverlayResult::Title;host.finished=true;});
    static unsigned last_tab=0,last_row=0;
    host.menu.open(menu_screens::settingsTabs(host,settings,"Paused",changed,actions,std::move(pack),last_tab,save_entries));
    host.menu.highlight(last_row);
    host.menu.on_leave_root=[&]{host.finished=true;}; // Back resumes.
    host.close_when=closedByItsButtons(input);
    const bool open=host.run("Lost Courage - paused",&picture);
    {
        const auto& left=host.menu.first();
        last_tab=left.tab;last_row=left.entries[left.highlighted].card?0:left.highlighted;
    }
    if(test)test->drawn=host.last_drawn;
    if(!open)return OverlayResult::Quit;
    return result;
}
