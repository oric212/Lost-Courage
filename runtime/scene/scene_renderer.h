// Draws a Step (scene_step.h) with the graphics card's rasterizer at any resolution (docs/renderer.md).
#pragma once
#include "scene/effect_textures.h"
#include "scene/scene_step.h"
#include "gs/gpu/hd_texture_pack.h"
#include "device.hpp"
#include <map>
#include <memory>
#include <set>
#include <unordered_map>
#include <unordered_set>

namespace scene {

// Device's, but they throw where the card has no room: the original renderer then takes over (scene_live.cpp).
Vulkan::ImageHandle makeImage(Vulkan::Device& device,const Vulkan::ImageCreateInfo& info,const Vulkan::ImageInitialData* data=nullptr);
Vulkan::BufferHandle makeBuffer(Vulkan::Device& device,const Vulkan::BufferCreateInfo& info);
// Commands being recorded. Thrown out of, they are given back unused: the device waits at its next frame for all it has handed out.
class Recording {
public:
    explicit Recording(Vulkan::Device& device):device_(device),cmd_(device.request_command_buffer()) {}
    ~Recording() {if(cmd_)device_.submit_discard(cmd_);}
    Recording(const Recording&)=delete;Recording& operator=(const Recording&)=delete;
    void submit(Vulkan::Fence* fence=nullptr) {auto cmd=std::move(cmd_);cmd_.reset();device_.submit(cmd,fence);}
    Vulkan::CommandBuffer& operator*() {return *cmd_;}
    Vulkan::CommandBuffer* operator->() {return cmd_.get();}
private:
    Vulkan::Device& device_;Vulkan::CommandBufferHandle cmd_;
};

class Renderer {
public:
    explicit Renderer(Vulkan::Device& device);
    // Keeps the step's new models, pictures and palettes. Returns the kinds (Step::Kind) there is too much of: for the reader's
    // next Reader::begin. Until that step comes (Step::fresh) they are kept, as the steps between rely on them.
    unsigned take(const Step& step);
    // Makes the nth pipeline fights are drawn with (one a call, as each may take the driver long); false past the last.
    bool prepare(Vulkan::CommandBuffer& cmd,std::size_t n);
    std::vector<std::uint32_t> newWays() const; // Those drawn with that prepare does not know.
    // The game's 512 x 448 pixels become width x height; another size than before starts with empty buffers.
    void resize(unsigned width,unsigned height);
    // Makes one image a call for a resize() to come, of those that the present size has drawn into; true when all are there. The size left
    // behind stays ready too. Two sizes at most beside the present one (one on a small card), the longest unused goes first.
    bool prepareSize(unsigned width,unsigned height);
    // The picture at t between the step before (0) and `step` (1). Those before 1 leave the buffers that go from step to
    // step (the bloom's trail) as they were, unless it is the step's `last`.
    void draw(Vulkan::CommandBuffer& cmd,const Step& step,float t=1,bool last=false);
    // The buffer of the step's picture, as drawn by the last draw().
    const Vulkan::Image* picture() const {return picture_;}
    std::shared_ptr<HdTexturePack> pack; // HD textures; null: the game's own.
    unsigned smoke=3; // Smoke and dust (BT2_SMOKE): 1 soft where it meets the scene, 2 finer detail; 0 as the game draws it.
    bool two_tone=false,edge_light=false; // The fighters' shading in two tones, a thin light along their edges (shaders/scene.frag).
    bool smooth_effects=false; // Beams, blasts and the like from larger pictures (scene/effect_textures.h).
    std::string effectsSummary() {return effects_?effects_->summary():std::string();}
    bool smooth=true,fine_edges=false; // Smooth edges (shaders/smooth.frag); fine_edges: its `fine`.
    struct Counts {unsigned draws=0,passes=0,copies=0,marks=0;} counts; // Of the last picture.
    // For checks: with it, when the card had finished each pass of a picture, and what it was (BT2_SCENE_PASSES, scene_check.cpp).
    std::vector<std::pair<std::string,Vulkan::QueryPoolHandle>>* passed=nullptr;
    // For checks: the image of a buffer of the last step drawn, by its index.
    const Vulkan::Image* image(std::size_t buffer) const {return buffer<targets_.size() && targets_[buffer].image?targets_[buffer].image.get():nullptr;}
private:
    void takePictures(const Step& step);
    void findHd(const Step& step);
    bool isEffect(const Step& step,const Draw& draw) const;
    bool enlargeEffects(const Step& step);
    void note(Vulkan::CommandBuffer& cmd,const std::string& what) {if(passed)passed->emplace_back(what,cmd.write_timestamp(VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT));}
    void look(Vulkan::CommandBuffer& cmd,const Step& step,const Draw& draw,const std::vector<Vertex>& corners,bool veiled);
    bool fades(const Step& step,const Draw& draw,const std::vector<Quad>& constants) const;
    void drawAll(Vulkan::CommandBuffer& cmd,const Step& step,const std::vector<Quad>& constants,const std::vector<Vertex>& step_corners);
    struct Target {Vulkan::ImageHandle image;unsigned width=0,height=0;float sx=1,sy=1;bool screen=false;unsigned texels_x=0,texels_y=0,number=0,finer_x=1,finer_y=1;}; // finer: 0 for one of the game's own size.
    struct Block {Vulkan::BufferHandle vertices,indices;std::size_t quads=0,index=0;};
    struct Kept {std::uint32_t block,quad,index,count;std::vector<Quad> quads;std::vector<std::uint32_t> indices;bool thin=false;std::array<Quad,2> around{};}; // quads, indices and around: for cut().
    // The images of a size that is not drawn at now; `spare`: of buffers, with nothing in them that counts.
    struct Size {unsigned width=0,height=0;Vulkan::ImageHandle depth,before,behind,veil;std::vector<Vulkan::ImageHandle> spare;};
    Vulkan::ImageHandle screenImage(unsigned width,unsigned height,VkFormat format,VkImageUsageFlags usage);
    Vulkan::ImageHandle bufferImage(unsigned width,unsigned height);
    Target& target(Vulkan::CommandBuffer& cmd,const Buffer& buffer,std::size_t index);
    void tightenOutlines(const Step& step);
    bool squeezed(const Step& step,const Draw& d);
    const Vulkan::Buffer& upload(Vulkan::CommandBuffer& cmd,Vulkan::BufferHandle& buffer,const void* data,std::size_t bytes);

