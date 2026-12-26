#include "scene/scene_step.h"
#include <bit>
#include <cmath>
#include <cstring>

namespace scene {
void between(const Step& step,float t,std::vector<Quad>& constants,std::vector<Vertex>& vertices) {
    constants=step.constants;vertices=step.vertices;
    if(t>=1 || step.constants_before.size()!=constants.size() || step.vertices_before.size()!=vertices.size())return;
    const auto mix=[t](float a,float b) {return a+(b-a)*t;};
    for(std::size_t k=0;k<constants.size();++k) {
        const auto& a=step.constants_before[k];auto& b=constants[k];
        if(!std::memcmp(&a,&b,sizeof b))continue;
        for(unsigned c=0;c<4;++c)b[c]=mix(a[c],b[c]);
    }
    // A bone's axes keep their lengths as they turn.
    std::uint32_t last=~0u;
    for(const auto& d:step.draws) {
        const auto p=d.program;
        if(d.kind!=Draw::Model || d.constants==last || p==Program::Still || p==Program::StillMtx || p==Program::Shadow || p==Program::Stage)continue;
        last=d.constants;
        for(unsigned q=0;q<8;++q) {
            if(q%4==3)continue;
            const auto& a=step.constants_before[last+q];const auto& b=step.constants[last+q];auto& m=constants[last+q];
            if(!std::memcmp(&a,&b,sizeof b))continue;
            const auto length=[](const Quad& v) {return std::sqrt(v[0]*v[0]+v[1]*v[1]+v[2]*v[2]);};
            const float is=length(m),should=mix(length(a),length(b));
            if(is>1e-6f && std::isfinite(should))for(unsigned c=0;c<3;++c)m[c]*=should/is;
        }
    }
    for(std::size_t k=0;k<vertices.size();++k) {
        const auto& a=step.vertices_before[k];auto& b=vertices[k];
        if(!std::memcmp(&a,&b,sizeof b))continue;
        b.x=mix(a.x,b.x);b.y=mix(a.y,b.y);b.s=mix(a.s,b.s);b.t=mix(a.t,b.t);b.q=mix(a.q,b.q);b.fog=mix(a.fog,b.fog);
        b.z=std::uint32_t(double(a.z)+(double(b.z)-double(a.z))*double(t));
        std::uint32_t colour=0;
        for(unsigned c=0;c<32;c+=8)colour|=std::uint32_t(std::lround(mix(float((a.rgba>>c)&255),float((b.rgba>>c)&255))))<<c;
        b.rgba=colour;
    }
    for(const auto& d:step.draws)if(d.kind==Draw::Look)for(std::uint32_t k=d.first;k<d.first+d.count;++k) { // Numbers, not colours.
        const auto a=step.vertices_before[k].rgba,b=step.vertices[k].rgba;
        const bool area=k%3!=d.first%3 && step.vertices[k].z==Draw::look_view;
        vertices[k].rgba=area?b:std::bit_cast<std::uint32_t>(mix(std::bit_cast<float>(a),std::bit_cast<float>(b)));
    }
}
}
