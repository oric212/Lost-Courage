#include "linux/desktop.h"
#include "linux/key_codes.h"
#include "host/stall_watchdog.h"
#include <SDL3/SDL.h>
#include <SDL3/SDL_vulkan.h>
#include <algorithm>
#include <atomic>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <stdexcept>
#include <thread>

namespace desktop {
namespace {
std::runtime_error failure(const std::string& what) {return std::runtime_error(what+": "+SDL_GetError());}

// Made before main: SDL ends after the program's sound device and window, which may be static and older than SDL's start.
struct Ending {~Ending() {SDL_Quit();}} ending;

bool start(SDL_InitFlags part) {
    if(SDL_WasInit(part)==part)return true;
    static const bool prepared=[] {
        SDL_SetHint(SDL_HINT_NO_SIGNAL_HANDLERS,"1");              // Ctrl+C ends the program as usual.
        SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS,"1"); // PlayerSession decides what counts without the focus.
        SDL_SetHint(SDL_HINT_VIDEO_ALLOW_SCREENSAVER,"0");
        SDL_SetHint(SDL_HINT_QUIT_ON_LAST_WINDOW_CLOSE,"0");
        SDL_SetHint(SDL_HINT_AUDIO_DEVICE_SAMPLE_FRAMES,"512");     // About 11 ms: the queue's level is steered finely.
        SDL_SetAppMetadata("Lost Courage",nullptr,"lost-courage");
        return true;
    }();
    return prepared && SDL_InitSubSystem(part);
}

// ---- Keys. The held ones are followed from the events, so a tap between two looks is not lost.
struct Keys {
    std::array<std::uint8_t,256> scancode{}; // By virtual-key code; 0: none.
    std::array<bool,SDL_SCANCODE_COUNT> down{},pressed{};
    bool named=false;
};
Keys keys;

void nameKeys() {
    auto& at=keys.scancode;at.fill(0);
    const auto set=[&](unsigned key,SDL_Scancode code){at[key]=std::uint8_t(code);};
    // Letters and signs lie where the keyboard's layout has them, as on Windows; the rest by their place.
    const auto typed=[&](unsigned key,SDL_Keycode sign,SDL_Scancode usual) {
        SDL_Keymod with=SDL_KMOD_NONE;
        const auto code=SDL_GetScancodeFromKey(sign,&with);
        set(key,code!=SDL_SCANCODE_UNKNOWN && with==SDL_KMOD_NONE?code:usual);
    };
    for(unsigned n=0;n<26;++n)typed('A'+n,SDLK_A+n,SDL_Scancode(SDL_SCANCODE_A+n));
    for(unsigned n=0;n<10;++n) {
        set('0'+n,n?SDL_Scancode(SDL_SCANCODE_1+n-1):SDL_SCANCODE_0);
        set(VK_NUMPAD0+n,n?SDL_Scancode(SDL_SCANCODE_KP_1+n-1):SDL_SCANCODE_KP_0);
    }
    for(unsigned n=0;n<12;++n) {set(0x70+n,SDL_Scancode(SDL_SCANCODE_F1+n));set(0x7C+n,SDL_Scancode(SDL_SCANCODE_F13+n));}
    typed(0xBA,SDLK_SEMICOLON,SDL_SCANCODE_SEMICOLON);typed(0xBB,SDLK_EQUALS,SDL_SCANCODE_EQUALS);typed(0xBC,SDLK_COMMA,SDL_SCANCODE_COMMA);
    typed(VK_OEM_MINUS,SDLK_MINUS,SDL_SCANCODE_MINUS);typed(VK_OEM_PERIOD,SDLK_PERIOD,SDL_SCANCODE_PERIOD);typed(0xBF,SDLK_SLASH,SDL_SCANCODE_SLASH);
    typed(0xC0,SDLK_GRAVE,SDL_SCANCODE_GRAVE);typed(0xDB,SDLK_LEFTBRACKET,SDL_SCANCODE_LEFTBRACKET);typed(0xDC,SDLK_BACKSLASH,SDL_SCANCODE_BACKSLASH);
    typed(0xDD,SDLK_RIGHTBRACKET,SDL_SCANCODE_RIGHTBRACKET);typed(0xDE,SDLK_APOSTROPHE,SDL_SCANCODE_APOSTROPHE);
    struct Place {unsigned key;SDL_Scancode code;};
    static constexpr Place places[]={
        {VK_BACK,SDL_SCANCODE_BACKSPACE},{VK_TAB,SDL_SCANCODE_TAB},{0x0C,SDL_SCANCODE_CLEAR},{VK_RETURN,SDL_SCANCODE_RETURN},{0x13,SDL_SCANCODE_PAUSE},
        {0x14,SDL_SCANCODE_CAPSLOCK},{VK_ESCAPE,SDL_SCANCODE_ESCAPE},{VK_SPACE,SDL_SCANCODE_SPACE},{VK_PRIOR,SDL_SCANCODE_PAGEUP},{VK_NEXT,SDL_SCANCODE_PAGEDOWN},
        {0x23,SDL_SCANCODE_END},{0x24,SDL_SCANCODE_HOME},{VK_LEFT,SDL_SCANCODE_LEFT},{VK_UP,SDL_SCANCODE_UP},{VK_RIGHT,SDL_SCANCODE_RIGHT},
        {VK_DOWN,SDL_SCANCODE_DOWN},{0x2C,SDL_SCANCODE_PRINTSCREEN},{VK_INSERT,SDL_SCANCODE_INSERT},{0x2E,SDL_SCANCODE_DELETE},
        {0x5B,SDL_SCANCODE_LGUI},{0x5C,SDL_SCANCODE_RGUI},{0x5D,SDL_SCANCODE_APPLICATION},{0x6A,SDL_SCANCODE_KP_MULTIPLY},{0x6B,SDL_SCANCODE_KP_PLUS},
        {VK_SUBTRACT,SDL_SCANCODE_KP_MINUS},{VK_DECIMAL,SDL_SCANCODE_KP_PERIOD},{0x6F,SDL_SCANCODE_KP_DIVIDE},{0x90,SDL_SCANCODE_NUMLOCKCLEAR},
        {0x91,SDL_SCANCODE_SCROLLLOCK},{0xA0,SDL_SCANCODE_LSHIFT},{0xA1,SDL_SCANCODE_RSHIFT},{0xA2,SDL_SCANCODE_LCTRL},{0xA3,SDL_SCANCODE_RCTRL},
        {0xA4,SDL_SCANCODE_LALT},{0xA5,SDL_SCANCODE_RALT},{0xE2,SDL_SCANCODE_NONUSBACKSLASH}};
    for(const auto& p:places)set(p.key,p.code);
    keys.named=true;
}
// Whether a key is held (or was pressed), with the codes that stand for two keys of the keyboard.
bool look(const std::array<bool,SDL_SCANCODE_COUNT>& in,unsigned key) {
    if(!keys.named)nameKeys();
    switch(key) {
    case VK_SHIFT:return in[SDL_SCANCODE_LSHIFT] || in[SDL_SCANCODE_RSHIFT];
    case VK_CONTROL:return in[SDL_SCANCODE_LCTRL] || in[SDL_SCANCODE_RCTRL];
    case VK_MENU:return in[SDL_SCANCODE_LALT] || in[SDL_SCANCODE_RALT];
    case VK_RETURN:return in[SDL_SCANCODE_RETURN] || in[SDL_SCANCODE_KP_ENTER];
    default:return key<256 && keys.scancode[key] && in[keys.scancode[key]];
    }
}

// ---- Gamepads.
struct Pad {SDL_JoystickID id;SDL_Gamepad* handle;std::uint32_t held=0,pressed=0;bool listed=false;};
std::vector<Pad> pads;

constexpr std::pair<SDL_GamepadButton,GamepadState::Button> buttons[]={
    {SDL_GAMEPAD_BUTTON_SOUTH,GamepadState::South},{SDL_GAMEPAD_BUTTON_EAST,GamepadState::East},{SDL_GAMEPAD_BUTTON_WEST,GamepadState::West},
    {SDL_GAMEPAD_BUTTON_NORTH,GamepadState::North},{SDL_GAMEPAD_BUTTON_LEFT_SHOULDER,GamepadState::LeftShoulder},
    {SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER,GamepadState::RightShoulder},{SDL_GAMEPAD_BUTTON_BACK,GamepadState::Back},
    {SDL_GAMEPAD_BUTTON_START,GamepadState::Start},{SDL_GAMEPAD_BUTTON_LEFT_STICK,GamepadState::LeftStick},
    {SDL_GAMEPAD_BUTTON_RIGHT_STICK,GamepadState::RightStick},{SDL_GAMEPAD_BUTTON_DPAD_UP,GamepadState::Up},
    {SDL_GAMEPAD_BUTTON_DPAD_DOWN,GamepadState::Down},{SDL_GAMEPAD_BUTTON_DPAD_LEFT,GamepadState::Left},
    {SDL_GAMEPAD_BUTTON_DPAD_RIGHT,GamepadState::Right},{SDL_GAMEPAD_BUTTON_GUIDE,GamepadState::Guide}};
GamepadState read(SDL_Gamepad* pad) {
    GamepadState s;
    s.connected=SDL_GamepadConnected(pad);
    if(!s.connected)return s;
    for(const auto& [from,to]:buttons)if(SDL_GetGamepadButton(pad,from))s.buttons|=1u<<to;
    constexpr int pulled=32767*30/255; // As far as Windows' controllers count a trigger as pulled.
    if(SDL_GetGamepadAxis(pad,SDL_GAMEPAD_AXIS_LEFT_TRIGGER)>pulled)s.buttons|=1u<<GamepadState::LeftTrigger;
    if(SDL_GetGamepadAxis(pad,SDL_GAMEPAD_AXIS_RIGHT_TRIGGER)>pulled)s.buttons|=1u<<GamepadState::RightTrigger;
    const auto axis=[&](SDL_GamepadAxis a){return std::uint8_t((SDL_GetGamepadAxis(pad,a)+32768)>>8);};
    s.lx=axis(SDL_GAMEPAD_AXIS_LEFTX);s.ly=axis(SDL_GAMEPAD_AXIS_LEFTY);s.rx=axis(SDL_GAMEPAD_AXIS_RIGHTX);s.ry=axis(SDL_GAMEPAD_AXIS_RIGHTY);
    return s;
}
void followTriggers(SDL_JoystickID id) { // They come as axes, not as buttons.
    constexpr std::uint32_t triggers=1u<<GamepadState::LeftTrigger|1u<<GamepadState::RightTrigger;
    for(auto& pad:pads)if(pad.id==id) {
        const auto now=read(pad.handle).buttons&triggers;
        pad.pressed|=now&~pad.held;pad.held=now;
    }
}
void startGamepads() {
    static bool tried=false;
    if(tried)return;
    tried=true;
    if(!start(SDL_INIT_GAMEPAD))SDL_Log("No gamepads: %s",SDL_GetError());
}
}

