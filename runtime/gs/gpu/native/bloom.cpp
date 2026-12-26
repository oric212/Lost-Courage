// Native pass "bloom": the game's glow over the picture, drawn from its parameters. The C (decomp/src/gfx/bloom.c) knows
// that it draws a bloom, how strong and with how much of the last picture's glow; with PcSettings.isBloomNative it sends
// one sprite that carries this in its colour, in place of the forty that make it on the PS2: three smaller copies, ten
// blurs, the trail and the way back. paraLLEl-GS shaded all of them at every sample and made a texture of each step.
// Here six dispatches do it (shaders/bloom.comp). With super-sampling only; else the C sends the game's own
// sprites.
#include "gs/gpu/native/native_pass.h"
#include "gs/gpu/native/sample_grid.h"
#include "gs/gpu/native/shaders/bloom_spv.h"

namespace {
using namespace ParallelGS;
struct Push {std::uint32_t frame,width,plane,trail,level,trail_alpha,has_trail,keeps_trail;};
constexpr std::uint32_t bloomFix=0xB5; // The blend factor that marks the C's sprite.
}

// Its programs (also made when the passes start: gpu/pipeline_warmup.h).
void bloomPrepare(Vulkan::Device& device) {nativeComputeProgram(device,bloom_spv,2,sizeof(Push),0,0,2);}

bool bloomDraw(const RegisterState& registers) {
    const auto& prim=registers.prim.desc;
    const auto& ctx=registers.ctx[prim.CTXT];
    const auto& alpha=ctx.alpha.desc;
    return PRIMType(prim.PRIM)==PRIMType::Sprite && !prim.TME && prim.ABE && ctx.frame.desc.PSM==PSMCT32
        && alpha.A==0 && alpha.B==2 && alpha.C==2 && alpha.D==1 && alpha.FIX==bloomFix;
}

bool bloom(const NativeRenderPass& pass,NativeContext& context) {
    const auto& rp=pass.rp;
    if(!pass.sampling_rate_x_log2 || !nativeSampleGrid(pass.sampling_rate_x_log2,pass.sampling_rate_y_log2) || !pass.super_sample_reference)return false;
    if(rp.num_instances!=1 || rp.num_primitives!=1 || rp.num_textures!=0)return false;
    const auto& prim=pass.primitives[0];
    const auto& frame=rp.instances[0].fb.frame.desc;
    if(!(prim.state&(1u<<STATE_BIT_SPRITE)) || frame.PSM!=PSMCT32 || ((prim.alpha>>ALPHA_AFIX_OFFSET)&0xFFu)!=bloomFix)return false;
    if(!(rp.states[(prim.state>>STATE_INDEX_BIT_OFFSET)&((1u<<STATE_INDEX_BIT_COUNT)-1u)].blend_mode&BLEND_MODE_ABE_BIT))return false;
    if(prim.bb.x!=0 || prim.bb.y!=0 || prim.bb.z!=511 || prim.bb.w!=447)return false;

    // Red: the level; green: the last picture's share; blue: which trail (bit 0), whether it is used (1) and kept (2).
    const std::uint32_t rgba=pass.attributes[0].rgba,flags=(rgba>>16)&0xFFu;
    auto& gs=context.gs;
    const Push push{frame.FBP*32u,frame.FBW,gs.get_vram_size()/4u,(flags&1u)?0x3F80u:0x3F40u,rgba&0xFFu,(rgba>>8)&0xFFu,(flags>>1)&1u,(flags>>2)&1u};
    auto* program=nativeComputeProgram(context.device,bloom_spv,2,sizeof push,0,0,2); // As bloomPrepare.
    const auto& pictures=context.scratch((40960u+65536u)*4u);
    gs.record_native_work([&](Vulkan::CommandBuffer& cmd) {
        cmd.set_program(program);
        cmd.set_storage_buffer(0,0,gs.get_vram_buffer());
        cmd.set_storage_buffer(0,1,pictures);
        cmd.push_constants(&push,0,sizeof push);
        cmd.set_specialization_constant_mask(3);
        cmd.set_specialization_constant(0,1u<<(pass.sampling_rate_x_log2+pass.sampling_rate_y_log2));
        constexpr std::uint32_t groups[6][2]={{16,16},{8,8},{8,8},{16,16},{32,32},{64,56}};
        for(std::uint32_t step=0;step<6;++step) {
            if(step)cmd.barrier(VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT,
                                VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,VK_ACCESS_2_SHADER_STORAGE_READ_BIT|VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT);
            cmd.set_specialization_constant(1,step);
            cmd.dispatch(groups[step][0],groups[step][1],1);
        }
    });
    return true;
}
