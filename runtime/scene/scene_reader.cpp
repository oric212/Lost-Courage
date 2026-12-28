#include "scene/scene_reader.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <stdexcept>
#define XXH_INLINE_ALL
#include <xxhash.h>

namespace scene {
namespace {
constexpr unsigned word_mask=0x3FF;
// The programs by the hash of the first commands that load them (decomp/src/gfx/draw_prog.c, gProg*).
struct Known {std::uint64_t hash;Program program;};
constexpr Known known_programs[]={
    {0x441b223a245684b2ull,Program::Fighter},
    {0x570c0b7846a52b76ull,Program::Over},
    {0x7af1c0fb8774e3d5ull,Program::PlainA},
    {0x99afc0a5b212de75ull,Program::PlainB},
    {0xec0453f01096484full,Program::Still},
    {0x9028b5a271a9a70cull,Program::StillMtx},
    {0x4b84eaf4c199d352ull,Program::Shadow},
    {0xa37100306b04782aull,Program::Stage},
    {0x935107989cd1f7e1ull,Program::Moving},
};
std::uint32_t pageHeight(unsigned psm) {return (psm&0xF)==0x02 || (psm&0xF)==0x0A?64u:32u;}
std::uint32_t readWord(const std::uint8_t* p) {std::uint32_t v;std::memcpy(&v,p,4);return v;}
std::uint64_t readLong(const std::uint8_t* p) {std::uint64_t v;std::memcpy(&v,p,8);return v;}
float asFloat(std::uint32_t v) {float f;std::memcpy(&f,&v,4);return f;}
std::uint64_t mixed(std::uint64_t h,std::uint64_t v) {h=(h^v)*0x9E3779B97F4A7C15ull;return h^(h>>29);}
// Whether it is new to the set. Looked for first: the set's own insert allocates before it looks, and nearly all are known.
bool isNew(std::unordered_set<std::uint64_t>& all,std::uint64_t key) {return !all.contains(key) && all.insert(key).second;}
std::string hex(std::uint64_t v) {char t[24];std::snprintf(t,sizeof t,"%llx",static_cast<unsigned long long>(v));return t;}
}

void Reader::start(std::span<const std::uint32_t> gs_memory,const std::array<std::uint64_t,0x64>& registers,const Vif1& vif) {
    std::copy(gs_memory.begin(),gs_memory.end(),names_.memory().begin());
    // The registers go in without what writing them starts (a transfer, a palette's load, a vertex).
    for(unsigned r=0;r<0x64;++r) {
        regs_[r]=registers[r];
        if(r!=0x53 && r!=0x04 && r!=0x05 && r!=0x0C && r!=0x0D)names_.reg(r,(r==0x06 || r==0x07)?registers[r]&~(7ull<<61):registers[r]);
    }
    follow(vif);
    page_.fill(-1);into_={};
}

void Reader::follow(const Vif1& vif) {
    data_=vif.vu.data;std::memcpy(data_before_.data(),data_.data(),sizeof data_before_);cycle_=vif.r.cycle;base_=vif.r.base;ofst_=vif.r.ofst;tops_=vif.r.tops;dbf_=vif.r.dbf;
}

void Reader::begin(unsigned forget) {
    // A buffer of which no page is left, and not drawn into for ten seconds, is gone.
    if(++steps_%64==0)for(std::size_t k=0;k<buffers_.size();++k)
        if(buffers_[k].number && steps_-buffer_step_[k]>300 && std::find(page_.begin(),page_.end(),std::int32_t(k))==page_.end())buffers_[k]={~0u};
    if(forget&Step::Models)meshes_.clear();
    if(forget&Step::Pictures)pictures_.clear();
    if(forget&Step::Palettes) {palettes_.clear();lit_.clear();}
    // Room for as much as the step before had: grown bit by bit, its arrays were copied several times.
    const auto vertices=step_size_[0]+step_size_[0]/8,draws=step_size_[1]+step_size_[1]/8,constants=step_size_[2]+step_size_[2]/8;
    step_={};step_.vertices.reserve(vertices);step_.vertices_before.reserve(vertices);step_.draws.reserve(draws);step_.constants.reserve(constants);step_.constants_before.reserve(constants);in_step_=true;moves_=false;later_=false;queued_=0;state_changed_=true;open_state_=~0u;runs_.clear();ink_buffer_=-1;
    step_.fresh=forget;into_={}; // into_: so that each step notes the buffers it draws into.
}

namespace {
bool nothingShown(std::uint64_t scissor) {return (scissor&0x7FF)>((scissor>>16)&0x7FF);}
}

Step Reader::take() {
    endModel();in_step_=false;
    if(hidden_view)std::erase_if(step_.draws,[&](const Draw& d) {return nothingShown(step_.states[d.state].scissor);});
    step_.buffers=buffers_;
    step_size_={step_.vertices.size(),step_.draws.size(),step_.constants.size()};
    if(!moves_) {step_.vertices_before.clear();step_.constants_before.clear();}
    return std::move(step_);
}

namespace {
// A packed quadword's values as the registers take them.
std::uint64_t colour(std::uint64_t l,std::uint64_t h,float q) {return (l&0xFF)|((l>>24)&0xFF00)|((h&0xFF)<<16)|(((h>>32)&0xFF)<<24)|(std::uint64_t(std::bit_cast<std::uint32_t>(q))<<32);}
std::uint64_t fogged(std::uint64_t l,std::uint64_t h) {return (l&0xFFFF)|(((l>>32)&0xFFFF)<<16)|(((h>>4)&0xFFFFFF)<<32)|(((h>>36)&0xFF)<<56);}
std::uint64_t plain(std::uint64_t l,std::uint64_t h) {return (l&0xFFFF)|(((l>>32)&0xFFFF)<<16)|((h&0xFFFFFFFF)<<32);}

Vertex corner(std::uint32_t prim,bool fogged,std::uint64_t offset,std::uint64_t value,std::uint64_t rgbaq,std::uint64_t st,std::uint64_t uv) {
    Vertex v{};
    v.x=float(int(value&0xFFFF)-int(offset&0xFFFF))/16.0f;v.y=float(int((value>>16)&0xFFFF)-int((offset>>32)&0xFFFF))/16.0f;
    v.z=fogged?std::uint32_t(value>>32)&0xFFFFFFu:std::uint32_t(value>>32);v.fog=fogged?float(value>>56):255.0f;
    v.rgba=std::uint32_t(rgbaq);
    if((prim>>8)&1) {v.s=float(uv&0x3FFF)/16.0f;v.t=float((uv>>16)&0x3FFF)/16.0f;v.q=1;} // FST: in texels.
    else {v.s=asFloat(std::uint32_t(st));v.t=asFloat(std::uint32_t(st>>32));v.q=asFloat(std::uint32_t(rgbaq>>32));}
    return v;
}
// The triangles of a primitive. flat: a line that is longer across than down.
void shape(std::vector<Vertex>& all,Draw::Kind kind,std::uint32_t prim,Vertex a,Vertex b,Vertex c,bool flat) {
    const unsigned type=prim&7;
    const auto rectangle=[&](Vertex from,Vertex upto) { // Corners; colour, depth and Q are the second one's.
        from.rgba=upto.rgba;from.z=upto.z;from.q=upto.q;from.fog=upto.fog;
        Vertex d=from,e=from;d.x=upto.x;d.s=upto.s;e.y=upto.y;e.t=upto.t;
        all.insert(all.end(),{from,d,e,e,d,upto});
    };
    if(kind==Draw::DepthToAlpha) {a.x=a.y=0;b.x=512;b.y=448;} // The game's strips reach, as halves of 32-bit pixels, the whole picture: drawn once as such.
    if(kind==Draw::Look)all.insert(all.end(),{a,b,b});
    else if(type==6)rectangle(a,b);
    else if(type==0) {b=a;b.x+=1;b.y+=1;rectangle(a,b);}
    else if(type==1 || type==2) { // A line is one of the game's pixels wide, across its longer direction.
        if(!((prim>>3)&1))a.rgba=b.rgba;
        // Its pixels are those nearest to it: half a pixel to each side.
        if(flat) {a.y-=0.5f;b.y-=0.5f;} else {a.x-=0.5f;b.x-=0.5f;}
        Vertex d=a,e=b;
        if(flat) {d.y+=1;e.y+=1;} else {d.x+=1;e.x+=1;}
        all.insert(all.end(),{a,b,d,d,b,e});
    } else {
        if(!((prim>>3)&1))a.rgba=b.rgba=c.rgba; // Flat: the last vertex's.
        all.insert(all.end(),{a,b,c});
    }
}
// What the next primitive of a strip or fan keeps.
void keepCorners(std::array<Vertex,3>& k,unsigned type) {
    if(type==2)k[0]=k[1]; else if(type==4) {k[0]=k[1];k[1]=k[2];} else if(type==5)k[1]=k[2];
}
}

void Reader::older(Older o,Source from) {
    if(from.form!=Form::Same) {o.form=from.form;o.value=std::uint64_t(from.at-data_from_);}
    if(later_)olders_.push_back(o);else apply(o,past_);
}

void Reader::apply(const Older& o,std::ptrdiff_t past) {
    std::uint64_t value=o.value;
    if(o.form!=Form::Same) {
        const auto* const at=data_from_+o.value+past;
        value=readLong(at);
        if(o.form!=Form::Long) {
            const auto high=readLong(at+8);
            if(o.form==Form::Colour)value=colour(value,high,q_before_);
            else if(o.form==Form::Fogged)value=fogged(value,high);
            else if(o.form==Form::Plain)value=plain(value,high);
            else q_before_=asFloat(std::uint32_t(high));
        }
    }
    auto& k=queue_before_;
    switch(o.kind) {
    case Older::Register:regs_before_[o.a]=value;break;
    case Older::Offset:offset_before_=value;break;
    case Older::Corner:k[o.a]=corner(o.prim,o.b,offset_before_,value,regs_before_[1],regs_before_[2],regs_before_[3]);break;
    case Older::Shape:shape(step_.vertices_before,Draw::Kind(o.a),o.prim,k[0],k[1],k[2],o.b);break;
    case Older::Keep:keepCorners(k,o.prim);break;
    case Older::Unpack:std::memcpy(&data_before_[o.a],data_from_+o.value+past,std::size_t(o.b)*16);break;
    case Older::Start:model_constants_before_=data_before_;break;
    case Older::Constants:step_.constants_before.insert(step_.constants_before.end(),model_constants_before_.begin(),model_constants_before_.begin()+o.prim);break;
    }
}

void Reader::reg(unsigned r,std::uint64_t value,Source from) {
    if(r>=regs_.size())return;
    if(r==0x04 || r==0x05 || r==0x0C || r==0x0D) {vertex(r,value,from);return;}
    if(r==0x16 || r==0x17) { // TEX2: TEX0's format and palette fields.
        constexpr std::uint64_t mask=(std::uint64_t(63)<<20)|(~std::uint64_t(0)<<37);
        r-=0x10;value=(regs_[r]&~mask)|(value&mask);
    }
    if(r!=0x01 && r!=0x02 && r!=0x03) {
        if(r==0x00) {queued_=0;if((regs_[0]^value)&0x7FF)state_changed_=true;}
        else if(regs_[r]!=value || r==0x06 || r==0x07)state_changed_=true;
    }
    regs_[r]=value;
    if(r>0 && r<4)older({Older::Register,Form::Same,std::uint8_t(r),0,0,value},from);
    names_.reg(r,value);
    if(r==0x53) {
        state_changed_=true;
        const unsigned direction=unsigned(value&3);
        if(direction==2)unknown("copy inside GS memory");
        if(direction)return;
        into_.found=-1; // What was drawn in these pages is replaced by the data.
        const auto to=regs_[0x50],pos=regs_[0x51],size=regs_[0x52];
        const unsigned psm=unsigned((to>>56)&63),bp=unsigned((to>>32)&0x3FFF),bw=std::max(unsigned((to>>48)&63),1u);
        const unsigned x=unsigned((pos>>32)&0x7FF),y=unsigned((pos>>48)&0x7FF),w=unsigned(size&0xFFF),h=unsigned((size>>32)&0xFFF);
        if(!w || !h)return;
        const bool eight=psm==0x13,four=psm==0x14;
        const unsigned page_w=eight || four?128:64,page_h=four?128:eight?64:pageHeight(psm),across=eight || four?std::max(bw/2,1u):bw;
        for(unsigned py=y/page_h;py<=(y+h-1)/page_h;++py)for(unsigned px=x/page_w;px<=(x+w-1)/page_w;++px)page_[(bp/32+py*across+px)%512]=-1;
    }
}

// As GsCommandSink::hideView: empty when its top row is the hidden view's mark, or when it is one half of the split screen.
std::uint64_t Reader::shownScissor(std::uint64_t scissor) const {
    const unsigned x0=unsigned(scissor&0x7FF),x1=unsigned((scissor>>16)&0x7FF),y0=unsigned((scissor>>32)&0x7FF),y1=unsigned((scissor>>48)&0x7FF);
    const bool half=y0==0 && y1==447 && ((x0==0 && x1==255) || (x0==256 && x1==511));
    return y0==hidden_view || half?0x7FFull|(0x7FFull<<32):scissor;
}

void Reader::packet(const std::uint8_t* data,std::size_t quads) {
    std::size_t at=0;
    if(image_left_) {
        const std::size_t take=std::min<std::size_t>(image_left_,quads);
        names_.image({data,take*16});at=take;image_left_-=unsigned(take);
    }
    while(at<quads) {
        const auto tag=readLong(data+at*16),names=readLong(data+at*16+8);++at;
        const unsigned loops=unsigned(tag&0x7FFF),form=unsigned((tag>>58)&3),count=unsigned((tag>>60)&15)?unsigned((tag>>60)&15):16;
        if(((tag>>46)&1) && form==0)reg(0x00,(tag>>47)&0x7FF);
        if(form==0) {
            if(at+std::size_t(loops)*count>quads) {unknown("packet past its transfer");return;}
            for(unsigned l=0;l<loops;++l)for(unsigned k=0;k<count;++k,++at) {
                const auto lo=readLong(data+at*16),hi=readLong(data+at*16+8);
                const unsigned d=unsigned((names>>(4*k))&15);
                const auto* const at_quad=data+at*16;
                switch(d) {
                case 0x0:reg(0x00,lo&0x7FF);break;
                case 0x1:reg(0x01,colour(lo,hi,q_),{Form::Colour,at_quad});break;
                case 0x2:q_=asFloat(std::uint32_t(hi));reg(0x02,lo,{Form::Place,at_quad});break;
                case 0x3:reg(0x03,(lo&0x3FFF)|(((lo>>32)&0x3FFF)<<16));break;
                case 0x4:reg((hi>>47)&1?0x0C:0x04,fogged(lo,hi),{Form::Fogged,at_quad});break;
                case 0x5:reg((hi>>47)&1?0x0D:0x05,plain(lo,hi),{Form::Plain,at_quad});break;
                case 0xA:reg(0x0A,((hi>>36)&0xFF)<<56);break;
                case 0xE: {const unsigned to=unsigned(hi&0xFF);const bool scissor=hidden_view && (to==0x40 || to==0x41);reg(to,scissor?shownScissor(lo):lo,{Form::Long,at_quad});break;}
                case 0xF:break;
                default:reg(d,lo);break;
                }
            }
        } else if(form==1) {
            const std::size_t words=std::size_t(loops)*count;
            if(at+(words+1)/2>quads) {unknown("packet past its transfer");return;}
            for(std::size_t w=0;w<words;++w)if(const unsigned d=unsigned((names>>(4*(w%count)))&15);d<0xE)reg(d,readLong(data+at*16+w*8),{Form::Long,data+at*16+w*8});
            at+=(words+1)/2;
        } else {
            const std::size_t take=std::min<std::size_t>(loops,quads-at);
            names_.image({data+at*16,take*16});at+=take;image_left_=loops-unsigned(take);
        }
    }
}

void Reader::gif(std::span<const std::uint8_t> data) {past_=0;data_from_=data.data();packet(data.data(),data.size()/16);}

std::int32_t Reader::buffer(const State& s,bool models,int reduced,unsigned finer_x,unsigned finer_y) {
    // As the last draw, and nothing went into GS memory since: its pages are marked.
    if(const Into& i=into_;reduced<0 && i.found>=0 && i.frame==(s.frame&0xFFFFFFFF) && i.scissor==s.scissor && i.models==models)return i.found;
    const unsigned base=s.frameBase(),width=std::max(s.frameWidth(),1u),format=s.frameFormat();
    const auto same=[&](const Buffer& b) {return b.base==base && b.width==width && b.format==format;};
    const auto there=page_[base%512];
    // The screen itself is never kept small: the original's minimap, pasted onto it at 200 of its 256 pixels, went to a
    // small buffer of the same place, and all that came after it (the fades) with it.
    if(reduced>0 && there>=0 && width==8 && same(buffers_[std::size_t(there)]) && buffers_[std::size_t(there)].models)reduced=-1;
    std::int32_t found=reduced<0 && there>=0 && same(buffers_[std::size_t(there)])?there:-1;
    for(std::size_t k=0;k<buffers_.size() && found<0;++k)
        if(same(buffers_[k]) && buffers_[k].reduced==(reduced==1) && buffers_[k].finer_x==finer_x && buffers_[k].finer_y==finer_y)found=std::int32_t(k);
    if(found<0) {
        const auto free=std::find_if(buffers_.begin(),buffers_.end(),[](const Buffer& b) {return !b.number;});
        found=std::int32_t(free-buffers_.begin());
        if(free==buffers_.end()) {buffers_.emplace_back();buffer_step_.push_back(0);}
        buffers_[std::size_t(found)]={base,width,format,reduced==1,finer_x,finer_y,0,false,++buffers_made_};
    }
    buffer_step_[std::size_t(found)]=steps_;
    // The clear just before a small picture's first sprite is that picture's.
    if(reduced>0 && there>=0 && there!=found && same(buffers_[std::size_t(there)]))
        for(auto d=step_.draws.rbegin();d!=step_.draws.rend() && d->buffer==there && d->kind==Draw::Triangles && step_.states[d->state].texture<0;++d)d->buffer=found;
    auto& b=buffers_[std::size_t(found)];
    const unsigned bottom=unsigned((s.scissor>>48)&0x7FF)+1,right=std::min(unsigned((s.scissor>>16)&0x7FF)/64+1,width);
    b.rows=std::max(b.rows,bottom);b.models=b.models || models;
    const unsigned high=pageHeight(format);
    for(unsigned y=unsigned((s.scissor>>32)&0x7FF)/high;y<(bottom+high-1)/high;++y)
        for(unsigned x=unsigned(s.scissor&0x7FF)/64;x<right;++x)page_[(base+y*width+x)%512]=found;
    into_={s.frame&0xFFFFFFFF,s.scissor,models,reduced<0?found:-1};
    return found;
}

namespace {
// The indices of an 8-bit or 4-bit texture, as GsTextureNames::picture gives them, but a block of GS memory at a time: pixel by
// pixel a scene's first step took 6 to 7 ms for its 40 to 50 textures. False: a texture of another kind, or smaller than a block.
bool indicesOf(const std::vector<std::uint32_t>& memory,std::uint64_t tex0,std::vector<std::uint8_t>& out) {
    const unsigned psm=unsigned((tex0>>20)&63),base=unsigned(tex0&0x3FFF),pages=unsigned((tex0>>14)&63)/2;
    const unsigned width=1u<<((tex0>>26)&15),height=1u<<((tex0>>30)&15);
    const bool four=psm==0x14;
    const unsigned block_w=four?32:16,page_h=four?128:64;
    if((!four && psm!=0x13) || width<block_w || height<16 || width>1024 || height>1024)return false;
    // By a block's place in its page, and a pixel's in its block: the first byte or half byte.
    struct Places {std::array<std::uint32_t,32> blocks8,blocks4;std::array<std::uint8_t,256> in8;std::array<std::uint16_t,512> in4;};
    static const Places places=[] {
        Places p{};
        for(unsigned b=0;b<32;++b) {p.blocks8[b]=std::uint32_t(GsTextureNames::t8Byte(0,2,b%8*16,b/8*16));p.blocks4[b]=std::uint32_t(GsTextureNames::t4Nibble(0,2,b%4*32,b/4*16)/2)&~255u;}
        for(auto& b:p.blocks8)b&=~255u;
        for(unsigned k=0;k<256;++k)p.in8[k]=std::uint8_t(GsTextureNames::t8Byte(0,2,k%16,k/16));
        for(unsigned k=0;k<512;++k)p.in4[k]=std::uint16_t(GsTextureNames::t4Nibble(0,2,k%32,k/32));
        return p;
    }();
    out.resize(std::size_t(width)*height);
    const auto* const bytes=reinterpret_cast<const std::uint8_t*>(memory.data());const std::size_t size=memory.size()*4;
    for(unsigned y=0;y<height;y+=16)for(unsigned x=0;x<width;x+=block_w) {
        const unsigned in_page=four?y%128/16*4+x%128/32:y%64/16*8+x%128/16;
        const auto* const from=bytes+(std::size_t(base)*256+(std::size_t(y/page_h)*pages+x/128)*8192+(four?places.blocks4:places.blocks8)[in_page])%size;
        auto* to=&out[std::size_t(y)*width+x];
        if(four) {
            const auto* place=places.in4.data();
            for(unsigned r=0;r<16;++r,to+=width,place+=32)for(unsigned c=0;c<32;++c)to[c]=std::uint8_t((from[place[c]/2]>>(place[c]%2*4))&15);
        } else {
            const auto* place=places.in8.data();
            for(unsigned r=0;r<16;++r,to+=width,place+=16)for(unsigned c=0;c<16;++c)to[c]=from[place[c]];
        }
    }
    return true;
}
// The same for a texture that holds colours, 32 or 24 bits: of the latter, TEXA gives the alpha. (Some attacks upload the picture before as one: 0.9 ms.)
bool coloursOf(const std::vector<std::uint32_t>& memory,std::uint64_t tex0,std::uint64_t texa,std::vector<std::uint32_t>& out) {
    const unsigned psm=unsigned((tex0>>20)&63),width=1u<<((tex0>>26)&15),height=1u<<((tex0>>30)&15);
    if(psm>1 || width<8 || height<8 || width>1024 || height>1024)return false;
    static const auto places=[] {std::array<std::uint16_t,64*32> p{};for(unsigned k=0;k<p.size();++k)p[k]=std::uint16_t(GsTextureNames::ct32Word(0,1,k%64,k/64));return p;}();
    const std::size_t base=std::size_t(tex0&0x3FFF)*64,pages=std::size_t((tex0>>14)&63)*2048;
    const std::uint32_t alpha=std::uint32_t(texa&0xFF)<<24;const bool black_clear=(texa>>15)&1;
    out.resize(std::size_t(width)*height);
    auto* to=out.data();
    for(unsigned y=0;y<height;++y)for(unsigned x=0;x<width;x+=8) {
        const auto* const from=memory.data()+(base+y/32*pages+std::size_t(x/64)*2048+places[y%32*64+x%64])%memory.size(); // A block's row: words 0, 1, 4, 5, 8, 9, 12 and 13 from its first.
        for(unsigned k=0;k<4;++k)std::memcpy(to+k*2,from+k*4,8);
        if(psm)for(unsigned k=0;k<8;++k) {const auto c=to[k]&0xFFFFFF;to[k]=c|(!black_clear || c?alpha:0);}
        to+=8;
    }
    return true;
}
}

// What GsTextureNames::colours gives, from the indices.
std::optional<TextureColours> Reader::colours(const State& s,std::uint64_t picture,const std::vector<std::uint8_t>* indices) {
    const unsigned psm=unsigned((s.tex0>>20)&63),width=1u<<((s.tex0>>26)&15),height=1u<<((s.tex0>>30)&15),side=TextureColours::side;
    auto kept=cells_.find(picture);
    if(kept==cells_.end()) {
        std::vector<std::uint8_t> read;
        if(!indices) {if(!indicesOf(names_.memory(),s.tex0,read))return names_.colours(s.tex0,s.texa);indices=&read;}
        const unsigned entries=psm==0x14?16:256;
        if(width<16 || height<16 || (psm!=0x13 && psm!=0x14) || indices->size()!=std::size_t(width)*height)return names_.colours(s.tex0,s.texa);
        std::vector<Cell> made;
        for(unsigned cell=0;cell<TextureColours::cells;++cell) {
            // Four counts side by side: neighbours are often alike, and one count would wait for the one before.
            std::array<std::array<std::uint32_t,256>,4> counts{};
            for(unsigned y=cell/side*(height/side),end=y+height/side;y<end;++y) {
                const auto* p=indices->data()+std::size_t(y)*width+cell%side*(width/side);
                for(unsigned x=0;x<width/side;x+=4) {++counts[0][p[x]];++counts[1][p[x+1]];++counts[2][p[x+2]];++counts[3][p[x+3]];}
            }
            for(unsigned k=0;k<entries;++k)if(const auto n=counts[0][k]+counts[1][k]+counts[2][k]+counts[3][k])made.push_back({std::uint16_t(k),std::uint8_t(cell),n});
        }
        if(cells_.size()>=4096)cells_.clear();
        kept=cells_.emplace(picture,std::move(made)).first;
    }
    const auto entries=names_.palette(s.tex0);const bool opaque=((s.tex0>>51)&15)==1;
    TextureColours out;out.width=width;
    for(const auto& c:kept->second) {
        const std::uint32_t e=entries[c.index];
        out.add(c.cell,float(e&0xFF),float((e>>8)&0xFF),float((e>>16)&0xFF),opaque?1.0f:std::min(1.0f,float(e>>24)/128.0f),float(c.pixels));
    }
    out.finish();return out;
}

std::int32_t Reader::texture(State& s) {
    const unsigned base=unsigned(s.tex0&0x3FFF),psm=unsigned((s.tex0>>20)&63);
    TextureUse use;
    use.width=std::uint16_t(1u<<std::min(unsigned((s.tex0>>26)&15),10u));use.height=std::uint16_t(1u<<std::min(unsigned((s.tex0>>30)&15),10u));
    const auto drawn=page_[(base/32)%512];
    const unsigned zbase=unsigned(regs_[0x4E]&0x1FF)*32;
    // An effect that starts after the step's updates is drawn once before its textures are sent (battle_scene.c): the place
    // it had the last time holds a picture made since. The original reads that picture's bytes as indices, chance colours for
    // one step; here it shows a step later, with its texture. Nothing else reads a buffer so.
    if(drawn>=0 && (psm==0x13 || psm==0x14)) {++step_.missing[hex(psm)+" at "+hex(base)];return State::no_texture;}
    if(drawn>=0 || (psm&0x30)==0x30) {
        use.buffer=drawn;
        if(psm==0x1B || psm==0x24 || psm==0x2C) { // Its alpha is an index.
            const auto entries=names_.palette(s.tex0);
            use.palette=XXH3_64bits(entries.data(),sizeof entries);
            if(isNew(palettes_,use.palette))step_.palettes.push_back({use.palette,entries});
        }
        if((psm&0x30)==0x30) {use.buffer=TextureUse::depth_buffer;if(base!=zbase)unknown("depth texture at "+hex(base));}
        else if(buffers_[std::size_t(drawn)].base*32!=base)unknown("texture "+hex(base)+" inside buffer "+hex(buffers_[std::size_t(drawn)].base*32));
    } else {
        const auto name=names_.name(s.tex0,s.texa);
        if(!name) {unknown("texture format "+hex(psm));return -1;}
        use.name=name->texture;use.name_palette=name->palette;use.name_format=name->format;
        use.name_used=name->palette_used;use.name_palettes=name->has_palette;use.name_unsure=name->palette_unknown;
        const bool lit=name->palette_drawn;
        const std::uint64_t form=name->format|(std::uint64_t(name->has_palette?0:s.texa&0x80FF)<<32);
        use.key=mixed(mixed(name->texture,form),name->has_palette && !lit?name->palette:0);
        if(lit)use.palette=name->palette;
        if(isNew(pictures_,use.key)) {
            GsTextureNames::Picture p;
            if(indicesOf(names_.memory(),s.tex0,p.indices))p.palette=names_.palette(s.tex0);
            else if(!coloursOf(names_.memory(),s.tex0,s.texa,p.colours) && !names_.picture(s.tex0,s.texa,p)) {unknown("texture format "+hex(psm));return -1;}
            Picture made{use.key,use.width,use.height,lit,{},{}};
            if(lit)made.indices=std::move(p.indices);
            else if(name->has_palette) {made.colours.resize(p.indices.size());for(std::size_t k=0;k<p.indices.size();++k)made.colours[k]=p.palette[p.indices[k]];}
            else made.colours=std::move(p.colours);
            step_.pictures.push_back(std::move(made));
        }
        if(lit && isNew(palettes_,use.palette))step_.palettes.push_back({use.palette,names_.palette(s.tex0)});
        if(lit && match_lit && !use.name_unsure && isNew(lit_,mixed(use.key,use.palette)))
            if(const auto found=colours(s,use.key,!step_.pictures.empty() && step_.pictures.back().key==use.key?&step_.pictures.back().indices:nullptr)) {
                step_.lit.push_back({use.key,use.palette,*found});
            }
    }
    for(std::size_t k=step_.textures.size();k-->0;)if(step_.textures[k]==use)return std::int32_t(k);
    step_.textures.push_back(use);
    return std::int32_t(step_.textures.size()-1);
}

// The state of a draw with PRIM as it stands, of the context the draw names.
std::uint32_t Reader::state(unsigned prim,bool models) {
    (void)models;
    State s;
    s.prim=(regs_[0x1A]&1)?prim&0x7FF:(prim&7)|std::uint32_t(regs_[0x1B]&0x7F8);
    const unsigned c=(s.prim>>9)&1;
    s.frame=regs_[0x4C+c];s.zbuf=regs_[0x4E +c];s.test=regs_[0x47+c];s.offset=regs_[0x18+c];s.scissor=regs_[0x40+c];
    s.fba=std::uint8_t(regs_[0x4A+c]&1);s.colclamp=std::uint8_t(regs_[0x46]&1);
    if(s.blended()) {s.alpha=regs_[0x42+c];s.pabe=std::uint8_t(regs_[0x49]&1);}
    if(s.prim&0x20) {s.fog=std::uint32_t(regs_[0x3D]);unknown("fog");}
    if(s.textured()) {
        s.tex0=regs_[0x06+c]&~(7ull<<61);s.tex1=regs_[0x14+c];s.clamp=regs_[0x08+c];s.texa=regs_[0x3B];
        s.texture=texture(s);
    }
    return keep(s);
}

std::uint32_t Reader::keep(const State& s) {
    for(std::size_t k=step_.states.size();k-->0;)if(step_.states[k]==s)return std::uint32_t(k);
    step_.states.push_back(s);
    return std::uint32_t(step_.states.size()-1);
}

// A copy of the outline's edge buffer (gfx/outline.c) into the picture's alpha: Draw::Ink takes the place of the buffer
// and its copies, and reads what the edges were made from.
bool Reader::ink(const State& s,std::int32_t edges) {
    for(auto d=step_.draws.rbegin();d!=step_.draws.rend();++d) {
        if(d->buffer!=edges)continue;
        const auto& made=step_.states[d->state];
        if(made.texture<0 || !step_.textures[std::size_t(made.texture)].palette)return false;
        State one=s;one.tex0=made.tex0;one.texture=made.texture;one.test&=~std::uint64_t(1);
        ink_buffer_=edges;ink_state_=keep(one);
        std::erase_if(step_.draws,[&](const Draw& e) {return e.buffer==edges;});
        break;
    }
    return ink_buffer_==edges;
}

void Reader::vertex(unsigned r,std::uint64_t value,Source from) {
    regs_[r]=value;
    // A model's palettes are painted (CharaDraw_PaintShade) before anything reads them: the pages of one that had never
    // been drawn were not known as palettes yet, and it stood black for its first step. The plain ones it mixes lie
    // right behind, uploaded; so do the bloom's small pictures, but drawn, and read smoothed.
    if(const auto frame=regs_[0x4C],tex0=regs_[0x06];r<0x0C && (regs_[0]&0x207)==6 && (frame&0x3F3F0000)==0x10000 && (tex0&0x3FFF)==(frame&0x1FF)*32+0x40 && !regs_[0x14] && page_[((frame&0x1FF)+2)%512]<0)
        for(unsigned k=0;k<2;++k)names_.watchPalettes(unsigned(frame+k)%512);
    const auto painted=names_.painted_sprites;
    names_.reg(r,value);
    if(!in_step_)return;
    const bool drawing=r<0x0C,fogged=(r&1)==0;
    const std::uint32_t prim=(regs_[0x1A]&1)?std::uint32_t(regs_[0]&0x7FF):std::uint32_t((regs_[0]&7)|(regs_[0x1B]&0x7F8));
    const unsigned type=prim&7,context=(prim>>9)&1;
    const auto place=queued_<3?queued_:2;
    const unsigned needed=type==0?1:(type==1 || type==2 || type==6)?2:type==7?99:3;
    const auto offset=regs_[0x18+context];
    queue_[place]=corner(prim,fogged,offset,value,regs_[1],regs_[2],regs_[3]);
    if(offset!=offset_noted_) {offset_noted_=offset;older({Older::Offset,Form::Same,0,0,0,offset});}
    older({Older::Corner,Form::Same,std::uint8_t(place),std::uint8_t(fogged),prim,value},from);
    if(++queued_<needed)return;
    if(drawing) {
        // A palette the names' copy has drawn. What is larger than one also covers a picture (the bloom's clear, where
        // palettes had been).
        const bool small=type==6 && std::abs(queue_[1].x-queue_[0].x)<=64 && std::abs(queue_[1].y-queue_[0].y)<=64;
        const bool palette=names_.painted_sprites!=painted && small;
        if(!palette) {
            if(!runs_.empty())endModel();
            if(state_changed_ || open_state_==~0u) {open_state_=state(prim,false);state_changed_=false;}
        }
        if(!palette && step_.states[open_state_].texture!=State::no_texture) {
            const auto s=step_.states[open_state_];
            const auto* use=s.texture>=0?&step_.textures[std::size_t(s.texture)]:nullptr;
            const bool of_buffer=use && use->buffer!=-1,of_depth=use && use->buffer==TextureUse::depth_buffer;
            Vertex a=queue_[0],b=queue_[1],c=queue_[2];
            float half[2]{0.5f,0.5f};
            int reduced=-1;unsigned finer[2]{1,1};
            if(type==6) {
                if(use && !of_depth && ((prim>>8)&1) && b.x!=a.x && b.y!=a.y) {
                    const float du=(b.s-a.s)/(b.x-a.x),dv=(b.t-a.t)/(b.y-a.y);
                    const auto part=[](float f) {f-=std::floor(f);return f>=0.25f && f<0.75f?0.5f:0.0f;};
                    half[0]=part(a.s-a.x*du);half[1]=part(a.t-a.y*dv);
                    if(of_buffer && !buffers_[std::size_t(use->buffer)].reduced && (std::abs(du)>1.2f || std::abs(dv)>1.2f)) {
                        reduced=1;
                        if((regs_[1]>>32)==0x40000000) {reduced=2;finer[0]=std::max(unsigned(std::abs(du)+0.5f),1u);finer[1]=std::max(unsigned(std::abs(dv)+0.5f),1u);}
                    }
                } else if(!use && !s.blended() && !s.frameMask())reduced=0;
            }
            Draw::Kind kind=Draw::Triangles;
            if(of_depth) {
                if(s.frameFormat()==0x02 && s.frameMask()==0x3FFF && type==6)kind=Draw::DepthToAlpha;
                else unknown("depth as a texture");
            }
            if(type==6 && !use && s.alpha==Draw::look_alpha)kind=Draw::Look;
            std::uint32_t with=open_state_;
            if(type==6 && of_buffer && !of_depth && buffers_[std::size_t(use->buffer)].format==0x02 && s.frameMask()==0x00FFFFFF && ink(s,use->buffer)) {
                if(std::abs(a.t-0.5f-a.y)>0.25f) {queued_=0;return;} // The copies that make the game's line thicker.
                kind=Draw::Ink;with=ink_state_;
            }
            std::int32_t to;
            if(kind==Draw::DepthToAlpha) {auto picture=s;picture.frame&=~(63ull<<24);picture.scissor=(picture.scissor&0xFFFFFFFFull)|(std::uint64_t(((s.scissor>>48)&0x7FF)/2)<<48);to=buffer(picture,false);}
            else to=buffer(step_.states[with],false,reduced,finer[0],finer[1]);
            const auto first=std::uint32_t(step_.vertices.size());
            if(kind==Draw::DepthToAlpha) {
                if(!step_.draws.empty() && step_.draws.back().kind==kind) {queued_=0;return;}
                half[0]=half[1]=0.5f;
            }
            const bool flat=std::abs(b.x-a.x)>=std::abs(b.y-a.y);
            shape(step_.vertices,kind,prim,a,b,c,flat);older({Older::Shape,Form::Same,std::uint8_t(kind),std::uint8_t(flat),prim});
            // A rectangle, or half of one, with an upright picture in texels.
            const auto along=[](float xa,float xb,float xc,float sa,float sb,float sc) {
                return (xa==xb || xb==xc || xa==xc) && !(xa==xb && xb==xc) && (xa!=xb || sa==sb) && (xb!=xc || sb==sc) && (xa!=xc || sa==sc);
            };
            bool upright=type==6 || type==0 || (type>=3 && !use && along(a.x,b.x,c.x,0,0,0) && along(a.y,b.y,c.y,0,0,0)) ||
                         (type>=3 && use && ((prim>>8)&1) && along(a.x,b.x,c.x,a.s,b.s,c.s) && along(a.y,b.y,c.y,a.t,b.t,c.t));
            // The other half of a turned picture may look upright alone: drawn differently, a line opened between the two.
            if(auto* const last=step_.draws.empty()?nullptr:&step_.draws.back();type>=3 && last && last->kind==kind && last->upright!=upright && last->state==with && last->buffer==to && last->first+last->count==first && last->count>=3) {
                unsigned shared=0;
                for(unsigned i=0;i<3;++i)for(unsigned k=0;k<3;++k) {const auto &m=step_.vertices[first-3+i],&n=step_.vertices[first+k];shared+=m.x==n.x && m.y==n.y && m.z==n.z;}
                if(shared>=2 && upright)upright=false;
                else if(shared>=2) {
                    Draw d=*last;d.upright=false;d.first=first-3;d.count=3;
                    if(!(last->count-=3))step_.draws.pop_back();
                    step_.draws.push_back(d);
                }
            }
            const auto count=std::uint32_t(step_.vertices.size())-first;
            auto* const last=step_.draws.empty()?nullptr:&step_.draws.back();
            // An alpha above 1 needs the picture as it is before this one alone (Renderer, `strong`): a draw of its own.
            const auto strong=[&](std::uint32_t rgba) {return upright && use && s.blended() && (s.alpha&0xFF)==0x44 && (rgba>>24)>0x80;};
            if(last && last->kind==kind && last->upright==upright && !strong(step_.vertices[first].rgba) && !strong(step_.vertices[first-1].rgba) && last->state==with && last->buffer==to && last->half[0]==half[0] && last->half[1]==half[1] && last->first+last->count==first)
                last->count+=count;
            else {
                Draw d;d.kind=kind;d.upright=upright;d.buffer=to;d.state=with;d.first=first;d.count=count;d.at=at_;d.half[0]=half[0];d.half[1]=half[1];
                step_.draws.push_back(d);
            }
        }
    }
    // What the next primitive keeps.
    keepCorners(queue_,type);
    if(type==2 || type==4 || type==5)older({Older::Keep,Form::Same,0,0,type});
    if(type==2)queued_=1;
    else if(type==4 || type==5)queued_=2;
    else queued_=0;
}

void Reader::program(std::uint32_t at,const std::uint32_t* words,unsigned instructions) {
    if(at)return; // The rest of a program: its start told which.
    endModel();
    const auto hash=XXH3_64bits(words,std::size_t(instructions)*8);
    program_=Program::None;
    for(const auto& k:known_programs)if(k.hash==hash)program_=k.program;
    if(program_==Program::None)unknown("program "+hex(hash));
}

void Reader::startModel() {
    endModel();
    head_=program_==Program::Still || program_==Program::StillMtx || program_==Program::Shadow;
    model_at_=at_;
    constants_=~0u; // Kept with the first batch: programs are also started with nothing to draw.
}

void Reader::batch(unsigned top) {
    if(head_) {head_=false;return;} // The tag for the fans of clipped triangles: the graphics card clips.
    if(program_==Program::None)return;
    const auto quad=[&](unsigned k){return data_.data()+((top+k)&word_mask)*16;};
    const bool two=program_==Program::Fighter || program_==Program::Over,plain=program_==Program::PlainA || program_==Program::PlainB;
    const unsigned headers=two || plain?5:3,per=vertexQuads(program_);
    // The tag in front names one register for its values: 0xE, each value says its own; 0xF, none. The
    // shadow's program sends its packet from the last tag on.
    const unsigned named=program_==Program::Shadow?0xF:readWord(quad(0)+8)&0xF;
    const auto header=[&](unsigned k) {if(named!=0xF)reg(named==0xE?readWord(quad(k)+8)&0xFF:named,readLong(quad(k)));};
    if(program_==Program::Over && !readWord(quad(6)+12))return; // A batch without the second layer.
    const unsigned tag=two?3:headers-1;
    const unsigned count=readWord(quad(tag))&0x7FFF;
    const std::uint64_t held[2]{regs_[6]&~(7ull<<61),regs_[7]&~(7ull<<61)};
    header(1);
    std::uint32_t states[2];
    states[0]=state(readWord(quad(tag)+4)>>15,true);
    states[1]=~0u;
    const auto drawn_with=[&](std::uint32_t s) {return step_.states[s].textured()?step_.states[s].tex0:~std::uint64_t(0);};
    std::uint64_t tex0[2]{drawn_with(states[0]),~std::uint64_t(0)};
    if(two) {
        if(program_==Program::Over)reg(constant(26*4+2)&0xFF,constant(26*4)|(std::uint64_t(constant(26*4+1))<<32));
        else header(2);
        states[1]=state(readWord(quad(4)+4)>>15,true);tex0[1]=drawn_with(states[1]);
    }
    reg(0x00,readWord(quad(headers-1)+4)>>15);
    if(constants_==~0u) {
        constants_=std::uint32_t(step_.constants.size());
        const auto n=constant_quads[unsigned(program_)];
        step_.constants.resize(step_.constants.size()+n);
        std::memcpy(&step_.constants[constants_],model_constants_.data(),n*16);
        older({Older::Constants,Form::Same,0,0,n});
    }
    const auto first=std::uint32_t(quads_.size());
    for(unsigned k=0;k<count*per;) { // In one piece, or two around the memory's end.
        const unsigned from=(top+headers+k)&word_mask,run=std::min(count*per-k,word_mask+1-from);
        const auto* at=reinterpret_cast<const Quad*>(data_.data()+std::size_t(from)*16);
        quads_.insert(quads_.end(),at,at+run);k+=run;
    }
    if(on_batch)on_batch({program_,&step_.constants[constants_],&quads_[first],count,starts_-1,{tex0[0],tex0[1]},{held[0],held[1]}});
    if(runs_.empty() || runs_.back().state[0]!=states[0] || runs_.back().state[1]!=states[1])runs_.push_back({{states[0],states[1]},{}});
    runs_.back().batches.push_back({first/per,count});
}

void Reader::endModel() {
    if(runs_.empty()) {quads_.clear();return;}
    const unsigned per=vertexQuads(program_);
    for(const auto& run:runs_) {
        const auto from=run.batches.front().first,to=run.batches.back().first+run.batches.back().second;
        auto key=XXH3_64bits(&quads_[std::size_t(from)*per],std::size_t(to-from)*per*16);
        for(const auto& b:run.batches)key=mixed(key,b.second);
        key=mixed(key,unsigned(program_));
        if(isNew(meshes_,key)) {
            Mesh mesh{key,program_,{quads_.begin()+std::ptrdiff_t(std::size_t(from)*per),quads_.begin()+std::ptrdiff_t(std::size_t(to)*per)},{}};
            std::size_t corners=0;for(const auto& b:run.batches)if(b.second>2)corners+=(std::size_t(b.second)-2)*3;
            mesh.indices.resize(corners);auto* to=mesh.indices.data(); // Put in one by one they were most of a new scene's models.
            for(const auto& [first,count]:run.batches)for(unsigned k=2;k<count;++k) {
                const auto last=first-from+k;
                if(program_==Program::Stage || program_==Program::Shadow) { // A vertex that draws nothing. (The shadow's program cuts such a triangle too, but its pieces carry the mark.)
                    std::uint32_t skip;std::memcpy(&skip,&mesh.quads[std::size_t(last)*per][3],4);
                    if(skip)continue;
                }
                to[0]=last-2;to[1]=last-1;to[2]=last;to+=3;
            }
            mesh.indices.resize(std::size_t(to-mesh.indices.data()));
            step_.meshes.push_back(std::move(mesh));
        }
        for(unsigned list=0;list<2;++list) {
            if(run.state[list]==~0u || step_.states[run.state[list]].texture==State::no_texture)continue;
            Draw d;d.kind=Draw::Model;d.program=program_;d.list=std::uint8_t(list);d.state=run.state[list];d.buffer=buffer(step_.states[d.state],true);
            d.constants=constants_;d.mesh=key;d.at=model_at_;d.name=name_;
            step_.draws.push_back(d);
        }
    }
    runs_.clear();quads_.clear();
}

void Reader::list(std::span<const std::uint32_t> words,std::span<const std::uint32_t> before) {
    past_=before.size()==words.size() && !words.empty()?reinterpret_cast<const std::uint8_t*>(before.data())-reinterpret_cast<const std::uint8_t*>(words.data()):0;
    if(past_)moves_=true;
    later_=false;read(words);
}

void Reader::listFirst(std::span<const std::uint32_t> words) {past_=0;olders_.clear();later_=true;read(words);later_=false;}

void Reader::listBefore(const Vif1Overlay* before) {
    if(before)moves_=true;
    const std::ptrdiff_t past=before?reinterpret_cast<const std::uint8_t*>(before->buffer())-data_from_:0;
    std::size_t changed=0,from=~std::size_t(0),to=~std::size_t(0); // The next block that differs, in bytes.
    const auto next=[&](std::size_t n) {changed=n;if(before && n<before->blocks().size()) {from=before->blocks()[n].first*4;to=before->blocks()[n].second*4;} else from=to=~std::size_t(0);};
    next(0);
    for(const auto& o:olders_) {
        const bool here=o.form!=Form::Same || o.kind==Older::Unpack;
        while(here && o.value>=to)next(changed+1);
        apply(o,here && o.value>=from?past:0);
    }
    olders_.clear();
}

void Reader::read(std::span<const std::uint32_t> words) {
    data_from_=reinterpret_cast<const std::uint8_t*>(words.data());
    for(std::size_t at=0;at<words.size();) {
        const std::uint32_t code=words[at];
        const unsigned command=(code>>24)&0x7F,num=(code>>16)&0xFF,imm=code&0xFFFF;
        at_=std::uint32_t(at);
        const auto operands=[&](std::size_t n) {
            if(n>words.size()-at-1)throw std::runtime_error("scene: a list's data ends too early");
            const auto* p=words.data()+at+1;at+=1+n;return p;
        };
        if(command>=0x60) {
            const unsigned count=num?num:256,address=(imm&0x3FF)+((imm&0x8000)?tops_:0);
            if((command&0xF)!=0xC) {unknown("unpack form");const unsigned bytes=(command&3)==3?2:(4u>>(command&3))*(((command>>2)&3)+1);operands((std::size_t(count)*bytes+3)/4);continue;}
            const auto* from=operands(std::size_t(count)*4);
            for(unsigned n=0;n<count;) {
                const unsigned to=(address+n)&word_mask,run=std::min(count-n,word_mask+1-to);
                std::memcpy(data_.data()+std::size_t(to)*16,from+std::size_t(n)*4,std::size_t(run)*16);
                if(to<most_constants)older({Older::Unpack,Form::Same,std::uint8_t(to),std::uint8_t(std::min(run,most_constants-to)),0,std::uint64_t(reinterpret_cast<const std::uint8_t*>(from+std::size_t(n)*4)-data_from_)});
                n+=run;
            }
            continue;
        }
        switch(command) {
        case 0x00:
            if(imm&0x8000)step_.shot=code; // DrawProg_BeginStill.
            ++at;break;
        case 0x01:cycle_=imm;++at;break;
        case 0x02:ofst_=imm&0x3FF;dbf_=false;tops_=base_;++at;break;
        case 0x03:base_=imm&0x3FF;++at;break;
        case 0x14:case 0x15:case 0x17: {
            ++at;
            const auto top=tops_;++starts_;
            dbf_=!dbf_;tops_=(base_+(dbf_?ofst_:0))&0x3FF;
            if(command==0x17)batch(top);
            else {startModel();std::memcpy(model_constants_.data(),data_.data(),sizeof model_constants_);older({Older::Start});}
            break;
        }
        case 0x20:operands(1);break;
        case 0x30:case 0x31:operands(4);break;
        case 0x4A: {const unsigned n=num?num:256;program(imm,operands(std::size_t(n)*2),n);break;}
        case 0x50:case 0x51: {const std::size_t n=imm?imm:65536;packet(reinterpret_cast<const std::uint8_t*>(operands(n*4)),n);break;}
        default:++at;break;
        }
    }
}
}
