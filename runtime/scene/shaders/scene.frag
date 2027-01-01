#version 450
#extension GL_GOOGLE_include_directive : require
// The graphics chip's pixel: texture, alpha test, blending. Colours and alpha are the chip's own numbers over 255
// (alpha 128 is one). Blending is the card's where it can be; with FEEDBACK this reads what the target holds (`before`).
#include "scene_state.h"
layout(constant_id=0) const bool SMOKE=false; // In pipelines of their own: in the common ones, unused, the smoke's code cost 0.65 ms a picture at 4K.
layout(constant_id=1) const bool FIGHTER=false; // The fighters' shading and edge light: likewise.
// Flags known to be set and not to be, and whether no draw has an alpha test: for the pipelines of the common kinds of draws
// (scene_renderer.cpp, kinds). What is known needs no question a pixel, and texels are then read together, not one after another.
layout(constant_id=2) const uint ON=0u;
layout(constant_id=3) const uint OFF=0u;
layout(constant_id=4) const bool UNTESTED=false;
layout(std430,set=0,binding=4) readonly buffer Palettes {uint palettes[];};
layout(set=1,binding=0) uniform sampler2D picture;
layout(set=1,binding=1) uniform sampler2D before;
layout(set=1,binding=3) uniform sampler2D grain; // Chance numbers, 0 to 1 (Renderer::grain_).
layout(set=1,binding=2) uniform sampler2D scene_depth; // As it was before the smoke.
layout(location=0) in vec3 st;
layout(location=1) in vec4 colour_w; // The chip mixes colours evenly across the screen. Not by `noperspective`: Mesa's software driver loses the triangles it cuts at the screen's edge with it.
vec4 colour; // Without the w.
layout(location=2) flat in vec4 limits;
layout(location=3) flat in vec2 smoke;
layout(location=4) in vec3 normal;
layout(location=5) in vec3 to_eye;
layout(location=6) flat in vec4 light;
layout(location=0,index=0) out vec4 result;
layout(location=0,index=1) out vec4 factor;

State s;
uint flags;
vec2 bent=vec2(0.0); // Smoke: how far from its place the picture is read, in texels.
float cover=1.0; // How much of the pixel a cut-out (leaves) covers.
float smaller=0.0; // How far a picture is read from its smaller copies: 0 the picture itself, 1 the first of them or beyond.

float wrapped(float at,float size,bool wrap) {return wrap?mod(at,size):clamp(at,0.0,size-1.0);}
vec4 entry(uint index) {return unpackUnorm4x8(palettes[s.more.x+index])*255.0;}
bool has(uint flag) {return (ON&flag)!=0u || ((OFF&flag)==0u && (flags&flag)!=0u);}

vec4 texa(vec4 t) { // What a format without an alpha of 8 bits is read with.
    const float ta0=float(s.more.y&255u),ta1=float(s.more.y>>16);
    if(has(SHORT_TEXTURE)) {
        const vec3 five=floor(t.rgb/8.0+0.001);
        const bool black=five==vec3(0.0);
        return vec4(five*8.0,t.a>=127.5?ta1:(black && (s.more.y&32768u)!=0u)?0.0:ta0);
    }
    if(has(TEXTURE24))return vec4(t.rgb,(t.rgb==vec3(0.0) && (s.more.y&32768u)!=0u)?0.0:ta0);
    return t;
}
vec4 atPixel(vec2 p) { // A buffer's pixel.
    const vec4 t=texelFetch(picture,ivec2(clamp(p,vec2(0.0),s.scale.zw-1.0)),0)*255.0;
    return has(BUFFER_INDEX)?entry(uint(t.a+0.5)):texa(t);
}
vec4 fetch(vec2 texel) { // An indexed picture's texel.
    const vec2 p=vec2(wrapped(texel.x,s.texture.x,has(WRAP_S)),wrapped(texel.y,s.texture.y,has(WRAP_T)));
    return entry(uint(texelFetch(picture,ivec2(p),0).r*255.0+0.5));
}
vec4 four(vec2 at) {
    const vec2 low=floor(at-0.5),part=at-0.5-low;
    return mix(mix(fetch(low),fetch(low+vec2(1,0)),part.x),mix(fetch(low+vec2(0,1)),fetch(low+vec2(1,1)),part.x),part.y);
}
vec4 fourPixels(vec2 at) {
    const vec2 low=floor(at-0.5),part=at-0.5-low;
    return mix(mix(atPixel(low),atPixel(low+vec2(1,0)),part.x),mix(atPixel(low+vec2(0,1)),atPixel(low+vec2(1,1)),part.x),part.y);
}
vec4 block(vec2 texel) { // The mean of a buffer's pixels over one of the game's.
    precise vec4 sum=vec4(0.0); // Or each pipeline rounds a mean of 16 texels its own way: 0.5 % of the picture's values then differ, most by 1.
    for(int y=0;y<4;++y)for(int x=0;x<4;++x)sum+=atPixel((clamp(texel,vec2(0.0),s.scale.zw/s.texture.zw-1.0)+(vec2(x,y)+0.5)*0.25)*s.texture.zw);
    return sum/16.0;
}