// ---- The window.
struct Window::State {
    SDL_Window* handle=nullptr;
    bool close_asked=false;
    std::atomic<bool> minimized{false};
};
namespace {Window::State* open_window=nullptr;}

void pump() {
    SDL_Event e;
    while(SDL_PollEvent(&e)) {
        const bool ours=open_window && e.type>=SDL_EVENT_WINDOW_FIRST && e.type<=SDL_EVENT_WINDOW_LAST && e.window.windowID==SDL_GetWindowID(open_window->handle);
        switch(e.type) {
        case SDL_EVENT_KEY_DOWN:case SDL_EVENT_KEY_UP:
            if(e.key.scancode<SDL_SCANCODE_COUNT) {
                if(e.key.down && !e.key.repeat)keys.pressed[e.key.scancode]=true;
                keys.down[e.key.scancode]=e.key.down;
            }
            break;
        case SDL_EVENT_KEYMAP_CHANGED:keys.named=false;break;
        case SDL_EVENT_GAMEPAD_ADDED:
            if(std::none_of(pads.begin(),pads.end(),[&](const Pad& p){return p.id==e.gdevice.which;}))
                if(auto* const handle=SDL_OpenGamepad(e.gdevice.which))pads.push_back({e.gdevice.which,handle});
            break;
        case SDL_EVENT_GAMEPAD_REMOVED:
            std::erase_if(pads,[&](const Pad& p){if(p.id!=e.gdevice.which)return false;SDL_CloseGamepad(p.handle);return true;});
            break;
        case SDL_EVENT_GAMEPAD_BUTTON_DOWN: { // Counted by itself: the button may be up again already.
            for(auto& pad:pads)if(pad.id==e.gbutton.which)
                for(const auto& [from,to]:buttons)if(from==e.gbutton.button)pad.pressed|=1u<<to;
            break;
        }
        case SDL_EVENT_GAMEPAD_AXIS_MOTION:
            if(e.gaxis.axis==SDL_GAMEPAD_AXIS_LEFT_TRIGGER || e.gaxis.axis==SDL_GAMEPAD_AXIS_RIGHT_TRIGGER)followTriggers(e.gaxis.which);
            break;
        case SDL_EVENT_QUIT:if(open_window)open_window->close_asked=true;break;
        case SDL_EVENT_WINDOW_CLOSE_REQUESTED:if(ours)open_window->close_asked=true;break;
        case SDL_EVENT_WINDOW_MINIMIZED:if(ours)open_window->minimized=true;break;
        case SDL_EVENT_WINDOW_RESTORED:case SDL_EVENT_WINDOW_MAXIMIZED:case SDL_EVENT_WINDOW_SHOWN:if(ours)open_window->minimized=false;break;
        case SDL_EVENT_WINDOW_FOCUS_LOST:keys.down.fill(false);break;
        default:break;
        }
    }
}

