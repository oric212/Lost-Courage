// HostInput (host/host_input.h) on Linux: the keyboard and gamepads of the desktop (linux/desktop.h), read on the game's
// thread. Every press arrives as an event, so none between two fields is missed.
#pragma once
#include "host/input_mapping.h"
#include "linux/desktop.h"
#include "linux/key_codes.h"
#include <array>
#include <cstdint>
#include <vector>

class HostInput {
public:
    GamepadState gamepad() {
        const auto pads=gamepads();
        for(const auto& pad:pads)if(pad.id==places_.first())return pad.state;
        return pads.empty()?GamepadState{}:pads.front().state;
    }
    PlayerPads players(bool two) {return places_.assign(gamepads(),two);}
    std::vector<HostPad> gamepads() {return desktop::gamepads();}
    void sampleBetweenFields(const std::vector<std::uint8_t>& /*keys*/) {}
    struct Pressed {std::vector<PadPresses> pads;std::array<bool,256> keys{};};
    Pressed takePressed() {return {desktop::takePressedButtons(),desktop::takePressedKeys()};}
    static bool keyDown(std::uint8_t key) {return desktop::keyDown(key);}
    static bool keyTapped(std::uint8_t key) {return desktop::keyTapped(key);}
private:
    PadPlaces places_;
};
