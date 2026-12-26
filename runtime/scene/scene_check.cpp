// The scene reader against the original on recorded steps (docs/renderer.md): what the vector unit's programs put out
// for each batch of model vertices is compared with scene::place. Needs a folder written with BT2_VIF1_DUMP
// (runtime/probe/entry_probe.cpp).
//     bt2-scene-check <folder> <first flip> [flips]
#include "scene/scene_reader.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <memory>

namespace {
std::vector<char> load(const std::string& path) {
    std::ifstream in(path,std::ios::binary);
    if(!in) {std::fprintf(stderr,"cannot read %s\n",path.c_str());std::exit(2);}
    return {std::istreambuf_iterator<char>(in),{}};
}
const char* const program_names[]={"None","Fighter","Over","PlainA","PlainB","Still","StillMtx","Shadow","Stage","Moving"};
struct Tally {std::uint64_t batches=0,vertices=0,left_out=0,unmatched=0,far=0;double most=0,most_z=0,most_st=0;int most_colour=0;};
}

int main(int argc,char** argv) {
    if(argc<3) {std::fprintf(stderr,"bt2-scene-check <folder> <first flip> [flips]\n");return 2;}
    const std::string folder=argv[1];const unsigned first=unsigned(std::atoi(argv[2])),flips=argc>3?unsigned(std::atoi(argv[3])):1u;
    const auto state=load(folder+"/state-"+std::to_string(first)+".bin");
    auto vif=std::make_unique<Vif1>();
    std::vector<std::uint32_t> memory(1024*1024);std::array<std::uint64_t,0x64> registers{};
    const char* p=state.data();
    const auto get=[&](void* to,std::size_t n) {std::memcpy(to,p,n);p+=n;};
    if(state.size()!=4*1024*1024+sizeof registers+2*16384+sizeof vif->r) {std::fprintf(stderr,"state of another size: %zu\n",state.size());return 2;}
    get(memory.data(),memory.size()*4);get(registers.data(),sizeof registers);get(vif->vu.data.data(),16384);get(vif->vu.program.data(),16384);get(&vif->r,sizeof vif->r);

    auto reader=std::make_unique<scene::Reader>();
    reader->start(memory,registers,*vif);
    std::array<Tally,10> tallies{};
    std::vector<std::vector<std::vector<std::uint8_t>>> kicks(1); // By start of the unit: the packets it sent.
    vif->vu.on_ran=[&](std::uint32_t,std::uint64_t,std::uint64_t){kicks.emplace_back();};
    reader->on_batch=[&](const scene::Reader::Batch& b) {
        auto& t=tallies[unsigned(b.program)];++t.batches;
        const unsigned lists=b.program==scene::Program::Fighter || b.program==scene::Program::Over?2:1;
        unsigned list=0;
        if(b.start<kicks.size())for(const auto& packet:kicks[b.start])for(std::size_t at=0;at+16<=packet.size() && list<lists;) {
            std::uint64_t tag,names;std::memcpy(&tag,&packet[at],8);std::memcpy(&names,&packet[at+8],8);at+=16;
            const unsigned loops=unsigned(tag&0x7FFF),count=unsigned(tag>>60);
            if((names&0xFFF)==0x412 && count==3 && loops==b.count)  {
                for(unsigned k=0;k<loops;++k) {
                    const auto* v=&packet[at+k*48];
                    float st[3];std::uint32_t colour[4],xyz[4];std::memcpy(st,v,12);std::memcpy(colour,v+16,16);std::memcpy(xyz,v+32,16);
                    if(xyz[3]&0x8000) {++t.left_out;continue;}
                    ++t.vertices;
                    const auto placed=scene::place(b.program,list,b.constants,b.vertices+k*scene::vertexQuads(b.program));
                    const double x=placed.x/placed.w,y=placed.y/placed.w,z=placed.z/placed.w*16;
                    if(x<0 || y<0 || x>=4096 || y>=4096) {++t.far;continue;}
                    // The unit cuts to 1/16 pixel: how far ours is from what is cut to the same.
                    const auto from=[](double ours,std::uint32_t theirs) {const double d=ours-std::int32_t(theirs)/16.0;return d<0?-d:std::max(d-1/16.0,0.0);};
                    const double off=std::max(from(x,xyz[0]),from(y,xyz[1]));
                    t.most=std::max(t.most,off);t.most_z=std::max(t.most_z,std::abs(z-std::int32_t(xyz[2]))/16777216.0);
                    t.most_st=std::max({t.most_st,std::abs(placed.s/placed.w-st[0])*std::abs(double(placed.w)),std::abs(placed.t/placed.w-st[1])*std::abs(double(placed.w))});
                    for(int c=0;c<4;++c)t.most_colour=std::max(t.most_colour,std::abs(int(placed.colour[std::size_t(c)])-int(colour[c])));
                }
                ++list;
            }
            at+=std::size_t(loops)*count*16;
        }
        if(list<lists)++t.unmatched;
    };
    for(unsigned flip=first;flip<first+flips;++flip) {
        const auto file=load(folder+"/vif1-"+std::to_string(flip)+".bin");
        std::vector<std::vector<std::uint32_t>> lists;
        for(std::size_t at=0;at+4<=file.size();) {
            std::uint32_t n;std::memcpy(&n,&file[at],4);at+=4;
            lists.emplace_back(n);std::memcpy(lists.back().data(),&file[at],std::size_t(n)*4);at+=std::size_t(n)*4;
        }
        for(const auto& words:lists)vif->run(words,[](auto){},[&](std::span<const std::uint8_t> packet){kicks.back().emplace_back(packet.begin(),packet.end());});
        reader->begin();
        const auto began=std::chrono::steady_clock::now();
        for(const auto& words:lists)reader->list(words);
        const auto step=reader->take();
        const double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-began).count();
        std::size_t models=0;for(const auto& d:step.draws)models+=d.kind==scene::Draw::Model;
        std::printf("flip %u: read in %.2f ms (with the check); %zu draws (%zu of models), %zu states, %zu textures, %zu buffers, %zu vertices, %zu constants, new: %zu meshes, %zu pictures, %zu palettes\n",
                    flip,ms,step.draws.size(),models,step.states.size(),step.textures.size(),step.buffers.size(),step.vertices.size(),step.constants.size(),step.meshes.size(),step.pictures.size(),step.palettes.size());
        for(const auto& b:step.buffers)std::printf("  buffer %x width %u format %x rows %u%s\n",b.base,b.width,b.format,b.rows,b.models?" models":"");
        for(const auto& [what,n]:step.unknown)std::printf("  unknown: %s (%u)\n",what.c_str(),n);
        if(std::getenv("BT2_SCENE_DRAWS"))for(const auto& d:step.draws) {
            const auto& s=step.states[d.state];const auto* t=s.texture>=0?&step.textures[std::size_t(s.texture)]:nullptr;
            std::printf("  %7u %-8s l%u to %x/%x mask %08x z %llx test %05llx prim %03x alpha %llx tex %s%llx %ux%u tfx %llx clamp %llx tex1 %llx fba %u cc %u n %u\n",d.at,d.kind==scene::Draw::Model?program_names[unsigned(d.program)]:"tris",d.list,s.frameBase(),s.frameFormat(),s.frameMask(),
                (unsigned long long)s.zbuf,(unsigned long long)s.test,s.prim,(unsigned long long)s.alpha,t?t->buffer!=-1?"buffer ":t->palette?"lit ":"":"-",t?(unsigned long long)(s.tex0&0x3FFFFFF):0ull,t?t->width:0,t?t->height:0,(unsigned long long)((s.tex0>>34)&7),(unsigned long long)s.clamp,(unsigned long long)s.tex1,s.fba,s.colclamp,d.count);
        }
    }
    bool good=true;
    for(unsigned k=1;k<10;++k)if(const auto& t=tallies[k];t.batches) {
        std::printf("%-8s %6llu batches %7llu vertices (%llu not drawn by the unit, %llu off the raster): at most %.4f px off, depth %.2g, ST %.2g, colour %d; %llu batches without a packet\n",program_names[k],
            (unsigned long long)t.batches,(unsigned long long)t.vertices,(unsigned long long)t.left_out,(unsigned long long)t.far,t.most,t.most_z,t.most_st,t.most_colour,(unsigned long long)t.unmatched);
        good=good && t.most<=1/64.0 && !t.unmatched && t.most_colour<=1;
    }
    std::printf(good?"vertices agree\n":"VERTICES DIFFER\n");
    return good?0:1;
}
