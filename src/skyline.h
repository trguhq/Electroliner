// Landmarks seen from far off: the tall buildings of Chicago's skyline about 1950, each
// as a stack of simple tiers (src/gen/skyline.cpp, made by tools/build_skyline.py from
// data/skyline.json).
#pragma once
#include "gfx.h"
enum { TIER_BOX, TIER_OCTAGON, TIER_CYLINDER, TIER_PYRAMID, TIER_SPIRE, TIER_DOME, TIER_BALLPARK, TIER_DEPOT, TIER_TERMINAL, TIER_GASHOLDER, TIER_WATERTOWER, TIER_CHURCH, TIER_MODEL, TIER_CAMPUS, TIER_GASTANK = 18 };     // ballpark: Wrigley Field, src/wrigley.cpp; depot: a North Shore Line station building, src/depot.cpp; terminal: its Milwaukee head house, the same; gasholder: src/gasholder.cpp; model: a landmark modelled in its own right (src/uptown.cpp)
struct SkyTier {
    float x, z;             // centre: metres east and south of the route's origin
    float y0, y1;           // above the ground
    float ew, ns;           // plan size east-west and north-south (for a pyramid or spire, at its base)
    int shape, building;
    u8 wall[3];
    u8 lit;                 // 1: floodlit or a beacon after dark
    u8 shops;               // 1: a business building, with shop windows along the street; 0: windows like the rest down to the ground
    u8 smoke;               // a chimney drawn as a plain tier: what comes out of its top (smoke.h; 0 nothing)
};
enum { TIER_HIP = 14, TIER_GABLE, TIER_MANSARD, TIER_GABLE_ACROSS };      // (14 to 17: the numbers of the shapes above go round them. From 0.3.47 to 0.3.56 a gas tank had 14 as well, and stood in Central Station's and the Pullman Building's roofs) roofs over a long plan, drawn by the general tier code (src/skyline.cpp): hipped, gabled (the ridge along the longer side), a mansard, gabled with the ridge along the shorter side
extern const SkyTier SKYLINE[];
extern const int NSKYLINE;
extern const unsigned short SKYLINE_SRC[];    // per building: what it rests on, the scene's SRC_* tags (scene.h)
extern const int NSKYLINE_SRC;
const double SKYLINE_GROUND = 180.6;    // m; the level of the Loop's streets
const int SKYLINE_MAX = 400;
const double SKYLINE_REACH = 40000, SKYLINE_REACH_LIT = 55000;       // m; how far off a landmark is still drawn, by day and with its windows lit (sim_landmark_far)
int skyline_count();                 // buildings
// One room behind many windows (a drill hall, a rink, a mess hall, a shop under a sawtooth roof, a factory floor): its windows
// light and go dark together. The lamp's threshold (gfx.h) for every window of room `room`: about `share` of such rooms are
// lit after dark, each at its one figure, the others never (255).
inline u8 room_lamp(int room, double share) { return hash2(room * 13 + 7, 4099) < share ? (u8)((0.10 + 0.55 * hash2(room * 5 + 1, 4099)) * 255) : (u8)255; }
V3 skyline_position(int building);   // where one stands, at street level
// The ground under each landmark, by its number: metres above the sea from the elevation survey (data/landmark_ground.csv). It is for where the
// scene's own ground does not reach: a line's map goes a kilometre or two out from it. over: it goes before the scene's ground too, where that is
// not the ground of 1950 (a plaza sunk since)
struct SkyLevel { float ground; int over; };
extern const SkyLevel SKYLINE_LEVEL[]; extern const int NSKYLINE_LEVEL;
// How much of what stands d metres off lies behind the earth's curve for an eye eyeH metres over the country about it: metres up from its foot; none
// as near as the eye's own horizon (6.6 km from a cab on the level). The earth's radius is taken a sixth longer, for the ordinary bending of light
// in the air, and the ground between to run evenly from the one to the other
double skyline_hidden(double d, double eyeH);
Mesh skyline_build(V3 anchor, bool close = false, int building = -1, double sink = 0, V3 toTrack = V3{0, 0, 0}, Mesh* interior = nullptr);    // interior: a depot's rooms, seen through its windows (drawn with indoor light)
       // toTrack: for a depot, from its centre to the near platform's outer edge    // close: the model for when they stand near (every storey's windows, a street front, cornices)
