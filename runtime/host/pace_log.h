// The new renderer's pictures as the display got them: every place where one stood too long, and why. Summed up in the run's
// messages (user/last-run.log), as only the player's own display shows it: Windows' way of showing them, other programs, and the
// card's rest between light pictures are different off-screen. A few numbers a picture; no switch.
// Fed from the renderer's drawing thread (steps) and the presenter's (pictures): guarded.
#pragma once
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <deque>
#include <iterator>
#include <mutex>
#include <string>
#include <vector>

class PaceLog {
public:
    using Clock=std::chrono::steady_clock;
    static constexpr std::size_t kept=16,most=20000;
    static constexpr double pause_ms=250; // A longer one is a load or another renderer's part, not a slow moment.
    // What a step's pictures were planned from. listed_ms, read_ms: from its field to its list there, and read; models, textures: new in it.
    struct Step {Clock::time_point first{};double listed_ms=0,read_ms=0,period_ms=0;unsigned flip=0,width=0,pictures=0,wanted=0;std::size_t models=0,textures=0;bool fight=false;};
    enum Cause : std::uint8_t {Planned,Card,Sent,Display,Causes};

    void step(const Step& s) {std::lock_guard hold(lock_);steps_.push_back(s);if(steps_.size()>8)steps_.pop_front();}
    // A picture handed to the display at `flipped`, planned for `planned`, drawn and copied at `done`; `id`: the present's number (0: none).
    void picture(Clock::time_point flipped,Clock::time_point planned,Clock::time_point done,std::uint64_t id) {
        std::lock_guard hold(lock_);
        if(!begun_.time_since_epoch().count())begun_=flipped;
        const Step* s=nullptr;
        for(const auto& x:steps_)if(!s || x.first<=planned+std::chrono::microseconds(100))s=&x;
        if(!s || s->period_ms<=0)return;
        ++pictures_;
        if(const double gap=ms(flipped-last_.flipped),apart=ms(planned-last_.planned);last_.flipped.time_since_epoch().count() && gap<pause_ms && gap>1.5*s->period_ms)
            add({ms(flipped-begun_)/1000,gap,ms(flipped-planned),apart>1.5*s->period_ms?Planned:done>planned+std::chrono::microseconds(500)?Card:Sent,*s});
        last_={flipped,planned};
        if(id) {sent_.push_back({id,flipped,*s});if(sent_.size()>32)sent_.pop_front();}
    }
    // The display's last word: present `id` was on it at `at`.
    void shown(std::uint64_t id,Clock::time_point at) {
        std::lock_guard hold(lock_);
        const auto of=[&](std::uint64_t n) {return std::find_if(sent_.begin(),sent_.end(),[&](const Sent_& x){return x.id==n;});};
        const auto now=of(id);
        if(now==sent_.end() || id==shown_id_)return;
        const double wait=ms(at-now->flipped);
        // Asked right after a present, Windows may give the new one's number with the refresh before it. Taken as its time, that
        // made one picture in six look late (17 recordings of the user's display, PresentMon beside two, 2026-12-30).
        if(wait<-0.05) {++untold_;return;}
        ++shown_;++waits_[std::size_t(std::clamp(wait,0.0,9.9)*2)];
        // Between two that follow each other: longer on the display than they were handed over apart, by over half a period.
        if(const auto before=of(id-1);id==shown_id_+1 && before!=sent_.end()) {
            const double gap=ms(at-shown_at_),apart=ms(now->flipped-before->flipped);
            if(gap<pause_ms && gap>1.5*now->step.period_ms && gap>apart+0.5*now->step.period_ms)add({ms(at-begun_)/1000,gap,wait,Display,now->step});
        } else if(id>shown_id_+1)unseen_+=id-shown_id_-1;
        shown_id_=id;shown_at_=at;
    }
    std::string summary() const {
        std::lock_guard hold(lock_);
        if(!pictures_)return {};
        static constexpr const char* names[]{"planned so (the step came late, or a cut)","the graphics card was not done","handed over late","late on the display itself"};
        std::string text;char line[320];
        std::snprintf(line,sizeof line,"Pace: %llu pictures, %zu stood over 1.5 times their time",static_cast<unsigned long long>(pictures_),slow_.size());text+=line;
        for(std::size_t c=0;c<Causes;++c) {
            std::size_t n=0,fight=0;for(const auto& x:slow_)if(x.cause==c) {++n;fight+=x.step.fight;}
            if(n) {std::snprintf(line,sizeof line,"; %zu %s (%zu in steps drawn in between)",n,names[c],fight);text+=line;}
        }
        text+=".\n";
        if(shown_) {
            std::snprintf(line,sizeof line,"Pace, display: %llu seen (%llu between them not, %llu without their own time); from handed over to shown, half milliseconds:",static_cast<unsigned long long>(shown_),static_cast<unsigned long long>(unseen_-std::min(unseen_,untold_)),static_cast<unsigned long long>(untold_));text+=line;
            for(std::size_t k=0;k<waits_.size();++k)if(waits_[k]) {std::snprintf(line,sizeof line," %.1f:%llu",double(k)/2,static_cast<unsigned long long>(waits_[k]));text+=line;}
            text+="\n";
        }
        for(const bool display:{false,true}) { // The worst of each, or the display's alone would fill the list.
        std::vector<Slow> worst;std::copy_if(slow_.begin(),slow_.end(),std::back_inserter(worst),[&](const Slow& x){return (x.cause==Display)==display;});
        std::stable_sort(worst.begin(),worst.end(),[](const Slow& a,const Slow& b){return a.gap/a.step.period_ms>b.gap/b.step.period_ms;});
        if(worst.size()>kept)worst.resize(kept);
        std::sort(worst.begin(),worst.end(),[](const Slow& a,const Slow& b){return a.at_s<b.at_s;});
        for(const auto& x:worst) {
            std::snprintf(line,sizeof line,"Pace, slow: at %.1f s (flip %u) %.1f ms and not %.1f, %s, %.1f ms after its time; step there after %.1f ms and read after %.1f, %u of %u pictures, %u wide, %zu models and %zu textures new.\n",
                          x.at_s,x.step.flip,x.gap,x.step.period_ms,names[x.cause],x.late,x.step.listed_ms,x.step.read_ms,x.step.pictures,x.step.wanted,x.step.width,x.step.models,x.step.textures);
            text+=line;
        }
        }
        return text;
    }

private:
    struct Slow {double at_s,gap,late;Cause cause;Step step;};
    struct Sent_ {std::uint64_t id;Clock::time_point flipped;Step step;};
    static double ms(Clock::duration d) {return std::chrono::duration<double,std::milli>(d).count();}
    void add(const Slow& s) {if(slow_.size()<most)slow_.push_back(s);}
    mutable std::mutex lock_;
    std::deque<Step> steps_;std::deque<Sent_> sent_;std::vector<Slow> slow_;
    struct {Clock::time_point flipped{},planned{};} last_;
    Clock::time_point begun_{},shown_at_{};std::uint64_t shown_id_=0,pictures_=0,shown_=0,unseen_=0,untold_=0;
    std::array<std::uint64_t,20> waits_{}; // By half milliseconds, the last one for all above.
};

inline PaceLog pace_log;
