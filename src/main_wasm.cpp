// wasm entry points: the functions in sim.h, exported by name.
#include "sim.h"
#define EXPORT(n) __attribute__((export_name(#n)))
extern "C" {
EXPORT(el_init) void el_init() { sim_init(); }
EXPORT(el_by_pieces) void el_by_pieces(int on) { sim_by_pieces(on != 0); }      // while it is on, el_init, el_configure and el_free_camera only begin their work;
EXPORT(el_piece) double el_piece() { return sim_piece(); }                        // each call does the next piece of it and says how much is done: 1, all
EXPORT(el_line) void el_line(int id) { sim_line(id); }          // before el_init: the line the simulator is set up on
EXPORT(el_line_in_use) int el_line_in_use() { return sim_line_in_use(); }
EXPORT(el_configure) void el_configure(int from, int to, int year, int day, double clock, double dst) { sim_free_camera_off(); sim_configure(from, to, year, day, clock, dst); sim_reset_camera(); }
EXPORT(el_free_camera) void el_free_camera(double s, int year, int day, double clock, double dst) { sim_free_camera(s, year, day, clock, dst); }      // the Free camera: no train, the view over the track s metres along the line
EXPORT(el_other_trains) void el_other_trains(int on) { sim_other_trains(on != 0); }
EXPORT(el_field_shunts) void el_field_shunts(int on) { sim_field_shunts(on != 0); }
EXPORT(el_hide_sources) void el_hide_sources(int mask) { sim_hide_sources(mask); }
EXPORT(el_quality) void el_quality(int level) { sim_quality(level); }      // the render quality (Settings): 0 Low, 1 Medium, 2 High, 3 Ultra; before el_init it sets the level to start at, after it everything is built again to the new level
EXPORT(el_placards) void el_placards(int mask) { sim_placards(mask); }
EXPORT(el_beam) void el_beam(int mask) { sim_beam(mask); }      // the dynamic lights (Settings): 1 the driven train's own headlight, 2 the other trains'; at any time, before el_init or after
EXPORT(el_smoke) void el_smoke(int on) { sim_smoke(on != 0); }      // smoke from the landmarks' stacks (Settings, Graphics): on unless switched off; at any time, before el_init or after
EXPORT(el_freight_seed) void el_freight_seed(int seed) { sim_freight_seed((unsigned)seed); }      // the cars standing on the sidings: the page gives a new seed as each run is begun
EXPORT(el_traffic) void el_traffic(int level) { sim_traffic(level); }      // the 'L' trains' traffic (Settings): 0 Low, 1 Medium, 2 Realistic; at any time, before el_init or after
EXPORT(el_traffic_refill) int el_traffic_refill() { return sim_traffic_refill() ? 1 : 0; }      // the 'L' trains set out afresh at the level now set (Settings, on closing, when the level was changed with a map loaded)
EXPORT(el_gauge_hud) void el_gauge_hud(int on, int left) { const int of = on < 0 ? -on : on; sim_gauge_hud(on != 0, of > 1 ? of / 1000.0 : 0, left / 1000.0, on < 0); }      // (under 0: on, but closed by its x; over 1: on, and its plate's share of the picture's height in thousandths; left: 0, in the middle, or at the left, so many thousandths of that height from the edge)
//      // the gauge HUD (Settings): the Electroliner's gauge board head-on at the top of the picture
EXPORT(el_stop_areas) void el_stop_areas(int on) { sim_stop_areas(on); }
EXPORT(el_stop_area) void el_stop_area(int i) { sim_stop_area(i); }
EXPORT(el_player_train) void el_player_train(int no) { sim_player_train(no); }
EXPORT(el_consist) void el_consist(int cars) { sim_consist(cars); }
EXPORT(el_consist_cta) void el_consist_cta(int cars) { sim_consist_cta(cars); }
EXPORT(el_consist_freight) void el_consist_freight(int run) { sim_consist_freight(run); }      // the freight train of that run (web/freight.json lists them in the same order); -1: not a freight
EXPORT(el_look) void el_look(double yaw, double pitch) { sim_look(yaw, pitch); }
EXPORT(el_key) void el_key(int key, int down) { sim_key(key, down); }
EXPORT(el_advanced) void el_advanced(int on) { sim_advanced(on != 0); }      // the advanced controls (Settings): the controller by its points, the brake valve by its positions
EXPORT(el_cab_light) int el_cab_light() { return sim_cab_light(); }      // the cab light is on (key 22 turns it on and off)
EXPORT(el_tap) int el_tap(double x, double y, double reach) { return sim_tap(x, y, reach); }      // a click or tap on the picture, in the last frame's pixels: which of the Electroliner cab's controls it worked (1 the cab light's switch, 2 the gauge light's, 4 the fan's; 3 the SIGNAL button, worked by el_press), 0 none
EXPORT(el_over) int el_over(double x, double y, double reach) { return sim_over(x, y, reach); }      // what a click there would work (the same numbers), without working it
EXPORT(el_press) int el_press(double x, double y, double reach) { return sim_press(x, y, reach); }      // a button or finger down there: 3 if on the cab's SIGNAL button, whose buzzer then sounds until el_release
//      // (or 5, 6 if on the controller's arm or the brake valve's handle, which el_drag then swings with the pointer until el_release)
EXPORT(el_drag) void el_drag(int what, double x, double y) { sim_drag(what, x, y); }
EXPORT(el_release) void el_release(int what) { sim_release(what); }
EXPORT(el_cab_state) int el_cab_state() { return sim_cab_state(); }      // the cab's switches as they stand: 1 cab light, 2 gauge lights, 4 fan, 8 buzzer sounding
EXPORT(el_flying) int el_flying() { return sim_flying(); }      // the flying camera is being flown: the keys are the camera's; 2: round the driver's place
EXPORT(el_frame) void el_frame(double dt, int w, int h) { sim_frame(dt, w, h); }
EXPORT(el_picture) void el_picture(int w, int h) { sim_picture(w, h); }      // the last frame once more, for a screenshot: nothing of the driver's in it
EXPORT(el_hud) const float* el_hud() { return sim_hud(); }
EXPORT(el_sound) const float* el_sound() { return sim_sound(); }
}
