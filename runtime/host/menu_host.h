// Runs a menu in the window: reads the keyboard and the gamepad, feeds the menu model, draws it and
// shows it, until an entry ends it or the window is closed. Also waits for "the next key or button"
// when an entry assigns one. With the settings' tabs of the in-game menu.
#pragma once
#include "host/clipboard.h"
#include "host/host_input.h"
#include "host/menu_input.h"
#include "host/menu_model.h"
#include "host/menu_renderer.h"
#include "host/settings.h"
#include "host/viewer_window.h"
#include "host/waiting.h"
#include <array>
#include <chrono>
#include <cstring>
#include <functional>
#include <optional>
#include <string>

class MenuHost {
public:
    struct Captured {unsigned key=0;unsigned button=GamepadState::Count;}; // One of the two is set.
    Menu menu;
    bool finished=false; // Set by an entry to end `run`.
    // For the pause test (BT2_PAUSE_TEST): `run` ends by itself after this many milliseconds, and the
    // last picture it drew is kept.
    unsigned close_after_ms=0;DisplayFrame last_drawn;
    std::vector<MenuKey> test_keys; // Pressed one after the other as the menu runs (BT2_PAUSE_TEST_KEYS).
    std::function<bool()> close_when; // Asked while the menu waits for presses: true ends `run`.

    MenuHost(ViewerWindow& window,HostInput& input):window_(window),input_(input) {}
    ViewerWindow& window() {return window_;}
    // Runs `action` once the press being handled is done: for an entry that replaces its own screen.
    void later(std::function<void()> action) {later_=std::move(action);}
    // Runs what `later` holds now, as `run` does after a press (for tests that press without `run`).
    void settle() {if(later_) {const auto action=std::move(later_);later_=nullptr;action();}}
    // The logo on the first screen (host/logo_image.h).
    void setLogo(const std::filesystem::path& path) {renderer_.setLogo(path);}
    // The current screen drawn at a size, as `run` would show it (for tests and pictures).
    DisplayFrame picture(unsigned width,unsigned height,double seconds) {return renderer_.draw(menu.screen(),width,height,seconds,menu.depth()==1,prompt_);}
    // Runs `action` every `ms` milliseconds while the menu runs (the online screens look for the connection).
    void every(unsigned ms,std::function<void()> action) {tick_ms_=ms;tick_=std::move(action);}

    // The next key or gamepad button pressed goes to `done`; Escape cancels.
    void capture(std::string prompt,std::function<void(Captured)> done) {prompt_=std::move(prompt);capture_=std::move(done);snapshot();}
    // Typed text: the keyboard's characters among `allowed` (digits, lower-case letters, '.' and '-' can be), at most
    // `length` of them, starting from `text`; Backspace removes one, Enter gives the text to `done`, Escape cancels.
    bool typing() const {return bool(typing_.done);}
    // Ends the typing as Enter would, with `text` as typed (tests, which press no keys).
    void typed(std::string text) {
        const auto done=std::move(typing_.done);typing_={};prompt_.clear();
        if(done)done(std::move(text));
    }
    void stopTyping() {typing_={};prompt_.clear();}
    void type(std::string prompt,std::string text,std::string allowed,std::size_t length,std::function<void(std::string)> done) {
        typing_={std::move(prompt),std::move(text),std::move(allowed),length,std::move(done)};
        prompt_=typing_.prompt+": "+typing_.text+"_";snapshot();
    }

