// Native pass "glow" (runtime/gs/gpu/native/glow.cpp): a run of textured triangles blended into a PSMCT32 frame
// ((Cs - 0) x C / 128 + Cd, or (Cs - Cd) x C / 128 + Cd), depth-tested without depth writes, drawn per game pixel
// with super-sampling. The triangles are taken in order; per sample: coverage on the renderer's sample grid with the
// GS's top-left rule, the depth test against the depth buffer's samples, the colour (texture and vertex colour at
// the sample, as the renderer interpolates them), the blend. GS memory as paraLLEl-GS holds it: per 32-bit word the resolved value, the super-sample reference one plane
// on, sample s at plane s + 2; a pixel keeps samples only where they differ and is resolved as the renderer does.
layout(local_size_x = 8, local_size_y = 8) in;
// Samples per pixel, 4 or 16, a constant: the loops over samples unroll and the samples stay in registers.
layout(constant_id = 0) const uint SAMPLES = 16u;
// What the run needs besides, a constant so the others do not carry it (it cost them a tenth): 1 smoke, 2 replacements'
// colours, 4 a frame mask that splits a colour or sums that wrap instead of stopping at 255.
layout(constant_id = 1) const uint FEATURES = 7u;
const bool SMOKE = (FEATURES & 1u) != 0u, RECOLOUR = (FEATURES & 2u) != 0u, GENERAL = (FEATURES & 4u) != 0u;
// Samples shaded together: at 16x a 2 x 2 quarter of the pixel (samples 4g to 4g + 3), at 4x each sample.
const uint GROUP = SAMPLES == 16u ? 4u : 1u;

layout(set = 0, binding = 0, std430) buffer GSMemory { uint words[]; };

// A triangle counter-clockwise, with what is the same for all its pixels worked out before (glow.cpp): each value is a
// plane, its size at the first sample of the box's first pixel and its steps.
struct Triangle
{
	ivec4 x;      // Vertices' x in 1/16 pixels (after the offset); w: the first pixel's x of the box.
	ivec4 y;      // y; w: the box's first pixel y.
	uvec4 info;   // x: flags; y: FIX, or for smoke the fade (float bits); z: frame mask; w: texture slot.
	uvec4 box;    // x: the box's last pixel x (low 16 bits) and y (high 16 bits).
	vec4 low, high, right, down; // Four edges: least and largest over the first pixel's samples; steps a pixel.
	vec4 place, place_x, place_y;    // Depth, S, T and Q (S and T in texels, times Q); steps in 1/16 pixels.
	vec4 colour, colour_x, colour_y; // The vertices' colour.
};

layout(set = 0, binding = 1, std430) readonly buffer Triangles { Triangle triangles[]; };

struct Slot
{
	vec4 scale;  // Texels to the image's coordinates: xy multiply, zw add.
	vec4 size;   // Width and height in texels; z, w non-zero: S, T clamped to the region.
	vec4 region; // The first and last texels of the clamp (x, y, x, y), as the renderer clamps: to their middles.
	vec4 gain;   // A replacement's colours to the texture's own lighting: colour * gain + offset (0 to 255).
	vec4 offset;
};

layout(set = 0, binding = 2, std140) uniform Pass
{
	uvec4 area;     // First pixel x, y; size in pixels.
	uvec4 buffers;  // The frame's block and width; the depth buffer's block and width (64-word blocks, 64-pixel units).
	uvec4 memory;   // Words per plane, samples per pixel, reference planes (present), depth format (0: 32, 1: 24).
	uvec4 run;      // First triangle, triangle count.
	Slot slots[SLOTS];
} pass;

