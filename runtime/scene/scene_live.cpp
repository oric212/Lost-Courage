#include "scene/scene_live.h"
#include "gs/gpu/gpu_gs_mirror.h"
#include "host/live_settings.h"
#include "host/sample_profiler.h"
#include "host/frame_pacer.h"
#include "host/pace_log.h"
#include "host/usual_moment.h"
#include "host/waiting.h"
#include "scene/list_pairing.h"
#include "scene/scene_reader.h"
#include "scene/scene_renderer.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <condition_variable>
#include <cstdio>
#include <deque>
#include <fstream>
#include <iostream>
#include <map>
#include <mutex>
#include <optional>
#include <thread>

namespace scene {
namespace {
constexpr unsigned draw_thread_index=1; // The device's command pools: the in-between renderer's, which is not made beside this one.
double ms(std::chrono::steady_clock::duration d) {return std::chrono::duration<double,std::milli>(d).count();}
struct Times { // Milliseconds of the last pictures or steps (some minutes of them), for the summary.
    static constexpr std::size_t most=16384;
    std::vector<float> all;std::size_t next=0;
    void add(double v) {if(all.size()<most)all.push_back(float(v));else all[next++%most]=float(v);}
    std::string text() {
        if(all.empty())return "-";
        std::sort(all.begin(),all.end());char t[64];
        std::snprintf(t,sizeof t,"%.2f (99%% %.2f)",all[all.size()/2],all[std::min(all.size()-1,all.size()*99/100)]);return t;
    }
};
}

struct Live::State {
    GpuGsMirror& original;std::function<std::pair<unsigned,unsigned>()> size;Clock::duration period;
    // The reading thread's work, in the order of the game's data.
    struct Work {
        enum Kind {Gif,List,Start,Finish,Leave,Pack} kind;
        std::vector<std::uint8_t> data;ListPairing::Words words;std::unique_ptr<Vif1> vif;Clock::time_point pushed{};
        Clock::time_point field_start{};bool shown=false,between=true;std::string path;std::pair<unsigned,unsigned> size;std::shared_ptr<HdTexturePack> pack;
        bool two_tone=false,edge_light=false,fine_edges=false; // Renderer's.
        unsigned flip=0;const char* where="";
    };
    std::mutex lock;std::condition_variable changed;std::deque<Work> work;std::atomic<bool> stop{false};
    // The drawing thread's: a step, and when its pictures are due.
    struct Pictures {bool between=true;Step step;Clock::time_point first{},field_start{},listed{};unsigned width=0,height=0,flip=0;bool shown=false;std::string path;std::shared_ptr<HdTexturePack> pack;bool two_tone=false,edge_light=false,fine_edges=false;};
    std::deque<Pictures> pictures;
    std::atomic<bool> smooth_effects{false};
    std::atomic<bool> undrawable{false},usable{false},failed{false};std::atomic<unsigned> forget{0},last_flip{0};std::atomic<const char*> last_where{""}; // forget: Renderer::take's.
    const std::function<void(Clock::time_point,Clock::time_point)>* own_shown=nullptr; // Live::own_shown.
    const std::function<void(const Fallback&)>* on_fallback=nullptr; // Live::on_fallback.
    void tell(const Fallback& f) {if(on_fallback && *on_fallback)(*on_fallback)(f);}
    // The reading thread's: the one going on. Steps it could draw between (a second's at most) are left as part of it, so that a
    // screen where they take turns is one, not hundreds.
    Fallback fallback;unsigned drawn_since=0;
    void noteFallback(const std::map<std::string,unsigned>& unknown,const Work& w) {
        if(unknown.empty()) {if(fallback.steps && ++drawn_since>=30)endFallback();return;}
        if(!fallback.steps) {fallback.flip=w.flip;fallback.where=w.where;}
        ++fallback.steps;drawn_since=0;
        for(const auto& [what,times]:unknown)++fallback.why[what];
    }
    void endFallback() {if(fallback.steps)tell(fallback);fallback={};drawn_since=0;}
    // The game's thread's.
    unsigned flip=0;const char* where="";
    bool in_step=false,has_list=false;ListPairing::Words running; // running: the list the original runs too, read by both.
    static constexpr unsigned least_size=16;std::pair<unsigned,unsigned> last_size{1280,896}; // A window made smaller than this shows nothing (minimised, it is 1 x 1).
    // The reading thread's.
    Reader reader;using Kept=ListPairing::Kept;std::vector<Kept> lists,older;ListPairing pairs; // A step's lists, those of the step before.
    // The lists' memory, used again: megabytes a step, which new each time cost about as much as reading them.
    std::mutex spare_lock;std::vector<ListPairing::Words> spare;
    ListPairing::Words spareWords() {std::lock_guard hold(spare_lock);if(spare.empty())return std::make_shared<std::vector<std::uint32_t>>();auto w=std::move(spare.back());spare.pop_back();return w;}
    void giveBack(std::vector<Kept>& all) {std::lock_guard hold(spare_lock);for(auto& k:all)if(spare.size()<8 && k.words.use_count()==1)spare.push_back(std::move(k.words));all.clear();}
    std::size_t taken=0;UsualMoment ready;bool moves=false;std::shared_ptr<HdTexturePack> pack;
    // The drawing thread's.
    std::unique_ptr<Renderer> renderer;
    // The pictures handed to the presenter, by size, the newest used first: those of the size before stay, and those of a smaller
    // one are made when the card has little time left, two a step after its drawing. Made while drawing, each cost it 3 to 4 ms.
    struct Shown {unsigned width,height;std::array<Vulkan::ImageHandle,8> images;};std::deque<Shown> shown_images;unsigned next_image=0;
    Shown& shownOf(unsigned width,unsigned height) {
        const auto at=std::find_if(shown_images.begin(),shown_images.end(),[&](const Shown& s) {return s.width==width && s.height==height;});
        if(at!=shown_images.end())return *at;
        if(shown_images.size()>1)shown_images.erase(shown_images.begin()+(shown_images[0].width==drawing_width && shown_images[0].height==drawing_height?1:0));
        return shown_images.emplace_back(Shown{width,height,{}});
    }
    void makeShown(Vulkan::ImageHandle& image,unsigned width,unsigned height) {
        auto info=Vulkan::ImageCreateInfo::render_target(width,height,VK_FORMAT_R8G8B8A8_UNORM);
        info.usage=VK_IMAGE_USAGE_TRANSFER_SRC_BIT|VK_IMAGE_USAGE_TRANSFER_DST_BIT|VK_IMAGE_USAGE_SAMPLED_BIT;info.initial_layout=VK_IMAGE_LAYOUT_UNDEFINED;
        image=makeImage(original.device(),info);
    }
    unsigned drawing_width=0,drawing_height=0;
    std::deque<Clock::time_point> flips; // When the pictures handed over are to be shown, those still to come.
    std::array<Clock::duration,8> copying{};std::size_t copies_seen=0; // How long the last pictures took from drawn to ready.
    std::array<Clock::duration,8> beginning{};std::size_t begins_seen=0; // How long after its field the last steps' drawing could begin.
    // Drawing keeps the card from everything else until it is done: a picture's copy to the window and its change on the screen
    // waited for the drawing of the next one, begun right behind it, and came 2 to 5 ms late, a few times a second (the user's
    // display, 60 a second at 16x, 2026-12-30). So a drawing begins when the picture before is ready and, where it would not be
    // done before one is shown, once that is. All of it from what this card and these pictures take, at any rate and size: by
    // `latest` it begins in any case, so that it is done, with a quarter to spare, before its own time, and before the next
    // step's drawing usually begins, unless that one has to wait until this one is shown anyway (at 120 a step's last picture
    // was else drawn across the moment of the one before it, in up to 17% of them). Returns how long it waited. BT2_DRAW_APART=0: no wait, as before (for comparisons).
    Clock::duration keepApart(Clock::time_point due,Clock::time_point field_start,Clock::duration length,bool first) {
        const auto called=Clock::now();
        if(first)beginning[begins_seen++%beginning.size()]=called-field_start;
        static const bool on=[]{const char* v=std::getenv("BT2_DRAW_APART");return !v || *v!='0';}();
        if(!on || !costs_seen || !begins_seen)return {};
        double cost=0;for(std::size_t k=1;k<=std::min<std::size_t>(costs_seen,6);++k)cost=std::max(cost,costs[(costs_seen-k)%costs.size()]);
        const auto takes=std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(cost))+*std::max_element(copying.begin(),copying.end());
        const auto next_step=field_start+length+*std::min_element(beginning.begin(),beginning.begin()+std::min(begins_seen,beginning.size()));
        const auto latest=next_step+takes<due?std::min(due-takes*5/4,next_step-takes):due-takes*5/4;
        const auto until=[&](const std::atomic<Clock::rep>& reached,Clock::rep moment) {
            while(!stop && reached<moment && Clock::now()<latest){if(pause)pause.wait(std::chrono::microseconds(100));else std::this_thread::sleep_for(std::chrono::microseconds(100));}
        };
        const auto forget_shown=[&] {while(!flips.empty() && scene_picture_shown>=flips.front().time_since_epoch().count())flips.pop_front();};
        forget_shown();
        const auto drawn_at=Clock::now();const bool alone=flips.size()<2; // With another still to be shown the presenter copies after that one.
        until(scene_picture_ready,last_handed);
        if(alone && scene_picture_ready>=last_handed)copying[copies_seen++%copying.size()]=Clock::now()-drawn_at;
        // Several may still have to be shown: before each of them, or after it.
        while(!flips.empty() && !stop && Clock::now()<latest && Clock::now()+takes>=flips.front()) {
            until(scene_picture_shown,flips.front().time_since_epoch().count());flips.pop_front();
        }
        return Clock::now()-called;
    }
    Clock::duration card_free{}; // How long the step's drawing waited by choice, which it only does while there is time (fallsBehind).
    Clock::rep last_handed=0;PreciseTimer pause; // For the wait for the presenter's copy: the time of the last picture handed to it.
    Vulkan::ImageHandle newest; // The last one drawn; under `lock`. None of the others is drawn into again before seven more.
    std::uint64_t steps=0,unusable=0,cuts=0,unpaired=0,forgotten=0,drawn=0,late=0,dropped=0;std::map<std::string,std::pair<std::uint64_t,std::uint64_t>> unknown,missing; // Steps, and the first of them.
    std::array<std::pair<std::uint64_t,std::uint64_t>,10> programs{}; // By program: draws, and the first step with one.
    Times pairing,reading,recording,handing,card;
    Times listed,was_read,asked,began_at,first_shown; // From a step's field on (between pictures alone): its list is there, is read, the original has run it too, the first picture's drawing begins, it is shown.
    Clock::time_point list_at{},read_at{};
    struct Mark {Vulkan::QueryPoolHandle start,end;Clock::duration handed;Clock::duration since_field{};std::string log{};};std::deque<Mark> marks;
    static constexpr std::size_t most_waiting=3;std::deque<Vulkan::Fence> waiting; // Pictures the card has not drawn yet.
    std::array<double,48> costs{};std::size_t costs_seen=0;unsigned allowed=0,roomy=0;std::atomic<unsigned> smaller{0};std::uint64_t fewer=0,lowered=0,at_lower=0,pictures_smaller=0; // fitting()'s: what the last pictures took the card, in seconds; steps with fewer pictures than asked for.
    // From when a picture's drawing is to begin until the card has drawn it: it is shown that long after.
    UsualMoment done{std::chrono::microseconds(2500),UsualMoment::Rise::Gentle};
    // From a step's field until the card has drawn its first picture, which is begun as soon as the step is read: one wait for
    // both. Each with a wait of its own (for the reading, then for the card), it was shown some milliseconds later.
    // 3.5 ms spare, as a card with little to do slows down and takes 7 to 9 ms for some pictures in place of 4 (2026-12-28).
    UsualMoment whole{std::chrono::microseconds(3500),UsualMoment::Rise::Gentle};
    bool tight=false;unsigned behind=0,rest=0,hold=60,since_larger=1000; // fitting()'s, in steps: how many in a row the card was behind; until its next look; roomy ones before a larger size; since it grew. tight: it has little time left.
    unsigned in_a_row=0;Clock::time_point last_first{}; // Steps of a fight so far; when the last one's first picture was to be shown.
    std::thread reads,draws;

