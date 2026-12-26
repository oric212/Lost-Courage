// Where paraLLEl-GS puts a pixel's samples (its ubershader.comp), for the passes that define SAMPLES (1, 4, 16 or 32)
// first. Places are counted in steps of a GRID-th of a pixel, across and down. 1, 4 and 16 samples fill a square grid:
// the sample's bits 0 and 2 are its row, bits 1 and 3 its column. 32 take every other place of an 8 x 8 grid: bits 0, 2
// and 4 are the row, bits 1 and 3 the column in twos, one step further right in odd rows.
const uint GRID = SAMPLES == 32u ? 8u : (SAMPLES == 16u ? 4u : (SAMPLES == 4u ? 2u : 1u));
const uint ALL_SAMPLES = 0xFFFFFFFFu >> (32u - SAMPLES); // A bit for each.

uvec2 sample_place(uint s)
{
	uint x = ((s >> 1u) & 1u) | ((s >> 2u) & 2u), y = (s & 1u) | ((s >> 1u) & 2u);
	return SAMPLES == 32u ? uvec2(2u * x + (s & 1u), y | ((s >> 2u) & 4u)) : uvec2(x, y);
}

// The same in 1/16 pixels.
ivec2 sample_offset(uint s) { return ivec2(sample_place(s) * (16u / GRID)); }

// The sample at a place; with 32, at a place without one, its neighbour in the same row.
uint sample_at(uvec2 q)
{
	if (SAMPLES == 32u)
		return (q.y & 1u) | (q.x & 2u) | ((q.y & 2u) << 1u) | ((q.x & 4u) << 1u) | ((q.y & 4u) << 2u);
	return (q.y & 1u) | ((q.x & 1u) << 1u) | ((q.y & 2u) << 1u) | ((q.x & 2u) << 2u);
}
