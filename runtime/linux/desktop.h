// The Linux desktop as this program needs it: one window, the keyboard, gamepads, sound, the clipboard and the file
// window. SDL3 does the work and is known to desktop.cpp only. Everything but the functions marked "any thread" belongs
// to the game's thread, which is the program's first one.
#pragma once
#include <array>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>
#include "host/input_mapping.h"

namespace desktop {
// Handles what happened since the last call: keys, gamepads, the window.
void pump();

class Window {
public:
    // `vulkan`: a GPU presenter draws it; otherwise draw() does. Sizes are in pixels of the screen.
    Window(const std::string& title,unsigned width,unsigned height,bool vulkan,std::optional<std::pair<int,int>> at);
    ~Window();
    Window(const Window&)=delete;
    Window& operator=(const Window&)=delete;
    void title(const std::string& text);
    void size(unsigned width,unsigned height);
    void fullscreen(bool on);
    std::pair<unsigned,unsigned> pixels() const;
    std::pair<unsigned,unsigned> screen() const; // Of the screen it is on.
    std::string screenName() const;
    double refreshRate() const; // Of that screen, a second; 60 where it does not say.
    bool focused() const;
    bool closeAsked() const;
    void raise();
    void attention();
    // The picture (0xAARRGGBB) into a rectangle of the window, black around it, pixels copied; then `over` one for one.
    struct Picture {const std::uint32_t* pixels=nullptr;unsigned width=0,height=0;};
    struct Place {int x=0,y=0,width=0,height=0;};
    void draw(Picture picture,Place at,Picture over,int over_x,int over_y);
    struct State;
    State& state() {return *state_;}
private:
    std::unique_ptr<State> state_;
};
std::pair<unsigned,unsigned> mainScreen(); // In pixels; 0 x 0 without a desktop.

// Any thread. `window` is a Window*.
bool minimized(void* window);
// Any thread: a Vulkan surface (a VkSurfaceKHR) for the window in `instance` (a VkInstance); 0 when there is none.
std::uint64_t vulkanSurface(void* window,void* instance);
// The instance extensions that surfaces need here; at least VK_KHR_surface.
std::vector<const char*> vulkanExtensions();

// Keys go by Windows' virtual-key codes, which the settings file stores (linux/key_codes.h).
bool keyDown(std::uint8_t key);
bool keyTapped(std::uint8_t key); // Held, or pressed since the pressed keys were last taken.
std::string keyName(unsigned key); // Empty when the keyboard has no such key.
// The keys that went down since the last call, however short.
std::array<bool,256> takePressedKeys();

// Every gamepad in the order they were connected. One that comes back has a new number here.
std::vector<HostPad> gamepads();
// The buttons that went down since the last call, for the gamepads of gamepads()' last answer.
std::vector<PadPresses> takePressedButtons();

// Sound: interleaved 16-bit samples. Throws std::runtime_error without a device.
class Sound {
public:
    Sound(unsigned rate,unsigned channels);
    ~Sound();
    Sound(const Sound&)=delete;
    Sound& operator=(const Sound&)=delete;
    unsigned queuedFrames() const;
    void write(std::span<const std::int16_t> samples);
    void clear();
private:
    void* stream_=nullptr;unsigned channels_;
};

void tell(const char* title,const std::string& text); // A box with a message, where there is a desktop.

bool copyText(const std::string& text);
std::string clipboardText(); // UTF-8.

// The desktop's window for opening a file; empty when the player closed it. Throws when the desktop has none.
std::filesystem::path chooseFile(void* window,const std::filesystem::path& start,const char* what,const char* endings);
std::filesystem::path downloads(),documents(); // Empty when the desktop names none.

struct Image {unsigned width=0,height=0;std::vector<std::uint32_t> bgra;}; // Alpha not multiplied.
Image readPng(const std::filesystem::path& path); // Empty when it cannot be read.
}
