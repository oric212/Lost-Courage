// Native pass "glow": runs of textured triangles blended into the frame ((Cs - 0) x C / 128 + Cd, or (Cs - Cd) x C / 128
// + Cd), depth-tested without depth writes, as a super attack's glow and the layers between them draw them (docs/plans/graphics/HYBRID_RENDERING_PLAN.md step 3). paraLLEl-GS
// shades every sample of them, which at 16x costs up to 10 ms a frame; this pass shades each triangle per sample at 4x
// and per four samples above, and does coverage, the depth test and the blend per sample (shaders/glow.comp). With super-sampling only: at
// 1x the renderer draws them, exact by construction.
#include "gs/gpu/native/native_pass.h"
#include "gs/gpu/native/sample_grid.h"
#include "gs/gpu/native/shaders/glow_few_spv.h"
#include "gs/gpu/native/shaders/glow_spv.h"
#include <algorithm>
#include <climits>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <vector>

namespace {
using namespace ParallelGS;

// Texture bindings of shaders/glow.comp, as many as Granite has. Each dispatch reads and writes all samples of its pixels: with
// 8 a cloud of smoke took ten of them, a third of its time.
constexpr std::uint32_t slotCount=28,fewSlots=8;
constexpr std::uint32_t flagGouraud=1,flagPerspective=2,flagTcc=4,flagColclamp=8,flagFix=16,flagZtest=32,flagZgreater=64,flagMinusDestination=128,flagParallelogram=256,flagPerSample=512,flagSoft=1024,flagDetail=2048;

// How many of them this graphics card takes in one shader: Vulkan promises 16, today's cards take far more.
// BT2_GLOW_SLOTS=8 tries the other shader.
std::uint32_t slotsOf(const Vulkan::Device& device) {
    static const bool few=[]{const char* v=std::getenv("BT2_GLOW_SLOTS");return v && std::atoi(v)==int(fewSlots);}();
    const auto& limits=device.get_gpu_properties().limits;
    return !few && std::min({limits.maxPerStageDescriptorSampledImages,limits.maxPerStageDescriptorSamplers,limits.maxPerStageResources-3u})>=slotCount?slotCount:fewSlots;
}
Vulkan::Program* program(Vulkan::Device& device) {
    const auto slots=slotsOf(device);
    return slots==slotCount?nativeComputeProgram(device,glow_spv,2,0,1,slots,2):nativeComputeProgram(device,glow_few_spv,2,0,1,slots,2);
}

struct Triangle {
    std::int32_t x[4],y[4];
    std::uint32_t z[4],rgba[4];
    float s[4],t[4],q[4];
    std::uint32_t info[4];
};
// The same as the shader takes it: counter-clockwise, each value as a plane from the box's first sample.
struct Prepared {
    std::int32_t x[4],y[4];
    std::uint32_t info[4],box[4];
    float low[4],high[4],right[4],down[4];
    float place[3][4],colour[3][4];
};
struct Slot {float scale[4],size[4],region[4],gain[4],offset[4];};
struct Uniforms {std::uint32_t area[4],buffers[4],memory[4],run[4];Slot slots[slotCount];};

// A texture as a slot binds it: its index in the render pass, which coordinates clamp, the filter.
struct SlotKey {
    std::uint32_t texture;bool clamp_s,clamp_t,linear;
    bool operator==(const SlotKey&) const=default;
};

// Smoke and dust: a small texture (at most 64 x 64 texels) blended over the scene on a quad that faces the camera (it leans
// from the screen by less than half its size; what lies on the ground or a wall leans more). The size of its picture in
// game pixels, or 0 when it is none. The lean from the depths, which fall as one over the distance (pixels_a_unit: how
// large a thing as far away as it is wide is drawn).
constexpr float pixels_a_unit=432.0f;
float facingSize(const Triangle& tri) {
    float side=0;
    for(int v=0;v<3;++v)side=std::max(side,std::hypot(float(tri.x[v]-tri.x[(v+1)%3]),float(tri.y[v]-tri.y[(v+1)%3]))/16.0f);
    const auto [lo,hi]=std::minmax({tri.z[0],tri.z[1],tri.z[2]});
    if(side<4 || !lo)return 0;
    return float(hi-lo)/float(hi)*pixels_a_unit<0.5f*side?side:0;
}
// BT2_SMOKE: 0 as the game draws it, 1 soft where it meets the scene, 2 finer detail, 3 both.
int smokeLook() {
    static const int look=[]{const char* v=std::getenv("BT2_SMOKE");return v?std::atoi(v):3;}();
    return look;
}

// `samples_reach`: the last sample's offset in the pixel in 1/16 pixels; `width`, `height`: the texture's, in texels.
// False for a triangle without area.
bool prepare(Triangle tri,int samples_reach,float width,float height,Prepared& out) {
    const auto edge=[](double ax,double ay,double bx,double by,double px,double py) {return (bx-ax)*(py-ay)-(by-ay)*(px-ax);};
    double area=edge(tri.x[0],tri.y[0],tri.x[1],tri.y[1],tri.x[2],tri.y[2]);
    if(area==0)return false;
    if(area<0) {
        std::swap(tri.x[1],tri.x[2]);std::swap(tri.y[1],tri.y[2]);std::swap(tri.z[1],tri.z[2]);std::swap(tri.rgba[1],tri.rgba[2]);
        std::swap(tri.s[1],tri.s[2]);std::swap(tri.t[1],tri.t[2]);std::swap(tri.q[1],tri.q[2]);
        area=-area;
    }
    out={};
    std::copy(tri.x,tri.x+4,out.x);std::copy(tri.y,tri.y+4,out.y);std::copy(tri.info,tri.info+4,out.info);
    out.box[0]=tri.z[3];
    const double bx=tri.x[3]*16.0,by=tri.y[3]*16.0;
    const double X[4]={double(tri.x[0]),double(tri.x[1]),double(tri.x[2]),double(tri.x[1])+tri.x[2]-tri.x[0]};
    const double Y[4]={double(tri.y[0]),double(tri.y[1]),double(tri.y[2]),double(tri.y[1])+tri.y[2]-tri.y[0]};
    const bool four=(tri.info[0]&flagParallelogram)!=0;
    constexpr int ends[2][4][2]={{{1,2},{2,0},{0,1},{0,0}},{{0,1},{1,3},{3,2},{2,0}}};
    for(int k=0;k<4;++k) {
        if(k==3 && !four) {out.low[k]=out.high[k]=1e9f;continue;} // No fourth edge: always inside.
        const int a=ends[four][k][0],b=ends[four][k][1];
        const double at=edge(X[a],Y[a],X[b],Y[b],bx,by),sx=-(Y[b]-Y[a]),sy=X[b]-X[a];
        out.low[k]=float(at+(std::min(sx,0.0)+std::min(sy,0.0))*samples_reach);
        out.high[k]=float(at+(std::max(sx,0.0)+std::max(sy,0.0))*samples_reach);
        out.right[k]=float(sx*16);out.down[k]=float(sy*16);
    }
    // The vertices' weights: edge v1-v2 weighs v0, and so on (over a parallelogram too, whose values are one plane).
    double w[3][3];
    for(int v=0;v<3;++v) {
        const int a=(v+1)%3,b=(v+2)%3;
        w[0][v]=edge(X[a],Y[a],X[b],Y[b],bx,by)/area;w[1][v]=(Y[a]-Y[b])/area;w[2][v]=(X[b]-X[a])/area;
    }
    const bool perspective=(tri.info[0]&flagPerspective)!=0;
    for(int k=0;k<3;++k) {
        double place[4]={},colour[4]={};
        for(int v=0;v<3;++v) {
            place[0]+=w[k][v]*tri.z[v];place[1]+=w[k][v]*tri.s[v]*(perspective?width:1.0f);
            place[2]+=w[k][v]*tri.t[v]*(perspective?height:1.0f);place[3]+=w[k][v]*tri.q[v];
            for(int c=0;c<4;++c)colour[c]+=w[k][v]*((tri.rgba[v]>>(8*c))&0xFFu);
        }
        for(int c=0;c<4;++c) {out.place[k][c]=float(place[c]);out.colour[k][c]=float(colour[c]);}
    }
    // One colour at all corners: exact, and nothing to interpolate.
    if(!(tri.info[0]&flagGouraud) || (tri.rgba[0]==tri.rgba[1] && tri.rgba[1]==tri.rgba[2])) {
        out.info[0]&=~flagGouraud;
        for(int c=0;c<4;++c)out.colour[0][c]=float((tri.rgba[0]>>(8*c))&0xFFu);
    }
    return true;
}

std::uint32_t mode(std::uint32_t blend_mode,int offset,int bits) {return (blend_mode>>offset)&((1u<<bits)-1u);}
}