Window::Window(const std::string& title,unsigned width,unsigned height,bool vulkan,std::optional<std::pair<int,int>> at):state_(std::make_unique<State>()) {
    if(!start(SDL_INIT_VIDEO))throw failure("Viewer: no desktop to open a window on");
    const auto properties=SDL_CreateProperties();
    SDL_SetStringProperty(properties,SDL_PROP_WINDOW_CREATE_TITLE_STRING,title.c_str());
    // Asked for in the screen's own units; size() below then makes it the wanted pixels.
    SDL_SetNumberProperty(properties,SDL_PROP_WINDOW_CREATE_WIDTH_NUMBER,width);
    SDL_SetNumberProperty(properties,SDL_PROP_WINDOW_CREATE_HEIGHT_NUMBER,height);
    SDL_SetBooleanProperty(properties,SDL_PROP_WINDOW_CREATE_RESIZABLE_BOOLEAN,true);
    SDL_SetBooleanProperty(properties,SDL_PROP_WINDOW_CREATE_HIGH_PIXEL_DENSITY_BOOLEAN,true);
    if(vulkan)SDL_SetBooleanProperty(properties,SDL_PROP_WINDOW_CREATE_VULKAN_BOOLEAN,true);
    if(at) {SDL_SetNumberProperty(properties,SDL_PROP_WINDOW_CREATE_X_NUMBER,at->first);SDL_SetNumberProperty(properties,SDL_PROP_WINDOW_CREATE_Y_NUMBER,at->second);}
    state_->handle=SDL_CreateWindowWithProperties(properties);
    SDL_DestroyProperties(properties);
    if(!state_->handle)throw failure("Viewer window creation failed");
    open_window=state_.get();
    if(SDL_GetWindowPixelDensity(state_->handle)!=1.0f)size(width,height);
    pump();
}
Window::~Window() {
    if(open_window==state_.get())open_window=nullptr;
    SDL_DestroyWindow(state_->handle);
}
void Window::title(const std::string& text) {SDL_SetWindowTitle(state_->handle,text.c_str());}
void Window::size(unsigned width,unsigned height) {
    const float density=std::max(SDL_GetWindowPixelDensity(state_->handle),0.1f);
    SDL_SetWindowSize(state_->handle,std::max(1,int(float(width)/density+0.5f)),std::max(1,int(float(height)/density+0.5f)));
}
void Window::fullscreen(bool on) {
    SDL_SetWindowFullscreen(state_->handle,on);
    SDL_SyncWindow(state_->handle); // The desktop answers in its own time (a moment at most): the size asked for next is then the new one.
}
std::pair<unsigned,unsigned> Window::pixels() const {
    int w=0,h=0;SDL_GetWindowSizeInPixels(state_->handle,&w,&h);
    return {unsigned(std::max(w,1)),unsigned(std::max(h,1))};
}
namespace {
std::pair<unsigned,unsigned> sizeOf(SDL_DisplayID display) {
    const auto* const mode=display?SDL_GetDesktopDisplayMode(display):nullptr;
    if(!mode)return {0,0};
    return {unsigned(float(mode->w)*mode->pixel_density+0.5f),unsigned(float(mode->h)*mode->pixel_density+0.5f)};
}
}
std::pair<unsigned,unsigned> Window::screen() const {return sizeOf(SDL_GetDisplayForWindow(state_->handle));}
double Window::refreshRate() const {
    const auto* const mode=SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(state_->handle));
    return mode && mode->refresh_rate>=2?double(mode->refresh_rate):60;
}
std::string Window::screenName() const {
    const char* const name=SDL_GetDisplayName(SDL_GetDisplayForWindow(state_->handle));
    return name?name:"a screen without a name";
}
bool Window::focused() const {return (SDL_GetWindowFlags(state_->handle)&SDL_WINDOW_INPUT_FOCUS)!=0;}
bool Window::closeAsked() const {return state_->close_asked;}
void Window::raise() {SDL_RaiseWindow(state_->handle);}
void Window::attention() {SDL_RaiseWindow(state_->handle);SDL_FlashWindow(state_->handle,SDL_FLASH_UNTIL_FOCUSED);}

