// Smoke from the landmarks' stacks (Settings, Graphics; the owner, 30 December 2026: "well-executed blended smoke coming off any smoke
// stacks that are on landmark models ... have them go in the direction and strength of prevailing wind for the time of year"; and, the same
// day, that only factories and industrial buildings have them, or the boiler house of a large place: a hotel's, a school's, a church's, a
// station's or a house's chimney does not smoke).
// A stack is told once, by the routine that builds it (smoke_from), so that a new building's chimney smokes without more being done.
// Nothing is kept from frame to frame: where every puff is follows from the time alone (smoke.cpp), so a pause holds the smoke still, a
// run begins with it already drawn out over the roofs, and how much of it is drawn can go by the distance without any of it jumping.
#pragma once
#include "gfx.h"
enum { SMOKE_NONE,
       SMOKE_WORKS,             // a factory's: dark, thick while it works (weekdays, 6:30 to 17:30), a wisp from the banked fire at other hours
       SMOKE_POWER,             // a power house's, a large place's boiler house's, or a works' that never stops: day and night
       SMOKE_FLUE,              // a smokehouse's: thin and bluish
       SMOKE_JACK,              // a roundhouse's roof jack: smokes while an engine stands under it, about one in five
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
};
const int SMOKE_PUFFS = 1500, SMOKE_PUFF_V = 17, SMOKE_PUFF_I = 72;      // at most so many puffs, each of so many corners and indices
void smoke_indices(u32* idx);                             // SMOKE_PUFFS * SMOKE_PUFF_I of them: always the same
int smoke_fill(const SmokeFrame& f, const V3* place, int nplace, GpuVertex* out);      // the puffs in the picture, the farthest first, their corners from the eye; how many