Mesh skyline_build_close(V3 anchor, int building, double sink = 0);      // a landmark that has a third, finest form, for right beside it: a building of the kit (kit.h), or a model of its own that has one; nothing for any other
bool skyline_kit(int building);         // whether it is a building of the kit
bool skyline_finest(int building);      // whether it has that finest form
bool skyline_sheer(int building);       // whether its forms have a see-through part that is to be drawn: half-clear sheets that stand for open timber and lattice
// From how far off a landmark's near form is drawn where that is less than the render quality has it for them all (quality.h, towerNear): metres, "near_m" in its record; 0: as the quality has it, as for all but one (Riverview Park, whose
// near form brings its own ground, its river and its streets with it: from the line, three kilometres off, they would lie on the plain as a pale patch). A near form that begins so is held at no quality: it is made as the eye comes near
// and let go again (sim.cpp, landmarks_update); from farther off the far form is drawn, as far as the horizon, by the rule of them all.
struct SkyNearer { int building; float near; };
extern const SkyNearer SKYLINE_NEARER[]; extern const int NSKYLINE_NEARER;
double skyline_nearer(int building);
// A near or finest form can be made a piece at a time, a piece to a frame (sim.cpp, form_share): of how many pieces it is (the model, and then where snow lies on it; Riverview Park's model is several, each with its own), and piece k of it into mb
int skyline_pieces(int building);
void skyline_piece(MeshBuilder& mb, int building, int k, bool finest, V3 anchor, double sink, V3 toTrack = V3{0, 0, 0});
// ---- Parts that move ----
// A landmark may have parts that move (a tower's parachutes, a carousel, a wheel): each a mesh of its own, in none of its still forms, and drawn as often and where the landmark's own code has it for the day of the year and the clock (seconds
// since midnight). That is a function of these alone: nothing is kept from one frame to the next, and what moves stands still while the clock does. They are held as long as the landmark's far form is, always; but where its near form
// has a distance of its own (skyline_nearer), with that, and its far form then has them standing.
struct SkyPart { int mesh; double size; V3 o, x, y, z; };      // one thing to draw: which of the landmark's meshes; how large the least of it is that matters, m (where that is under a pixel it is left out); its place from the landmark's own, and its axes
const int SKY_MESHES = 20, SKY_PARTS = 64, SKY_MOVERS = 4;      // at most: a landmark's moving meshes; what is drawn of them in a frame; landmarks that have such parts
int skyline_moving(int building);                               // how many moving meshes it has (0: none, as nearly all)
void skyline_moving_build(int building, Mesh* out);             // makes them
int skyline_moving_at(int building, int day, double clock, V3 eye, SkyPart* out);      // what there is to draw of them then, to an eye at `eye` from the landmark's own place
// A landmark that keeps hours of its own, and its lamps with it (gfx.h, DRAW_HOURS): how many of a form's indices do, which come first in it (form: 0 the far one, 1 the near, 2 the finest). 0: none of it, as nearly all
int skyline_hours(int building, int form);
V3 skyline_centre();
bool skyline_ballpark(int building);   // Wrigley Field: a model of its own, on its own ground (sim.cpp sets its level)
void wrigley_model(MeshBuilder& mb, V3 anchor, bool close);     // src/wrigley.cpp; anchor at the park's centre, on its ground
// A depot's particulars: which way its veranda faces (a unit vector, x east and z south), how deep it is, its roof's colour, its name board
struct SkyDepot { int building, fx, fz; float veranda; u8 roof[3]; const char* board; int style; };     // style: 0 the 1922 depot (Kenosha); 1 Racine, 2 Zion,
                                                                                                         // 3 Edison Court, 4 North Chicago Junction (src/depot.cpp)
// a station's building, canopy and shelters (src/depot.cpp): length along the line, depth, wall height, roof pitch, eaves;
// brick or siding; colours; the canopy over the platform (u from cA to cB, cD deep, its eaves cH high, curved brackets);
// a tower at the front (+1) or rear (-1) end, its width, walls' height and roof's height; an open shelter on the far
// platform (u from sA to sB, sD deep); a glazed shelter (u from gA to gB)
struct StationSpec { double L, W, wallH, pitch, eave; bool brick; Col wall, trim, roof, post; double cA, cB, cD, cH; bool brackets;
                     int tower; double tW, tH, tR, sA, sB, sD, gA, gB; };
