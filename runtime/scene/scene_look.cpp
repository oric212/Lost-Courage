#include "scene/scene_look.h"
#include <algorithm>
#include <bit>
#include <cmath>

namespace scene {
namespace {
using View=LookView;using Light=LookLight;
constexpr float near_plane=1.0f;
// A beam's part in front of the camera, on the screen: its ends and their radii in game pixels. False when all is behind.
bool project(const View& view,Light& light) {
    float a[3],b[3];std::copy(light.from,light.from+3,a);std::copy(light.to,light.to+3,b);
    if(a[2]<near_plane && b[2]<near_plane)return false;
    const auto cut=[](float* behind,const float* ahead) {
        const float t=(near_plane-behind[2])/(ahead[2]-behind[2]);
        for(int k=0;k<3;++k)behind[k]+=t*(ahead[k]-behind[k]);
    };
    if(a[2]<near_plane)cut(a,b);else if(b[2]<near_plane)cut(b,a);
    float ends[2][2];
    for(int e=0;e<2;++e) {
        const float* p=e?b:a;
        for(int k=0;k<2;++k)ends[e][k]=view.lens[k]*p[k]/p[2]+view.lens[2+k];
        light.size[e]=std::clamp(view.lens[0]*light.from[3]/p[2],1.0f,160.0f);
    }
    // Only what is on the screen can show its colour: the rest of a long beam is cut away.
    float from=0,to=1;
    const float low[2]={float(view.area[0]),0},high[2]={float(view.area[1]),447};
    for(int k=0;k<2;++k) {
        const float start=ends[0][k],length=ends[1][k]-start,margin=std::max(light.size[0],light.size[1]);
        if(std::abs(length)<0.01f)continue;
        float t0=(low[k]-margin-start)/length,t1=(high[k]+margin-start)/length;
        if(t0>t1)std::swap(t0,t1);
        from=std::max(from,t0);to=std::min(to,t1);
    }
    if(from>to) {from=0;to=1;} // Beside the screen: no colour is found there, and no light comes of it.
    const float s0=light.size[0],s1=light.size[1];
    for(int k=0;k<2;++k) {
        light.line[k]=ends[0][k]+from*(ends[1][k]-ends[0][k]);
        light.line[2+k]=ends[0][k]+to*(ends[1][k]-ends[0][k]);
    }
    light.size[0]=s0+from*(s1-s0);light.size[1]=s0+to*(s1-s0);
    return true;
}
}

bool lookOf(std::span<const Vertex> sprites,LookData& data,LookPush& push) {
    for(std::size_t n=0;n+2<sprites.size();n+=3) {
        const auto& first=sprites[n];const auto& last=sprites[n+1];
        const float a[4]={first.s,first.t,first.q,std::bit_cast<float>(first.rgba)},b[4]={last.s,last.t,last.q,std::bit_cast<float>(last.rgba)};
        if(last.z==Draw::look_view) {
            if(push.view_count==LookData::most_views)return false;
            auto& view=data.views[push.view_count++];
            std::copy(a,a+4,view.lens);
            view.depth[0]=b[0];view.depth[1]=b[1];view.depth[2]=1e9f;
            const auto area=std::uint32_t(b[3]);
            view.area[0]=std::int32_t(area&1023u);view.area[1]=std::int32_t(area>>10&1023u);
            view.area[2]=view.area[3]=std::int32_t(push.light_count);
            push.parts=std::uint32_t(b[2]);
        } else {
            if(!push.view_count || push.light_count==LookData::most_lights)continue;
            auto& view=data.views[push.view_count-1];auto& light=data.lights[push.light_count];
            std::copy(a,a+4,light.from);std::copy(b,b+4,light.to);
            if(!(light.from[3]>0) || !project(view,light))continue;
            light.size[2]=40.0f+12.0f*light.from[3]; // A blast's radius is 4 to 21, a fighter's height about 19.
            view.area[3]=std::int32_t(++push.light_count);
        }
    }
    return push.view_count!=0;
}
}
