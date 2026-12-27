// "Smooth effects" (BT2_SMOOTH_EFFECTS): the small pictures of beams, ki blasts, glows, explosions and lightning, which no texture
// pack has, at four times their size. No new detail: a beam's is 32 pixels wide and fills the screen, and its pixels show as steps.
#pragma once
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

namespace scene {
class EffectTextures {
public:
    static constexpr unsigned most_side=128;
    // Colours as in GS memory: alpha 128 is one, and none is above it.
    struct Picture {std::uint64_t key=0;unsigned width=0,height=0;std::vector<std::uint32_t> colours;std::chrono::steady_clock::time_point asked{};};
    EffectTextures();
    ~EffectTextures();
    // Whether nothing of it is seen in places, as of all light: the sea of a stage, drawn the same way with
    // hundreds of palettes, fills its picture.
    static bool fades(const std::vector<std::uint32_t>& colours);
    void ask(Picture little);    // Enlarged on a thread of its own.
    std::optional<Picture> take(); // One that is done; never waits.
    std::string summary();
    static Picture enlarge(const Picture& little);
private:
    void run();
    std::mutex lock_;std::condition_variable changed_;bool stop_=false;
    std::deque<Picture> asked_,done_;std::vector<double> took_; // Milliseconds from asked for to done.
    std::thread thread_;
};
}