// A triangle, strip or fan with a texture, blended, depth-tested, into a PSMCT32 frame with the depth buffer masked; no fog,
// antialiasing, alpha or destination alpha test; blending (Cs - 0 or Cd) x (As or FIX) / 128 + Cd, MODULATE, one mip level.
// Its program (also made when the passes start: gpu/pipeline_warmup.h).
void glowPrepare(Vulkan::Device& device) {program(device);}

bool glowDraw(const RegisterState& registers) {
    const auto& prim=registers.prim.desc;
    const auto& ctx=registers.ctx[prim.CTXT];
    const auto type=PRIMType(prim.PRIM);
    if((type!=PRIMType::TriangleList && type!=PRIMType::TriangleStrip && type!=PRIMType::TriangleFan) || !prim.TME || !prim.ABE
       || prim.FGE || prim.AA1)return false;
    const auto& alpha=ctx.alpha.desc;
    // Depth-tested (greater or equal, or greater): the scene's effects, not the HUD's 2D quads, whose sharp texture edges
    // need the renderer's shading per sample.
    return ctx.frame.desc.PSM==PSMCT32 && ctx.zbuf.desc.ZMSK && ctx.test.desc.ZTE && ctx.test.desc.ZTST>=2 && !ctx.test.desc.ATE
        && !ctx.test.desc.DATE
        && alpha.A==0 && (alpha.B==1 || alpha.B==2) && (alpha.C==0 || alpha.C==2) && alpha.D==1 && ctx.tex0.desc.TFX==0 && ctx.tex1.desc.MXL==0
        && !ctx.fba.desc.FBA && !registers.dthe.desc.DTHE && !registers.pabe.desc.PABE;
}

