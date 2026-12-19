// The lines a run can be made on.
//
// The main line is the North Shore's route as tools/build_route.py, build_scene.py and build_branches.py make it: from
// the South Side 'L' round the Loop, up the North Side main line to Howard Street and out over the Skokie Valley to
// Milwaukee. Another line is the main line as far as the place it leaves it, and its own data from there on
// (tools/build_line.py): the two are joined end to end at a section boundary when the line is chosen, so that what
// they share, the Loop and the 'L' to Howard, is held once. Everything the simulator does then runs on the joined line
// as it would on the main one.
#pragma once
#include "route.h"
#include "scene.h"

enum { LINE_MAIN, LINE_EVANSTON, LINE_COUNT };

// What a line brings of its own. Its distances, sections and stops carry on from the main line's: its first station
// stands at s0, a section boundary where it leaves the main line, and the bulk of its scene (roads, buildings, trees,
// parking lots, grave markers and water) is listed by section from section s0 / SECTION_LEN on, those before empty.
// Its other lists (streets for traffic, junctions, areas, high-tension towers, substations, stations, signals, grade
// crossings, street bridges) are whole: made for the line from end to end by the same tools, its main-line part included.
struct CtaPath; struct TtStop; struct TtTrain;
struct LineData {
    const char* name;
    double s0;                              // where it leaves the main line (a section boundary)
    const RouteData* rd;                    // its own stations, from s0 on (station i at s0 + i * step), with the wide ground round them
    const SceneData* sc;
    const SceneRail* rails; const int* nrails;      // every side track along the line, its main-line part included
    const ScenePlat* plats; const int* nplats;      // the North Shore's own branch stations along it (tools/nsl_branches.py)
    const int* areaOfMain; const int* nAreaOfMain;  // the main line's water triangles before s0 name its areas: their numbers in this line's list
    const float* power; const int* npower;          // the power from s0 on: (s, kind) pairs, each kind holding from its s to the next: 0 third rail, 1 trolley wire
    const CtaPath* cta; const int* ncta;            // the CTA's courses on the line (tools/build_cta_paths.py with LINE): its own services and the main line's
    const TtStop* ttStops; const TtTrain* ttTrains; const int* ttN;     // the North Shore's timetable over the line (tools/build_timetable.py with LINE)
    const float* streets; const int* nstreets;      // the streets its own track lies in: (from s, to s, half the width kerb to kerb, paving: 0 brick, 1 asphalt) each
    double ctaEnd;                                  // where the CTA's runs end, short of the line's end (Linden, the North Shore going on); 0: at its end
    // (the counts by pointer: they are other files' constants, which no data here may be made from before the program runs)
};
extern const LineData line_evanston;

extern int LINE;                            // the line in use
void line_use(int id);                      // make it the one in use: before world_init and everything set up from the route
const RouteData& line_route();
const SceneData& line_scene();
// Is the line the main line's own track at s (its distances the main line's there)? Everything placed by a distance
// along the main line (Howard Street, the Skokie Valley's prairie, Milwaukee's streets...) holds only where it is.
bool line_on_main(double s);
double line_split();                        // where the line leaves the main line (beyond its end on the main line itself)
bool line_third_rail(double s);             // is a train at s taking power from a third rail (else from the trolley wire)
int line_streets(const float** runs);       // the streets the line's own track lies in (Milwaukee's, on the main line, are world.cpp's): how many, and each's (from, to, half width, paving)
double line_cta_end();                      // where the CTA's runs end on the line in use (0: at its end)
