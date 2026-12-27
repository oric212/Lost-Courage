#include "scene/effect_textures.h"
#include "gs/textures/picture_sharpener.h"
#include "host/thread_priority.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>

namespace scene {
namespace {
constexpr int factor=int(picture_sharpener::factor),margin=6;

// With what stands beside it when it is drawn, as these pictures repeat: a beam's body goes on at its other side. A quarter of a
// ring, drawn four times mirrored, does not: its own edge goes on, or a dark cross would stay in the ring.
std::vector<std::uint32_t> withMargin(const std::vector<std::uint32_t>& p,int w,int h) {
    const auto apart=[&](int x0,int y0,int x1,int y1) { // As they are seen: the colour by its alpha.
        const auto a=p[std::size_t(y0*w+x0)],b=p[std::size_t(y1*w+x1)];int sum=0;
        for(int k=0;k<24;k+=8)sum+=std::abs(int(a>>k&255)*int(a>>24)-int(b>>k&255)*int(b>>24))/128;
        return sum;
    };
    int across=0,beside_x=0,down=0,beside_y=0;
    for(int y=0;y<h;++y) {across+=apart(0,y,w-1,y);beside_x+=apart(0,y,1,y)+apart(w-2,y,w-1,y);}
    for(int x=0;x<w;++x) {down+=apart(x,0,x,h-1);beside_y+=apart(x,0,x,1)+apart(x,h-2,x,h-1);}
    const bool repeat_x=across<=beside_x+3*h,repeat_y=down<=beside_y+3*w;
    const auto at=[](int v,int size,bool repeat) {return repeat?(v+size)%size:std::clamp(v,0,size-1);};
    const int wide=w+2*margin,high=h+2*margin;
    std::vector<std::uint32_t> out(std::size_t(wide)*std::size_t(high));
    for(int y=0;y<high;++y)for(int x=0;x<wide;++x)out[std::size_t(y*wide+x)]=p[std::size_t(at(y-margin,h,repeat_y)*w+at(x-margin,w,repeat_x))];
    return out;
}
}

EffectTextures::Picture EffectTextures::enlarge(const Picture& little) {
    auto with=withMargin(little.colours,int(little.width),int(little.height));
    for(auto& c:with)c=(c&0xFFFFFF)|std::min((c>>24)*2,255u)<<24; // The sharpener's opaque is 255.
    // Smoothed along its lines, for glows as for lightning; their edges stay soft: drawn together, a glow became flat rings.
    const auto large=picture_sharpener::sharpen(with,little.width+2*margin,little.height+2*margin,picture_sharpener::Edges::Soft);
    Picture out{little.key,little.width*factor,little.height*factor,{},little.asked};out.colours.reserve(std::size_t(out.width)*out.height);
    for(unsigned y=0;y<out.height;++y)for(unsigned x=0;x<out.width;++x) {
        const auto c=large[std::size_t(y+margin*factor)*((little.width+2*margin)*factor)+x+margin*factor];
        out.colours.push_back((c&0xFFFFFF)|((c>>24)*128+127)/255<<24);
    }
    return out;
}

bool EffectTextures::fades(const std::vector<std::uint32_t>& colours) {
    std::size_t unseen=0;
    for(const auto c:colours)unseen+=(c>>24)<16 || ((c|c>>8|c>>16)&0xF8)==0;
    return unseen*10>colours.size();
}

EffectTextures::EffectTextures():thread_([this]{run();}) {}

EffectTextures::~EffectTextures() {
    {std::lock_guard hold(lock_);stop_=true;}
    changed_.notify_all();thread_.join();
}

void EffectTextures::ask(Picture little) {
    little.asked=std::chrono::steady_clock::now();
    {std::lock_guard hold(lock_);asked_.push_back(std::move(little));}
    changed_.notify_all();
}

std::optional<EffectTextures::Picture> EffectTextures::take() {
    std::lock_guard hold(lock_);
    if(done_.empty())return {};
    auto made=std::move(done_.front());done_.pop_front();
    return made;
}

void EffectTextures::run() {
    giveWayToTheGameIfSharing();
    std::unique_lock hold(lock_);
    for(;;) {
        changed_.wait(hold,[this]{return stop_ || !asked_.empty();});
        if(stop_)return;
        const auto little=std::move(asked_.front());asked_.pop_front();
        hold.unlock();
        auto made=enlarge(little);
        hold.lock();
        took_.push_back(std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-little.asked).count());
        done_.push_back(std::move(made));
    }
}

std::string EffectTextures::summary() {
    std::lock_guard hold(lock_);
    auto t=took_;std::sort(t.begin(),t.end());char text[200]="Smooth effects: no picture enlarged";
    if(!t.empty())std::snprintf(text,sizeof text,"Smooth effects: %zu pictures enlarged, each ready within %.0f ms (half of them %.0f); %zu still waiting",t.size(),t.back(),t[t.size()/2],asked_.size());
    return text;
}
}
