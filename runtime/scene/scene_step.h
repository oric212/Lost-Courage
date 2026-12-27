// One step of a fight as the renderer of our own draws it (docs/renderer.md): the game's drawing list read once into
// draws, each with the GS state it is drawn with, models as mesh and constants, everything else as triangles.
#pragma once
#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <vector>
#include "gs/textures/texture_colours.h"

namespace scene {

using Quad=std::array<float,4>;

// The game's programs for the vector unit (decomp/src/gfx/draw_prog.c).
enum class Program : std::uint8_t {None,Fighter,Over,PlainA,PlainB,Still,StillMtx,Shadow,Stage,Moving};
constexpr unsigned constant_quads[]={0,34,34,19,19,12,16,17,13,18}; // By program: the values at the start of the unit's memory.
constexpr unsigned most_constants=34;
constexpr unsigned vertexQuads(Program p) {return p==Program::Shadow?4:3;}

// The GS registers a draw depends on, of the context it draws with.
struct State {
    std::uint64_t frame=0,zbuf=0,alpha=0,test=0,tex0=0,tex1=0,clamp=0,offset=0,scissor=0,texa=0;
    std::uint32_t prim=0; // PRIM's 11 bits, with PRMODE's in place of them where PRMODECONT says so.
    std::uint32_t fog=0;
    std::uint8_t fba=0,colclamp=1,pabe=0;
    std::int32_t texture=-1; // Step::textures; no_texture: nothing is drawn with it.
    static constexpr std::int32_t no_texture=-2;
    bool operator==(const State&) const=default;
    unsigned frameBase() const {return unsigned(frame&0x1FF);}
    unsigned frameWidth() const {return unsigned((frame>>16)&0x3F);}
    unsigned frameFormat() const {return unsigned((frame>>24)&0x3F);}
    std::uint32_t frameMask() const {return std::uint32_t(frame>>32);}
    bool textured() const {return (prim>>4)&1;}
    bool blended() const {return (prim>>6)&1;}
};

// What a draw reads: a texture of GS memory by its content, or a buffer drawn before.
struct TextureUse {
    std::uint64_t key=0;      // Of the picture (with its palette when `palette` is 0).
    std::uint64_t palette=0;  // The palette's hash when it is applied while drawing; 0: colours are in the picture.
    // Its name in an HD texture pack (GsTextureNames::Name); `name_unsure`: its palette is not known, so it is not looked for.
    std::uint64_t name=0,name_palette=0,name_used=0;std::uint32_t name_format=0;bool name_palettes=false,name_unsure=false;
    std::int32_t buffer=-1;   // Step::buffers; depth_buffer: the depth of the picture being drawn.
    static constexpr std::int32_t depth_buffer=-2;
    std::uint16_t width=0,height=0;
    bool operator==(const TextureUse&) const=default;
};
struct Picture {std::uint64_t key;std::uint16_t width,height;bool indexed;std::vector<std::uint32_t> colours;std::vector<std::uint8_t> indices;};
struct Palette {std::uint64_t key;std::array<std::uint32_t,256> colours;};
struct Lit {std::uint64_t picture,palette;TextureColours colours;}; // A picture's colours under a palette the game drew: the pack's nearest is chosen by them.

// A buffer drawn into. The same place in GS memory is two buffers when the game first puts a picture made smaller there
// (`reduced`, the blur's): that one is kept at the game's resolution, as the size of its pixels is the blur.
struct Buffer {
    unsigned base=0,width=0,format=0; // FRAME's FBP, FBW, PSM.
    bool reduced=false;
    unsigned finer_x=1,finer_y=1;     // How much smaller a sharp copy (decomp's PC_SHARP_COPY) is: made as much finer, it keeps the picture's pixels.
    unsigned rows=0;                  // The highest row drawn, plus one.
    bool models=false;                // Models are drawn into it (the screen's, a shadow map).
    unsigned number=0;                // Tells it from the one that had its place in Step::buffers before; 0: the place is empty.
};

struct Vertex {float x,y;std::uint32_t z,rgba;float s,t,q,fog;}; // x and y in GS pixels, the offset taken off.

struct Draw {
    // DepthToAlpha: the game copies the middle byte of the depth into the picture's alpha (gfx/depth_alpha.c).
    // Ink: the fighters' outline into the picture's alpha, from the numbers of their parts. The game finds the edges in a
    // buffer of their own and copies it three times, whole pixels apart: at a higher resolution lines with gaps.
    // Look: the PC version's light, shadows and colours (decomp/src/gfx/look.c): three vertices a sprite, the first two its
    // corners, which hold numbers in place of texture coordinates and colours.
    enum Kind : std::uint8_t {Triangles,Model,DepthToAlpha,Ink,Look} kind=Triangles;
    static constexpr std::uint64_t look_alpha=0x800000B7A9ull; // look.c's LOOK_ALPHA.
    static constexpr std::uint32_t look_view=1,look_light=2;   // The sprites' depth.
    Program program=Program::None;
    std::uint8_t list=0;            // The second picture over the same vertices (Fighter, Over).
    std::int32_t buffer=0;          // Step::buffers.
    std::uint32_t state=0;          // Step::states.
    std::uint32_t first=0,count=0;  // Vertices of Step::vertices (three a triangle), or batches of Step::batches.
    std::uint32_t constants=0;      // The first quad of Step::constants.
    std::uint64_t mesh=0;           // A model's vertices, by content.
    float half[2]{0.5f,0.5f};       // Where in a texel a buffer or picture is read for a pixel at a whole position (sprites: 0 or 0.5); matters where not smoothed.
    bool upright=false;             // Rectangles, or halves of them: read only as far as the game's own pixels read (shaders/scene.vert).
    std::uint32_t name=0;           // Step::names, what the C calls it (0: nothing).
    std::uint32_t at=0;             // The word of the list it comes from.
};

struct Mesh {std::uint64_t key;Program program;std::vector<Quad> quads;std::vector<std::uint32_t> indices;};

struct Step {
    std::vector<Draw> draws;
    std::vector<State> states;
    std::vector<TextureUse> textures;
    std::vector<Buffer> buffers;
    std::vector<Vertex> vertices;
    std::vector<Quad> constants;
    // The same places as they were in the step before (Reader::list with the older values); empty: nothing to move from.
    std::vector<Vertex> vertices_before;std::vector<Quad> constants_before;
    std::vector<std::array<std::uint32_t,4>> names{{}};
    std::uint32_t shot=0;            // draw_prog.c: which camera drew the stage, and whether it cut.
    // First seen in this step: the renderer keeps them. `fresh`: kinds the reader has forgotten before it, so that the step brings
    // all it draws with of those, and the renderer lets go of what it had.
    enum Kind : unsigned {Models=1,Pictures=2,Palettes=4};unsigned fresh=0;
    std::vector<Mesh> meshes;std::vector<Picture> pictures;std::vector<Palette> palettes;std::vector<Lit> lit;
    std::map<std::string,unsigned> unknown; // What the renderer cannot draw yet, by name: with any, the picture is the original renderer's.
    std::map<std::string,unsigned> missing; // Textures drawn with before the game sent them, by name: nothing is drawn (Reader::texture).
    bool empty() const {return draws.empty();}
};

// A model's vertex as its program puts it out, for the check against the vector unit; shaders/scene.vert does the same.
// The vertices and constants at t between the step before (0) and this one (1).
void between(const Step& step,float t,std::vector<Quad>& constants,std::vector<Vertex>& vertices);

struct Placed {float x,y,z,w;float s,t,q;std::array<float,4> colour;bool outside=false;}; // outside: triangles with this vertex are not drawn.
Placed place(Program program,unsigned list,const Quad* constants,const Quad* vertex);
constexpr bool clips(Program p) {return p==Program::Still || p==Program::StillMtx || p==Program::Shadow;}
// The triangles of a model of theirs with a corner outside the unit's box, as they are drawn: corners of the chip's 4096 x 4096.
// `around`: the lowest and highest of its places (around()), which tell of most models at once that none is.
std::array<Quad,2> around(Program program,const std::vector<Quad>& quads);
void cut(Program program,const Quad* constants,const std::vector<Quad>& quads,const std::vector<std::uint32_t>& indices,std::vector<Vertex>& out,const std::array<Quad,2>* around=nullptr);
}