// "Edge smoothing: High": a texture with parts cut out is looked at in eight places of the pixel. Those that pass the test give
// the colour, and their number how much of it lies over what is behind. Whole pixels are drawn in their turn, the others
// after the scene and without their depth, or what is drawn later behind them would be missing in them.
vec4 cutOut(vec2 at) {
    const vec2 across=dFdx(at),down=dFdy(at);
    const float copy=textureQueryLod(picture,at).y-1.0,leaf=128.0*(1.0-0.3*clamp(copy,0.0,1.0)); // `leaf`: as in main().
    // The test is of the texture's alpha times the model's: some textures are less than full all over.
    const float own=has(DECAL)?1.0:clamp(floor(colour.a+0.001),0.0,255.0)/128.0,least=float((s.mode.y>>8)&255u)+((s.mode.y&255u)==6u?1.0:0.0);
    const vec2 places[8]=vec2[](vec2(1,-3),vec2(-1,3),vec2(5,1),vec2(-3,-5),vec2(-5,5),vec2(-7,-1),vec2(3,7),vec2(7,-7));
    vec3 sum=vec3(0.0);float seen=0.0,alpha=0.0;
    for(int i=0;i<8;++i) {
        const vec4 t=textureLod(picture,at+(across*places[i].x+down*places[i].y)/16.0,max(copy,0.0))*255.0;
        float a=floor(t.a+0.5);
        if(copy>0.0 && a<128.0 && a>=leaf)a=128.0;
        if(floor(a*own+0.03)>=least) {sum+=t.rgb;alpha+=a;seen+=1.0;}
    }
    if(seen==0.0 || (seen==8.0)!=(s.more.z==1u))return vec4(0.0);
    cover=seen/8.0;sum/=seen;
    return vec4(has(RECOLOUR)?clamp(sum*s.gain.rgb+s.offset.rgb,0.0,255.0):sum,alpha/seen);
}

// Of about as many pixels, in four readings that the card means itself: 64 single ones for each pixel of the blur's small
// pictures were a quarter of a fight's time at 4K. For pixels whose alpha is what it says, four of them or more to one of the game.
vec4 soft(vec2 texel) {
    const vec2 from=clamp(texel,vec2(0.0),s.scale.zw/s.texture.zw-1.0)*s.texture.zw,part=0.25*s.texture.zw/s.scale.zw,at=from/s.scale.zw;
    return (textureLod(picture,at+part,0.0)+textureLod(picture,at+part*vec2(3,1),0.0)+textureLod(picture,at+part*vec2(1,3),0.0)+textureLod(picture,at+part*3.0,0.0))*63.75;
}