bool glow(const NativeRenderPass& pass,NativeContext& context) {
    const auto& rp=pass.rp;
    // With super-sampling only.
    if(!pass.sampling_rate_x_log2 || !nativeSampleGrid(pass.sampling_rate_x_log2,pass.sampling_rate_y_log2) || !pass.super_sample_reference)return false;
    if(rp.num_instances!=1 || !rp.num_textures || rp.has_aa1 || rp.has_scanmsk || rp.feedback_mode!=RenderPass::None || !rp.num_primitives)
        return false;
    const auto& inst=rp.instances[0];
    const auto& frame=inst.fb.frame.desc;
    const auto& zbuf=inst.fb.z.desc;
    if(frame.PSM!=PSMCT32 || inst.z_write || (zbuf.PSM|0x30u)!=PSMZ24 || zbuf.ZBP==frame.FBP
       || inst.sampling_rate_x_log2!=pass.sampling_rate_x_log2 || inst.sampling_rate_y_log2!=pass.sampling_rate_y_log2)return false;

    std::vector<Triangle> triangles;triangles.reserve(rp.num_primitives);
    std::vector<SlotKey> keys; // Per triangle.
    std::uint64_t smoke=0; // Pixels of its triangles' boxes.
    int lo_x=INT_MAX,lo_y=INT_MAX,hi_x=INT_MIN,hi_y=INT_MIN;
    for(std::uint32_t n=0;n<rp.num_primitives;++n) {
        const auto& prim=pass.primitives[n];
        constexpr std::uint32_t refused=(1u<<STATE_BIT_SPRITE)|(1u<<STATE_BIT_LINE)
            |(1u<<STATE_BIT_MULTISAMPLE)|(1u<<STATE_BIT_SCANMSK_EVEN)|(1u<<STATE_BIT_SCANMSK_ODD)|(1u<<STATE_BIT_Z_WRITE);
        if(prim.state&refused)return false;
        const auto& state=rp.states[(prim.state>>STATE_INDEX_BIT_OFFSET)&((1u<<STATE_INDEX_BIT_COUNT)-1u)];
        if(!(state.combiner&COMBINER_TME_BIT) || (state.combiner&COMBINER_FOG_BIT)
           || mode(state.combiner,COMBINER_MODE_OFFSET,COMBINER_MODE_BITS)!=COMBINER_MODULATE)return false;
        const auto blend=state.blend_mode;
        if(!(blend&BLEND_MODE_ABE_BIT) || (blend&(BLEND_MODE_ATE_BIT|BLEND_MODE_DATE_BIT|BLEND_MODE_PABE_BIT|BLEND_MODE_FB_ALPHA_BIT|BLEND_MODE_DTHE_BIT)))
            return false;
        const auto b=mode(blend,BLEND_MODE_B_MODE_OFFSET,BLEND_MODE_B_MODE_BITS),c=mode(blend,BLEND_MODE_C_MODE_OFFSET,BLEND_MODE_C_MODE_BITS);
        if(mode(blend,BLEND_MODE_A_MODE_OFFSET,BLEND_MODE_A_MODE_BITS)!=BLEND_RGB_SOURCE || (b!=BLEND_RGB_ZERO && b!=BLEND_RGB_DEST)
           || mode(blend,BLEND_MODE_D_MODE_OFFSET,BLEND_MODE_D_MODE_BITS)!=BLEND_RGB_DEST || (c!=BLEND_ALPHA_SOURCE && c!=BLEND_ALPHA_FIX))return false;
        // One level, sampled from the renderer's own image of the texture (not one made of super-sampled pixels). A
        // replacement's coordinates per sample (the renderer's 2D art) are taken per pixel here as all others.
        if(prim.tex&(TEX_SAMPLE_MAPPING_BIT|TEX_SAMPLE_RESOLVED_BIT|TEX_SAMPLER_MIPMAP_LINEAR_BIT
                     |(((1u<<TEX_MAX_MIP_LEVEL_BITS)-1u)<<TEX_MAX_MIP_LEVEL_OFFSET)))return false;
        if((prim.tex&TEX_PER_SAMPLE_BIT) && !(prim.tex&TEX_REPLACEMENT_BIT))return false;
        const std::uint32_t texture=(prim.tex>>TEX_TEXTURE_INDEX_OFFSET)&((1u<<TEX_TEXTURE_INDEX_BITS)-1u);
        if(texture>=rp.num_textures || rp.textures[texture].info.arrayed)return false;
        const bool clamp_s=(prim.tex&TEX_SAMPLER_CLAMP_S_BIT)!=0,clamp_t=(prim.tex&TEX_SAMPLER_CLAMP_T_BIT)!=0;
        const auto& info=rp.textures[texture].info;
        const auto& tex0=pass.tex0[texture];
        // A coordinate that repeats needs the image to be the whole texture along it; a clamped one is held to the
        // texture entry's region (CLAMP: the image; REGION_CLAMP and the renderer's pieces of 2D art: their texels).
        if((!clamp_s && (info.bias.x!=0.0f || info.sizes.z*float(1u<<tex0.TW)!=1.0f))
           || (!clamp_t && (info.bias.y!=0.0f || info.sizes.w*float(1u<<tex0.TH)!=1.0f)))return false;
        keys.push_back({texture,clamp_s,clamp_t,(prim.tex&TEX_SAMPLER_MAG_LINEAR_BIT)!=0});

        Triangle tri{};
        std::uint32_t flags=(c==BLEND_ALPHA_FIX?flagFix:0u)|(b==BLEND_RGB_DEST?flagMinusDestination:0u)|((state.combiner&COMBINER_TCC_BIT)?flagTcc:0u)|((blend&BLEND_MODE_COLCLAMP_BIT)?flagColclamp:0u);
        if(prim.state&(1u<<STATE_BIT_IIP))flags|=flagGouraud;
        if(prim.state&(1u<<STATE_BIT_PERSPECTIVE))flags|=flagPerspective;
        if(prim.tex&TEX_PER_SAMPLE_BIT)flags|=flagPerSample;
        if(!(prim.state&(1u<<STATE_BIT_Z_TEST)))return false; // Depth-tested only (glowDraw).
        flags|=flagZtest|((prim.state&(1u<<STATE_BIT_Z_TEST_GREATER))?flagZgreater:0u);
        // A parallelogram (two triangles the renderer joined): its provoking vertex first, the fourth corner opposite.
        int first=0;
        if(prim.state&(1u<<STATE_BIT_PARALLELOGRAM)) {
            flags|=flagParallelogram;
            first=int((prim.state>>STATE_PARALLELOGRAM_PROVOKING_OFFSET)&((1u<<STATE_PARALLELOGRAM_PROVOKING_COUNT)-1u));
            if(first>2)return false;
        }
        for(int v=0;v<3;++v) {
            const auto& position=pass.positions[3*n+(v+first)%3];
            const auto& attribute=pass.attributes[3*n+(v+first)%3];
            tri.x[v]=position.pos.x;tri.y[v]=position.pos.y;tri.z[v]=std::min(position.z,0xFFFFFFu);
            // Flat: the provoking vertex's colour (the renderer's vertex 0) for all three.
            tri.rgba[v]=(flags&flagGouraud)?attribute.rgba:pass.attributes[3*n].rgba;
            if(flags&flagPerspective) {tri.s[v]=attribute.st.x;tri.t[v]=attribute.st.y;tri.q[v]=attribute.q;}
            else {tri.s[v]=float(attribute.uv.x)/16.0f;tri.t[v]=float(attribute.uv.y)/16.0f;tri.q[v]=1.0f;}
        }
        const auto& bb=prim.bb;
        if(bb.z<bb.x || bb.w<bb.y)return false;
        tri.x[3]=bb.x;tri.y[3]=bb.y;tri.z[3]=std::uint32_t(bb.z)|(std::uint32_t(bb.w)<<16);
        tri.info[0]=flags;tri.info[1]=(prim.alpha>>ALPHA_AFIX_OFFSET)&0xFFu;tri.info[2]=prim.fbmsk;
        if(smokeLook() && b==BLEND_RGB_DEST && c==BLEND_ALPHA_SOURCE && tex0.TW<=6 && tex0.TH<=6)if(const float side=facingSize(tri);side>0) {
            // It fades over a third of its size in depth before what is behind it.
            if(smokeLook()&1)tri.info[0]|=flagSoft;
            if((smokeLook()&2) && side>16)tri.info[0]|=flagDetail;
            const float fade=pixels_a_unit/(side*0.33f);
            std::memcpy(&tri.info[1],&fade,4);
            smoke+=std::uint64_t(prim.bb.z-prim.bb.x+1)*std::uint64_t(prim.bb.w-prim.bb.y+1);
        }
        triangles.push_back(tri);
        lo_x=std::min<int>(lo_x,bb.x);lo_y=std::min<int>(lo_y,bb.y);hi_x=std::max<int>(hi_x,bb.z);hi_y=std::max<int>(hi_y,bb.w);
    }

    // Enough work for the pass: its fixed cost (a dispatch over the pass's area, the barriers around it) is about
    // 0.07 ms, more than the renderer takes for a few small layers. Measured on two fights: a screen of triangle
    // boxes (512 x 448 pixels) is where it starts to pay.
    std::uint64_t boxes=0;
    for(const auto& tri:triangles)
        boxes+=std::uint64_t((tri.z[3]&0xFFFFu)-std::uint32_t(tri.x[3])+1)*std::uint64_t((tri.z[3]>>16)-std::uint32_t(tri.y[3])+1);
    // Smoke from a fourteenth of that on, for its look, unless the pictures are small (2,048 pixels on average): hits pile
    // hundreds of sparks and flashes on a small place, where few pixels each go through all of them (200 on 66 x 85 pixels
    // took 1.5 ms here and 0.16 in the renderer: the CPU fight, flip 947).
    if(boxes<512u*448u && (smoke<16384u || boxes<triangles.size()*2048u))return false;
    // Runs of consecutive triangles that use at most `slots` textures: one dispatch each, in order.
    const auto slots=slotsOf(context.device);
    struct Run {std::uint32_t first,count;std::vector<SlotKey> slots;};
    std::vector<Run> runs;
    for(std::uint32_t n=0;n<triangles.size();++n) {
        if(runs.empty())runs.push_back({n,0,{}});
        auto* run=&runs.back();
        auto at=std::find(run->slots.begin(),run->slots.end(),keys[n]);
        if(at==run->slots.end() && run->slots.size()==slots) {runs.push_back({n,0,{}});run=&runs.back();at=run->slots.end();}
        if(at==run->slots.end()) {run->slots.push_back(keys[n]);at=run->slots.end()-1;}
        triangles[n].info[3]=std::uint32_t(at-run->slots.begin());
        ++run->count;
    }

    auto& gs=context.gs;
    auto& device=context.device;
    Vulkan::BufferCreateInfo info{};info.domain=Vulkan::BufferDomain::LinkedDeviceHost;
    std::vector<Prepared> prepared(triangles.size());
    for(std::size_t n=0;n<triangles.size();++n) {
        const auto& size=rp.textures[keys[n].texture].info.sizes;
        if(!prepare(triangles[n],nativeSampleReach(pass.sampling_rate_y_log2),size.x,size.y,prepared[n])) {
            prepared[n]={};prepared[n].x[3]=prepared[n].y[3]=INT_MAX; // Covers nothing.
        }
    }
    info.size=prepared.size()*sizeof(Prepared);info.usage=VK_BUFFER_USAGE_STORAGE_BUFFER_BIT;
    const auto buffer=device.create_buffer(info,prepared.data());
    Uniforms uniforms{};
    uniforms.buffers[0]=frame.FBP*32u;uniforms.buffers[1]=frame.FBW;uniforms.buffers[2]=zbuf.ZBP*32u;uniforms.buffers[3]=frame.FBW;
    uniforms.memory[0]=gs.get_vram_size()/4u;uniforms.memory[1]=1u<<(pass.sampling_rate_x_log2+pass.sampling_rate_y_log2);
    uniforms.memory[2]=1;uniforms.memory[3]=1; // Reference planes present; a 24-bit depth buffer.
    auto* shader=program(device);
    gs.record_native_work([&](Vulkan::CommandBuffer& cmd) {
        cmd.set_program(shader);
        cmd.set_specialization_constant_mask(3);
        cmd.set_specialization_constant(0,uniforms.memory[1]);
        cmd.set_storage_buffer(0,0,gs.get_vram_buffer());
        cmd.set_storage_buffer(0,1,*buffer);
        for(std::size_t r=0;r<runs.size();++r) {
            const auto& run=runs[r];
            if(r)cmd.barrier(VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT,
                             VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,VK_ACCESS_2_SHADER_STORAGE_READ_BIT|VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT);
            Uniforms u=uniforms;std::uint32_t features=0; // As the shader's FEATURES.
            for(auto n=run.first;n<run.first+run.count;++n){
                const auto& info=triangles[n].info;
                if(info[0]&(flagSoft|flagDetail))features|=1;
                if(!(info[0]&flagColclamp) || (info[2]!=0 && info[2]!=0xFF000000u))features|=4;
            }
            u.run[0]=run.first;u.run[1]=run.count;
            // The run's own box.
            std::uint32_t x0=UINT32_MAX,y0=UINT32_MAX,x1=0,y1=0;
            for(auto n=run.first;n<run.first+run.count;++n) {
                const auto& tri=triangles[n];
                x0=std::min(x0,std::uint32_t(tri.x[3]));y0=std::min(y0,std::uint32_t(tri.y[3]));
                x1=std::max(x1,tri.z[3]&0xFFFFu);y1=std::max(y1,tri.z[3]>>16);
            }
            u.area[0]=x0;u.area[1]=y0;u.area[2]=x1-x0+1;u.area[3]=y1-y0+1;
            for(std::uint32_t s=0;s<slots;++s) {
                const auto& key=run.slots[std::min<std::size_t>(s,run.slots.size()-1)];
                const auto& texture=rp.textures[key.texture];
                const auto& region=texture.info.region;
                u.slots[s]={{texture.info.sizes.z,texture.info.sizes.w,texture.info.bias.x,texture.info.bias.y},
                            {texture.info.sizes.x,texture.info.sizes.y,key.clamp_s?1.0f:0.0f,key.clamp_t?1.0f:0.0f},
                            {region.x,region.y,region.z,region.w},
                            {texture.recolour.gain[0],texture.recolour.gain[1],texture.recolour.gain[2],1.0f},
                            {texture.recolour.offset[0],texture.recolour.offset[1],texture.recolour.offset[2],0.0f}};
                for(int k=0;k<3;++k)if(texture.recolour.gain[k]!=1.0f || texture.recolour.offset[k]!=0.0f)features|=2;
                const bool clamp=key.clamp_s || key.clamp_t;
                const auto sampler=key.linear?(clamp?Vulkan::StockSampler::LinearClamp:Vulkan::StockSampler::LinearWrap)
                                             :(clamp?Vulkan::StockSampler::NearestClamp:Vulkan::StockSampler::NearestWrap);
                cmd.set_texture(0,3+s,*texture.view,sampler);
            }
            *static_cast<Uniforms*>(cmd.allocate_constant_data(0,2,sizeof u))=u;
            cmd.set_specialization_constant(1,features);
            cmd.dispatch((u.area[2]+7)/8,(u.area[3]+7)/8,1);
        }
    });
    return true;
}