    // Returns false when the window was closed.
    bool run(const std::string& title,const DisplayFrame* backdrop=nullptr) {
        using Clock=std::chrono::steady_clock;
        const auto start=Clock::now();
        const auto ms=[&]{return std::uint64_t(std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now()-start).count());};
        now_=ms();steps_.swallow(held(),now_);finished=false;
        while(!finished && !menu.empty()) {
            now_=ms();
            if(close_after_ms && now_>=close_after_ms)break;
            window_.pump();
            if(window_.closed())return false;
            if(window_.focused() || !window_.opened()) {
                if(capture_)captureStep();
                else if(typing_.done)typeStep();
                else {
                    if(close_when && close_when()) {finished=true;break;}
                    for(const MenuKey key:steps_.step(held(),now_))menu.press(key);
                    const bool copy_down=HostInput::keyDown(VK_CONTROL) && HostInput::keyDown('C');
                    if(copy_down && !copy_held_ && on_copy)on_copy();
                    copy_held_=copy_down;
                    const bool paste_down=(HostInput::keyDown(VK_CONTROL) && HostInput::keyDown('V')) || (HostInput::keyDown(VK_SHIFT) && HostInput::keyDown(VK_INSERT));
                    if(paste_down && !paste_held_ && on_paste)on_paste();
                    paste_held_=paste_down;
                }
                if(later_) {const auto action=std::move(later_);later_=nullptr;action();}
            }
            if(!test_keys.empty() && now_>=next_test_key_) {
                next_test_key_=now_+50;menu.press(test_keys.front());test_keys.erase(test_keys.begin());settle();
            }
            if(tick_ && now_>=next_tick_) {
                next_tick_=now_+tick_ms_;tick_();
                if(later_) {const auto action=std::move(later_);later_=nullptr;action();}
            }
            if(finished || menu.empty())break;
            // Drawn at the window's size, halved while that is larger than a screen needs.
            auto [width,height]=window_.clientSize();
            while(height>1200) {width/=2;height/=2;}
            auto drawn=renderer_.draw(menu.screen(),width,height,double(ms())/1000.0,menu.depth()==1,prompt_,backdrop);
            if(close_after_ms)last_drawn=drawn;
            window_.present(drawn,title);
            sleepMs(15);
        }
        return !window_.closed();
    }

    static std::string keyName(unsigned key) {
        if(!key)return "none";
#ifdef _WIN32
        char name[64]{};
        UINT scan=MapVirtualKeyA(key,MAPVK_VK_TO_VSC);
        // The arrow and editing keys share scan codes with the number pad: mark them as the extended ones.
        if(key>=0x21 && key<=0x2E)scan|=0x100;
        if(scan && GetKeyNameTextA(LONG(scan<<16),name,sizeof name)>0)return name;
#else
        if(auto name=desktop::keyName(key);!name.empty())return name;
#endif
        return "key "+std::to_string(key);
    }
    // `text` on the clipboard, owned by the window (host/clipboard.h); false when the clipboard stayed busy or the
    // window is not open yet.
    bool copy(const std::string& text) {return window_.handle() && clipboard::copy(window_.handle(),text);}
    // The clipboard's text; empty without an open window (tests, which must not depend on the user's clipboard).
    std::string clipboardText() {return window_.handle()?clipboard::text(window_.handle()):std::string();}
    // Ctrl+C on a screen (not while typing): the host's waiting screen copies its code again.
    std::function<void()> on_copy;
    // Ctrl+V or Shift+Insert on a screen (not while typing): the host's waiting screen takes the reply code.
    std::function<void()> on_paste;
    // The character a key types: digits (also the number pad's), letters in lower case, '.' and '-'; 0 for others.
    static char typedCharacter(unsigned key) {
        if(key>='0' && key<='9')return char(key);
        if(key>=VK_NUMPAD0 && key<=VK_NUMPAD9)return char('0'+key-VK_NUMPAD0);
        if(key>='A' && key<='Z')return char(key-'A'+'a');
        if(key==VK_OEM_PERIOD || key==VK_DECIMAL)return '.';
        if(key==VK_OEM_MINUS || key==VK_SUBTRACT)return '-';
        return 0;
    }

