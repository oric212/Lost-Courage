// HostInput (host/host_input.h) on Linux: the keyboard and gamepads of the desktop (linux/desktop.h), read on the game's
// thread. Every press arrives as an event, so none between two fields is missed.
#pragma once
#include "host/gamepad.h"
#include "linux/desktop.h"
#include "linux/key_codes.h"
#include <array>
#include <cstdint>
#include <vector>

class HostInput {
public:
    GamepadState gamepad() {
        const auto pads=gamepads();
        return pads.empty()?GamepadState{}:pads.front();
    }
    std::vector<GamepadState> gamepads() {return desktop::gamepads();}
    void sampleBetweenFields(const std::vector<std::uint8_t>& /*keys*/) {}
    struct Pressed {std::vector<std::uint32_t> pads;std::array<bool,256> keys{};};
    Pressed takePressed() {return {desktop::takePressedButtons(),desktop::takePressedKeys()};}
    static bool keyDown(std::uint8_t key) {return desktop::keyDown(key);}
    static bool keyTapped(std::uint8_t key) {return desktop::keyTapped(key);}
};
