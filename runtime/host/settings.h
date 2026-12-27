// The player's settings: a typed record and its text form,
// one "key = value" per line. A missing key keeps its default, so older files stay readable; so does one whose line is
// damaged or unknown, which is said in the run's messages: the settings never keep a player from the game.
#pragma once
#include "host/connection_code.h"
#include "host/input_mapping.h"
#include "host/utf8.h"
#include "services/whole_file.h"
#include <cstdio>
#include <fstream>
#include <functional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

struct Settings {
    std::string disc;               // The game's disc image: a file name in the data folder (host/game_folders.h).
    bool fullscreen=false;
    unsigned window_scale=2;        // Window size as a multiple of the game's picture; the menu offers what fits the screen.
    bool show_frame_rate=false;
    bool variable_refresh=false;    // Pictures presented without waiting for the display's refresh, for VRR displays (gs/gpu/gpu_window_presenter.cpp).
    unsigned master_volume=100,music_volume=100,voice_volume=100,effects_volume=100; // Percent.
    bool hd_textures=false;         // The texture pack in data/textures (host/game_folders.h).
    unsigned super_sampling=1;      // Samples per pixel (1, 2, 4, 8, 16, 32); 4 and more draw at twice the resolution.
    bool widescreen=false;          // 16:9, drawn so by the game's C (decomp/include/pc_settings.h).
    bool light_blur=false;          // Fights: the background blurs a quarter as much (decomp/src/gfx/depth_blur.c).
    bool energy_light=false;        // Fights: blasts and beams light what is near them (decomp/src/gfx/look.c, gs/gpu/native/look.cpp).
    bool contact_shadows=false;     // Fights: it is darker where things meet (the same).
    bool rich_colours=false;        // Fights: stronger colours (the same).
    bool fighter_shading=false;     // Fighters in two clean tones (scene/shaders/scene.frag; the new renderer only).
    bool fighter_edge_light=false;  // A thin light along their edges (the same).
    bool smooth_effects=false;      // Fights: beams, blasts and lightning without steps (scene/effect_textures.h). The new renderer only.
    bool sixty_fps=false;           // Pictures between the frames of fights and the story's map and scenes (gs/gpu/in_between_frames.h).
    bool new_renderer=false;        // Fights and the story's scenes drawn by the new renderer, at the window's resolution (docs/renderer.md).
    unsigned new_renderer_rate=90; // Its pictures a second in fights and the story; 0: as many as the screen shows.
    bool high_rate=false;           // That rate at a resolution of the original renderer's too: the new one then draws at that size.
    bool newRendererDraws() const {return new_renderer || high_rate;}
    // The lines it draws at most, 0: as many as the window shows.
    unsigned newRendererLines() const {return new_renderer?0:super_sampling<4?448:super_sampling<16?896:1792;}
    // A window's picture of width x height with no more than `lines` lines.
    static std::pair<unsigned,unsigned> within(std::pair<unsigned,unsigned> size,unsigned lines) {
        const auto [width,height]=size;
        return !lines || height<=lines?size:std::pair{(width*lines+height/2)/height,lines};
    }
    bool playstation_buttons=true;  // HD textures: the pack's PlayStation button art (pack 2's "Original Buttons"), else its Xbox art.
    InputMapping mapping;           // Keys and gamepad buttons of the PS2 buttons.
    // Fast forward: a key (virtual-key code, 0 for none) and a gamepad button (Count for none), held
    // or pressed once to switch.
    unsigned fast_forward_key=0x09; // Tab.
    unsigned fast_forward_button=GamepadState::Count;
    bool fast_forward_toggle=false;
    bool quick_start=false; // The game starts at its main menu with the save loaded, logos, films and title passed unseen (probe/quick_start.h).
    bool struggle_buttons=true; // Two fighters struggle: Square in place of the sticks (decomp/src/battle/fighter_land.c).
    // Port 2 connected: a second gamepad, or the keyboard when there is one gamepad, plays as player 2
    // (host/input_mapping.h, PadPlaces).
    bool second_controller=false;
    // The card in slot 1: a folder name in the saves folder; empty: none (the game program then makes one).
    std::string memory_card;
    // Online battles (docs/plans/online/ONLINE_BATTLE_PLAN.md): the UDP port hosted or joined, the host's code or address
    // last joined (host/connection_code.h; digits, letters, '.' and '-'), the input delay in fields the host plays with (0: chosen from the round
    // trip), and whether the host opens its port on the router by UPnP.
    unsigned online_port=connection_code::usual_port;
    std::string online_address;
    unsigned online_delay=0;
    bool online_upnp=true;
    static constexpr unsigned max_window_scale=16;
    static constexpr const char* online_address_characters="0123456789abcdefghijklmnopqrstuvwxyz.-";
    bool operator==(const Settings&) const=default;

