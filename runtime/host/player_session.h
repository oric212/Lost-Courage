// A game run for a player rather than for a test: the settings file decides the window, the volumes and the controls; the
// in-game menu and fast forward are available. tools/run.py --play starts the program so, with BT2_PLAYER_SETTINGS set to
// the settings file; automated runs never set it.
#pragma once
#include "host/waiting.h"
#include <array>
#include "host/flight_recorder.h"
#include "host/frame_rate_display.h"
#include "host/frame_pacer.h"
#include "host/live_settings.h"
#include "host/overlay.h"
#include "host/press_latch.h"
#include "services/audio_mixer.h"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <functional>
#include <sstream>
#include <utility>

class PlayerSession {
public:
    static constexpr int left_online_exit_code=2; // The player ended the online battle.
    // The player chose "Title screen": tools/run.py starts the game again. Not 3, which is also what
    // the C library's abort() ends a program with: a failure must never read as this choice.
    static constexpr int title_exit_code=6;
    static constexpr int host_online_exit_code=7,join_online_exit_code=8; // The menu's "Online battle": started again with BT2_ONLINE.
    static constexpr int online_ended_exit_code=4; // The online session ended by itself (the other player left): its reason is in the log.
    Settings settings;
    // An online battle (BT2_NET): the game cannot run fast on one side only, so there is no fast forward; the in-game
    // menu is the online one (Resume, End online battle), during which `online_keep_alive` keeps the session going.
    // The controller counts while the window is in the background too (the players switch to a chat to exchange the
    // codes, and the battle starts meanwhile); the keyboard only while it has the focus.
    bool online=false;
    std::function<void()> online_keep_alive;

    PlayerSession(std::string path,ViewerWindow& window,HostInput& input,AudioMixer& mixer,FramePacer* pacer)
        :path_(std::move(path)),window_(window),input_(input),mixer_(mixer),pacer_(pacer) {
        settings=Settings::load(path_);
        apply();
        // BT2_SETTINGS_TEST=<field>:<key>=<value>[;<key>=<value>...][,<field>:...]: at that field these settings change as
        // the menu would change them (the file is left alone), to test each switch in a running game.
        if(const char* test=std::getenv("BT2_SETTINGS_TEST")) {
            std::istringstream all(test);std::string step;
            while(std::getline(all,step,',')) {
                const auto colon=step.find(':');
                if(colon==std::string::npos)throw std::runtime_error("BT2_SETTINGS_TEST is <field>:<key>=<value>[;...][,...]");
                std::string lines,line;std::istringstream in(step.substr(colon+1));
                while(std::getline(in,line,';'))if(const auto at=line.find('=');at!=std::string::npos)lines+=line.substr(0,at)+" = "+line.substr(at+1)+"\n";
                settings_tests_.push_back({unsigned(std::stoul(step)),lines});
            }
        }
        // BT2_PAUSE_TEST_KEYS=<menu keys, one letter each>: pressed in that menu (U D L R, C confirm, B back, P and N the
        // tab before and the next).
        if(const char* keys=std::getenv("BT2_PAUSE_TEST_KEYS"))
            for(const char* k=keys;*k;++k) {
                const auto at=std::string_view("UDLRCBPN").find(*k);
                if(at==std::string_view::npos)throw std::runtime_error("BT2_PAUSE_TEST_KEYS: U, D, L, R, C, B, P or N");
                pause_test_.keys.push_back(MenuKey(at));
            }
        // BT2_PAUSE_TEST=<field>:<milliseconds>[:<picture file>]: the in-game menu opens by itself at
        // that field, closes after that time and writes the last picture it drew (to reproduce what a
        // pause at a certain moment does, without a key press).
        if(const char* test=std::getenv("BT2_PAUSE_TEST")) {
            const std::string text(test);const auto first=text.find(':'),second=text.find(':',first+1);
            if(first==std::string::npos)throw std::runtime_error("BT2_PAUSE_TEST is <field>:<milliseconds>[:<picture file>]");
            pause_test_field_=unsigned(std::stoul(text.substr(0,first)));pause_test_.close_after_ms=unsigned(std::stoul(text.substr(first+1,second==std::string::npos?second:second-first-1)));
            if(second!=std::string::npos)pause_test_picture_=text.substr(second+1);
        }
    }
    bool fastForward() const {return fast_;}
    // Whether a setting changed since the last call: the parts of the program that follow the settings then switch.
    bool takeChanged() {return std::exchange(changed_,false);}
    // The picture under the in-game menu when it opens; without it, the last picture given to shown().
    // Set when pictures are shown on the GPU, which then reads the last one back only for the menu.
    std::function<DisplayFrame()> picture_source;
    std::filesystem::path card_folder; // The memory card the game plays with, for the menu's Import save and Export save.

