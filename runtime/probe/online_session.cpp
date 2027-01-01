#include "host/environment.h"
#include "host/program_path.h"
#include "online_session.h"
#include "native/game_block.h"
#include "ee/ee_runtime.h"
#include "host/live_settings.h"
#include "host/connection_code.h"
#include "host/frame_pacer.h"
#include "host/menu_host.h"
#include "host/net_lockstep.h"
#include "host/stall_watchdog.h"
#include "host/online_screens.h"
#include "host/online_start.h"
#include "host/player_session.h"
#include "host/settings.h"
#include "host/upnp_port.h"
#include "services/devices/pad_script.h"
#include <algorithm>
#include <array>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <memory>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#ifndef _WIN32
#include <unistd.h>
#endif

namespace {
struct Online {
    std::unique_ptr<LockstepTransport> transport;
    std::unique_ptr<Lockstep> session;
    std::unique_ptr<UpnpPort> upnp;
    std::array<PadInput,2> ports{};
    PlayerSession* player=nullptr;FramePacer* pacer=nullptr;ViewerWindow* window=nullptr; // The window: a player's run, not a test without one.
    unsigned fields=0;
    std::string ended_held; // The session ended while Windows held the game's thread (ViewerWindow::while_held): why.
    std::uint64_t fight_frames=0;unsigned fight_seen=0;bool fighting=false; // The fight frames at the last check, the field a fight last ran.
    ~Online() {
        if(session)
            std::cerr<<std::dec<<"Online session: "<<session->fieldsPlayed()<<" fields at an input delay of "<<session->delay()<<", "
                     <<session->checksCompared()<<" drift checks alike; waited for the other player on "<<session->waits()<<" fields ("
                     <<session->waitedSeconds()<<" s); round trip "<<int(session->roundTripMs())<<" ms."<<std::endl;
        session.reset(); // Tells the other player, while the transport is still open.
        upnp.reset();    // Closes the port on the router.
    }
} online;

void setSwitch(const char* name,const char* value) {
    if(!setVariable(name,value))
        throw std::runtime_error(std::string("Online session: cannot set ")+name);
}

// The program ends now: its window goes at once, and what still stops it after five seconds (the graphics device's end can
// wait forever) is cut off, so that no window and no program stay behind.
void endSurely() {
    if(online.upnp)online.upnp->close(); // At once: what still ends may take its time.
    if(!online.window)return;
#ifdef _WIN32
    online.window->setVisible(false);
#endif
    std::thread([] {
        std::this_thread::sleep_for(std::chrono::seconds(5));
        UpnpPort::closeAll(std::chrono::seconds(5)); // Still asking the router.
        std::fputs("Online battle: the program did not end by itself\n",stderr);std::fflush(stderr);
#ifdef _WIN32
        TerminateProcess(GetCurrentProcess(),PlayerSession::online_ended_exit_code);
#else
        _exit(PlayerSession::online_ended_exit_code);
#endif
    }).detach();
}

// The session ended under a player's game: the reason goes to the run's messages and on a screen of its own, then the
// program ends. Before, the end was thrown through the running game: the window was held open frozen until closed, and the
// shutdown that followed could wait forever on the graphics device (the user, 2026-11-12: the game stuck after the other
// player left); then the reason was a line in the corner for two seconds.
[[noreturn]] void endForPlayer(const std::string& reason) {
    std::cerr<<"Online battle ended: "<<reason<<std::endl;
    if(online.upnp)online.upnp->close(); // The screen that says why stays for ten seconds.
    if(!online.window)std::exit(PlayerSession::online_ended_exit_code);
    switch(online.session->ending()) {
    case Lockstep::Ending::Left: online.player->endOnline("The other player left the battle","They ended it or closed their game.");
    case Lockstep::Ending::Silent: online.player->endOnline("The connection to the other player was lost",online.session->fieldsPlayed()>online.session->delay()?
        "Nothing came through for 5 seconds: a network failed, or their game stopped.":"Their game did not start: it stopped, or a network failed.");
    case Lockstep::Ending::Apart: online.player->endOnline("The two games no longer matched","A fault of the game, not of a player. Start a new battle.");
    default: online.player->endOnline("The online battle stopped",reason);
    }
}
// Nothing may be thrown through a window's loop: what ended the session there is thrown at the next step.
void throwHeld() {if(!online.ended_held.empty())throw std::runtime_error(std::exchange(online.ended_held,{}));}
// Runs a session step; in a player's game the session's end ends the game (endForPlayer), in a tool run it is thrown.
template<class Step> auto sessionStep(Step step) {
    try {throwHeld();return step();}
    catch(const std::runtime_error& error) {
        if(!online.player || !std::string_view(error.what()).starts_with("Online session: "))throw;
        endForPlayer(error.what());
    }
}

// This side as the internet sees it: STUN and IPv6 on the session's socket; the router's UPnP answer for IPv4 when STUN
// found nothing.
std::vector<connection_code::Address> internetAddresses(unsigned port) {
    auto found=online.transport->publicAddresses();
    const bool v4=std::any_of(found.begin(),found.end(),[](const auto& a){return a.address.find(':')==std::string::npos;});
    if(!v4 && online.upnp && online.upnp->state()==UpnpPort::State::Opened && !online.upnp->externalAddress().empty())
        found.insert(found.begin(),connection_code::Address{online.upnp->externalAddress(),std::uint16_t(port)});
    return found;
}

// A player's window while connecting (host/online_screens.h): what is awaited, and Cancel (or Back) to end the
// program. No port has to be open: the host's code is copied by itself (the user: make the code copyable), the
// joiner's reply code too, and the host's game watches the clipboard for that reply, then sends to the joiner's address
// until the joiner is heard (hole punching: the host's router and firewall then let the joiner in). Confirm on a code,
// or Ctrl+C, copies it again.
void waitInWindow(ViewerWindow& window,HostInput& input,const LockstepAddress& address) {
    using namespace std::chrono_literals;
    MenuHost host(window,input);
    { // The logo, when there is one next to the program (host/logo_image.h).
        host.setLogo(programPath().parent_path()/"assets"/"logo.png");
    }
    const auto start=std::chrono::steady_clock::now();
    const auto cancel=[&host]{host.finished=true;};
    const std::string home=address.host?UpnpPort::localAddress():std::string();
    std::string copied,auto_copied,punched;std::chrono::steady_clock::time_point punched_at{};
    bool connected=false,late=false,no_reply=false;
    const auto hosting=[&] {
        online_screens::Hosting h;h.port=address.port;h.home_address=home;h.replied=!punched.empty();h.copied=copied;
        h.replied_seconds=unsigned(std::chrono::duration_cast<std::chrono::seconds>(std::chrono::steady_clock::now()-punched_at).count());h.no_reply=no_reply;
        h.internet=internetAddresses(address.port);h.finding=online.transport->findingAddresses();
        return h;
    };
    const auto joining=[&] {
        online_screens::Joining j;j.host=address.targets;j.late=late;j.copied=copied;
        j.finding=online.transport->findingAddresses();
        if(const auto mine=online_screens::reachableOnly(internetAddresses(address.port));!j.finding && !mine.empty())j.reply=connection_code::make(mine).value_or("");
        return j;
    };
    // The code this side gives: the host's code, or the joiner's reply code when the host is on the internet.
    const auto toGive=[&]()->std::optional<std::string> {
        if(address.host)return online_screens::codeToGive(hosting());
        const auto j=joining();
        if(!online_screens::needsReply(j) || j.reply.empty())return std::nullopt;
        return j.reply;
    };
    std::function<bool(const std::string&)> copy;
    // Host: the joiner's reply code starts the punch; a later one replaces it. It comes from the reply field (Ctrl+V on the
    // screen, or Confirm on its line, opens it with the clipboard's code pasted in; Enter takes it), or by itself from
    // the clipboard, checked twice a second. `asked`: the player gave it, so the screen says when it is no reply code.
    // This side's own code (still on the clipboard) is not a reply.
    const auto replyIn=[&](const std::string& text)->std::optional<std::pair<std::string,std::vector<connection_code::Address>>> {
        const auto found=clipboard::codeIn(text);
        if(!found)return std::nullopt;
        auto reply=online_screens::reachableOnly(connection_code::readAll(*found));
        const auto own=internetAddresses(address.port);
        const bool mine=std::any_of(reply.begin(),reply.end(),[&](const auto& r){
            return std::any_of(own.begin(),own.end(),[&](const auto& o){return o.address==r.address && o.port==r.port;});});
        if(reply.empty() || mine)return std::nullopt;
        return std::make_pair(*found,std::move(reply));
    };
    const auto takeReply=[&](const std::string& text,bool asked) {
        const auto reply=replyIn(text);
        if(!reply) {if(asked)no_reply=true;return;}
        no_reply=false;
        std::string key; // The addresses, not the text (a pasted code may differ in case).
        for(const auto& r:reply->second)key+=r.address+":"+std::to_string(r.port)+(r.changes_port?"*":"")+" ";
        if(key==punched)return;
        online.transport->punch(reply->second);punched=key;punched_at=std::chrono::steady_clock::now();
        online.session->holdAgain(); // The answers can now reach the joiner: measure the round trip without the window's pauses.
        std::cerr<<"Online session: reply code received:";
        for(const auto& a:reply->second)std::cerr<<' '<<a.address<<" port "<<a.port<<(a.changes_port?" (its router changes ports)":"");
        std::cerr<<std::endl;
    };
    const auto paste=[&] {
        if(host.typing())return;
        const auto clip=host.clipboardText();
        const auto ready=replyIn(clip);
        host.type("Their reply code: paste it (Ctrl+V), then Enter",ready?clipboard::pastedInto("",clip,Settings::online_address_characters,253):std::string(),
                  Settings::online_address_characters,253,[&](std::string text) {
            if(!text.empty())takeReply(text,true); // The screen shows the result at its next refresh.
        });
    };
    const auto screen=[&]{return address.host?online_screens::hosting(hosting(),cancel,copy,paste):online_screens::joining(joining(),cancel,copy);};
    const auto shown=[](const MenuScreen& s){std::string text=s.title;for(const auto& e:s.entries)text+="|"+e.label+"|"+e.note;return text;};
    std::string showing;
    const auto refresh=[&]{auto next=screen();if(const auto text=shown(next);text!=showing) {showing=text;host.menu.replace(std::move(next));}};
    copy=[&](const std::string& code) {
        if(!host.copy(code))return false;
        copied=code;host.later(refresh);return true;
    };
    host.on_copy=[&]{if(const auto code=toGive())copy(*code);};
    if(address.host)host.on_paste=paste;
    {auto first=screen();showing=shown(first);host.menu.open(std::move(first));}
    host.menu.on_leave_root=cancel;
    unsigned ticks=0;bool refused=false;
    host.every(50,[&] {
        if(refused)return;
        try {if(online.session->connect(30ms)) {connected=true;host.finished=true;return;}}
        catch(const std::runtime_error& error) {
            // The other player's game does not go with this one: the window says why until it is closed. Before, it closed by
            // itself and a message told only that the game had stopped.
            if(online.session->refusal()==Lockstep::Refusal::None)throw;
            std::cerr<<"Online battle refused: "<<error.what()<<std::endl;
            refused=true;host.stopTyping();host.on_copy=nullptr;host.on_paste=nullptr;
            const char* buttons=std::getenv("BT2_STRUGGLE_BUTTONS");
            host.menu.replace(online_screens::refused(online.session->refusal()==Lockstep::Refusal::Version,buttons && std::string_view(buttons)=="1",cancel));
            return;
        }
        if(const auto code=toGive();code && *code!=auto_copied && copy(*code))auto_copied=*code;
        if(address.host && !host.typing() && ++ticks%10==0)takeReply(host.clipboardText(),false);
        // The joiner: after a while without an answer, the note says what to check (the host needs time to copy the reply).
        if(!address.host && !late && std::chrono::steady_clock::now()-start>=(online_screens::needsReply(joining())?45s:10s))late=true;
        refresh();
    });
    if(!host.run(address.host?"Lost Courage - hosting an online battle":"Lost Courage - joining an online battle") || !connected) {endSurely();std::exit(window.closed()?0:PlayerSession::left_online_exit_code);}
}

// The running program, hashed: two different builds refuse each other.
std::uint64_t programHash() {
    std::ifstream in(programPath(),std::ios::binary);
    if(!in)throw std::runtime_error("Online session: the program cannot be read");
    std::uint64_t hash=lockstep_hash_start;
    std::vector<char> chunk(1<<20);
    while(in) {
        in.read(chunk.data(),std::streamsize(chunk.size()));
        hash=lockstepHash(hash,std::span(reinterpret_cast<const std::uint8_t*>(chunk.data()),std::size_t(in.gcount())));
    }
    return hash ^ gameBlockHash(gameBlockFolder()); // The game's C is not in the program's file (native/game_block.h).
}

// After each field: the pace kept after a wait; in a player's game which player this is, next to the frame
// rate.
// Measured 2026-11-04 (the online battle plan, two paced probes): the side ahead is held where the other's input just arrives, a
// wait in most fields that is only its pacing (pictures as even as without a session); at an 80 ms round trip with
// 5 ms of jitter that edge made a tenth of the host's fight pictures late, which the cushion takes away.
constexpr auto cushion=std::chrono::milliseconds(6);
void afterField() {
    const double wait=online.session->lastWaitSeconds();
    ++online.fields;
    if(wait>0.001 && online.pacer)online.pacer->delayBy(std::chrono::duration_cast<std::chrono::steady_clock::duration>(std::chrono::duration<double>(wait))+cushion);
    // Outside fights (the menus, the select screens) each player is told which side is theirs: on one machine the
    // game's two-player screens show both cursors alike (the user, 2026-11-04: which fighter the other picked was unclear).
    // The log says when the line comes and goes (tool runs, which have no window, check it so).
    if(const auto frames=live_settings::fightPictures();frames!=online.fight_frames) {online.fight_frames=frames;online.fight_seen=online.fields;}
    const bool fighting=online.fight_frames && online.fields-online.fight_seen<60;
    if(fighting!=online.fighting || online.fields==1) {
        online.fighting=fighting;
        std::cerr<<"Online session: field "<<online.fields<<(fighting?", a fight: the side line hidden":", outside a fight: the side line shown")<<std::endl;
    }
    if(!online.player || (online.fields%30 && wait<0.25))return; // Every half second, and at once after a wait that was shown.
    // Next to the frame rate only which player this is (the user, 2026-12-27); in fights only with the frame rate shown.
    const bool shown=!fighting || online.player->settings.show_frame_rate;
    online.player->onlineStatus(!shown?"":online.session->host()?"P1":"P2",false);
}
}

