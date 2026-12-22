// Render quality: the table (quality.h). Ultra is the rendering as it was before there was a setting: every value in its
// row is the constant the code had. The other rows were set by measurement at five places (docs/DATA.md).
#include "quality.h"
static const double ALL = QUALITY_ALL;
const Quality QUALITY_TABLE[QUALITY_LEVELS] = {
    //            held: sections ahead, behind; in full ahead, behind; tiles; landmarks held, made, let go
    {"Low",       2600,  900,    900,  900,   4500, 1250,   false, 300, 900,
    //            landmarks near, far layer, seen into; Evanston stations; lattice; stations
                  1500, 4500,  600,    700, 9000,    740,    3000,
    //            gates, signals, boards;  trains, poles, glass, glow, CTA poles, CTA lamps;  traffic, lamps, beacons; street signals
                  2500, 2500, 1500,    1800,  800,  600, 2500,  600, 1200,    800, 500, 900,   1500,
    //            buildings in full, round the Loop; trim; shops; cars; trees, far trees' shares; grave markers, share beyond
                  120,  90,     45,    60,     70,   120, 0.7, 0.08,    150, 0.5,
    //            lean: panes, ties, grave slabs
                  1, false, 0.34},
    {"Medium",    3600, 1400,   1500, 1400,   5500, 1250,   false, 300, 900,
                  2200, 4500,  800,    900, 9000,   1110,    5000,
                  2500, 2500, 1500,    2500, 1100,  900, 2500,  900, 1200,   1200, 600, 900,   1500,
                  160, 110,     90,    110,   140,   300, 0.9, 0.2,    250, 0.75,
                  2, false, 0.5},
    {"High",      4500, 2000,   2400, 2000,   7000, 1250,   true, 0, 0,
                  3200, 4500, 1000,   1200, 9000,   1665,    9000,
                  2500, 2500, 1500,    3500, 1500, 1200, 2500, 1200, 1200,   1600, 700, 900,   1500,
                  230, 150,    150,    ALL,   ALL,   ALL, 0.9, 0.5,    ALL, 1,
                  2, false, 1},
    {"Ultra",     4500, 2000,    ALL,  ALL,   7000, 1250,   true, 0, 0,
                  4500, 4500, 1000,   1200, 9000,   1665,   48000,
                  2500, 2500, 1500,    3500, 1500, 1200, 2500, 1200, 1200,   1600, 700, 900,   1500,
                  230, 150,    ALL,    ALL,   ALL,   ALL, 1, 1,    ALL, 1,
                  2, true, 1},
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