    State(GpuGsMirror& original,const std::array<std::uint64_t,0x64>& registers,std::function<std::pair<unsigned,unsigned>()> size,double rate):original(original),size(std::move(size)),
        period(std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(1/rate))) {
        // The reader starts from what the original holds now.
        const auto memory=original.readVram();
        Vif1 vif;reader.start(memory,registers,vif);
        original.whilePausedAside([&]{renderer=std::make_unique<Renderer>(original.device());});
        reads=std::thread([this]{SampleProfiler::sampleThisThreadIfNamed("scene-read");run([this]{return readNext();});});
        draws=std::thread([this]{GpuGsBackend::registerRenderThread(draw_thread_index);SampleProfiler::sampleThisThreadIfNamed("scene-draw");run([this,ready=false]() mutable {if(!std::exchange(ready,true))prepare();return drawNext();});});
    }
    ~State() {
        original.whilePausedAside([&]{renderer.reset();newest.reset();shown_images.clear();marks.clear();waiting.clear();});
    }
    template<class Next> void run(Next next) { // All a thread does stands in here: thrown past it, it would end the game.
        try {while(next()) {}}
        catch(const std::exception& e) {
            std::cerr<<"The new renderer stopped: "<<e.what()<<std::endl; // The original's pictures from here on.
            {std::lock_guard hold(lock);usable=false;work.clear();pictures.clear();}
            Fallback f;f.flip=last_flip;f.where=last_where;f.stopped=e.what();tell(f);
            failed=true;changed.notify_all(); // Last: the game's thread then ends this renderer (stopped()).
        }
    }
    void push(Work w) {
        if(failed)return;
        w.pushed=Clock::now();
        {std::lock_guard hold(lock);work.push_back(std::move(w));}
        changed.notify_all();
    }

    bool readNext() {
        Work w;
        {
            std::unique_lock hold(lock);changed.wait(hold,[this]{return stop || failed || !work.empty();});
            if(stop || failed)return false;
            w=std::move(work.front());work.pop_front();
        }
        switch(w.kind) {
        case Work::Gif:reader.gif(w.data);break;
        case Work::Start:
            if(const auto what=forget.exchange(0)) {++forgotten;reader.begin(what);} else reader.begin();
            reader.follow(*w.vif);taken=0;moves=true;break;
        case Work::List:list_at=w.pushed;readList(std::move(w.words));read_at=Clock::now();break;
        case Work::Leave:older.clear();break;
        case Work::Pack:pack=std::move(w.pack);reader.match_lit=pack!=nullptr;reader.sendAgain();break;
        case Work::Finish:finish(w);break;
        }
        return true;
    }
    void readList(ListPairing::Words list) {
        const auto& words=*list;
        const auto began=Clock::now();
        pairs.start(list,taken<older.size()?&older[taken]:nullptr);
        reader.listFirst(words);
        std::optional<Vif1Walk> walk;const auto found=pairs.finish(walk);
        if(found==ListPairing::Found::Cut)++cuts;
        if(found==ListPairing::Found::Unpaired)++unpaired;
        if(found==ListPairing::Found::New?!vif1SpareTransfer(words.size()):found!=ListPairing::Found::Moves)moves=false;
        reader.listBefore(found==ListPairing::Found::Moves?&pairs.before():nullptr);
        pairing.add(pairs.took());reading.add(ms(Clock::now()-began));
        if(lists.size()<=taken)lists.resize(taken+1);
        lists[taken++]={std::move(list),std::move(walk)};
    }
    void finish(Work& w) {
        Pictures p;p.step=reader.take();
        last_flip=w.flip;last_where=w.where;
        // BT2_SCENE_FALLBACK_TEST=<first step>:<steps>[:stop]: those count as not drawable, or the first one stops the renderer.
        static const auto test=[] {std::array<unsigned,2> t{};const char* v=std::getenv("BT2_SCENE_FALLBACK_TEST");if(v)std::sscanf(v,"%u:%u",&t[0],&t[1]);return t;}();
        static const bool stops=test[1] && std::string_view(std::getenv("BT2_SCENE_FALLBACK_TEST")).ends_with(":stop");
        if(test[1] && steps+1>=test[0] && steps+1<test[0]+test[1]) {if(stops)throw std::runtime_error("a test (BT2_SCENE_FALLBACK_TEST)");++p.step.unknown["a test"];}
        noteFallback(p.step.unknown,w);
        lists.resize(taken);older.swap(lists);giveBack(lists);
        if(!moves) {p.step.vertices_before.clear();p.step.constants_before.clear();}
        ++steps;
        for(const auto& d:p.step.draws)if(d.kind==Draw::Model)if(auto& [n,first]=programs[std::size_t(d.program)];!n++)first=steps;
        const bool good=p.step.unknown.empty() && !p.step.empty();
        if(!good) {++unusable;for(const auto& [what,times]:p.step.unknown)if(auto& [n,first]=unknown[what];!n++)first=steps;}
        for(const auto& [what,times]:p.step.missing)if(auto& [n,first]=missing[what];!n++)first=steps;
        usable=good;undrawable=!p.step.unknown.empty();
        const auto after=std::clamp<Clock::duration>(Clock::now()-w.field_start,{},std::chrono::milliseconds(33));
        p.field_start=w.field_start;p.listed=list_at;p.first=w.field_start+std::max(after,std::min<Clock::duration>(ready.note(after),std::chrono::milliseconds(33)));
        if(w.between && w.shown) {listed.add(ms(list_at-w.field_start));was_read.add(ms(read_at-w.field_start));asked.add(ms(w.pushed-w.field_start));began_at.add(ms(p.first-w.field_start));}
        p.flip=w.flip;p.shown=w.shown && good;p.path=std::move(w.path);p.pack=pack;p.between=w.between;p.two_tone=w.two_tone;p.edge_light=w.edge_light;p.fine_edges=w.fine_edges;
        std::tie(p.width,p.height)=w.size;
        {std::lock_guard hold(lock);pictures.push_back(std::move(p));}
        changed.notify_all();
    }

    void prepare() { // The pipelines, while the game starts.
        for(std::size_t n=0;!stop;++n) {
            std::lock_guard hold(original.aside());
            Recording cmd(original.device());
            const bool more=renderer->prepare(*cmd,n);cmd.submit();
            if(!more)break;
        }
    }
    // BT2_SCENE_LOG=<file>: a line for each picture shown, for finding what made one late.
    static std::ofstream& pictureLog() {
        static auto& log=*[] { // Never destroyed: the thread that draws may outlast it.
            const char* path=std::getenv("BT2_SCENE_LOG");if(!path)return new std::ofstream();
            auto* made=new std::ofstream(path);auto& f=*made;f<<"flip,picture,due_us,field_us,taken_us,step_kept_us,waited_us,recorded_us,new_models,new_pictures,draws,passes,copies,width,submitted_us,card_begun_us,card_done_us,card_ms\n"<<std::flush;return made;
        }();
        return log;
    }
    // The card's times are there some frames later.
    void noteDrawn() {
        while(!marks.empty() && marks.front().end->is_signalled()) {
            const auto& m=marks.front();
            const double drew=original.device().convert_device_timestamp_delta(m.start->get_timestamp_ticks(),m.end->get_timestamp_ticks());
            if(!m.log.empty()) {
                auto& device=original.device();
                pictureLog()<<m.log<<device.convert_timestamp_to_absolute_nsec(*m.start)/1000<<','<<device.convert_timestamp_to_absolute_nsec(*m.end)/1000<<','<<drew*1000<<std::endl;
            }
            card.add(drew*1000);costs[costs_seen++%costs.size()]=drew;
            const auto drawing=std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(drew));
            if(m.handed.count())done.note(m.handed+drawing);
            if(m.since_field.count())whole.note(std::min<Clock::duration>(m.since_field+drawing,std::chrono::milliseconds(45)));
            marks.pop_front();
        }
    }
    // How many pictures of a step the card has time for, of the `most` wanted: 80 % of the step at most is theirs. Given more
    // than it can draw, it falls behind without end (pictures 0.9 s late at 6400x3600, 2026-12-27). Fewer at once, more only
    // when they have fitted well for a second.
    static constexpr std::array<double,4> drawing_sizes{1.0,0.9,0.8,0.7}; // Of the window's.
    static std::pair<unsigned,unsigned> drawnAt(std::pair<unsigned,unsigned> window,unsigned at) {
        if(!at)return window;
        return {std::max(unsigned(window.first*drawing_sizes[at])&~1u,2u),std::max(unsigned(window.second*drawing_sizes[at])&~1u,2u)};
    }
    // Whether the card falls behind: when a step begins it still draws pictures of the one before, two steps in a row. That
    // counts all its work, the original renderer's and the window's copies too (5 to 6.5 ms a step), and shows it some steps before
    // pictures are late; the median of the costs alone moved when ten had been (2026-12-28). Not after a step that brought much new,
    // and not when that step's drawing itself waited for as long as a picture takes: its last one is then late by choice (at 90 every
    // fight began smaller for it, the card half idle, 2026-12-30).
    bool fallsBehind(double cost) {
        const auto idle=std::chrono::duration<double>(std::exchange(card_free,{})).count();
        if(rest) {--rest;behind=0;return false;}
        if(waiting.empty() || in_a_row<=15 || (costs_seen>=costs.size() && idle>=cost) || waiting.back()->wait_timeout(0)) {behind=0;return false;}
        // Only its last one, and not yet due: it is still in time, and the next step's first has room behind it (at 120 in 4K a step
        // ends with it, and a fight was drawn smaller four times in two minutes for that, 2026-12-30).
        if((waiting.size()<2 || waiting[waiting.size()-2]->wait_timeout(0)) && !flips.empty() && Clock::now()<flips.back()) {behind=0;return false;}
        return ++behind>=2;
    }
    unsigned fitting(double step,unsigned most) {
        auto sorted=costs;std::nth_element(sorted.begin(),sorted.begin()+sorted.size()/2,sorted.end());
        const double cost=std::max(sorted[sorted.size()/2],1e-6);
        const bool falls=fallsBehind(cost);
        if(costs_seen<costs.size())return most; // A fight's first pictures bring its models and textures to the card.
        // Not all: the pictures get a little smaller first (the user wants them steady, 2026-12-27), and grow again once the
        // larger ones would have fitted well for two seconds; for ten when they had to shrink again within ten.
        const auto resized=[&](unsigned to) {
            const double was=drawing_sizes[smaller],now=drawing_sizes[to],change=(now*now)/(was*was);
            for(auto& c:costs)c*=change;
            if(to<smaller)since_larger=0;else hold=since_larger<300?300:60;
            smaller=to;roomy=0;behind=0;rest=4;
        };
        tight=cost*most>step*0.68;
        since_larger=std::min(since_larger+1,1000u);
        const bool over=falls || cost*most>step*0.8;
        if(over && smaller+1<drawing_sizes.size()) {resized(smaller+1);++lowered;return allowed=most;}
        if(smaller && allowed==most && !over) { // Over at the smallest: some are left out, evenly.
            const double larger=drawing_sizes[smaller-1]/drawing_sizes[smaller];
            if(cost*larger*larger*most>step*0.75)roomy=0;
            else if(++roomy>=hold)resized(smaller-1);
            return most;
        }
        const auto fits=[&](double share) {return unsigned(std::clamp(step*share/cost,1.0,double(most)));};
        if(!allowed || allowed>most)allowed=most;
        if(const auto now=std::max(std::min(fits(0.8),falls?allowed-1:allowed),1u);now<allowed) {allowed=now;roomy=0;behind=0;rest=4;}
        else if(fits(0.75)>allowed) {if(++roomy>=30) {++allowed;roomy=0;}}
        else roomy=0;
        return allowed;
    }
    bool drawNext() {
        Pictures p;
        {
            std::unique_lock hold(lock);changed.wait(hold,[this]{return stop || failed || !pictures.empty();});
            if(stop || failed)return false;
            p=std::move(pictures.front());pictures.pop_front();
        }
        const auto step_taken=Clock::now();
        const auto length=std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(2*FramePacer::field_seconds));
        const auto count=std::chrono::duration<double>(length)/std::chrono::duration<double>(period);
        noteDrawn();
        const unsigned wanted=unsigned(std::max(1.0,std::ceil(count-0.02))),fits=p.shown?fitting(std::chrono::duration<double>(length).count(),wanted):wanted; // Before the step's size is set: it is the first drawn at a new one.
        const std::pair window(p.width,p.height);
        if(p.shown && smaller) {std::tie(p.width,p.height)=drawnAt(window,smaller);++at_lower;}
        const auto locked=[&](auto&& fn) {std::lock_guard hold(original.aside());fn();};
        locked([&]{renderer->pack=std::move(p.pack);renderer->smooth_effects=smooth_effects;renderer->two_tone=p.two_tone;renderer->edge_light=p.edge_light;renderer->fine_edges=p.fine_edges;renderer->resize(p.width,p.height);forget|=renderer->take(p.step);});
        const auto step_kept=Clock::now();
        if(step_kept-step_taken>std::chrono::milliseconds(3))rest=std::max(rest,3u);
        // Pictures at the whole multiples of the period from the step's first moment on, for a step's length.
        const bool moving=!p.step.constants_before.empty();
        std::vector<std::pair<Clock::time_point,float>> due;
        const auto from_begun=[this] {return std::min<Clock::duration>(done.now(),std::chrono::milliseconds(16));};
        in_a_row=p.between?in_a_row+1:0;
        const bool at_once=p.between && p.shown; // The first picture is begun now, the others behind it.
        if(at_once && whole.count())p.first=p.field_start+whole.now()-from_begun();
        // Earlier by 2 ms a step at most: when the moment falls (by 25 ms after a fight's slow start), over some steps and not in one.
        if(at_once && in_a_row>1)p.first=std::max(p.first,last_first+length-std::chrono::milliseconds(2)-from_begun());
        // Never planned for a time that it cannot be ready by: after a cheap screen the usual moment is that of the cheap pictures for
        // half a second, and a step read late has its pictures moved instead of the first two closer together.
        if(at_once && costs_seen) {
            double cost=0;const auto last=std::min<std::size_t>(costs_seen,3);
            for(std::size_t k=1;k<=last;++k)cost=std::max(cost,costs[(costs_seen-k)%costs.size()]);
            const auto ready_at=step_kept+std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(std::min(cost,0.012)))+std::chrono::milliseconds(2);
            p.first=std::max(p.first,std::min<Clock::time_point>(ready_at,p.field_start+std::chrono::milliseconds(45))-from_begun());
        }
        last_first=p.first+from_begun();
        if(!p.between)due.emplace_back(p.first,1.0f);
        else if(fits<wanted)++fewer;
        if(!p.between) {}
        else if(fits<wanted || std::abs(count-std::round(count))<0.02) { // Whole pictures a step: at the same moments of each.
            const int n=int(fits);
            for(int k=1;k<=n;++k)due.emplace_back(p.first+length*(k-1)/n,float(k)/float(n));
        } else {
            auto at=Clock::time_point((p.first.time_since_epoch()+period-Clock::duration(1))/period*period);
            for(;at<p.first+length;at+=period)due.emplace_back(at,std::min(1.0f,float(std::chrono::duration<double>(at-p.first+period)/std::chrono::duration<double>(length))));
        }
        if(p.shown)pace_log.step({due.front().first+from_begun(),ms(p.listed-p.field_start),ms(step_taken-p.field_start),1000*std::chrono::duration<double>(p.between?period:length).count(),p.flip,p.width,unsigned(due.size()),wanted,p.step.meshes.size(),p.step.pictures.size(),p.between});
        // A step's pictures are drawn one after another as soon as it is read, up to four periods before their time: what they
        // show is known. Drawn each just in time, the later ones met the original renderer's work on the next step, and one in
        // four of those was not done in time (2026-12-27). The presenter keeps them (GpuWindowPresenter::queue).
        for(std::size_t k=0;k<due.size();++k) {
            const auto ahead=at_once && k?4*period:Clock::duration::zero();
            const auto [at,t]=due[k];const bool last=k+1==due.size();
            if(p.shown) {
                std::unique_lock hold(lock);
                if(k || !at_once)changed.wait_until(hold,at-ahead,[&]{return stop.load();});
                if(stop)return false;
                hold.unlock();
                if(ahead.count() && !waiting.empty()) // The one before is drawn first, or this one's time would count with it.
                    if(const auto left=std::chrono::duration_cast<std::chrono::nanoseconds>(at-Clock::now()).count();left>0)waiting.back()->wait_timeout(std::uint64_t(left));
                if(!last && Clock::now()>at+period) {++dropped;continue;} // Behind by more than a picture: only the step's last one matters.
            } else if(!last && p.path.empty())continue; // Only the buffers that go from step to step.
            if(p.shown) { // Never many waiting for the card: a step's own is waited for, as the next steps need it.
                while(!waiting.empty() && waiting.front()->wait_timeout(0))waiting.pop_front();
                if(!last && waiting.size()>=most_waiting) {++dropped;continue;}
                while(waiting.size()>=most_waiting) {waiting.front()->wait_timeout(200'000'000);waiting.pop_front();}
            }
            const auto drawn_before=Clock::now();
            const auto kept_apart=p.shown && at_once?keepApart(at+from_begun(),p.field_start,length,!k):Clock::duration::zero();
            // The copy to the window of the picture before goes first (the presenter sends it when the one before that is shown): behind
            // this drawing it would wait for it, and one late picture made all after it later. A moment only: the presenter may rest.
            // Not where the one before that is shown later than this moment: the copy cannot come yet.
            if(p.shown && (flips.size()<2 || flips[flips.size()-2]<=Clock::now()+std::chrono::milliseconds(3)))for(const auto until=Clock::now()+std::chrono::milliseconds(3);pause && scene_picture_copied<last_handed && Clock::now()<until;)pause.wait(std::chrono::microseconds(100));
            if(k)card_free+=Clock::now()-drawn_before;
            const auto began=Clock::now(),from=(k?ahead.count():at_once)?began:at; // What its drawing is counted from.
            Vulkan::ImageHandle image;const auto place=next_image++;
            Clock::time_point entered;
            locked([&] {
                entered=Clock::now();
                auto& device=original.device();
                Recording cmd(device);
                auto start=cmd->write_timestamp(VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT);
                renderer->draw(*cmd,p.step,last && !moving?1.0f:t,last);
                if(const auto* source=renderer->picture()) {
                    drawing_width=source->get_width();drawing_height=source->get_height();
                    auto& kept=shownOf(source->get_width(),source->get_height()).images;auto& own=kept[place%kept.size()];
                    if(!own)makeShown(own,source->get_width(),source->get_height());
                    image=own;
                    cmd->image_barrier(*image,VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_PIPELINE_STAGE_2_TRANSFER_BIT,0,VK_PIPELINE_STAGE_2_TRANSFER_BIT,VK_ACCESS_2_TRANSFER_WRITE_BIT);
                    cmd->copy_image(*image,*source,{0,0,0},{0,0,0},{image->get_width(),image->get_height(),1},{VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},{VK_IMAGE_ASPECT_COLOR_BIT,0,0,1});
                    // The game's last line is never seen (the original shows the one before it again): some menus leave it undrawn.
                    const int width=int(image->get_width()),height=int(image->get_height()),line=height-(height*447)/448;
                    cmd->image_barrier(*image,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_PIPELINE_STAGE_2_TRANSFER_BIT,VK_ACCESS_2_TRANSFER_WRITE_BIT,VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT,VK_ACCESS_2_TRANSFER_WRITE_BIT);
                    for(int row=0;row<line;++row)
                        cmd->copy_image(*image,*source,{0,height-line+row,0},{0,height-line-1,0},{unsigned(width),1,1},{VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},{VK_IMAGE_ASPECT_COLOR_BIT,0,0,1});
                    cmd->image_barrier(*image,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,VK_PIPELINE_STAGE_2_TRANSFER_BIT,VK_ACCESS_2_TRANSFER_WRITE_BIT,VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT,VK_ACCESS_2_TRANSFER_READ_BIT);
                }
                marks.push_back({std::move(start),cmd->write_timestamp(VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT),{}});
                Vulkan::Fence drawn_by;cmd.submit(&drawn_by);if(p.shown)waiting.push_back(std::move(drawn_by));
            });
            recording.add(ms(Clock::now()-began));
            if(p.shown && pictureLog().is_open()) {
                const auto us=[](Clock::duration d) {return std::to_string(std::chrono::duration_cast<std::chrono::microseconds>(d).count())+',';};
                const auto& c=renderer->counts;
                marks.back().log=std::to_string(p.flip)+','+std::to_string(k+1)+','+us((at+from_begun()).time_since_epoch())+us(p.field_start.time_since_epoch())+us(step_taken.time_since_epoch())+us(step_kept-step_taken)+us(entered-began)+us(Clock::now()-entered)
                    +std::to_string(p.step.meshes.size())+','+std::to_string(p.step.pictures.size())+','+std::to_string(c.draws)+','+std::to_string(c.passes)+','+std::to_string(c.copies)+','+std::to_string(p.width)+','+us(Clock::now().time_since_epoch());
            }
            ++drawn;
            if(image) {std::lock_guard hold(lock);newest=image;}
            if(p.shown && image) {
                if(smaller)++pictures_smaller;
                handing.add(ms(Clock::now()-from));
                if(Clock::now()>at+period/2)++late;
                marks.back().handed=Clock::now()-from;
                // Not a fight's first half second: it brings the models and textures, and counted, it held the pictures back for 4 s.
                if(!k && in_a_row>15)marks.back().since_field=Clock::now()-p.field_start-kept_apart; // The wait is not the card's need: counted, it would move the moment, and that the wait.
                const auto shown_at=at+from_begun();
                if(original.presentAt(image,shown_at,'S')) {last_handed=shown_at.time_since_epoch().count();flips.push_back(shown_at);}
                if(!k && p.between)first_shown.add(ms(shown_at-p.field_start));
                if(last && own_shown && *own_shown)(*own_shown)(p.field_start,shown_at);
            }
            if(!p.path.empty() && image)save(*image,last?p.path:p.path.substr(0,p.path.size()-4)+"-t"+std::to_string(k+1)+".ppm");
            noteDrawn();
        }
        // Those that will be needed soon (shown_images).
        if(p.shown && p.between && (smaller || behind || tight)) {
            const auto fill=[&](std::pair<unsigned,unsigned> size) {
                auto& kept=shownOf(size.first,size.second).images;unsigned made=0;
                for(unsigned k=0;k<kept.size() && made<2;++k)if(auto& i=kept[(next_image+k)%kept.size()];!i) {++made;locked([&]{try {makeShown(i,size.first,size.second);} catch(const std::exception&) {}});} // No room: only when it is needed.
                return made>0;
            };
            if(!fill({p.width,p.height}) && (behind || tight) && smaller+1<drawing_sizes.size()) {
                const auto next=drawnAt(window,smaller+1);
                bool all=false;for(unsigned k=0;k<3 && !all;++k)locked([&]{all=renderer->prepareSize(next.first,next.second);}); // The renderer's own, 14 of them.
                if(all)fill(next);
            }
        }
        return true;
    }
    void save(const Vulkan::Image& image,const std::string& path) {
        const unsigned w=image.get_width(),h=image.get_height();
        Vulkan::BufferCreateInfo info{};info.domain=Vulkan::BufferDomain::CachedHost;info.size=std::size_t(w)*h*4;info.usage=VK_BUFFER_USAGE_TRANSFER_DST_BIT;
        auto& device=original.device();Vulkan::BufferHandle buffer;Vulkan::Fence fence;
        {
            std::lock_guard hold(original.aside());
            buffer=makeBuffer(device,info);Recording cmd(device);
            cmd->copy_image_to_buffer(*buffer,image,0,{0,0,0},{w,h,1},0,0,{VK_IMAGE_ASPECT_COLOR_BIT,0,0,1});
            cmd->barrier(VK_PIPELINE_STAGE_2_TRANSFER_BIT,VK_ACCESS_2_TRANSFER_WRITE_BIT,VK_PIPELINE_STAGE_2_HOST_BIT,VK_ACCESS_2_HOST_READ_BIT);
            cmd.submit(&fence);
        }
        fence->wait();
        const auto* rgba=static_cast<const std::uint8_t*>(device.map_host_buffer(*buffer,Vulkan::MEMORY_ACCESS_READ_BIT));
        std::ofstream out(path,std::ios::binary);out<<"P6\n"<<w<<' '<<h<<"\n255\n";
        std::vector<char> rgb(std::size_t(w)*h*3);
        for(std::size_t k=0;k<std::size_t(w)*h;++k)for(std::size_t c=0;c<3;++c)rgb[k*3+c]=char(rgba[k*4+c]);
        out.write(rgb.data(),std::streamsize(rgb.size()));
        device.unmap_host_buffer(*buffer,Vulkan::MEMORY_ACCESS_READ_BIT);
    }
};

