#include "host/live_settings.h"
#include "host/environment.h"
#include <cstring>
#include <set>
#include <stdexcept>

namespace live_settings {
namespace {
bool off(const char* name) {const char* v=std::getenv(name);return v && std::string_view(v)=="0";}
const std::uint8_t* pictures=nullptr; // PcSettings.fightPictures.

// A switch's value, or none (null): unless it was set before the program began.
void put(const char* name,const char* value) {
    static std::set<std::string> ours;
    if(!ours.contains(name) && std::getenv(name))return;
    ours.insert(name);
    setVariable(name,value); // An empty value removes it.
}
}

void write(const Settings& s) {
    const auto flag=[](const char* name,bool on) {put(name,on?"1":nullptr);};
    const bool online=std::getenv("BT2_NET")!=nullptr;
    const std::string folder=pack();
    put("BT2_HD_TEXTURES",s.hd_textures && !folder.empty()?folder.c_str():nullptr);
    put("BT2_HD_BUTTONS",s.playstation_buttons?nullptr:"xbox");
    put("BT2_SUPER_SAMPLING",std::to_string(s.originalSamples()).c_str());
    flag("BT2_WIDESCREEN",s.widescreen);
    flag("BT2_SIXTY_FPS",s.frame_rate!=30); // The original renderer's, when it draws alone.
    flag("BT2_SCENE",!s.original_renderer);
    put("BT2_SCENE_LINES",s.newRendererLines()?std::to_string(s.newRendererLines()).c_str():nullptr);
    put("BT2_SCENE_RATE",s.frame_rate?std::to_string(s.frame_rate).c_str():"screen");
    put("BT2_BACKGROUND_BLUR",s.background_blur==Settings::FullBlur?nullptr:s.background_blur==Settings::LightBlur?"1":"0"); // 1: light, 0: none.
    flag("BT2_FINE_EDGES",s.fine_edges);
    flag("BT2_ENERGY_LIGHT",s.energy_light);
    flag("BT2_CONTACT_SHADOWS",s.contact_shadows);
    flag("BT2_RICH_COLOURS",s.rich_colours);
    flag("BT2_FIGHTER_SHADING",s.fighter_shading);
    flag("BT2_FIGHTER_EDGE_LIGHT",s.fighter_edge_light);
    flag("BT2_SMOOTH_EFFECTS",s.smooth_effects);
    flag("BT2_QUICK_START",s.quick_start && !online);
    flag("BT2_VARIABLE_REFRESH",s.variable_refresh);
    // Always on: the game computes the same with them and nothing gets slower or worse. 0 by hand, for comparisons.
    for(const char* always:{"BT2_LOW_INPUT_LAG","BT2_FAST_LOADING","BT2_EDGE_FILTER"})put(always,"1");
    flag("BT2_STRUGGLE_BUTTONS",s.struggle_buttons);
    variable_refresh=on("BT2_VARIABLE_REFRESH");
}

std::uint32_t fightPictures() {
    std::uint32_t count=0;
    if(pictures)std::memcpy(&count,pictures,4);
    return count;
}

std::uint32_t fightsBegun() {
    std::uint32_t count=0;
    if(pictures)std::memcpy(&count,pictures+48,4); // PcSettings.fightsBegun.
    return count;
}

void toGame(std::span<std::uint8_t> memory) {
    constexpr std::size_t settings=0x000FFF00; // PcSettings.
    const char* side=std::getenv("BT2_ONLINE_VIEW");
    const std::int32_t values[]{on("BT2_STRUGGLE_BUTTONS"),side?std::atoi(side):0};
    std::memcpy(memory.data()+settings,values,sizeof values);
    pictures=memory.data()+settings+sizeof values;
    // The bloom in one pass (gs/gpu/native/bloom.cpp; BT2_NATIVE_BLOOM=0: the game's own), which wants 4, 16 or 32 samples a pixel.
    const char* samples=std::getenv("BT2_SUPER_SAMPLING");
    // Not with the new renderer (scene/scene_live.h), which draws the game's own.
    const bool scene=on("BT2_SCENE"),bloom=!scene && !off("BT2_NATIVE_BLOOM") && samples && (std::atoi(samples)==4 || std::atoi(samples)==16 || std::atoi(samples)==32);
    const std::int32_t picture[]{on("BT2_WIDESCREEN"),off("BT2_BACKGROUND_BLUR")?2:on("BT2_BACKGROUND_BLUR"),bloom,(scene || on("BT2_SIXTY_FPS")) && !off("BT2_NAMED_PARTS")};
    std::memcpy(memory.data()+settings+sizeof values+4,picture,sizeof picture);
    // The look of fights (gs/gpu/native/look.cpp), which wants 4, 16 or 32 samples a pixel: PcSettings.isEnergyLight on.
    const int rate=samples?std::atoi(samples):1;
    const bool look=scene || rate==4 || rate==16 || rate==32; // The new renderer draws them at any size (scene/scene_look.h).
    const std::int32_t looks[]{look && on("BT2_ENERGY_LIGHT"),look && on("BT2_CONTACT_SHADOWS"),look && on("BT2_RICH_COLOURS")};
    std::memcpy(memory.data()+settings+44,looks,sizeof looks);
    // BT2_DEBUG_ATTACK=<state> (tool runs; decomp/src/battle/debug_attack.c): side 0 attacks by itself, 0xB9 for example; all: each of its large attacks.
    const char* attack=std::getenv("BT2_DEBUG_ATTACK");
    if(attack && std::getenv("BT2_PLAYER_SETTINGS"))throw std::runtime_error("BT2_DEBUG_ATTACK is for tool runs, not a player's session");
    const std::int32_t state=!attack?0:std::string_view(attack)=="all"?-1:std::int32_t(std::stoul(attack,nullptr,0));
    std::memcpy(memory.data()+settings+64,&state,sizeof state);
}

void atStart() {
    if(const char* path=std::getenv("BT2_PLAYER_SETTINGS")) {
        write(Settings::load(path));
    }
    variable_refresh=on("BT2_VARIABLE_REFRESH");
}
}
