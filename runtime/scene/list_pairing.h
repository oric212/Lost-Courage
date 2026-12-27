// Finds what differs between a drawing list and the same one of the step before, on a thread of its own beside the reader
// (scene_reader.h, listFirst and listBefore): one after the other, the two were most of what a step waited for.
#pragma once
#include "vu/vif1_blend.h"
#include <condition_variable>
#include <cstdint>
#include <exception>
#include <memory>
#include <mutex>
#include <optional>
#include <thread>
#include <vector>

namespace scene {
class ListPairing {
public:
    ListPairing();
    ~ListPairing();
    using Words=std::shared_ptr<std::vector<std::uint32_t>>;
    struct Kept {Words words;std::optional<Vif1Walk> walk;}; // A list and its blocks, once they are known.
    enum class Found {Moves,Cut,Unpaired,New}; // New: a list the step before did not have.
    // Both lists stay as they are until finish(). last: null when there is none.
    // It has a share of the new one: when the reader throws, finish() is not reached and this still reads it.
    void start(Words words,Kept* last);
    Found finish(std::optional<Vif1Walk>& walk);        // Waits; the new list's blocks.
    const Vif1Overlay& before() const {return before_;} // With Moves: the new list's blocks that differ, as the step before had them.
    double took() const {return took_;}                 // Milliseconds, the last one.
private:
    void pair();
    Words words_;Kept* last_=nullptr;
    std::optional<Vif1Walk> walk_;Vif1Overlay before_;Found found_=Found::New;std::exception_ptr failed_;double took_=0;
    std::mutex lock_;std::condition_variable changed_;bool asked_=false,done_=true,stop_=false;
    std::thread thread_;
};
}