Live::Live(GpuGsMirror& original,const std::array<std::uint64_t,0x64>& registers,std::function<std::pair<unsigned,unsigned>()> size,double rate):state_(std::make_unique<State>(original,registers,std::move(size),rate)) {state_->own_shown=&own_shown;state_->on_fallback=&on_fallback;}

Live::~Live() {
    auto& s=*state_;
    {std::lock_guard hold(s.lock);s.stop=true;}
    s.changed.notify_all();
    if(s.reads.joinable())s.reads.join();
    if(s.draws.joinable())s.draws.join();
    s.endFallback();
    std::cerr<<std::dec<<"New renderer: "<<s.steps<<" steps ("<<s.unusable<<" not drawable, "<<s.cuts<<" cuts, "<<s.unpaired<<" not paired), "<<s.drawn<<" pictures ("<<s.late<<" handed over late, "
             <<s.dropped<<" left out; "<<s.fewer<<" steps with fewer, "<<s.at_lower<<" smaller ("<<s.pictures_smaller<<" pictures) after "<<s.lowered<<" reductions, to fit the card); ms, half of them within: pairing (beside the reading) "<<s.pairing.text()<<", reading "<<s.reading.text()<<", recording "<<s.recording.text()<<", due to handed over "<<s.handing.text()<<", graphics card "<<s.card.text()<<std::endl;
    if(!s.listed.all.empty())std::cerr<<"New renderer, ms from a step's field on: list there "<<s.listed.text()<<", read "<<s.was_read.text()<<", run by the original too "<<s.asked.text()<<", first picture begun "<<s.began_at.text()<<", shown "<<s.first_shown.text()<<std::endl;
    if(const auto text=s.renderer->effectsSummary();!text.empty())std::cerr<<text<<std::endl;
    if(std::getenv("BT2_SCENE_WAYS")) {std::cerr<<"New ways to draw (scene/scene_ways.inc):";for(const auto w:s.renderer->newWays())std::cerr<<' '<<w<<',';std::cerr<<"\nPrograms (draws, first step):";for(std::size_t k=0;k<s.programs.size();++k)std::cerr<<' '<<k<<": "<<s.programs[k].first<<" ("<<s.programs[k].second<<')';std::cerr<<std::endl;}
    if(s.forgotten)std::cerr<<"New renderer: what it keeps sent anew "<<s.forgotten<<" times"<<std::endl;
    for(const auto& [what,n]:s.unknown)std::cerr<<"  not drawable: "<<what<<" ("<<n.first<<" steps, first "<<n.second<<")"<<std::endl;
    for(const auto& [what,n]:s.missing)std::cerr<<"  drawn without its texture, left out: "<<what<<" ("<<n.first<<" steps, first "<<n.second<<")"<<std::endl;
}

