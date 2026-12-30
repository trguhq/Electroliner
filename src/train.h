// The train: longitudinal dynamics and where its bodies sit on the track.
#pragma once
#include "gfx.h"
#include "route.h"

// PLACEHOLDER Electroliner. Values marked SOURCE come from published figures or the
// CERA drawing; values marked ASSUMED are stand-ins until better data arrives.
const double TRAIN_LENGTH = 47.35;          // SOURCE 155 ft 4 in
const double TRAIN_WIDTH = 2.79;            // SOURCE 9 ft 2 in
const double TRAIN_HEIGHT = 3.84;           // SOURCE 12 ft 7 in
const double TRAIN_MASS = 97070 + 9000;     // SOURCE 214,000 lb empty; ASSUMED 9 t of passengers (136 seats)
const int TRAIN_TRUCKS = 5;                 // SOURCE four articulated bodies on five trucks
// Truck centres behind the front, m, from the coloured side elevation (2.5 cm per
// pixel). The three inner trucks sit under the articulation joints.
const double TRUCK_POS[TRAIN_TRUCKS] = {3.60, 13.50, 23.675, 33.85, 43.75};
// Performance: docs/REFERENCES.md, "Speeds". SOURCE figures are from J. Horachek, "The Electroliner
// Legend" (Trains, November 1982: the railroad's own tests of 1945 and a timed run of 1960), CERA
// Bulletin 107, and for the 'L' cars Electric Railway Journal (1926) and CERA's "Chicago's Rapid Transit".
const double BALANCE_SPEED = 85 * 0.44704;  // SOURCE Horachek: 78 mph at 550 V with a full load, "a respectable 85" once the feeders held 600-650 V. No field shunts (fitted and taken off again in December 1950)
const double SHUNT_BALANCE = 105 * 0.44704; // SOURCE CERA B-107: "about 105 mph was expected with field shunts" (Horachek: 95); on the test of 21 December 1950 the train ran 105 over the Kenosha interlocking
const double TOP_SPEED = 112 * 0.44704;     // SOURCE Horachek: "free-wheeled at better than 111 mph" downhill on the test of 21 December 1950; nothing faster is let happen
const double BASE_SPEED = 38 * 0.44704;     // ASSUMED: full effort held to here, so that 60 mph comes in about 65 s (the 1960 log: 43 mph in 30 s, 60 in a minute, by a speedometer reading high)
const double ACCEL_MAX = 0.60;              // SOURCE Horachek: 1.2 mph/s measured in 1945; the 1960 log implies about 1.4. Taken as 1.3
const double BRAKE_SERVICE = 1.34;          // SOURCE Horachek: "up to 3 mph/s practical" (Westinghouse HSC electro-pneumatic); motormen used about 1.7
const double BRAKE_EMERGENCY = 1.56;        // ASSUMED 3.5 mph/s: no figure found
// A standard steel coach (700-series): four Westinghouse 557 motors of 140 hp, 102,300-104,400 lb.
const double COACH_MASS = 51000;            // SOURCE Illinois Railway Museum rosters (about 47 t empty); ASSUMED 4 t of passengers
const double COACH_BALANCE[6] = {68.5 * 0.44704, 74 * 0.44704, 77.5 * 0.44704, 80 * 0.44704, 81 * 0.44704, 82 * 0.44704};   // by cars in the train. SOURCE CERA B-107's table at 600-650 V: one car 67-70 mph, four cars 77.5-82 (Horachek: 85); the lengths between are filled in
const double COACH_BASE = 30 * 0.44704;     // ASSUMED: about a third over the motors' rated power at the starting effort
const double COACH_ACCEL = 0.80;            // SOURCE Horachek: 1.8 mph/s, the steel cars in limited service (1945 tests)
const double COACH_BRAKE = 0.89;            // SOURCE Horachek: a 20 lb service reduction gave 2 mph/s (Westinghouse AMU automatic air)
const double COACH_EMERGENCY = 1.34;        // ASSUMED 3 mph/s
const double COACH_TOP = 92 * 0.44704;      // ASSUMED
// A CTA 4000-series car: two motors of 170 hp, 76,400 lb.
const double CTA_MASS = 38000;              // SOURCE Electric Railway Journal 1926 (34.7 t); ASSUMED 3.3 t of passengers
const double CTA_BALANCE = 45 * 0.44704;    // SOURCE CTA heritage fleet page: "tended to max out around 45 mph"
const double CTA_BASE = 17 * 0.44704;       // ASSUMED
const double CTA_ACCEL = 0.715;             // SOURCE CERA, Chicago's Rapid Transit: about 1.6 mph/s without trailers
const double CTA_BRAKE = 0.715;             // SOURCE the same: about 1.6 mph/s in service, "a higher rate in emergency"
const double CTA_EMERGENCY = 1.12;          // ASSUMED 2.5 mph/s
const double CTA_TOP = 50 * 0.44704;        // ASSUMED: downhill
// A freight train behind the line's electric locomotives (after 0.2.81). ASSUMED throughout, no figures found: every axle
// of a locomotive driven, a quarter of its weight got on the rail from a stand; that effort held to 12 mph and falling
// away as a passenger car's does, to meet a light train's resistance at 50 mph; 40 mph the most it is let run; the
// automatic air brake on a long train of freight cars half a coach's rate in service.
const double FREIGHT_ADHESION = 0.25, FREIGHT_BASE = 12 * 0.44704, FREIGHT_BALANCE = 50 * 0.44704, FREIGHT_TOP = 40 * 0.44704;
const double FREIGHT_BRAKE = 0.45, FREIGHT_EMERGENCY = 0.75;
const double ROT_INERTIA = 1.08;            // ASSUMED rotating mass allowance

