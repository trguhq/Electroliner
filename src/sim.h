// The simulator: one route, one train, one camera.
#pragma once
#include "world.h"
#include "train.h"
#include "control.h"
#include "cta.h"
#include "nsl.h"
#include "branch.h"
#include "cnw.h"
#include "skyline.h"
#include "ev_stations.h"
#include "smoke.h"

enum { KEY_POWER = 1, KEY_BRAKE = 2, KEY_EMERGENCY = 3, KEY_CAMERA = 4, KEY_RESET = 5, KEY_CONFIDENCE = 6, KEY_UNDATED = 7, KEY_RECONSTRUCTED = 8, KEY_ENDS = 9, KEY_HORN = 10, KEY_BELL = 11,
       KEY_CAM_FWD = 12, KEY_CAM_BACK = 13, KEY_CAM_LEFT = 14, KEY_CAM_RIGHT = 15, KEY_CAM_UP = 16, KEY_CAM_DOWN = 17, KEY_CAM_FAST = 18, KEY_FLY = 19, KEY_AIM = 20, KEY_ORBIT = 21, KEY_CAB_LIGHT = 22, KEY_BRAKE_APPLY = 23, KEY_BRAKE_RELEASE = 24 };      // 23, 24: with the advanced controls, the brake valve a position toward application and toward release (then KEY_POWER and KEY_BRAKE are the controller a point up and a point down)      // 22: the cab light, on and off (sim.cpp, "The cab light")      // 9: change ends (the motorman walks to the other cab; only at a stand)      // 12-18: a camera's, held (the free camera's, and the flying one's); 19: the flying camera, on (from any view but the cab) and off; 20: it looks at the driver's place; 21: it goes round that, on and off
enum { CAM_CAB, CAM_CHASE, CAM_SIDE, CAM_FRONT, CAM_BROAD, CAM_HIGH, CAM_COACH, CAM_LOUNGE, CAM_COUNT, CAM_FLY = CAM_COUNT };      // COACH and LOUNGE are inside the train; FLY is the flying camera's, the last of the camera key's round once it has been flown in this run
const int MAX_STOPS = 128;        // stations a run can start from or stop at
enum { HUD_SPEED, HUD_S, HUD_LENGTH, HUD_GRADE, HUD_LEVER, HUD_ACCEL, HUD_SECTIONS, HUD_CAMERA,
       HUD_NEXT_STOP, HUD_EMERGENCY, HUD_STOPPED_AT, HUD_STOPS_MADE, HUD_DEST, HUD_CLOCK, HUD_DIR, HUD_LIT, HUD_SIGNAL, HUD_SIGNAL_DIST, HUD_LIMIT, HUD_LIMIT_NEXT, HUD_LIMIT_DIST, HUD_ORDER, HUD_ORDER_DIST, HUD_ORDER_NO, HUD_TURN, HUD_NEXT_STOP_NO, HUD_WRONG,
       HUD_CTL_ADVANCED, HUD_CTL_POINT, HUD_CTL_POINTS, HUD_CTL_HANDLE, HUD_CTL_HANDLES, HUD_CTL_CIRCUIT, HUD_CTL_RUNNING, HUD_CTL_AMPS, HUD_CTL_TRIPPED, HUD_BRAKE_KIND, HUD_BRAKE_POS, HUD_BRAKE_CYL, HUD_GAUGES, HUD_CTL_LOAD, HUD_CTL_RUNS, HUD_COUNT };      // CTL_RUNS: the handle's places that may be run on, place n as bit n (22 at most: a float holds them all)      // GAUGES: the gauge HUD is in the picture (the page keeps its notices clear of it);      // CTL_, BRAKE_: the controller and the brake valve (control.h): the point the motors are on and how many there are, the handle's place and its places, the circuit (CTL_OFF ..), 1 on a point without resistance, the motors' current (1: the notching current), 1 with the line breaker open; the valve's kind (BRAKE_SELF, BRAKE_LAP), its position (a lap valve's BV_; a self-lapping one's eighths, 9 emergency), the brake cylinder (1 full service)      // SIGNAL: the next block signal ahead (0 green, 1 yellow, 2 red; -1 none within 3 km)

