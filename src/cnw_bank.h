// The Chicago & North Western's old main line through the city, from Howard Street to Clybourn, on its bank by Ravenswood Avenue, and its line to the north-west from there: what banks and streets under them are drawn by.
// Their tracks are side tracks like any other (src/gen/branches.cpp). All of it is measured (tools/cnw_bank.py, src/gen/cnw_bank.cpp) and the same for every line.
//
// The ground is asked for by nets whose nodes stand 25 or 100 m apart. They catch the bank's top at one node and miss it at the next, so that it lay as a low ridge with the bank a sill on it, and they miss the streets,
// each of which was dug down by 1 to 2 m to pass under it. Here the land goes level from the one side of the bank to the other, as it lies at its foot, and down along each street to the street's own level under the
// bridge (bank_node: a node of the wide ground, src/route.cpp). What lies or stands on that ground goes with it: streets, walks, vehicles, lamps, houses.
#pragma once
struct RouteData;
const double BANK_STEP = 25, BANK_BASE = 170; const int BANK_WET = -32768;
struct BankAt { float x, z; short west, east; };                 // a place on the middle line, every BANK_STEP metres southward; the land at the bank's foot either side, centimetres over BANK_BASE (BANK_WET: the river)
// a street: where its middle passes under, the way it runs (eastward), half its width from house line to house line, its level there; and how far out, westward and eastward, it is level and is up at the land again
struct BankDip { float x, z, ux, uz, half, floor; unsigned char out[4]; };
// a bridge: its middle on the middle line, the way south along the tracks; its north and its south abutment, each so many metres on along the tracks where it meets the middle line, and so many more for each metre
// eastward; the outermost tracks, metres east of the middle line; the rails' height and how much it rises a metre southward; from there to the underside of the floor; the roadway's level (or the river's);
// where the westernmost track passes its middle; its rows of columns (first, how many)
struct BankSpan { float x, z, tx, tz, f0, g0, f1, g1, west, east, rail, rise, under, road, lx, lz; short row, nrow; };
struct BankRow { float c, g, from, to; unsigned char n; };       // a row of n columns along the street, from so far to so far east of the middle line: c, g as an abutment's
extern const BankAt CNW_BANK[]; extern const int CNW_BANKS[][2], NCNW_BANKS;      // (the banks one after another: first place, how many)
extern const BankDip CNW_DIPS[]; extern const int NCNW_DIPS; extern const BankSpan CNW_SPANS[]; extern const int NCNW_SPANS; extern const BankRow CNW_ROWS[];
extern const double BANK_BOX[4];                                 // the box of the world they lie in (x0, z0, x1, z1)
double bank_off(double x, double z);                             // how far a place lies from the nearest of their middle lines (1e9: far from all)
int bank_node(const RouteData& rd, double x, double z, int stored);      // a node there, decimetres above gbase
// The 'L' over the main line's bank (the Ravenswood's, south of Addison Street) lies 5.9 m over its rails. A bent of the ordinary steel stood in the tracks there, and girders 2 m deep left 3.9 m, where an F7 is 4.6 m high.
// So it goes over in one span, from the bent on the one side of the tracks to the bent on the other, between girders that stand up beside it (src/world.cpp, over_bridge). bank_over: from where to where along a line that
// is, whose bents stand `bay` metres apart, one of them at `first`; b = 0: nowhere
struct BankOver { double a, b; };
BankOver bank_over(const RouteData& rd, double first, double bay);
const int RAIL_BANK_SPAN = 33554432, RAIL_BANKED = 67108864;     // a side track's kind: this piece lies on one of those bridges, which draw what carries it; it lies on one of these banks, which are grown over