struct Train {
    double s, v;            // nose position along the route (m), speed (m/s) the way it faces
    int dir = 1;            // +1 running up the route (north), -1 down it
    double lever;           // -1 full service brake .. +1 full power
    bool emergency;
    double accel, grade;    // last step, for display
    bool ctl = false; double ctlEffort = 0, ctlDecel = 0;      // the pull (N) and the brake (m/s2) as the controller and the brake valve give them (control.h), in place of the lever's
};
// What the train being driven can do. The Electroliner's is the default; a train of steel coaches
// or of CTA cars is set with train_use() (figures and their sources: docs/REFERENCES.md, "Speeds").
enum { TRAIN_ELECTROLINER, TRAIN_COACHES, TRAIN_CTA, TRAIN_FREIGHT };
struct TrainSpec {
    double mass;            // kg, loaded
    int axles;
    double front, trail;    // air resistance: the front's shape factor, and how many bodies trail it
    double balance;         // m/s: where full power meets resistance on level tangent track
    double base;            // m/s: full starting effort is held up to here (the last resistance notch), then falls away
    double accel;           // m/s2 starting
    double brake, emergency;// m/s2
    double top;             // m/s: the most it is let run (motors, gearing); downhill it goes no faster
    double shunted;         // m/s, or 0: the balancing speed with the motors' fields shunted (weak field at speed)
};
const TrainSpec& train_spec();
void train_use(int kind, int cars, bool fieldShunts = false);      // fieldShunts: the Electroliner as on the test of 21 December 1950
void train_use_freight(double locos, double mass, int vehicles);   // a freight train: its locomotives' mass and the whole train's, kg, and how many vehicles it has
double train_resistance(double v);                  // N, level tangent track
double train_base_speed();                          // m/s: full starting effort is held up to here
double train_tractive(double v, double lever);      // N
double train_start_effort();                        // N: the full starting pull
double train_inertia_mass();                        // kg, with what turns
double train_curve_power();
void train_step(Train& t, const RouteData& rd, double dt);

// the track under the train, `behind` metres back from its front, facing the way it runs
Frame train_frame(const Train& t, const RouteData& rd, double behind);

struct TrainMeshes { Mesh body[TRAIN_TRUCKS - 1], bodyDown[TRAIN_TRUCKS - 1], interior[TRAIN_TRUCKS - 1], interiorIn, truck, gangway, cab, dials, gaugeBoard, hudDials, hudNeedle[4], needle[4], cabKnob[2], cabLamp[2], cabLit, gageKnob[2], signalBtn[2], fanTog[2], ctlArm, brakeArm, fanBlades, fanBlur, headGlow, tailGlow, pole; int headHalo; };      // cabKnob, cabLamp: the cab light's switch knob and the cab's lamp, each with the light off and on (train_cab_switch); cabLit: the cab as its own lamp lights it, drawn in place of `cab` after dark while the light is on      // headHalo: how many of headGlow's see-through indices, from the first, are the lamp's own glow; the rest are the cone of its beam (not drawn for a train whose headlight is a real light: sim.cpp, beams_collect)   // the glows: round the headlight (first body), round the two red markers (last body)     // bodyDown: trolley poles hooked down
const double TRAIN_POLE_LEN = 4.25;    // ASSUMED: from its base to the shoe, about 14 ft
const double TRAIN_POLE_TIP = 6.3;     // height of a raised pole's shoe: the contact wire
// the motorman's eye: metres right of the centre line, above the rail, behind the front
const double CAB_EYE_X = 0.70, CAB_EYE_Y = 2.36, CAB_EYE_D = 1.50;      // the motorman's eye: on his seat beside the door's window (the plan puts the seat 1.4-1.65 m back, 0.5-0.9 m right of centre)
// a passenger's eye in the front seat beside the motorman's cab (left side), and a standing view down the tavern-lounge toward the bar:
// metres right of the centre line, above the rail, behind the front
const double COACH_EYE_X = -0.78, COACH_EYE_Y = 2.44, COACH_EYE_D = 2.08;
const double LOUNGE_EYE_X = 0.20, LOUNGE_EYE_Y = 2.80, LOUNGE_EYE_D = 25.6;
void train_build(TrainMeshes& m);
struct Placement { V3 o, x, y, z; };                // origin and axes; -z is forward
Placement train_body_placement(const Train& t, const RouteData& rd, int i);
Placement train_truck_placement(const Train& t, const RouteData& rd, int i);
Mesh train_pole_mesh(double L, Col c);
bool train_pole(int i, V3& base, V3& rest, double& behind);
V3 train_headlamp();                    // the headlight's lamp, in the leading body section's own coordinates (its light goes out along -z)

