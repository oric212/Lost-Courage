// The new renderer in a running game (docs/renderer.md; BT2_SCENE=1): fights' pictures drawn from their lists by
// scene::Renderer at the window's size, any number a second, in place of the original renderer's, which stays for
// everything else and for what the new one cannot draw yet.
//
// It works beside run-ahead (probe/run_ahead.h), whose fight frames send their list right after the fight's wait: between
// startStep and finishStep. A thread of its own reads the list, paired with the one before (vu/vif1_blend.h), into a step;
// a second one draws the step's pictures, each when it is due: at t = 1/n to 1 between the step before and this one.
#pragma once
#include <array>
#include <chrono>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <span>
#include <string>
#include <utility>
#include <vector>

class GpuGsMirror;
class HdTexturePack;
struct DisplayFrame;
class Vif1;

namespace scene {
class Live {
public:
    using Clock=std::chrono::steady_clock;
    // `registers`: the GS's now; `size`: the picture's in the window; `rate`: pictures a second.
    Live(GpuGsMirror& original,const std::array<std::uint64_t,0x64>& registers,std::function<std::pair<unsigned,unsigned>()> size,double rate);
    ~Live(); // Prints the summary.
    // The game's thread, in the order of the game's data.
    void gif(std::span<const std::uint8_t> data,bool from_vif1);
    // Takes the list (another vector's memory comes back in `words`) and returns it, to be run from there: both only read it,
    // so it is not copied. It stands until the next list.
    std::span<const std::uint32_t> list(std::vector<std::uint32_t>& words);
    void startStep(const Vif1& vif);
    // The step's list is complete; its field began at `field_start`. With `path` its last picture is also written there
    // (.ppm), those before it beside it (-t<k>). False: the original's picture is to be shown.
    bool undrawable() const; // Whether the last step read had something it cannot draw.
    bool finishStep(Clock::time_point field_start,bool shown,const std::string& path={},bool between=true); // Not `between`: its own picture alone (the menus stay at 60; the user, 2026-12-27).
    std::function<void(Clock::time_point field_start,Clock::time_point at)> own_shown; // When a step's own picture (the last of its) goes to the screen; on the drawing thread. Set before the first step.
    // The original renderer drew because this one could not: from which flip on and where, for how many steps, and what this one
    // cannot draw (with the steps that had it) or what stopped it for good.
    struct Fallback {unsigned flip=0;const char* where="";std::uint64_t steps=0;std::map<std::string,std::uint64_t> why;std::string stopped;std::string text() const;};
    std::function<void(const Fallback&)> on_fallback; // When it is over; on one of its threads. Set before the first step.
    void at(unsigned flip,const char* where); // Before finishStep: where the game is, for that.
    bool stopped() const; // It failed and draws no more.
    void smoothEffects(bool on); // scene/effect_textures.h.
    void useHdTextures(std::shared_ptr<HdTexturePack> pack); // Null: the game's own. From the next step on.
    void hideView(unsigned mark); // Online battles: the other player's view left out, as by GsCommandSink::hidden_view. Before the first step.
    DisplayFrame picture(); // The last one handed over to be shown, for the menu over the game; empty before the first.
    unsigned percent() const; // How much of `size` the pictures are drawn at now, each way: less than 100 when the card has no time for all.
    void leave(); // The fight's loop ended: the next step has none before it.
private:
    struct State;
    std::unique_ptr<State> state_;
};
}
