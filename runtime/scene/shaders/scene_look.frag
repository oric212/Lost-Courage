#version 450
// The PC version's look of a fight, as the original renderer's (runtime/gs/gpu/native/shaders/look.comp), for the new one:
// lit by its blasts and beams, darker where things meet, richer in colour. STEP 0 finds each light's colour in the
// picture (a pixel a light), STEP 4 how far away each of the game's
// pixels is and whether it is a fighter's, STEP 1 from that how closed in it is, STEP 3 the most of it
// around each (mostly none, and nothing to work out for the picture's many pixels there), STEP 2 shades the picture.
layout(constant_id=0) const uint STEP=0u;
struct View
{
	vec4 lens;  // x = lens.x * X / Z + lens.z, y alike with y and w: from the view to the screen, in game pixels.
	vec4 depth; // The stored depth is x / Z + y; z: the largest Z that is not the sky's.
	ivec4 area; // First and last pixel across; first light, and the one after the last.
};
struct Light
{
	vec4 from; // In the view; w: the radius.
	vec4 to;   // w: how much of it, 0 to 1.
	vec4 line; // The same two points on the screen.
	vec4 size; // Their radii there; z: how far it reaches in the view.
};
layout(std430,set=0,binding=0) readonly buffer Look {View views[2];Light lights[32];} look;
layout(push_constant) uniform Push {uint parts,view_count,light_count,veiled;vec2 scale;} push; // Parts: 1 light, 2 shadows, 4 colours; the picture's pixels per game pixel.
layout(set=1,binding=0) uniform sampler2D picture;
layout(set=1,binding=1) uniform sampler2D depth;
layout(set=1,binding=2) uniform sampler2D parts;     // Its alpha: the number of a fighter's part, 0 elsewhere.
layout(set=1,binding=3) uniform sampler2D light_colours;
layout(set=1,binding=4) uniform sampler2D closed;    // How closed in (-1: a fighter), and how far away; for STEP 1 what STEP 4 wrote.
layout(set=1,binding=5) uniform sampler2D most;      // The most closed in of the 5 x 5 around.
layout(set=1,binding=6) uniform sampler2D veil;      // How much of the scene shows through its smoke, where push.veiled.
layout(location=0) out vec4 result;

ivec2 fine(vec2 p) {return clamp(ivec2(p*push.scale),ivec2(0),textureSize(depth,0)-1);}
vec3 colourAt(vec2 p) {return texelFetch(picture,fine(p),0).rgb;}
float depthAt(ivec2 p) {return texelFetch(depth,p,0).r*16777216.0;}
bool is_fighter(vec2 p) {return texelFetch(parts,clamp(ivec2(p*push.scale),ivec2(0),textureSize(parts,0)-1),0).a>0.002;}

float luma(vec3 c) { return dot(c, vec3(0.299, 0.587, 0.114)); }
float highest(vec3 c) { return max(c.r, max(c.g, c.b)); }
float lowest(vec3 c) { return min(c.r, min(c.g, c.b)); }

// How far away a stored depth is; 0 for the sky, which leaves the depth as it was cleared.
float distance_of(View v,float z)
{
	float d=z-v.depth.y;
	if (z<=0.0 || d<=0.0)
		return 0.0;
	float away=v.depth.x/d;
	return away<v.depth.z?away:0.0;
}
vec3 place(View v, vec2 p, float away) { return vec3((p - v.lens.zw) / v.lens.xy * away, away); }

const vec2 spiral[8] = vec2[](vec2(1.0, 0.0), vec2(0.7071, 0.7071), vec2(0.0, 1.0), vec2(-0.7071, 0.7071),
                              vec2(0.9239, 0.3827), vec2(0.3827, 0.9239), vec2(-0.3827, 0.9239), vec2(-0.9239, 0.3827));

