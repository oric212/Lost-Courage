// The player's settings as the switches the program reads (BT2_...), at the start and again whenever the in-game menu
// changed one: the menu's changes take effect in the running game.
#pragma once
#include "host/settings.h"
#include <atomic>
#include <cstdlib>
#include <span>
#include <string>
#include <string_view>

namespace live_settings {
inline bool on(const char* name) {const char* v=std::getenv(name);return v && std::string_view(v)=="1";}

// Read by other threads for every picture.
inline std::atomic<bool> variable_refresh{false};

// Whether this is a player's run, whose settings may change: what a setting needs is then ready from the start.
inline bool playing() {static const bool is=std::getenv("BT2_PLAYER_SETTINGS")!=nullptr;return is;}
// The HD texture pack's folder (BT2_TEXTURE_PACK, given by tools/run.py); empty: none.
inline std::string pack() {const char* v=std::getenv("BT2_TEXTURE_PACK");return v?v:"";}

// Sets the switches from `settings`. A switch that was set by hand as the run started keeps its value.
void write(const Settings& settings);
// The settings that the game's own C reads (decomp/include/pc_settings.h), written to its memory.
void toGame(std::span<std::uint8_t> memory);
// The pictures of fights so far, counted by the game's C: it grows while a fight runs and stands still in the menus.
std::uint32_t fightPictures();
// The fights begun so far, counted as their loading is over, before their first picture.
std::uint32_t fightsBegun();
// At the program's start: the switches from the settings file of a player's run (BT2_PLAYER_SETTINGS), if it is one.
void atStart();
}