private:
    ViewerWindow& window_;HostInput& input_;MenuRenderer renderer_;MenuInput steps_;std::function<void()> later_;
    std::function<void(Captured)> capture_;std::string prompt_;
    struct Typing {std::string prompt,text,allowed;std::size_t length=0;std::function<void(std::string)> done;} typing_;
    std::function<void()> tick_;unsigned tick_ms_=0;std::uint64_t next_tick_=0,next_test_key_=0;
    std::array<bool,256> keys_{};std::uint32_t buttons_=0;std::uint64_t now_=0;bool copy_held_=false,paste_held_=false;

    unsigned held() {
        unsigned mask=menuButtons(input_.gamepad());
        const auto set=[&](MenuKey key,bool on){if(on)mask|=1u<<unsigned(key);};
        set(MenuKey::Up,HostInput::keyDown(VK_UP));set(MenuKey::Down,HostInput::keyDown(VK_DOWN));
        set(MenuKey::Left,HostInput::keyDown(VK_LEFT));set(MenuKey::Right,HostInput::keyDown(VK_RIGHT));
        set(MenuKey::Confirm,HostInput::keyDown(VK_RETURN) || HostInput::keyDown(VK_SPACE));
        set(MenuKey::Back,HostInput::keyDown(VK_BACK) || HostInput::keyDown(VK_ESCAPE));
        set(MenuKey::PreviousTab,HostInput::keyDown('Q') || HostInput::keyDown(VK_PRIOR));set(MenuKey::NextTab,HostInput::keyDown('E') || HostInput::keyDown(VK_NEXT));
        return mask;
    }
    void snapshot() {
        for(unsigned key=8;key<255;++key)keys_[key]=HostInput::keyDown(std::uint8_t(key));
        buttons_=input_.gamepad().buttons;
    }
    void captureStep() {
        Captured got;bool cancelled=false;
        for(unsigned key=8;key<255 && !got.key;++key) {
            // The generic Shift, Control and Alt codes repeat their left and right forms.
            if(key==VK_SHIFT || key==VK_CONTROL || key==VK_MENU)continue;
            const bool down=HostInput::keyDown(std::uint8_t(key));
            if(down && !keys_[key]) {if(key==VK_ESCAPE)cancelled=true;else got.key=key;}
            keys_[key]=down;
        }
        const auto pad=input_.gamepad();
        for(unsigned b=0;b<GamepadState::Count && !got.key && got.button==GamepadState::Count;++b)
            if((pad.buttons>>b&1) && !(buttons_>>b&1))got.button=b;
        buttons_=pad.buttons;
        if(!cancelled && !got.key && got.button==GamepadState::Count)return;
        const auto done=std::move(capture_);capture_=nullptr;prompt_.clear();
        if(!cancelled)done(got);
        steps_.swallow(~0u,now_); // Whatever is held now is not a menu press.
    }
    void typeStep() {
        bool enter=false,cancel=false;
        for(unsigned key=8;key<255;++key) {
            const bool down=HostInput::keyDown(std::uint8_t(key));
            if(down && !keys_[key]) {
                if(key==VK_RETURN)enter=true;
                else if(key==VK_ESCAPE)cancel=true;
                else if(key==VK_BACK) {if(!typing_.text.empty())typing_.text.pop_back();}
                else if((key=='V' && HostInput::keyDown(VK_CONTROL)) || (key==VK_INSERT && HostInput::keyDown(VK_SHIFT)))
                    typing_.text=clipboard::pastedInto(typing_.text,clipboardText(),typing_.allowed,typing_.length);
                else if(HostInput::keyDown(VK_CONTROL)) {}
                else if(const char c=typedCharacter(key);c && typing_.allowed.find(c)!=std::string::npos && typing_.text.size()<typing_.length)typing_.text+=c;
            }
            keys_[key]=down;
        }
        prompt_=typing_.prompt+": "+typing_.text+"_";
        if(!enter && !cancel)return;
        const auto done=std::move(typing_.done);const auto text=typing_.text;
        typing_={};prompt_.clear();
        if(enter)done(text);
        steps_.swallow(~0u,now_); // Whatever is held now is not a menu press.
    }
};