void Live::gif(std::span<const std::uint8_t> data,bool from_vif1) {
    auto& s=*state_;
    if(from_vif1 && s.in_step)return; // The step's list says it.
    State::Work w{State::Work::Gif};w.data.assign(data.begin(),data.end());s.push(std::move(w));
}

std::span<const std::uint32_t> Live::list(std::vector<std::uint32_t>& words) {
    auto& s=*state_;
    if(!s.in_step)return words;
    State::Work w{State::Work::List};w.words=s.spareWords();w.words->swap(words);s.running=w.words;s.push(std::move(w));
    return *s.running;
}

void Live::startStep(const Vif1& vif) {
    auto& s=*state_;
    State::Work w{State::Work::Start};w.vif=std::make_unique<Vif1>(vif);s.in_step=true;s.push(std::move(w));
}

bool Live::finishStep(Clock::time_point field_start,bool shown,const std::string& path,bool between) {
    auto& s=*state_;
    if(!s.in_step)return false;
    s.in_step=false;
    State::Work w{State::Work::Finish};w.field_start=field_start;w.path=path;w.between=between;
    // A window too small to see is drawn for at the size it had, and shown nothing: the step's own picture alone, for what the next ones take from it.
    const auto size=s.size();const bool seen=size.first>=State::least_size && size.second>=State::least_size;
    if(seen)s.last_size=size;
    const bool ours=shown && s.usable && !s.failed; // The reading thread may find a step good after the drawing one has failed.
    w.size=s.last_size;w.shown=ours && seen;w.flip=s.flip;w.where=s.where;
    w.two_tone=live_settings::on("BT2_FIGHTER_SHADING");w.edge_light=live_settings::on("BT2_FIGHTER_EDGE_LIGHT");w.fine_edges=live_settings::on("BT2_FINE_EDGES"); // Read here, where the menu changes them; a step's pictures share them.
    s.push(std::move(w));
    return ours;
}