void Window::draw(Picture picture,Place at,Picture over,int over_x,int over_y) {
    auto* const target=SDL_GetWindowSurface(state_->handle);
    if(!target)return; // Minimized, or between two sizes: the next picture comes.
    SDL_FillSurfaceRect(target,nullptr,SDL_MapSurfaceRGB(target,0,0,0)); // Shown only when the picture is in it.
    const auto copy=[&](const Picture& p,SDL_Rect to) {
        if(!p.pixels || !p.width || !p.height)return;
        auto* const from=SDL_CreateSurfaceFrom(int(p.width),int(p.height),SDL_PIXELFORMAT_XRGB8888,const_cast<std::uint32_t*>(p.pixels),int(p.width*4));
        if(!from)return;
        SDL_BlitSurfaceScaled(from,nullptr,target,&to,SDL_SCALEMODE_NEAREST);
        SDL_DestroySurface(from);
    };
    copy(picture,{at.x,at.y,at.width,at.height});
    copy(over,{over_x,over_y,int(over.width),int(over.height)});
    SDL_UpdateWindowSurface(state_->handle);
}

std::pair<unsigned,unsigned> mainScreen() {return start(SDL_INIT_VIDEO)?sizeOf(SDL_GetPrimaryDisplay()):std::pair{0u,0u};}
bool minimized(void* window) {return static_cast<Window*>(window)->state().minimized;}
std::uint64_t vulkanSurface(void* window,void* instance) {
    VkSurfaceKHR surface{};
    if(!SDL_Vulkan_CreateSurface(static_cast<Window*>(window)->state().handle,static_cast<VkInstance>(instance),nullptr,&surface)) {
        SDL_Log("No Vulkan surface for the window: %s",SDL_GetError());
        return 0;
    }
    return reinterpret_cast<std::uint64_t>(surface);
}
std::vector<const char*> vulkanExtensions() {
    // Runs without a window (scripted ones) need no desktop.
    const bool wanted=std::getenv("DISPLAY") || std::getenv("WAYLAND_DISPLAY") || std::getenv("SDL_VIDEO_DRIVER");
    if(wanted && start(SDL_INIT_VIDEO) && SDL_Vulkan_LoadLibrary(nullptr)) {
        Uint32 count=0;
        if(const auto* const names=SDL_Vulkan_GetInstanceExtensions(&count);names && count)return {names,names+count};
    }
    return {"VK_KHR_surface"};
}