void prepareOnlineSession() {
    // BT2_ONLINE=host | join: the menu's "Online battle", with what the player's settings say (host/online_start.h).
    if(const char* how=std::getenv("BT2_ONLINE");how && !std::getenv("BT2_NET"))
        if(const char* path=std::getenv("BT2_PLAYER_SETTINGS")) {
            const auto settings=Settings::load(path);
            setSwitch("BT2_NET",online_menu::net(settings,how).c_str());
            setSwitch("BT2_NET_UPNP",settings.online_upnp?"1":nullptr);
            setSwitch("BT2_NET_DELAY",settings.online_delay?std::to_string(settings.online_delay).c_str():nullptr);
        }
    const char* net=std::getenv("BT2_NET");
    if(!net)return;
    const auto address=parseLockstepAddress(net);
    for(const char* name:{"BT2_START_BATTLE","BT2_START_EPISODE","BT2_PAD2_SCRIPT","BT2_PAD2_LIVE","BT2_REPLAY_CALL"})
        if(std::getenv(name))throw std::runtime_error(std::string(name)+" cannot be used in an online session (BT2_NET)");
    if(const char* screen=std::getenv("BT2_START_SCREEN");screen && std::string_view(screen)!="30")
        throw std::runtime_error("BT2_START_SCREEN: an online session starts in the Dueling screen (30)");
    setSwitch("BT2_START_SCREEN","30");
    setSwitch("BT2_START_SCREEN_PLAYERS","1");
    setSwitch("BT2_UNLOCK_ROSTER","1");
    if(!std::getenv("BT2_ONLINE_VIEW"))setSwitch("BT2_ONLINE_VIEW",address.host?"1":"2");
    for(const char* name:{"BT2_CARD_FOLDER","BT2_FAST_LOADING","BT2_FAST_FORWARD","BT2_QUICK_TITLE","BT2_QUICK_START"})setSwitch(name,nullptr);
}

