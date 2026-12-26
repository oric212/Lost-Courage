#version 450
// Where the picture's alpha has its top bit set, for the destination alpha test (kept in the stencil buffer).
layout(set=1,binding=0) uniform sampler2D picture;
void main() {if(texelFetch(picture,ivec2(gl_FragCoord.xy),0).a<127.5/255.0)discard;}
