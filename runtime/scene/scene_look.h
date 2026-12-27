// The numbers of the PC version's look (decomp/src/gfx/look.c) as shaders/scene_look.frag takes them, from the sprites that
// carry them: as the original renderer's pass (gs/gpu/native/look.cpp), whose `project` this is.
#pragma once
#include "scene/scene_step.h"
#include <span>

namespace scene {
struct LookView {float lens[4],depth[4];std::int32_t area[4];};
struct LookLight {float from[4],to[4],line[4],size[4];};
struct LookData {
    static constexpr unsigned most_views=2,most_lights=32;
    LookView views[most_views]{};LookLight lights[most_lights]{};
};
struct LookPush {std::uint32_t parts=0,view_count=0,light_count=0,veiled=0;float scale[2]{1,1};};
// False: nothing to draw.
bool lookOf(std::span<const Vertex> sprites,LookData& data,LookPush& push);
}