// interiorIn: the leading section's interior as it is drawn from inside the train, when the cab's own model stands in it.
// The cab's gauges (0 ammeter, 1 speedometer, 2 main reservoir, 3 brake cylinder and brake pipe): the pivot of its hands, the
// board's right and up, and the scale its hands are drawn at (1: they are built to their size), in the front section's own
// coordinates.
bool train_cab_gauge(int k, V3& c, V3& right, V3& up, double& r);
// The gauge board in the cab, for the gauge HUD (sim.cpp): its middle and its own right, up and out, in the car's frame (how
// the board stands to the light).
void train_cab_board(V3& c, V3& right, V3& up, V3& out);
// The gauge HUD's own board: not the cab's, whose plate is drawn in at one corner and whose gauges are of two sizes and not on
// a square, but the same four instruments made at one size on an even square, in a square plate with rounded corners.
// TrainMeshes::gaugeBoard is its plate, screws and bezels, hudDials the dials and their glasses, hudNeedle the hands (as
// needle), all in the board's own frame: x right, y up, z out of its face, the middle of the plate at the origin.
// train_hud_gauge gives a gauge's pivot there; TRAIN_HUD_HALF is half the plate's side.
const double TRAIN_HUD_HALF = 0.200;
V3 train_hud_gauge(int k);
// The hands as they stand for what the train is doing (amperes, miles an hour, the brake applied 0..1): each is on gauge
// `gauge`, is drawn with needle[mesh] (the ammeter's pointer, the speedometer's, an air gauge's black hand, its red one),
// turned `a` radians clockwise from straight up, `lift` metres clear of the dial. Returns how many (at most 8).
struct CabHand { int gauge, mesh; double a, lift; };
int train_cab_hands(double amps, double mph, double brake, double reservoir, CabHand* out, double pipe = -1);      // (reservoir: the main reservoir, lb; pipe: the brake pipe, 1 charged, or -1: drawn down with the brake)
// The cab's working controls, clicked or tapped in the picture (sim_over, sim_tap): the rotary snap switches lettered CAB LT.
// and GAGE LT. on the black board, the push button lettered SIGNAL between them, and the toggle in the box lettered FAN on
// the post. Of each: the middle of its handle and how far round it a click counts, and the middle of its lettering and how
// far round that, in the front section's own coordinates. gageKnob, signalBtn, fanTog (TrainMeshes): the handle as it stands
// off (0) and on (1); cabKnob is the cab light's.
enum { CAB_CTL_LIGHT = 1, CAB_CTL_GAUGE = 2, CAB_CTL_SIGNAL = 3, CAB_CTL_FAN = 4, CAB_CTLS = 4 };
enum { CAB_CTL_POWER = 5, CAB_CTL_VALVE = 6 };      // the controller's arm and the brake valve's handle (train_cab_handle), taken hold of and pulled (sim_press, sim_drag)
bool train_cab_control(int which, V3& c, double& r, V3& plate, double& plateR);
// The fan's blades (fanBlades, and fanBlur: what is seen of them at speed) are made about its shaft: where the shaft's
// middle is, and the fan's own right, up and forward (the way it blows), in the front section's coordinates.
void train_cab_fan(V3& c, V3& r, V3& u, V3& n);
// The cab's two handles that turn (TrainMeshes ctlArm, brakeArm): the controller's arm and the brake valve's handle, each
// made about its own pivot (x along r, y along u, z along n, in the front section's coordinates). which: 0, 1
// (g: the middle of its knob or grip, in those same axes, where a hand takes hold of it)
void train_cab_handle(int which, V3& c, V3& r, V3& u, V3& n, V3& g);
const double CAB_ARM_R = 0.018, CAB_GRIP_R = 0.032;      // m: how thick they are about, arm and grip; and so far round them still counts as on one
