#version 450
#extension GL_GOOGLE_include_directive : require
// What the game's vector unit programs do to a vertex (scene_place.cpp has the same in C++, checked against the unit),
// and the vertices of everything that is not a model.
#include "scene_state.h"
layout(constant_id=0) const bool SMOKE=false; // In pipelines of their own: in the common ones, unused, the smoke's code cost 0.65 ms a picture at 4K.
layout(constant_id=1) const bool FIGHTER=false; // The fighters' shading and edge light: likewise.
layout(std430,set=0,binding=0) readonly buffer Constants {vec4 c[];};
layout(std430,set=0,binding=2) readonly buffer Mesh {vec4 mesh[];};
struct Corner {float x,y;uint z,rgba;float s,t,q,fog;};
layout(std430,set=0,binding=3) readonly buffer Corners {Corner corners[];};
layout(location=0) out vec3 st;
layout(location=1) out vec4 colour; // Times w: scene.frag takes it out again.
layout(location=2) flat out vec4 limits; // The texels an upright rectangle may be read at.
layout(location=3) flat out vec2 smoke; // Finer detail (1); how fast it fades before what is behind it. 0: not a puff that faces the camera.
layout(location=4) out vec3 normal; // FIGHTER: in the world, as the two after it.
layout(location=5) out vec3 to_eye;
layout(location=6) flat out vec4 light; // Its direction, and what is added.
invariant gl_Position;

vec4 k(uint n) {return c[push.constants+n];}
vec4 mul(uint n,vec3 v,float w) {return k(n)*v.x+k(n+1)*v.y+k(n+2)*v.z+k(n+3)*w;}
vec4 mul4(uint n,vec4 v) {return mul(n,v.xyz,v.w);}

