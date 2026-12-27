// Which host key and which gamepad button press each PS2 button, and the mapping itself: host state
// in, the game's controller state out. No Win32 here; keys are virtual-key codes looked up through
// a caller-supplied predicate.
#pragma once
#include "host/gamepad.h"
#include "services/devices/pad_input.h"
#include "services/devices/pad_script.h"
#include <array>
#include <cstdint>
#include <functional>
#include <span>

struct InputMapping {
    // Per PS2 button, in the order of `PadScript::names`: select, l3, r3, start, up, right, down,
    // left, l2, r2, l1, r1, triangle, circle, cross, square.
    std::array<std::uint8_t,16> keys{0x08,'C','V',0x0D,0x26,0x27,0x28,0x25,'E','R','Q','W','S','X','Z','A'}; // Backspace, Enter, arrows.
    std::array<GamepadState::Button,16> buttons{GamepadState::Back,GamepadState::LeftStick,GamepadState::RightStick,GamepadState::Start,
        GamepadState::Up,GamepadState::Right,GamepadState::Down,GamepadState::Left,
        GamepadState::LeftTrigger,GamepadState::RightTrigger,GamepadState::LeftShoulder,GamepadState::RightShoulder,
        GamepadState::North,GamepadState::East,GamepadState::South,GamepadState::West};
    std::uint8_t deadzone=24; // A stick this close to its centre counts as at rest.
    unsigned stick_sensitivity=100; // Percent: how far from its centre the game sees a stick, against where it is.
    bool operator==(const InputMapping&) const=default;
};

// The controller state for the game: a PS2 button is pressed when its key or its gamepad button is;
// the sticks are the gamepad's (at rest without one).
inline PadInput mapInput(const InputMapping& mapping,const GamepadState& pad,const std::function<bool(std::uint8_t)>& key_down) {
    PadInput out;
    for(unsigned n=0;n<16;++n)
        if((mapping.keys[n] && key_down(mapping.keys[n])) || (pad.connected && pad.held(mapping.buttons[n])))out.pressed|=std::uint16_t(1u<<n);
    // A stick near its centre is at rest; beyond that its distance from the centre is scaled and
    // stops at the ends of the range.
    const auto axis=[&](std::uint8_t v) {
        if(v>=0x80-mapping.deadzone && v<=0x80+mapping.deadzone)return std::uint8_t(0x80);
        const int scaled=0x80+(int(v)-0x80)*int(mapping.stick_sensitivity)/100;
        return std::uint8_t(scaled<0?0:scaled>0xFF?0xFF:scaled);
    };
    if(pad.connected)out.sticks={axis(pad.rx),axis(pad.ry),axis(pad.lx),axis(pad.ly)};
    return out;
}

// A connected gamepad: its state, and a number that stays the same for the device while it is connected, and where the system
// allows it when it comes back.
struct HostPad {std::uint64_t id=0;GamepadState state;};
// The buttons of a gamepad that went down since they were last asked for.
struct PadPresses {std::uint64_t id=0;std::uint32_t buttons=0;};

// Which gamepad plays for whom. One player: the first gamepad, whichever is there. Two (the setting "Player 2 controller"):
// each gamepad keeps its player. With two the first plays port 1 with the keyboard and the second port 2; with one, it plays
// port 1 and the keyboard port 2; with none, the keyboard plays port 1. The place of one that is gone stays free until it
// comes back, or until a gamepad without a place presses a button (another one, or the same under a new number). Meanwhile
// the keyboard plays for the missing one, unless it is player 2's.
struct PlayerPads {GamepadState one,two;std::uint64_t id_one=0,id_two=0;bool keyboard_two=false;};
class PadPlaces {
public:
    PlayerPads assign(std::span<const HostPad> pads,bool two_players) {
        const auto find=[&](std::uint64_t id)->const HostPad* {
            for(const auto& pad:pads)if(id && pad.id==id)return &pad;
            return nullptr;
        };
        if(!two_players)places_={pads.empty()?0:pads[0].id,0};
        else for(const auto& pad:pads) {
            if(pad.id==places_[0] || pad.id==places_[1])continue;
            const bool first=find(places_[0]),second=find(places_[1]);
            // A place nobody had yet goes to the next gamepad, player 2's only while player 1's is there.
            if(!places_[0])places_[0]=pad.id;
            else if(first && !places_[1])places_[1]=pad.id;
            else if(pad.state.buttons && !first)places_[0]=pad.id;
            else if(pad.state.buttons && !second)places_[1]=pad.id;
        }
        PlayerPads out;
        if(const auto* pad=find(places_[0])) {out.one=pad->state;out.id_one=pad->id;}
        if(const auto* pad=find(places_[1])) {out.two=pad->state;out.id_two=pad->id;}
        out.keyboard_two=places_[0] && !out.id_two && (out.id_one || !places_[1]);
        return out;
    }
    std::uint64_t first() const {return places_[0];}

private:
    std::array<std::uint64_t,2> places_{}; // The gamepad of each player; 0: none yet.
};
inline std::uint32_t pressesOf(std::span<const PadPresses> pads,std::uint64_t id) {
    for(const auto& pad:pads)if(id && pad.id==id)return pad.buttons;
    return 0;
}

// What is held when the game gets the controls back (a menu closed, the window has the focus again) was not meant for it:
// each button counts only once it has been let go.
class HeldBefore {
public:
    void all() {held_=0xFFFF;}
    std::uint16_t field(std::uint16_t pressed) {held_&=pressed;return std::uint16_t(pressed&~held_);}
private:
    std::uint16_t held_=0;
};
// The same for the keyboard, which other windows use too: `down` tells whether a key is held.
class KeysHeldBefore {
public:
    void away(std::span<const std::uint8_t> keys,const std::function<bool(std::uint8_t)>& down) {for(const auto key:keys)held_[key]=down(key);}
    bool counts(std::uint8_t key,bool down) {if(!down)held_[key]=false;return down && !held_[key];}
private:
    std::array<bool,256> held_{};
};
