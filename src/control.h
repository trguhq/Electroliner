// The driven train's controller and brake valve (the owner, 29 December 2026: "advanced controls").
//
// One model for every train, worked two ways: by hand, point by point and position by position (Settings, "Advanced
// controls"), or by the one lever as before, which then moves the same controller up through its points as the current
// falls and works the same brake valve.
//
// What is known (docs/DATA.md, "The controller and the brake valve"): the steel coaches have Westinghouse HLF-28A3 control
// (hand acceleration, line power, field tap) and AMU brakes; the Electroliner HB-XMA1 control (hand acceleration, battery
// power) and HSC brakes; the 4000-series cars a twelve-step electro-pneumatic group and automatic air brakes. The owner
// gives 18 points on the Electroliner's controller and 11 on the coaches'. Which points are series, parallel and field tap,
// the resistance on each, the brake valves' own positions and every rate are ASSUMED; so is all of the locomotives' equipment.
#pragma once

enum { CTL_ELECTROLINER, CTL_COACH, CTL_CTA, CTL_459, CTL_458, CTL_455, CTL_453, CTL_KINDS };
enum { BRAKE_SELF, BRAKE_LAP };                                  // a self-lapping valve (the handle's place is the brake); release, lap, service
enum { BV_RELEASE, BV_LAP, BV_SERVICE, BV_EMERGENCY };           // a lap valve's positions
enum { CTL_OFF, CTL_SERIES, CTL_SERIES_PARALLEL, CTL_PARALLEL, CTL_FIELD_TAP };      // what the motors' circuit is on a point
const int CTL_MAX_POINTS = 32, BRAKE_STEPS = 8;                  // a self-lapping valve's handle is moved by eighths of its service travel
// The Electroliner's valve (schedule HSC; CERA Bulletin 107): "five positions: release and running, self-lapping service,
// automatic lap, automatic service, and emergency". "In stopping, brakes were applied by moving the handle gradually to the
// right until the desired degree of brake cylinder pressure was obtained, holding this position until decreased pressure
// was desired, and then gradually releasing by moving the handle back to the left. These manipulations were made in the
// portion of the brake valve quadrant between release and full self-lapping service positions and directly affected
// straight air brake pipe pressure in proportion to the displacement of the handle."
// The handle's travel is one line (Control::place), left to right: HSC_RELEASE release and running; from there to 0 the
// first of the travel, which gives no brake (it only shuts the cylinders' way out: docs/DATA.md, what was found of
// Westinghouse's self-lapping valves); 0 to BRAKE_STEPS the self-lapping zone, without stages, the straight air going as
// the handle's place; then the automatic brake's positions, for when the straight air fails, HSC_LAP and HSC_SERVICE; and
// HSC_EMERGENCY, the end of its travel. The handle moves for as long as its key is held, at an even rate, from one end to
// the other, and stays where it is let go: nothing stops it short of emergency (the owner, 30 December 2026: "if it's
// just a range, make it a range. this is advanced mode"; nothing found says the valve had a stop before it). A touch of
// the key moves it to the next whole place (an eighth of the zone, or the next position).
const int HSC_RELEASE = -1, HSC_LAP = BRAKE_STEPS + 1, HSC_SERVICE = BRAKE_STEPS + 2, HSC_EMERGENCY = BRAKE_STEPS + 3;

struct CtlGroup { double volts; int points, name; };             // the share of the line's voltage on each motor circuit; its points (the last without resistance)
struct CtlSpec {
    const char* control;
    int ngroups; CtlGroup group[3];
    bool tap;                                                    // one more point after the last: the fields tapped
    int handle;                                                  // the positions of the controller's handle (the points, but where the equipment notches itself)
    int brake; double applyT, releaseT;                          // the valve; seconds to a full service application, and to let it off
};
struct Control {
    int kind = -1; bool advanced = false;
    int point = 0, handle = 0;                                   // the point the motors' circuit is on; where the handle stands (0 off)
    int notching = 0; double notchHeld = 0;                      // the controller's key held, -1 or +1: the handle goes on a place at a time, at an even rate; since its last place
    double amps = 0;                                             // the motors' current, 1: the current the points are taken at
    double usual = 1.2;                                          // the most it comes to while the lever takes the points (control_use)
    bool tripped = false;                                        // the line breaker is open: the controller to off closes it
    double sinceStep = 0;
    int valve = BV_SERVICE, step = BRAKE_STEPS;                  // a lap valve's position; the HSC valve's position by its handle's place (0 up to full service, the whole number nearest; HSC_LAP, HSC_SERVICE, HSC_EMERGENCY)
    double place = BRAKE_STEPS;                                  // (HSC) where the handle stands on its travel, HSC_RELEASE .. HSC_EMERGENCY (above)
    int moving = 0; double movedFrom = 0;                        // (HSC) the handle being moved, -1 or +1, while the key is held; where it stood when the key went down
    double cyl = 1;                                              // brake cylinder: 1 a full service application
    double straight = 1;                                         // (HSC) the straight-air pipe's share of it: follows the handle in its zone
    double pipe = 1;                                             // (HSC) the brake pipe: 1 charged, PIPE_SERVICE after a full service reduction, 0 empty; -1 not modelled
    double effort = 0, decel = 0;                                // N at the rail; m/s2 of brake
    double up = 0.9;                                             // (the current the lever takes the next point at: fitted to the train, control_use)
    double fit[6] = {};                                          // (what it was fitted to)
};

const CtlSpec& control_spec(int kind);
int control_points(int kind);                                    // of the motors' circuit
int control_circuit(int kind, int point);                        // CTL_OFF ..: what it is on that point
bool control_running(int kind, int point);                       // a point without resistance: it may be run on
int control_running_places(int kind);                            // the handle's places that send the equipment to such a point, place n as bit n (the page's longer marks)
void control_use(Control& c, int kind);                          // the train now set with train_use: fits the model to it (cheap when nothing changed)
void control_reset(Control& c);                                  // at a stand with the brake on
// one step. lever (-1 .. +1) works it unless c.advanced; emergency: the emergency brake is on (train.emergency)
void control_step(Control& c, double v, double lever, bool& emergency, double dt);
// by hand: the controller a point up or down; the brake valve a position toward release (-1) or application (+1)
void control_notch(Control& c, int d);
void control_notch_let_go(Control& c);                           // the controller's key let go: the handle stays on its place
void control_valve(Control& c, int d, bool& emergency);
void control_valve_let_go(Control& c);                           // the brake key let go: the HSC valve's handle stays where it is (a touch: one whole place on)
// by the hand itself, the handles of the Electroliner's cab pulled about in the picture (sim_drag): straight to where the
// hand has them, however fast it goes there (the owner, 30 December 2026: "let the user move it as fast as they can but
// obviously the throttle will trip"). share: of the handle's travel, 0 the controller's off or the valve's release, 1 the other end
void control_notch_to(Control& c, double share);
void control_valve_to(Control& c, double share);
double control_notch_share(const Control& c);                    // where each stands on its travel
double control_valve_share(const Control& c);
double control_line_amps(const Control& c);                      // for the ammeter
double control_load(const Control& c);                           // how far the motors' current is past the most that points well taken give, toward what opens the line breaker: 0 .. 1
const double PIPE_SERVICE = 48.0 / 70;                           // the brake pipe after a full service reduction (ASSUMED 70 lb drawn down to 48)