    // Once per field: the controller state for the game. Opens the in-game menu when its combination
    // is pressed (the game stands still meanwhile) and follows the fast forward key and button.
    PadInput padInput() {
        ++fields_;
        for(const auto& test:settings_tests_)if(test.field==fields_) {
            settings=Settings::parse(settings.text()+test.lines);changedNow();
            std::fprintf(stderr,"Settings test at field %u: %s",fields_,test.lines.c_str());
        }
        if(pause_test_field_ && fields_==pause_test_field_) {
            takePicture();
            OverlayResult result=OverlayResult::Resume;
            if(online)result=runOnlineOverlay(window_,input_,picture_,online_keep_alive,&pause_test_);
            else result=menu(&pause_test_);
            if(!pause_test_picture_.empty() && pause_test_.drawn.width)writePpm(pause_test_picture_,pause_test_.drawn);
            std::fprintf(stderr,"Pause test: menu shown at field %u over a picture of %u x %u\n",fields_,picture_.width,picture_.height);
            if(result!=OverlayResult::Resume)std::exit(exitCode(result)); // Its keys chose so.
        }
        const bool focused=window_.focused();
        // The record key: the flight recorder's last 20 s to the user folder, for a report (host/flight_recorder.h).
        // Not while the key plays the game.
        const bool record_tapped=HostInput::keyTapped(record_key_code); // Asked in every field: a tap outside the window is not kept.
        const bool record_key=record_tapped && focused
            && std::find(settings.mapping.keys.begin(),settings.mapping.keys.end(),std::uint8_t(record_key_code))==settings.mapping.keys.end();
        if(record_key && !record_held_)writeRecord();
        record_held_=record_key;
        if(!focused)leaveKeys();
        if(!focused && !online) {fast_switch_.stop();setFast(false);trigger_.swallow();dropPresses();return {};}
        const auto players=input_.players(twoPlayers());
        const auto& pad=players.one;
        const bool keyboard=focused && !(twoPlayers() && players.keyboard_two); // The keyboard plays port 2 then.
        if(trigger_.update(pad,focused && keyCounts(VK_ESCAPE))) {
            if(online) {openOnlineMenu();return {};}
            setFast(false);
            takePicture();
            const auto result=menu(nullptr);
            if(result!=OverlayResult::Resume)std::exit(exitCode(result));
            trigger_.swallow();dropPresses();
            return {};
        }
        const bool fast_button=settings.fast_forward_button<GamepadState::Count && pad.connected && pad.held(GamepadState::Button(settings.fast_forward_button));
        if(!online)setFast(fast_switch_.update((settings.fast_forward_key && HostInput::keyDown(std::uint8_t(settings.fast_forward_key))) || fast_button,settings.fast_forward_toggle));
        // Each press since the last field, sampled between fields, given to the game so that its reads see it (press_latch.h).
        input_.sampleBetweenFields(std::vector<std::uint8_t>(settings.mapping.keys.begin(),settings.mapping.keys.end()));
        const auto presses=fieldPresses();
        // Share and Options reach the game only when they are not the menu's (ChordGuard); a press between two fields counts
        // as held in the second.
        constexpr std::uint32_t chord=1u<<GamepadState::Start|1u<<GamepadState::Back;
        GamepadState pressed_pad=pad,held_pad=pad;
        pressed_pad.buttons=pressesOf(presses.pads,players.id_one);
        held_pad.buttons=(pad.buttons&~chord)|(chord_.field(pad.buttons|pressed_pad.buttons)&chord);
        pressed_pad.buttons&=~chord;
        auto mapped=mapInput(settings.mapping,masked(held_pad),[&](std::uint8_t key){return keyboard && keyCounts(key);});
        const auto pressed=mapInput(settings.mapping,masked(pressed_pad),[&](std::uint8_t key){return keyboard && key && !returned_ && presses.keys[key];});
        returned_=false;
        // What was held when the menu closed (the button that confirmed Resume) reaches the game only after its release.
        mapped.pressed=before_.field(latch_.field(mapped.pressed,pressed.pressed));
        return mapped;
    }
    // An online battle's menu (Resume, End online battle); ending it ends the program, the other player told, and it starts
    // again at the title screen (packaged_start.h); a closed window ends it for good.
    void openOnlineMenu() {
        takePicture();
        if(runOnlineOverlay(window_,input_,picture_,online_keep_alive)!=OverlayResult::Resume)std::exit(window_.closed()?0:left_online_exit_code);
        trigger_.swallow();dropPresses();
    }
    // While an online game waits for the other player (no field is played, so padInput is not asked): the menu's
    // combination opens the online menu there too. Before, a player whose opponent had paused could do nothing until
    // they resumed (the user, 2026-11-12: pausing online froze the game and would not unpause).
    void menuWhileWaiting() {
        if(!window_.focused())leaveKeys();
        const auto players=input_.players(twoPlayers());
        if(trigger_.update(players.one,window_.focused() && keyCounts(VK_ESCAPE)))openOnlineMenu();
    }
    // Once per field with "Player 2 controller" (asked before padInput): port 2's controller state, the second
    // gamepad's or, with one gamepad, the keyboard's (PadPlaces). The in-game menu and fast forward stay player 1's.
    PadInput pad2Input() {
        presses_=input_.takePressed();presses_taken_=true; // This field's presses, for both ports (fieldPresses).
        if(!window_.focused()) {leaveKeys();return {};} // padInput, asked next, drops the presses.
        const auto players=input_.players(true);
        PadInput mapped;
        GamepadState pressed_pad=players.two;
        if(players.keyboard_two) {
            mapped=mapInput(settings.mapping,GamepadState{},[this](std::uint8_t key){return keyCounts(key);});
            pressed_pad.buttons=0;
        } else {
            mapped=mapInput(settings.mapping,players.two,[](std::uint8_t){return false;});
            pressed_pad.buttons=pressesOf(presses_.pads,players.id_two);
        }
        const bool keys=players.keyboard_two;
        const auto pressed=mapInput(settings.mapping,pressed_pad,[&](std::uint8_t key){return keys && key && !returned_ && presses_.keys[key];});
        mapped.pressed=before2_.field(latch2_.field(mapped.pressed,pressed.pressed)); // As port 1's (press_latch.h).
        return mapped;
    }
    // Each picture shown: counted for the frame rate display; a picture given here is kept for the
    // in-game menu's background (when there is no picture_source).
    void shown(const DisplayFrame* frame=nullptr) {
        if(frame && !picture_source)picture_=*frame;
        ++pictures_;
        const auto now=std::chrono::steady_clock::now();
        if(now-noted_at_>=FrameRateDisplay::interval) {
            // On the GPU the presents themselves, counted where they happen: the pictures handed over come in bursts (a fight
            // frame's pictures together). Else the pictures handed over (frame_rate_display.h).
            const auto presents=window_.presents();
            const int rate=presents.count?frame_rate_display_.note(presents.count,presents.last):frame_rate_display_.note(pictures_,now);
            noted_at_=now;
            if(rate<0)return;
            char text[48];std::snprintf(text,sizeof text,"%d fps%s",rate,fast_?"  >>":"");
            frame_rate_=settings.show_frame_rate || fast_?text:"";
            window_.setStatus(statusLine());
        }
    }
    // An online battle's line beside the frame rate (the connection, or a wait for the other player); `now`: shown at
    // once over the last picture, for a game that stands still meanwhile.
    // Keeps the window answering while the game stands still (the online session's end).
    // The online battle ended by itself: a screen says why (`what`, and `note` under it), then the program ends, after ten
    // seconds or when the player closes it. The buttons of the fight do not close it: Confirm on the reason does nothing,
    // and Back counts only after two seconds.
    [[noreturn]] void endOnline(const std::string& what,const std::string& note) {
        const stall_watchdog::Paused waiting;
        takePicture();window_.attention();
        frame_rate_.clear();notice_.clear();onlineStatus("",false); // The corner's line belongs to the game.
        constexpr unsigned shown_seconds=10;
        MenuHost host(window_,input_);
        const auto began=std::chrono::steady_clock::now();
        const auto passed=[&]{return unsigned(std::chrono::duration_cast<std::chrono::seconds>(std::chrono::steady_clock::now()-began).count());};
        const auto screen=[&](unsigned left) {
            MenuScreen s;s.title="The online battle has ended";
            s.entries.push_back(menuAction(what,[]{},note));
            s.entries.push_back(menuAction("Title screen ("+std::to_string(left)+")",[&host]{host.finished=true;},"It goes there by itself."));
            return s;
        };
        unsigned left=shown_seconds;
        host.menu.open(screen(left));
        host.menu.on_leave_root=[&]{if(passed()>=2)host.finished=true;else host.menu.open(screen(left));};
        host.every(100,[&] {
            if(passed()>=shown_seconds) {host.finished=true;return;}
            if(const unsigned now=shown_seconds-passed();now!=left) {left=now;host.menu.replace(screen(left));}
        });
        host.run("Lost Courage - the online battle has ended",&picture_);
        std::exit(window_.closed()?0:online_ended_exit_code);
    }
    void onlineStatus(std::string text,bool now) {
        if(text==online_status_ && !now)return;
        online_status_=std::move(text);
        if(now)window_.showStatusNow(statusLine());else window_.setStatus(statusLine());
    }

private:
    std::string path_;ViewerWindow& window_;HostInput& input_;AudioMixer& mixer_;FramePacer* pacer_;
    OverlayTrigger trigger_;FastForward fast_switch_;bool fast_=false;
    PressLatch latch_,latch2_;
    HostInput::Pressed presses_;bool presses_taken_=false;
    // The presses since the last field: taken by pad2Input when port 2 is asked (before padInput), else here.
    HostInput::Pressed fieldPresses() {
        if(!presses_taken_)presses_=input_.takePressed();
        presses_taken_=false;
        return presses_;
    }
    ChordGuard chord_;
    // Port 2 is only the player's own offline: in an online battle it is the other player's.
    bool twoPlayers() const {return settings.second_controller && !online;}
    HeldBefore before_,before2_;KeysHeldBefore keys_before_;
    bool returned_=false; // The window had no focus at the last field: the key presses since then may be another window's.
    bool keyCounts(std::uint8_t key) {return keys_before_.counts(key,HostInput::keyDown(key));}
    void leaveKeys() {
        keys_before_.away(settings.mapping.keys,&HostInput::keyDown);
        keys_before_.away(std::array<std::uint8_t,1>{VK_ESCAPE},&HostInput::keyDown);
        returned_=true;
    }
    // The presses made while the game did not have the controls (a menu, another window) do not reach it, in either port.
    void dropPresses() {
        input_.takePressed();presses_={};presses_taken_=false;
        latch_={};latch2_={};before_.all();before2_.all();chord_.clear();
    }
    bool changed_=false;
    struct SettingsTest {unsigned field;std::string lines;};std::vector<SettingsTest> settings_tests_; // BT2_SETTINGS_TEST.
    OverlayTest pause_test_;unsigned pause_test_field_=0,fields_=0;std::string pause_test_picture_;
    std::string frame_rate_,online_status_;
    static constexpr unsigned record_key_code=0x77; // F8.
    bool record_held_=false;
    std::string notice_;std::chrono::steady_clock::time_point notice_until_{};
    std::string statusLine() const {
        std::string line;
        for(const auto* part:{&frame_rate_,&online_status_,&notice_}) {
            if(part->empty() || (part==&notice_ && std::chrono::steady_clock::now()>=notice_until_))continue;
            line+=(line.empty()?"":"   ")+*part;
        }
        return line;
    }
    void writeRecord() {
        const auto folder=std::filesystem::path(path_).parent_path();
        const auto record=flight_recorder.write(folder,"the player pressed F8.");
        if(record.empty())std::fprintf(stderr,"Flight record: could not be written to %s\n",FlightRecorder::pathText(folder).c_str());
        else std::fprintf(stderr,"Flight record: the last fields written to %s\n",FlightRecorder::pathText(record).c_str());
        notice_=record.empty()?"Record not saved":"Record saved";notice_until_=std::chrono::steady_clock::now()+std::chrono::seconds(3);
        window_.setStatus(statusLine());
    }
    DisplayFrame picture_;std::uint64_t pictures_=0;std::chrono::steady_clock::time_point noted_at_=std::chrono::steady_clock::now();
    FrameRateDisplay frame_rate_display_;

