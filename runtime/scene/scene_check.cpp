// The scene reader against the original on recorded steps (docs/renderer.md): what the vector unit's programs put out
// for each batch of model vertices is compared with scene::place. Needs a folder written with BT2_VIF1_DUMP
// (runtime/probe/entry_probe.cpp).
// With a size, each step is also drawn by the new renderer, without a window: <folder>/scene-<flip>.ppm; and with
// BT2_SCENE_BUFFERS=1 every buffer (scene-<flip>-<base>-<n>.ppm, -a.pgm its alpha). BT2_SCENE_REPEAT=<n> draws each that
// often and prints the times.
// BT2_HD_TEXTURES=<folder>, BT2_SMOOTH_EFFECTS=1: as in the game, loaded before each step is drawn. BT2_SCENE_PASSES=1, with
// BT2_SCENE_REPEAT: the card's time for each pass; BT2_SCENE_PICTURES=0: none written. BT2_SCENE_REPEAT_AT=<t>: with BT2_SCENE_BETWEEN, times a picture in between.
// BT2_SCENE_SIZES=<w>x<h>,...: the steps are drawn at these sizes in turn, each prepared before (Renderer::prepareSize).
// BT2_SCENE_BETWEEN=<n>: n - 1 pictures between each two steps (scene-<flip>-t<k>.ppm), and how far what is mixed for the
// middle is from what the vector unit is given for the middle of the original renderer's 60 fps.
//     bt2-scene-check <folder> <first flip> [flips] [<width>x<height>]
#include "scene/list_pairing.h"
#include "scene/scene_reader.h"
#include "scene/scene_renderer.h"
#include "vu/vif1_blend.h"
#include "context.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <memory>
#include <optional>
#include <thread>

namespace {
std::vector<char> load(const std::string& path) {
    std::ifstream in(path,std::ios::binary);
    if(!in) {std::fprintf(stderr,"cannot read %s\n",path.c_str());std::exit(2);}
    return {std::istreambuf_iterator<char>(in),{}};
}
const char* const program_names[]={"None","Fighter","Over","PlainA","PlainB","Still","StillMtx","Shadow","Stage","Moving"};
void write(const std::string& path,const std::uint8_t* rgba,unsigned width,unsigned height,bool alpha) {
    std::ofstream out(path,std::ios::binary);out<<(alpha?"P5":"P6")<<"\n"<<width<<" "<<height<<"\n255\n";
    std::vector<char> row;row.reserve(std::size_t(width)*height*3);
    for(std::size_t k=0;k<std::size_t(width)*height;++k)if(alpha)row.push_back(char(rgba[k*4+3])); else for(int c=0;c<3;++c)row.push_back(char(rgba[k*4+std::size_t(c)]));
    out.write(row.data(),std::streamsize(row.size()));
}
// The card without a window.
struct Card {
    Vulkan::ContextHandle context=Util::make_handle<Vulkan::Context>();
    Vulkan::DeviceHandle device=Util::make_handle<Vulkan::Device>();
    std::unique_ptr<scene::Renderer> renderer;
    Card() {
        context->set_num_thread_indices(HdTexturePack::loader_thread_index+1);
        if(!Vulkan::Context::init_loader(nullptr) || !context->init_instance_and_device(nullptr,0,nullptr,0,Vulkan::CONTEXT_CREATION_ENABLE_PUSH_DESCRIPTOR_BIT)) {std::fprintf(stderr,"no Vulkan device\n");std::exit(2);}
        device->set_context(*context);renderer=std::make_unique<scene::Renderer>(*device);
        if(const char* folder=std::getenv("BT2_HD_TEXTURES"))renderer->pack=std::make_shared<HdTexturePack>(*device,folder,std::uint64_t(4)<<30,false);
        renderer->smooth_effects=std::getenv("BT2_SMOOTH_EFFECTS")!=nullptr;renderer->fine_edges=std::getenv("BT2_FINE_EDGES")!=nullptr;
    }
    ~Card() {device->wait_idle();}
    void save(const Vulkan::Image& image,const std::string& path,bool alpha) {
        const unsigned w=image.get_width(),h=image.get_height();
        Vulkan::BufferCreateInfo info{};info.domain=Vulkan::BufferDomain::CachedHost;info.size=std::size_t(w)*h*4;info.usage=VK_BUFFER_USAGE_TRANSFER_DST_BIT;
        auto buffer=device->create_buffer(info);
        auto cmd=device->request_command_buffer();
        cmd->copy_image_to_buffer(*buffer,image,0,{0,0,0},{w,h,1},0,0,{VK_IMAGE_ASPECT_COLOR_BIT,0,0,1});
        cmd->barrier(VK_PIPELINE_STAGE_2_TRANSFER_BIT,VK_ACCESS_2_TRANSFER_WRITE_BIT,VK_PIPELINE_STAGE_2_HOST_BIT,VK_ACCESS_2_HOST_READ_BIT);
        Vulkan::Fence fence;device->submit(cmd,&fence);fence->wait();
        const auto* rgba=static_cast<const std::uint8_t*>(device->map_host_buffer(*buffer,Vulkan::MEMORY_ACCESS_READ_BIT));
        write(path+".ppm",rgba,w,h,false);if(alpha)write(path+"-a.pgm",rgba,w,h,true);
        device->unmap_host_buffer(*buffer,Vulkan::MEMORY_ACCESS_READ_BIT);
    }
};
struct Tally {std::uint64_t batches=0,vertices=0,left_out=0,unmatched=0,outside=0,wrongly=0,other_texture=0,cut=0,ours=0,cut_otherwise=0;double cut_most=0,cut_most_st=0,cut_most_z=0;int cut_colour=0;double most=0,most_z=0,most_st=0;int most_colour=0;};
}