layout(set = 0, binding = 3) uniform sampler2D texture0;
layout(set = 0, binding = 4) uniform sampler2D texture1;
layout(set = 0, binding = 5) uniform sampler2D texture2;
layout(set = 0, binding = 6) uniform sampler2D texture3;
layout(set = 0, binding = 7) uniform sampler2D texture4;
layout(set = 0, binding = 8) uniform sampler2D texture5;
layout(set = 0, binding = 9) uniform sampler2D texture6;
layout(set = 0, binding = 10) uniform sampler2D texture7;
#if SLOTS > 8
layout(set = 0, binding = 11) uniform sampler2D texture8;
layout(set = 0, binding = 12) uniform sampler2D texture9;
layout(set = 0, binding = 13) uniform sampler2D texture10;
layout(set = 0, binding = 14) uniform sampler2D texture11;
layout(set = 0, binding = 15) uniform sampler2D texture12;
layout(set = 0, binding = 16) uniform sampler2D texture13;
layout(set = 0, binding = 17) uniform sampler2D texture14;
layout(set = 0, binding = 18) uniform sampler2D texture15;
layout(set = 0, binding = 19) uniform sampler2D texture16;
layout(set = 0, binding = 20) uniform sampler2D texture17;
layout(set = 0, binding = 21) uniform sampler2D texture18;
layout(set = 0, binding = 22) uniform sampler2D texture19;
layout(set = 0, binding = 23) uniform sampler2D texture20;
layout(set = 0, binding = 24) uniform sampler2D texture21;
layout(set = 0, binding = 25) uniform sampler2D texture22;
layout(set = 0, binding = 26) uniform sampler2D texture23;
layout(set = 0, binding = 27) uniform sampler2D texture24;
layout(set = 0, binding = 28) uniform sampler2D texture25;
layout(set = 0, binding = 29) uniform sampler2D texture26;
layout(set = 0, binding = 30) uniform sampler2D texture27;
#endif

const uint FLAG_GOURAUD = 1u, FLAG_PERSPECTIVE = 2u, FLAG_TCC = 4u, FLAG_COLCLAMP = 8u, FLAG_FIX = 16u;
const uint FLAG_ZTEST = 32u, FLAG_ZGREATER = 64u, FLAG_MINUS_DESTINATION = 128u, FLAG_PARALLELOGRAM = 256u;
const uint FLAG_PER_SAMPLE = 512u, FLAG_SOFT = 1024u, FLAG_DETAIL = 2048u;

vec4 sample_slot(uint slot, vec2 uv)
{
	switch (slot)
	{
	case 0u: return textureLod(texture0, uv, 0.0);
	case 1u: return textureLod(texture1, uv, 0.0);
	case 2u: return textureLod(texture2, uv, 0.0);
	case 3u: return textureLod(texture3, uv, 0.0);
	case 4u: return textureLod(texture4, uv, 0.0);
	case 5u: return textureLod(texture5, uv, 0.0);
	case 6u: return textureLod(texture6, uv, 0.0);
	case 7u: return textureLod(texture7, uv, 0.0);
#if SLOTS > 8
	case 8u: return textureLod(texture8, uv, 0.0);
	case 9u: return textureLod(texture9, uv, 0.0);
	case 10u: return textureLod(texture10, uv, 0.0);
	case 11u: return textureLod(texture11, uv, 0.0);
	case 12u: return textureLod(texture12, uv, 0.0);
	case 13u: return textureLod(texture13, uv, 0.0);
	case 14u: return textureLod(texture14, uv, 0.0);
	case 15u: return textureLod(texture15, uv, 0.0);
	case 16u: return textureLod(texture16, uv, 0.0);
	case 17u: return textureLod(texture17, uv, 0.0);
	case 18u: return textureLod(texture18, uv, 0.0);
	case 19u: return textureLod(texture19, uv, 0.0);
	case 20u: return textureLod(texture20, uv, 0.0);
	case 21u: return textureLod(texture21, uv, 0.0);
	case 22u: return textureLod(texture22, uv, 0.0);
	case 23u: return textureLod(texture23, uv, 0.0);
	case 24u: return textureLod(texture24, uv, 0.0);
	case 25u: return textureLod(texture25, uv, 0.0);
	case 26u: return textureLod(texture26, uv, 0.0);
	case 27u: return textureLod(texture27, uv, 0.0);
#endif
	default: return vec4(0.0);
	}
}