const StationSpec* station_spec(int style);                  // null for the 1922 depot
extern const SkyDepot SKYLINE_DEPOT[];
extern const int NSKYLINE_DEPOT;
const SkyDepot* skyline_depot(int building);                 // null if it is not a depot
int skyline_in_kit(double x, double z, double over = 0);   // the building of the kit in whose ground plan (x, z) lies, or -1 (the tests, the render tool); over: in a block of it that stands higher than that
// How much room there is at (x, z) before the nearest landmark begins, metres, and `most` where there is that much (16 m at the most may be asked for): 0 under a roof of one. It goes by every landmark as it is modelled, the
// kit's, those with a model of their own and the plain ones alike: what of its far form lies overhead, 2.2 m and more over its ground, is its plan (skyline.cpp, plan_take; made with the far forms, in squares of a metre, of up to
// a two-hundredth of its length where it is longer than 200 m). A court, a garden or a lawn of its own is free ground.
double skyline_room(double x, double z, double most, int* building = nullptr);
bool skyline_kit_station_near(double x, double z, double r); // a station's building of the kit (KIT_STATION) stands within r of (x, z)
bool skyline_depot_near(double x, double z, double r);       // a depot stands within r of (x, z): that station has a building of its own
const SkyDepot* skyline_station_near(double x, double z, double r, V3* at);   // one of the line's other stations (a depot of style 1 to 4) within r, and where
// src/depot.cpp: c the tier's centre on its ground (relative to the mesh's anchor); foot how far its plinth goes down
// `in` (close to only): its rooms, seen through windows cut through its walls; without it the windows are dark panes
void depot_model(MeshBuilder& mb, const SkyTier& t, const SkyDepot& d, V3 c, bool close, V3 toTrack, double foot, MeshBuilder* in = nullptr);
// A waterless gas holder's particulars ("tank" in its record; a tier of shape "gastank"). Bearings in degrees, clockwise from north; metres. sides: its shell's, a post at each corner, the first at the
// bearing post. rise: of its domed roof; vent: how high the ventilator stands on that. walks: the walkways round it, the lowest at walk0, step apart. lift: the bearing of the lift in its lattice mast, main:
// of the gas main and its valve house (either -1: none). apron: how wide the pavement round its foot is. sign: a pilots' air marker on the roof, two lines, an arrow across the middle and two lines, reading
// toward the bearing signTurn, the arrow pointing the other way ("": none).
struct SkyTank { int building, sides, walks; float post, rise, vent, walk0, step, lift, main, apron, signTurn; u8 roof[3], paint[3]; const char* sign[4]; };
extern const SkyTank SKYLINE_TANK[]; extern const int NSKYLINE_TANK;
const SkyTank* skyline_tank(int building);      // null if it is not one
// src/gasholder.cpp: a gas holder, column-guided and telescoping or (gastank) waterless; c its centre on its ground; seed says how far up its lifts stand
void gasholder_model(MeshBuilder& mb, const SkyTier& t, V3 c, bool close, double foot, int seed);
// src/depot.cpp: the Milwaukee terminal's head house, c its centre on its ground
void terminal_model(MeshBuilder& mb, const SkyTier& t, V3 c, bool close, double foot);
// A water tower's particulars ("water" in its record): its kind (an elevated steel tank, a round masonry standpipe, a
// masonry octagon, a steel standpipe on the ground, a campanile), the tank's or the tower's width, the tank's height,
// its roof and bottom, how many legs and how far they spread, a red lamp on top; its paint or brick, its trim (the
// lettering on a steel tank, the stone dressings on a masonry one), its roof's colour; the name painted on it, and the
// bearing its front faces (x east, z south: towards the line, or the door's side)
enum { WT_ELEVATED, WT_STANDPIPE, WT_OCTAGON, WT_STEELPIPE, WT_CAMPANILE, WT_DECO };
enum { WT_BOTTOM_HEMI, WT_BOTTOM_ELLIPSE };
enum { WT_ROOF_CONE, WT_ROOF_PARAPET };
struct SkyWater { int building, style, legs, bottom, roof, lamp; float tankD, tankH, roofH, batter, front; u8 colour[3], trim[3], roofCol[3]; const char* text; };
// A landmark church: its bells hang belfry metres up; size 0-31 from its height (src/sound.cpp, web/music.js)
struct SkyChurch { int building; float belfry; int size; int catholic; };      // catholic: rings the Angelus
extern const SkyChurch SKYLINE_CHURCH[];
extern const int NSKYLINE_CHURCH;
// A landmark church modelled in full (a tier of shape "church"; src/church.cpp, from data/churches.json): which way its front
// faces (x east, z south); its style (Gothic, Romanesque, classical); its body: length and width, side walls' height, the roof's
// rise, the nave's width (between the columns or arcades) and its clerestory over the aisles (0: one roof over all); a
// half-polygon apse at the back (0: a flat end); a transept (its centre along the axis, span, depth); its towers (along and across
// the axis from the body's centre, width, the square shaft's height, the open belfry in the shaft's top, an octagonal stage over it,
// the top's height and kind); a dome over the crossing (along the axis, the drum's radius and height, the dome's height, the
// lantern's); its front (the wall's height before the gable, the gable's, a rose window's radius and height, one at the back,
// portals, the columns of a portico, its depth and the columns' height); the side windows (bays, width, height, sill, lights,
// round or pointed); a low annex (u0, u1, v0, v1, height); clock faces; colours outside and in; the interior (a hall church with
// two rows of columns, a basilica with arcades, one open room), its altar (Gothic, Baroque, a baldachin) and its glass
enum { CH_GOTHIC, CH_ROMANESQUE, CH_CLASSICAL, CH_DECO };        // deco: a modern chapel of the 1930s (Madonna della Strada)
enum { CH_SPIRE, CH_ONION, CH_PYRAMID, CH_CROWN, CH_CAP, CH_TILE, CH_CUPOLA, CH_CROSS };     // cross: a flat top and a stone cross
enum { CH_HALL, CH_BASILICA, CH_OPEN };
// A tower built stage by stage, from the bottom up (the Gothic, Romanesque and classical churches; the deco chapel keeps the
// fields above for its own). A stage: its height and width (0: as the stage below), its plan, what each face carries (n of
// them: slit windows in `a` tiers, glazed windows, louvred belfry openings, a clock, a blind arcade, a round window, open arches),
// what stands at its corners and what ends it. The top: flat, a spire (flags: 1 lucarnes at its foot, 2 broaches at the
// corners of a square stage, 4 pinnacles at them), a pyramid (topW its eaves' width), a bell-shaped dome of eight faces (flags:
// 1 round dormers on four of them) under an open lantern lantH high, a round dome, a crown of pinnacles, a gabled roof; then a
// cross crossH high (flags 16: its clock dials lit after dark, where a source says so). y0: where it starts (0 the ground; a ridge turret starts on the roof). door: a portal at its foot on the
// front (2: under a gable).
enum { CS_SQUARE, CS_OCT, CS_ROUND };
enum { CF_PLAIN, CF_SLITS, CF_WINDOW, CF_LOUVRE, CF_CLOCK, CF_ARCADE, CF_ROUND, CF_OPEN, CF_ROSE };      // rose: a round window in the front face alone (a tower in the middle of a front, its wheel window over the door)
enum { CC_NONE, CC_PILASTER, CC_BUTTRESS, CC_PIERS, CC_PINNACLES };
enum { CK_NONE, CK_STRING, CK_CORNICE, CK_HEAVY, CK_PARAPET, CK_GABLETS };
enum { CT_FLAT, CT_SPIRE, CT_PYRAMID, CT_BELL, CT_DOME, CT_CROWN, CT_GABLE };
struct SkyChStage { float h, w; unsigned char plan, face, n, corner, crown, tone; float a; };
struct SkyChTower { float u, v, y0, w; int door, nst; SkyChStage st[8]; int top; float topH, topW, lantH, crossH; int flags; float turn; };      // turn: degrees about its own middle, from the axis toward the right (45: a tower standing cornerwise)
const int CH_MAXTOWER = 6;
struct SkyChurchModel {
    int building; float fx, fz; int style;
    float L, W, eave, rise, naveW, clere;
    float apseR, apseH;
    float trU, trSpan, trD;
    int ntw; float tu[2], tv[2]; float tw, tH, bel, oct, topH; int topKind;
    float domeU, domeR, drumH, domeH, lantH;
    float facH, gable, roseR, roseY, rearR, rearY; int portals, portico; float porD, colH;
    int bays; float winW, winH, sill; int lights, round;
    float annex[5];
    int clock;
    u8 wall[3], trim[3], roof[3], top[3], inWall[3], ceil[3], floor[3];
    int interior, altar, glass;
    // a deco chapel's own: its tower's depth across the axis, its front block's depth and width, the screen wall's height at its
    // back, how far its podium runs on behind that (its apse, apseR deep and apseH high, is the ribbed vault between screen and nave)
    float tD, frontD, frontW, rearH, podBack;
    // the staged towers, and what else the particulars above could not say: a porch before the front's centre (its depth,
    // height, width, arches; kind 1 a flat screen under a parapet, 2 gabled); gabled hoods over the portals; a great window
    // in the front's centre (width, height, sill, lights); a statue in a niche in the gable; a pierced parapet over the side
    // walls; statues in niches on the side walls' piers; the transept ends' windows (width; 0 the builder's own), lower wings
    // flanking its arms (their depth along the axis, height); the dome's square podium, the attic over its drum, clock
    // dormers on it; (classical) the portico's columns standing between two pylons, a segmental pediment's rise over them;
    // the ceiling (0 a vault, 1 flat and coved); the apse's plan (0 five faces as high as apseH, 1 round and low with a
    // half cone)
    int nTower; SkyChTower tower[CH_MAXTOWER];
    float porchD, porchH, porchW; int porchArches, porchKind, portalGables;
    float gwW, gwH, gwSill; int gwLights, niche;
    float parapet; int statues;
    float trWinW, trWing, trWingH;
    float domePod, domeAttic; int domeClocks;
    int antis; float segRise;
    int ceiling, apseKind;
    float gableW;        // the front gable's width where it stands between two towers (0: the roof's whole width)
    int annexMirror;     // the annex answered by another on the other side
    float porW;          // the portico's width over its columns (0: fitted between the towers or to the front)
    float annexB[5];     // a second annex (u0, u1, v0, v1, height)
    float apseLen;       // a straight bay of chancel before the apse's round or five-sided end
    float trEave, trRise;   // a transept whose arms stand higher than the side walls and under a steeper roof: their walls' height and their
                            // roof's rise (0: the side walls' height, and the main roof's pitch; St. Peter's, Niles Center)
    int dormers;         // a row of so many dormers up each slope of the main roof (St. Patrick's, Milwaukee):
    float dormer[7];     // the first one's middle along the axis, their step, their width, how far their upright faces stand from the axis, the sill, the eaves and the ridge
};
extern const SkyChurchModel SKYLINE_CHMODEL[];
extern const int NSKYLINE_CHMODEL;
const SkyChurchModel* skyline_church_model(int building);    // null if it is not modelled in full
// src/church.cpp: c the body's centre on its ground; foot how far its footings go down; `in` (close to only): the inside, seen
// through the windows (stained glass, drawn blended); without it the glass is opaque, and after dark lit from within
void church_model(MeshBuilder& mb, const SkyTier& t, const SkyChurchModel& s, V3 c, bool close, double foot, MeshBuilder* in = nullptr);
// A landmark modelled in its own right (a tier of shape "model"; "model" in its record): which one, and the east axis of the
// street grid it is laid out on (x east, z south). Uptown's at Broadway and Lawrence (src/uptown.cpp): the Aragon Ballroom, the
// Uptown National Bank building, the Riviera Theatre with its shops and flats
// The landmarks seen from the Evanston line (src/evanston.cpp): Dyche Stadium, the Baha'i House of Worship, the Calvary Cemetery
// gate and the boarded Calvary station house across Chicago Avenue from it, and downtown Evanston's Hotel Orrington
enum { MODEL_ARAGON, MODEL_BANK, MODEL_RIVIERA, MODEL_DYCHE, MODEL_BAHAI, MODEL_CALVARY_GATE, MODEL_CALVARY_STATION, MODEL_ORRINGTON,
       MODEL_MART, MODEL_AUDITORIUM, MODEL_PITTSFIELD, MODEL_CARBIDE, MODEL_GRANADA, MODEL_UPTOWN_THEATRE, MODEL_EDGEWATER, MODEL_NASH,
       MODEL_OSCAR_MAYER, MODEL_FIELD_GARDENS, MODEL_BRYN_MAWR, MODEL_BELLE_SHORE,
       MODEL_WRIGLEY, MODEL_JEWELERS, MODEL_TRIBUNE, MODEL_PALMOLIVE, MODEL_BOARD_OF_TRADE, MODEL_CHICAGO_TEMPLE,
       MODEL_LASALLE_WACKER, MODEL_STRAUS, MODEL_VIC_THEATRE, MODEL_BELMONT_SHEFFIELD,
       MODEL_WILSON_SHOPS, MODEL_SHERIDAN_PLAZA, MODEL_HARRISON_SHOPS,
       MODEL_HOWARD_THEATRE, MODEL_NORSHORE, MODEL_BROADWAY_ARMORY,
       MODEL_FIELD_BUILDING, MODEL_ONE_LASALLE, MODEL_FOREMAN, MODEL_BANKERS,
       MODEL_CIVIC_OPERA, MODEL_MORRISON, MODEL_MATHER, MODEL_FURNITURE_MART,
       MODEL_WIRT_DEXTER, MODEL_ISABELLA, MODEL_MCJUNKIN, MODEL_SEWAGE_WORKS, MODEL_NAVY_CAMPS,
       MODEL_NILES_HIGH, MODEL_SEARLE, MODEL_HOLY_NAME,
       MODEL_MKE_CITY_HALL, MODEL_WIS_TELEPHONE, MODEL_WIS_TOWER,
       MODEL_SCHROEDER, MODEL_GAS_LIGHT, MODEL_GESU, MODEL_RIVERVIEW, MODEL_PAIR_O_CHUTES,
       MODEL_KIT };                 // MODEL_KIT and on: a building of the kit, by its number there (kit.h)
