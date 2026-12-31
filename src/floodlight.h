// Floodlights at the foot of a wall, and their light thrown up it: one routine for the towers whose floodlighting fades as it climbs, the LaSalle-Wacker
// Building's shaft (src/lasalle_towers.cpp) and the Palmolive Building's setbacks (src/michigan_towers.cpp).
// A tower's faces are lit by bands of height, each from the lamps at its own foot: the light is whole there and fades upward, and the next band starts afresh.
#pragma once
#include "gfx.h"

namespace {
inline Col flood(Col c) { c.a = 150; return c; }      // on with the skyline's floodlit tops, once it is properly dark (a lamp's threshold: gfx.h, src/skyline.cpp)

// Each band: its foot, its head, how much of the light is left at its head (`to`; under 0: not said, it fades only a little, an eighth in the first 15 m),
// and how it falls between them: evenly with the height, or (`steep`) by the same share in every metre, fast over the lamps and slower higher up.
struct LitBand { double y0, y1, to; bool steep; };
LitBand LZ[12]; int NLZ = 0;
inline void lit_clear() { NLZ = 0; }
inline void lit_band(double y0, double y1, double to = -1, bool steep = false) { if (NLZ < 12) LZ[NLZ++] = LitBand{y0, y1, to, steep}; }
inline bool lit_at(double y) { for (int i = 0; i < NLZ; i++) if (y > LZ[i].y0 && y < LZ[i].y1) return true; return false; }
// how much of the light there is at height y (the first band that holds it; outside them all, the whole)
inline double fade(double y) {
    for (int i = 0; i < NLZ; i++) { const LitBand& b = LZ[i]; if (y >= b.y0 - 1e-6 && y <= b.y1 + 1e-6) {
        const double t = m_clamp((y - b.y0) / (b.y1 - b.y0), 0, 1);
        return b.to < 0 ? 1.0 - 0.12 * m_clamp((y - b.y0) / 15.0, 0, 1) : b.steep ? m_pow(b.to, t) : 1.0 - (1.0 - b.to) * t;
    } }
    return 1.0;
}
}   // namespace
