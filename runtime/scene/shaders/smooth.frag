#version 450
// Smooth edges: where the depth shows that one thing ends in front of another, the pixel takes its share of its neighbour
// across the edge. The share comes from how far along the edge its steps are. Textures and the display are left alone:
// there the depth has no break (a plane's is even across the screen).
// `fine` ("Edge smoothing: High"): every hard step of light in the scene, so also the borders of the fighters' shading, leaves and
// what is far away and small.
layout(set=1,binding=0) uniform sampler2D picture;
layout(set=1,binding=1) uniform sampler2D depth;
layout(push_constant) uniform Push {uint fine;};
layout(location=0) out vec4 result;

float light(vec3 c) {return sqrt(dot(c,vec3(0.299,0.587,0.114)));}
float lightAt(vec2 at) {return light(textureLod(picture,at,0.0).rgb);}
float deep(ivec2 at) {return texelFetch(depth,clamp(at,ivec2(0),textureSize(depth,0)-1),0).r;}
bool breaks(float a,float m,float b) {return abs(a+b-2.0*m)>0.01*max(m,max(a,b));}

void main() {
    const ivec2 p=ivec2(gl_FragCoord.xy);
    const float d=deep(p);
    const bool ends=breaks(deep(p-ivec2(1,0)),d,deep(p+ivec2(1,0))) || breaks(deep(p-ivec2(0,1)),d,deep(p+ivec2(0,1)));
    if(!ends && fine==0u)discard;
    const vec2 texel=1.0/vec2(textureSize(picture,0)),at=gl_FragCoord.xy*texel;
    const float m=lightAt(at);
    const float n=lightAt(at+vec2(0,-1)*texel),s=lightAt(at+vec2(0,1)*texel),w=lightAt(at+vec2(-1,0)*texel),e=lightAt(at+vec2(1,0)*texel);
    const float low=min(m,min(min(n,s),min(w,e))),high=max(m,max(max(n,s),max(w,e)));
    if(high-low<(ends?max(0.03,high*0.08):max(0.05,high*0.12)))discard;
    const float nw=lightAt(at+vec2(-1,-1)*texel),ne=lightAt(at+vec2(1,-1)*texel),sw=lightAt(at+vec2(-1,1)*texel),se=lightAt(at+vec2(1,1)*texel);
    const float across_rows=abs(nw+sw-2.0*w)+2.0*abs(n+s-2.0*m)+abs(ne+se-2.0*e);
    const float across_columns=abs(nw+ne-2.0*n)+2.0*abs(w+e-2.0*m)+abs(sw+se-2.0*s);
    const bool level=across_rows>=across_columns; // The edge runs along a row.
    // The side of the pixel the edge is on.
    const float before=level?n:w,after=level?s:e;
    const bool first=abs(before-m)>=abs(after-m);
    const float change=max(abs(before-m),abs(after-m))*0.25;
    const vec2 to_side=(level?vec2(0,1):vec2(1,0))*texel*(first?-1.0:1.0),along=(level?vec2(1,0):vec2(0,1))*texel;
    const float middle=0.5*((first?before:after)+m);
    // Along the line between the two rows until its light is another edge's.
    const float strides[12]=float[](1.0,1.0,1.0,1.0,1.5,2.0,2.0,2.0,2.0,4.0,4.0,8.0);
    const vec2 start=at+to_side*0.5;
    float back=0.0,forth=0.0,end_back=0.0,end_forth=0.0;bool found_back=false,found_forth=false;
    for(int i=0;i<12 && !(found_back && found_forth);++i) {
        if(!found_back) {back+=strides[i];end_back=lightAt(start-along*back)-middle;found_back=abs(end_back)>=change;}
        if(!found_forth) {forth+=strides[i];end_forth=lightAt(start+along*forth)-middle;found_forth=abs(end_forth)>=change;}
    }
    const bool nearer_back=back<forth;
    const float near=min(back,forth),end=nearer_back?end_back:end_forth;
    float share=(end<0.0)!=(m-middle<0.0)?0.5-near/(back+forth):0.0;
    // What is thinner than a pixel has no line to follow: some of its surroundings.
    const float around=(2.0*(n+s+w+e)+nw+ne+sw+se)/12.0;
    const float thin=smoothstep(0.0,1.0,clamp(abs(around-m)/(high-low),0.0,1.0));
    // Inside a surface only lines count, not the grain of its texture, which would get soft.
    if(ends)share=max(share,thin*thin*(fine!=0u?0.75:0.5)); else if(back+forth<6.0)discard;
    result=vec4(textureLod(picture,at+to_side*share,0.0).rgb,0.0);
}