vec4 texel() {
    vec2 at=has(TEXELS)?st.xy:st.xy/st.z*s.texture.xy;
    at=clamp(at,limits.xy,limits.zw);
    if(has(REGION_REPEAT_S))at.x=float((uint(int(floor(at.x)))&uint(s.region.x))|uint(s.region.z))+fract(at.x);
    if(has(REGION_REPEAT_T))at.y=float((uint(int(floor(at.y)))&uint(s.region.y))|uint(s.region.w))+fract(at.y);
    if(!has(REGION_REPEAT_S) && !has(REGION_REPEAT_T))at=clamp(at,s.region.xy,s.region.zw);
    if(SMOKE)at+=bent;
    if(has(BUFFER)) {
        if(has(REDUCE)) {
            if(!has(LINEAR))return block(floor(at));
            const vec2 low=floor(at-0.5),part=at-0.5-low;
            if(s.texture.w>=4.0 && !has(BUFFER_INDEX) && !has(SHORT_TEXTURE) && !has(TEXTURE24))return mix(mix(soft(low),soft(low+vec2(1,0)),part.x),mix(soft(low+vec2(0,1)),soft(low+vec2(1,1)),part.x),part.y);
            return mix(mix(block(low),block(low+vec2(1,0)),part.x),mix(block(low+vec2(0,1)),block(low+vec2(1,1)),part.x),part.y);
        }
        if(has(REDUCED_TEXTURE))return has(LINEAR)?fourPixels(at):atPixel(floor(at));
        if(has(LINEAR) && !has(BUFFER_INDEX))return fourPixels(at*s.texture.zw);
        return atPixel(floor((at-push.half_texel)*s.texture.zw+0.5));
    }
    if(has(INDEXED)) {
        if(!has(LINEAR))return fetch(floor(at));
        // A palette's numbers have no smaller copies: where a pixel covers more than a texel (a fighter far off), the mean of
        // several places in it. The alpha is a part's number for the outline, not a mean.
        vec4 t=four(at);
        const vec2 across=dFdx(at),down=dFdy(at);
        const float reach=max(dot(across,across),dot(down,down));
        if(reach<=1.0 || limits.x>-1e8)return t;
        const int n=int(min(ceil(sqrt(reach)),4.0));
        vec3 sum=vec3(0.0);
        for(int y=0;y<n;++y)for(int x=0;x<n;++x)sum+=four(at+across*((float(x)+0.5)/float(n)-0.5)+down*((float(y)+0.5)/float(n)-0.5)).rgb;
        return vec4(sum/float(n*n),t.a);
    }
    if(!UNTESTED && s.more.z!=0u)return cutOut(at/s.texture.xy);
    if(!UNTESTED)smaller=clamp(textureQueryLod(picture,at/s.texture.xy).y,0.0,1.0);
    const vec4 t=texture(picture,at/s.texture.xy)*255.0;
    return has(RECOLOUR)?vec4(clamp(t.rgb*s.gain.rgb+s.offset.rgb,0.0,255.0),t.a):t;
}

// Value noise, 0 to 1, over a grid of whole numbers, smooth between them.
float noise(vec2 p) {
    const vec2 cell=floor(p);vec2 f=p-cell;f=f*f*(3.0-2.0*f);
    return textureLod(grain,(cell+f+0.5)/256.0,0.0).r;
}
// Smoke's small texture is drawn many times its size. The place on it is bent by a coarse noise (wisps instead of round
// blobs), and a finer one, over the texture as well so it moves with the puff, thins it where it is half clear and shades it.
vec4 smokeTexel() {
    const vec2 place=(has(TEXELS)?st.xy/s.texture.xy:st.xy/st.z)*7.0,bend=vec2(noise(place+11.0),noise(place+47.0))-0.5;
    bent=bend*s.texture.xy*0.08;
    vec4 t=floor(texel()+0.5);
    if(t.a<=0.0)return t; // Nothing to see: the rest is most of the work.
    const vec2 fine=place*2.3+bend*2.0;
    const float detail=noise(fine)*0.55+noise(fine*2.1+5.0)*0.3+noise(fine*4.3+9.0)*0.15-0.5,a=min(t.a/128.0,1.0);
    return floor(clamp(vec4(t.rgb*(1.0+detail*0.45),t.a+detail*a*(1.0-a*0.6)*200.0),0.0,255.0));
}

// The fighters' light is a strip of shades that the game takes from the picture, laid on by one value a corner: hard steps,
// straight in every triangle, three or four of them. Here the value is worked out for each pixel, and the strip's own colours
// make two tones with a short soft step between (their places: Renderer, twoTones). Fog, flashes and Kaio-ken are in the
// colours below it already. In the shader, as the strip's coordinate is made on the graphics card from here on.
vec3 shade(float x) {
    if(has(INDEXED))return fetch(vec2(x*s.texture.x,0.0)).rgb;
    const vec3 t=textureLod(picture,vec2(x,0.0),0.0).rgb*255.0;
    return has(RECOLOUR)?clamp(t*s.gain.rgb+s.offset.rgb,0.0,255.0):t;
}
vec3 twoTone() {
    // Between the corners the normal is shorter. Made as long again it gives round borders, but where the corners look apart
    // it also spreads the dark over light patches of the game's own: half the way keeps both.
    const float at=dot(mix(normal,normalize(normal),0.5),light.xyz)*0.5+0.5+light.w*0.5;
    const float soft=max(0.012,fwidth(at)*0.75);
    // The dark tone is the game's own shadow, with less blue taken away, so it is cooler. More red, or a share of the darkest
    // band, makes yellow cloth brown. The lit one has some of the band after it, which gives yellow cloth its gold.
    const vec3 lit=mix(shade(s.region.y),shade(s.region.w),0.35),dark=shade(s.region.z)*vec3(1.0,1.0,0.9);
    return mix(lit,dark,smoothstep(s.region.x-soft,s.region.x+soft,at));
}
// A thin light where the surface turns from the eye, in the colour of what it lies on: under fog, a flash or in a dark
// scene it is as pale, bright or dark as that. Stronger on the side of the light.
vec3 edgeLight(vec3 c) {
    const vec3 n=normalize(normal);
    const float facing=dot(n,normalize(to_eye)),lit=smoothstep(0.35,-0.35,dot(n,light.xyz));
    const float edge=smoothstep(0.3,0.18,facing)*smoothstep(-0.3,-0.1,facing)*(0.35+0.65*lit);
    return min(c+(c*0.3+18.0*smoothstep(0.0,24.0,max(c.r,max(c.g,c.b))))*edge,255.0);
}