// What is heard (sound.cpp fills it each frame, web/sound.js plays it): the player's train, then up to SND_MAX other sources,
// each SND_W floats: id, kind, metres from the ear, x, Doppler factor, a (a train's speed, m/s; a siren's kind: 1 police,
// 2 fire), flags, y, z. (x, y, z) is the way to it from the ear, a unit vector in the camera's frame: x -1 left .. +1 right,
// y -1 below .. +1 above, z -1 ahead .. +1 behind (0, 0, 0 at the ear). The player's own train the same: OWN_PAN, OWN_UP, OWN_BACK.
enum { SND_N, SND_SPEED, SND_POWER, SND_BRAKE, SND_INSIDE, SND_HORN, SND_BELL, SND_KIND, SND_OWN_DIST, SND_OWN_PAN, SND_BRIDGE, SND_CURVE, SND_CARS, SND_ACCEL, SND_EMERGENCY, SND_STREET, SND_OWN_UP, SND_OWN_BACK, SND_HEAD };      // STREET: on track laid in a paved street (Milwaukee)
enum { SND_TRAIN = 1, SND_CROSSING = 2, SND_SIREN = 3, SND_CHURCH = 4 };      // CHURCH: a = the clock; flags: 1 December, size << 1, day of the year << 6, midnight piece << 15 (sound.cpp), Catholic << 17
enum { SND_F_HORN = 1, SND_F_BELL = 2, SND_F_HORN_TYPE = 4, SND_F_CTA = 8, SND_F_CURVE = 16, SND_F_MOTORS = 256 };      // HORN_TYPE: an Electroliner's air horn, not a whistle; CURVE: times 0 to 15, how sharp the curve is that the train is on (15: 60 m radius or less, 0: 220 m or more)
// MOTORS: times how many places of the train have motors (its motor cars; a locomotive counts as three)
// After the sources: how many knocks there are in this frame (KNOCKS), then so many times three floats: whose they are (a
// source's id; 0 the player's own train), when in the frame (s from its start) and how far from the ear (m). A knock is one
// axle of a train going over the gap where a rail of one track crosses a rail of another (world_frogs).
// After those: where the motors are that are heard apart (MOTORS: how many places, then so many times SND_MOTOR_W floats): whose
// (as above), which place of the train, metres from the ear, x (as above), Doppler factor, and how strongly it is heard against a
// motor car's 1. A place is a motor truck of an Electroliner, a motor car, or a locomotive. The player's train's come first, then
// the nearest moving trains', each whole; a train whose places are not told is heard from one place, its own.
const int SND_MAX = 24, SND_W = 9, SND_KNOCKS = SND_HEAD + SND_MAX * SND_W, SND_KNOCK_MAX = 24;
const int SND_MOTORS = SND_KNOCKS + 1 + 3 * SND_KNOCK_MAX, SND_MOTOR_MAX = 32, SND_MOTOR_W = 6, SND_CAB = SND_MOTORS + 1 + SND_MOTOR_W * SND_MOTOR_MAX, SND_BUZZER = SND_CAB, SND_FAN = SND_CAB + 1;      // SND_BUZZER: the signal's buzzer in the cab is sounding; SND_FAN: the cab's fan, 0 at rest to 1 at speed      // (web/sound.js has the same)
// The driven train's controller and brake valve (control.h; sound.cpp, "the unit switches and the brake's air"). POINTS: a count that
// goes up by one each time the motors' circuit is changed, a point taken or dropped (it runs round at SND_POINTS_WRAP; -1: no
// controller is at work, the computer has the train). POINT_HOW: how heavy the newest of them was (SND_SW_*). POINT_ARC: the motors'
// current that was broken, when it opened the circuit (1: the current the points are taken at). AIR_IN, AIR_OUT: how fast the brake
// cylinder is filling, or emptying, in full service applications a second.
const int SND_POINTS = SND_CAB + 2, SND_POINT_HOW = SND_CAB + 3, SND_POINT_ARC = SND_CAB + 4, SND_AIR_IN = SND_CAB + 5, SND_AIR_OUT = SND_CAB + 6, SND_PUMP = SND_CAB + 7, SND_FLOATS = SND_CAB + 8, SND_POINTS_WRAP = 4096;      // SND_PUMP: the driven train's compressor is running (its governor is the simulator's, so that the gauge and the sound are one)
enum { SND_SW_ONE = 1, SND_SW_SEVERAL = 2, SND_SW_OFF = 3, SND_SW_BREAKER = 4 };      // one unit switch; several at once (the first point, a change of grouping); all open, the controller thrown off; the line breaker opened

