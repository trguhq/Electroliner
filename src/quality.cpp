// Render quality: the table (quality.h). Ultra is the rendering as it was before there was a setting: every value in its
// row is the constant the code had, or one that takes in everything. The other rows were set by measurement (docs/DATA.md:
// the triangles and the mesh held at five places, and over a run through the Loop to Howard Street) and by the look from
// the cab: what a level leaves out is what cannot be told at the distance it leaves it out at. What is kept at every level:
// the signals, gates and speed boards a motorman needs (their distances are the same in every row), every lit lamp and
// lit window of what is drawn, the glow of trains' and vehicles' lamps, and the landmarks at any distance.
#include "quality.h"
static const double ALL = QUALITY_ALL;
const Quality QUALITY_TABLE[QUALITY_LEVELS] = {
    //            held: sections ahead, behind; in full ahead, behind; tiles, the city beyond the bends; landmarks held, made, let go
    {"Low",       2800,  900,    900,  900,   3600, 1250, 2000,   false, 300, 900,
    //            landmarks near, far layer, seen into, the kit's finest; Evanston stations; lattice; stations
                  3000, 4500,  600,  90,    700, 9000,   1110,    3000,
    //            gates, signals, boards;  trains, poles, glass, glow, CTA poles, CTA lamps;  traffic, lamps, beacons; street signals; smoke: reach, share, puffs
                  2500, 2500, 1500,    1500,  800,  600, 2500,  600, 1200,    800, 700, 900,   1500,    2400, 0.55, 2000,
    //            buildings in full, round the Loop; trim, storeys; back walls; shops; cars near, far; trees, far trees' shares; grave markers, share beyond
                  120,  90,     50, 10,   false,   60,     70, 200,   120, 0.7, 0.08,    150, 0.5,
    //            lean: cars, panes, ties, grave slabs
                  2, 2, false, 0.34},
    {"Medium",    3600, 1400,   1500, 1400,   5500, 1250, 2800,   false, 300, 900,
                  3800, 4500,  800, 130,    900, 9000,   1665,    5000,
                  2500, 2500, 1500,    2500, 1100,  900, 2500,  900, 1200,   1200, 700, 900,   1500,    3200, 0.7, 4000,
                  180, 120,     80, 14,   true,   110,   120, 400,   300, 0.9, 0.2,    250, 0.75,
                  2, 2, false, 0.5},
    {"High",      4500, 1600,   2200, 1600,   7000, 1250, 3600,   false, 300, 900,
                  4500, 4500, 1000, 200,   1200, 9000,   2500,    9000,
                  2500, 2500, 1500,    3500, 1500, 1200, 2500, 1200, 1200,   1600, 700, 900,   1500,    4400, 0.85, 8000,
                  230, 150,    120, 20,   true,   ALL,   200, ALL,   ALL, 0.9, 0.5,    ALL, 1,
                  2, 2, false, 1},
    {"Ultra",     4500, 2000,    ALL,  ALL,   7000, 1250, 3600,   true, 0, 0,
                  4500, 4500, 1000, 260,   1200, 9000,   2500,   48000,
                  2500, 2500, 1500,    3500, 1500, 1200, 2500, 1200, 1200,   1600, 700, 900,   1500,    4400, 1, 16000,
                  230, 150,    ALL, 1000,   true,   ALL,   ALL, ALL,   ALL, 1, 1,    ALL, 1,
                  1, 2, true, 1},
};
static int LEVEL = QUALITY_ULTRA;
const Quality& quality() { return QUALITY_TABLE[LEVEL]; }
int quality_level() { return LEVEL; }
bool quality_set(int level) {
    if (level < 0) level = 0;
    if (level >= QUALITY_LEVELS) level = QUALITY_LEVELS - 1;
    if (level == LEVEL) return false;
    LEVEL = level;
    return true;
}