struct SkyModel { int building, kind; float ex, ez; };
extern const SkyModel SKYLINE_MODEL[];
extern const int NSKYLINE_MODEL;
const SkyModel* skyline_model(int building);                 // null if it is not modelled so
// src/uptown.cpp: c the plan's centre on its ground; foot how far its footings go down
void uptown_model(MeshBuilder& mb, const SkyTier& t, const SkyModel& m, V3 c, bool close, double foot);
// src/evanston.cpp: the same for the Evanston line's landmarks (MODEL_DYCHE and after)
void evanston_model(MeshBuilder& mb, const SkyTier& t, const SkyModel& m, V3 c, bool close, double foot);
// The same for the main line's landmarks modelled in full since: src/mart.cpp (the Merchandise Mart, the Auditorium Building),
// src/loop_towers.cpp (the Pittsfield and Carbide and Carbon Buildings), src/theatres.cpp (the Granada and Uptown Theatres),
// src/edgewater_nash.cpp (the Edgewater Beach Hotel; Nash Motors' main plant, Kenosha)
void mart_auditorium_model(MeshBuilder& mb, const SkyTier& t, const SkyModel& m, V3 c, bool close, double foot);
void loop_towers_model(MeshBuilder& mb, const SkyTier& t, const SkyModel& m, V3 c, bool close, double foot);
void theatres_model(MeshBuilder& mb, const SkyTier& t, const SkyModel& m, V3 c, bool close, double foot);
void edgewater_nash_model(MeshBuilder& mb, const SkyTier& t, const SkyModel& m, V3 c, bool close, double foot);
// src/oscar_mayer.cpp: Oscar Mayer & Co.'s packing plant, Sedgwick Street
void oscar_mayer_model(MeshBuilder& mb, const SkyTier& t, const SkyModel& m, V3 c, bool close, double foot);
// src/field_gardens.cpp: the Marshall Field Garden Apartments
void field_gardens_model(MeshBuilder& mb, const SkyTier& t, const SkyModel& m, V3 c, bool close, double foot);
// src/bryn_mawr.cpp: the Bryn Mawr and Belle Shore Apartment Hotels
void bryn_mawr_model(MeshBuilder& mb, const SkyTier& t, const SkyModel& m, V3 c, bool close, double foot);
// src/river_towers.cpp: the Wrigley Building and the Jewelers (Pure Oil) Building, by the river
void river_towers_model(MeshBuilder& mb, const SkyTier& t, const SkyModel& m, V3 c, bool close, double foot);
// src/michigan_towers.cpp: the Tribune Tower and the Palmolive Building with the Lindbergh Beacon, on North Michigan Avenue
void michigan_towers_model(MeshBuilder& mb, const SkyTier& t, const SkyModel& m, V3 c, bool close, double foot);
// The Lindbergh Beacon on the Palmolive Building (src/michigan_towers.cpp; its meshes made with the building's close model): what
// to draw of it this frame, after the scene's opaque parts (sim.cpp): its lamp, at rest by day and turning after dark, and after
// dark its two beams, the one sweeping the sky once in 30 seconds and the one fixed on Municipal Airport, and the lamps' glare;
// each a mesh with its placement (origin and axes), drawn blended or not with the DRAW_* flags given. skyPos: where the skyline's
// buildings stand (sim.cpp's); clock: seconds since midnight; lit: how far the lamps have come on (ENV_LIT); dark: how far night
// has fallen (0 by day, 1 in full darkness). Returns how many parts it filled in, at most BEACON_PARTS.
struct BeaconPart { const Mesh* m; V3 o, x, y, z; bool blend; int flags; };
const int BEACON_PARTS = 6;
int lindbergh_beacon(const V3* skyPos, int nsky, double clock, double lit, double dark, V3 eye, BeaconPart* out);
// src/lasalle_towers.cpp: the Board of Trade, the Chicago Temple and the LaSalle-Wacker Building, in the Loop
void lasalle_towers_model(MeshBuilder& mb, const SkyTier& t, const SkyModel& m, V3 c, bool close, double foot);
// src/straus.cpp: the Straus Building (the Continental Companies Building in 1950) with its beehive, on South Michigan Avenue
void straus_model(MeshBuilder& mb, const SkyTier& t, const SkyModel& m, V3 c, bool close, double foot);
// src/belmont.cpp: the Victoria (Vic) Theatre and the Belmont-Sheffield Trust and Savings Bank Building, at the 'L''s Belmont station
void belmont_model(MeshBuilder& mb, const SkyTier& t, const SkyModel& m, V3 c, bool close, double foot);
// src/wilson.cpp: the 'L''s Wilson Avenue shops and lower yard, and the Sheridan Plaza Hotel, at Wilson Avenue
void wilson_model(MeshBuilder& mb, const SkyTier& t, const SkyModel& m, V3 c, bool close, double foot);
// src/harrison.cpp: the North Shore Line's Harrison Street shops and yard, Milwaukee
void harrison_model(MeshBuilder& mb, const SkyTier& t, const SkyModel& m, V3 c, bool close, double foot);
// src/howard_theatres.cpp: the Howard and Norshore Theatres on Howard Street, beside the 'L''s Howard terminal
void howard_theatres_model(MeshBuilder& mb, const SkyTier& t, const SkyModel& m, V3 c, bool close, double foot);
// src/armory.cpp: the Broadway Armory (built as the Chicago Arena ice rink), beside the 'L' between Thorndale and Granville
void armory_model(MeshBuilder& mb, const SkyTier& t, const SkyModel& m, V3 c, bool close, double foot);
// src/field_onelasalle.cpp: the Field Building and the One LaSalle Street Building, on LaSalle Street
void field_onelasalle_model(MeshBuilder& mb, const SkyTier& t, const SkyModel& m, V3 c, bool close, double foot);
// src/foreman_bankers.cpp: the American National Bank (Foreman State National Bank) Building and the Bankers Building
void foreman_bankers_model(MeshBuilder& mb, const SkyTier& t, const SkyModel& m, V3 c, bool close, double foot);
// src/opera_morrison.cpp: the Civic Opera Building on Wacker Drive and the Morrison Hotel's tower
void opera_morrison_model(MeshBuilder& mb, const SkyTier& t, const SkyModel& m, V3 c, bool close, double foot);
// src/mather_furniture.cpp: the Mather Tower on Wacker Drive and the American Furniture Mart on Lake Shore Drive
void mather_furniture_model(MeshBuilder& mb, const SkyTier& t, const SkyModel& m, V3 c, bool close, double foot);
// src/dexter_isabella.cpp: the Wirt Dexter Building on Wabash Avenue and the Isabella Building on Van Buren Street, beside the 'L'
void dexter_isabella_model(MeshBuilder& mb, const SkyTier& t, const SkyModel& m, V3 c, bool close, double foot);
// src/mcjunkin.cpp: the McJunkin Building on Broadway at Wilson Avenue
void mcjunkin_model(MeshBuilder& mb, const SkyTier& t, const SkyModel& m, V3 c, bool close, double foot);
// src/sewage_works.cpp: the North Side Sewage Treatment Works at Howard Street and McCormick Boulevard
void sewage_works_model(MeshBuilder& mb, const SkyTier& t, const SkyModel& m, V3 c, bool close, double foot);
// src/skokie.cpp: Niles Township High School (1938) with its athletic field, and G. D. Searle & Co.'s laboratories (1942), Skokie
void skokie_model(MeshBuilder& mb, const SkyTier& t, const SkyModel& m, V3 c, bool close, double foot);
// src/holy_name.cpp: Holy Name Cathedral, State and Superior Streets, as about 1950, with the rectory of 1929 behind its apse
void holy_name_model(MeshBuilder& mb, const SkyTier& t, const SkyModel& m, V3 c, bool close, double foot);
// src/milwaukee_towers1.cpp: Milwaukee City Hall, the Wisconsin Telephone Company Building and the Wisconsin Tower
void milwaukee_towers1_model(MeshBuilder& mb, const SkyTier& t, const SkyModel& m, V3 c, bool close, double foot);
// src/milwaukee_towers2.cpp: the Hotel Schroeder, the Milwaukee Gas Light Company's building and the Church of the Gesu, Milwaukee
void milwaukee_towers2_model(MeshBuilder& mb, const SkyTier& t, const SkyModel& m, V3 c, bool close, double foot);
// src/riverview.cpp: Riverview Park, the amusement park at Western and Belmont Avenues, Chicago, and in it, a landmark of its own, the Pair-O-Chutes, its parachute tower. detail: 0 far off, 1 near, 2 the finest form, for right beside it.
// The park's near and finest forms are made of RIVERVIEW_PIECES pieces (k; its far form and the tower of one)
const int RIVERVIEW_PIECES = 10;
void riverview_model(MeshBuilder& mb, int kind, V3 c, int detail, int k);
int riverview_moving(int kind);                                 // (the parts that move, as skyline_moving and the two after it; 0 for any other kind)
void riverview_moving_build(int kind, Mesh* out);
int riverview_moving_at(int kind, int day, double clock, V3 eye, SkyPart* out);
bool riverview_open(int day, double clock);                     // is the park open at this day of the year and clock: its rides run and, after dark, its lamps are lit
int riverview_hours(int kind, int detail);                      // (skyline_hours, for its two landmarks)
// The ground model's height at a point of the world (metres east and south, as a tier's x and z), for a landmark whose parts
// stand far apart on ground that is not level (a school's playing field 200 m from its building): set by the simulator before
// the landmarks are made (sim.cpp, landmark_place); null where there is no ground to ask, and a model then stands level
extern double (*skyline_ground_at)(double x, double z);
// src/navy_camps.cpp: the navy's recruit camps at Great Lakes. Nothing is drawn here: the 199 buildings stand section by section with the line's own
void navy_camps_model(MeshBuilder& mb, const SkyTier& t, const SkyModel& m, V3 c, bool close, double foot);
// A building of the Loyola University campus or of Mundelein College beside it modelled in full (a tier of shape "campus"; src/loyola.cpp,
// from its record's "campus" particulars): which of them it is, how its plan is turned (the angle in degrees from the map's east to
// its own, x east and z south), the colours of its walls, its trim and its roofs. Madonna della Strada Chapel is a church (CH_DECO).
enum { CAMPUS_MUNDELEIN, CAMPUS_CUDAHY_SCIENCE, CAMPUS_DUMBACH, CAMPUS_LIBRARY, CAMPUS_GYM, CAMPUS_JESUIT_RESIDENCE, CAMPUS_PIPER };
struct SkyCampus { int building, style; float rot; u8 wall[3], trim[3], roof[3]; };
extern const SkyCampus SKYLINE_CAMPUS[];
extern const int NSKYLINE_CAMPUS;
const SkyCampus* skyline_campus(int building);               // null if it is not one of them
// src/loyola.cpp: c the plan's centre on its ground; foot how far its walls go down
void campus_model(MeshBuilder& mb, const SkyTier& t, const SkyCampus& s, V3 c, bool close, double foot);
extern const SkyWater SKYLINE_WATER[];
extern const int NSKYLINE_WATER;
const SkyWater* skyline_water(int building);                 // null if it is not a water tower
// src/watertower.cpp: c its centre on its ground; foot how far its footings go down
void watertower_model(MeshBuilder& mb, const SkyTier& t, const SkyWater& w, V3 c, bool close, double foot);
