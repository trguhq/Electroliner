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

enum { LINE_MAIN, LINE_EVANSTON, LINE_RAVENSWOOD, LINE_COUNT };

// What a line brings of its own. Its distances, sections and stops carry on from the main line's: its first station
// stands at s0, a section boundary where it leaves the main line, and the bulk of its scene (roads, buildings, trees,
// parking lots, grave markers and water) is listed by section from section s0 / SECTION_LEN on, those before empty.
// Its other lists (streets for traffic, junctions, areas, high-tension towers, substations, stations, signals, grade
// crossings, street bridges) are whole: made for the line from end to end by the same tools, its main-line part included.
struct CtaPath; struct TtStop; struct TtTrain;
// Which rows of a scene stand there for other lines (tools/line_views.py, src/gen/views_<line>.cpp): of its buildings, streets, trees, parking lots and grave markers each how many there were when that was worked out (another
// count now: another scene, and none is shown), the row the bits begin at, how many bytes of them, and the bits, one to a row. off: how far from its own track a train has them (far_city.h, FarCity); limit: how far from the
// track of the line that shows them the rows were taken
struct LineView { int n[5], first[5], bytes[5]; const unsigned char* show[5]; double off, limit; };
struct LineData {
    const char* name;
    double s0;                              // where it leaves the main line (a section boundary)
    const RouteData* rd;                    // its own stations, from s0 on (station i at s0 + i * step), with the wide ground round them
    const SceneData* sc;
    const short* railSec;                           // the section that draws each of the world's side tracks (src/gen/branches.cpp) on this line: RAIL_NOSEC, none
    const ScenePlat* plats; const int* nplats;      // the North Shore's own branch stations along it (tools/nsl_branches.py)
    const int* areaOfMain; const int* nAreaOfMain;  // the main line's water triangles before s0 name its areas: their numbers in this line's list
    const float* power; const int* npower;          // the power from s0 on: (s, kind) pairs, each kind holding from its s to the next: 0 third rail, 1 trolley wire
    const TtStop* ttStops; const TtTrain* ttTrains; const int* ttN;     // the North Shore's timetable over the line (tools/build_timetable.py with LINE)
    const float* streets; const int* nstreets;      // the streets its own track lies in: (from s, to s, half the width kerb to kerb, paving: 0 brick, 1 asphalt) each
    double ctaEnd;                                  // where the CTA's runs end, short of the line's end (Linden, the North Shore going on); 0: at its end
    // (the counts by pointer: they are other files' constants, which no data here may be made from before the program runs)
    // The side tracks of a line that the world's list (src/gen/branches.cpp) has no column of sections for (railSec: none): short of s0 they are the main line's; beyond it the lengths of that list
    // given here (first point, how many, where their sections begin in railSecs) and, after them, tracks of the line's own (tools/line_rails.py). railsOf: how long that list was then
    const int (*railRuns)[3] = nullptr; const int* nrailRuns = nullptr; const short* railSecs = nullptr;
    const SceneRail* rails = nullptr; const int* nrails = nullptr; const int* railsOf = nullptr;
    double trestle = 0;                             // where one of its bridges begins that is a timber trestle (0: none is)
    const char* course = nullptr;                   // the CTA's own service on it: the courses of the computer's trains (src/gen/cta_paths.cpp) whose names begin so turn off onto it, and run on over it to its end; null: none
    int carsRush = 0, carsOther = 0;                // how many cars that service's trains have in the rush hours and at other times (0: as elsewhere, by the hour)
    double slim0 = 0, slim1 = 0;                    // from where to where a building stands close against its steel structure on the side of the second track: nothing of it reaches farther than 1.9 m from that track's middle there
};
extern const LineData line_evanston, line_ravenswood;