// A grade crossing's protection: flashing lights, and gates that come down ahead of the train.
struct Crossing {
    bool active; double since, gate;      // gate: 0 raised .. 1 lowered (the same count runs at a crossing with a wigwag or flashers only: no arm is drawn there)
    struct Mast { bool known; V3 o, x; double len; } mast[2];      // where its two signals stand (signal_place)
};
const int MAX_CROSSINGS = 256;

Placement signal_place(const RouteData& rd, const SceneCrossing& c, int k, double& armLen);
// The level crossings of another line that is seen from the one driven (line.h, OTHER_RAIL): their gates go down for the trains there. One's place: the middle between that line's two tracks, the way along them and square to them; its two
// gates (as signal_place has them) and how long their arms are; and which of Sim::crossings it has (after the line's own)
struct OtherCross { V3 at, along, across; Placement gate[2]; double len[2]; int index; }; bool sim_other_crossing(int j, OtherCross& o);
bool sim_crossing(int i, Frame& f);          // where the i-th level crossing is on its line's track: the driven line's, and after them those of the others that are seen from it, as Sim::crossings has them (false: there are no more)
struct Traffic;
Traffic* traffic_create(const World& w);
void traffic_streets(Traffic& t, const World& w); bool traffic_beyond(const Traffic& t);      // the streets laid anew for a world that the free camera is set out in (World::roam: those of the city about another line with them) or put away from; are they in?
void traffic_about(Traffic& t, V3 eye);           // where the free camera is: what is about it drives
int traffic_signals(const Traffic& t, const int** list);      // the corners with signals that are not the line's own scene's: their numbers
struct SceneJunction; const SceneJunction& traffic_junction(const Traffic& t, int i);      // a street corner by the number that a signal or sign has it under: the line's own, and after them the other scene's
// (After 0.2.82.) The trains on the yards' tracks (src/freight_move.h), told before each step: each the leg it is on and the
// stretch of that leg it is on or about to be (from, to, metres along the leg). Vehicles wait for them where a street
// crosses such a track. traffic_move_crossings: (tools) how many such places there are, and place i of them.
const int TRAFFIC_MOVES = 8 + CNW_MAX_TRAINS;      // as many at once: eight on the yards' tracks, and the Chicago & North Western's on its own
void traffic_moves(Traffic& t, const int* leg, const double* from, const double* to, int n);
int traffic_move_crossings(const Traffic& t, int i, int* path, double* along, int* leg, double* arc, V3* at);
void traffic_step(Traffic& t, const Crossing* cr, const double* trainSpans, int nspans, double clock, double trainS, double dt);   // spans: (s0, s1) pairs of the line a train holds or is about to
void traffic_reset(Traffic& t, double clock, int weekday);         // which slots carry a vehicle at this hour
bool traffic_active(const Traffic& t, int i); bool traffic_car_near(const Traffic& t, int i, V3 at, double reach);
int traffic_signal(int junction, int axis, double clock);          // 0 green, 1 amber, 2 red for the street along axis (0: a, 1: b)
const Mesh* traffic_beacon(const Traffic& t, int i, double clock);  // a police car's or fire engine's lamp while it flashes on
V3 traffic_beacon_at(const Traffic& t, int i);                     // where that lamp stands, in the vehicle's frame (-z forward)
int traffic_count(const Traffic& t);
int traffic_siren(const Traffic& t, int i);              // 0, or a vehicle out with its siren going: 1 a police car, 2 a fire engine
double traffic_car_speed(const Traffic& t, int i);
void traffic_car_state(const Traffic& t, int i, double clock, double* out);      // for the tools: what a vehicle is doing and what is ahead of it
int traffic_tool_waits(const World& w, const Traffic& t, double* out, int cap);      // for the tools and the tests: where vehicles wait for our trains, at every place a street crosses our tracks (ten figures each: src/traffic.cpp)
int traffic_tool_tracks(const World& w, const Traffic& t, int path, double d0, double* out, int cap);      // for the tools and the tests: the tracks as drawn that a street crosses about its crossing of ours (six figures each: src/traffic.cpp)
double traffic_tool_clear(const World& w, const Traffic& t, int path, int dir, double d0, double stop, double len);      // ... and how near the middle of a side track vehicles standing there come
int traffic_tool_rails(const Traffic& t, double* out, int cap);      // for the tools: where streets with traffic cross our tracks on the level without gates (seven figures each: src/traffic.cpp)
const Mesh& traffic_mesh(const Traffic& t, int i);
bool traffic_is_bus(const Traffic& t, int i);
int sim_ghosts(double clock, V3 near, double reach, V3* at, double* fade, int max);
double sim_ghost_expect(int area, bool night, double* m2);
int ghost_season_day(int year, int k);
double traffic_car_s(const Traffic& t, int i);          // where along the line a car is (to draw only where the world is loaded)
const Mesh& traffic_glow(const Traffic& t, int i);      // a moving vehicle's lamps after dark
V3 traffic_car(const Traffic& t, const SceneData& sc, int i, V3& fwd);
double traffic_car_slope(const Traffic& t, int i);      // rise over run of the street under it, the way it goes
// A tractor and semi-trailer is drawn in two parts, the trailer turned about its coupling: where vehicle i's trailer is
// drawn (false: it has none), given the vehicle's place and heading from traffic_car; tilted to the street as the
// tractor is, or level (for its tail lamps' glow). traffic_trailer_mesh: the trailer, or its tail lamps' glow.
bool traffic_trailer(const Traffic& t, int i, V3 pos, V3 fwd, bool tilted, Placement& P);
const Mesh& traffic_trailer_mesh(const Traffic& t, bool glow, int i = -1);      // (i: whose trailer, for its paint)
int traffic_tool_semi(Traffic& t, int path, int dir, double d);      // for the tools: a semi alone on a street
// (not yet published) The kinds of 1950's streets added to the first twelve (src/traffic.cpp: two delivery vans, a milk van, an ambulance, a tank truck, a wrecker),
// each in several paints, and the trailer trucks' paints. traffic_lettering: what is drawn over vehicle i's body, or over its trailer (*trailer
// true: at the trailer's place): its words in strokes while the eye is near (`away` metres off), each line as one band of its tone beyond; nullptr: none.
const Mesh* traffic_lettering(const Traffic& t, int i, double away, bool* trailer);
// For the tools: how many kinds there are and a kind's name; how many paints a kind has (0: it has none of its own) and a paint's name; the triangles of a kind
// in a paint (part 0 its body, or a semi's tractor; 1 its lettering in strokes; 2 in bands; 3 a semi's trailer); a vehicle's kind and paint; and a vehicle of a
// kind and paint set standing d along a street, facing `dir` (clear: the street's own traffic taken off it first). Returns the vehicle's number.
int traffic_kinds(); const char* traffic_kind_name(int kind); int traffic_paints(int kind); const char* traffic_paint_name(int kind, int paint);
long traffic_tool_triangles(const Traffic& t, int kind, int paint, int part);
int traffic_car_kind(const Traffic& t, int i, int* paint); double traffic_kind_half(int kind);      // (half a kind's length)
int traffic_tool_stand(Traffic& t, int path, int dir, double d, int kind, int paint, bool clear);

