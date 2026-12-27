#include "scene/scene_step.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <immintrin.h>

// The game's vector unit programs, written out as what they do to a vertex.
namespace scene {
namespace {
Quad mul(const Quad* m,const Quad& v,float w) {
    Quad r;
    for(int k=0;k<4;++k)r[k]=m[0][k]*v[0]+m[1][k]*v[1]+m[2][k]*v[2]+m[3][k]*w;
    return r;
}
Quad mix(const Quad& a,const Quad& b,float w) {
    Quad r;
    for(int k=0;k<4;++k)r[k]=b[k]+(a[k]-b[k])*w;
    return r;
}
// The programs that clip nothing leave out each triangle with a corner outside a box of their own, wider than the screen.
bool past(const Quad& v) {
    const float w=std::abs(v[3]);
    return std::abs(v[0])>w || std::abs(v[1])>w || std::abs(v[2])>w;
}
Quad less(const Quad& a,const Quad& b) {return {a[0]-b[0],a[1]-b[1],a[2]-b[2],a[3]-b[3]};}
}

Placed place(Program program,unsigned list,const Quad* c,const Quad* v) {
    Quad at,st=v[2],colour=v[1];
    const Quad* out=c;bool outside=false;
    switch(program) {
    case Program::Still:at=mul(c,v[0],v[0][3]);break;
    case Program::StillMtx:{const auto world=mul(c,v[0],v[0][3]);at=mul(c+4,world,world[3]);}break;
    case Program::Stage: {const auto world=mul(c,v[0],1);at=mul(c+4,world,world[3]);outside=past(mul(c+8,world,world[3]));colour[3]=c[12][3];break;}
    case Program::Shadow: {
        at=mul(c,v[0],1);colour=v[2];
        const auto s=mul(c+12,v[0],1);
        st={(s[0]*c[16][0]+1)*0.5f,(s[1]*c[16][0]+1)*0.5f,1,0};
        break;
    }
    case Program::Moving:case Program::PlainA:case Program::PlainB:case Program::Fighter:case Program::Over: {
        const float w=v[0][3];
        const auto world=mix(mul(c,less(v[0],c[8]),1),mul(c+4,less(v[0],c[9]),1),w);
        out=c+(program==Program::Moving?10:program==Program::PlainA || program==Program::PlainB?11:14);
        at=mul(out,world,1);outside=program!=Program::PlainB && past(mul(out+4,world,1));
        if(program==Program::PlainA || program==Program::PlainB)colour=c[10];
        else if(program!=Program::Moving) {
            colour=c[22+list];
            if(list && program==Program::Fighter) {
                Quad m[8]; // The light's matrix over each bone's, translations left out as the program does.
                for(int k=0;k<3;++k) {m[k]=mul(c+10,c[k],c[k][3]);m[4+k]=mul(c+10,c[4+k],c[4+k][3]);}
                m[3]=m[7]=c[13];
                const auto n=mix(mul(m,v[1],1),mul(m+4,v[1],1),w);
                st={n[0]*0.5f+0.5f,0,1,0};
            } else if(list) {
                const auto n=mul(c+10,v[1],1);
                st={(n[0]+1)*0.5f,(n[1]+1)*0.5f,1,0};
            }
        }
        break;
    }
    default:at={0,0,0,1};break;
    }
    return {at[0],at[1],at[2],at[3],st[0],st[1],st[2],{colour[0],colour[1],colour[2],colour[3]},outside};
}

std::array<Quad,2> around(Program program,const std::vector<Quad>& quads) {
    std::array<Quad,2> box{quads.empty()?Quad{}:quads[0],quads.empty()?Quad{}:quads[0]};
    for(std::size_t k=0;k<quads.size();k+=vertexQuads(program))for(std::size_t e=0;e<4;++e) {
        const float v=quads[k][e];
        if(std::isnan(v)) {box[0].fill(v);box[1].fill(v);return box;} // Then cut() looks at each corner.
        box[0][e]=std::min(box[0][e],v);box[1][e]=std::max(box[1][e],v);
    }
    if(program==Program::Shadow)box[0][3]=box[1][3]=1; // Its fourth is not used.
    return box;
}

namespace {
// Whether no triangle with its corners in `box` can be cut: all of the box is inside the unit's, or beyond one of its planes.
bool uncut(const Quad* m,const std::array<Quad,2>& box) {
    const __m128 sign=_mm_set1_ps(-0.0f),low=_mm_loadu_ps(box[0].data()),high=_mm_loadu_ps(box[1].data());
    // How far a corner is past each plane, x - w and x + w for x, y and z, at least and at most; the last of the second is w itself, twice.
    __m128 above0=_mm_setzero_ps(),above1=above0,below0=above0,below1=above0,most=above0;
    const auto add=[&](const Quad& column,__m128 a,__m128 b) {
        const __m128 c=_mm_loadu_ps(column.data()),w=_mm_shuffle_ps(c,c,0xFF),above=_mm_sub_ps(c,w),below=_mm_add_ps(c,w);
        const __m128 a0=_mm_mul_ps(above,a),a1=_mm_mul_ps(above,b),b0=_mm_mul_ps(below,a),b1=_mm_mul_ps(below,b);
        above0=_mm_add_ps(above0,_mm_min_ps(a0,a1));above1=_mm_add_ps(above1,_mm_max_ps(a0,a1));
        below0=_mm_add_ps(below0,_mm_min_ps(b0,b1));below1=_mm_add_ps(below1,_mm_max_ps(b0,b1));
        most=_mm_add_ps(most,_mm_mul_ps(_mm_add_ps(_mm_andnot_ps(sign,c),_mm_andnot_ps(sign,w)),_mm_max_ps(_mm_andnot_ps(sign,a),_mm_andnot_ps(sign,b))));
    };
    add(m[0],_mm_shuffle_ps(low,low,0),_mm_shuffle_ps(high,high,0));add(m[1],_mm_shuffle_ps(low,low,0x55),_mm_shuffle_ps(high,high,0x55));
    add(m[2],_mm_shuffle_ps(low,low,0xAA),_mm_shuffle_ps(high,high,0xAA));add(m[3],_mm_shuffle_ps(low,low,0xFF),_mm_shuffle_ps(high,high,0xFF));
    const __m128 room=_mm_mul_ps(most,_mm_set1_ps(1e-5f)),under=_mm_xor_ps(room,sign); // For the rounding, here and of each corner's own place.
    const int past_below=_mm_movemask_ps(_mm_cmpgt_ps(below0,room));
    if(!(past_below&8))return false; // Some of it may be behind the camera.
    if((_mm_movemask_ps(_mm_cmpgt_ps(above0,room))&7) || (_mm_movemask_ps(_mm_cmplt_ps(below1,under))&7))return true;
    return past_below==15 && (_mm_movemask_ps(_mm_cmplt_ps(above1,under))&7)==7;
}
}

// What the programs that clip draw of the triangles with a corner outside their box (runtime/vu/vu1_triangle_clipper.cpp):
// each is grown a little from its centre, cut at the box's planes and drawn as a fan. The chip mixes colours evenly across
// the screen, so where a triangle is cut shows, and one that reaches behind the camera has no colours at all uncut.
void cut(Program program,const Quad* c,const std::vector<Quad>& quads,const std::vector<std::uint32_t>& indices,std::vector<Vertex>& out,const std::array<Quad,2>* around) {
    const unsigned per=vertexQuads(program);
    const Quad* test=c+4;const Quad* back=c+8;
    std::array<Quad,4> joined; // StillMtx: over the model's own matrix.
    if(program==Program::StillMtx) {for(int k=0;k<4;++k)joined[std::size_t(k)]=mul(c+8,c[k],c[k][3]);test=joined.data();back=c+12;}
    if(around && uncut(test,*around))return;
    const __m128 m0=_mm_loadu_ps(test[0].data()),m1=_mm_loadu_ps(test[1].data()),m2=_mm_loadu_ps(test[2].data()),m3=_mm_loadu_ps(test[3].data());
    const auto count=quads.size()/per;
    thread_local std::vector<Quad> at;thread_local std::vector<std::uint8_t> sides;
    at.resize(count);sides.resize(count);
    unsigned any=0;
    const __m128 sign=_mm_set1_ps(-0.0f);
    for(std::size_t k=0;k<count;++k) {
        const __m128 v=_mm_loadu_ps(quads[k*per].data());
        const __m128 last=program==Program::Shadow?m3:_mm_mul_ps(m3,_mm_shuffle_ps(v,v,0xFF));
        const __m128 p=_mm_add_ps(_mm_add_ps(_mm_mul_ps(m0,_mm_shuffle_ps(v,v,0)),_mm_mul_ps(m1,_mm_shuffle_ps(v,v,0x55))),_mm_add_ps(_mm_mul_ps(m2,_mm_shuffle_ps(v,v,0xAA)),last));
        _mm_storeu_ps(at[k].data(),p);
        const __m128 w=_mm_andnot_ps(sign,_mm_shuffle_ps(p,p,0xFF));
        const auto side=unsigned(_mm_movemask_ps(_mm_cmpgt_ps(p,w))&7)|(unsigned(_mm_movemask_ps(_mm_cmplt_ps(p,_mm_xor_ps(w,sign)))&7)<<3);
        sides[k]=std::uint8_t(side);any|=side;
    }
    if(!any)return;
    const float grown=program==Program::StillMtx?1.0f:1.005f; // That one leaves them as they are.
    struct Corner {Quad at,st,colour;};
    std::array<Corner,12> from,to;
    for(std::size_t n=0;n+3<=indices.size();n+=3) {
        const std::uint32_t* corner=&indices[n];
        const unsigned a=sides[corner[0]],b=sides[corner[1]],d=sides[corner[2]];
        if(!(a|b|d) || (a&b&d))continue; // Inside, or all of it beyond one plane.
        Quad centre;
        for(std::size_t k=0;k<4;++k)centre[k]=(at[corner[0]][k]+at[corner[1]][k]+at[corner[2]][k])*0.333333f;
        std::size_t corners=3;
        for(std::size_t k=0;k<3;++k) {
            const auto placed=place(program,0,c,&quads[std::size_t(corner[k])*per]);
            for(std::size_t e=0;e<4;++e)from[k].at[e]=centre[e]+(at[corner[k]][e]-centre[e])*grown;
            from[k].st={placed.s,placed.t,1,0};
            for(std::size_t e=0;e<4;++e)from[k].colour[e]=float(placed.colour[e]);
        }
        for(unsigned pass=0;pass<6 && corners;++pass) {
            const std::size_t axis=pass<2?2:pass<4?0:1;const float side=pass&1?-1.0f:1.0f;
            const auto distance=[&](const Corner& p) {return p.at[3]+side*p.at[axis];}; // Below 0: beyond the plane.
            std::size_t kept=0;
            for(std::size_t k=0;k<corners;++k) {
                const Corner &p=from[k],&q=from[(k+1)%corners];
                const float dp=distance(p),dq=distance(q);
                if(dp>=0)to[kept++]=p;
                if((dp>=0)!=(dq>=0)) {
                    const float t=dp/(dp-dq);auto& x=to[kept++];
                    x.at=mix(q.at,p.at,t);x.st=mix(q.st,p.st,t);x.colour=mix(q.colour,p.colour,t);
                }
            }
            corners=kept;std::swap(from,to);
        }
        if(corners<3)continue;
        const auto vertex=[&](const Corner& p) {
            const Quad o=mul(back,p.at,p.at[3]);const float q=1.0f/o[3];
            Vertex v{};v.x=o[0]*q;v.y=o[1]*q;v.z=std::uint32_t(std::clamp(o[2]*q,0.0f,16777215.0f));v.s=p.st[0]*q;v.t=p.st[1]*q;v.q=p.st[2]*q;v.fog=255;
            for(std::size_t e=0;e<4;++e)v.rgba|=std::uint32_t(std::clamp(int(p.colour[e]),0,255))<<(8*e);
            return v;
        };
        const auto first=vertex(from[0]);auto before=vertex(from[1]);
        for(std::size_t k=2;k<corners;++k) {const auto next=vertex(from[k]);out.insert(out.end(),{first,before,next});before=next;}
    }
}
}