// The railways of the other lines, as they are seen from the one in use where they run apart from it (the world is one, whichever line is driven): each other line has its entry (OtherLine), and all of them one list of tracks. A line's
// tracks, wherever the list of side tracks (BRANCH_RAILS) has them not, are made when the line in use is chosen, out of that line's own route, and laid on from the ends that list has; and with them come the side tracks and yards beside
// it that the line in use has not. A list of the same kind as that one, but apart from it, so that nothing about the line in use reads it. src/world.cpp draws it part by part (RailCell; a point's `sec` is its part): plainly far off,
// and in full near the eye.
// own: from there on (north of Howard Street, a section boundary; 1e9: nowhere) a part is a section of that line's own, and is laid in full by the routines that lay the line in use, as it is on that line itself, with the side tracks
// beside it (LineAs). Short of it a part is a square of RAIL_CELL metres, and its tracks are drawn as every side track is.
const double RAIL_CELL = 200.0; const int RAIL_SEC = 100000;      // (the parts are numbered from there on, clear of every line's sections)
const double RAIL_GIRDERS = 1.9;            // m: how much lower than under a track's bed the land is kept under another line's bridge (RAIL_DUG, src/world.cpp): clear of its girders
extern bool OTHER_STRIPS;                  // the ground about another line's track is that line's own strip (src/world.cpp, strand_at); false, for the tools (tools/shot.cpp, OTHERSTRIPS=0): the wide ground, as until 0.3.57
struct RailCell { int of, i, j; };          // of -1: a square, from i * RAIL_CELL on in x and from j * RAIL_CELL on in z; else the i-th section of OtherRailway::of[of]
// rd, sc: that line's route and scene from the start, distances its own; s0, s1: from where to where its stations and its tracks stand here; cross: its level crossings there
struct OtherLine { int line; const RouteData* rd; const SceneData* sc; double s0, s1, own; const SceneCrossing* cross; int ncross; };
struct OtherRailway { OtherLine of[LINE_COUNT - 1]; int lines; const SceneRail* rails; int n; const RailCell* cells; int ncells; };
extern OtherRailway OTHER_RAIL;
bool other_station(int k, const SceneStation& st);      // does a station of the k-th one's scene stand here: within what is seen of that line, and none that is there already (Howard Street's, which every line has)
// Another line's own track on the list of side tracks (BRANCH_RAILS), past that line's `own`: it is laid with that line's sections, and not as a side track. rail_cut: the piece that runs on into it ends there, at p
bool rail_given(int i); bool rail_cut(int i, V3& p);
// The world's list of side tracks (src/gen/branches.cpp): the sections of a line for it (null: the list's own); and who has its i-th point: 1 the line in use (or it is a line's own track, which is laid by its route), 2 + k the k-th
// other line, which lays it with its own sections, 0 neither
extern const SceneRail BRANCH_RAILS_MAIN[]; extern const int NBRANCH_RAILS_MAIN; const short* line_rail_sec(int id); int rail_whose(int i);

extern int LINE;                            // the line in use
// While one of these stands, what is asked here about "the line" is answered for another one (LINE too): src/world.cpp lays a stretch of that line so. line_route and line_scene go on being those of the line in use, whose ground it is.
struct LineAs { int was; double ground; explicit LineAs(int id); ~LineAs(); LineAs(const LineAs&) = delete; };
int line_used();                            // the line in use, whatever is asked about
// Every train of the North Shore's runs on its own line (TtTrain::way, nsl.h), whichever is driven: the track of a line from the start; and as far as two lines are one track, to where the first of them leaves the main line (1e18: one and the same line)
const RouteData& line_route_of(int id); const SceneData& line_scene_of(int id); double line_shared(int a, int b);      // (and its scene: its stations, crossings and signals are from the start, the rest from where it leaves the main line)
bool line_timetabled(int id);               // does any of them run on that line: the main one, and each that has a timetable of its own
void line_use(int id);                      // make it the one in use: before world_init and everything set up from the route
const RouteData& line_route();
TrackPart line_track(int id);               // a line's own track, whichever is in use: the main line's from end to end, another's from where it leaves that on
const SceneData& line_scene();
// Is the line the main line's own track at s (its distances the main line's there)? Everything placed by a distance
// along the main line (Howard Street, the Skokie Valley's prairie, Milwaukee's streets...) holds only where it is.
bool line_on_main(double s);
// One world, whichever line is driven: the country about every other line, its streets, houses, trees, cemeteries, parks, schools and waters, is there too, out of that line's own tables (far_city.h: an area for each, from FAR_OTHER
// on). line_scene's areas (cemeteries, parks, waters...) are its own, line_areas of them, and after those the others' that it has not.
int line_areas(); int line_area_of(int i);      // (line_area_of: whose the i-th is, by the area of the far city; -1: its own)
bool line_trestle(double s0);               // is the bridge that begins at s0 a timber trestle
double line_slim(double s);                 // how far the structure's edge beside the second track is drawn in at s (LineData::slim0), from 0 to 1
// Does the line turn off short of Howard, where the North Shore's trains and the other 'L' trains go on by the main line (the Ravenswood)? They run then as on the main line, by its route, its timetable and
// its measure, whatever is driven: line_through and line_through_scene are that line's (else the line in use's), and beyond line_split nothing of theirs lies on the line driven.
bool line_parted();
const RouteData& line_through();
const SceneData& line_through_scene();
bool line_own_course(const char* name);     // is a course of the computer's trains (src/cta.h) the CTA's service on the line in use
const char* line_course();                  // ... its name ("": the line has none of its own)
int line_cta_cars(bool rush);               // how many cars its trains have (0: as elsewhere, by the hour)
int line_course_cars(const char* name, bool rush);      // ... and how many a course of that name has, whatever line is driven: the Ravenswood's as its record has them (0: as the course's own table)
double line_split();                        // where the line leaves the main line (beyond its end on the main line itself)
extern double LINE_GROUND;                  // from where the track may lie on the ground, with streets across it on the level: before it the 'L' stands on its structure or its fill
bool line_third_rail(double s);             // is a train at s taking power from a third rail (else from the trolley wire)
int line_streets(const float** runs);       // the streets the line's own track lies in (Milwaukee's, on the main line, are world.cpp's): how many, and each's (from, to, half width, paving)
double line_cta_end();                      // where the CTA's runs end on the line in use (0: at its end)