// ---- What the game asks of keys and gamepads.
bool keyDown(std::uint8_t key) {return look(keys.down,key);}
bool keyTapped(std::uint8_t key) {return look(keys.down,key) || look(keys.pressed,key);}
std::array<bool,256> takePressedKeys() {
    std::array<bool,256> out{};
    for(unsigned key=0;key<256;++key)out[key]=look(keys.pressed,key);
    keys.pressed.fill(false);
    return out;
}
std::string keyName(unsigned key) {
    if(key==VK_SHIFT)return "Shift";
    if(key==VK_CONTROL)return "Ctrl";
    if(key==VK_MENU)return "Alt";
    if(!keys.named)nameKeys();
    if(key>255 || !keys.scancode[key])return {};
    const auto code=SDL_Scancode(keys.scancode[key]);
    const char* name=SDL_WasInit(SDL_INIT_VIDEO)?SDL_GetKeyName(SDL_GetKeyFromScancode(code,SDL_KMOD_NONE,false)):"";
    if(!*name)name=SDL_GetScancodeName(code);
    return name;
}
std::vector<HostPad> gamepads() {
    startGamepads();
    pump();
    std::vector<HostPad> out;
    for(auto& pad:pads) {
        const auto state=read(pad.handle);
        pad.listed=state.connected;
        if(state.connected)out.push_back({pad.id,state});
    }
    return out;
}
std::vector<PadPresses> takePressedButtons() {
    std::vector<PadPresses> out;
    for(auto& pad:pads)if(pad.listed)out.push_back({pad.id,std::exchange(pad.pressed,0)});
    return out;
}