// The PSMCT32 word of pixel p (64 x 32 pixel pages of 32 blocks, 8 x 8 pixel blocks); Z formats take the same layout
// with the block index XORed by 0x18.
uint word_at(uint block, uint width, uvec2 p, uint block_xor)
{
	uint bx = (p.x & 63u) >> 3u, by = (p.y & 31u) >> 3u;
	uint b = ((bx & 1u) | ((by & 1u) << 1u) | ((bx & 2u) << 1u) | ((by & 2u) << 2u) | ((bx & 4u) << 2u)) ^ block_xor;
	uint px = p.x & 7u, py = p.y & 7u;
	uint pixel = (px & 1u) | ((py & 1u) << 1u) | ((px & 6u) << 1u) | ((py & 6u) << 3u);
	return (block * 64u + ((p.y >> 5u) * width + (p.x >> 6u)) * 2048u + b * 64u + pixel) & 0xFFFFFu;
}

// Sample s's place in the pixel as the renderer lays it out (bits 0 and 2 are y, bits 1 and 3 are x), in 1/16 pixels.
ivec2 sample_offset(uint s, uint side)
{
	uint x = ((s >> 1u) & 1u) | ((s >> 2u) & 2u), y = (s & 1u) | ((s >> 1u) & 2u);
	return ivec2(x, y) * int(16u / side);
}

// The edge from a to b at p, positive inside for a counter-clockwise triangle. Evaluated with its ends in one order
// whichever way round it is asked for, then signed: two triangles sharing an edge get exactly opposite values, so the
// tie rule gives a sample on it to one of them.
float edge(ivec2 a, ivec2 b, ivec2 p)
{
	bool flip = a.y > b.y || (a.y == b.y && a.x > b.x);
	ivec2 lo = flip ? b : a, hi = flip ? a : b;
	float v = float(hi.x - lo.x) * float(p.y - lo.y) - float(hi.y - lo.y) * float(p.x - lo.x);
	return flip ? -v : v;
}

// A sample exactly on an edge belongs to one of the two triangles sharing it: d and -d give opposite answers.
bool owns_tie(ivec2 d)
{
	return d.y < 0 || (d.y == 0 && d.x > 0);
}

// Value noise, 0 to 1, over a grid of whole numbers, smooth between them.
float noise(vec2 p)
{
	vec2 cell = floor(p), f = p - cell;
	f = f * f * (3.0 - 2.0 * f);
	vec4 h = vec4(cell.x, cell.x + 1.0, cell.x, cell.x + 1.0) * 0.1031 + vec4(cell.y, cell.y, cell.y + 1.0, cell.y + 1.0) * 0.1737;
	h = fract(h);
	h *= h + 33.33;
	h *= h + h;
	h = fract(h);
	return mix(mix(h.x, h.y, f.x), mix(h.z, h.w, f.x), f.y);
}

vec4 channels(uint c)
{
	return vec4(c & 255u, (c >> 8u) & 255u, (c >> 16u) & 255u, c >> 24u);
}

uint pack(vec4 c)
{
	uvec4 r = uvec4(c);
	return r.x | (r.y << 8u) | (r.z << 16u) | (r.w << 24u);
}