// The colour of light n: the mean of the picture along it, bright and coloured places far more than others (a beam's
// middle is white, its colour is at its rim), and how strong it is: how bright the brightest of it.
vec4 measure(uint n)
{
	Light l = look.lights[n];
	vec3 sum = vec3(0.0);
	float weights = 0.0, bright = 0.0, brights = 0.0;
	for (int i = 0; i < 16; i++)
	{
		float t = (float(i) + 0.5) / 16.0;
		vec2 middle = mix(l.line.xy, l.line.zw, t);
		float size = mix(l.size.x, l.size.y, t);
		for (int k = 0; k < 16; k++)
		{
			vec2 p = middle + spiral[(k + i) & 7] * ((k & 1) == 0 ? 1.0 : -1.0) * size * (0.1 + 1.1 * float(k) / 15.0);
			if (any(lessThan(p, vec2(0.0))) || any(greaterThanEqual(p, vec2(512.0, 448.0))))
				continue;
			vec3 c = colourAt(p);
			float h = highest(c), s = h - lowest(c);
			float w = h * h * h * h * (0.05 + s);
			sum += c * w;
			weights += w;
			w = h * h * h * h;
			w *= w;
			bright += luma(c) * w;
			brights += w;
		}
	}
	if (weights <= 0.0001)
		return vec4(0.0);
	vec3 c = sum / weights;
	c = pow(c / max(highest(c), 0.001), vec3(1.8)); // The mean is paler than the light looks.
	return vec4(c, smoothstep(0.5, 0.85, bright / max(brights, 0.0001)) * l.to.w);
}

// The light that reaches a place.
vec3 lit(View v, vec3 at)
{
	vec3 sum = vec3(0.0);
	for (int n = v.area.z; n < v.area.w; n++)
	{
		Light l = look.lights[n];
		vec4 c = texelFetch(light_colours, ivec2(n, 0), 0);
		if (c.w <= 0.0)
			continue;
		vec3 along = l.to.xyz - l.from.xyz;
		float t = clamp(dot(at - l.from.xyz, along) / max(dot(along, along), 0.0001), 0.0, 1.0);
		vec3 to_light = l.from.xyz + along * t - at;
		float away = length(to_light);
		// Strong close to it, with a long weak end that is gone at the reach.
		float gap = max(away - l.from.w, 0.0), far = gap / l.size.z, near = gap / (14.0 + 2.0 * l.from.w);
		if (far >= 1.0)
			continue;
		float fade = 1.0 - far * far;
		fade = fade * fade / (1.0 + near * near);
		// Which way a surface faces is not asked: from single pixels of these few large triangles it comes out in blocks.
		// But what the light is behind of shows its other side: it gets less.
		float before = dot(to_light, -normalize(at)) / max(away, 0.001);
		sum += c.rgb * (3.0 * c.w * fade * (0.7 + 0.3 * before));
	}
	// Many at once grow together slowly, and none turns a surface into its own colour altogether.
	return 0.45 * (1.0 - exp(-sum / 0.45));
}

const float shadow_reach = 7.0; // How near things must be to darken each other, in the world.
const float touch_reach = 3.0;  // The same for a fighter and the ground: only where he touches it, not a smudge behind him.