// ---- Sound.
Sound::Sound(unsigned rate,unsigned channels):channels_(channels) {
    if(!start(SDL_INIT_AUDIO))throw failure("Cannot open the audio device");
    const SDL_AudioSpec form{SDL_AUDIO_S16,int(channels),int(rate)};
    auto* const stream=SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK,&form,nullptr,nullptr);
    if(!stream)throw failure("Cannot open the audio device");
    stream_=stream;
    if(!SDL_ResumeAudioStreamDevice(stream)) {const auto why=failure("Cannot start the audio device");SDL_DestroyAudioStream(stream);throw why;}
}
Sound::~Sound() {SDL_DestroyAudioStream(static_cast<SDL_AudioStream*>(stream_));}
unsigned Sound::queuedFrames() const {return unsigned(std::max(SDL_GetAudioStreamQueued(static_cast<SDL_AudioStream*>(stream_)),0))/(channels_*2);}
void Sound::write(std::span<const std::int16_t> samples) {
    if(!SDL_PutAudioStreamData(static_cast<SDL_AudioStream*>(stream_),samples.data(),int(samples.size_bytes())))throw failure("Audio device write failed");
}
void Sound::clear() {SDL_ClearAudioStream(static_cast<SDL_AudioStream*>(stream_));}

// ---- The rest of the desktop.
bool copyText(const std::string& text) {return start(SDL_INIT_VIDEO) && SDL_SetClipboardText(text.c_str());}
std::string clipboardText() {
    if(!start(SDL_INIT_VIDEO))return {};
    char* const text=SDL_GetClipboardText();
    const std::string out=text?text:"";
    SDL_free(text);
    return out;
}

void tell(const char* title,const std::string& text) {
    if(start(SDL_INIT_VIDEO))SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR,title,text.c_str(),nullptr);
}

std::filesystem::path chooseFile(void* window,const std::filesystem::path& start_in,const char* what,const char* endings) {
    // The answer comes in its own time, perhaps on another thread, and perhaps after this program stopped waiting.
    struct Answer {std::mutex lock;bool there=false;std::string file,error;std::string start,what,endings;SDL_DialogFileFilter filter{};};
    auto answer=std::make_shared<Answer>();
    answer->start=start_in.string();answer->what=what;answer->endings=endings;
    answer->filter={answer->what.c_str(),answer->endings.c_str()};
    auto* const kept=new std::shared_ptr<Answer>(answer);
    SDL_ShowOpenFileDialog([](void* data,const char* const* files,int) {
        const std::unique_ptr<std::shared_ptr<Answer>> mine(static_cast<std::shared_ptr<Answer>*>(data));
        auto& a=**mine;const std::lock_guard hold(a.lock);
        if(!files)a.error=SDL_GetError();else if(files[0])a.file=files[0];
        a.there=true;
    },kept,static_cast<Window*>(window)->state().handle,&answer->filter,1,answer->start.c_str(),false);
    const stall_watchdog::Paused waiting; // For the player.
    for(;;) {
        pump();
        {
            const std::lock_guard hold(answer->lock);
            if(answer->there) {
                if(!answer->error.empty())throw std::runtime_error("The desktop has no file window ("+answer->error+")");
                return answer->file;
            }
        }
        if(static_cast<Window*>(window)->closeAsked())return {};
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
}
namespace {
std::filesystem::path folder(SDL_Folder which) {const char* const path=SDL_GetUserFolder(which);return path?std::filesystem::path(path):std::filesystem::path();}
}
std::filesystem::path downloads() {return folder(SDL_FOLDER_DOWNLOADS);}
std::filesystem::path documents() {return folder(SDL_FOLDER_DOCUMENTS);}

Image readPng(const std::filesystem::path& path) {
    Image image;
    auto* const read=SDL_LoadPNG(path.c_str());
    if(!read)return image;
    auto* const plain=SDL_ConvertSurface(read,SDL_PIXELFORMAT_ARGB8888);
    SDL_DestroySurface(read);
    if(!plain)return image;
    image.width=unsigned(plain->w);image.height=unsigned(plain->h);image.bgra.resize(std::size_t(image.width)*image.height);
    for(unsigned y=0;y<image.height;++y)
        std::memcpy(image.bgra.data()+std::size_t(y)*image.width,static_cast<const char*>(plain->pixels)+std::size_t(y)*std::size_t(plain->pitch),std::size_t(image.width)*4);
    SDL_DestroySurface(plain);
    return image;
}
}
