// What stands beside a switch (switch_stand.h). Five forms, each from what was found of the North Shore Line about 1950
// (docs/DATA.md, "What stands at a switch", has the sources and what is ASSUMED):
//  - the high stand of a hand-thrown switch in a main track: a column stand with a domed base on two long head-block
//    timbers, its mast carrying a red arrow vane (pointed one end, fish-tailed the other) before a dark disc at about 2.1 m
//    and a four-lens lamp at about 2.7 m; a ground lever [photographs at North Chicago Junction, 1955 or earlier and 1961,
//    and at the Racine quarry siding, 1959; Railway Signaling, June 1938, p. 343; heights scaled from a man standing by];
//    where the block signals of 1938 are, a circuit controller's box on the timbers and the push-button indicator, a small
//    lamp unit on a pipe post on a concrete block [the same article, text and photograph];
//  - the low stand: the one drawn in the yard at Harrison Street since its shops were modelled (a ground throw with a
//    target, red across the track and green along it, and a lamp at about 1.1 m);
//  - the yard's ground throw: a low throw on two long timbers, no target and no lamp [Highwood, 15 April 1950];
//  - the power machine of a switch worked from a tower: a low box on the timber ends beside the points [Railway
//    Signaling, August 1926: Union Style-M machines at South Upton and Skokie Junction; on the 'L' an air cylinder stood
//    in the same place, chicago-l.org and Railway Signaling, February 1935];
//  - the crank of a switch worked from a mechanical tower, and the pipe that comes to it [ASSUMED from "mechanical"].
// A lamp's lenses are lit after dark (an opaque vertex's alpha is a lamp's threshold, gfx.h): green along the track, red
// to the sides, the switch standing for the main track [lens colours from the 1959 and 1961 photographs; ASSUMED: that the
// lamps were lit in 1950, and which colour was the normal one].
#include "switch_stand.h"

namespace {
const V3 UP = {0, 1, 0};
void face(MeshBuilder& mb, V3 a, V3 b, V3 c, V3 d, Col col, V3 want) {
    V3 n = cross(c - a, d - b);
    if (dot(n, want) < 0) { V3 t = a; a = d; d = t; t = b; b = c; c = t; n = n * -1.0; }
    n = normalize(n);
    u32 i = mb.vert(a, n, col); mb.vert(b, n, col); mb.vert(c, n, col); mb.vert(d, n, col);
    mb.tri(i, i + 1, i + 2); mb.tri(i, i + 2, i + 3);
}
Col K(double r, double g, double b, double a = 1) { return rgb(r, g, b, a); }
struct Fr { V3 o, t, s; };      // a place, the way along the track and the way out to the stand
// a box: its middle `along` and `out` from the place, half its length each way, from y0 to y1 over the top of the rails
void bx(MeshBuilder& mb, const Fr& f, double along, double out, double ha, double ho, double y0, double y1, Col col) {
    const V3 c = f.o + f.t * along + f.s * out, ax = f.t * ha, az = f.s * ho;
    const V3 a = c + ax * -1.0 + az * -1.0, b = c + ax + az * -1.0, c2 = c + ax + az, d = c + ax * -1.0 + az;
    const V3 lo = {0, y0, 0}, hi = {0, y1, 0};
    face(mb, a + lo, b + lo, b + hi, a + hi, col, az * -1.0); face(mb, d + lo, c2 + lo, c2 + hi, d + hi, col, az);
    face(mb, a + lo, d + lo, d + hi, a + hi, scale(col, 0.85), ax * -1.0); face(mb, b + lo, c2 + lo, c2 + hi, b + hi, scale(col, 0.85), ax);
    face(mb, a + hi, b + hi, c2 + hi, d + hi, scale(col, 1.1), UP);
}
// a flat plate standing upright, seen from both sides: an outline of n points (u along `ax`, v up) round the place c
void plate(MeshBuilder& mb, V3 c, V3 ax, V3 nrm, const double (*uv)[2], int n, Col col) {
    // (a fan of quads from the first point; the outlines used here are convex or nearly so)
    for (int side = 0; side < 2; side++) {
        const V3 off = nrm * (side ? 0.008 : -0.008), want = nrm * (side ? 1.0 : -1.0);
        auto P = [&](int k) { return c + ax * uv[k][0] + UP * uv[k][1] + off; };
        for (int k = 1; k + 2 < n; k += 2) face(mb, P(0), P(k), P(k + 1), P(k + 2), col, want);
        if (n % 2 == 1) { const int k = n - 2; face(mb, P(0), P(k), P(k + 1), P(k + 1), col, want); }
    }
}
const Col TIMBER = K(0.24, 0.19, 0.14), IRON = K(0.16, 0.16, 0.17), BLACK = K(0.11, 0.11, 0.12);
// the two long head-block timbers the stand is bolted to, from beyond the far rail out past the stand, and the rod from the stand to the points
void head_block(MeshBuilder& mb, const Fr& f, double reach, double past) {
    const double a = -1.25, b = reach + past;
    bx(mb, f, -0.30, (a + b) / 2, 0.18, (b - a) / 2, -0.32, -0.12, TIMBER);
    bx(mb, f, 0.30, (a + b) / 2, 0.18, (b - a) / 2, -0.32, -0.12, TIMBER);
    bx(mb, f, 0.0, (0.80 + reach) / 2, 0.025, (reach - 0.80) / 2, -0.11, -0.07, IRON);
}
}   // namespace