DisplayFrame Live::picture() {
    auto& s=*state_;DisplayFrame frame;
    // The game's thread has the original's GS thread's command pools: that one stands still meanwhile.
    s.original.whilePausedAside([&] {
        Vulkan::ImageHandle image;{std::lock_guard hold(s.lock);image=s.newest;}
        if(!image)return;
        auto& device=s.original.device();
        frame.width=image->get_width();frame.height=image->get_height();
        Vulkan::BufferCreateInfo info{};info.domain=Vulkan::BufferDomain::CachedHost;info.size=VkDeviceSize(frame.width)*frame.height*4;info.usage=VK_BUFFER_USAGE_TRANSFER_DST_BIT;
        const auto buffer=makeBuffer(device,info);
        Recording cmd(device);
        cmd->barrier(VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,VK_ACCESS_2_MEMORY_WRITE_BIT,VK_PIPELINE_STAGE_2_TRANSFER_BIT,VK_ACCESS_2_TRANSFER_READ_BIT);
        cmd->copy_image_to_buffer(*buffer,*image,0,{0,0,0},{frame.width,frame.height,1},0,0,{VK_IMAGE_ASPECT_COLOR_BIT,0,0,1});
        cmd->barrier(VK_PIPELINE_STAGE_2_TRANSFER_BIT,VK_ACCESS_2_TRANSFER_WRITE_BIT,VK_PIPELINE_STAGE_2_HOST_BIT,VK_ACCESS_2_HOST_READ_BIT);
        Vulkan::Fence done;cmd.submit(&done);done->wait();
        const auto* rgba=static_cast<const std::uint32_t*>(device.map_host_buffer(*buffer,Vulkan::MEMORY_ACCESS_READ_BIT));
        frame.bgra.resize(std::size_t(frame.width)*frame.height);
        for(std::size_t k=0;k<frame.bgra.size();++k) {const auto c=rgba[k];frame.bgra[k]=0xFF000000u|((c&0xFF)<<16)|(c&0xFF00)|((c>>16)&0xFF);}
        device.unmap_host_buffer(*buffer,Vulkan::MEMORY_ACCESS_READ_BIT);
    });
    return frame;
}

void Live::hideView(unsigned mark) {state_->reader.hidden_view=mark;}

void Live::at(unsigned flip,const char* where) {state_->flip=flip;state_->where=where;}

bool Live::stopped() const {return state_->failed;}

std::string Live::Fallback::text() const {
    std::string all=std::string(where)+", from flip "+std::to_string(flip)+" on";
    if(!stopped.empty())return all+": the new renderer stopped: "+stopped;
    all+=", "+std::to_string(steps)+(steps==1?" picture":" pictures")+" of the game: ";
    bool first=true;
    for(const auto& [what,n]:why) {all+=(first?"":", ")+what+" ("+std::to_string(n)+")";first=false;}
    return all;
}

bool Live::undrawable() const {return state_->undrawable || state_->failed;}

unsigned Live::percent() const {return unsigned(State::drawing_sizes[state_->smaller]*100+0.5);}

void Live::useHdTextures(std::shared_ptr<HdTexturePack> pack) {
    State::Work w{State::Work::Pack};w.pack=std::move(pack);state_->push(std::move(w));
}

void Live::smoothEffects(bool on) {state_->smooth_effects=on;}

void Live::leave() {
    auto& s=*state_;
    s.in_step=false;s.push(State::Work{State::Work::Leave});
}
}
