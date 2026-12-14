// The night sky: the brightest stars (src/gen/stars.cpp), as unit vectors in equatorial
// coordinates of 1950 (x to the equinox, z to the north pole).
#pragma once
struct Star { float x, y, z, mag, bv; };
extern const Star STARS[];
extern const int NSTARS;
