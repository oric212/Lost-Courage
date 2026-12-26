// Native pass "look": what a PS2 could not add to a fight's picture. Its blasts and beams light the ground, the rocks and
// the fighters near them; it is darker where things meet; the colours are richer. Each is a setting of its own, off by
// default. The C (decomp/src/gfx/look.c) knows where the blasts are and how each view was projected, and sends that as
// sprites that change nothing by themselves (they write the picture's own colour back), with their numbers in place of
// texture coordinates, after the scene and before the display on it. Here they are known by their blending, and up
// to three dispatches (shaders/look.comp) do the rest from the picture's colour and its depth, which the game leaves whole until the
// radar is drawn. With 4, 16 or 32 samples a pixel; else the C sends nothing.
#include "gs/gpu/native/native_pass.h"
#include "gs/gpu/native/shaders/look_spv.h"
#include <algorithm>
#include <bit>
#include <cmath>

namespace {
using namespace ParallelGS;
struct Push {std::uint32_t frame,width,depth,plane,parts,view_count,light_count,unused;};
struct View {float lens[4],depth[4];std::int32_t area[4];};
struct Light {float from[4],to[4],line[4],size[4];};
constexpr unsigned most_lights=32,most_views=2;
struct Look {View views[most_views];Light lights[most_lights];};
constexpr std::uint64_t mark=0x800000B7A9ull; // The C's LOOK_ALPHA: the picture times 0x80 / 0x80, marked in unused bits.
constexpr std::uint32_t viewKind=1,lightKind=2; // In place of the sprites' depth.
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

void lookPrepare(Vulkan::Device& device) {nativeComputeProgram(device,look_spv,2,sizeof(Push),1,0,2);}

bool lookDraw(const RegisterState& registers) {
    const auto& prim=registers.prim.desc;
    const auto& ctx=registers.ctx[prim.CTXT];
    return PRIMType(prim.PRIM)==PRIMType::Sprite && !prim.TME && prim.ABE && ctx.frame.desc.PSM==PSMCT32 && ctx.alpha.bits==mark;
}

bool look(const NativeRenderPass& pass,NativeContext& context) {
    const auto& rp=pass.rp;
    const auto x=pass.sampling_rate_x_log2,y=pass.sampling_rate_y_log2;
    if(!((x==1 && y==1) || (x==2 && y==2) || (x==2 && y==3)) || !pass.super_sample_reference)return false;
    if(rp.num_instances!=1 || !rp.num_primitives || rp.num_textures!=0)return false;
    const auto& frame=rp.instances[0].fb.frame.desc;
    const auto& zbuf=rp.instances[0].fb.z.desc;
    if(frame.PSM!=PSMCT32 || (zbuf.PSM|0x30u)!=PSMZ24)return false;

    Look data{};Push push{frame.FBP*32u,frame.FBW,zbuf.ZBP*32u,context.gs.get_vram_size()/4u,0,0,0,0};
    for(std::uint32_t n=0;n<rp.num_primitives;++n) {
        const auto& prim=pass.primitives[n];
        const std::uint32_t kind=pass.positions[3*n].z;
        if(!(prim.state&(1u<<STATE_BIT_SPRITE)) || (kind!=viewKind && kind!=lightKind))return false;
        // The corners stand in the order last, first.
        const auto& first=pass.attributes[3*n+1];const auto& last=pass.attributes[3*n];
        const float a[4]={first.st.x,first.st.y,first.q,std::bit_cast<float>(first.rgba)};
        const float b[4]={last.st.x,last.st.y,last.q,std::bit_cast<float>(last.rgba)};
        if(kind==viewKind) {
            if(push.view_count==most_views)return false;
            auto& view=data.views[push.view_count++];
            std::copy(a,a+4,view.lens);
            const auto area=std::uint32_t(b[3]);
            view.depth[0]=b[0];view.depth[1]=b[1];view.depth[2]=1e9f;
            view.area[0]=std::int32_t(area&1023u);view.area[1]=std::int32_t(area>>10&1023u);
            view.area[2]=view.area[3]=std::int32_t(push.light_count);
            push.parts=std::uint32_t(b[2]);
        } else {
            if(!push.view_count || push.light_count==most_lights)continue;
            auto& view=data.views[push.view_count-1];
            auto& light=data.lights[push.light_count];
            std::copy(a,a+4,light.from);std::copy(b,b+4,light.to);
            if(!(light.from[3]>0) || !project(view,light))continue;
            light.size[2]=40.0f+12.0f*light.from[3]; // A blast's radius is 4 to 21, a fighter's height about 19.
            view.area[3]=std::int32_t(++push.light_count);
        }
    }
    if(!push.view_count)return false;
    auto& gs=context.gs;
    auto* program=nativeComputeProgram(context.device,look_spv,2,sizeof push,1,0,2); // As lookPrepare.
    const auto& colours=context.scratch(most_lights*16u+512u*448u*8u);
    gs.record_native_work([&](Vulkan::CommandBuffer& cmd) {
        cmd.set_program(program);
        cmd.set_storage_buffer(0,0,gs.get_vram_buffer());
        cmd.set_storage_buffer(0,1,colours);
        *cmd.allocate_typed_constant_data<Look>(0,2,1)=data;
        cmd.push_constants(&push,0,sizeof push);
        cmd.set_specialization_constant_mask(3);
        cmd.set_specialization_constant(0,1u<<(x+y));
        // Each step reads what the one before found. The first two write nothing of the picture, and need no order.
        if(push.light_count) {cmd.set_specialization_constant(1,0u);cmd.dispatch(push.light_count,1,1);}
        if(push.parts&2u) {cmd.set_specialization_constant(1,1u);cmd.dispatch(64,56,1);}
        if(push.light_count || (push.parts&2u))
            cmd.barrier(VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT,
                        VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,VK_ACCESS_2_SHADER_STORAGE_READ_BIT|VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT);
        cmd.set_specialization_constant(1,2u);
        cmd.dispatch(64,56,1);
    });
    return true;
}