float pick(uint which,float source,float target) {return which==0u?source:which==1u?target:0.0;}

void main() {
    colour=colour_w*gl_FragCoord.w;
    s=states[push.state];flags=s.mode.x;
    if(has(DEPTH_TO_ALPHA)) { // gfx/depth_alpha.c: the depth's middle byte.
        const uint depth=uint(texelFetch(picture,ivec2(gl_FragCoord.xy),0).r*16777216.0+0.5);
        result=vec4(0.0,0.0,0.0,float((depth>>8)&255u)/255.0);factor=vec4(0.0);
        return;
    }
    if(has(INK)) { // Where parts meet that the game's palette tells apart: a thin line with soft sides.
        const float part=atPixel(gl_FragCoord.xy).r;
        const float own=texelFetch(picture,ivec2(gl_FragCoord.xy),0).a;
        // As much darkness as the original's line has, at every size: each place is read between its four pixels, or the
        // line's width would jump with the size of the picture.
        const vec2 reach=0.3*s.scale.xy;
        float other=0.0;
        for(int i=0;i<12;++i) {
            const float turn=6.2831853*(float(i)+0.5)/12.0;
            const vec2 at=gl_FragCoord.xy+reach*vec2(cos(turn),sin(turn))-0.5,low=floor(at),f=at-low;
            const vec4 around=textureGather(picture,(low+1.0)/s.scale.zw,3);
            if(around==vec4(own))continue;
            const vec4 share=vec4((1.0-f.x)*f.y,f.x*f.y,f.x*(1.0-f.y),(1.0-f.x)*(1.0-f.y));
            for(int k=0;k<4;++k)if(around[k]!=own && entry(uint(around[k]*255.0+0.5)).r!=part)other+=share[k];
        }
        result=vec4(0.0,0.0,0.0,min(other/12.0*2.5,1.0));factor=vec4(0.0);
        return;
    }
    vec4 c=clamp(floor(colour+0.001),0.0,255.0);
    if(has(TEXTURED)) {
        vec4 t=SMOKE && has(SMOKE_DETAIL) && smoke.x>0.0?smokeTexel():floor(texel()+0.5);
        // Leaves are drawn only where alpha is full, which a smaller copy's mean of leaf and gap hardly ever is: there from
        // about two thirds on, or distant trees thin out. The texture's alpha alone: a tree that fades in has less of its own.
        const uint test=UNTESTED?1u:s.mode.y&255u;
        if(smaller>0.0 && (test==5u || test==6u) && ((s.mode.y>>8)&255u)>=96u && t.a<128.0 && t.a>=128.0*(1.0-0.3*smaller))t.a=128.0;
        // A mark for what is drawn after it (the empty part of the fight display's bars) is set wherever the texture is not wholly
        // clear. The pack's art has soft borders and stray faint texels around its shapes, which bit steps out of the bars' ends.
        if(test==7u && s.mode.w==0xFFFFFFu && has(HD) && t.a<32.0)t.a=0.0; // (Some of the shapes are half clear all over: 64.)
        if(has(DECAL))c=vec4(t.rgb,has(TCC)?t.a:c.a);
        else if(has(HIGHLIGHT))c=vec4(min(t.rgb*c.rgb/128.0+c.a,255.0),has(TCC)?min(t.a+c.a,255.0):c.a);
        else c=min(vec4(t.rgb*c.rgb/128.0,has(TCC)?t.a*c.a/128.0:c.a),255.0);
        if(FIGHTER && has(TWO_TONE))c.rgb=twoTone();
        if(FIGHTER && has(EDGE_LIGHT))c.rgb=edgeLight(c.rgb);
        c=floor(c+0.02); // The chip rounds down at every step: many faint sprites on each other show it.
    }
    bool keep_alpha=false;
    const uint compare=UNTESTED?1u:s.mode.y&255u;
    if(compare!=1u) {
        const float reference=float((s.mode.y>>8)&255u);
        const float a=floor(c.a+0.01);
        const bool pass=compare==0u?false:compare==2u?a<reference:compare==3u?a<=reference:compare==4u?a==reference:compare==5u?a>=reference:compare==6u?a>reference:a!=reference;
        if(!pass) {
            if((s.mode.y>>16)==3u)keep_alpha=true; // Colour only.
            else if((s.mode.y>>16)!=1u)discard;
        }
    }
    const uint alpha=s.mode.z;
    const uint A=alpha&3u,B=(alpha>>2)&3u,C=(alpha>>4)&3u,D=(alpha>>6)&3u;
    const float fixed_alpha=float((alpha>>8)&255u);
    if(has(FEEDBACK)) {
        const vec4 old=texelFetch(before,ivec2(gl_FragCoord.xy),0)*255.0;
        if(has(DATE) && (old.a>=127.5)!=has(DATM))discard;
        vec3 mixed=c.rgb;
        if(has(BLENDED)) {
            const float f=(C==0u?c.a:C==1u?old.a:fixed_alpha)/128.0;
            for(int i=0;i<3;++i)mixed[i]=(pick(A,c[i],old[i])-pick(B,c[i],old[i]))*f+pick(D,c[i],old[i]);
            mixed=floor(mixed+0.01);
            mixed=has(WRAP_COLOUR)?mod(mixed,256.0):clamp(mixed,0.0,255.0);
        }
        vec4 now=vec4(mixed,c.a);
        if(has(FBA))now.a=float(uint(now.a)|128u);
        if(has(SHORT_TARGET)) {now.rgb=floor(now.rgb/8.0)*8.0;now.a=now.a>=127.5?128.0:0.0;}
        if(keep_alpha)now.a=old.a;
        const uint mask=s.mode.w;
        for(int i=0;i<4;++i) {
            const uint m=(mask>>(8*i))&255u;
            now[i]=float((uint(now[i]+0.5)&~m)|(uint(old[i]+0.5)&m));
        }
        result=now/255.0;factor=vec4(0.0);
        return;
    }
    vec3 out_colour=c.rgb/255.0;
    float over=0.0;
    if(has(BLENDED)) {
        float f=clamp((C==0u?c.a:fixed_alpha)/128.0,0.0,2.0);
        const bool soft=SMOKE && has(SMOKE_SOFT) && smoke.y>0.0;
        if(soft) { // How much farther the scene is than the puff, in parts of its distance (the game's depths: 3.26 million over it, less 49).
            const float behind=clamp(((gl_FragCoord.z*16777216.0+49.0)/(texelFetch(scene_depth,ivec2(gl_FragCoord.xy),0).r*16777216.0+49.0)-1.0)*smoke.y,0.0,1.0);
            f*=behind*behind*(3.0-2.0*behind);
        }
        f*=cover;
        // scene_renderer.cpp's factors: what the source is multiplied with here, the target's in `factor`.
        if(A==0u && B==1u) {out_colour=(c.rgb*min(f,1.0)-(f>=1.0 || soft || cover<1.0?0.0:0.49))/255.0;over=1.0-min(f,1.0);} // (Cs - Cd) * C + Cd, rounded down by the card's rounding
        else if(C==1u) {out_colour*=255.0/128.0;if((s.mode.z>>16)!=0u)out_colour=max(out_colour-1.0,0.0);over=1.0;} // Cs * Ad: the card multiplies with it, and with 1 at most: the rest is drawn by itself.
        else if(A==1u) {out_colour*=f;over=min(f,1.0);}                           // (Cd - Cs) * C
        else {out_colour=floor(c.rgb*f+0.01)/255.0;over=D==1u?1.0:0.0;}                                  // Cs * C, added or taken away
    }
    else if(cover<1.0) {out_colour*=cover;over=1.0-cover;}
    result=vec4(out_colour,keep_alpha?0.0:float(has(FBA)?uint(c.a)|128u:uint(c.a+0.01))/255.0);
    factor=vec4(vec3(over),keep_alpha?1.0:0.0);
}