// How closed in a place is, 0 to 1. Opposite neighbours are taken together: on a flat slope one lies as far to the front
// as the other to the back, which makes nothing; only a place with something to its front on one side, and not as much to
// the back on the other, is in a corner. Neighbours farther than the reach are other things and count nothing.
float closed_in(View v, vec2 p, vec3 at)
{
	// Each pixel of a square of 4 x 4 looks another way; shadow() takes the mean of such a square.
	int order = (int(p.x) & 3) * 5 + (int(p.y) & 3) * 7 & 15;
	float size = shadow_reach * v.lens.x / at.z;
	if (size < 1.5)
		return 0.0;
	size = min(size, 48.0);
	vec3 front = -normalize(at);
	float sum = 0.0;
	for (int i = 0; i < 8; i++)
	{
		float turn = (float(i) + (float(order) + 0.5) / 16.0) * 0.39269908; // Half a turn: the other half are the opposite ones.
		vec2 way = vec2(cos(turn), sin(turn));
		for (int ring = 0; ring < 4; ring++)
		{
			vec2 off = way * size * (float(ring) + 0.25 + 0.25 * (float((i * 5 + order) & 3) + 0.5)) / 4.0;
			off.y *= v.lens.y / v.lens.x;
			vec2 a = p + off, b = p - off;
			vec2 low = vec2(float(v.area.x), 0.0), high = vec2(float(v.area.y) + 0.99, 447.99);
			if (any(lessThan(min(a, b), low)) || any(greaterThan(max(a, b), high)))
				continue;
			float za = texelFetch(closed, ivec2(a), 0).r, zb = texelFetch(closed, ivec2(b), 0).r;
			if (za <= 0.0 || zb <= 0.0)
				continue;
			vec3 va = place(v, floor(a) + 0.5, za) - at, vb = place(v, floor(b) + 0.5, zb) - at;
			float da = length(va), db = length(vb);
			float ra = 1.6 * (texelFetch(closed, ivec2(a), 0).g > 0.5 ? touch_reach : shadow_reach), rb = 1.6 * (texelFetch(closed, ivec2(b), 0).g > 0.5 ? touch_reach : shadow_reach);
			float near = max(1.0 - da / ra, 0.0) * max(1.0 - db / rb, 0.0);
			float bend = 0.5 * dot(va / max(da, 0.001) + vb / max(db, 0.001), front);
			sum += smoothstep(0.24, 0.62, bend) * near; // The ground's own shallow folds are no corners.
		}
	}
	return clamp(sum / 32.0 * 4.0, 0.0, 1.0);
}

// How dark it is at the four corners of a pixel (left and right above, left and right below), so that its samples can go
// smoothly from one to the next. Each is the mean of the 4 x 4 pixels around the corner that are about as far away: a
// tree's leaves get one soft shade, and no edge is crossed. Fighters neither get it nor count: their shading is drawn in
// clean steps, which this made dirty in every fold.
vec4 shadow(View v, ivec2 p, float away)
{
	vec4 sum = vec4(0.0), weights = vec4(0.0);
	float reach = max(3.0, 0.06 * away);
	for (int y = -2; y <= 2; y++)
		for (int x = -2; x <= 2; x++)
		{
			ivec2 at = clamp(p + ivec2(x, y), ivec2(v.area.x, 0), ivec2(v.area.y, 447));
			vec2 c = texelFetch(closed, at, 0).rg;
			float w = c.y > 0.0 && c.x >= 0.0 ? max(1.0 - abs(c.y - away) / reach, 0.0) : 0.0;
			vec4 of = w * vec4(x < 2 && y < 2, x > -2 && y < 2, x < 2 && y > -2, x > -2 && y > -2);
			sum += c.x * of;
			weights += of;
		}
	// The weakest of it lies along the folds between the ground's large triangles: none of that.
	return max(sum / max(weights, vec4(0.0001)) - 0.16, vec4(0.0)) * 1.8;
}

struct Shade { vec3 light; vec4 shadow; };

Shade shade_place(View v, vec2 p, float away, bool fighter)
{
	Shade s = Shade(vec3(0.0), vec4(0.0));
	if (away <= 0.0)
		return s;
	vec3 at = place(v, p, away);
	if ((push.parts & 1u) != 0u && v.area.w > v.area.z)
		s.light = lit(v, at);
	if ((push.parts & 2u) != 0u && !fighter && texelFetch(most, ivec2(p), 0).r > 0.16)
		s.shadow = shadow(v, ivec2(p), away);
	return s;
}

