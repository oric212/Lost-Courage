// One draw's state, as scene_renderer.cpp fills it (struct StateData).
struct State {
    vec4 target;  // To clip space: x and y offset in the game's pixels, 2 / the target's size in them.
    vec4 texture; // The texture's size in texels; for a buffer, its pixels per texel.
    vec4 region;  // Texel clamp: least and most x and y. TWO_TONE: where on the strip its two tones meet, then its lit band, its dark one and the one between.
    uvec4 mode;   // Flags (below); alpha test (compare, reference << 8, when it fails << 16); ALPHA; FBMSK.
    uvec4 more;   // First entry of the palette; TEXA; cut-outs ("Edge smoothing: High"): 1 their whole pixels, 2 those covered in part; the target's pixels per game pixel are in `scale`.
    vec4 scale;   // The target's pixels per game pixel; the texture image's size in pixels.
    vec4 gain,offset; // An HD texture's colours fitted to the game's own (RECOLOUR).
};
const uint TEXTURED=1u,TCC=2u,DECAL=4u,TEXELS=8u,INDEXED=16u,BUFFER=32u,BUFFER_INDEX=64u,LINEAR=128u,WRAP_S=256u,WRAP_T=512u;
const uint FBA=1024u,FEEDBACK=2048u,BLENDED=4096u,WRAP_COLOUR=8192u,SHORT_TARGET=16384u,SHORT_TEXTURE=32768u,REDUCE=65536u;
const uint DATE=131072u,DATM=262144u,REDUCED_TEXTURE=524288u,HIGHLIGHT=1048576u,TEXTURE24=2097152u,DEPTH_TO_ALPHA=4194304u;
const uint REGION_REPEAT_S=8388608u,REGION_REPEAT_T=16777216u,INK=33554432u,RECOLOUR=67108864u;
const uint HD=536870912u; // From the HD pack: `texture.zw` is its size over the game's.
const uint TWO_TONE=1073741824u,EDGE_LIGHT=2147483648u; // Fighters (BT2_FIGHTER_SHADING, BT2_FIGHTER_EDGE_LIGHT).
const uint SMOKE_SOFT=134217728u,SMOKE_DETAIL=268435456u; // Smoke and dust, as gs/gpu/native/glow.cpp has them (BT2_SMOKE).
layout(std430,set=0,binding=1) readonly buffer States {State states[];};
layout(push_constant) uniform Push {uint state,constants,first,program;vec2 half_texel;} push;