// The settings screens. `changed` runs after every change (apply it, save it).
namespace menu_screens {
inline MenuEntry toggle(std::string label,bool& value,std::function<void()> changed,std::string note={}) {
    MenuEntry e=menuToggle(std::move(label),value,std::move(note));
    e.adjust=[&value,changed](int){value=!value;changed();};return e;
}
inline MenuEntry number(std::string label,unsigned& value,unsigned low,unsigned high,unsigned step,std::string unit,std::function<void()> changed,std::string note={}) {
    MenuEntry e=menuNumber(std::move(label),value,low,high,step,std::move(unit),std::move(note));
    const auto adjust=e.adjust;e.adjust=[adjust,changed](int direction){adjust(direction);changed();};return e;
}
// A super-sampling choice with the resolution the game is drawn at (the user, 2026-12-09: show the real rendering
// resolution). The game draws 640 x 448; 4 samples are 2 x 2 per pixel, 16 are 4 x 4 (gs/gpu/gpu_gs_backend.h); 2 and 8
// add samples for smoother edges at the resolution of 1 and 4. At 16 the picture is 2,560 x 1,792 when the window
// shows it taller than 896 lines (a fullscreen 1440p or 4K screen), else 1,280 x 896. 32 adds columns: 5,120 of them.
inline std::string superSamplingName(unsigned samples) {
    switch(samples) {
    case 1:return "Original, 640 x 448";
    case 2:return "2x, 640 x 448";
    case 4:return "4x, 1280 x 896";
    case 8:return "8x, 1280 x 896";
    case 16:return "16x, 2560 x 1792";
    case 32:return "32x, 5120 x 1792";
    default:return std::to_string(samples)+"x";
    }
}
inline MenuScreen fastForward(MenuHost& host,Settings& s,std::function<void()> changed) {
    MenuScreen screen;screen.title="Fast forward";
    MenuEntry key;key.label="Key";key.value=[&s]{return MenuHost::keyName(s.fast_forward_key);};
    key.confirm=[&host,&s,changed]{host.capture("Press the key for fast forward (Escape cancels)",[&s,changed](MenuHost::Captured c){if(c.key) {s.fast_forward_key=c.key;changed();}});};
    key.note="Confirm, then press the key.";
    MenuEntry button;button.label="Gamepad button";button.value=[&s]{return std::string(GamepadState::labels[s.fast_forward_button]);};
    button.confirm=[&host,&s,changed]{host.capture("Press the gamepad button for fast forward (Escape cancels)",[&s,changed](MenuHost::Captured c){if(c.button!=GamepadState::Count) {s.fast_forward_button=c.button;changed();}});};
    button.note="Confirm, then press the button. The game no longer sees that button.";
    screen.entries.push_back(key);screen.entries.push_back(button);
    screen.entries.push_back(menuAction("Clear the gamepad button",[&s,changed]{s.fast_forward_button=GamepadState::Count;changed();}));
    screen.entries.push_back(toggle("Switch instead of hold",s.fast_forward_toggle,changed,"Off: fast while held. On: each press switches it."));
    return screen;
}
// Which key and which gamepad button each PS2 button is.
inline MenuScreen buttonMapping(MenuHost& host,Settings& s,std::function<void()> changed) {
    static constexpr const char* labels[16]={"Select","L3","R3","Start","Up","Right","Down","Left","L2","R2","L1","R1","Triangle","Circle","Cross","Square"};
    static constexpr unsigned order[16]={14,13,15,12,4,6,7,5,10,11,8,9,3,0,1,2}; // Face buttons first.
    MenuScreen screen;screen.title="Button mapping";
    for(const unsigned n:order) {
        MenuEntry e;e.label=labels[n];
        e.value=[&s,n]{return MenuHost::keyName(s.mapping.keys[n])+"  -  "+std::string(GamepadState::labels[s.mapping.buttons[n]]);};
        e.confirm=[&host,&s,n,changed]{
            host.capture(std::string("Press a key or a gamepad button for ")+labels[n]+" (Escape cancels)",[&s,n,changed](MenuHost::Captured c) {
                if(c.key)s.mapping.keys[n]=std::uint8_t(c.key);else s.mapping.buttons[n]=GamepadState::Button(c.button);
                changed();
            });
        };
        e.note="Keyboard key  -  gamepad button. Confirm, then press the new one.";
        screen.entries.push_back(e);
    }
    screen.entries.push_back(menuAction("Reset to defaults",[&s,changed] {
        const unsigned sensitivity=s.mapping.stick_sensitivity;s.mapping=InputMapping{};s.mapping.stick_sensitivity=sensitivity;changed();
    },"The keys and gamepad buttons as the program came."));
    return screen;
}
// Several switches as one row: on, off, or partly (by hand in the settings file); a press sets them all.
inline MenuEntry together(std::string label,std::vector<bool*> all,std::function<void()> changed,std::string note) {
    MenuEntry e;e.label=std::move(label);e.note=std::move(note);
    const auto on=[all]{std::size_t n=0;for(const bool* one:all)n+=*one;return n;};
    e.value=[all,on]{return std::string(!on()?"Off":on()==all.size()?"On":"Partly");};
    e.adjust=[all,on,changed](int){const bool now=on()!=all.size();for(bool* one:all)*one=now;changed();};
    return e;
}
// The settings as tabs on one screen: Graphics, Display, Controls, Sound and Game, each a short list with a line of note.
// Only what is a matter of taste, of the player's hardware or of how they play is a setting; what is simply better is always
// on (host/live_settings.cpp). L1 and R1 (Q and E) change the tab. `changed` runs after every change (apply it, save it): all
// take effect in the running game, except where a note says "Next start.".
inline MenuScreen displayTab(MenuHost& host,Settings& s,std::function<void()> changed) {
    MenuScreen screen;
    const unsigned largest=std::min(host.window().largestScale(),Settings::max_window_scale);
    if(s.window_scale>largest)s.window_scale=largest;
    screen.entries.push_back(toggle("Fullscreen",s.fullscreen,changed,"Off: a window."));
    screen.entries.push_back(number("Window size",s.window_scale,1,largest,1,"x",changed,"Multiples of 640 x 448; "+std::to_string(largest)+"x fits this screen."));
    screen.entries.back().available=[&s]{return !s.fullscreen;};
    screen.entries.push_back(toggle("Variable refresh",s.variable_refresh,changed,"For FreeSync or G-Sync displays only."));
    screen.entries.push_back(toggle("FPS counter",s.show_frame_rate,changed,"Pictures per second in the corner."));
    return screen;
}
// The size the window shows the game at, the lines the new renderer draws of it at most (0: all), and how much of that each
// way it draws now, in percent (less than 100 when the card has no time for all); set by the program that runs the game. A
// change made in the menu reaches the renderer when the game goes on.
struct DrawnSize {unsigned width,height,lines=0,percent=100;};
inline std::function<DrawnSize()> drawn_size;
// `pack`: the texture pack's folder name, empty when there is none; not given, the entry does not say.
// `shown`: the size the new renderer draws at.
inline MenuScreen graphicsTab(Settings& s,std::function<void()> changed,std::function<DrawnSize()> shown,std::function<std::optional<std::string>()> pack={}) {
    MenuScreen screen;
    // One row for how sharp the game is: the original renderer's samples, then the new renderer (docs/renderer.md). 32x only by
    // hand (settings file, BT2_SUPER_SAMPLING): too slow to play.
    MenuEntry resolution;resolution.label="Resolution";
    resolution.value=[&s,shown] {
        if(!s.newRendererDraws())return superSamplingName(s.super_sampling);
        const auto now=shown();const auto [width,height]=Settings::within({now.width,now.height},s.newRendererLines());
        // From 32 pixels for one of the game's 512 x 448 on, as many as the original's 32x has samples (a 4K screen: 36).
        const std::string name=!s.new_renderer?(s.super_sampling==1?"Original, ":std::to_string(s.super_sampling)+"x, "):std::uint64_t(width)*height>=32u*512u*448u?"32x, ":"";
        return name+std::to_string(width)+" x "+std::to_string(height)+(now.percent<100 && now.lines==s.newRendererLines()?" (now "+std::to_string(now.percent)+"%)":"");
    };
    resolution.adjust=[&s,changed](int direction) { // 1, 2, 4, 8, 16, the window's, round; the frame rate stays.
        if(s.new_renderer) {
            s.new_renderer=false;s.super_sampling=direction<0?16:1;
            s.high_rate=!s.new_renderer_rate || s.new_renderer_rate>=90;s.sixty_fps=true;
        } else if(direction<0?s.super_sampling==1:s.super_sampling>=16) {
            s.new_renderer=true;
            if(!std::exchange(s.high_rate,false))s.new_renderer_rate=60;
        } else {
            const auto next=[&s,direction] {s.super_sampling=direction<0?s.super_sampling/2:s.super_sampling*2;};
            next();
            if(s.high_rate && (s.super_sampling==2 || s.super_sampling==8))next(); // The new renderer draws them as 1 and 4.
        }
        changed();
    };
    resolution.note="The last one fits your screen exactly.";
    screen.entries.push_back(resolution);
    MenuEntry hd=toggle("HD textures",s.hd_textures,changed,"A PCSX2 texture pack in data/textures.");
    if(pack) {
        // A pack that is not found says so where the setting is, not by a game without HD textures.
        const auto found=pack(); // Looked for once, when the screen opens.
        const bool there=found && !found->empty();
        hd.value=[&s,there]{return std::string(!s.hd_textures?"Off":there?"On":"On, no pack found");};
        if(there)hd.note="The pack \""+*found+"\".";
        else hd.note="No pack in data/textures: put the pack's folder there.";
    }
    screen.entries.push_back(hd);
    screen.entries.push_back(toggle("Widescreen",s.widescreen,changed,"16:9. The fight HUD keeps its shape."));
    MenuEntry battle;battle.label="Frame rate"; // 30 (not at the window's resolution), 60, 90, 120 or the screen's; from 90 on the new renderer draws.
    battle.value=[&s]{return !s.newRendererDraws()?std::string(s.sixty_fps?"60":"30"):s.new_renderer_rate?std::to_string(s.new_renderer_rate):std::string("Screen");};
    battle.adjust=[&s,changed](int direction) {
        constexpr unsigned rates[]{30,60,90,120,0};
        const unsigned first=s.new_renderer?1:0,count=5-first;
        const unsigned at=!s.newRendererDraws()?(s.sixty_fps?1:0):s.new_renderer_rate==0?4:s.new_renderer_rate<90?1:s.new_renderer_rate<120?2:3;
        const unsigned rate=rates[first+(at-first+(direction<0?count-1:1))%count];
        if(s.new_renderer)s.new_renderer_rate=rate;
        else {
            s.high_rate=!rate || rate>=90;s.sixty_fps=rate!=30;
            if(s.high_rate)s.new_renderer_rate=rate;
        }
        changed();
    };
    battle.note="Pictures a second in fights and the story. The game itself runs at the same speed.";
    screen.entries.push_back(battle);
    MenuEntry depth;depth.label="Background blur";
    depth.value=[&s]{return std::string(s.light_blur?"Light":"Original");};
    depth.adjust=[&s,changed](int){s.light_blur=!s.light_blur;changed();};
    depth.note="Fights: how blurred the distance is.";
    screen.entries.push_back(depth);
    // Looks that belong together are one row (the user, 2026-12-27: too many options); each keeps its own line in the settings file.
    screen.entries.push_back(together("Enhanced lighting",{&s.energy_light,&s.contact_shadows,&s.rich_colours},changed,"Fights: blasts light up what is near, soft shadows, vivid colours."));
    screen.entries.back().available=[&s]{return s.newRendererDraws() || s.super_sampling==4 || s.super_sampling>=16;};
    screen.entries.push_back(together("Anime shading",{&s.fighter_shading,&s.fighter_edge_light,&s.smooth_effects},changed,"Clean shadows and a thin light on the fighters, smoother beams."));
    screen.entries.back().available=[&s]{return s.newRendererDraws();};
    return screen;
}
inline MenuScreen controlsTab(MenuHost& host,Settings& s,std::function<void()> changed) {
    MenuScreen screen;
    screen.entries.push_back(menuAction("Button mapping",[&host,&s,changed]{host.menu.open(buttonMapping(host,s,changed));},"Keys and gamepad buttons."));
    screen.entries.push_back(number("Stick sensitivity",s.mapping.stick_sensitivity,50,200,10,"%",changed,"100%: the sticks as they are."));
    MenuEntry buttons;buttons.label="Button art";
    buttons.value=[&s]{return std::string(s.playstation_buttons?"PlayStation":"Xbox");};
    buttons.adjust=[&s,changed](int){s.playstation_buttons=!s.playstation_buttons;changed();};
    buttons.note="The buttons an HD texture pack shows.";
    screen.entries.push_back(buttons);
    screen.entries.push_back(toggle("Player 2 controller",s.second_controller,changed,"A second gamepad, or the keyboard with one gamepad."));
    return screen;
}
inline MenuScreen soundTab(Settings& s,std::function<void()> changed) {
    MenuScreen screen;
    screen.entries.push_back(number("Master volume",s.master_volume,0,100,5,"%",changed));
    screen.entries.push_back(number("Music",s.music_volume,0,100,5,"%",changed,"Music and the films' sound."));
    screen.entries.push_back(number("Voices",s.voice_volume,0,100,5,"%",changed,"The announcer and the characters."));
    screen.entries.push_back(number("Effects",s.effects_volume,0,100,5,"%",changed));
    return screen;
}
inline MenuScreen gameTab(MenuHost& host,Settings& s,std::function<void()> changed) {
    MenuScreen screen;
    screen.entries.push_back(toggle("Struggle buttons",s.struggle_buttons,changed,"Beam struggles and clashes: mash Square, not the sticks."));
    screen.entries.push_back(menuAction("Fast forward",[&host,&s,changed]{host.menu.open(fastForward(host,s,changed));},"Its key and button."));
    screen.entries.push_back(toggle("Quick start",s.quick_start,changed,"Straight to the main menu with your save. Next start."));
    return screen;
}
// The settings at tab `tab` (0 to 4), under `title`; `actions`: buttons under every tab's rows (MenuEntry::card); `game`: more
// rows of the Game tab.
inline MenuScreen settingsTabs(MenuHost& host,Settings& s,std::string title,std::function<void()> changed,std::vector<MenuEntry> actions,
                               std::function<std::optional<std::string>()> pack={},unsigned tab=0,std::vector<MenuEntry> game={}) {
    MenuScreen screen;
    switch(tab) {
    case 0:screen=graphicsTab(s,changed,[&host]{if(drawn_size)return drawn_size();const auto [width,height]=host.window().shownSize(640,448);return DrawnSize{width,height};},pack);break;
    case 1:screen=displayTab(host,s,changed);break;
    case 2:screen=controlsTab(host,s,changed);break;
    case 3:screen=soundTab(s,changed);break;
    default:screen=gameTab(host,s,changed);screen.entries.insert(screen.entries.end(),game.begin(),game.end());tab=4;break;
    }
    for(const auto& action:actions) {screen.entries.push_back(action);screen.entries.back().card=true;}
    screen.title=title;
    screen.tabs={"Graphics","Display","Controls","Sound","Game"};screen.tab=tab;
    screen.open_tab=[&host,&s,title,changed,actions,pack,game](unsigned next) {
        host.later([&host,&s,title,changed,actions,pack,game,next]{host.menu.swap(settingsTabs(host,s,title,changed,actions,pack,next,game));});
    };
    return screen;
}
}