    int exitCode(OverlayResult result) const {
        switch(result) {
        case OverlayResult::Title:return title_exit_code;
        case OverlayResult::Host:return host_online_exit_code;
        case OverlayResult::Join:return join_online_exit_code;
        case OverlayResult::EndOnline:return window_.closed()?0:left_online_exit_code;
        default:return 0;
        }
    }
    void takePicture() {if(picture_source)picture_=picture_source();}
    void changedNow() {apply();changed_=true;}
    OverlayResult menu(OverlayTest* test) {
        return runOverlay(settings,path_,window_,input_,picture_,[this]{changedNow();},
                          []{return std::optional(utf8(std::filesystem::path(live_settings::pack()).filename()));},
                          {card_folder,card_folder.parent_path()},test);
    }
    void apply() {
        window_.setScaling(ViewerWindow::Scaling::Integer);
        window_.setLayout(settings.window_scale,settings.fullscreen);
        mixer_.master_percent=settings.master_volume;mixer_.music_percent=settings.music_volume;mixer_.speech_percent=settings.voice_volume;mixer_.extra_percent=settings.effects_volume;
        if(!settings.show_frame_rate && !fast_){frame_rate_.clear();window_.setStatus(statusLine());}
    }
    void setFast(bool on) {
        if(on==fast_)return;
        fast_=on;if(pacer_)pacer_->free_run=on;
        if(!on && !settings.show_frame_rate){frame_rate_.clear();window_.setStatus(statusLine());} // The fast forward mark goes at once.
    }
    // The fast forward button does not reach the game.
    GamepadState masked(GamepadState pad) const {
        if(settings.fast_forward_button<GamepadState::Count)pad.buttons&=~(1u<<settings.fast_forward_button);
        return pad;
    }
};