void switch_stand(MeshBuilder& mb, const SwitchStand& s) {
    const Fr f = {s.o, s.t, s.out}; const double R = s.reach;
    switch (s.form) {
    case SWS_HIGH: {
        head_block(mb, f, R, 0.80);
        bx(mb, f, 0, R, 0.27, 0.27, -0.12, 0.08, IRON);                      // the base plate, across both timbers
        bx(mb, f, 0, R, 0.20, 0.20, 0.08, 0.30, IRON);                       // the domed base
        bx(mb, f, 0, R, 0.10, 0.10, 0.30, 0.78, IRON);                       // the column
        bx(mb, f, 0, R, 0.032, 0.032, 0.78, 2.62, BLACK);                    // the mast
        bx(mb, f, 0.42, R, 0.34, 0.03, -0.02, 0.05, IRON);                   // the ground lever, lying along the track
        bx(mb, f, 0.74, R, 0.05, 0.05, -0.04, 0.12, IRON);                   // ... and its latch
        const V3 at = s.o + s.out * R + UP * 2.10;
        static const double DISC[8][2] = {{0.07, -0.17}, {0.17, -0.07}, {0.17, 0.07}, {0.07, 0.17}, {-0.07, 0.17}, {-0.17, 0.07}, {-0.17, -0.07}, {-0.07, -0.17}};
        plate(mb, at, s.out, s.t, DISC, 8, K(0.09, 0.15, 0.11));             // the dark disc, across the track
        static const double VANE[6][2] = {{0.30, 0.0}, {0.16, 0.085}, {-0.27, 0.085}, {-0.19, 0.0}, {-0.27, -0.085}, {0.16, -0.085}};
        plate(mb, at + s.out * 0.024, s.t, s.out, VANE, 6, K(0.70, 0.10, 0.08));    // the red vane, along the track while the switch stands for the main
        bx(mb, f, 0, R, 0.085, 0.085, 2.62, 2.84, BLACK);                    // the lamp
        bx(mb, f, 0, R, 0.055, 0.055, 2.84, 2.90, BLACK);
        for (int e = -1; e <= 1; e += 2) {
            bx(mb, f, e * 0.09, R, 0.012, 0.042, 2.68, 2.78, K(0.20, 0.85, 0.42, 0.0));      // green along the track
            bx(mb, f, 0, R + e * 0.09, 0.042, 0.012, 2.68, 2.78, K(0.92, 0.16, 0.10, 0.0));  // red to the sides
        }
        if (s.indicator) {
            bx(mb, f, -0.30, 1.42, 0.17, 0.20, -0.12, 0.13, BLACK);              // the circuit controller, on the timber between the rail and the stand
            const double io = R + 0.95, ia = 0.95;
            bx(mb, f, ia, io, 0.22, 0.22, -0.70, -0.20, K(0.60, 0.59, 0.56));    // the indicator's concrete block
            bx(mb, f, ia, io, 0.035, 0.035, -0.20, 1.02, K(0.62, 0.62, 0.60));   // its pipe post
            bx(mb, f, ia, io, 0.07, 0.09, 1.02, 1.26, BLACK);                    // the lamp unit
            bx(mb, f, ia, io - 0.10, 0.04, 0.012, 1.09, 1.19, K(0.55, 0.52, 0.40));   // its lens, toward the man at the stand (dark until he pushes the button)
        }
    } break;
    case SWS_LOW: {
        head_block(mb, f, R, 1.00);
        bx(mb, f, 0, R, 0.22, 0.22, -0.12, 0.25, IRON);                      // the stand
        bx(mb, f, 0, R, 0.03, 0.03, 0.25, 1.05, IRON);                       // its spindle
        bx(mb, f, 0, R, 0.02, 0.24, 0.80, 1.00, K(0.62, 0.10, 0.08));        // the target, red across the track
        bx(mb, f, 0.02, R, 0.24, 0.02, 0.80, 1.00, K(0.15, 0.40, 0.20));     // ... and green along it
        bx(mb, f, 0, R, 0.07, 0.07, 1.05, 1.22, K(0.95, 0.85, 0.55, 0.0));   // its lamp
        bx(mb, f, 0, R + 0.35, 0.03, 0.35, 0.18, 0.24, IRON);                // the throw lever, down
    } break;
    case SWS_THROW: {
        head_block(mb, f, R, 0.75);
        bx(mb, f, 0, R, 0.20, 0.17, -0.12, 0.08, IRON);                      // the throw's frame
        bx(mb, f, 0, R, 0.05, 0.05, 0.08, 0.16, IRON);
        bx(mb, f, 0.36, R, 0.34, 0.025, 0.05, 0.10, IRON);                   // the lever, lying along the track
        bx(mb, f, 0.72, R, 0.07, 0.06, 0.01, 0.15, BLACK);                   // ... and the weight at its end
    } break;
    case SWS_MACHINE: {
        head_block(mb, f, R, 0.45);
        bx(mb, f, 0.05, R, 0.56, 0.24, -0.12, 0.17, BLACK);                  // the machine's case, beside the points
        bx(mb, f, 0.05, R, 0.50, 0.20, 0.17, 0.21, K(0.17, 0.17, 0.18));     // its lid
        bx(mb, f, 0.80, R, 0.20, 0.16, -0.12, 0.11, BLACK);                  // the motor's (or the cylinder's) end
        bx(mb, f, 0.30, (0.80 + R - 0.24) / 2, 0.02, (R - 0.24 - 0.80) / 2, -0.11, -0.08, IRON);   // the lock rod, beside the throw rod
    } break;
    case SWS_CRANK: {
        head_block(mb, f, R, 0.45);
        bx(mb, f, 0, R, 0.22, 0.22, -0.12, -0.06, IRON);                     // the crank's stand
        bx(mb, f, 0.10 * s.pipe, R, 0.17, 0.03, -0.06, -0.01, IRON);         // the crank
        const double L = 9.0;                                                // the pipe, on its carriers, as far as it is drawn
        bx(mb, f, s.pipe * (0.22 + L / 2), R + 0.02, L / 2, 0.022, -0.07, -0.025, K(0.20, 0.19, 0.18));
        for (double a = 1.2; a < L; a += 2.1) bx(mb, f, s.pipe * (0.22 + a), R + 0.02, 0.05, 0.09, -0.30, -0.07, K(0.56, 0.55, 0.52));
    } break;
    }
}
