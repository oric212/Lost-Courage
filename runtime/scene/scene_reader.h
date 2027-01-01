// Reads the game's drawing list into a Step (scene_step.h). Follows GS memory and registers with the texture names'
// copy (gs/textures/gs_texture_names.h), which also draws the fighters' lit palettes.
#pragma once
#include "gs/textures/gs_texture_names.h"
#include "scene/scene_step.h"
#include "vu/vif1.h"
#include "vu/vif1_blend.h"
#include <bit>
#include <cstring>
#include <functional>
#include <optional>
#include <span>
#include <unordered_map>
#include <unordered_set>

namespace scene {

class Reader {
public:
    Reader() {names_.count_drawn=false;} // Asked for by draw (Reader::texture): the log's own naming of each was up to a quarter of the reading.
    // GS data that does not come with a list (loads, on the other paths): registers and memory are followed.
    void gif(std::span<const std::uint8_t> data);
    // The state a list starts from, in place of having followed everything before (checks; continueFrom in a running game).
    void start(std::span<const std::uint32_t> gs_memory,const std::array<std::uint64_t,0x64>& registers,const Vif1& vif);
    void follow(const Vif1& vif);                      // The vector unit as the next list finds it.
    void begin(unsigned forget=0);                     // A new step; `forget`: what Renderer::take asked for (Step::fresh).
    // One transfer to VIF1 of the step. `before`: the same list with what moves where the step before had it (blendVif1 at
    // 0); the step then has both.
    void list(std::span<const std::uint32_t> words,std::span<const std::uint32_t> before={});
    // The same in two parts: the list alone, and once it is known what differs in the step before (null: nothing is moved), its
    // older values. So the lists are paired while the newer one is read.
    void listFirst(std::span<const std::uint32_t> words);
    void listBefore(const Vif1Overlay* before);
    Step take();                                       // The step read since begin().
    // For the check against the vector unit: each batch of model vertices as it is read; `start` counts the unit's starts.
    struct Batch {Program program;const Quad* constants;const Quad* vertices;unsigned count;unsigned start;std::uint64_t tex0[2],held[2];}; // tex0: by list, all ones without a texture; held: the registers before the batch.
    std::function<void(const Batch&)> on_batch;
    // Online: the other player's view mark (GsCommandSink::hidden_view; 0: none), whose drawing is left out.
    unsigned hidden_view=0;
    bool match_lit=false; // With an HD texture pack: Step::lit is filled.
    GsTextureNames& names() {return names_;}
    void sendAgain() {meshes_.clear();pictures_.clear();palettes_.clear();lit_.clear();} // What the renderer has comes once more; also inside a step.
private:
    void read(std::span<const std::uint32_t> words);
    std::uint64_t shownScissor(std::uint64_t scissor) const;
    // Where a register's older value stands, and how: as the newer one, 64 bits, or packed as colour, ST with Q, XYZF or XYZ.
    enum class Form : std::uint8_t {Same,Long,Colour,Place,Fogged,Plain};
    struct Source {Form form=Form::Same;const std::uint8_t* at=nullptr;};
    // What makes the older vertices and constants, in the order of the list: noted while it is read (listFirst) and done
    // in listBefore, or done at once.
    struct Older {
        enum Kind : std::uint8_t {Register,Offset,Corner,Shape,Keep,Unpack,Start,Constants} kind;
        Form form=Form::Same;std::uint8_t a=0,b=0; // Register: which. Corner: its place, whether with fog. Shape: Draw::Kind, whether a flat line. Unpack: to, count.
        std::uint32_t prim=0;std::uint64_t value=0;  // value: or the byte of the list it stands at. prim, Constants: how many.
    };
    void older(Older o,Source from);
    void older(Older o) {older(o,Source{});} // Not a default argument: GCC does not take one of a class inside this one.
    void apply(const Older& o,std::ptrdiff_t past);
    void reg(unsigned r,std::uint64_t value,Source from);
    void reg(unsigned r,std::uint64_t value) {reg(r,value,Source{});}
    void packet(const std::uint8_t* data,std::size_t quads);
    void vertex(unsigned r,std::uint64_t value,Source from);
    void program(std::uint32_t at,const std::uint32_t* words,unsigned instructions);
    void startModel();
    void batch(unsigned top);
    void endModel();
    std::uint32_t state(unsigned prim,bool models);
    std::uint32_t keep(const State& s); // Its place in Step::states.
    bool ink(const State& s,std::int32_t edges);
    std::int32_t texture(State& s);
    std::optional<TextureColours> colours(const State& s,std::uint64_t picture,const std::vector<std::uint8_t>* indices); // indices: null when they are to be read.
    std::int32_t buffer(const State& s,bool models,int reduced=-1,unsigned finer_x=1,unsigned finer_y=1); // reduced -1: as what is there; 2: a sharp copy.
    void unknown(const std::string& what) {++step_.unknown[what];}
    std::uint32_t constant(unsigned word) const {std::uint32_t v;std::memcpy(&v,reinterpret_cast<const std::uint8_t*>(model_constants_.data())+word*4,4);return v;}

