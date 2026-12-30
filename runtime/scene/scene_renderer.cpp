#include "scene/scene_renderer.h"
#include "gs/gpu/hd_texture_image.h"
#include "scene/scene_look.h"
#include "scene/shaders/cover_vert_spv.h"
#include "scene/shaders/marks_frag_spv.h"
#include "scene/shaders/scene_frag_spv.h"
#include "scene/shaders/scene_look_frag_spv.h"
#include "scene/shaders/scene_vert_spv.h"
#include "scene/shaders/smooth_frag_spv.h"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <future>
#include <span>
#include <stdexcept>
#include <string>
#include <unordered_set>

namespace scene {
namespace {
// BT2_SCENE_FAIL=<n>: the nth image or buffer is one the card has no room for (a check of what follows).
void made(bool there,const char* what) {
    static std::atomic<int> left{std::getenv("BT2_SCENE_FAIL")?std::atoi(std::getenv("BT2_SCENE_FAIL")):0};
    if(!there || (left>0 && --left==0))throw std::runtime_error(std::string("the graphics card has no room for ")+what);
}
}
Vulkan::ImageHandle makeImage(Vulkan::Device& device,const Vulkan::ImageCreateInfo& info,const Vulkan::ImageInitialData* data) {auto image=device.create_image(info,data);made(bool(image),"a picture");return image;}
Vulkan::BufferHandle makeBuffer(Vulkan::Device& device,const Vulkan::BufferCreateInfo& info) {auto buffer=device.create_buffer(info);made(bool(buffer),"a buffer");return buffer;}

namespace {
constexpr unsigned game_width=512,game_height=448;
constexpr std::size_t block_quads=std::size_t(1)<<20,block_indices=std::size_t(1)<<20;

enum Flag : std::uint32_t { // shaders/scene_state.h
    textured=1,tcc=2,decal=4,texels=8,indexed=16,of_buffer=32,buffer_index=64,linear=128,wrap_s=256,wrap_t=512,fba=1024,feedback=2048,
    blended=4096,wrap_colour=8192,short_target=16384,short_texture=32768,reduce=65536,date=131072,datm=262144,reduced_texture=524288,
    highlight=1048576,texture24=2097152,depth_to_alpha=4194304,region_repeat_s=8388608,region_repeat_t=16777216,ink=33554432,recolour=67108864,smoke_soft=134217728,smoke_detail=268435456,high_definition=536870912,
    two_tones=1073741824,edge_lit=2147483648u
};
struct StateData {float target[4],texture[4],region[4];std::uint32_t mode[4],more[4];float scale[4],gain[4],offset[4];};
struct Push {std::uint32_t state,constants,first,program;float half[2];};

constexpr VkPipelineStageFlags2 drawing=VK_PIPELINE_STAGE_2_ALL_GRAPHICS_BIT;

void settle(Vulkan::CommandBuffer& cmd) { // What was drawn or copied is there for what follows.
    cmd.barrier(drawing|VK_PIPELINE_STAGE_2_TRANSFER_BIT,VK_ACCESS_2_MEMORY_WRITE_BIT,drawing|VK_PIPELINE_STAGE_2_TRANSFER_BIT,VK_ACCESS_2_MEMORY_READ_BIT|VK_ACCESS_2_MEMORY_WRITE_BIT);
}

Vulkan::Program* program(Vulkan::Device& device,std::span<const std::uint32_t> vert,std::span<const std::uint32_t> frag,bool scene) {
    Vulkan::ResourceLayout v,f;
    if(scene) {
        for(unsigned b=0;b<4;++b) {v.sets[0].storage_buffer_mask|=1u<<b;v.sets[0].meta[b].array_size=1;}
        for(unsigned b:{1u,4u}) {f.sets[0].storage_buffer_mask|=1u<<b;f.sets[0].meta[b].array_size=1;}
        f.output_mask=1;v.spec_constant_mask=3;f.spec_constant_mask=31;
        v.push_constant_size=f.push_constant_size=sizeof(Push);
    }
    if(!scene) {f.output_mask=1;v.push_constant_size=f.push_constant_size=sizeof(std::uint32_t);} // smooth.frag's `fine`.
    for(unsigned b=0;b<(scene?4u:2u);++b) {f.sets[1].sampled_image_mask|=1u<<b;f.sets[1].fp_mask|=1u<<b;f.sets[1].meta[b].array_size=1;}
    return device.request_program(device.request_shader(vert.data(),vert.size_bytes(),&v),device.request_shader(frag.data(),frag.size_bytes(),&f));
}

// How the card blends for ALPHA (shaders/scene.frag has the source's side); no factors: with what the target holds.
struct Blend {bool card=true;VkBlendFactor source=VK_BLEND_FACTOR_ONE;VkBlendOp op=VK_BLEND_OP_ADD;};
Blend blendOf(const State& s) {
    const unsigned a=unsigned(s.alpha&3),b=unsigned((s.alpha>>2)&3),c=unsigned((s.alpha>>4)&3),d=unsigned((s.alpha>>6)&3);
    Blend r;
    const bool subtract=b==0 && ((a==2 && d==1) || (a==1 && d==2)),known=(a==0 && ((b==1 && d==1) || (b==2 && d>=1))) || subtract;
    if(subtract)r.op=VK_BLEND_OP_REVERSE_SUBTRACT;
    if(c==1) {
        r.source=VK_BLEND_FACTOR_DST_ALPHA;
        r.card=known && a!=1 && b!=1 && d==1;
    } else r.card=known;
    return r;
}
}

// The card's fixed settings of a draw: each combination is a pipeline, which takes the driver 20 to 200 ms the first time
// ever (Renderer::prepare).
struct Way {
    unsigned screen=0,tests=0,writes=0,compare=1,mask=0,dated=0,sets=0,one=0;
    unsigned blend=0; // 0: off (the shader's; what covers all), 7: + target, 8: the alpha alone, 9 to 11: 3 to 5 with all of the target, 1: the source, 2: + target * factor, 3: source * its alpha +, 4: target * factor - source, 5: both, 6: target * factor (the veil: Renderer::veil_).
    unsigned smoke=0,fighter=0; // The shaders' SMOKE and FIGHTER.
    unsigned kind=0; // Of `kinds`.
    std::uint32_t number() const {return screen|tests<<1|writes<<2|compare<<3|mask<<5|dated<<9|sets<<10|one<<11|(blend&7)<<12|smoke<<15|fighter<<16|kind<<17|(blend>>3)<<21;}
    static Way of(std::uint32_t n) {return {n&1,n>>1&1,n>>2&1,n>>3&3,n>>5&15,n>>9&1,n>>10&1,n>>11&1,(n>>12&7)|(n>>21&1)<<3,n>>15&1,n>>16&1,n>>17&15};}
};
namespace {
// Those fights draw with, as recorded (BT2_SCENE_WAYS=1 prints a run's that are not here).
constexpr std::uint32_t known_ways[]={
#include "scene/scene_ways.inc"
};
// BT2_SCENE_WAYS=1: those that would be used if they were listed are, and newWays has them.
bool isKnown(const Way& w) {
    static const bool any=std::getenv("BT2_SCENE_WAYS")!=nullptr;if(any)return true;
    // Never destroyed: at the program's end the thread that draws may still be at a picture (it crashed there, 2026-12-29).
    static const auto& all=*[] {auto* v=new std::vector<bool>(1u<<22);for(const auto n:known_ways)(*v)[n]=true;return v;}();
    return all[w.number()];
}
// The common kinds of draws, whose pipelines have the shader's questions about them answered (scene.frag: ON, OFF, UNTESTED):
// the first that fits. 0 is all others, and what stands in for a way that scene_ways.inc does not list.
struct Kind {std::uint32_t on,off;bool untested;};
constexpr std::uint32_t rare=feedback|depth_to_alpha|ink|region_repeat_s|region_repeat_t|short_target;
constexpr Kind kinds[]={{0,0,false},
    {textured,rare|of_buffer|buffer_index|reduce|reduced_texture|indexed|recolour|short_texture|texture24|decal|highlight|fba,true}, // Effects.
    {textured,rare|of_buffer|buffer_index|reduce|reduced_texture|indexed|short_texture|texture24|decal,false}, // Models.
    {0,rare|textured,true}, // A colour.
    {textured|of_buffer,rare|linear|reduce|reduced_texture|indexed|recolour|high_definition|short_texture|texture24,true}, // A buffer, pixel by pixel.
    {textured|of_buffer|reduce|linear,rare|buffer_index|reduced_texture|indexed|recolour|high_definition|short_texture|texture24,true}, // Made smaller.
    {textured|of_buffer|reduced_texture|linear,rare|buffer_index|reduce|indexed|recolour|high_definition|short_texture|texture24,true}, // Larger again.
    {textured|of_buffer|linear,rare|buffer_index|reduce|reduced_texture|indexed|recolour|high_definition|short_texture|texture24,true},
    {textured|indexed,rare|of_buffer|buffer_index|reduce|reduced_texture|recolour|high_definition|short_texture|texture24|decal,false}, // Models with a palette.
    {textured|of_buffer|reduced_texture|linear|feedback,(rare&~std::uint32_t(feedback))|wrap_colour|buffer_index|reduce|indexed|recolour|high_definition|short_texture|texture24,true},
    {feedback,(rare&~std::uint32_t(feedback))|wrap_colour|textured,true}};
unsigned kindOf(std::uint32_t flags,bool untested) {
    for(unsigned k=1;k<std::size(kinds);++k)if((flags&kinds[k].on)==kinds[k].on && !(flags&kinds[k].off) && (untested || !kinds[k].untested))return k;
    return 0;
}
void setWay(Vulkan::CommandBuffer& cmd,const Way& w) {
    cmd.set_specialization_constant_mask(31);const auto& kind=kinds[w.kind];
    cmd.set_specialization_constant(2,kind.on);cmd.set_specialization_constant(3,kind.off);cmd.set_specialization_constant(4,std::uint32_t(kind.untested));cmd.set_specialization_constant(0,w.smoke);cmd.set_specialization_constant(1,w.fighter);
    static const bool coarse=!std::getenv("BT2_SCENE_COARSE") || std::getenv("BT2_SCENE_COARSE")[0]!='0';
    cmd.set_coarse_shading((w.smoke || w.blend==6) && coarse); // Smoke is soft: one shading for four pixels, its edges and depth still by pixel. BT2_SCENE_COARSE=0: every pixel.
    cmd.set_depth_test(w.tests,w.writes);
    cmd.set_depth_compare(w.compare==0?VK_COMPARE_OP_NEVER:w.compare==1?VK_COMPARE_OP_ALWAYS:w.compare==2?VK_COMPARE_OP_GREATER_OR_EQUAL:VK_COMPARE_OP_GREATER);
    cmd.set_color_write_mask(w.mask);
    cmd.set_stencil_test(w.dated || w.sets);
    if(w.dated || w.sets) {
        cmd.set_stencil_ops(w.dated?VK_COMPARE_OP_EQUAL:VK_COMPARE_OP_ALWAYS,!w.sets || (w.dated && w.one)?VK_STENCIL_OP_KEEP:w.dated?VK_STENCIL_OP_INVERT:VK_STENCIL_OP_REPLACE,VK_STENCIL_OP_KEEP,VK_STENCIL_OP_KEEP);
        cmd.set_stencil_reference(1,1,w.dated && !w.one?0:1);
    }
    cmd.set_blend_enable(w.blend!=0);
    if(w.blend>6) { // Without the shader's second colour: the card is twice as fast.
        cmd.set_blend_factors(w.blend==8?VK_BLEND_FACTOR_ZERO:w.blend==9 || w.blend==11?VK_BLEND_FACTOR_DST_ALPHA:VK_BLEND_FACTOR_ONE,VK_BLEND_FACTOR_ONE,VK_BLEND_FACTOR_ONE,VK_BLEND_FACTOR_ZERO);
        cmd.set_blend_op(w.blend>9?VK_BLEND_OP_REVERSE_SUBTRACT:VK_BLEND_OP_ADD,VK_BLEND_OP_ADD);
    } else if(w.blend) {
        cmd.set_blend_factors(w.blend==6?VK_BLEND_FACTOR_ZERO:w.blend==3 || w.blend==5?VK_BLEND_FACTOR_DST_ALPHA:VK_BLEND_FACTOR_ONE,VK_BLEND_FACTOR_ONE,w.blend>1?VK_BLEND_FACTOR_SRC1_COLOR:VK_BLEND_FACTOR_ZERO,VK_BLEND_FACTOR_SRC1_ALPHA);
        cmd.set_blend_op(w.blend==4 || w.blend==5?VK_BLEND_OP_REVERSE_SUBTRACT:VK_BLEND_OP_ADD,VK_BLEND_OP_ADD);
    }
}
}

std::vector<std::uint32_t> Renderer::newWays() const {
    std::vector<std::uint32_t> fresh;
    for(const auto w:ways_)if(std::find(std::begin(known_ways),std::end(known_ways),w)==std::end(known_ways))fresh.push_back(w);
    return fresh;
}

bool Renderer::prepare(Vulkan::CommandBuffer& cmd,std::size_t n) {
    if(n>std::size(known_ways))return false;
    auto info=Vulkan::ImageCreateInfo::render_target(8,8,VK_FORMAT_R8G8B8A8_UNORM);
    info.initial_layout=VK_IMAGE_LAYOUT_GENERAL;info.layout=Vulkan::ImageLayout::General;info.usage|=VK_IMAGE_USAGE_SAMPLED_BIT;
    const auto colour=makeImage(device_,info);
    info.format=VK_FORMAT_D32_SFLOAT_S8_UINT;info.usage=VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT|VK_IMAGE_USAGE_SAMPLED_BIT;
    const auto depth=makeImage(device_,info);
    const bool marks=n==std::size(known_ways);const auto w=marks?Way{1}:Way::of(known_ways[n]);
    Vulkan::RenderPassInfo pass;
    if(!marks) {pass.color_attachments[0]=&colour->get_view();pass.num_color_attachments=1;pass.load_attachments=pass.store_attachments=1;}
    if(w.screen) {pass.depth_stencil=&depth->get_view();pass.op_flags=Vulkan::RENDER_PASS_OP_LOAD_DEPTH_STENCIL_BIT|Vulkan::RENDER_PASS_OP_STORE_DEPTH_STENCIL_BIT;}
    cmd.begin_render_pass(pass);
    cmd.set_opaque_state();cmd.set_cull_mode(VK_CULL_MODE_NONE);cmd.set_primitive_topology(VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST);
    if(marks) {
        cmd.set_depth_test(false,false);cmd.set_stencil_test(true);cmd.set_stencil_ops(VK_COMPARE_OP_ALWAYS,VK_STENCIL_OP_REPLACE,VK_STENCIL_OP_KEEP,VK_STENCIL_OP_KEEP);
        cmd.set_stencil_reference(0xFF,0xFF,1);cmd.set_program(marks_);cmd.set_texture(1,1,blank_->get_view(),Vulkan::StockSampler::NearestClamp);
    } else {
        Vulkan::BufferCreateInfo b{};b.domain=Vulkan::BufferDomain::Device;b.size=4096;b.usage=VK_BUFFER_USAGE_STORAGE_BUFFER_BIT;
        const auto nothing=makeBuffer(device_,b);
        cmd.set_program(scene_);for(unsigned k=0;k<5;++k)cmd.set_storage_buffer(0,k,*nothing);
        cmd.set_texture(1,1,blank_->get_view(),Vulkan::StockSampler::NearestClamp);
        cmd.set_texture(1,2,blank_->get_view(),Vulkan::StockSampler::NearestClamp);cmd.set_texture(1,3,grain_->get_view(),Vulkan::StockSampler::LinearWrap);
        const Push push{};cmd.push_constants(&push,0,sizeof push);setWay(cmd,w);
    }
    cmd.set_texture(1,0,blank_->get_view(),Vulkan::StockSampler::NearestClamp);
    cmd.set_scissor({{0,0},{1,1}});cmd.draw(0); // Nothing is drawn; its pipeline is made.
    cmd.end_render_pass();
    return true;
}

Renderer::Renderer(Vulkan::Device& device):device_(device) {
    if(!device.get_device_features().enabled_features.dualSrcBlend || std::getenv("BT2_SCENE_NO_DUAL"))throw std::runtime_error("this graphics card cannot blend with two colours (dualSrcBlend)"); // setWay.
    if(const char* look=std::getenv("BT2_SMOKE"))smoke=unsigned(std::atoi(look));
    // Pictures: an eighth of the card's memory, at most 1 GB.
    const auto& memory=device.get_memory_properties();VkDeviceSize card=0;
    for(unsigned k=0;k<memory.memoryHeapCount;++k)if(memory.memoryHeaps[k].flags&VK_MEMORY_HEAP_DEVICE_LOCAL_BIT)card=std::max(card,memory.memoryHeaps[k].size);
    if(card<(VkDeviceSize(6)<<30))most_sizes_=1;
    most_picture_bytes_=std::size_t(std::clamp<VkDeviceSize>(card/8,VkDeviceSize(128)<<20,VkDeviceSize(1)<<30));
    if(const char* most=std::getenv("BT2_SCENE_KEEP")) { // <blocks of models>,<MB of pictures>,<palettes>: small ones for checks of take().
        unsigned blocks=16,megabytes=1024,palettes=4096;std::sscanf(most,"%u,%u,%u",&blocks,&megabytes,&palettes);
        most_blocks_=blocks;most_picture_bytes_=std::size_t(megabytes)<<20;most_palettes_=palettes;
    }
    scene_=program(device,scene_vert_spv,scene_frag_spv,true);
    marks_=program(device,cover_vert_spv,marks_frag_spv,false);
    smooth_=program(device,cover_vert_spv,smooth_frag_spv,false);
    for(unsigned k=0;k<samplers_.size();++k) {
        Vulkan::SamplerCreateInfo info{};
        info.mag_filter=info.min_filter=k&1?VK_FILTER_LINEAR:VK_FILTER_NEAREST;
        info.mipmap_mode=k&1?VK_SAMPLER_MIPMAP_MODE_LINEAR:VK_SAMPLER_MIPMAP_MODE_NEAREST;
        info.address_mode_u=k&2?VK_SAMPLER_ADDRESS_MODE_REPEAT:VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        info.address_mode_v=k&4?VK_SAMPLER_ADDRESS_MODE_REPEAT:VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        info.address_mode_w=VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        info.max_lod=k&8?VK_LOD_CLAMP_NONE:0.0f; // 8: a picture made smaller is read from its smaller copies.
        info.anisotropy_enable=k&8 && k&1;info.max_anisotropy=8;
        samplers_[k]=device.create_sampler(info);
    }
    {
        Vulkan::ResourceLayout v,f;
        v.push_constant_size=f.push_constant_size=sizeof(LookPush);f.output_mask=1;f.spec_constant_mask=1;
        f.sets[0].storage_buffer_mask=1;f.sets[0].meta[0].array_size=1;
        for(unsigned b=0;b<7;++b) {f.sets[1].sampled_image_mask|=1u<<b;f.sets[1].fp_mask|=1u<<b;f.sets[1].meta[b].array_size=1;}
        look_=device.request_program(device.request_shader(cover_vert_spv,sizeof cover_vert_spv,&v),device.request_shader(scene_look_frag_spv,sizeof scene_look_frag_spv,&f));
    }
    const std::uint32_t none=0;const Vulkan::ImageInitialData data{&none,0,0};
    blank_=makeImage(device,Vulkan::ImageCreateInfo::immutable_2d_image(1,1,VK_FORMAT_R8G8B8A8_UNORM),&data);
    // The smoke's chance numbers: worked out in the shader, they were a third of what thick smoke took the card.
    std::vector<std::uint8_t> chance(256*256);const auto part=[](float v) {return v-std::floor(v);};
    for(unsigned y=0;y<256;++y)for(unsigned x=0;x<256;++x) {
        float h=part(float(x)*0.1031f+float(y)*0.1737f);h*=h+33.33f;h*=h+h;
        chance[y*256+x]=std::uint8_t(part(h)*255+0.5f);
    }
    const Vulkan::ImageInitialData grain{chance.data(),0,0};
    grain_=makeImage(device,Vulkan::ImageCreateInfo::immutable_2d_image(256,256,VK_FORMAT_R8_UNORM),&grain);
}

namespace {
// The smaller copies of a picture with parts cut out (leaves), each a mean weighted by alpha: what stands unseen in the
// gaps, often a bright colour, would else shine through at a distance. Empty for other pictures, whose copies the card makes.
std::vector<std::vector<std::uint32_t>> cutOutCopies(const Picture& p) {
    std::size_t gaps=0,full=0;
    for(const auto c:p.colours) {const auto a=c>>24;gaps+=a<8;full+=a>=120;}
    if(gaps*50<p.colours.size() || full*50<p.colours.size())return {};
    std::vector<std::vector<std::uint32_t>> all;all.reserve(16);
    const auto* from=&p.colours;unsigned w=p.width,h=p.height;
    while(w>1 || h>1) {
        const unsigned nw=std::max(w/2,1u),nh=std::max(h/2,1u);
        std::vector<std::uint32_t> to(std::size_t(nw)*nh);
        for(unsigned y=0;y<nh;++y)for(unsigned x=0;x<nw;++x) {
            unsigned sum[3]{},weights=0,alpha=0;
            for(unsigned k=0;k<4;++k) {
                const auto c=(*from)[std::size_t(std::min(y*2+k/2,h-1))*w+std::min(x*2+k%2,w-1)];
                const unsigned a=c>>24,weight=a>=127?4096:a*a/16+1; // The game draws only where it is full.
                for(unsigned i=0;i<3;++i)sum[i]+=((c>>(8*i))&255)*weight;
                weights+=weight;alpha+=a;
            }
            std::uint32_t c=((alpha+2)/4)<<24;
            for(unsigned i=0;i<3;++i)c|=((sum[i]+weights/2)/weights)<<(8*i);
            to[std::size_t(y)*nw+x]=c;
        }
        all.push_back(std::move(to));from=&all.back();w=nw;h=nh;
    }
    return all;
}
}

namespace {
template<class C> bool holed(const C& colours) {return std::any_of(colours.begin(),colours.end(),[](std::uint32_t c) {return (c>>24)<0x60;});}
template<class C> bool thin(const C& colours) {return std::none_of(colours.begin(),colours.end(),[](std::uint32_t c) {return (c>>24)>0x80;});}
}

namespace {
// A fighter's strip of shades as two tones: where on it (0 to 1) they meet, and the middles of its lit band, of its main dark
// one and of the one between them (else the lit one's), which has a part in the lit tone. Cloth and skin have a lit band and
// three darker ones, of which the middle one is the shadow that is seen; with the light mostly behind the camera or before
// it, a border at that band's beginning would leave a whole back in one tone: the tones meet a little inside it.
// All 0 for a strip that stays as it is: one that is no such row of bands (metal), and one that gets dark on its far half
// only: hair, and the suit of Goku as a Super Saiyan. Its narrow bands go from yellow over gold to brown, and two of them alone made the
// hair flat and the suit brown.
std::array<float,4> twoTones(const Picture& p) {
    if(p.indexed || p.width!=256 || p.colours.size()<p.width)return {};
    std::array<unsigned,5> from{};unsigned steps=1;
    for(unsigned x=1;x<p.width;++x) {
        if(((p.colours[x]^p.colours[x-1])&0xFFFFFF)==0)continue;
        if(x-from[steps-1]<4) {from[steps-1]=x;continue;} // A single texel between two steps.
        if(steps==from.size())return {};
        from[steps++]=x;
    }
    if(steps<2 || from[1]>=128)return {};
    const auto middle=[&](unsigned k) {return (float(from[k])+(k+1<steps?float(from[k+1]):256.0f))*0.5f/256.0f;};
    const unsigned dark=steps>3?2:1;
    const float meet=steps>3?float(from[2])+0.25f*float(from[3]-from[2]):float(from[1]);
    return {meet/256.0f,middle(0),middle(dark),middle(dark-1)};
}
}

namespace {
// Brings pictures to the card in one go. An image made with its contents goes there by itself, over two queues: 0.1 ms each and
// more, and a scene brings 50 at once.
class Uploads {
public:
    // Its levels, the largest first; `smaller`: the card makes those after the first. What `levels` points to is read by send().
    Vulkan::ImageHandle add(Vulkan::Device& device,unsigned width,unsigned height,VkFormat format,bool smaller,std::vector<const void*> levels) {
        auto info=Vulkan::ImageCreateInfo::immutable_2d_image(width,height,format,smaller);
        info.usage|=VK_IMAGE_USAGE_TRANSFER_SRC_BIT|VK_IMAGE_USAGE_TRANSFER_DST_BIT;info.initial_layout=VK_IMAGE_LAYOUT_UNDEFINED;
        if(!smaller)info.levels=unsigned(levels.size());
        all_.push_back({makeImage(device,info),std::move(levels),format==VK_FORMAT_R8_UNORM?1u:4u});
        return all_.back().image;
    }
    void send(Vulkan::Device& device) {
        if(all_.empty())return;
        const auto side=[](unsigned v,std::size_t level) {return std::max(v>>level,1u);};
        const auto bytes=[&](const One& o,std::size_t level) {return std::size_t(side(o.image->get_width(),level))*side(o.image->get_height(),level)*o.texel;};
        std::size_t size=0;for(const auto& o:all_)for(std::size_t l=0;l<o.levels.size();++l)size+=(bytes(o,l)+15)&~std::size_t(15);
        Vulkan::BufferCreateInfo info{};info.domain=Vulkan::BufferDomain::Host;info.size=size;info.usage=VK_BUFFER_USAGE_TRANSFER_SRC_BIT;
        const auto buffer=makeBuffer(device,info);
        auto* const to=static_cast<std::uint8_t*>(device.map_host_buffer(*buffer,Vulkan::MEMORY_ACCESS_WRITE_BIT));
        made(to!=nullptr,"a buffer");
        Recording cmd(device);std::size_t at=0;
        for(const auto& o:all_) {
            const auto& image=*o.image;const bool smaller=image.get_create_info().levels>o.levels.size();
            cmd->image_barrier(image,VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_PIPELINE_STAGE_NONE,0,VK_PIPELINE_STAGE_2_COPY_BIT,VK_ACCESS_TRANSFER_WRITE_BIT);
            for(std::size_t l=0;l<o.levels.size();++l) {
                std::memcpy(to+at,o.levels[l],bytes(o,l));
                cmd->copy_buffer_to_image(image,*buffer,at,{},{side(image.get_width(),l),side(image.get_height(),l),1},0,0,{VK_IMAGE_ASPECT_COLOR_BIT,unsigned(l),0,1});
                at+=(bytes(o,l)+15)&~std::size_t(15);
            }
            if(smaller) {cmd->barrier_prepare_generate_mipmap(image,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_PIPELINE_STAGE_2_COPY_BIT,VK_ACCESS_TRANSFER_WRITE_BIT,true);cmd->generate_mipmap(image);}
            cmd->image_barrier(image,smaller?VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL:VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_IMAGE_LAYOUT_READ_ONLY_OPTIMAL,
                smaller?VK_PIPELINE_STAGE_2_BLIT_BIT:VK_PIPELINE_STAGE_2_COPY_BIT,smaller?0:VK_ACCESS_TRANSFER_WRITE_BIT,drawing,VK_ACCESS_2_SHADER_READ_BIT);
        }
        device.unmap_host_buffer(*buffer,Vulkan::MEMORY_ACCESS_WRITE_BIT);
        cmd.submit();all_.clear();
    }
private:
    struct One {Vulkan::ImageHandle image;std::vector<const void*> levels;unsigned texel;};
    std::vector<One> all_;
};
}

// The step's new pictures.
void Renderer::takePictures(const Step& step) {
    struct Fresh {const Picture* from;std::vector<std::vector<std::uint32_t>> copies{};bool thin=false,holes=false;std::array<float,4> tones{};};
    std::vector<Fresh> fresh;std::unordered_set<std::uint64_t> seen;std::size_t texels=0;
    for(const auto& p:step.pictures) {
        if(smooth_effects && !p.indexed && p.width<=EffectTextures::most_side && p.height<=EffectTextures::most_side && !large_.contains(p.key) && thin(p.colours))
            small_.insert_or_assign(p.key,EffectTextures::Picture{p.key,p.width,p.height,p.colours,{}});
        if(!pictures_.contains(p.key) && seen.insert(p.key).second) {fresh.push_back({&p});texels+=p.colours.size();}
    }
    if(fresh.empty())return;
    // What is worked out from each, by a few threads where it is much: a scene's trees took 3 ms.
    std::atomic<std::size_t> next{0};
    const auto work=[&] {
        for(std::size_t k;(k=next++)<fresh.size();) {
            auto& f=fresh[k];
            if(!f.from->indexed) {f.copies=cutOutCopies(*f.from);f.thin=thin(f.from->colours);f.holes=holed(f.from->colours);f.tones=twoTones(*f.from);}
        }
    };
    {
        std::vector<std::future<void>> others;
        if(texels>=65536)for(std::size_t k=1;k<std::min<std::size_t>(fresh.size(),4);++k)others.push_back(std::async(std::launch::async,work));
        work();
        for(auto& o:others)o.get();
    }
    Uploads uploads;std::vector<Vulkan::ImageHandle> images;
    for(const auto& f:fresh) {
        const auto& p=*f.from;
        std::vector<const void*> levels{p.indexed?static_cast<const void*>(p.indices.data()):p.colours.data()};
        for(const auto& c:f.copies)levels.push_back(c.data());
        images.push_back(uploads.add(device_,p.width,p.height,p.indexed?VK_FORMAT_R8_UNORM:VK_FORMAT_R8G8B8A8_UNORM,!p.indexed && f.copies.empty(),std::move(levels)));
    }
    uploads.send(device_);
    for(std::size_t k=0;k<fresh.size();++k) {
        const auto& p=*fresh[k].from;
        pictures_[p.key]={std::move(images[k]),p.indexed,fresh[k].thin,fresh[k].tones,fresh[k].holes};
        picture_bytes_+=std::size_t(p.width)*p.height*(p.indexed?1:6);
    }
}

unsigned Renderer::take(const Step& step) {
    if(step.fresh&Step::Models) {blocks_.clear();meshes_.clear();}
    if(step.fresh&Step::Pictures) {pictures_.clear();picture_bytes_=0;}
    if(step.fresh&Step::Palettes) {palette_words_.clear();palettes_.clear();thin_palettes_.clear();palettes_sent_=0;lit_.clear();}
    asked_&=~step.fresh;
    if(!step.meshes.empty()) {
        Recording cmd(device_);
        for(const auto& mesh:step.meshes) {
            if(mesh.indices.empty() || meshes_.contains(mesh.key))continue;
            if(blocks_.empty() || blocks_.back().quads+mesh.quads.size()>block_quads || blocks_.back().index+mesh.indices.size()>block_indices) {
                Block block;Vulkan::BufferCreateInfo info{};info.domain=Vulkan::BufferDomain::Device;
                info.size=block_quads*16;info.usage=VK_BUFFER_USAGE_STORAGE_BUFFER_BIT|VK_BUFFER_USAGE_TRANSFER_DST_BIT;
                block.vertices=makeBuffer(device_,info);
                info.size=block_indices*4;info.usage=VK_BUFFER_USAGE_INDEX_BUFFER_BIT|VK_BUFFER_USAGE_TRANSFER_DST_BIT;
                block.indices=makeBuffer(device_,info);
                blocks_.push_back(std::move(block));
            }
            auto& b=blocks_.back();
            std::memcpy(cmd->update_buffer(*b.vertices,b.quads*16,mesh.quads.size()*16),mesh.quads.data(),mesh.quads.size()*16);
            std::memcpy(cmd->update_buffer(*b.indices,b.index*4,mesh.indices.size()*4),mesh.indices.data(),mesh.indices.size()*4);
            meshes_[mesh.key]={std::uint32_t(blocks_.size()-1),std::uint32_t(b.quads),std::uint32_t(b.index),std::uint32_t(mesh.indices.size()),{},{}};
            if(mesh.program==Program::Still || mesh.program==Program::StillMtx || mesh.program==Program::Moving) { // Colours of its own.
                bool full=false;for(std::size_t k=1;k<mesh.quads.size();k+=vertexQuads(mesh.program))full=full || !(mesh.quads[k][3]<=128);
                meshes_[mesh.key].thin=!full;
            }
            if(clips(mesh.program)) {auto& kept=meshes_[mesh.key];kept.quads=mesh.quads;kept.indices=mesh.indices;kept.around=around(mesh.program,mesh.quads);}
            b.quads+=mesh.quads.size();b.index+=mesh.indices.size();
        }
        cmd->barrier(VK_PIPELINE_STAGE_2_TRANSFER_BIT,VK_ACCESS_2_TRANSFER_WRITE_BIT,drawing,VK_ACCESS_2_MEMORY_READ_BIT);
        cmd.submit();
    }
    takePictures(step);
    for(const auto& p:step.palettes)if(palettes_.emplace(p.key,std::uint32_t(palette_words_.size())).second) {
        palette_words_.insert(palette_words_.end(),p.colours.begin(),p.colours.end());
        if(thin(p.colours))thin_palettes_.insert(p.key);
    }
    for(const auto& l:step.lit)lit_[{l.picture,l.palette}]={l.colours,false,{},{}};
    findHd(step);
    const unsigned full=(enlargeEffects(step)?Step::Pictures:0u)|(blocks_.size()>=most_blocks_?Step::Models:0u)|(picture_bytes_>=most_picture_bytes_?Step::Pictures:0u)|(palettes_.size()>=most_palettes_ || lit_.size()>=most_palettes_?Step::Palettes:0u);
    const unsigned ask=full&~asked_;
    asked_|=ask;
    return ask;
}

// Light in the scene: mixed, added or taken away by its picture's alpha, hidden by what is nearer, hiding nothing itself. The display's
// pictures are not tested against the depth, the stage's parts are models.
bool Renderer::isEffect(const Step& step,const Draw& d) const {
    const auto& s=step.states[d.state];
    if(d.kind!=Draw::Triangles || d.upright || s.texture<0 || !s.blended() || ((s.alpha&0xFF)!=0x44 && (s.alpha&0xFF)!=0x48 && (s.alpha&0xFF)!=0x42))return false;
    const auto& t=step.textures[std::size_t(s.texture)];
    return t.buffer==-1 && !t.palette && t.width<=EffectTextures::most_side && t.height<=EffectTextures::most_side
        && ((s.tex0>>34)&1) && ((s.test>>16)&1) && ((s.test>>17)&3)>=2 && ((s.zbuf>>32)&1);
}

// The larger pictures of the step's effects are asked for, and those that are done brought to the card, few at a time. Until
// then the game's own is drawn. True when the reader is to send its pictures again.
bool Renderer::enlargeEffects(const Step& step) {
    if(!smooth_effects) {effects_ready_=false;return false;}
    constexpr std::size_t most_bytes=std::size_t(256)<<20,most_small=2048,most_a_step=512*512;
    constexpr unsigned most_palettes=8; // Of one picture: the game animates one with more, which would be changed again before each is made.
    bool again=!effects_ready_;effects_ready_=true;
    if(large_bytes_>=most_bytes || small_.size()>=most_small) {large_.clear();large_bytes_=0;small_.clear();palettes_of_.clear();again=true;}
    if(!effects_)effects_=std::make_unique<EffectTextures>();
    for(const auto& d:step.draws) {
        if(!isEffect(step,d))continue;
        const auto k=std::size_t(step.states[d.state].texture);const auto& hd=hd_[k];
        if(hd.image || hd.loading)continue; // The pack's files come first.
        const auto own=small_.find(step.textures[k].key);
        if(own==small_.end())continue;
        const auto name=step.textures[k].name;
        if(!EffectTextures::fades(own->second.colours))filled_.insert(name);
        if(filled_.contains(name) || ++palettes_of_[name]>most_palettes) {small_.erase(own);continue;}
        large_[own->first];effects_->ask(std::move(own->second));small_.erase(own);
    }
    Uploads uploads;std::vector<std::pair<EffectTextures::Picture,Vulkan::ImageHandle>> done;
    for(std::size_t brought=0;brought<most_a_step;) {
        auto made=effects_->take();
        if(!made)break;
        brought+=made->colours.size();done.emplace_back(std::move(*made),Vulkan::ImageHandle{});
    }
    for(auto& [p,image]:done)image=uploads.add(device_,p.width,p.height,VK_FORMAT_R8G8B8A8_UNORM,true,{p.colours.data()});
    uploads.send(device_);
    for(auto& [p,image]:done) {large_[p.key]=std::move(image);large_bytes_+=p.colours.size()*6;}
    return again;
}

// As GpuGsBackend::replaceTextures finds them for the original.
void Renderer::findHd(const Step& step) {
    hd_.assign(step.textures.size(),{});
    if(!pack)return;
    for(std::size_t k=0;k<step.textures.size();++k) {
        const auto& t=step.textures[k];auto& hd=hd_[k];
        if(t.buffer!=-1 || t.name_unsure)continue;
        bool loading=false;
        const auto look=[&](std::uint64_t palette) {
            const auto found=pack->find({t.name,palette,t.name_format,t.name_palettes});loading=loading || found.loading;
            if(found.image)hd.image=found.image->handle;
            return found.image!=nullptr;
        };
        const bool there=(t.name_palettes && look(t.name_used)) || look(t.name_palette);hd.loading=loading;
        if(there || loading || !t.palette)continue;
        const auto at=lit_.find({t.key,t.palette});
        if(at==lit_.end())continue;
        auto& choice=at->second;
        if(!choice.chosen) {
            const auto c=pack->closest(t.name,t.name_format,choice.colours);
            if(c.loading)continue;
            choice.chosen=true;choice.key=c.key;choice.fit=c.fit;
        }
        if(choice.key && look(choice.key->palette)) {hd.recoloured=true;hd.fit=choice.fit;}
    }
}

void Renderer::look(Vulkan::CommandBuffer& cmd,const Step& step,const Draw& draw,const std::vector<Vertex>& corners,bool veiled) {
    LookData data;LookPush push;push.veiled=veiled;
    const auto& to=targets_[std::size_t(draw.buffer)];
    if(!to.screen || !lookOf({corners.data()+draw.first,draw.count},data,push))return;
    push.scale[0]=to.sx;push.scale[1]=to.sy;
    const auto target_of=[&](Vulkan::ImageHandle& image,unsigned w,unsigned h,VkFormat format=VK_FORMAT_R16G16B16A16_SFLOAT) {
        if(image)return;
        auto info=Vulkan::ImageCreateInfo::render_target(w,h,format);
        info.usage|=VK_IMAGE_USAGE_SAMPLED_BIT;info.initial_layout=VK_IMAGE_LAYOUT_GENERAL;info.layout=Vulkan::ImageLayout::General;
        image=makeImage(device_,info);
    };
    target_of(light_colours_,LookData::most_lights,1);target_of(closed_,game_width,game_height);target_of(most_,game_width,game_height);target_of(away_,game_width,game_height,VK_FORMAT_R32G32_SFLOAT);
    const auto& numbers=upload(cmd,look_buffer_,&data,sizeof data);
    const Vulkan::ImageView* parts=&blank_->get_view(); // The depth buffer's top byte (gfx/outline.c), a buffer of its own here; the radar is drawn at the same place, narrower.
    const auto depth_base=unsigned(step.states[draw.state].zbuf&0x1FF);
    for(std::size_t b=0;b<step.buffers.size();++b)if(step.buffers[b].base==depth_base && step.buffers[b].width==step.buffers[std::size_t(draw.buffer)].width && !step.buffers[b].reduced && step.buffers[b].format==0 && targets_[b].image) {parts=&targets_[b].image->get_view();break;}
    cmd.copy_image(*before_,*to.image,{0,0,0},{0,0,0},{width_,height_,1},{VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},{VK_IMAGE_ASPECT_COLOR_BIT,0,0,1});settle(cmd);
    const auto pass=[&](unsigned number,const Vulkan::Image& image,bool keep) {
        Vulkan::RenderPassInfo info;info.color_attachments[0]=&image.get_view();info.num_color_attachments=1;info.store_attachments=1;
        if(keep)info.load_attachments=1;else info.clear_attachments=1;
        cmd.begin_render_pass(info);cmd.set_opaque_state();cmd.set_cull_mode(VK_CULL_MODE_NONE);cmd.set_depth_test(false,false);cmd.set_primitive_topology(VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST);
        cmd.set_color_write_mask(number==2?7:15); // The picture's alpha keeps its marks.
        cmd.set_program(look_);cmd.set_specialization_constant_mask(1);cmd.set_specialization_constant(0,number);
        cmd.set_storage_buffer(0,0,numbers);cmd.push_constants(&push,0,sizeof push);
        const auto nearest=Vulkan::StockSampler::NearestClamp;
        cmd.set_texture(1,0,before_->get_view(),nearest);cmd.set_texture(1,1,depth_->get_view(),nearest);cmd.set_texture(1,2,*parts,nearest);
        cmd.set_texture(1,3,number?light_colours_->get_view():blank_->get_view(),nearest);cmd.set_texture(1,4,number==1?away_->get_view():number==2 || number==3?closed_->get_view():blank_->get_view(),nearest);cmd.set_texture(1,5,number==2?most_->get_view():blank_->get_view(),nearest);
        cmd.set_texture(1,6,number==2 && veiled?veil_->get_view():blank_->get_view(),nearest);
        cmd.draw(3);cmd.end_render_pass();cmd.set_specialization_constant_mask(0);settle(cmd);if(passed)note(cmd,"look "+std::to_string(number));
    };
    pass(0,*light_colours_,false);
    if(push.parts&2) {pass(4,*away_,false);pass(1,*closed_,false);pass(3,*most_,false);}
    pass(2,*to.image,true);
}

Vulkan::ImageHandle Renderer::screenImage(unsigned width,unsigned height,VkFormat format,VkImageUsageFlags usage) {
    auto info=Vulkan::ImageCreateInfo::render_target(width,height,format);
    info.usage|=VK_IMAGE_USAGE_SAMPLED_BIT|usage;info.initial_layout=VK_IMAGE_LAYOUT_GENERAL;info.layout=Vulkan::ImageLayout::General;
    return makeImage(device_,info);
}
namespace {
constexpr VkImageUsageFlags to_copy=VK_IMAGE_USAGE_TRANSFER_DST_BIT,both_ways=VK_IMAGE_USAGE_TRANSFER_SRC_BIT|VK_IMAGE_USAGE_TRANSFER_DST_BIT;
constexpr VkFormat depth_format=VK_FORMAT_D32_SFLOAT_S8_UINT,colour_format=VK_FORMAT_R8G8B8A8_UNORM;
unsigned pixels(unsigned texels,float scale) {return std::max(unsigned(std::lround(float(texels)*scale)),1u);}
bool isOf(const Vulkan::Image& image,unsigned width,unsigned height) {return image.get_width()==width && image.get_height()==height;}
}
// For a buffer, or to keep what one holds: one that is there, else a new one.
Vulkan::ImageHandle Renderer::bufferImage(unsigned width,unsigned height) {
    const auto there=std::find_if(spare_.begin(),spare_.end(),[&](const auto& i) {return isOf(*i,width,height);});
    if(there==spare_.end())return screenImage(width,height,colour_format,both_ways);
    auto image=std::move(*there);spare_.erase(there);return image;
}

void Renderer::resize(unsigned width,unsigned height) {
    width=std::max(width,1u);height=std::max(height,1u);
    if(width==width_ && height==height_)return;
    Size left{width_,height_,std::move(depth_),std::move(before_),std::move(behind_),std::move(veil_),{}},next;
    for(const auto& t:targets_)if(t.image)left.spare.push_back(t.image); // former_ reads them until this size returns.
    for(auto& k:kept_)if(k)left.spare.push_back(std::move(k));
    if(const auto there=std::find_if(sizes_.begin(),sizes_.end(),[&](const Size& s) {return s.width==width && s.height==height;});there!=sizes_.end()) {next=std::move(*there);sizes_.erase(there);}
    if(left.width)sizes_.push_back(std::move(left));
    if(sizes_.size()>most_sizes_)sizes_.erase(sizes_.begin());
    width_=width;height_=height;former_=std::move(targets_);targets_.clear();kept_.clear();picture_=nullptr;
    spare_=std::move(next.spare);behind_=std::move(next.behind);veil_=std::move(next.veil);
    depth_=next.depth?std::move(next.depth):screenImage(width,height,depth_format,both_ways);
    before_=next.before?std::move(next.before):screenImage(width,height,colour_format,to_copy);
}

bool Renderer::prepareSize(unsigned width,unsigned height) {
    width=std::max(width,1u);height=std::max(height,1u);
    if((width==width_ && height==height_) || !width_ || !most_sizes_)return true;
    auto there=std::find_if(sizes_.begin(),sizes_.end(),[&](const Size& s) {return s.width==width && s.height==height;});
    if(there==sizes_.end()) {
        if(sizes_.size()>=most_sizes_)sizes_.erase(sizes_.begin());
        sizes_.push_back({width,height,{},{},{},{},{}});
    } else std::rotate(there,there+1,sizes_.end());
    auto& size=sizes_.back();
    try {
        const auto lacks=[&](Vulkan::ImageHandle& image,VkFormat format,VkImageUsageFlags usage) {if(image)return false;image=screenImage(width,height,format,usage);return true;};
        if(lacks(size.depth,depth_format,both_ways) || lacks(size.before,colour_format,to_copy))return false;
        if((behind_ && lacks(size.behind,depth_format,to_copy)) || (veil_ && lacks(size.veil,colour_format,0)))return false;
        std::vector<bool> taken(size.spare.size());
        const auto lacksBuffer=[&](const Target& t) {
            const unsigned w=pixels(t.texels_x,t.finer_x?float(width)/game_width*float(t.finer_x):1.0f),h=pixels(t.texels_y,t.finer_y?float(height)/game_height*float(t.finer_y):1.0f);
            for(std::size_t k=0;k<taken.size();++k)if(!taken[k] && isOf(*size.spare[k],w,h)) {taken[k]=true;return false;}
            size.spare.push_back(screenImage(w,h,colour_format,both_ways));return true;
        };
        for(std::size_t k=0;k<targets_.size();++k)if(targets_[k].image && (lacksBuffer(targets_[k]) || (k<kept_.size() && kept_[k] && lacksBuffer(targets_[k]))))return false;
    } catch(const std::runtime_error&) {sizes_.clear();most_sizes_=0;} // No room to keep any: resize() makes them, as it must.
    return true;
}

Renderer::Target& Renderer::target(Vulkan::CommandBuffer& cmd,const Buffer& buffer,std::size_t index) {
    if(targets_.size()<=index)targets_.resize(index+1);
    auto& t=targets_[index];
    if(t.number!=buffer.number) {if(picture_==t.image.get())picture_=nullptr;t={};t.number=buffer.number;}
    if(!t.number)return t;
    const unsigned texels_x=buffer.width*64,texels_y=std::max(buffer.rows,1u);
    if(t.image && t.texels_x==texels_x && t.texels_y>=texels_y)return t;
    // The first draw into it, or it grew: what was in it is gone, as nothing reads it before it is drawn again.
    if(picture_==t.image.get())picture_=nullptr;
    t.texels_x=texels_x;t.texels_y=texels_y;
    t.finer_x=buffer.reduced?0:buffer.finer_x;t.finer_y=buffer.reduced?0:buffer.finer_y;
    t.sx=buffer.reduced?1.0f:float(width_)/game_width*float(buffer.finer_x);t.sy=buffer.reduced?1.0f:float(height_)/game_height*float(buffer.finer_y);
    t.width=pixels(texels_x,t.sx);t.height=pixels(texels_y,t.sy);
    t.screen=t.width==width_ && t.height==height_ && buffer.finer_x*buffer.finer_y==1;
    t.image=bufferImage(t.width,t.height);
    cmd.clear_image(*t.image,{});settle(cmd);
    if(index<former_.size()) if(auto& f=former_[index];f.image) { // The size changed in a fight: what goes from step to step (the bloom's trail) stays.
        if(f.number==t.number && f.texels_x==t.texels_x && f.texels_y==t.texels_y) {
            cmd.blit_image(*t.image,*f.image,{0,0,0},{int(t.width),int(t.height),1},{0,0,0},{int(f.width),int(f.height),1},0,0,0,0,1,VK_FILTER_NEAREST);settle(cmd);
        }
        f.image.reset();
    }
    return t;
}

const Vulkan::Buffer& Renderer::upload(Vulkan::CommandBuffer& cmd,Vulkan::BufferHandle& buffer,const void* data,std::size_t bytes) {
    if(!buffer || buffer->get_create_info().size<bytes || !bytes) {
        Vulkan::BufferCreateInfo info{};info.domain=Vulkan::BufferDomain::Device;
        info.size=std::max<std::size_t>(bytes*2,65536);info.usage=VK_BUFFER_USAGE_STORAGE_BUFFER_BIT|VK_BUFFER_USAGE_TRANSFER_DST_BIT;
        if(!buffer || bytes)buffer=makeBuffer(device_,info);
    }
    if(bytes)std::memcpy(cmd.update_buffer(*buffer,0,bytes),data,bytes);
    return *buffer;
}

void Renderer::draw(Vulkan::CommandBuffer& cmd,const Step& step,float t,bool last) {
    counts={};
    cmd.barrier(VK_PIPELINE_STAGE_2_TRANSFER_BIT|drawing,VK_ACCESS_2_MEMORY_WRITE_BIT|VK_ACCESS_2_MEMORY_READ_BIT,VK_PIPELINE_STAGE_2_TRANSFER_BIT|drawing,VK_ACCESS_2_MEMORY_WRITE_BIT|VK_ACCESS_2_MEMORY_READ_BIT);
    for(std::size_t k=0;k<step.buffers.size();++k) {target(cmd,step.buffers[k],k);if(!step.buffers[k].number && k<kept_.size())kept_[k].reset();}
    if(t>=1 || (last && step.constants_before.empty())) {drawAll(cmd,step,step.constants,step.vertices);return;}
    const bool moving=!step.constants_before.empty();
    // Buffers read before they are drawn into, and then drawn into.
    std::vector<std::uint8_t> seen(step.buffers.size());
    std::vector<std::size_t> keep;
    for(const auto& d:step.draws) {
        const auto& s=step.states[d.state];
        if(s.texture>=0)if(const auto b=step.textures[std::size_t(s.texture)].buffer;b>=0 && !seen[std::size_t(b)])seen[std::size_t(b)]=1;
        auto& to=seen[std::size_t(d.buffer)];
        if(to==1 && !last)keep.push_back(std::size_t(d.buffer));
        to=2;
    }
    const auto copy=[&](const Vulkan::Image& to,const Vulkan::Image& from) {
        cmd.copy_image(to,from,{0,0,0},{0,0,0},{to.get_width(),to.get_height(),1},{VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},{VK_IMAGE_ASPECT_COLOR_BIT,0,0,1});
    };
    kept_.resize(std::max(kept_.size(),step.buffers.size()));
    for(const auto k:keep) {
        const auto& from=*targets_[k].image;auto& to=kept_[k];
        if(!to || to->get_width()!=from.get_width() || to->get_height()!=from.get_height())to=bufferImage(from.get_width(),from.get_height());
        copy(*to,from);
    }
    settle(cmd);note(cmd,"kept");
    if(moving)between(step,t,constants_,corners_);
    drawAll(cmd,step,moving?constants_:step.constants,moving?corners_:step.vertices);
    for(const auto k:keep)copy(*targets_[k].image,*kept_[k]);
    settle(cmd);note(cmd,"put back "+std::to_string(keep.size()));
}

// The game draws a letter's shadow or outline as copies of it in another colour a pixel or two away. With the pack's finer art
// those stay as far while the strokes get thin, and read as steps and ticks: they are moved toward the letter, as the
// original renderer does (GSInterface::tighten_replacement_shadow, which has the measures).
void Renderer::tightenOutlines(const Step& step) {
    struct Piece {std::uint32_t first;const void* image;float scale;};
    std::vector<Piece> pieces;
    for(const auto& d:step.draws) {
        const auto texture=step.states[d.state].texture;
        if(d.kind!=Draw::Triangles || !d.upright || texture<0 || !hd_[std::size_t(texture)].image) {pieces.clear();continue;}
        const auto& image=hd_[std::size_t(texture)].image;const float scale=float(image->get_width())/float(step.textures[std::size_t(texture)].width);
        for(std::uint32_t v=d.first;v+6<=d.first+d.count;v+=6) {
            const Vertex* letter=&all_[v];
            const auto is_copy=[&](std::size_t n) {
                if(pieces[n].image!=image.get())return false;
                const Vertex* c=&all_[pieces[n].first];const float x=c->x-letter->x,y=c->y-letter->y;
                if(c->rgba==letter->rgba || c->rgba!=all_[pieces.back().first].rgba || std::abs(x)>2 || std::abs(y)>2)return false;
                for(int k=0;k<6;++k)if(c[k].s!=letter[k].s || c[k].t!=letter[k].t || c[k].q!=letter[k].q || std::abs(c[k].x-letter[k].x-x)>0.01f || std::abs(c[k].y-letter[k].y-y)>0.01f)return false;
                return true;
            };
            std::size_t copies=0;
            if(scale>=2)while(copies<pieces.size() && copies<16 && is_copy(pieces.size()-1-copies))++copies;
            const auto corner=[&](std::size_t n) {const auto& c=all_[pieces[pieces.size()-1-n].first];return c.x!=letter->x && c.y!=letter->y;};
            bool corners=false;for(std::size_t n=0;n<copies;++n)corners=corners || corner(n);
            for(std::size_t n=0;n<copies;++n) {
                Vertex* c=&all_[pieces[pieces.size()-1-n].first];const float x=c->x-letter->x,y=c->y-letter->y;
                const bool between=corners && !corner(n);
                const float to_x=copies<=2?x/scale:between?x/3:x*2/3,to_y=copies<=2?y/scale:between?y/3:y/2;
                for(int k=0;k<6;++k) {c[k].x=letter[k].x+to_x;c[k].y=letter[k].y+to_y;c[k].fog=-1;} // -1: not on whole pixels (scene.vert).
            }
            if(copies)pieces.clear();
            pieces.push_back({v,image.get(),scale});
        }
    }
}

// A picture squeezed to an eighth of its height or less (the memory card window while it unrolls) as the game reads it: one of
// its rows for each of the game's lines. The mean of the rows a line covers lost the window's white border.
bool Renderer::squeezed(const Step& step,const Draw& d) {
    const auto& s=step.states[d.state];
    if(d.kind!=Draw::Triangles || !d.upright || d.count%6 || s.texture<0 || step.textures[std::size_t(s.texture)].buffer!=-1 || !((s.prim>>8)&1))return false;
    const auto flattened=[&](const Vertex* c) { // Two triangles, as the reader makes of a rectangle, in one colour.
        const Vertex &a=c[0],&b=c[5];
        if(c[1].x!=b.x || c[1].y!=a.y || c[2].x!=a.x || c[2].y!=b.y || c[1].s!=b.s || c[1].t!=a.t || c[2].s!=a.s || c[2].t!=b.t || a.fog<0)return false;
        for(int k=1;k<6;++k)if(c[k].rgba!=a.rgba || c[k].z!=a.z)return false;
        for(int k=3;k<5;++k)if((c[k].x!=c[1].x || c[k].y!=c[1].y) && (c[k].x!=c[2].x || c[k].y!=c[2].y))return false;
        return a.y!=b.y && std::abs(b.t-a.t)>=8*std::abs(b.y-a.y);
    };
    bool any=false;
    for(std::uint32_t v=d.first;v+6<=d.first+d.count;v+=6)any=any || flattened(&all_[v]);
    if(!any)return false;
    const bool art=bool(hd_[std::size_t(s.texture)].image);
    for(std::uint32_t v=d.first;v<d.first+d.count;v+=6) {
        const std::array<Vertex,6> c{all_[v],all_[v+1],all_[v+2],all_[v+3],all_[v+4],all_[v+5]};
        if(!flattened(c.data())) {all_.insert(all_.end(),c.begin(),c.end());continue;}
        const float per=(c[5].t-c[0].t)/(c[5].y-c[0].y);
        const float low=std::min(c[0].y,c[5].y),high=std::max(c[0].y,c[5].y);
        for(float y=std::ceil(low-0.001f);y<std::ceil(high-0.001f);++y) {
            float row=c[0].t+(y-c[0].y)*per;
            if(art)row=std::floor(row); // The shader reads the pack's art inside whole texels.
            for(auto corner:c) {corner.y=corner.y==low?y:y+1;corner.t=row;all_.push_back(corner);}
        }
    }
    return true;
}

// Whether every pixel of a model fails its alpha test and is then drawn without its depth: a building that fades before the
// camera. With its depth it hid the fighters behind it, which the game draws after it.
bool Renderer::fades(const Step& step,const Draw& d,const std::vector<Quad>& constants) const {
    const auto& s=step.states[d.state];
    const unsigned compare=unsigned((s.test>>1)&7),reference=unsigned((s.test>>4)&0xFF),fail=unsigned((s.test>>12)&3);
    if((fail!=1 && fail!=3) || compare<4 || compare>6)return false; // Colour only; equal, at least, above.
    unsigned at; // The model's own alpha, where it is one for all of it.
    switch(d.program) {
    case Program::Stage:at=12;break;
    case Program::PlainA:case Program::PlainB:at=10;break;
    case Program::Fighter:case Program::Over:at=22+d.list;break;
    default:return false;
    }
    float most=std::trunc(constants[d.constants+at][3]);
    if(s.texture>=0 && ((s.tex0>>34)&1)) {
        if((s.tex0>>35)&3)return false;
        const auto& use=step.textures[std::size_t(s.texture)];const auto p=use.buffer==-1?pictures_.find(use.key):pictures_.end();
        const bool thin=p!=pictures_.end() && (p->second.indexed?thin_palettes_.contains(use.palette):p->second.thin);
        most*=thin?1.0f:255.0f/128.0f;
    }
    return compare==6?most<=float(reference):most<float(reference);
}

void Renderer::drawAll(Vulkan::CommandBuffer& cmd,const Step& step,const std::vector<Quad>& step_constants,const std::vector<Vertex>& step_corners) {
    // The step's own corners, then by draw those of the models' triangles that are cut and those that take a squeezed picture's place.
    all_.assign(step_corners.begin(),step_corners.end());
    if(pack)tightenOutlines(step);
    std::vector<std::pair<std::uint32_t,std::uint32_t>> cuts(step.draws.size());
    for(std::size_t n=0;n<step.draws.size();++n) {
        const auto& d=step.draws[n];
        if(const auto from=all_.size();squeezed(step,d)) {cuts[n]={std::uint32_t(from),std::uint32_t(all_.size()-from)};continue;}
        if(d.kind!=Draw::Model || !clips(d.program))continue;
        const auto mesh=meshes_.find(d.mesh);if(mesh==meshes_.end())continue;
        const auto first=all_.size();cut(d.program,&step_constants[d.constants],mesh->second.quads,mesh->second.indices,all_,&mesh->second.around);
        cuts[n]={std::uint32_t(first),std::uint32_t(all_.size()-first)};
    }
    const auto& corners=all_;

    // Each draw's state for the shaders, once for each state, buffer and way to blend.
    std::vector<StateData> data;std::vector<std::uint32_t> of_draw(step.draws.size());
    std::unordered_set<std::uint32_t> puffs; // Those of smoke and dust.
    std::unordered_map<std::uint64_t,std::uint32_t> known;
    for(std::size_t n=0;n<step.draws.size();++n) {
        const auto& d=step.draws[n];const auto& s=step.states[d.state];
        bool thin_mesh=false;
        if(!s.colclamp && d.kind==Draw::Model)if(const auto m=meshes_.find(d.mesh);m!=meshes_.end())thin_mesh=m->second.thin;
        // An alpha above 1 mixes past the colour (the main menu's chosen entry): the card stops at 1. Only for single
        // rectangles, as pieces that lie on each other would each see the picture from before all of them.
        bool strong=false;
        if(d.kind==Draw::Triangles && d.upright && d.count<=6 && s.blended() && (s.alpha&0xFF)==0x44 && s.texture>=0 && ((s.tex0>>34)&1)) {
            const auto& use=step.textures[std::size_t(s.texture)];const auto p=use.buffer==-1?pictures_.find(use.key):pictures_.end();
            const std::uint32_t own=((s.tex0>>35)&3)==1?0x80:corners[d.first].rgba>>24;
            strong=p!=pictures_.end() && (own>0x80 || (own==0x80 && !(p->second.indexed?thin_palettes_.contains(use.palette):p->second.thin)));
        }
        const auto [found,fresh]=known.emplace((std::uint64_t(d.state)<<32)|(std::uint64_t(d.buffer)<<8)|(thin_mesh?128u:0u)|(strong?64u:0u)|unsigned(d.kind),std::uint32_t(data.size()));
        of_draw[n]=found->second;
        if(!fresh)continue;
        const auto& to=targets_[std::size_t(d.buffer)];
        StateData o{};
        std::uint32_t flags=d.kind==Draw::DepthToAlpha?depth_to_alpha:d.kind==Draw::Ink?ink:0;
        const float ofx=d.kind==Draw::Model?float(s.offset&0xFFFF)/16:0,ofy=d.kind==Draw::Model?float((s.offset>>32)&0xFFFF)/16:0;
        // The chip draws its pixel k for the point k, and it is seen from k to k + 1: what is at k belongs in the middle. So all
        // that is drawn goes half a pixel further, except upright rectangles, whose edges are the pixels' (scene.vert).
        o.target[0]=0.5f-ofx;o.target[1]=0.5f-ofy;o.target[2]=2.0f*to.sx/float(to.width);o.target[3]=2.0f*to.sy/float(to.height);
        o.scale[0]=to.sx;o.scale[1]=to.sy;
        const bool ate=s.test&1;
        o.mode[1]=ate?std::uint32_t(((s.test>>1)&7)|(((s.test>>4)&0xFF)<<8)|(((s.test>>12)&3)<<16)):1u;
        o.mode[2]=std::uint32_t((s.alpha&0xFF)|(((s.alpha>>32)&0xFF)<<8));o.mode[3]=s.frameMask();
        if(s.fba)flags|=fba;
        if(!s.colclamp)flags|=wrap_colour;
        if((s.frameFormat()&0xF)==2 && d.kind!=Draw::DepthToAlpha)flags|=short_target;
        if((s.test>>14)&1)flags|=date|(((s.test>>15)&1)?datm:0u);
        if(s.blended())flags|=blended;
        // With what the target holds: ways to blend the card lacks, colours that wrap, masks inside a byte, and the
        // destination alpha test where there are no marks for it.
        bool partial=false;
        for(int k=0;k<4;++k)if(const auto m=(s.frameMask()>>(8*k))&0xFF;m && m!=0xFF)partial=true;
        bool wraps=!s.colclamp && s.blended();
        // A colour mixed in by an alpha of at most 1 stays between the two, so nothing wraps: the card can do it. The
        // story's stages are drawn so, some 300 pieces, and a copy of the picture for each took 9 ms at 3840 x 2160.
        if(wraps && s.texture>=0 && (s.alpha&0xFF)==0x44 && thin_mesh && ((s.tex0>>34)&7)==1) { // The texture's times the model's.
            const auto& use=step.textures[std::size_t(s.texture)];const unsigned psm=unsigned((s.tex0>>20)&63);
            const auto p=use.buffer==-1?pictures_.find(use.key):pictures_.end();
            if(p!=pictures_.end() && psm!=0x01 && psm!=0x02 && psm!=0x0A)wraps=!(p->second.indexed?thin_palettes_.contains(use.palette):p->second.thin);
        }
        const bool colours=(s.frameMask()&0xFFFFFF)!=0xFFFFFF; // Else how they are mixed is never seen.
        if(!colours) {wraps=false;strong=false;}
        if(d.kind!=Draw::DepthToAlpha && ((colours && s.blended() && !blendOf(s).card) || wraps || partial || strong || ((flags&date) && !to.screen)))flags|=feedback;
        o.region[2]=o.region[3]=1e9f;o.region[0]=o.region[1]=-1e9f;
        if(s.texture>=0) {
            const auto& t=step.textures[std::size_t(s.texture)];
            const unsigned psm=unsigned((s.tex0>>20)&63),function=unsigned((s.tex0>>35)&3);
            flags|=textured;
            if((s.tex0>>34)&1)flags|=tcc;
            if(function==1)flags|=decal; else if(function>=2)flags|=highlight;
            if((s.prim>>8)&1)flags|=texels;
            if((s.tex1>>5)&1)flags|=linear;
            const unsigned ws=unsigned(s.clamp&3),wt=unsigned((s.clamp>>2)&3);
            const float limits[4]{float((s.clamp>>4)&0x3FF),float((s.clamp>>14)&0x3FF),float((s.clamp>>24)&0x3FF),float((s.clamp>>34)&0x3FF)};
            const bool fine=t.buffer>=0 && !step.buffers[std::size_t(t.buffer)].reduced && !step.buffers[std::size_t(d.buffer)].reduced;
            const auto inside=[&](float scale) {return !(flags&linear)?0.0f:fine?0.5f/scale:0.5f;};
            const float in_x=inside(t.buffer>=0?targets_[std::size_t(t.buffer)].sx:1),in_y=inside(t.buffer>=0?targets_[std::size_t(t.buffer)].sy:1);
            const float upto_x=flags&linear?1.0f-in_x:0.999f,upto_y=flags&linear?1.0f-in_y:0.999f;
            if(ws==0)flags|=wrap_s;else if(ws==2) {o.region[0]=limits[0]+in_x;o.region[2]=limits[1]+upto_x;}
            if(wt==0)flags|=wrap_t;else if(wt==2) {o.region[1]=limits[2]+in_y;o.region[3]=limits[3]+upto_y;}
            if(ws==3) {flags|=region_repeat_s;o.region[0]=limits[0];o.region[2]=limits[1];}
            if(wt==3) {flags|=region_repeat_t;o.region[1]=limits[2];o.region[3]=limits[3];}
            o.texture[0]=t.width;o.texture[1]=t.height;o.texture[2]=o.texture[3]=1;
            o.more[1]=std::uint32_t((s.texa&0x80FF)|(((s.texa>>32)&0xFF)<<16));
            if(psm==0x02 || psm==0x0A)flags|=short_texture; else if(psm==0x01)flags|=texture24;
            // (Tested against the depth, unlike the display's boxes, which are small textures too.)
            if(d.kind==Draw::Triangles && t.buffer==-1 && t.width<=64 && t.height<=64 && to.screen && s.blended() && (s.alpha&0xFF)==0x44 && ((s.test>>16)&1) && ((s.test>>17)&3)>=2 && ((s.zbuf>>32)&1) && !(flags&feedback)) {
                flags|=(smoke&1?smoke_soft:0u)|(smoke&2?smoke_detail:0u);puffs.insert(std::uint32_t(data.size()));
            }
            if(t.buffer>=0) {
                const auto& from=targets_[std::size_t(t.buffer)];
                flags|=of_buffer;
                if(psm==0x1B)flags|=buffer_index;
                if(step.buffers[std::size_t(t.buffer)].reduced)flags|=reduced_texture;
                else if(step.buffers[std::size_t(d.buffer)].reduced)flags|=reduce;
                o.texture[2]=from.sx;o.texture[3]=from.sy;o.scale[2]=float(from.width);o.scale[3]=float(from.height);
            } else if(t.buffer==-1) {
                if(const auto& hd=hd_[std::size_t(s.texture)];hd.image) {
                    flags|=high_definition;o.texture[2]=float(hd.image->get_width())/float(t.width);o.texture[3]=float(hd.image->get_height())/float(t.height);
                    if(hd.recoloured) {flags|=recolour;for(unsigned k=0;k<3;++k) {o.gain[k]=hd.fit.gain[k];o.offset[k]=hd.fit.offset[k];}}
                } else if(const auto p=pictures_.find(t.key);p!=pictures_.end() && p->second.indexed)flags|=indexed;
            }
            if(d.kind==Draw::Model && d.program==Program::Fighter && t.buffer==-1) {
                // Only where the strip is taken away; as light from one side on a black figure it is the game's own effect.
                if(two_tone && d.list && s.alpha==0x8000000062ull)if(const auto p=pictures_.find(t.key);p!=pictures_.end() && p->second.tones[0]>0) {
                    flags|=two_tones;std::copy(p->second.tones.begin(),p->second.tones.end(),o.region);
                }
                if(edge_light && !d.list)flags|=edge_lit;
            }
            // Leaves and the like: drawn where their texture's alpha is full. By how much of a pixel they cover, for textures with
            // smaller copies (a palette's numbers have none) and where the card does the blending.
            if(fine_edges && smooth && d.kind==Draw::Model && d.program!=Program::Fighter && t.buffer==-1 && to.screen && ate && !(flags&(feedback|indexed|highlight|region_repeat_s|region_repeat_t|short_texture|texture24|fba)) && (flags&tcc)
               && (((s.test>>1)&7)==5 || ((s.test>>1)&7)==6) && ((s.test>>4)&0xFF)>=96 && (s.blended()?(s.alpha&0xFF)==0x44:((s.test>>12)&3)%2==0))if(const auto p=pictures_.find(t.key);p!=pictures_.end() && p->second.holes)o.more[2]=1;
            if(t.palette)if(const auto p=palettes_.find(t.palette);p!=palettes_.end())o.more[0]=p->second;
        }
        o.mode[0]=flags;
        data.push_back(o);
    }
    // A model of which some pixels fail their alpha test and are then drawn without their depth: the leaves of a tree that
    // broke, whose gaps else hide the dust behind them. Drawn twice: what passes, then the rest with the test turned round.
    // And light times the target's alpha (what shines on Cell's armour), which the card takes up to 1 where the game's goes
    // to 2: what is above it first, without its alpha, then the light as it is.
    std::vector<std::uint32_t> halves(step.draws.size());std::unordered_map<std::uint32_t,std::uint32_t> halved; // The first of two states, 0: none.
    for(std::size_t n=0;n<step.draws.size();++n) {
        const auto& d=step.draws[n];const auto& s=step.states[d.state];
        const unsigned compare=unsigned((s.test>>1)&7),fail=unsigned((s.test>>12)&3);
        const bool bright=d.kind==Draw::Model && s.blended() && ((s.alpha>>4)&3)==1 && !(data[of_draw[n]].mode[0]&feedback);
        if(!bright && (d.kind!=Draw::Model || !(s.test&1) || (fail!=1 && fail!=3) || compare<4 || compare>6 || ((s.zbuf>>32)&1) || !targets_[std::size_t(d.buffer)].screen || (data[of_draw[n]].mode[0]&feedback) || fades(step,d,step_constants)))continue;
        const auto [found,fresh]=halved.emplace(of_draw[n],std::uint32_t(data.size()));
        halves[n]=found->second;
        if(!fresh)continue;
        auto o=data[of_draw[n]];
        if(bright) {const auto whole=o;o.mode[2]|=1u<<16;data.push_back(o);data.push_back(whole);continue;}
        const std::uint32_t reference=o.mode[1]&0xFF00u;
        o.mode[1]=reference|compare;data.push_back(o);
        o.mode[1]=reference|(compare==4?7u:compare==5?2u:3u);data.push_back(o); // Equal, at least, above: not equal, below, at most.
    }
    // Cut-outs a second time, for the pixels they cover in part (scene.frag, cutOut).
    std::vector<std::uint32_t> laces(step.draws.size());std::unordered_map<std::uint32_t,std::uint32_t> laced; // Their states, 0: none.
    for(std::size_t n=0;n<step.draws.size();++n)if(step.draws[n].kind==Draw::Model && data[of_draw[n]].more[2]) {
        const auto [found,fresh]=laced.emplace(of_draw[n],std::uint32_t(data.size()));laces[n]=found->second;
        if(fresh) {auto o=data[of_draw[n]];o.more[2]=2;o.mode[1]&=0xFFFF;data.push_back(o);}
    }
    const auto& constants=upload(cmd,constants_buffer_,step_constants.data(),step_constants.size()*16);
    const auto& states=upload(cmd,states_buffer_,data.data(),data.size()*sizeof(StateData));
    const auto& vertices=upload(cmd,vertices_buffer_,corners.data(),corners.size()*sizeof(Vertex));
    if(palettes_sent_!=palette_words_.size() || !palettes_buffer_) { // Only the new ones, except when the buffer grows.
        if(!palettes_buffer_ || palettes_buffer_->get_create_info().size<palette_words_.size()*4) {
            Vulkan::BufferCreateInfo info{};info.domain=Vulkan::BufferDomain::Device;info.size=std::max<std::size_t>(palette_words_.size()*8,1<<20);
            info.usage=VK_BUFFER_USAGE_STORAGE_BUFFER_BIT|VK_BUFFER_USAGE_TRANSFER_DST_BIT;
            palettes_buffer_=makeBuffer(device_,info);palettes_sent_=0;
        }
        if(const auto n=palette_words_.size()-palettes_sent_)std::memcpy(cmd.update_buffer(*palettes_buffer_,palettes_sent_*4,n*4),palette_words_.data()+palettes_sent_,n*4);
        palettes_sent_=palette_words_.size();
    }
    cmd.clear_image(*depth_,VkClearValue{});
    settle(cmd);note(cmd,"clear depth");

    std::int32_t open=-1,marks=-1; // marks: the buffer whose alpha the stencil buffer follows.
    struct Area {int x0=0,y0=0,x1=0,y1=0;} marked_area; // Where it does.
    std::uint32_t block=~0u;
    std::size_t drawing_now=0;
    const auto close=[&] {if(open>=0) {cmd.end_render_pass();settle(cmd);if(passed)note(cmd,"pass in "+std::to_string(open)+" to draw "+std::to_string(drawing_now));open=-1;}};
    const auto bind=[&] {
        cmd.set_program(scene_);
        cmd.set_storage_buffer(0,0,constants);cmd.set_storage_buffer(0,1,states);cmd.set_storage_buffer(0,3,vertices);cmd.set_storage_buffer(0,4,*palettes_buffer_);
        cmd.set_storage_buffer(0,2,blocks_.empty()?vertices:*blocks_[0].vertices);block=0;
        cmd.set_texture(1,1,before_->get_view(),Vulkan::StockSampler::NearestClamp);
        cmd.set_texture(1,2,behind_?behind_->get_view():blank_->get_view(),Vulkan::StockSampler::NearestClamp);
        cmd.set_texture(1,3,grain_->get_view(),Vulkan::StockSampler::LinearWrap);
    };
    bool with_models=false; // Menus have none: the screen is then the last buffer of its size.
    for(std::size_t b=0;b<step.buffers.size();++b)with_models=with_models || (step.buffers[b].models && targets_[b].screen);
    bool behind=false; // `behind_` holds the depth of the models drawn so far.
    const auto begin=[&](std::int32_t to) {
        const auto& t=targets_[std::size_t(to)];
        Vulkan::RenderPassInfo info;
        info.color_attachments[0]=&t.image->get_view();info.num_color_attachments=1;info.load_attachments=info.store_attachments=1;
        if(t.screen) {info.depth_stencil=&depth_->get_view();info.op_flags=Vulkan::RENDER_PASS_OP_LOAD_DEPTH_STENCIL_BIT|Vulkan::RENDER_PASS_OP_STORE_DEPTH_STENCIL_BIT;}
        info.render_area={{0,0},{t.width,t.height}};
        cmd.begin_render_pass(info);++counts.passes;
        cmd.set_opaque_state();cmd.set_cull_mode(VK_CULL_MODE_NONE);cmd.set_primitive_topology(VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST);
        cmd.set_viewport({0,0,float(t.width),float(t.height),0,1});
        bind();open=to;
    };
    // Edges are smoothed once the last model and its outline are drawn: before the effects and the display.
    std::size_t last_model=~std::size_t(0);
    if(smooth)for(std::size_t n=step.draws.size();n-->0;)if((step.draws[n].kind==Draw::Model || step.draws[n].kind==Draw::Ink) && step.buffers[std::size_t(step.draws[n].buffer)].models && targets_[std::size_t(step.draws[n].buffer)].screen) {last_model=n;break;}
    const auto smoothEdges=[&](std::int32_t buffer) {
        close();const auto& image=*targets_[std::size_t(buffer)].image;
        cmd.copy_image(*before_,image,{0,0,0},{0,0,0},{width_,height_,1},{VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},{VK_IMAGE_ASPECT_COLOR_BIT,0,0,1});settle(cmd);
        Vulkan::RenderPassInfo info;info.color_attachments[0]=&image.get_view();info.num_color_attachments=1;info.load_attachments=info.store_attachments=1;
        cmd.begin_render_pass(info);cmd.set_opaque_state();cmd.set_cull_mode(VK_CULL_MODE_NONE);cmd.set_depth_test(false,false);cmd.set_primitive_topology(VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST);
        cmd.set_color_write_mask(7); // The alpha keeps its marks.
        cmd.set_program(smooth_);cmd.set_texture(1,0,before_->get_view(),Vulkan::StockSampler::LinearClamp);cmd.set_texture(1,1,depth_->get_view(),Vulkan::StockSampler::NearestClamp);
        const std::uint32_t fine=fine_edges;cmd.push_constants(&fine,0,sizeof fine);
        cmd.draw(3);cmd.end_render_pass();settle(cmd);note(cmd,"smooth");
    };
    // The order: as the game's, with the cut-outs' other pixels once the models of the stage are drawn, before what the
    // distance is blurred with, the outline and the smoothing of the edges.
    struct Turn {std::uint32_t draw;bool lace;};
    std::vector<Turn> turns;turns.reserve(step.draws.size());std::vector<std::uint32_t> waiting;
    const auto layLaces=[&] {for(const auto n:waiting)turns.push_back({n,true});waiting.clear();};
    for(std::size_t n=0;n<step.draws.size();++n) {
        if(step.draws[n].kind!=Draw::Model)layLaces();
        turns.push_back({std::uint32_t(n),false});
        if(laces[n])waiting.push_back(std::uint32_t(n));
        if(n==last_model)layLaces();
    }
    bool smoothed=false;
    for(const auto [n,lace]:turns) {
        drawing_now=n;
        if(!smoothed && n>last_model) {smoothed=true;smoothEdges(step.draws[last_model].buffer);}
        const auto& d=step.draws[n];const auto& s=step.states[d.state];const auto& o=data[of_draw[n]];
        const auto& to=targets_[std::size_t(d.buffer)];const std::uint32_t flags=o.mode[0];
        if(d.kind==Draw::Look) {
            close();
            // How much of the scene still shows through the smoke drawn so far: the look knows places by their depth, which
            // is that of what the smoke hides. The puffs again, without their finer detail, onto a picture that is 1.
            bool veiled=false;
            for(std::size_t p=0;p<n;++p) {
                const auto& puff=step.draws[p];
                if(puff.buffer!=d.buffer || !to.screen || !puffs.contains(of_draw[p]))continue;
                const auto& ps=step.states[puff.state];const auto& use=step.textures[std::size_t(ps.texture)];const auto& po=data[of_draw[p]];
                if(!veiled) {
                    veiled=true;
                    if(!veil_)veil_=screenImage(width_,height_,colour_format,0);
                    Vulkan::RenderPassInfo info;info.color_attachments[0]=&veil_->get_view();info.num_color_attachments=1;info.clear_attachments=info.store_attachments=1;
                    for(auto& one:info.clear_color[0].float32)one=1.0f;
                    info.depth_stencil=&depth_->get_view();info.op_flags=Vulkan::RENDER_PASS_OP_LOAD_DEPTH_STENCIL_BIT|Vulkan::RENDER_PASS_OP_STORE_DEPTH_STENCIL_BIT;
                    cmd.begin_render_pass(info);++counts.passes;
                    cmd.set_opaque_state();cmd.set_cull_mode(VK_CULL_MODE_NONE);cmd.set_primitive_topology(VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST);
                    bind();
                }
                const auto edge=[](unsigned v,float scale,unsigned most) {return std::min(unsigned(std::lround(float(v)*scale)),most);};
                const unsigned x0=edge(unsigned(ps.scissor&0x7FF),to.sx,to.width),x1=edge(unsigned((ps.scissor>>16)&0x7FF)+1,to.sx,to.width);
                const unsigned y0=edge(unsigned((ps.scissor>>32)&0x7FF),to.sy,to.height),y1=edge(unsigned((ps.scissor>>48)&0x7FF)+1,to.sy,to.height);
                if(x0>=x1 || y0>=y1)continue;
                cmd.set_scissor({{std::int32_t(x0),std::int32_t(y0)},{x1-x0,y1-y0}});
                const std::uint32_t pf=po.mode[0];const unsigned wraps=(pf&wrap_s?2u:0u)|(pf&wrap_t?4u:0u);
                const Vulkan::ImageView* view=&blank_->get_view();unsigned sampler=0;
                if(hd_[std::size_t(ps.texture)].image) {view=&hd_[std::size_t(ps.texture)].image->get_view();sampler=9u|wraps;}
                else if(const auto picture=pictures_.find(use.key);picture!=pictures_.end()) {view=&picture->second.image->get_view();sampler=(pf&linear?9u:0u)|wraps;}
                cmd.set_texture(1,0,*view,*samplers_[sampler]);
                Way way;way.screen=way.tests=1;way.compare=unsigned((ps.test>>17)&3);way.mask=15;way.blend=6;
                setWay(cmd,way);ways_.insert(way.number());
                const Push push{of_draw[p],puff.constants,puff.first,unsigned(puff.program)|(puff.upright?1u<<16:0u)|(std::uint32_t(puff.list)<<8),{puff.half[0],puff.half[1]}};
                cmd.push_constants(&push,0,sizeof push);cmd.draw(puff.count,1,puff.first);++counts.draws;
            }
            if(veiled) {cmd.end_render_pass();cmd.set_coarse_shading(false);settle(cmd);note(cmd,"veil");}
            look(cmd,step,d,corners,veiled);continue;
        }
        const Kept* mesh=nullptr;
        if(d.kind==Draw::Model) {const auto found=meshes_.find(d.mesh);if(found==meshes_.end())continue;mesh=&found->second;}
        const auto* t=s.texture>=0?&step.textures[std::size_t(s.texture)]:nullptr;
        const bool dated=flags&date && !(flags&feedback);
        const auto edge=[](unsigned v,float scale,unsigned most) {return std::min(unsigned(std::lround(float(v)*scale)),most);};
        const unsigned tall=d.kind==Draw::DepthToAlpha?2:1; // Its scissor counts rows of 16-bit pixels.
        const unsigned x0=edge(unsigned(s.scissor&0x7FF),to.sx,to.width),x1=edge(unsigned((s.scissor>>16)&0x7FF)+1,to.sx,to.width);
        const unsigned y0=edge(unsigned((s.scissor>>32)&0x7FF)/tall,to.sy,to.height),y1=edge((unsigned((s.scissor>>48)&0x7FF)+1)/tall,to.sy,to.height);
        if(x0>=x1 || y0>=y1)continue;
        Area area{int(x0),int(y0),int(x1),int(y1)}; // What it can touch.
        if(!mesh && (dated || flags&feedback)) {
            float low[2]{1e9f,1e9f},high[2]{-1e9f,-1e9f};
            for(std::uint32_t v=d.first;v<d.first+d.count;++v) {
                const auto& c=corners[v];
                low[0]=std::min(low[0],c.x);low[1]=std::min(low[1],c.y);high[0]=std::max(high[0],c.x);high[1]=std::max(high[1],c.y);
            }
            const auto at=[](float v,float scale,int off,int from,int upto) {return std::clamp(int(std::clamp(v*scale,-1e6f,1e6f))+off,from,upto);};
            area={at(low[0],to.sx,-2,area.x0,area.x1),at(low[1],to.sy,-2,area.y0,area.y1),at(high[0],to.sx,3,area.x0,area.x1),at(high[1],to.sy,3,area.y0,area.y1)};
            if(area.x0>=area.x1 || area.y0>=area.y1)continue;
        }
        const VkRect2D rect{{area.x0,area.y0},{unsigned(area.x1-area.x0),unsigned(area.y1-area.y0)}};
        if(dated && (marks!=d.buffer || area.x0<marked_area.x0 || area.y0<marked_area.y0 || area.x1>marked_area.x1 || area.y1>marked_area.y1)) { // The stencil buffer gets the top bit of the picture's alpha.
            close();++counts.marks;
            Vulkan::RenderPassInfo info;info.depth_stencil=&depth_->get_view();
            info.op_flags=Vulkan::RENDER_PASS_OP_LOAD_DEPTH_STENCIL_BIT|Vulkan::RENDER_PASS_OP_STORE_DEPTH_STENCIL_BIT;
            info.render_area=rect;cmd.begin_render_pass(info);
            cmd.set_opaque_state();cmd.set_cull_mode(VK_CULL_MODE_NONE);cmd.set_depth_test(false,false);cmd.set_primitive_topology(VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST);
            const VkClearRect all{rect,0,1};cmd.set_viewport({0,0,float(width_),float(height_),0,1});cmd.set_scissor(rect);VkClearAttachment nothing{};nothing.aspectMask=VK_IMAGE_ASPECT_STENCIL_BIT;
            cmd.clear_quad(all,&nothing,1);
            cmd.set_stencil_test(true);cmd.set_stencil_ops(VK_COMPARE_OP_ALWAYS,VK_STENCIL_OP_REPLACE,VK_STENCIL_OP_KEEP,VK_STENCIL_OP_KEEP);
            cmd.set_stencil_reference(0xFF,0xFF,1);
            cmd.set_program(marks_);cmd.set_texture(1,0,to.image->get_view(),Vulkan::StockSampler::NearestClamp);cmd.set_texture(1,1,blank_->get_view(),Vulkan::StockSampler::NearestClamp);
            cmd.draw(3);cmd.end_render_pass();settle(cmd);note(cmd,"marks");marks=d.buffer;marked_area=area;
        }
        if(mesh)behind=false;
        else if(flags&smoke_soft && !behind) {
            close();behind=true;
            if(!behind_)behind_=screenImage(width_,height_,depth_format,to_copy);
            cmd.copy_image(*behind_,*depth_,{0,0,0},{0,0,0},{width_,height_,1},{VK_IMAGE_ASPECT_DEPTH_BIT|VK_IMAGE_ASPECT_STENCIL_BIT,0,0,1},{VK_IMAGE_ASPECT_DEPTH_BIT|VK_IMAGE_ASPECT_STENCIL_BIT,0,0,1});settle(cmd);note(cmd,"depth copy");
        }
        if(open!=d.buffer) {close();begin(d.buffer);}
        else if(t && (t->buffer==d.buffer || t->buffer==TextureUse::depth_buffer)) {close();begin(d.buffer);}
        if(flags&feedback) { // Its pixels as they are, for the shader.
            close();++counts.copies;
            cmd.copy_image(*before_,*to.image,{area.x0,area.y0,0},{area.x0,area.y0,0},{std::min(rect.extent.width,width_-std::min(width_,unsigned(area.x0))),std::min(rect.extent.height,height_-std::min(height_,unsigned(area.y0))),1},{VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},{VK_IMAGE_ASPECT_COLOR_BIT,0,0,1});
            settle(cmd);note(cmd,"copy");begin(d.buffer);
        }
        cmd.set_scissor({{std::int32_t(x0),std::int32_t(y0)},{x1-x0,y1-y0}});
        Way way;way.screen=to.screen;
        if(d.kind==Draw::DepthToAlpha) {
            way.mask=8;
            cmd.set_texture(1,0,depth_->get_view(),Vulkan::StockSampler::NearestClamp);
        } else {
            const unsigned compare=(s.test>>16)&1?unsigned((s.test>>17)&3):1u;const bool writes=!((s.zbuf>>32)&1) && to.screen && !(mesh && s.test&1 && fades(step,d,step_constants));
            way.tests=to.screen && (compare!=1 || writes || lace);way.writes=writes;way.compare=compare;
            for(unsigned k=0;k<4;++k)if(((s.frameMask()>>(8*k))&0xFF)!=0xFF)way.mask|=1u<<k;
            // A pixel written with its top alpha bit set is marked so at once: the next triangle's test sees it.
            const bool alpha=way.mask&8,marked=marks==d.buffer;
            way.sets=alpha && s.fba && marked;way.dated=dated;way.one=(flags&datm)!=0;
            if(alpha && !s.fba && marked)marks=-1;
            if(!(flags&feedback)) {
                const auto blend=blendOf(s);
                way.blend=!s.blended()?1:blend.op==VK_BLEND_OP_REVERSE_SUBTRACT?(blend.source==VK_BLEND_FACTOR_DST_ALPHA?5:4):blend.source==VK_BLEND_FACTOR_DST_ALPHA?3:2;
            }
            const Vulkan::ImageView* view=&blank_->get_view();unsigned sampler=0;
            if(t && t->buffer>=0) {view=&targets_[std::size_t(t->buffer)].image->get_view();if(flags&reduce)sampler=9;} // For soft() in scene.frag.
            else if(t && t->buffer==-1 && hd_[std::size_t(s.texture)].image) {
                view=&hd_[std::size_t(s.texture)].image->get_view(); // Smoothed even where the game's own is not: it is mostly made smaller.
                sampler=9u|(flags&wrap_s?2u:0u)|(flags&wrap_t?4u:0u);
            } else if(const auto large=smooth_effects && isEffect(step,d)?large_.find(t->key):large_.end();large!=large_.end() && large->second) {
                view=&large->second->get_view();sampler=9u|(flags&wrap_s?2u:0u)|(flags&wrap_t?4u:0u);
            } else if(t && t->buffer==-1)if(const auto p=pictures_.find(t->key);p!=pictures_.end()) {
                view=&p->second.image->get_view();
                sampler=(flags&linear?9u:0u)|(flags&wrap_s?2u:0u)|(flags&wrap_t?4u:0u);
            }
            cmd.set_texture(1,0,*view,*samplers_[sampler]);
        }
        if(!way.tests)way.compare=1;
        way.smoke=(flags&(smoke_soft|smoke_detail))!=0;way.fighter=(flags&(two_tones|edge_lit))!=0;
        if(!way.dated)way.one=0;
        if(lace) {way.writes=way.sets=way.dated=way.one=0;way.mask&=7;way.blend=2;}
        const std::uint32_t split=lace?0:halves[n];
        for(unsigned half=0;half<(split?2u:1u);++half) {
        const bool above=split && data[split].mode[2]>>16; // Light above 1, not an alpha test.
        if(half && !above) {way.writes=0;if(((s.test>>12)&3)==3)way.mask&=7;}
        Way now=way;if(above && !half) {now.mask&=7;now.writes=0;now.sets=0;}
        if(d.kind!=Draw::DepthToAlpha) { // As the shader works them out: what the second colour would do is known.
            const auto& own=data[lace?laces[n]:split?split+half:of_draw[n]];Way fast=now;const unsigned compare=own.mode[1]&0xFF;const std::uint32_t equation=own.mode[2]; // ALPHA's, its fixed alpha << 8.
            fast.kind=kindOf(flags,compare==1);
            if(now.blend && (own.mode[1]>>16!=3 || compare==1)) {
                const auto alphas=[&](unsigned a) { // A colour of one alpha: 0 leaves the target's, 128 covers it.
                    if(mesh || flags&textured || now.blend!=2 || (equation&0xFF)!=0x44)return false;
                    for(std::uint32_t v=d.first;v<d.first+d.count;++v)if(corners[v].rgba>>24!=a)return false;
                    return true;
                };
                if(compare==1 && (now.mask==8 || (now.mask==15 && alphas(0)))) {
                    fast.mask=15;fast.blend=8; // Not by the mask: a picture written in part costs the card more, also where it is read afterwards.
                } else if(now.mask==15 && (now.blend==1 || (now.blend==2 && (equation==0x8064 || alphas(0x80)))))fast.blend=0;
                else if(now.blend==2 && ((equation&0xFF)==0x48 || (equation&0xFF)==0x68))fast.blend=7;
                else if(now.blend==3 || now.blend==5 || (now.blend==4 && (equation&15)==2))fast.blend=now.blend==3?9:now.blend==4?10:11;
            }
            if(lace)fast.blend=2;
            if(isKnown(fast))now=fast;
        }
        setWay(cmd,now);ways_.insert(now.number());
        Push push{lace?laces[n]:split?split+half:of_draw[n],d.constants,d.first,unsigned(d.program)|(d.upright?1u<<16:0u)|(std::uint32_t(d.list)<<8),{d.half[0],d.half[1]}};
        if(mesh) {
            push.first=mesh->quad;
            if(block!=mesh->block) {cmd.set_storage_buffer(0,2,*blocks_[mesh->block].vertices);block=mesh->block;}
            cmd.push_constants(&push,0,sizeof push);
            cmd.set_index_buffer(*blocks_[mesh->block].indices,0,VK_INDEX_TYPE_UINT32);
            cmd.draw_indexed(mesh->count,1,mesh->index,0);
            if(const auto [first,count]=cuts[n];count) {push.first=first;push.program=0;cmd.push_constants(&push,0,sizeof push);cmd.draw(count,1,first);}
        } else {
            const auto [first,count]=cuts[n].second?cuts[n]:std::pair(d.first,d.count);
            push.first=first;cmd.push_constants(&push,0,sizeof push);cmd.draw(count,1,first);
        }
        ++counts.draws;
        }
        if(to.screen && (step.buffers[std::size_t(d.buffer)].models || !with_models))picture_=to.image.get();
    }
    close();
}
}
