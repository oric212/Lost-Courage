#include "scene/scene_step.h"
#include <cmath>
#include <cstring>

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
}