void main()
{
	// One lane a pixel, an 8 x 8 pixel tile a workgroup. (Four lanes a pixel, each with a quarter of the samples, were
	// measured slower: each lane shades the triangle again.)
	uvec2 local = gl_GlobalInvocationID.xy;
	if (any(greaterThanEqual(local, pass.area.zw)))
		return;
	uvec2 p = pass.area.xy + local;
	uint plane = pass.memory.x;
	const uint side = SAMPLES == 4u ? 2u : 4u;

	uint ci = word_at(pass.buffers.x, pass.buffers.y, p, 0u);
	uint zi = word_at(pass.buffers.z, pass.buffers.w, p, 0x18u);
	uint z_mask = pass.memory.w == 1u ? 0xFFFFFFu : ~0u;

	// The pixel's samples, read when the first triangle reaches it.
	// They stay apart as numbers from 0 to 255 until the end: unpacked and packed again for each of up to 80 layers they
	// cost more than the blending.
	vec3 rgb[SAMPLES];
	float alpha[SAMPLES];
	uint depth[SAMPLES];
	uint nearest_depth = 0u, farthest_depth = ~0u; // The largest and the smallest of them.
	// Glow that covers a whole group is summed here and added to its samples once: sums of positive layers that stop at
	// 255 come out the same in any order.
	vec3 glow[SAMPLES / GROUP];
	[[unroll]] for (uint g = 0u; g < SAMPLES / GROUP; g++)
		glow[g] = vec3(0.0);
	bool loaded = false, changed = false;

	ivec2 base = ivec2(p) * 16;
	int reach = 16 - int(16u / side); // The last sample's offset in the pixel, in 1/16 pixels.
	ivec2 tile_lo = ivec2(pass.area.xy + gl_WorkGroupID.xy * 8u), tile_hi = tile_lo + 7;
	for (uint n = pass.run.x; n < pass.run.x + pass.run.y; n++)
	{
		// The triangle's box: against the workgroup's tile (the same for all its pixels), then the pixel.
		ivec2 lo = ivec2(triangles[n].x.w, triangles[n].y.w);
		uint packed = triangles[n].box.x;
		ivec2 hi = ivec2(packed & 0xFFFFu, packed >> 16u);
		if (any(lessThan(tile_hi, lo)) || any(greaterThan(tile_lo, hi)))
			continue;
		if (any(lessThan(ivec2(p), lo)) || any(greaterThan(ivec2(p), hi)))
			continue;

		// Whole pixels in or out by the edges' range over the pixel's samples, with a margin over the rounding (a sample on
		// an edge is decided by the tie rule below).
		const float margin = 4096.0;
		vec2 from_box = vec2(ivec2(p) - lo);
		vec4 along = triangles[n].right * from_box.x + triangles[n].down * from_box.y;
		if (any(lessThan(triangles[n].high + along, vec4(-margin))))
			continue;
		bool inside = all(greaterThan(triangles[n].low + along, vec4(margin)));

		// The pixel's covered samples.
		uint covered = (1u << SAMPLES) - 1u;
		if (!inside)
		{
			// The outline's edges: a triangle's three, or a parallelogram's four (the renderer's: its fourth corner opposite
			// vertex 0, at v1 + v2 - v0).
			ivec3 xs = triangles[n].x.xyz, ys = triangles[n].y.xyz;
			ivec2 v0 = ivec2(xs.x, ys.x), v1 = ivec2(xs.y, ys.y), v2 = ivec2(xs.z, ys.z), d = v1 + v2 - v0;
			bool parallelogram = (triangles[n].info.x & FLAG_PARALLELOGRAM) != 0u;
			int edges = parallelogram ? 4 : 3;
			ivec2 from[4] = parallelogram ? ivec2[4](v0, v1, d, v2) : ivec2[4](v1, v2, v0, v0);
			ivec2 to[4] = parallelogram ? ivec2[4](v1, d, v2, v0) : ivec2[4](v2, v0, v1, v0);
			covered = 0u;
			[[unroll]] for (uint s = 0u; s < SAMPLES; s++)
			{
				ivec2 q = base + sample_offset(s, side);
				bool in_all = true;
				[[unroll]] for (int k = 0; k < 4; k++)
				{
					if (k >= edges)
						break;
					float at = edge(from[k], to[k], q);
					in_all = in_all && (at > 0.0 || (at == 0.0 && owns_tie(to[k] - from[k])));
				}
				if (in_all)
					covered |= 1u << s;
			}
			if (covered == 0u)
				continue;
		}
		uint flags = triangles[n].info.x;
		uint slot_index = triangles[n].info.w;
		Slot slot = pass.slots[slot_index];
		bool minus_destination = (flags & FLAG_MINUS_DESTINATION) != 0u;
		uint mask = triangles[n].info.z;
		// The colour is shaded per sample at 4x and per quarter of the pixel at 16x (below), as the renderer interpolates
		// these triangles' attributes per sample: shaded once per pixel, everything the pass draws (clouds, a dashing
		// fighter's afterimages, glows, the water's shimmer) came out in game-pixel blocks at 16x; per quarter it costs a
		// third less than per sample (fewer texture reads: 0.80 to 0.54 ms a call in fight 1, 2026-12-20) and the user
		// found it to look the same. Coordinates per sample of a replacement (2D art) are centred as the renderer
		// centres them: their samples' average at the pixel. (The renderer shades once per pixel what it takes for flat
		// 2D art, equal depths without perspective, unless its depth lies among the render pass's 3D; the runs this pass
		// takes are drawn among the scene's 3D.)
		vec2 shift = (flags & FLAG_PER_SAMPLE) != 0u ? vec2(float(16u / side) * float(side - 1u) * 0.5) : vec2(0.0);
		bool z_test = (flags & FLAG_ZTEST) != 0u, z_greater = (flags & FLAG_ZGREATER) != 0u;
		vec2 first = from_box * 16.0;
		vec4 place = triangles[n].place, place_x = triangles[n].place_x, place_y = triangles[n].place_y;
		place += place_x * first.x + place_y * first.y;
		float z0 = place.x, zx = place_x.x, zy = place_y.x;

		if (!loaded)
		{
			bool colour_samples = words[ci + plane] == ~0u;
			bool depth_samples = (words[zi + plane] & z_mask) == z_mask;
			[[unroll]] for (uint s = 0u; s < SAMPLES; s++)
			{
				vec4 c = channels(colour_samples ? words[ci + (s + 2u) * plane] : words[ci]);
				rgb[s] = c.rgb;
				alpha[s] = c.a;
				depth[s] = (depth_samples ? words[zi + (s + 2u) * plane] : words[zi]) & z_mask;
				nearest_depth = max(nearest_depth, depth[s]);
				farthest_depth = min(farthest_depth, depth[s]);
			}
			loaded = true;
		}
		// The samples the triangle covers and whose depth test passes.
		// The depth is a plane: its ends over the pixel's samples decide for all of them where they can.
		uint passed = covered;
		if (z_test)
		{
			vec2 low = mix(vec2(0.0), vec2(float(reach)), lessThan(vec2(zx, zy), vec2(0.0))), high = float(reach) - low;
			uint z_low = uint(clamp(floor(z0 + zx * low.x + zy * low.y), 0.0, float(z_mask)));
			uint z_high = uint(clamp(floor(z0 + zx * high.x + zy * high.y), 0.0, float(z_mask)));
			if (z_greater ? z_high <= farthest_depth : z_high < farthest_depth)
				continue;
			if (z_greater ? z_low <= nearest_depth : z_low < nearest_depth)
			{
				passed = 0u;
				[[unroll]] for (uint s = 0u; s < SAMPLES; s++)
				{
					vec2 o = vec2(sample_offset(s, side));
					uint z = uint(clamp(floor(z0 + zx * o.x + zy * o.y), 0.0, float(z_mask)));
					if (z_greater ? z > depth[s] : z >= depth[s])
						passed |= 1u << s;
				}
				passed &= covered;
				if (passed == 0u)
					continue;
			}
		}
		// Smoke fades only where the scene is near behind it: nowhere in the pixel if not before its nearest sample.
		bool soft = SMOKE && (flags & FLAG_SOFT) != 0u;
		float fade = uintBitsToFloat(triangles[n].info.y), still = soft ? 0.5 : 0.0;
		if (soft)
			soft = ((z0 + min(zx, 0.0) * float(reach) + min(zy, 0.0) * float(reach) + 49.0) / (float(nearest_depth) + 49.0) - 1.0) * fade < 1.001;
		const uint group_bits = (1u << GROUP) - 1u;
		bool writes_alpha = (mask >> 24u) == 0u, gouraud = (flags & FLAG_GOURAUD) != 0u;
		vec4 vertex = triangles[n].colour, vertex_x = vec4(0.0), vertex_y = vec4(0.0);
		if (gouraud)
		{
			vertex_x = triangles[n].colour_x;
			vertex_y = triangles[n].colour_y;
			vertex += vertex_x * first.x + vertex_y * first.y + 0.5;
		}
		// Shaded once per group of GROUP samples (at 16x a quarter of the pixel, at its four samples' centre), blended
		// per sample.
		[[unroll]] for (uint g = 0u; g < SAMPLES / GROUP; g++)
		{
			uint bits = (passed >> (g * GROUP)) & ((1u << GROUP) - 1u);
			if (bits == 0u)
				continue;
			// A quarter's samples sit 4 apart in 1/16 pixels from (8, 8) times its x (bit 1 of g) and y (bit 0).
			vec2 at = (GROUP == 1u ? vec2(sample_offset(g, side)) :
			           vec2(8.0 * float(g >> 1u) + 2.0, 8.0 * float(g & 1u) + 2.0)) - shift;
			vec4 tint = gouraud ? floor(vertex + vertex_x * at.x + vertex_y * at.y) : vertex;
			vec3 stq = place.yzw + place_x.yzw * at.x + place_y.yzw * at.y;
			vec2 texels = (flags & FLAG_PERSPECTIVE) != 0u ? stq.xy / stq.z : stq.xy;
			vec2 clamped = clamp(texels, slot.region.xy + 0.5, slot.region.zw + 0.5);
			texels = mix(texels, clamped, notEqual(slot.size.zw, vec2(0.0)));
			// Smoke's finer detail: its small texture is drawn many times its size. The place on the texture is bent by a
			// coarse noise (wisps instead of round blobs), and a finer one, over the texture as well so it moves with the
			// puff, thins it where it is half clear and shades it.
			vec2 fine = vec2(0.0);
			if (SMOKE && (flags & FLAG_DETAIL) != 0u)
			{
				vec2 place = texels / slot.size.xy * 7.0;
				vec2 bend = vec2(noise(place + 11.0), noise(place + 47.0)) - 0.5;
				texels += bend * slot.size.xy * 0.08;
				fine = place * 2.3 + bend * 2.0;
			}
			vec4 texel = sample_slot(slot_index, texels * slot.scale.xy + slot.scale.zw) * 255.0;
			if (RECOLOUR)
				texel = clamp(texel * slot.gain + slot.offset, 0.0, 255.0);
			texel = floor(texel + 0.5);
			// Clear there: adds nothing.
			if (!GENERAL && !writes_alpha && texel.a == 0.0 && (flags & (FLAG_TCC | FLAG_FIX)) == FLAG_TCC)
				continue;
			if (SMOKE && (flags & FLAG_DETAIL) != 0u)
			{
				float detail = noise(fine) * 0.55 + noise(fine * 2.1 + 5.0) * 0.3 + noise(fine * 4.3 + 9.0) * 0.15 - 0.5;
				float a = min(texel.a / 128.0, 1.0);
				texel.a = floor(clamp(texel.a + detail * a * (1.0 - a * 0.6) * 200.0, 0.0, 255.0));
				texel.rgb = floor(clamp(texel.rgb * (1.0 + detail * 0.45), 0.0, 255.0));
			}
			// MODULATE.
			vec4 source = min(floor(texel * tint / 128.0), vec4(255.0));
			if ((flags & FLAG_TCC) == 0u)
				source.a = tint.a;
			float factor = (flags & FLAG_FIX) != 0u ? float(triangles[n].info.y) : source.a;
			vec3 term = floor(source.rgb * factor / 128.0);
			if (!GENERAL && !minus_destination && !writes_alpha && bits == group_bits)
			{
				glow[g] += term;
				changed = true;
				continue;
			}
			if (!GENERAL && minus_destination)
			{
				[[unroll]] for (uint i = 0u; i < GROUP; i++)
					rgb[g * GROUP + i] = min(rgb[g * GROUP + i] + glow[g], vec3(255.0));
				glow[g] = vec3(0.0);
			}
			[[unroll]] for (uint i = 0u; i < GROUP; i++)
			{
				uint s = g * GROUP + i;
				if ((bits & (1u << i)) == 0u)
					continue;
				vec3 dest = rgb[s];
				float weight = factor, nearest = still; // Rounded down as the GS does; what fades to the nearest, or
				                                      // each of a puff's faint layers would darken the frame a step.
				if (soft)
				{
					// Depths fall as one over the distance (the game's: 3.26 million over it, less 49): how much farther
					// the scene is than the puff, in parts of the puff's distance, times the fade.
					vec2 o = vec2(sample_offset(s, side));
					float z = z0 + zx * o.x + zy * o.y + 49.0;
					float behind = clamp((z / (float(depth[s]) + 49.0) - 1.0) * fade, 0.0, 1.0);
					weight *= behind * behind * (3.0 - 2.0 * behind);
				}
				// (Cs - 0) x C / 128 + Cd, or (Cs - Cd) x C / 128 + Cd.
				vec3 sum = (minus_destination ? floor((source.rgb - dest) * weight / 128.0 + nearest) : term) + dest;
				if (!GENERAL)
				{
					rgb[s] = clamp(sum, vec3(0.0), vec3(255.0));
					if (writes_alpha)
						alpha[s] = source.a;
					continue;
				}
				sum = (flags & FLAG_COLCLAMP) != 0u ? clamp(sum, vec3(0.0), vec3(255.0)) : mod(sum, 256.0);
				vec4 result = channels((pack(vec4(sum, source.a)) & ~mask) | (pack(vec4(dest, alpha[s])) & mask));
				rgb[s] = result.rgb;
				alpha[s] = result.a;
			}
			changed = true;
		}
	}
	if (!changed)
		return;

	uint colour[SAMPLES];
	[[unroll]] for (uint s = 0u; s < SAMPLES; s++)
		colour[s] = pack(vec4(min(rgb[s] + glow[s / GROUP], vec3(255.0)), alpha[s]));

	// Samples kept only where they differ.
	bool differ = false;
	[[unroll]] for (uint s = 1u; s < SAMPLES; s++)
		differ = differ || colour[s] != colour[0];
	if (!differ)
	{
		words[ci] = colour[0];
		words[ci + plane] = 0u;
		return;
	}
	vec4 sum[SAMPLES];
	[[unroll]] for (uint s = 0u; s < SAMPLES; s++)
	{
		words[ci + (s + 2u) * plane] = colour[s];
		sum[s] = unpackUnorm4x8(colour[s]);
	}
	// The renderer's resolve: sums of samples a half, a quarter ... of the samples apart, as sample 0 sees them.
	[[unroll]] for (uint stride = SAMPLES >> 1u; stride >= 1u; stride >>= 1u)
	{
		vec4 next[SAMPLES];
		[[unroll]] for (uint s = 0u; s < SAMPLES; s++)
			next[s] = sum[s] + sum[s ^ stride];
		[[unroll]] for (uint s = 0u; s < SAMPLES; s++)
			sum[s] = next[s];
	}
	words[ci] = packUnorm4x8(sum[0] / float(SAMPLES));
	words[ci + plane] = ~0u;
}
