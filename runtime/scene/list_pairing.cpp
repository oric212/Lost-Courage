#include "scene/list_pairing.h"
#include "host/sample_profiler.h"
#include <chrono>
#include <utility>

namespace scene {
namespace {
constexpr std::size_t worth_a_thread=std::size_t(1)<<16; // Words. A menu's lists are paired sooner than a thread wakes.

// The search for what two lists share (alignSequences) keeps its notes in memory of the thread's own, up to 67 MB, which it got
// bit by bit at the first scenes that differ much: 33 ms for a story fight's first step, 10 with the memory there. Taken before
// the first list instead.
void warm() {
    std::vector<std::uint64_t> a(vif1_pair_max_edits/2,1),b(vif1_pair_max_edits/2,2);
    (void)alignSequences(a,b,vif1_pair_max_edits);
}
}

ListPairing::ListPairing() {
    thread_=std::thread([this] {
        SampleProfiler::sampleThisThreadIfNamed("scene-pair");
        warm();
        std::unique_lock hold(lock_);
        for(;;) {
            changed_.wait(hold,[this]{return asked_ || stop_;});
            if(stop_)return;
            asked_=false;hold.unlock();
            pair();
            hold.lock();done_=true;changed_.notify_all();
        }
    });
}

ListPairing::~ListPairing() {
    {std::lock_guard hold(lock_);stop_=true;}
    changed_.notify_all();thread_.join();
}

void ListPairing::start(Words words,Kept* last) {
    words_=std::move(words);last_=last;
    if(words_->size()<worth_a_thread) {pair();return;}
    {std::lock_guard hold(lock_);asked_=true;done_=false;}
    changed_.notify_all();
}

ListPairing::Found ListPairing::finish(std::optional<Vif1Walk>& walk) {
    std::unique_lock hold(lock_);changed_.wait(hold,[this]{return done_;});
    if(failed_)std::rethrow_exception(std::exchange(failed_,nullptr));
    words_.reset(); // The list's memory is used again only when nobody else has it.
    walk=std::move(walk_);return found_;
}

void ListPairing::pair() {
    const auto began=std::chrono::steady_clock::now();
    try {
        const auto& words=*words_;
        walk_.reset();found_=Found::New;
        if(last_ || !vif1SpareTransfer(words.size()))walk_=walkVif1(words);
        if(last_) {
            const auto& last=*last_->words;auto& a=last_->walk;
            if(!a)a=walkVif1(last);
            if(a && walk_ && firstCameraTurn(*a,last,*walk_,words)<vif1_camera_cut)found_=Found::Cut;
            else if(const auto pairs=a && walk_?pairVif1(*a,*walk_):std::nullopt;!pairs)found_=Found::Unpaired;
            else if(cameraTurn(*pairs,last,words)<vif1_camera_cut)found_=Found::Cut;
            else {before_.reset(words);blendVif1(before_,*pairs,last,words,0.0f);found_=Found::Moves;}
        }
    } catch(...) {failed_=std::current_exception();}
    took_=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-began).count();
}
}