static bool clipsNothing(scene::Program p) {return p!=scene::Program::Still && p!=scene::Program::StillMtx && p!=scene::Program::Shadow;}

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

    unsigned width=0,height=0;
    if(argc>4 && std::sscanf(argv[4],"%ux%u",&width,&height)!=2) {std::fprintf(stderr,"a size is <width>x<height>\n");return 2;}
    std::unique_ptr<Card> card;
    if(width) {card=std::make_unique<Card>();card->renderer->resize(width,height);}
    auto reader=std::make_unique<scene::Reader>();
    reader->start(memory,registers,*vif);
    scene::Step check_middle;scene::ListPairing pairs;unsigned parts_seen=0,parts_moving=0,parts_differ=0;
    std::array<Tally,10> tallies{};
    std::vector<std::vector<std::vector<std::uint8_t>>> kicks(1); // By start of the unit: the packets it sent.
    vif->vu.on_ran=[&](std::uint32_t,std::uint64_t,std::uint64_t){kicks.emplace_back();};
    reader->on_batch=[&](const scene::Reader::Batch& b) {
        auto& t=tallies[unsigned(b.program)];++t.batches;
        const unsigned lists=b.program==scene::Program::Fighter || b.program==scene::Program::Over?2:1;
        std::vector<scene::Vertex> fans,cuts;
        const std::uint64_t before_batch[2]{b.held[0],b.held[1]};
        unsigned list=0;std::uint64_t tex0[2]{before_batch[0],before_batch[1]}; // The textures the chip has, by context.
        if(b.start<kicks.size())for(const auto& packet:kicks[b.start])for(std::size_t at=0;at+16<=packet.size() && list<lists;) {
            std::uint64_t tag,names;std::memcpy(&tag,&packet[at],8);std::memcpy(&names,&packet[at+8],8);at+=16;
            const unsigned loops=unsigned(tag&0x7FFF),count=unsigned(tag>>60);
            if(((tag>>58)&3)==0 && count==1)for(unsigned k=0;k<loops && at+k*16+16<=packet.size();++k) {
                std::uint64_t value;std::memcpy(&value,&packet[at+k*16],8);
                const unsigned r=(names&0xF)==0xE?packet[at+k*16+8]:unsigned(names&0xF);
                if(r==6 || r==7)tex0[r-6]=value&~(7ull<<61);
            }
            if((names&0xFFF)==0x412 && count==3 && loops==b.count && ((tag>>47)&7)!=5)if(~b.tex0[list] && tex0[(tag>>56)&1]!=b.tex0[list])++t.other_texture;
            if(((tag>>47)&7)==5 && count==3)for(unsigned k=2;k<loops;++k)for(const unsigned corner:{0u,k-1,k}) { // A triangle it cut itself.
                float st[3];std::uint32_t colour[4],xyz[4];const auto* v=&packet[at+corner*48];
                std::memcpy(st,v,12);std::memcpy(colour,v+16,16);std::memcpy(xyz,v+32,16);
                if(xyz[3]&0x8000)continue; // A marked triangle's piece: sent, not drawn.
                fans.push_back({std::int32_t(xyz[0])/16.0f,std::int32_t(xyz[1])/16.0f,xyz[2]>>4,colour[0]|colour[1]<<8|colour[2]<<16|colour[3]<<24,st[0],st[1],st[2],255});
            }
            if((names&0xFFF)==0x412 && count==3 && loops==b.count && ((tag>>47)&7)!=5) { // Not a fan: a triangle it clipped itself.
                bool past[3]{};
                for(unsigned k=0;k<loops;++k) {
                    const auto* v=&packet[at+k*48];
                    float st[3];std::uint32_t colour[4],xyz[4];std::memcpy(st,v,12);std::memcpy(colour,v+16,16);std::memcpy(xyz,v+32,16);
                    const auto placed=scene::place(b.program,list,b.constants,b.vertices+k*scene::vertexQuads(b.program));
                    past[k%3]=placed.outside;
                    if(k>=2 && clipsNothing(b.program) && b.program!=scene::Program::Stage && (past[0] || past[1] || past[2])!=((xyz[3]&0x8000)!=0))++t.wrongly;
                    if(xyz[3]&0x8000) {++t.left_out;continue;}
                    ++t.vertices;
                    const double x=placed.x/placed.w,y=placed.y/placed.w,z=placed.z/placed.w*16;
                    if(x<0 || y<0 || x>=4096 || y>=4096) {++t.outside;continue;}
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
        if(scene::clips(b.program)) { // The same triangles cut the same way.
            const unsigned per=scene::vertexQuads(b.program);
            std::vector<scene::Quad> quads(b.vertices,b.vertices+std::size_t(b.count)*per);std::vector<std::uint32_t> indices;
            for(unsigned k=2;k<b.count;++k) {
                std::uint32_t skip=0;if(b.program==scene::Program::Shadow)std::memcpy(&skip,&quads[std::size_t(k)*per][3],4);
                if(!skip)indices.insert(indices.end(),{k-2,k-1,k});
            }
            scene::cut(b.program,b.constants,quads,indices,cuts);
            t.cut+=fans.size()/3;t.ours+=cuts.size()/3;
            if(cuts.size()==fans.size())for(std::size_t k=0;k<cuts.size();++k) {
                const auto &x=cuts[k],&y=fans[k];
                t.cut_most=std::max({t.cut_most,std::abs(double(x.x-y.x)),std::abs(double(x.y-y.y))});
                t.cut_most_z=std::max(t.cut_most_z,std::abs(double(x.z)-double(y.z))/16777216.0);
                t.cut_most_st=std::max({t.cut_most_st,std::abs(double(x.s)/x.q-double(y.s)/y.q),std::abs(double(x.t)/x.q-double(y.t)/y.q)});
                if(std::getenv("BT2_SCENE_CUTS"))std::printf("cut %d.%zu at %.2f %.2f z %u st %.4f %.4f q %.6f | unit %.2f %.2f z %u st %.4f %.4f q %.6f\n",int(b.program),k,x.x,x.y,x.z,x.s/x.q,x.t/x.q,x.q,y.x,y.y,y.z,y.s/y.q,y.t/y.q,y.q);
                for(int c=0;c<32;c+=8)t.cut_colour=std::max(t.cut_colour,std::abs(int(x.rgba>>c&255)-int(y.rgba>>c&255)));
            } else ++t.cut_otherwise;
        }
    };
    std::vector<std::vector<std::uint32_t>> older_lists;unsigned forget=0;
    const char* parts_text=std::getenv("BT2_SCENE_BETWEEN");const unsigned parts=parts_text?std::max(1,std::atoi(parts_text)):1;
    for(unsigned flip=first;flip<first+flips;++flip) {
        const auto file=load(folder+"/vif1-"+std::to_string(flip)+".bin");
        std::vector<std::vector<std::uint32_t>> lists;
        for(std::size_t at=0;at+4<=file.size();) {
            std::uint32_t n;std::memcpy(&n,&file[at],4);at+=4;
            lists.emplace_back(n);std::memcpy(lists.back().data(),&file[at],std::size_t(n)*4);at+=std::size_t(n)*4;
        }
        for(const auto& words:lists)vif->run(words,[](auto){},[&](std::span<const std::uint8_t> packet){kicks.back().emplace_back(packet.begin(),packet.end());});
        reader->begin(std::exchange(forget,0u));
        const auto began=std::chrono::steady_clock::now();
        std::vector<std::vector<std::uint32_t>> before(lists.size()),middle(lists.size());
        double blend_ms=0;
        if(parts>1 && older_lists.size()==lists.size())for(std::size_t k=0;k<lists.size();++k) {
            const auto a=walkVif1(older_lists[k]),b=walkVif1(lists[k]);
            const auto pairing=a && b?pairVif1(*a,*b):std::nullopt;
            if(!pairing) {std::printf("  list %zu does not pair\n",k);continue;}
            blendVif1(before[k],*pairing,older_lists[k],lists[k],0.0f);
            blend_ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-began).count();
            blendVif1(middle[k],*pairing,older_lists[k],lists[k],0.5f);
        }
        if(blend_ms>0) { // The same reader, twice: what moves is the only difference.
            auto other=std::make_unique<scene::Reader>(*reader);other->on_batch={};
            for(std::size_t k=0;k<lists.size();++k)other->list(middle[k].empty()?lists[k]:middle[k]);
            check_middle=other->take();
        }
        // As a running game reads them, the older values afterwards (Reader::listFirst): the same step has to come out.
        scene::Step in_parts;bool same_pairs=true;
        {
            auto other=std::make_unique<scene::Reader>(*reader);other->on_batch={};
            for(std::size_t k=0;k<lists.size();++k) {
                const auto shared=[](const std::vector<std::uint32_t>& l) {return std::make_shared<std::vector<std::uint32_t>>(l);};
                const auto words=shared(lists[k]);std::optional<Vif1Walk> walk;
                scene::ListPairing::Kept last;if(k<older_lists.size())last.words=shared(older_lists[k]);
                pairs.start(words,last.words?&last:nullptr);other->listFirst(*words);
                const bool moves=pairs.finish(walk)==scene::ListPairing::Found::Moves;
                other->listBefore(moves?&pairs.before():nullptr);
                same_pairs=same_pairs && moves==!before[k].empty(); // Not at a camera's cut, which is only looked for there.
            }
            in_parts=other->take();
        }
        const auto reading=std::chrono::steady_clock::now();
        for(std::size_t k=0;k<lists.size();++k)reader->list(lists[k],before[k]);
        auto step=reader->take();
        const auto equal=[](const auto& a,const auto& b) {return a.size()==b.size() && (a.empty() || !std::memcmp(a.data(),b.data(),a.size()*sizeof a[0]));};
        if(!equal(step.vertices,in_parts.vertices) || !equal(step.constants,in_parts.constants) || step.draws.size()!=in_parts.draws.size())++parts_differ;
        if(same_pairs) {
            ++parts_seen;parts_moving+=!step.constants_before.empty();
            if(!equal(step.vertices_before,in_parts.vertices_before) || !equal(step.constants_before,in_parts.constants_before))++parts_differ;
        }
        if(blend_ms>0) {
            std::vector<scene::Quad> constants;std::vector<scene::Vertex> corners;
            const auto mixing=std::chrono::steady_clock::now();
            scene::between(step,0.5f,constants,corners);
            const double mix_ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-mixing).count();
            std::vector<double> off;
            const auto& m=check_middle;
            if(m.vertices.size()==corners.size())for(std::size_t k=0;k<corners.size();++k)if(std::memcmp(&step.vertices[k],&step.vertices_before[k],sizeof corners[k]))off.push_back(std::hypot(double(corners[k].x-m.vertices[k].x),double(corners[k].y-m.vertices[k].y)));
            const auto moved=off.size();std::sort(off.begin(),off.end());
            double worst=0;std::size_t changed=0;
            if(m.constants.size()==constants.size())for(std::size_t k=0;k<constants.size();++k) {
                changed+=std::memcmp(&step.constants[k],&step.constants_before[k],16)!=0;
                for(int c=0;c<4;++c)worst=std::max(worst,std::abs(double(constants[k][c]-m.constants[k][c]))/std::max(1.0,std::abs(double(m.constants[k][c]))));
            }
            std::printf("  between: blended in %.2f ms, mixed in %.3f ms; %zu corners move (from the blend at 0.5: median %.3f px, 99%% %.3f, most %.3f), %zu constants (at most %.4f of their size)%s\n",blend_ms,mix_ms,moved,
                moved?off[moved/2]:0,moved?off[moved*99/100]:0,moved?off.back():0,changed,worst,m.vertices.size()==corners.size() && m.constants.size()==constants.size()?"":"; THE SHAPES DIFFER");
        }
        older_lists=lists;
        const double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-reading).count();
        std::size_t models=0;for(const auto& d:step.draws)models+=d.kind==scene::Draw::Model;
        std::printf("flip %u: read in %.2f ms (with the check); %zu draws (%zu of models), %zu states, %zu textures, %zu buffers, %zu vertices, %zu constants, new: %zu meshes, %zu pictures, %zu palettes\n",
                    flip,ms,step.draws.size(),models,step.states.size(),step.textures.size(),step.buffers.size(),step.vertices.size(),step.constants.size(),step.meshes.size(),step.pictures.size(),step.palettes.size());
        for(const auto& b:step.buffers)std::printf("  buffer %x width %u format %x rows %u%s%s\n",b.base,b.width,b.format,b.rows,b.reduced?" reduced":"",b.models?" models":"");
        for(const auto& [what,n]:step.unknown)std::printf("  unknown: %s (%u)\n",what.c_str(),n);
        for(const auto& [what,n]:step.missing)std::printf("  left out, its texture is not there: %s (%u)\n",what.c_str(),n);
        if(card) {
            auto& r=*card->renderer;auto& device=*card->device;
            if(const char* text=std::getenv("BT2_SCENE_SIZES")) {
                std::vector<std::pair<unsigned,unsigned>> sizes;
                for(const char* at=text;at;at=std::strchr(at,',')) {at+=*at==',';unsigned w=0,h=0;if(std::sscanf(at,"%ux%u",&w,&h)==2)sizes.emplace_back(w,h);}
                if(!sizes.empty()) {
                    const auto [w,h]=sizes[(flip-first)%sizes.size()];unsigned calls=1;while(!r.prepareSize(w,h))++calls;
                    const auto at=std::chrono::steady_clock::now();r.resize(w,h);width=w;height=h;
                    std::printf("  size %ux%u: prepared in %u calls, changed in %.2f ms\n",w,h,calls,std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-at).count());
                }
            }
            forget=r.take(step);
            if(r.pack || r.smooth_effects)for(unsigned k=0;k<24;++k) { // What is loaded or made beside the drawing is there.
                if(r.pack) {r.pack->startFrame();r.pack->waitLoaded();}
                std::this_thread::sleep_for(std::chrono::milliseconds(15));forget|=r.take(step);device.next_frame_context();
            }
            r.two_tone=std::getenv("BT2_FIGHTER_SHADING") && std::getenv("BT2_FIGHTER_SHADING")[0]!='0';r.edge_light=std::getenv("BT2_FIGHTER_EDGE_LIGHT") && std::getenv("BT2_FIGHTER_EDGE_LIGHT")[0]!='0';r.smooth=!std::getenv("BT2_SCENE_SMOOTH") || std::getenv("BT2_SCENE_SMOOTH")[0]!='0';
            if(const char* stop=std::getenv("BT2_SCENE_STOP"))step.draws.resize(std::min(step.draws.size(),std::size_t(std::atoi(stop)))); // Only the first draws.
            // The first drawing is the picture; the last step is then drawn again for its times (each adds to the bloom's trail).
            const char* often=std::getenv("BT2_SCENE_REPEAT");const unsigned repeat=often && flip+1==first+flips?std::max(1u,unsigned(std::atoi(often))):0u;
            std::vector<double> records,draws;
            std::vector<std::pair<Vulkan::QueryPoolHandle,Vulkan::QueryPoolHandle>> marks;
            const float repeat_at=std::getenv("BT2_SCENE_REPEAT_AT")?float(std::atof(std::getenv("BT2_SCENE_REPEAT_AT"))):1.0f;float at_t=1;
            std::vector<std::vector<std::pair<std::string,Vulkan::QueryPoolHandle>>> passes;
            const auto drawOnce=[&] {
                auto cmd=device.request_command_buffer();
                auto start=cmd->write_timestamp(VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT);
                const auto at=std::chrono::steady_clock::now();
                if(std::getenv("BT2_SCENE_PASSES")) {passes.emplace_back();r.passed=&passes.back();}
                r.draw(*cmd,step,at_t);r.passed=nullptr;
                records.push_back(std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-at).count());
                marks.emplace_back(std::move(start),cmd->write_timestamp(VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT));
                Vulkan::Fence fence;device.submit(cmd,&fence);fence->wait();
                device.next_frame_context();
            };
            for(unsigned k=1;k<parts;++k) {
                auto cmd=device.request_command_buffer();r.draw(*cmd,step,float(k)/float(parts));device.submit(cmd);
                if(r.picture())card->save(*r.picture(),folder+"/scene-"+std::to_string(flip)+"-t"+std::to_string(k),false);
                device.next_frame_context();
            }
            drawOnce();if(std::getenv("BT2_SCENE_SIZES"))std::printf("  first drawing: processor %.2f ms\n",records[0]);
            const std::string path=folder+"/scene-"+std::to_string(flip);
            if(r.picture() && !(std::getenv("BT2_SCENE_PICTURES") && std::getenv("BT2_SCENE_PICTURES")[0]=='0'))card->save(*r.picture(),path,true);
            if(std::getenv("BT2_SCENE_BUFFERS"))for(std::size_t k=0;k<step.buffers.size();++k)if(const auto* image=r.image(k)) {
                char name[32];std::snprintf(name,sizeof name,"-%x-%zu",step.buffers[k].base,k);card->save(*image,path+name,true);
            }
            if(repeat) {
                records.clear();marks.clear();passes.clear();at_t=repeat_at;
                for(unsigned k=0;k<repeat;++k)drawOnce();
                for(int k=0;k<8;++k)device.next_frame_context(); // The card's times are read when a context comes round.
                for(const auto& [start,end]:marks)if(start->is_signalled() && end->is_signalled())draws.push_back(device.convert_device_timestamp_delta(start->get_timestamp_ticks(),end->get_timestamp_ticks())*1000);
                if(!passes.empty())for(std::size_t n=0;n<passes[0].size();++n) {
                    std::vector<double> times;
                    for(std::size_t k=0;k<passes.size();++k)if(n<passes[k].size())times.push_back(device.convert_device_timestamp_delta((n?passes[k][n-1].second:marks[k].first)->get_timestamp_ticks(),passes[k][n].second->get_timestamp_ticks())*1000);
                    std::sort(times.begin(),times.end());std::printf("  %6.3f ms %s\n",times[times.size()/2],passes[0][n].first.c_str());
                }
                std::sort(records.begin(),records.end());std::sort(draws.begin(),draws.end());
                std::printf("  drawn at %ux%u: %u draws, %u passes, %u copies, %u marks; median of %u: processor %.2f ms, graphics card %.2f ms\n",width,height,r.counts.draws,r.counts.passes,r.counts.copies,r.counts.marks,repeat,records[records.size()/2],draws.empty()?-1:draws[draws.size()/2]);
            }
        }
        if(std::getenv("BT2_SCENE_DRAWS"))for(const auto& d:step.draws) {
            const auto& s=step.states[d.state];const auto* t=s.texture>=0?&step.textures[std::size_t(s.texture)]:nullptr;
            std::printf("  %7u %-8s l%u to %x/%x mask %08x z %llx test %05llx prim %03x alpha %llx tex %s%llx %ux%u tfx %llx clamp %llx tex1 %llx fba %u cc %u n %u to %d half %.1f %.1f\n",d.at,d.kind==scene::Draw::Model?program_names[unsigned(d.program)]:"tris",d.list,s.frameBase(),s.frameFormat(),s.frameMask(),
                (unsigned long long)s.zbuf,(unsigned long long)s.test,s.prim,(unsigned long long)s.alpha,t?t->buffer!=-1?"buffer ":t->palette?"lit ":"":"-",t?(unsigned long long)(s.tex0&0x3FFFFFF):0ull,t?t->width:0,t?t->height:0,(unsigned long long)((s.tex0>>34)&7),(unsigned long long)s.clamp,(unsigned long long)s.tex1,s.fba,s.colclamp,d.count,d.buffer,d.half[0],d.half[1]);
            if(d.kind!=scene::Draw::Model && std::getenv("BT2_SCENE_DRAWS")[0]=='2')for(std::uint32_t v=d.first;v<d.first+std::min(d.count,std::getenv("BT2_SCENE_DRAWS")[1]?100000u:6u);++v) {const auto& c=step.vertices[v];std::printf("      %.3f %.3f z %x rgba %08x st %.4f %.4f %.4f\n",c.x,c.y,c.z,c.rgba,c.s,c.t,c.q);}
            if(t && t->palette && t->buffer>=0 && std::getenv("BT2_SCENE_DRAWS")[0]=='2')for(const auto& p:step.palettes)if(p.key==t->palette) {std::printf("      palette");for(int k=0;k<256;k+=5)std::printf(" %08x",p.colours[std::size_t(k)]);std::printf("\n");}
        }
    }
    bool good=!parts_differ;
    if(card && std::getenv("BT2_SCENE_WAYS")) {std::printf("ways to draw that are not in scene_ways.inc:");for(const auto w:card->renderer->newWays())std::printf(" %u,",w);std::printf("\n");}
    std::printf("read in two parts: %u steps with their older values, %u of them moving, %u differ\n",parts_seen,parts_moving,parts_differ);
    for(unsigned k=1;k<10;++k)if(const auto& t=tallies[k];t.batches) {
        std::printf("%-8s %6llu batches %7llu vertices (%llu not drawn by the unit, %llu off the raster): at most %.4f px off, depth %.2g, ST %.2g, colour %d; %llu batches without a packet, %llu triangles drawn only by one, %llu with another texture\n",program_names[k],
            (unsigned long long)t.batches,(unsigned long long)t.vertices,(unsigned long long)t.left_out,(unsigned long long)t.outside,t.most,t.most_z,t.most_st,t.most_colour,(unsigned long long)t.unmatched,(unsigned long long)t.wrongly,(unsigned long long)t.other_texture);
        if(t.cut || t.ours)std::printf("         cut: %llu triangles, ours %llu, %llu batches otherwise; at most %.3f px off, colour %d, ST %.2g, depth %.2g\n",(unsigned long long)t.cut,(unsigned long long)t.ours,(unsigned long long)t.cut_otherwise,t.cut_most,t.cut_colour,t.cut_most_st,t.cut_most_z);
        good=good && !t.wrongly && !t.other_texture && t.cut==t.ours && !t.cut_otherwise && t.cut_most<=0.08 && t.cut_colour<=1 && t.most<=1/64.0 && !t.unmatched && t.most_colour<=1;
    }
    std::printf(good?"vertices agree\n":"VERTICES DIFFER\n");
    return good?0:1;
}
