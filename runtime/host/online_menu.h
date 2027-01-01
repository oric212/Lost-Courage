// The in-game menu's "Online battle": one player hosts, the other joins with the host's code (BT2-Recomp's launcher has
// the same page). A battle needs the game fresh from its start on both sides, so Host and Join end the program with a code
// of their own, and what started it (packaged_start.h, tools/run.py) starts it again with BT2_ONLINE=host or join;
// prepareOnlineSession then makes BT2_NET of the settings. The end of a battle leads back to the title screen the same way.
#pragma once
#include "host/menu_host.h"
#include "host/online_start.h"
#include "host/save_screens.h"
#include <functional>
#include <string>

namespace online_menu {
inline MenuScreen connection(MenuHost& host,Settings& s,std::function<void()> changed) {
    MenuScreen screen;screen.title="Connection settings";
    MenuEntry port=menuAction("Port",[&host,&s,changed] {
        host.type("The UDP port, 1 to 65535",std::to_string(s.online_port),"0123456789",5,[&s,changed](std::string text) {
            const unsigned value=text.empty()?0u:unsigned(std::stoul(text));
            if(value>=1 && value<=65535) {s.online_port=value;changed();}
        });
    },"For hosting; the code tells it to the other player. Confirm, then type it.");
    port.value=[&s]{return std::to_string(s.online_port);};
    screen.entries.push_back(port);
    MenuEntry delay=menu_screens::number("Input delay",s.online_delay,0,8,1,"",changed,"The host's counts. Auto fits the connection; raise it if the game halts often.");
    delay.value=[&s]{return s.online_delay?std::to_string(s.online_delay)+(s.online_delay==1?" field":" fields"):std::string("Auto");};
    screen.entries.push_back(delay);
    screen.entries.push_back(menu_screens::toggle("Use UPnP",s.online_upnp,changed,"When hosting: asks your router to let the other player in."));
    return screen;
}

// `start(join)`: the settings are saved and the game starts again for the battle.
inline MenuScreen screen(MenuHost& host,Settings& s,std::function<void()> changed,std::function<void(bool)> start) {
    MenuScreen screen;screen.title="Online battle";
    // The code field, with a code from the clipboard filled in, else the one kept.
    const auto enter=[&host,&s,changed](std::function<void()> then) {
        const auto clip=host.clipboardText();
        host.type("The host's code: paste it (Ctrl+V), then Enter",clipboard::codeIn(clip)?clipboard::pastedInto("",clip,Settings::online_address_characters,253):s.online_address,
                  Settings::online_address_characters,253,[&host,&s,changed,then](std::string text) {
            if(text.empty())return;
            if(!usable(text)) {save_screens::message(host,"This is not a host's code","Copy the whole code from the chat, then try again.");return;}
            s.online_address=std::move(text);changed();
            if(then)then();
        });
    };
    screen.entries.push_back(menuAction("Host a battle",[start]{start(false);},"You are player 1. The game starts again and shows a code to send to your friend."));
    MenuEntry join=menuAction("Join a battle",[&host,&s,start,enter] {
        const auto clip=host.clipboardText();
        const bool copied=clipboard::codeIn(clip) && clipboard::pastedInto("",clip,Settings::online_address_characters,253)!=s.online_address;
        if(copied || !usable(s.online_address.empty()?std::string("-"):s.online_address))enter([start]{start(true);});else start(true);
    },"You are player 2. Copy the host's code from the chat first; the game then starts again.");
    join.value=[&s]{return s.online_address.empty()?std::string():"with "+shown(s.online_address);};
    screen.entries.push_back(join);
    MenuEntry code=menuAction("Host's code",[enter]{enter({});},"Enter or change it without joining yet.");
    code.value=[&s]{return s.online_address.empty()?std::string("none"):shown(s.online_address);};
    screen.entries.push_back(code);
    screen.entries.push_back(menuAction("Connection settings",[&host,&s,changed]{host.menu.open(connection(host,s,changed));},"Port, input delay, UPnP."));
    return screen;
}
}