void startOnlineSession(EeRuntime& runtime,ViewerWindow* window,HostInput* input,PlayerSession* player,FramePacer* pacer) {
    const char* net=std::getenv("BT2_NET");
    if(!net)return;
    const auto address=parseLockstepAddress(net);
    LockstepOptions options;
    options.host=address.host;
    if(const char* delay=std::getenv("BT2_NET_DELAY"))options.delay=unsigned(std::stoul(delay));
    options.program=programHash();
    // Settings that change the fight must be alike on both machines (graphics settings and drawing patches need not be).
    if(const char* buttons=std::getenv("BT2_STRUGGLE_BUTTONS");buttons && std::string_view(buttons)=="1")options.rules|=1;
    options.rule_names=options.rules&1?"\"Struggle buttons\" is on here and off for the other player: both need the same"
                                      :"\"Struggle buttons\" is off here and on for the other player: both need the same";
    // A field waiting for the other player: after a quarter of a second the window says so over the game's last
    // picture, and it keeps answering (closing it leaves the battle).
    // The menu's combination opens the online menu meanwhile (End online battle, or wait on), so a player is never stuck
    // while the other has paused or stopped answering.
    if(player && window)options.waiting=[window](double seconds) {
        stall_watchdog::beat(); // Waiting for the other player is progress of its own (its timeout ends the session).
        if(seconds>=0.25) {
            char text[96];std::snprintf(text,sizeof text,"Waiting for the other player... %.0f s   (Esc: menu)",seconds);
            online.player->onlineStatus(text,true);
        } else window->pump();
        throwHeld();
        if(window->closed())std::exit(0);
        if(seconds>=0.25)online.player->menuWhileWaiting();
    };
#ifdef _WIN32
    if(player && window)window->while_held=[] {
        try {if(online.session && online.ended_held.empty())online.session->keepAlive();}
        catch(const std::runtime_error& error) {online.ended_held=error.what();}
        return online.ended_held.empty();
    };
#endif
    online.player=player;online.pacer=pacer;online.window=player?window:nullptr;
    if(player)player->online_keep_alive=[]{sessionStep([]{online.session->keepAlive();});};
    // STUN in a player's game (its codes need the internet address), or with BT2_NET_STUN=1 in a tool run.
    const bool stun=(window && input) || (std::getenv("BT2_NET_STUN") && std::string_view(std::getenv("BT2_NET_STUN"))=="1");
    online.transport=address.host?hostUdp(address.port,stun):joinUdp(address.targets,stun);
    // BT2_NET_SIM=latency=<ms>,jitter=<ms>,loss=<percent>: a worse network on this side's receiving end (tests on one PC).
    if(const char* simulation=std::getenv("BT2_NET_SIM"))online.transport=simulateNetwork(std::move(online.transport),parseNetworkSimulation(simulation));
    if(address.host && std::getenv("BT2_NET_UPNP") && std::string_view(std::getenv("BT2_NET_UPNP"))=="1")online.upnp=std::make_unique<UpnpPort>(address.port);
    online.session=std::make_unique<Lockstep>(*online.transport,options);
    if(address.host)std::cerr<<"Online session: waiting for the other player on port "<<address.port<<std::endl;
    else std::cerr<<"Online session: joining "<<address.address<<':'<<address.port<<std::endl;
    if(window && input)waitInWindow(*window,*input,address);
    else if(!online.session->connect(address.host?std::chrono::minutes(5):std::chrono::minutes(1)))
        throw std::runtime_error(address.host?"Online session: no other player joined":"Online session: the host did not answer");
    std::cerr<<"Online session: connected as player "<<(address.host?1:2)<<", input delay "<<online.session->delay()<<" fields, round trip "
             <<int(online.session->roundTripMs())<<" ms"<<(online.upnp?", UPnP: "+std::string(online.upnp->state()==UpnpPort::State::Opened?"opened":online.upnp->failure()):std::string())<<std::endl;
    if(window)window->attention();
    // The local controller: the player's (live), or BT2_PAD_SCRIPT counted in fields as DualShock2 counts them.
    std::function<PadInput()> local=runtime.on_pad_input;
    if(!local || std::getenv("BT2_PAD_SCRIPT")) {
        struct Scripted {PadScript script;PadInput held;unsigned field=0;};
        const char* text=std::getenv("BT2_PAD_SCRIPT");
        auto scripted=std::make_shared<Scripted>(Scripted{text?PadScript::parse(text):PadScript{}});
        local=[scripted,live=local] {
            if(live)live(); // A player's run with a script (tests): what else it does each field, the script's buttons.
            if(const auto input=scripted->script.at(++scripted->field))scripted->held=*input;
            return scripted->held;
        };
    }
    runtime.hash_service_requests=true;
    // Port 2 is asked first each field (pad_service.cpp): the exchange happens there. It is always connected, whatever the
    // player's "second controller" says: without that setting a player's game never exchanged a field (2026-12-27).
    runtime.pad2_connected=nullptr;
    runtime.on_pad2_input=[&runtime,local] {
        // Leaving tells the other player before anything else ends (the renderer's ending can take a while): registered at
        // the first field, after the renderers' objects exist, so it runs before their destructors (the last registered
        // runs first). Registered with the session, it ran after them, and the other player waited seconds to learn of it.
        static const bool leave_first=(std::atexit([]{if(online.session)online.session->leave();endSurely();}),true);
        (void)leave_first;
        online.ports=sessionStep([&]{return online.session->field(local(),runtime.service_request_hash);});
        afterField();
        return online.ports[1];
    };
    runtime.on_pad_input=[] {return online.ports[0];};
}
