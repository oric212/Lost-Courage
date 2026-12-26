// Draws a Step (scene_step.h) with the graphics card's rasterizer at any resolution (docs/renderer.md).
#pragma once
#include "scene/scene_step.h"
#include "device.hpp"
#include <set>
#include <unordered_map>

namespace scene {

class Renderer {
public:
    explicit Renderer(Vulkan::Device& device);
    // Keeps the step's new models, pictures and palettes. True when the reader is to send everything again (Reader::forget).
    bool take(const Step& step);
    // Makes the nth pipeline fights are drawn with (one a call, as each may take the driver long); false past the last.
    bool prepare(Vulkan::CommandBuffer& cmd,std::size_t n);
    std::vector<std::uint32_t> newWays() const; // Those drawn with that prepare does not know.
    // The game's 512 x 448 pixels become width x height; another size than before starts with empty buffers.
    void resize(unsigned width,unsigned height);
    // The picture at t between the step before (0) and `step` (1). Those before 1 leave the buffers that go from step to
    // step (the bloom's trail) as they were, unless it is the step's `last`.
    void draw(Vulkan::CommandBuffer& cmd,const Step& step,float t=1,bool last=false);
    // The buffer of the step's picture, as drawn by the last draw().
    const Vulkan::Image* picture() const {return picture_;}
    struct Counts {unsigned draws=0,passes=0,copies=0,marks=0;} counts; // Of the last picture.
    // For checks: the image of a buffer of the last step drawn, by its index.
    const Vulkan::Image* image(std::size_t buffer) const {return buffer<targets_.size() && targets_[buffer].image?targets_[buffer].image.get():nullptr;}
private:
    void drawAll(Vulkan::CommandBuffer& cmd,const Step& step,const std::vector<Quad>& constants,const std::vector<Vertex>& step_corners);
    struct Target {Vulkan::ImageHandle image;unsigned width=0,height=0;float sx=1,sy=1;bool screen=false;unsigned texels_x=0,texels_y=0;};
    struct Block {Vulkan::BufferHandle vertices,indices;std::size_t quads=0,index=0;};
    struct Kept {std::uint32_t block,quad,index,count;std::vector<Quad> quads;std::vector<std::uint32_t> indices;}; // The last two: for cut().
    Target& target(Vulkan::CommandBuffer& cmd,const Buffer& buffer,std::size_t index);
    const Vulkan::Buffer& upload(Vulkan::CommandBuffer& cmd,Vulkan::BufferHandle& buffer,const void* data,std::size_t bytes);

    Vulkan::Device& device_;
    Vulkan::Program *scene_,*marks_;
    std::array<Vulkan::SamplerHandle,16> samplers_;
    unsigned width_=0,height_=0;
    std::vector<Target> targets_;
    Vulkan::ImageHandle depth_,before_,blank_;
    std::vector<Vulkan::ImageHandle> kept_; // By buffer: what it held, while a picture in between is drawn.
    std::vector<Quad> constants_;std::vector<Vertex> corners_,all_;
    const Vulkan::Image* picture_=nullptr;
    std::set<std::uint32_t> ways_;
    std::vector<Block> blocks_;std::unordered_map<std::uint64_t,Kept> meshes_;
    struct Texture {Vulkan::ImageHandle image;bool indexed;};
    std::unordered_map<std::uint64_t,Texture> pictures_;std::size_t picture_bytes_=0;
    std::vector<std::uint32_t> palette_words_;std::unordered_map<std::uint64_t,std::uint32_t> palettes_;std::size_t palettes_sent_=0;
    Vulkan::BufferHandle constants_buffer_,states_buffer_,vertices_buffer_,palettes_buffer_;
};
}