    std::array<std::size_t,3> step_size_{}; // The last step's vertices, draws and constants.
    Step step_;bool in_step_=false; // Outside a step only GS memory and the registers are followed.
    GsTextureNames names_;
    std::array<std::uint64_t,0x64> regs_{};
    float q_=1.0f;
    bool moves_=false; // The step has older values.
    std::ptrdiff_t past_=0; // Bytes from the list being read to the one with the older values (0: none).
    const std::uint8_t* data_from_=nullptr;bool later_=false;std::vector<Older> olders_; // The list (or packet) being read; whether its older values come later.
    std::uint64_t offset_before_=0,offset_noted_=0;
    std::array<std::uint64_t,4> regs_before_{};float q_before_=1.0f; // RGBAQ, ST and UV.
    unsigned image_left_=0; // Quads of IMAGE data still to come.
    // The vector unit's memory and VIF1's registers.
    alignas(16) std::array<std::uint8_t,16384> data_{};
    std::array<Quad,most_constants> data_before_{}; // Its first values alone: nothing else is kept with older ones.
    std::uint32_t cycle_=0x101,base_=0,ofst_=0,tops_=0;bool dbf_=false;
    Program program_=Program::None;bool head_=false; // head_: the next start only takes a model's first tag.
    std::uint32_t at_=0;unsigned starts_=0;
    // The vertices since PRIM.
    std::array<Vertex,3> queue_{},queue_before_{};unsigned queued_=0;
    std::uint32_t open_state_=~0u;bool state_changed_=true;
    std::int32_t ink_buffer_=-1;std::uint32_t ink_state_=0; // The outline's edge buffer in this step, and the state it is drawn with here.
    // The model being read: its batches in runs of one state.
    struct Run {std::uint32_t state[2];std::vector<std::pair<std::uint32_t,std::uint32_t>> batches;}; // batches: first vertex, count.
    std::vector<Run> runs_;std::vector<Quad> quads_;
    std::array<Quad,most_constants> model_constants_{},model_constants_before_{}; // The unit's first values as the model's program started.
    std::uint32_t constants_=0;std::uint32_t name_=0;std::uint32_t model_at_=0;
    std::vector<Buffer> buffers_; // Kept from step to step: a step reads the one before.
    std::vector<unsigned> buffer_step_;unsigned steps_=0,buffers_made_=0; // By buffer: the last step that drew into it.
    std::array<std::int32_t,512> page_{}; // The buffer last drawn into each page of GS memory (-1: uploaded data).
    struct Into {std::uint64_t frame=0,scissor=0;bool models=false;std::int32_t found=-1;} into_; // buffer()'s last.
    std::unordered_set<std::uint64_t> meshes_,pictures_,palettes_,lit_;
    struct Cell {std::uint16_t index;std::uint8_t cell;std::uint32_t pixels;}; // How many pixels of a TextureColours cell have an index.
    std::unordered_map<std::uint64_t,std::vector<Cell>> cells_; // By picture; at most 4096.
};
}