void main() {
    const State s=states[push.state];
    vec4 at,box=vec4(0.0); // box: scene_place.cpp, past.
    const uint program=push.program&255u,list=(push.program>>8)&255u;
    limits=vec4(-1e9,-1e9,1e9,1e9);smoke=vec2(0.0);
    if(FIGHTER) {normal=to_eye=vec3(0.0,0.0,1.0);light=vec4(0.0);}
    if(program==0u) {
        const Corner v=corners[gl_VertexIndex];
        // Exact for 24 bits.
        gl_Position=vec4((v.x+s.target.x)*s.target.z-1.0,(v.y+s.target.y)*s.target.w-1.0,min(float(v.z),16777215.0)/16777216.0,1.0);
        st=vec3(v.s,v.t,v.q);
        colour=unpackUnorm4x8(v.rgba)*255.0;
        if(SMOKE) {
            // It leans from the screen by less than half its size: what lies on the ground or a wall leans more. Depths fall
            // as one over the distance; 432: how large a thing as far away as it is wide is drawn.
            const uint one=uint(gl_VertexIndex)-(uint(gl_VertexIndex)-push.first)%3u;
            const Corner a=corners[one],b=corners[one+1u],d=corners[one+2u];
            const float side=max(distance(vec2(a.x,a.y),vec2(b.x,b.y)),max(distance(vec2(b.x,b.y),vec2(d.x,d.y)),distance(vec2(d.x,d.y),vec2(a.x,a.y))));
            const float low=float(min(a.z,min(b.z,d.z))),high=float(max(a.z,max(b.z,d.z)));
            if(side>=4.0 && low>0.0 && (high-low)/high*432.0<0.5*side)smoke=vec2(side>16.0?1.0:0.0,432.0/(side*0.33)); // It fades over a third of its size.
        }
        if((push.program>>16)!=0u) {
            // An upright rectangle's edges are the game's pixels', and so what is read is moved instead: the game's pixel k
            // reads what belongs in its middle. A texture as high as its rectangle is read up to its last row's middle by the
            // game's pixels, and past its end, into its first row again, by the finer ones: these stop where the game's last one reads.
            // The first of them is the first whole one from its edge on (Renderer::tightenOutlines's copies excepted).
            const vec2 edge=v.fog<0.0?vec2(v.x,v.y):ceil(vec2(v.x,v.y)-0.001);
            gl_Position.xy=(edge+s.target.xy-0.5)*s.target.zw-1.0;
            const uint flags=s.mode.x;
            if((flags&TEXTURED)==0u)return;
            const uint one=uint(gl_VertexIndex)-(uint(gl_VertexIndex)-push.first)%3u;
            vec4 low=vec4(1e9),high=vec4(-1e9); // x and y, and what is read there.
            for(uint i=0u;i<3u;++i) {
                const Corner n=corners[one+i];
                if(n.x<low.x)low.xz=vec2(n.x,n.s);
                if(n.y<low.y)low.yw=vec2(n.y,n.t);
                if(n.x>high.x)high.xz=vec2(n.x,n.s);
                if(n.y>high.y)high.yw=vec2(n.y,n.t);
            }
            const vec2 per=(high.zw-low.zw)/max(high.xy-low.xy,vec2(1e-6));
            if((flags&HD)!=0u) { // The pack's art, as the original draws it: from where its coordinates start, up to the end of the last texel shown.
                const vec2 one=(flags&TEXELS)!=0u?vec2(1.0):s.texture.xy/v.q;
                const vec2 last=max(min(ceil(high.xy-0.001),high.xy)-1.0-low.xy,vec2(0.0)),p=low.zw*one,q=(low.zw+last*per)*one;
                const vec2 from=min(p,q),to=floor(max(p,q)+0.001)+1.0;
                if(all(greaterThanEqual(from,vec2(0.0))) && all(lessThanEqual(to,s.texture.xy))) { // To the middles of the art's own edge texels: what is beyond them belongs to its neighbours on the sheet.
                    // (Of the smaller copy that is read, where the picture has fewer pixels than the art.)
                    const vec2 level=exp2(ceil(max(log2(max(abs(per*one)*s.texture.zw/s.scale.xy,vec2(1.0)))-0.01,0.0)));
                    const vec2 half_one=min(0.5*max(level.x,level.y)/s.texture.zw,vec2(0.5));
                    limits=vec4(from+half_one,to-half_one);st.xy-=per*0.5;return;
                }
            }
            st.xy+=(edge-vec2(v.x,v.y))*per;
            const bool smoothed=(flags&LINEAR)!=0u && (flags&BUFFER_INDEX)==0u;
            // (Attributes are read in the middle of the card's pixels: a pixel's half less is where the game reads.)
            if(smoothed || (flags&BUFFER)==0u)st.xy-=per*0.5; else st.xy-=per*0.5/s.scale.xy;
            if(!smoothed && (flags&BUFFER)==0u)st.xy+=(0.5-push.half_texel)*min(abs(per),vec2(1.0))/((flags&TEXELS)!=0u?vec2(1.0):s.texture.xy)*v.q;
            if((flags&BUFFER)!=0u)return;
            const vec2 texels=(flags&TEXELS)!=0u?vec2(1.0):s.texture.xy/v.q;
            const vec2 first=ceil(low.xy-0.001);
            vec2 last=ceil(high.xy-0.001)-1.0;
            // Between two pixels (the bars shaken by a hit, pictures between two steps) no further than at rest: the frame's
            // first row, read again past its last, was a line under the bars.
            for(int i=0;i<2;++i)if(high[i]-1.0>=first[i])last[i]=min(last[i],high[i]-1.0);
            const vec2 p=(low.zw+(first-low.xy)*per)*texels,q=(low.zw+(last-low.xy)*per)*texels;
            for(int i=0;i<2;++i)if(last[i]>=first[i]) {limits[i]=min(p[i],q[i]);limits[i+2]=max(p[i],q[i]);}
        }
        return;
    }
    const uint per=program==7u?4u:3u,first=push.first+uint(gl_VertexIndex)*per;
    const vec4 p=mesh[first],a=mesh[first+1u],b=mesh[first+2u];
    st=vec3(b.xy,1.0);colour=a;
    // Those that clip: a triangle with a corner outside is drawn from what the processor cut it to (scene_place.cpp, cut).
    if(program==5u) {at=mul4(0u,p);box=mul4(4u,p);}
    else if(program==6u) {const vec4 world=mul4(0u,p);at=mul4(4u,world);box=mul4(8u,world);}
    else if(program==8u) {const vec4 world=mul(0u,p.xyz,1.0);at=mul4(4u,world);box=mul4(8u,world);colour.w=k(12u).w;}
    else if(program==7u) {
        at=mul(0u,p.xyz,1.0);box=mul(4u,p.xyz,1.0);colour=b;
        st=vec3((mul(12u,p.xyz,1.0).xy*k(16u).x+1.0)*0.5,1.0);
    } else {
        const vec4 one=mul(0u,p.xyz-k(8u).xyz,1.0),two=mul(4u,p.xyz-k(9u).xyz,1.0);
        const vec4 world=two+(one-two)*p.w;
        const uint to=program==9u?10u:program==3u || program==4u?11u:14u;
        at=mul(to,world.xyz,1.0);if(program!=4u)box=mul(to+4u,world.xyz,1.0);
        if(FIGHTER) {
            const vec3 n1=k(0u).xyz*a.x+k(1u).xyz*a.y+k(2u).xyz*a.z,n2=k(4u).xyz*a.x+k(5u).xyz*a.y+k(6u).xyz*a.z;
            normal=n2+(n1-n2)*p.w;
            light=vec4(k(10u).x,k(11u).x,k(12u).x,k(13u).x);
            // The way to the eye is the line all of whose points fall on this one of the picture: no camera's place is sent.
            const vec3 x=vec3(k(to).x,k(to+1u).x,k(to+2u).x),y=vec3(k(to).y,k(to+1u).y,k(to+2u).y);
            const vec3 z=vec3(k(to).z,k(to+1u).z,k(to+2u).z),w=vec3(k(to).w,k(to+1u).w,k(to+2u).w);
            const vec3 line=at.w==0.0?cross(x,y):cross(x-w*(at.x/at.w),y-w*(at.y/at.w));
            const float ahead=dot(w,line);
            to_eye=normalize(line)*((ahead!=0.0?ahead<0.0:dot(z,line)>0.0)?1.0:-1.0);
        }
        if(program==3u || program==4u)colour=k(10u);
        else if(program!=9u) {
            colour=k(22u+list);
            if(list==1u && program==1u) {
                // The light over each bone's matrix; the bones' places are left out.
                const vec4 l=k(13u);
                const vec4 n1=mul4(10u,vec4((k(0u)*a.x+k(1u)*a.y+k(2u)*a.z)))+l;
                const vec4 n2=mul4(10u,vec4((k(4u)*a.x+k(5u)*a.y+k(6u)*a.z)))+l;
                st=vec3((n2+(n1-n2)*p.w).x*0.5+0.5,0.0,1.0);
            } else if(list==1u)st=vec3((mul(10u,a.xyz,1.0).xy+1.0)*0.5,1.0);
        }
    }
    colour=trunc(colour);
    if(at.w<0.0 && k(0u).w==0.0 && k(1u).w==0.0 && k(2u).w==0.0)at=-at; // Without perspective the sign says nothing.
    colour*=at.w;
    gl_Position=vec4((at.x+s.target.x*at.w)*s.target.z-at.w,(at.y+s.target.y*at.w)*s.target.w-at.w,at.z/16777216.0,at.w);
    if(any(greaterThan(abs(box.xyz),vec3(abs(box.w)))))gl_Position=vec4(uintBitsToFloat(0x7FC00000u)); // Its triangles are not drawn.
}