    Vulkan::Device& device_;
    Vulkan::Program *scene_,*marks_,*smooth_,*look_;
    std::array<Vulkan::SamplerHandle,16> samplers_;
    unsigned width_=0,height_=0;
    std::vector<Target> targets_,former_; // former_: from before the last resize, until each is drawn into again.
    Vulkan::ImageHandle depth_,before_,behind_,blank_,grain_,light_colours_,closed_,most_,away_; // The last four: look()'s.
    std::vector<Size> sizes_;std::size_t most_sizes_=2; // The last used at the end.
    std::vector<Vulkan::ImageHandle> spare_; // Of the present size (Size::spare).
    Vulkan::ImageHandle veil_; // How much of the scene shows through its smoke, for look().
    Vulkan::BufferHandle look_buffer_;
    std::vector<Vulkan::ImageHandle> kept_; // By buffer: what it held, while a picture in between is drawn.
    std::vector<Quad> constants_;std::vector<Vertex> corners_,all_;
    const Vulkan::Image* picture_=nullptr;
    std::set<std::uint32_t> ways_;
    std::vector<Block> blocks_;std::unordered_map<std::uint64_t,Kept> meshes_;
    struct Texture {Vulkan::ImageHandle image;bool indexed;bool thin=false;std::array<float,4> tones{};bool holes=false;}; // tones: twoTones; none: 0. holes: cut out in places.
    std::unordered_map<std::uint64_t,Texture> pictures_;std::size_t picture_bytes_=0;
    // The pack's picture for each of the step's textures (null: none), and its colours' change to the game's.
    struct Hd {Vulkan::ImageHandle image;bool loading=false,recoloured=false;TextureColours::Fit fit;};std::vector<Hd> hd_;
    struct LitChoice {TextureColours colours;bool chosen=false;std::optional<HdTexturePack::Key> key;TextureColours::Fit fit;};
    std::map<std::pair<std::uint64_t,std::uint64_t>,LitChoice> lit_; // By picture and palette.
    // By the picture: the effects' larger ones (null: being made), and the small ones as they came, from which they are made.
    std::unique_ptr<EffectTextures> effects_;std::unordered_map<std::uint64_t,Vulkan::ImageHandle> large_;std::unordered_map<std::uint64_t,EffectTextures::Picture> small_;
    std::unordered_map<std::uint64_t,unsigned> palettes_of_; // By the picture's name, those enlarged.
    std::unordered_set<std::uint64_t> filled_; // Names of which one was no light (EffectTextures::fades): the sea's waves fade away in some of its palettes.
    std::size_t large_bytes_=0;bool effects_ready_=false; // Ready: small_ has all that the reader does not send again.
    std::vector<std::uint32_t> palette_words_;std::unordered_map<std::uint64_t,std::uint32_t> palettes_;std::unordered_set<std::uint64_t> thin_palettes_; // thin: no alpha above 0x80.
    std::size_t palettes_sent_=0;
    unsigned asked_=0; // Asked for by take(), not yet come.
    std::size_t most_blocks_=16,most_picture_bytes_=std::size_t(1)<<30,most_palettes_=4096;
    Vulkan::BufferHandle constants_buffer_,states_buffer_,vertices_buffer_,palettes_buffer_;
};
}