const double LEVER_DEAD = 0.12;    // of the lever's travel, each side of off: no power and no brake
struct Sim {
    World world;
    Train train;
    int coachCars;                  // 0: the player drives the Electroliner; otherwise a train of this many standard steel cars
    int ctaCars;                    // or, if not 0, a CTA train of this many 4000-series cars (the Evanston Express)
    int freight;                    // or, if not 0, a freight train: that of this freight run, counted from 1 (src/freight_run.h)
    // (After 0.2.82.) The freight on the yards' tracks (src/freight_move.h; src/sim.cpp, "The player's freight on the yards'
    // tracks"): mv the move it is on, counted from 1 (0: it is on the main line); mvLeg the leg of that move (0 its first);
    // mvArc how far along the leg its leading end is; mvIn: it is the move into the yard its run ends at. mvEnd: the move it
    // will take there (counted from 1; 0: none, its run ends on the main line), and mvEndS where its front is on the main
    // line as that move begins. mvDone: it stands in the yard, its run over.
    int mv, mvLeg, mvEnd; double mvArc, mvEndS; bool mvIn, mvDone;
    int turn; double turnT;         // the train being turned on Roosevelt Road's centre track by the computer: the stage, and how long in it
    bool loopTurned; double turnS;  // a CTA train going round the Loop: it has come along Van Buren and turned up Wabash
    double loopA, loopB, loopR; V3 loopC, loopH, loopM;     // the curve at Tower 12: from the southbound line at loopA (heading loopH) round a quarter circle (centre loopC, radius loopR) to ours at loopB (heading loopM)
    Mesh trafficLamp[3], trafficPost; float* signalY;   // a street signal's lit lamp (green, amber, red), and the ground at each signal post (lazily)
    double southEnd;                // North Shore trains go no further south than this (the front, southbound): Roosevelt Road
    TrainMeshes meshes;
    Mesh farGround, farLake, nearLake, nearPlain;        // the land out to the horizon beyond the ground that is modelled, and Lake Michigan
    Mesh skyFar[SKYLINE_MAX], skyNear[SKYLINE_MAX], skySee[SKYLINE_MAX], skyIn[SKYLINE_MAX]; V3 skyPos[SKYLINE_MAX]; int nsky;
    bool settle;                    // (the tools) a frame makes every landmark's near form it wants at once, not one a frame, so that a single frame is the settled picture
    Mesh skyClose[SKYLINE_MAX]; double skyR[SKYLINE_MAX];      // a building of the kit (src/kit.h) in its finest form, held only while the eye is right beside it (sim.cpp, kit_update); how far its plan reaches from its middle
    bool skyHave[SKYLINE_MAX]; double skySink[SKYLINE_MAX]; V3 skyToTrack[SKYLINE_MAX];      // skyHave: its near form (and its rooms, if it is seen into) is made; the render quality may make each only as the eye comes near (quality.h, landmarksHeld), from skySink and skyToTrack
    struct SkyMoving { int of, n; Mesh m[SKY_MESHES]; } skyMoving[SKY_MOVERS];      // the meshes of a landmark's moving parts (skyline.h): whose they are, and how many (0: the place is free)
        // (skySee: a depot within a few hundred metres, its windows cut through; skyIn: its rooms)
        // the landmark buildings, each as seen from far off and as it stands close to
    V3 skyAnchor;
    Nsl nsl;                        // other North Shore trains north of Howard Street (scheduled runs only)
    Branches branches;              // North Shore trains on the Shore Line and the Mundelein branch
    Cnw cnw;                        // the Chicago & North Western's freight trains on its own tracks (src/cnw.h)
    struct CnwGate { signed char n; short course[3]; float arc[3]; } cnwGate[MAX_CROSSINGS];      // where the C&NW's track runs through a crossing of ours beside our tracks (n -1: not yet looked for)
    Cta cta; bool ctaOn;            // the CTA's trains on the middle tracks (scheduled runs only)
    Vec<MeshPart> stationParts, stationLightParts; int stationOwn;      // stations and stationLights (below) cut into parts by place, so that only those the eye can see are drawn (world.h; quality.h, stationNear); the first stationOwn corners are of the line in use's own
    Mesh sky, sigMast, sigArm, sigLamp, sigPlain, wigMast, wigBanner, stations, stationLights, headBeam, blockSignal, blockLamp[3], homeSignal, homeLamp, srBoard[16];
    EvBuilt ev[EV_MAX]; int nev;    // the Evanston line's station buildings (src/ev_stations.cpp)
    Mesh ghost[5], ghostHalo[5], ghostPool[5];      // srBoard: a speed restriction's board, by its figure / 5
    int placards;                   // names in the picture (Settings): 1 the stations', 2 the landmarks', 4 the parks' and cemeteries', 8 the waters', 16 the switch towers'; none at the start
    // the run: stations by index among those open (0 Howard Street), the day and the clock
    int from, to, year, dayOfYear;
    double clock, dstHours;         // seconds since local midnight by the clock; 1 while daylight time is in force
    // the light at this hour
    V3 moon; double moonLit;        // where the moon is, and how much of its face is lit (0 new .. 1 full)
    V3 sun, lightDir;               // where the sun is; where the light falls from (sun or moon)
    double skyD;                    // the moment the sky was drawn for (sky_days)
    float light[14];                // sunCol skyAmb gndAmb fogCol fogDensity lit, as gfx_begin takes them
    float hours;                    // how far the lamps of a place with hours of its own have come on (gfx.h, ENV_HOURS): with the dusk as `lit`, but whole until it closes, and out while it is closed
    double night;                   // 0 by day .. 1 in full darkness
    Traffic* traffic;
    Crossing crossings[MAX_CROSSINGS];
    int crossNew;                        // steps of a run still to come in which the gates go straight to where the trains have them
    double time;
    int stoppedAt, stopsMade;       // station the train is standing at (index + 1), and good stops so far
    bool wasMoving;
    int camera;
    bool keyPower, keyBrake;
    Control ctl; double ctlLever = 0;      // the controller and the brake valve (control.h); the lever as the simulator last set it from them (advanced controls)
    double leverDead;               // where the handle rests inside the dead band at off, -LEVER_DEAD .. +LEVER_DEAD
    bool keyHorn, bell;             // the horn or whistle held open; the bell ringing
    bool keyBell; double bellFor;   // the bell's key or button held (it rings while it is, and a touch of it rings for the least time, bellFor seconds more)
    double air, airCyl; bool pumpOn;      // the driven train's main reservoir, lb to the square inch; the brake cylinder as it stood a step ago (what an application draws); its compressor running (the governor's: AIR_ in sim.cpp)
    bool gaugeLight, fan, buzzer;   // the Electroliner's cab: the gauges' lamps (lit when a run begins), the fan's switch, the SIGNAL button held in (sim_tap, sim_press)
    double buzzFor, fanSpin, fanTurn;      // the buzzer's least sounding still to run, s; the fan's speed, 0 to 1, and how far round its blades are, radians
    bool cabLight;                  // the light in the cab the train is driven from: out when a run begins and in the other cab after a change of ends (KEY_CAB_LIGHT, sim_tap)
    float snd[SND_FLOATS]; double frameDt;
    double lookYaw, lookPitch;      // free look: the view turned this far right and up from where the camera points
    bool camMoon;                   // tools: look straight at the moon
    bool camCustom;                 // tools: eye and target given along the train, to the right of it, and above the rail
    double fovTool;                 // tools: the field of view top to bottom, degrees (0: the usual)
    V3 cabOff;                      // tools: the cab view's eye moved this far to the right, up and back in the car (renders of the cab from other places)
    int alone; float aloneKey[3];   // tools: only the player's Electroliner is drawn, on this flat colour and with no haze (a cut-out picture: tools/make_favicon.py); 2: without its lamps' glow too
    double camS, camR, camH, lookS, lookH, lookR;     // lookR: the target this far to the right of the track
    bool camWorld; V3 camEye, camLook;                // tools: eye and target where they are in the world
    // the free camera (the page's "Free camera"): no train of the player's; the eye where the keys take it, looking along
    // freeFwd (level) tilted by freePitch, turned further by the free look; freeS the point of the line nearest it (the world
    // is loaded about that), freeS0 the station it started at; camKey the keys held (KEY_CAM_FWD ..), freeVel its velocity
    bool freeCam; V3 freeEye, freeFwd, freeVel; double freePitch, freeS, freeS0; bool camKey[7];
    // the flying camera (src/sim.cpp, "the flying camera"): flying, the camera keys move it and the train's do nothing. It has its place by the track the train runs on: flyAt, that far ahead of the
    // train's front (behind it if negative), and flyOff from there (along, up, to the right), raised by flyLift where the ground is in its way; it looks along flyDir (in the same axes). flyP, flyEye and
    // flyLook: the track there, the eye and its look in the world, as they last were. flyHas: it has been flown in this run. flyRound: it goes round the driver's place in the cab, this far from it, and looks at it (0: it does not; else flyDir is the way it looks,
    // by the track at the train's front, and flyAt and flyOff do not count)
    bool flying, flyHas; double flyAt, flyLift, flyRound; V3 flyOff, flyDir, flyP, flyEye, flyLook;
    float hud[HUD_COUNT];
    bool fieldShunts;               // the Electroliner's field shunts connected
    double limitClock;              // until the speed limits are worked out again
};
extern "C" {
void sim_init();
void sim_line(int id);           // the line the next sim_init sets the run on (line.h: LINE_MAIN, LINE_EVANSTON)
int sim_line_in_use();
// start a run: stations by index, day of the year (1 = 1 January), clock time in seconds, daylight time 0 or 1
void sim_configure(int from, int to, int year, int dayOfYear, double clockSeconds, double dstHours);
// For a page that shows how far a long job is: after sim_by_pieces(true), sim_init (without the run it otherwise sets up), sim_configure and sim_free_camera only begin their work, and each sim_piece does
// the next piece of it and says how much is done, from 0 to 1. Nothing else may be asked of the simulator before it says 1.
void sim_by_pieces(bool on);
double sim_piece();
void sim_key(int key, int down);
void sim_picture(int w, int h);  // the picture as it stands, drawn once more for a screenshot (the page's camera button): without the gauge HUD and the stop areas, which are for the driver; the name boards stay
int sim_flying();                // is the flying camera being flown (KEY_FLY): the camera keys are its own, and the train is not driven. 1, or 2 while it goes round the driver's place (KEY_ORBIT)
int sim_cab_light();             // is the cab light on (KEY_CAB_LIGHT turns it on and off; so does sim_tap on its switch)
// A click or a tap on the picture, at (x, y) in the pixels of the last frame drawn, from its top left corner; `reach`: how far
// off its mark, in those pixels, a tap still counts (a finger's more than a mouse's). Returns what it worked: 0 nothing, 1 the
// cab light's switch in the Electroliner's cab (only from the motorman's seat, and only when the switch is in the picture).
// sim_over: what a click there would work, without working it (for the mouse's pointer).
int sim_tap(double x, double y, double reach);
// A button of the mouse or a finger put down there: 3 if on the SIGNAL button, which sounds its buzzer until sim_release (and
// for a quarter of a second at the least); 5 the controller's arm, 6 the brake valve's handle (with the advanced controls),
// which sim_drag then swings to where the pointer pulls it, until sim_release. Both take the number sim_press gave.
int sim_press(double x, double y, double reach);
void sim_drag(int what, double x, double y);
void sim_release(int what);
int sim_cab_state();            // the cab's switches as they stand: 1 the cab light on, 2 the gauges' lamps, 4 the fan's switch, 8 the buzzer sounding
int sim_over(double x, double y, double reach);
bool sim_handle_at(int what, double share, double& x, double& y);      // (the tools and tests) where in the last picture the grip of the controller's arm (5) or the brake valve's handle (6) stands at that share of its travel
void sim_other_trains(bool on);
// Freight cars standing where they are put (src/freight.h: kind and livery), drawn in the form their distance from the eye
// calls for, or in form `lod` if it is not -1 (the tools' pictures of the cars).
void sim_freight_seed(unsigned seed);      // the cars standing on the sidings are drawn afresh for this seed (a new run's: the page gives one)
void sim_freight_clear();
void sim_freight_stand(int kind, int livery, const Placement& p, int lod = -1);
long sim_freight_triangles(int kind, int livery, int lod);      // (tools) the triangles of that form
void sim_placards(int mask);                // name boards over the stations (1), the landmarks (2), the parks and cemeteries (4), the waters (8) and the switch towers (16); 0 none
void sim_beam(int mask);                    // the dynamic lights (Settings, both off unless switched on): after dark trains' headlights light what their beams fall on, worked out for each pixel (gfx.h, ENV_BEAM). 1: the driven train's own, in place of the patch of light laid on the track; 2: the other trains', the nearest few
void sim_traffic(int level);              // how much 'L' traffic (Settings): 0 Low, 1 Medium, 2 Realistic; the CTA's trains are sent out at the new intervals from then on, and a run begun afterwards starts at them
bool sim_traffic_refill();                 // the CTA's trains set out afresh at the level now set, as at the start of a run (they jump): Settings, on closing, after a change with a map loaded
void sim_smoke(bool on);                    // smoke from the landmarks' stacks (Settings, Graphics; on unless switched off): smoke.h
int sim_smoke_drawn();                      // (tools and tests) how many puffs of it the last frame drew
void sim_gauge_hud(bool on, double share = 0, double left = 0, bool shut = false);      // (shut: on, but closed: not drawn, and hud[HUD_GAUGES] is -1 where it would be; share: how much of the picture's height its plate takes, if given; left: 0, it stands in the middle, or how far its left edge is from the picture's, in heights of the picture: a phone's, which is out of the way while the camera is flown)
//                // the gauge HUD (Settings, off unless switched on): the Electroliner's gauge board, as it stands in the cab, drawn head-on at the top of the picture
void sim_stop_areas(int on);                // the stop areas (Settings): on or off, and none marked; then
void sim_stop_area(int i);                  // mark the stop at this place in the run's list of stops (as HUD_STOPPED_AT counts them, from 0)
// The render quality (quality.h): 0 Low, 1 Medium, 2 High, 3 Ultra (the default). Before sim_init it only sets the level the
// simulator starts at; after it, everything built to the old level is let go and built again to the new one at once.
void sim_quality(int level);
const int SIM_DRAW_PARTS = 14; extern long SIM_DRAW_TRIS[SIM_DRAW_PARTS], SIM_DRAW_CALLS[SIM_DRAW_PARTS]; extern const char* const SIM_DRAW_NAMES[SIM_DRAW_PARTS];      // the tools' measure of what the last frame drew (src/sim.cpp, draw_run)
int sim_mesh_count();                       // the meshes held that come and go as the train moves (the world's, and the landmarks' near forms where they are not all held), for leak checks
void sim_hide_sources(int mask);            // leave out buildings carrying any of these source tags (scene.h, SRC_*); 0 shows all
void sim_player_train(int no);
void sim_field_shunts(bool on);  // the Electroliner as on the test of 21 December 1950: field shunts connected (105 mph on the level)
void sim_advanced(bool on);     // the advanced controls: the controller by its points and the brake valve by its positions (Settings)
void sim_consist_cta(int cars);  // what the player drives: a CTA train of that many 4000-series cars (0: not)
Placement sim_player_freight_car(int car, int* kind, int* livery);      // (tools) a vehicle of the freight the player drives, where it is drawn
int sim_marks(double* mark, int max);  // (tools) the places a run of the train now chosen may begin and end, in order along the line: where its front stands at each
void sim_consist_freight(int run);      // what the player drives: the freight train of that freight run (src/freight_run.h; -1: not a freight)
Placement cta_player_car(const RouteData& rd, int car, int* type);       // the player's CTA car `car`, counted from the front
void sim_consist(int cars);      // what the player drives: 0 the Electroliner, 2-6 a train of that many steel coaches (set before sim_configure)
int sim_block_aspect(int i);                 // what block signal i shows the player's train: 0 green, 1 yellow, 2 red              // computer-run trains, from the next sim_configure
void sim_reset_camera();                     // back to the first camera, looking where it points
// a free camera instead of a train: over the track at s metres along the line, on that day and at that time; the timetable
// trains all run (the page sets them going first). Off again with sim_free_camera_off (el_configure does that)
void sim_free_camera(double s, int year, int dayOfYear, double clockSeconds, double dstHours);
void sim_free_camera_off();
void sim_look(double yaw, double pitch);     // free look, radians; (0, 0) looks where the camera points
void sim_frame(double dt, int w, int h);
const float* sim_hud();
const float* sim_sound();          // what is heard this frame (SND_*)
double sim_limit_at(double s, int dir);       // m/s: the limit at a place, for a train running that way
double sim_speed_limit();        // m/s: the limit on the player's train where it is (from the last step)
}
Sim& sim_get();
Wind sim_wind(V3 at);                   // the wind there, at the run's day and hour (smoke.h)
double sim_eye_height(V3 eye);          // how high the eye is over the country about it
bool sim_landmark_far(int b, V3 eye, double eyeH, bool lamps, double* down);      // does landmark b show in the far layer (4.5 km off and more), and how far the earth's curve lets it down
int sim_platform_way(const World& w, const StationPlat& p);      // (for the tools) what leads to a low platform: 0 nothing, 1 a path from a level crossing, 2 steps and a path to the street under a bridge, 3 steps to a path of the scene's
void sound_update(Sim& s, V3 ear, V3 right, V3 up, double dt);      // right, up: the camera's
V3 sun_direction(int year, int dayOfYear, double clockSeconds, double dstHours);    // x east, y up, z south
// planet k: 0 Mercury, 1 Venus, 2 Mars, 3 Jupiter, 4 Saturn
V3 planet_direction(int k, int year, int dayOfYear, double clockSeconds, double dstHours, double* magnitude);
double sky_days(int year, int dayOfYear, double clockSeconds, double dstHours);      // days from noon of 1 January 2000, Universal Time
V3 moon_direction(int year, int dayOfYear, double clockSeconds, double dstHours, double* litFraction);
const int SIM_STEP_PARTS = 6; extern double SIM_STEP_MS[SIM_STEP_PARTS];      // (the tools: src/sim.cpp)
void sim_step(double dt);          // advance without drawing
void sim_draw(int w, int h);