    std::string text() const {
        std::ostringstream out;
        out<<"disc = "<<disc<<"\nstick_sensitivity = "<<mapping.stick_sensitivity<<"\nfullscreen = "<<fullscreen<<"\nwindow_scale = "<<window_scale
           <<"\nshow_frame_rate = "<<show_frame_rate<<"\nvariable_refresh = "<<variable_refresh<<"\nmaster_volume = "<<master_volume<<"\nmusic_volume = "<<music_volume
           <<"\nvoice_volume = "<<voice_volume<<"\neffects_volume = "<<effects_volume<<"\nhd_textures = "<<hd_textures<<"\nsuper_sampling = "<<super_sampling<<"\nwidescreen = "<<widescreen<<"\nlight_blur = "<<light_blur<<"\nenergy_light = "<<energy_light<<"\ncontact_shadows = "<<contact_shadows<<"\nrich_colours = "<<rich_colours<<"\nsmooth_effects = "<<smooth_effects<<"\nfighter_shading = "<<fighter_shading<<"\nfighter_edge_light = "<<fighter_edge_light<<"\nsixty_fps = "<<sixty_fps<<"\nplaystation_buttons = "<<playstation_buttons<<"\nfast_forward_key = "<<fast_forward_key
           <<"\nfast_forward_button = "<<buttonName(fast_forward_button)<<"\nfast_forward_toggle = "<<fast_forward_toggle<<"\nquick_start = "<<quick_start<<"\nstruggle_buttons = "<<struggle_buttons
           <<"\nnew_renderer = "<<new_renderer<<"\nnew_renderer_rate = "<<new_renderer_rate<<"\nhigh_rate = "<<high_rate<<"\nsecond_controller = "<<second_controller<<"\nmemory_card = "<<memory_card
           <<"\nonline_port = "<<online_port<<"\nonline_address = "<<online_address<<"\nonline_delay = "<<online_delay<<"\nonline_upnp = "<<online_upnp<<"\n";
        for(unsigned n=0;n<16;++n)out<<"key_"<<PadScript::names[n]<<" = "<<unsigned(mapping.keys[n])<<"\n";
        for(unsigned n=0;n<16;++n)out<<"button_"<<PadScript::names[n]<<" = "<<buttonName(mapping.buttons[n])<<"\n";
        return out.str();
    }
    // `damaged` is told of each line that says nothing; without it the first one throws.
    static Settings parse(const std::string& text,const std::function<void(const std::string&)>& damaged={}) {
        Settings s;
        std::istringstream in(text);std::string line;
        while(std::getline(in,line)) {
            if(!line.empty() && line.back()=='\r')line.pop_back();
            if(line.empty())continue;
            try {s.take(line);} catch(const std::exception& e) {if(!damaged)throw;damaged(e.what());}
        }
        return s;
    }
    // One line of the file.
    void take(std::string line) {
        auto& s=*this;
        if(line.size()>2 && line.ends_with(" ="))line+=' '; // "key =" with nothing after it is an empty value.
        const auto at=line.find(" = ");
        if(at==std::string::npos)throw std::runtime_error("Settings line is not \"key = value\": "+line);
        const std::string key=line.substr(0,at),value=line.substr(at+3);
        const auto number=[&](unsigned low,unsigned high) {
            if(value.empty() || value.size()>5 || value.find_first_not_of("0123456789")!=std::string::npos)throw std::runtime_error("Setting "+key+" is not a number: "+value);
            const unsigned v=unsigned(std::stoul(value));
            if(v<low || v>high)throw std::runtime_error("Setting "+key+" is out of range: "+value);
            return v;
        };
        const auto button=[&](bool none_allowed) {
            for(unsigned b=0;b<GamepadState::Count;++b)if(value==GamepadState::names[b])return b;
            if(none_allowed && value=="none")return unsigned(GamepadState::Count);
            throw std::runtime_error("Setting "+key+" names no gamepad button: "+value);
        };
        if(key=="disc")s.disc=value;
        // Keys of older files (folders chosen in a dialog, cards taken off the list, the menu's buttons, and what is always on now: low input lag, fast loading, ...): no longer used.
        else if(key=="disc_folder" || key=="card_folder" || key=="hidden_card" || key=="overlay_start_select" || key=="low_input_lag"
                || key=="integer_scaling" || key=="hud_4_3" || key=="hd_outline" || key=="edge_smoothing" || key=="fast_loading") {}
        else if(key=="stick_sensitivity")s.mapping.stick_sensitivity=number(50,200);
        else if(key=="fullscreen")s.fullscreen=number(0,1);
        else if(key=="window_scale")s.window_scale=number(1,max_window_scale);
        else if(key=="show_frame_rate")s.show_frame_rate=number(0,1);
        else if(key=="variable_refresh")s.variable_refresh=number(0,1);
        else if(key=="master_volume")s.master_volume=number(0,100);
        else if(key=="music_volume")s.music_volume=number(0,100);
        else if(key=="voice_volume")s.voice_volume=number(0,100);
        else if(key=="effects_volume")s.effects_volume=number(0,100);
        else if(key=="hd_textures")s.hd_textures=number(0,1);
        else if(key=="widescreen")s.widescreen=number(0,1);
        else if(key=="light_blur" || key=="light_depth_of_field")s.light_blur=number(0,1);
        else if(key=="energy_light")s.energy_light=number(0,1);
        else if(key=="contact_shadows")s.contact_shadows=number(0,1);
        else if(key=="rich_colours")s.rich_colours=number(0,1);
        else if(key=="fighter_shading")s.fighter_shading=number(0,1);
        else if(key=="fighter_edge_light")s.fighter_edge_light=number(0,1);
        else if(key=="smooth_effects")s.smooth_effects=number(0,1);
        else if(key=="sixty_fps")s.sixty_fps=number(0,1);
        else if(key=="new_renderer")s.new_renderer=number(0,1);
        else if(key=="high_rate")s.high_rate=number(0,1);
        else if(key=="new_renderer_rate") {
            const auto rate=number(0,480);
            if(rate && rate<60)throw std::runtime_error("Setting new_renderer_rate is not 0 or 60 to 480: "+value);
            s.new_renderer_rate=rate;
        }
        else if(key=="playstation_buttons")s.playstation_buttons=number(0,1);
        else if(key=="super_sampling") {
            const auto samples=number(1,32);
            if(samples&(samples-1))throw std::runtime_error("Setting super_sampling is not 1, 2, 4, 8, 16 or 32: "+value);
            s.super_sampling=samples;
        }
        else if(key=="fast_forward_key")s.fast_forward_key=number(0,255);
        else if(key=="fast_forward_button")s.fast_forward_button=button(true);
        else if(key=="fast_forward_toggle")s.fast_forward_toggle=number(0,1);
        else if(key=="quick_start")s.quick_start=number(0,1);
        else if(key=="struggle_buttons")s.struggle_buttons=number(0,1);
        else if(key=="second_controller")s.second_controller=number(0,1);
        else if(key=="online_port")s.online_port=number(1,65535);
        else if(key=="online_delay")s.online_delay=number(0,8);
        else if(key=="online_upnp")s.online_upnp=number(0,1);
        else if(key=="online_address") {
            if(value.size()>253 || value.find_first_not_of(online_address_characters)!=std::string::npos)throw std::runtime_error("Setting online_address is not an address: "+value);
            s.online_address=value;
        }
        else if(key=="memory_card") {
            // One folder name. A full path (a card elsewhere, from an older file) is dropped; tools/run.py
            // then uses a card of user/cards.
            const bool full=(value.size()>2 && value[1]==':' && (value[2]=='\\' || value[2]=='/')) || value.starts_with("\\\\");
            if(full)return;
            if(value.find_first_of("/\\:*?\"<>|")!=std::string::npos || value==".." || value==".")throw std::runtime_error("Setting memory_card is not a folder name: "+value);
            s.memory_card=value;
        }
        else {
            const bool is_key=key.starts_with("key_"),is_button=key.starts_with("button_");
            unsigned index=16;
            if(is_key || is_button)for(unsigned n=0;n<16;++n)if(key.substr(is_key?4:7)==PadScript::names[n])index=n;
            if(index==16)throw std::runtime_error("Unknown setting: "+key);
            if(is_key)s.mapping.keys[index]=std::uint8_t(number(0,255));
            else s.mapping.buttons[index]=GamepadState::Button(button(false));
        }
    }
    // The settings in `path`; the usual ones when it cannot be read.
    static Settings load(const std::filesystem::path& path) {
        std::ifstream in(path,std::ios::binary);
        if(!in)std::fprintf(stderr,"Settings: %s cannot be read; the usual ones are used\n",utf8(path).c_str());
        std::ostringstream all;if(in)all<<in.rdbuf();
        return parse(all.str(),[](const std::string& why){std::fprintf(stderr,"Settings: a line is left out. %.200s\n",why.c_str());});
    }
    // Empty when they are saved, else why not; the file is then as it was.
    std::string save(const std::filesystem::path& path) const {
        const auto all=text();
        return whole_file::write(path,{reinterpret_cast<const std::uint8_t*>(all.data()),all.size()});
    }
    static std::string buttonName(unsigned button) {return button<GamepadState::Count?std::string(GamepadState::names[button]):"none";}
};
