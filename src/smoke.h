// Smoke from the landmarks' chimneys (Settings, Graphics; the owner, 30 December 2026: "well-executed blended smoke coming off any smoke
// stacks that are on landmark models ... have them go in the direction and strength of prevailing wind for the time of year"; and on 1 January
// 2027: "i just dont want anything that is not an actual chimney or smoke stack smoking. there could be some smoke from anything with a
// chimney"). So a real chimney may smoke, whatever stands under it, and nothing else does: no ventilator, tank, turret or mast. A factory's or a
// power house's smoke is dark and thick; any other building's is light and gray, and goes by the season (the owner, the same day: "small chimneys
// for heating for fireplaces might not smoke in summer"): a large building's boiler (SMOKE_BOILER) makes the hot water too and smokes a little
// all the year, a stove or a fireplace (SMOKE_HOUSE) only heats and is out from the end of May to the middle of September.
// A chimney is told once, by the routine that builds it (smoke_from), so that a new building's smokes without more being done.
// Nothing is kept from frame to frame: where every puff is follows from the time alone (smoke.cpp), so a pause holds the smoke still, a
// run begins with it already drawn out over the roofs, and how much of it is drawn can go by the distance without any of it jumping.
#pragma once
#include "gfx.h"
enum { SMOKE_NONE,
       SMOKE_WORKS,             // a factory's: dark, thick while it works (weekdays, 6:30 to 17:30), a wisp from the banked fire at other hours
       SMOKE_POWER,             // a power house's, a large place's boiler house's, or a works' that never stops: day and night
       SMOKE_FLUE,              // a smokehouse's: thin and bluish
       SMOKE_JACK,              // a roundhouse's roof jack: smokes while an engine stands under it, about one in five
       SMOKE_BOILER,            // any other large building's (a hotel's, an office building's, a hospital's, a school's): light, all the year, most of it in the cold and in the morning
       SMOKE_HOUSE,             // a small chimney's, about 1.2 m across and less (a house's, a station's, a church's, a shop's): lighter yet, and only in the heating season
       SMOKE_KINDS };
// The stacks of one landmark, told while it is built: made at the start of the building of one of its forms and gone at the end.
struct SmokeNotes { explicit SmokeNotes(int landmark); ~SmokeNotes(); };
void smoke_from(V3 mouth, double radius, int kind);       // in the mesh's own axes, from the landmark's place
int smoke_stacks();
bool smoke_stack(int i, int* landmark, V3* mouth, double* radius, int* kind);
// The wind 10 m up: which way it blows to (a level unit vector), how fast (m/s), and from what quarter (degrees from north, clockwise).
// `share`: how far along the line from Chicago (0) to Milwaukee (1). The prevailing quarter and the mean speed of each month as recorded,
// O'Hare 1961-1990 and Milwaukee 1948-1990 (docs/DATA.md); each day its own within 25 degrees and 0.75 to 1.3 of the speed, stronger in
// the afternoon than at night [the days' and the hours' share ASSUMED].
struct Wind { V3 to; double speed, from; };
Wind smoke_wind(double share, int year, int day, double clock);
// What a frame's smoke is made for
struct SmokeFrame {
    V3 eye, r, u, b; double tanW, tanH;                   // the eye, the picture's right and up, and the way out of the picture; half its width and height at a distance of 1
    const float* light; V3 lightDir;                      // as gfx_begin has them (sun, sky, ground), and where the sun or the moon is
    Wind wind; double time; int day, weekday; double clock;
    double reach, share;                                  // no stack farther than this; how finely it is drawn, 1 the most
    int most;                                             // about so many puffs at the most: past six tenths of them the farther smoke is drawn coarser and coarser
};
const int SMOKE_PUFF_V = 17, SMOKE_PUFF_I = 72;           // the corners and the indices of a puff
void smoke_indices(u32* idx, int puffs);                  // puffs * SMOKE_PUFF_I of them: always the same
struct SmokeRun { double near; int stack, first, count; };      // one plume in the picture: how near it comes to the eye, its stack (smoke_stack), its puffs' places in the row
const int SMOKE_RUNS = 320;                               // (as many as there can be stacks)
// The puffs in the picture, their corners from the eye. The nearest stack's are made first, so that nothing far off can ever take their room (the owner, 31 December 2026:
// "draw nearer more important than farther"; until then the farthest came first, and with 1,500 puffs in the picture the nearest smoke went out). They are set at the END of
// `out`, which has room for `room` of them, the farthest plume before the nearer and each from its far end to its near one: drawn in their order they lie over one another
// rightly. What is given back is how many there are: if that is more than `room`, the farthest were left out; make more room and ask again. `runs`: the plumes, the farthest first.
int smoke_fill(const SmokeFrame& f, const V3* place, int nplace, GpuVertex* out, int room, SmokeRun* runs, int* nruns);