vec3 richer(vec3 c)
{
	float l = luma(c), h = highest(c), s = h > 0.0 ? (h - lowest(c)) / h : 0.0;
	// Skin and the other warm tones: red the most, green between it and blue.
	float warm = smoothstep(0.02, 0.2, c.r - c.b) * step(c.g, c.r) * step(c.b, c.g);
	float more = 0.5 * (1.0 - 0.6 * s) * (1.0 - 0.6 * warm);
	// Deep colours, not bright ones (the user, 2026-12-27: as in Raging Blast): the dark half gets darker, and the bright half
	// a little too, which leaves its colours room. Both ends stay where they were.
	float bend = 0.34 * l * (1.0 - l) * (2.0 * l - 0.84);
	float bent = l + (bend > 0.0 ? -0.4 * bend : bend);
	vec3 away = (c - l) * (1.0 + more);
	// Dark places a trace cooler.
	away += vec3(-0.012, -0.002, 0.016) * (1.0 - smoothstep(0.0, 0.45, l)) * smoothstep(0.0, 0.08, l);
	// As much of it as fits: nothing is cut off at white or black.
	float room = 1.0;
	for (int i = 0; i < 3; i++)
	{
		if (away[i] > 0.0)
			room = min(room, (1.0 - bent) / away[i]);
		else if (away[i] < 0.0)
			room = min(room, bent / -away[i]);
	}
	return bent + away * clamp(room, 0.0, 1.0);
}


View viewAt(float x) {return look.views[push.view_count>1u && x>=float(look.views[1].area.x)?1:0];}

void main()
{
	if (STEP==0u) {result=measure(uint(gl_FragCoord.x));return;}
	if (STEP==3u)
	{
		float high=0.0;
		for (int y=-2;y<=2;y++)
			for (int x=-2;x<=2;x++)
				high=max(high,texelFetch(closed,clamp(ivec2(gl_FragCoord.xy)+ivec2(x,y),ivec2(0),ivec2(511,447)),0).r);
		result=vec4(high);
		return;
	}
	const vec2 p=STEP!=2u?gl_FragCoord.xy:gl_FragCoord.xy/push.scale;
	const View v=viewAt(p.x);
	if (p.x<float(v.area.x) || p.x>=float(v.area.y+1) || p.y>=448.0)
		discard;
	if (STEP==4u) {result=vec4(distance_of(v,depthAt(fine(p))),is_fighter(p)?1.0:0.0,0.0,0.0);return;}
	if (STEP==1u)
	{
		const vec2 here=texelFetch(closed,ivec2(p),0).rg;
		const float far=here.r;
		result=vec4(here.g>0.5?-1.0:far>0.0?closed_in(v,p,place(v,p,far)):0.0,far,0.0,0.0);
		return;
	}
	const ivec2 at=ivec2(gl_FragCoord.xy);
	vec3 c=texelFetch(picture,at,0).rgb;
	Shade s=shade_place(v,p,distance_of(v,depthAt(at)),is_fighter(p));
	const vec2 inside=fract(p);
	float dark=mix(mix(s.shadow.x,s.shadow.y,inside.x),mix(s.shadow.z,s.shadow.w,inside.x),inside.y);
	if (push.veiled!=0u)
	{
		// What the smoke hides gets no light and no shadow, or its shape would show on the smoke.
		const float seen=texelFetch(veil,at,0).r;
		s.light*=seen;
		dark*=seen;
	}
	if (dark>0.0)
		c*=1.0-0.7*min(dark,1.0)*(1.0-smoothstep(0.6,0.95,luma(c)));
	if (highest(s.light)>0.0)
	{
		// The surface's own colour gives most of it back; the light's colour shows on dark ones too.
		const vec3 add=s.light*(c*1.3+0.09);
		c+=add*(1.0-c)*(1.0-smoothstep(0.45,0.95,luma(c)));
	}
	if ((push.parts&4u)!=0u)
		c=richer(c);
	result=vec4(clamp(c,0.0,1.0),0.0);
}
