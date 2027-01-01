#include "world.h"
#include "skyline.h"
#include "shore_land.h"
#include "lettering.h"
#include "ev_stations.h"
#include "line.h"
#include "tower18.h"
#include "switch_tower.h"
#include "switch_stand.h"
#include "fields.h"
#include "farm.h"
#include "navy_camps.h"
#include "far_city.h"
#include "turntables.h"

struct ProfPt { double x, y; Col c; };

// Sweep a cross-section along the track. Profile points run left to right across
// the top, so each segment's normal faces up/outward. mode: 0 everywhere,
// 1 skip bridges, 2 bridges only.
// The lateral a sweep is centred on, when it follows a track that is not ours (null: our own line).
typedef double (*LatFn)(const RouteData&, double);
static LatFn SWEEP_LAT = nullptr;
// which bridges a bridges-only sweep covers: 0 all, 1 plate-girder spans, 2 the long steel elevated structure, 3 the concrete subways of the track elevation
static int SWEEP_SPANS = 0;
const double LONG_SPAN = 150.0;      // longer than this a bridge is a steel viaduct on bents: the 'L' structure, and the North Shore Channel viaduct of 1925
static int bridge_type_at(const RouteData& rd, double s);      // (BRIDGE_GIRDER, BRIDGE_STEEL, BRIDGE_SUBWAY or BRIDGE_TRESTLE; -1 off a bridge)
static int TRESTLE = -1;                                       // the span that is a timber trestle, if the line has one: it has no girders and no solid deck
// One of the route's other tracks as it is drawn: only from station to station where both have it. (route_track gives the
// nearer station's figure half way on towards a station that has none, which is right for a train's place but ran the
// ties on 2.5 m beyond the end of the rails, and hid the first length of a side track that takes the track on from there,
// as at Tower 18, where the Inner track ends in Lake Street and its two ways on are side tracks.)
static double trk_drawn(const RouteData& rd, double s, int k) {
    double f = m_clamp(s / rd.step, 0, rd.n - 1);
    int i = (int)f; if (i > rd.n - 2) i = rd.n - 2;
    double a = rd.trk[i * ROUTE_TRACKS + k], b = rd.trk[(i + 1) * ROUTE_TRACKS + k], u = f - i;
    // One track whose figures pass from one column to another between two stations (the southbound north of Howard Street, from
    // the third to the first) is drawn on through: the column that takes it on begins where the other left off. It was drawn by
    // neither, and the southbound track had a gap of one station's length, 5 m, at 16.81 mi. (0.2.93)
    if (a >= TRACK_ABSENT && b < TRACK_ABSENT)
        for (int j = 0; j < ROUTE_TRACKS; j++) {
            const double c = rd.trk[i * ROUTE_TRACKS + j];
            if (j != k && c < TRACK_ABSENT && rd.trk[(i + 1) * ROUTE_TRACKS + j] >= TRACK_ABSENT && m_abs(c - b) < 1.0) { a = c; break; }
        }
    if (a >= TRACK_ABSENT) return b < TRACK_ABSENT && u > 1 - 1e-6 ? b : a;
    if (b >= TRACK_ABSENT) return u < 1e-6 ? a : b;
    return a + (b - a) * u;
}
static double lat_trk0(const RouteData& rd, double s) { return trk_drawn(rd, s, 0); }
static double lat_trk1(const RouteData& rd, double s) { return trk_drawn(rd, s, 1); }
static double lat_trk2(const RouteData& rd, double s) { return trk_drawn(rd, s, 2); }
static const LatFn LAT_TRK[ROUTE_TRACKS] = {lat_trk0, lat_trk1, lat_trk2};
// midway between track k and the one to its right
static double mid_of(const RouteData& rd, double s, int k) {
    double a = trk_drawn(rd, s, k), b = 0;
    if (a >= TRACK_ABSENT) return a;
    for (int j = k - 1; j >= 0; j--) { double t = trk_drawn(rd, s, j); if (t < TRACK_ABSENT) { b = t; break; } }
    return (a + b) / 2;
}
static double lat_mid0(const RouteData& rd, double s) { return mid_of(rd, s, 0); }
static double lat_mid1(const RouteData& rd, double s) { return mid_of(rd, s, 1); }
static double lat_mid2(const RouteData& rd, double s) { return mid_of(rd, s, 2); }
static const LatFn LAT_MID[ROUTE_TRACKS] = {lat_mid0, lat_mid1, lat_mid2};
static void sweep_station(const RouteData& rd, double s, double step, double la, double lb, Frame& f, Frame& g);
static void sweep(MeshBuilder& mb, const RouteData& rd, V3 anchor, double s0, double s1, double step,
                  double lat, const ProfPt* p, int n, bool blend, double noise, int mode) {
    // (to s1 exactly: a range that is not a whole number of steps long, as between two of the Milwaukee street's
    // ends, was rounded to one, leaving a metre unlaid or laying two metres twice)
    int steps = (int)(-m_floor(-((s1 - s0) / step - 1e-6)));
    for (int k = 0; k + 1 < n; k++) {
        double dx = p[k + 1].x - p[k].x, dy = p[k + 1].y - p[k].y;
        u32 prev = 0; bool havePrev = false;
        for (int j = 0; j <= steps; j++) {
            double s = m_min(s0 + j * step, s1);
            Frame f = route_frame(rd, s), g = f;
            if (SWEEP_LAT) {
                double off = SWEEP_LAT(rd, s);
                if (off >= TRACK_ABSENT) { havePrev = false; continue; }
                f.p = f.p + f.r * off; g = f;
            }
            if (mode) sweep_station(rd, s, step, lat + p[k].x, lat + p[k + 1].x, f, g);      // (at a bridge's end, and about a bridge on the slant: see there)
            V3 nrm = normalize(f.r * -dy + f.u * dx);
            int sj = (int)m_floor(s / step + 0.5);
            double k0 = 1 + noise * (hash2(sj, k * 7 + (int)(lat * 10)) - 0.5);
            double k1 = 1 + noise * (hash2(sj, k * 7 + 3 + (int)(lat * 10)) - 0.5);
            u32 a = mb.vert(f.p + f.r * (lat + p[k].x) + f.u * p[k].y - anchor, nrm, scale(p[k].c, k0));
            mb.vert(g.p + g.r * (lat + p[k + 1].x) + g.u * p[k + 1].y - anchor, nrm, scale(p[k + 1].c, k1));
            if (havePrev) {
                bool onBridge = route_bridge_weight(rd, s - step * 0.5, 0) > 0;
                if (mode == 2 && onBridge && SWEEP_SPANS && bridge_type_at(rd, s - step * 0.5) != SWEEP_SPANS - 1) onBridge = false;
                if (mode == 2 && onBridge && TRESTLE >= 0 && s - step * 0.5 >= rd.spans[TRESTLE].s0 && s - step * 0.5 <= rd.spans[TRESTLE].s1) onBridge = false;
                if (mode == 0 || (mode == 1 && !onBridge) || (mode == 2 && onBridge)) {
                    mb.tri(prev, prev + 1, a + 1, blend);
                    mb.tri(prev, a + 1, a, blend);
                }
            }
            prev = a; havePrev = true;
        }
    }
}

const double FORM_R = 2.7;                                  // formation edges: right of our track, and left of the leftmost
static double form_l(const RouteData& rd, double s) { return route_left(rd, s) - 2.7; }
// South of Howard the 'L' runs on solid fill between concrete retaining walls (ASSUMED
// continuous wherever the fill stands two metres or more above the ground beside it).
const double WALL_OUT = 1.25;                               // wall face beyond the formation edge
static bool walled(const RouteData& rd, double s, int side) {
    if (line_on_main(s)) { if (s > ROUTE_HOWARD - 70) return false; }      // (on a line's own part, its fill, as the Evanston line's, wherever it stands high)
    else if (line_parted() && s > LINE_GROUND + 300) return false;         // (the Ravenswood's: the ramp down from its structure only; past that it is low, and its banks at the river are earth)
    int half = rd.noffs / 2;
    return route_frame(rd, s).p.y - 0.55 - route_ground(rd, s, side > 0 ? half : half - 1) > 2.0;
}
const double FORM_DROP = 0.55;                              // top of rail down to formation
// In the streets of Milwaukee the rails lie in the paving: the ground is at the rail head
// (the route file sets the rail head 0.24 m over the ground there, so that the paved track
// stands clear of the street's own surface, drawn 0.13-0.15 m up), not a ballast's depth below it.
static double street_weight(double s);
static double form_drop(double s) { double k = street_weight(s); return FORM_DROP * (1 - k) + 0.24 * k; }
// Milwaukee, about 1950: where the two tracks lay in the middle of a street, and how wide it was.
// From Harrison Avenue up South 5th Street to Greenfield Avenue (brick, about 48 ft kerb to kerb,
// parking at both kerbs); a block of private right-of-way across to South 6th Street at Scott
// Street (ballasted: not a street run); 6th Street to the viaduct (asphalt, the tracks in a
// concrete strip, about 51 ft); and the 6th Street viaduct (concrete, four lanes, the tracks in
// the inner two). Sources and what is ASSUMED: docs/DATA.md, "Milwaukee: track in the street".
struct StreetRun { double a, b, half; int pave; };        // metres beyond ROUTE_STREET0; half the width kerb to kerb; 0 brick, 1 asphalt, 2 the viaduct
// (0.2.18) The viaduct's street runs the whole length of the bridge (to 4,308 m: it stopped at 4,115 and the last 190 m
// of the bridge carried the two tracks on a deck of their own width, with no roadway), and the street goes on from its
// north end across Clybourn Street, the cross street at the foot of the terminal's platforms. ASSUMED: asphalt there.
// (not yet published) 5th Street's run ends where the tracks begin to curve out of it, 30 m south of Madison Street's middle
// (2,239 m), and 6th Street's begins where they have come straight in it, 50 m north of Scott Street's (2,484 m): they were
// 2,215 and 2,500 m, the one half a block short and the other well up 6th Street. Between: the two intersections the
// tracks cross on the curve, and the private right-of-way (pave_init, further on).
static const StreetRun STREET_RUNS[] = {{-20, 2239, 7.3, 0}, {2484, 3355, 7.8, 1}, {3355, 4308, 6.2, 2}, {4308, 4334, 7.8, 1}};
// The ramp down to Canal Street leaves the viaduct's east side here (metres beyond ROUTE_STREET0; the ramp itself is a model, data/kit/viaduct_ramp_canal_street.json):
// no walk and no parapet across its mouth, the roadway runs out onto it.
static const double VIADUCT_RAMP_A = 3770.1, VIADUCT_RAMP_B = 3779.7;
static const double STREET_LINK_A = 2239, STREET_LINK_B = 2484;      // the private right-of-way between them, and the two intersections at its ends
// And the streets a line of its own lies in (src/line.h, line_streets: the North Shore's Greenleaf Avenue in Wilmette, on
// the Evanston line), from and to where along the line (not from ROUTE_STREET0), as the line's data has them.
static StreetRun LRUNS[8]; static int NLRUNS = 0, LRUNS_GEN = -1;
static void line_runs() {
    if (LRUNS_GEN == LINE_GEN) return;
    LRUNS_GEN = LINE_GEN; const float* r = nullptr; NLRUNS = line_streets(&r); if (NLRUNS > 8) NLRUNS = 8;
    for (int i = 0; i < NLRUNS; i++) LRUNS[i] = StreetRun{r[i * 4], r[i * 4 + 1], r[i * 4 + 2], (int)r[i * 4 + 3]};
}
static const StreetRun* street_run(double s) {
    double d = s - ROUTE_STREET0;
    for (const StreetRun& r : STREET_RUNS) if (d >= r.a && d < r.b) return &r;
    line_runs();
    for (int i = 0; i < NLRUNS; i++) if (s >= LRUNS[i].a && s < LRUNS[i].b) return &LRUNS[i];
    return nullptr;
}
// (a line's own street: eased in over 120 m either end, as tools/build_line.py sets its rails)
static double street_weight(double s) {
    double k = m_clamp((s - ROUTE_STREET0 + 60) / 120, 0, 1);
    line_runs();
    for (int i = 0; i < NLRUNS; i++) k = m_max(k, m_clamp((s - LRUNS[i].a + 60) / 120, 0, 1) * m_clamp((LRUNS[i].b - s + 60) / 120, 0, 1));
    return k;
}
static double lat_street(const RouteData& rd, double s) { return route_southbound(rd, s) * 0.5; }      // the street's centre line: midway between the tracks
static double pave_dist(const RouteData& rd, double x, double z);       // (Milwaukee: the paved places where the tracks leave 5th Street and come into 6th Street, further on)
static bool pave_blocked(const RouteData& rd, double x, double z);
static bool pave_nosupport(const RouteData& rd, double s, double& lo, double& hi);
bool world_track_paved(double s) {
    if (s > ROUTE_STREET0 - 20 && !(s > ROUTE_STREET0 + STREET_LINK_A && s < ROUTE_STREET0 + STREET_LINK_B)) return true;
    line_runs();
    for (int i = 0; i < NLRUNS; i++) if (s >= LRUNS[i].a && s < LRUNS[i].b) return true;
    return false;
}
// within this far of one of the line's own streets (or overlapping it, from a to b)?
static bool in_line_street(double s, double margin) { line_runs(); for (int i = 0; i < NLRUNS; i++) if (s > LRUNS[i].a - margin && s < LRUNS[i].b + margin) return true; return false; }
static bool line_street_overlaps(double a, double b) { line_runs(); for (int i = 0; i < NLRUNS; i++) if (b > LRUNS[i].a && a < LRUNS[i].b) return true; return false; }
const double RAIL_H = 0.17, TIE_H = 0.18;

// ---- Stations on their own ground (not yet published) ----
// A station's platforms were drawn at the rail's level whatever the ground beside them did: the formation is 2.7 m wide
// outside a track's centre line and the ground runs from its edge straight to the first surveyed column (8 m out from
// our track, which is 4 m from the other track's centre), so on a bank a platform's back hung out over the slope and in
// a cutting it lay buried in the bank. A low platform (the North Shore's: cinders or concrete a step above the rail) now
// has a bench of its own: the formation is carried out level under it and half a metre behind it, and from the bench's
// edge
//  - on a bank the fill is widened: a slope of 1 in 1.5 down to where it meets the ground as surveyed;
//  - in a cutting the bank is cut back and held: the ground steps up to its own level 0.2 m behind the edge, where
//    src/sim.cpp stands a retaining wall;
//  - on the level it runs out to the ground over a metre.
// Where the bank stands more than BENCH_FILL above the ground the fill is not widened (over the next metre of height
// the bench draws in to nothing): there the platform is a timber one on posts (src/sim.cpp). The bench runs on BENCH_END
// beyond the platform's ends, under its ramps, and is eased in and out over BENCH_TAPER beyond that. ASSUMED throughout: no drawing or photograph of any of these
// platforms' foundations was found; the forms are the usual ones of the time (docs/DATA.md).
// Two columns each side carry it, between the formation's edge and the first surveyed column; away from a platform they
// lie on the formation's edge and draw nothing.
static StationPlat PLATS[256]; static int NPLATS = 0;
static const int PLAT_PER_SEC = 4;
static short* PLAT_SEC = nullptr; static int PLAT_NSEC = 0;      // each section: up to four of PLATS that reach into it (-1: no more)
const double BENCH_BACK = 0.5, BENCH_END = 2.0, BENCH_TAPER = 4.0, BENCH_FILL = 2.2, BENCH_FADE = 1.0, BENCH_CLEAR = 7.0;      // BENCH_END: the bench runs on this far beyond a platform's end, under its ramp
int world_platforms(const StationPlat** list) { *list = PLATS; return NPLATS; }
static HighPlat HIGH_PLATS[160]; static int NHIGH_PLATS = 0;      // (world_high_platform)
void world_high_platform(double s0, double s1, double lat0, double lat1) {
    for (int i = 0; i < NHIGH_PLATS; i++) if (HIGH_PLATS[i].s0 == s0 && HIGH_PLATS[i].lat0 == lat0) return;
    if (NHIGH_PLATS < 160) HIGH_PLATS[NHIGH_PLATS++] = HighPlat{s0, s1, lat0, lat1};
}
int world_high_platforms(const HighPlat** list) { *list = HIGH_PLATS; return NHIGH_PLATS; }
static bool high_platform_at(double s, double lat, double r) { for (int i = 0; i < NHIGH_PLATS; i++) { const HighPlat& p = HIGH_PLATS[i]; if (s > p.s0 - r && s < p.s1 + r && lat > p.lat0 - r && lat < p.lat1 + r) return true; } return false; }      // does one lie at that place, or within r of it
static bool high_platform_by(const RouteData& rd, double x, double z, double r) { if (!NHIGH_PLATS) return false; double s, lat; route_locate(rd, x, z, s, lat); return m_abs(lat) < 40 && high_platform_at(s, lat, r); }
double world_form_level(const RouteData& rd, double s) { return route_frame(rd, s).p.y - form_drop(s); }
// The bench is one with the ground's mesh, whose rows lie every 10 m: a knot within a metre of a row is put on it
static double bench_snap(double k) { double r = m_floor(k / 10 + 0.5) * 10; return m_abs(k - r) < 1.0 ? r : k; }
// where a platform's bench begins to ease in, is full from and to, and has eased out
static void bench_knots(const StationPlat& p, double* k) { k[1] = bench_snap(p.s0 - BENCH_END); k[2] = bench_snap(p.s1 + BENCH_END); k[0] = bench_snap(k[1] - BENCH_TAPER); k[3] = bench_snap(k[2] + BENCH_TAPER); }
// the ground on one side as surveyed: from the formation's edge out over the surveyed columns (metres out from our track)
struct NatProf { double l[8], h[8]; int n; };
static double bank_ground_at(const RouteData& rd, double s, V3 P, int k);      // (the surveyed ground as the strip has it about a bridge's abutment: bank_ground, further on)
static void nat_profile(const RouteData& rd, double s, int side, NatProf& np) {
    const int half = rd.noffs / 2; const double widen = -route_left(rd, s) - TRACK_SPACING; const Frame f = route_frame(rd, s);
    np.n = 0; np.l[0] = side > 0 ? FORM_R : -form_l(rd, s); np.h[0] = f.p.y - form_drop(s); np.n = 1;
    for (int j = 0; j < half && np.n < 8; j++) {
        const int k = side > 0 ? half + j : half - 1 - j; np.l[np.n] = side > 0 ? rd.offs[k] : -(rd.offs[k] - widen);
        np.h[np.n] = bank_ground_at(rd, s, f.p + f.r * (side * np.l[np.n]), k); np.n++;
    }
}
static double nat_at(const NatProf& np, double l) {
    if (l <= np.l[0]) return np.h[0];
    for (int i = 0; i + 1 < np.n; i++) if (l <= np.l[i + 1]) return np.h[i] + (np.h[i + 1] - np.h[i]) * (l - np.l[i]) / (np.l[i + 1] - np.l[i]);
    return np.h[np.n - 1];
}
// The bench on one side at a row of the ground's mesh (metres out from our track): its edge e, the foot of its slope
// (or the top of the cut behind it) x2, and the first surveyed column, moved out where the bench reaches it. false:
// none there, and the three as the ground has them without one.
struct BenchRaw { double e, x2, c8; };
static bool bench_raw(const RouteData& rd, double s, int side, BenchRaw& b) {
    NatProf np; nat_profile(rd, s, side, np);
    b.e = b.x2 = np.l[0]; b.c8 = np.l[1];
    const int sec = (int)(s / SECTION_LEN); if (!PLAT_SEC || s < 0 || sec >= PLAT_NSEC) return false;
    double w = 0, E = 0;
    for (int q = 0; q < PLAT_PER_SEC; q++) {
        const int pi = PLAT_SEC[sec * PLAT_PER_SEC + q]; if (pi < 0) break;
        const StationPlat& p = PLATS[pi]; if (p.side != side || p.high) continue;
        double k[4]; bench_knots(p, k);
        const double wp = s <= k[0] || s >= k[3] ? 0 : s < k[1] ? (s - k[0]) / (k[1] - k[0]) : s > k[2] ? (k[3] - s) / (k[3] - k[2]) : 1;
        if (wp > w) { w = wp; E = m_abs(p.out) + BENCH_BACK; }
    }
    if (w <= 0 || E <= np.l[0] || walled(rd, s, side)) return false;
    const double zb = np.h[0];
    w *= m_clamp((BENCH_FILL + BENCH_FADE - (zb - nat_at(np, E + 1.5))) / BENCH_FADE, 0, 1);      // a high bank is not widened
    if (w <= 0) return false;
    b.e = np.l[0] + w * (E - np.l[0]);
    double r = 1.0;
    if (nat_at(np, b.e + 0.2) - zb > 0.35) r = 0.2;                                                // a cutting: held back
    else if (zb - nat_at(np, b.e + 1.0) > 0.35) { r = 0.4; while (b.e + r < np.l[2] - 1.4 && zb - r / 1.5 > nat_at(np, b.e + r)) r += 0.2; }      // a bank: 1 in 1.5 down to the ground
    b.x2 = b.e + r; b.c8 = m_max(np.l[1], b.x2 + 0.6);
    return true;
}
// and anywhere along the line: between the rows as the mesh draws it
static bool bench_at(const RouteData& rd, double s, int side, BenchRaw& b) {
    const int sec = (int)(s / SECTION_LEN);
    if (!PLAT_SEC || s < 0 || sec >= PLAT_NSEC || PLAT_SEC[sec * PLAT_PER_SEC] < 0) return false;
    double lo = m_floor(s / 10) * 10, hi = lo + 10;
    for (int q = 0; q < PLAT_PER_SEC; q++) {
        const int pi = PLAT_SEC[sec * PLAT_PER_SEC + q]; if (pi < 0) break;
        if (PLATS[pi].high) continue;
        double k[4]; bench_knots(PLATS[pi], k);
        for (int e = 0; e < 4; e++) { if (k[e] > lo && k[e] <= s) lo = k[e]; if (k[e] > s && k[e] < hi) hi = k[e]; }
    }
    BenchRaw a, c; const bool ba = bench_raw(rd, lo, side, a), bc = bench_raw(rd, hi, side, c);
    if (!ba && !bc) return false;
    const double u = (s - lo) / (hi - lo);
    b.e = a.e + (c.e - a.e) * u; b.x2 = a.x2 + (c.x2 - a.x2) * u; b.c8 = a.c8 + (c.c8 - a.c8) * u;
    return true;
}
bool world_bench(const RouteData& rd, double s, int side, double& edge) {
    BenchRaw b; if (!bench_at(rd, s, side, b)) return false;
    if (b.e < (side > 0 ? FORM_R : -form_l(rd, s)) + 0.05) return false;
    edge = side * b.e; return true;
}

// The strip of detailed ground that follows the track. Columns across it: the wide
// grid's surface at the outer edges (so the two meet), surveyed offsets inside, and
// the formation under the tracks; and each side, between the formation's edge and the
// first surveyed column, the two columns of a station's bench (above).
// (After 0.2.82.) A column at 77.5 m each side as well, between the one at 60 m and the edge at 95 m. The ground is cut
// down to a street at its own points only (cut_ground), and the edge's points are never cut, since they must meet the
// wide grid: so a street that ran along the line between 60 m and 95 m out lay on one slope from the cut point at 60 m
// up or down to the natural ground at 95 m, with the ground through its roadway on one side and its kerb in the air on
// the other wherever the land at the edge was not at its level. Sheridan Road at North Chicago (42.58 mi), 62 to 71 m
// from the line, showed it once it was no longer on a bridge. The new column takes the grid's surface as the other two do,
// and is cut; the ground asked for anywhere (strip_height) follows the same columns, so everything still stands on what
// is drawn.
enum { COL_GRID = -3, COL_FORM_R = -2, COL_FORM_L = -1, COL_NAT_L = -4, COL_NAT_R = -5 };      // NAT: the ground as surveyed at that distance out, between the surveyed columns
static int strip_cols(const RouteData& rd, double s, double* lat, int* src) {
    int half = rd.noffs / 2, c = 0;
    double fl = form_l(rd, s), widen = -route_left(rd, s) - TRACK_SPACING;      // the left side starts further out where there are more tracks
    BenchRaw bl, br; const bool hl = bench_at(rd, s, -1, bl), hr = bench_at(rd, s, 1, br);
    lat[c] = -STRIP_HALF; src[c++] = COL_GRID; lat[c] = -STRIP_MID; src[c++] = COL_GRID; lat[c] = -60; src[c++] = COL_GRID;
    for (int k = 0; k < half; k++) { lat[c] = rd.offs[k] - widen; src[c++] = k; }
    if (walled(rd, s, -1)) lat[c - 1] = fl - WALL_OUT + 0.05;                    // the ground at the foot of the wall
    if (hl && -bl.c8 < lat[c - 1] - 1e-6) { lat[c - 1] = -bl.c8; src[c - 1] = COL_NAT_L; }
    lat[c] = hl ? -bl.x2 : fl; src[c++] = hl ? COL_NAT_L : COL_FORM_L; lat[c] = hl ? -bl.e : fl; src[c++] = COL_FORM_L;
    lat[c] = fl; src[c++] = COL_FORM_L; lat[c] = FORM_R; src[c++] = COL_FORM_R;
    lat[c] = hr ? br.e : FORM_R; src[c++] = COL_FORM_R; lat[c] = hr ? br.x2 : FORM_R; src[c++] = hr ? COL_NAT_R : COL_FORM_R;
    for (int k = half; k < rd.noffs; k++) { lat[c] = rd.offs[k]; src[c++] = k; }
    if (walled(rd, s, 1)) lat[c - (rd.noffs - half)] = FORM_R + WALL_OUT - 0.05;
    if (hr && br.c8 > lat[c - (rd.noffs - half)] + 1e-6) { lat[c - (rd.noffs - half)] = br.c8; src[c - (rd.noffs - half)] = COL_NAT_R; }
    lat[c] = 60; src[c++] = COL_GRID; lat[c] = STRIP_MID; src[c++] = COL_GRID; lat[c] = STRIP_HALF; src[c++] = COL_GRID;
    return c;
}
// the column a column of the strip was before the benches' four were added (what varies the ground's colour goes by it)
static int strip_col_was(const RouteData& rd, int i) {
    const int n = rd.noffs + 12;                                             // (the columns now; the two at STRIP_MID go by the number of the column inside them)
    i = i <= 1 ? i : i <= n - 3 ? i - 1 : i == n - 2 ? n - 4 : n - 3;
    const int nl = 2 + rd.noffs / 2; return i < nl ? i : i < nl + 3 ? nl : i < nl + 6 ? nl + 1 : i - 4;
}
// A flat face turned the way given, whichever way round its corners are listed (its light depends on it: gfx.h).
static void face4(MeshBuilder& mb, V3 a, V3 b, V3 c, V3 d, V3 out, Col col) {
    if (dot(cross(b - a, d - a), out) < 0) mb.quad(a, d, c, b, col); else mb.quad(a, b, c, d, col);
}
static void face3(MeshBuilder& mb, V3 a, V3 b, V3 c, V3 out, Col col) {
    V3 n = normalize(cross(b - a, c - a)); if (dot(n, out) < 0) { V3 x = b; b = c; c = x; n = n * -1.0; }
    u32 v = mb.vert(a, n, col); mb.vert(b, n, col); mb.vert(c, n, col); mb.tri(v, v + 1, v + 2);
}
// The two abutments of each railway bridge. An abutment is one wall across the whole section of the bank, in one plane:
// the back wall, where the fill and its ballast end and the span begins, stands on the line through `p` (where it crosses
// our centre line, at `face` along it) that runs `tan` metres further along the track for each metre out to the right:
// a street that passes under on the slant has its abutments built parallel to it. `dir` is the way the bank lies (+1
// toward greater distances). The ground steps down along that same line (build_terrain): behind it the bank keeps, right
// up to the wall, the section it has `hb` metres back, where the street below no longer pulls it down; before it, under
// the bridge, the ground is the street's, taken `hf` metres in. So the wall is exactly what stands between the two
// (rail_abutments), whatever the bank's height, width or slope, and whether there is fill on both sides or one.
// Beyond `lo` and `hi` out from our track the line runs on square (no bank reaches so far). The bank is the railway's own:
// `in` counts, to the left and to the right, the surveyed columns of the strip that stand on it, short of its foot (the
// first column with nothing 0.3 m or more below it further out). Beyond the foot the ground is the land's, and a
// street's dip under the bridge is no bank: there the ground runs through unbroken, sloping as it does. Nor is a bank
// the railway's own further out than a fill as high would reach at two to one (BANK_FALL), or 12 m (BANK_LEAST), from the
// tracks (ours, and those that run beside them on the same fill): what stands as high beyond that is the land's, a
// stream's own bank or the side of a street's cutting, and falls to it as it lies.
static V3 level(V3 d);
struct Abut { double face, tan, lo, hi, hb, hf; int dir; V3 p, t, r; double sx, kerb; int type; int in[2]; double rw; int street; };      // street: the flags of that street; sx, kerb: where the street's middle passes under and half its width kerb to kerb (0: no street); type: BRIDGE_*; rw: no street but a railroad's tracks (their middle at sx): half the width they need, square across them (0: none)
enum { BRIDGE_GIRDER, BRIDGE_STEEL, BRIDGE_SUBWAY, BRIDGE_TRESTLE };      // a plate-girder span; the long steel structure; a concrete subway of the 'L' embankment (docs/DATA.md, "Bridge abutments rebuilt"); a timber trestle (build_trestle)
static Abut ABUTS[256][2];
// The dip of the street under each bridge. Under a railway bridge a street needs headroom: where the ground gives less than 5.0 m below the rails (4.3 m clear under a 0.7 m
// girder; ASSUMED figures) the street dips, as the subways under such bridges did, and eases back to the ground out from the tracks (road_adjust; the ground is cut down to the
// street as beside any street, gather_cuts).
// (After 0.3.15) The dip is a band from 6 m before the bridge to 6 m beyond it that lies as the bridge's opening lies, between the lines of its two abutments: along the street it is
// dug for, on the slant where the street passes under on the slant (`skew` metres further along the track for each metre out to the right, as the abutments' `tan`, taken at the
// middle of the span; `cs`: a metre along the track is that much across the band). Beyond its two edges it eases out across DIP_EASE. (Until then it lay square to the track
// whatever the street did, and ended at its edges: Northwestern Avenue, Racine, 73.23 mi, which passes under at 53 degrees to the track, left it 33 m east of the track and 27 m
// west of it, half way up out of its dip, and stood up there by 1.8 and 4.5 m in one 5 m length of street. And a street that runs along the line past a bridge stepped down into the
// cross street's dip and up out of it: by 1.2 and 1.6 m at 51.96 mi.) A street more than 50 degrees off square has square abutments and a square band, and leaves it eased.
// The easing is for what lies beside the line: within 4 m of our own roadbed the band ends at its edges as before, where the abutments' walls stand and our bank begins behind
// them, and the easing comes in over the DIP_BANK beyond that. (A street the map draws through the bank is not dug along it: the one under the Evanston line at 70 to 79 degrees off square, 17.05 mi.)
// Out from the tracks the ramp is DIP_RAMP long each way, measured square to the track as it always was, so longer along a street on the slant.
struct Dip { double skew, cs, reach; };
static Dip DIPS[256];
const double DIP_EASE = 30.0, DIP_BANK = 10.0, DIP_RAMP = 60.0, DIP_CLEAR = 5.0;
static double abut_dist(const Abut& a, V3 P);
static double bridge_dip(const RouteData& rd, double x, double z, double g) {      // the level of a street at a place where its own level is g
    for (int i = 0; i < rd.nspans && i < 256; i++) {
        const RouteSpan& sp = rd.spans[i];
        if (sp.kind != SPAN_BRIDGE || sp.s1 - sp.s0 > 80 || (sp.s0 < ROUTE_HOWARD && line_on_main(sp.s0))) continue;
        const V3 c = route_frame(rd, (sp.s0 + sp.s1) / 2).p; const Dip& dp = DIPS[i]; const double want = c.y - DIP_CLEAR;
        if (g <= want || (x - c.x) * (x - c.x) + (z - c.z) * (z - c.z) > dp.reach * dp.reach) continue;
        double s, lat;
        route_locate(rd, x, z, s, lat);
        const double fl = form_l(rd, s), out = lat > FORM_R + 4 ? lat - FORM_R - 4 : lat < fl - 4 ? fl - 4 - lat : 0;
        const double sd = s - dp.skew * lat; double off = (sd < sp.s0 - 6 ? sp.s0 - 6 - sd : sd > sp.s1 + 6 ? sd - sp.s1 - 6 : 0) * dp.cs;      // how far outside the band, square across it
        if (off > 0 && out <= 0 && abut_dist(ABUTS[i][0], V3{x, 0, z}) < 6 && abut_dist(ABUTS[i][1], V3{x, 0, z}) < 6) off = 0;      // (under the bridge itself, between its two abutments as each stands: wherever a track of ours is on it)
        if (off >= DIP_EASE) continue;
        double k = 1 - m_clamp(out / DIP_RAMP, 0, 1);
        k = k * k * (3 - 2 * k);
        if (off > 0) { const double e = 1 - off / DIP_EASE, o = m_clamp(out / DIP_BANK, 0, 1); k *= e * e * (3 - 2 * e) * o * o * (3 - 2 * o); }      // (not in our own bank, behind an abutment's wall)
        g = g + (want - g) * k;
    }
    return g;
}
const double HOLD_B = 14.0, HOLD_F = 5.0, BANK_FALL = 2.0, BANK_LEAST = 12.0, WING_LEAST = 1.0;      // (WING_LEAST: how high the bank stands where a wing ends; strip_net)
// A bridge of ours with no street under it but another railroad's tracks was built for them (0.2.94: over the two-track lines
// at 89.83 and 90.47 mi, Milwaukee; the county's air photograph of 1951 shows the second one's wing wall lying along the
// tracks). Its walls lie parallel to the tracks, its piers stand clear either side of them, and the tracks run through our
// bank as deep as they lie (UNDER_OURS: those pieces of side track, out to 75 m from our own; gather_cuts).
static unsigned char* UNDER_OURS = nullptr; static int UNDER_OURS_N = 0;
static int chain_prev(int i);
// A bridge of ours that keeps the form it has over a street though it is a railroad's tracks that pass under it: at 90.63 mi, Milwaukee, the two of the Chicago & North Western's line along the Kinnickinnic
// (data/chase_yard_1950.json), where the map has a street laid since over the railroad's bed (West Rosedale Avenue; tools/ways_not_in_1950.py). Its walls, its bents at the kerbs and its girders are
// that street's: where it lay under the bridge (from, to) and how wide it was.
struct KeptBridge { double s; float ax, az, bx, bz, width; unsigned char flags; };
static const KeptBridge KEPT_BRIDGES[] = {{145859.0, -20264.5f, -108279.9f, -20319.5f, -108273.9f, 9.0f, 16}};
static const KeptBridge* kept_bridge(double s0, double s1) { if (!line_on_main(s0)) return nullptr; for (const KeptBridge& k : KEPT_BRIDGES) if (k.s > s0 && k.s < s1) return &k; return nullptr; }
struct RailUnder { V3 u; double sx, rw; };
static bool rail_under(const RouteData& rd, const RouteSpan& sp, const Frame& f0, const Frame& f1, RailUnder& o) {
    const double dx = f1.p.x - f0.p.x, dz = f1.p.z - f0.p.z, L = m_sqrt(dx * dx + dz * dz); double lo = 1e9, hi = -1e9; V3 u = {0, 0, 0};
    for (int i = 0; i < NBRANCH_RAILS; i++) {
        const SceneRail& p = BRANCH_RAILS[i];
        if (p.next < 0 || (p.kind & (8192 | 4096)) || m_abs(p.x - f0.p.x) > L + 12 || m_abs(p.z - f0.p.z) > L + 12 || !rail_here(i)) continue;
        const SceneRail& q = BRANCH_RAILS[p.next]; const double ex = q.x - p.x, ez = q.z - p.z, den = dx * ez - dz * ex;
        if (m_abs(den) < 1e-9) continue;
        const double t = ((p.x - f0.p.x) * ez - (p.z - f0.p.z) * ex) / den, v = ((p.x - f0.p.x) * dz - (p.z - f0.p.z) * dx) / den, at = sp.s0 + t * (sp.s1 - sp.s0);
        if (t < 0 || t > 1 || v < 0 || v > 1 || route_frame(rd, at).p.y - p.y < 3.5) continue;
        lo = m_min(lo, at); hi = m_max(hi, at); u = normalize(V3{ex, 0, ez});
        for (int dir = 0; dir < 2; dir++)
            for (int k = i, n = 0; k >= 0 && n < 40; k = dir ? chain_prev(k) : BRANCH_RAILS[k].next, n++) {
                double ps, pl; route_locate(rd, BRANCH_RAILS[k].x, BRANCH_RAILS[k].z, ps, pl);
                if (m_abs(pl) > 75) break;
                UNDER_OURS[k] = 1;
            }
    }
    if (hi < lo) return false;
    o.u = u; o.sx = (lo + hi) / 2; o.rw = (hi - lo) / 2 * m_abs(dot(u, route_frame(rd, o.sx).r)) + 2.6;
    return true;
}
// How far out on one side (sg) the fill an abutment holds has its last track's edge: ours at `edge`, or further out where other tracks run beside ours over the same bridge, each near enough to the
// one before it for the two fills, `reach` wide each, to run into one another.
static double abut_outer(const RouteData& rd, const Abut& a, double s, double sg, double edge, double reach) {
    const V3 c = route_frame(rd, s).p; double at[24]; int n = 0;
    for (int i = 0; i < NBRANCH_RAILS && n < 24; i++) {
        const SceneRail& p = BRANCH_RAILS[i];
        if (p.next < 0 || m_abs(p.x - c.x) > 70 || m_abs(p.z - c.z) > 70 || m_abs(p.y - c.y) > 2.5 || !rail_here(i)) continue;
        const SceneRail& q = BRANCH_RAILS[p.next]; double s0, l0, s1, l1; route_locate(rd, p.x, p.z, s0, l0); route_locate(rd, q.x, q.z, s1, l1);
        const double d0 = s0 - s - a.tan * m_clamp(l0, a.lo, a.hi), d1 = s1 - s - a.tan * m_clamp(l1, a.lo, a.hi);
        if ((d0 < 0) != (d1 < 0)) at[n++] = (l0 + (l1 - l0) * d0 / (d0 - d1)) * sg;
    }
    for (bool more = true; more;) { more = false; for (int k = 0; k < n; k++) if (at[k] + FORM_R > edge && at[k] - FORM_R - edge <= 2 * reach) { edge = at[k] + FORM_R; more = true; } }
    return edge;
}
static void dip_lids_init(const World& w);
static void abut_init(const World& w) {
    const RouteData& rd = *w.route; const SceneData& sc = *w.scene;
    if (UNDER_OURS) el_free(UNDER_OURS);
    UNDER_OURS_N = NBRANCH_RAILS; UNDER_OURS = (unsigned char*)el_alloc((usize)(NBRANCH_RAILS + 1)); memset((void*)UNDER_OURS, 0, (usize)(NBRANCH_RAILS + 1));
    for (int i = 0; i < rd.nspans && i < 256; i++) {
        const RouteSpan& sp = rd.spans[i];
        Frame f0 = route_frame(rd, sp.s0), f1 = route_frame(rd, sp.s1);
        V3 u = route_frame(rd, (sp.s0 + sp.s1) / 2).r; double best = 0, sx = 0; int street = 0; const KeptBridge* const kept = sp.kind == SPAN_BRIDGE ? kept_bridge(sp.s0, sp.s1) : nullptr;
        if (sp.kind == SPAN_BRIDGE && sp.s1 - sp.s0 < 80)
            for (int r = kept ? -1 : 0; r < sc.roadSec[sc.nsec]; r++) {         // the widest street crossing under the span (-1: the one a bridge keeps its form from)
                const SceneRoad was = kept ? SceneRoad{0, 2, kept->width, 0, kept->flags} : SceneRoad{}; const SceneRoad& road = r < 0 ? was : sc.roads[r]; const float* q = r < 0 ? &kept->ax : sc.rpts + road.first * 2;
                if (road.kind > 3 || road.width <= best) continue;
                for (int j = 0; j + 1 < road.n; j++) {
                    double ax = q[j * 2], az = q[j * 2 + 1], bx = q[j * 2 + 2], bz = q[j * 2 + 3];
                    double dx = f1.p.x - f0.p.x, dz = f1.p.z - f0.p.z, ex = bx - ax, ez = bz - az, den = dx * ez - dz * ex;
                    if (m_abs(den) < 1e-9) continue;
                    double t = ((ax - f0.p.x) * ez - (az - f0.p.z) * ex) / den, v = ((ax - f0.p.x) * dz - (az - f0.p.z) * dx) / den;
                    if (t < 0 || t > 1 || v < 0 || v > 1) continue;
                    best = road.width; street = road.flags; u = normalize(V3{ex, 0, ez}); sx = sp.s0 + t * (sp.s1 - sp.s0);
                }
            }
        if (sp.kind == SPAN_BRIDGE) {      // the street's dip (DIPS)
            const double mid = (sp.s0 + sp.s1) / 2; const Frame fm = route_frame(rd, mid); double ur = dot(u, fm.r), ut = dot(u, fm.t); if (ur < 0) { ur = -ur; ut = -ut; }
            Dip& d = DIPS[i]; d.skew = best > 0 && ur >= 0.64 ? ut / ur : 0; d.cs = 1 / m_sqrt(1 + d.skew * d.skew);
            d.reach = (m_max(-form_l(rd, mid), FORM_R) + 4 + DIP_RAMP) / d.cs + (sp.s1 - sp.s0) / 2 + 6 + DIP_EASE + 8;
        }
        RailUnder ru; const bool rail = sp.kind == SPAN_BRIDGE && best == 0 && sp.s1 - sp.s0 < 80 && rail_under(rd, sp, f0, f1, ru);
        if (rail) { u = ru.u; sx = ru.sx; }
        for (int e = 0; e < 2; e++) {
            Frame f = e ? f1 : f0; double s = e ? sp.s1 : sp.s0;
            V3 ue = u;
            if (dot(ue, f.r) < 0) ue = ue * -1.0;
            double ur = dot(ue, f.r), ut = dot(ue, f.t);
            if (ur < (rail ? 0.55 : 0.64)) { ur = 1; ut = 0; }                    // more than 50 degrees off square (a railroad's: 56): build it square
            Abut& a = ABUTS[i][e];
            a.face = s; a.tan = ut / ur; a.dir = e ? 1 : -1; a.p = f.p; a.t = level(f.t); a.r = level(f.r);
            a.lo = route_left(rd, s) - 24.0; a.hi = 24.0;
            // the bank's own section is taken where the next bridge does not reach; the street's, within the span
            double room = 1e9;
            for (int k = 0; k < rd.nspans; k++) if (k != i && rd.spans[k].kind == SPAN_BRIDGE) { double d = e ? rd.spans[k].s0 - s : s - rd.spans[k].s1; if (d >= 0 && d < room) room = d; }
            double sk = m_sqrt(1 + a.tan * a.tan);
            a.hb = m_min(HOLD_B * sk, 0.45 * room); a.hf = m_min(HOLD_F, 0.45 * (sp.s1 - sp.s0));
            a.sx = sx; a.kerb = best > 0 ? best / 2 : 0; a.rw = rail ? ru.rw : 0; a.street = street;
            a.type = sp.s1 - sp.s0 > LONG_SPAN ? BRIDGE_STEEL : BRIDGE_GIRDER;
            const int half = rd.noffs / 2; const double widen = -route_left(rd, s) - TRACK_SPACING;
            const double fall = f.p.y - form_drop(s) - m_min(route_ground(rd, s - a.hf * a.dir, half - 1), route_ground(rd, s - a.hf * a.dir, half));
            const double reach = m_max(BANK_LEAST, BANK_FALL * fall);
            for (int sd = 0; sd < 2; sd++) {
                a.in[sd] = 0; const double out = sp.kind == SPAN_BRIDGE ? abut_outer(rd, a, s, sd ? 1 : -1, sd ? FORM_R : -form_l(rd, s), reach) + reach : 0;
                double B[8]; bool inside[8];
                for (int j = 0; j < half && j < 8; j++) {
                    int k = sd ? half + j : half - 1 - j; double l = sd ? rd.offs[k] : rd.offs[k] - widen;
                    inside[j] = l >= a.lo && l <= a.hi && (sd ? l : -l) <= out;
                    B[j] = route_ground(rd, s + a.tan * m_clamp(l, a.lo, a.hi) + a.hb * a.dir, k);
                }
                for (int j = 0; j < half && j < 8 && inside[j]; j++) {
                    double low = 1e30;                                            // the lowest the ground comes to further out
                    for (int q = j + 1; q < half && q < 8; q++) low = m_min(low, B[q]);
                    if (B[j] <= low + 0.3) break;                                 // (the foot: from here out it falls no more)
                    a.in[sd]++;
                }
            }
        }
    }
    // Which spans are the concrete subways of the track elevation (between retaining walls at both ends): on the North Side
    // main line north of the steel (1914-22), and the shorter spans of the Evanston embankment. The longer spans there
    // (wide streets and street corners) had through plate girders on steel bents. ASSUMED for each bridge; see docs/DATA.md.
    for (int i = 0; i < rd.nspans && i < 256; i++) {
        const RouteSpan& sp = rd.spans[i];
        if (sp.kind != SPAN_BRIDGE || sp.s1 - sp.s0 > LONG_SPAN) continue;
        bool wl = (walled(rd, sp.s0 - 12, 1) || walled(rd, sp.s0 - 12, -1)) && (walled(rd, sp.s1 + 12, 1) || walled(rd, sp.s1 + 12, -1));
        bool own = !line_on_main((sp.s0 + sp.s1) / 2);
        if (wl && (own ? sp.s1 - sp.s0 < 34 : sp.s1 < ROUTE_HOWARD - 70)) ABUTS[i][0].type = ABUTS[i][1].type = BRIDGE_SUBWAY;
    }
    TRESTLE = -1; for (int i = 0; i < rd.nspans && i < 256; i++) if (line_trestle(rd.spans[i].s0)) { TRESTLE = i; ABUTS[i][0].type = ABUTS[i][1].type = BRIDGE_TRESTLE; }
}
// How far a place stands behind an abutment's wall, measured along the track there: more than 0 in the bank, less under the bridge.
static double abut_dist(const Abut& a, V3 P) {
    double l = (P.x - a.p.x) * a.r.x + (P.z - a.p.z) * a.r.z, t = (P.x - a.p.x) * a.t.x + (P.z - a.p.z) * a.t.z;
    return (t - a.tan * m_clamp(l, a.lo, a.hi)) * a.dir;
}
// a point of the wall's line, l metres to the right of our track
static V3 abut_point(const Abut& a, double l) { V3 q = a.p + a.r * l + a.t * (a.tan * m_clamp(l, a.lo, a.hi)); return q; }
static double abut_reach(const Abut& a) { return m_abs(a.tan) * m_max(-a.lo, a.hi) + 1.0; }
static int bridge_type_at(const RouteData& rd, double s) {
    for (int i = 0; i < rd.nspans && i < 256; i++) if (rd.spans[i].kind == SPAN_BRIDGE && s >= rd.spans[i].s0 && s <= rd.spans[i].s1) return ABUTS[i][0].type;
    return -1;
}
// Where a line along the track, lat metres out from ours, meets an abutment's wall.
static double sweep_cross(const RouteData& rd, int span, int end, double lat) {
    const Abut& a = ABUTS[span][end];
    double s = a.face + a.tan * m_clamp(lat, a.lo, a.hi);
    if (a.tan == 0) return s;
    for (int it = 0; it < 2; it++) { Frame f = route_frame(rd, s); s -= abut_dist(a, f.p + f.r * lat) * a.dir; }
    return s;
}
// For sweep, where what it lays is laid on bridges only or everywhere but on them (ballast, decks, girders): the two ends
// f and g of one piece of the section at the station s, la and lb metres out. What is swept changes over at the station
// nearest a bridge's end, up to half a step before the abutment or past it: that station is moved onto the abutment's own
// line, each end to where its own line along the track meets the wall, so that the ballast ends and the girders begin on
// the wall, on the slant where the bridge is. And about a bridge on the slant the other stations lie on the slant with
// it, as the ground's rows do (shear_at), so that none crosses another.
static double shear_at(const RouteData& rd, double sp, double& lo, double& hi);
static void sweep_station(const RouteData& rd, double s, double step, double la, double lb, Frame& f, Frame& g) {
    const V3 c = route_frame(rd, s).p; const double off = (f.p.x - c.x) * f.r.x + (f.p.z - c.z) * f.r.z;      // (a sweep along another of the tracks: how far out it runs)
    double sa = s, sb = s; bool moved = false;
    for (int i = 0; i < rd.nspans && i < 256 && !moved; i++) {
        if (rd.spans[i].kind != SPAN_BRIDGE) continue;
        for (int e = 0; e < 2 && !moved; e++) {
            const double face = e ? rd.spans[i].s1 : rd.spans[i].s0;
            if (m_abs(face - s) > step * 0.5 || (rd.spans[i].s1 - rd.spans[i].s0 < step && e)) continue;
            sa = sweep_cross(rd, i, e, off + la); sb = sweep_cross(rd, i, e, off + lb); moved = true;
        }
    }
    if (!moved) { double lo, hi, T = shear_at(rd, s, lo, hi); if (T == 0) return; sa = s + T * m_clamp(off + la, lo, hi); sb = s + T * m_clamp(off + lb, lo, hi); }
    Frame fa = route_frame(rd, sa), fb = route_frame(rd, sb);
    fa.p = fa.p + fa.r * off; fb.p = fb.p + fb.r * off; f = fa; g = fb;
}
// The bridge a place lies under (between its two abutments' lines): the span's number, or -1 on the bank.
static int span_under(const RouteData& rd, double s, V3 P) {
    for (int i = 0; i < rd.nspans && i < 256; i++) {
        if (rd.spans[i].kind != SPAN_BRIDGE) continue;
        const Abut& a = ABUTS[i][0]; const Abut& b = ABUTS[i][1];
        if (s < a.face - abut_reach(a) || s > b.face + abut_reach(b)) continue;
        if (abut_dist(a, P) < 0 && abut_dist(b, P) < 0) return i;
    }
    return -1;
}
// The abutment within whose reach a place lies, and how far behind its wall (d < 0: before it, under the bridge); or null.
static const Abut* abut_near(const RouteData& rd, double s, V3 P, double& d) {
    for (int i = 0; i < rd.nspans && i < 256; i++) {
        if (rd.spans[i].kind != SPAN_BRIDGE) continue;
        for (int e = 0; e < 2; e++) {
            const Abut& a = ABUTS[i][e];
            if (m_abs(s - a.face) > abut_reach(a) + a.hb + 1) continue;
            d = abut_dist(a, P);
            if (d < a.hb && d >= -a.hf) return &a;
        }
    }
    return nullptr;
}
// is the surveyed column k on the slope of the railway's own bank at this abutment?
static bool abut_banks(const RouteData& rd, const Abut& a, int k) { int half = rd.noffs / 2; return k >= half ? k - half < a.in[1] : half - 1 - k < a.in[0]; }
// The ground at one of the surveyed columns (k) of the strip: as surveyed, but about an abutment the bank's section and
// the street's are each carried up to the wall, wherever the first stands half a metre or more above the second there.
// (on, which: for a point on the wall's own line, taken as the bank's, +1, or as the street's, -1.)
static double bank_ground(const RouteData& rd, double s, V3 P, int k, const Abut* on = nullptr, int which = 0) {
    double d = which > 0 ? 0.0 : -1e-9; const Abut* a = on ? on : abut_near(rd, s, P, d);
    if (!a) return route_ground(rd, s, k);
    double sw = s - d * a->dir;                                                   // (where the wall's line lies, this far out from our track)
    if (!abut_banks(rd, *a, k)) return route_ground(rd, s, k);
    double B = route_ground(rd, sw + a->hb * a->dir, k), F = route_ground(rd, sw - a->hf * a->dir, k);
    if (B - F < 0.5) return route_ground(rd, s, k);
    return d >= 0 ? B : F;
}
// Under a bridge the survey often cannot see the ground: under a wide deck it shows the banks carried across, not the
// street (Howard Street's, under the four tracks and the station: 2.4 m under the rails where the street is 5.6 m down).
// The street is at the level at which it comes out either side. So under an ordinary span the ground under the tracks is
// no higher than the lowest of the surveyed columns out to 25 m either side along the row, which under a bridge lies
// along the street (on the slant where the street is); and no lower than 7.5 m under the rails, whatever lies beside.
static double bank_ground_at(const RouteData& rd, double s, V3 P, int k) { return bank_ground(rd, s, P, k); }
static double under_span_low(const RouteData& rd, int sp, double s, double lat, double rail) {
    if (rd.spans[sp].s1 - rd.spans[sp].s0 > LONG_SPAN) return 1e30;
    const Abut& a = ABUTS[sp][0]; const int half = rd.noffs / 2; const double widen = -route_left(rd, s) - TRACK_SPACING;
    double low = 1e30;
    for (int k = half - 3; k <= half + 2; k++) {
        if (k < 0 || k >= rd.noffs) continue;
        const double l = k < half ? rd.offs[k] - widen : rd.offs[k], sk = s + a.tan * (m_clamp(l, a.lo, a.hi) - m_clamp(lat, a.lo, a.hi));
        Frame fk = route_frame(rd, sk);
        low = m_min(low, bank_ground(rd, sk, fk.p + fk.r * l, k));
    }
    return m_max(low, rail - 7.5);
}
// The platforms of the line's stations (src/sim.cpp builds them from this list): where each lies, clear of every
// railway bridge. The stations stand just beyond their streets, and where the street passes under the line the
// platform as placed ran out over the bridge (Highmoor, Downey's, Zion, State Line, Oklahoma Avenue; Dodge Avenue's half
// over it): it begins BENCH_CLEAR beyond the abutment, a platform that is still called at cut short there, a closed
// one moved along whole.
// How far beyond an abutment on the slant the ground's rows still lie on the slant with it by more than BENCH_SHEAR
// (shear_at eases them back to square over 2.2 times the wall's reach and 5 m). A station's bench is laid in rows square
// to the track, so it keeps out of that stretch; under BENCH_SHEAR (2 cm along the track for each metre out) the two
// agree to within the width of a tie.
const double BENCH_SHEAR = 0.02;
static double shear_reach(const Abut& a) { const double t = m_abs(a.tan); return t <= BENCH_SHEAR ? 0 : (2.2 * (abut_reach(a) - 1) + 5) * (1 - BENCH_SHEAR / t); }
// (for src/sim.cpp) how near a railway bridge's abutment a platform comes (end 0: the near abutment, 1: the far one), and
// where that abutment's wall stands lat metres out from our track
double world_platform_clear(int span, int end) { return BENCH_CLEAR + shear_reach(ABUTS[span][end]); }
double world_abutment_at(const RouteData& rd, int span, int end, double lat) { return sweep_cross(rd, span, end, lat); }
static void plats_init(const RouteData& rd, const SceneData& sc) {
    NPLATS = 0; NHIGH_PLATS = 0;
    if (PLAT_SEC) el_free(PLAT_SEC);
    PLAT_NSEC = (int)(route_length(rd) / SECTION_LEN) + 1;
    PLAT_SEC = (short*)el_alloc(sizeof(short) * (usize)(PLAT_NSEC * PLAT_PER_SEC));
    for (int i = 0; i < PLAT_NSEC * PLAT_PER_SEC; i++) PLAT_SEC[i] = -1;
    for (int i = 0; i < sc.nstations && NPLATS + 2 <= 256; i++) {
        const SceneStation& st = sc.stations[i];
        double a, b, in, out, h; bool high = false;
        if (st.kind == STATION_HALT) { a = st.s - 70; b = st.s + 6; in = 1.9; out = 4.6; h = 0.22; }
        else if (st.kind == STATION_STOP || st.kind == STATION_LOCAL) { a = st.s - 95; b = st.s + 8; in = 1.9; out = 5.0; h = 0.22; }
        else if (st.kind == STATION_MAIN) { a = st.s - 115; b = st.s + 5; in = 1.9; out = 5.5; h = 0.22; }
        else if (st.kind == STATION_CUT) {
            // Ridge and Asbury in the cut: "short, dual side platforms which could accommodate no more than two or three 'L' cars",
            // one end under the street's viaduct and the other under the station house, which stood over the tracks beside
            // it: east of Ridge Avenue, west of Asbury Avenue (chicago-l.org). 42 m here (they were 76 m, centred on the bridge);
            // the line runs west there, so east is back towards Howard Street.
            bool west = false; for (const char *n = st.name, *m = "Asbury"; n && *n && *m && *n == *m; n++, m++) west = !m[1];
            a = west ? st.s - 8 : st.s - 34; b = a + 42; in = 1.65; out = 4.4; h = 1.05; high = true;
        }
        else if (st.kind == STATION_GRADE) { a = st.s + 14; b = a + 76; in = 1.65; out = 4.4; h = 1.05; high = true; }
        else continue;
        // (29 December 2026) A station with a record (data/stations_1950.json; src/scene.h): each platform from where to where the
        // period air photograph has it, the east one and the west one each for itself (a staggered halt's lie either side of its
        // street), as short as it was (the Wisconsin halts' were 13 to 20 m); its section as its kind's.
        const bool rec = station_recorded(st);
        for (int side = 1; side >= -1; side -= 2) {
            double pa = a, pb = b;
            if (rec) { const StationSpan& sp = side > 0 ? st.east : st.west; if (sp.b <= sp.a) continue; pa = sp.a; pb = sp.b; }
            for (int pass = 0; pass < 2; pass++)
                for (int k = 0; k < rd.nspans && k < 256; k++) {
                    if (rd.spans[k].kind != SPAN_BRIDGE || rd.spans[k].s1 - rd.spans[k].s0 > 400) continue;
                    // (BENCH_CLEAR beyond the wall where it crosses our track; and where the bridge stands on the slant, beyond the
                    // stretch over which the ground's rows lie on the slant with it: a bench's rows are square to the track)
                    const double A = ABUTS[k][0].face - BENCH_CLEAR - shear_reach(ABUTS[k][0]), B = ABUTS[k][1].face + BENCH_CLEAR + shear_reach(ABUTS[k][1]);
                    if (pb <= A || pa >= B) continue;
                    const bool south = (A + B) / 2 < (pa + pb) / 2;                 // the bridge lies at the platform's south end
                    if (high) { const double d = south ? B - pa : A - pb; pa += d; pb += d; }
                    else if (south) pa = B; else pb = A;
                }
            // (a recorded platform keeps clear of a side track too: where the middle of one comes within 1.45 m of its edge by the
            // track, or passes through it, that end is drawn back 2.5 m at a time. The side tracks were laid when the stations stood
            // elsewhere; this holds until they are laid again.)
            if (rec) for (int e = 0; e < 2; e++)
                for (int step = 0; step < 16 && pb - pa > 8; step++) {
                    const double se = e ? pb - 1.0 : pa + 1.0; const Frame f = route_frame(rd, se); bool foul = false;
                    for (int k = 0; k < NBRANCH_RAILS && !foul; k++) {
                        const SceneRail& q = BRANCH_RAILS[k]; const double dx = q.x - f.p.x, dz = q.z - f.p.z;
                        if (dx * dx + dz * dz > 20 * 20 || !rail_here(k) || m_abs(q.y - f.p.y) > 2.5) continue;
                        const double al = dx * f.t.x + dz * f.t.z, lat = dx * f.r.x + dz * f.r.z, l = side > 0 ? lat : -TRACK_SPACING - lat;      // (how far outside the platform's own track)
                        if (m_abs(al) < 6.0 && l > in - 1.45 && l < out + 1.45) foul = true;
                    }
                    if (!foul) break;
                    if (e) pb -= 2.5; else pa += 2.5;
                }
            if (pb - pa < (rec ? 6 : 20)) continue;
            StationPlat& p = PLATS[NPLATS];
            p.station = i; p.side = side; p.s0 = pa; p.s1 = pb; p.h = h; p.high = high;
            p.in = side > 0 ? in : -TRACK_SPACING - in; p.out = side > 0 ? out : -TRACK_SPACING - out;
            double k[4]; bench_knots(p, k);
            for (int sec = (int)((k[0] - 10) / SECTION_LEN); sec <= (int)((k[3] + 10) / SECTION_LEN); sec++) {
                if (sec < 0 || sec >= PLAT_NSEC) continue;
                for (int q = 0; q < PLAT_PER_SEC; q++) if (PLAT_SEC[sec * PLAT_PER_SEC + q] < 0) { PLAT_SEC[sec * PLAT_PER_SEC + q] = (short)NPLATS; break; }
            }
            NPLATS++;
        }
    }
}
static double strip_col_height(const RouteData& rd, const Frame& f, double s, double lat, int src) {
    V3 P = f.p + f.r * lat;
    if (src == COL_GRID) return grid_height(rd, P.x, P.z) + 0.12;
    if (src >= 0) return bank_ground(rd, s, P, src);
    if (src == COL_NAT_L || src == COL_NAT_R) { NatProf np; nat_profile(rd, s, src == COL_NAT_R ? 1 : -1, np); return nat_at(np, m_abs(lat)); }
    int half = rd.noffs / 2, sp = span_under(rd, s, P);
    if (sp < 0) return f.p.y - form_drop(s);
    double gl = bank_ground(rd, s, P, half - 1), gr = bank_ground(rd, s, P, half);
    double t = m_clamp((lat - form_l(rd, s)) / (FORM_R - form_l(rd, s)), 0, 1);
    return m_min(gl + (gr - gl) * t, under_span_low(rd, sp, s, lat, f.p.y));
}
// About a bridge whose abutments stand on the slant the rows of the strip lie on the slant with them: the row through
// the place sp on our centre line has its point l metres out at sp + shear * (l held between lo and hi). Between the
// abutments it is theirs; beyond them it eases back to square over a little more than twice its greatest reach, so that
// rows never cross (two bridges' shears may meet between them).
static double shear_at(const RouteData& rd, double sp, double& lo, double& hi) {
    double T = 0; lo = -24; hi = 24;
    for (int i = 0; i < rd.nspans && i < 256; i++) {
        if (rd.spans[i].kind != SPAN_BRIDGE) continue;
        const Abut& a = ABUTS[i][0]; const Abut& b = ABUTS[i][1];
        if (a.tan == 0 && b.tan == 0) continue;
        double Da = 2.2 * (abut_reach(a) - 1) + 5, Db = 2.2 * (abut_reach(b) - 1) + 5;      // (shear_reach, by which the stations' benches keep clear)
        if (sp < a.face - Da || sp > b.face + Db) continue;
        double k = sp < a.face ? a.tan * (1 - (a.face - sp) / Da) : sp > b.face ? b.tan * (1 - (sp - b.face) / Db) : a.tan + (b.tan - a.tan) * (sp - a.face) / m_max(1e-6, b.face - a.face);
        if (m_abs(k) > m_abs(T) || T == 0) { lo = a.lo; hi = a.hi; }
        T += k;
    }
    return T;
}
static double strip_height(const RouteData& rd, double s, double lat) {
    double l[32]; int src[32];
    int n = strip_cols(rd, s, l, src);
    double lo, hi, T = shear_at(rd, s, lo, hi), sp = s;
    if (T != 0) { sp = s - T * m_clamp(lat, lo, hi); T = shear_at(rd, sp, lo, hi); sp = s - T * m_clamp(lat, lo, hi); T = shear_at(rd, sp, lo, hi); }
    Frame f = route_frame(rd, s);
    // (under the tracks the ground is the formation's, or under a bridge the street's, by where the place itself lies:
    // not sloped between the formation's two edges where an abutment on the slant passes between them)
    if (lat >= form_l(rd, s) && lat <= FORM_R) return strip_col_height(rd, f, s, lat, COL_FORM_R);
    for (int i = 0; i + 1 < n; i++)
        if ((lat <= l[i + 1] && l[i + 1] > l[i]) || i == n - 2) {      // (not between two columns at one place: a bench's, where there is none)
            double sa = sp + T * m_clamp(l[i], lo, hi), sb = sp + T * m_clamp(l[i + 1], lo, hi);
            double a = strip_col_height(rd, T != 0 ? route_frame(rd, sa) : f, sa, l[i], src[i]), b = strip_col_height(rd, T != 0 ? route_frame(rd, sb) : f, sb, l[i + 1], src[i + 1]);
            return a + (b - a) * m_clamp((lat - l[i]) / (l[i + 1] - l[i]), 0, 1);
        }
    return f.p.y;
}
static double strip_end(const RouteData& rd) { return ((int)(route_length(rd) / SECTION_LEN) + 1) * SECTION_LEN; }

// The North Shore's Harrison Street yard in Milwaukee (its tracks flag 262144, tools/harrison_yard.py) was graded flat: its
// tracks lie on one plane, which today's ground (a school's playing field since 2017) stands as much as a metre above in
// places. Within 50 m of the yard's tracks the ground is taken down to the yard's bed: to 0.6 m under the rails of the yard
// tracks near a place (weighted by nearness), out to 14 m from the nearest track, then back up at about 1 in 2.5; never up. Everything that asks
// for the ground (the strip, the distant tiles, poles, trees, the shop) sees the same; inside the yard it is cinders.
struct YardSeg { float ax, az, ay, bx, bz, by; };
static Vec<YardSeg> YSEG; static const SceneRail* YSEG_OF = nullptr; static double YX0, YX1, YZ0, YZ1;
static bool RAILS_AWAY = false;                                  // the list of side tracks is put aside for another line's railway (rails_near): the ground goes on being the list in use's
static void yard_segs() {
    if (RAILS_AWAY || YSEG_OF == BRANCH_RAILS) return;
    YSEG_OF = BRANCH_RAILS; YSEG.n = 0; YX0 = YZ0 = 1e30; YX1 = YZ1 = -1e30;
    for (int i = 0; i < NBRANCH_RAILS; i++) {
        const SceneRail& p = BRANCH_RAILS[i];
        if (!(p.kind & 262144) || p.next < 0) continue;
        const SceneRail& q = BRANCH_RAILS[p.next];
        YSEG.push(YardSeg{p.x, p.z, p.y, q.x, q.z, q.y});
        YX0 = m_min(YX0, (double)m_min(p.x, q.x)); YX1 = m_max(YX1, (double)m_max(p.x, q.x)); YZ0 = m_min(YZ0, (double)m_min(p.z, q.z)); YZ1 = m_max(YZ1, (double)m_max(p.z, q.z));
    }
}
// the yard's bed under (x, z), and how far the place is from the nearest of its tracks (1e9: none near)
static double yard_bed(double x, double z, double& dmin) {
    yard_segs(); dmin = 1e9;
    if (!YSEG.n || x < YX0 - 30 || x > YX1 + 30 || z < YZ0 - 30 || z > YZ1 + 30) return 0;
    double d[512]; double yv[512]; int n = YSEG.n < 512 ? YSEG.n : 512;
    for (int i = 0; i < n; i++) {
        const YardSeg& g = YSEG[i];
        double dx = g.bx - g.ax, dz = g.bz - g.az, l2 = dx * dx + dz * dz, u = l2 > 1e-9 ? m_clamp(((x - g.ax) * dx + (z - g.az) * dz) / l2, 0, 1) : 0;
        double ex = g.ax + dx * u - x, ez = g.az + dz * u - z;
        d[i] = m_sqrt(ex * ex + ez * ez); yv[i] = g.ay + (g.by - g.ay) * u; dmin = m_min(dmin, d[i]);
    }
    double sw = 0, sy = 0;
    for (int i = 0; i < n; i++) if (d[i] < dmin + 4.0) { double wgt = 1.0 / ((d[i] + 1.0) * (d[i] + 1.0)); sw += wgt; sy += yv[i] * wgt; }
    return sy / sw - 0.60;
}
// ---- A freight yard graded level (flag YARD_GRADED on its tracks: tools/freight_tracks.py; Pettibone Yard, North Chicago) ----
// Under such a yard the ground is the yard's own: within GRADE_IN of the middle of one of its tracks it is brought to the bed
// under their rails, cut OR filled (today's ground has a basin 9 m deep where Pettibone's class tracks lay, and everything
// else here only ever cuts the ground down to a side track), and from there it eases to the ground as it is by GRADE_OUT.
// It acts for tracks that carry the flag and for no others, and beside any other track it gives way: within GRADE_KEEP of
// the middle of one of the line's own tracks, or of a side track without the flag, the ground is that track's, to the
// millimetre as it was, and the yard's eases to it over the next GRADE_EASE. With no flagged track on the line in use it
// does nothing at all. One yard is meant (the flagged tracks' own bounds, indexed in cells): were flagged tracks ever
// scattered over more than GRADE_MAX_AREA the rule stands down rather than hold a table that size.
const int YARD_GRADED = 8388608;
const double GRADE_IN = 9.0, GRADE_OUT = 30.0, GRADE_KEEP = 3.5, GRADE_EASE = 5.5, GRADE_CELL = 20.0, GRADE_MAX_AREA = 6.0e6;
static YardSeg* GSEG = nullptr; static int* GFIRST = nullptr; static int* GLIST = nullptr;      // the segments (the flagged ones first), and for each cell those that can reach into it
static int GNSEG = 0, GNGRADED = 0, GNX = 0, GNZ = 0, GRADE_N = -1; static double GX0 = 0, GZ0 = 0;
static const SceneRail* GRADE_OF = nullptr; static const short* GRADE_SEC = nullptr;
static void grade_index() {
    if (RAILS_AWAY || (GRADE_OF == BRANCH_RAILS && GRADE_N == NBRANCH_RAILS && GRADE_SEC == BRANCH_SEC)) return;
    GRADE_OF = BRANCH_RAILS; GRADE_N = NBRANCH_RAILS; GRADE_SEC = BRANCH_SEC;
    if (GSEG) el_free(GSEG); if (GFIRST) el_free(GFIRST); if (GLIST) el_free(GLIST);
    GSEG = nullptr; GFIRST = GLIST = nullptr; GNSEG = GNGRADED = GNX = GNZ = 0;
    double x0 = 1e30, z0 = 1e30, x1 = -1e30, z1 = -1e30; int ng = 0;
    for (int i = 0; i < NBRANCH_RAILS; i++) {
        const SceneRail& p = BRANCH_RAILS[i];
        if (!(p.kind & YARD_GRADED) || p.next < 0 || !rail_here(i) || (p.kind & 8192)) continue;
        const SceneRail& q = BRANCH_RAILS[p.next]; ng++;
        x0 = m_min(x0, (double)m_min(p.x, q.x)); x1 = m_max(x1, (double)m_max(p.x, q.x)); z0 = m_min(z0, (double)m_min(p.z, q.z)); z1 = m_max(z1, (double)m_max(p.z, q.z));
    }
    if (!ng) return;
    x0 -= GRADE_OUT; z0 -= GRADE_OUT; x1 += GRADE_OUT; z1 += GRADE_OUT;
    if ((x1 - x0) * (z1 - z0) > GRADE_MAX_AREA) return;
    // the flagged pieces, then every other piece of side track drawn within the same bounds (the yard gives way beside those)
    int nall = 0;
    for (int pass = 0; pass < 2; pass++) {
        int n = 0;
        for (int fl = 1; fl >= 0; fl--)
            for (int i = 0; i < NBRANCH_RAILS; i++) {
                const SceneRail& p = BRANCH_RAILS[i];
                if (((p.kind & YARD_GRADED) != 0) != (fl != 0) || p.next < 0 || !rail_here(i) || (p.kind & 8192)) continue;
                const SceneRail& q = BRANCH_RAILS[p.next];
                if (m_max(p.x, q.x) < x0 || m_min(p.x, q.x) > x1 || m_max(p.z, q.z) < z0 || m_min(p.z, q.z) > z1) continue;
                if (pass) GSEG[n] = YardSeg{p.x, p.z, p.y, q.x, q.z, q.y};
                n++;
            }
        if (!pass) { nall = n; GSEG = (YardSeg*)el_alloc(sizeof(YardSeg) * (usize)(n + 1)); }
    }
    GNX = (int)((x1 - x0) / GRADE_CELL) + 1; GNZ = (int)((z1 - z0) / GRADE_CELL) + 1; GX0 = x0; GZ0 = z0;
    const int nc = GNX * GNZ;
    GFIRST = (int*)el_alloc(sizeof(int) * (usize)(nc + 1)); int* cur = (int*)el_alloc(sizeof(int) * (usize)(nc + 1));
    for (int c = 0; c <= nc; c++) GFIRST[c] = 0;
    for (int pass = 0; pass < 2; pass++) {                              // first how many pieces reach into each cell, then which
        for (int k = 0; k < nall; k++) {
            const YardSeg& g = GSEG[k]; const double r = k < ng ? GRADE_OUT : GRADE_KEEP + GRADE_EASE;
            const int i0 = (int)m_clamp(m_floor((m_min(g.ax, g.bx) - r - x0) / GRADE_CELL), 0, GNX - 1), i1 = (int)m_clamp(m_floor((m_max(g.ax, g.bx) + r - x0) / GRADE_CELL), 0, GNX - 1);
            const int j0 = (int)m_clamp(m_floor((m_min(g.az, g.bz) - r - z0) / GRADE_CELL), 0, GNZ - 1), j1 = (int)m_clamp(m_floor((m_max(g.az, g.bz) + r - z0) / GRADE_CELL), 0, GNZ - 1);
            for (int j = j0; j <= j1; j++) for (int i = i0; i <= i1; i++) { if (pass) GLIST[cur[j * GNX + i]++] = k; else GFIRST[j * GNX + i + 1]++; }
        }
        if (!pass) {
            for (int c = 0; c < nc; c++) GFIRST[c + 1] += GFIRST[c];      // (each cell's first place in the list; the last entry is the list's length)
            for (int c = 0; c < nc; c++) cur[c] = GFIRST[c];
            GLIST = (int*)el_alloc(sizeof(int) * (usize)(GFIRST[nc] + 1));
        }
    }
    el_free(cur);
    GNSEG = nall; GNGRADED = ng;
}
static double yard_grade(double x, double z, double y) {
    grade_index();
    if (!GNGRADED) return y;
    const int ci = (int)m_floor((x - GX0) / GRADE_CELL), cj = (int)m_floor((z - GZ0) / GRADE_CELL);
    if (ci < 0 || cj < 0 || ci >= GNX || cj >= GNZ) return y;
    const int a = GFIRST[cj * GNX + ci], b = GFIRST[cj * GNX + ci + 1];
    double dg = 1e9, du = 1e9;
    for (int e = a; e < b; e++) {
        const YardSeg& g = GSEG[GLIST[e]];
        const double dx = g.bx - g.ax, dz = g.bz - g.az, l2 = dx * dx + dz * dz, u = l2 > 1e-9 ? m_clamp(((x - g.ax) * dx + (z - g.az) * dz) / l2, 0, 1) : 0;
        const double ex = g.ax + dx * u - x, ez = g.az + dz * u - z, d = m_sqrt(ex * ex + ez * ez);
        if (GLIST[e] < GNGRADED) dg = m_min(dg, d); else du = m_min(du, d);
    }
    if (dg >= GRADE_OUT || du <= GRADE_KEEP) return y;
    double s, lat; const RouteData& rd = line_route(); route_locate(rd, x, z, s, lat);
    const double left = route_left(rd, s), dr = s < 0 || s > route_length(rd) ? 1e9 : lat > 0 ? lat : lat < left ? left - lat : 0;
    if (dr <= GRADE_KEEP) return y;
    double sw = 0, sy = 0;                                             // the bed: the rails of the yard's tracks nearest the place, by nearness
    for (int e = a; e < b; e++) {
        if (GLIST[e] >= GNGRADED) continue;
        const YardSeg& g = GSEG[GLIST[e]];
        const double dx = g.bx - g.ax, dz = g.bz - g.az, l2 = dx * dx + dz * dz, u = l2 > 1e-9 ? m_clamp(((x - g.ax) * dx + (z - g.az) * dz) / l2, 0, 1) : 0;
        const double ex = g.ax + dx * u - x, ez = g.az + dz * u - z, d = m_sqrt(ex * ex + ez * ez);
        if (d < dg + 4.0) { const double wgt = 1.0 / ((d + 1.0) * (d + 1.0)); sw += wgt; sy += (g.ay + (g.by - g.ay) * u) * wgt; }
    }
    auto ease = [](double t) { t = m_clamp(t, 0, 1); return t * t * (3 - 2 * t); };
    const double w = (1 - ease((dg - GRADE_IN) / (GRADE_OUT - GRADE_IN))) * ease((du - GRADE_KEEP) / GRADE_EASE) * ease((dr - GRADE_KEEP) / GRADE_EASE);
    return y + (sy / sw - 0.60 - y) * w;
}
// ---- The ground never stands above a track laid at a height of its own (flag TRACK_LEVELLED: tools/freight_tracks.py) ----
// The tracks laid for the freight yards and interchanges are drawn at the rail heights they are given, whatever the ground
// does (their join weight is 15 from end to end), and nothing brought the ground to them but at Pettibone's class tracks
// (yard_grade): where the model's ground stood higher they lay in it to the ties, or under it (the Chicago & North
// Western's main at Oakton Street for 900 m, by up to a metre). Within CUT_IN of the middle of such a track the ground is
// cut down to the bed under its rails, rising from there at CUT_SLOPE, and by CUT_OUT it is the ground as it was. It only
// ever cuts: a track that stands above the ground has its bank (run_out), and nothing under a bridge is filled. It gives
// way beside the line's own tracks and beside every other side track as yard_grade does. (Pettibone's graded tracks are
// levelled tracks too: where yard_grade's floor gives way beside a track without its flag, this cuts it down to both.)
// The pieces are indexed by cell, the cells kept in a sorted list (they are scattered along the
// whole line, so no table over their bounds).
const int TRACK_LEVELLED = 16777216;
const double CUT_IN = 14.0, CUT_SLOPE = 0.10, CUT_FADE = 40.0, CUT_OUT = 60.0, CUT_CELL = 40.0, CUT_OWN = 1.6;
// ---- Another railroad's track that passes under our line or beside it lies on a bed of its own grade ----
// A track taken from today's map (tools/build_branches.py) is given an even grade, the ground's own level smoothed along
// it, and was then drawn no lower than 0.40 m over the ground as it is asked for at each of its points (branch_height):
// wherever a point of the ground stood higher than the grade allowed for, the rails rode up over it and down again, 0.2 to
// 0.3 m in a rail length under our bridge at 90.47 mi in Milwaukee. A railroad cuts through such a rise. So, within
// PLAIN_NEAR of our own tracks, the ground is cut down to the bed of every such track (PLAIN_DROP under its rails as
// given), level for PLAIN_IN either side of its middle and rising from there at PLAIN_SLOPE, and the rails keep their
// grade; from PLAIN_NEAR out to PLAIN_FAR the cut eases off and beyond it everything is as it was (the wide ground's
// points stand 25 m apart and could not follow a cut). It only cuts, as track_cut does, and only a rise of up to
// PLAIN_DEEP: against a higher one the track rides up as before (no rule here digs a deep trench for a track away from
// ours: gather_cuts). At the middle of one of our own tracks it gives way as track_cut does, but not under a bridge of
// ours, where our bed is not on the ground: there the ground is the track's that passes beneath.
// Which tracks: those drawn by branch_height's rule of "never in the ground" and no other. Not a track on steel (1), a yard
// track that lies on the ground as it is (4), a walled fill (1024, 2048), an open cut or a tunnel (4096, 8192), a track
// laid at heights of its own (TRACK_LEVELLED, above), nor one whose height is wholly given (weight 15).
// (another railroad's track on the ground: none of the kinds above, nor one of the North Shore's own other lines, 16384, nor a
// line's own track seen from the other line)
static inline bool rail_other(const SceneRail& p) { return !(p.kind & (1 | 4 | 1024 | 2048 | 4096 | 8192 | 16384 | 262144 | 524288 | 1048576 | TRACK_LEVELLED)); }
const int BED_GRADED = 268435456;                                // (a yard's track whose ground is brought to it in pieces, out on the wide ground: below)
// a track laid for a freight yard at a level of its own: its bed ends square, and blends into what lies beside it
static inline bool rail_level(const SceneRail& p) { return (p.kind & TRACK_LEVELLED) || (p.kind & (BED_GRADED | 4)) == (BED_GRADED | 4); }
const double PLAIN_IN = 4.0, PLAIN_SLOPE = 1 / 1.5, PLAIN_DROP = 0.45, PLAIN_FADE = 12.0, PLAIN_OUT = 16.0, PLAIN_NEAR = 60.0, PLAIN_FAR = 90.0, PLAIN_DEEP = 1.5;
// Farther out the wide ground's points, 25 m apart, caught a railroad's cutting at one place and missed it at the next, and its rails rode up over the land and down again (east of our bridge at 90.47 mi in Milwaukee by 6 m in 60 m; the
// owner, 31 December 2026: "tracks going off to east under our tracks do not have level bed"). The tracks that lie so (RAIL_DUG, a side track's kind: tools/rail_beds.py finds them, 50 m and more from our line) have a cutting of their own
// in it: level for DUG_IN either side of the rails' middle, its sides rising at PLAIN_SLOPE until they meet the land, and nothing beyond that is touched. A tile of the wide ground lays the squares it runs through in smaller pieces
// (build_tile), and so does the strip beside our line (StripDug; the owner, 1 January 2027: "near northfield the ground cuts through the c&nw track"). The streets do not know of it (Undug): every one that crosses such a track goes over it on a bridge, from bank to bank, and the ground is the land's for them as before.
const int RAIL_DUG = 134217728; const double DUG_IN = 5.0, DUG_OUT = 24.0;
static int CNDUG = 0; static bool DUG_OFF = false;
struct Undug { bool was; explicit Undug(bool off = true) : was(DUG_OFF) { DUG_OFF = off; } ~Undug() { DUG_OFF = was; } };      // (false: with the cuttings again, inside one of these)
// ---- A yard out on the wide ground, brought level in pieces (flag BED_GRADED, tools/freight_tracks.py: "bed"; the Chicago & North Western's Chase Yard, Milwaukee, 90.5 mi) ----
// yard_grade brings the ground's own points to a yard, and those stand 25 m apart out there: between the last of them on the yard's floor and the first on the land the ground ran up over the outer tracks. So, as a cutting is
// (RAIL_DUG), such a yard is laid within the squares, in the same pieces of 2.5 m: under every track that has the flag, and for BED_IN to either side, the ground is its bed, BED_DROP under the rails, cut or filled. Where the
// land lies lower the floor ends there in a bank at BED_SIDE; where it stands higher the floor goes on to BED_CUT, so that the pieces the cinders beside the track lie on are level all over, and then up in an even S, six metres
// out for each one up. Between two of the tracks up to BED_GAP apart (less and less of it to BED_GAP_TO) there is no hollow, whatever the land does: the floor goes on from the one to the other. Beside our own line the ground is
// ours, bank and bridges and all: nothing of this nearer than BED_OURS, where the strip's close columns end, all of it from BED_WHOLE on. The streets do not know of it (Undug), nor do the points of the ground's own table.
const double BED_IN = 5.0, BED_CUT = 8.7, BED_OUT = 30.0, BED_DROP = 0.60, BED_SIDE = 1 / 1.5, BED_BLEND_IN = 12.0, BED_GAP = 24.0, BED_GAP_TO = BED_OUT + BED_IN, BED_OURS = 25.0, BED_WHOLE = 31.0;
bool WORLD_BED_OLD = false;                                      // (for the tools: other railroads' tracks and their beds as they were drawn up to 0.3.13)
static Vec<YardSeg> CSEG; static int CNLEV = 0, CNPLAIN = 0, CNBED = 0; static Vec<u32> CKEY; static Vec<int> CFIRST, CLIST;      // the pieces: the levelled ones, then the plain ones near our line, then those in a cutting far from it (to CNDUG), then those of a yard brought level in pieces (to CNBED), then what else lies beside them
static const SceneRail* CUT_OF = nullptr; static int CUT_N = -1, CUT_GEN = -1; static const short* CUT_SEC = nullptr;
static inline u32 cut_key(double x, double z) { return (u32)((int)m_floor(x / CUT_CELL) + 32768) * 65536u + (u32)((int)m_floor(z / CUT_CELL) + 32768); }
static int cut_cell(u32 key) {
    int lo = 0, hi = CKEY.n - 1;
    while (lo <= hi) { const int mid = (lo + hi) >> 1; if (CKEY[mid] == key) return mid; if (CKEY[mid] < key) lo = mid + 1; else hi = mid - 1; }
    return -1;
}
// how far a place lies outside our own tracks (0: between the outermost of them; 1e9: beyond the line's ends)
static double beside_ours(const RouteData& rd, double s, double lat) { const double left = route_left(rd, s); return s < 0 || s > route_length(rd) ? 1e9 : lat > 0 ? lat : lat < left ? left - lat : 0; }
static void cut_index() {
    if (RAILS_AWAY || (CUT_OF == BRANCH_RAILS && CUT_N == NBRANCH_RAILS && CUT_SEC == BRANCH_SEC && CUT_GEN == LINE_GEN)) return;
    CUT_OF = BRANCH_RAILS; CUT_N = NBRANCH_RAILS; CUT_SEC = BRANCH_SEC; CUT_GEN = LINE_GEN;
    CSEG.n = 0; CKEY.n = 0; CFIRST.n = 0; CLIST.n = 0; CNLEV = CNPLAIN = CNDUG = CNBED = 0;
    auto levelled = [](const SceneRail& p) { return (p.kind & TRACK_LEVELLED) && !(p.kind & (1 | 4096 | 8192)); };
    auto plain = [](const SceneRail& p) { return rail_other(p) && ((p.kind >> 3) & 15) < 15; };
    for (int i = 0; i < NBRANCH_RAILS; i++) {
        const SceneRail& p = BRANCH_RAILS[i];
        if (!levelled(p) || p.next < 0 || !rail_here(i)) continue;
        const SceneRail& q = BRANCH_RAILS[p.next]; CSEG.push(YardSeg{p.x, p.z, p.y, q.x, q.z, q.y});
    }
    CNLEV = CSEG.n;
    // the plain pieces that come within reach of our line (a piece is filed under the section nearest it: first by that
    // section's middle, then by where it lies)
    const RouteData& rd = line_route(); const int nsec = (int)(route_length(rd) / SECTION_LEN) + 1; const double reach = PLAIN_FAR + PLAIN_OUT;
    unsigned char* isPlain = (unsigned char*)el_alloc((usize)(NBRANCH_RAILS + 1)); memset((void*)isPlain, 0, (usize)(NBRANCH_RAILS + 1));
    for (int i = 0; i < NBRANCH_RAILS; i++) {
        const SceneRail& p = BRANCH_RAILS[i]; const int sec = rail_sec(i);
        if (!plain(p) || p.next < 0 || sec < 0 || sec >= nsec) continue;
        const SceneRail& q = BRANCH_RAILS[p.next]; const V3 mid = route_frame(rd, m_min((sec + 0.5) * SECTION_LEN, route_length(rd))).p; const double far = SECTION_LEN + reach + 60;
        if ((p.x - mid.x) * (p.x - mid.x) + (p.z - mid.z) * (p.z - mid.z) > far * far) continue;
        double s0, l0, s1, l1; route_locate(rd, p.x, p.z, s0, l0); route_locate(rd, q.x, q.z, s1, l1);
        if (m_min(beside_ours(rd, s0, l0), beside_ours(rd, s1, l1)) > reach) continue;
        isPlain[i] = 1; CSEG.push(YardSeg{p.x, p.z, p.y, q.x, q.z, q.y});
    }
    CNPLAIN = CSEG.n;
    for (int i = 0; i < NBRANCH_RAILS; i++) {
        const SceneRail& p = BRANCH_RAILS[i]; if (!(p.kind & RAIL_DUG) || p.next < 0 || !rail_here(i)) continue;
        const SceneRail& q = BRANCH_RAILS[p.next]; isPlain[i] = 1; CSEG.push(YardSeg{p.x, p.z, p.y, q.x, q.z, q.y});
    }
    CNDUG = CSEG.n;
    // (a yard's tracks are long and straight: what lies in one line, to a hand's breadth in plan and 15 mm in height, is one piece, up to 120 m of it)
    auto bedded = [](int i) { return i >= 0 && (BRANCH_RAILS[i].kind & BED_GRADED) && BRANCH_RAILS[i].next >= 0 && rail_here(i); };
    for (int i = 0; i < NBRANCH_RAILS; i++) {
        if (!bedded(i) || isPlain[i]) continue;
        const SceneRail& p = BRANCH_RAILS[i]; int e = p.next; isPlain[i] = 1;
        for (; bedded(e) && !isPlain[e]; isPlain[e] = 1, e = BRANCH_RAILS[e].next) {
            const SceneRail& q = BRANCH_RAILS[BRANCH_RAILS[e].next]; const double dx = q.x - p.x, dz = q.z - p.z, l = m_sqrt(dx * dx + dz * dz); bool line = l > 1e-3 && l <= 120;
            for (int k = p.next; line && k != BRANCH_RAILS[e].next; k = BRANCH_RAILS[k].next) { const SceneRail& m = BRANCH_RAILS[k]; const double u = ((m.x - p.x) * dx + (m.z - p.z) * dz) / (l * l); line = m_abs((m.x - p.x) * dz - (m.z - p.z) * dx) < 0.12 * l && m_abs(p.y + (q.y - p.y) * u - m.y) < 0.015; }
            if (!line) break;
        }
        const SceneRail& q = BRANCH_RAILS[e]; CSEG.push(YardSeg{p.x, p.z, p.y, q.x, q.z, q.y});
    }
    CNBED = CSEG.n;
    if (!CNBED) { el_free(isPlain); return; }
    auto cells = [&](const YardSeg& g, double r, auto&& f) {
        const int i0 = (int)m_floor((m_min(g.ax, g.bx) - r) / CUT_CELL), i1 = (int)m_floor((m_max(g.ax, g.bx) + r) / CUT_CELL);
        const int j0 = (int)m_floor((m_min(g.az, g.bz) - r) / CUT_CELL), j1 = (int)m_floor((m_max(g.az, g.bz) + r) / CUT_CELL);
        for (int j = j0; j <= j1; j++) for (int i = i0; i <= i1; i++) f((u32)(i + 32768) * 65536u + (u32)(j + 32768));
    };
    auto reachOf = [&](int k) { return k < CNLEV ? CUT_OUT : k < CNPLAIN ? PLAIN_OUT : k < CNDUG ? DUG_OUT : k < CNBED ? BED_OUT : GRADE_KEEP + GRADE_EASE; };
    for (int k = 0; k < CNBED; k++) cells(CSEG[k], reachOf(k), [&](u32 key) { CKEY.push(key); });
    for (int gap = CKEY.n / 2; gap > 0; gap /= 2)                      // (sorted, then each cell once)
        for (int i = gap; i < CKEY.n; i++) { const u32 v = CKEY[i]; int j = i; for (; j >= gap && CKEY[j - gap] > v; j -= gap) CKEY[j] = CKEY[j - gap]; CKEY[j] = v; }
    int nc = 0; for (int i = 0; i < CKEY.n; i++) if (!nc || CKEY[i] != CKEY[nc - 1]) CKEY[nc++] = CKEY[i];
    CKEY.n = nc;
    // every other piece of side track that comes within reach of one of those cells: the levelled tracks' cut gives way beside it
    for (int i = 0; i < NBRANCH_RAILS; i++) {
        const SceneRail& p = BRANCH_RAILS[i];
        if (levelled(p) || isPlain[i] || p.next < 0 || !rail_here(i) || (p.kind & 8192)) continue;
        const SceneRail& q = BRANCH_RAILS[p.next]; const YardSeg g{p.x, p.z, p.y, q.x, q.z, q.y}; bool near = false;
        cells(g, GRADE_KEEP + GRADE_EASE, [&](u32 key) { if (!near && cut_cell(key) >= 0) near = true; });
        if (near) CSEG.push(g);
    }
    el_free(isPlain);
    for (int c = 0; c <= nc; c++) CFIRST.push(0);
    Vec<int> cur;
    for (int pass = 0; pass < 2; pass++) {                              // first how many pieces reach into each cell, then which
        for (int k = 0; k < CSEG.n; k++)
            cells(CSEG[k], reachOf(k), [&](u32 key) { const int c = cut_cell(key); if (c < 0) return; if (pass) CLIST[cur[c]++] = k; else CFIRST[c + 1]++; });
        if (!pass) {
            for (int c = 0; c < nc; c++) CFIRST[c + 1] += CFIRST[c];
            for (int c = 0; c < nc; c++) cur.push(CFIRST[c]);
            for (int e = 0; e < CFIRST[nc]; e++) CLIST.push(0);
        }
    }
    cur.release();
}
const double BED_NEAR = 4.0;                                     // (the bed under a place is the height of the tracks nearest it, those up to so much farther off than the nearest, by their nearness)
static inline double bed_weight(double d) { return 1.0 / ((d + 1.0) * (d + 1.0)); }
static inline double dug_bed(double rails, double d) { return rails - PLAIN_DROP + m_max(0.0, d - DUG_IN) * PLAIN_SLOPE; }      // (how high the ground may stand, d from the middle of a track in a cutting)
// The tracks in a cutting (RAIL_DUG) about a place: how far off the nearest is, and the rails' level there, of those nearest it by their nearness (bed_weight). False: none within `far`, or the lowest of them stands so high that
// the land at `y` lies under its bed anyway (y 1e9: that is not asked).
static bool dug_rails(double x, double z, double far, double y, double& d0, double& rails) {
    cut_index(); const int c = CNDUG > CNPLAIN && !WORLD_BED_OLD ? cut_cell(cut_key(x, z)) : -1; if (c < 0) return false;
    auto each = [&](auto&& f) {
        for (int e = CFIRST[c]; e < CFIRST[c + 1]; e++) {
            const int k = CLIST[e]; if (k < CNPLAIN || k >= CNDUG) continue;
            const YardSeg& g = CSEG[k]; const double dx = g.bx - g.ax, dz = g.bz - g.az, l2 = dx * dx + dz * dz, u = l2 > 1e-9 ? m_clamp(((x - g.ax) * dx + (z - g.az) * dz) / l2, 0, 1) : 0, ex = g.ax + dx * u - x, ez = g.az + dz * u - z;
            f(m_sqrt(ex * ex + ez * ez), g.ay + (g.by - g.ay) * u);
        }
    };
    double low = 1e9, sw = 0, sy = 0; d0 = 1e9; each([&](double d, double h) { d0 = m_min(d0, d); low = m_min(low, h); }); if (d0 >= far || y <= dug_bed(low, d0)) return false;
    each([&](double d, double h) { if (d < d0 + BED_NEAR) { const double wgt = bed_weight(d); sw += wgt; sy += h * wgt; } }); rails = sy / sw; return true;
}
// The ground at a place d from the middle of the nearest of a level yard's tracks, whose bed is at `bed` there and the land at `land` (BED_GRADED).
static inline double bed_bank(double bed, double d) { const double out = m_max(0.0, d - BED_IN); return bed - (out < 2 ? out * out / 4 : out - 1) * BED_SIDE; }      // (the floor and the bank it ends in, whatever the land does; the bank's upper edge rounded)
static double bed_level(double land, double bed, double d) {
    const double h = land - bed; if (d >= BED_OUT) return land;
    if (h >= 0) { const double t = m_clamp((d - BED_CUT) / m_clamp(6 * h, 6.0, BED_OUT - BED_CUT), 0, 1); return bed + h * t * t * (3 - 2 * t); }
    return m_max(land, bed_bank(bed, d));
}
static double ease01(double t);
static inline double bed_ours(double lat) { const double t = m_clamp((lat - BED_OURS) / (BED_WHOLE - BED_OURS), 0, 1); return t * t * (3 - 2 * t); }
// What such a yard's tracks make of the ground at a place, gathered piece by piece of them in two rounds (ex, ez: from the place to the piece's nearest point; h: the rails' height there): the nearest, how far, which way and how high;
// then the height of those about it, by their nearness (nothing of one BED_BLEND_IN farther than the nearest), and the nearest on the other side, how far to it, and as the gap is counted (more, the less it lies straight across).
struct BedAt {
    float d, x, z, y, w, sum, far, gap, fy; bool wet;            // (wet: a place in the water that the yard's bank runs down into, build_tile)
    void clear() { d = gap = 1e9f; x = z = y = w = sum = far = fy = 0; wet = false; }
    void first(double ex, double ez, double h) { const double r = m_sqrt(ex * ex + ez * ez); if (r < d) { d = (float)r; x = (float)ex; z = (float)ez; y = (float)h; } }
    void second(double ex, double ez, double h) {
        const double r = m_sqrt(ex * ex + ez * ez), t = 1 - (r - d) / BED_BLEND_IN, c = -(ex * x + ez * z); if (t > 0) { const double g = t * t * bed_weight(r); w += (float)g; sum += (float)(h * g); }
        if (c > 1e-6 && r * r * d < gap * c) { gap = (float)(r * r * d / c); far = (float)r; fy = (float)h; }
    }
    bool near() const { return d < BED_OUT && w > 0; }
    double bed() const { return sum / w - BED_DROP; }
    double ground(double land) const {
        double b = bed(); const double g = (double)d + gap;
        if (g < BED_GAP_TO) {                                    // (between two of them: even from the one to the other)
            const double k = 1 - ease01((g - BED_GAP) / (BED_GAP_TO - BED_GAP)), f = (y * (double)far + fy * (double)d) / m_max((double)d + far, 1e-6) - BED_DROP; b += (f - b) * k; land += m_max(0.0, f - land) * k;
        }
        return bed_level(land, b, d);
    }
};
static double bed_cut(double x, double z, double y) {
    cut_index(); const int c = CNBED > CNDUG && !WORLD_BED_OLD ? cut_cell(cut_key(x, z)) : -1; if (c < 0) return y;
    const RouteData& rd = line_route(); BedAt at; at.clear();
    for (int round = 0; round < 2; round++) {
        for (int e = CFIRST[c]; e < CFIRST[c + 1]; e++) {
            const int k = CLIST[e]; if (k < CNDUG || k >= CNBED) continue;
            const YardSeg& g = CSEG[k]; const double dx = g.bx - g.ax, dz = g.bz - g.az, l2 = dx * dx + dz * dz, u = l2 > 1e-9 ? m_clamp(((x - g.ax) * dx + (z - g.az) * dz) / l2, 0, 1) : 0, ex = g.ax + dx * u - x, ez = g.az + dz * u - z, h = g.ay + (g.by - g.ay) * u - rd.gbase;
            if (round) at.second(ex, ez, h); else at.first(ex, ez, h);
        }
        if (at.d >= BED_OUT) return y;
    }
    double s, lat; route_locate(rd, x, z, s, lat); return y + (at.ground(y - rd.gbase) + rd.gbase - y) * bed_ours(beside_ours(rd, s, lat));
}
// the ground there: `y`, the land's, or lower; or a level yard's
static double dug_cut(double x, double z, double y) { double d, rails; if (dug_rails(x, z, DUG_OUT, y, d, rails)) y = m_min(y, dug_bed(rails, d)); return bed_cut(x, z, y); }
// The open pit of a turntable (turntables.h: the yards' files have them) is a hole in the ground as it is drawn: in the pieces it is laid in there, every one that reaches over the pit's rim is taken down under its floor, and an
// apron covers the rest of the hole (build_turn_pits). The ground that everything stands on does not know of it.
const double PIT_HOLE = 3.9, PIT_UNDER = 0.6, PIT_APRON = 7.9;
static double pit_hole(double x, double z, double y) {
    for (int k = 0; k < NTURN_PITS; k++) { const TurnPit& p = TURN_PITS[k]; if ((x - p.x) * (x - p.x) + (z - p.z) * (z - p.z) < (p.r + PIT_HOLE) * (p.r + PIT_HOLE)) y = m_min(y, p.floor - PIT_UNDER); }
    return y;
}
static double track_cut(double x, double z, double y, bool held = false) {      // held: the place is on the line of an abutment's wall and is asked for as the bank's side of it (strip_net)
    cut_index();
    if (!CNBED) return y;
    const int c = cut_cell(cut_key(x, z));
    if (c < 0) return y;
    const int a = CFIRST[c], b = CFIRST[c + 1];
    double dg = 1e9, dp = 1e9, du = 1e9;                                         // how far to the nearest levelled piece, the nearest plain one, and the nearest that is not levelled
    for (int e = a; e < b; e++) {
        const YardSeg& g = CSEG[CLIST[e]];
        const double dx = g.bx - g.ax, dz = g.bz - g.az, l2 = dx * dx + dz * dz, u = l2 > 1e-9 ? m_clamp(((x - g.ax) * dx + (z - g.az) * dz) / l2, 0, 1) : 0;
        const double ex = g.ax + dx * u - x, ez = g.az + dz * u - z, d = m_sqrt(ex * ex + ez * ez);
        if (CLIST[e] < CNLEV) dg = m_min(dg, d); else { du = m_min(du, d); if (CLIST[e] < CNPLAIN) dp = m_min(dp, d); }
    }
    auto bed = [&](int from, int to, double dmin) {                    // the rails of those tracks nearest the place, by nearness
        double sw = 0, sy = 0;
        for (int e = a; e < b; e++) {
            if (CLIST[e] < from || CLIST[e] >= to) continue;
            const YardSeg& g = CSEG[CLIST[e]];
            const double dx = g.bx - g.ax, dz = g.bz - g.az, l2 = dx * dx + dz * dz, u = l2 > 1e-9 ? m_clamp(((x - g.ax) * dx + (z - g.az) * dz) / l2, 0, 1) : 0;
            const double ex = g.ax + dx * u - x, ez = g.az + dz * u - z, d = m_sqrt(ex * ex + ez * ez);
            if (d < dmin + BED_NEAR) { const double wgt = bed_weight(d); sw += wgt; sy += (g.ay + (g.by - g.ay) * u) * wgt; }
        }
        return sy / sw;
    };
    auto ease = [](double t) { t = m_clamp(t, 0, 1); return t * t * (3 - 2 * t); };
    const RouteData& rd = line_route(); double s = 0, lat = 0, dr = -1;      // (where the place lies by our line: found when it is first wanted)
    auto ours = [&]() { if (dr < 0) { route_locate(rd, x, z, s, lat); dr = beside_ours(rd, s, lat); } return dr; };
    // a track laid at heights of its own
    if (dg < CUT_OUT && du > CUT_OWN) {
        const double cap = bed(0, CNLEV, dg) - 0.60 + m_max(0.0, dg - CUT_IN) * CUT_SLOPE;
        // (Beside the line's own tracks and beside any other side track it holds off only to the ends of their ties, CUT_OWN, and
        // is whole by twice that: a track
        // leaving ours runs within a few metres of it for its first lengths, and where ours lies in a shallow cut it ran through
        // the bank and lay in it to the rails.)
        if (cap < y && ours() > CUT_OWN)
            y += (cap - y) * ((1 - ease((dg - CUT_FADE) / (CUT_OUT - CUT_FADE))) * ease((du - CUT_OWN) / CUT_OWN) * ease((dr - CUT_OWN) / CUT_OWN));
    }
    if (!DUG_OFF && !WORLD_BED_OLD) y = dug_cut(x, z, y);        // another railroad's track in a cutting, 50 m and more from our line
    // another railroad's track near our line
    if (dp < PLAIN_OUT && !WORLD_BED_OLD) {
        const double cap = bed(CNLEV, CNPLAIN, dp) - PLAIN_DROP + m_max(0.0, dp - PLAIN_IN) * PLAIN_SLOPE;
        // (Behind the wall of one of our bridges' abutments, as far out as our own bank stands there (Abut::in), the ground is the
        // bank's, held up to the wall as it stands further back (bank_ground): not this cut's. The wall that holds our bank along
        // such a track is built from it, rail_abutments.)
        bool bank = false;
        if (cap < y && ours() < PLAIN_FAR) {
            double behind = -1; const Abut* ab = abut_near(rd, s, V3{x, 0, z}, behind);
            if (ab && (behind >= 0 || (held && behind > -0.01))) {
                const int half = rd.noffs / 2; const double widen = -route_left(rd, s) - TRACK_SPACING;
                bank = lat > 0 ? ab->in[1] > 0 && lat <= rd.offs[half + ab->in[1] - 1] + 0.05 : ab->in[0] > 0 && lat >= rd.offs[half - ab->in[0]] - widen - 0.05;
            }
        }
        if (cap < y && !bank && ours() < PLAIN_FAR) {
            const double own = dr > 2 * CUT_OWN || span_under(rd, s, V3{x, 0, z}) >= 0 ? 1.0 : ease((dr - CUT_OWN) / CUT_OWN);
            y += (cap - y) * ((1 - ease((dp - PLAIN_FADE) / (PLAIN_OUT - PLAIN_FADE))) * (1 - ease((dr - PLAIN_NEAR) / (PLAIN_FAR - PLAIN_NEAR))) * (1 - ease((y - cap - PLAIN_DEEP) / 1.0)) * own);
        }
    }
    return y;
}
static double yard_cap(double x, double z, double y, bool held = false) {
    y = track_cut(x, z, yard_grade(x, z, y), held);
    double dmin, bed = yard_bed(x, z, dmin);
    if (dmin > 50) return y;
    return m_min(y, bed + m_max(0.0, dmin - 14.0) * 0.4);
}
// (cinders where the ground is the yard's: within 18 m of its tracks, and clear of our own line's bed and what lies west of it)
static bool in_yard(double x, double z) {
    double dmin; yard_bed(x, z, dmin);
    if (dmin >= 18.0) return false;
    double s, lat; route_locate(line_route(), x, z, s, lat);
    return lat > 3.5;
}
// What the shore of 1950 (shore_land.h) says of a square of the wide net that the grid itself has not: 1 a corner of it lies in the lake, 2 a corner is land and stands higher; 0 nothing. (Asked for every car, tree and wall by the
// lake: kept for the squares last asked about.)
static int shore_says(const RouteData& rd, int i, int j) {
    static struct { int i, j, gen, says; } KEPT[1024]; auto& k = KEPT[(unsigned)(i * 31 + j) & 1023]; if (k.gen == LINE_GEN + 1 && k.i == i && k.j == j) return k.says;
    int says = 0; for (int q = 0; q < 4; q++) { const int a = i + (q & 1), b = j + (q >> 1); double e; const int t = shore_corner(rd.gx0 + a * rd.gstep, rd.gz0 + b * rd.gstep, e); if (t == SHORE_LAKE) says |= 1; else if (t == SHORE_LAND && e > grid_at(rd, a, b) * 0.1 + rd.gbase + 0.11) says |= 2; }
    k.i = i; k.j = j; k.gen = LINE_GEN + 1; k.says = says; return says;
}
// The ground in such a square as the tiles draw it: between its corners as they stand there, or on the land left of it where the water's edge cuts it. False: there is nothing to say, or the place is in the water.
static V3 wide_node(const RouteData& rd, int gi, int gj, bool* lake = nullptr);
static bool shore_ground(const RouteData& rd, double x, double z, double& y) {
    if (!shore_near(x, z)) return false;
    const double fx = (x - rd.gx0) / rd.gstep, fz = (z - rd.gz0) / rd.gstep; const int i = (int)m_floor(fx), j = (int)m_floor(fz); if (i < 0 || j < 0 || i + 1 >= rd.gnx || j + 1 >= rd.gnz) return false;
    if (!shore_says(rd, i, j)) return false;
    static const int A[4] = {0, 0, 1, 1}, B[4] = {0, 1, 1, 0};
    V3 P[4]; bool lake[4]; int dry = 0; for (int k = 0; k < 4; k++) { P[k] = wide_node(rd, i + A[k], j + B[k], &lake[k]); dry += !lake[k]; }
    const double u = fx - i, v = fz - j; if (dry == 4) { y = u >= v ? P[0].y + u * (P[3].y - P[0].y) + v * (P[2].y - P[3].y) : P[0].y + v * (P[1].y - P[0].y) + u * (P[2].y - P[1].y); return true; }
    ShoreCut c; if (!dry || !shore_square(P[0].x, P[0].z, c)) return false;
    V3 q[8]; int n = 0; for (int k = 0; k < 4; k++) { if (c.dry[k]) q[n++] = P[k]; if (c.cut[k] >= 0) { V3 o = P[k] + (P[(k + 1) & 3] - P[k]) * c.cut[k]; o.y = LAKE_SURFACE + 0.17; q[n++] = o; } }
    for (int k = 1; k + 1 < n; k++) {      // (the same fan as build_tile's)
        const V3 a = q[0], b = q[k], d = q[k + 1]; const double D = (b.x - a.x) * (d.z - a.z) - (d.x - a.x) * (b.z - a.z); if (m_abs(D) < 1e-6) continue;
        const double s = ((x - a.x) * (d.z - a.z) - (d.x - a.x) * (z - a.z)) / D, t = ((b.x - a.x) * (z - a.z) - (x - a.x) * (b.z - a.z)) / D; if (s >= -1e-6 && t >= -1e-6 && s + t <= 1 + 1e-6) { y = a.y + s * (b.y - a.y) + t * (d.y - a.y); return true; }
    }
    return false;
}
double world_ground(const RouteData& rd, double x, double z) {
    double s, lat;
    route_locate(rd, x, z, s, lat);
    if (s >= 0 && s <= strip_end(rd) && m_abs(lat) < STRIP_HALF) return yard_cap(x, z, strip_height(rd, s, lat));
    // (beyond the columns the grid holds: the land out to the lake and in the west, shore_land.h; until 0.3.55 the row's last height carried on)
    // (in the west the main line's tiles reach past those columns, with the row's last height: there it stays that one, cut down to other railroads' beds as the tiles are)
    const int j = (int)m_clamp(m_floor((z - rd.gz0) / rd.gstep), 0, rd.gnz - 1); const bool main = &rd == &route_howard_dempster; double y; bool ours;
    if ((x > rd.gx0 + (rd.grow0[j] + rd.grown[j] - 1) * rd.gstep || x < rd.gx0 + (main ? rd.grow0[j] * rd.gstep : 0) || z < rd.gz0) && shore_land_at(x, z, y, &ours) == SHORE_LAND && !(main && ours)) return main ? yard_cap(x, z, y) : y;
    return shore_ground(rd, x, z, y) ? y : yard_cap(x, z, grid_height(rd, x, z));
}
// Is a place on one of the line's bridges: between its two abutments, whose faces lie on the slant where the street
// below does (so one track may be on the bridge where the track beside it is still on the bank)?
bool world_on_bridge(const RouteData& rd, double x, double z) {
    double s, lat; route_locate(rd, x, z, s, lat);
    return s >= 0 && s <= route_length(rd) && span_under(rd, s, V3{x, 0, z}) >= 0;
}
bool world_has_ground(const RouteData& rd, double x, double z) {
    double s, lat;
    route_locate(rd, x, z, s, lat);
    if (s >= 0 && s <= strip_end(rd) && m_abs(lat) < STRIP_HALF) return true;
    double fx = (x - rd.gx0) / rd.gstep, fz = (z - rd.gz0) / rd.gstep;
    if (fx < 0 || fz < 0 || fx > rd.gnx - 1 || fz > rd.gnz - 1) return false;
    int i = (int)fx, j = (int)fz; double y;
    if (far_ground_at(x, z, y)) return true;                     // (the city beyond the two bends at North Avenue and Halsted Street: far_city.h)
    for (int jj = j; jj <= j + 1 && jj < rd.gnz; jj++)
        if (i < rd.grow0[jj] || i + 1 > rd.grow0[jj] + rd.grown[jj] - 1) return false;
    return true;
}

// lawn in the built-up east, drier open prairie west of the channel
static double prairie(double s) { if (!line_on_main(s)) return 0; double t = m_clamp((s - ROUTE_HOWARD - 3300) / 500, 0, 1); return t * t * (3 - 2 * t); }
static Season SE = {LEAF_FULL, false, 1.0};
static bool LEAN = false;       // the section being built is a lean one (world.h, Section::full; quality.h)
// Bare trees to about 20 April, new leaf to the end of May, colour from late September,
// bare again from early November; snow lying from mid December to early March.
Season season_of(int d) {
    Season s;
    s.snow = d >= 345 || d < 68;
    s.day = d; s.leaves = d < 110 || d >= 310 ? LEAF_BARE : d < 150 ? LEAF_NEW : d < 265 ? LEAF_FULL : LEAF_TURNING;
    s.green = d < 68 || d >= 345 ? 0.2 : d < 110 ? 0.2 + 0.7 * (d - 68) / 42.0 : d < 150 ? 1.15 : d < 250 ? 1.0 : d < 310 ? 1.0 - 0.45 * (d - 250) / 60.0 : 0.55 - 0.3 * (d - 310) / 35.0;
    return s;
}
static Col blend(Col a, Col b, double t) { return {(u8)(a.r + (b.r - a.r) * t), (u8)(a.g + (b.g - a.g) * t), (u8)(a.b + (b.b - a.b) * t), a.a}; }
// ---- Ballast: by whose track it is and where it lies, on whichever line it is seen from (0.2.61) ----
// Until 0.2.60 it went by the line driven: pale gravel on the main line north of Howard and gray everywhere else, so Howard
// yard and the Skokie Valley's tracks were tan from the North Shore's train and gray from the Evanston Express.
// From dated colour slides of 1951-63 (docs/DATA.md, "Ballast"; colours read off the photographs, film casts discounted):
//  - the North Shore's Skokie Valley line: pale cream-buff gravel (Dempster 1940s, Glenview 1958, Northbrook 1960, Lake
//    Bluff 1962); but in the cut from Howard Street to about Asbury Avenue dark, with no pale shoulder (1956-62). Where
//    the one gives way to the other is not known: here over the kilometre beyond Asbury Avenue (ASSUMED);
//  - the 'L' on its embankment from Wilson Avenue to Howard Street: pale cream-gray gravel (Berwyn 1951, Touhy 1957,
//    Morse 1959, Loyola 1961), not the gray drawn before;
//  - the Evanston line: browner and dirtier (South Boulevard 1963, Main Street 1960), brown earth at ground level by
//    Isabella Street (1960);
//  - Howard yard: mid-gray (one photograph, 1954), taken for every yard of the 'L'; the North Shore's Harrison Street
//    yard: black cinders (1955, 1960);
//  - any other railroad's track: the gray gravel drawn before (not looked into).
// Between the rails the bed is stained rusty brown, not black.
struct Ballast { Col top, low, stain; };
static Ballast ballast_rgb(double r, double g, double b, double sr, double sg, double sb) { return Ballast{rgb(r, g, b), rgb(r * 0.86, g * 0.86, b * 0.85), rgb(sr, sg, sb)}; }
static Ballast ballast_mix(const Ballast& a, const Ballast& b, double t) { return Ballast{blend(a.top, b.top, t), blend(a.low, b.low, t), blend(a.stain, b.stain, t)}; }
// (made when asked for: nothing here is set up before the program runs)
#define BAL_NSL ballast_rgb(0.72, 0.67, 0.57, 0.42, 0.34, 0.27)
#define BAL_CUT ballast_rgb(0.27, 0.23, 0.20, 0.20, 0.17, 0.15)
#define BAL_L ballast_rgb(0.68, 0.63, 0.56, 0.40, 0.30, 0.23)
#define BAL_EV ballast_rgb(0.55, 0.47, 0.40, 0.36, 0.27, 0.21)
#define BAL_EV_LOW ballast_rgb(0.45, 0.36, 0.29, 0.30, 0.23, 0.19)
#define BAL_YARD ballast_rgb(0.40, 0.39, 0.37, 0.22, 0.21, 0.20)
#define BAL_CINDER ballast_rgb(0.20, 0.19, 0.19, 0.15, 0.14, 0.14)
#define BAL_OTHER ballast_rgb(0.50, 0.48, 0.45, 0.30, 0.25, 0.21)
static double ease01(double t) { t = m_clamp(t, 0, 1); return t * t * (3 - 2 * t); }
// the main line's own track, m beyond Howard Street (negative: the 'L' south of it)
// (through the junction, to 70 m beyond Howard Street, every track is the 'L''s; each line's own colour comes in over
// the 200 to 300 m beyond, as the Skokie Valley's tracks go down into their cut and the Evanston line climbs its fill)
static Ballast ballast_main(double beyond) {
    if (beyond < 70) return BAL_L;
    if (beyond < 270) return ballast_mix(BAL_L, BAL_CUT, ease01((beyond - 70) / 200));
    return ballast_mix(BAL_CUT, BAL_NSL, ease01((beyond - 1300) / 1000));
}
// the Evanston line's own track, m beyond Howard Street
static Ballast ballast_evanston(double beyond) {
    if (beyond < 370) return ballast_mix(BAL_L, BAL_EV, ease01((beyond - 70) / 300));
    return ballast_mix(BAL_EV, BAL_EV_LOW, ease01((beyond - 5350) / 400));      // (to ground level by Isabella Street, 5.7 km on)
}
// the driven line's own track at s
static Ballast ballast_own(double s) { return LINE == LINE_MAIN || s < ROUTE_HOWARD ? ballast_main(s - ROUTE_HOWARD) : ballast_evanston(s - ROUTE_HOWARD); }
// a side track's, by its kind and place: a line's own track seen from the other line is that line's
static Ballast ballast_rail(const RouteData& rd, const SceneRail& p) {
    if (p.kind & (262144 | 8388608)) return BAL_CINDER;                        // the Harrison Street yard (YARD_WIRED); a graded freight yard (YARD_GRADED): cinders [ASSUMED for Pettibone]
    if (p.kind & (524288 | 1048576)) {                                         // a line's own track beyond the junction, seen from the other: as far beyond Howard as the crow flies (near enough over the 2 km it is seen)
        V3 j = route_frame(rd, ROUTE_HOWARD).p; double far = m_sqrt((p.x - j.x) * (p.x - j.x) + (p.z - j.z) * (p.z - j.z));
        return (p.kind & 524288) ? ballast_main(far) : ballast_evanston(far);
    }
    if (p.kind & 4) return BAL_YARD;
    if (p.kind & 16384) return BAL_NSL;                                        // the North Shore's other lines
    return BAL_OTHER;
}
static Col snowc(double h) { return rgb(0.84 + 0.06 * h, 0.86 + 0.06 * h, 0.91 + 0.05 * h); }
static Col snowed(Col c, double k, double h = 0.5) { return SE.snow ? blend(c, snowc(h), k) : c; }
// The ground between buildings in the city is mostly not lawn: cinder yards, alleys, paving.
// How much of it, by where along the line: nearly all downtown, less through the North Side,
// none past Howard Street. A cemetery or a park is green whatever stands round it. ASSUMED look.
static const SceneData* AREAS = nullptr;
static bool area_holds(const SceneData& sc, const SceneArea& a, double x, double z) {
    if (x < a.x0 || x > a.x1 || z < a.z0 || z > a.z1) return false;
    bool in = false;
    for (int k = 0, j = a.n - 1; k < a.n; j = k++) {
        double xk = sc.apts[(a.first + k) * 2], zk = sc.apts[(a.first + k) * 2 + 1], xj = sc.apts[(a.first + j) * 2], zj = sc.apts[(a.first + j) * 2 + 1];
        if ((zk > z) != (zj > z) && x < xk + (z - zk) * (xj - xk) / (zj - zk)) in = !in;
    }
    return in;
}
static int OTHER_YARDS[8], NOTHER_YARDS = 0;                    // the railway yards of another line that is seen from here (other_yards_init), by their number among its areas
static int area_at(double x, double z, bool land = false) {              // the first area that holds (x, z): its kind + 1 (1 a cemetery, 2 a park, 3 a pond, 4 a schoolyard, 5 a field), 0 none; land: the water's outlines left out (what the ground there is under the water)
    if (!AREAS) return 0;
    for (int i = 0; i < AREAS->nareas; i++) if (!(land && AREAS->areas[i].kind == 2) && area_holds(*AREAS, AREAS->areas[i], x, z)) return AREAS->areas[i].kind + 1;
    for (int k = 0; k < NOTHER_YARDS; k++) if (const SceneArea& a = OTHER_RAIL.sc->areas[OTHER_YARDS[k]]; area_holds(*OTHER_RAIL.sc, a, x, z)) return a.kind + 1;
    return 0;
}
static void other_yards_init() {                                 // the areas of that line's scene that its yards' tracks lie in and the line in use's scene has none for
    NOTHER_YARDS = 0; const OtherRailway& O = OTHER_RAIL;
    for (int i = 0; i < O.n && NOTHER_YARDS < 8; i += 5) if ((O.rails[i].kind & 4) && !area_at(O.rails[i].x, O.rails[i].z)) for (int k = 0; k < O.sc->nareas; k++) if (O.sc->areas[k].kind == 3 && area_holds(*O.sc, O.sc->areas[k], O.rails[i].x, O.rails[i].z)) { OTHER_YARDS[NOTHER_YARDS++] = k; break; }
}
// The cities' paved ground: Chicago south of Howard; Milwaukee from about Oklahoma Avenue (2.5 km
// short of the street running) to the end; the middles of Kenosha and Racine about their stations.
static double CITY_S[2] = {-1e9, -1e9};      // Kenosha, Racine: set from the route's stops when the world is made
bool same_name(const char* a, const char* b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }
static double urban(double s) {
    if (!line_on_main(s)) return s < ROUTE_HOWARD - 1000 ? 0.40 : 0.32;      // a line's own part: the North Side's as along the main line there; Evanston and Wilmette, built up close about the 'L'
    double c = 0;
    for (int i = 0; i < 2; i++) c = m_max(c, 0.55 * m_clamp((1800 - m_abs(s - CITY_S[i])) / 900, 0, 1));
    if (s > ROUTE_STREET0 - 3000) return m_max(c, 0.85 * m_clamp((s - (ROUTE_STREET0 - 3000)) / 1200, 0, 1));
    s -= ROUTE_SOUTH0;
    if (s < 3500) return 0.92;
    if (s < 9000) return 0.92 - 0.52 * (s - 3500) / 5500;
    if (s < ROUTE_HOWARD - ROUTE_SOUTH0 - 400) return 0.40;
    return m_max(c, 0.40 * m_clamp((ROUTE_HOWARD - ROUTE_SOUTH0 + 200 - s) / 600, 0, 1));
}
// ---- Water bodies ----
// A water body is a mapped outline (a SceneArea of kind 2). Each has one level, taken from the elevation data inside the
// outline: the tenth part up from the lowest of the wide grid's nodes there (the data's own flat water; a single low
// node, or a bridge's fill or a bank the data has standing inside the outline, does not set it). The lake, and every
// river, channel and harbour that stands within 2.5 m of it or opens on it (they are one water: the Chicago River, the
// North Shore Channel, the rivers of Milwaukee), are drawn at one level, LAKE_SURFACE; all water has one colour.
// Where the data has part of a body well below its level (the reach below a dam: the Root River at Horlick's), the
// surface there is the data's own.
//
// The ground is held under the surface everywhere inside an outline, whatever the data has there, by the outline and
// not by which corners of a cell happen to lie in the water (water_caps): each triangle of ground an outline passes
// through is tried at points all over it, and wherever one lies in the water the triangle's corners are brought down
// until the ground there is WATER_MARGIN under the surface. Which corners: a dry corner that stands no more than
// WATER_SHELF over the water (a low bank: a stream in open country, a lagoon) comes down to the water's level, so that
// the ground beside the water is a level shelf and the water's surface can be cut to the outline itself (water_fill);
// beside a high bank (a river in a city, a channel in its cut) the corners that are themselves in the water go down
// instead, as deep as it takes, so that the land beside is left as it is, and the water ends where the bed comes up
// through it, at the outline or a few metres past it; a high dry corner comes down only where neither is enough (water
// narrower than the mesh between high banks, an outline that passes close by a corner). A point with water all round
// it lies WATER_DEEP under the surface.
// The water's surface is laid over each such triangle and nowhere else (water_fill), in the near strip and the far
// tiles alike. The banks are still only as fine as the ground's mesh: a shelf's far edge, and the water's edge at a
// high bank, follow its triangles. (The ground everything else stands on, world_ground, is not changed: a building by
// the water carries its walls down to it; a tree, and the foot of a street's bank, go down by what the water has brought
// the ground down there, water_drop.)
Col world_water_colour(double h) { return SE.snow ? rgb(0.68 + 0.03 * h, 0.76 + 0.02 * h, 0.81) : rgb(0.16 + 0.02 * h, 0.31, 0.40); }
const double WATER_MARGIN = 0.10, WATER_DEEP = 2.0, WATER_DMAX = 30.0, WATER_SHELF = 3.0, WATER_SHELF_FAR = 6.5, WATER_BAND = 12.0, WATER_CELL = 256.0;
// a body: its outline's points, bounds, level; and its outline's sides sorted into bands across its narrower way (by z,
// axis 0, or by x, axis 1), so that whether a place lies inside is asked of the few sides in the place's own band
struct WBody { int area, first, n; float x0, z0, x1, z1; float surface, low, ref; bool lake, falls, islands, out, told; int axis, nb, b0; double o; };      // ref: the data's own water level in it, or its surface if that is higher; told: a harbour or a river's mouth that the shore of 1950 has (shore_land.h): where that says land there is none of it
struct WLink { int body, next; };
static Vec<WBody> WB; static Vec<int> WBAND, WENT, WISLE; static Vec<WLink> WLINK;      // WISLE: the wide grid's nodes that stand on islands (row * gnx + column)
const int WATER_HASH = 8192;
static int WHX[WATER_HASH], WHZ[WATER_HASH], WHEAD[WATER_HASH]; static bool WHUSED[WATER_HASH];
static const SceneData* WFOR = nullptr; static int WGEN = -1; static bool WBUSY = false;
struct WDrop { int i, j; bool any; double d00, d10, d01, d11; double y[4]; float l[4]; }; static WDrop WDROP[256];      // (water_square's: how far each corner is brought down, how high it then lies, the water's level at it; i and j one up: a place never used holds 0)
static int water_slot(int cx, int cz, bool make) {
    for (unsigned h = ((unsigned)(cx * 73856093) ^ (unsigned)(cz * 19349663)) & (WATER_HASH - 1), k = 0; k < (unsigned)WATER_HASH; h = (h + 1) & (WATER_HASH - 1), k++) {
        if (!WHUSED[h]) { if (!make) return -1; WHUSED[h] = true; WHX[h] = cx; WHZ[h] = cz; WHEAD[h] = -1; return (int)h; }
        if (WHX[h] == cx && WHZ[h] == cz) return (int)h;
    }
    return -1;
}
static bool water_holds(const WBody& B, double x, double z) {
    if (x < B.x0 || x > B.x1 || z < B.z0 || z > B.z1) return false;
    int band = (int)(((B.axis ? x : z) - B.o) / WATER_BAND); band = band < 0 ? 0 : band >= B.nb ? B.nb - 1 : band;
    const float* q = AREAS->apts + B.first * 2; bool in = false;
    for (int e = WBAND[B.b0 + band]; e < WBAND[B.b0 + band + 1]; e++) {
        const int k = WENT[e], j = k ? k - 1 : B.n - 1;
        const double xk = q[k * 2], zk = q[k * 2 + 1], xj = q[j * 2], zj = q[j * 2 + 1];
        if (B.axis ? ((xk > x) != (xj > x) && z < zk + (x - xk) * (zj - zk) / (xj - xk)) : ((zk > z) != (zj > z) && x < xk + (z - zk) * (xj - xk) / (zj - zk))) in = !in;
    }
    return in;
}
static void water_setup();
// Islands. The outlines are outer rings only: an island in a lagoon lies inside one. What the elevation data has standing
// clear of the water inside an outline, and clear of every bank (nodes of the wide grid more than 0.75 m over the data's
// water there, two or more together, none of them next to a node outside the outline), is an island and stays land: a
// place is on it where the data's ground in the cell of such a node is a quarter of a metre over the water. (A bridge's
// fill from bank to bank, or a bank the outline takes in, touches the outside and is not.)
static bool water_on_island(const WBody& B, double x, double z) {
    if (!B.islands) return false;
    const RouteData& rd = line_route();
    const int i = (int)m_floor((x - rd.gx0) / rd.gstep), j = (int)m_floor((z - rd.gz0) / rd.gstep);
    bool node = false;
    for (int k = 0; k < WISLE.n && !node; k++) { const int d = WISLE[k] - (j * rd.gnx + i); node = d == 0 || d == 1 || d == rd.gnx || d == rd.gnx + 1; }
    return node && grid_height(rd, x, z) > B.ref + 0.25;
}
// the body whose outline holds (x, z): the first in the scene's list (-1: none, or on an island in it)
static int water_at(double x, double z, bool* island = nullptr) {
    if (island) *island = false;
    if (!AREAS) return -1;
    if (WFOR != AREAS || WGEN != LINE_GEN) water_setup();
    const int h = water_slot((int)m_floor(x / WATER_CELL), (int)m_floor(z / WATER_CELL), false); if (h < 0) return -1;
    int best = -1;
    for (int e = WHEAD[h]; e >= 0; e = WLINK[e].next) if ((best < 0 || WLINK[e].body < best) && water_holds(WB[WLINK[e].body], x, z)) best = WLINK[e].body;
    if (best >= 0 && water_on_island(WB[best], x, z)) { if (island) *island = true; return -1; }
    if (double e; best >= 0 && WB[best].told && shore_corner(x, z, e) == SHORE_LAND) return -1;      // (dry in 1950: no later outline of the harbour's water)
    return best;
}
bool world_water_island(double x, double z) { bool isl; water_at(x, z, &isl); return isl; }
static bool in_water(double x, double z) { return water_at(x, z) >= 0; }
static bool grid_stored(const RouteData& rd, int i, int j) { return j >= 0 && j < rd.gnz && i >= rd.grow0[j] && i < rd.grow0[j] + rd.grown[j]; }
// a body's surface at a place in it: its one level, but below a fall the data's own
static double water_level(const RouteData& rd, int b, double x, double z) {
    const WBody& B = WB[b];
    if (!B.falls) return B.surface;
    const int i = (int)m_floor((x - rd.gx0) / rd.gstep), j = (int)m_floor((z - rd.gz0) / rd.gstep); double lm = 1e30;
    for (int dj = -1; dj <= 2; dj++)
        for (int di = -1; di <= 2; di++) {
            if (!grid_stored(rd, i + di, j + dj) || !water_holds(B, rd.gx0 + (i + di) * rd.gstep, rd.gz0 + (j + dj) * rd.gstep)) continue;
            lm = m_min(lm, grid_at(rd, i + di, j + dj) * 0.1 + rd.gbase);
        }
    return lm < B.surface - 1.0 ? lm : B.surface;
}
// does any outline's side pass through the box (or near enough that its own box meets it)?
static bool water_sides_in(double x0, double z0, double x1, double z1) {
    int seen[4], ns = 0;
    for (int c = 0; c < 4; c++) {
        const int h = water_slot((int)m_floor((c & 1 ? x1 : x0) / WATER_CELL), (int)m_floor((c & 2 ? z1 : z0) / WATER_CELL), false);
        bool dup = h < 0; for (int k = 0; k < ns; k++) if (seen[k] == h) dup = true;
        if (dup) continue;
        seen[ns++] = h;
        for (int e = WHEAD[h]; e >= 0; e = WLINK[e].next) {
            const WBody& B = WB[WLINK[e].body];
            if (x1 < B.x0 || x0 > B.x1 || z1 < B.z0 || z0 > B.z1) continue;
            const float* q = AREAS->apts + B.first * 2;
            int ba = (int)(((B.axis ? x0 : z0) - B.o) / WATER_BAND), bb = (int)(((B.axis ? x1 : z1) - B.o) / WATER_BAND);
            ba = ba < 0 ? 0 : ba; bb = bb >= B.nb ? B.nb - 1 : bb;
            for (int band = ba; band <= bb; band++)
                for (int en = WBAND[B.b0 + band]; en < WBAND[B.b0 + band + 1]; en++) {
                    const int k = WENT[en], j = k ? k - 1 : B.n - 1;
                    const double xk = q[k * 2], zk = q[k * 2 + 1], xj = q[j * 2], zj = q[j * 2 + 1];
                    if (m_max(xk, xj) >= x0 && m_min(xk, xj) <= x1 && m_max(zk, zj) >= z0 && m_min(zk, zj) <= z1) return true;
                }
        }
    }
    return false;
}
static void water_setup() {
    if (WBUSY) return;
    WBUSY = true; WFOR = AREAS; WGEN = LINE_GEN;
    const RouteData& rd = line_route(); const SceneData& sc = *AREAS;
    WB.n = 0; WBAND.n = 0; WENT.n = 0; WLINK.n = 0; WISLE.n = 0;
    for (int i = 0; i < WATER_HASH; i++) WHUSED[i] = false;
    Vec<float> hs;
    for (int a = 0; a < sc.nareas; a++) {
        const SceneArea& A = sc.areas[a];
        if (A.kind != 2 || A.n < 3 || A.x1 < rd.gx0 || A.z1 < rd.gz0) continue;      // (nor one that lies wholly outside the grid: no tile is there to have it, and the outermost one showed a corner of it)
        WBody B = {}; B.area = a; B.first = A.first; B.n = A.n; B.x0 = A.x0; B.z0 = A.z0; B.x1 = A.x1; B.z1 = A.z1;
        const float* q = sc.apts + A.first * 2;
        // the bands: across whichever way takes fewer entries
        long cnt[2] = {0, 0};
        for (int k = 0; k < A.n; k++) { const int j = k ? k - 1 : A.n - 1; cnt[0] += (long)(m_abs(q[k * 2 + 1] - q[j * 2 + 1]) / WATER_BAND) + 1; cnt[1] += (long)(m_abs(q[k * 2] - q[j * 2]) / WATER_BAND) + 1; }
        B.axis = cnt[1] < cnt[0] ? 1 : 0; B.o = B.axis ? A.x0 : A.z0; B.nb = (int)(((B.axis ? A.x1 : A.z1) - B.o) / WATER_BAND) + 1; B.b0 = WBAND.n;
        for (int band = 0; band < B.nb; band++) {
            WBAND.push(WENT.n);
            const double lo = B.o + band * WATER_BAND, hi = lo + WATER_BAND;
            for (int k = 0; k < A.n; k++) { const int j = k ? k - 1 : A.n - 1; const double u = q[k * 2 + (B.axis ? 0 : 1)], v = q[j * 2 + (B.axis ? 0 : 1)]; if (m_max(u, v) >= lo - 1e-3 && m_min(u, v) <= hi + 1e-3) WENT.push(k); }
        }
        WBAND.push(WENT.n);
        for (int cz = (int)m_floor(A.z0 / WATER_CELL); cz <= (int)m_floor(A.z1 / WATER_CELL); cz++)
            for (int cx = (int)m_floor(A.x0 / WATER_CELL); cx <= (int)m_floor(A.x1 / WATER_CELL); cx++) {
                const int h = water_slot(cx, cz, true); if (h < 0) continue;
                WLINK.push(WLink{WB.n, WHEAD[h]}); WHEAD[h] = WLINK.n - 1;
            }
        // its level: from the wide grid's nodes inside it; with none inside (a narrow channel), the ground at its outline's points
        hs.n = 0; int told[2] = {0, 0};
        for (int j = (int)m_floor((A.z0 - rd.gz0) / rd.gstep); j <= (int)m_floor((A.z1 - rd.gz0) / rd.gstep) + 1; j++)
            for (int i = (int)m_floor((A.x0 - rd.gx0) / rd.gstep); i <= (int)m_floor((A.x1 - rd.gx0) / rd.gstep) + 1; i++)
                if (grid_stored(rd, i, j) && water_holds(B, rd.gx0 + i * rd.gstep, rd.gz0 + j * rd.gstep)) { hs.push((float)(grid_at(rd, i, j) * 0.1 + rd.gbase)); double e; const int k = shore_corner(rd.gx0 + i * rd.gstep, rd.gz0 + j * rd.gstep, e); told[0] += k == SHORE_LAKE; told[1] += k == SHORE_LAND; }
        B.told = told[0] >= 3 && told[0] * 2 > told[1];
        bool out = !hs.n; for (int k = 0; k < A.n && out; k++) { double y; out = !grid_stored(rd, (int)m_floor((q[k * 2] - rd.gx0) / rd.gstep), (int)m_floor((q[k * 2 + 1] - rd.gz0) / rd.gstep)) && far_ground_at(q[k * 2], q[k * 2 + 1], y); }
        if (!hs.n) for (int k = 0; k < A.n; k++) hs.push((float)grid_height(rd, q[k * 2], q[k * 2 + 1]));
        for (int gap = hs.n / 2; gap > 0; gap /= 2) for (int i = gap; i < hs.n; i++) { const float t = hs[i]; int j = i; for (; j >= gap && hs[j - gap] > t; j -= gap) hs[j] = hs[j - gap]; hs[j] = t; }
        B.low = hs[0]; const float level = hs.n >= 10 ? hs[(hs.n - 1) / 10] : hs[0];
        // one water with the lake: within 2.5 m of it; or, where the data has no water of its own inside the outline (no flat: its middle
        // node a metre over its low ones, as at a slip built over or bridged), the lake's own water (the data's, below LAKE_LEVEL)
        // within 100 m of its bounds
        int open = 0;
        if (level >= LAKE_LEVEL + 2.5 && hs[hs.n / 2] - level > 1.0)
            for (int j = (int)m_floor((A.z0 - rd.gz0) / rd.gstep) - 4; j <= (int)m_floor((A.z1 - rd.gz0) / rd.gstep) + 5; j++)
                for (int i = (int)m_floor((A.x0 - rd.gx0) / rd.gstep) - 4; i <= (int)m_floor((A.x1 - rd.gx0) / rd.gstep) + 5; i++)
                    if (grid_stored(rd, i, j) && grid_at(rd, i, j) * 0.1 + rd.gbase < LAKE_LEVEL) open++;
        // (out: all of it lies on the ground of the city beyond the line's reach (far_city.h), whose net is far too wide to have a river in it: the North Branch, one water with the lake. Its banks, four metres and
        // more high, go down to the water in a slope as wide as the mesh, as a low bank's do elsewhere, and its edge is the outline's own)
        B.lake = level < LAKE_LEVEL + 2.5 || open >= 3 || out; B.out = out;
        B.surface = B.lake ? (float)(LAKE_SURFACE + 0.08) : level;
        B.falls = !B.lake && B.low < level - 1.0;
        B.ref = m_max(B.surface, level);
        // its islands (above): among the grid's nodes of its bounds, those inside it that stand high, gathered where they touch
        const int ia = (int)m_floor((A.x0 - rd.gx0) / rd.gstep) - 1, ja = (int)m_floor((A.z0 - rd.gz0) / rd.gstep) - 1, nw = (int)m_floor((A.x1 - rd.gx0) / rd.gstep) + 3 - ia, nh = (int)m_floor((A.z1 - rd.gz0) / rd.gstep) + 3 - ja;
        if (hs.n >= 6 && nw * (long)nh < 150000) {
            unsigned char* st = (unsigned char*)el_alloc((usize)(nw * nh)); int* stack = (int*)el_alloc(sizeof(int) * (usize)(nw * nh)); int* comp = (int*)el_alloc(sizeof(int) * (usize)(nw * nh));
            for (int j = 0; j < nh; j++) for (int i = 0; i < nw; i++) {            // 0 outside, 1 in the water, 2 inside and high
                const bool in = grid_stored(rd, ia + i, ja + j) && water_holds(B, rd.gx0 + (ia + i) * rd.gstep, rd.gz0 + (ja + j) * rd.gstep);
                st[j * nw + i] = !in ? 0 : grid_at(rd, ia + i, ja + j) * 0.1 + rd.gbase > B.ref + 0.75 ? 2 : 1;
            }
            for (int q0 = 0; q0 < nw * nh; q0++) {
                if (st[q0] != 2) continue;
                int sp = 0, nc = 0; bool free = true; stack[sp++] = q0; st[q0] = 3;
                while (sp) {
                    const int q = stack[--sp], qi = q % nw, qj = q / nw; comp[nc++] = q;
                    for (int dj = -1; dj <= 1; dj++) for (int di = -1; di <= 1; di++) {
                        const int ni = qi + di, nj = qj + dj;
                        if (ni < 0 || nj < 0 || ni >= nw || nj >= nh || !st[nj * nw + ni]) { free = false; continue; }
                        if (st[nj * nw + ni] == 2) { st[nj * nw + ni] = 3; stack[sp++] = nj * nw + ni; }
                    }
                }
                if (free && nc >= 2) { B.islands = true; for (int k = 0; k < nc; k++) WISLE.push((ja + comp[k] / nw) * rd.gnx + ia + comp[k] % nw); }
            }
            el_free(st); el_free(stack); el_free(comp);
        }
        WB.push(B);
    }
    hs.release();
    memset((void*)WDROP, 0, sizeof WDROP);
    WBUSY = false;
}
// A lattice of the ground's points as a mesh is about to draw it (R rows of C, each cell of four cut along the diagonal
// from its first corner to its last, as the strip and the tiles both are): the points are brought down, where an outline
// passes, until the ground is under the water everywhere inside it (above); lvl is set to the water's level at each
// point that is in the water or was brought down for it (1e30 elsewhere). fixed: points that are not the water's to move
// (the railway's own formation); noCell: cells that have no ground (the step at an abutment's wall).
static bool water_caps(const RouteData& rd, int R, int C, V3* P, const bool* fixed0, const unsigned char* noCell, float* lvl) {
    bool* fixed = nullptr;
    for (int v = 0; v < R * C; v++) lvl[v] = 1e30f;
    if (!AREAS) return false;
    if (WFOR != AREAS || WGEN != LINE_GEN) water_setup();
    double x0 = 1e30, z0 = 1e30, x1 = -1e30, z1 = -1e30;
    for (int v = 0; v < R * C; v++) { x0 = m_min(x0, P[v].x); x1 = m_max(x1, P[v].x); z0 = m_min(z0, P[v].z); z1 = m_max(z1, P[v].z); }
    bool any = false;
    for (int cz = (int)m_floor(z0 / WATER_CELL); cz <= (int)m_floor(z1 / WATER_CELL) && !any; cz++)
        for (int cx = (int)m_floor(x0 / WATER_CELL); cx <= (int)m_floor(x1 / WATER_CELL) && !any; cx++) {
            const int h = water_slot(cx, cz, false);
            for (int e = h < 0 ? -1 : WHEAD[h]; e >= 0 && !any; e = WLINK[e].next) { const WBody& B = WB[WLINK[e].body]; any = !(x1 < B.x0 || x0 > B.x1 || z1 < B.z0 || z0 > B.z1); }
        }
    if (!any) return false;
    float* cap = (float*)el_alloc(sizeof(float) * (usize)(R * C)); bool* wet = (bool*)el_alloc(sizeof(bool) * (usize)(R * C)); bool* shore = (bool*)el_alloc(sizeof(bool) * (usize)(R * C)); bool* fx = (bool*)el_alloc(sizeof(bool) * (usize)(R * C));
    any = false;
    for (int v = 0; v < R * C; v++) {
        cap[v] = 1e30f; wet[v] = false; shore[v] = v < C || v >= (R - 1) * C || v % C == 0 || v % C == C - 1;      // (at the lattice's edge what lies beyond is not known)
        bool isl = false; const int b = fixed0 && fixed0[v] ? -1 : water_at(P[v].x, P[v].z, &isl);
        fx[v] = (fixed0 && fixed0[v]) || isl;                                // (an island's ground is no more the water's to move than the railway's)
        if (b < 0) continue;
        wet[v] = true; any = true; lvl[v] = (float)water_level(rd, b, P[v].x, P[v].z); cap[v] = lvl[v] - (float)WATER_MARGIN;
    }
    fixed = fx;
    auto tri = [&](int v0, int v1, int v2) {
        const int vs[3] = {v0, v1, v2};
        if (wet[v0] && wet[v1] && wet[v2]) return;
        shore[v0] = shore[v1] = shore[v2] = true;
        const V3 &a = P[v0], &b = P[v1], &c = P[v2];
        const double bx0 = m_min(a.x, m_min(b.x, c.x)), bx1 = m_max(a.x, m_max(b.x, c.x)), bz0 = m_min(a.z, m_min(b.z, c.z)), bz1 = m_max(a.z, m_max(b.z, c.z));
        if (!water_sides_in(bx0, bz0, bx1, bz1)) return;
        bool off = false; for (int q = 0; q < 3 && !off; q++) off = !grid_stored(rd, (int)m_floor((P[vs[q]].x - rd.gx0) / rd.gstep), (int)m_floor((P[vs[q]].z - rd.gz0) / rd.gstep));      // (beyond the line's own ground: the same river comes within one line's and lies beyond another's)
        const double la = m_sqrt((b.x - a.x) * (b.x - a.x) + (b.z - a.z) * (b.z - a.z)), lb = m_sqrt((c.x - b.x) * (c.x - b.x) + (c.z - b.z) * (c.z - b.z)), lc = m_sqrt((a.x - c.x) * (a.x - c.x) + (a.z - c.z) * (a.z - c.z));
        int N = (int)(m_max(la, m_max(lb, lc)) / 4.5) + 1; N = N < 2 ? 2 : N > 12 ? 12 : N;
        for (int i = 0; i <= N; i++)
            for (int j = 0; i + j <= N; j++) {
                const int k = N - i - j; if (i == N || j == N || k == N) continue;      // (the corners themselves are done)
                const double w[3] = {(double)i / N, (double)j / N, (double)k / N};
                const double x = a.x * w[0] + b.x * w[1] + c.x * w[2], z = a.z * w[0] + b.z * w[1] + c.z * w[2];
                const int body = water_at(x, z); if (body < 0) continue;
                if (double e; WB[body].told && shore_corner(x, z, e)) continue;      // (its edge is the shore's own there, cut into the squares: build_tile)
                const float L = (float)water_level(rd, body, x, z), T = L - (float)WATER_MARGIN;
                const bool wide = WB[body].out || (off && WB[body].lake);
                double fixedsum = 0, wetsum = 0, over = 0;                             // over: what the corners that stay as they are lift the ground here above the water
                for (int q = 0; q < 3; q++) {
                    const bool fx = fixed && fixed[vs[q]];
                    if (fx) fixedsum += w[q];
                    if (wet[vs[q]]) wetsum += w[q];
                    else if (!fx && w[q] > 0.08 && P[vs[q]].y <= L + (wide ? WATER_SHELF_FAR : WATER_SHELF)) { cap[vs[q]] = m_min(cap[vs[q]], T); lvl[vs[q]] = m_min(lvl[vs[q]], L); }      // a low bank: to the shelf
                    else over += w[q] * (P[vs[q]].y - T);
                }
                if (fixedsum > 0.5) continue;                                         // (the railway's own bank across the water: not the water's)
                any = true;
                if (over <= 0) continue;
                const double Y = wetsum > 0.08 ? T - over / wetsum : -1e30;           // where the corners in the water must lie for the ground here to be under it
                for (int q = 0; q < 3; q++) if (wet[vs[q]]) cap[vs[q]] = m_min(cap[vs[q]], (float)m_max(Y, L - WATER_DMAX));
                if (Y < L - WATER_DMAX) for (int q = 0; q < 3; q++) if (w[q] > 0.08 && !wet[vs[q]] && !(fixed && fixed[vs[q]])) { cap[vs[q]] = m_min(cap[vs[q]], T); lvl[vs[q]] = m_min(lvl[vs[q]], L); }
            }
    };
    for (int j = 0; j + 1 < R; j++)
        for (int i = 0; i + 1 < C; i++) {
            if (noCell && noCell[j * C + i]) continue;
            const int a = j * C + i, b = a + 1, d = a + C, e = d + 1;
            tri(a, b, e); tri(a, e, d);
        }
    if (any) for (int v = 0; v < R * C; v++) {
        if (wet[v] && !shore[v]) cap[v] = m_min(cap[v], lvl[v] - (float)WATER_DEEP);
        if (cap[v] < P[v].y) P[v].y = cap[v];
    }
    el_free(cap); el_free(wet); el_free(shore); el_free(fx);
    return any;
}
// The water's surface over one triangle of the ground (la, lb, lc the water's level at its corners: 1e30 at a corner the
// water has not touched, which takes the lowest of the others'), added to `out` as triangles turned the way the ground's
// is. Where a corner lies deep (the bed beside a bank) the surface is what of the triangle lies below the level: it ends
// where the ground comes up through it. Where all three corners lie at the surface or just under it (water narrower than
// the mesh, which leaves the whole triangle a shelf at the water's level) the surface is cut to the mapped outline itself:
// the triangle in pieces 5 m or so across, each wholly in the water laid whole (a row of them as one), each that the
// outline passes through cut where it passes (found by halving, to a sixth of a metre).
const double WATER_SHALLOW = 0.35;
static void water_fill(Vec<V3>& out, V3 a, V3 b, V3 c, float la, float lb, float lc) {
    const float lmin = m_min(la, m_min(lb, lc)); if (lmin > 1e29f) return;
    const V3 p[3] = {a, b, c}; const double L[3] = {la > 1e29f ? lmin : la, lb > 1e29f ? lmin : lb, lc > 1e29f ? lmin : lc};
    if (p[0].y < L[0] - WATER_SHALLOW || p[1].y < L[1] - WATER_SHALLOW || p[2].y < L[2] - WATER_SHALLOW) {
        V3 poly[4]; int n = 0;
        for (int k = 0; k < 3; k++) {
            const int m = (k + 1) % 3; const double fk = p[k].y - L[k], fm = p[m].y - L[m];
            if (fk < 0) poly[n++] = V3{p[k].x, L[k], p[k].z};
            if ((fk < 0) != (fm < 0)) { const double t = fk / (fk - fm); poly[n++] = V3{p[k].x + (p[m].x - p[k].x) * t, L[k] + (L[m] - L[k]) * t, p[k].z + (p[m].z - p[k].z) * t}; }
        }
        for (int k = 1; k + 1 < n; k++) { out.push(poly[0]); out.push(poly[k]); out.push(poly[k + 1]); }
        return;
    }
    auto at = [&](double u, double v) { const double w = 1 - u - v; return V3{a.x * w + b.x * u + c.x * v, L[0] * w + L[1] * u + L[2] * v, a.z * w + b.z * u + c.z * v}; };
    auto tri3 = [&](V3 q0, V3 q1, V3 q2) { if (m_abs((q1.x - q0.x) * (q2.z - q0.z) - (q1.z - q0.z) * (q2.x - q0.x)) > 1e-4) { out.push(q0); out.push(q1); out.push(q2); } };
    const double bx0 = m_min(a.x, m_min(b.x, c.x)), bx1 = m_max(a.x, m_max(b.x, c.x)), bz0 = m_min(a.z, m_min(b.z, c.z)), bz1 = m_max(a.z, m_max(b.z, c.z));
    if (!water_sides_in(bx0, bz0, bx1, bz1)) { if (in_water((a.x + b.x + c.x) / 3, (a.z + b.z + c.z) / 3)) tri3(at(0, 0), at(1, 0), at(0, 1)); return; }
    const double len = m_sqrt(m_max((b.x - a.x) * (b.x - a.x) + (b.z - a.z) * (b.z - a.z), m_max((c.x - b.x) * (c.x - b.x) + (c.z - b.z) * (c.z - b.z), (a.x - c.x) * (a.x - c.x) + (a.z - c.z) * (a.z - c.z))));
    int N = (int)(len / 5.0) + 1; N = N > 8 ? 8 : N;
    bool wet[9][9]; int nw = 0, np = 0;
    for (int j = 0; j <= N; j++) for (int i = 0; i + j <= N; i++) { const V3 q = at((double)i / N, (double)j / N); wet[j][i] = in_water(q.x, q.z); nw += wet[j][i]; np++; }
    if (!nw) return;
    if (nw == np) { tri3(at(0, 0), at(1, 0), at(0, 1)); return; }
    // where the outline passes between a point in the water and one out of it (always sought from the wet one, so that the two pieces either side of a line agree)
    auto cross = [&](int i0, int j0, int i1, int j1) {
        double u0 = (double)i0 / N, v0 = (double)j0 / N, u1 = (double)i1 / N, v1 = (double)j1 / N;
        if (!wet[j0][i0]) { double t = u0; u0 = u1; u1 = t; t = v0; v0 = v1; v1 = t; }
        for (int k = 0; k < 5; k++) { const double um = (u0 + u1) / 2, vm = (v0 + v1) / 2; const V3 q = at(um, vm); if (in_water(q.x, q.z)) { u0 = um; v0 = vm; } else { u1 = um; v1 = vm; } }
        return at((u0 + u1) / 2, (v0 + v1) / 2);
    };
    for (int j = 0; j < N; j++) {
        // the pieces of this row in turn: an upright one (i, j), (i + 1, j), (i, j + 1), then the one between it and the next, (i + 1, j), (i + 1, j + 1), (i, j + 1)
        int run = -1; const int T = 2 * (N - j) - 1;
        for (int t = 0; t <= T; t++) {
            int ci[3], cj[3]; bool whole = false;
            if (t < T) {
                const int i = t / 2;
                if (t % 2 == 0) { ci[0] = i; cj[0] = j; ci[1] = i + 1; cj[1] = j; ci[2] = i; cj[2] = j + 1; }
                else { ci[0] = i + 1; cj[0] = j; ci[1] = i + 1; cj[1] = j + 1; ci[2] = i; cj[2] = j + 1; }
                const int k = wet[cj[0]][ci[0]] + wet[cj[1]][ci[1]] + wet[cj[2]][ci[2]];
                whole = k == 3;
                if (k == 1 || k == 2) {
                    V3 poly[5]; int n = 0;
                    for (int e = 0; e < 3; e++) { const int f = (e + 1) % 3; if (wet[cj[e]][ci[e]]) poly[n++] = at((double)ci[e] / N, (double)cj[e] / N); if (wet[cj[e]][ci[e]] != wet[cj[f]][ci[f]]) poly[n++] = cross(ci[e], cj[e], ci[f], cj[f]); }
                    for (int e = 1; e + 1 < n; e++) tri3(poly[0], poly[e], poly[e + 1]);
                }
            }
            if (whole && run < 0) run = t;
            if (!whole && run >= 0) {       // the pieces run..t - 1, all in the water, as one
                const int t1 = t - 1, il = run / 2, ir = t1 / 2;
                const V3 bl = at((double)(il + (run % 2)) / N, (double)j / N), tl = at((double)il / N, (double)(j + 1) / N);
                const V3 br = at((double)(ir + 1) / N, (double)j / N), tr = at((double)(ir + (t1 % 2)) / N, (double)(j + 1) / N);
                tri3(bl, br, tr); tri3(bl, tr, tl);
                run = -1;
            }
        }
    }
}
static void water_emit(MeshBuilder& mb, const Vec<V3>& tris, V3 anchor) {
    const V3 up = {0, 1, 0}; const Col c = world_water_colour(0.5);
    for (int i = 0; i + 2 < tris.n; i += 3) mb.tri(mb.vert(tris[i] - anchor, up, c), mb.vert(tris[i + 1] - anchor, up, c), mb.vert(tris[i + 2] - anchor, up, c));
}
void (*WORLD_AUDIT_TRI)(V3 a, V3 b, V3 c, Col ca, Col cb, Col cc, int kind) = nullptr;
static void audit_tris(const MeshBuilder& mb, int i0, int i1, V3 anchor, int kind) {
    if (!WORLD_AUDIT_TRI) return;
    for (int i = i0; i + 2 < i1; i += 3) {
        const Vertex &a = mb.v[mb.io[i]], &b = mb.v[mb.io[i + 1]], &c = mb.v[mb.io[i + 2]];
        WORLD_AUDIT_TRI(V3{a.p[0], a.p[1], a.p[2]} + anchor, V3{b.p[0], b.p[1], b.p[2]} + anchor, V3{c.p[0], c.p[1], c.p[2]} + anchor,
                        Col{a.c[0], a.c[1], a.c[2], 255}, Col{b.c[0], b.c[1], b.c[2], 255}, Col{c.c[0], c.c[1], c.c[2], 255}, kind);
    }
}
// The water near a place: the lowest surface among the bodies whose outline holds (x, z) or lies within about r of it
// (1e30: none). A building by the water's edge carries its walls down to it: the ground as drawn falls to the water
// within the last cell of its mesh, where world_ground has the data's.
double world_water_near(const RouteData& rd, double x, double z, double r) {
    if (!AREAS) return 1e30;
    if (WFOR != AREAS || WGEN != LINE_GEN) water_setup();
    bool any = false;
    for (int c = 0; c < 4 && !any; c++) any = water_slot((int)m_floor((x + (c & 1 ? r : -r)) / WATER_CELL), (int)m_floor((z + (c & 2 ? r : -r)) / WATER_CELL), false) >= 0;
    if (!any) return 1e30;
    static const double RING[8][2] = {{1, 0}, {0.7071, 0.7071}, {0, 1}, {-0.7071, 0.7071}, {-1, 0}, {-0.7071, -0.7071}, {0, -1}, {0.7071, -0.7071}};
    double best = 1e30;
    for (int k = 0; k < 17; k++) {
        const double q = k == 0 ? 0 : k <= 8 ? r * 0.5 : r, px = x + (k ? RING[(k - 1) % 8][0] * q : 0), pz = z + (k ? RING[(k - 1) % 8][1] * q : 0);
        const int b = water_at(px, pz);
        if (b >= 0) best = m_min(best, water_level(rd, b, px, pz));
    }
    return best;
}
// A point of the wide ground's net as it is drawn, before the mapped water brings it down: the data's ground, the lake's bed where the data has the lake (`lake`; on the shore of
// 1950, route.h, the lake is all that lies below its surface as drawn), the Harrison Street yard's bed.
// (After 0.3.15) The wide ground goes down to a street in its dip under a bridge of ours (bridge_dip). Its triangles reach in over the strip's outer part and are drawn there uncut,
// from 55 m out (TILE_IN), and a street that is dug deep is still well under the land there: Northwestern Avenue, Racine (73.23 mi), 1.2 m under it 55 m west of the track, had a
// triangle of that land standing 0.9 m up through its roadway. Where a street lies 0.3 m or more under the land in its dip, 29 m or more from our track (DIP_CUTS, by the scene's
// own streets: dip_lids_init), the wide ground's nodes are cut down to it as the strip's ground is (cut_ground); nothing is changed anywhere else.
struct RoadCut { float x, z, y, reach, maxd; };      // where the streets run near a section, for cutting the ground down to them (gather_cuts); maxd: the deepest it may cut
static double cut_ground_n(const RoadCut* cuts, int n, double x, double z, double y);
struct DipLid { double x, z, r; int first, n; };
static Vec<RoadCut> DIP_CUTS; static Vec<DipLid> DIP_LIDS;
static double wide_dip(double x, double z, double h) {
    for (int i = 0; i < DIP_LIDS.n; i++) { const DipLid& l = DIP_LIDS[i]; if ((x - l.x) * (x - l.x) + (z - l.z) * (z - l.z) < l.r * l.r) h = cut_ground_n(DIP_CUTS.d + l.first, l.n, x, z, h); }
    return h;
}
static V3 wide_node(const RouteData& rd, int gi, int gj, bool* lake) {
    Undug land;                                                  // (a railroad's cutting is cut into the squares, build_tile, not into their corners)
    const double x = rd.gx0 + gi * rd.gstep, z = rd.gz0 + gj * rd.gstep, g = grid_at(rd, gi, gj) * 0.1 + rd.gbase; double sw; shore1950_zone(x, z, &sw); if (far_ground_own(x, z)) sw = 1;
    // (the lake's edge of 1950, where it is told: shore_land.h. Until 0.3.55 it was today's, and between Kenosha and Racine the land's last height, carried on over the water, stood out into the lake)
    // (past the columns that the main line's grid holds the table's own height, where it says one: it lies under other railroads' rails there)
    double e = 0; const int k = shore_corner(x, z, e); const double h = k != SHORE_LAND ? g : &rd == &route_howard_dempster && !grid_stored(rd, gi, gj) ? e : m_max(g, e);
    const bool under = k == SHORE_LAKE || (k != SHORE_LAND && h < LAKE_LEVEL + (LAKE_SURFACE + 0.02 - LAKE_LEVEL) * sw); if (lake) *lake = under;
    return V3{x, under ? m_min(h, LAKE_SURFACE + 0.02 - 1.52 * (1 - sw)) : wide_dip(x, z, yard_cap(x, z, h)), z};
}
// how far below the data's ground the wide ground's triangle over a place is drawn for that: by its three corners, as it is drawn (0 away from every such street)
static double wide_dip_over(const RouteData& rd, double x, double z) {
    bool near = false; for (int i = 0; i < DIP_LIDS.n && !near; i++) { const DipLid& l = DIP_LIDS[i]; const double r = l.r + 1.5 * rd.gstep; near = (x - l.x) * (x - l.x) + (z - l.z) * (z - l.z) < r * r; }
    if (!near) return 0;
    const double fx = (x - rd.gx0) / rd.gstep, fz = (z - rd.gz0) / rd.gstep; const int i = (int)m_floor(fx), j = (int)m_floor(fz); if (i < 0 || j < 0 || i >= rd.gnx - 1 || j >= rd.gnz - 1) return 0;
    double d[4]; for (int k = 0; k < 4; k++) { const double nx = rd.gx0 + (i + (k & 1)) * rd.gstep, nz = rd.gz0 + (j + (k >> 1)) * rd.gstep, h = yard_cap(nx, nz, grid_at(rd, i + (k & 1), j + (k >> 1)) * 0.1 + rd.gbase); d[k] = h - wide_dip(nx, nz, h); }
    const double u = fx - i, v = fz - j; return u >= v ? d[0] + u * (d[1] - d[0]) + v * (d[3] - d[1]) : d[0] + v * (d[2] - d[0]) + u * (d[3] - d[2]);
}
// Along the lake's shore the wide ground goes down to that bed, by its own triangles (grid_height's): its height at a place there, and `y` where no corner of the square lies under the lake
static double lake_bed(const RouteData& rd, double x, double z, double y, bool* lake = nullptr) {
    if (lake) *lake = false; const double fx = (x - rd.gx0) / rd.gstep, fz = (z - rd.gz0) / rd.gstep; const int i = (int)m_floor(fx), j = (int)m_floor(fz); if (i < 0 || j < 0 || i >= rd.gnx - 1 || j >= rd.gnz - 1) return y;
    const bool near = shore_near(x, z) && (shore_says(rd, i, j) & 1); if (!near && grid_height(rd, x, z) > LAKE_SURFACE + 3) return y;      // (the bed is drawn at most 2.6 m below the data's ground; but where the shore of 1950 is the lake's, whatever has been filled since)
    ShoreCut cut; double land; const bool edge = near && shore_square(rd.gx0 + i * rd.gstep, rd.gz0 + j * rd.gstep, cut); if (edge && shore_ground(rd, x, z, land)) return land;      // (a square that the water's edge cuts: on its land, or beyond in the water)
    bool any = false, l; double h[4]; for (int k = 0; k < 4; k++) { h[k] = wide_node(rd, i + (k & 1), j + (k >> 1), &l).y; any = any || l; }
    if (!any) return y;
    if (lake) *lake = true; const double u = fx - i, v = fz - j, bed = u >= v ? h[0] + u * (h[1] - h[0]) + v * (h[3] - h[1]) : h[0] + v * (h[2] - h[0]) + u * (h[3] - h[2]); return edge ? m_min(bed, LAKE_SURFACE - 0.3) : bed;
}
// How far the water has brought the ground down at a place (0 away from every outline), by the wide grid's own triangles,
// as the far tiles draw them (the strip by the track has its own, finer mesh: near enough for what this is asked for).
// What stands on world_ground beside the water is carried down by it: a street's bank to its foot, a tree.
// It goes by the fall at the corners of the grid's square, which is kept once worked out: a street by the water asks for the same one some
// fifty times (until 0.2.99 each time afresh: a street of 6 points at Racine took 20 ms to lay, and the trees there 10).
static const WDrop* water_square(const RouteData& rd, double x, double z, double& u, double& v) {      // (and where in it the place lies)
    if (!AREAS) return nullptr;
    if (WFOR != AREAS || WGEN != LINE_GEN) water_setup();
    if (!water_sides_in(x - 60, z - 60, x + 60, z + 60)) return nullptr;
    const double fx = m_clamp((x - rd.gx0) / rd.gstep, 0, rd.gnx - 1.001), fz = m_clamp((z - rd.gz0) / rd.gstep, 0, rd.gnz - 1.001);
    const int i = (int)fx, j = (int)fz; u = fx - i; v = fz - j;
    WDrop& K = WDROP[(i & 15) | (j & 15) << 4];
    if (K.i != i + 1 || K.j != j + 1 || WBUSY) {
        V3 LP[16]; float LV[16]; double Y0[16];
        for (int b = 0; b < 4; b++)
            for (int a = 0; a < 4; a++) { LP[b * 4 + a] = wide_node(rd, i - 1 + a, j - 1 + b); Y0[b * 4 + a] = LP[b * 4 + a].y; }
        K = {i + 1, j + 1, water_caps(rd, 4, 4, LP, nullptr, nullptr, LV), 0, 0, 0, 0, {}, {}};
        if (K.any) { K.d00 = Y0[5] - LP[5].y; K.d10 = Y0[6] - LP[6].y; K.d01 = Y0[9] - LP[9].y; K.d11 = Y0[10] - LP[10].y; for (int q = 0; q < 4; q++) { const int c = 5 + (q & 1) + (q >> 1) * 4; K.y[q] = LP[c].y; K.l[q] = LV[c]; } }
    }
    return K.any ? &K : nullptr;
}
static double water_drop(const RouteData& rd, double x, double z) {
    double u, v; const WDrop* K = water_square(rd, x, z, u, v); if (!K) return 0;
    return u >= v ? K->d00 + u * (K->d10 - K->d00) + v * (K->d11 - K->d10) : K->d00 + v * (K->d01 - K->d00) + u * (K->d11 - K->d01);
}
// How deep the water as drawn lies over a place in a triangle of the ground (0 or less where there is none), by water_fill's own rule: the corners' heights and
// the water's levels at them, and the place's weights in the triangle.
static double water_over(double x, double z, double y0, double y1, double y2, double l0, double l1, double l2, double w0, double w1, double w2) {
    const double lmin = m_min(l0, m_min(l1, l2)); if (lmin > 1e29) return 0;
    const double a = l0 > 1e29 ? lmin : l0, b = l1 > 1e29 ? lmin : l1, c = l2 > 1e29 ? lmin : l2, d = a * w0 + b * w1 + c * w2 - (y0 * w0 + y1 * w1 + y2 * w2);
    return y0 < a - WATER_SHALLOW || y1 < b - WATER_SHALLOW || y2 < c - WATER_SHALLOW ? d : in_water(x, z) ? m_max(d, 0.01) : 0;
}
static double tile_water(const RouteData& rd, double x, double z) {      // over the wide ground
    double u, v; const WDrop* K = water_square(rd, x, z, u, v); if (!K) return 0; const double* y = K->y; const float* l = K->l;
    return u >= v ? water_over(x, z, y[0], y[1], y[3], l[0], l[1], l[3], 1 - u, u - v, v) : water_over(x, z, y[0], y[2], y[3], l[0], l[2], l[3], 1 - v, v - u, u);
}
static bool water_close(double x, double z, double r) {      // is an outline's side within about r of the place
    if (!AREAS) return false;
    if (WFOR != AREAS || WGEN != LINE_GEN) water_setup();
    return water_sides_in(x - r, z - r, x + r, z + r);
}
// the water over the strip of the section just built (build_terrain leaves it here)
static Vec<V3> WFILL;
static void build_water(MeshBuilder& mb, V3 anchor) { water_emit(mb, WFILL, anchor); WFILL.n = 0; }
static Col grass(double h, double h2, double steep, double dry);
// the ground's colour at a place: lawn or prairie, the city's yards and paving, or a cemetery's or a park's green
static Col beach_sand(double h, double above);
static Col ground_colour(double x, double z, double s, double h, double h2, double steep) {
    Col g = grass(h, h2, steep, prairie(s)); const int cover = far_cover(x, z);      // (what a far area's table says of the ground there: far_city.h)
    if (cover == FAR_PLAIN_LAND) return SE.snow ? rgb(0.84, 0.86, 0.90) : fields_far();      // (as src/sim.cpp, build_far_ground)
    if (SE.snow) return g;
    if (in_yard(x, z)) return rgb(0.27 + 0.04 * h, 0.26 + 0.04 * h, 0.25 + 0.035 * h);   // the Harrison Street yard's cinders
    int a = area_at(x, z, true);                                             // (under a water body's outline the ground keeps the land's own colour: the water's surface alone is blue)
    if (a == 4) return rgb(0.44 + 0.04 * h, 0.42 + 0.04 * h, 0.39 + 0.03 * h);  // a schoolyard: cinders and asphalt
    if (a == 5) return rgb(g.r / 255.0 * 0.95, g.g / 255.0 * 1.10, g.b / 255.0 * 0.90);   // a playing field, mown
    if (a == 1) return rgb(g.r / 255.0 * 0.72, g.g / 255.0 * 0.86, g.b / 255.0 * 0.74);
    if (a == 2) return g;
    if (cover == FAR_LAWN) return g;
    if (cover == FAR_SAND) return beach_sand(h, grid_height(line_route(), x, z) - LAKE_SURFACE);
    if (cover && cover * 0.01 > urban(s)) return blend(g, rgb(0.42 + 0.06 * h, 0.405 + 0.055 * h, 0.375 + 0.045 * h), cover * 0.01 * (0.94 + 0.06 * h2));
    double u = urban(s) * (0.80 + 0.20 * h2);
    return blend(g, rgb(0.43 + 0.05 * h, 0.42 + 0.05 * h, 0.39 + 0.04 * h), u);
}
static Col grass(double h, double h2, double steep, double dry) {
    if (SE.snow) return blend(snowc(h2), rgb(0.47, 0.44, 0.38), steep * 0.35 + 0.05 * h);
    double g = 0.85 + 0.2 * h + 0.15 * h2;
    dry *= 0.55 + 0.45 * h2;
    Col c = rgb((0.30 + 0.16 * steep + 0.20 * dry) * g, (0.42 - 0.06 * steep + 0.03 * dry) * g, (0.19 + 0.05 * steep + 0.03 * dry) * g);
    if (SE.green < 1) c = blend(c, rgb(0.50 * g, 0.44 * g, 0.27 * g), 1 - SE.green);      // dead grass
    else c = rgb(c.r / 255.0 * (2 - SE.green), c.g / 255.0 * (0.4 + 0.6 * SE.green) * 1.0, c.b / 255.0 * (2 - SE.green));
    return c;
}
static Col bankc() { return grass(0.5, 0.5, 0.3, 0); }
// a beach's sand, `above` metres over the lake's drawn surface: wet and darker at the water's edge and under the water
static Col beach_sand(double h, double above) {
    const double dry = m_clamp((above - 0.15) / 0.5, 0, 1), g = 0.94 + 0.1 * h;
    return rgb((0.64 + 0.18 * dry) * g, (0.58 + 0.17 * dry) * g, (0.46 + 0.14 * dry) * g);
}
Col world_sandy(Col land, double away, double over) { const double t = m_clamp((48 - away) / 36, 0, 1) * (1 - m_clamp((over - 2.5) / 4.5, 0, 1)); return t > 0 ? blend(land, beach_sand(0.5, 1.0), 0.85 * t) : land; }
Col world_wet_sand(Col land, double over) { return blend(beach_sand(0.5, 0.25), land, 0.15 + 0.5 * m_clamp((over - 2.5) / 5, 0, 1)); }
static const Col CONCRETE = {168, 163, 150, 255}, COPING = {186, 182, 170, 255};      // weathered mass concrete, warm grey

// Between Chicago Avenue and Armitage the outer pair of the four tracks is drawn as side tracks
// (tools/old_l.py), one outside ours and one outside the southbound: how far outside, at s (0 elsewhere).
// The structure there is one structure: its bents (and the walk by the subway's incline) take in the outer pair.
static double outer_w(double s) {
    if (OUTER_PAIR[1] <= OUTER_PAIR[0]) return 0;
    double a = m_clamp((s - (OUTER_PAIR[0] - 60)) / 60, 0, 1), b = m_clamp((OUTER_PAIR[1] + 60 - s) / 60, 0, 1), w = m_min(a, b);
    return OUTER_PAIR[2] * w * w * (3 - 2 * w);
}
// The 'L' had no walk and no railing outside its tracks: photographs of the North Side main line in
// the 1950s and 1960s show the ties ending a little past the outer rail and nothing at the edge of the
// structure between stations (docs/DATA.md). Only about the State Street subway's two inclines (1943)
// does a photograph show a plank walk with a railing, both times outside the west track (side -1):
// south of Armitage in the mid-1950s, and at 16th Street in 1968. How far it ran is ASSUMED: along the
// split bents (17th to 14th Street), and from 150 m south to 100 m north of the top of the incline
// south of Armitage. No station stands within either stretch.
static bool incline_walk(double s, int side) {
    if (side > 0) return false;
    return (s > SPLIT_BENTS[0] && s < SPLIT_BENTS[1]) || (s > ROUTE_SUBWAY_PORTAL - 150 && s < ROUTE_SUBWAY_PORTAL + 100);
}
struct RoadCut;
static double cut_ground(const Vec<RoadCut>& cuts, double x, double z, double y);
// The strip's two rows along each abutment's wall in the section being built, as the ground was laid: for each column
// across it, the same place twice, at the height of the bank behind the wall and of the ground before it. The wall is
// built from these (rail_abutments), so it stands on exactly the ground that is drawn.
struct AbutRow { int span, end, n; double lat[32]; int src[32]; V3 back[32], front[32]; float water[32]; };      // water: its level there (1e30: none)
static Vec<AbutRow> ABUT_ROWS;
static Vec<RowTri> FIELD_TRIS;      // the strip's triangles with a field on them, of the section just built (build_terrain leaves them here for build_farmland)
// The strip's points for one section, as they are drawn: laid out in rows across the track, cut down to the streets and to the other tracks, held up behind the abutments' walls and
// brought under the water. The mesh is made of them (build_terrain), and they are kept with the section for what is to stand on that ground (world_stand).
struct StripNet { int R, NC; double rows[72]; int rowAb[72], rowSide[72]; V3* P; bool *U, *FX; float* LV; unsigned char* NOC; bool watery; void release() { el_free(P); el_free(U); el_free(FX); el_free(LV); el_free(NOC); } };
static void strip_net(StripNet& net, const RouteData& rd, double s0, const Vec<RoadCut>& cuts, Vec<AbutRow>& ABUT_ROWS) {
    Undug land;                                                  // (a railroad's cutting is cut into the cells, StripDug, not into their corners)
    const int NJ = (int)(SECTION_LEN / 10);
    double lat[32]; int src[32];
    const int NC = net.NC = strip_cols(rd, s0, lat, src);
    // Rows across the strip every 10 m, with one extra each end so normals match across section joins. Along an
    // abutment's wall the row is doubled, the same places at two heights, so the ground steps straight down there
    // instead of sloping out under the bridge; and about a bridge on the slant the rows lie on the slant (shear_at).
    double* const rows = net.rows; int *const rowAb = net.rowAb, *const rowSide = net.rowSide; int R = 0;
    for (int j = -1; j <= NJ + 1; j++) { rowAb[R] = -1; rowSide[R] = 0; rows[R++] = s0 + j * 10.0; }
    ABUT_ROWS.n = 0;
    for (int i = 0; i < rd.nspans && i < 256; i++) {
        if (rd.spans[i].kind != SPAN_BRIDGE) continue;
        for (int e = 0; e < 2; e++) {
            double face = ABUTS[i][e].face;
            if (face < s0 + 0.5 || face >= s0 + SECTION_LEN - 0.5 || R > 68) continue;      // (a step right on a section join stays a slope)
            int near = -1;
            for (int k = 2; k < R - 2; k++) if (rowAb[k] < 0 && m_abs(rows[k] - face) < 5.0 && (near < 0 || m_abs(rows[k] - face) < m_abs(rows[near] - face))) near = k;
            if (near >= 0) { for (int k = near; k < R - 1; k++) { rows[k] = rows[k + 1]; rowAb[k] = rowAb[k + 1]; rowSide[k] = rowSide[k + 1]; } R--; }
            int at = 1;
            while (at < R - 1 && rows[at] < face) at++;
            for (int k = R + 1; k > at + 1; k--) { rows[k] = rows[k - 2]; rowAb[k] = rowAb[k - 2]; rowSide[k] = rowSide[k - 2]; }
            // (in the order the rows run: the street's side first at a bridge's far end, the bank's side first at its near end)
            rows[at] = rows[at + 1] = face; rowAb[at] = rowAb[at + 1] = i * 2 + e; rowSide[at] = e ? -1 : 1; rowSide[at + 1] = e ? 1 : -1; R += 2;
        }
    }
    // and a row at each knot of a station's bench (its ends, and where it has eased in and out)
    for (int q = 0, sec = (int)((s0 + 1) / SECTION_LEN); PLAT_SEC && sec < PLAT_NSEC && q < PLAT_PER_SEC; q++) {
        const int pi = PLAT_SEC[sec * PLAT_PER_SEC + q]; if (pi < 0) break;
        if (PLATS[pi].high) continue;
        double kn[4]; bench_knots(PLATS[pi], kn);
        for (int e = 0; e < 4; e++) {
            if (kn[e] < s0 + 0.5 || kn[e] > s0 + SECTION_LEN - 0.5 || R >= 62) continue;
            bool have = false; for (int k = 0; k < R; k++) if (m_abs(rows[k] - kn[e]) < 0.5) have = true;
            if (have) continue;
            int at = 1; while (at < R - 1 && rows[at] < kn[e]) at++;
            for (int k = R; k > at; k--) { rows[k] = rows[k - 1]; rowAb[k] = rowAb[k - 1]; rowSide[k] = rowSide[k - 1]; }
            rows[at] = kn[e]; rowAb[at] = -1; rowSide[at] = 0; R++;
        }
    }
    V3* P = (V3*)el_alloc(sizeof(V3) * (usize)(R * NC));
    bool* U = (bool*)el_alloc(sizeof(bool) * (usize)(R * NC));
    bool* FX = (bool*)el_alloc(sizeof(bool) * (usize)(R * NC));                 // the railway's own formation, where it is not carried on a bridge: not the water's to lower
    // A surveyed column's height, cut down to any street beside it (but not at the strip's edge, which must meet the wide
    // grid). About an abutment the bank's section is held behind the wall and the street's before it, each taken, cut and
    // all, from where it is held (bank_ground does the same for the ground as asked for elsewhere).
    auto cut = [&](V3 p, int i) { return i == 0 || i == NC - 1 ? p.y : cut_ground(cuts, p.x, p.z, p.y); };
    auto surveyed = [&](double s, V3 p, int k, int i, const Abut* on, int which) {
        double d = which > 0 ? 0.0 : -1e-9; const Abut* a = on ? on : abut_near(rd, s, p, d);
        V3 q = p; q.y = route_ground(rd, s, k);
        if (!a) return cut(q, i);
        double sw = s - d * a->dir;
        V3 pb = p + a->t * ((a->hb - d) * a->dir), pf = p + a->t * ((-a->hf - d) * a->dir);
        pb.y = route_ground(rd, sw + a->hb * a->dir, k); pf.y = route_ground(rd, sw - a->hf * a->dir, k);
        if (!abut_banks(rd, *a, k) || pb.y - pf.y < 0.5) return cut(q, i);        // (no bank of the railway's here: the ground runs through)
        return d >= 0 ? cut(pb, i) : cut(pf, i);
    };
    for (int j = 0; j < R; j++) {
        double sp = rows[j], lo, hi, T = shear_at(rd, sp, lo, hi);
        const Abut* on = rowAb[j] >= 0 ? &ABUTS[rowAb[j] / 2][rowAb[j] % 2] : nullptr;
        Frame f0 = route_frame(rd, sp);
        strip_cols(rd, sp, lat, src);
        AbutRow* ar = nullptr;
        if (on) { for (int k = 0; k < ABUT_ROWS.n; k++) if (ABUT_ROWS[k].span == rowAb[j] / 2 && ABUT_ROWS[k].end == rowAb[j] % 2) ar = &ABUT_ROWS[k];
                  if (!ar) { ABUT_ROWS.push(AbutRow{}); ar = &ABUT_ROWS[ABUT_ROWS.n - 1]; ar->span = rowAb[j] / 2; ar->end = rowAb[j] % 2; ar->n = NC; } }
        for (int i = 0; i < NC; i++) {
            // where this point of the row lies along the line, and there, in the place of the column across the strip
            double s = on ? sp + on->tan * m_clamp(lat[i], on->lo, on->hi) : sp + T * m_clamp(lat[i], lo, hi), l = lat[i];
            Frame f = s == sp ? f0 : route_frame(rd, s);
            if (s != sp && src[i] != COL_GRID) { double l2[32]; int s2[32]; if (strip_cols(rd, s, l2, s2) == NC) l = l2[i]; }
            V3 p = on ? abut_point(*on, l) : f.p + f.r * l;
            const int half = rd.noffs / 2; const bool formation = src[i] == COL_FORM_L || src[i] == COL_FORM_R;
            bool under = on ? rowSide[j] < 0 : span_under(rd, s, p) >= 0;
            if (src[i] == COL_GRID) { p.y = grid_height(rd, p.x, p.z) + 0.12; p.y = cut(p, i); }
            else if (src[i] >= 0) p.y = surveyed(s, p, src[i], i, on, rowSide[j]);
            else if (src[i] == COL_NAT_L || src[i] == COL_NAT_R) { NatProf np; nat_profile(rd, s, src[i] == COL_NAT_R ? 1 : -1, np); p.y = nat_at(np, m_abs(l)); p.y = cut(p, i); }      // (a station's bench: its slope's foot)
            else if (!under) p.y = f.p.y - form_drop(s);                          // the formation: under the tracks the ground is the railway's own
            else {
                double gl = surveyed(s, p, half - 1, i, on, rowSide[j]), gr = surveyed(s, p, half, i, on, rowSide[j]);
                double u = m_clamp((l - form_l(rd, s)) / (FORM_R - form_l(rd, s)), 0, 1);
                p.y = gl + (gr - gl) * u;
                const int sp2 = on ? rowAb[j] / 2 : span_under(rd, s, p);          // (no higher than the street comes out either side: under_span_low)
                if (sp2 >= 0 && rd.spans[sp2].s1 - rd.spans[sp2].s0 <= LONG_SPAN) {
                    const Abut& a0 = ABUTS[sp2][0]; const double widen = -route_left(rd, s) - TRACK_SPACING; double low = 1e30;
                    for (int k = half - 3; k <= half + 2; k++) {
                        if (k < 0 || k >= rd.noffs) continue;
                        const double lk = k < half ? rd.offs[k] - widen : rd.offs[k], sk = s + a0.tan * (m_clamp(lk, a0.lo, a0.hi) - m_clamp(l, a0.lo, a0.hi));
                        Frame fk = route_frame(rd, sk); V3 pk = fk.p + fk.r * lk;
                        low = m_min(low, surveyed(sk, pk, k, i, on, rowSide[j]));
                    }
                    p.y = m_min(p.y, m_max(low, f.p.y - 7.5));
                }
                p.y = cut(p, i);
            }
            if (!formation) p.y = yard_cap(p.x, p.z, p.y, on && rowSide[j] > 0);      // (the Harrison Street yard's bed; the cuts down to other tracks)
            P[j * NC + i] = p; U[j * NC + i] = under; FX[j * NC + i] = formation && !under;
            if (ar) { ar->lat[i] = l; ar->src[i] = src[i]; (rowSide[j] > 0 ? ar->back[i] : ar->front[i]) = p; }
        }
    }
    // The water (water_caps): the ground brought under it wherever an outline passes, the extra row at each end taken in
    // so that two sections make the same of the row they share; an abutment's rows as they then lie; and its surface
    // over the cells that are drawn (left for build_water).
    float* LV = (float*)el_alloc(sizeof(float) * (usize)(R * NC));
    unsigned char* NOC = (unsigned char*)el_alloc((usize)(R * NC));
    for (int j = 0; j + 1 < R; j++)
        for (int i = 0; i + 1 < NC; i++) {
            const V3 &pa = P[j * NC + i], &pb = P[j * NC + i + 1], &pd = P[(j + 1) * NC + i], &pe = P[(j + 1) * NC + i + 1];
            NOC[j * NC + i] = (rowAb[j] >= 0 && rowAb[j + 1] == rowAb[j]) || (m_abs(pa.x - pb.x) + m_abs(pa.z - pb.z) < 1e-4 && m_abs(pd.x - pe.x) + m_abs(pd.z - pe.z) < 1e-4);
        }
    auto walled_row = [&](int j) { return j + 1 < R && rowAb[j] >= 0 && rowAb[j + 1] == rowAb[j]; };                 // (the first of the two rows along an abutment's wall)
    auto same = [&](int a, int b) { return m_abs(P[a].x - P[b].x) + m_abs(P[a].z - P[b].z) < 1e-4 && m_abs(P[a].y - P[b].y) < 1e-3; };
    static Vec<unsigned char> ONE; ONE.n = 0;                                                                       // 1: one place with the same column of the next row; 2: with the next column of this row
    for (int j = 0; j < R; j++) for (int i = 0; i < NC; i++) ONE.push((unsigned char)((walled_row(j) && same(j * NC + i, (j + 1) * NC + i) ? 1 : 0) + (i + 1 < NC && same(j * NC + i, j * NC + i + 1) ? 2 : 0)));
    const bool watery = water_caps(rd, R, NC, P, FX, NOC, LV);
    // Points that lie on one another are one piece of ground, and what the water brings one of them down the others go with: the columns at a formation's edge (they stood apart, and one saw
    // through the bank beside the river at 90.68 mi, until 0.3.1), and the two rows along an abutment's wall where no bank stands. And a wing ends where the bank, going
    // out from the tracks, first comes down to WING_LEAST over the ground before it, or over the water: from there out the two are one as well, the lower of them, and no wall stands there.
    // (Until 0.3.1 the water parted them, and pieces of wing stood in Oak Creek, 82.57 mi, and out along its bank.)
    for (int j = 0; j < R && watery; j++) for (int i = 0; i < NC; i++) {
        int e = i; while (ONE[j * NC + e] & 2) e++;
        if (e == i) continue;
        double y = 1e30; float l = 1e30f; for (int k = i; k <= e; k++) { y = m_min(y, P[j * NC + k].y); l = m_min(l, LV[j * NC + k]); }
        for (; i <= e; i++) { P[j * NC + i].y = y; LV[j * NC + i] = l; }
        i = e;
    }
    for (int j = 0; j < R; j++) {
        if (!walled_row(j)) continue;
        V3 *bank = P + (rowSide[j] > 0 ? j : j + 1) * NC, *low = P + (rowSide[j] > 0 ? j + 1 : j) * NC; float *lb = LV + (bank - P), *lf = LV + (low - P);
        auto join = [&](int i) { bank[i].y = low[i].y = m_min(bank[i].y, low[i].y); lb[i] = lf[i] = m_min(lb[i], lf[i]); };
        for (int i = 0; i < NC; i++) if (ONE[j * NC + i] & 1) join(i);
        for (int sd = 0; sd < 2; sd++) {
            bool on = true;
            for (int i = NC / 2; i >= 0 && i < NC; i += sd ? 1 : -1) {
                if (src[i] == COL_FORM_L || src[i] == COL_FORM_R) continue;
                const float w = m_min(lb[i], lf[i]); on &= bank[i].y - m_max(low[i].y, w < 1e29f ? (double)w : -1e30) >= WING_LEAST;
                if (!on) join(i);
            }
        }
        for (int k = 0; k < ABUT_ROWS.n; k++) if (ABUT_ROWS[k].span == rowAb[j] / 2 && ABUT_ROWS[k].end == rowAb[j] % 2)
            for (int i = 0; i < NC; i++) { ABUT_ROWS[k].back[i] = bank[i]; ABUT_ROWS[k].front[i] = low[i]; ABUT_ROWS[k].water[i] = m_min(lb[i], lf[i]); }
    }
    net.R = R; net.P = P; net.U = U; net.FX = FX; net.LV = LV; net.NOC = NOC; net.watery = watery;
}
static void stand_keep(int idx, const StripNet& net); static void stand_paint(int idx, int i, Col c, V3 n);
// A cell of the ground that a railroad's cutting runs through (RAIL_DUG), laid in nu by nv pieces: the cell's own two triangles as its neighbours have them, with the cutting in them. at(p, q): the place of a corner of the
// pieces, at the land's height; deep(p, q): how far the cutting goes under it there (0: not at all; more than 0: a level yard's floor, so far over it), asked for up to DUG_M pieces over the cell's edges too, for the light; corner: the cell's own, as they are drawn, near and far row;
// tri(ix, Q, cut, across): one triangle of a piece, `across` the shares of the cell's width its corners lie at. False, and nothing laid: no cutting in it. floor: a level yard's ground comes into the cell: where it does the light is that of the pieces
// as they lie (the corners' own is taken over 50 m of the land as it was, and a bank by the river that the yard's floor ends in was striped dark and pale by it), and a turntable's pit is a hole in it (pit_hole), of which the light does not know; low(p, q): how far under that it is drawn.
const int DUG_M = 3;
template <class At, class Deep, class Tri, class Low> static bool dug_lay(MeshBuilder& mb, V3 anchor, const Vertex corner[4], int nu, int nv, At&& at, Deep&& deep, Tri&& tri, bool floor, Low&& low) {
    const int N = 12, M = floor ? DUG_M : 0, W = N + 1 + 2 * DUG_M; if (nu > N || nv > N) return false;
    bool any = false; for (int q = -M; q <= nv + M && !any; q++) for (int p = -M; p <= nu + M && !any; p++) any = m_abs(deep(p, q)) > 0.02 || (floor && low(p, q) > 0.2);      // (floor: so far about the cell too, as far as the light of what is done to the ground reaches)
    if (!any) return false;
    V3 Y[N + 1][N + 1]; bool in[N + 1][N + 1]; const u32 v0 = (u32)mb.v.n;
    // (floor: the net with what lies about it, as the light takes it. The water's bed may lie deep close behind its bank: it counts as a shelf a little under the surface, and what a yard fills up below that, out of sight, is nothing)
    static V3 NET[W][W]; static double MADE[W][W]; if (floor) for (int q = -M; q <= nv + M; q++) for (int p = -M; p <= nu + M; p++) { V3& a = NET[q + M][p + M]; a = at(p, q); const double v = deep(p, q); a.y += v; MADE[q + M][p + M] = a.y > LAKE_SURFACE ? m_abs(v) : 0; a.y = m_max(a.y, LAKE_SURFACE - 1.42); }
    for (int q = 0; q <= nv; q++) for (int p = 0; p <= nu; p++) { in[q][p] = m_abs(deep(p, q)) > 0.02; Y[q][p] = at(p, q); if (in[q][p]) Y[q][p].y += deep(p, q); if (floor) Y[q][p].y = pit_hole(Y[q][p].x, Y[q][p].z, Y[q][p].y - low(p, q)); }
    for (int q = 0; q <= nv; q++) for (int p = 0; p <= nu; p++) {
        const double u = (double)p / nu, v = (double)q / nv, w4[4] = {(1 - u) * (1 - v), u * (1 - v), (1 - u) * v, u * v}; double nn[3] = {0, 0, 0}, cc[3] = {0, 0, 0};
        for (int k = 0; k < 4; k++) for (int a = 0; a < 3; a++) { nn[a] += corner[k].n[a] * w4[k]; cc[a] += corner[k].c[a] * w4[k]; }
        V3 n = normalize(V3{nn[0], nn[1], nn[2]}); double gx = 0, gz = 0;
        if (floor) {
            auto net = [&](int a, int b) -> const V3& { return NET[q + M + b][p + M + a]; };
            for (int e = 1; e <= DUG_M; e++) for (int way = 0; way < 2; way++) { const int a = way ? 0 : e, b = way ? e : 0; const V3 t = net(a, b) - net(-a, -b); const double l2 = t.x * t.x + t.z * t.z; if (l2 > 1e-6) { gx += t.x * t.y / (l2 * DUG_M); gz += t.z * t.y / (l2 * DUG_M); } }
            // (at a bank's foot too, and along the line where the floor goes over from a cutting to a fill: left the corners' light there, a slope had pale and dark ribs)
            double most = MADE[q + M][p + M]; for (int r = 1; r <= DUG_M; r++) most = m_max(most, (1 - 0.15 * r) * m_max(m_max(MADE[q + M][p + M + r], MADE[q + M][p + M - r]), m_max(MADE[q + M + r][p + M], MADE[q + M - r][p + M])));
            const double k = ease01(most / 0.4); n = normalize(n * (1 - k) + normalize(V3{-gx, 1, -gz}) * k);
        } else {
            // (the cutting's slopes on top of the land's own, taken over a few metres so that the light runs smoothly along its sides)
            for (int e = 1; e <= DUG_M; e++) for (int way = 0; way < 2; way++) {
                const int a = way ? 0 : e, b = way ? e : 0; const double rise = deep(p + a, q + b) - deep(p - a, q - b); if (rise == 0) continue;
                const V3 t = at(p + a, q + b) - at(p - a, q - b); const double l2 = t.x * t.x + t.z * t.z; if (l2 > 1e-6) { gx += t.x * rise / (l2 * DUG_M); gz += t.z * rise / (l2 * DUG_M); }
            }
            if (gx != 0 || gz != 0) { const double ny = m_max(n.y, 0.2); n = normalize(V3{n.x / ny - gx, 1, n.z / ny - gz}); }
        }
        mb.vert(Y[q][p] - anchor, n, Col{(u8)(cc[0] + 0.5), (u8)(cc[1] + 0.5), (u8)(cc[2] + 0.5), 255});
    }
    for (int q = 0; q < nv; q++) for (int p = 0; p < nu; p++) for (int half = 0; half < 2; half++) {
        const int c3[3][2] = {{p, q}, {half ? p : p + 1, q + 1}, {p + 1, half ? q + 1 : q}}; u32 ix[3]; V3 Q[3]; double across[3]; bool cut = false;
        for (int k = 0; k < 3; k++) { ix[k] = v0 + (u32)(c3[k][1] * (nu + 1) + c3[k][0]); Q[k] = Y[c3[k][1]][c3[k][0]]; across[k] = (double)c3[k][0] / nu; cut = cut || in[c3[k][1]][c3[k][0]]; }
        tri(ix, Q, cut, across);
    }
    return true;
}
// The cuttings in the strip's outer part (1 January 2027; the owner: "near northfield the ground cuts through the c&nw track"): its columns stand 15 to 20 m apart out there and its rows 10 m, too far to follow a track's bed. So the cells between
// them from the column at 25 m to the edge, four each side, are laid as the wide ground's squares are where a cutting runs through them. The depth is worked out once for a section, on the net of all those pieces.
struct StripDug {
    static const int NV = 4, WIDE = 28; const V3* P; int NC, R, H; bool on[2], bed[2]; Vec<float> D[2];      // (bed: a level yard's ground comes into it on that side)
    static const int* pieces(int side) { static const int L[4] = {7, 7, 8, 6}, T[4] = {6, 8, 7, 7}; return side ? T : L; }      // (to a cell, from the column of the least number on)
    int col(int side, int k) const { return side ? NC - 5 + k : k; }
    V3 at(int side, int p, int q) const {                        // (beyond the net: its edge)
        const int* n = pieces(side); p = p < 0 ? 0 : p > WIDE ? WIDE : p; q = q < 0 ? 0 : q > H - 1 ? H - 1 : q; int k = 0; while (k < 3 && p >= n[k]) p -= n[k++];
        int r = q / NV; if (r > R - 2) r = R - 2; const double u = (double)p / n[k], v = (double)(q - r * NV) / NV; const V3 *a = P + r * NC + col(side, k), *d = a + NC;
        return u >= v ? a[0] + (a[1] - a[0]) * u + (d[1] - a[1]) * v : a[0] + (d[0] - a[0]) * v + (d[1] - d[0]) * u;
    }
    double deep(int side, int p, int q) const { return D[side][(q < 0 ? 0 : q > H - 1 ? H - 1 : q) * (WIDE + 1) + (p < 0 ? 0 : p > WIDE ? WIDE : p)]; }
    void make(const StripNet& net) {
        P = net.P; NC = net.NC; R = net.R; H = (R - 1) * NV + 1; on[0] = on[1] = bed[0] = bed[1] = false; cut_index(); if (CNBED == CNPLAIN || DUG_OFF || WORLD_BED_OLD || NC < 12) return;
        for (int side = 0; side < 2; side++) {
            double x0 = 1e30, z0 = 1e30, x1 = -1e30, z1 = -1e30; for (int r = 0; r < R; r++) for (int k = 0; k < 5; k++) { const V3& v = P[r * NC + col(side, k)]; x0 = m_min(x0, v.x); x1 = m_max(x1, v.x); z0 = m_min(z0, v.z); z1 = m_max(z1, v.z); }
            for (int k = CNPLAIN; k < CNBED && !bed[side]; k++) { const YardSeg& g = CSEG[k]; const double o = k < CNDUG ? DUG_OUT : BED_OUT; if (m_max(g.ax, g.bx) > x0 - o && m_min(g.ax, g.bx) < x1 + o && m_max(g.az, g.bz) > z0 - o && m_min(g.az, g.bz) < z1 + o) { on[side] = true; bed[side] = k >= CNDUG; } }
            if (!on[side]) continue;
            for (int q = 0; q < H; q++) for (int p = 0; p <= WIDE; p++) { const V3 a = at(side, p, q); D[side].push((float)(dug_cut(a.x, a.z, a.y) - a.y)); }
        }
    }
    // is the cell from row r and column i on one of those, and which: its side and the number of its first piece across
    bool cell(int i, int& side, int& first, int& nu) const { side = i < 4 && on[0] ? 0 : i >= NC - 5 && on[1] ? 1 : -1; if (side < 0) return false; const int k = i - col(side, 0), *n = pieces(side); first = 0; for (int q = 0; q < k; q++) first += n[q]; nu = n[k]; return true; }
    void release() { D[0].release(); D[1].release(); }
};
static void build_terrain(MeshBuilder& mb, const RouteData& rd, V3 anchor, double s0, const Vec<RoadCut>& cuts) {
    StripNet net; strip_net(net, rd, s0, cuts, ABUT_ROWS); const int idx = (int)(s0 / SECTION_LEN + 0.5); stand_keep(idx, net);
    const int R = net.R, NC = net.NC; const double* const rows = net.rows; const int *const rowAb = net.rowAb, *const rowSide = net.rowSide; const V3* const P = net.P; const bool* const U = net.U; const float* const LV = net.LV; const bool watery = net.watery;
    double lat[32]; int src[32];
    u32 base = (u32)mb.v.n;
    for (int j = 1; j < R - 1; j++) {
        strip_cols(rd, rows[j], lat, src);                  // (a bench's columns are not the same from row to row)
        for (int i = 0; i < NC; i++) {
            V3 p = P[j * NC + i];
            // across a doubled row, take the slope from the side this row belongs to
            int ja = j - 1, jb = j + 1;
            if (rowAb[j] >= 0 && rowAb[ja] == rowAb[j]) ja = j; else if (rowAb[j] >= 0 && rowAb[jb] == rowAb[j]) jb = j;
            V3 ds = P[jb * NC + i] - P[ja * NC + i];
            // (across the row: from the columns either side that do not lie at this one's place, as a bench's do where there is none)
            int il = i > 0 ? i - 1 : i, ir = i < NC - 1 ? i + 1 : i;
            while (il > 0 && m_abs(lat[il] - lat[i]) < 1e-6) il--;
            while (ir < NC - 1 && m_abs(lat[ir] - lat[i]) < 1e-6) ir++;
            // (the top of a bank cut back for a platform and held by a wall, a step of 20 cm: the ground there lies as it does beyond the step. By the step itself it was taken for a
            // steep bank, bare earth, and ran out orange for 5 m behind every such wall: until 0.3.0)
            if (src[i] == COL_NAT_R && il < i && lat[i] - lat[il] < 0.3 && P[j * NC + i].y - P[j * NC + il].y > 0.3) il = i;
            if (src[i] == COL_NAT_L && ir > i && lat[ir] - lat[i] < 0.3 && P[j * NC + i].y - P[j * NC + ir].y > 0.3) ir = i;
            V3 dl = P[j * NC + ir] - P[j * NC + il];
            V3 n = normalize(cross(dl, ds));
            if (n.y < 0) n = n * -1.0;
            int sj = (int)m_floor(rows[j] / 10 + 0.5) + (rowAb[j] >= 0 ? rowSide[j] : 0);
            const int iw = strip_col_was(rd, i);
            double h = hash2(sj, iw), h2 = hash2(sj / 4, iw / 2 + 40);
            bool form = (src[i] == COL_FORM_L || src[i] == COL_FORM_R) && !U[j * NC + i];
            Col col = form ? snowed(rgb(0.40 + 0.05 * h, 0.37 + 0.05 * h, 0.33 + 0.04 * h), 0.55, h)   // cinders
                           : ground_colour(p.x, p.z, rows[j], h, h2, m_clamp((1 - n.y) * 6, 0, 1));
            mb.vert(p - anchor, n, col); stand_paint(idx, j * NC + i, col, n);
        }
    }
    // farm land (fields.h): the strip cut along the fields' edges, as the tiles beyond it are
    double fx0 = 1e30, fz0 = 1e30, fx1 = -1e30, fz1 = -1e30; for (int k = 0; k < R * NC; k++) { fx0 = m_min(fx0, P[k].x); fx1 = m_max(fx1, P[k].x); fz0 = m_min(fz0, P[k].z); fz1 = m_max(fz1, P[k].z); }
    const bool farm = fields_in(fx0, fz0, fx1, fz1); FieldMesh fm = {&mb, anchor, {}, {}}; double la0[32], la1[32]; int s2_[32]; FIELD_TRIS.n = 0;
    auto crop = [&](const u32* ix, const V3* Q, double oa, double ob, double oc, int brk) {
        const int f = field_tri(fm, ix, Q); if (!f) return;
        auto light = [&](int k) { const float* n = mb.v[(int)ix[k]].n; return V3{n[0], n[1], n[2]}; }; FIELD_TRIS.push(RowTri{{Q[0], Q[1], Q[2]}, {light(0), light(1), light(2)}, {(float)m_abs(oa), (float)m_abs(ob), (float)m_abs(oc)}, f, brk});
    };
    auto lay = [&](int ka, int kb, int kc, double oa, double ob, double oc, int brk) {       // (each by its place in P; the vertices begin at its second row)
        const u32 ix[3] = {base + (u32)(ka - NC), base + (u32)(kb - NC), base + (u32)(kc - NC)}; const V3 Q[3] = {P[ka], P[kb], P[kc]};
        crop(ix, Q, oa, ob, oc, brk);
    };
    StripDug dug; dug.make(net);
    for (int j = 0; j < R - 3; j++) {
        if (rowAb[j + 1] >= 0 && rowAb[j + 2] == rowAb[j + 1]) continue;      // the step itself is the abutment's wall
        if (farm) { strip_cols(rd, rows[j + 1], la0, s2_); strip_cols(rd, rows[j + 2], la1, s2_); }
        const int broke = rowAb[j + 1] >= 0 && rowAb[j] == rowAb[j + 1] ? 1 : 0, breaks = rowAb[j + 2] >= 0 && rowAb[j + 3] == rowAb[j + 2] ? 2 : 0;      // (an abutment's step before this row of cells, or after it)
        for (int i = 0; i < NC - 1; i++) {
            const V3 &pa = P[(j + 1) * NC + i], &pb = P[(j + 1) * NC + i + 1], &pd = P[(j + 2) * NC + i], &pe = P[(j + 2) * NC + i + 1];
            if (m_abs(pa.x - pb.x) + m_abs(pa.z - pb.z) < 1e-4 && m_abs(pd.x - pe.x) + m_abs(pd.z - pe.z) < 1e-4) continue;      // (a bench's columns where there is none)
            u32 a = base + (u32)(j * NC + i), b = a + 1, d = a + (u32)NC, e = d + 1;
            int side, first, nu; const float* const wet = LV + (j + 1) * NC + i;      // (not about an abutment's wall, nor where a water lies over it)
            auto even = [&](int r) {                          // (nor beside an abutment's row, but for a level yard's ground out where that row has no step in it)
                if (rowAb[r] < 0) return true; if (!dug.bed[side]) return false; const int o = rowAb[r - 1] == rowAb[r] ? r - 1 : r + 1;
                return m_abs(P[r * NC + i].y - P[o * NC + i].y) < 0.01 && m_abs(P[r * NC + i + 1].y - P[o * NC + i + 1].y) < 0.01;
            };
            if (dug.cell(i, side, first, nu) && even(j + 1) && even(j + 2) && !(watery && (wet[0] < 1e29f || wet[1] < 1e29f || wet[NC] < 1e29f || wet[NC + 1] < 1e29f))) {
                const int q0 = (j + 1) * StripDug::NV; const Vertex corner[4] = {mb.v[(int)a], mb.v[(int)b], mb.v[(int)d], mb.v[(int)e]}; auto out = [&](double u) { return la0[i] + (la0[i + 1] - la0[i]) * u; };
                if (dug_lay(mb, anchor, corner, nu, StripDug::NV, [&](int p, int q) { return dug.at(side, first + p, q0 + q); }, [&](int p, int q) { return dug.deep(side, first + p, q0 + q); },
                            [&](const u32* ix, const V3* Q, bool cut, const double* u) { if (farm && !cut) crop(ix, Q, out(u[0]), out(u[1]), out(u[2]), 0); else mb.tri(ix[0], ix[1], ix[2]); }, dug.bed[side], [](int, int) { return 0.0; })) continue;
            }
            if (farm) { const int k = (j + 1) * NC + i; lay(k, k + 1, k + NC + 1, la0[i], la0[i + 1], la1[i + 1], broke); lay(k, k + NC + 1, k + NC, la0[i], la1[i + 1], la1[i], breaks); }
            else { mb.tri(a, b, e); mb.tri(a, e, d); }
            if (watery) {
                const int ka = (j + 1) * NC + i, kb = ka + 1, kd = ka + NC, ke = kd + 1;
                water_fill(WFILL, pa, pb, pe, LV[ka], LV[kb], LV[ke]); water_fill(WFILL, pa, pe, pd, LV[ka], LV[ke], LV[kd]);
            }
        }
    }
    fm.release(); net.release(); dug.release();
}

// ---- the ground as drawn ----
// world_ground is the land as surveyed and graded for our tracks, and the streets and the side tracks are laid by it. What one sees beside the track is that land cut down to them,
// and it was not asked for: a fence, a wall behind a platform, a tree or a signal beside a level crossing in a cutting stood on the bank that had been cut away, as much as 5 m up in the
// air (until 0.3.0; Horlicks Road, 72.8 mi). What stands on the ground within the strip asks world_stand: the points of the section's own mesh, triangle by triangle, kept while the
// section is held; where none is, the land as surveyed.
// Beyond the strip the ground is the wide grid's, which no street is cut into; it only goes down to the water.
struct StandLook { Col c; signed char n[4]; };                   // how a point of the ground was drawn: its colour (a: 0 until it is) and its light
struct StandNet { int R, NC; V3 at; float* rows; float* p; float* lvl; StandLook* look; };      // lvl: the water's level at each point, in a section that has water
static Vec<StandNet> STAND; static int STAND_GEN = -1;
static void stand_drop(int idx) { if (idx >= 0 && idx < STAND.n && STAND[idx].p) { el_free(STAND[idx].p); STAND[idx].p = nullptr; } }
static void stand_clear() { for (int i = 0; i < STAND.n; i++) stand_drop(i); }
static void stand_keep(int idx, const StripNet& net) {
    if (idx < 0) return;
    if (STAND_GEN != LINE_GEN) { stand_clear(); STAND_GEN = LINE_GEN; }
    while (STAND.n <= idx) STAND.push(StandNet{0, 0, {0, 0, 0}, nullptr, nullptr, nullptr, nullptr});
    stand_drop(idx); StandNet& k = STAND[idx]; k.R = net.R; k.NC = net.NC; k.at = net.P[0]; const int n = net.R * net.NC;
    k.p = (float*)el_alloc(sizeof(float) * (usize)(n * (net.watery ? 6 : 5) + net.R)); k.rows = k.p + n * 3; k.lvl = net.watery ? k.rows + net.R : nullptr;
    k.look = (StandLook*)(k.rows + net.R + (net.watery ? n : 0)); for (int i = 0; i < n; i++) k.look[i].c = {0, 0, 0, 0};
    if (k.lvl) for (int i = 0; i < n; i++) k.lvl[i] = net.LV[i];
    for (int i = 0; i < n; i++) { const V3 q = net.P[i] - k.at; k.p[i * 3] = (float)q.x; k.p[i * 3 + 1] = (float)q.y; k.p[i * 3 + 2] = (float)q.z; }
    for (int j = 0; j < net.R; j++) k.rows[j] = (float)(net.rows[j] - idx * SECTION_LEN) + (net.rowAb[j] >= 0 && j + 1 < net.R && net.rowAb[j + 1] == net.rowAb[j] ? 10000.0f : 0.0f);      // (an abutment's step begins here: no ground from this row to the next)
}
static void stand_paint(int idx, int i, Col c, V3 n) { if (idx >= 0) STAND[idx].look[i] = {c, {(signed char)(n.x * 127), (signed char)(n.y * 127), (signed char)(n.z * 127), 0}}; }
// the height of a section's mesh over a place: false where it has none (water: how deep the water lies over it there, water_over)
static bool stand_height(const StandNet& k, double x, double z, double ds, double& y, double* water = nullptr, Col* col = nullptr, V3* light = nullptr) {
    const double px = x - k.at.x, pz = z - k.at.z; const int NC = k.NC; auto row = [&](int j) { return k.rows[j] >= 5000 ? k.rows[j] - 10000.0f : k.rows[j]; };
    auto in = [&](int a, int b, int c) {
        const float *A = k.p + a * 3, *B = k.p + b * 3, *C = k.p + c * 3; const double d = (double)(B[2] - C[2]) * (A[0] - C[0]) + (double)(C[0] - B[0]) * (A[2] - C[2]); if (m_abs(d) < 1e-6) return false;
        const double u = ((B[2] - C[2]) * (px - C[0]) + (C[0] - B[0]) * (pz - C[2])) / d, v = ((C[2] - A[2]) * (px - C[0]) + (A[0] - C[0]) * (pz - C[2])) / d; if (u < -1e-4 || v < -1e-4 || u + v > 1 + 1e-4) return false;
        y = k.at.y + u * A[1] + v * B[1] + (1 - u - v) * C[1];
        if (water) *water = k.lvl ? water_over(x, z, k.at.y + A[1], k.at.y + B[1], k.at.y + C[1], k.lvl[a], k.lvl[b], k.lvl[c], u, v, 1 - u - v) : 0;
        if (col && light) {
            const StandLook &q = k.look[a], &r = k.look[b], &t = k.look[c]; if (!q.c.a || !r.c.a || !t.c.a) return false; const double w = 1 - u - v; auto mix = [&](double i, double j, double l) { return i * u + j * v + l * w; };
            *col = {(u8)(mix(q.c.r, r.c.r, t.c.r) + 0.5), (u8)(mix(q.c.g, r.c.g, t.c.g) + 0.5), (u8)(mix(q.c.b, r.c.b, t.c.b) + 0.5), 255}; *light = normalize(V3{mix(q.n[0], r.n[0], t.n[0]), mix(q.n[1], r.n[1], t.n[1]), mix(q.n[2], r.n[2], t.n[2])});
        }
        return true;
    };
    int at = 0; while (at + 2 < k.R && row(at + 1) <= ds) at++;              // (the rows about a bridge on the slant lie on the slant: then it is one further off)
    for (int off = 0; off < k.R; off++)
        for (int sg = off ? -1 : 1; sg <= 1; sg += 2) {
            const int j = at + sg * off; if (j < 0 || j + 1 >= k.R || k.rows[j] >= 5000) continue;
            for (int i = 0; i + 1 < NC; i++) { const int a = j * NC + i, d = a + NC; if (in(a, a + 1, d + 1) || in(a, d + 1, d)) return true; }
        }
    return false;
}
// The wide ground's triangles reach in over the strip's outer part: those with no corner within 55 m of the track are drawn (build_tile), uncut. Is a place under one of them?
const double TILE_IN = 55.0;
static bool tile_over(const RouteData& rd, double x, double z) {
    const double fx = (x - rd.gx0) / rd.gstep, fz = (z - rd.gz0) / rd.gstep; const int i = (int)m_floor(fx), j = (int)m_floor(fz); const double end = strip_end(rd);
    if (i < 0 || j < 0 || i >= rd.gnx - 1 || j >= rd.gnz - 1) return false;
    const int c[3][2] = {{i, j}, {i + 1, j + 1}, {fx - i >= fz - j ? i + 1 : i, fx - i >= fz - j ? j : j + 1}};
    for (const auto& q : c) { double s, lat; route_locate(rd, rd.gx0 + q[0] * rd.gstep, rd.gz0 + q[1] * rd.gstep, s, lat); if (s >= 40 && s <= end - 40 && m_abs(lat) < TILE_IN) return false; }
    return true;
}
// the colour and the light the ground of a section is drawn in at a place of it (over its ends: at the end), for earth laid on that ground
static bool stand_look(const RouteData& rd, int idx, double x, double z, Col& col, V3& light) {
    double s, lat, y; route_locate(rd, x, z, s, lat); if (STAND_GEN != LINE_GEN || idx < 0 || idx >= STAND.n || !STAND[idx].p || m_abs(lat) >= STRIP_HALF) return false;
    const double s0 = idx * SECTION_LEN, in = m_clamp(s, s0 + 0.05, s0 + SECTION_LEN - 0.05); if (in != s) { const Frame f = route_frame(rd, in); x = f.p.x + f.r.x * lat; z = f.p.z + f.r.z * lat; }
    return stand_height(STAND[idx], x, z, in - s0, y, nullptr, &col, &light);
}
bool WORLD_STAND_OLD = false;                                    // (for the tools: as it was up to 0.3.0)
// only: by that section's own mesh and no other (10 m beyond its ends too), whichever of its neighbours are there; -1: by whichever has it
// (a railroad's cutting is laid within the cells, StripDug, and not in the points that are kept: it is taken off here)
static double stand_from(const RouteData& rd, double x, double z, int only) {
    double s, lat, y; route_locate(rd, x, z, s, lat);
    if (WORLD_STAND_OLD) return world_ground(rd, x, z);
    if (s >= 0 && s <= strip_end(rd) && m_abs(lat) < STRIP_HALF && STAND_GEN == LINE_GEN) {
        auto top = [&](double h) { if (m_abs(lat) > 24 && !DUG_OFF && !WORLD_BED_OLD) h = dug_cut(x, z, h); return m_abs(lat) > 40 && tile_over(rd, x, z) ? m_max(h, yard_cap(x, z, grid_height(rd, x, z)) - wide_dip_over(rd, x, z) - water_drop(rd, x, z)) : h; };
        const int k = only >= 0 ? only : (int)(s / SECTION_LEN); const double ds = s - k * SECTION_LEN; const int near = only >= 0 ? -1 : ds < 9.9 ? k - 1 : ds > SECTION_LEN - 9.9 ? k + 1 : -1;      // (a section's mesh is worked out for 10 m beyond its ends)
        if (ds < -9.95 || ds > SECTION_LEN + 9.95) return world_ground(rd, x, z);
        if (k < STAND.n && STAND[k].p && stand_height(STAND[k], x, z, ds, y)) return top(y);
        if (near >= 0 && near < STAND.n && STAND[near].p && stand_height(STAND[near], x, z, s - near * SECTION_LEN, y)) return top(y);
        return world_ground(rd, x, z);
    }
    y = lake_bed(rd, x, z, world_ground(rd, x, z)) - water_drop(rd, x, z); return DUG_OFF ? y : m_max(y, bed_cut(x, z, y));      // (a level yard's bank stands as it is by the water)
}
double world_stand(const RouteData& rd, double x, double z) { return stand_from(rd, x, z, -1); }
// Lake Michigan has no mapped outline: the elevation data gives its surface, and it is drawn as a sheet over every square of the wide net with a corner under it, but for those a mapped
// body's own surface lies on (build_tile). Is it over a place, whose ground is drawn at height *at (nullptr: the wide ground's own)?
static bool lake_over(const RouteData& rd, double x, double z, const double* at = nullptr) {
    bool lake; const double y = lake_bed(rd, x, z, 1e9, &lake); return lake && (at ? *at : y) < LAKE_SURFACE + 0.05;
}
// Does the water, as it is drawn, lie over the ground at a place? It runs some way beyond its mapped outline where the bank is high (the ground's mesh is coarser than a stream), and trees
// set clear of the outline stood in it (the Waukegan River, 46.1 mi, until 0.3.0).
bool world_wet(const RouteData& rd, double x, double z) {
    if (!water_close(x, z, 30)) return in_water(x, z) || lake_over(rd, x, z);
    double s, lat, y, over = 0, u, v; route_locate(rd, x, z, s, lat); const WDrop* K = water_square(rd, x, z, u, v); const bool mapped = K && m_min(m_min(K->l[0], K->l[1]), m_min(K->l[2], K->l[3])) < 1e29f;
    if (s >= 0 && s <= strip_end(rd) && m_abs(lat) < STRIP_HALF && STAND_GEN == LINE_GEN) {
        const int k = (int)(s / SECTION_LEN); const double ds = s - k * SECTION_LEN; const int near = ds < 9.9 ? k - 1 : ds > SECTION_LEN - 9.9 ? k + 1 : -1;
        const bool have = (k < STAND.n && STAND[k].p && stand_height(STAND[k], x, z, ds, y, &over)) || (near >= 0 && near < STAND.n && STAND[near].p && stand_height(STAND[near], x, z, s - near * SECTION_LEN, y, &over));
        if (have && (over > 0 || !(m_abs(lat) > 40 && tile_over(rd, x, z)))) return over > 0 || (!mapped && lake_over(rd, x, z, &y));
    }
    return mapped ? tile_water(rd, x, z) > 0 : lake_over(rd, x, z);
}
// how deep the water, as it is drawn, lies over the ground of a section at a place of it (0: none)
static double stand_wet(const RouteData& rd, int idx, double x, double z) {
    double s, lat, y, over = 0; if (!water_close(x, z, 30)) return 0; route_locate(rd, x, z, s, lat); const double ds = s - idx * SECTION_LEN;
    if (STAND_GEN != LINE_GEN || idx < 0 || idx >= STAND.n || !STAND[idx].p || ds < -9.95 || ds > SECTION_LEN + 9.95 || m_abs(lat) >= STRIP_HALF || !stand_height(STAND[idx], x, z, ds, y, &over)) return 0;
    return m_max(0.0, over);
}
// a tree's foot in the water, or within a step of it
static bool tree_wet(const RouteData& rd, double x, double z) {
    if (double e; shore_corner(x, z, e) == SHORE_LAKE) return true;      // (the lake of 1950, whatever has been filled since)
    if (!water_close(x, z, 32) && (in_water(x, z) || grid_height(rd, x, z) > LAKE_SURFACE + 3)) return in_water(x, z);
    const double r = 1.5; return world_wet(rd, x, z) || world_wet(rd, x + r, z) || world_wet(rd, x - r, z) || world_wet(rd, x, z + r) || world_wet(rd, x, z - r);
}

// ---- every track near a section: switches ----
// Where two tracks run within a tie's length of one another they are one piece of track work (a
// switch, a crossover, a yard ladder), not two tracks laid through each other. All the tracks
// near the section being built are gathered here, the route's own and the side tracks alike, so
// that: the senior of the tracks at a switch (ours, then the route's others, then side tracks in
// the order they are listed) lays long timbers under all of them and the others lay none; a
// diverging track leaves along the track it leaves; and a third rail, a walk, a railing or a
// column gives way where another track passes. Rails are drawn unbroken through a switch.
struct TrackSeg { float ax, az, ay, bx, bz, by; int id, piece; };       // id: 0 ours, 1.. the route's other tracks, 10 + chain for a side track; piece: that side track's point it starts at (-1: none)
static Vec<TrackSeg> TSEG; static Vec<int> TCELL, TENT;          // TCELL: each cell's first entry; TENT: (segment, next entry) pairs
static double TX0 = 0, TZ0 = 0; static int TNX = 0, TNZ = 0;
static const double TCS = 8.0;
static int* CHAIN_OF = nullptr;                                  // which chain each point of the side tracks belongs to
static double branch_height(const RouteData& rd, const SceneRail& p);
static V3 level(V3 d) { d.y = 0; double l = m_sqrt(d.x * d.x + d.z * d.z); return l < 1e-6 ? V3{0, 0, 0} : d * (1 / l); }
static int chain_prev(int i) { return i > 0 && BRANCH_RAILS[i - 1].next == i ? i - 1 : -1; }
// Along a side track, how many pieces from this point to the nearest one under a bridge (flag 65536); 99 if none within ten.
static int under_bridge_steps(int at) {
    int n = 99;
    for (int k = at, st = 0; k >= 0 && st <= 10; st++) { if (BRANCH_RAILS[k].kind & 65536) { n = st; break; } k = BRANCH_RAILS[k].next; }
    for (int k = at, st = 0; k >= 0 && st <= 10 && st < n; st++) { if (BRANCH_RAILS[k].kind & 65536) { n = st; break; } k = chain_prev(k); }
    return n;
}
// One piece of side track, from point i to the next: its ends (top of rail), where they lie by the
// route, whether it runs beside the route, and whether it is left out. A piece that lies on one
// of the route's own tracks (today's map draws some of our tracks twice, as rebuilt) is left
// out: two track beds at one place flickered through each other. The first pieces of a switch
// are not that: they leave the track, so their ends are at different distances from it.
struct BPiece { V3 A, B; double sA, lA, sB, lB; bool beside, hidden; };
static BPiece branch_piece_make(const RouteData& rd, int i) {
    const SceneRail& p = BRANCH_RAILS[i]; const SceneRail& q = BRANCH_RAILS[p.next];
    BPiece o;
    o.A = V3{p.x, branch_height(rd, p), p.z}; o.B = V3{q.x, branch_height(rd, q), q.z};
    route_locate(rd, p.x, p.z, o.sA, o.lA); route_locate(rd, q.x, q.z, o.sB, o.lB);
    V3 t = level(o.B - o.A);
    double sm = (o.sA + o.sB) * 0.5;
    Frame rf = route_frame(rd, sm);
    o.beside = m_abs(o.lA) < 45 && m_abs(dot(t, rf.r)) < 0.3;
    o.hidden = dot(t, t) < 0.5 || (p.kind & 8192);              // (flag 8192: in tunnel)
    if (o.beside && m_abs(o.A.y - rf.p.y) < 0.6 && m_abs(o.lA - o.lB) < 0.25) {
        bool dup = m_abs(o.lA) < 0.9 && m_abs(o.lB) < 0.9;
        for (int k = 0; k < ROUTE_TRACKS && !dup; k++) { double x = trk_drawn(rd, sm, k); if (x < 900 && m_abs(o.lA - x) < 0.9 && m_abs(o.lB - x) < 0.9) dup = true; }
        if (dup) o.hidden = true;
    }
    return o;
}
// (kept once made, for the line in use: a section's pieces are asked for again by its neighbours either side and by each step that lays something by them)
struct BKept { int i, gen; BPiece b; }; static BKept BKEPT[4096];
static BPiece branch_piece(const RouteData& rd, int i) {
    BKept& k = BKEPT[i & 4095]; const int gen = RAILS_AWAY ? -1 - LINE_GEN : LINE_GEN;
    if (k.i != i + 1 || k.gen != gen) { k.b = branch_piece_make(rd, i); k.i = i + 1; k.gen = gen; }
    return k.b;
}
static bool rail_by_cell(const SceneRail& p, int idx) {          // does a point of it lie in that square or within 45 m of it
    const RailCell& c = OTHER_RAIL.cells[idx - RAIL_SEC]; const double x = p.x - c.i * RAIL_CELL, z = p.z - c.j * RAIL_CELL; return x > -45 && x < RAIL_CELL + 45 && z > -45 && z < RAIL_CELL + 45;
}
static void tracks_near_build(const World& w, int idx) {
    const RouteData& rd = *w.route;
    TSEG.n = 0; TCELL.n = 0; TENT.n = 0;
    double a = idx * SECTION_LEN - 45, b = (idx + 1) * SECTION_LEN + 45, end = route_length(rd);
    for (int k = -1; k < ROUTE_TRACKS; k++) {                    // the route's own tracks, every 2.5 m
        bool have = false; V3 prev = {0, 0, 0};
        for (double q = a; q <= b + 0.01; q += 2.5) {
            double lat = k < 0 ? 0 : trk_drawn(rd, q, k);
            if (q < 0 || q > end || lat >= TRACK_ABSENT) { have = false; continue; }
            Frame f = route_frame(rd, q); V3 pt = f.p + f.r * lat;
            if (have) TSEG.push(TrackSeg{(float)prev.x, (float)prev.z, (float)prev.y, (float)pt.x, (float)pt.z, (float)pt.y, k + 1, -1});
            prev = pt; have = true;
        }
    }
    for (int i = 0; i < NBRANCH_RAILS; i++) {                    // side tracks of this section and its neighbours
        const SceneRail& p = BRANCH_RAILS[i];
        const int psec = rail_sec(i);
        if (p.next < 0 || (RAILS_AWAY ? !rail_by_cell(p, idx) : psec < idx - 1 || psec > idx + 1)) continue;
        BPiece bp = branch_piece(rd, i);
        if (bp.hidden) continue;
        TSEG.push(TrackSeg{(float)bp.A.x, (float)bp.A.z, (float)bp.A.y, (float)bp.B.x, (float)bp.B.z, (float)bp.B.y, 10 + CHAIN_OF[i], i});
    }
    if (!TSEG.n) return;
    double x0 = 1e30, x1 = -1e30, z0 = 1e30, z1 = -1e30;
    for (int i = 0; i < TSEG.n; i++) {
        const TrackSeg& g = TSEG[i];
        x0 = m_min(x0, (double)m_min(g.ax, g.bx)); x1 = m_max(x1, (double)m_max(g.ax, g.bx)); z0 = m_min(z0, (double)m_min(g.az, g.bz)); z1 = m_max(z1, (double)m_max(g.az, g.bz));
    }
    TX0 = x0 - 1; TZ0 = z0 - 1; TNX = (int)((x1 - TX0) / TCS) + 2; TNZ = (int)((z1 - TZ0) / TCS) + 2;
    TCELL.reserve(TNX * TNZ); TCELL.n = TNX * TNZ;
    for (int i = 0; i < TCELL.n; i++) TCELL[i] = -1;
    for (int i = 0; i < TSEG.n; i++) {
        const TrackSeg& g = TSEG[i];
        int i0 = (int)((m_min(g.ax, g.bx) - 0.05 - TX0) / TCS), i1 = (int)((m_max(g.ax, g.bx) + 0.05 - TX0) / TCS), j0 = (int)((m_min(g.az, g.bz) - 0.05 - TZ0) / TCS), j1 = (int)((m_max(g.az, g.bz) + 0.05 - TZ0) / TCS);
        for (int cj = j0; cj <= j1; cj++) for (int ci = i0; ci <= i1; ci++) { int c = cj * TNX + ci; TENT.push(i); TENT.push(TCELL[c]); TCELL[c] = TENT.n - 2; }
    }
}
// every segment whose cell lies within `reach` of (x, z)
template <class F> static void tracks_scan(double x, double z, double reach, F fn) {
    if (!TSEG.n) return;
    int i0 = (int)((x - reach - TX0) / TCS), i1 = (int)((x + reach - TX0) / TCS), j0 = (int)((z - reach - TZ0) / TCS), j1 = (int)((z + reach - TZ0) / TCS);
    if (i0 < 0) i0 = 0; if (j0 < 0) j0 = 0; if (i1 > TNX - 1) i1 = TNX - 1; if (j1 > TNZ - 1) j1 = TNZ - 1;
    for (int cj = j0; cj <= j1; cj++) for (int ci = i0; ci <= i1; ci++)
        for (int e = TCELL[cj * TNX + ci]; e >= 0; e = TENT[e + 1]) fn(TSEG[TENT[e]]);
}
// ---- the frogs ----
// Where a rail of one track crosses a rail of another there is a frog: the rail is broken to let the other's flanges
// through, and a wheel that goes over the gap strikes its far side. A switch has one (the inner rail of the track that turns
// off crosses the outer of the one it leaves), two tracks that cross have four. They are found from the tracks as drawn,
// wherever they are, as a section is made ready; what runs over them knocks (src/sound.cpp).
struct Frog { float x, y, z; int sec; };
static Vec<Frog> FROGS;
static void frogs_drop(int idx) { for (int i = FROGS.n - 1; i >= 0; i--) if (FROGS[i].sec == idx) { FROGS[i] = FROGS[FROGS.n - 1]; FROGS.n--; } }
// Does track `id` go from one side of track a's to the other about (x, z)? (Not so where one leaves the other at a switch,
// nor where today's map has a track twice over: the two lie on one another there, but in chords that cross at every bend.)
static bool track_goes_over(const TrackSeg& a, double x, double z, int id) {
    bool left = false, right = false; const double R = 14, ux = a.bx - a.ax, uz = a.bz - a.az;
    tracks_scan(x, z, R, [&](const TrackSeg& g) {
        if (g.id != id) return;
        for (int e = 0; e < 2; e++) {
            const double px = e ? g.bx : g.ax, pz = e ? g.bz : g.az; double off = 9, side = 0;      // (one of its points: how far it lies off the first track, and to which side)
            if ((px - x) * (px - x) + (pz - z) * (pz - z) > R * R) continue;
            tracks_scan(px, pz, 4, [&](const TrackSeg& h) {
                const double hx = h.bx - h.ax, hz = h.bz - h.az, l2 = hx * hx + hz * hz; if (h.id != a.id || l2 < 1e-6) return;
                const double v = m_clamp(((px - h.ax) * hx + (pz - h.az) * hz) / l2, 0, 1), dx = px - h.ax - hx * v, dz = pz - h.az - hz * v, d = m_sqrt(dx * dx + dz * dz);
                if (d < off) { off = d; side = (hx * dz - hz * dx) * (hx * ux + hz * uz); }
            });
            if (off > 0.45 && off < 9) (side > 0 ? left : right) = true;
        }
    });
    return left && right;
}
static void frogs_find(const RouteData& rd, int idx) {
    frogs_drop(idx);
    const double G = 1.435 / 2; const int first = FROGS.n;
    for (int i = 0; i < TSEG.n; i++) {
        const TrackSeg& a = TSEG[i]; double ux = a.bx - a.ax, uz = a.bz - a.az; const double al = m_sqrt(ux * ux + uz * uz);
        if (al < 0.01) continue;
        ux /= al; uz /= al;
        tracks_scan((a.ax + a.bx) * 0.5, (a.az + a.bz) * 0.5, al * 0.5 + 1.6, [&](const TrackSeg& b) {
            if (&b <= &a || b.id == a.id) return;
            double wx = b.bx - b.ax, wz = b.bz - b.az, c = ux * wz - uz * wx; const double bl = m_sqrt(wx * wx + wz * wz);
            if (m_abs(c) < 0.02 * bl || bl < 0.01) return;              // (side by side, or one on the other)
            wx /= bl; wz /= bl; c /= bl;
            const double same = ux * wx + uz * wz < 0 ? -1 : 1;         // (which is its left rail, as the first track runs)
            for (int q = -1; q <= 1; q += 2) for (int r = -1; r <= 1; r += 2) {
                if (q == r && m_abs(c) < 0.07) continue;
                const double px = a.ax - uz * G * q, pz = a.az + ux * G * q, dx = b.ax - wz * G * r * same - px, dz = b.az + wx * G * r * same - pz;
                const double u = (dx * wz - dz * wx) / c, v = (dx * uz - dz * ux) / c;
                if (u < -0.05 || u > al + 0.05 || v < -0.05 || v > bl + 0.05) continue;
                const double y = a.ay + (a.by - a.ay) * u / al, x = px + ux * u, z = pz + uz * u;
                if (m_abs(b.ay + (b.by - b.ay) * v / bl - y) > 0.35) continue;
                bool had = false;
                for (int k = first; k < FROGS.n && !had; k++) { const double ex = FROGS[k].x - x, ez = FROGS[k].z - z; had = ex * ex + ez * ez < 0.25 && m_abs(FROGS[k].y - y) < 0.5; }
                if (had || (q == r && m_abs(c) < 0.27 && !track_goes_over(a, x, z, b.id))) continue;      // (a left rail with a left one: only where the tracks cross)
                double s, lat; route_locate(rd, x, z, s, lat);
                if ((int)(s / SECTION_LEN) == idx) FROGS.push(Frog{(float)x, (float)y, (float)z, idx});      // (each belongs to one section)
            }
        });
    }
}
int world_frogs(V3 p, double reach, V3* out, int cap) {
    int n = 0;
    for (int i = 0; i < FROGS.n && n < cap; i++) { const double dx = FROGS[i].x - p.x, dz = FROGS[i].z - p.z; if (dx * dx + dz * dz < reach * reach) out[n++] = V3{FROGS[i].x, FROGS[i].y, FROGS[i].z}; }
    return n;
}
// The tracks that cross the line through p along r (level, unit: square to a track running along
// t), within `reach` of p, running within about 25 degrees of that track and at its height. Not
// track `self`. Returned in order across.
struct Across { double lat; int id; };
static int tracks_across(V3 p, V3 r, double reach, int self, Across* out, int cap) {
    int n = 0;
    tracks_scan(p.x, p.z, reach, [&](const TrackSeg& g) {
        if (g.id == self || n >= cap) return;
        double dx = g.bx - g.ax, dz = g.bz - g.az, len = m_sqrt(dx * dx + dz * dz), den = r.x * dz - r.z * dx;
        if (m_abs(den) < 0.9 * len || len < 1e-6) return;
        double wx = g.ax - p.x, wz = g.az - p.z, u = (wx * dz - wz * dx) / den, v = (wx * r.z - wz * r.x) / den;
        if (v < -0.002 || v > 1.002 || m_abs(u) > reach || m_abs(g.ay + (g.by - g.ay) * v - p.y) > 0.3) return;
        for (int k = 0; k < n; k++) if (out[k].id == g.id && m_abs(out[k].lat - u) < 0.5) return;
        int k = n++;
        while (k > 0 && out[k - 1].lat > u) { out[k] = out[k - 1]; k--; }
        out[k] = Across{u, g.id};
    });
    return n;
}
// A tie of track `self` at p, square to the track along r: false if a senior track's timbers lie
// there; otherwise how far it runs either side (a plain tie is 1.3 m each way; through a switch it
// runs on under every track that lies within a tie's reach of the last).
const double TIE_HALF = 1.3, TIE_REACH = 2.75;
static bool tie_extent(V3 p, V3 r, int self, double& lo, double& hi) {
    lo = -TIE_HALF; hi = TIE_HALF;
    Across a[24]; int n = tracks_across(p, r, 12.0, self, a, 24);
    if (!n) return true;
    int senior = self, first = 0;
    while (first < n && a[first].lat < 0) first++;
    double h = 0, l = 0;
    for (int k = first; k < n && a[k].lat - h <= TIE_REACH; k++) { h = a[k].lat; if (a[k].id < senior) senior = a[k].id; }
    for (int k = first - 1; k >= 0 && l - a[k].lat <= TIE_REACH; k--) { l = a[k].lat; if (a[k].id < senior) senior = a[k].id; }
    if (senior != self) {
        // Under a senior side track's long timbers: none of its own. But the route's own tracks have plain
        // ties (they are not lengthened through a switch), so a crossover between two of them, or a turnout
        // off one, lay on bare deck between their tie ends: its timber fills from one track's ties to the next.
        if (senior >= 10) return false;
        double L = -1e9, R = 1e9;
        for (int k = 0; k < n; k++) {
            if (a[k].id >= 10 && a[k].id < self) return false;
            if (a[k].id >= 10) continue;
            if (a[k].lat <= 0) L = m_max(L, a[k].lat + TIE_HALF); else R = m_min(R, a[k].lat - TIE_HALF);
        }
        lo = m_max(-TIE_HALF, L); hi = m_min(TIE_HALF, R);
        if (L > -1e8 && lo - L < 1.2) lo = L;
        if (R < 1e8 && R - hi < 1.2) hi = R;
        return hi - lo > 0.12;
    }
    lo = l - TIE_HALF; hi = h + TIE_HALF;
    return true;
}
// A tie's pieces: tie_extent's length of timber, less what would lie across the ties of a senior track that crosses this
// one (at more than about 25 degrees: nearer than that the two share timbers, above). Two sets of ties used to be laid
// through one another at every diamond. The senior track's timbers run through; this track's stop at their ends either
// side. iv: up to four pieces, each from and to, in metres along r from p. Returns how many.
static int tie_pieces(V3 p, V3 r, int self, double* iv) {
    double lo, hi;
    if (!tie_extent(p, r, self, lo, hi)) return 0;
    int n = 1; iv[0] = lo; iv[1] = hi;
    const double W = TIE_HALF + 0.14;
    tracks_scan(p.x, p.z, m_max(-lo, hi) + W + 1.0, [&](const TrackSeg& g) {
        if (g.id >= self) return;
        double dx = g.bx - g.ax, dz = g.bz - g.az, len = m_sqrt(dx * dx + dz * dz);
        if (len < 1e-6) return;
        double ex = dx / len, ez = dz / len, c = r.x * -ez + r.z * ex;            // r across that track's line: 0 if the tie lies along it
        if (m_abs(r.x * ez - r.z * ex) >= 0.9) return;                           // (running nearly with this track: shared timbers)
        double d0 = (p.x - g.ax) * -ez + (p.z - g.az) * ex, t0, t1;
        if (m_abs(c) < 1e-6) { if (m_abs(d0) >= W) return; t0 = -1e9; t1 = 1e9; }
        else { t0 = (-W - d0) / c; t1 = (W - d0) / c; if (t0 > t1) { double t = t0; t0 = t1; t1 = t; } }
        for (int k = 0; k < n; k++) {
            double a = iv[2 * k], b = iv[2 * k + 1], c0 = m_max(a, t0), c1 = m_min(b, t1);
            if (c1 <= c0) continue;
            // only where that piece of the other track really lies: the middle of the overlap abreast of the segment, at its height
            double tm = (c0 + c1) * 0.5, qx = p.x + r.x * tm - g.ax, qz = p.z + r.z * tm - g.az, v = (qx * ex + qz * ez) / len;
            if (v < -0.02 || v > 1.02 || m_abs(g.ay + (g.by - g.ay) * m_clamp(v, 0, 1) - p.y) > 0.3) continue;
            if (c0 - a > 0.25 && b - c1 > 0.25 && n < 4) { iv[2 * k + 1] = c0; iv[2 * n] = c1; iv[2 * n + 1] = b; n++; }
            else if (c0 - a > 0.25) iv[2 * k + 1] = c0;
            else if (b - c1 > 0.25) iv[2 * k] = c1;
            else { iv[2 * k] = iv[2 * (n - 1)]; iv[2 * k + 1] = iv[2 * (n - 1) + 1]; n--; k--; }
        }
    });
    return n;
}
// Is some track other than `self` within r of p in plan, and not well above it? sideOnly: only side tracks count.
// (skip: a track that is not to count)
template <class F> static bool track_within_but(V3 p, double r, int self, bool sideOnly, double above, F skip) {
    bool hit = false;
    tracks_scan(p.x, p.z, r, [&](const TrackSeg& g) {
        if (hit || g.id == self || (sideOnly && g.id < 10) || skip(g)) return;
        double dx = g.bx - g.ax, dz = g.bz - g.az, l2 = dx * dx + dz * dz, v = l2 > 1e-9 ? m_clamp(((p.x - g.ax) * dx + (p.z - g.az) * dz) / l2, 0, 1) : 0;
        double ex = g.ax + dx * v - p.x, ez = g.az + dz * v - p.z;
        if (ex * ex + ez * ez < r * r && g.ay + (g.by - g.ay) * v < p.y + above) hit = true;
    });
    return hit;
}
static bool track_within(V3 p, double r, int self, bool sideOnly, double above = 1.0) { return track_within_but(p, r, self, sideOnly, above, [](const TrackSeg&) { return false; }); }
// The way a track that ends at p, heading along dir, should leave: along the track it meets there, if
// one passes within half a metre and within 25 degrees. (Today's map draws a switch as a straight
// line off the track at the angle of the frog; drawn so, the rails broke away at a kink.)
static V3 join_dir(V3 p, V3 dir, int self) {
    V3 best = dir; double bc = 0.9;
    tracks_scan(p.x, p.z, 1.0, [&](const TrackSeg& g) {
        if (g.id == self) return;
        double dx = g.bx - g.ax, dz = g.bz - g.az, l2 = dx * dx + dz * dz; if (l2 < 1e-9) return;
        double v = m_clamp(((p.x - g.ax) * dx + (p.z - g.az) * dz) / l2, 0, 1), ex = g.ax + dx * v - p.x, ez = g.az + dz * v - p.z;
        if (ex * ex + ez * ez > 0.5 * 0.5 || m_abs(g.ay + (g.by - g.ay) * v - p.y) > 0.4) return;
        double l = m_sqrt(l2), c = (dx * dir.x + dz * dir.z) / l;
        if (m_abs(c) > bc) { bc = m_abs(c); best = V3{dx / l, 0, dz / l} * (c < 0 ? -1.0 : 1.0); }
    });
    return best;
}

static void build_track_range(MeshBuilder& mb, const RouteData& rd, V3 anchor, double s0, double s1, LatFn latf, int seed);
static double route_curvature(const RouteData& rd, double s);
// How finely a stretch of the route's own track is swept: every 5 m, or every 1.25 m where it holds a curve of less than
// 150 m radius (the Loop's corners, of 30 m or so). In 5 m chords such a curve's rails, deck and girders were a polygon
// with a corner of ten degrees at every station, the rails a hand's breadth off the ties (which are set one by one on
// the true curve) and off the wheels; a side track's curve has always been cut finer (build_branches).
static double track_step(const RouteData& rd, double s0, double s1) {
    for (double s = s0; s <= s1 + 0.01; s += 5) if (s > 13 && s < route_length(rd) - 13 && route_curvature(rd, s) > 1.0 / 150) return 1.25;
    return 5;
}
// the ties of a lean section (quality.h, leanTies): their mean colour, as much of it as ties 0.23 m wide every 0.55 m cover
static const Col TIE_BAND = {74, 56, 41, 107};
// A section's track, in the stretches it falls into: ballasted, or (Milwaukee) laid in the paving.
static void build_track(MeshBuilder& mb, const RouteData& rd, V3 anchor, double s0, LatFn latf, int seed) {
    double cut[5 + 16] = {ROUTE_STREET0 - 20, ROUTE_STREET0 + STREET_LINK_A, ROUTE_STREET0 + STREET_LINK_B, ROUTE_STREET0 + STREET_RUNS[2].b, ROUTE_STREET0 + STREET_RUNS[3].b};
    int nc = 5;
    line_runs();
    for (int i = 0; i < NLRUNS; i++) { cut[nc++] = LRUNS[i].a; cut[nc++] = LRUNS[i].b; }      // (a line's own streets)
    for (int i = 1; i < nc; i++) for (int j = i; j > 0 && cut[j] < cut[j - 1]; j--) { double t = cut[j]; cut[j] = cut[j - 1]; cut[j - 1] = t; }
    double a = s0, end = s0 + SECTION_LEN;
    if (!line_on_main(s0) && end > route_length(rd)) end = route_length(rd);       // a line of its own ends at its terminal's bumpers (Linden), not at the section's end
    if (end <= a) return;
    for (int i = 0; i < nc; i++) { double c = cut[i]; if (c > a + 1 && c < end - 1) { build_track_range(mb, rd, anchor, a, c, latf, seed); a = c; } }
    build_track_range(mb, rd, anchor, a, end, latf, seed);
}
// Where the line's own steel, or that of the line seen from it, goes over the C&NW's bank (cnw_bank.h, BankOver): over_bridge draws what carries the tracks there, and what is laid along the rest of the steel leaves it out
static BankOver OVER_OWN = {0, 0}, OVER_OTHER = {0, 0};
template <class F> static void but_over(double s0, double s1, F lay) {
    if (OVER_OWN.b <= s0 || OVER_OWN.a >= s1) { lay(s0, s1); return; }
    if (OVER_OWN.a > s0) lay(s0, OVER_OWN.a);
    if (OVER_OWN.b < s1) lay(OVER_OWN.b, s1);
}
static void build_track_range(MeshBuilder& mb, const RouteData& rd, V3 anchor, double s0, double s1, LatFn latf, int seed) {
    double lat = 0, sm = (s0 + s1) / 2;
    if (latf && latf(rd, s0) >= TRACK_ABSENT && latf(rd, s1) >= TRACK_ABSENT && latf(rd, sm) >= TRACK_ABSENT) return;
    SWEEP_LAT = latf;
    if (world_track_paved(sm)) {          // track in the street: paving up to the rail heads, the heads and the flangeways showing
        Col pave = rgb(0.36, 0.36, 0.37), groove = rgb(0.20, 0.19, 0.18), head = rgb(0.56, 0.57, 0.60);
        ProfPt slab[] = {{-2.45, -0.26, pave}, {-2.1, -0.015, pave}, {2.1, -0.015, pave}, {2.45, -0.26, pave}};
        if (!street_run(sm)) sweep(mb, rd, anchor, s0, s1, 5, lat, slab, 4, false, 0, 0);       // in a street run the whole street is one piece (build_street)
        if (route_bridge_weight(rd, sm, 0) > 0) {
            Col steel = rgb(0.20, 0.21, 0.22), steelLo = rgb(0.14, 0.15, 0.16);
            ProfPt deck[] = {{-2.2, -1.9, steelLo}, {-2.2, -0.12, steel}, {2.2, -0.12, steel}, {2.2, -1.9, steelLo}};
            sweep(mb, rd, anchor, s0, s1, 5, lat, deck, 4, false, 0.05, 2);
        }
        for (int side = -1; side <= 1; side += 2) {
            double x = side * (1.435 / 2 + 0.035);
            ProfPt rail[] = {{x - 0.035, 0.0, head}, {x + 0.035, 0.0, head}};
            ProfPt fl[] = {{x - side * 0.035, -0.005, groove}, {x - side * 0.085, -0.005, groove}};
            sweep(mb, rd, anchor, s0, s1, 5, lat, rail, 2, false, 0, 0);
            sweep(mb, rd, anchor, s0, s1, 5, lat, fl, 2, false, 0, 0);
        }
        SWEEP_LAT = nullptr;
        return;
    }
    const Ballast BL = ballast_own((s0 + s1) / 2);
    Col bal = BL.top, balLo = BL.low;
    double top = -RAIL_H - 0.03;
    // (Milwaukee, the right-of-way from 5th Street to 6th Street: curves of 91 m radius, laid in steps of 1.25 m. In 5 m
    // steps each rail was a string of chords that turned 3 degrees at every joint and stood 3 cm off its curve between,
    // half out of the slot the paving of a crossing leaves for it.)
    const bool mkeLink = line_on_main(s0) && s0 > ROUTE_STREET0 + STREET_LINK_A - 1 && s1 < ROUTE_STREET0 + STREET_LINK_B + 1;
    const double step = mkeLink ? (s1 - s0) / m_max(1.0, m_floor((s1 - s0) / 1.25 + 0.5)) : track_step(rd, s0, s1);      // (and every other curve of under 150 m radius: the Loop's corners)
    ProfPt ballast[] = {{-2.35, -FORM_DROP + 0.01, balLo}, {-1.5, top, bal}, {1.5, top, bal}, {2.35, -FORM_DROP + 0.01, balLo}};
    sweep(mb, rd, anchor, s0, s1, step, lat, ballast, 4, false, 0.16, 1);
    // soft edges: ballast scattering out over the formation, and the dark stain between the rails
    Col ba = balLo, b0 = balLo; b0.a = 0; ba.a = 200;
    ProfPt featherL[] = {{-3.3, -FORM_DROP + 0.03, b0}, {-2.3, -FORM_DROP + 0.03, ba}};
    ProfPt featherR[] = {{2.3, -FORM_DROP + 0.03, ba}, {3.3, -FORM_DROP + 0.03, b0}};
    sweep(mb, rd, anchor, s0, s1, step, lat, featherL, 2, true, 0, 1);
    sweep(mb, rd, anchor, s0, s1, step, lat, featherR, 2, true, 0, 1);
    Col st = BL.stain, st0 = st; st.a = 215; st0.a = 0;      // (rusty brown, as the photographs have it: it was a thin wash of near black)
    ProfPt stain[] = {{-1.1, top + 0.02, st0}, {-0.45, top + 0.02, st}, {0.45, top + 0.02, st}, {1.1, top + 0.02, st0}};
    sweep(mb, rd, anchor, s0, s1, step, lat, stain, 4, true, 0, 1);
    // bridge deck under this track
    Col steel = rgb(0.20, 0.21, 0.22), steelLo = rgb(0.14, 0.15, 0.16);
    ProfPt deck[] = {{-1.9, -1.9, steelLo}, {-1.9, -RAIL_H - TIE_H, steel}, {1.9, -RAIL_H - TIE_H, steel}, {1.9, -1.9, steelLo}};
    but_over(s0, s1, [&](double a, double b) { sweep(mb, rd, anchor, a, b, step, lat, deck, 4, false, 0.05, 2); });
    // rails
    Col head = rgb(0.62, 0.63, 0.66), web = rgb(0.33, 0.22, 0.16);
    for (int side = -1; side <= 1; side += 2) {
        double x = side * (1.435 / 2 + 0.035);
        ProfPt rail[] = {{x - 0.06, -RAIL_H, web}, {x - 0.035, 0, web}, {x - 0.035, 0, head}, {x + 0.035, 0, head}, {x + 0.035, 0, web}, {x + 0.06, -RAIL_H, web}};
        sweep(mb, rd, anchor, s0, s1, step, lat, rail, 2, false, 0, 0);
        sweep(mb, rd, anchor, s0, s1, step, lat, rail + 2, 2, false, 0, 0);
        sweep(mb, rd, anchor, s0, s1, step, lat, rail + 4, 2, false, 0, 0);
    }
    // ties (in a lean section, where the render quality has it so: one strip of their colour between the ballast's
    // shoulders, as dark as ties at their pitch are from far off)
    const double pitch = 0.55;
    int i0 = (int)m_floor(s0 / pitch) + 1, i1 = (int)m_floor(s1 / pitch);
    if (LEAN && !quality().leanTies) {
        ProfPt band[] = {{-1.3, -RAIL_H, TIE_BAND}, {1.3, -RAIL_H, TIE_BAND}};
        sweep(mb, rd, anchor, s0, s1, step, lat, band, 2, true, 0, 1);
        i1 = i0 - 1;
    }
    for (int i = i0; i <= i1; i++) {
        Frame f = route_frame(rd, i * pitch);
        if (latf) { lat = latf(rd, i * pitch); if (lat >= TRACK_ABSENT) continue; }
        double h = hash2(i, seed);
        Col c = rgb(0.25 + 0.08 * h, 0.19 + 0.06 * h, 0.14 + 0.04 * h);
        V3 o = f.p + f.r * lat - anchor + f.u * -RAIL_H;
        double iv[8]; int np = tie_pieces(f.p + f.r * lat, level(f.r), seed - 1, iv);       // through a switch the senior track's timbers run under both; at a crossing they run through
        for (int q = 0; q < np; q++) {
            V3 l0 = f.r * iv[2 * q], l1 = f.r * iv[2 * q + 1], w = f.t * 0.115, d = f.u * -TIE_H;
            mb.quad(o + l0 - w, o + l1 - w, o + l1 + w, o + l0 + w, c);
            Col cs = scale(c, 0.8);
            mb.quad(o + l0 - w + d, o + l1 - w + d, o + l1 - w, o + l0 - w, cs);
            mb.quad(o + l1 + w + d, o + l0 + w + d, o + l0 + w, o + l1 + w, cs);
        }
    }
    SWEEP_LAT = nullptr;
}

// ---- roads ----
static const int MAX_OVERS = 512;
static float OVER_L[MAX_OVERS], OVER_R[MAX_OVERS];      // how far left and right of our line a street bridge's span reaches: over the other tracks beside ours too (set in world_init)
// The level length of a street bridge's deck, along the street from where it crosses our line
// (t0 back, t1 on, in the direction of the bridge's u): 26 m either way, or as far as it takes to
// carry it over every track under it and 8 m beyond.
static void over_span(const World& w, int i, double& t0, double& t1) {
    const SceneOver& o = w.scene->overs[i];
    Frame f = route_frame(*w.route, o.s);
    double ur = o.ux * f.r.x + o.uz * f.r.z; if (m_abs(ur) < 0.3) ur = ur < 0 ? -0.3 : 0.3;
    double lo = i < MAX_OVERS ? OVER_L[i] - 8.0 : 0, hi = i < MAX_OVERS ? OVER_R[i] + 8.0 : 0;
    double a = lo / ur, b = hi / ur;
    t0 = m_min(-26.0, m_min(a, b)); t1 = m_max(26.0, m_max(a, b));
}
// Deck level of a street bridge over the track: clear of the trains, and no lower
// than the ground the street comes from on either side.
double world_over_level(const World& w, int i) {
    const RouteData& rd = *w.route;
    const SceneOver& o = w.scene->overs[i];
    V3 c = route_frame(rd, o.s).p;
    double t0, t1; over_span(w, i, t0, t1);
    double a = grid_height(rd, c.x + o.ux * (t1 + 34), c.z + o.uz * (t1 + 34)), b = grid_height(rd, c.x + o.ux * (t0 - 34), c.z + o.uz * (t0 - 34));
    return m_max(c.y + 5.4, (a + b) / 2 + 0.2);
}
bool world_over_edge(const World& w, int i, int side, V3& at, V3& along) {
    const RouteData& rd = *w.route; const SceneData& sc = *w.scene; const SceneOver& ov = sc.overs[i]; const Frame f = route_frame(rd, ov.s);
    const int idx = (int)(ov.s / SECTION_LEN); double best = 40; bool found = false;
    for (int k = idx - 1; k <= idx + 1; k++) {
        if (k < 0 || k >= sc.nsec) continue;
        for (int r = sc.roadSec[k]; r < sc.roadSec[k + 1]; r++) {
            const SceneRoad& road = sc.roads[r]; const float* q = sc.rpts + road.first * 2;
            if (road.kind > 3) continue;
            for (int j = 0; j + 1 < road.n; j++) {                                // the piece of the street that passes over our track
                const V3 a = {q[j * 2], 0, q[j * 2 + 1]}, b = {q[j * 2 + 2], 0, q[j * 2 + 3]};
                const double la = (a.x - f.p.x) * f.r.x + (a.z - f.p.z) * f.r.z, lb = (b.x - f.p.x) * f.r.x + (b.z - f.p.z) * f.r.z;
                if ((la < 0) == (lb < 0) || m_abs(la - lb) < 1e-6) continue;
                const V3 c = a + (b - a) * (la / (la - lb)); const double off = m_abs((c.x - f.p.x) * f.t.x + (c.z - f.p.z) * f.t.z);
                if (off >= best) continue;
                V3 d = normalize(b - a); if (d.x * f.r.x + d.z * f.r.z < 0) d = d * -1.0;
                V3 n = {-d.z, 0, d.x}; if ((n.x * f.t.x + n.z * f.t.z) * side < 0) n = n * -1.0;
                best = off; found = true; along = d; at = c + n * ((road.width + 3.6) / 2); at.y = world_over_level(w, i) + (road.kind <= 1 ? 0.15 : 0.13);
            }
        }
    }
    return found;
}
bool WORLD_NO_XING = false;      // (for comparing: streets as they were before 0.2.17)
// level crossings (see further on): level with the rails to X_HALF from a track's centre line; the approaches' length;
// half the gauge, the flangeway's and the rail head's width; a street's walks beyond its edge
const double X_HALF = 2.6, X_RAMP = 22.0, X_GAUGE = 1.435 / 2, X_FLANGE = 0.07, X_HEAD = 0.07, X_WALKS = 2.45, X_VERGE = 0.95, X_SHOULDER = 0.6, X_FOOT = 0.9;
// What a street has beyond its roadway, each side: where it is built up, a verge (X_VERGE) and a walk, whose outer edge lies X_WALKS out and 16 cm over the street's own grade; where it is not
// (ROAD_NO_WALKS, tools/road_walks.py: out in the country, through a yard), a shoulder of earth that falls from the roadway's edge to the street's grade in X_SHOULDER, and on into the ground.
// Across the rails the paving is as wide as that. Whatever lies along a street or gives way to one asks here. (How far off the crossing the wires' supports keep, how the ground is cut down to a
// street and how long its approaches are do not depend on it.)
struct StreetEdge { bool walks; double out, own; };      // out: the street's outer edge from the roadway's; own: how far that edge lies over the street's grade
static StreetEdge street_edge(int flags) { return flags & ROAD_NO_WALKS ? StreetEdge{false, X_SHOULDER, 0.0} : StreetEdge{true, X_WALKS, 0.16}; }
static StreetEdge street_edge(const SceneRoad& road) { return street_edge(road.flags); }
// (for src/sim.cpp) where a path from a platform that begins beyond the bridge `span` (whose abutment `end` it stands by) meets the walk of the street below, lat metres out from our track: the
// street under that bridge or, where none passes under it (Downey's, 42.07 mi: a second span beside the street's, over low ground), under the next one, if that follows close on it. false: no street
bool world_street_walk(const RouteData& rd, int span, int end, double lat, double& s) {
    const int dir = end ? -1 : 1;
    for (int k = span, n = 0; k >= 0 && k < rd.nspans && k < 256 && n < 2; k += dir, n++) {
        if (rd.spans[k].kind != SPAN_BRIDGE || (n && (dir < 0 ? rd.spans[k - dir].s0 - rd.spans[k].s1 : rd.spans[k].s0 - rd.spans[k - dir].s1) > 12)) return false;
        const Abut& a = ABUTS[k][end]; if (a.kerb <= 0) continue;
        s = a.sx + a.tan * m_clamp(lat, a.lo, a.hi) - dir * (a.kerb + m_max(0.0, street_edge(a.street).out - 0.35)) * m_sqrt(1 + a.tan * a.tan); return true;
    }
    return false;
}
// A street crosses if it meets the line at 13 degrees or more (0.2.18; it was 20, and a street at 15.5 degrees at 66.42 mi
// was cut off either side of the tracks). What lies along the roadbed for more than 45 m is still not a crossing.
const double X_ALONG = 0.975;
// "On the level": the ground 22 m out either side within this of the rails (0.2.18: 3 m, and the approaches 22 m long; it was
// 2.2 m and 16 m, and streets that cross the line on its low bank at 48.19 and 88.83 mi, 2 m and 2.2 m up, stopped either side).
const double X_LEVEL = 3.0;
struct XSpot { double s, slope, half; float cx, cz; int road; float ux, uz; };      // road: the piece of street that crosses (-1: two pieces that meet on the track); ux, uz: the street's way there
static Vec<XSpot> XSPOTS;
// bring a street's own grade g up to the rails at a grade crossing, and up to the
// deck where it bridges the track
static double over_slant_hold(const World& w, int i, double x, double z);
static double road_adjust(const World& w, double x, double z, double g, bool crossings = true) {
    const RouteData& rd = *w.route;
    // At a level crossing: any street's (0.2.17: it was the gated ones only, and every street within 40 m of one was raised;
    // now a street is raised where it lies on the crossing street's own line, so that a piece that carries the street on
    // beyond the crossing, or one that joins it beside the track, meets it at its height, and a street that only passes
    // near keeps its own).
    for (int i = 0; i < XSPOTS.n && crossings && !WORLD_NO_XING; i++) {
        const XSpot& xs = XSPOTS[i];
        double dx = x - xs.cx, dz = z - xs.cz, reach = xs.half + 45;
        if (dx * dx + dz * dz > reach * reach) continue;
        double s, lat;
        route_locate(rd, x, z, s, lat);
        double wf = 1 - m_clamp((m_abs(s - (xs.s + lat * xs.slope)) - xs.half) / 8, 0, 1);
        if (wf <= 0) continue;
        // (level with the rails to 2.6 m out from the outer tracks' centre lines, as the crossing itself is drawn: X_HALF)
        double fl = route_left(rd, s) - X_HALF, out = lat > X_HALF ? lat - X_HALF : lat < fl ? fl - lat : 0;
        double k = 1 - m_clamp(out / X_RAMP, 0, 1);
        k = k * k * (3 - 2 * k) * wf * wf * (3 - 2 * wf);
        g = g + (route_frame(rd, s).p.y - 0.13 - g) * k;
    }
    for (int i = 0; i < w.scene->ncross && crossings && WORLD_NO_XING; i++) {
        V3 c = route_frame(rd, w.scene->cross[i].s).p;
        if ((x - c.x) * (x - c.x) + (z - c.z) * (z - c.z) > 40 * 40) continue;
        double s, lat;
        route_locate(rd, x, z, s, lat);
        double fl = form_l(rd, s), out = lat > FORM_R + 2 ? lat - FORM_R - 2 : lat < fl - 2 ? fl - 2 - lat : 0;
        double k = 1 - m_clamp(out / 16, 0, 1);
        k = k * k * (3 - 2 * k);
        g = g + (route_frame(rd, s).p.y - 0.13 - g) * k;
    }
    g = bridge_dip(rd, x, z, g);      // under a railway bridge of ours: the street's dip
    for (int i = 0; i < w.scene->novers; i++) {
        const SceneOver& o = w.scene->overs[i];
        V3 c = route_frame(rd, o.s).p;
        double d = m_sqrt((x - c.x) * (x - c.x) + (z - c.z) * (z - c.z));
        if (d > 200) continue;
        // level the whole length of the span (over our tracks and any others beside them), then down to the ground within 45 m
        double t0, t1; over_span(w, i, t0, t1);
        double ul = m_sqrt(o.ux * o.ux + o.uz * o.uz), ux = o.ux / ul, uz = o.uz / ul;
        double t = (x - c.x) * ux + (z - c.z) * uz, p = m_abs((x - c.x) * uz - (z - c.z) * ux);
        double out = t < t0 + 26 ? t0 + 26 - t : t > t1 - 26 ? t - (t1 - 26) : 0;
        d = m_sqrt(out * out + p * p);
        const double hold = over_slant_hold(w, i, x, z);      // (a street that slants through the bridge is over the tracks far beyond that: level there too)
        if (d > 75 && hold <= 0) continue;
        double k = 1 - m_clamp((d - 26) / 45, 0, 1);
        k = k * k * (3 - 2 * k);
        if (hold > k) k = hold;
        double deck = world_over_level(w, i);
        if (deck > g) g = g + (deck - g) * k;
    }
    return g;
}
static double landing_hold(const World& w, double x, double z);
// A street knows nothing of a railroad's cutting (Undug); but where it crosses such a track on the level it comes to the rails, its surface (0.13 to 0.15 m over this) just under their heads for 2.6 m either way of the track's middle and its own
// again 7 m out. One that passes more than 0.45 m over or under that is left alone (a bridge; two places where the land lies so much lower). (Until 0.3.55 two streets lay over the rails they cross, by 16 and 26 cm: the Chicago & North Western's at 25.52 mi and at Willow Road, 26.05 mi.)
static double dug_crossing(double x, double z, double y) {
    double d, rails; if (!dug_rails(x, z, 7.0, 1e9, d, rails)) return y;
    const double to = rails - 0.19, t = m_clamp((d - 2.6) / 4.4, 0, 1); return m_abs(y - to) > 0.45 ? y : to + (y - to) * t * t * (3 - 2 * t);
}
static double road_base(const World& w, double x, double z) { Undug land; return m_max(road_adjust(w, x, z, dug_crossing(x, z, world_ground(*w.route, x, z))), landing_hold(w, x, z)); }
// Streets meet on the level. Each street takes its height from the ground under its own centre line, so
// where one came down a slope to another it reached the other's level only at the other's middle: it
// stood proud of the roadway, or sank under it, across half the street. A street is at the level of
// the junction all across it and for a metre beyond its edge, and eases to its own grade from there.
// Where the track lies in the street (Milwaukee) the level is that street's, out to beyond its walks.
static const SceneData* JLEVEL_FOR = nullptr; static float* JLEVEL = nullptr; static int JLEVEL_GEN = -1;
static double road_ground_plain(const World& w, double x, double z, bool crosses);
static double pave_road_level(const RouteData& rd, double x, double z, double& k, int only);
// Where a street crosses another line's railway on the level (line.h, OtherRailway): between that line's two tracks at the rails' height as they are drawn here; the street's way, square to the tracks; half its width; how far right and left of
// the place the paving lies level with the rails. Beyond that it comes down to the street over OX_RAMP metres.
struct OtherX { V3 c, u, r; double hw, out; }; static OtherX OX[16]; static int NOX = 0; const double OX_RAMP = 7.0;
static double other_crossing_level(double x, double z, double g) {
    for (int i = 0; i < NOX; i++) {
        const OtherX& o = OX[i]; const double dx = x - o.c.x, dz = z - o.c.z; if (dx * dx + dz * dz > 40 * 40 || m_abs(dx * o.u.z - dz * o.u.x) > o.hw + 1.5) continue;
        const double l = m_abs(dx * o.r.x + dz * o.r.z) - o.out; return l <= 0 ? m_max(g, o.c.y) : l < OX_RAMP ? m_max(g, o.c.y + (g - o.c.y) * l / OX_RAMP) : g;
    }
    return g;
}
double world_road_ground(const World& w, double x, double z, bool crosses) {
    double g = road_ground_plain(w, x, z, crosses); if (w.roam && NOX) g = other_crossing_level(x, z, g);
    // (5th Street, Chase Avenue and Hayes Avenue, 91.14 mi) A street that comes into the paved place there is drawn at the
    // level of its mouth for 5 m and eases to its own grade over 22 m more (road_points). This level, which the street's
    // traffic rides on, eased to the land's over another length, and Chase Avenue's vehicles stood up to 30 cm over its
    // roadway north-west of the place, where the ground climbs. It follows the mouth's level as the drawn street does.
    const RouteData& rd = *w.route; double pk, pl = pave_road_level(rd, x, z, pk, 3);
    if (pk > 0 && pave_dist(rd, x, z) > 0) g += (pl - 0.15 - g) * pk;
    return g;
}
static double road_ground_plain(const World& w, double x, double z, bool crosses) {
    double h = road_base(w, x, z);
    const SceneData& sc = *w.scene; const RouteData& rd = *w.route;
    if (!sc.junctionSec) return h;
    if (JLEVEL_FOR != &sc || JLEVEL_GEN != LINE_GEN) {
        if (JLEVEL) { el_free(JLEVEL); JLEVEL = nullptr; }
        JLEVEL_GEN = LINE_GEN;
        int n = sc.junctionSec[sc.nsec];
        JLEVEL = (float*)el_alloc(sizeof(float) * (usize)(n + 1));
        for (int j = 0; j < n; j++) JLEVEL[j] = -1e30f;
        JLEVEL_FOR = &sc;
    }
    double s, lat; route_locate(rd, x, z, s, lat);
    int idx = (int)(s / SECTION_LEN); double best = 0, level = h;
    const StreetRun* sr = street_run(s);
    // Where that street is on a bridge it is the deck, and nothing beside it or under it. (Until 0.3.4 what passes under the 6th Street viaduct was at its deck's level too:
    // at 93.45 mi the vehicles of the street below climbed from the ground, 9 m, and drove across the deck in mid-air.)
    if (sr && route_bridge_weight(rd, s, 0) > 0 && (crosses || m_abs(lat - lat_street(rd, s)) > sr->half + 3.0)) sr = nullptr;
    if (sr) {          // beside a street the track lies in: at that street's level from the edge of its walks inward, whatever junction the map records
        double hs = route_frame(rd, s).p.y - 0.165, d = m_abs(lat - lat_street(rd, s)) - (sr->half + 3.0), L = m_clamp(m_abs(h - hs) / 0.08, 12, 45);
        double u = m_clamp(d / L, 0, 1); best = 1 - u * u * (3 - 2 * u); level = hs;
        if (best >= 1) return hs;
    }
    {   // beside one of the paved places where the tracks leave 5th Street and come into 6th Street (pave_init): at its level
        double pd = pave_dist(rd, x, z);
        if (pd < 48) {
            double hs = route_frame(rd, s).p.y - 0.165, L = m_clamp(m_abs(h - hs) / 0.08, 12, 45), u = m_clamp((pd - 3.0) / L, 0, 1), wgt = 1 - u * u * (3 - 2 * u);
            if (wgt >= 1) return hs;
            if (wgt > best) { best = wgt; level = hs; }
        }
    }
    for (int k = idx - 1; k <= idx + 1; k++) {
        if (k < 0 || k >= sc.nsec) continue;
        for (int j = sc.junctionSec[k]; j < sc.junctionSec[k + 1]; j++) {
            const SceneJunction& J = sc.junctions[j];
            double dx = x - J.x, dz = z - J.z, d2 = dx * dx + dz * dz;
            if (d2 > 70.0 * 70.0) continue;
            double js, jl; route_locate(rd, J.x, J.z, js, jl);
            const StreetRun* sr = street_run(js);
            if ((sr && m_abs(jl - lat_street(rd, js)) < sr->half + 4) || pave_dist(rd, J.x, J.z) < 4) continue;           // on a track street: done above
            if (JLEVEL[j] < -1e29f) JLEVEL[j] = (float)road_base(w, J.x, J.z);
            double hj = JLEVEL[j], d = m_sqrt(d2) - (m_max(J.aw, J.bw) + 1.0), L = m_clamp(m_abs(h - hj) / 0.08, 10, 30);
            double u = m_clamp(d / L, 0, 1), wgt = 1 - u * u * (3 - 2 * u);
            if (wgt > best) { best = wgt; level = hj; }
        }
    }
    return level + (h - level) * (1 - best);
}
static bool near_over(const World& w, double x, double z, double reach) {
    for (int i = 0; i < w.scene->novers; i++) {
        const SceneOver& o = w.scene->overs[i];
        V3 c = route_frame(*w.route, o.s).p;
        if ((x - c.x) * (x - c.x) + (z - c.z) * (z - c.z) < reach * reach) return true;
        double t0, t1; over_span(w, i, t0, t1);
        if (t0 > -27 && t1 < 27) continue;                       // (a longer span: anywhere along it)
        double ul = m_sqrt(o.ux * o.ux + o.uz * o.uz), t = ((x - c.x) * o.ux + (z - c.z) * o.uz) / ul, p = m_abs((x - c.x) * o.uz - (z - c.z) * o.ux) / ul;
        double out = t < t0 + 26 ? t0 + 26 - t : t > t1 - 26 ? t - (t1 - 26) : 0;
        if (out * out + p * p < reach * reach) return true;
    }
    return false;
}
// Road bridges over the river and the harbours, and over other railroads. The elevation data's banks are blurred: at a
// bridge's own ends the ground is already on its way down to the water, or into the railroad's cut, and a deck drawn level
// between them lay on the water, or on the rails (Jackson Drive on the Illinois Central's: 0.2.95). Such a bridge lands
// instead on the highest ground within 60 m beyond each end (the street it carries), and the streets that meet it there are
// held up to that level on fill, easing off at 1 in 50 over 90 m, on its own bank. Over a railroad it lands no lower than
// lets a train pass under it (RAIL_CLEAR).
// A bridge over water lies level (0.2.96): where one bank is lower its end there is brought up to the other's level, as far
// as an approach of 1 in 14 reaches the ground within 75 m, and before it comes near our own track. (LaSalle Street's deck
// ran down 4.6 m to the low bank north of the river, 3.2 m under the street it carries: that street was held up by the
// landing on the other bank. 31 bridges missed their streets so.)
// Above the ground's own level only the approach is held up and what meets it, not a street that runs along the water or the
// tracks and under the bridge (dir; ux, uz the way out from the bridge); it comes down to the ground on the way out at the
// gentlest grade that meets it, no flatter than 1 in 50, and beyond that place (reach) by a further 1 in 12. Where another
// bridge's end faces it across less than 90 m of street, that street runs evenly from the one deck to the other (facing).
struct Landing { float x, z, y; double fall, ux, uz, reach; bool dir, wet, facing; };      // (dir false: every street about it on its own bank, reach metres back over the bridge)
const double RAIL_CLEAR = 5.8;                       // rail to the deck of a street over it: 4.9 m clear, and the deck
// The highest rail of another railroad's tracks passing under a street's bridge, or -1e9: none does, or it passes over the bridge.
static double rails_under(const World& w, const SceneRoad& road) {
    const RouteData& rd = *w.route; const float* q = w.scene->rpts + road.first * 2; const int n = road.n;
    double x0 = 1e9, x1 = -1e9, z0 = 1e9, z1 = -1e9, len = 0, top = -1e9;
    for (int i = 0; i < n; i++) {
        x0 = m_min(x0, q[i * 2]); x1 = m_max(x1, q[i * 2]); z0 = m_min(z0, q[i * 2 + 1]); z1 = m_max(z1, q[i * 2 + 1]);
        if (i) len += m_sqrt((q[i * 2] - q[i * 2 - 2]) * (q[i * 2] - q[i * 2 - 2]) + (q[i * 2 + 1] - q[i * 2 - 1]) * (q[i * 2 + 1] - q[i * 2 - 1]));
    }
    if (len < 0.01) return top;
    Undug land; const double h0 = world_ground(rd, q[0], q[1]), h1 = world_ground(rd, q[n * 2 - 2], q[n * 2 - 1]);
    for (int k = 0; k < NBRANCH_RAILS; k++) {
        const SceneRail& p = BRANCH_RAILS[k];
        if (p.x < x0 - 60 || p.x > x1 + 60 || p.z < z0 - 60 || p.z > z1 + 60 || p.next < 0 || (p.kind & 8192)) continue;      // (8192: in a tunnel)
        const SceneRail& g = BRANCH_RAILS[p.next]; double at = 0;
        for (int i = 0; i + 1 < n; i++) {
            const double ax = q[i * 2], az = q[i * 2 + 1], dx = q[i * 2 + 2] - ax, dz = q[i * 2 + 3] - az, l = m_sqrt(dx * dx + dz * dz), ex = (double)g.x - p.x, ez = (double)g.z - p.z, D = dx * ez - dz * ex;
            if (m_abs(D) > 1e-9) {
                const double t = ((p.x - ax) * ez - (p.z - az) * ex) / D, u = ((p.x - ax) * dz - (p.z - az) * dx) / D;
                if (t >= 0 && t <= 1 && u >= 0 && u <= 1) {
                    const double ry = branch_height(rd, p) * (1 - u) + branch_height(rd, g) * u, deck = h0 + (h1 - h0) * (at + l * t) / len;
                    if (ry < deck + 0.3) top = m_max(top, ry);
                }
            }
            at += l;
        }
    }
    return top;
}
static bool over_water(const World& w, const SceneRoad& road) {
    const float* q = w.scene->rpts + road.first * 2;
    for (int i = 0; i + 1 < road.n; i++)
        for (int k = 0; k <= 8; k++) {
            const double x = q[i * 2] + (q[i * 2 + 2] - q[i * 2]) * k / 8, z = q[i * 2 + 1] + (q[i * 2 + 3] - q[i * 2 + 1]) * k / 8;
            if (in_water(x, z) || grid_height(*w.route, x, z) < LAKE_LEVEL + 0.8) return true;
        }
    return false;
}
const int LAND_MAX = 1024;
static Landing LAND[LAND_MAX]; static int NLAND = 0; static const SceneData* LAND_FOR = nullptr; static int LAND_GEN = -1;
static void landings(const World& w) {
    const SceneData& sc = *w.scene; const RouteData& rd = *w.route;
    LAND_FOR = &sc; LAND_GEN = LINE_GEN; NLAND = 0; Undug land;
    int n = sc.roadSec[sc.nsec];
    for (int r = 0; r < n; r++) {
        const SceneRoad& road = sc.roads[r];
        if (!(road.flags & ROAD_BRIDGE) || road.kind > 3 || road.n < 2) continue;
        const float* q = sc.rpts + road.first * 2;
        int m = road.n / 2;
        if (near_over(w, q[m * 2], q[m * 2 + 1], 80)) continue;                 // over our track: its deck is set from the rails
        const bool wet = over_water(w, road); const double rail = rails_under(w, road);
        if (!wet && rail < -1e8) continue;
        struct End { double x, z, dx, dz, h, y, g[8]; int n; } E[2]; double len = 0; bool good = true;      // g: the ground 10, 20 ... 75 m on; n: how many of those before our own track
        for (int i = 0; i + 1 < road.n; i++) len += m_sqrt((q[i * 2 + 2] - q[i * 2]) * (q[i * 2 + 2] - q[i * 2]) + (q[i * 2 + 3] - q[i * 2 + 1]) * (q[i * 2 + 3] - q[i * 2 + 1]));
        for (int e = 0; e < 2; e++) {
            int a = e ? road.n - 1 : 0, b = e ? road.n - 2 : 1; End& o = E[e];
            o.dx = q[a * 2] - q[b * 2]; o.dz = q[a * 2 + 1] - q[b * 2 + 1]; const double L = m_sqrt(o.dx * o.dx + o.dz * o.dz);
            if (L < 0.01) { good = false; break; }
            o.dx /= L; o.dz /= L; o.x = q[a * 2]; o.z = q[a * 2 + 1]; o.n = 0; bool open = true;
            o.h = world_ground(rd, o.x, o.z);
            for (int k = 0; k < 8; k++) {
                const double d = k < 7 ? 10.0 * (k + 1) : 75.0, x = o.x + o.dx * d, z = o.z + o.dz * d; double s, lat;
                o.g[k] = world_ground(rd, x, z); if (k < 6) o.h = m_max(o.h, o.g[k]);
                route_locate(rd, x, z, s, lat);
                if (s >= 0 && s <= route_length(rd) && lat < 30 && lat > route_left(rd, s) - 30) open = false;
                if (open) o.n = k + 1;
            }
            o.y = rail > -1e8 ? m_max(o.h, rail + RAIL_CLEAR) : o.h;
        }
        if (!good) continue;
        const double own[2] = {E[0].y, E[1].y};
        if (wet) {                                                              // level: the lower end brought up, as far as its approach has room to come down
            const int lo = E[0].y < E[1].y ? 0 : 1; End& o = E[lo]; double cap = o.y;
            for (int k = 0; k < o.n; k++) cap = m_max(cap, o.g[k] + (k < 7 ? 10.0 * (k + 1) : 75.0) / 14);
            o.y = m_min(E[1 - lo].y, cap);
        }
        for (int e = 0; e < 2; e++) {
            const End& o = E[e];
            if (wet && NLAND < LAND_MAX) LAND[NLAND++] = {(float)o.x, (float)o.z, (float)o.h, 0.02, o.dx, o.dz, m_max(0.0, len - 2), false, true, false};      // (over its own deck, not on to the other bank)
            if (NLAND < LAND_MAX) {
                double fall = m_max(0.02, (o.y - o.h) / 75), reach = 90;
                if (o.y > own[e] + 0.05) {                                      // (an end brought up to the other bank's level: down to the ground as it lies on the way out)
                    bool met = false;
                    for (int k = 0; k < 8 && !met; k++) { const double d = k < 7 ? 10.0 * (k + 1) : 75.0; if (o.y - fall * d <= o.g[k]) { met = true; reach = d; } }
                    if (!met) { fall = 1e9; for (int k = 0; k < 8; k++) { const double d = k < 7 ? 10.0 * (k + 1) : 75.0; if ((o.y - o.g[k]) / d < fall) { fall = (o.y - o.g[k]) / d; reach = d; } } }
                }
                LAND[NLAND++] = {(float)o.x, (float)o.z, (float)o.y, fall, o.dx, o.dz, reach, true, wet, false};
            }
        }
    }
    for (int pass = 0; pass < 2; pass++)                                       // first the lower of two facing ends brought up to within 1 in 14 of the other, then the even run between them
        for (int i = 0; i < NLAND; i++) {
            Landing& L = LAND[i]; double best = 90; int to = -1;
            for (int j = 0; j < NLAND && L.dir; j++) {
                const Landing& M = LAND[j]; const double dx = M.x - L.x, dz = M.z - L.z, along = dx * L.ux + dz * L.uz;
                if (M.dir && along > 5 && along < best && m_abs(dx * L.uz - dz * L.ux) < 8 && L.ux * M.ux + L.uz * M.uz < -0.7) { best = along; to = j; }
            }
            if (to < 0) continue;
            if (!pass) { LAND[to].y = m_max(LAND[to].y, (float)(L.y - best / 14)); continue; }
            L.fall = (L.y - LAND[to].y) / best; L.reach = best; L.facing = true;
        }
}
// ---- A street across a ravine ----
// (0.3.7; the owner, 28 December 2026, at 88.38 mi: "that ravine has a culvert but [...] the road the other way" is not fixed, "everything should get one on that") A street takes its level
// from the ground under it, and where one came to a ravine (RAVINE: the course of each that has a culvert) it went down into it and up the other side. It goes over from rim to rim as a
// string drawn tight would, on a bank of its own, and the ravine passes under it in a culvert (culverts_find).
struct GullyWay { int road, big; double x, z, ux, uz, a0, a1, y0, y1, half; };      // the street; where the floor's course crosses its middle line; the way it goes there; its rims, so far along that way, and their levels; half its width
const int GULLY_MAX = 32, GULLY_N = 20; const double GULLY_REACH = 2.0 * GULLY_N, GULLY_LEAST = 0.8;      // m: how far to each side a rim is looked for, every two metres; how deep the ravine must be under the street
static GullyWay GULLY[GULLY_MAX]; static int NGULLY = 0, GULLY_GEN = -1; static const SceneData* GULLY_FOR = nullptr;
static void gullies(const World& w) {
    const SceneData& sc = *w.scene; const RouteData& rd = *w.route; GULLY_FOR = &sc; GULLY_GEN = LINE_GEN; NGULLY = 0;
    for (int c = 0; c < NCULVERTS; c++) {
        double s, lat; route_locate(rd, CULVERTS[c].x, CULVERTS[c].z, s, lat); if (m_abs(lat) > 6) continue; const int at = (int)(s / SECTION_LEN);
        for (int k = at < 3 ? 0 : at - 3; k <= at + 3 && k < sc.nsec; k++) for (int r = sc.roadSec[k]; r < sc.roadSec[k + 1]; r++) {
            const SceneRoad& road = sc.roads[r]; if (road.kind > 3 || (road.flags & (ROAD_BRIDGE | ROAD_TUNNEL | ROAD_WITH_TRACK)) || road.n < 2) continue;
            const float* q = sc.rpts + road.first * 2;
            for (int i = 0; i + 1 < road.n; i++) for (int sd = 0; sd < 2; sd++) for (int j = 0; j + 1 < CULVERTS[c].n[sd] && NGULLY < GULLY_MAX; j++) {
                const float* e = RAVINE + (CULVERTS[c].from[sd] + j) * 2; const double dx = q[i * 2 + 2] - q[i * 2], dz = q[i * 2 + 3] - q[i * 2 + 1], ex = e[2] - e[0], ez = e[3] - e[1], det = dx * ez - dz * ex, L = m_sqrt(dx * dx + dz * dz);
                if (m_abs(det) < 1e-6 || L < 0.01) continue;
                const double t = ((e[0] - q[i * 2]) * ez - (e[1] - q[i * 2 + 1]) * ex) / det, u = ((e[0] - q[i * 2]) * dz - (e[1] - q[i * 2 + 1]) * dx) / det; if (t < 0 || t >= 1 || u < 0 || u >= 1) continue;
                GullyWay G{r, CULVERTS[c].big, q[i * 2] + dx * t, q[i * 2 + 1] + dz * t, dx / L, dz / L, 0, 0, 0, 0, road.width / 2}; const int N = GULLY_N; double g[2 * GULLY_N + 1];
                for (int b = -N; b <= N; b++) g[b + N] = world_ground(rd, G.x + G.ux * b * 2, G.z + G.uz * b * 2);
                double best = -1e9;                                 // the string over the ravine: the highest line at its middle between a point of the ground on each side
                for (int a = -N; a < 0; a++) for (int b = 1; b <= N; b++) { const double y = g[a + N] + (g[b + N] - g[a + N]) * -a / (b - a); if (y > best + 1e-6) { best = y; G.a0 = a * 2; G.a1 = b * 2; G.y0 = g[a + N]; G.y1 = g[b + N]; } }
                if (best - g[N] < GULLY_LEAST) G.y0 = G.y1 = -1e9, G.a0 = -20, G.a1 = 20;      // (the street's own bank stands in the survey: nothing to hold, but the ravine passes under it all the same)
                GULLY[NGULLY++] = G;
            }
        }
    }
}
// the level a street is carried at over a ravine; anywhere else, a level below all ground
static double gully_hold(const World& w, double x, double z) {
    if (GULLY_FOR != w.scene || GULLY_GEN != LINE_GEN) gullies(w);
    double y = -1e9;
    for (int i = 0; i < NGULLY; i++) {
        const GullyWay& G = GULLY[i]; const double dx = x - G.x, dz = z - G.z; if (m_abs(dx) > GULLY_REACH || m_abs(dz) > GULLY_REACH) continue;
        const double a = dx * G.ux + dz * G.uz; if (a >= G.a0 && a <= G.a1 && m_abs(dx * G.uz - dz * G.ux) < G.half + 3) y = m_max(y, G.y0 + (G.y1 - G.y0) * (a - G.a0) / (G.a1 - G.a0));
    }
    return y;
}
// the level a street is held up to near a bridge's landing, or over a ravine; far from any, a level below all ground
static double landing_hold(const World& w, double x, double z) {
    if (LAND_FOR != w.scene || LAND_GEN != LINE_GEN) landings(w);
    double y = gully_hold(w, x, z);
    for (int i = 0; i < NLAND; i++) {
        double dx = x - LAND[i].x, dz = z - LAND[i].z;
        if (dx > 90 || dx < -90 || dz > 90 || dz < -90) continue;
        double d = m_sqrt(dx * dx + dz * dz);
        if (d >= 90) continue;
        const Landing& L = LAND[i]; const double along = dx * L.ux + dz * L.uz, off = m_abs(dx * L.uz - dz * L.ux);
        if (!L.dir) { if (along > -L.reach) y = m_max(y, L.y - L.fall * d); continue; }                       // (not the streets of the other bank)
        if (along > -1.5 && !(L.facing && along > L.reach)) y = m_max(y, L.y - L.fall * m_max(0.0, along) - 0.08 * (m_max(0.0, along - L.reach) + m_max(0.0, off - 10)));      // (a street across it there comes down at 1 in 12)
    }
    return y;
}
// The floor of a bridge tender's house: a small building within TENDER_NEAR of the end of a bridge over water stands with its floor at
// the deck, its walls going down to the bank or into the water (buildings.cpp); any other place, a level below all ground.
const double TENDER_NEAR = 30.0;
static double tender_floor(double x, double z) {
    double y = -1e9;
    for (int i = 0; i < NLAND; i++) if (LAND[i].wet && (x - LAND[i].x) * (x - LAND[i].x) + (z - LAND[i].z) * (z - LAND[i].z) < TENDER_NEAR * TENDER_NEAR) y = m_max(y, (double)LAND[i].y);
    return y;
}
// A strip laid along points p. drop[i] > 0 closes the sides down that far below the
// surface (a bridge's fascia, or the bank of a ramp); parapet adds a wall above.
// The planes a street's fill is cut on: the faces of the closed abutments of the bridge that carries it over the line.
// ribbon cuts every bank it lays on them (and carries the bank on to them where it would stop short), and notes where
// each bank meets each plane: the abutment's wing is built up to that line (street_abutments).
const double SLANT_MOST = 0.5;        // a street within 30 degrees of the track's own way (the sine of it) is parted on the abutments' faces (ribbon)
struct ClipPlane { V3 c, n, m; int id; bool slant = false; V3 at = {}, way = {}; double a0 = 0, a1 = 0; };    // a point of it; the level way into the fill; the middle of the bridge (a plane cuts only the fill on its own side of that); which abutment (bridge * 2 + end); slant: a street slants through that bridge, over the tracks from a0 to a1 along the line (way) from at
struct BankCut { int id, side; V3 hi, lo; };  // side: 0 the street's left bank, 1 its right; where the bank's top and foot meet the plane
static Vec<ClipPlane> RIBBON_CLIP; static Vec<BankCut> RIBBON_CUTS;
static Col RIBBON_BANK; static bool RIBBON_BANK_SET = false;      // the colour of a fill's banks, where the caller gives it (the land's own there)
static Col bankc();
static V3 RIBBON_ENDS[2];      // the way the first and the last edge across a ribbon lie square to, where it is not the ribbon's own there (0: its own)
static bool RIBBON_GAPS = false;      // a deck's parapet stands aside where another street comes onto the deck (the streets about it gathered by the caller: carriages_gather)
static int carriage_spans(V3 a, V3 b, double out[][2], int most, double grow, bool greater, double level);
static bool given(V3 d) { return d.x != 0 || d.z != 0; }
static void ribbon(MeshBuilder& mb, const V3* p, int n, double width, double lift, Col c, V3 anchor, const double* drop, bool parapet, Col sidec) {
    // Where a street stands well up on fill (drop over 1.2 m: the approach to a bridge, a ramp up to
    // the rails) its sides are earth banks sloping out at 1 in 1.5, not walls; the fascia of a
    // bridge deck (0.9) stays upright. Where the two meet, the abutment's face takes in the banks.
    // (0.2.19) The depths are evened out along the street first. Each point had its own, measured from the lowest ground
    // across the street there, nothing under 0.3 m and then 1.8 m at once, and a wall where it was small but a bank where
    // large: the bank's foot zig-zagged, began and ended in a fin, and changed shape from piece to piece. Now one bank,
    // sloping throughout, that grows from nothing and dies away to nothing. (A deck's own points, and the points next to
    // a deck, are left as they are: the abutment is built from them.)
    static Vec<double> SD; SD.n = 0;
    if (drop) {
        auto deck = [&](int k) { return k >= 0 && k < n && m_abs(drop[k] - 0.9) < 1e-6; };
        for (int i = 0; i < n; i++) SD.push(drop[i]);
        for (int pass = 0; pass < 4; pass++) {
            double before = SD[0];
            for (int i = 1; i + 1 < n; i++) {
                double cur = SD[i];
                if (!deck(i) && !deck(i - 1) && !deck(i + 1)) SD[i] = (before + 2 * cur + SD[i + 1]) / 4;
                before = cur;
            }
        }
        drop = SD.d;
    }
    auto isDeck = [&](int k) { return drop && m_abs(drop[k] - 0.9) < 1e-6; };
    auto out = [&](int k) { return drop && !isDeck(k) && drop[k] > 0.3 ? (drop[k] - 0.3) * 1.5 : 0.0; };
    Col bank = RIBBON_BANK_SET ? RIBBON_BANK : bankc();
    // One piece of a bank (its top edge at a and b, its foot below them at fb and fa), cut on the faces of the bridge's closed
    // abutments (RIBBON_CLIP: the caller's), where it meets each noted for the abutment's wing.
    auto bank_piece = [&](V3 a, V3 b, V3 fb, V3 fa, int side, V3 ref, const ClipPlane* only = nullptr) {      // (only: cut on that face alone, whichever side of the bridge's middle the piece lies)
        V3 poly[10] = {a, b, fb, fa}; int np = 4;
        const V3 nrm = normalize(cross(b - a, fa - a));
        for (int c = 0; c < RIBBON_CLIP.n && np >= 3; c++) {
            const ClipPlane& cp = RIBBON_CLIP[c];
            if (only && &cp != only) continue;
            if (!only && (ref.x - cp.c.x) * (ref.x - cp.c.x) + (ref.z - cp.c.z) * (ref.z - cp.c.z) > 70.0 * 70.0) continue;
            if (!only && (ref.x - cp.m.x) * (cp.c.x - cp.m.x) + (ref.z - cp.m.z) * (cp.c.z - cp.m.z) <= 0) continue;      // (the fill beyond the bridge's other end)
            V3 q[10]; int nq = 0, nx = 0; V3 x[2];
            for (int k = 0; k < np; k++) {
                V3 u = poly[k], v = poly[(k + 1) % np];
                double du = (u.x - cp.c.x) * cp.n.x + (u.z - cp.c.z) * cp.n.z, dv = (v.x - cp.c.x) * cp.n.x + (v.z - cp.c.z) * cp.n.z;
                if (du >= 0) q[nq++] = u;
                if ((du >= 0) != (dv >= 0)) { V3 m = u + (v - u) * (du / (du - dv)); q[nq++] = m; if (nx < 2) x[nx++] = m; }
            }
            if (nx == 2) RIBBON_CUTS.push(BankCut{cp.id, side, x[0].y > x[1].y ? x[0] : x[1], x[0].y > x[1].y ? x[1] : x[0]});
            np = nq; for (int k = 0; k < np; k++) poly[k] = q[k];
        }
        if (np < 3) return;
        u32 v0 = mb.vert(poly[0] - anchor, nrm, bank);
        for (int k = 1; k < np; k++) mb.vert(poly[k] - anchor, nrm, bank);
        for (int k = 1; k + 1 < np; k++) mb.tri(v0, v0 + (u32)k, v0 + (u32)k + 1);
    };
    // A street that runs more along the line than across it (within SLANT_MOST of the track's own way) lies over the tracks for
    // far longer than its middle line does: Howell Avenue, Oak Creek, comes through the corner of Rawson Avenue's bridge at 22
    // degrees to the line (85.13 mi), and its 18.6 m of deck and walks are over the roadbed for 91 m of the street, 27 m of
    // that with the middle line between the abutments. Such a street is parted on the abutments' faces themselves, piece by
    // piece: what lies between the two faces is deck (soffit, fascia and parapet along the street's own edges), what lies
    // beyond either is the fill with its banks. (Its fill had hung out over the rails as a bare sheet, 8 m of it over the track.)
    // A street that crosses more squarely is laid as it was: its deck's ends square to it, the abutment's seat taking up the slant.
    auto slanting = [&](int i, const ClipPlane*& A, const ClipPlane*& B) {      // do the faces of one bridge's abutments part the piece from p[i-1] to p[i]?
        if (!drop || i < 1) return false;
        V3 dv = p[i] - p[i - 1]; dv.y = 0; if (dv.x * dv.x + dv.z * dv.z < 1e-6) return false; dv = normalize(dv);
        for (int c = 0; c + 1 < RIBBON_CLIP.n; c += 2) {
            const ClipPlane& ca = RIBBON_CLIP[c], & cb = RIBBON_CLIP[c + 1];
            const double across = m_abs(dv.x * ca.n.x + dv.z * ca.n.z);
            if (ca.id / 2 != cb.id / 2 || !ca.slant || across >= SLANT_MOST || across < 0.1) continue;      // (not a street that runs beside the line: one stood within the faces of Green Bay Road's bridge at Lake Bluff, on the rim of the cut)
            const V3 ref = (p[i - 1] + p[i]) * 0.5; const double al = (ref.x - ca.at.x) * ca.way.x + (ref.z - ca.at.z) * ca.way.z;
            if (al < ca.a0 - 3 || al > ca.a1 + 3) continue;
            A = &ca; B = &cb; return true;
        }
        return false;
    };
    auto side_of = [](const ClipPlane& cp, V3 q) { return (q.x - cp.c.x) * cp.n.x + (q.z - cp.c.z) * cp.n.z; };      // (over 0: in the fill beyond that face)
    auto part = [&](const V3* in, int ni, const ClipPlane& cp, bool fill, V3* o) {      // the part of a flat piece beyond a face (fill), or on the tracks' side of it
        int m = 0;
        for (int k = 0; k < ni; k++) {
            V3 u = in[k], v = in[(k + 1) % ni]; double du = side_of(cp, u), dv = side_of(cp, v); if (!fill) du = -du, dv = -dv;
            if (du >= 0) o[m++] = u;
            if ((du >= 0) != (dv >= 0)) o[m++] = u + (v - u) * (du / (du - dv));
        }
        return m;
    };
    auto flat = [&](const V3* q, int m, V3 off, V3 nrm, Col col, bool turned) {
        if (m < 3) return;
        u32 v0 = mb.vert(q[0] + off - anchor, nrm, col);
        for (int k = 1; k < m; k++) mb.vert(q[k] + off - anchor, nrm, col);
        for (int k = 1; k + 1 < m; k++) { if (turned) mb.tri(v0, v0 + (u32)k + 1, v0 + (u32)k); else mb.tri(v0, v0 + (u32)k, v0 + (u32)k + 1); }
    };
    // A deck's fascia along one edge from e0 to e1 (dn0, dn1: how far down at each) with the parapet on it (upv). Where two streets meet on
    // a bridge (Howell and Rawson Avenues, whose corner is on the deck) the parapet of each stands aside for the other's roadway and walks:
    // it had run straight across them.
    auto fascia = [&](V3 e0, V3 e1, V3 dn0, V3 dn1, V3 upv, V3 nrm, bool right) {
        auto f4 = [&](V3 a, V3 b, V3 c, V3 d) { if (right) face4(mb, b - anchor, a - anchor, d - anchor, c - anchor, nrm, sidec); else face4(mb, a - anchor, b - anchor, c - anchor, d - anchor, nrm, sidec); };
        double gap[8][2]; const int ng = RIBBON_GAPS && upv.y > 0 ? carriage_spans(e0, e1, gap, 8, 1.7, false, 1e30) : 0;
        if (!ng) { f4(e0 + dn0, e1 + dn1, e1 + upv, e0 + upv); return; }
        f4(e0 + dn0, e1 + dn1, e1, e0);
        double from = 0;
        for (int k = 0; k <= ng; k++) {
            const double to = k < ng ? gap[k][0] : 1;
            if (to - from > 1e-4) { const V3 a = e0 + (e1 - e0) * from, b = e0 + (e1 - e0) * to; f4(a, b, b + upv, a + upv); }
            if (k < ng) from = gap[k][1];
        }
    };
    u32 prev = 0; V3 pl = {}, pr = {}, prv = {};
    for (int i = 0; i < n; i++) {
        V3 d = p[i < n - 1 ? i + 1 : i] - p[i > 0 ? i - 1 : i]; d.y = 0;
        if (i == 0 && given(RIBBON_ENDS[0])) d = RIBBON_ENDS[0]; else if (i == n - 1 && given(RIBBON_ENDS[1])) d = RIBBON_ENDS[1];
        V3 r = normalize(cross(d, V3{0, 1, 0}));
        V3 l = p[i] - r * (width / 2), rr = p[i] + r * (width / 2);
        l.y += lift; rr.y += lift;
        u32 a = mb.vert(l - anchor, V3{0, 1, 0}, c); mb.vert(rr - anchor, V3{0, 1, 0}, c);
        // the piece of a slanting street that lies between the two faces: its deck (over[], nover)
        const ClipPlane* fa = nullptr; const ClipPlane* fb = nullptr; V3 over[10]; int nover = 0;
        if (slanting(i, fa, fb)) {
            const V3 q[4] = {pl, l, rr, pr}; V3 t[10];
            nover = part(t, part(q, 4, *fa, false, t), *fb, false, over);
            if (nover < 3) nover = 0;
        }
        if (i && !nover) { mb.tri(prev, a, a + 1); mb.tri(prev, a + 1, prev + 1); }
        if (nover) {
            const V3 q[4] = {pl, l, rr, pr}, dk = {0, -0.9, 0}, upk = {0, parapet ? 1.0 : 0.0, 0}; V3 t[10];
            const bool sloped = !isDeck(i) && !isDeck(i - 1);
            flat(over, nover, V3{0, 0, 0}, V3{0, 1, 0}, c, false);
            if (parapet) flat(over, nover, dk, V3{0, -1, 0}, scale(sidec, 0.6), true);
            for (int e = 0; e < 2; e++) { const int m = part(q, 4, *(e ? fb : fa), true, t); flat(t, m, V3{0, 0, 0}, V3{0, 1, 0}, c, false); }      // (the fill's top, beyond each face)
            for (int sd = 0; sd < 2; sd++) {                                      // the fascia, and the parapet on it, along as much of each edge as lies between the faces
                const V3 e0 = sd ? pr : pl, e1 = sd ? rr : l; double t0 = 0, t1 = 1;
                for (int e = 0; e < 2; e++) {
                    const double u = side_of(*(e ? fb : fa), e0), v = side_of(*(e ? fb : fa), e1);
                    if (u >= 0 && v >= 0) { t1 = -1; break; }
                    if (u >= 0) t0 = m_max(t0, u / (u - v)); else if (v >= 0) t1 = m_min(t1, u / (u - v));
                }
                if (t1 - t0 < 1e-4) continue;
                const V3 x0 = e0 + (e1 - e0) * t0, x1 = e0 + (e1 - e0) * t1;
                fascia(x0, x1, dk, dk, upk, sd ? r : r * -1.0, sd == 1);
            }
            if (sloped) {                                                         // its banks, cut on each face
                const double o0 = out(i - 1), o1 = out(i); const V3 d0 = {0, -drop[i - 1], 0}, d1 = {0, -drop[i], 0}, ref = (p[i - 1] + p[i]) * 0.5;
                for (int e = 0; e < 2; e++) {                                     // (a bank hangs from the street's edge: none beyond a face that the edge itself does not pass)
                    const ClipPlane* f = e ? fb : fa;
                    if (side_of(*f, pl) >= 0 || side_of(*f, l) >= 0) bank_piece(pl, l, l + d1 - r * o1, pl + d0 - prv * o0, 0, ref, f);
                    if (side_of(*f, pr) >= 0 || side_of(*f, rr) >= 0) bank_piece(rr, pr, pr + d0 + prv * o0, rr + d1 + r * o1, 1, ref, f);
                }
            }
        }
        if (i && drop && (drop[i] > 0.02 || drop[i - 1] > 0.02)) {
            double o0 = out(i - 1), o1 = out(i);
            bool sloped = !isDeck(i) && !isDeck(i - 1);
            // (where a deck ends, its fascia runs on at its own depth to the end: the fill or the ground takes over there)
            V3 up = {0, parapet && !sloped ? 1.0 : 0.0, 0}, d0 = {0, -(sloped ? drop[i - 1] : 0.9), 0}, d1 = {0, -(sloped ? drop[i] : 0.9), 0};
            if (nover) {                                                          // (laid above, parted on the faces)
            } else if (sloped) {
                const V3 ref = (p[i - 1] + p[i]) * 0.5;
                bank_piece(pl, l, l + d1 - r * o1, pl + d0 - prv * o0, 0, ref);
                bank_piece(rr, pr, pr + d0 + prv * o0, rr + d1 + r * o1, 1, ref);
            } else {                                                              // (their faces turned outward: they had been lit from within the deck)
                fascia(pl, l, d0, d1, up, r * -1.0, false);
                fascia(pr, rr, d0, d1, up, r, true);
            }
            if (parapet && !sloped && !nover) face4(mb, pl + d0 - anchor, pr + d0 - anchor, rr + d1 - anchor, l + d1 - anchor, V3{0, -1, 0}, scale(sidec, 0.6));
            // Where a deck ends on a closed abutment, on the slant, the fill's bank on one side would stop short of the
            // abutment's face: the bank as it is at the deck's end is carried on toward the track, to be cut on that face.
            if (isDeck(i) != isDeck(i - 1) && RIBBON_CLIP.n) {
                const bool fillHere = isDeck(i - 1);                              // the fill's first point is this one (else the one before)
                const V3 el = fillHere ? l : pl, er = fillHere ? rr : pr, rx = fillHere ? r : prv;
                const double dk = fillHere ? drop[i] : drop[i - 1], ok = fillHere ? o1 : o0;
                if (dk > 0.3) {
                    V3 v = (fillHere ? p[i - 1] - p[i] : p[i] - p[i - 1]); v.y = 0; v = normalize(v) * (fa ? 70.0 : 14.0);      // (a slanting street's edge is that much longer in coming to the face)
                    const V3 dn = {0, -dk, 0};
                    const V3 ref = fillHere ? p[i] + (p[i] - p[i - 1]) * 0.05 : p[i - 1] + (p[i - 1] - p[i]) * 0.05;
                    if (fillHere) { bank_piece(el + v, el, el + dn - rx * ok, el + v + dn - rx * ok, 0, ref); bank_piece(er, er + v, er + v + dn + rx * ok, er + dn + rx * ok, 1, ref); }
                    else { bank_piece(el, el + v, el + v + dn - rx * ok, el + dn - rx * ok, 0, ref); bank_piece(er + v, er, er + dn + rx * ok, er + v + dn + rx * ok, 1, ref); }
                }
            }
        }
        prev = a; pl = l; pr = rr; prv = r;
    }
}
const double STREET_ABUT_R = 6.4;     // faces of a street bridge's abutments, clear of the platforms
const double OVER_ACROSS = 20;        // a street's point belongs to a bridge within this of its middle line
const double OVER_DEEP = 7.5;         // a street bridge's deck this far over the rails: the line lies in a deep cutting (over_geo)
// A street bridge spans every track beneath it: ours, and the other railways and sidings that
// run alongside (the C&NW beside the Skokie Valley line, yard tracks). Per bridge, the extra
// reach on each side, found once from the other tracks within 50 m of our line.
static int over_at(const World& w, double s) {
    int best = -1; double bd = 70;
    for (int i = 0; i < w.scene->novers && i < MAX_OVERS; i++) { double d = m_abs(w.scene->overs[i].s - s); if (d < bd) { bd = d; best = i; } }
    return best;
}
static double street_abut_r(const World& w, double s) { int i = over_at(w, s); return i < 0 ? STREET_ABUT_R : m_max(STREET_ABUT_R, (double)OVER_R[i]); }
static double street_abut_l(const World& w, double s) { int i = over_at(w, s); double l = route_left(*w.route, s) - 6.4; return i < 0 ? l : m_min(l, (double)OVER_L[i]); }
// A street bridge over the line, end by end (0: back along the bridge's u from where it crosses our line; 1: on along it).
// The deck stands open from tEnd[0] to tEnd[1] along the street. Where the street comes to the line on fill the deck ends
// on a closed abutment at the edge of the tracks (tAb): a wall parallel to the track across the whole section of the
// fill. Where the line lies in a cut and the street is at the level of the land (cut: the ground 10 m beyond the tracks'
// edge stands within 2.2 m of the deck), a pier stands at the edge of the tracks and the deck runs on over the cut's slope
// to its rim, where the ground comes up to within a metre of it or stops rising toward it (and there a low abutment
// closes whatever fill the street still stands on): so the bridges of 1925 over the cut west of Howard
// Street were built (Asbury Avenue, in photographs of 1925 and the 1960s: three spans on two piers, the grass slopes
// under the end spans), and so the highway bridges of the Winnetka grade separation of 1938-43. docs/DATA.md.
struct OverGeo { V3 c, u, t, r; double deck, ur, tAb[2], tEnd[2]; bool cut[2]; bool slant; double al[2], lt[2]; };      // (slant, al, lt: over_slant_hold)
static OverGeo OVER_GEO[MAX_OVERS]; static const SceneData* OVER_GEO_FOR = nullptr; static int OVER_GEO_GEN = -1;
// The ground about a street bridge is judged as it is drawn: the survey's, cut down to the other tracks that lie beside
// ours there (as build_terrain cuts it). Where today's road stands on a bank across a line since lifted (Green Bay Road at
// Lake Bluff) the survey alone shows a ridge under the bridge that the drawn ground, levelled to the siding there, has not:
// the fill's banks were laid on the ridge and hung 3 m over the ground at the abutment.
static void gather_cuts(const World& w, int idx, Vec<RoadCut>& cuts, bool roads, bool own = true);
static Vec<RoadCut> OVER_TRACK_CUTS;
static const OverGeo& over_geo(const World& w, int i) {
    if (OVER_GEO_FOR != w.scene || OVER_GEO_GEN != LINE_GEN) {
        OVER_GEO_FOR = w.scene; OVER_GEO_GEN = LINE_GEN;
        const RouteData& rd = *w.route;
        for (int o = 0; o < MAX_OVERS; o++) OVER_GEO[o].slant = false;
        OVER_TRACK_CUTS.n = 0;
        for (int o = 0, last = -9; o < w.scene->novers && o < MAX_OVERS; o++) {
            const int sec = (int)(w.scene->overs[o].s / SECTION_LEN);
            if (sec != last) gather_cuts(w, sec, OVER_TRACK_CUTS, false);
            last = sec;
        }
        auto drawn = [&](V3 q) { return cut_ground(OVER_TRACK_CUTS, q.x, q.z, world_ground(rd, q.x, q.z)); };
        for (int o = 0; o < w.scene->novers && o < MAX_OVERS; o++) {
            const SceneOver& ov = w.scene->overs[o]; OverGeo& g = OVER_GEO[o];
            Frame f = route_frame(rd, ov.s);
            g.c = f.p; g.u = normalize(V3{ov.ux, 0, ov.uz}); g.t = level(f.t); g.r = level(f.r); g.deck = world_over_level(w, o);
            // The record gives the crossing to the nearest 10 m of the line and the street's direction roughly (College
            // Avenue's lies 15 m from it and 16 degrees off): the bridge is centred on the street itself, where its own
            // line crosses our track, and takes its direction there.
            double sAt = ov.s;
            for (int pass = 0; pass < 2; pass++) {
                const SceneData& sc = *w.scene; const int sec = (int)(ov.s / SECTION_LEN);
                double best = 45; V3 bu = g.u;
                for (int k = sec - 1; k <= sec + 1; k++) {
                    if (k < 0 || k >= sc.nsec) continue;
                    for (int r = sc.roadSec[k]; r < sc.roadSec[k + 1]; r++) {
                        const SceneRoad& road = sc.roads[r]; const float* q = sc.rpts + road.first * 2;
                        if (road.kind > 3) continue;
                        for (int j = 0; j + 1 < road.n; j++) {
                            const V3 a = {q[j * 2], 0, q[j * 2 + 1]}, b = {q[j * 2 + 2], 0, q[j * 2 + 3]};
                            const double la = (a.x - g.c.x) * g.r.x + (a.z - g.c.z) * g.r.z, lb = (b.x - g.c.x) * g.r.x + (b.z - g.c.z) * g.r.z;
                            if ((la < 0) == (lb < 0) || m_abs(la - lb) < 1e-6) continue;
                            const V3 x = a + (b - a) * (la / (la - lb)), d = normalize(V3{b.x - a.x, 0, b.z - a.z});
                            const double al = (x.x - g.c.x) * g.t.x + (x.z - g.c.z) * g.t.z;
                            if (m_abs(al) >= m_abs(best) || m_abs(dot(d, g.r)) < 0.3 || m_abs(dot(d, g.u)) < 0.7) continue;
                            best = al; bu = dot(d, g.u) < 0 ? d * -1.0 : d;
                        }
                    }
                }
                if (m_abs(best) >= 45) break;
                sAt += best; f = route_frame(rd, sAt);
                g.c = f.p; g.t = level(f.t); g.r = level(f.r); g.u = bu;
            }
            g.ur = dot(g.u, g.r); if (m_abs(g.ur) < 0.3) g.ur = g.ur < 0 ? -0.3 : 0.3;
            double a = street_abut_l(w, sAt) / g.ur, b = street_abut_r(w, sAt) / g.ur;
            g.tAb[0] = m_min(a, b); g.tAb[1] = m_max(a, b);
            for (int e = 0; e < 2; e++) {
                const double sg = e ? 1 : -1;
                V3 q = g.c + g.u * (g.tAb[e] + sg * 10);
                g.cut[e] = g.deck - drawn(q) <= 2.2;
                // ... or, where the line lies deep (the rails OVER_DEEP or more under the deck), the ground comes up to within a metre of the deck
                // anywhere within 30 m of the tracks' edge: a railroad's cutting of that depth, its slopes at 1 in 1.75, is still 3 m and more under
                // the street 10 m out. (Norwich Street and Howard Avenue, Milwaukee, 89.1 and 89.2 mi, over the cutting of 1950, 9 to 10 m deep: the
                // photograph of 1951 has their bridges from rim to rim. Without this they stood on walls 10 m high at the tracks' edge, the street on
                // fill across the cutting's slopes.)
                for (double d = 11; !g.cut[e] && g.deck - g.c.y >= OVER_DEEP && d < 30; d += 1.0) g.cut[e] = g.deck - drawn(g.c + g.u * (g.tAb[e] + sg * d)) <= 1.0;
                g.tEnd[e] = g.tAb[e];
                if (g.cut[e]) {                                                    // the cut's rim: where the ground comes up to the deck, or stops rising toward it
                    double d = 2;
                    for (; d < 30; d += 1.0) {
                        V3 x = g.c + g.u * (g.tAb[e] + sg * d), y = g.c + g.u * (g.tAb[e] + sg * (d + 3));
                        double gx = drawn(x);
                        if (g.deck - gx <= 1.0 || (g.deck - gx <= 2.6 && drawn(y) - gx < 0.25)) break;
                    }
                    g.tEnd[e] = g.tAb[e] + sg * d;
                }
            }
            // A street that comes through the bridge on a long slant (within SLANT_MOST of the track's way: ribbon): from where to where along
            // the track, and how far out beyond the abutments' faces, its middle line runs while any of its width is over the tracks.
            {
                const SceneData& sc = *w.scene; const int sec = (int)(ov.s / SECTION_LEN); bool any = false; double a0 = 1e30, a1 = -1e30, l0 = 1e30, l1 = -1e30;
                const double f0 = m_min(g.tEnd[0] * g.ur, g.tEnd[1] * g.ur), f1 = m_max(g.tEnd[0] * g.ur, g.tEnd[1] * g.ur);
                for (int k = sec - 1; k <= sec + 1; k++) {
                    if (k < 0 || k >= sc.nsec) continue;
                    for (int r = sc.roadSec[k]; r < sc.roadSec[k + 1]; r++) {
                        const SceneRoad& road = sc.roads[r]; const float* q = sc.rpts + road.first * 2;
                        if (road.kind > 3 || (road.flags & (ROAD_BRIDGE | ROAD_TUNNEL | ROAD_WITH_TRACK))) continue;
                        for (int j = 0; j + 1 < road.n; j++) {
                            const V3 a = {q[j * 2], 0, q[j * 2 + 1]}, b = {q[j * 2 + 2], 0, q[j * 2 + 3]};
                            const double la = (a.x - g.c.x) * g.r.x + (a.z - g.c.z) * g.r.z, lb = (b.x - g.c.x) * g.r.x + (b.z - g.c.z) * g.r.z;
                            if ((la < 0) == (lb < 0) || m_abs(la - lb) < 1e-6) continue;
                            const V3 x = a + (b - a) * (la / (la - lb)), d = normalize(V3{b.x - a.x, 0, b.z - a.z});
                            const double al = (x.x - g.c.x) * g.t.x + (x.z - g.c.z) * g.t.z, dr = dot(d, g.r), dt = dot(d, g.t);
                            if (m_abs(al * g.ur) > OVER_ACROSS || m_abs(dr) >= SLANT_MOST || m_abs(dr) < 0.1) continue;      // (not on this bridge; not slanting; along the line, not across it)
                            const double h = (road.width / 2 + 1.8) * m_abs(dt), e0 = al + (f0 - h) * dt / dr, e1 = al + (f1 + h) * dt / dr;
                            any = true; a0 = m_min(a0, m_min(e0, e1)); a1 = m_max(a1, m_max(e0, e1)); l0 = m_min(l0, f0 - h); l1 = m_max(l1, f1 + h);
                        }
                    }
                }
                g.al[0] = a0; g.al[1] = a1; g.lt[0] = l0; g.lt[1] = l1; g.slant = any;
            }
        }
    }
    return OVER_GEO[i];
}
// How far a street is held up to the deck at a place because a slanting street lies over the tracks there (0 to 1): all the way within the
// stretch where that street's width is over them, less and less to nothing 45 m beyond it. (Howell Avenue, Oak Creek, 85.13 mi: its 18.6 m
// lie over the roadbed from 51 m south of where its middle crosses the line to 40 m north, and the rule for a street that crosses squarely
// had it coming down from 21 m on: its deck 2 m over the rails at the edge of the tracks.)
static double over_slant_hold(const World& w, int i, double x, double z) {
    if (i >= MAX_OVERS) return 0;
    const OverGeo& g = over_geo(w, i); if (!g.slant) return 0;
    const double a = (x - g.c.x) * g.t.x + (z - g.c.z) * g.t.z, l = (x - g.c.x) * g.r.x + (z - g.c.z) * g.r.z;
    const double da = a < g.al[0] ? g.al[0] - a : a > g.al[1] ? a - g.al[1] : 0, dl = l < g.lt[0] ? g.lt[0] - l : l > g.lt[1] ? l - g.lt[1] : 0;
    double k = 1 - m_clamp(m_sqrt(da * da + dl * dl) / 45, 0, 1);
    return k * k * (3 - 2 * k);
}
static double over_ground(const World& w, double x, double z) {
    if (w.scene->novers > 0) over_geo(w, 0);                                      // (the cuts are gathered with the bridges)
    return cut_ground(OVER_TRACK_CUTS, x, z, world_ground(*w.route, x, z));
}
// How far along a street bridge a point lies: by its distance from our track, in metres of the bridge's own line (the
// deck's ends and the abutments' faces are planes parallel to the track; a street that bends keeps to them).
static double over_t(const OverGeo& g, V3 p) { return ((p.x - g.c.x) * g.r.x + (p.z - g.c.z) * g.r.z) / g.ur; }
// the bridge whose deck a point of a street lies on (between its ends, near its middle line), or -1; and how far along it
static int over_deck_at(const World& w, V3 p, double* tOut = nullptr) {
    for (int i = 0; i < w.scene->novers && i < MAX_OVERS; i++) {
        const SceneOver& ov = w.scene->overs[i];
        V3 c0 = route_frame(*w.route, ov.s).p;
        if ((p.x - c0.x) * (p.x - c0.x) + (p.z - c0.z) * (p.z - c0.z) > 150.0 * 150.0) continue;
        const OverGeo& g = over_geo(w, i);
        double t = over_t(g, p), q = m_abs((p.x - g.c.x) * g.u.z - (p.z - g.c.z) * g.u.x);
        if (q > OVER_ACROSS || t < g.tEnd[0] - 0.03 || t > g.tEnd[1] + 0.03) continue;
        if (tOut) *tOut = t;
        return i;
    }
    return -1;
}
static void ribbon_clips(const World& w, const V3* p, int n) {
    RIBBON_CLIP.n = 0; RIBBON_CUTS.n = 0;
    if (n < 1) return;
    for (int i = 0; i < w.scene->novers && i < MAX_OVERS; i++) {
        V3 c0 = route_frame(*w.route, w.scene->overs[i].s).p, m = p[n / 2];
        if ((m.x - c0.x) * (m.x - c0.x) + (m.z - c0.z) * (m.z - c0.z) > 400.0 * 400.0) continue;
        const OverGeo& g = over_geo(w, i);
        for (int e = 0; e < 2; e++) {
            V3 c = g.c + g.u * g.tEnd[e], nn = g.r * (dot(g.u * g.tEnd[e], g.r) > 0 ? 1.0 : -1.0);
            RIBBON_CLIP.push(ClipPlane{c, nn, g.c + g.u * ((g.tEnd[0] + g.tEnd[1]) / 2), i * 2 + e, g.slant, g.c, g.t, g.slant ? g.al[0] : 0, g.slant ? g.al[1] : 0});
        }
    }
}
// A street is graded: its height is the ground's, evened out along its length (the
// ends of each piece are held so pieces meet), then brought to rails or bridge deck.
// Fills pts (and drop: how far the sides must close down below the surface).
// ---- level crossings (0.2.17) ----
// A street that crosses the line on the level is built as one piece with the track. Within X_HALF of the centre line of
// any track it lies exactly at the top of the rails, all across the street and its walks, in the street's own surface
// and at the street's own angle; it is cut open along each rail (the rail's head, and the flangeway inside it, whose
// floor shows dark below), so the rails pass through the surface rather than under or over it. From there the street,
// its verges and its walks ease to their own grade over X_RAMP, on banks where they stand above the ground. The pieces
// of street either side are ordinary street and begin where that ends. Every track there is taken in: ours, the
// route's others, and side tracks, each at its own height.
// (Before: a street was a slab laid over the track, 0 to 2 cm above the rails, which it hid or flickered against, its
// walks higher still; and only through streets were raised to the rails at all: a residential street ran on the ground
// under the ballast.)
struct XSeg { float ax, az, ay, bx, bz, by; int ci; };
struct Xing { Vec<XSeg> seg; int nchain = 0; int id[12]; };
struct XRun { int j0, j1; double sc; V3 c; bool gated; double ct; int spot; };      // spot: which of XSPOTS it belongs to
struct XAt { double d, T; };              // metres from the nearest track's centre line; the level of the rails' tops there
struct XV { double x, z, own; };          // a corner of a piece of the surface: where, and its height on the street's own grade
static void chains_init() {
    if (CHAIN_OF) return;
    CHAIN_OF = (int*)el_alloc(sizeof(int) * (usize)(NBRANCH_RAILS + 1));
    for (int i = 0, c = -1; i < NBRANCH_RAILS; i++) { if (chain_prev(i) < 0) c++; CHAIN_OF[i] = c; }
}
static int xing_chain(Xing& X, int id) {
    for (int k = 0; k < X.nchain; k++) if (X.id[k] == id) return k;
    if (X.nchain >= 12) return -1;
    X.id[X.nchain] = id; return X.nchain++;
}
// the tracks about a crossing at sc (the point c on our track): each as pieces of its centre line at the top of its rails
static void xing_gather(const World& w, Xing& X, double sc, V3 c, double reach) {
    const RouteData& rd = *w.route; X.seg.n = 0; X.nchain = 0;
    double end = route_length(rd);
    for (int k = -1; k < ROUTE_TRACKS; k++) {
        bool have = false; V3 prev = {0, 0, 0};
        for (double q = sc - reach; q <= sc + reach + 0.01; q += 2.5) {
            double lat = k < 0 ? 0 : route_track(rd, q, k);
            if (q < 0 || q > end || lat >= TRACK_ABSENT) { have = false; continue; }
            Frame f = route_frame(rd, q); V3 pt = f.p + f.r * lat;
            if (have) { int ci = xing_chain(X, k + 1); if (ci >= 0) X.seg.push(XSeg{(float)prev.x, (float)prev.z, (float)prev.y, (float)pt.x, (float)pt.z, (float)pt.y, ci}); }
            prev = pt; have = true;
        }
    }
    chains_init();
    for (int i = 0; i < NBRANCH_RAILS; i++) {
        const SceneRail& p = BRANCH_RAILS[i];
        if (p.next < 0 || (p.kind & 1) || !rail_here(i) || m_abs(p.x - c.x) > reach + 20 || m_abs(p.z - c.z) > reach + 20) continue;
        BPiece bp = branch_piece(rd, i);
        if (bp.hidden || m_abs(bp.A.y - c.y) > 2.5) continue;      // (not one on a bridge over us, or in a subway under)
        int ci = xing_chain(X, 10 + CHAIN_OF[i]);
        if (ci >= 0) X.seg.push(XSeg{(float)bp.A.x, (float)bp.A.z, (float)bp.A.y, (float)bp.B.x, (float)bp.B.z, (float)bp.B.y, ci});
    }
}
// how far along the line the tracks are needed for a street of half width hw (its walks besides) that meets the line
// at the angle whose cosine is ct: no further than its pieces can lie from the nearest point of a track
static double xing_reach(double hw, double ct) {
    double sn = m_max(0.2, m_sqrt(m_max(0.0, 1 - ct * ct)));
    return m_min(150.0, 8 + (hw + X_WALKS + 3) / sn + (X_HALF + X_RAMP + 4 + hw + X_WALKS) * ct / sn);
}
// Of X's pieces those that can be their own track's nearest to any point within r of (cx, cz), in X's order: of such a point xing_at and
// xing_f say the same by these as by all of them, for a small part of the looking. (After 0.2.99: every corner and every halving of a cut
// was tried against every piece of every track of the crossing, and one level crossing took a frame of a run up to 45 ms.) A track's
// nearest piece to such a point is no further from it than r more than its nearest is from the middle, so no further than 2 r from there
static void xing_near(const Xing& X, double cx, double cz, double r, Xing& N) {
    static Vec<double> D; D.n = 0; double best[12]; for (double& b : best) b = 1e18;
    for (int i = 0; i < X.seg.n; i++) {
        const XSeg& g = X.seg[i]; const double dx = g.bx - g.ax, dz = g.bz - g.az, l2 = dx * dx + dz * dz, u = l2 > 1e-9 ? m_clamp(((cx - g.ax) * dx + (cz - g.az) * dz) / l2, 0, 1) : 0;
        const double ex = g.ax + dx * u - cx, ez = g.az + dz * u - cz, d = m_sqrt(ex * ex + ez * ez); D.push(d); best[g.ci] = m_min(best[g.ci], d);
    }
    N.seg.n = 0; N.nchain = X.nchain; for (int k = 0; k < 12; k++) N.id[k] = X.id[k];
    for (int i = 0; i < X.seg.n; i++) if (D[i] <= best[X.seg[i].ci] + 2 * r + 0.01) N.seg.push(X.seg[i]);
}
static XAt xing_at(const Xing& X, double x, double z) {
    double bd[12], bh[12];
    for (int k = 0; k < X.nchain; k++) { bd[k] = 1e18; bh[k] = 0; }
    for (int i = 0; i < X.seg.n; i++) {
        const XSeg& g = X.seg[i];
        double dx = g.bx - g.ax, dz = g.bz - g.az, l2 = dx * dx + dz * dz, u = l2 > 1e-9 ? m_clamp(((x - g.ax) * dx + (z - g.az) * dz) / l2, 0, 1) : 0;
        double ex = g.ax + dx * u - x, ez = g.az + dz * u - z, d2 = ex * ex + ez * ez;
        if (d2 < bd[g.ci]) { bd[g.ci] = d2; bh[g.ci] = g.ay + (g.by - g.ay) * u; }
    }
    XAt o = {1e9, 0}; double sw = 0, sh = 0;
    for (int k = 0; k < X.nchain; k++) {
        if (bd[k] > 1e17) continue;
        double d = m_sqrt(bd[k]), e = m_max(d - 0.9, 0.05), wt = 1 / (e * e * e);      // between two tracks the level runs from the one's to the other's; further off it is the nearer's
        if (d < o.d) o.d = d;
        sw += wt; sh += wt * bh[k];
    }
    o.T = sw > 0 ? sh / sw : 0;
    return o;
}
// how far (x, z) lies to one side of track ci's centre line (signed)
static double xing_f(const Xing& X, int ci, double x, double z) {
    double best = 1e18, f = 99;
    for (int i = 0; i < X.seg.n; i++) {
        const XSeg& g = X.seg[i];
        if (g.ci != ci) continue;
        double dx = g.bx - g.ax, dz = g.bz - g.az, l2 = dx * dx + dz * dz, u = l2 > 1e-9 ? m_clamp(((x - g.ax) * dx + (z - g.az) * dz) / l2, 0, 1) : 0;
        double ex = g.ax + dx * u - x, ez = g.az + dz * u - z, d2 = ex * ex + ez * ez;
        if (d2 < best) { best = d2; f = (dx * (z - g.az) - dz * (x - g.ax) >= 0 ? 1 : -1) * m_sqrt(d2); }
    }
    return f;
}
static double xing_k(double d) { if (d <= X_HALF) return 1; double k = 1 - m_clamp((d - X_HALF) / X_RAMP, 0, 1); return k * k * (3 - 2 * k); }
// the part of a (convex) piece where fn is at most thr (below) or at least thr: the cut found by halving, so that the
// two parts and the pieces next to them meet at the same points
template <class F> static int xclip(const XV* in, int n, XV* out, F fn, double thr, bool below) {
    int m = 0; double fv[28];
    for (int i = 0; i < n; i++) fv[i] = fn(in[i].x, in[i].z) - thr;
    for (int i = 0; i < n && m < 24; i++) {
        const XV& a = in[i]; const XV& b = in[(i + 1) % n]; double fa = fv[i], fb = fv[(i + 1) % n];
        bool ia = below ? fa <= 0 : fa >= 0, ib = below ? fb <= 0 : fb >= 0;
        if (ia) out[m++] = a;
        if (ia != ib) {
            // (from the end that is inside, so that a cut is the same from either side of an edge two pieces share)
            double lo = 0, hi = 1;
            for (int q = 0; q < 11; q++) { double t = (lo + hi) / 2, ft = fn(a.x + (b.x - a.x) * t, a.z + (b.z - a.z) * t) - thr; if ((ft <= 0) == (fa <= 0)) lo = t; else hi = t; }
            double t = (lo + hi) / 2;
            out[m++] = XV{a.x + (b.x - a.x) * t, a.z + (b.z - a.z) * t, a.own + (b.own - a.own) * t};
        }
    }
    return m;
}
static bool near_over(const World& w, double x, double z, double r);
static void post(MeshBuilder& mb, V3 base, double h, double w, Col c);
// How near a place is to the centre line of the nearest of the route's own tracks (1e9 off the line's ends)
static double track_clear(const RouteData& rd, double x, double z, double* sOut = nullptr) {
    double s, lat; route_locate(rd, x, z, s, lat);
    if (sOut) *sOut = s;
    if (s < 0 || s > route_length(rd)) return 1e9;
    double d = m_abs(lat);
    for (int k = 0; k < ROUTE_TRACKS; k++) { double t = route_track(rd, s, k); if (t < TRACK_ABSENT) d = m_min(d, m_abs(lat - t)); }
    return d;
}
// (0.2.19) The bank down one side of a street that stands above the ground: from the street's outer edge E (at the level
// of its surface there) out along R, 1 in 1.5, to the ground. How far the edge stands above the ground is evened out
// along the street and the bank comes in from nothing (none under 8 cm, full from 38 cm), so its foot is one smooth line
// and it begins and ends without a step. Its colour is the ground's where it lands: grass, the city's paving, or the
// line's gravel within 3.4 m of a track. paved (if given): where the street lies across the tracks, level with the rails:
// there its edge has a low apron of its own paving (pavec) down to the ballast, so the surface has a made edge across
// the track too. left: which way round its face goes. rise (if given): what it used, for the verge inside it.
static Col bank_colour(const RouteData& rd, double x, double z, double steep = 0.3) {
    double fs, clear = track_clear(rd, x, z, &fs); const int f = clear < 3.4 ? 0 : field_at(x, z);
    return f ? field_land(f, x, z) : snowed(clear < 3.4 ? ballast_own(fs).low : ground_colour(x, z, fs, 0.5, 0.5, steep), 0.5);
}
// a shoulder's (a street without walks): the land's own colour, and by a track what the strip of ground beside it shows (build_terrain): the ballast at the foot of the bed, the formation's cinders,
// and from there the land, run into one another
static Col shoulder_colour(const RouteData& rd, double x, double z, double steep = 0) {
    double fs; const double clear = track_clear(rd, x, z, &fs); auto run = [&](double a, double b) { const double t = m_clamp((clear - a) / (b - a), 0, 1); return t * t * (3 - 2 * t); };
    const double t = run(3.6, 7.5); const int f = t > 0 ? field_at(x, z) : 0; const Col land = t <= 0 ? Col{} : f ? field_land(f, x, z) : snowed(ground_colour(x, z, fs, 0.5, 0.5, steep), 0.5);
    return t >= 1 ? land : t > 0 ? blend(snowed(rgb(0.425, 0.395, 0.35), 0.55), land, t) : blend(snowed(ballast_own(fs).low, 0.5), snowed(rgb(0.425, 0.395, 0.35), 0.55), run(2.6, 3.6));
}
// the ground as drawn at a place, if that lies in the section whose streets are being built (its own ground is laid before them; its neighbours' may be or not, by the way the train comes)
static int STREETS_SEC = -1;
static bool ground_here(const RouteData& rd, double x, double z, double& y) {
    double s, lat; route_locate(rd, x, z, s, lat); if (s < 0 || (int)(s / SECTION_LEN) != STREETS_SEC || m_abs(lat) >= STRIP_HALF) return false;
    y = world_stand(rd, x, z); return true;
}
// how far below a street's own grade (p.y) the foot of a post beside it goes where the street has no walk to stand on: 5 cm into the ground as it is drawn
static double post_down(const RouteData& rd, V3 p) { double g; return ground_here(rd, p.x, p.z, g) ? m_clamp(p.y - g + 0.05, 0.2, 1.5) : 0.3; }
// skim: how far the edge stands above the street's own base (a walk's 16 cm): not counted as standing above the ground
// given (if any): how far the street stands above the ground at each point, already known (it is not measured again)
// clear: the bank gives way where it would lie across another street's roadway, as the walk and the verge do (after 0.3.0: at Birch Road, 64.6 mi, a strip of bare earth lay across the mouth of the
// street that comes in beside the crossing). Not to a roadway that runs alongside BESIDE_LOW or more lower, the other half of a divided street on a slope or the levels of Wacker Drive, nor to one
// that crosses UNDER_LOW or more lower (Michigan Avenue over the lower street, 6.03 mi): there it comes down to it, or one would see in under the street
// least: how deep the edge goes at the least, on level ground too: a shoulder's goes on X_FOOT into the ground, which is drawn 25 cm under a street, and lower beside a steep one (cut_ground), and down to the ground as drawn where
// that lies deeper still
static int carriage_spans(V3 a, V3 b, double out[][2], int most, double grow = 0.05, bool greater = false, double level = 1e30);
const double BESIDE_LOW = 0.3, UNDER_LOW = 1.5;
static Col carriage_colour(V3 p);
enum { BANK_ON, BANK_CLEAR, BANK_PAVED };      // (clear: it runs on there, gives way, or is paved as that street is)
static void side_bank(MeshBuilder& mb, const RouteData& rd, const V3* E, const V3* R, int n, bool left, V3 anchor, const bool* paved, Col pavec, double* rise, double skim = 0.16, const double* given = nullptr, int clear = BANK_ON, double least = 0) {
    // (the apron goes down past the tops of the ties and the ballast to the foot of the bed's shoulder, so nothing is seen
    // under the paving's edge anywhere across the tracks)
    const double APRON = FORM_DROP + 0.12;
    static Vec<double> H; H.n = 0;
    // (beside a water body the ground as drawn lies lower than world_ground has it, a bank brought down to the water: water_drop. The street
    // keeps its level, and its bank goes down to the ground as drawn)
    for (int i = 0; i < n; i++) H.push(paved && paved[i] ? APRON : given ? m_max(0.0, given[i]) : m_max(0.0, E[i].y - skim - world_ground(rd, E[i].x, E[i].z) + water_drop(rd, E[i].x, E[i].z)));
    for (int pass = 0; pass < 3; pass++) {
        double before = H[0];
        for (int i = 1; i + 1 < n; i++) { double cur = H[i]; H[i] = (before + 2 * cur + H[i + 1]) / 4; before = cur; }
    }
    static Vec<V3> F; static Vec<Col> FC; static Vec<double> FALL; F.n = 0; FC.n = 0; FALL.n = 0;      // (FALL: how far it falls by the land as surveyed, whatever is added below that: a bank of bare earth only where the street stands on fill)
    for (int i = 0; i < n; i++) {
        const bool pv = paved && paved[i];
        double t = pv ? 1.0 : m_clamp((H[i] - 0.08) / 0.30, 0, 1); t = t * t * (3 - 2 * t);
        double h = pv ? m_max(H[i], APRON) : (H[i] + skim) * t;
        if (rise) rise[i] = t;
        V3 f = E[i] + R[i] * (1.5 * h); f.y = E[i].y - h - (pv ? 0.0 : 0.22 * t);
        if (t > 0 && !pv) {                                      // the ground at its foot may lie lower than at the edge: down to it
            double g = world_ground(rd, f.x, f.z) - water_drop(rd, f.x, f.z), h2 = m_min((E[i].y - g) * t, h + 1.5);
            if (h2 > h) { f = E[i] + R[i] * (1.5 * h2); f.y = E[i].y - h2 - 0.22 * t; }
        }
        const double fall = E[i].y - f.y; FALL.push(fall);
        if (least > 0 && !pv) {
            auto down = [&](double h1) { f = E[i] + R[i] * (1.5 * h1); f.y = E[i].y - h1; };
            if (fall < least) down(least);
            double g; for (int k = 0; k < 2 && ground_here(rd, f.x, f.z, g); k++) { if (f.y < g - 0.05) break; down(m_min(E[i].y - g + 0.2, 4.0)); }      // (to the ground as it is drawn)
        }
        F.push(f);
        FC.push(pv ? pavec : least > 0 ? shoulder_colour(rd, f.x, f.z, 0.3 * m_clamp((FALL[i] - 0.6) / 0.9, 0, 1)) : t > 0 ? bank_colour(rd, f.x, f.z) : pavec);      // (a shoulder's: the land's own colour, bare earth only where it grows to a bank)
    }
    for (int i = 0; i + 1 < n; i++) {
        if (E[i].y - F[i].y < 0.01 && E[i + 1].y - F[i + 1].y < 0.01) continue;
        const double tilt = least > 0 ? m_clamp((m_max(FALL[i], FALL[i + 1]) - 0.5) / 1.0, 0, 1) : 1;      // (a shoulder is lit as the ground it runs into, until it is a bank)
        V3 nrm = normalize(R[i] * (0.55 * tilt) + V3{0, 0.83, 0});
        double cut[8][2], from = 0; const int nc = clear ? carriage_spans((E[i] + F[i]) * 0.5, (E[i + 1] + F[i + 1]) * 0.5, cut, 8, 0.05, false, (E[i].y + E[i + 1].y) / 2 - skim) : 0;
        auto on = [&](const V3* Q, double u) { return u <= 0 ? Q[i] : u >= 1 ? Q[i + 1] : Q[i] + (Q[i + 1] - Q[i]) * u; };
        auto lay = [&](double u0, double u1, V3 up, Col c0, Col c1) {
            u32 a = mb.vert(on(E, u0) - anchor, up, c0); mb.vert(on(E, u1) - anchor, up, c1); mb.vert(on(F.d, u1) - anchor, up, c1); mb.vert(on(F.d, u0) - anchor, up, c0);
            if (left) { mb.tri(a, a + 1, a + 2); mb.tri(a, a + 2, a + 3); } else { mb.tri(a + 1, a, a + 3); mb.tri(a + 1, a + 3, a + 2); }
        };
        for (int k = 0; k <= nc; k++) {
            const double u0 = from, u1 = k < nc ? cut[k][0] : 1; from = k < nc ? cut[k][1] : 1;
            const bool scrap = nc && ((!i && u0 <= 0) || (i == n - 2 && u1 >= 1)) && (u1 - u0) * length(E[i + 1] - E[i]) < 0.3;      // (a hand's breadth of it left at the street's own end, on the paving it ends in)
            if (!scrap && (!nc || u1 - u0 >= 1e-4)) lay(u0, u1, nrm, u0 <= 0 ? FC[i] : blend(FC[i], FC[i + 1], u0), u1 >= 1 ? FC[i + 1] : blend(FC[i], FC[i + 1], u1));
            if (k < nc && clear == BANK_PAVED) { const double um = (cut[k][0] + cut[k][1]) / 2; const Col c = carriage_colour((on(E, um) + on(F.d, um)) * 0.5); lay(cut[k][0], cut[k][1], V3{0, 1, 0}, c, c); }
        }
    }
}
static Col roadway_colour(const SceneRoad& road, int r) {
    const double h = hash2(r, 5);
    Col c = road.kind <= 1 ? rgb(0.47 + 0.04 * h, 0.46 + 0.04 * h, 0.44 + 0.04 * h) : rgb(0.36 + 0.05 * h, 0.36 + 0.05 * h, 0.36 + 0.05 * h);
    if (road.flags & ROAD_BRICK) c = rgb(0.42, 0.27, 0.22);                 // (Milwaukee: South 5th Street on from the part the track lies in)
    return snowed(c, 0.32, h);                                              // packed and dirty
}
// Where two streets meet, neither's walks nor verges lie across the other's roadway (till 0.2.97 both ran on through every crossing). What a
// section's streets keep clear of: the roadway of every ordinary street about it, in straight pieces; and of those, the ones near the street being drawn.
struct Carriage { double ax, az, bx, bz, hw; int road, kind; };
static const World* CARRIAGES_IN = nullptr; static double road_level(const World& w, int r, double x, double z);
static Vec<Carriage> CARRIAGES, CARRIAGES_NEAR; static Carriage CARRIAGE_OWN; static bool CARRIAGES_LEVEL = false;      // (LEVEL: they all lie on the ground, none well under this one: the far city's)
static int CARRIAGES_SEC = -1, CARRIAGES_GEN = -1; static const SceneData* CARRIAGES_FOR = nullptr;
static void carriages_gather(const World& w, int idx, int r) {
    const SceneData& sc = *w.scene;
    if (CARRIAGES_SEC != idx || CARRIAGES_GEN != LINE_GEN || CARRIAGES_FOR != w.scene) {
        CARRIAGES_SEC = idx; CARRIAGES_GEN = LINE_GEN; CARRIAGES_FOR = w.scene; CARRIAGES.n = 0;
        for (int k = idx < 2 ? 0 : idx - 2; k <= idx + 2 && k < sc.nsec; k++)
            for (int q = sc.roadSec[k]; q < sc.roadSec[k + 1]; q++) {
                const SceneRoad& o = sc.roads[q]; const float* f = sc.rpts + o.first * 2;
                if (o.kind > 3 || (o.flags & (ROAD_BRIDGE | ROAD_TUNNEL | ROAD_WITH_TRACK))) continue;
                for (int i = 0; i + 1 < o.n; i++, f += 2) CARRIAGES.push(Carriage{f[0], f[1], f[2], f[3], o.width / 2, q, o.kind});
            }
    }
    CARRIAGES_IN = &w; CARRIAGES_NEAR.n = 0; const SceneRoad& road = sc.roads[r]; CARRIAGE_OWN = Carriage{0, 0, 0, 0, road.width / 2, r, road.kind}; const float* f = sc.rpts + road.first * 2; const double m = road.width / 2 + 4;
    double x0 = 1e18, z0 = 1e18, x1 = -1e18, z1 = -1e18; for (int i = 0; i < road.n; i++) { x0 = m_min(x0, f[i * 2]); x1 = m_max(x1, f[i * 2]); z0 = m_min(z0, f[i * 2 + 1]); z1 = m_max(z1, f[i * 2 + 1]); }
    for (int i = 0; i < CARRIAGES.n; i++) {
        const Carriage& c = CARRIAGES[i]; const double h = c.hw + m;
        if (c.road != r && m_max(c.ax, c.bx) > x0 - h && m_min(c.ax, c.bx) < x1 + h && m_max(c.az, c.bz) > z0 - h && m_min(c.az, c.bz) < z1 + h) CARRIAGES_NEAR.push(c);
    }
}
// the stretches of the straight line from a to b (0 to 1) that lie in another street's roadway, in order; what is left between two is 0.8 m long or more
// (grow: how far beyond the roadway's edge they reach; greater: only the streets this one gives way to, the main ones to a side street, then the wider; level: this street's own there, not
// the ones that lie well under it: BESIDE_LOW where they run the same way, within 30 degrees or so, UNDER_LOW where they cross)
static int carriage_spans(V3 a, V3 b, double out[][2], int most, double grow, bool greater, double level) {
    int n = 0; const double dx = b.x - a.x, dz = b.z - a.z, len = m_sqrt(dx * dx + dz * dz);
    if (len < 1e-6) return 0;
    for (int i = 0; i < CARRIAGES_NEAR.n && n < most; i++) {
        const Carriage& c = CARRIAGES_NEAR[i]; double ux = c.bx - c.ax, uz = c.bz - c.az; const double L = m_sqrt(ux * ux + uz * uz);
        if (L < 0.01 || (greater && !(c.kind < CARRIAGE_OWN.kind || (c.kind == CARRIAGE_OWN.kind && (c.hw > CARRIAGE_OWN.hw + 0.01 || (c.hw > CARRIAGE_OWN.hw - 0.01 && c.road < CARRIAGE_OWN.road)))))) continue;
        ux /= L; uz /= L; double t0 = 0, t1 = 1;
        auto within = [&](double q, double d, double lo, double hi) {
            if (m_abs(d) < 1e-9) { if (q < lo || q > hi) t1 = -1; return; }
            const double u = (lo - q) / d, v = (hi - q) / d; t0 = m_max(t0, m_min(u, v)); t1 = m_min(t1, m_max(u, v));
        };
        auto keep = [&]() {
            if (t1 - t0 < 1e-6 || n >= most) return;
            if (level < 1e29 && !CARRIAGES_LEVEL && level - road_level(*CARRIAGES_IN, c.road, a.x + dx * (t0 + t1) / 2, a.z + dz * (t0 + t1) / 2) > (m_abs(dx * ux + dz * uz) > 0.85 * len ? BESIDE_LOW : UNDER_LOW)) return;
            int j = n++; for (; j > 0 && out[j - 1][0] > t0; j--) { out[j][0] = out[j - 1][0]; out[j][1] = out[j - 1][1]; }
            out[j][0] = t0; out[j][1] = t1;
        };
        const double px = a.x - c.ax, pz = a.z - c.az;
        within(pz * ux - px * uz, dz * ux - dx * uz, -c.hw - grow, c.hw + grow); if (t1 - t0 >= 1e-6) within(px * ux + pz * uz, dx * ux + dz * uz, -0.05, L + 0.05);
        keep();
        // where that street bends, on into its next piece: the corner between the two on the outside of the bend (until 0.3.3 that was no part of its roadway, and scraps of
        // the shoulder and the paving of a street that runs into a bend lay on it: Yorkhouse Road, 49.13 mi)
        if (i + 1 < CARRIAGES_NEAR.n) {
            const Carriage& e = CARRIAGES_NEAR[i + 1]; double vx = e.bx - e.ax, vz = e.bz - e.az; const double M = m_sqrt(vx * vx + vz * vz);
            if (e.road != c.road || M < 0.01 || m_abs(e.ax - c.bx) > 0.01 || m_abs(e.az - c.bz) > 0.01) continue;
            vx /= M; vz /= M; if (m_abs(ux * vz - uz * vx) < 0.09) continue;      // (under 5 degrees it is less than what is let pass between two stretches anyway)
            const double qx = a.x - c.bx, qz = a.z - c.bz, R = c.hw + grow, B = (qx * dx + qz * dz) / (len * len), D = B * B - (qx * qx + qz * qz - R * R) / (len * len);
            if (R <= 0 || D <= 0) continue;
            const double w = m_sqrt(D); t0 = m_max(0.0, -B - w); t1 = m_min(1.0, -B + w);
            if (t1 - t0 >= 1e-6) within(qx * ux + qz * uz, dx * ux + dz * uz, -0.05, 1e9);
            if (t1 - t0 >= 1e-6) within(qx * vx + qz * vz, dx * vx + dz * vz, -1e9, 0.05);
            keep();
        }
    }
    int k = 0; const double least = greater ? 1e-6 : 0.8 / len;
    for (int i = 0; i < n; i++) { if (k && out[i][0] < out[k - 1][1] + least) out[k - 1][1] = m_max(out[k - 1][1], out[i][1]); else { out[k][0] = out[i][0]; out[k][1] = out[i][1]; k++; } }
    return k;
}
// the colour of the roadway a place lies in: the nearest street's, of those about the one being drawn
static Col carriage_colour(V3 p) {
    double best = 1e18; const Carriage* at = nullptr;
    for (int i = 0; i < CARRIAGES_NEAR.n; i++) {
        const Carriage& c = CARRIAGES_NEAR[i]; const double dx = c.bx - c.ax, dz = c.bz - c.az, l2 = dx * dx + dz * dz, u = l2 > 1e-9 ? m_clamp(((p.x - c.ax) * dx + (p.z - c.az) * dz) / l2, 0, 1) : 0, ex = c.ax + dx * u - p.x, ez = c.az + dz * u - p.z, d = m_sqrt(ex * ex + ez * ez) - c.hw;
        if (d < best) { best = d; at = &c; }
    }
    return at ? roadway_colour(CARRIAGES_FOR->roads[at->road], at->road) : Col{};
}
// A street is laid in pieces of 120 m or so. Where one goes on in the next, or straight over a crossing in the street opposite, the two are laid to one
// edge at the joint: each lies square there to the way both run. (Each ended square to itself, and where the street bent there was a slit of lawn across
// it, in the roadway and both walks.) PIECE_ENDS: the way at the first and the last point of the piece being drawn, 0 where nothing goes on from it.
static V3 PIECE_ENDS[2];
static V3 piece_way(const V3* P, int n, int i) {
    if (i == 0 && given(PIECE_ENDS[0])) return PIECE_ENDS[0];
    if (i == n - 1 && given(PIECE_ENDS[1])) return PIECE_ENDS[1];
    V3 d = P[i < n - 1 ? i + 1 : i] - P[i > 0 ? i - 1 : i]; d.y = 0; return d;
}
static void piece_joints(const World& w, int idx, int r, V3 J[2]) {
    const SceneData& sc = *w.scene; const SceneRoad& road = sc.roads[r]; J[0] = J[1] = V3{0, 0, 0};
    if (road.kind > 3 || road.n < 2 || (road.flags & (ROAD_BRIDGE | ROAD_TUNNEL | ROAD_WITH_TRACK))) return;
    auto end_of = [&](const SceneRoad& o, int e, V3& q, V3& in) {            // a piece's end, and the next point in from it (as road_points_make sets them)
        const float* f = sc.rpts + (o.first + (e ? o.n - 1 : 0)) * 2; const float* g = sc.rpts + (o.first + (e ? o.n - 2 : 1)) * 2;
        q = V3{f[0], 0, f[1]}; const V3 b = {g[0], 0, g[1]}; in = q + (b - q) * (1.0 / ((int)(length(b - q) / 5) + 1));
    };
    for (int e = 0; e < 2; e++) {
        V3 q, in; end_of(road, e, q, in); const V3 u = normalize(in - q); double best = -2; int ends = 0; V3 way = {0, 0, 0};
        for (int k = idx < 2 ? 0 : idx - 2; k <= idx + 2 && k < sc.nsec; k++)
            for (int j = sc.roadSec[k]; j < sc.roadSec[k + 1]; j++) {
                const SceneRoad& o = sc.roads[j];
                if (j == r || o.kind > 3 || o.n < 2) continue;
                const bool like = o.kind == road.kind && m_abs(o.width - road.width) < 0.05 && !(o.flags & (ROAD_BRIDGE | ROAD_TUNNEL | ROAD_WITH_TRACK));
                for (int e2 = 0; e2 < 2; e2++) {
                    const float* f = sc.rpts + (o.first + (e2 ? o.n - 1 : 0)) * 2;
                    if (m_abs(f[0] - q.x) > 0.1 || m_abs(f[1] - q.z) > 0.1) continue;
                    ends++; if (!like) continue;
                    V3 q2, in2; end_of(o, e2, q2, in2); const double c = -dot(u, normalize(in2 - q2));
                    if (c > best) { best = c; way = e ? in2 - in : in - in2; }
                }
            }
        if (best > (ends == 1 ? -0.2 : 0.55)) J[e] = way;      // (a bend of 56 degrees at most where others end there too; round a corner where the two are alone)
    }
}
// (not yet published) The same for a street on its bridge over the line. Such a street comes in three pieces or more, the
// span and what leads up to it from either side, all three laid as deck where they stand over the cut (road_points_make),
// each with its walks on it, its fascia and its parapet; and each ended square to itself. Ridge Avenue's three bend by 1.0
// and 1.8 degrees where they meet, over the platforms of the station below: a slit 14 and 26 cm wide at one edge of the
// deck with the sky through it, the other piece's edge standing as far out past the first's on the other side, and the
// fascia and the parapet in two slabs with a step between them (the owner, 29 December 2026, from the cab: "doubled
// models"). Now two pieces that are both laid over the track, alike in kind and width, with no third street ending there,
// end on one edge, as the streets on the ground do.
// whether road_points_make lays a street as one over the track (its overTrack), found without laying it
static bool road_over_track(const World& w, const SceneRoad& road) {
    const float* q = w.scene->rpts + road.first * 2; int total = 0;
    for (int i = 0; i + 1 < road.n; i++) { const double dx = q[i * 2 + 2] - q[i * 2], dz = q[i * 2 + 3] - q[i * 2 + 1]; total += (int)(m_sqrt(dx * dx + dz * dz) / 5) + 1 + (i ? 0 : 1); }
    if (total < 2) return false;
    int at = 0;
    for (int i = 0; i + 1 < road.n; i++) {
        const double ax = q[i * 2], az = q[i * 2 + 1], bx = q[i * 2 + 2], bz = q[i * 2 + 3]; const int n = (int)(m_sqrt((bx - ax) * (bx - ax) + (bz - az) * (bz - az)) / 5) + 1;
        for (int k = i ? 1 : 0; k <= n; k++, at++) {
            const double x = ax + (bx - ax) * k / n, z = az + (bz - az) * k / n;
            if ((at == total / 2 && near_over(w, x, z, 80)) || (at % 2 == 0 && near_over(w, x, z, 25))) return true;
        }
    }
    return false;
}
static void deck_joints(const World& w, int idx, int r, V3 J[2]) {      // (for a street that is laid over the track: the caller's)
    const SceneData& sc = *w.scene; const SceneRoad& road = sc.roads[r]; J[0] = J[1] = V3{0, 0, 0};
    if (road.kind > 3 || road.n < 2 || (road.flags & (ROAD_TUNNEL | ROAD_WITH_TRACK))) return;
    auto end_of = [&](const SceneRoad& o, int e, V3& q, V3& in) {            // (as piece_joints has it)
        const float* f = sc.rpts + (o.first + (e ? o.n - 1 : 0)) * 2; const float* g = sc.rpts + (o.first + (e ? o.n - 2 : 1)) * 2;
        q = V3{f[0], 0, f[1]}; const V3 b = {g[0], 0, g[1]}; in = q + (b - q) * (1.0 / ((int)(length(b - q) / 5) + 1));
    };
    for (int e = 0; e < 2; e++) {
        V3 q, in; end_of(road, e, q, in); int ends = 0, other = -1, oe = 0;
        for (int k = idx < 2 ? 0 : idx - 2; k <= idx + 2 && k < sc.nsec; k++)
            for (int j = sc.roadSec[k]; j < sc.roadSec[k + 1]; j++) {
                const SceneRoad& o = sc.roads[j];
                if (j == r || o.kind > 3 || o.n < 2) continue;
                for (int e2 = 0; e2 < 2; e2++) {
                    const float* f = sc.rpts + (o.first + (e2 ? o.n - 1 : 0)) * 2;
                    if (m_abs(f[0] - q.x) > 0.1 || m_abs(f[1] - q.z) > 0.1) continue;
                    ends++; other = j; oe = e2;
                }
            }
        if (ends != 1) continue;
        const SceneRoad& o = sc.roads[other];
        if (o.kind != road.kind || m_abs(o.width - road.width) >= 0.05 || (o.flags & (ROAD_TUNNEL | ROAD_WITH_TRACK)) || !road_over_track(w, o)) continue;
        V3 q2, in2; end_of(o, oe, q2, in2);
        if (-dot(normalize(in - q), normalize(in2 - q2)) > 0.5) J[e] = e ? in2 - in : in - in2;      // (a bend of 60 degrees at most)
    }
}
// a street's roadway, but where the whole width of it lies in the roadway of one it gives way to: that one's surface is the crossing's
static void road_ribbon(MeshBuilder& mb, const V3* P, int n, double width, double lift, Col c, V3 anchor) {
    static Vec<V3> run; run.n = 0; bool any = false; double L[8][2], R[8][2];
    auto same = [](V3 a, V3 b) { return a.x == b.x && a.y == b.y && a.z == b.z; };
    auto whole = [&](const V3* q, int m) {                       // (its ends as the piece's, where they are the piece's)
        RIBBON_ENDS[0] = same(q[0], P[0]) ? PIECE_ENDS[0] : V3{0, 0, 0}; RIBBON_ENDS[1] = same(q[m - 1], P[n - 1]) ? PIECE_ENDS[1] : V3{0, 0, 0};
        ribbon(mb, q, m, width, lift, c, anchor, nullptr, false, bankc()); RIBBON_ENDS[0] = RIBBON_ENDS[1] = V3{0, 0, 0};
    };
    auto lay = [&]() { if (run.n >= 2) whole(run.d, run.n); run.n = 0; };
    for (int pass = 0; pass < 2; pass++) {                       // (first whether there is any such place: most streets are laid whole)
        if (pass && !any) { whole(P, n); return; }
        bool open = true;
        for (int i = 0; i + 1 < n; i++) {
            const V3 a = P[i], b = P[i + 1]; V3 d = b - a; d.y = 0; const V3 r = normalize(cross(d, V3{0, 1, 0})) * (width / 2);
            const int nl = carriage_spans(a - r, b - r, L, 8, -0.4, true), nr = nl ? carriage_spans(a + r, b + r, R, 8, -0.4, true) : 0; double cut[16][2]; int k = 0;
            for (int x = 0; x < nl; x++) for (int y = 0; y < nr && k < 16; y++) { const double t0 = m_max(L[x][0], R[y][0]), t1 = m_min(L[x][1], R[y][1]); if (t1 - t0 > 1e-4) { cut[k][0] = t0; cut[k][1] = t1; k++; } }
            if (k) any = true;
            if (!pass) continue;
            if (open && !run.n && !(k && cut[0][0] < 1e-4)) run.push(a);
            for (int q = 0; q < k; q++) {
                const V3 dip = {0, -0.05, 0};                     // (its end just under the other's surface: the two do not lie at quite one level)
                if (run.n && cut[q][0] > 1e-4) run.push(a + (b - a) * cut[q][0] + dip);
                lay(); open = cut[q][1] < 1 - 1e-4; if (open) run.push(a + (b - a) * cut[q][1] + dip);
            }
            if (!k) open = true;
            if (open) run.push(b);
        }
    }
    lay();
}
// The parts of a line of points that lie on land by the lake's edge of 1950 (shore_land.h): a walk of today's on what has been filled since is left out
template <class F> static void off_lake(const Vec<V3>& P, F lay) {
    static Vec<V3> part; part.n = 0; double e;
    for (int i = 0; i < P.n; i++) { if (shore_corner(P[i].x, P[i].z, e) != SHORE_LAKE) { part.push(P[i]); continue; } if (part.n > 1) lay(part); part.n = 0; }
    if (part.n > 1) lay(part);
}
// The parts of a line of points that lie clear of every other street's roadway, one after another
template <class F> static void off_roadways(const Vec<V3>& P, F lay) {
    static Vec<V3> run; run.n = 0; double cut[16][2]; bool open = true;
    auto done = [&]() { if (run.n >= 2) lay(run); run.n = 0; };
    for (int i = 0; i + 1 < P.n; i++) {
        const V3 a = P[i], b = P[i + 1]; const int n = carriage_spans(a, b, cut, 16);
        if (open && !run.n && !(n && cut[0][0] < 1e-4)) run.push(a);
        for (int k = 0; k < n; k++) {
            if (run.n && cut[k][0] > 1e-4) run.push(a + (b - a) * cut[k][0]);
            done(); open = cut[k][1] < 1 - 1e-4; if (open) run.push(a + (b - a) * cut[k][1]);
        }
        if (!n) open = true;
        if (open) run.push(b);
    }
    done();
}
static void walk_ribbon(MeshBuilder& mb, const Vec<V3>& sw, V3 anchor, bool atStart, bool atEnd) {      // atStart, atEnd: it begins, it ends, with the piece of the street
    const Col c = snowed(rgb(0.62, 0.61, 0.58), 0.6); auto same = [](V3 a, V3 b) { return a.x == b.x && a.z == b.z; };
    off_roadways(sw, [&](const Vec<V3>& run) {
        RIBBON_ENDS[0] = atStart && same(run[0], sw[0]) ? PIECE_ENDS[0] : V3{0, 0, 0}; RIBBON_ENDS[1] = atEnd && same(run[run.n - 1], sw[sw.n - 1]) ? PIECE_ENDS[1] : V3{0, 0, 0};
        ribbon(mb, run.d, run.n, 1.5, 0.16, c, anchor, nullptr, false, bankc()); RIBBON_ENDS[0] = RIBBON_ENDS[1] = V3{0, 0, 0};
    });
}
// An ordinary street's edges where it stands above the ground: the verge between the roadway and each walk brought up to
// them, and one bank outside each walk. (The roadway and both walks each had a skirt of their own, a wall or a bank by
// turns, with the ground showing in the gaps between.)
// lat, ts, above: each point's distance out from our track, its place along it and how far it stands above the ground, if known
static void street_banks(MeshBuilder& mb, const RouteData& rd, const V3* P, const double* lat, const double* ts, const double* above, int n, double width, double lift, StreetEdge edge, V3 anchor) {
    if (n < 2) return;
    static Vec<V3> E, R; static Vec<double> T, A;
    const Col vergec = bankc();
    for (int side = -1; side <= 1; side += 2) {
        E.n = 0; R.n = 0; T.n = 0; A.n = 0;
        for (int i = 0; i < n; i++) {
            const V3 d = piece_way(P, n, i);
            V3 r = normalize(cross(d, V3{0, 1, 0})) * (double)side;
            V3 e = P[i] + r * (width / 2 + edge.out); e.y = P[i].y + edge.own;
            bool onBed = (!lat || (m_abs(lat[i]) < 24 + width && ts[i] > LINE_GROUND && ts[i] < ROUTE_STREET0 - 40 && !in_line_street(ts[i], 40))) && track_clear(rd, e.x, e.z) < 3.3;      // on a track's bed: no bank or verge there
            if (onBed && !above) e.y = m_min(e.y, world_ground(rd, e.x, e.z));
            E.push(e); R.push(r); T.push(0); if (above) A.push(onBed ? 0.0 : above[i]);
        }
        side_bank(mb, rd, E.d, R.d, n, side < 0, anchor, nullptr, vergec, T.d, edge.own, above ? A.d : nullptr, BANK_CLEAR, edge.walks ? 0.0 : X_FOOT);
        Col s1{};
        for (int i = 0; i + 1 < n; i++) {                        // the verge: at the ground where the street is, up to the roadway and the walk where it is raised; or the shoulder, from the roadway down
            if (edge.walks && T[i] < 0.02 && T[i + 1] < 0.02) continue;
            const double vw = edge.walks ? X_VERGE : edge.out, t0 = edge.walks ? T[i] : 1.0, t1 = edge.walks ? T[i + 1] : 1.0, dip = edge.walks ? 0.004 : 0.0;
            V3 a0 = P[i] + R[i] * (width / 2), b0 = P[i] + R[i] * (width / 2 + vw), a1 = P[i + 1] + R[i + 1] * (width / 2), b1 = P[i + 1] + R[i + 1] * (width / 2 + vw);
            a0.y += lift * t0 - dip; b0.y += edge.own * t0 - dip; a1.y += lift * t1 - dip; b1.y += edge.own * t1 - dip;
            const Col vc = edge.walks ? bank_colour(rd, (a0.x + b1.x) / 2, (a0.z + b1.z) / 2, 0.0) : Col{}, s0 = edge.walks ? vc : i ? s1 : shoulder_colour(rd, (a0.x + b0.x) / 2, (a0.z + b0.z) / 2); s1 = edge.walks ? vc : shoulder_colour(rd, (a1.x + b1.x) / 2, (a1.z + b1.z) / 2);
            double cut[8][2]; const int nc = carriage_spans((a0 + b0) * 0.5, (a1 + b1) * 0.5, cut, 8); double from = 0;
            for (int k = 0; k <= nc; k++) {
                const double to = k < nc ? cut[k][0] : 1; if (to - from < 1e-4) { from = k < nc ? cut[k][1] : 1; continue; }
                const V3 p0 = a0 + (a1 - a0) * from, p1 = a0 + (a1 - a0) * to, q0 = b0 + (b1 - b0) * from, q1 = b0 + (b1 - b0) * to;
                const Col c0 = from <= 0 ? s0 : blend(s0, s1, from), c1 = to >= 1 ? s1 : blend(s0, s1, to); from = k < nc ? cut[k][1] : 1;
                if (!edge.walks) { const V3 up = {0, 1, 0}; const u32 v = mb.vert(p0 - anchor, up, c0); mb.vert(p1 - anchor, up, c1); mb.vert(q1 - anchor, up, c1); mb.vert(q0 - anchor, up, c0); if (side > 0) { mb.tri(v + 3, v + 2, v + 1); mb.tri(v + 3, v + 1, v); } else { mb.tri(v, v + 1, v + 2); mb.tri(v, v + 2, v + 3); } }      // (the shoulder, lit as the ground)
                else if (side > 0) mb.quad(q0 - anchor, q1 - anchor, p1 - anchor, p0 - anchor, vc); else mb.quad(p0 - anchor, p1 - anchor, q1 - anchor, q0 - anchor, vc);      // (facing up: the other way about, till 0.2.97, it caught no light and lay black by the road)
            }
        }
    }
}
// Where more than one street crosses at a place (the two roadways of a divided street; streets that meet on the track)
// each would lay its own surface over the other's. They give way to one another instead: the wider street (of equal
// ones, the first listed) keeps its roadway and, at the rails, its whole width; the other's pieces stop at its edge;
// and no street's walks or verges are laid across another's roadway. For that the middle line of every street through
// a crossing is kept while a section is built (gather_cuts).
struct XOther { int road; double hw, out, sc; int first, n, spot; };      // hw: half the roadway; out: what lies beyond it (street_edge)
static Vec<XOther> SEC_XR; static Vec<V3> SEC_XP;
static double xother_f(const XOther& o, double x, double z) {              // signed distance from that street's middle line
    double best = 1e18, f = 1e9;
    for (int i = o.first; i + 1 < o.first + o.n; i++) {
        V3 a = SEC_XP[i], b = SEC_XP[i + 1];
        double dx = b.x - a.x, dz = b.z - a.z, l2 = dx * dx + dz * dz, u = l2 > 1e-9 ? m_clamp(((x - a.x) * dx + (z - a.z) * dz) / l2, 0, 1) : 0;
        double ex = a.x + dx * u - x, ez = a.z + dz * u - z, d2 = ex * ex + ez * ez;
        if (d2 < best) { best = d2; f = (dx * (z - a.z) - dz * (x - a.x) >= 0 ? 1 : -1) * m_sqrt(d2); }
    }
    return f;
}
// The things of a section are built in shares, in their own order (section_step): share k of `of` equal ones of n things is from
// share_at(n, k, of) up to share_at(n, k + 1, of).
static int share_at(int n, int k, int of) { return (int)((long long)n * k / of); }
static V3 XBUCK[64]; static int XBUCK_N = 0;      // crossbucks set up in the section being built (so none is set twice)
bool WORLD_XBUCK_LOG = false; static Vec<double> XBUCK_LOG;      // (for the tools) every crossbuck set up while the flag is on: x, z, its crossing's place on our line, the tracks it guards, 0 at a crossing without gates, 1 beyond our gates, 2 at other tracks that are a crossing of their own; whether it was moved off a roadway
int world_crossbucks(double* out, int cap) { int n = 0; for (; n < cap && n * 6 + 5 < XBUCK_LOG.n; n++) for (int k = 0; k < 6; k++) out[n * 6 + k] = XBUCK_LOG[n * 6 + k]; return n; }
bool (*world_gate_mast)(const World& w, const SceneCrossing& c, int k, V3& at) = nullptr;
const double XING_GROUP = 32.0;      // tracks whose middles lie no further apart than this along a street are one crossing: 100 ft between the nearer rails (src/traffic.cpp, XT_GROUP)
static void build_crossing(MeshBuilder& mb, const World& w, const SceneRoad& road, int roadIndex, const Vec<V3>& pts, const Vec<double>& raw, const XRun& run, Col roadc, V3 anchor, const V3* joints) {
    const RouteData& rd = *w.route;
    static Xing ALL, X; static Vec<V3> C; static Vec<double> G;          // the tracks about the crossing, and what of them matters to the piece in hand
    xing_gather(w, ALL, run.sc, run.c, xing_reach(road.width / 2, run.ct));
    C.n = 0; G.n = 0;
    for (int j = run.j0; j < run.j1; j++) {                             // the middle line, a point every 2 m or less
        V3 a = pts[j], b = pts[j + 1]; double len = m_sqrt((b.x - a.x) * (b.x - a.x) + (b.z - a.z) * (b.z - a.z)); int n = (int)(len / 2.0) + 1;
        for (int k = 0; k < n; k++) { double t = (double)k / n; C.push(a + (b - a) * t); G.push(raw[j] + (raw[j + 1] - raw[j]) * t); }
    }
    C.push(pts[run.j1]); G.push(raw[run.j1]);
    const int M = C.n;
    if (M < 2) return;
    // square to the street, level; at the ends as the street beyond has it, and where the piece itself ends there as the next piece has it too (joints: piece_joints;
    // until 0.3.3 each piece ended square to itself, and a street that bends at the tracks had a wedge of grass in its paving there)
    auto across = [&](int m) {
        V3 d = m == 0 ? (run.j0 > 0 ? pts[run.j0] - pts[run.j0 - 1] : given(joints[0]) ? joints[0] : C[1] - C[0])
             : m == M - 1 ? (run.j1 < pts.n - 1 ? pts[run.j1 + 1] - pts[run.j1] : given(joints[1]) ? joints[1] : C[M - 1] - C[M - 2]) : C[m + 1] - C[m - 1];
        d.y = 0; return normalize(cross(d, V3{0, 1, 0}));
    };
    const StreetEdge edge = street_edge(road); const double hw = road.width / 2, lift = road.kind <= 1 ? 0.15 : 0.13, WALK = edge.own;
    const Col walkc = snowed(rgb(0.62, 0.61, 0.58), 0.6), vergec = bankc(), groove = rgb(0.15, 0.13, 0.11);
    auto dist = [&](double x, double z) { return xing_at(X, x, z).d; };
    bool shoulder = false;                                              // the strip in hand is one: coloured as the ground, corner by corner
    auto emit = [&](const XV* P, int n, int mode, Col col) {           // mode 0: on the street's grade, easing to the rails; 1: at the rails; 2: a flangeway's floor
        if (n < 3) return;
        u32 v0 = 0;
        for (int i = 0; i < n; i++) {
            XAt a = xing_at(X, P[i].x, P[i].z); double k = mode ? 1 : xing_k(a.d);
            u32 v = mb.vert(V3{P[i].x, P[i].own * (1 - k) + a.T * k - (mode == 2 ? 0.045 : 0), P[i].z} - anchor, V3{0, 1, 0}, shoulder && !mode ? shoulder_colour(rd, P[i].x, P[i].z) : col);
            if (!i) v0 = v;
        }
        for (int i = 1; i + 1 < n; i++) mb.tri(v0, v0 + (u32)i, v0 + (u32)i + 1);
    };
    // within X_HALF of a track: cut along each track's rails in turn
    struct Split { const Xing& X; decltype(emit)& emit; Col roadc, groove;
        void go(const XV* P, int n, int ci) {
            if (n < 3) return;
            if (ci >= X.nchain) { emit(P, n, 1, roadc); return; }
            auto f = [&](double x, double z) { return xing_f(X, ci, x, z); };
            double lo = 1e9, hi = -1e9;
            for (int i = 0; i < n; i++) { double v = f(P[i].x, P[i].z); lo = m_min(lo, v); hi = m_max(hi, v); }
            const double R1 = X_GAUGE + X_HEAD, F0 = X_GAUGE - X_FLANGE;       // the rail's head from the gauge line outwards; the flangeway inside it
            if (lo > R1 || hi < -R1) { go(P, n, ci + 1); return; }
            XV a[28], b[28]; int na, nb;
            na = xclip(P, n, a, f, -R1, true); go(a, na, ci + 1);                                        // outside the left rail
            na = xclip(P, n, a, f, -X_GAUGE, false); nb = xclip(a, na, b, f, -F0, true); emit(b, nb, 2, groove);
            na = xclip(P, n, a, f, -F0, false); nb = xclip(a, na, b, f, F0, true); go(b, nb, ci + 1);    // between the rails
            na = xclip(P, n, a, f, F0, false); nb = xclip(a, na, b, f, X_GAUGE, true); emit(b, nb, 2, groove);
            na = xclip(P, n, a, f, R1, false); go(a, na, ci + 1);                                        // outside the right rail
        } } split = {X, emit, roadc, groove};
    // the other streets at this crossing, and whether this one gives way to each
    const XOther* oth[6]; bool yield[6]; int noth = 0;
    for (int i = 0; i < SEC_XR.n && noth < 6; i++) {
        const XOther& o = SEC_XR[i];
        if (o.road == roadIndex || o.spot == run.spot || m_abs(o.sc - run.sc) > 120) continue;      // (not itself, nor another piece of the same street)
        oth[noth] = &o; yield[noth] = o.hw > hw + 0.01 || (m_abs(o.hw - hw) <= 0.01 && o.road < roadIndex); noth++;
    }
    struct Clear { const XOther** oth; const bool* yield; int noth; decltype(split)& split; decltype(emit)& emit;
        // inner: at the rails (within X_HALF of a track); roadway: a piece of this street's roadway (not of a walk or a verge)
        void go(const XV* P, int n, int k, bool inner, bool roadway, Col col) {
            if (n < 3) return;
            if (k >= noth) { if (inner) split.go(P, n, 0); else emit(P, n, 0, col); return; }
            const XOther& o = *oth[k];
            // what of the other street this piece keeps clear of: at the rails, all of it if this street gives way; elsewhere
            // its roadway, unless this is the roadway of the street that does not give way
            double keep = inner ? (yield[k] ? o.hw + o.out : -1) : (!roadway || yield[k] ? o.hw : -1);
            if (keep < 0) { go(P, n, k + 1, inner, roadway, col); return; }
            auto f = [&](double x, double z) { return xother_f(o, x, z); };
            double lo = 1e9, hi = -1e9;
            for (int i = 0; i < n; i++) { double v = f(P[i].x, P[i].z); lo = m_min(lo, v); hi = m_max(hi, v); }
            if (lo >= keep || hi <= -keep) { go(P, n, k + 1, inner, roadway, col); return; }
            XV a[28]; int na;
            na = xclip(P, n, a, f, -keep, true); go(a, na, k + 1, inner, roadway, col);
            na = xclip(P, n, a, f, keep, false); go(a, na, k + 1, inner, roadway, col);
        } } clear = {oth, yield, noth, split, emit};
    struct Strip { double lo, hi, ownLo, ownHi; Col col; };
    const Strip built[5] = {{-hw - X_WALKS, -hw - X_VERGE, WALK, WALK, walkc}, {-hw - X_VERGE, -hw, 0, 0, vergec}, {-hw, hw, lift, lift, roadc}, {hw, hw + X_VERGE, 0, 0, vergec}, {hw + X_VERGE, hw + X_WALKS, WALK, WALK, walkc}};
    const Strip open[3] = {{-hw - edge.out, -hw, 0, lift, vergec}, {-hw, hw, lift, lift, roadc}, {hw, hw + edge.out, lift, 0, vergec}};      // (no walks: the roadway and its shoulders)
    const Strip* const strips = edge.walks ? built : open; const int NS = edge.walks ? 5 : 3;
    // ---- the signs ----
    // One crossbuck: its post beside the roadway at C[m], dir its side of the crossing (the way out from the tracks along C); tracks: how many tracks it guards. Two or more: the plate with
    // their number under the boards (an inverted T, 27 by 18 in; its numeral in strokes). ASSUMED for 1950, from the plate of today's manual (docs/DATA.md).
    auto crossbuck = [&](int m, int dir, V3 b, int tracks) {
        V3 r = across(m); XAt a = xing_at(ALL, b.x, b.z);
        double k = xing_k(a.d); b.y = G[m] * (1 - k) + a.T * k;
        const Col white = snowed(rgb(0.90, 0.90, 0.87), 0.2), grey = rgb(0.45, 0.45, 0.44);
        post(mb, b - anchor, 3.0, 0.05, grey);
        V3 along = C[m] - C[m - dir >= 0 && m - dir < M ? m - dir : m]; along.y = 0;
        if (dot(along, along) < 1e-6) along = cross(V3{0, 1, 0}, r);
        along = normalize(along);
        V3 cc = b - anchor + V3{0, 2.85, 0};
        for (int arm = -1; arm <= 1; arm += 2) {                // the two boards, seen from both ways along the street
            V3 e = (r + V3{0, (double)arm, 0}) * (0.62 / 1.41421356), n = (V3{0, 1, 0} - r * (double)arm) * (0.10 / 1.41421356);
            for (int face = -1; face <= 1; face += 2) {
                V3 o = cc + along * (face * (0.03 + 0.004 * arm));
                if (face > 0) mb.quad(o - e - n, o + e - n, o + e + n, o - e + n, white); else mb.quad(o + e - n, o - e - n, o - e + n, o + e + n, white);
            }
        }
        if (tracks < 2 || WORLD_XT_OLD) return;
        // (a plate on each face, proud of the post; every quad's own side is the one that is lit)
        const V3 up = {0, 1, 0}; const Col ink = rgb(0.10, 0.10, 0.10);
        for (int face = -1; face <= 1; face += 2) {
            const V3 o = b - anchor + along * (face * 0.075), rx = r * (double)(-dir * face);      // (rx: to the right as one reads that face)
            mb.quad(o + rx * -0.345 + up * 1.82, o + rx * 0.345 + up * 1.82, o + rx * 0.345 + up * 2.05, o + rx * -0.345 + up * 2.05, white);
            mb.quad(o + rx * -0.125 + up * 2.05, o + rx * 0.125 + up * 2.05, o + rx * 0.125 + up * 2.29, o + rx * -0.125 + up * 2.29, white);
            double gw; const char* gl = glyph((char)('0' + (tracks > 9 ? 9 : tracks)), gw); const double u = 0.17 / 6, th = 0.024; const V3 g0 = o + along * (face * 0.004) + rx * (-gw * u / 2) + up * 2.085; bool pen = false; V3 prev = {0, 0, 0};
            for (const char* q = gl; q[0]; ) {
                if (q[0] == ' ') { pen = false; q++; continue; }
                if (!q[1]) break;
                const V3 pt = g0 + rx * ((q[0] - 'a') * 0.5 * u) + up * ((q[1] - 'a') * 0.5 * u); q += 2;
                if (pen) { V3 d = pt - prev; const double l = length(d); if (l > 1e-6) { d = d * (1 / l); const V3 pp = cross(d, along) * (-face * th / 2), ex = d * (th / 2); mb.quad(prev - ex - pp, pt + ex - pp, pt + ex + pp, prev - ex + pp, ink); } }
                prev = pt; pen = true;
            }
        }
    };
    if (WORLD_XT_OLD) {
        if (!run.gated) {                                                   // no gates or lights here: a crossbuck either side, on the right as the street comes to the track
            int mc = 0; double best = 1e18;
            for (int m = 0; m < M; m++) { double d = xing_at(ALL, C[m].x, C[m].z).d; if (d < best) { best = d; mc = m; } }
            for (int dir = -1; dir <= 1; dir += 2) {
                // (0.2.30) One sign each way, outside every track: it stands just beyond the last point of the street (within
                // 45 m of the crossing) that is near a track of the crossing or of the line. It had stood at the first point
                // clear of the nearest track, which between two tracks well apart put a sign in the middle; where the street's
                // piece ends on the track there is none this side (the next piece has its own), and none where one stands.
                auto nearTrack = [&](int q) { V3 r2 = across(q), b2 = C[q] + r2 * (-dir * (hw + 0.5)); return xing_at(ALL, b2.x, b2.z).d < X_HALF + 3.2 || track_clear(*w.route, b2.x, b2.z) < X_HALF + 3.2; };
                int last = -1;
                for (int q = mc; q >= 0 && q < M; q += dir) { double ex = C[q].x - C[mc].x, ez = C[q].z - C[mc].z; if (ex * ex + ez * ez > 45.0 * 45.0) break; if (nearTrack(q)) last = q; }
                if (last < 0) continue;                                       // (0.2.31) this piece of the street does not reach a track: the sign is not its to set
                for (int m = last + dir; m >= 0 && m < M; ) {
                    V3 r = across(m), b = C[m] + r * (-dir * (hw + 0.5));
                    bool dup = false;
                    for (int q = 0; q < XBUCK_N; q++) { double ex = XBUCK[q].x - b.x, ez = XBUCK[q].z - b.z; if (ex * ex + ez * ez < 8.0 * 8.0) dup = true; }
                    if (dup) break;
                    if (XBUCK_N < 64) XBUCK[XBUCK_N++] = b;
                    if (WORLD_XBUCK_LOG) { XBUCK_LOG.push(b.x); XBUCK_LOG.push(b.z); XBUCK_LOG.push(run.sc); XBUCK_LOG.push(0); XBUCK_LOG.push(0); XBUCK_LOG.push(0); }
                    crossbuck(m, dir, b, 0);
                    break;
                }
            }
        }
    } else {
        // (not yet published) Signs by one rule for every crossing, gated or not, whatever tracks lie in it. The tracks as drawn are taken along the street's own way through the crossing
        // (a straight line through the crossing's middle on our track): those whose middles lie within XING_GROUP of the next along it are one crossing, and each such crossing has a sign
        // each way, on the right as the street comes to it, beyond its outermost track: 0.5 m off the roadway, at the first point of the street's line beyond those within X_HALF + 3.2 m
        // of a track (as since 0.2.30), and off every other street's roadway (the rule of 0.3.3 for the gates' masts). Where our own gates, flashers or wigwag stand outside every track of
        // their crossing on a side, they are its sign there and nothing is added; where another track lies beyond the mast (the Chicago & North Western's beside ours in the Skokie
        // Valley, 19 to 25 m off; a siding beyond the gate), a crossbuck stands beyond that track. Until 0.3.17 only a crossing without gates had crossbucks, outside every track within
        // 45 m; a gated one had nothing beyond its masts, which stand 2.9 m outside our own two tracks.
        struct Tk { double t; int id; }; Tk tk[24]; int ntk = 0;
        const V3 cen = run.c; V3 u = run.spot >= 0 && run.spot < XSPOTS.n ? V3{XSPOTS[run.spot].ux, 0, XSPOTS[run.spot].uz} : level(C[M - 1] - C[0]);
        if (dot(u, u) < 0.5) u = level(C[M - 1] - C[0]);
        u = normalize(u);
        for (int i = 0; i < ALL.seg.n; i++) {
            const XSeg& g = ALL.seg[i]; const double dx = g.bx - g.ax, dz = g.bz - g.az, den = u.x * dz - u.z * dx;
            if (m_abs(den) < 1e-9) continue;
            const double t = ((g.ax - cen.x) * dz - (g.az - cen.z) * dx) / den, v = ((g.ax - cen.x) * u.z - (g.az - cen.z) * u.x) / den;
            if (v < 0 || v >= 1 || m_abs(t) > 130) continue;
            const int id = ALL.id[g.ci]; bool dup = false;
            for (int q = 0; q < ntk && !dup; q++) if (m_abs(tk[q].t - t) < 2.0) { dup = true; if (id < tk[q].id) tk[q].id = id; }
            if (!dup && ntk < 24) tk[ntk++] = Tk{t, id};
        }
        for (int a = 1; a < ntk; a++) for (int b = a; b > 0 && tk[b].t < tk[b - 1].t; b--) { const Tk x = tk[b]; tk[b] = tk[b - 1]; tk[b - 1] = x; }
        const double sgn = dot(C[M - 1] - C[0], u) < 0 ? -1.0 : 1.0, st = m_sqrt(m_max(0.04, 1 - run.ct * run.ct)), W = (X_HALF + 3.2 + (hw + 0.5) * run.ct) / st + 2.5;
        auto tOf = [&](int q) { return (C[q].x - cen.x) * u.x + (C[q].z - cen.z) * u.z; };
        const SceneCrossing* gate = nullptr; V3 mast[2]; bool masts = false;
        if (run.gated) {
            double best = 40;
            for (int k = 0; k < w.scene->ncross; k++) if (m_abs(w.scene->cross[k].s - run.sc) < best) { best = m_abs(w.scene->cross[k].s - run.sc); gate = &w.scene->cross[k]; }
            masts = gate && world_gate_mast && world_gate_mast(w, *gate, 0, mast[0]) && world_gate_mast(w, *gate, 1, mast[1]);
        }
        double mid = route_southbound(rd, run.sc); mid = mid >= TRACK_ABSENT ? 0 : mid / 2;
        auto latOf = [&](V3 p) { double ps, pl; route_locate(rd, p.x, p.z, ps, pl); return pl - mid; };
        for (int g0 = 0; g0 < ntk; ) {
            int g1 = g0; bool own = tk[g0].id < 10;
            while (g1 + 1 < ntk && tk[g1 + 1].t - tk[g1].t <= XING_GROUP) { g1++; own = own || tk[g1].id < 10; }
            if (!own) {
                // (the tracks along the same line for 110 m about, laid in the crossing or not: other tracks that are a crossing of their own have signs only where the street is laid as a
                // crossing over every one of them. Kept for the crossing's other pieces.)
                static double WT[32]; static int NWT = 0, WIDE_SPOT = -1, WIDE_GEN = -1; static const SceneData* WIDE_FOR = nullptr; static Xing WIDE;
                if (WIDE_SPOT != run.spot || WIDE_GEN != LINE_GEN || WIDE_FOR != w.scene) {
                    WIDE_SPOT = run.spot; WIDE_GEN = LINE_GEN; WIDE_FOR = w.scene; NWT = 0; xing_gather(w, WIDE, run.sc, run.c, 110);
                    for (int i = 0; i < WIDE.seg.n; i++) {
                        const XSeg& g = WIDE.seg[i]; const double dx = g.bx - g.ax, dz = g.bz - g.az, den = u.x * dz - u.z * dx;
                        if (m_abs(den) < 1e-9) continue;
                        const double t = ((g.ax - cen.x) * dz - (g.az - cen.z) * dx) / den, v = ((g.ax - cen.x) * u.z - (g.az - cen.z) * u.x) / den;
                        if (v < 0 || v >= 1 || m_abs(t) > 130) continue;
                        bool dup = false; for (int q = 0; q < NWT && !dup; q++) dup = m_abs(WT[q] - t) < 2.0;
                        if (!dup && NWT < 32) WT[NWT++] = t;
                    }
                }
                double lo = tk[g0].t, hi = tk[g1].t;
                for (int pass = 0; pass < NWT; pass++) { const double l0 = lo, h0 = hi; for (int q = 0; q < NWT; q++) if (WT[q] > lo - XING_GROUP && WT[q] < hi + XING_GROUP) { lo = m_min(lo, WT[q]); hi = m_max(hi, WT[q]); } if (lo == l0 && hi == h0) break; }
                if (lo < tk[g0].t - 2.0 || hi > tk[g1].t + 2.0) { g0 = g1 + 1; continue; }
            }
            for (int dir = -1; dir <= 1; dir += 2) {
                const double td = dir * sgn, tOut = td > 0 ? tk[g1].t : tk[g0].t;      // dir: the way out along C; td: the same along u
                if (own && run.gated) {                                    // our gates' side: is a track of the crossing beyond the mast?
                    bool beyond = false; int mk = -1;
                    if (masts) for (int k = 0; k < 2; k++) if (((mast[k].x - cen.x) * u.x + (mast[k].z - cen.z) * u.z) * td > 0) mk = k;
                    const double lm = mk >= 0 ? m_abs(latOf(mast[mk])) : 0;
                    for (int i = g0; i <= g1 && !beyond; i++) beyond = tk[i].id >= 10 && tk[i].t * td > 0 && m_abs(latOf(cen + u * tk[i].t)) > lm + 1.0;
                    if (!beyond) continue;
                }
                auto nearTrack = [&](int q) { V3 r2 = across(q), b2 = C[q] + r2 * (-dir * (hw + 0.5)); return xing_at(ALL, b2.x, b2.z).d < X_HALF + 3.2 || track_clear(rd, b2.x, b2.z) < X_HALF + 3.2; };
                int last = -1;
                for (int q = dir > 0 ? M - 1 : 0; q >= 0 && q < M && last < 0; q -= dir) if ((tOf(q) - tOut) * td <= W && (tOf(q) - tOut) * td > -W - XING_GROUP && nearTrack(q)) last = q;
                if (last < 0) continue;                                    // this piece of the street does not reach that track: the sign is not its to set
                while (last + dir >= 0 && last + dir < M && (tOf(last + dir) - tOut) * td <= 45 && nearTrack(last + dir)) last += dir;      // (a street that bends along the track: on to where it leaves it)
                int m = last + dir;
                if (m < 0 || m >= M || (tOf(m) - tOut) * td <= 0) continue;  // (the piece ends on the track, or short of the outermost one: the next piece has its own)
                V3 b = C[m] + across(m) * (-dir * (hw + 0.5)); bool moved = false, beside = !world_in_roadway(*w.scene, (int)(run.sc / SECTION_LEN), b.x, b.z);
                for (int tries = 0; !beside && tries < 10 && m + dir >= 0 && m + dir < M; tries++) { m += dir; b = C[m] + across(m) * (-dir * (hw + 0.5)); moved = true; beside = !world_in_roadway(*w.scene, (int)(run.sc / SECTION_LEN), b.x, b.z); }
                if (!beside) continue;                                     // (no place beside the road within 20 m: none, rather than one in a roadway)
                bool dup = false;
                for (int q = 0; q < XBUCK_N; q++) { double ex = XBUCK[q].x - b.x, ez = XBUCK[q].z - b.z; if (ex * ex + ez * ez < 8.0 * 8.0) dup = true; }
                if (dup) continue;
                if (XBUCK_N < 64) XBUCK[XBUCK_N++] = b;
                if (WORLD_XBUCK_LOG) { XBUCK_LOG.push(b.x); XBUCK_LOG.push(b.z); XBUCK_LOG.push(run.sc); XBUCK_LOG.push(g1 - g0 + 1); XBUCK_LOG.push(!own ? 2 : run.gated ? 1 : 0); XBUCK_LOG.push(moved); }
                crossbuck(m, dir, b, g1 - g0 + 1);
            }
            g0 = g1 + 1;
        }
    }
    V3 r0 = across(0);
    for (int m = 0; m + 1 < M; m++) {
        V3 r1 = across(m + 1);
        for (int si = 0; si < NS; si++) {
            const Strip& st = strips[si];
            const V3 a = C[m] + r0 * st.lo, b = C[m + 1] + r1 * st.lo, c = C[m + 1] + r1 * st.hi, d = C[m] + r0 * st.hi;
            const XV S[4] = {{a.x, a.z, G[m] + st.ownLo}, {b.x, b.z, G[m + 1] + st.ownLo}, {c.x, c.z, G[m + 1] + st.ownHi}, {d.x, d.z, G[m] + st.ownHi}};
            const bool roadway = si == NS / 2;
            auto lay = [&](const XV* P, Col col) {
                {   const double cx = (P[0].x + P[1].x + P[2].x + P[3].x) / 4, cz = (P[0].z + P[1].z + P[2].z + P[3].z) / 4; double r2 = 0;
                    for (int i = 0; i < 4; i++) r2 = m_max(r2, (P[i].x - cx) * (P[i].x - cx) + (P[i].z - cz) * (P[i].z - cz));
                    xing_near(ALL, cx, cz, m_sqrt(r2), X); }
                bool in = false, out = false;
                for (int i = 0; i < 4; i++) { double dd = dist(P[i].x, P[i].z); if (dd < X_HALF) in = true; else out = true; }
                if (!in) { clear.go(P, 4, 0, false, roadway, col); return; }
                if (!out) { clear.go(P, 4, 0, true, roadway, col); return; }
                XV q[28]; int n = xclip(P, 4, q, dist, X_HALF, true); clear.go(q, n, 0, true, roadway, col);
                n = xclip(P, 4, q, dist, X_HALF, false); clear.go(q, n, 0, false, roadway, col);
            };
            shoulder = !edge.walks && !roadway; double cut[8][2], from = 0; const int nc = shoulder ? carriage_spans((a + d) * 0.5, (b + c) * 0.5, cut, 8) : 0;
            if (!nc) { lay(S, st.col); continue; }
            auto part = [&](double t0, double t1, bool own, Col col) {      // (a shoulder: paved across the mouth of a street that comes in beside the tracks, in that street's colour)
                if (t1 - t0 < 1e-4) return;
                auto mix = [](const XV& p, const XV& q, double t) { return XV{p.x + (q.x - p.x) * t, p.z + (q.z - p.z) * t, p.own + (q.own - p.own) * t}; };
                const XV P[4] = {mix(S[0], S[1], t0), mix(S[0], S[1], t1), mix(S[3], S[2], t1), mix(S[3], S[2], t0)}; shoulder = own; lay(P, col);
            };
            for (int k = 0; k <= nc; k++) {
                part(from, k < nc ? cut[k][0] : 1, true, st.col); if (k == nc) break;
                const double tm = (cut[k][0] + cut[k][1]) / 2; part(cut[k][0], cut[k][1], false, carriage_colour((a + d) * 0.5 * (1 - tm) + (b + c) * 0.5 * tm)); from = cut[k][1];
            }
        }
        r0 = r1;
    }
    // where the street and its walks stand above the ground: a bank down each side (side_bank); across the tracks, where
    // the surface is level with the rails, a low apron of the street's own paving down to the ballast
    {   static Vec<V3> E, R; static Vec<bool> hold;
        for (int side = -1; side <= 1; side += 2) {
            E.n = 0; R.n = 0; hold.n = 0;
            for (int m = 0; m < M; m++) {
                V3 r = across(m) * (double)side, e = C[m] + r * (hw + edge.out);
                XAt a = xing_at(ALL, e.x, e.z); double k = xing_k(a.d);
                e.y = (G[m] + WALK) * (1 - k) + a.T * k;
                E.push(e); R.push(r); hold.push(a.d <= X_HALF + 0.3);
            }
            side_bank(mb, rd, E.d, R.d, M, side < 0, anchor, hold.d, roadc, nullptr, edge.own, nullptr, edge.walks ? BANK_ON : BANK_PAVED, edge.walks ? 0.0 : X_FOOT);
        }
    }
}
// ---- Milwaukee: the tracks out of 5th Street and into 6th Street, and the alley between (not yet published) ----
// Where the two tracks curve out of South 5th Street at Madison Street, and into South 6th Street at Scott Street, they
// cross an intersection's paving on the slant and leave it over a kerb and a sidewalk; midway an alley crosses them. Each
// of the three places is one paved surface made as a level crossing's is (above): it lies at the rails' own level (1.5 cm
// under their tops, as the streets the track runs in), is cut open along every rail for the head, with the flangeway's floor
// dark below, and the track runs through under it on its ballast, so that the paving can end across the tracks on any
// line. A place is given as flat pieces, each a convex outline on the ground: roadway (brick; asphalt, with the concrete
// strip about the tracks in 6th Street), sidewalk (a kerb's height up, dropped to the roadway where a track comes
// through it), and the alley (on the ground, rising to the rails). The streets that come in are ordinary streets, cut off
// at a roadway's edge and brought to its level there (PavePortal, below).
// Outlines: 5th Street and 6th Street on the lines and at the widths of the stretches the track runs in (which end and
// begin at these places' edges); Madison and Scott Streets, the alley and the corner cut back north-east of 6th and Scott
// from the county's air photographs of 1951 and 1956. ESTIMATED from them: the alley's width (4.6 m), Scott Street's
// (13 m), where the paving ends across the tracks (the back of the sidewalk); ASSUMED: the paving's kinds, as the streets'.
enum { PV_BRICK, PV_ASPHALT, PV_SIDE, PV_MAIN, PV_WALK, PV_ALLEY, PV_CLEAR };       // roadways: brick; 6th Street's asphalt; a side street's and a main street's own surfaces (as the streets that run on from them are drawn); CLEAR: not drawn; no pole of the overhead stands in it (a street's mouth)
struct PavePiece { int kind, zone, n; double x[6], z[6]; double x0, x1, z0, z1; int port; };      // its corners (x east, z south) and their bounds; port: the street's mouth (PavePortal) whose street it is surfaced as (-1: as its kind has it)
const int PAVE_MAX = 96, PAVE_ZONES = 4;
static PavePiece PAVE[PAVE_MAX]; static int NPAVE = 0, PAVE_GEN = -1;
struct PaveZone { double s0, s1; int sec; int first = 0, last = 0; double x0 = 0, x1 = 0, z0 = 0, z1 = 0; };      // along the line, and the section that builds it; its pieces (first to last - 1) and their bounds
static PaveZone PZONE[PAVE_ZONES];
// Where a street comes in: the stretch of a roadway's edge it meets, and the one level there. The rails fall along the
// line, so the paving's level (the nearest rail's) varies across a street's mouth by a few centimetres, while a street is
// flat across: for 2 m in from a mouth the paving is at the mouth's one level (except within 3.4 m of a track, where it
// is the rails'), and the street is brought to that level too, 1.2 cm over it, lapping half a metre onto the paving.
struct PavePortal { double ax, az, bx, bz, level; int zone; };
static PavePortal PPORT[16]; static int NPPORT = 0;
static void pave_portal(const RouteData& rd, int zone, double ax, double az, double bx, double bz) {
    if (NPPORT >= 16) return;
    double s, lat; route_locate(rd, (ax + bx) / 2, (az + bz) / 2, s, lat);
    PPORT[NPPORT++] = PavePortal{ax, az, bx, bz, route_frame(rd, s).p.y - 0.015, zone};
}
static double seg_dist(double x, double z, double ax, double az, double bx, double bz) {
    double dx = bx - ax, dz = bz - az, l2 = dx * dx + dz * dz, u = l2 > 1e-9 ? m_clamp(((x - ax) * dx + (z - az) * dz) / l2, 0, 1) : 0;
    double ex = ax + dx * u - x, ez = az + dz * u - z; return m_sqrt(ex * ex + ez * ez);
}
// which of the places lie within `margin` of (x, z): a bit for each (they stand up to 2 km apart along the line, so one box
// about them all would take in the whole of South 5th Street)
static int pave_near(double x, double z, double margin) {
    int m = 0;
    for (int k = 0; k < PAVE_ZONES; k++) { const PaveZone& Z = PZONE[k]; if (Z.last > Z.first && x >= Z.x0 - margin && x <= Z.x1 + margin && z >= Z.z0 - margin && z <= Z.z1 + margin) m |= 1 << k; }
    return m;
}
static void pave_add(int kind, int zone, int n, const double* xz) {
    if (NPAVE >= PAVE_MAX) return;
    PavePiece& q = PAVE[NPAVE++]; q.kind = kind; q.zone = zone; q.n = n; q.port = -1;
    double area = 0;
    for (int i = 0; i < n; i++) { int j = (i + 1) % n; area += xz[i * 2] * xz[j * 2 + 1] - xz[j * 2] * xz[i * 2 + 1]; }
    q.x0 = q.z0 = 1e30; q.x1 = q.z1 = -1e30;
    for (int i = 0; i < n; i++) {                                           // (kept the one way round, so that its faces are seen from above)
        int k = area >= 0 ? i : n - 1 - i;
        q.x[i] = xz[k * 2]; q.z[i] = xz[k * 2 + 1];
        q.x0 = m_min(q.x0, q.x[i]); q.x1 = m_max(q.x1, q.x[i]); q.z0 = m_min(q.z0, q.z[i]); q.z1 = m_max(q.z1, q.z[i]);
    }
}
static void pave_rect(int kind, int zone, double xa, double xb, double za, double zb) {
    double x0 = m_min(xa, xb), x1 = m_max(xa, xb), z0 = m_min(za, zb), z1 = m_max(za, zb);
    double q[8] = {x0, z1, x0, z0, x1, z0, x1, z1};
    pave_add(kind, zone, 4, q);
}
static void pave_init(const RouteData& rd);
// ---- Milwaukee: South 5th Street, South Chase Avenue and West Hayes Avenue (91.14 mi) (not yet published) ----
// Chase Avenue, a main street, crosses 5th Street and its two tracks at 40 degrees, and Hayes Avenue crosses square 20 m
// north of where it does: six streets meet on one paving. The street the track lies in runs through as everywhere
// (build_street: brick kerb to kerb, the rails in it); what was wrong was everything that met it. A street that comes into
// a track street is cut off where its middle line meets the kerb, square across itself: right for a street that comes in
// square, but Chase Avenue's end stood 7 m into 5th Street's roadway on one side and as far short of it on the other, its
// sidewalks lay across the brick to within a metre of the rails, 5th Street's own kerb and walk ran on across half of
// Chase Avenue's mouth, today's bend of 5th Street into Chase Avenue was laid over all of it, a pole of the overhead stood
// in Chase Avenue's roadway and a traffic signal in 5th Street's, 1.9 m from the southbound track.
// It is now a paved place like the two where the tracks leave 5th Street and come into 6th (above), made the same way:
// flat pieces at the rails' level, the streets that come in cut off at a line square across each (a portal) and brought to
// its level. Here the pieces are the streets' mouths outside 5th Street's kerbs (Chase Avenue's two, on its lines, in a
// main street's surface; Hayes Avenue's two in a side street's) and the walks round the six corners, a kerb's height up;
// 5th Street's own kerbs, walks and standing cars leave off between the place's two ends (chase_street_gap).
// Outlines: from the scene's streets (today's map: their middle lines and the widths they are drawn at). The county's
// air photograph of 1951 shows the same six streets meeting on one open paving, with buildings in the two sharp corners.
// ASSUMED: the walks 2.7 m wide at the kerb, as 5th Street's; brick in 5th Street only.
// Places are given by how far along the line from where Chase Avenue's middle line crosses the middle of the two tracks
// (found from the map's point, so that nothing here moves if the line is ever re-measured south of it), and how far right
// of the middle of 5th Street.
static bool CHASE_ON = false; static double CHASE_S = 0, CHASE_A = 0, CHASE_B = 0;      // where along the line; from where to where 5th Street's kerbs and walks give way to the place's
static V3 CHASE_JUNCTION = {0, 0, 0}, CHASE_SIGNAL[4];                                  // the map's junction there (19 m west of the tracks), and where its four signal posts stand
struct P2 { double u, e; };
static P2 p2(double u, double e) { return P2{u, e}; }
static P2 p2_add(P2 a, P2 d, double t) { return P2{a.u + d.u * t, a.e + d.e * t}; }
static P2 p2_meet(P2 p, P2 d, P2 q, P2 r) {                                 // where the line through p along d meets the one through q along r
    double den = d.u * r.e - d.e * r.u, k = m_abs(den) > 1e-12 ? ((q.u - p.u) * r.e - (q.e - p.e) * r.u) / den : 0;
    return P2{p.u + d.u * k, p.e + d.e * k};
}
static V3 chase_at(const RouteData& rd, P2 q) { Frame f = route_frame(rd, CHASE_S + q.u); V3 p = f.p + f.r * (lat_street(rd, CHASE_S + q.u) + q.e); p.y = 0; return p; }
static void chase_add(const RouteData& rd, int kind, int n, const P2* q, int port = -1) {
    double xz[12]; if (n > 6) n = 6;
    for (int i = 0; i < n; i++) { V3 p = chase_at(rd, q[i]); xz[i * 2] = p.x; xz[i * 2 + 1] = p.z; }
    pave_add(kind, 3, n, xz); if (NPAVE > 0) PAVE[NPAVE - 1].port = port;
}
static int chase_portal(const RouteData& rd, P2 a, P2 b) { V3 pa = chase_at(rd, a), pb = chase_at(rd, b); pave_portal(rd, 3, pa.x, pa.z, pb.x, pb.z); return NPPORT - 1; }
static void pave_chase(const RouteData& rd) {
    double s0, l0; route_locate(rd, -20164.47, -109070.98, s0, l0);       // Chase Avenue's middle line on the middle of the tracks (the map's)
    const StreetRun* sr = street_run(s0);
    if (!sr || sr->pave != 0 || m_abs(l0 - lat_street(rd, s0)) > 3 || !street_run(s0 - 45) || !street_run(s0 + 45)) return;
    CHASE_S = s0; CHASE_ON = true;
    const double E = sr->half, WK = 2.7, HC = 7.5, HH = 4.5;               // 5th Street's kerb from its middle; a walk; half of Chase Avenue's roadway and of Hayes Avenue's
    const P2 along = {1, 0}, across = {0, 1};
    // Chase Avenue south-east of 5th Street and north-west of it (it bends a degree and a half between them): a point of its
    // middle line, its way out from 5th Street, and the way across it toward its north-east side
    const P2 c1 = {4.75, -3.92}, d1 = {-0.7710, 0.6367}, n1 = {0.6367, 0.7710};
    const P2 c2 = {21.05, -17.42}, d2 = {0.7542, -0.6567}, n2 = {0.6567, 0.7542};      // (c2: the map's junction with Hayes Avenue)
    // Hayes Avenue: west of 5th Street its edges lie square across the line; east of it the street bears 1.5 degrees north
    const double hS = 20.90 - HH, hN = 20.90 + HH, gS = 21.28 - HH, gN = 21.28 + HH, sk = 0.027, LH = 5.0;
    auto g = [&](double u0, double out) { return p2(u0 + sk * out, E + out); };       // a point of Hayes Avenue's east part, `out` beyond 5th Street's kerb
    const P2 aSW = p2_add(c1, n1, -HC), aNE = p2_add(c1, n1, HC), bSW = p2_add(c2, n2, -HC), bNE = p2_add(c2, n2, HC);
    const P2 kE = {0, E}, kW = {0, -E}, wE = {0, E + WK}, wW = {0, -E - WK};           // the kerbs and the backs of 5th Street's walks (lines along the street)
    // east of 5th Street: Chase Avenue's mouth out to a line square across it, 7.2 m beyond where its south-west edge
    // leaves the kerb (so that the paving is at the rails' own level all along the kerb: a mouth's one level reaches 4.5 m)
    const P2 SEs = p2_meet(aSW, d1, kE, along), SEn = p2_meet(aNE, d1, kE, along), Ps = p2_add(SEs, d1, 7.2), Pn = p2_add(Ps, n1, 2 * HC);
    const int pSE = chase_portal(rd, Ps, Pn), pHE = chase_portal(rd, g(gS, LH), g(gN, LH));
    { P2 q[4] = {SEs, SEn, Pn, Ps}; chase_add(rd, PV_MAIN, 4, q, pSE); }
    { P2 q[4] = {p2(gS, E), p2(gN, E), g(gN, LH), g(gS, LH)}; chase_add(rd, PV_SIDE, 4, q, pHE); }
    const double Z0 = -30.0, Z1 = 31.0;                                    // the place's two ends along 5th Street
    const P2 T2 = p2_meet(aNE, d1, wE, along), T3 = p2_meet(p2_add(aNE, n1, WK), d1, wE, along), T5 = p2_meet(aSW, d1, wE, along), T6 = p2_meet(Ps, n1, wE, along);
    { P2 q[4] = {SEn, p2(gS, E), g(gS, WK), T2}; chase_add(rd, PV_WALK, 4, q); }                              // 5th Street's east walk between the two streets
    { P2 q[4] = {T2, T3, p2_add(Pn, n1, WK), Pn}; chase_add(rd, PV_WALK, 4, q); }                             // along Chase Avenue's north-east side
    { P2 q[4] = {g(gS, WK), g(gS, LH), p2_add(g(gS, LH), along, -WK), p2_add(g(gS, WK), along, -WK)}; chase_add(rd, PV_WALK, 4, q); }      // round into Hayes Avenue, its south side
    { P2 q[4] = {p2(gN, E), p2(Z1, E), p2(Z1, E + WK), g(gN, WK)}; chase_add(rd, PV_WALK, 4, q); }            // north of Hayes Avenue
    { P2 q[4] = {g(gN, WK), p2_add(g(gN, WK), along, WK), p2_add(g(gN, LH), along, WK), g(gN, LH)}; chase_add(rd, PV_WALK, 4, q); }
    { P2 q[4] = {p2(Z0, E), SEs, T5, p2(Z0, E + WK)}; chase_add(rd, PV_WALK, 4, q); }                         // south of Chase Avenue: the sharp corner
    { P2 q[3] = {T5, Ps, T6}; chase_add(rd, PV_WALK, 3, q); }
    // west of it: Chase Avenue's mouth with Hayes Avenue's in it (the two meet 10 m from the kerb), out to a line square
    // across Chase Avenue a metre beyond Hayes Avenue's north edge, and Hayes Avenue's own west of Chase Avenue
    const P2 NWs = p2_meet(bSW, d2, kW, along), NWn = p2_meet(bNE, d2, kW, along);
    const P2 W3 = p2_meet(bNE, d2, p2(hN, 0), across), Q = p2_meet(bSW, d2, p2(hN, 0), across), W9 = p2_meet(bSW, d2, p2(hS, 0), across);
    const P2 W5 = p2_add(Q, d2, 1.0), W4 = p2_add(W5, n2, 2 * HC); const double eH = Q.e - 1.5;
    const int pNW = chase_portal(rd, W5, W4), pHW = chase_portal(rd, p2(hS, eH), p2(hN, eH));
    { P2 q[4] = {NWs, NWn, W4, W5}; chase_add(rd, PV_MAIN, 4, q, pNW); }
    { P2 q[3] = {NWn, p2(hN, -E), W3}; chase_add(rd, PV_MAIN, 3, q, pNW); }
    { P2 q[4] = {W9, Q, p2(hN, eH), p2(hS, eH)}; chase_add(rd, PV_SIDE, 4, q, pHW); }
    const P2 oSW = p2_add(NWs, n2, -WK), S2 = p2_meet(bSW, d2, wW, along), S3 = p2_meet(oSW, d2, wW, along), Y = p2_meet(oSW, d2, p2(hS - WK, 0), across);
    const P2 Xp = p2_meet(p2_add(bNE, n2, WK), d2, wW, along);
    { P2 q[4] = {p2(hN, -E), p2(Z1, -E), p2(Z1, -E - WK), p2(hN, -E - WK)}; chase_add(rd, PV_WALK, 4, q); }   // 5th Street's west walk north of Hayes Avenue: the other sharp corner
    { P2 q[5] = {W3, W4, p2_add(W4, n2, WK), Xp, p2(hN, -E - WK)}; chase_add(rd, PV_WALK, 5, q); }            // along Chase Avenue's north-east side
    { P2 q[4] = {p2(Z0, -E), NWs, S2, p2(Z0, -E - WK)}; chase_add(rd, PV_WALK, 4, q); }                       // south of Chase Avenue
    { P2 q[4] = {S2, W9, Y, S3}; chase_add(rd, PV_WALK, 4, q); }                                              // along its south-west side
    { P2 q[4] = {W9, Y, p2(hS - WK, eH), p2(hS, eH)}; chase_add(rd, PV_WALK, 4, q); }                         // round into Hayes Avenue, its south side
    { P2 q[3] = {Q, p2_meet(bSW, d2, p2(0, eH), along), p2(hN, eH)}; chase_add(rd, PV_WALK, 3, q); }          // the point between Hayes Avenue and Chase Avenue
    // no pole of the overhead in the streets beyond the mouths
    { P2 q[4] = {p2_add(Ps, n1, -0.6), p2_add(Pn, n1, 0.6), p2_add(p2_add(Pn, n1, 0.6), d1, 30), p2_add(p2_add(Ps, n1, -0.6), d1, 30)}; chase_add(rd, PV_CLEAR, 4, q); }
    { P2 q[4] = {p2_add(W5, n2, -0.6), p2_add(W4, n2, 0.6), p2_add(p2_add(W4, n2, 0.6), d2, 30), p2_add(p2_add(W5, n2, -0.6), d2, 30)}; chase_add(rd, PV_CLEAR, 4, q); }
    { P2 q[4] = {g(gS - 0.6, LH), g(gN + 0.6, LH), g(gN + 0.6, LH + 30), g(gS - 0.6, LH + 30)}; chase_add(rd, PV_CLEAR, 4, q); }
    { P2 q[4] = {p2(hS - 0.6, eH), p2(hN + 0.6, eH), p2(hN + 0.6, eH - 30), p2(hS - 0.6, eH - 30)}; chase_add(rd, PV_CLEAR, 4, q); }
    CHASE_A = s0 + Z0; CHASE_B = s0 + Z1;
    PZONE[3] = PaveZone{CHASE_A, CHASE_B, (int)(s0 / SECTION_LEN)};
    // The signal's four posts. The map has the junction where Chase Avenue meets Hayes Avenue west of the tracks, and posts
    // at the corners of a box about that point stood one in 5th Street's roadway beside the southbound track and one in
    // Hayes Avenue's. They stand on the walks: at Chase Avenue's two sides west of 5th Street (as they were), on 5th
    // Street's east walk between the two streets, and on the point between Hayes Avenue and Chase Avenue.
    CHASE_JUNCTION = chase_at(rd, c2);
    CHASE_SIGNAL[0] = chase_at(rd, p2_add(p2_add(W3, d2, 3.5), n2, 1.2)); CHASE_SIGNAL[3] = chase_at(rd, p2_add(p2_add(W9, d2, -3.0), n2, -1.2));
    CHASE_SIGNAL[1] = chase_at(rd, p2(SEn.u + 2.0, E + 1.35)); CHASE_SIGNAL[2] = chase_at(rd, p2(hN + 0.55, eH + 0.45));
}
// 5th Street's kerbs, walks and standing cars give way to the place between its two ends
static bool chase_street_gap(const RouteData& rd, double& a, double& b) { pave_init(rd); a = CHASE_A; b = CHASE_B; return CHASE_ON; }
static void pave_init(const RouteData& rd) {
    if (PAVE_GEN == LINE_GEN) return;
    PAVE_GEN = LINE_GEN; NPAVE = 0; NPPORT = 0; CHASE_ON = false;
    for (int k = 0; k < PAVE_ZONES; k++) { PZONE[k].first = PZONE[k].last = 0; PZONE[k].sec = -1; }
    const double sa = ROUTE_STREET0 + STREET_LINK_A, sb = ROUTE_STREET0 + STREET_LINK_B;
    if (LINE != LINE_MAIN || route_length(rd) < sb + 100) return;
    Frame fa = route_frame(rd, sa), fb = route_frame(rd, sb);
    // 5th Street and Madison Street: the roadway straight on from the street the track lies in, across Madison Street and
    // 27 m beyond it; the tracks leave over its west kerb and walk north of Madison Street
    {   const double xc = fa.p.x + fa.r.x * lat_street(rd, sa), zs = fa.p.z, zm = -110898.8, zn = -110930.0, hw = 7.3, wk = 2.7;
        pave_rect(PV_BRICK, 0, xc - hw, xc + hw, zn, zs);
        pave_rect(PV_WALK, 0, xc + hw, xc + hw + wk, zm + 4.5, zs); pave_rect(PV_WALK, 0, xc + hw, xc + hw + wk, zn, zm - 4.5);
        pave_rect(PV_WALK, 0, xc - hw - wk, xc - hw, zm + 4.5, zs); pave_rect(PV_WALK, 0, xc - hw - wk, xc - hw, zn, zm - 4.5);
        pave_portal(rd, 0, xc - hw, zn, xc + hw, zn); pave_portal(rd, 0, xc + hw, zm - 4.5, xc + hw, zm + 4.5); pave_portal(rd, 0, xc - hw, zm - 4.5, xc - hw, zm + 4.5);
        pave_rect(PV_CLEAR, 0, xc - 34, xc + 34, zm - 4.5, zm + 4.5); pave_rect(PV_CLEAR, 0, xc - hw - 0.6, xc + hw + 0.6, zn - 45, zn);
        PZONE[0] = PaveZone{sa, sa + 66, (int)((sa + 33) / SECTION_LEN)};
    }
    // the alley, from the back of 6th Street's walk to the back of 5th Street's
    {   Frame f6 = route_frame(rd, sb); const double xw = f6.p.x + f6.r.x * lat_street(rd, sb) + 7.8 + 3.6, xe = fa.p.x + fa.r.x * lat_street(rd, sa) - 7.3 - 2.9;
        pave_rect(PV_ALLEY, 1, xw, xe, -110957.8, -110953.2);
        PZONE[1] = PaveZone{ROUTE_STREET0 + 2336, ROUTE_STREET0 + 2358, (int)((ROUTE_STREET0 + 2347) / SECTION_LEN)};
    }
    // 6th Street and Scott Street: 6th Street's roadway from 20 m south of Scott Street to where the track is straight
    // in it; Scott Street's east of it, which the tracks cross on the slant, coming in over its south walk; and the corner
    // north-east of the two cut back along the northbound track
    {   const double xc = fb.p.x + fb.r.x * lat_street(rd, sb), zn = fb.p.z, zs = -110992.0, zc = -111012.5, hs = 6.5, zw = -111011.2, hw = 7.8, wk = 2.7, xe = -20246.0;
        pave_rect(PV_ASPHALT, 2, xc - hw, xc + hw, zn, zc + hs); pave_rect(PV_MAIN, 2, xc - hw, xc + hw, zc + hs, zs);      // (south of Scott Street, where no track lies in it, 6th Street is surfaced as it is beyond)
        pave_rect(PV_SIDE, 2, xc + hw, xe, zc - hs, zc + hs);
        { double q[6] = {xc + hw, -111034.0, xc + hw, zc - hs, -20261.0, zc - hs}; pave_add(PV_ASPHALT, 2, 3, q); }
        pave_rect(PV_WALK, 2, xc + hw, xc + hw + wk, zc + hs, zs);                          // 6th Street's east walk south of Scott Street, and the corner
        pave_rect(PV_WALK, 2, xc + hw + wk, xe, zc + hs, zc + hs + wk);                     // Scott Street's south walk: the tracks cross it
        pave_rect(PV_WALK, 2, -20261.0, xe, zc - hs - wk, zc - hs);                         // its north walk, east of the corner cut back
        { double q[8] = {xc + hw, -111034.0, -20261.0, zc - hs, -20261.0, zc - hs - wk, xc + hw + wk, -111034.0}; pave_add(PV_WALK, 2, 4, q); }      // along the cut
        pave_rect(PV_WALK, 2, xc + hw, xc + hw + wk, zn, -111034.0);
        pave_rect(PV_WALK, 2, xc - hw - wk, xc - hw, zn, zw - 4.5); pave_rect(PV_WALK, 2, xc - hw - wk, xc - hw, zw + 4.5, zs);
        pave_portal(rd, 2, xc - hw, zs, xc + hw, zs); pave_portal(rd, 2, xe, zc - hs, xe, zc + hs); pave_portal(rd, 2, xc - hw, zw - 4.5, xc - hw, zw + 4.5);
        pave_rect(PV_CLEAR, 2, xe, xe + 30, zc - hs, zc + hs); pave_rect(PV_CLEAR, 2, xc - hw - 34, xc - hw, zw - 4.5, zw + 4.5);
        pave_rect(PV_CLEAR, 2, xc - hw - 0.6, xc + hw + 0.6, zs, zs + 45);
        PZONE[2] = PaveZone{sb - 70, sb, (int)((sb - 35) / SECTION_LEN)};
    }
    pave_chase(rd);
    for (int k = 0; k < PAVE_ZONES; k++) { PaveZone& Z = PZONE[k]; Z.first = NPAVE; Z.last = 0; Z.x0 = Z.z0 = 1e30; Z.x1 = Z.z1 = -1e30; }
    for (int i = 0; i < NPAVE; i++) {                                       // (each place's pieces are added together)
        PaveZone& Z = PZONE[PAVE[i].zone]; Z.first = m_min(Z.first, i); Z.last = m_max(Z.last, i + 1);
        Z.x0 = m_min(Z.x0, PAVE[i].x0); Z.x1 = m_max(Z.x1, PAVE[i].x1); Z.z0 = m_min(Z.z0, PAVE[i].z0); Z.z1 = m_max(Z.z1, PAVE[i].z1);
    }
}
// how far (x, z) lies outside a piece (0 or less: inside it)
static double pave_out(const PavePiece& q, double x, double z) {
    double worst = -1e30;
    for (int i = 0; i < q.n; i++) {
        int j = (i + 1) % q.n; double ex = q.x[j] - q.x[i], ez = q.z[j] - q.z[i], l = m_sqrt(ex * ex + ez * ez);
        if (l < 1e-9) continue;
        worst = m_max(worst, ((z - q.z[i]) * ex - (x - q.x[i]) * ez) / l * -1.0);      // (the inside is on the right of each edge)
    }
    return worst;
}
// (a street that comes in laps half a metre onto the roadway it meets: cut off where its middle line is that far in)
static bool pave_cut_at(const RouteData& rd, double x, double z) {
    pave_init(rd);
    const int zm = NPAVE ? pave_near(x, z, 0) : 0;
    if (!zm) return false;
    bool in = false;
    for (int i = 0; i < NPAVE && !in; i++) { const PavePiece& q = PAVE[i]; in = (zm >> q.zone & 1) && q.kind <= PV_MAIN && x >= q.x0 && x <= q.x1 && z >= q.z0 && z <= q.z1 && pave_out(q, x, z) <= 0; }
    if (!in) return false;
    for (int i = 0; i < NPPORT; i++) if ((zm >> PPORT[i].zone & 1) && seg_dist(x, z, PPORT[i].ax, PPORT[i].az, PPORT[i].bx, PPORT[i].bz) < 0.5) return false;
    return true;
}
// the level a street is brought to where it comes into one of these places, and how fully (0: not near one)
static double pave_road_level(const RouteData& rd, double x, double z, double& k, int only) {      // (only: one place's mouths; -1 any)
    pave_init(rd); k = 0; double lev = 0;
    const int zm = NPAVE ? pave_near(x, z, 40) & (only < 0 ? ~0 : 1 << only) : 0;
    if (!zm) return 0;
    for (int i = 0; i < NPPORT; i++) {
        if (!(zm >> PPORT[i].zone & 1)) continue;
        double d = seg_dist(x, z, PPORT[i].ax, PPORT[i].az, PPORT[i].bx, PPORT[i].bz), u = m_clamp((d - 5.0) / X_RAMP, 0, 1), kk = 1 - u * u * (3 - 2 * u);
        if (kk > k) { k = kk; lev = PPORT[i].level + 0.012; }
    }
    return lev;
}
// how far outside their roadways and walks (0 on them; 1e9 nowhere near)
static double pave_dist(const RouteData& rd, double x, double z) {
    pave_init(rd);
    const int zm = NPAVE ? pave_near(x, z, 60) : 0;
    if (!zm) return 1e9;
    double best = 1e9;
    for (int i = 0; i < NPAVE; i++) {
        const PavePiece& q = PAVE[i];
        if (q.kind > PV_WALK || !(zm >> q.zone & 1)) continue;
        double dx = m_max(m_max(q.x0 - x, x - q.x1), 0.0), dz = m_max(m_max(q.z0 - z, z - q.z1), 0.0);
        if (dx * dx + dz * dz > best * best) continue;
        double o = pave_out(q, x, z);
        if (o <= 0) return 0;
        best = m_min(best, m_max(o, m_sqrt(dx * dx + dz * dz)));
    }
    return best;
}
// may a pole of the overhead not stand here: on a roadway, an apron, the alley, or in the mouth of a street
static bool pave_blocked(const RouteData& rd, double x, double z) {
    pave_init(rd);
    const int zm = NPAVE ? pave_near(x, z, 0.5) : 0;
    if (!zm) return false;
    for (int i = 0; i < NPAVE; i++) { const PavePiece& q = PAVE[i]; if ((zm >> q.zone & 1) && q.kind != PV_WALK && x >= q.x0 - 0.5 && x <= q.x1 + 0.5 && z >= q.z0 - 0.5 && z <= q.z1 + 0.5 && pave_out(q, x, z) <= 0.5) return true; }
    return false;
}
// A support of the overhead has a pole either side, 3.6 m out from the outer tracks, each set farther out, a metre at a
// time, while it would stand in a roadway, the alley or a street's mouth (clearLat, where the supports are drawn). No support
// stands where a pole would still be in one 18 m out, as where the line square across the track runs down a cross street:
// lo and hi are the nearest places before and beyond s (within 30 m) where one can stand.
static bool pave_pole_ok(const RouteData& rd, double s) {
    Frame f = route_frame(rd, s);
    for (int side = 0; side < 2; side++) {
        double lat = side ? route_left(rd, s) - 3.6 : 3.6; bool ok = false;
        for (int st = 0; st < 18 && !ok; st++) { V3 q = f.p + f.r * lat; ok = !pave_blocked(rd, q.x, q.z); lat += side ? -1.0 : 1.0; }
        if (!ok) return false;
    }
    return true;
}
static bool pave_nosupport(const RouteData& rd, double s, double& lo, double& hi) {
    pave_init(rd);
    if (!NPAVE || s < PZONE[0].s0 - 40 || s > PZONE[2].s1 + 40 || pave_pole_ok(rd, s)) return false;
    lo = s - 30; hi = s + 30;
    for (double d = 1; d <= 30; d += 1) if (pave_pole_ok(rd, s - d)) { lo = s - d; break; }
    for (double d = 1; d <= 30; d += 1) if (pave_pole_ok(rd, s + d)) { hi = s + d; break; }
    return true;
}
struct PaveCtx { MeshBuilder* mb; const World* w; const RouteData* rd; const Xing* X; const PavePiece* pc; V3 anchor; };
static double pave_y(const PaveCtx& c, double x, double z) {
    XAt a = xing_at(*c.X, x, z); const PavePiece& q = *c.pc; double base = a.T - 0.015;
    if (q.kind != PV_ALLEY) {                                               // at a street's mouth: its one level (but the rails' own beside a track)
        double ut = m_clamp((a.d - 3.4) / 2.0, 0, 1), wt = ut * ut * (3 - 2 * ut);
        for (int i = 0; i < NPPORT && wt > 0; i++) {
            if (PPORT[i].zone != q.zone) continue;
            double d = seg_dist(x, z, PPORT[i].ax, PPORT[i].az, PPORT[i].bx, PPORT[i].bz), u = m_clamp((d - 2.0) / 2.5, 0, 1), wp = 1 - u * u * (3 - 2 * u);
            base += (PPORT[i].level - base) * wp * wt;
        }
    }
    if (q.kind == PV_WALK) {                                                // dropped to the roadway where a track comes through
        double u = m_clamp((a.d - (X_HALF + 0.3)) / 1.2, 0, 1), h = 0.15 * u * u * (3 - 2 * u);
        // (5th Street and Chase Avenue: and eased down, over 2 m, to the plain walk of the street that runs on, where the
        // place ends across a street: the plain walks lie a centimetre over their roadways, and a walk a kerb's height up
        // ended there in a step)
        for (int i = 0; i < NPPORT && q.zone == 3; i++) {
            const PavePortal& P = PPORT[i]; if (P.zone != 3) continue;
            double dx = P.bx - P.ax, dz = P.bz - P.az, l = m_sqrt(dx * dx + dz * dz); if (l < 1e-6) continue;
            dx *= 3.7 / l; dz *= 3.7 / l;                                   // (the line of the mouth carried on across the walks either side)
            double d = seg_dist(x, z, P.ax - dx, P.az - dz, P.bx + dx, P.bz + dz), v = m_clamp((d - 0.25) / 2.0, 0, 1);
            h = m_min(h, 0.012 + (0.15 - 0.012) * v * v * (3 - 2 * v));
        }
        return base + h;
    }
    if (q.kind == PV_ALLEY) { double u = m_clamp((a.d - X_HALF) / 12.0, 0, 1), k = 1 - u * u * (3 - 2 * u); return (world_road_ground(*c.w, x, z) + 0.10) * (1 - k) + base * k; }
    return base;
}
static void pave_emit(const PaveCtx& c, const XV* P, int n, bool floor, Col col) {
    if (n < 3) return;
    u32 v0 = 0;
    for (int i = 0; i < n; i++) {
        double h = hash2((int)m_floor(P[i].x * 2.0), (int)m_floor(P[i].z * 2.0));
        u32 v = c.mb->vert(V3{P[i].x, pave_y(c, P[i].x, P[i].z) - (floor ? 0.045 : 0), P[i].z} - c.anchor, V3{0, 1, 0}, floor || c.pc->port >= 0 ? col : scale(col, 0.98 + 0.04 * h));      // (a street's mouth in its street's own surface: of one colour, as the street is)
        if (!i) v0 = v;
    }
    for (int i = 1; i + 1 < n; i++) c.mb->tri(v0, v0 + (u32)i, v0 + (u32)i + 1);
}
// cut along each track's rails in turn: the surface either side, the slot for the head left open, the flangeway's floor
static void pave_split(const PaveCtx& c, const XV* P, int n, int ci, Col col) {
    if (n < 3) return;
    if (ci >= c.X->nchain) { pave_emit(c, P, n, false, col); return; }
    auto f = [&](double x, double z) { return xing_f(*c.X, ci, x, z); };
    double lo = 1e9, hi = -1e9;
    for (int i = 0; i < n; i++) { double v = f(P[i].x, P[i].z); lo = m_min(lo, v); hi = m_max(hi, v); }
    const double R1 = X_GAUGE + X_HEAD, F0 = X_GAUGE - X_FLANGE; const Col groove = rgb(0.15, 0.13, 0.11);
    if (lo > R1 || hi < -R1) { pave_split(c, P, n, ci + 1, col); return; }
    XV a[28], b[28]; int na, nb;
    na = xclip(P, n, a, f, -R1, true); pave_split(c, a, na, ci + 1, col);
    na = xclip(P, n, a, f, -X_GAUGE, false); nb = xclip(a, na, b, f, -F0, true); pave_emit(c, b, nb, true, groove);
    na = xclip(P, n, a, f, -F0, false); nb = xclip(a, na, b, f, F0, true); pave_split(c, b, nb, ci + 1, col);
    na = xclip(P, n, a, f, F0, false); nb = xclip(a, na, b, f, X_GAUGE, true); pave_emit(c, b, nb, true, groove);
    na = xclip(P, n, a, f, R1, false); pave_split(c, a, na, ci + 1, col);
}
// the two tracks about a stretch of the line, a point every metre: our track, the other, and (mid) the line midway between
static void pave_gather(const RouteData& rd, Xing& X, Xing& mid, double s0, double s1) {
    X.seg.n = 0; X.nchain = 2; X.id[0] = 0; X.id[1] = 1; mid.seg.n = 0; mid.nchain = 1; mid.id[0] = 0;
    V3 prev[3] = {}; bool have = false;
    for (double q = s0; q <= s1 + 0.01; q += 1.0) {
        Frame f = route_frame(rd, q); double sbl = route_southbound(rd, q);
        V3 pt[3] = {f.p, f.p + f.r * sbl, f.p + f.r * (sbl * 0.5)};
        if (have) for (int k = 0; k < 3; k++) (k < 2 ? X : mid).seg.push(XSeg{(float)prev[k].x, (float)prev[k].z, (float)prev[k].y, (float)pt[k].x, (float)pt[k].z, (float)pt[k].y, k < 2 ? k : 0});
        for (int k = 0; k < 3; k++) prev[k] = pt[k];
        have = true;
    }
}
static void build_paved_places(MeshBuilder& mb, const World& w, int idx, V3 anchor) {
    const RouteData& rd = *w.route;
    pave_init(rd);
    if (!NPAVE) return;
    static Xing X, XM, NX, NM;                                             // (the tracks and the line midway between them; and what of them matters to the square in hand)
    const Col brick = snowed(rgb(0.42, 0.27, 0.22), 0.32), asphalt = snowed(rgb(0.31, 0.31, 0.32), 0.32), slab = snowed(rgb(0.60, 0.59, 0.56), 0.32);
    const Col walk = snowed(rgb(0.62, 0.61, 0.58), 0.6), kerbc = rgb(0.70, 0.69, 0.66), alley = snowed(rgb(0.58, 0.57, 0.54), 0.5);
    const Col side = snowed(rgb(0.385, 0.385, 0.385), 0.32), mainc = snowed(rgb(0.49, 0.48, 0.46), 0.32);      // (as build_roads colours a side street and a main one)
    for (int zi = 0; zi < PAVE_ZONES; zi++) {
        if (PZONE[zi].sec != idx || PZONE[zi].last <= PZONE[zi].first) continue;
        pave_gather(rd, X, XM, PZONE[zi].s0 - 45, PZONE[zi].s1 + 45);
        for (int pi = 0; pi < NPAVE; pi++) {
            const PavePiece& q = PAVE[pi];
            if (q.zone != zi || q.kind == PV_CLEAR) continue;
            PaveCtx c = {&mb, &w, &rd, &X, &q, anchor};
            Col col = q.kind == PV_BRICK ? brick : q.kind == PV_WALK ? walk : q.kind == PV_ALLEY ? alley : q.kind == PV_SIDE ? side : q.kind == PV_MAIN ? mainc : asphalt;
            // a street's mouth in that street's own surface: the colour build_roads gives the street whose middle line
            // passes through the middle of the line the place ends on there
            if (q.port >= 0 && q.port < NPPORT) {
                const SceneData& sc = *w.scene; const PavePortal& P = PPORT[q.port]; const double mx = (P.ax + P.bx) / 2, mz = (P.az + P.bz) / 2; bool found = false;
                for (int k = idx - 1; k <= idx + 1 && !found; k++) {
                    if (k < 0 || k >= sc.nsec) continue;
                    for (int r = sc.roadSec[k]; r < sc.roadSec[k + 1] && !found; r++) {
                        const SceneRoad& road = sc.roads[r];
                        if (road.kind > 3 || (road.flags & (ROAD_WITH_TRACK | ROAD_BRIDGE | ROAD_TUNNEL))) continue;
                        const float* pp = sc.rpts + road.first * 2;
                        for (int i = 0; i + 1 < road.n && !found; i++) found = seg_dist(mx, mz, pp[i * 2], pp[i * 2 + 1], pp[i * 2 + 2], pp[i * 2 + 3]) < 1.0;
                        if (!found) continue;
                        const double h = hash2(r, 5);
                        Col c = road.kind <= 1 ? rgb(0.47 + 0.04 * h, 0.46 + 0.04 * h, 0.44 + 0.04 * h) : rgb(0.36 + 0.05 * h, 0.36 + 0.05 * h, 0.36 + 0.05 * h);
                        if (road.flags & ROAD_BRICK) c = rgb(0.42, 0.27, 0.22);
                        col = snowed(c, 0.32, h);
                    }
                }
            }
            const double CELL = 2.5;
            for (double cz = m_floor(q.z0 / CELL) * CELL; cz < q.z1; cz += CELL)
                for (double cx = m_floor(q.x0 / CELL) * CELL; cx < q.x1; cx += CELL) {
                    // the piece within this square of the ground
                    XV a[28], b[28]; int n = q.n;
                    for (int i = 0; i < n; i++) a[i] = XV{q.x[i], q.z[i], 0};
                    for (int side = 0; side < 4 && n >= 3; side++) {
                        const double lim = side == 0 ? cx : side == 1 ? cx + CELL : side == 2 ? cz : cz + CELL; const bool isx = side < 2, lower = !(side & 1);
                        int m = 0;
                        for (int i = 0; i < n; i++) {
                            const XV& u = a[i]; const XV& v = a[(i + 1) % n];
                            double du = (isx ? u.x : u.z) - lim, dv = (isx ? v.x : v.z) - lim; if (!lower) { du = -du; dv = -dv; }
                            if (du >= 0) b[m++] = u;
                            if ((du >= 0) != (dv >= 0)) { double t = du / (du - dv); b[m++] = XV{u.x + (v.x - u.x) * t, u.z + (v.z - u.z) * t, 0}; }
                        }
                        n = m; for (int i = 0; i < n; i++) a[i] = b[i];
                    }
                    if (n < 3) continue;
                    xing_near(X, cx + CELL / 2, cz + CELL / 2, CELL * 0.7072, NX); c.X = &NX;
                    if (q.kind == PV_ASPHALT || q.kind == PV_SIDE) {            // 6th Street and Scott Street: the tracks in their concrete strip, asphalt outside it
                        xing_near(XM, cx + CELL / 2, cz + CELL / 2, CELL * 0.7072, NM); auto fm = [&](double x, double z) { return xing_f(NM, 0, x, z); };
                        const double strip = TRACK_SPACING / 2 + 1.45;
                        int nb = xclip(a, n, b, fm, -strip, true); pave_split(c, b, nb, 0, col);
                        XV e[28]; nb = xclip(a, n, b, fm, -strip, false); int ne = xclip(b, nb, e, fm, strip, true); pave_split(c, e, ne, 0, slab);
                        nb = xclip(a, n, b, fm, strip, false); pave_split(c, b, nb, 0, col);
                    } else pave_split(c, a, n, 0, col);
                }
            c.X = &X;
            // its edges: a walk's kerb face and back, an alley's and an apron's sides, down into the ground (so nothing
            // shows under an edge that lies across the tracks' bed)
            if (q.kind <= PV_MAIN) continue;
            const Col sidec = q.kind == PV_WALK ? kerbc : scale(col, 0.85);
            for (int i = 0; i < q.n; i++) {
                int j = (i + 1) % q.n; double len = m_sqrt((q.x[j] - q.x[i]) * (q.x[j] - q.x[i]) + (q.z[j] - q.z[i]) * (q.z[j] - q.z[i])); int m = (int)(len / 1.25) + 1;
                for (int k = 0; k < m; k++) {
                    double xa = q.x[i] + (q.x[j] - q.x[i]) * k / m, za = q.z[i] + (q.z[j] - q.z[i]) * k / m, xb = q.x[i] + (q.x[j] - q.x[i]) * (k + 1) / m, zb = q.z[i] + (q.z[j] - q.z[i]) * (k + 1) / m;
                    V3 ta = V3{xa, pave_y(c, xa, za), za} - anchor, tb = V3{xb, pave_y(c, xb, zb), zb} - anchor; const V3 dn = {0, -0.42, 0};
                    Col fc = sidec; bool flip = false;
                    if (zi == 3 && q.kind == PV_WALK && len > 1e-6) {
                        // (5th Street and Chase Avenue) What a walk's edge faces, 35 cm out from it: another walk of the place
                        // (no face: the two are one walk), a roadway (the kerb's face), or the ground: the back of the walk, or
                        // its end across a street that runs on, in the colour of the land there, as a plain walk's edge is
                        double ox = -(q.z[j] - q.z[i]) / len, oz = (q.x[j] - q.x[i]) / len, mx = (xa + xb) / 2, mz = (za + zb) / 2;
                        if (pave_out(q, mx + ox * 0.35, mz + oz * 0.35) <= 0) { ox = -ox; oz = -oz; flip = true; }       // (and the face is wound to be lit from outside, as the kerbs of the street beside it are)
                        const double px = mx + ox * 0.35, pz = mz + oz * 0.35; bool inWalk = false, inRoad = false;
                        for (int o = PZONE[zi].first; o < PZONE[zi].last && !inWalk; o++) {
                            const PavePiece& u = PAVE[o]; if (o == pi || u.kind > PV_WALK || pave_out(u, px, pz) > 0.02) continue;
                            if (u.kind == PV_WALK) inWalk = true; else inRoad = true;
                        }
                        if (inWalk) continue;
                        double ps, pl; route_locate(rd, px, pz, ps, pl); const StreetRun* sr = street_run(ps);
                        if (sr && m_abs(pl - lat_street(rd, ps)) < sr->half + 0.05) inRoad = true;
                        if (!inRoad) fc = ground_colour(px, pz, ps, 0.5, 0.5, 0.25);
                    }
                    if (flip) mb.quad(tb + dn, ta + dn, ta, tb, fc); else mb.quad(ta + dn, tb + dn, tb, ta, fc);
                }
            }
        }
    }
}
static Vec<double> RP_LAT, RP_TS, RP_ABOVE;      // each point of the street last asked for: how far out from our track, where along it, and how far it stands above the lowest ground across its width
// Is a point of a street on a track's bed: within a metre of where a crossing would be level with the rails, the street
// near the rails' height, and the line not on a bridge there? A street is not drawn there unless it is a level crossing:
// a road laid along the old roadbed since (it lay over or under the track for as far as it ran there), or one that
// meets the line where the two are not on the level and no bridge is drawn.
static bool on_trackbed(const RouteData& rd, double s, double lat, double y) {
    if (s < LINE_GROUND || s > ROUTE_STREET0 - 40 || in_line_street(s, 40) || route_bridge_weight(rd, s, 8) > 0) return false;
    double d = m_abs(lat);
    for (int k = 0; k < ROUTE_TRACKS; k++) { double x = route_track(rd, s, k); if (x < TRACK_ABSENT) d = m_min(d, m_abs(lat - x)); }
    return d < X_HALF + 1.0 && m_abs(route_frame(rd, s).p.y - y) < 2.5;
}
const double ROAD_WIDE = 17.5;       // a street wider than this spans most of a cell of the ground's net, whose surface came up through it here and there (Ogden Avenue, 24 m, is the only one)
static double dug_crossing(double x, double z, double y);
static bool road_points_make(const World& w, const SceneRoad& road, Vec<V3>& pts, Vec<double>& drop, bool& bridge, bool& overTrack, Vec<XRun>* runs, Vec<double>* rawOut) {
    const RouteData& rd = *w.route; Undug land;
    const float* q = w.scene->rpts + road.first * 2;
    pts.n = 0; drop.n = 0;
    Vec<double>& LAT = RP_LAT; Vec<double>& TS = RP_TS; static Vec<double> RAW; LAT.n = 0; TS.n = 0; RAW.n = 0; RP_ABOVE.n = 0;
    if (runs) runs->n = 0;
    if (rawOut) rawOut->n = 0;
    for (int i = 0; i + 1 < road.n; i++) {
        double ax = q[i * 2], az = q[i * 2 + 1], bx = q[i * 2 + 2], bz = q[i * 2 + 3];
        double len = m_sqrt((bx - ax) * (bx - ax) + (bz - az) * (bz - az));
        int n = (int)(len / 5) + 1;
        for (int k = i ? 1 : 0; k <= n; k++) pts.push(V3{ax + (bx - ax) * k / n, 0, az + (bz - az) * k / n});
    }
    if (pts.n < 2) return false;
    V3 mid = pts[pts.n / 2];
    bridge = road.flags & ROAD_BRIDGE; overTrack = near_over(w, mid.x, mid.z, 80);
    for (int i = 0; i < pts.n && !overTrack; i += 2) overTrack = near_over(w, pts[i].x, pts[i].z, 25);     // a long street: wherever it passes over
    if (overTrack && road.kind <= 3)                    // a point exactly where each bridge's deck ends: its abutment's face, or the rim of the cut
        for (int o = 0; o < w.scene->novers && o < MAX_OVERS; o++) {
            V3 c0 = route_frame(rd, w.scene->overs[o].s).p;
            if ((mid.x - c0.x) * (mid.x - c0.x) + (mid.z - c0.z) * (mid.z - c0.z) > 400.0 * 400.0) continue;
            const OverGeo& g = over_geo(w, o);
            for (int e = 0; e < 2; e++)
                for (int i = 0; i + 1 < pts.n; i++) {
                    double ta = over_t(g, pts[i]) - g.tEnd[e], tb = over_t(g, pts[i + 1]) - g.tEnd[e];
                    if ((ta < 0) == (tb < 0) || m_abs(ta - tb) < 1e-6) continue;
                    V3 x = pts[i] + (pts[i + 1] - pts[i]) * (ta / (ta - tb));
                    if (m_abs((x.x - g.c.x) * g.u.z - (x.z - g.c.z) * g.u.x) > OVER_ACROSS) continue;
                    if (m_abs(ta) < 0.05 || m_abs(tb) < 0.05) { (m_abs(ta) < m_abs(tb) ? pts[i] : pts[i + 1]) = x; break; }
                    pts.push(x); for (int k = pts.n - 1; k > i + 1; k--) pts[k] = pts[k - 1]; pts[i + 1] = x;
                    break;
                }
        }
    for (int i = 0; i < pts.n; i++) pts[i].y = m_max(world_ground(rd, pts[i].x, pts[i].z), road.kind <= 3 ? gully_hold(w, pts[i].x, pts[i].z) : -1e9);
    if (road.kind >= ROAD_WATER) return true;
    if (bridge && !overTrack) {                         // any other bridge: straight from one end to the other
        const double h0 = m_max(pts[0].y, landing_hold(w, pts[0].x, pts[0].z)), h1 = m_max(pts[pts.n - 1].y, landing_hold(w, pts[pts.n - 1].x, pts[pts.n - 1].z));      // (each end where the street that meets it is held)
        for (int i = 0; i < pts.n; i++) { pts[i].y = h0 + (h1 - h0) * i / (pts.n - 1); drop.push(0.9); }
        return true;
    }
    for (int pass = 0; pass < 12; pass++) {             // even out the grade; ends stay put
        double prev = pts[0].y;
        for (int i = 1; i + 1 < pts.n; i++) { double cur = pts[i].y; pts[i].y = (prev + 2 * cur + pts[i + 1].y) / 4; prev = cur; }
    }
    for (int i = 0; i < pts.n; i++) {
        double g = world_ground(rd, pts[i].x, pts[i].z), ts, lat;
        // the ground is cut down to the street only near the track; further out the street must not sink below it
        route_locate(rd, pts[i].x, pts[i].z, ts, lat);
        double hold = ts < 0 || ts > strip_end(rd) ? 1 : m_clamp((m_abs(lat) - (route_bridge_weight(rd, ts, 8) > 0 ? 75 : 40)) / 20, 0, 1);
        if (g > pts[i].y) pts[i].y += (g - pts[i].y) * hold;
        if (road.width > ROAD_WIDE && road.kind <= 3) {         // on the highest ground across its width, not its middle's alone
            V3 t = pts[i < pts.n - 1 ? i + 1 : i] - pts[i > 0 ? i - 1 : i]; t.y = 0; const V3 o = normalize(cross(t, V3{0, 1, 0})) * (road.width / 2);
            for (int k = -4; k <= 4; k++) { const V3 e = pts[i] + o * (k / 4.0); pts[i].y = m_max(pts[i].y, pts[i].y + (world_ground(rd, e.x, e.z) - 0.03 - pts[i].y) * hold); }
        }
        if (road.kind <= 3) pts[i].y = dug_crossing(pts[i].x, pts[i].z, pts[i].y);
        LAT.push(lat); TS.push(ts); RAW.push(road_adjust(w, pts[i].x, pts[i].z, pts[i].y, false));
        pts[i].y = road_adjust(w, pts[i].x, pts[i].z, pts[i].y);
        if (road.kind <= 3) pts[i].y = m_max(pts[i].y, landing_hold(w, pts[i].x, pts[i].z));      // held up to a river bridge's landing
        if (road.kind <= 3) { double pk, pl = pave_road_level(rd, pts[i].x, pts[i].z, pk, -1); if (pk > 0) pts[i].y += (pl - (road.kind <= 1 ? 0.15 : 0.13) - pts[i].y) * pk; }      // Milwaukee: into a paved place where the tracks cross an intersection, at its mouth's level
        // how far the street stands above the lowest ground across its width
        V3 dd = pts[i < pts.n - 1 ? i + 1 : i] - pts[i > 0 ? i - 1 : i]; dd.y = 0;
        V3 across = normalize(cross(dd, V3{0, 1, 0}));
        Undug cut(false); double low = g, hw = road.width / 2 + (overTrack ? 1.8 : 0);      // (the ground as it is drawn: a cutting's sides under the street's edges too)
        // (beside a water body the ground as drawn lies lower than world_ground has it, a bank brought down to the water: the street keeps its
        // level, and stands that much higher above the ground for its banks)
        const bool byWater = water_close(pts[i].x, pts[i].z, hw + 62);
        for (int k = -2; k <= 2; k++) { V3 e = pts[i] + across * (hw * k / 2 + (k == 2 ? 1.5 : k == -2 ? -1.5 : 0)); low = m_min(low, (overTrack && road.kind <= 3 ? over_ground(w, e.x, e.z) : world_ground(rd, e.x, e.z)) - (byWater ? water_drop(rd, e.x, e.z) : 0)); }
        double above = pts[i].y - low;
        // over the track the deck is open from one end of the bridge to the other (the points set at its ends are the fill's, or the ground's)
        double td = 0; int od = overTrack && road.kind <= 3 ? over_deck_at(w, pts[i], &td) : -1;
        bool open = od >= 0 && td > OVER_GEO[od].tEnd[0] + 0.03 && td < OVER_GEO[od].tEnd[1] - 0.03;
        drop.push(open || (bridge && !overTrack) ? 0.9 : above > 0.3 ? above + 1.5 : 0);
        RP_ABOVE.push(above);
    }
    // where this street crosses the line on the level (see "level crossings" above): its middle line through the crossing
    if (!WORLD_NO_XING && !bridge && !overTrack && road.kind <= 3 && !(road.flags & (ROAD_TUNNEL | ROAD_WITH_TRACK))) {
        static Xing X; bool startDone = false, endDone = false;
        for (int i = 0; i + 1 < pts.n; i++) {
            double la = LAT[i], lb = LAT[i + 1];
            if (!((la <= 0 && lb > 0) || (la >= 0 && lb < 0)) || m_abs(la) > 40 || m_abs(lb) > 40 || m_abs(TS[i] - TS[i + 1]) > 80) continue;
            double t = la / (la - lb), sc = TS[i] + (TS[i + 1] - TS[i]) * t;
            if (sc < LINE_GROUND || sc > ROUTE_STREET0 - 40 || in_line_street(sc, 40)) continue;                  // the 'L' is on its structure; in Milwaukee's streets the track is part of the street
            Frame f = route_frame(rd, sc);
            V3 u = pts[i + 1] - pts[i]; u.y = 0; u = normalize(u);
            double ct = m_abs(dot(u, f.t));
            if (ct > X_ALONG) continue;                                                        // lying along the line, not across it
            V3 c = pts[i] + (pts[i + 1] - pts[i]) * t; c.y = f.p.y;
            int spot = -1;                                                                     // one of the places found on the level (crossings_scan)
            for (int k = 0; k < XSPOTS.n && spot < 0; k++) if (XSPOTS[k].road == (int)(&road - w.scene->roads) && m_abs(XSPOTS[k].s - sc) < 8 && (XSPOTS[k].cx - c.x) * (XSPOTS[k].cx - c.x) + (XSPOTS[k].cz - c.z) * (XSPOTS[k].cz - c.z) < 12 * 12) spot = k;
            if (spot < 0) continue;
            bool gated = false;
            for (int k = 0; k < w.scene->ncross; k++) if (m_abs(w.scene->cross[k].s - sc) < 40) gated = true;
            xing_gather(w, X, sc, c, xing_reach(road.width / 2, ct));
            const double thr = X_HALF + X_RAMP + 2 + road.width / 2 + X_WALKS;
            int j0 = i, j1 = i + 1;
            while (j0 > 0 && xing_at(X, pts[j0].x, pts[j0].z).d < thr) j0--;
            while (j1 < pts.n - 1 && xing_at(X, pts[j1].x, pts[j1].z).d < thr) j1++;
            const double lift = road.kind <= 1 ? 0.15 : 0.13;
            for (int j = j0; j <= j1; j++) { XAt a = xing_at(X, pts[j].x, pts[j].z); double k = xing_k(a.d); pts[j].y = (RAW[j] + lift) * (1 - k) + a.T * k - lift; drop[j] = 0; }
            if (runs) runs->push(XRun{j0, j1, sc, c, gated, ct, spot});
            if (j0 == 0) startDone = true;
            if (j1 == pts.n - 1) endDone = true;
            i = j1 - 1;
        }
        // (0.2.18) A piece that carries a crossing street on: the map breaks a street into pieces, and where one ends on the
        // crossing or within its approaches the next begins there. That next piece is part of the crossing too, from its end
        // out to where the approach ends. (It was drawn as ordinary street, and cut off where it lay on the tracks' bed:
        // a strip of the crossing's surface was missing beside the rails, or all of it where two pieces met on the track.)
        for (int end = 0; end < 2 && pts.n >= 2; end++) {
            if (end == 0 ? startDone : endDone) continue;
            const int e = end ? pts.n - 1 : 0, nb = end ? pts.n - 2 : 1;
            for (int k = 0; k < XSPOTS.n; k++) {
                const XSpot& xs = XSPOTS[k];
                if (xs.road == (int)(&road - w.scene->roads)) continue;
                double dx = pts[e].x - xs.cx, dz = pts[e].z - xs.cz;
                if (dx * dx + dz * dz > 70 * 70 || m_abs(TS[e] - (xs.s + LAT[e] * xs.slope)) > xs.half - 1.0) continue;      // not on that street's line
                V3 u = pts[nb] - pts[e]; u.y = 0; u = normalize(u);
                if (m_abs(u.x * xs.ux + u.z * xs.uz) < 0.85) continue;                                                     // nor going its way
                Frame f = route_frame(rd, xs.s); V3 c = {xs.cx, f.p.y, xs.cz};
                double ct = m_abs(xs.ux * f.t.x + xs.uz * f.t.z);
                xing_gather(w, X, xs.s, c, xing_reach(road.width / 2, ct));
                const double thr = X_HALF + X_RAMP + 2 + road.width / 2 + X_WALKS;
                if (xing_at(X, pts[e].x, pts[e].z).d >= thr) continue;                                                     // ends short of the approaches
                int j0 = e, j1 = e;
                if (end) { while (j0 > 0 && xing_at(X, pts[j0].x, pts[j0].z).d < thr) j0--; }
                else { while (j1 < pts.n - 1 && xing_at(X, pts[j1].x, pts[j1].z).d < thr) j1++; }
                bool taken = false;                                                                                        // (not into a stretch already made a crossing)
                if (runs) for (int q2 = 0; q2 < runs->n; q2++) if (j0 < (*runs)[q2].j1 && j1 > (*runs)[q2].j0) taken = true;
                if (taken || j1 <= j0) continue;
                bool gated = false;
                for (int q2 = 0; q2 < w.scene->ncross; q2++) if (m_abs(w.scene->cross[q2].s - xs.s) < 40) gated = true;
                const double lift = road.kind <= 1 ? 0.15 : 0.13;
                for (int j = j0; j <= j1; j++) { XAt a = xing_at(X, pts[j].x, pts[j].z); double kk = xing_k(a.d); pts[j].y = (RAW[j] + lift) * (1 - kk) + a.T * kk - lift; drop[j] = 0; }
                if (runs) runs->push(XRun{j0, j1, xs.s, c, gated, ct, k});
                break;
            }
        }
    }
    if (rawOut) for (int i = 0; i < RAW.n; i++) rawOut->push(RAW[i]);
    return true;
}
// What is made of a street is the same whoever asks, and each was asked for four times: by the three sections whose ground is
// cut down to it, and by the one that draws it. That was more than half of the time a section took to build, all of it in one
// frame of a run (0.2.94: brief freezes, one for every 200 m of line). So it is kept while the sections about it are being
// built (road_memo_window), and in a run the streets the next section will want are made beforehand, a few a frame
// (road_memo_ahead, world_update). A street outside the window is made as it is asked for, and not kept.
struct RoadMemo { int road; bool ok, bridge, over; Vec<V3> pts; Vec<double> drop, raw, lat, ts, above; Vec<XRun> runs; };
static Vec<RoadMemo*> RMEMO; static int* RMEMO_AT = nullptr; static int RMEMO_LO = 0, RMEMO_HI = -1, RMEMO_GEN = -1; static bool RMEMO_NOX = false; static const SceneData* RMEMO_FOR = nullptr;
static int RMEMO_ALL = -1;                       // the section every street of which is made ready
extern int WORLD_DID[3];
template <class T> static void vec_copy(Vec<T>& to, const Vec<T>& from) { to.n = 0; to.reserve(from.n); if (from.n) memcpy((void*)to.d, from.d, sizeof(T) * (usize)from.n); to.n = from.n; }
static void road_memo_drop(int k) {
    RoadMemo* m = RMEMO[k]; RMEMO_AT[m->road] = 0; RMEMO_ALL = -1;
    m->pts.release(); m->drop.release(); m->raw.release(); m->lat.release(); m->ts.release(); m->above.release(); m->runs.release(); el_free(m);
    RMEMO[k] = RMEMO[RMEMO.n - 1]; RMEMO.n--; if (k < RMEMO.n) RMEMO_AT[RMEMO[k]->road] = k + 1;
}
static void road_memo_window(const World& w, int idx) {      // the streets of section idx and two either side are to be kept, and no others
    const SceneData& sc = *w.scene; const int total = sc.roadSec[sc.nsec];
    if (RMEMO_FOR != w.scene || RMEMO_GEN != LINE_GEN || RMEMO_NOX != WORLD_NO_XING) {
        while (RMEMO.n) road_memo_drop(RMEMO.n - 1);
        if (RMEMO_AT) el_free(RMEMO_AT);
        RMEMO_AT = (int*)el_alloc(sizeof(int) * (usize)(total + 1)); memset((void*)RMEMO_AT, 0, sizeof(int) * (usize)(total + 1));
        RMEMO_FOR = w.scene; RMEMO_GEN = LINE_GEN; RMEMO_NOX = WORLD_NO_XING;
    }
    const int k0 = idx - 2 < 0 ? 0 : idx - 2 > sc.nsec ? sc.nsec : idx - 2, k1 = idx + 3 < 0 ? 0 : idx + 3 > sc.nsec ? sc.nsec : idx + 3;
    RMEMO_LO = sc.roadSec[k0]; RMEMO_HI = sc.roadSec[k1];
    for (int k = RMEMO.n - 1; k >= 0; k--) if (RMEMO[k]->road < RMEMO_LO || RMEMO[k]->road >= RMEMO_HI) road_memo_drop(k);
}
static const RoadMemo* road_memo(const World& w, int r) {
    if (RMEMO_FOR != w.scene || RMEMO_GEN != LINE_GEN || RMEMO_NOX != WORLD_NO_XING || r < RMEMO_LO || r >= RMEMO_HI) return nullptr;
    if (RMEMO_AT[r]) return RMEMO[RMEMO_AT[r] - 1];
    RoadMemo* m = (RoadMemo*)el_alloc(sizeof(RoadMemo)); memset((void*)m, 0, sizeof(RoadMemo)); m->road = r;
    m->ok = road_points_make(w, w.scene->roads[r], m->pts, m->drop, m->bridge, m->over, &m->runs, &m->raw);
    vec_copy(m->lat, RP_LAT); vec_copy(m->ts, RP_TS); vec_copy(m->above, RP_ABOVE);
    RMEMO.push(m); RMEMO_AT[r] = RMEMO.n;
    return m;
}
// how high a street's surface lies at a place on it (1e9: not known), whatever street is being drawn meanwhile
static double road_level(const World& w, int r, double x, double z) {
    static Vec<double> L0, T0, A0; const bool made = RMEMO_FOR == w.scene && RMEMO_GEN == LINE_GEN && r >= RMEMO_LO && r < RMEMO_HI && RMEMO_AT[r];
    if (!made) { vec_copy(L0, RP_LAT); vec_copy(T0, RP_TS); vec_copy(A0, RP_ABOVE); }
    const RoadMemo* m = road_memo(w, r);
    if (!made) { vec_copy(RP_LAT, L0); vec_copy(RP_TS, T0); vec_copy(RP_ABOVE, A0); }
    double best = 1e18, y = 1e9; if (m && m->ok) for (int i = 0; i < m->pts.n; i++) { const V3& q = m->pts[i]; const double d = (q.x - x) * (q.x - x) + (q.z - z) * (q.z - z); if (d < best) { best = d; y = q.y; } }
    return y;
}
static bool road_near(const SceneData& sc, const SceneRoad& road, double x, double z, double within);
static bool road_memo_ahead(const World& w, int idx) {       // a few more streets for section idx, which will be built next, some 60 points of them (false: it has them all)
    const SceneData& sc = *w.scene;
    if (idx < 0 || idx > sc.nsec) return false;
    road_memo_window(w, idx);
    if (RMEMO_ALL == idx) return false;
    const V3 mid = route_frame(*w.route, (idx + 0.5) * SECTION_LEN).p; int points = 0;
    for (int k = idx - 2; k <= idx + 2; k++) {
        if (k < 0 || k >= sc.nsec) continue;
        const bool far = k < idx - 1 || k > idx + 1;             // (of those filed two off, the ones gather_cuts takes: at the line's end every street beyond it is filed under the last section)
        for (int r = sc.roadSec[k]; r < sc.roadSec[k + 1]; r++) {
            if (RMEMO_AT[r] || sc.roads[r].kind >= ROAD_WATER || (far && !road_near(sc, sc.roads[r], mid.x, mid.z, SECTION_LEN / 2 + STRIP_HALF))) continue;
            WORLD_DID[0] = -3; WORLD_DID[1] = r; WORLD_DID[2] = sc.roads[r].n; points += road_memo(w, r)->pts.n; if (points >= 60) return true;
        }
    }
    RMEMO_ALL = idx;
    return points > 0;
}
static bool road_points(const World& w, const SceneRoad& road, Vec<V3>& pts, Vec<double>& drop, bool& bridge, bool& overTrack, Vec<XRun>* runs = nullptr, Vec<double>* rawOut = nullptr) {
    const RoadMemo* m = road_memo(w, (int)(&road - w.scene->roads));
    if (!m) return road_points_make(w, road, pts, drop, bridge, overTrack, runs, rawOut);
    vec_copy(pts, m->pts); vec_copy(drop, m->drop); vec_copy(RP_LAT, m->lat); vec_copy(RP_TS, m->ts); vec_copy(RP_ABOVE, m->above);
    if (runs) vec_copy(*runs, m->runs);
    if (rawOut) vec_copy(*rawOut, m->raw);
    if (m->ok) { bridge = m->bridge; overTrack = m->over; }
    return m->ok;
}
// where the streets run near a section, for cutting the ground down to them: RoadCut (further up)
const double EMBANK_DROP = 6.2;                      // a walled embankment's rails above the street (flag 2048 of a side track)
int world_bridge_crosses(const World& w, int road) { const SceneRoad& r = w.scene->roads[road]; return (over_water(w, r) ? 1 : 0) | (rails_under(w, r) > -1e8 ? 2 : 0); }
bool world_street_drawn(const World& w, int road, Vec<V3>& pts, bool& bridge, bool& overTrack) { static Vec<double> drop; return road_points(w, w.scene->roads[road], pts, drop, bridge, overTrack); }
// top of rail of one point of the other tracks: on steel as given; a yard track on the ground as
// it lies; otherwise as given but never in the ground; and beside the route, the route's height
static double branch_height(const RouteData& rd, const SceneRail& p) {
    if (p.kind & 4096) return p.y;                    // in an open cut, or in tunnel: as given, below the ground
    double gy = world_ground(rd, p.x, p.z) + 0.40, wj = ((p.kind >> 3) & 15) / 15.0;
    double base = (p.kind & 1) ? p.y : (p.kind & 4) ? gy : m_max((double)p.y, gy);
    return base + (p.y - base) * wj;
}
// (for checking the courses of the computer-run trains) the height at which the side track nearest a place is
// drawn, if one lies within 1.2 m of it: false if none
bool world_side_track_height(const RouteData& rd, double x, double z, double& y) {
    double best = 1.2 * 1.2; bool hit = false;
    for (int i = 0; i < NBRANCH_RAILS; i++) {
        const SceneRail& p = BRANCH_RAILS[i];
        if (p.next < 0 || m_abs(p.x - x) > 12 || m_abs(p.z - z) > 12 || !rail_here(i)) continue;
        const SceneRail& q = BRANCH_RAILS[p.next];
        double dx = q.x - p.x, dz = q.z - p.z, l2 = dx * dx + dz * dz, u = l2 > 1e-9 ? m_clamp(((x - p.x) * dx + (z - p.z) * dz) / l2, 0, 1) : 0;
        double ex = p.x + dx * u - x, ez = p.z + dz * u - z, d2 = ex * ex + ez * ez;
        if (d2 < best) { best = d2; hit = true; double a = branch_height(rd, p), b = branch_height(rd, q); y = a + (b - a) * u; }
    }
    return hit;
}
double world_side_rail_height(const RouteData& rd, int i) { return branch_height(rd, BRANCH_RAILS[i]); }
// does a side track that is drawn (a branch, a yard track, a siding) lie in the box about (x, z) that reaches hl along
// the level direction (tx, tz) and hw across it? (a station's stand-in car lot must not lie over one)
bool world_side_track_in(double x, double z, double tx, double tz, double hl, double hw) {
    for (int i = 0; i < NBRANCH_RAILS; i++) {
        const SceneRail& p = BRANCH_RAILS[i];
        if (p.next < 0 || m_abs(p.x - x) > hl + hw + 12 || m_abs(p.z - z) > hl + hw + 12 || !rail_here(i)) continue;
        const SceneRail& q = BRANCH_RAILS[p.next];
        for (int k = 0; k <= 4; k++) {
            const double ex = p.x + (q.x - p.x) * k / 4 - x, ez = p.z + (q.z - p.z) * k / 4 - z;
            if (m_abs(ex * tx + ez * tz) < hl && m_abs(ex * tz - ez * tx) < hw) return true;
        }
    }
    return false;
}
bool WORLD_XT_OLD = false;
// (not yet published) For the streets' traffic, the crossings' signs and the tools: the tracks as drawn that a line on the ground crosses (the middle line of a street, n points of it
// with the street's own level at each): ours, the route's others, and every side track that lies on the ground there (another railroad's, a siding, a yard's: not one on steel, hidden,
// or over or under the street by more than `level`). out, six figures each, in order along the line: how far along it from its first point, the rails' height there, how nearly the two
// run the same way (0 square across, 1 along), the track (0 ours, 1.. the route's others, 10 + its chain a side track), the side track's point its piece begins at (-1: one of the route's),
// that point's flags (src/scene.h; 0). Two found within 2 m of one another along the line are one track (a switch's two ways, a track the table has twice). Returns how many.
int world_tracks_across(const RouteData& rd, const V3* pts, int n, double level, double* out, int cap) {
    if (n < 2 || cap < 1) return 0;
    double x0 = 1e30, x1 = -1e30, z0 = 1e30, z1 = -1e30, s0 = 1e30, s1 = -1e30; int m = 0;
    for (int i = 0; i < n; i++) { x0 = m_min(x0, pts[i].x); x1 = m_max(x1, pts[i].x); z0 = m_min(z0, pts[i].z); z1 = m_max(z1, pts[i].z); double s, l; route_locate(rd, pts[i].x, pts[i].z, s, l); if (m_abs(l) < 400) { s0 = m_min(s0, s); s1 = m_max(s1, s); } }
    auto meet = [&](V3 A, V3 B, int id, int piece, int kind) {             // one piece of a track's middle line against each piece of the line
        const double dx = B.x - A.x, dz = B.z - A.z; double run = 0;
        if (m_max(A.x, B.x) < x0 || m_min(A.x, B.x) > x1 || m_max(A.z, B.z) < z0 || m_min(A.z, B.z) > z1) return;
        for (int i = 0; i + 1 < n; i++) {
            const V3 a = pts[i], b = pts[i + 1]; const double ex = b.x - a.x, ez = b.z - a.z, el = m_sqrt(ex * ex + ez * ez), den = ex * dz - ez * dx;
            if (el > 1e-6 && m_abs(den) > 1e-9) {
                const double u = ((A.x - a.x) * dz - (A.z - a.z) * dx) / den, v = ((A.x - a.x) * ez - (A.z - a.z) * ex) / den;
                if (u >= 0 && u < 1 && v >= 0 && v < 1 && m_abs(a.y + (b.y - a.y) * u - (A.y + (B.y - A.y) * v)) <= level) {
                    const double d = run + el * u; bool dup = false;
                    for (int k = 0; k < m && !dup; k++) dup = m_abs(out[k * 6] - d) < 2.0;
                    if (!dup && m < cap) { double* o = out + m++ * 6; o[0] = d; o[1] = A.y + (B.y - A.y) * v; o[2] = m_abs(ex * dx + ez * dz) / (el * m_max(m_sqrt(dx * dx + dz * dz), 1e-9)); o[3] = id; o[4] = piece; o[5] = kind; }
                }
            }
            run += el;
        }
    };
    if (s1 >= s0 && s1 - s0 < 2000) {
        const double end = route_length(rd);
        for (int k = -1; k < ROUTE_TRACKS; k++) {
            bool have = false; V3 prev = {0, 0, 0};
            for (double q = m_floor((s0 - 30) / 2.5) * 2.5; q <= s1 + 30; q += 2.5) {
                const double lat = k < 0 ? 0 : route_track(rd, q, k);
                if (q < 0 || q > end || lat >= TRACK_ABSENT) { have = false; continue; }
                const Frame f = route_frame(rd, q); const V3 pt = f.p + f.r * lat;
                if (have) meet(prev, pt, k + 1, -1, 0);
                prev = pt; have = true;
            }
        }
    }
    chains_init();
    for (int i = 0; i < NBRANCH_RAILS; i++) {
        const SceneRail& p = BRANCH_RAILS[i];
        if (p.next < 0 || (p.kind & 1) || p.x < x0 - 60 || p.x > x1 + 60 || p.z < z0 - 60 || p.z > z1 + 60 || !rail_here(i)) continue;
        const BPiece bp = branch_piece(rd, i);
        if (!bp.hidden) meet(bp.A, bp.B, 10 + CHAIN_OF[i], i, p.kind);
    }
    for (int a = 1; a < m; a++) for (int b = a; b > 0 && out[b * 6] < out[(b - 1) * 6]; b--) for (int k = 0; k < 6; k++) { const double t = out[b * 6 + k]; out[b * 6 + k] = out[(b - 1) * 6 + k]; out[(b - 1) * 6 + k] = t; }
    return m;
}
// (for the tools) the side tracks as drawn in a box of the world, piece by piece (those world_tracks_across takes): six figures each, the two ends' x, z and rail height. Returns how many
int world_side_pieces(const RouteData& rd, double x0, double z0, double x1, double z1, double* out, int cap) {
    int n = 0;
    for (int i = 0; i < NBRANCH_RAILS && n < cap; i++) {
        const SceneRail& p = BRANCH_RAILS[i];
        if (p.next < 0 || (p.kind & 1) || p.x < x0 - 60 || p.x > x1 + 60 || p.z < z0 - 60 || p.z > z1 + 60 || !rail_here(i)) continue;
        const BPiece bp = branch_piece(rd, i); if (bp.hidden) continue;
        double* o = out + n++ * 6; o[0] = bp.A.x; o[1] = bp.A.z; o[2] = bp.A.y; o[3] = bp.B.x; o[4] = bp.B.z; o[5] = bp.B.y;
    }
    return n;
}
// How near a line on the ground (n points with their own level) comes to the middle line of any side track as drawn at about that level (the tracks world_tracks_across finds, the
// route's own left out); 1e9: none within 60 m
double world_tracks_clear(const RouteData& rd, const V3* pts, int n, double level) {
    double x0 = 1e30, x1 = -1e30, z0 = 1e30, z1 = -1e30, best = 1e18;
    for (int i = 0; i < n; i++) { x0 = m_min(x0, pts[i].x); x1 = m_max(x1, pts[i].x); z0 = m_min(z0, pts[i].z); z1 = m_max(z1, pts[i].z); }
    auto to = [](V3 q, V3 a, V3 b) { const double dx = b.x - a.x, dz = b.z - a.z, l2 = dx * dx + dz * dz, u = l2 > 1e-9 ? m_clamp(((q.x - a.x) * dx + (q.z - a.z) * dz) / l2, 0, 1) : 0, ex = a.x + dx * u - q.x, ez = a.z + dz * u - q.z; return ex * ex + ez * ez; };
    for (int i = 0; i < NBRANCH_RAILS; i++) {
        const SceneRail& p = BRANCH_RAILS[i];
        if (p.next < 0 || (p.kind & 1) || p.x < x0 - 60 || p.x > x1 + 60 || p.z < z0 - 60 || p.z > z1 + 60 || !rail_here(i)) continue;
        const BPiece bp = branch_piece(rd, i); if (bp.hidden) continue;
        for (int k = 0; k < n; k++) {
            if (m_abs(pts[k].y - (bp.A.y + bp.B.y) / 2) > level + 0.5) continue;
            best = m_min(best, to(pts[k], bp.A, bp.B));
            if (k + 1 < n) {
                const V3 a = pts[k], b = pts[k + 1]; best = m_min(best, m_min(to(bp.A, a, b), to(bp.B, a, b)));
                const double ex = b.x - a.x, ez = b.z - a.z, dx = bp.B.x - bp.A.x, dz = bp.B.z - bp.A.z, den = ex * dz - ez * dx;
                if (m_abs(den) > 1e-9) { const double u = ((bp.A.x - a.x) * dz - (bp.A.z - a.z) * dx) / den, v = ((bp.A.x - a.x) * ez - (bp.A.z - a.z) * ex) / den; if (u >= 0 && u <= 1 && v >= 0 && v <= 1) best = 0; }
            }
        }
    }
    return best > 1e17 ? 1e9 : m_sqrt(best);
}
// whether a street comes within a distance of a place, by its own points
static bool road_near(const SceneData& sc, const SceneRoad& road, double x, double z, double within) {
    const double r = within + road.width / 2; const float* q = sc.rpts + road.first * 2;
    for (int i = 0; i + 1 < road.n; i++, q += 2) {
        const double ex = q[2] - q[0], ez = q[3] - q[1], px = x - q[0], pz = z - q[1], l2 = ex * ex + ez * ez, u = l2 > 1e-9 ? m_clamp((px * ex + pz * ez) / l2, 0, 1) : 0, dx = px - ex * u, dz = pz - ez * u;
        if (dx * dx + dz * dz < r * r) return true;
    }
    return false;
}
static void gather_cuts(const World& w, int idx, Vec<RoadCut>& cuts, bool roads, bool own) {      // (roads false: the tracks' cuts alone, for over_geo; own false: not for the section in hand, whose streets' crossings stay as they were)
    const SceneData& sc = *w.scene;
    Vec<V3> pts; Vec<double> drop; Vec<XRun> runs;
    if (roads && own) { SEC_XR.n = 0; SEC_XP.n = 0; }
    // (A street is filed under one section and some reach the second from it: of those filed that far off, the ones that come to this
    // section's strip. Else the ground on the line between two sections was cut on the one side of it and not on the other.)
    const V3 mid = roads ? route_frame(*w.route, (idx + 0.5) * SECTION_LEN).p : V3{0, 0, 0};
    for (int k = idx - 2; roads && k <= idx + 2; k++) {
        if (k < 0 || k >= sc.nsec) continue;
        const bool far = k < idx - 1 || k > idx + 1;
        for (int r = sc.roadSec[k]; r < sc.roadSec[k + 1]; r++) {
            const SceneRoad& road = sc.roads[r];
            bool bridge, over;
            if (far && !road_near(sc, road, mid.x, mid.z, SECTION_LEN / 2 + STRIP_HALF)) continue;
            if (road.kind >= ROAD_WATER || !road_points(w, road, pts, drop, bridge, over, &runs) || bridge) continue;
            for (int q = 0; q < runs.n && !far && own; q++) {          // (for build_crossing: the streets that share a crossing)
                SEC_XR.push(XOther{r, road.width / 2, street_edge(road).out, runs[q].sc, SEC_XP.n, runs[q].j1 - runs[q].j0 + 1, runs[q].spot});
                for (int i = runs[q].j0; i <= runs[q].j1; i++) SEC_XP.push(pts[i]);
            }
            for (int i = 0; i < pts.n; i++) cuts.push(RoadCut{(float)pts[i].x, (float)pts[i].z, (float)pts[i].y, road.width / 2 + 1.7f + 0.9f, 1e9f});
        }
    }
    pts.release(); drop.release(); runs.release();
    // Milwaukee: under the street the track lies in, kerb to kerb and its walks. (The formation is cut
    // only about the tracks, and where the natural ground stood above the rails beside them it showed
    // through the roadway: at the south end of the 6th Street viaduct, for one.)
    for (double q = m_floor(((idx - 1) * SECTION_LEN) / 10) * 10; q < (idx + 2) * SECTION_LEN; q += 10) {
        const StreetRun* sr = street_run(q);
        if (!sr) continue;
        Frame f = route_frame(*w.route, q); V3 c = f.p + f.r * lat_street(*w.route, q);
        cuts.push(RoadCut{(float)c.x, (float)c.z, (float)(c.y - 0.10), (float)(sr->half + 3.2 - 9.0), 1e9f});
    }
    // ... and under the paved places at its two ends (pave_init), and along the alley
    pave_init(*w.route);
    for (int i = 0; i < NPAVE; i++) {
        const PavePiece& q = PAVE[i];
        if (q.kind == PV_CLEAR || PZONE[q.zone].sec < idx - 1 || PZONE[q.zone].sec > idx + 1) continue;
        for (double z = q.z0 + 0.8; z < q.z1 + 2.9; z += 3.0)
            for (double x = q.x0 + 0.8; x < q.x1 + 2.9; x += 3.0) {
                double px = m_min(x, q.x1 - 0.3), pz = m_min(z, q.z1 - 0.3), ss, ll;
                if (pave_out(q, px, pz) > 0) continue;
                if (q.kind == PV_ALLEY) { cuts.push(RoadCut{(float)px, (float)pz, (float)(world_road_ground(w, px, pz) + 0.23), -6.5f, 1e9f}); continue; }      // (the ground no higher than 12 cm under the alley's surface: it lies on the ground, not on a bank)
                route_locate(*w.route, px, pz, ss, ll);
                cuts.push(RoadCut{(float)px, (float)pz, (float)(route_frame(*w.route, ss).p.y - 0.10), -6.0f, 1e9f});
            }
    }
    // and under the other tracks that lie on the ground (a yard, a siding): the ground is levelled to them
    for (int i = 0; i < NBRANCH_RAILS; i++) {
        const SceneRail& p = BRANCH_RAILS[i];
        const int psec = rail_sec(i);
        if (psec < idx - 1 || psec > idx + 1 || (p.kind & 1) || (p.kind & 8192)) continue;
        // an open cut (flag 4096: the subway's incline below the street): dug as deep as the track lies, its banks 7 m wide
        // (the ground's own points stand 10 to 20 m apart, so a cut any depth is dug 12 m wide either side and its banks
        // run up over 7 m more: an earth cutting; where the track is only just in the ground, the width of its bed)
        // (One of the North Shore's own lines dipping under a railroad lies in a hollow, not a trench: dug level for up to
        // 23 m either side, so that the bank of the line above runs down to its shoulder and nothing steps between.)
        if (p.kind & 4096) { double dp = world_ground(*w.route, p.x, p.z) - p.y; bool wide = (p.kind & 16384) != 0;
            cuts.push(RoadCut{p.x, p.z, (float)(p.y - 0.30), (float)m_clamp(-6.5 + (wide ? 20.5 : 9.5) * dp / 1.5, -6.5, wide ? 14.0 : 3.0), 1e9f}); continue; }
        // through our own bank by a bridge of ours that was built for it: as deep as it lies, and 12 m wide either side, as an
        // open cut is dug (the ground's own points stand 10 to 26 m apart there)
        if (UNDER_OURS && i < UNDER_OURS_N && UNDER_OURS[i]) { cuts.push(RoadCut{p.x, p.z, (float)(branch_height(*w.route, p) - 0.30), 3.0f, 1e9f}); continue; }
        // level for 2.5 m either side, back up by 9.5 m. A track graded with ours (beside it, at its
        // level) is cut through a hump as ours is, and levelled 8.5 m either side, so that the ground
        // points of the strip on both sides of it (up to 11 m apart) come down to it; another only a
        // little, not trenched.
        bool graded = ((p.kind >> 3) & 15) >= 8;
        // An embankment between concrete walls (the Kenwood branch's, which survives and so stands in the elevation data as a
        // grassy ridge): the ground about it is the street's, 6.2 m below the rails; the walls stand on it.
        if (p.kind & 2048) { cuts.push(RoadCut{p.x, p.z, (float)(branch_height(*w.route, p) - EMBANK_DROP + 0.25), 4.0f, 1e9f}); continue; }
        cuts.push(RoadCut{p.x, p.z, (float)(branch_height(*w.route, p) - 0.30), graded ? -0.5f : -6.5f, graded ? 8.0f : 1.5f});
    }
}
// The streets that lie in their dips under our bridges, well under the land and far enough out for the wide ground to be drawn over them (wide_dip): each street of the scene
// about such a bridge, 5 m at a time, at the level its dip gives it there.
static void dip_lids_init(const World& w) {
    const RouteData& rd = *w.route; const SceneData& sc = *w.scene; DIP_CUTS.n = 0; DIP_LIDS.n = 0;
    for (int i = 0; i < rd.nspans && i < 256; i++) {
        const RouteSpan& sp = rd.spans[i];
        if (sp.kind != SPAN_BRIDGE || sp.s1 - sp.s0 > 80 || (sp.s0 < ROUTE_HOWARD && line_on_main(sp.s0)) || ABUTS[i][0].kerb <= 0) continue;
        const double mid = (sp.s0 + sp.s1) / 2, reach = DIPS[i].reach; const V3 c = route_frame(rd, mid).p; const int first = DIP_CUTS.n, idx = (int)(mid / SECTION_LEN);
        for (int k = idx - 2; k <= idx + 2; k++) {
            if (k < 0 || k >= sc.nsec) continue;
            for (int r = sc.roadSec[k]; r < sc.roadSec[k + 1]; r++) {
                const SceneRoad& road = sc.roads[r]; const float* q = sc.rpts + road.first * 2;
                if (road.kind > 3 || (road.flags & (ROAD_BRIDGE | ROAD_TUNNEL | ROAD_WITH_TRACK))) continue;
                for (int j = 0; j + 1 < road.n; j++) {
                    const double ax = q[j * 2], az = q[j * 2 + 1], bx = q[j * 2 + 2], bz = q[j * 2 + 3]; const int n = (int)(m_sqrt((bx - ax) * (bx - ax) + (bz - az) * (bz - az)) / 5) + 1;
                    for (int m = j ? 1 : 0; m <= n; m++) {
                        const double x = ax + (bx - ax) * m / n, z = az + (bz - az) * m / n; double ps, pl;
                        if ((x - c.x) * (x - c.x) + (z - c.z) * (z - c.z) > reach * reach) continue;
                        route_locate(rd, x, z, ps, pl); if (m_abs(pl) < TILE_IN - 26) continue;      // (a node of the wide ground is drawn from TILE_IN out, and is cut down to a street within 26 m of it)
                        const double g = world_ground(rd, x, z), y = bridge_dip(rd, x, z, g); if (g - y < 0.3) continue;
                        DIP_CUTS.push(RoadCut{(float)x, (float)z, (float)(y - 0.15), road.width / 2 + 1.7f + 0.9f, 1e9f});      // (0.15: the street's own grade is evened out along it, and may lie a little lower)
                    }
                }
            }
        }
        if (DIP_CUTS.n > first) DIP_LIDS.push(DipLid{c.x, c.z, reach + 30, first, DIP_CUTS.n - first});
    }
}
void world_stand_ready(const World& w, double a, double b) {
    if (WORLD_STAND_OLD) return;
    static Vec<RoadCut> cuts; static Vec<AbutRow> rows; const int from = (int)m_max(a / SECTION_LEN, 0.0), to = (int)(b / SECTION_LEN);
    for (int i = from; i <= to && i < w.nsections; i++) {
        if (STAND_GEN == LINE_GEN && i < STAND.n && STAND[i].p) continue;
        StripNet net; cuts.n = 0; gather_cuts(w, i, cuts, true, false); strip_net(net, *w.route, i * SECTION_LEN, cuts, rows); stand_keep(i, net); net.release();
    }
}
void world_stand_done(const World& w) { for (int i = 0; i < STAND.n; i++) if (i >= w.nsections || !w.sections[i].loaded) stand_drop(i); }
// lower the ground at p to clear any street passing over or close beside it
static double cut_ground(const Vec<RoadCut>& cuts, double x, double z, double y) { return cut_ground_n(cuts.d, cuts.n, x, z, y); }
static double cut_ground_n(const RoadCut* cuts, int n, double x, double z, double y) {
    for (int i = 0; i < n; i++) {
        const RoadCut& c = cuts[i];
        double dx = x - c.x, dz = z - c.z, d2 = dx * dx + dz * dz, r = c.reach + 16;
        if (d2 > r * r) continue;
        double d = m_sqrt(d2), k = 1 - m_clamp((d - c.reach - 9) / 7, 0, 1);    // level out to 9 m past the walk, then ease back up
        double target = c.y - 0.25;
        if (target < y - c.maxd) continue;                                      // a side track away from ours: no deep trench for it
        if (target < y) y = y + (target - y) * k;
    }
    return y;
}
static void post(MeshBuilder& mb, V3 base, double h, double w, Col c);
static void beam(MeshBuilder& mb, V3 a, V3 b, double h, double w, Col c);
static void tbox(MeshBuilder& mb, V3 c, V3 t, V3 r, double ht, double hr, double y0, double y1, Col col);
// The glow round a lit lamp after dark: one soft round face, brightest at the bulb, which is turned to the eye as it is drawn
// (gfx.h, halo). kind and axis: a bare globe glows all round (HALO_BARE); a bulb under a shade, a cap or a canopy shows no
// glow from above it (HALO_SHADE, shining down); a lit face on a wall none from beside or behind it (HALO_BEAM, out from the
// wall). Up to 0.3.17 it was four fixed discs, three upright ones crossed and a level one (144 triangles where this is 32),
// each `strength` at the bulb, 0.38 of that at 0.30 of the radius and nothing at the rim: a star of ovals. So that a lamp is
// no dimmer than it was, the one face has what those had where they lay over one another, seen from the side they showed
// least from: two of them at the bulb, and at 0.30 of the radius one square to the eye and two aslant. [0.60: so worked out]
void lamp_halo(MeshBuilder& lt, V3 c, double radius, double strength, int kind, V3 axis) {
    const double r[3] = {0, radius * 0.30, radius}; const Col col[3] = {rgb(1.0, 0.88, 0.64, 1 - (1 - strength) * (1 - strength)), rgb(1.0, 0.84, 0.56, strength * 0.60), rgb(1.0, 0.82, 0.52, 0)};
    halo(lt, c, kind, axis, 16, 3, r, col);
}
void light_pool(MeshBuilder& lt, V3 c, double radius, double strength) {
    V3 n = {0, 1, 0};
    u32 v = lt.vert(c, n, rgb(1.0, 0.84, 0.54, strength));
    for (int k = 0; k <= 12; k++) { double a = 2 * PI * k / 12; lt.vert(c + V3{m_cos(a) * radius, 0, m_sin(a) * radius}, n, rgb(1.0, 0.84, 0.54, 0)); }
    for (int k = 0; k < 12; k++) lt.tri(v, v + 2 + (u32)k, v + 1 + (u32)k, true);
}
// is anyone living or working within reach of this spot?
static bool populated(const World& w, int idx, double x, double z) {
    const SceneData& sc = *w.scene;
    for (int k = idx - 1; k <= idx + 1; k++) {
        if (k < 0 || k >= sc.nsec) continue;
        for (int b = sc.bldSec[k]; b < sc.bldSec[k + 1]; b++) {
            const float* p = sc.bpts + sc.blds[b].first * 2;
            if ((p[0] - x) * (p[0] - x) + (p[1] - z) * (p[1] - z) < 50 * 50 && sc.blds[b].type != B_GARAGE) return true;
        }
    }
    return false;
}
// Street lamps where the street is built up: a steel post with a bracket arm, generic
// for the period, on alternate sides. ASSUMED spacing; none are from a survey.
// A street lamp at o (its foot, anchor-relative): al along the street, rt toward the kerb's far side
// (the arm reaches back over the roadway), pool: the lit patch on the road.
// After period photographs: downtown, a cast-iron post carrying two pendant lanterns on a short
// crossarm; elsewhere a taller pole with a curved arm reaching over the roadway.
static void lamp_post(MeshBuilder& mb, MeshBuilder& lt, V3 o, V3 al, V3 rt, bool downtown, V3 pool) {
    Col iron = rgb(0.20, 0.25, 0.22);
    auto lantern = [&](V3 head) {
        V3 lo = head + V3{-0.17, -0.30, -0.17}, hi = head + V3{0.17, -0.04, 0.17}; Col bulb = rgb(0.93, 0.90, 0.78, 0);
        mb.quad(V3{lo.x, lo.y, lo.z}, V3{hi.x, lo.y, lo.z}, V3{hi.x, lo.y, hi.z}, V3{lo.x, lo.y, hi.z}, bulb);
        mb.quad(V3{lo.x, lo.y, lo.z}, V3{lo.x, hi.y, lo.z}, V3{hi.x, hi.y, lo.z}, V3{hi.x, lo.y, lo.z}, bulb); mb.quad(V3{lo.x, lo.y, hi.z}, V3{hi.x, lo.y, hi.z}, V3{hi.x, hi.y, hi.z}, V3{lo.x, hi.y, hi.z}, bulb);
        mb.quad(V3{lo.x, lo.y, lo.z}, V3{lo.x, lo.y, hi.z}, V3{lo.x, hi.y, hi.z}, V3{lo.x, hi.y, lo.z}, bulb); mb.quad(V3{hi.x, lo.y, lo.z}, V3{hi.x, hi.y, lo.z}, V3{hi.x, hi.y, hi.z}, V3{hi.x, lo.y, hi.z}, bulb);
        post(mb, head + V3{0, -0.04, 0}, 0.10, 0.26, iron);      // the shade over it
        lamp_halo(lt, head + V3{0, -0.17, 0}, 1.35, 0.55, HALO_SHADE);      // (a lantern under its cap)
    };
    if (downtown) {
        post(mb, o, 1.1, 0.20, iron); post(mb, o + V3{0, 1.1, 0}, 4.3, 0.10, iron);
        V3 top = o + V3{0, 5.2, 0};
        beam(mb, top - al * 0.75, top + al * 0.75, 0.06, 0.06, iron);
        post(mb, top, 0.45, 0.06, iron);
        lantern(top - al * 0.75); lantern(top + al * 0.75);
    } else {
        post(mb, o, 7.4, 0.12, iron);
        V3 p0 = o + V3{0, 7.3, 0}, p1 = p0 - rt * 0.7 + V3{0, 0.55, 0}, p2 = p0 - rt * 1.5 + V3{0, 0.62, 0}, p3 = p0 - rt * 2.1 + V3{0, 0.30, 0};
        beam(mb, p0, p1, 0.05, 0.05, iron); beam(mb, p1, p2, 0.05, 0.05, iron); beam(mb, p2, p3, 0.05, 0.05, iron);
        lantern(p3);
    }
    light_pool(lt, pool, 11, 0.24);
}
// is (x, z) at an intersection of the section or its neighbours (within reach of its middle)?
static bool at_junction(const World& w, int idx, double x, double z, double reach) {
    const SceneData& sc = *w.scene;
    if (!sc.junctionSec) return false;
    for (int k = idx - 1; k <= idx + 1; k++) {
        if (k < 0 || k >= sc.nsec) continue;
        for (int j = sc.junctionSec[k]; j < sc.junctionSec[k + 1]; j++) {
            const SceneJunction& J = sc.junctions[j];
            double r = reach + m_max(J.aw, J.bw);
            if ((x - J.x) * (x - J.x) + (z - J.z) * (z - J.z) < r * r) return true;
        }
    }
    return false;
}
// Would a lamp there come up through a track? Its post is 7.4 m high and its arm reaches 2.1 m out over the street: under an 'L' or a bank's bridge it stood through the floor (under the Ravenswood's curve at Clark Junction; the owner, 31 December
// 2026). The line's own tracks are kept clear by the lamps' own rule; here the other line's (OTHER_RAIL), the C&NW's banks and the side tracks that the section has (none where a street of the far city is set: sides false).
const double LAMP_CLEAR = 5.0;
static bool lamp_in_track(double x, double z, bool sides) {
    return (OTHER_RAIL.rd && track_clear(*OTHER_RAIL.rd, x, z) < LAMP_CLEAR) || bank_off(x, z) < LAMP_CLEAR + 4.5 || (sides && track_within(V3{x, 0, z}, LAMP_CLEAR, -1, true, 1e9));
}
static void street_lamps(MeshBuilder& mb, MeshBuilder& lt, const World& w, int idx, int r, const SceneRoad& road, const Vec<V3>& pts, V3 anchor) {
    double gap = road.kind <= 1 ? 42 : 58, next = gap * hash2(r, 31), run = 0;
    int side = hash2(r, 32) < 0.5 ? -1 : 1;
    for (int i = 1; i < pts.n; i++) {
        V3 d = pts[i] - pts[i - 1]; d.y = 0;
        double len = length(d);
        if (len < 1e-6) continue;
        for (; next <= run + len; next += gap, side = -side) {
            V3 c = pts[i - 1] + (pts[i] - pts[i - 1]) * ((next - run) / len);
            if (!populated(w, idx, c.x, c.z) || at_junction(w, idx, c.x, c.z, 6)) continue;      // not standing in a cross street
            double ts, tlat; route_locate(*w.route, c.x, c.z, ts, tlat);
            if (tlat > route_left(*w.route, ts) - 9 && tlat < 9) continue;         // not on the railway
            if (pave_cut_at(*w.route, c.x, c.z)) continue;                         // nor where the street is part of one of Milwaukee's paved places (it is not drawn there)
            V3 rt = normalize(cross(d, V3{0, 1, 0})) * (double)side, o = c + rt * (road.width / 2 + 0.7) - anchor;
            if (lamp_in_track(o.x + anchor.x, o.z + anchor.z, true)) continue;
            if (!street_edge(road).walks) o.y -= post_down(*w.route, o + anchor);
            lamp_post(mb, lt, o, normalize(d), rt, ts < ROUTE_SOUTH0 + 4200, c + rt * (road.width / 2 - 0.8) - anchor + V3{0, 0.24, 0});
        }
        run += len;
    }
}
// ---- grounds traced from period photographs (data/loyola_grounds_1950.json; tools/build_scene.py; road kinds 7 and up) ----
// A walk (concrete, as the streets' walks) and a drive (asphalt) lie on the ground as strips, their middle sampled every
// 2.5 m. Paving comes as triangles already cut to the wide grid's own (each lies in the plane of the ground beneath it),
// laid on the ground with a lift (the width field, in cm): a court's clay, its white lines a little above, the beach's sand.
// The fixtures: wooden bleachers in rows; a floodlight pole; a fence (posts every 3 m, a top rail and a mesh of light grey)
// or a tennis net; the seawall's concrete face and coping. Nothing here is lit.
static void grounds_feature(MeshBuilder& mb, const World& w, const SceneRoad& road, int r, V3 anchor) {
    const RouteData& rd = *w.route; const float* q = w.scene->rpts + road.first * 2; const int n = road.n;
    const V3 up = {0, 1, 0};
    auto G = [&](double x, double z) { return world_ground(rd, x, z); };
    auto W = [&](double x, double y, double z) { return V3{x, y, z} - anchor; };
    if (road.kind == ROAD_WALK || road.kind == ROAD_DRIVE) {
        static Vec<V3> P; P.n = 0;
        for (int i = 0; i + 1 < n; i++) {
            const double ax = q[i * 2], az = q[i * 2 + 1], bx = q[i * 2 + 2], bz = q[i * 2 + 3];
            const int k = (int)(m_sqrt((bx - ax) * (bx - ax) + (bz - az) * (bz - az)) / 2.5) + 1;
            for (int j = i ? 1 : 0; j <= k; j++) { const double x = ax + (bx - ax) * j / k, z = az + (bz - az) * j / k; P.push(V3{x, G(x, z), z}); }
        }
        if (P.n < 2) return;
        const double h = hash2(r, 5);
        const Col c = road.kind == ROAD_WALK ? rgb(0.62, 0.61, 0.58) : rgb(0.38 + 0.03 * h, 0.38 + 0.03 * h, 0.37 + 0.03 * h);
        ribbon(mb, P.d, P.n, road.width, road.kind == ROAD_WALK ? 0.08 : 0.065, snowed(c, 0.6, h), anchor, nullptr, false, Col{});
        return;
    }
    if (road.kind == ROAD_PAVED) {
        // (flags 3: the beach's sand and stones, on the ground as drawn; a piece wholly under the water is left out)
        const bool sand = road.flags == 3;                          // (16: a main street's roadway, as build_roads colours one: under the upper level of a two-level street)
        const Col c = road.flags == 16 ? snowed(rgb(0.49, 0.48, 0.46), 0.32) : road.flags == 1 ? snowed(rgb(0.62, 0.47, 0.38), 0.85) : road.flags == 2 ? snowed(rgb(0.90, 0.89, 0.85), 0.5) : sand ? snowed(rgb(0.64, 0.60, 0.51), 0.8) : snowed(rgb(0.60, 0.59, 0.56), 0.7);
        for (int i = 0; i + 2 < n; i += 3) {
            double y[3];
            for (int k = 0; k < 3; k++) y[k] = (sand ? world_stand(rd, q[(i + k) * 2], q[(i + k) * 2 + 1]) : G(q[(i + k) * 2], q[(i + k) * 2 + 1])) + road.width * 0.01;
            if (sand && m_max(y[0], m_max(y[1], y[2])) < LAKE_SURFACE + 0.05) continue;
            const double h = hash2(r, i);
            const Col cc = sand ? scale(c, 0.94 + 0.10 * h) : c;
            const u32 v = mb.vert(W(q[i * 2], y[0], q[i * 2 + 1]), up, cc);
            mb.vert(W(q[i * 2 + 2], y[1], q[i * 2 + 3]), up, cc);
            mb.vert(W(q[i * 2 + 4], y[2], q[i * 2 + 5]), up, cc);
            mb.tri(v, v + 1, v + 2);
        }
        return;
    }
    if (road.kind == ROAD_BLEACHERS && n >= 2) {
        // rows of seats rising from the front line (first point to second) to the left of it seen from above, north up
        V3 a = {q[0], 0, q[1]}, b = {q[2], 0, q[3]}, u = b - a;
        const double L = length(u); if (L < 1) return;
        u = u * (1 / L); const V3 back = {u.z, 0, -u.x};
        const int rows = road.flags > 0 ? road.flags : 8; const double depth = road.width, step = depth / rows, rise = 0.40;
        double y0 = 1e9;
        for (int k = 0; k <= 4; k++) { const V3 p = a + (b - a) * (k / 4.0); y0 = m_min(y0, m_min(G(p.x, p.z), G(p.x + back.x * depth, p.z + back.z * depth))); }
        y0 -= 0.15;
        const Col wood = snowed(rgb(0.53, 0.50, 0.45), 0.6), side = scale(wood, 0.78), shade = scale(wood, 0.6);
        auto at = [&](const V3& base, double d, double y) { return W(base.x + back.x * d, y, base.z + back.z * d); };
        for (int k = 0; k < rows; k++) {
            const double d0 = k * step, d1 = (k + 1) * step, yb = y0 + 0.25 + k * rise, yt = yb + rise;
            mb.quad(at(a, d0, yb), at(b, d0, yb), at(b, d0, yt), at(a, d0, yt), scale(wood, 0.88));     // the riser
            mb.quad(at(a, d0, yt), at(b, d0, yt), at(b, d1, yt), at(a, d1, yt), wood);                    // the seat and its footboard
        }
        const double ytop = y0 + 0.25 + rows * rise;
        mb.quad(at(a, 0, y0), at(b, 0, y0), at(b, 0, y0 + 0.25), at(a, 0, y0 + 0.25), shade);
        mb.quad(at(b, depth, y0), at(a, depth, y0), at(a, depth, ytop), at(b, depth, ytop), side);             // the back
        mb.quad(at(a, depth, ytop), at(b, depth, ytop), at(b, depth, ytop + 1.0), at(a, depth, ytop + 1.0), scale(side, 0.9));   // a rail board
        for (int e = 0; e < 2; e++) {                                                                          // the ends: stepped
            const V3& o = e ? b : a;
            for (int k = 0; k < rows; k++) {
                const double d0 = k * step, yt = y0 + 0.25 + (k + 1) * rise;
                mb.quad(at(o, d0, y0), at(o, depth, y0), at(o, depth, yt), at(o, d0, yt), side);
            }
        }
        return;
    }
    if (road.kind == ROAD_POLE) {
        // a steel pole tapering to a frame of lamps, turned toward the second point (the field) [form ASSUMED]
        const V3 o = {q[0], G(q[0], q[1]) - 0.2, q[1]}; const double H = road.width;
        V3 aim = n >= 2 ? V3{q[2] - q[0], 0, q[3] - q[1]} : V3{1, 0, 0}; aim = normalize(aim);
        const V3 across = {-aim.z, 0, aim.x};
        const Col steel = rgb(0.38, 0.39, 0.38), lamp = rgb(0.66, 0.66, 0.62);
        const V3 o0 = o - anchor;
        for (int k = 0; k < 4; k++) {
            const double a0 = k * PI / 2 + PI / 4, a1 = a0 + PI / 2, r0 = 0.24, r1 = 0.11;
            const V3 p0 = V3{m_cos(a0), 0, m_sin(a0)}, p1 = V3{m_cos(a1), 0, m_sin(a1)};
            mb.quad(o0 + p0 * r0, o0 + p1 * r0, o0 + p1 * r1 + V3{0, H, 0}, o0 + p0 * r1 + V3{0, H, 0}, k & 1 ? scale(steel, 0.85) : steel);
        }
        const V3 top = o0 + V3{0, H, 0} + aim * 0.3;
        beam(mb, top - across * 1.8, top + across * 1.8, 0.06, 0.06, steel);
        for (int row = 0; row < 2; row++)
            for (int k = 0; k < 4; k++) {
                const V3 c = top + across * (-1.35 + 0.9 * k) + V3{0, 0.35 + 0.7 * row, 0} + aim * 0.15;
                mb.quad(c - across * 0.33 - V3{0, 0.3, 0}, c + across * 0.33 - V3{0, 0.3, 0}, c + across * 0.33 + V3{0, 0.3, 0}, c - across * 0.33 + V3{0, 0.3, 0}, lamp);
                mb.quad(c + across * 0.33 - V3{0, 0.3, 0} - aim * 0.3, c - across * 0.33 - V3{0, 0.3, 0} - aim * 0.3, c - across * 0.33 + V3{0, 0.3, 0} - aim * 0.3, c + across * 0.33 + V3{0, 0.3, 0} - aim * 0.3, steel);
            }
        return;
    }
    if (road.kind == ROAD_FENCE && n >= 2) {
        const double H = road.width; const bool net = road.flags == 2;
        const Col steel = rgb(0.30, 0.32, 0.31), mesh = net ? rgb(0.12, 0.12, 0.12, 0.55) : rgb(0.55, 0.57, 0.58, 0.40), band = rgb(0.92, 0.92, 0.90);
        for (int i = 0; i + 1 < n; i++) {
            const double xa = q[i * 2], za = q[i * 2 + 1], xb = q[i * 2 + 2], zb = q[i * 2 + 3];
            const int k = net ? 1 : (int)(m_sqrt((xb - xa) * (xb - xa) + (zb - za) * (zb - za)) / 3.0) + 1;
            V3 prev{};
            for (int j = 0; j <= k; j++) {
                const double fx = xa + (xb - xa) * j / k, fz = za + (zb - za) * j / k;
                const V3 f = W(fx, G(fx, fz) + 0.05, fz);
                if (!net || j == 0 || j == k) post(mb, f, H + (net ? 0.12 : 0.05), net ? 0.04 : 0.035, steel);
                if (j > 0) {
                    if (net) { mb.quad(prev + V3{0, 0.1, 0}, f + V3{0, 0.1, 0}, f + V3{0, H - 0.08, 0}, prev + V3{0, H - 0.08, 0}, mesh, true);
                               mb.quad(prev + V3{0, H - 0.08, 0}, f + V3{0, H - 0.08, 0}, f + V3{0, H, 0}, prev + V3{0, H, 0}, band); }
                    else { beam(mb, prev + V3{0, H - 0.05, 0}, f + V3{0, H - 0.05, 0}, 0.025, 0.025, steel); mb.quad(prev, f, f + V3{0, H - 0.1, 0}, prev + V3{0, H - 0.1, 0}, mesh, true); }
                }
                prev = f;
            }
        }
        return;
    }
    if (road.kind == ROAD_SEAWALL && n >= 2) {
        // the lake lies to the side cross(up, the way the line runs): east of a wall run from north to south; the wall's face
        // drops from the coping, a little above the lawn, to the beach before it
        const Col conc = snowed(CONCRETE, 0.4), cope = snowed(COPING, 0.6);
        static Vec<V3> P; P.n = 0;
        for (int i = 0; i + 1 < n; i++) {
            const double ax = q[i * 2], az = q[i * 2 + 1], bx = q[i * 2 + 2], bz = q[i * 2 + 3];
            const int k = (int)(m_sqrt((bx - ax) * (bx - ax) + (bz - az) * (bz - az)) / 4.0) + 1;
            for (int j = i ? 1 : 0; j <= k; j++) P.push(V3{ax + (bx - ax) * j / k, 0, az + (bz - az) * j / k});
        }
        V3 pt = {}, pl = {}, pb = {};
        for (int i = 0; i < P.n; i++) {
            V3 d = P[i < P.n - 1 ? i + 1 : i] - P[i > 0 ? i - 1 : i]; d.y = 0; d = normalize(d);
            const V3 lake = cross(up, d), p = P[i];
            const double top = G(p.x - lake.x * 1.2, p.z - lake.z * 1.2) + 0.40, foot = m_min(G(p.x + lake.x * 2.0, p.z + lake.z * 2.0), top - 0.6) - 0.5;
            const V3 t = W(p.x, top, p.z), l = W(p.x - lake.x * 0.6, top, p.z - lake.z * 0.6), bt = W(p.x, foot, p.z);
            if (i) {
                mb.quad(pt, t, bt, pb, conc);                                                          // the face, to the lake
                mb.quad(pl, l, t, pt, cope);                                                           // the coping
                mb.quad(l, pl, pl - V3{0, 0.6, 0}, l - V3{0, 0.6, 0}, scale(conc, 0.9));               // its back, to the lawn
            }
            pt = t; pl = l; pb = bt;
        }
        return;
    }
}
// A lane to a station's yard, or the path to a platform, often down a bank: laid level across, as the paths of parks are, it lets
// the ground through on a cross slope. So its edges and its middle lie each on the ground there, every 2.5 m.
static void lane_on_ground(MeshBuilder& mb, const World& w, const Vec<V3>& Q, double width, double lift, Col c, V3 anchor) {
    const RouteData& rd = *w.route; static Vec<V3> P; P.n = 0;
    for (int i = 0; i + 1 < Q.n; i++) {
        const V3 a = Q[i], b = Q[i + 1]; const int k = (int)(length(b - a) / 2.5) + 1;
        for (int j = i ? 1 : 0; j <= k; j++) P.push(a + (b - a) * ((double)j / k));
    }
    for (int i = 0; i < P.n; i++) {
        const V3 r = normalize(cross(P[i < P.n - 1 ? i + 1 : i] - P[i > 0 ? i - 1 : i], V3{0, 1, 0})); u32 v = 0;
        for (int k = -1; k <= 1; k++) { V3 p = P[i] + r * (k * width / 2); p.y = world_ground(rd, p.x, p.z) + lift; const u32 x = mb.vert(p - anchor, V3{0, 1, 0}, c); if (k < 0) v = x; }
        if (i) for (u32 k = 0; k < 2; k++) { mb.tri(v - 3 + k, v + k, v + k + 1); mb.tri(v - 3 + k, v + k + 1, v - 2 + k); }
    }
}
static void build_junctions(MeshBuilder& mb, MeshBuilder& lt, const World& w, int idx, V3 anchor);
static void build_roads(MeshBuilder& mb, MeshBuilder& lt, const World& w, int idx, V3 anchor, int share, int of) {
    STREETS_SEC = idx;
    if (!share) XBUCK_N = 0;
    const SceneData& sc = *w.scene;
    if (idx >= sc.nsec) return;
    Vec<V3> pts; Vec<double> drop; Vec<XRun> runs; Vec<double> raw;
    const int r0 = sc.roadSec[idx], count = sc.roadSec[idx + 1] - r0;
    for (int r = r0 + share_at(count, share, of); r < r0 + share_at(count, share + 1, of); r++) {
        const SceneRoad& road = sc.roads[r];
        if (road.kind >= ROAD_WALK) { grounds_feature(mb, w, road, r, anchor); continue; }
        bool bridge = false, overTrack = false;
        if (!road_points(w, road, pts, drop, bridge, overTrack, &runs, &raw)) continue;
        if (road.kind == ROAD_WATER) continue;                              // water is drawn from its outline (build_water)
        if (road.flags & ROAD_WITH_TRACK) continue;                         // the street the track lies in: drawn with the track (build_street); kept here for its traffic
        if (road.kind == ROAD_TRACK) { ribbon(mb, pts.d, pts.n, road.width, 0.07, snowed(rgb(0.44, 0.31, 0.26), 0.6), anchor, nullptr, false, Col{}); continue; }
        if (road.kind == ROAD_PATH) {
            const bool lane = road.width > 4 || m_abs(road.width - 2.2) < 0.01; const Col earth = snowed(rgb(0.55, 0.52, 0.45), 0.6); const float* q = sc.rpts + road.first * 2;
            static Vec<V3> way; way.n = 0; if (lane) for (int i = 0; i < road.n; i++) way.push(V3{q[i * 2], 0, q[i * 2 + 1]}); else for (int i = 0; i < pts.n; i++) way.push(pts[i]);
            auto lay = [&](const Vec<V3>& P) { if (lane) lane_on_ground(mb, w, P, road.width, 0.09, earth, anchor); else ribbon(mb, P.d, P.n, road.width, 0.07, earth, anchor, nullptr, false, Col{}); };
            // (it stops at the edge of a street's roadway and goes on beyond: one to the platform at Taylor Avenue, Racine, came up through the paving)
            carriages_gather(w, idx, r); off_lake(way, [&](const Vec<V3>& P) { off_roadways(P, lay); });
            continue;
        }
        const Col c = roadway_colour(road, r);
        if (!bridge && !overTrack) carriages_gather(w, idx, r); else CARRIAGES_NEAR.n = 0;
        double full = road.width + (overTrack ? 3.6 : 0);                       // on a bridge and its ramps the walks ride on the same deck
        V3 joints[2] = {}; if (!bridge && !overTrack) piece_joints(w, idx, r, joints); else if (overTrack && road.kind <= 3) deck_joints(w, idx, r, joints);
        auto emit = [&](const V3* P, int n, const double* D) {
            if (n < 2) return;
            const bool deck = bridge || overTrack;
            PIECE_ENDS[0] = P == pts.d ? joints[0] : V3{0, 0, 0}; PIECE_ENDS[1] = P + n == pts.d + pts.n ? joints[1] : V3{0, 0, 0};
            if (overTrack) {                                                      // (its fill ends on the faces of the bridge's abutments; its banks are the colour of the land there)
                ribbon_clips(w, P, n);
                double ms, ml; route_locate(*w.route, P[n / 2].x, P[n / 2].z, ms, ml);
                RIBBON_BANK = ground_colour(P[n / 2].x, P[n / 2].z, ms, 0.5, 0.5, 0.25); RIBBON_BANK_SET = true;
            }
            if (deck) {
                bool meet = false; for (int k = 0; k < RIBBON_CLIP.n; k++) meet = meet || RIBBON_CLIP[k].slant;
                if (meet) { carriages_gather(w, idx, r); RIBBON_GAPS = true; }      // (the streets that come onto its deck: its parapet stands aside for them)
                if (overTrack) { RIBBON_ENDS[0] = PIECE_ENDS[0]; RIBBON_ENDS[1] = PIECE_ENDS[1]; }      // (on one edge with the piece it goes on in: deck_joints)
                ribbon(mb, P, n, full, road.kind <= 1 ? 0.15 : 0.13, c, anchor, D, true, CONCRETE);
                RIBBON_ENDS[0] = RIBBON_ENDS[1] = V3{0, 0, 0};
                if (meet) { RIBBON_GAPS = false; CARRIAGES_NEAR.n = 0; }
            }
            else road_ribbon(mb, P, n, full, road.kind <= 1 ? 0.15 : 0.13, c, anchor);
            RIBBON_CLIP.n = 0; RIBBON_BANK_SET = false;
            // (P is a stretch of pts, whose places by the line road_points noted, or in Milwaukee a piece cut at a kerb, with none)
            const bool own = P >= pts.d && P < pts.d + pts.n;
            const double* plat = own ? RP_LAT.d + (P - pts.d) : nullptr; const double* pts_s = own ? RP_TS.d + (P - pts.d) : nullptr;
            if (!deck) street_banks(mb, *w.route, P, plat, pts_s, own ? RP_ABOVE.d + (P - pts.d) : nullptr, n, road.width, road.kind <= 1 ? 0.15 : 0.13, street_edge(road), anchor);
            if (!bridge && !overTrack && street_edge(road).walks)      // sidewalks, on the street's own grade
                for (int side = -1; side <= 1; side += 2) {
                    // (0.2.19) A walk gives way where it would lie on a track's bed: a street running beside the line within
                    // some 11 m had its near walk over the ties (42.9 mi), in sight once the street was raised to the rails
                    // by a crossing just beyond.
                    Vec<V3> sw; int from = 0;
                    for (int i = 0; i <= n; i++) {
                        bool ok = i < n;
                        V3 p = {0, 0, 0};
                        if (ok) {
                            p = P[i] + normalize(cross(piece_way(P, n, i), V3{0, 1, 0})) * (side * (road.width / 2 + 1.7));
                            double ps = 0, pl = 1e9;
                            if (!plat || (m_abs(plat[i]) < 24 + road.width && pts_s[i] > LINE_GROUND)) route_locate(*w.route, p.x, p.z, ps, pl);
                            ok = !(ps > LINE_GROUND && ps < ROUTE_STREET0 - 40 && !in_line_street(ps, 40) && m_abs(pl) < 40 && track_clear(*w.route, p.x, p.z) < 2.9 && m_abs(route_frame(*w.route, ps).p.y - p.y) < 2.5 && route_bridge_weight(*w.route, ps, 8) <= 0);
                        }
                        if (ok) { if (!sw.n) from = i; sw.push(p); continue; }
                        if (sw.n >= 2) walk_ribbon(mb, sw, anchor, from == 0, i == n);
                        sw.n = 0;
                    }
                    sw.release();
                }
        };
        // A street that meets one the track lies in (Milwaukee) ends at that street's kerb: the through
        // street is drawn whole with its track (build_street), and nothing is drawn across it.
        bool cut = false, onbed = false;
        if (road.kind <= 3 && !bridge && !overTrack && !(road.flags & ROAD_TUNNEL) && !WORLD_NO_XING)
            for (int i = 0; i < pts.n && !onbed; i++) onbed = on_trackbed(*w.route, RP_TS[i], RP_LAT[i], pts[i].y);
        auto emit_clear = [&](int a, int b) {                               // points a..b, but not those on the trackbed
            int from = -1;
            for (int i = a; i <= b + 1; i++) {
                bool ok = i <= b && !(onbed && on_trackbed(*w.route, RP_TS[i], RP_LAT[i], pts[i].y));
                if (ok && from < 0) from = i;
                if (!ok && from >= 0) { emit(pts.d + from, i - from, drop.d + from); from = -1; }
            }
        };
        if ((runs.n || onbed) && road.kind <= 3) {                          // level crossings: the street up to each, the crossing, and on
            for (int a = 1; a < runs.n; a++) for (int b = a; b > 0 && runs[b].j0 < runs[b - 1].j0; b--) { XRun tmp = runs[b]; runs[b] = runs[b - 1]; runs[b - 1] = tmp; }
            int from = 0;
            for (int k = 0; k < runs.n; k++) {
                emit_clear(from, runs[k].j0);
                build_crossing(mb, w, road, r, pts, raw, runs[k], c, anchor, joints);
                from = runs[k].j1;
            }
            emit_clear(from, pts.n - 1);
            cut = true;
        } else if (!bridge && (idx * SECTION_LEN > ROUTE_STREET0 - 400 || line_street_overlaps(idx * SECTION_LEN - 400, (idx + 1) * SECTION_LEN + 400))) {
            const RouteData& rd = *w.route;
            auto in = [&](V3 p) { double s_, l_; route_locate(rd, p.x, p.z, s_, l_); const StreetRun* sr = street_run(s_); return (sr && sr->pave != 2 && m_abs(l_ - lat_street(rd, s_)) < sr->half + 0.1) || pave_cut_at(rd, p.x, p.z); };      // (not the viaduct: a street down in the valley passes under it)
            Vec<V3> run; Vec<double> rdrop; bool was = in(pts[0]);
            // (a street that lies wholly in the track street and a paved place beside it is not drawn at all: today's bend of
            // 5th Street into Chase Avenue, 91.14 mi, which begins in the one and ends in the other)
            { bool all = was; for (int i = 1; i < pts.n && all; i++) all = in(pts[i]); if (all) cut = true; }
            if (!was) { run.push(pts[0]); rdrop.push(drop[0]); }
            for (int i = 1; i < pts.n; i++) {
                bool now = in(pts[i]);
                if (now != was) {                       // the kerb line lies on this piece: found by halving
                    V3 a = pts[i - 1], b = pts[i]; double da = drop[i - 1], db = drop[i];
                    for (int q = 0; q < 12; q++) { V3 m = (a + b) * 0.5; if (in(m) == was) { a = m; da = (da + db) / 2; } else { b = m; db = (da + db) / 2; } }
                    V3 e = was ? b : a;                 // the end just outside
                    run.push(e); rdrop.push(was ? db : da); cut = true;
                    if (now) { emit(run.d, run.n, rdrop.d); run.n = 0; rdrop.n = 0; }
                }
                if (!now) { run.push(pts[i]); rdrop.push(drop[i]); }
                was = now;
            }
            if (cut) emit(run.d, run.n, rdrop.d);
            run.release(); rdrop.release();
        }
        if (!cut) emit(pts.d, pts.n, drop.d);
        if (!bridge && !overTrack && road.kind <= 3) street_lamps(mb, lt, w, idx, r, road, pts, anchor);
    }
    pts.release(); drop.release(); runs.release(); raw.release();
    if (share == of - 1) build_junctions(mb, lt, w, idx, anchor);
}

// (for the tools) every level crossing of the line: its place along it, the street (its number in the scene, -1 where two pieces meet on the track), its middle on our track and its way there
int world_crossing_spots(double* out, int cap) {
    int n = 0; for (int i = 0; i < XSPOTS.n && n < cap; i++, n++) { const XSpot& x = XSPOTS[i]; double* o = out + n * 6; o[0] = x.s; o[1] = x.road; o[2] = x.cx; o[3] = x.cz; o[4] = x.ux; o[5] = x.uz; }
    return n;
}
// The record of a gated crossing has its place to the nearest 10 m along the line, and its way from one piece of the street; as drawn, the street crosses up to 6 m from
// there. Its gates stand by the street as drawn. way: the street's way over the tracks.
double world_crossing_place(const SceneCrossing& c, V3& way) {
    double best = 12, s = c.s, ux = c.ux, uz = c.uz;
    for (int i = 0; i < XSPOTS.n; i++) { const XSpot& x = XSPOTS[i]; const double d = m_abs(x.s - c.s); if (d < best) { best = d; s = x.s; ux = x.ux; uz = x.uz; } }
    way = normalize(ux * c.ux + uz * c.uz < 0 ? V3{-ux, 0, -uz} : V3{ux, 0, uz}); return s;
}
// whether a place in or beside that section lies in the roadway of a street, or within 0.3 m of it
bool world_in_roadway(const SceneData& sc, int sec, double x, double z) {
    for (int r = sc.roadSec[sec < 2 ? 0 : sec - 2], end = sc.roadSec[sec + 3 > sc.nsec ? sc.nsec : sec + 3]; r < end; r++) {
        const SceneRoad& road = sc.roads[r]; if (road.kind > 3 || (road.flags & (ROAD_BRIDGE | ROAD_TUNNEL))) continue;
        for (const float *q = sc.rpts + road.first * 2, *e = q + (road.n - 1) * 2; q < e; q += 2) if (seg_dist(x, z, q[0], q[1], q[2], q[3]) < road.width / 2 + 0.3) return true;
    }
    return false;
}
// (for checking) every street that is cut off where it lies on the tracks' bed without being a level crossing there:
// where along the line, how far out, and the street's kind; up to cap of them. Each should be a road laid along the
// roadbed, or one that meets the line where the two are not on the level.
int world_trackbed_cuts(const World& w, double* out, int cap) {
    const SceneData& sc = *w.scene; int n = 0;
    Vec<V3> pts; Vec<double> drop; Vec<XRun> runs;
    for (int r = 0; r < sc.roadSec[sc.nsec] && n < cap; r++) {
        const SceneRoad& road = sc.roads[r];
        bool bridge = false, over = false;
        if (road.kind > 3 || (road.flags & (ROAD_TUNNEL | ROAD_WITH_TRACK))) continue;
        {   const float* q = sc.rpts + road.first * 2; bool nearLine = false;       // (only those that come near the line)
            for (int i = 0; i < road.n && !nearLine; i++) { double s_, l_; route_locate(*w.route, q[i * 2], q[i * 2 + 1], s_, l_); nearLine = m_abs(l_) < 60; }
            if (!nearLine) continue; }
        if (!road_points(w, road, pts, drop, bridge, over, &runs) || bridge || over) continue;
        for (int i = 0; i < pts.n; i++) {
            if (!on_trackbed(*w.route, RP_TS[i], RP_LAT[i], pts[i].y)) continue;
            bool in = false;
            for (int k = 0; k < runs.n; k++) if (i >= runs[k].j0 && i <= runs[k].j1) in = true;
            if (in) continue;
            out[n * 3] = RP_TS[i]; out[n * 3 + 1] = RP_LAT[i]; out[n * 3 + 2] = road.kind; n++;
            break;
        }
    }
    pts.release(); drop.release(); runs.release();
    return n;
}
// ---- intersections: traffic signals, stop signs, a lamp at the corner ----
// Chicago's signals of the time stood on posts at the corners, each with a head showing all four
// ways (ASSUMED colours: the posts dark green, the heads olive). The lit lamps are drawn by the
// simulation as the signal's phase turns. A stop sign is the yellow octagon of before 1954.
static void octagon(MeshBuilder& mb, V3 c, V3 n, double r, Col col) {
    V3 x = normalize(cross(V3{0, 1, 0}, n)), y = {0, 1, 0};
    u32 v0 = mb.vert(c, n, col);
    for (int k = 0; k <= 8; k++) { double a = 2 * PI * (k + 0.5) / 8; mb.vert(c + x * (r * m_cos(a)) + y * (r * m_sin(a)), n, col); }
    for (int k = 0; k < 8; k++) mb.tri(v0, v0 + 1 + (u32)k, v0 + 2 + (u32)k);
    for (int k = 0; k < 8; k++) mb.tri(v0, v0 + 2 + (u32)k, v0 + 1 + (u32)k);         // and seen from behind
}
static void stop_sign(MeshBuilder& mb, V3 foot, V3 facing) {
    post(mb, foot, 2.15, 0.035, rgb(0.55, 0.56, 0.55));
    V3 c = foot + V3{0, 2.45, 0} + facing * 0.05;
    octagon(mb, c - facing * 0.004, facing, 0.33, rgb(0.08, 0.08, 0.08));            // the black border
    octagon(mb, c, facing, 0.30, rgb(0.93, 0.78, 0.10));                             // yellow
    V3 x = normalize(cross(V3{0, 1, 0}, facing));
    mb.quad(c + facing * 0.003 - x * 0.19 - V3{0, 0.045, 0}, c + facing * 0.003 + x * 0.19 - V3{0, 0.045, 0}, c + facing * 0.003 + x * 0.19 + V3{0, 0.045, 0}, c + facing * 0.003 - x * 0.19 + V3{0, 0.045, 0}, rgb(0.08, 0.08, 0.08));   // STOP
}
V3 world_signal_corner(const SceneJunction& J, int k) {        // corner k (0..3) of a signal's posts
    // (Milwaukee, 5th Street and Chase Avenue: on the walks of the paved place there, pave_chase)
    if (CHASE_ON && J.ctrl == 2 && m_abs(J.x - CHASE_JUNCTION.x) < 6 && m_abs(J.z - CHASE_JUNCTION.z) < 6) return CHASE_SIGNAL[k & 3];
    double sa = (k & 1) ? 1 : -1, sb = (k & 2) ? 1 : -1;
    return V3{J.x + J.ax * sa * (J.bw + 1.6) + J.bx * sb * (J.aw + 1.6), 0, J.z + J.az * sa * (J.bw + 1.6) + J.bz * sb * (J.aw + 1.6)};
}
// Has the street nearest to a place (by its roadway's edge) sidewalks?
static bool walks_at(const World& w, int idx, double x, double z) {
    const SceneData& sc = *w.scene; double best = 1e18; bool walks = true;
    for (int k = idx < 2 ? 0 : idx - 2; k <= idx + 2 && k < sc.nsec; k++)
        for (int r = sc.roadSec[k]; r < sc.roadSec[k + 1]; r++) {
            const SceneRoad& o = sc.roads[r]; const float* q = sc.rpts + o.first * 2; if (o.kind > 3 || (o.flags & (ROAD_BRIDGE | ROAD_TUNNEL | ROAD_WITH_TRACK))) continue;
            for (int i = 0; i + 1 < o.n; i++, q += 2) {
                const double dx = q[2] - q[0], dz = q[3] - q[1], l2 = dx * dx + dz * dz, u = l2 > 1e-9 ? m_clamp(((x - q[0]) * dx + (z - q[1]) * dz) / l2, 0, 1) : 0, ex = q[0] + dx * u - x, ez = q[1] + dz * u - z, d = m_sqrt(ex * ex + ez * ez) - o.width / 2;
                if (d < best) { best = d; walks = street_edge(o).walks; }
            }
        }
    return walks;
}
static void build_junctions(MeshBuilder& mb, MeshBuilder& lt, const World& w, int idx, V3 anchor) {
    const SceneData& sc = *w.scene;
    if (!sc.junctionSec || idx >= sc.nsec) return;
    pave_init(*w.route);
    Col green = rgb(0.13, 0.20, 0.14), olive = rgb(0.24, 0.27, 0.16), lens = rgb(0.10, 0.10, 0.09);
    for (int j = sc.junctionSec[idx]; j < sc.junctionSec[idx + 1]; j++) {
        const SceneJunction& J = sc.junctions[j];
        V3 a = {J.ax, 0, J.az}, b = {J.bx, 0, J.bz};
        auto ground = [&](V3 p) { p.y = world_road_ground(w, p.x, p.z) + 0.16; return p; };
        auto down = [&](V3 p) { if (walks_at(w, idx, p.x, p.z)) return 0.0; p.y -= 0.16; return 0.16 + post_down(*w.route, p); };      // (a post's foot: on the walk or, where the street there has none, in the ground)
        if (J.ctrl == 2) {
            for (int k = 0; k < 4; k++) {
                V3 f = ground(world_signal_corner(J, k)); const double dn = down(f); f = f - anchor;
                post(mb, f - V3{0, dn, 0}, SIGNAL_POST_H + dn, 0.07, green);
                post(mb, f + V3{0, SIGNAL_POST_H, 0}, SIGNAL_HEAD_H, SIGNAL_HEAD_W / 2, olive);
                mb.quad(f + V3{-0.2, SIGNAL_POST_H + SIGNAL_HEAD_H, -0.2}, f + V3{-0.2, SIGNAL_POST_H + SIGNAL_HEAD_H, 0.2}, f + V3{0.2, SIGNAL_POST_H + SIGNAL_HEAD_H, 0.2}, f + V3{0.2, SIGNAL_POST_H + SIGNAL_HEAD_H, -0.2}, olive);
                V3 faces[4] = {a, a * -1.0, b, b * -1.0};
                for (V3 n : faces)
                    for (int l = 0; l < 3; l++) {                                // the dark lenses
                        V3 cc = f + V3{0, SIGNAL_POST_H + 0.2 + 0.3 * l, 0} + n * (SIGNAL_HEAD_W / 2 + 0.005), x = normalize(cross(V3{0, 1, 0}, n)) * 0.09, y = {0, 0.09, 0};
                        mb.quad(cc - x - y, cc + x - y, cc + x + y, cc - x + y, lens);
                    }
            }
        } else if (J.ctrl == 1) {
            for (int ax = 0; ax < 2; ax++) {
                if (!(ax == 0 ? J.stopA : J.stopB)) continue;
                V3 u = ax == 0 ? a : b; double cross_hw = ax == 0 ? J.bw : J.aw, own_hw = ax == 0 ? J.aw : J.bw;
                for (int sg = -1; sg <= 1; sg += 2) {                            // traffic coming in from the +sg side runs toward -sg
                    V3 fwd = u * -(double)sg, right = {-fwd.z, 0, fwd.x};
                    V3 foot = ground(V3{J.x, 0, J.z} + u * (sg * (cross_hw + 2.6)) + right * (own_hw + 1.1)); foot.y -= down(foot);
                    stop_sign(mb, foot - anchor, fwd * -1.0);
                }
            }
        }
        if (J.ctrl > 0 || populated(w, idx, J.x, J.z)) {                        // a lamp at one corner
            double sa = hash2(j, 41) < 0.5 ? -1 : 1, sb = hash2(j, 42) < 0.5 ? -1 : 1;
            V3 c = V3{J.x, 0, J.z} + a * (sa * (J.bw + 2.3)) + b * (sb * (J.aw + 2.3) * (J.ctrl == 2 ? 1.0 : 1.0));
            if (J.ctrl == 2) c = c + a * (sa * 2.5);                          // clear of the signal post
            double ts, tlat; route_locate(*w.route, c.x, c.z, ts, tlat);
            if (!(tlat > route_left(*w.route, ts) - 9 && tlat < 9) && !pave_blocked(*w.route, c.x, c.z)) {      // (nor in the roadway of one of Milwaukee's paved places)
                V3 rt = normalize(V3{J.x - c.x, 0, J.z - c.z}) * -1.0;
                c = ground(c); lamp_post(mb, lt, c - V3{0, m_max(0.16, down(c)), 0} - anchor, b, rt, ts < ROUTE_SOUTH0 + 4200, ground(V3{J.x, 0, J.z}) + V3{0, 0.08, 0} - anchor);
            }
        }
    }
}

// ---- parking lots ----
// The lots beside shops and works are a guess of the scene builder's (tools/build_scene.py), which asked only after our own line: of 1,242 some 57 lay across another railroad's tracks, their cars on the rails (the owner, 1 January 2027: "why is
// there a building and parking lot on the tracks"). One with a track on the ground in it is not drawn; from the next scene on the builder makes none.
static bool lot_on_track(const SceneData& sc, int l) {
    static Vec<u8> ON; static const SceneData* OF = nullptr; static int GEN = -1; const int n = sc.lotSec[sc.nsec];
    if (OF != &sc || GEN != LINE_GEN || ON.n != n) {
        OF = &sc; GEN = LINE_GEN; ON.n = 0; for (int i = 0; i < n; i++) ON.push(0);
        const double C = 64; struct In { int cx, cz, lot, next; }; static Vec<In> IN; static int HEAD[1024]; IN.n = 0; for (int& h : HEAD) h = -1;
        auto key = [](int cx, int cz) { return (int)(((u32)cx * 73856093u ^ (u32)cz * 19349663u) & 1023u); };
        for (int i = 0; i < n; i++) {                                // (each lot in the squares it reaches)
            const SceneLot& L = sc.lots[i]; const double r = m_sqrt((double)L.hl * L.hl + (double)L.hw * L.hw) + 2;
            for (int cx = (int)m_floor((L.x - r) / C); cx <= (int)m_floor((L.x + r) / C); cx++) for (int cz = (int)m_floor((L.z - r) / C); cz <= (int)m_floor((L.z + r) / C); cz++) { const int k = key(cx, cz); IN.push(In{cx, cz, i, HEAD[k]}); HEAD[k] = IN.n - 1; }
        }
        for (int i = 0; i < NBRANCH_RAILS; i++) {
            const SceneRail& p = BRANCH_RAILS[i]; if (p.next < 0 || (p.kind & (1 | 8192)) || !rail_here(i)) continue;      // (not one on steel over it, or in a tunnel)
            const SceneRail& q = BRANCH_RAILS[p.next];
            for (int f = 0; f < 3; f++) {
                const double x = p.x + (q.x - p.x) * f / 3, z = p.z + (q.z - p.z) * f / 3; const int cx = (int)m_floor(x / C), cz = (int)m_floor(z / C);
                for (int e = HEAD[key(cx, cz)]; e >= 0; e = IN[e].next) {
                    if (IN[e].cx != cx || IN[e].cz != cz) continue;
                    const SceneLot& L = sc.lots[IN[e].lot]; const double dx = x - L.x, dz = z - L.z;
                    if (m_abs(dx * L.ux + dz * L.uz) < L.hl + 1.5 && m_abs(dz * L.ux - dx * L.uz) < L.hw + 1.5) ON[IN[e].lot] = 1;
                }
            }
        }
    }
    return ON[l] != 0;
}
int world_lot_on_track(const World& w, int l) { return lot_on_track(*w.scene, l); }
void lot_emit(MeshBuilder& mb, const World& w, const SceneLot& l, V3 anchor, bool paved) {
    const RouteData& rd = *w.route;
    V3 u = {l.ux, 0, l.uz}, v = {-l.uz, 0, l.ux}, c = {l.x, 0, l.z};
    // On a net of 6 m; where the ground comes up through that between its points (a jagged strip of grass across the gravel yard at Birch Road, 64.55 mi), of 3 m, and what is still
    // wanting made up at the points round it
    int nu = 1, nv = 1; static Vec<double> Y;
    auto at = [&](int i, int j) { return c + u * (-l.hl + 2 * l.hl * i / nu) + v * (-l.hw + 2 * l.hw * j / nv); };
    for (double step = 6; step >= 3 && paved; step /= 2) {
        nu = (int)(l.hl * 2 / step) + 1; nv = (int)(l.hw * 2 / step) + 1; Y.n = 0;
        for (int j = 0; j <= nv; j++) for (int i = 0; i <= nu; i++) { const V3 p = at(i, j); Y.push(world_stand(rd, p.x, p.z) + 0.10); }
        if (LEAN) break;
        double most = 0; static const double Q[7][2] = {{0.5, 0.5}, {0.5, 0}, {0, 0.5}, {0.67, 0.33}, {0.33, 0.67}, {0.25, 0.25}, {0.75, 0.75}};      // (places in a cell, which is two triangles either side of the line from its first corner to its last)
        for (int j = 0; j < nv; j++) for (int i = 0; i < nu; i++) for (const auto& q : Q) {
            double &y00 = Y[j * (nu + 1) + i], &y10 = Y[j * (nu + 1) + i + 1], &y01 = Y[(j + 1) * (nu + 1) + i], &y11 = Y[(j + 1) * (nu + 1) + i + 1];
            const double y = q[0] >= q[1] ? y00 + (y10 - y00) * q[0] + (y11 - y10) * q[1] : y00 + (y11 - y01) * q[0] + (y01 - y00) * q[1]; const V3 o = at(i, j), p = o + (at(i + 1, j) - o) * q[0] + (at(i, j + 1) - o) * q[1];
            const double d = world_stand(rd, p.x, p.z) + 0.03 - y; most = m_max(most, d); if (d > 0 && step <= 3) { y00 += d; y10 += d; y01 += d; y11 += d; }
        }
        if (most <= 0) break;
    }
    Col gravel = snowed(rgb(0.45, 0.44, 0.41), 0.5);
    u32 base = (u32)mb.v.n;
    for (int j = 0; j <= nv && paved; j++)
        for (int i = 0; i <= nu; i++) { V3 p = at(i, j); p.y = Y[j * (nu + 1) + i]; mb.vert(p - anchor, V3{0, 1, 0}, scale(gravel, 0.92 + 0.16 * hash2(i + l.seed, j))); }
    for (int j = 0; j < nv && paved; j++)
        for (int i = 0; i < nu; i++) {
            u32 a = base + (u32)(j * (nu + 1) + i), b = a + 1, d = a + (u32)(nu + 1), e = d + 1;
            mb.tri(a, e, b); mb.tri(a, d, e);
        }
    // cars nose-in along one long edge, here and there (the render quality: plain ones away from the track, or far ahead)
    int carForm = LEAN ? quality().leanCars : 0;
    if (!LEAN && quality().carNear < QUALITY_ALL) { double ts, tl; route_locate(rd, l.x, l.z, ts, tl); carForm = m_abs(tl) > quality().carFar ? 2 : m_abs(tl) > quality().carNear ? 1 : 0; }
    int slots = (int)(l.hl * 2 / 2.9), placed = 0;
    for (int k = 0; k < slots && placed < l.ncars; k++) {
        if (hash2(l.seed, k) > (double)(l.ncars - placed) / (slots - k)) continue;
        V3 p = c + u * (-l.hl + 1.6 + k * 2.9) + v * (l.hw - 3.2);
        p.y = world_stand(rd, p.x, p.z) + 0.10;
        double land; { Undug whole; land = world_ground(rd, p.x, p.z); }                  // (nor a car on the side of a railroad's cutting, or in a landmark's wall: the lots were laid out before some of the landmarks)
        if (!world_wet(rd, p.x, p.z) && land - world_ground(rd, p.x, p.z) < 0.1 && skyline_room(p.x, p.z, 2.4) >= 2.4) car_emit(mb, p - anchor, hash2(l.seed + 9, k) < 0.5 ? v : v * -1.0, placed < l.police ? CAR_POLICE : (int)(hash2(l.seed + 3, k) * 5.99), carForm);
        placed++;
    }
}

// ---- trees ----
// A street elm: a trunk and a crown of faceted lumps, widest toward the top.
// plain: the render quality's tree away from the track, or far ahead (quality.h, treeNear): a trunk of three sides and
// one lump that takes in the crown's two or three; bare, the trunk, its leader and its six limbs without their twigs.
// (inner: one within a wood, of which only the crown is seen, or bare, fewer of its limbs; wide: its crown that much wider)
static void tree(MeshBuilder& mb, V3 base, double H, int seed, bool plain = false, bool inner = false, double wide = 1) {
    Col bark = rgb(0.27, 0.22, 0.17);
    double tr = 0.16 + H * 0.012, th = H * (SE.leaves == LEAF_BARE ? 0.42 : 0.58);      // (in leaf the trunk runs up into the lowest lump, whatever its shape)
    if (inner && SE.leaves != LEAF_BARE) {}
    else if (plain) for (int k = 0; k < 3; k++) {
        double a0 = 2 * PI * k / 3, a1 = 2 * PI * (k + 1) / 3; const double tw = tr * 1.25;      // (three sides as wide across as the five)
        V3 p0 = base + V3{tw * m_cos(a0), -0.3, tw * m_sin(a0)}, p1 = base + V3{tw * m_cos(a1), -0.3, tw * m_sin(a1)};
        V3 q0 = base + V3{tw * 0.6 * m_cos(a0), th, tw * 0.6 * m_sin(a0)}, q1 = base + V3{tw * 0.6 * m_cos(a1), th, tw * 0.6 * m_sin(a1)};
        mb.quad(p1, p0, q0, q1, scale(bark, 0.8 + 0.4 * hash2(seed, k)));
    }
    else for (int k = 0; k < 5; k++) {
        double a0 = 2 * PI * k / 5, a1 = 2 * PI * (k + 1) / 5;
        V3 p0 = base + V3{tr * m_cos(a0), -0.3, tr * m_sin(a0)}, p1 = base + V3{tr * m_cos(a1), -0.3, tr * m_sin(a1)};
        V3 q0 = base + V3{tr * 0.6 * m_cos(a0), th, tr * 0.6 * m_sin(a0)}, q1 = base + V3{tr * 0.6 * m_cos(a1), th, tr * 0.6 * m_sin(a1)};
        mb.quad(p1, p0, q0, q1, scale(bark, 0.8 + 0.4 * hash2(seed, k)));
    }
    if (SE.leaves == LEAF_BARE) {                           // limbs and twigs
        auto stick = [&](V3 a, V3 b, double wd) {
            V3 d = normalize(b - a), u = normalize(cross(d, V3{0.3, 0.2, 0.93})) * wd, v2 = cross(d, u);
            mb.quad(a - u, a + u, b + u * 0.5, b - u * 0.5, bark); mb.quad(a - v2, a + v2, b + v2 * 0.5, b - v2 * 0.5, scale(bark, 0.85));
        };
        V3 top = base + V3{0, th, 0};
        stick(top, base + V3{0, H * 0.86, 0}, tr * 0.45);
        const int limbs = inner ? 3 : 6;
        for (int k = 0; k < limbs; k++) {
            double az = 2 * PI * (k + hash2(seed, 30 + k)) / limbs, out = H * (0.24 + 0.12 * hash2(seed, 40 + k)) * wide;
            V3 from = base + V3{0, th * (0.85 + 0.25 * hash2(seed, 50 + k)), 0};
            V3 end = base + V3{m_cos(az) * out, H * (0.70 + 0.22 * hash2(seed, 60 + k)), m_sin(az) * out};
            stick(from, end, tr * 0.40);
            V3 mid = from + (end - from) * 0.55;
            if (!plain) for (int j = -1; j <= 1; j += 2)
                stick(mid, mid + V3{m_cos(az + j * 0.8) * out * 0.75, H * 0.20, m_sin(az + j * 0.8) * out * 0.75}, tr * 0.22);
        }
        return;
    }
    // icosahedron lumps
    static const double FALL[5][3] = {{0.80, 0.56, 0.12}, {0.76, 0.36, 0.10}, {0.60, 0.19, 0.10}, {0.55, 0.42, 0.15}, {0.36, 0.42, 0.15}};
    const double* leaf = FALL[(int)(hash2(seed, 91) * 4.99)];
    double lr = 0.20, lg = 0.38, lb = 0.15;
    if (SE.leaves == LEAF_NEW) { lr = 0.34; lg = 0.50; lb = 0.18; }
    if (SE.leaves == LEAF_TURNING) { lr = leaf[0] * 0.75; lg = leaf[1] * 0.75; lb = leaf[2] * 0.75; }
    const double t = 1.618;
    static const double iv[12][3] = {{-1, t, 0}, {1, t, 0}, {-1, -t, 0}, {1, -t, 0}, {0, -1, t}, {0, 1, t}, {0, -1, -t}, {0, 1, -t}, {t, 0, -1}, {t, 0, 1}, {-t, 0, -1}, {-t, 0, 1}};
    static const int it[20][3] = {{0, 11, 5}, {0, 5, 1}, {0, 1, 7}, {0, 7, 10}, {0, 10, 11}, {1, 5, 9}, {5, 11, 4}, {11, 10, 2}, {10, 7, 6}, {7, 1, 8},
                                  {3, 9, 4}, {3, 4, 2}, {3, 2, 6}, {3, 6, 8}, {3, 8, 9}, {4, 9, 5}, {2, 4, 11}, {6, 2, 10}, {8, 6, 7}, {9, 8, 1}};
    int lumps = 2 + (seed & 1);
    double tone = 0.85 + 0.3 * hash2(seed, 77);
    if (plain) {                                            // one lump about the middle of the two or three, as wide and as high as they are together
        V3 mid = {0, 0, 0}; double top = 0;
        for (int l = 0; l < lumps; l++) { const double a = 2 * PI * hash2(seed, 20 + l); mid = mid + V3{m_cos(a) * H * 0.13 * l, H * (0.64 + 0.07 * l), m_sin(a) * H * 0.13 * l} * (1.0 / lumps); top = H * (0.64 + 0.07 * l) + H * (0.30 - 0.04 * l) * 0.39; }
        const double r = H * (0.30 + 0.035 * lumps), ry = m_max(top - mid.y, r * 0.39) / (r * 0.78 * 0.50 * 1.618);
        V3 c = base + mid, p[12];
        for (int k = 0; k < 12; k++) {
            double j = 0.75 + 0.5 * hash2(seed, k);
            p[k] = c + V3{iv[k][0] * 0.62 * wide, iv[k][1] * 0.50 * m_max(ry, 1.0), iv[k][2] * 0.62 * wide} * (r * j * 0.78);
        }
        for (int k = 0; k < 20; k++) {
            if (inner && k / 5 == 2) continue;              // (the five faces of its underside)
            V3 A = p[it[k][0]], B = p[it[k][1]], C = p[it[k][2]], n = normalize(cross(B - A, C - A));
            double sh = tone * (0.80 + 0.35 * hash2(seed, k + 40)) * (0.85 + 0.25 * n.y);
            Col col = rgb(lr * sh, lg * sh, lb * sh);
            u32 v = mb.vert(A, n, col); mb.vert(B, n, col); mb.vert(C, n, col);
            mb.tri(v, v + 1, v + 2);
        }
        return;
    }
    for (int l = 0; l < lumps; l++) {
        double r = H * (0.30 - 0.04 * l), a = 2 * PI * hash2(seed, 20 + l);
        V3 c = base + V3{m_cos(a) * H * 0.13 * l, H * (0.64 + 0.07 * l), m_sin(a) * H * 0.13 * l};
        V3 p[12];
        for (int k = 0; k < 12; k++) {
            double j = 0.75 + 0.5 * hash2(seed + l * 13, k);
            p[k] = c + V3{iv[k][0] * 0.62, iv[k][1] * 0.50, iv[k][2] * 0.62} * (r * j * 0.78);
        }
        for (int k = 0; k < 20; k++) {
            V3 A = p[it[k][0]], B = p[it[k][1]], C = p[it[k][2]], n = normalize(cross(B - A, C - A));
            double sh = tone * (0.80 + 0.35 * hash2(seed + l, k + 40)) * (0.85 + 0.25 * n.y);
            Col col = rgb(lr * sh, lg * sh, lb * sh);
            u32 v = mb.vert(A, n, col); mb.vert(B, n, col); mb.vert(C, n, col);
            mb.tri(v, v + 1, v + 2);
        }
    }
}
// Every tree of the world is planted here, whatever has it: a street's or a yard's of the scene, a wood's, a row's between two fields, a farm's, the navy camps', the far city's. None stands in the water, and none in a landmark's
// walls or under its roof (1 January 2027: the Portland Cement Association's laboratories of 1950 were built into a grove that the photographs the fields were traced from still have whole, and its trees came up through their roofs.
// The scene's own trees had been kept out when it is made, the kit's buildings alone asked about; the fields' never). Beside one a tree has grown no wider than the room it has there: it stands where it stood, smaller, and under
// 4 m is left out.
const double TREE_REACH = 0.38, TREE_LEAST = 4.0;      // how far a crown goes to either side, as a share of the tree's height; the least of them, m
void (*WORLD_TREE)(double x, double z, double H, double reach, bool far) = nullptr; bool WORLD_TREES_ANYWHERE = false;
static bool tree_fits(const RouteData& rd, double x, double z, double& H, double& wide) {
    if (tree_wet(rd, x, z)) return false;
    const double reach = TREE_REACH * H * wide, room = WORLD_TREES_ANYWHERE ? reach : skyline_room(x, z, reach); if (room >= reach) return true;
    wide = m_clamp(room / (TREE_REACH * H), m_min(1.0, wide), wide); H = m_min(H, room / (TREE_REACH * wide)); return H >= TREE_LEAST;
}
static void plant(MeshBuilder& mb, const RouteData& rd, double x, double z, V3 anchor, double H, int seed, bool plain, bool inner = false, double wide = 1) {
    if (!tree_fits(rd, x, z, H, wide)) return;
    if (WORLD_TREE) WORLD_TREE(x, z, H, TREE_REACH * H * wide, false);
    tree(mb, V3{x, world_stand(rd, x, z), z} - anchor, H, seed, plain, inner, wide);
}
// A cemetery's stones (tools/build_scene.py places them) and the wall round it: grey granite
// and limestone, a brick wall two metres high. Generic forms.
static void build_stones(MeshBuilder& mb, const World& w, int idx, V3 anchor) {
    const SceneData& sc = *w.scene; const RouteData& rd = *w.route;
    if (idx >= sc.nsec) return;
    const Quality& Q = quality(); const double share = LEAN ? Q.leanStoneShare : Q.stoneShare;
    for (int i = sc.stoneSec[idx]; i < sc.stoneSec[idx + 1]; i++) {
        const SceneStone& st = sc.stones[i];
        // (the render quality: of the plain slabs, a share only where they stand far from the track or far ahead; the
        // larger monuments, which show from further, all stay)
        if (st.type == 0 && share < 1 && hash2(i, 61) >= share) {
            if (LEAN) continue;
            double ts, tl; route_locate(rd, st.x, st.z, ts, tl);
            if (m_abs(tl) > Q.stoneNear) continue;
        }
        if (world_wet(rd, st.x, st.z)) continue;
        double a = st.rot * (2 * PI / 256), h = st.h / 20.0, hs = hash2(i, 3);
        V3 o = V3{st.x, world_stand(rd, st.x, st.z) - 0.1, st.z} - anchor, x = {m_cos(a), 0, m_sin(a)}, z = {-m_sin(a), 0, m_cos(a)}, up = {0, 1, 0};
        Col c = snowed(rgb(0.56 + 0.16 * hs, 0.56 + 0.15 * hs, 0.54 + 0.14 * hs), 0.25, hs);
        auto block = [&](double hx, double hz, double y0, double y1, double top, Col col) {      // top: how much narrower at the top
            V3 b[4] = {o - x * hx - z * hz, o + x * hx - z * hz, o + x * hx + z * hz, o - x * hx + z * hz}, t[4];
            for (int k = 0; k < 4; k++) { V3 d = b[k] - o; t[k] = o + d * top + up * y1; b[k] = b[k] + up * y0; }
            for (int k = 0; k < 4; k++) mb.quad(b[k], b[(k + 1) % 4], t[(k + 1) % 4], t[k], scale(col, k & 1 ? 0.85 : 1.0));
            mb.quad(t[1], t[2], t[3], t[0], scale(col, 1.05));
        };
        if (st.type == 0) block(0.38, 0.11, 0, h, 1, c);
        else if (st.type == 1) { block(0.55, 0.55, 0, 0.6, 1, c); block(0.33, 0.33, 0.6, h, 0.25, c); }
        else if (st.type == 2) { block(0.34, 0.34, 0, 0.35, 1, c); block(0.20, 0.20, 0.35, h, 0.9, c); block(0.30, 0.30, h, h + 0.18, 1, c); }
        else {
            block(1.9, 2.5, 0, 2.9, 1, c);
            V3 r0 = o - z * 2.7 + up * 3.9, r1 = o + z * 2.7 + up * 3.9, e = x * 2.1, d = up * 1.0;           // a gabled roof, and a bronze door
            mb.quad(r0 - e - d, r1 - e - d, r1, r0, scale(c, 0.8)); mb.quad(r1 + e - d, r0 + e - d, r0, r1, scale(c, 0.8));
            V3 dr = o - z * 2.52 + up * 0.1; mb.quad(dr + x * 0.5, dr - x * 0.5, dr - x * 0.5 + up * 2.0, dr + x * 0.5 + up * 2.0, rgb(0.20, 0.24, 0.20));
        }
    }
    Col brick = snowed(rgb(0.47, 0.36, 0.30), 0.1);
    for (int ai = 0; ai < sc.nareas; ai++) {
        const SceneArea& ar = sc.areas[ai];
        if (ar.kind != 0) continue;
        for (int k = 0; k < ar.n; k++) {
            int j = (k + 1) % ar.n;
            V3 p = {sc.apts[(ar.first + k) * 2], 0, sc.apts[(ar.first + k) * 2 + 1]}, q = {sc.apts[(ar.first + j) * 2], 0, sc.apts[(ar.first + j) * 2 + 1]};
            double s, lat; route_locate(rd, (p.x + q.x) / 2, (p.z + q.z) / 2, s, lat);
            if ((int)(s / SECTION_LEN) != idx || m_abs(lat) < 9) continue;
            int n = (int)(length(q - p) / 12) + 1;
            for (int m = 0; m < n; m++) {
                V3 a0 = p + (q - p) * ((double)m / n), a1 = p + (q - p) * ((double)(m + 1) / n);
                a0.y = world_stand(rd, a0.x, a0.z) - 0.2; a1.y = world_stand(rd, a1.x, a1.z) - 0.2;
                a0 = a0 - anchor; a1 = a1 - anchor;
                V3 up = {0, 2.2, 0};
                mb.quad(a0, a1, a1 + up, a0 + up, brick);
            }
        }
    }
}
// (the street and yard trees' old limit, as tools/build_scene.py has it: 430 m from the track, CORNER_REACH - 40 between
// CORNER_S0 and CORNER_S1; and the 410 m over which that tool's own thinning ran, 430 to 840 m)
static const double TREE_OLD_LIMIT = 430.0, TREE_CORNER_LIMIT = 960.0, TREE_CORNER_S0 = 12700.0, TREE_CORNER_S1 = 14950.0, TREE_FAR_TAPER = 410.0;
static void build_trees(MeshBuilder& mb, const World& w, int idx, V3 anchor) {
    const SceneData& sc = *w.scene;
    if (idx >= sc.nsec) return;
    // The render quality (quality.h). A tree beyond treeNear of the track, or in a lean section, is a plain one. And of
    // the street and yard trees beyond the limit they had until 0.2.63 (TREE_OLD_LIMIT from the track; TREE_CORNER_LIMIT
    // at the Sedgwick and North Avenue turns: tools/build_scene.py, which now sets them out to the buildings' reach) a
    // share is kept: treeFarShare0 of them at the limit, falling evenly to treeFarShare1 TREE_FAR_TAPER further out and
    // beyond, so that no edge shows at the limit. Which are kept goes by each tree's place and seed, so the same ones
    // stand at every visit. A tree in a cemetery or a park is not one of those, and stays. (Ultra keeps them all.)
    const Quality& Q = quality(); const double near = Q.treeNear; const bool thin = Q.treeFarShare0 < 1 || Q.treeFarShare1 < 1;
    for (int i = sc.treeSec[idx]; i < sc.treeSec[idx + 1]; i++) {
        const SceneTree& t = sc.trees[i];
        bool plain = LEAN;
        if (thin || (!plain && near < QUALITY_ALL)) {
            double ts, tl; route_locate(*w.route, t.x, t.z, ts, tl); const double d = m_abs(tl);
            const double limit = ts >= TREE_CORNER_S0 && ts <= TREE_CORNER_S1 ? TREE_CORNER_LIMIT : TREE_OLD_LIMIT;
            if (thin && d > limit) {
                const double share = Q.treeFarShare0 + (Q.treeFarShare1 - Q.treeFarShare0) * m_clamp((d - limit) / TREE_FAR_TAPER, 0, 1);
                if (hash2((int)m_floor(t.x * 2) * 7919 + (int)m_floor(t.z * 2), 211 + t.seed) >= share) { const int ak = area_at(t.x, t.z); if (ak != 1 && ak != 2) continue; }
            }
            if (d > near) plain = true;
        }
        const RouteData& rd = *w.route; if (high_platform_by(rd, t.x, t.z, t.size * 0.5 * 0.34)) continue;      // (size: half metres of height; a crown is a third of that wide either way)
        plant(mb, rd, t.x, t.z, anchor, t.size * 0.5, t.seed + i * 7, plain);
    }
}

// ---- railway fixtures ----
static void build_farmland(MeshBuilder& mb, MeshBuilder& cb, const World& w, int idx, V3 anchor, int share, int of);
static void build_woods(MeshBuilder& mb, const World& w, int idx, V3 anchor, int share, int of);
static V3 section_axis(const RouteData& rd, int idx);
// One face of a post, a bar, a box or a wire: lit on the side one sees (gfx.h, LIT_SEEN)
static void facet(MeshBuilder& mb, V3 a, V3 b, V3 c, V3 d, Col col) { mb.quad(a, b, c, d, col, false, true); }
static void post(MeshBuilder& mb, V3 base, double h, double w, Col c) {
    V3 a = base + V3{-w, 0, -w}, b = base + V3{w, 0, -w}, cc = base + V3{w, 0, w}, d = base + V3{-w, 0, w}, up = {0, h, 0};
    facet(mb, a, b, b + up, a + up, c); facet(mb, b, cc, cc + up, b + up, scale(c, 0.85)); facet(mb, cc, d, d + up, cc + up, c); facet(mb, d, a, a + up, d + up, scale(c, 0.85));
}
// Wire fences, the railroad's own and the farms' (their posts are set by whoever draws them): the woven wire from one post to the next, a, b on the ground, seen through
static void fence_wire(MeshBuilder& mb, V3 a, V3 b) { mb.quad(a + V3{0, 0.06, 0}, b + V3{0, 0.06, 0}, b + V3{0, 1.16, 0}, a + V3{0, 1.16, 0}, rgb(0.42, 0.41, 0.38, 0.17), true); }
// a thin post, its light running round it (half the vertices of post())
static void stake(MeshBuilder& mb, V3 base, double h, double w, Col c) {
    const double k = 0.70710678; u32 v = 0;
    for (int i = 0; i < 4; i++) { const V3 n = {i == 1 || i == 2 ? k : -k, 0, i >= 2 ? k : -k}, p = base + n * (w / k); const u32 q = mb.vert(p, n, c); mb.vert(p + V3{0, h, 0}, n, c); if (!i) v = q; }
    for (u32 i = 0; i < 4; i++) { const u32 a = v + i * 2, b = v + (i + 1) % 4 * 2; mb.tri(a, b, b + 1); mb.tri(a, b + 1, a + 1); }
}
// a farm gate shut between its two posts, a, b on the ground: five boards, an upright at each end and a brace
static void farm_gate(MeshBuilder& mb, V3 a, V3 b, Col c) {
    const V3 d = b - a, t = normalize(V3{d.x, 0, d.z}); const double L = length(V3{d.x, 0, d.z}) - 0.24; auto P = [&](double x, double y) { return a + t * (0.12 + x) + V3{0, d.y * x / L + y, 0}; };
    auto board = [&](double x0, double y0, double x1, double y1, double h, double k) { mb.quad(P(x0, y0), P(x1, y1), P(x1, y1 + h), P(x0, y0 + h), scale(c, k)); };
    for (int i = 0; i < 5; i++) board(0, 0.16 + 0.25 * i, L, 0.16 + 0.25 * i, 0.13, 0.94 + 0.03 * ((i * 3) % 5));
    for (int e = 0; e < 2; e++) { const double x = e ? L - 0.12 : 0; mb.quad(P(x, 0.12), P(x + 0.12, 0.12), P(x + 0.12, 1.34), P(x, 1.34), scale(c, 1.06)); }
    board(0.12, 0.20, L - 0.12, 1.10, 0.12, 0.88);
}
// (29 December 2026) The ground of a station placed from its record (src/scene.h; data/stations_1950.json): its house and its lot
// of cars, and 3 m about them. No tree of a wood or of a row between two fields stands there: the fields were traced from the
// same photographs more coarsely than the stations, and at Glenayre the wood's outline takes in the lot beside the house.
// s, lat: the place along the line and to the right of our track.
static bool station_ground(const SceneData& sc, double s, double lat) {
    for (int i = 0; i < sc.nstations; i++) {
        const SceneStation& st = sc.stations[i]; if (!st.side || m_abs(s - st.s) > 400) continue;
        const double l = st.side > 0 ? lat : -TRACK_SPACING - lat;                 // (how far outside the track on the house's side)
        for (int k = 0; k < 2; k++) {
            const StationSpan& sp = k ? st.lot : st.house; if (sp.b <= sp.a) continue;
            const double d = m_max((double)sp.d, k ? 9.1 : 4.1);                    // (as src/sim.cpp stands them: build_stations, recorded)
            if (s > sp.a - 3 && s < sp.b + 3 && l > d - 3 && l < d + sp.w + 3) return true;
        }
    }
    return false;
}
// The farm land beside the track (fields.h): the crops in their rows on the strip's own triangles, the fence on the edge of
// the railroad's land wherever a field lies beyond it, and the trees of the woods, each in the section it lies beside.
static void build_farmland(MeshBuilder& mb, MeshBuilder& cb, const World& w, int idx, V3 anchor, int share, int of) {
    const RouteData& rd = *w.route; const SceneData& sc = *w.scene; const double s0 = idx * SECTION_LEN; const V3 mid = route_frame(rd, s0 + SECTION_LEN / 2).p;
    if (!fields_in(mid.x - 1100, mid.z - 1100, mid.x + 1100, mid.z + 1100)) { FIELD_TRIS.n = 0; return; }
    if (quality_level() != QUALITY_LOW) for (int i = share_at(FIELD_TRIS.n, share, of); i < share_at(FIELD_TRIS.n, share + 1, of); i++) { field_stand(cb, anchor, FIELD_TRIS[i]); field_rows(cb, anchor, FIELD_TRIS[i]); }
    if (share == of - 1) FIELD_TRIS.n = 0;
    const double STEP = 5.0; const Col wood = snowed(rgb(0.60, 0.56, 0.49), 0.1);      // cedar posts a rod apart, and woven wire
    // (it leaves the way to a station's platform open: no bay of it where such a walk passes)
    struct Walk { double x0, z0, x1, z1; }; Vec<Walk> walks; if (!share) for (int r = sc.roadSec[idx > 0 ? idx - 1 : 0]; r < sc.roadSec[idx + 2 <= sc.nsec ? idx + 2 : idx + 1]; r++) {
        const SceneRoad& w5 = sc.roads[r]; const float* q = sc.rpts + w5.first * 2; if (w5.kind != ROAD_PATH) continue;
        for (int i = 0; i + 1 < w5.n; i++) walks.push(Walk{q[i * 2], q[i * 2 + 1], q[i * 2 + 2], q[i * 2 + 3]});
    }
    auto walked = [&](V3 a, V3 b) {
        const double dx = b.x - a.x, dz = b.z - a.z;
        for (int i = 0; i < walks.n; i++) {
            const Walk& k = walks[i]; const double ex = k.x1 - k.x0, ez = k.z1 - k.z0; auto off = [](double px, double pz, double x, double z, double vx, double vz) { const double u = m_clamp(((px - x) * vx + (pz - z) * vz) / m_max(vx * vx + vz * vz, 1e-9), 0, 1), qx = px - x - vx * u, qz = pz - z - vz * u; return qx * qx + qz * qz; };
            const double c0 = dx * (k.z0 - a.z) - dz * (k.x0 - a.x), c1 = dx * (k.z1 - a.z) - dz * (k.x1 - a.x), c2 = ex * (a.z - k.z0) - ez * (a.x - k.x0), c3 = ex * (b.z - k.z0) - ez * (b.x - k.x0);
            if ((c0 * c1 < 0 && c2 * c3 < 0) || m_min(m_min(off(k.x0, k.z0, a.x, a.z, dx, dz), off(k.x1, k.z1, a.x, a.z, dx, dz)), m_min(off(a.x, a.z, k.x0, k.z0, ex, ez), off(b.x, b.z, k.x0, k.z0, ex, ez))) < 1.6 * 1.6) return true;
        }
        return false;
    };
    // (after 0.2.98: nor along a platform with the station's own house and lot behind it. It ran between the two, and at Briergate through the house. After 0.3.0: behind a platform that
    // has none it runs on, where it has room: it had ended in the open beside the platform's end)
    auto platform = [&](double s, int side) {
        for (int q = 0; q < PLAT_PER_SEC && PLAT_SEC && idx < PLAT_NSEC; q++) {
            const int pi = PLAT_SEC[idx * PLAT_PER_SEC + q]; if (pi < 0) break; const StationPlat& p = PLATS[pi]; if (p.side != side || s <= p.s0 || s >= p.s1) continue;
            const SceneStation& st = sc.stations[p.station]; const bool house = st.kind != STATION_HALT && side == (st.side ? st.side : st.name && same_name(st.name, "Briergate") ? -1 : 1);      // (a station with a record: the side its house stands on, src/scene.h)
            if (house || fields_railroad(s, side) < m_abs(p.out) + 2.0) return true;
        }
        return false;
    };
    // (after 0.3.0: nor down a bank into the water. The table breaks a fence where the map has water, but the ground is brought down to it from further back)
    auto wet = [&](V3 p) { return water_drop(rd, p.x, p.z) > 0.8 || world_wet(rd, p.x, p.z) || skyline_room(p.x, p.z, 0.5) < 0.5; };      // (nor in it: the railroad's own fence by the Waukegan River; nor through a landmark)
    // The railroad's own fence (RAIL_FENCE, tools/field_fences.py): from a stretch's one end to its other without a break but the platforms' and the walks' here, a post every 5 m of the line and a stout one at each end. A bay belongs to
    // the section it begins in
    if (!share) for (int i = 0; i < NRAIL_FENCE; i++) {
        const int side = RAIL_FENCE[i].side; const double a = RAIL_FENCE[i].s0 * 0.1, b = RAIL_FENCE[i].s1 * 0.1; if (b <= s0 || a >= s0 + SECTION_LEN) continue;
        auto at = [&](double s) { const Frame f = route_frame(rd, s); V3 p = f.p + f.r * (side * fields_railroad(s, side)); p.y = world_stand(rd, p.x, p.z); return p; };
        auto set = [&](double s, V3 p, bool end) { if (!platform(s, side) && !walked(p, p) && !wet(p)) post(mb, p - anchor + V3{0, -0.3, 0}, end ? 1.72 : 1.55, end ? 0.085 : 0.055, scale(wood, 0.85 + 0.3 * hash2((int)(s * 2), side + 60))); };
        double s = m_max(a, s0); V3 p = at(s); set(s, p, s <= a);
        while (s < b && s < s0 + SECTION_LEN - 0.01) {
            double t = (m_floor(s / STEP + 0.2) + 1) * STEP; if (t > b - 1) t = b;
            const V3 q = at(t); if (!platform((s + t) / 2, side) && !walked(p, q) && !wet(p) && !wet(q)) fence_wire(mb, p - anchor, q - anchor);
            if (t >= b) set(t, q, true); else if (t < s0 + SECTION_LEN - 0.01) set(t, q, false);
            s = t; p = q;
        }
    }
    // The farms' own fences on the fields' boundaries, with their gates (tools/field_fences.py), each bay in the section its first post lies beside: out to where one can be
    // told from a train, and over all the fields for the free camera. The posts and gates go with the crops, which are drawn near the eye and thin away
    const V3 ax = section_axis(rd, idx);
    if (quality_level() != QUALITY_LOW) {
        const double reach = w.roam ? 1010 : 300, fx = m_abs(ax.x) * SECTION_LEN * 0.9 + m_abs(ax.z) * reach, fz = m_abs(ax.z) * SECTION_LEN * 0.9 + m_abs(ax.x) * reach; int el[2048]; const int ne = fences_in(mid.x - fx, mid.z - fz, mid.x + fx, mid.z + fz, el, 2048);
        auto here = [&](V3 p) { if (m_abs((p.x - mid.x) * ax.x + (p.z - mid.z) * ax.z) > SECTION_LEN * 0.9) return false; double s, lat; route_locate(rd, p.x, p.z, s, lat); return s >= s0 && s < s0 + SECTION_LEN && m_abs(lat) < reach; };
        for (int i = 0; i < ne; i++) {
            const int e = el[i]; if (e % of != share) continue;
            FenceRun run[32]; const int nr = fence_runs(e, run, 32);
            for (int r = 0; r < nr; r++) {
                const FenceRun& R = run[r]; const V3 a = {R.x0, 0, R.z0}, d = V3{R.x1, 0, R.z1} - a; const int n = R.gate ? 1 : (int)m_max(1, m_floor(length(d) / 5.03 + 0.5)); V3 last = a; bool had = false, low = false;
                for (int k = 0; k <= n; k++) {
                    V3 p = a + d * ((double)k / n); const bool in = here(p); const int end = k == 0 ? R.end0 : k == n ? R.end1 : 1;
                    if (in || had) p.y = world_stand(rd, p.x, p.z);
                    const bool sunk = (in || had) && wet(p); if (had && !sunk && !low && m_abs(p.y - last.y) < 2.5) { if (R.gate) farm_gate(cb, last - anchor, p - anchor, scale(wood, 0.95 + 0.2 * hash2(e, 7))); else fence_wire(mb, last - anchor, p - anchor); }
                    if (in && !sunk && (end & 3)) stake(cb, p - anchor + V3{0, -0.3, 0}, (end & 3) == 2 ? 1.72 : 1.55, (end & 3) == 2 ? 0.085 : 0.055, scale(wood, 0.85 + 0.3 * hash2(e * 5 + r, k)));
                    if (in && !sunk && (end & 4)) {      // on to the railroad's fence, where its last post stands in that one's line
                        double s, lat; route_locate(rd, p.x, p.z, s, lat); const int side = lat < 0 ? -1 : 1; const double wd = fields_railroad(s, side);
                        if (wd > 0 && m_abs(lat) - wd < 6) { const Frame f = route_frame(rd, s); V3 q = f.p + f.r * (side * wd); q.y = world_stand(rd, q.x, q.z); fence_wire(mb, p - anchor, q - anchor); stake(cb, q - anchor + V3{0, -0.3, 0}, 1.72, 0.085, scale(wood, 0.95)); }
                    }
                    last = p; low = sunk; had = in && k < n;
                }
            }
        }
    }
    build_woods(mb, w, idx, anchor, share, of);
}
// The trees of the fields: the rows between two of them, and the woods.
static void build_woods(MeshBuilder& mb, const World& w, int idx, V3 anchor, int share, int of) {
    const RouteData& rd = *w.route; const SceneData& sc = *w.scene; const double s0 = idx * SECTION_LEN; const V3 mid = route_frame(rd, s0 + SECTION_LEN / 2).p, ax = section_axis(rd, idx);
    if (!fields_in(mid.x - 1100, mid.z - 1100, mid.x + 1100, mid.z + 1100)) return;
    // A wood's trees stand in cells 10.5 m wide, one to a cell near the track; further out fewer, with wider crowns. One further than a
    // crown's reach from the wood's edge is drawn without what nobody sees of it (tree(), inner).
    const double CELL = 10.5, NEAR = 95, hx = m_abs(ax.x) * SECTION_LEN * 0.9 + m_abs(ax.z) * 1010, hz = m_abs(ax.z) * SECTION_LEN * 0.9 + m_abs(ax.x) * 1010; double x0, z0, x1, z1;
    const Quality& Q = quality(); auto far_share = [&](double d) { return d > TREE_OLD_LIMIT ? Q.treeFarShare0 + (Q.treeFarShare1 - Q.treeFarShare0) * m_clamp((d - TREE_OLD_LIMIT) / TREE_FAR_TAPER, 0, 1) : 1.0; };
    // under a high-tension line nothing is let grow tall: no tree within 9 m of its way from tower to tower
    struct Span { double x0, z0, x1, z1; }; Vec<Span> hot; auto close_by = [&](const SceneTower& t) { return m_abs(t.x - mid.x) < 1300 && m_abs(t.z - mid.z) < 1300; };
    for (int i = 0; i < sc.ntowers; i++) { const SceneTower& t = sc.towers[i]; if (t.next >= 0 && close_by(t)) hot.push(Span{t.x, t.z, sc.towers[t.next].x, sc.towers[t.next].z}); }
    auto wired = [&](double x, double z) {
        for (int i = 0; i < hot.n; i++) { const Span& h = hot[i]; const double ex = h.x1 - h.x0, ez = h.z1 - h.z0, u = m_clamp(((x - h.x0) * ex + (z - h.z0) * ez) / m_max(ex * ex + ez * ez, 1e-9), 0, 1), dx = x - h.x0 - ex * u, dz = z - h.z0 - ez * u; if (dx * dx + dz * dz < 81) return true; }
        return false;
    };
    int thick; if (!share) for (int k = 0; field_tree_row(k, x0, z0, x1, z1, thick); k++) {      // the rows of trees between fields
        if (m_max(x0, x1) < mid.x - hx || m_min(x0, x1) > mid.x + hx || m_max(z0, z1) < mid.z - hz || m_min(z0, z1) > mid.z + hz) continue;
        const double dx = x1 - x0, dz = z1 - z0, len = m_sqrt(dx * dx + dz * dz); const int n = (int)(len / (thick > 1 ? 8.0 : 13.0) + 0.5);
        for (int i = 0; i < n; i++) {
            const double t = (i + 0.2 + 0.6 * hash2(k, i + 300)) / n, off = 1.8 * (hash2(i, k + 301) - 0.5) / len, x = x0 + dx * t - dz * off, z = z0 + dz * t + dx * off; double s, lat;
            route_locate(rd, x, z, s, lat); if (s < s0 || s >= s0 + SECTION_LEN) continue;
            const double d = m_abs(lat); if (d < 27 || hash2(k + 9000, i) >= far_share(d) || wired(x, z) || station_ground(sc, s, lat)) continue;      // (clear of the wires beside the track; and of a recorded station's house and lot)
            plant(mb, rd, x, z, anchor, 6.5 + 7.5 * hash2(k * 5 + 2, i), k * 613 + i, LEAN || d > NEAR, false, d > 420 ? 1.25 : 1);
        }
    }
    for (int f = 1; field_box(f, x0, z0, x1, z1); f++) {
        if (field_crop(f) != CROP_WOODS || x0 > mid.x + hx || x1 < mid.x - hx || z0 > mid.z + hz || z1 < mid.z - hz) continue;
        x0 = m_max(x0, mid.x - hx); x1 = m_min(x1, mid.x + hx); z0 = m_max(z0, mid.z - hz); z1 = m_min(z1, mid.z + hz);
        for (int i = (int)m_floor(x0 / CELL); i * CELL < x1; i++)
            for (int j = (int)m_floor(z0 / CELL); j * CELL < z1; j++) {
                if (((i + j * 3) % of + of) % of != share) continue;
                const double x = (i + 0.12 + 0.76 * hash2(i, j + 900)) * CELL, z = (j + 0.12 + 0.76 * hash2(j, i + 1900)) * CELL, dx = x - mid.x, dz = z - mid.z, u = dx * ax.x + dz * ax.z, d0 = m_abs(dz * ax.x - dx * ax.z);
                if (m_abs(u) > SECTION_LEN * 0.9) continue;
                const double keep = (d0 < 180 ? 1 : d0 < 420 ? 0.66 : d0 < 700 ? 0.40 : 0.30) * far_share(d0), wide = d0 < 180 ? 1 : d0 < 420 ? 1.2 : d0 < 700 ? 1.5 : 1.7;
                if (hash2(i + 7000, j) >= keep || field_at(x, z) != f) continue;
                const double off = field_edge_near(x, z, 14); if (off < 2.1 || wired(x, z)) continue;
                double s, lat; route_locate(rd, x, z, s, lat); if (s < s0 || s >= s0 + SECTION_LEN || station_ground(sc, s, lat)) continue;
                const double d = m_abs(lat);
                plant(mb, rd, x, z, anchor, 9.5 + 8.0 * hash2(i * 3 + 1, j), i * 7919 + j, LEAN || d > NEAR, off > 13.5 && d > 40, wide);
            }
    }
    hot.release();
}
// a wire as two crossed strips, so it shows from any side
static void wire(MeshBuilder& mb, V3 a, V3 b, double w, Col c) {
    V3 e = normalize(b - a), s = normalize(cross(e, V3{0, 1, 0})) * w, u = V3{0, w, 0};
    facet(mb, a - s, b - s, b + s, a + s, c); facet(mb, a - u, b - u, b + u, a + u, c);
}
static void beam(MeshBuilder& mb, V3 a, V3 b, double h, double w, Col c) {
    V3 e = normalize(b - a), s = normalize(cross(e, V3{0, 1, 0})) * w, u = V3{0, h, 0};
    facet(mb, a - s + u, b - s + u, b + s + u, a + s + u, c); facet(mb, a - s - u, a + s - u, b + s - u, b - s - u, scale(c, 0.6));
    facet(mb, a - s - u, b - s - u, b - s + u, a - s + u, scale(c, 0.85)); facet(mb, b + s - u, a + s - u, a + s + u, b + s + u, scale(c, 0.85));
}
static void sbox_w(MeshBuilder& mb, V3 lo, V3 hi, Col c) {
    V3 a = {lo.x, lo.y, lo.z}, b = {hi.x, lo.y, lo.z}, cc = {hi.x, lo.y, hi.z}, d = {lo.x, lo.y, hi.z}, up = {0, hi.y - lo.y, 0};
    facet(mb, a, b, b + up, a + up, c); facet(mb, b, cc, cc + up, b + up, c); facet(mb, cc, d, d + up, cc + up, c); facet(mb, d, a, a + up, d + up, c); facet(mb, b + up, cc + up, d + up, a + up, c);
}
// ---- the overhead's supports ----
// A trolley wire is under tension, so between two supports it runs straight. On a curve the
// supports come closer together, so that the straight wire never strays far from the track:
// the gap between supports is set so that the wire's middle stands at most WIRE_MIDDLE inside
// the curve (the middle ordinate of a chord of length L on radius R is L^2 / 8R). Period
// practice did the same with more poles and pull-offs on curves (Pacific Electric, for
// example, cut 150 ft spans to 60 ft even on a 1 degree curve).
static const double WIRE_MIDDLE = 0.18, WIRE_SPAN = 45, WIRE_SPAN_MIN = 11;
static const int WIRE_MAX = 24000;
static double WIRE_S[WIRE_MAX]; static int NWIRE = 0;
// (0.2.34) From where the overhead begins, in Skokie, to just beyond Glen Flora Avenue in Waukegan the line had a
// compound catenary ("primary and secondary messengers and 4/0 grooved trolley": CERA Bulletin 23) hung from steel
// bridges across both tracks; north of there plain wire from wooden poles ("the transition made on the north end of
// Waukegan": the company's General Description of 1958, through Wikipedia). The bridges stood about every 250 ft on
// straight track (the company's structure numbers: one number about every 500 ft, the bridges between with suffixes
// -1 and -2), closer on curves; on the Skokie Valley strip every second one had a tower of the power company's line
// for its east end (the company's cross-section and its photographs of 1926 and later). docs/DATA.md has the sources.
static const double CAT_SPAN = 76.2;
static double CAT_S1 = -1;                     // where the catenary ends (100 m beyond Glen Flora's station); -1: nowhere
static unsigned char SUP_KIND[WIRE_MAX];       // 0 wooden poles; 1 a bridge on two masts; 2 a bridge whose east end is a tower; 3 a bridge on two masts with crossarms for the feeders above;
                                               // 4 on the sharpest curves, every other support: two light lattice poles and steel cross-spans (pull-offs; ASSUMED)
static float SUP_TLAT[WIRE_MAX], SUP_TGND[WIRE_MAX];      // kind 2: the tower's centre, out from our track, and the ground at its foot
static const int ITOWER_MAX = 4096;
static double ITS[ITOWER_MAX]; static float ITL[ITOWER_MAX], ITG[ITOWER_MAX]; static int NIT = 0;     // the towers that carry bridges: along the line, out from it, ground
// ---- the high-tension towers' two forms ----
// The power company's "Cross Section of Skokie Valley Route" (docs/DATA.md) draws two towers of one family, square on:
// the first in the 19 ft strip beside our tracks, a catenary bridge's east end fixed to it, the second 31 ft 6 in east
// of it beyond the ground kept for two more tracks, the same tower on a body 15 ft longer. Everything here is scaled
// from that drawing at 4.90 pixels to the foot (its own dimension line: 33 ft 6 in, 31 ft 6 in and 39 ft 1 in measure
// 165, 154 and 191 pixels; the 19 ft base 92), heights from the ground line at the tower's foot:
//   a body tapering straight from the base to the lowest arm and a shaft of parallel sides above it, 4 ft 10 in wide,
//   in six panels of 5 ft; an arm at the shaft's foot, its middle and its top (15 ft apart: the middle one reaches
//   14 ft 11 in from the tower's middle, the others 11 ft 4 in), each a level foot and an upper member rising to the
//   shaft one panel up; over the top arm a cap with a flat top 12 ft 6 in wide (the first tower's upper members rise
//   to its ends, the second's to its middle, the top's ends standing free); an insulator string from each arm's tip.
//   Every panel has crossed diagonals between level members; in the lower panels a lighter level member a little
//   under the crossing and a centre post from the level above down to the crossing (in one panel of the second tower
//   the post stands on the level below instead), as drawn, panel by panel.
// The first tower's top stands 91 ft (27.8 m) up, its arms at 58, 73 and 88 ft; the second's 106 ft (32.3 m), its
// arms at 73, 87 and 102 ft. ASSUMED: that the faces along the line are braced as the face the drawing shows; that an
// arm's two foot members and two upper members meet in a point at its tip (the usual form; the drawing is square on).
struct TowerForm {
    double w0, w1;              // half the base, half the shaft
    double arm0, panel;         // the lowest arm's level, where the taper ends; a shaft panel's height (an arm every third)
    double capH, str;           // the cap's flat top above the top arm; an insulator string's length
    int cap;                    // 0: the top arm's upper members rise to the ends of the cap's top; 1: to its middle
    int nlev;                   // the body's panels up to the lowest arm, and of each:
    double lev[8], sub[8];      // the level member at its top; the lighter level member within it (0: none)
    unsigned char post[8];      // its centre post: 1 from the level above down to the crossing, 2 from the level below up to it
};
static const TowerForm TOWER_FORMS[2] = {
    {2.90, 0.74, 17.63, 1.505, 1.09, 2.0, 0, 6, {2.08, 6.66, 10.42, 13.47, 15.77, 17.63}, {0, 4.29, 8.37, 0, 0, 0}, {1, 1, 1, 0, 0, 0}},
    {2.85, 0.74, 22.14, 1.495, 1.21, 2.2, 1, 7, {2.83, 8.15, 13.31, 15.86, 18.35, 20.37, 22.14}, {0, 5.29, 10.70, 0, 0, 0, 0}, {1, 1, 0, 2, 0, 0, 0}},
};
static const double TOWER_ARM[3] = {3.45, 4.55, 3.45}, TOWER_CAPW = 1.90;       // an arm's reach (0 the top one); half the cap's top
// A conductor's sag: the drawing hangs a thin line with a dot 10 ft 10 in below the foot of each lowest insulator string,
// read as the conductor at the middle of a span (ASSUMED: nothing on the drawing says so); the towers stand 500 ft apart.
// A longer span (a tower left out, or a line of today's map with its towers further apart) sags as one of 625 ft, so
// that the lowest conductors keep clear of the catenary bridges under them (ASSUMED).
static const double TOWER_SAG = 0.0217, TOWER_SAG_SPAN = 190.0;
static double tower_arm_y(const TowerForm& f, int arm) { return f.arm0 + (2 - arm) * 3 * f.panel; }
static double tower_half(const TowerForm& f, double above) { return above >= f.arm0 ? f.w1 : f.w0 + (f.w1 - f.w0) * above / f.arm0; }
// Which form each of the scene's towers has (0 the first, 1 the second). The line on the strip that carries the catenary
// bridges (flag 1) is the drawing's first tower. Today's 138 kV line east of it is the second: a tower standing 12 to
// 45 m east of our track within 200 m of one of the strip's, and with it every tower its wires run on to without a
// break, so that a line does not change its towers where it leaves the strip. Every other line (those in Wisconsin, the
// line beside the Niles Center branch south of 20.5 mi) has the first tower's form: ASSUMED, nothing records theirs.
static unsigned char TOWER_KIND[ITOWER_MAX];
static void tower_kinds(const RouteData& rd, const SceneData& sc) {
    static int grp[ITOWER_MAX];
    const int n = sc.ntowers < ITOWER_MAX ? sc.ntowers : ITOWER_MAX;
    auto plain = [&](int i) { return (sc.towers[i].flags & 5) == 0; };
    auto root = [&](int i) { while (grp[i] != i) { grp[i] = grp[grp[i]]; i = grp[i]; } return i; };
    for (int i = 0; i < n; i++) { grp[i] = i; TOWER_KIND[i] = 0; }
    for (int i = 0; i < n; i++) { const int j = sc.towers[i].next; if (j >= 0 && j < n && plain(i) && plain(j)) grp[root(i)] = root(j); }
    for (int i = 0; i < n; i++) {
        if (!plain(i) || TOWER_KIND[root(i)]) continue;
        double ts, tl; route_locate(rd, sc.towers[i].x, sc.towers[i].z, ts, tl);
        if (tl < 12 || tl > 45) continue;
        for (int k = 0; k < n; k++) {
            if (!(sc.towers[k].flags & 1)) continue;
            const double dx = sc.towers[k].x - sc.towers[i].x, dz = sc.towers[k].z - sc.towers[i].z;
            if (dx * dx + dz * dz < 200.0 * 200.0) { TOWER_KIND[root(i)] = 1; break; }
        }
    }
    for (int i = 0; i < n; i++) if (plain(i)) TOWER_KIND[i] = TOWER_KIND[root(i)];
}
static const TowerForm& tower_form(int i) { return TOWER_FORMS[i >= 0 && i < ITOWER_MAX ? TOWER_KIND[i] : 0]; }
static double route_curvature(const RouteData& rd, double s) {        // 1/radius, in plan
    Frame a = route_frame(rd, s - 12), b = route_frame(rd, s + 12);
    double ax = a.t.x, az = a.t.z, bx = b.t.x, bz = b.t.z, la = m_sqrt(ax * ax + az * az), lb = m_sqrt(bx * bx + bz * bz);
    double dx = ax / la - bx / lb, dz = az / la - bz / lb;
    return m_sqrt(dx * dx + dz * dz) / 24;                               // the chord between unit tangents: the turn, closely
}
// where the pole on the right of our line stands: 3.6 m out, and beyond the branch's single track where that lies beside ours
static double right_pole(double s) {
    double u = m_min((s - (NSL_THIRD_TRACK[0] - 30)) / 60.0, (NSL_THIRD_TRACK[1] + 40 - s) / 60.0);
    u = m_clamp(u, 0.0, 1.0);
    return 3.6 + 3.96 * u * u * (3 - 2 * u);
}
// Every place a drawn street lies across the line on the level: where its middle line meets ours, how far along the line
// it runs for each metre out to the side (a slanting street), and half its length along the line, walks and a margin
// included. No pole of the overhead stands in one (0.2.17: they stood in the roadway, as they had in diverging tracks).
static void crossings_scan(const RouteData& rd, const SceneData& sc) {
    XSPOTS.n = 0;
    for (int r = 0; r < sc.roadSec[sc.nsec]; r++) {
        const SceneRoad& road = sc.roads[r];
        if (road.kind > 3 || (road.flags & (ROAD_BRIDGE | ROAD_TUNNEL | ROAD_WITH_TRACK)) || road.n < 2) continue;
        const float* q = sc.rpts + road.first * 2;
        double ps, pl; route_locate(rd, q[0], q[1], ps, pl);
        for (int i = 0; i + 1 < road.n; i++) {
            double ax = q[i * 2], az = q[i * 2 + 1], bx = q[i * 2 + 2], bz = q[i * 2 + 3], len = m_sqrt((bx - ax) * (bx - ax) + (bz - az) * (bz - az));
            double as = ps, al = pl, bs, bl; route_locate(rd, bx, bz, bs, bl); ps = bs; pl = bl;
            if ((al > 0) == (bl > 0) && m_min(m_abs(al), m_abs(bl)) > len + 5) continue;      // the whole piece to one side
            int n = (int)(len / 8) + 1; double s0 = as, l0 = al;
            for (int k = 1; k <= n; k++) {
                double x = ax + (bx - ax) * k / n, z = az + (bz - az) * k / n, s1, l1;
                if (k == n) { s1 = bs; l1 = bl; } else route_locate(rd, x, z, s1, l1);
                if ((l0 > 0) != (l1 > 0) && m_abs(l0) < 40 && m_abs(l1) < 40 && m_abs(s1 - s0) < 80) {
                    double t = l0 / (l0 - l1), at = s0 + (s1 - s0) * t;
                    Frame f = route_frame(rd, at);
                    double ux = (bx - ax) / m_max(len, 1e-6), uz = (bz - az) / m_max(len, 1e-6), ut = ux * f.t.x + uz * f.t.z, ur = ux * f.r.x + uz * f.r.z;
                    if (at > LINE_GROUND && at < ROUTE_STREET0 - 40 && !in_line_street(at, 40) && m_abs(ut) < X_ALONG && m_abs(ur) > 0.05 && route_bridge_weight(rd, at, 8) <= 0) {
                        // on the level? Not where the railway bridges the street or the street the railway; and, unless it is one
                        // of the gated crossings, not where the ground 22 m out either side is far from the rails' height
                        // (the line on a bank or in a cutting, with no bridge drawn)
                        bool ok = true, gated = false;
                        for (int j = 0; j < rd.nspans && ok; j++) if (rd.spans[j].kind == SPAN_BRIDGE && at > rd.spans[j].s0 - 25 && at < rd.spans[j].s1 + 25) ok = false;
                        for (int j = 0; j < sc.novers && ok; j++) if (m_abs(sc.overs[j].s - at) < 40) ok = false;
                        for (int j = 0; j < sc.ncross; j++) if (m_abs(sc.cross[j].s - at) < 40) gated = true;
                        double cx = ax + (bx - ax) * (k - 1 + t) / n, cz = az + (bz - az) * (k - 1 + t) / n, o = 22 / m_abs(ur);
                        if (ok && !gated && (m_abs(world_ground(rd, cx + ux * o, cz + uz * o) - f.p.y) > X_LEVEL || m_abs(world_ground(rd, cx - ux * o, cz - uz * o) - f.p.y) > X_LEVEL)) ok = false;
                        // nor a road that lies along the line: on the tracks' bed for more than 45 m of its length within 90 m either way
                        // (a square crossing of two tracks is on it for 9 m, one at 20 degrees for 27)
                        if (ok) {
                            double on = 0;
                            for (int dir = -1; dir <= 1 && on <= 45; dir += 2) {
                                int seg = i; double px = cx, pz = cz, gone = 0;
                                while (gone < 90 && seg >= 0 && seg + 1 < road.n) {
                                    double ex = q[(dir > 0 ? seg + 1 : seg) * 2], ez = q[(dir > 0 ? seg + 1 : seg) * 2 + 1], dl = m_sqrt((ex - px) * (ex - px) + (ez - pz) * (ez - pz));
                                    if (dl < 3) { px = ex; pz = ez; seg += dir; gone += dl; continue; }
                                    px += (ex - px) * 3 / dl; pz += (ez - pz) * 3 / dl; gone += 3;
                                    double ss, ll; route_locate(rd, px, pz, ss, ll);
                                    double d = m_abs(ll);
                                    for (int tk = 0; tk < ROUTE_TRACKS; tk++) { double tx = route_track(rd, ss, tk); if (tx < TRACK_ABSENT) d = m_min(d, m_abs(ll - tx)); }
                                    if (d < X_HALF) on += 3;
                                }
                            }
                            if (on > 45) ok = false;
                        }
                        if (ok) XSPOTS.push(XSpot{at, ut / ur, (road.width / 2 + X_WALKS + 1.2) / m_abs(ur), (float)cx, (float)cz, r, (float)ux, (float)uz});
                    }
                }
                s0 = s1; l0 = l1;
            }
        }
    }
}
// (0.2.18) Two pieces of one street that meet on the track itself, neither of them crossing it: a crossing all the same.
static void crossings_scan_joints(const RouteData& rd, const SceneData& sc) {
    struct End { int road, at; double x, z, s, lat, ox, oz, olat; };      // an end of a piece near the track; o: the next point in from it
    Vec<End> ends;
    for (int r = 0; r < sc.roadSec[sc.nsec]; r++) {
        const SceneRoad& road = sc.roads[r];
        if (road.kind > 3 || (road.flags & (ROAD_BRIDGE | ROAD_TUNNEL | ROAD_WITH_TRACK)) || road.n < 2) continue;
        const float* q = sc.rpts + road.first * 2;
        for (int end = 0; end < 2; end++) {
            int e = end ? road.n - 1 : 0, nb = end ? road.n - 2 : 1; double s, lat, os, olat;
            route_locate(rd, q[e * 2], q[e * 2 + 1], s, lat);
            if (m_abs(lat) > 12 || s < LINE_GROUND || s > ROUTE_STREET0 - 40 || in_line_street(s, 40)) continue;
            route_locate(rd, q[nb * 2], q[nb * 2 + 1], os, olat);
            ends.push(End{r, e, q[e * 2], q[e * 2 + 1], s, lat, q[nb * 2], q[nb * 2 + 1], olat});
        }
    }
    for (int a = 0; a < ends.n; a++) for (int b = a + 1; b < ends.n; b++) {
        const End& A = ends[a]; const End& B = ends[b];
        if (A.road == B.road || (A.x - B.x) * (A.x - B.x) + (A.z - B.z) * (A.z - B.z) > 2.0 * 2.0) continue;
        if ((A.olat > A.lat) == (B.olat > B.lat) || (A.olat > 0) == (B.olat > 0)) continue;                 // the two go off to opposite sides of the line
        bool have = false;
        for (int k = 0; k < XSPOTS.n && !have; k++) have = m_abs(XSPOTS[k].s - A.s) < 25 && (XSPOTS[k].cx - A.x) * (XSPOTS[k].cx - A.x) + (XSPOTS[k].cz - A.z) * (XSPOTS[k].cz - A.z) < 25 * 25;
        if (have) continue;
        double ux = B.ox - A.ox, uz = B.oz - A.oz, ul = m_sqrt(ux * ux + uz * uz);
        if (ul < 1) continue;
        ux /= ul; uz /= ul;
        Frame f = route_frame(rd, A.s);
        double ut = ux * f.t.x + uz * f.t.z, ur = ux * f.r.x + uz * f.r.z;
        if (m_abs(ut) >= X_ALONG || m_abs(ur) < 0.05 || route_bridge_weight(rd, A.s, 8) > 0) continue;
        bool ok = true, gated = false;
        for (int j = 0; j < rd.nspans && ok; j++) if (rd.spans[j].kind == SPAN_BRIDGE && A.s > rd.spans[j].s0 - 25 && A.s < rd.spans[j].s1 + 25) ok = false;
        for (int j = 0; j < sc.novers && ok; j++) if (m_abs(sc.overs[j].s - A.s) < 40) ok = false;
        for (int j = 0; j < sc.ncross; j++) if (m_abs(sc.cross[j].s - A.s) < 40) gated = true;
        double o = 22 / m_abs(ur), at = A.s - A.lat * (ut / ur);                                             // where the street's line meets ours
        if (ok && !gated && (m_abs(world_ground(rd, A.x + ux * o, A.z + uz * o) - f.p.y) > X_LEVEL || m_abs(world_ground(rd, A.x - ux * o, A.z - uz * o) - f.p.y) > X_LEVEL)) ok = false;
        const double width = m_max(sc.roads[A.road].width, sc.roads[B.road].width);
        if (ok) XSPOTS.push(XSpot{at, ut / ur, (width / 2 + X_WALKS + 1.2) / m_abs(ur), (float)(A.x - ux * A.lat / ur), (float)(A.z - uz * A.lat / ur), -1, (float)ux, (float)uz});
    }
    ends.release();
}
// the stretch of the line (lo to hi) that a street takes up at s for anything standing between latA and latB out from our track
static bool street_across(double s, double latA, double latB, double& lo, double& hi) {
    bool hit = false;
    for (int i = 0; i < XSPOTS.n; i++) {
        const XSpot& x = XSPOTS[i];
        if (m_abs(x.s - s) > 200) continue;
        double a = x.s + m_min(latA * x.slope, latB * x.slope) - x.half, b = x.s + m_max(latA * x.slope, latB * x.slope) + x.half;
        if (s <= a || s >= b) continue;
        if (!hit) { lo = a; hi = b; hit = true; } else { lo = m_min(lo, a); hi = m_max(hi, b); }
    }
    return hit;
}
// The deck of a street carried over the line, as the stretch of the line it covers (0.2.94: a wire support stood in the roadway
// on the bridge at 39.79 mi). The record's place is to the nearest 10 m: the street's own line, where it crosses ours, is taken.
static bool deck_across(const RouteData& rd, const SceneData& sc, double s, double latA, double latB, double& lo, double& hi) {
    for (int o = 0; o < sc.novers; o++) {
        const SceneOver& ov = sc.overs[o];
        if (m_abs(ov.s - s) > 60) continue;
        const Frame f = route_frame(rd, ov.s); const V3 t = level(f.t), r = level(f.r);
        const double ul = m_sqrt(ov.ux * ov.ux + ov.uz * ov.uz), ur0 = (ov.ux * r.x + ov.uz * r.z) / ul;
        if (m_abs(ur0) < 0.3) continue;                                          // (almost along the track: no such bridge is drawn)
        double at = 0, slope = (ov.ux * t.x + ov.uz * t.z) / ul / ur0, ur = ur0, width = 9, best = 45;
        for (int k = (int)(ov.s / SECTION_LEN) - 1; k <= (int)(ov.s / SECTION_LEN) + 1; k++) {
            if (k < 0 || k >= sc.nsec) continue;
            for (int i = sc.roadSec[k]; i < sc.roadSec[k + 1]; i++) {
                const SceneRoad& road = sc.roads[i]; const float* q = sc.rpts + road.first * 2;
                if (road.kind > 3) continue;
                for (int j = 0; j + 1 < road.n; j++) {
                    const double ax = q[j * 2] - f.p.x, az = q[j * 2 + 1] - f.p.z, bx = q[j * 2 + 2] - f.p.x, bz = q[j * 2 + 3] - f.p.z;
                    const double la = ax * r.x + az * r.z, lb = bx * r.x + bz * r.z, sa = ax * t.x + az * t.z, sb = bx * t.x + bz * t.z, l = m_sqrt((lb - la) * (lb - la) + (sb - sa) * (sb - sa));
                    if ((la < 0) == (lb < 0) || l < 1e-6 || m_abs(lb - la) < 0.3 * l) continue;
                    const double al = sa + (sb - sa) * (la / (la - lb));
                    if (m_abs(al) < best) { best = m_abs(al); at = al; slope = (sb - sa) / (lb - la); ur = (lb - la) / l; width = road.width; }
                }
            }
        }
        const double half = (width / 2 + 1.8 + 0.9) / m_abs(ur);                  // the deck with its walks, and a mast clear of it
        lo = ov.s + at + m_min(latA * slope, latB * slope) - half; hi = ov.s + at + m_max(latA * slope, latB * slope) + half;
        if (s > lo && s < hi) return true;
    }
    return false;
}
static void wire_supports(const RouteData& rd, const SceneData& sc) {
    double end = (rd.n - 1) * rd.step - 10, s = LINE == LINE_MAIN ? (m_floor(third_rail_end() / SECTION_LEN) + 1) * SECTION_LEN + 25 : 25;
    NWIRE = 0;
    // where the catenary ends, and the towers that carry its bridges, in order along the line (not one whose bridge
    // would stand in a street or on a railway bridge: that tower stands on its own, and a bridge on two masts is nearby)
    CAT_S1 = -1; NIT = 0; tower_kinds(rd, sc);
    for (int i = 0; i < sc.nstations; i++) if (sc.stations[i].name && same_name(sc.stations[i].name, "Glen Flora")) CAT_S1 = sc.stations[i].s + 100;
    for (int i = 0; i < sc.ntowers && NIT < ITOWER_MAX; i++) {
        const SceneTower& tw = sc.towers[i];
        if (!(tw.flags & 1)) continue;
        double ts, tl; route_locate(rd, tw.x, tw.z, ts, tl);
        if (ts < s || ts >= CAT_S1) continue;
        double lo, hi; bool clear = !street_across(ts, route_left(rd, ts) - 4.6, right_pole(ts) + 1.0, lo, hi) && !deck_across(rd, sc, ts, route_left(rd, ts) - 4.6, right_pole(ts) + 1.0, lo, hi);
        for (int j = 0; j < rd.nspans && clear; j++) if (rd.spans[j].kind == SPAN_BRIDGE && ts > rd.spans[j].s0 - 4 && ts < rd.spans[j].s1 + 4) clear = false;
        if (!clear) continue;
        int j = NIT++;
        while (j > 0 && ITS[j - 1] > ts) { ITS[j] = ITS[j - 1]; ITL[j] = ITL[j - 1]; ITG[j] = ITG[j - 1]; j--; }
        ITS[j] = ts; ITL[j] = (float)tl; ITG[j] = (float)world_ground(rd, tw.x, tw.z);
    }
    // A bridge has crossarms of its own for the feeders (bridge "9" in the company's photograph) wherever the high-tension
    // line's towers do not carry the wire, a power line running beside the track or not (0.2.54: before, one within 45 m
    // left the bridges plain, as if the feeders rode on it, and a long stretch of the Niles Center branch had no feeders).
    int it = 0;
    while (s < end && NWIRE < WIRE_MAX) {
        if (LINE != LINE_MAIN && line_third_rail(s)) { s += 5; continue; }      // a line's stretches of third rail: no wire
        double aside = 0;                                                        // moved from its place in a road bridge's deck to beside it: the next keeps its own
        { double lo, hi; if (deck_across(rd, sc, s, route_left(rd, s) - 4.6, right_pole(s) + 1.0, lo, hi)) { aside = (s - lo < hi - s ? lo : hi) - s; s += aside; } }
        const bool cat = s < CAT_S1;
        while (it < NIT && ITS[it] < s - 0.5) it++;
        bool onTower = cat && it < NIT && ITS[it] - s <= 0.5;
        if (!onTower) {
            // not in a street: at its near side if that leaves a span worth having, else at its far side
            { double lo, hi;
              for (int pass = 0; pass < 3 && street_across(s, route_left(rd, s) - 4.6, right_pole(s) + 1.0, lo, hi); pass++)
                  s = (NWIRE == 0 || lo - WIRE_S[NWIRE - 1] >= WIRE_SPAN_MIN) && pass == 0 ? lo : hi;
              if (pave_nosupport(rd, s, lo, hi)) s = NWIRE == 0 || lo - WIRE_S[NWIRE - 1] >= WIRE_SPAN_MIN ? lo : hi; }
            if (cat) {
                // nor on a railway bridge: a catenary bridge's masts stand on the ground before or after it
                for (int j = 0; j < rd.nspans; j++)
                    if (rd.spans[j].kind == SPAN_BRIDGE && s > rd.spans[j].s0 - 4 && s < rd.spans[j].s1 + 4)
                        s = (NWIRE == 0 || rd.spans[j].s0 - 4 - WIRE_S[NWIRE - 1] >= WIRE_SPAN_MIN) ? rd.spans[j].s0 - 4 : rd.spans[j].s1 + 4;
                if (it < NIT && s > ITS[it] - 8) { s = ITS[it]; onTower = true; }       // brought up to (or past) a tower: the bridge is the tower's
            }
        }
        if (s >= end) break;
        WIRE_S[NWIRE] = s;
        if (!cat) SUP_KIND[NWIRE] = 0;
        else if (onTower) { SUP_KIND[NWIRE] = 2; SUP_TLAT[NWIRE] = ITL[it]; SUP_TGND[NWIRE] = ITG[it]; }
        else {
            bool beside = it < NIT && ITS[it] - s < 340 && it > 0 && s - ITS[it - 1] < 340;     // between two towers (one may be missing)
            SUP_KIND[NWIRE] = beside ? 1 : 3;                                                 // else the feeders ride on its masts
        }
        if (cat && !onTower && NWIRE > 0 && s - WIRE_S[NWIRE - 1] < 30 && SUP_KIND[NWIRE - 1] >= 1 && SUP_KIND[NWIRE - 1] <= 3) SUP_KIND[NWIRE] = 4;     // a sharp curve: not a bridge every few metres
        NWIRE++;
        double k = 0;                                                    // the sharpest curve the next span could cover
        if (cat) {
            for (double d = 0; d <= CAT_SPAN; d += 7.5) k = m_max(k, route_curvature(rd, s + d));
            double L = m_clamp(k > 1e-6 ? m_sqrt(8 * WIRE_MIDDLE / k) : CAT_SPAN, WIRE_SPAN_MIN, CAT_SPAN);
            int nx = it + (onTower ? 1 : 0);                             // the next tower ahead: the spans to it divide the way to it evenly
            if (nx < NIT && ITS[nx] - s <= 4.5 * CAT_SPAN && ITS[nx] - s > WIRE_SPAN_MIN) { double D = ITS[nx] - s; int n = (int)(-m_floor(-(D / L - 0.02))); if (n < 1) n = 1; s += D / n; }
            else s += L - aside;
        } else {
            for (double d = 0; d <= WIRE_SPAN; d += 7.5) k = m_max(k, route_curvature(rd, s + d));
            double L = k > 1e-6 ? m_sqrt(8 * WIRE_MIDDLE / k) : WIRE_SPAN;
            s += m_clamp(L, WIRE_SPAN_MIN, street_run(s) ? 30.0 : WIRE_SPAN) - aside;      // in the street the span-wire poles stood about 100 ft apart
        }
    }
}
// Where the wire begins it is dead-ended on an anchor back from its first support s (a bridge on the catenary's stretch, two
// poles elsewhere), whose guys come to the ground WIRE_GUY farther back. The anchor stands 14 m back; where it, or the feet
// of its guys, would be in a street, on the street's far side from the wire, the wires reaching over the roadway to it
// (0.2.94: the one at East Prairie Road stood in the middle of the street).
static const double WIRE_GUY = 9;
static double wire_anchor(const RouteData& rd, double s) {
    double a = s - 14, lo = a, hi = a;
    for (int pass = 0; pass < 8; pass++) {
        const double latA = route_left(rd, a) - 5.6, latB = right_pole(a) + 2.0;
        if (street_across(a, latA, latB, lo, hi) || street_across(a - WIRE_GUY, latA, latB, lo, hi) || pave_nosupport(rd, a, lo, hi) || pave_nosupport(rd, a - WIRE_GUY, lo, hi)) a = m_min(lo - 3, a - 0.5);      // (3 m: beyond the crossing's signal)
        else break;
    }
    return a;
}
int world_supports(double s0, double s1, double* s, int* kind, int max) {
    int n = 0;
    for (int k = 0; k < NWIRE && n < max; k++) if (WIRE_S[k] >= s0 && WIRE_S[k] < s1) { s[n] = WIRE_S[k]; kind[n++] = SUP_KIND[k]; }
    return n;
}
static int wire_index(double s) {          // the first support at or beyond s (NWIRE if none)
    int lo = 0, hi = NWIRE;
    while (lo < hi) { int m = (lo + hi) / 2; if (WIRE_S[m] < s) lo = m + 1; else hi = m; }
    return lo;
}
static double wire_lat(const RouteData& rd, double s, int track) { return track == 0 ? 0.0 : route_southbound(rd, s); }
static V3 wire_at_support(const RouteData& rd, int k, int track) {
    Frame f = route_frame(rd, WIRE_S[k]);
    return f.p + f.r * wire_lat(rd, WIRE_S[k], track) + V3{0, WIRE_HEIGHT, 0};
}
bool world_wire_point(const World& w, double s, int dir, V3& p) {
    int k = wire_index(s);
    if (k == 0 || k >= NWIRE) return false;
    int tr = dir > 0 ? 0 : 1;
    V3 a = wire_at_support(*w.route, k - 1, tr), b = wire_at_support(*w.route, k, tr);
    double u = (s - WIRE_S[k - 1]) / (WIRE_S[k] - WIRE_S[k - 1]);
    p = a + (b - a) * u;
    return true;
}
// Where a raised trolley pole of length L from base meets its wire: the pole trails behind its
// base, and its spring-loaded base swivels both ways, so the shoe rides wherever the wire is.
bool world_pole_tip(const World& w, V3 base, double sBase, int dir, double L, V3& tip) {
    V3 q;
    if (!world_wire_point(w, sBase, dir, q) || length(q - base) > L) return false;
    double lo = 0, hi = L;
    if (!world_wire_point(w, sBase - dir * hi, dir, q) || length(q - base) < L) return false;
    for (int it = 0; it < 22; it++) {
        double m = (lo + hi) / 2;
        if (!world_wire_point(w, sBase - dir * m, dir, q)) return false;
        if (length(q - base) < L) lo = m; else hi = m;
    }
    world_wire_point(w, sBase - dir * (lo + hi) / 2, dir, tip);
    return true;
}

// A third rail's track, or none where another track runs within 1.75 m of the rail itself (the
// rail stands 1.02 m from its own track's centre: through a switch it would lie in the other
// track's way, and the real one is broken there).
static int THIRD_K = -1;
static double lat_third(const RouteData& rd, double s) {
    double lat = THIRD_K < 0 ? 0 : trk_drawn(rd, s, THIRD_K);
    if (lat >= TRACK_ABSENT) return lat;
    Frame f = route_frame(rd, s);
    return track_within(f.p + f.r * (lat + (THIRD_K < 0 ? 1.02 : -1.02)), 1.75, THIRD_K + 1, false, 0.5) ? TRACK_ABSENT : lat;
}
// The 'L' over the C&NW's bank (cnw_bank.h, BankOver): one bridge under its two tracks, from bent to bent, curved as they are. Its floor is 0.95 m from the rail to its underside, which leaves 4.95 m over the rails below, and its girders stand up
// beside the tracks. The form is the usual one where the height is short [ASSUMED]; the heights are today's. On the cross girder of the bent at either end a beam as deep as the ordinary girders that end there. `plain`: as it is seen from far off.
static void over_bridge(MeshBuilder& mb, const RouteData& rd, const BankOver& O, V3 anchor, bool plain) {
    const Col steel = rgb(0.25, 0.20, 0.16), lit = scale(steel, 1.3), under = scale(steel, 0.65); const V3 up = {0, 1, 0};
    const double HI = 1.30, LO = -0.95, EDGE = 2.35, HALF = plain ? 0.0 : 0.15, FLOOR = -RAIL_H - TIE_H - 0.06; const int n = plain ? 4 : 10;
    struct At { V3 p, r, t; double l; }; auto at = [&](double u) { const double s = O.a + (O.b - O.a) * u; const Frame f = route_frame(rd, s); return At{f.p - anchor, level(f.r), level(f.t), route_southbound(rd, s)}; };
    auto P = [&](const At& a, int side, double in, double y) { return a.p + a.r * (side > 0 ? EDGE - in : a.l - EDGE + in) + up * y; };      // (in: from the girder's middle inwards)
    for (int j = 0; j < n; j++) {
        const At a = at((double)j / n), b = at((double)(j + 1) / n);
        face4(mb, P(a, -1, 0, FLOOR), P(a, 1, 0, FLOOR), P(b, 1, 0, FLOOR), P(b, -1, 0, FLOOR), up, steel); face4(mb, P(a, -1, 0, LO + 0.15), P(a, 1, 0, LO + 0.15), P(b, 1, 0, LO + 0.15), P(b, -1, 0, LO + 0.15), up * -1.0, under);
        for (int sd = -1; sd <= 1; sd += 2) {
            if (plain) { mb.quad(P(a, sd, 0, LO), P(b, sd, 0, LO), P(b, sd, 0, HI), P(a, sd, 0, HI), steel, false, true); continue; }
            for (int q = -1; q <= 1; q += 2) face4(mb, P(a, sd, HALF * q, q > 0 ? FLOOR : LO), P(b, sd, HALF * q, q > 0 ? FLOOR : LO), P(b, sd, HALF * q, HI), P(a, sd, HALF * q, HI), a.r * (double)(-sd * q), steel);
            face4(mb, P(a, sd, -HALF, HI), P(a, sd, HALF, HI), P(b, sd, HALF, HI), P(b, sd, -HALF, HI), up, lit); face4(mb, P(a, sd, -HALF, LO), P(a, sd, HALF, LO), P(b, sd, HALF, LO), P(b, sd, -HALF, LO), up * -1.0, under);
        }
    }
    if (!plain) {
        const int m = 2 * n; for (int j = 1; j < m; j++) {      // the floor's beams, and the girders' stiffeners at them
            const At c = at((double)j / m); const V3 w = c.t * 0.13;
            face4(mb, P(c, -1, HALF, LO) - w, P(c, 1, HALF, LO) - w, P(c, 1, HALF, LO) + w, P(c, -1, HALF, LO) + w, up * -1.0, scale(under, 0.85));
            for (int q = -1; q <= 1; q += 2) face4(mb, P(c, -1, HALF, LO) + w * (double)q, P(c, 1, HALF, LO) + w * (double)q, P(c, 1, HALF, LO + 0.15) + w * (double)q, P(c, -1, HALF, LO + 0.15) + w * (double)q, c.t * (double)q, under);
            for (int sd = -1; sd <= 1; sd += 2) {
                const V3 v = c.t * 0.05; const double x0 = -HALF, x1 = -HALF - 0.12; face4(mb, P(c, sd, x1, LO) - v, P(c, sd, x1, LO) + v, P(c, sd, x1, HI) + v, P(c, sd, x1, HI) - v, c.r * (double)sd, lit);
                for (int q = -1; q <= 1; q += 2) face4(mb, P(c, sd, x0, LO) + v * (double)q, P(c, sd, x1, LO) + v * (double)q, P(c, sd, x1, HI) + v * (double)q, P(c, sd, x0, HI) + v * (double)q, c.t * (double)q, steel);
            }
        }
    }
    for (int e = 0; e < 2; e++) {
        const At c = at(e); const double hw = -c.l / 2 + EDGE; tbox(mb, c.p + c.r * (c.l / 2), c.t, c.r, 0.16, hw, c.p.y - 2.0, c.p.y + FLOOR - 0.01, steel);
        for (int sd = -1; sd <= 1; sd += 2) tbox(mb, P(c, sd, 0, 0), c.t, c.r, 0.24, HALF + 0.14, c.p.y - 2.0, c.p.y + HI + 0.05, steel);
    }
}
// The outside girders of an ordinary bridge stand above the rails: none where a side track crosses their line.
// (a track that passes under a bridge which keeps its form, KEPT_BRIDGES, crosses nothing)
static bool girder_crossed(double s, V3 p) {
    if (SWEEP_SPANS != 1) return false; const bool kept = kept_bridge(s - 25, s + 25) != nullptr;
    return track_within_but(p, 2.0, -1, true, 0.5, [&](const TrackSeg& g) { return kept && m_max(g.ay, g.by) < p.y - 3.5; });
}
static double lat_girder_r(const RouteData& rd, double s) { Frame f = route_frame(rd, s); return girder_crossed(s, f.p + f.r * 2.3) ? TRACK_ABSENT : 0; }
// (Where the track beside ours ends or begins at once, as at Tower 18, the girder outside it ends with it and the one
// outside ours begins: none is drawn slantwise across from the one line to the other.)
const double SLIM_IN = 0.55;                       // (where a building stands close against it, line_slim: by how much its edge beside the second track is drawn in)
static double lat_girder_l(const RouteData& rd, double s) {
    Frame f = route_frame(rd, s); double l = route_left(rd, s) + SLIM_IN * line_slim(s);
    if (m_abs(route_left(rd, s - 1.3) - route_left(rd, s + 1.3)) > 1.5) return TRACK_ABSENT;
    return girder_crossed(s, f.p + f.r * (l - 2.3)) ? TRACK_ABSENT : l;
}
// ---- the catenary's bridges (0.2.34) ----
// One bridge across the tracks, as the company's cross-section of the Skokie Valley Route and its photographs of 1926
// show it, and a photograph of the same bridges on the Skokie Swift before 2004: a square lattice mast either side
// (or, kind 2, the power company's tower for its east end), a Warren truss girder whose underside stands 27 ft 6 in
// above the rail, curved knee braces in its top corners, and under the girder over each track a hanger with
// insulators from which the primary messenger hangs. Where no power line runs beside the track the masts run up past
// the girder to crossarms for the feeders (kind 3, as in a company photograph of the line). The open lattice is drawn to nb
// (drawn near), the same members as plain solid ones to fb (drawn far), footings, insulators and wires to mb.
static const double GIRDER_LO = 8.35, GIRDER_HI = 9.05, KNEE_R = 1.7, MAST_W = 0.27, GIRDER_W = 0.26;
static double clear_lat(const Frame& fr, double lat, double dir) {      // (as the wooden poles: never in a track that draws away from ours)
    for (int st = 0; st < 18; st++) {
        V3 q = fr.p + fr.r * lat; q.y += 2.0;
        if (!track_within(q, 2.7, -1, true, 6.0)) break;
        lat += dir * 1.0;
    }
    return lat;
}
// a box whose sides run along t and r (horizontal unit vectors), half sizes ht and hr, from y0 to y1 about c (c.y ignored)
static void tbox(MeshBuilder& mb, V3 c, V3 t, V3 r, double ht, double hr, double y0, double y1, Col col) {
    V3 b = {c.x, y0, c.z}, up = {0, y1 - y0, 0};
    V3 p[4] = {b - t * ht - r * hr, b + t * ht - r * hr, b + t * ht + r * hr, b - t * ht + r * hr};
    for (int i = 0; i < 4; i++) facet(mb, p[i], p[(i + 1) & 3], p[(i + 1) & 3] + up, p[i] + up, scale(col, i & 1 ? 0.85 : 1.0));
    facet(mb, p[1] + up, p[2] + up, p[3] + up, p[0] + up, col);
}
// ---- Culverts ----
// (0.3.4; the owner, 28 December 2026, at 88.38 mi: "what is the ditch under the track and why are there no bridges/culverts/whatever there? the roads next to the tracks too";
// 0.3.7: "only a dramatic ravine like that one i mentioned should get them. and everything should get one on that") Where a ravine as deep as that one comes to our bank (CULVERTS) a
// concrete culvert runs through it: on each side an end wall with its opening and two wings, and earth over the pipe behind it as far as the bank does not cover it; and so under every
// street that crosses the same ravine. All of it is found on the ground as it is drawn: along the way the lowest line of the hollow, and out from the way the foot of the bank.
struct CulvertMouth { V3 o, out, along; double h, w, top, d, edge; bool road; };      // o: the middle of the opening's floor, d out from the way's middle; out: away from the way; top: the way's own level; edge: where its bank begins
static Vec<CulvertMouth> CMOUTHS;
// the ground beside a way, d out from its middle: as drawn; under drawn water half a metre below its surface (the mouth stands at the water's edge, with water in it); and a road's own bank,
// 1 in 1.5 from the edge of its shoulder or walk (side_bank), where that lies higher
static double culvert_ground(const RouteData& rd, int idx, double x, double z, bool road, double top, double edge, double d) {
    const double g = stand_from(rd, x, z, idx) + m_max(0.0, stand_wet(rd, idx, x, z) - 0.5); return road ? m_max(g, top - m_max(0.0, d - edge) / 1.5) : g;
}
// one side of a way (sd 1: its right, -1: its left) whose bank begins edge out from its middle, and no further out than reach, looked for from a0 to a1 along it
template <class F> static bool culvert_mouth(const RouteData& rd, int idx, F way, double sd, double edge, double reach, double a0, double a1, bool big, bool road, CulvertMouth& M) {
    V3 o, t; double top, low = 1e9, la = 0; const double least = road ? 0.8 : 1.2;
    auto ground = [&](double a, double d) { way(a, o, t, top); const V3 r = {-t.z, 0, t.x}; return culvert_ground(rd, idx, o.x + r.x * sd * d, o.z + r.z * sd * d, road, top, edge, d); };
    auto land = [&](double a, double d) { way(a, o, t, top); return culvert_ground(rd, idx, o.x - t.z * sd * d, o.z + t.x * sd * d, false, top, edge, d); };      // (without the road's own bank)
    auto wet = [&](double a, double d) { way(a, o, t, top); return stand_wet(rd, idx, o.x - t.z * sd * d, o.z + t.x * sd * d) > 0; };
    for (double a = a0; a <= a1; a += 2) {                       // (where water is drawn: where it comes nearest to the way)
        double g = 1e9, near = 0; for (double d = edge + 2.5; d < m_min(edge + 12, reach + 0.1); d += 2.5) g = m_min(g, ground(a, d));
        if (!road) for (double d = edge; d < reach && !near; d += 1) if (wet(a, d)) near = d;
        g += 0.02 * m_abs(a) - (near > 0 ? 5 - 0.2 * near : 0); if (g < low) { low = g; la = a; }
    }
    if (low > 1e8) return false;
    double d = edge + 0.8, best = d, bg = 1e9; bool found = false;      // the foot of the bank: deep enough, the ground no longer falling away, and off a road's own bank; or down a slope that goes on, as far as the reach
    for (; d < reach && !found; d += 0.25) { const double g = ground(la, d); if (g < bg) { bg = g; best = d; } found = top - g >= least && g - ground(la, d + 2.5) < 0.35 && (!road || g < land(la, d) + 0.05); }
    d = found ? d - 0.25 : best; double floor = ground(la, d), deep = top - floor; if (deep < least) return false;
    auto size = [&]() { M.h = road ? m_clamp((deep - 0.39) / 1.1, 0.4, big ? 2.2 : 1.5) : m_clamp(deep - 1.1, 0.5, big ? 2.2 : 1.5); M.w = big ? m_clamp(M.h * 1.6, 1.4, 3.2) : m_clamp(M.h * 1.25, 0.8, 1.8); };      // (a road's: its wall no higher than the road)
    size(); const double half = M.w / 2 + 0.4 + 0.27 * M.h;      // the wall's ends clear of a bank that lies askew: up to 3.5 m further out, if that clears them
    auto cover = [&](double q) { const double l = ground(la - half, q + 0.1), r = ground(la + half, q + 0.1); return m_max(l, r) - ground(la, q); };
    if (cover(d) > 0.5 * M.h) for (double q = d + 0.25; q < m_min(d + 3.5, reach); q += 0.25) if (cover(q) <= 0.5 * M.h) { d = q; floor = ground(la, d); deep = top - floor; size(); break; }
    M.road = road; ground(la, d); M.top = top; M.out = V3{-t.z, 0, t.x} * sd; M.along = t; M.o = o + M.out * d; M.o.y = floor; M.d = d; M.edge = edge;
    return true;
}
static double road_level(const World& w, int r, double x, double z);
static void culverts_find(const World& w, int idx) {
    const RouteData& rd = *w.route; const SceneData& sc = *w.scene; const double s0 = idx * SECTION_LEN; CMOUTHS.n = 0;
    const V3 mid = route_frame(rd, m_clamp(s0 + SECTION_LEN / 2, 0, route_length(rd))).p;
    for (int c = 0; c < NCULVERTS; c++) {
        const CulvertAt& C = CULVERTS[c]; if (m_abs(C.x - mid.x) > 160 || m_abs(C.z - mid.z) > 160) continue;
        double at, lat; route_locate(rd, C.x, C.z, at, lat); if (m_abs(lat) > 6 || at < s0 || at >= s0 + SECTION_LEN) continue;
        auto ours = [&](double a, V3& o, V3& t, double& top) { const Frame f = route_frame(rd, at + a); o = f.p; t = f.t; t.y = 0; t = normalize(t); top = f.p.y - 0.2; };
        const double lo = m_max(-26, s0 - 7 - at), hi = m_min(26, s0 + SECTION_LEN + 7 - at); CulvertMouth m[2];
        auto reach = [&](int side, double edge) { const double own = fields_railroad(at, side); return own > 0 ? m_clamp(own - 3.0, edge + 3, edge + 22) : edge + 22; };      // (within the railroad's own fence)
        const double left = 3.8 - route_left(rd, at);
        if (!culvert_mouth(rd, idx, ours, 1, 3.8, reach(1, 3.8), lo, hi, C.big, false, m[0]) || !culvert_mouth(rd, idx, ours, -1, left, reach(-1, left), lo, hi, C.big, false, m[1])) continue;
        m[0].h = m[1].h = m_min(m[0].h, m[1].h); m[0].w = m[1].w = m_min(m[0].w, m[1].w); CMOUTHS.push(m[0]); CMOUTHS.push(m[1]);
    }
    // the streets that go over such a ravine (gullies): one under each, on both of its sides, where the street lies in this section
    if (GULLY_FOR != w.scene || GULLY_GEN != LINE_GEN) gullies(w);
    for (int i = 0; i < NGULLY; i++) {
        const GullyWay& G = GULLY[i]; double rs, rl; route_locate(rd, G.x, G.z, rs, rl); if (rs < s0 || rs >= s0 + SECTION_LEN) continue;
        auto way = [&](double a, V3& o, V3& t, double& top) { o = V3{G.x + G.ux * a, 0, G.z + G.uz * a}; t = V3{G.ux, 0, G.uz}; top = road_level(w, G.road, o.x, o.z); };
        CulvertMouth M; const double e = G.half + street_edge(sc.roads[G.road].flags).out;
        for (int sd = -1; sd <= 1; sd += 2) if (culvert_mouth(rd, idx, way, sd, e, e + 10, m_max(G.a0, -12.0), m_min(G.a1, 12.0), G.big, true, M)) CMOUTHS.push(M);
    }
}
static void build_culverts(MeshBuilder& mb, const World& w, int idx, V3 anchor) {
    const RouteData& rd = *w.route; culverts_find(w, idx); const V3 up = {0, 1, 0};
    for (int i = 0; i < CMOUTHS.n; i++) {
        const CulvertMouth& M = CMOUTHS[i]; const V3 o = M.o - anchor; const double y = o.y, jamb = 0.4 + 0.27 * M.h, hw = M.w / 2, head = 0.2 + 0.1 * M.h, ht = hw + jamb, yt = y + M.h + head;
        const Col conc = scale(CONCRETE, 0.92 + 0.08 * hash2(i + idx * 7, 31)), cope = snowed(COPING, 0.6), dark = {15, 14, 13, 255};
        for (int sd = -1; sd <= 1; sd += 2) tbox(mb, o + M.along * (sd * (hw + jamb / 2)) - M.out * 0.2, M.along, M.out, jamb / 2, 0.2, y - 0.8, yt, conc);      // the end wall: beside the opening, and over it
        tbox(mb, o - M.out * 0.2, M.along, M.out, hw, 0.2, y + M.h, yt, conc); tbox(mb, o - M.out * 0.2, M.along, M.out, ht + 0.06, 0.26, yt, yt + 0.14, cope);
        auto face = [&](V3 a, V3 b, V3 c, V3 d, V3 to, Col k) { if (dot(cross(b - a, c - a), to) > 0) mb.quad(a, b, c, d, k); else mb.quad(d, c, b, a, k); };
        const V3 a = o - M.out * 0.17 - M.along * hw, b = o - M.out * 0.17 + M.along * hw; face(a - up * 0.8, b - up * 0.8, b + up * M.h, a + up * M.h, M.out, dark);      // the dark of the opening
        auto ground = [&](V3 p) { const V3 q = p + anchor; return culvert_ground(rd, idx, q.x, q.z, M.road, M.top, M.edge, M.d + dot(p - o, M.out)) - anchor.y; };
        auto lie = [&](V3 q) { const double e = 1.2; return normalize(V3{ground(q - V3{e, 0, 0}) - ground(q + V3{e, 0, 0}), 2 * e, ground(q - V3{0, 0, e}) - ground(q + V3{0, 0, e})}); };
        auto look = [&](V3 p, Col& c, V3& n) {                       // as the ground there is drawn: the section's own, a field's, or a road's bank
            const V3 q = p + anchor; const int f = field_at(q.x, q.z); const bool own = !(M.road && ground(p) > stand_from(rd, q.x, q.z, idx) - anchor.y + 0.1) && stand_look(rd, idx, q.x, q.z, c, n);
            if (!own) { c = shoulder_colour(rd, q.x, q.z, 0.3 * m_clamp((M.top - M.o.y - 0.6) / 0.9, 0, 1)); n = lie(p); }
            if (f) c = field_land(f, q.x, q.z);
        };
        // the earth: level with the wall's top over the pipe, back to where the bank is as high; and down 1 in 1.5 into the ground on both sides of it and behind the wings. It is coloured and lit as the
        // ground where it meets it
        auto crest = [&](V3 q, V3 lean) {                            // a point of its top (it goes on level into the bank)
            Col c; V3 n; look(q, c, n); const double over = m_clamp((q.y - ground(q)) / 0.8, 0, 1); return mb.vert(q, normalize(n * (1 - over) + normalize(up + lean) * over), c);
        };
        auto foot = [&](V3 q, V3 to) {                               // where the slope from there comes down to the ground
            const double h = q.y; double out = 0; V3 p = q; double g = ground(p); while (out < 7 && h - out / 1.5 > g) { out += 0.2; p = q + to * out; g = ground(p); }
            Col c; V3 n; look(p, c, n); p.y = m_min(h, g) - 0.04; return mb.vert(p, n, c);
        };
        struct Wing { V3 e, dir, n; double len, y2, g; } W[2];
        for (int k = 0; k < 2; k++) {                                // the wings: out from the wall's ends, sloping down with the ground
            const double sd = k ? 1 : -1; Wing& q = W[k]; q.e = o + M.along * (sd * ht) - M.out * 0.05; q.dir = normalize(M.out * 0.8 + M.along * (sd * 0.6)); q.n = normalize(M.along * (sd * 0.8) - M.out * 0.6);
            q.len = 0.7 + 0.8 * M.h; q.g = ground(q.e + q.dir * q.len); q.y2 = m_min(m_clamp(y + 0.3, q.g + 0.25, q.g + 1.0), yt - 0.1);
        }
        int n = 1; for (; n < 13; n++) { const V3 m = o - M.out * (0.36 + 0.8 * n); if (m_min(ground(m), m_min(ground(m - M.along * ht), ground(m + M.along * ht))) > yt) break; }
        int top0[3] = {}; for (int k = 0; k <= n; k++) {             // over the pipe
            int top1[3]; for (int e = 0; e < 3; e++) { V3 q = o - M.out * (0.36 + 0.8 * k) + M.along * ((e - 1) * ht); q.y = yt - 0.02; top1[e] = (int)crest(q, M.along * ((e - 1) * 0.3)); }
            if (k) for (int e = 0; e < 2; e++) { mb.tri(top0[e], top0[e + 1], top1[e + 1]); mb.tri(top0[e], top1[e + 1], top1[e]); }
            for (int e = 0; e < 3; e++) top0[e] = top1[e];
        }
        for (int s_ = 0; s_ < 2; s_++) {                             // its two sides: from the wing's end to the wall, round the corner and back along the pipe
            const Wing& q = W[s_]; const V3 side = M.along * (s_ ? 1.0 : -1.0); int c0 = -1, f0 = -1;
            auto next = [&](V3 p, V3 to) { const int c = (int)crest(p, to * 0.35), f = (int)foot(p, to); if (c0 >= 0) { mb.tri(c0, f0, f); mb.tri(c0, f, c); } c0 = c; f0 = f; };
            if (!LEAN) for (int k = 0; k <= 2; k++) { V3 p = q.e + q.dir * (q.len * (1 - k / 2.0)) + q.n * 0.12; p.y = q.y2 + (yt - q.y2) * k / 2.0 - 0.03; next(p, q.n); }
            V3 p = o + side * ht - M.out * 0.36; p.y = yt - 0.02; if (!LEAN) next(p, normalize(q.n + side)); next(p, side);
            for (int k = 1; k <= n; k++) { p = o + side * ht - M.out * (0.36 + 0.8 * k); p.y = yt - 0.02; next(p, side); }
        }
        if (!LEAN) for (const Wing& q : W) {
            const V3 f = q.e + q.dir * q.len; V3 p[8];
            for (int k = 0; k < 2; k++) { const V3 s_ = q.n * (k ? 0.13 : -0.13); p[k * 4] = V3{q.e.x + s_.x, y - 0.8, q.e.z + s_.z}; p[k * 4 + 1] = V3{f.x + s_.x, m_min(q.g, y) - 0.6, f.z + s_.z}; p[k * 4 + 2] = V3{f.x + s_.x, q.y2, f.z + s_.z}; p[k * 4 + 3] = V3{q.e.x + s_.x, yt, q.e.z + s_.z}; }
            face(p[0], p[1], p[2], p[3], q.n * -1.0, conc); face(p[4], p[5], p[6], p[7], q.n, scale(conc, 0.93)); face(p[3], p[2], p[6], p[7], up, cope); face(p[1], p[5], p[6], p[2], q.dir, conc);
        }
    }
}
int world_culverts(const World& w, double s0, double s1, double* out, int cap) {
    int n = 0; const RouteData& rd = *w.route; world_stand_ready(w, s0, s1);
    for (int idx = (int)(s0 / SECTION_LEN); idx * SECTION_LEN < s1 && idx < w.nsections; idx++) {
        road_memo_window(w, idx); culverts_find(w, idx);
        for (int i = 0; i < CMOUTHS.n && n < cap; i++, n++) { const CulvertMouth& M = CMOUTHS[i]; double* q = out + n * 8; route_locate(rd, M.o.x, M.o.z, q[0], q[1]); q[2] = M.o.y; q[3] = M.h; q[4] = M.w; q[5] = M.top; q[6] = M.road; q[7] = M.d; }
    }
    return n;
}
// a flat bar from a to b, half width w, lying in the plane whose normal is n
static void flatbar(MeshBuilder& mb, V3 a, V3 b, V3 n, double w, Col c) {
    V3 sd = normalize(cross(b - a, n)) * w;
    facet(mb, a - sd, b - sd, b + sd, a + sd, c);
}
// where a bridge's masts stand, out from our track (west and east); kind 2: the east "mast" is the tower's face
static void bridge_masts(const RouteData& rd, double s, int kind, double tlat, double tgnd, double& latL, double& latR) {
    Frame f = route_frame(rd, s);
    latL = clear_lat(f, route_left(rd, s) - 3.6, -1);
    latR = kind == 2 ? tlat - tower_half(TOWER_FORMS[0], f.p.y + 0.5 * (GIRDER_LO + GIRDER_HI) - tgnd) : clear_lat(f, right_pole(s), 1);
}
static const double FEED_X[6] = {-1.2, -0.45, 0.45, 1.2, -0.6, 0.6}, FEED_Y[6] = {1.95, 1.95, 1.95, 1.95, 2.75, 2.75};      // a mast's feeder insulators: across, and up from the girder's top
// One bridge about o (a track's centre at rail height; t and r horizontal unit vectors along it and to its right): its
// masts at latL and latR out from o (kind 2: latR is the tower's face) on footings whose tops stand at ybL and ybR, and a
// hanger over each track at hl[0..nh-1]. The main line's bridges, and (0.2.35) those on the Mundelein branch's connections.
static void catenary_bridge_at(MeshBuilder& mb, MeshBuilder& nb, MeshBuilder& fb, V3 o, V3 t, V3 r, double latL, double latR, double ybL, double ybR, const double* hl, int nh, int kind, V3 anchor) {
    const V3 up = {0, 1, 0};
    const Col steel = rgb(0.30, 0.32, 0.33), conc = rgb(0.58, 0.57, 0.53), ins = rgb(0.35, 0.22, 0.16);
    const double yr = o.y, ay = anchor.y;
    auto P = [&](double lat, double y) { return V3{o.x + r.x * lat - anchor.x, y - ay, o.z + r.z * lat - anchor.z}; };
    const double gLo = yr + GIRDER_LO, gHi = yr + GIRDER_HI, ytop = gHi + (kind == 3 ? 3.0 : 0.45);
    for (int side = 0; side < 2; side++) {
        if (side && kind == 2) continue;
        const double lat = side ? latR : latL;
        const double yb = side ? ybR : ybL, y0 = yb + 0.45, h = ytop - y0;
        const V3 c = P(lat, 0);
        tbox(mb, c, t, r, 0.42, 0.42, yb - 0.3 - ay, y0 - ay, conc);                       // the footing
        tbox(fb, c, t, r, MAST_W, MAST_W, y0 - ay, ytop - ay, steel);                      // far: a plain column
        const double e = MAST_W - 0.03;                                                    // near: four corner angles, laced on every face
        const V3 cn[4] = {c - t * e - r * e, c + t * e - r * e, c + t * e + r * e, c - t * e + r * e};
        for (int q = 0; q < 4; q++) post(nb, V3{cn[q].x, y0 - ay, cn[q].z}, h, 0.03, steel);
        const int np = m_max(2.0, (double)(int)(h / 0.55));
        for (int q = 0; q < 4; q++) {
            const V3 a = cn[q], b = cn[(q + 1) & 3], n = normalize(cross(b - a, up));
            for (int j = 0; j < np; j++) {
                double ya = y0 + h * j / np, yc = y0 + h * (j + 1) / np;
                const V3 u0 = j & 1 ? b : a, u1 = j & 1 ? a : b;
                flatbar(nb, V3{u0.x, ya - ay, u0.z}, V3{u1.x, yc - ay, u1.z}, n, 0.022, steel);
                if (j % 3 == 0) flatbar(nb, V3{a.x, ya - ay, a.z}, V3{b.x, ya - ay, b.z}, n, 0.04, steel);
            }
        }
        tbox(nb, c, t, r, MAST_W + 0.02, MAST_W + 0.02, ytop - ay, ytop + 0.05 - ay, steel);   // the cap
        if (kind == 3)                                                                     // crossarms for the feeders, braced
            for (int arm = 0; arm < 2; arm++) {
                const double y = gHi + (arm ? 2.75 : 1.95), half = arm ? 0.75 : 1.35;
                beam(mb, P(lat - half, y), P(lat + half, y), 0.06, 0.05, steel);
                for (int q = 0; q < 6; q++) if ((q >= 4) == (arm == 1)) tbox(mb, P(lat + FEED_X[q], 0), t, r, 0.07, 0.07, y + 0.06 - ay, y + 0.24 - ay, ins);
                if (!arm) for (int sd = -1; sd <= 1; sd += 2) {
                    V3 pv = P(lat + sd * MAST_W, y - 0.9);
                    for (int q = 1; q <= 4; q++) { double th = q / 4.0 * 1.5707963; V3 pq = P(lat + sd * (MAST_W + 0.9 * (1 - m_cos(th))), y - 0.9 + 0.9 * m_sin(th)); flatbar(nb, pv, pq, t, 0.025, steel); pv = pq; }
                }
            }
    }
    // the girder: two Warren trusses, laced together top and bottom (far: one plain beam)
    const double gA = latL - MAST_W, gB = kind == 2 ? latR + 0.25 : latR + MAST_W;
    tbox(fb, P(0.5 * (gA + gB), 0), t, r, GIRDER_W, 0.5 * (gB - gA), gLo - ay, gHi - ay, steel);
    const int npn = m_max(4.0, (double)(int)((gB - gA) / 0.7 + 0.5));
    for (int fc = -1; fc <= 1; fc += 2) {
        const V3 o = t * (fc * (GIRDER_W - 0.03));
        beam(nb, P(gA, gHi - 0.05) + o, P(gB, gHi - 0.05) + o, 0.05, 0.035, steel);
        beam(nb, P(gA, gLo + 0.05) + o, P(gB, gLo + 0.05) + o, 0.05, 0.035, steel);
        for (int j = 0; j < npn; j++) {
            double l0 = gA + (gB - gA) * j / npn, l1 = gA + (gB - gA) * (j + 1) / npn;
            flatbar(nb, P(l0, j & 1 ? gHi - 0.05 : gLo + 0.05) + o, P(l1, j & 1 ? gLo + 0.05 : gHi - 0.05) + o, t, 0.03, steel);
        }
    }
    for (int j = 0; j < npn; j++) {
        double l0 = gA + (gB - gA) * j / npn, l1 = gA + (gB - gA) * (j + 1) / npn, w = GIRDER_W - 0.03;
        for (int tb = 0; tb < 2; tb++) {
            double y = tb ? gHi - 0.03 : gLo + 0.03;
            flatbar(nb, P(l0, y) + t * (j & 1 ? w : -w), P(l1, y) + t * (j & 1 ? -w : w), up, 0.022, steel);
        }
    }
    // knee braces in the top corners: a quarter circle from the mast's (or the tower's) face to the girder's underside,
    // two curved angles with struts to the corner (far: one curved bar)
    for (int side = 0; side < 2; side++) {
        const double face = side ? (kind == 2 ? latR : latR - MAST_W) : latL + MAST_W, dir = side ? -1 : 1;
        const double cx = face + dir * KNEE_R, cy = gLo - KNEE_R;
        V3 pv = P(face, cy);
        for (int q = 1; q <= 6; q++) {
            double th = q / 6.0 * 1.5707963;
            V3 pq = P(cx - dir * KNEE_R * m_cos(th), cy + KNEE_R * m_sin(th));
            flatbar(fb, pv, pq, t, 0.06, steel);
            for (int fc = -1; fc <= 1; fc += 2) { V3 o = t * (fc * (GIRDER_W - 0.03)); flatbar(nb, pv + o, pq + o, t, 0.035, steel); }
            if (q == 2 || q == 4) flatbar(nb, pq, P(face, gLo), t, 0.022, steel);
            pv = pq;
        }
    }
    // the messengers' hangers over each track, with their insulators
    for (int tr = 0; tr < nh; tr++) {
        const double lt = hl[tr], yb = gLo - 0.75;
        flatbar(nb, P(lt - 0.35, gLo), P(lt - 0.08, yb), t, 0.025, steel); flatbar(nb, P(lt + 0.35, gLo), P(lt + 0.08, yb), t, 0.025, steel);
        beam(nb, P(lt - 0.34, yb), P(lt + 0.34, yb), 0.03, 0.05, steel);
        for (int q = -1; q <= 1; q += 2) tbox(nb, P(lt + q * 0.2, 0), t, r, 0.09, 0.05, yb - 0.09 - ay, yb + 0.09 - ay, ins);
        flatbar(fb, P(lt, gLo), P(lt, yb), t, 0.06, steel);
        wire(mb, P(lt, yb), P(lt, yr + WIRE_HEIGHT + 1.0), 0.02, ins);                     // the insulator string down to the messenger
    }
}
static void catenary_bridge(MeshBuilder& mb, MeshBuilder& nb, MeshBuilder& fb, const RouteData& rd, double s, int kind, double tlat, double tgnd, V3 anchor) {
    Frame f = route_frame(rd, s);
    const V3 t = normalize(V3{f.t.x, 0, f.t.z}), r = normalize(V3{f.r.x, 0, f.r.z});
    double latL, latR; bridge_masts(rd, s, kind, tlat, tgnd, latL, latR);
    const double yr = f.p.y, ybL = m_max(m_min(yr - 0.8, strip_height(rd, s, latL) - 0.3), yr - 7.0);
    const double ybR = kind == 2 ? 0.0 : m_max(m_min(yr - 0.8, strip_height(rd, s, latR) - 0.3), yr - 7.0);
    const double sb = route_southbound(rd, s), hl[2] = {0.0, sb};
    catenary_bridge_at(mb, nb, fb, f.p, t, r, latL, latR, ybL, ybR, hl, m_abs(sb) > 0.5 ? 2 : 1, kind, anchor);
}
// Between two bridges, over each track: the grooved contact wire and the secondary messenger close above it run straight;
// the primary messenger sags between the bridges, and hangers (drawn near) carry the one from the other.
static void catenary_span(MeshBuilder& mb, MeshBuilder& nb, const RouteData& rd, int k, V3 anchor) {
    const Col copper = rgb(0.24, 0.20, 0.16);
    const int ntr = m_abs(route_southbound(rd, WIRE_S[k])) > 0.5 ? 2 : 1;
    for (int tr = 0; tr < ntr; tr++) {
        V3 c0 = wire_at_support(rd, k - 1, tr) - anchor, c1 = wire_at_support(rd, k, tr) - anchor;
        double len = length(c1 - c0), dip = 0.62 * m_min(1.0, len / CAT_SPAN);
        wire(mb, c0, c1, 0.016, copper);
        wire(mb, c0 + V3{0, 0.22, 0}, c1 + V3{0, 0.22, 0}, 0.011, copper);
        int N = m_max(2.0, (double)(int)(len / 9.5 + 0.5)); V3 pm = c0 + V3{0, 1.0, 0};
        for (int q = 1; q <= N; q++) {
            double u = q / (double)N;
            V3 c = c0 + (c1 - c0) * u, m = c + V3{0, 1.0 - dip * 4 * u * (1 - u), 0};
            wire(mb, pm, m, 0.013, copper);
            if (q < N) wire(nb, m, c + V3{0, 0.22, 0}, 0.007, copper);
            pm = m;
        }
    }
}
// On the sharpest curves every other support is lighter (ASSUMED): a slim lattice pole either side, an upper steel
// cross-span from which the messengers hang, and a lower one with pull-off insulators holding the contact wires to the curve.
static void catenary_pulloff(MeshBuilder& mb, MeshBuilder& nb, MeshBuilder& fb, const RouteData& rd, double s, V3 anchor) {
    Frame f = route_frame(rd, s);
    const V3 t = normalize(V3{f.t.x, 0, f.t.z}), r = normalize(V3{f.r.x, 0, f.r.z}), up = {0, 1, 0};
    const Col steel = rgb(0.30, 0.32, 0.33), conc = rgb(0.58, 0.57, 0.53), ins = rgb(0.35, 0.22, 0.16);
    const double yr = f.p.y, ay = anchor.y, ytop = yr + GIRDER_LO + 0.5, pw = 0.16;
    auto P = [&](double lat, double y) { return V3{f.p.x + r.x * lat - anchor.x, y - ay, f.p.z + r.z * lat - anchor.z}; };
    double latL, latR; bridge_masts(rd, s, 1, 0, 0, latL, latR);
    for (int side = 0; side < 2; side++) {
        const double lat = side ? latR : latL;
        const double yb = m_max(m_min(yr - 0.8, strip_height(rd, s, lat) - 0.3), yr - 7.0), y0 = yb + 0.35, h = ytop - y0;
        const V3 c = P(lat, 0);
        tbox(mb, c, t, r, 0.3, 0.3, yb - 0.3 - ay, y0 - ay, conc);
        tbox(fb, c, t, r, pw, pw, y0 - ay, ytop - ay, steel);
        const double e = pw - 0.02;
        const V3 cn[4] = {c - t * e - r * e, c + t * e - r * e, c + t * e + r * e, c - t * e + r * e};
        for (int q = 0; q < 4; q++) post(nb, V3{cn[q].x, y0 - ay, cn[q].z}, h, 0.022, steel);
        const int np = m_max(2.0, (double)(int)(h / 0.5));
        for (int q = 0; q < 4; q++) {
            const V3 a = cn[q], b = cn[(q + 1) & 3], n = normalize(cross(b - a, up));
            for (int j = 0; j < np; j++) {
                double ya = y0 + h * j / np, yc = y0 + h * (j + 1) / np; const V3 u0 = j & 1 ? b : a, u1 = j & 1 ? a : b;
                flatbar(nb, V3{u0.x, ya - ay, u0.z}, V3{u1.x, yc - ay, u1.z}, n, 0.018, steel);
            }
        }
        tbox(nb, c, t, r, pw + 0.02, pw + 0.02, ytop - ay, ytop + 0.04 - ay, steel);
    }
    wire(mb, P(latL, yr + GIRDER_LO), P(latR, yr + GIRDER_LO), 0.016, steel);                          // the upper cross-span
    wire(mb, P(latL, yr + WIRE_HEIGHT + 0.35), P(latR, yr + WIRE_HEIGHT + 0.35), 0.012, steel);        // the lower, with the pull-offs
    const int ntr = m_abs(route_southbound(rd, s)) > 0.5 ? 2 : 1;
    for (int tr = 0; tr < ntr; tr++) {
        const double lt = tr == 0 ? 0.0 : route_southbound(rd, s);
        wire(mb, P(lt, yr + GIRDER_LO), P(lt, yr + WIRE_HEIGHT + 1.0), 0.012, steel);
        for (int q = -1; q <= 1; q += 2) tbox(mb, P(lt + q * 0.35, 0), t, r, 0.05, 0.09, yr + WIRE_HEIGHT + 0.30 - ay, yr + WIRE_HEIGHT + 0.40 - ay, ins);
        wire(mb, P(lt, yr + WIRE_HEIGHT + 0.35), P(lt, yr + WIRE_HEIGHT), 0.01, steel);
    }
}
static void catenary_support(MeshBuilder& mb, MeshBuilder& nb, MeshBuilder& fb, const RouteData& rd, int k, V3 anchor) {
    const double s = WIRE_S[k]; const int kind = SUP_KIND[k];
    const Col steel = rgb(0.30, 0.32, 0.33), copper = rgb(0.24, 0.20, 0.16);
    if (kind == 4) catenary_pulloff(mb, nb, fb, rd, s, anchor);
    else catenary_bridge(mb, nb, fb, rd, s, kind, SUP_TLAT[k], SUP_TGND[k], anchor);
    if (k > 0 && SUP_KIND[k - 1]) catenary_span(mb, nb, rd, k, anchor);
    int kp = k - 1; if (kp > 0 && SUP_KIND[kp] == 4) kp--;                     // (the feeders pass a pull-off by)
    if (k > 0 && kind == 3 && SUP_KIND[kp] == 3) {                     // the feeders, sagging from bridge to bridge
        Frame f = route_frame(rd, s), fp = route_frame(rd, WIRE_S[kp]);
        double aL, aR, pL, pR; bridge_masts(rd, s, 3, 0, 0, aL, aR); bridge_masts(rd, WIRE_S[kp], 3, 0, 0, pL, pR);
        for (int side = 0; side < 2; side++)
            for (int q = 0; q < 6; q++) {
                V3 a0 = fp.p + fp.r * ((side ? pR : pL) + FEED_X[q]) + V3{0, GIRDER_HI + FEED_Y[q] + 0.25, 0} - anchor;
                V3 a1 = f.p + f.r * ((side ? aR : aL) + FEED_X[q]) + V3{0, GIRDER_HI + FEED_Y[q] + 0.25, 0} - anchor;
                V3 prev = a0;
                for (int j = 1; j <= 3; j++) { double u = j / 3.0; V3 pj = a0 + (a1 - a0) * u + V3{0, -0.55 * 4 * u * (1 - u), 0}; wire(mb, prev, pj, 0.012, copper); prev = pj; }
            }
    }
    if (k == 0) {
        // Where the wire begins: an anchor bridge back from the first (wire_anchor), its masts guyed to the ground, the wires dead-
        // ended on it through strain insulators, and the feeders down the first bridge's masts to switch boxes (generic practice, as at the poles).
        const double sa = wire_anchor(rd, s);
        Frame f = route_frame(rd, s), an = route_frame(rd, sa), gy = route_frame(rd, sa - WIRE_GUY);
        catenary_bridge(mb, nb, fb, rd, sa, 1, 0, 0, anchor);
        double aL, aR, bL, bR; bridge_masts(rd, sa, 1, 0, 0, aL, aR); bridge_masts(rd, s, kind, SUP_TLAT[k], SUP_TGND[k], bL, bR);
        for (int side = 0; side < 2; side++) {
            double lat = side ? aR : aL, out = side ? 1.5 : -1.5;
            V3 top = an.p + an.r * lat + V3{0, GIRDER_HI + 0.3, 0} - anchor, foot = gy.p + gy.r * (lat + out) - anchor; foot.y -= 0.9;
            wire(mb, top, foot, 0.014, steel);
            if (side && kind == 2) continue;
            double ml = side ? bR : bL, o = side ? MAST_W + 0.08 : -(MAST_W + 0.08);
            V3 fb0 = f.p + f.r * (ml + o) - anchor;
            wire(mb, fb0 + V3{0, GIRDER_HI - 0.4, 0}, fb0 + V3{0, 0.4, 0}, 0.02, copper);
            post(mb, f.p + f.r * (ml + o * 2.2) - anchor + V3{0, -0.6, 0}, 1.9, 0.28, rgb(0.24, 0.27, 0.25));
        }
        const int ntr = m_abs(route_southbound(rd, s)) > 0.5 ? 2 : 1;
        for (int tr = 0; tr < ntr; tr++) {
            double lt = wire_lat(rd, s, tr);
            V3 hold = an.p + an.r * lt + V3{0, GIRDER_LO - 0.8, 0} - anchor;
            for (int m = 0; m < 2; m++) {
                V3 endp = f.p + f.r * lt + V3{0, WIRE_HEIGHT + (m ? 1.0 : 0.0), 0} - anchor;
                wire(mb, endp, hold, 0.014, copper);
                for (int q = 1; q <= 2; q++) { V3 c = endp + (hold - endp) * (q / 3.0), e = normalize(hold - endp) * 0.25; beam(mb, c - e, c + e, 0.05, 0.05, rgb(0.30, 0.16, 0.10)); }
            }
        }
    }
}
// How much further down than `foot` a pole at p goes, to stand half a metre in the ground one sees: its top, and the wires on it, stay where they are. (Not where the ground lies
// more than 3 m under it: it stands on a bridge.)
static double pole_sunk(const RouteData& rd, V3 p, double foot) { const double d = foot + 0.5 - world_stand(rd, p.x, p.z); return WORLD_STAND_OLD || d <= 0 || d > 3.5 ? 0 : d; }
static void build_fixtures(MeshBuilder& mb, MeshBuilder& nb, MeshBuilder& fb, const RouteData& rd, V3 anchor, double s0) {
    double s1 = s0 + SECTION_LEN;
    if (!line_on_main(s0) && s1 > route_length(rd)) s1 = m_max(s0, route_length(rd));      // (a line of its own: nothing past the end of its track)
    Col steel = rgb(0.30, 0.32, 0.33), copper = rgb(0.24, 0.20, 0.16), wood = rgb(0.30, 0.24, 0.18), rust = rgb(0.36, 0.25, 0.19);
    // The 'L' had no block signals in 1950: trains ran on sight, spaced by "spacing boards" (a
    // 4 ft post with a white diamond and a black disc at its centre, a lamp below). Their
    // form is from chicago-l.org; one every 180 m, outside our track, is ASSUMED.
    for (double s = m_floor(s0 / 180) * 180 + 90; s < s1 && (s < ROUTE_HOWARD - 200 || !line_on_main(s)); s += 180) {
        if (s < s0 || s < 30) continue;
        Frame f = route_frame(rd, s);
        if (high_platform_at(s, 1.95, 0.5) || track_within(f.p + f.r * 1.95, 2.3, -1, true, 0.5)) continue;       // a station's platform lies there (its floor is lower than the board's top), or a side track leaves here
        V3 o = f.p + f.r * 1.95 - anchor;
        post(mb, o - V3{0, 0.2, 0}, 1.25, 0.035, rgb(0.20, 0.22, 0.21));
        V3 c = o + V3{0, 1.25, 0} - f.t * 0.04, u = {0, 0.21, 0}, r = f.r * 0.21;
        mb.quad(c - u, c + r, c + u, c - r, rgb(0.92, 0.92, 0.88));
        V3 c2 = c - f.t * 0.01; double q = 0.07;
        mb.quad(c2 - V3{0, q, 0}, c2 + f.r * q, c2 + V3{0, q, 0}, c2 - f.r * q, rgb(0.05, 0.05, 0.06));
        sbox_w(mb, o + V3{-0.04, 0.86, -0.04}, o + V3{0.04, 0.96, 0.04}, rgb(0.95, 0.90, 0.72, 0));      // its lamp
    }
    const bool thirdHere = line_third_rail(s0) || line_third_rail(s1 - 0.5), wireHere = !line_third_rail(s0) || !line_third_rail(s1 - 0.5);
    if (thirdHere) {
        // third rail outside each track (CTA practice: uncovered, beside the running rail)
        for (int k = -1; k < ROUTE_TRACKS; k++) {
            double x = k < 0 ? 1.02 : -1.02, lat = 0;
            THIRD_K = k; SWEEP_LAT = lat_third;                      // broken where another track comes within its reach: through every switch
            ProfPt tr[] = {{x - 0.045, 0.03, rust}, {x - 0.045, 0.17, rust}, {x - 0.045, 0.17, rgb(0.55, 0.55, 0.57)}, {x + 0.045, 0.17, rgb(0.55, 0.55, 0.57)}, {x + 0.045, 0.17, rust}, {x + 0.045, 0.03, rust}};
            const double st = track_step(rd, s0, s1);
            sweep(mb, rd, anchor, s0, s1, st, lat, tr, 2, false, 0, 0); sweep(mb, rd, anchor, s0, s1, st, lat, tr + 2, 2, false, 0, 0); sweep(mb, rd, anchor, s0, s1, st, lat, tr + 4, 2, false, 0, 0);
        }
        SWEEP_LAT = nullptr;
    }
    if (wireHere) {
        // Overhead, as period colour photographs of the Skokie Valley line show it: a wooden
        // pole either side of the tracks at each support (every 45 m on straight track, closer
        // on curves), each with crossarms for the feeders near its top, and a span wire between
        // the pair from which the trolley wires hang. Wire and messenger run straight from
        // support to support; the messenger sags between them and hangers carry the wire.
        const double poleTop = WIRE_HEIGHT + 4.2;
        // No pole stands in a track: where one of the other tracks (a branch drawing away from ours) runs through a
        // pole's place, the pole is set farther out, beyond it, and the span wire is that much longer.
        auto clearLat = [&](const Frame& fr, double lat, double dir) {
            for (int st = 0; st < 18; st++) {
                V3 q = fr.p + fr.r * lat; q.y += 2.0;
                if (!track_within(q, 2.7, -1, true, 6.0) && !pave_blocked(rd, q.x, q.z)) break;      // (nor in the roadway of one of Milwaukee's paved places, or the mouth of a street there)
                lat += dir * 1.0;
            }
            return lat;
        };
        for (int k = wire_index(s0); k < NWIRE && WIRE_S[k] < s1; k++) {
            double s = WIRE_S[k];
            Frame f = route_frame(rd, s);
            if (street_run(s) && k > 0) {       // in the street: one wire over each track, hung straight from the span wires (no messenger); poles and spans are drawn with the street
                for (int tr = 0; tr < 2; tr++) wire(mb, wire_at_support(rd, k - 1, tr) - anchor, wire_at_support(rd, k, tr) - anchor, 0.016, copper);
                continue;
            }
            if (SUP_KIND[k]) { catenary_support(mb, nb, fb, rd, k, anchor); continue; }      // the catenary's stretch: a steel bridge (0.2.34)
            double latR = clearLat(f, right_pole(s), 1), latL = clearLat(f, route_left(rd, s) - 3.6, -1), sb = route_southbound(rd, s);
            const double posts[2] = {latR, latL};
            int ntr = m_abs(sb) > 0.5 ? 2 : 1;
            for (double lat : posts) {
                V3 b = f.p + f.r * lat - anchor; b.y -= 0.8;
                const double sunk = pole_sunk(rd, f.p + f.r * lat, f.p.y - 0.8); post(mb, b - V3{0, sunk, 0}, poleTop + 0.8 + sunk, 0.14, wood);
                for (int arm = 0; arm < 2; arm++) {
                    V3 c = b + V3{0, poleTop + 0.3 - arm * 0.75, 0};
                    beam(mb, c - f.r * 1.15, c + f.r * 1.15, 0.07, 0.07, wood);
                    if (k == 0 || SUP_KIND[k - 1]) continue;                    // (none back to the last of the catenary's bridges)
                    Frame fp = route_frame(rd, WIRE_S[k - 1]);
                    double latp = lat > 0 ? clearLat(fp, right_pole(WIRE_S[k - 1]), 1) : clearLat(fp, route_left(rd, WIRE_S[k - 1]) - 3.6, -1);
                    V3 pb = fp.p + fp.r * latp - anchor; pb.y -= 0.8; pb = pb + V3{0, poleTop + 0.3 - arm * 0.75, 0};
                    for (int q = -1; q <= 1; q += 2) {                           // feeders, sagging from pole to pole
                        V3 a0 = pb + fp.r * (q * 0.95) + V3{0, 0.1, 0}, a1 = c + f.r * (q * 0.95) + V3{0, 0.1, 0}, mid = (a0 + a1) * 0.5 + V3{0, -0.4, 0};
                        wire(mb, a0, mid, 0.012, copper); wire(mb, mid, a1, 0.012, copper);
                    }
                }
            }
            wire(mb, f.p + f.r * latL - anchor + V3{0, WIRE_HEIGHT + 1.6, 0}, f.p + f.r * latR - anchor + V3{0, WIRE_HEIGHT + 1.6, 0}, 0.012, steel);
            for (int tr = 0; tr < ntr; tr++) { double lat = wire_lat(rd, s, tr); wire(mb, f.p + f.r * lat - anchor + V3{0, WIRE_HEIGHT + 1.6, 0}, f.p + f.r * lat - anchor + V3{0, WIRE_HEIGHT + 1.0, 0}, 0.010, steel); }
            if (k == 0) {
                // Where the wire begins it is dead-ended: each trolley wire and its messenger run
                // back and up through strain insulators to a span wire between two anchor poles,
                // the poles are guyed to the ground, and the feeders come down the first poles to
                // a switch box and go underground (to the third rail's supply). Generic practice.
                const double sa = wire_anchor(rd, s); Frame an = route_frame(rd, sa), gy = route_frame(rd, sa - WIRE_GUY);
                for (double lat : posts) {
                    V3 b = an.p + an.r * lat - anchor; b.y -= 0.8;
                    post(mb, b, poleTop + 0.8, 0.16, wood);
                    V3 top = b + V3{0, poleTop + 0.4, 0}, foot = gy.p + gy.r * (lat + (lat > 0 ? 1.5 : -1.5)) - anchor; foot.y -= 0.9;
                    wire(mb, top, foot, 0.014, steel);                                           // the guy
                    V3 fb = f.p + f.r * lat - anchor;                                             // feeders down the first pole of the wire
                    wire(mb, fb + f.r * (lat > 0 ? 0.2 : -0.2) + V3{0, poleTop - 0.4, 0}, fb + f.r * (lat > 0 ? 0.2 : -0.2) + V3{0, 0.4, 0}, 0.02, copper);
                    post(mb, fb + f.r * (lat > 0 ? 0.45 : -0.45) + V3{0, -0.6, 0}, 1.9, 0.28, rgb(0.24, 0.27, 0.25));
                }
                wire(mb, an.p + an.r * latL - anchor + V3{0, WIRE_HEIGHT + 2.0, 0}, an.p + an.r * latR - anchor + V3{0, WIRE_HEIGHT + 2.0, 0}, 0.014, steel);
                for (int tr = 0; tr < ntr; tr++) {
                    double lat = wire_lat(rd, s, tr);
                    V3 hold = an.p + an.r * lat - anchor + V3{0, WIRE_HEIGHT + 2.0, 0};
                    for (int m = 0; m < 2; m++) {
                        V3 end = f.p + f.r * lat - anchor + V3{0, WIRE_HEIGHT + (m ? 1.0 : 0.0), 0};
                        wire(mb, end, hold, 0.014, copper);
                        for (int q = 1; q <= 2; q++) { V3 c = end + (hold - end) * (q / 3.0), e = normalize(hold - end) * 0.25; beam(mb, c - e, c + e, 0.05, 0.05, rgb(0.30, 0.16, 0.10)); }      // strain insulators
                    }
                }
                continue;
            }
            for (int tr = 0; tr < ntr; tr++) {
                V3 c0 = wire_at_support(rd, k - 1, tr) - anchor, c1 = wire_at_support(rd, k, tr) - anchor;
                double len = length(c1 - c0), dip = 0.75 * m_min(1.0, len / WIRE_SPAN);
                wire(mb, c0, c1, 0.016, copper);                                 // the contact wire, straight
                int N = len > 30 ? 6 : len > 18 ? 4 : 2; V3 pm = c0 + V3{0, 1.0, 0};
                for (int q = 1; q <= N; q++) {
                    double u = q / (double)N;
                    V3 c = c0 + (c1 - c0) * u, m = c + V3{0, 1.0 - dip * 4 * u * (1 - u), 0};
                    wire(mb, pm, m, 0.014, copper);                              // the messenger, sagging in its own plane
                    if (q < N) wire(mb, m, c, 0.008, copper);                    // hanger
                    pm = m;
                }
            }
        }
    }
    // the pole line along the left of the right of way: two crossarms and their wires.
    // On a bridge the poles are bracketed to the girder.
    // None on the 'L' south of Howard Street, on either line: period photographs of the steel structure (the South Side
    // 'L', the Loop, the North Side main line) show no pole line on it, and on the embankment from Leland Avenue to
    // Howard what stood along the west side was something else, the steel poles of the 'L' freight trolley wire over
    // Track 1 (docs/DATA.md, "No pole line along the 'L'"). It stays on the North Shore's own line north of Howard and
    // on the Evanston 'L' north of Howard, where wooden poles with crossarms carried the trolley wire in 1950.
    const double pspan = 40;
    auto poleAt = [&](double s, V3& base, V3& right) {
        if (s < ROUTE_HOWARD) return -1.0;
        Frame f = route_frame(rd, s);
        // On a bridge or behind a wall the poles stand at the edge of the tracks, and they keep to
        // it all along a stretch with bridges or walls (an embankment crossed by street after
        // street), rather than stepping out to the ground and back at every block. Where the
        // number of tracks changes, the line keeps outside the widest of them nearby.
        bool onBridge = false;
        for (double d = -240; d <= 240 && !onBridge; d += 20) onBridge = route_bridge_weight(rd, s + d, 0) > 0 || walled(rd, s + d, -1);
        // On a bridge itself (as the viaduct over the North Shore Channel) a pole stands on the outside girder
        // where the bridge's edge is at that place, not hung in the air beside a narrower stretch.
        const bool onSteel = route_bridge_weight(rd, s, 0) > 0;
        double left = route_left(rd, s);
        if (!onSteel) for (double d = -120; d <= 120; d += 20) left = m_min(left, route_left(rd, s + d));
        double lat = onSteel ? left - 2.3 : onBridge ? left - 2.25 : left - 9.5;
        if (!onSteel && !onBridge)                                   // not in a track that draws away from ours on this side: beyond it
            for (int st = 0; st < 18; st++) { V3 q = f.p + f.r * lat; q.y += 2.0; if (!track_within(q, 2.7, -1, true, 6.0)) break; lat -= 1.0; }
        base = f.p + f.r * lat; right = f.r;
        // (on the structure it cannot step out: where a track leaves across its place there is no pole, and the wires span on to the next)
        if (onSteel || onBridge) { V3 q = base; q.y += 2.0; if (track_within(q, 2.6, -1, true, 6.0)) return -1.0; }
        base.y = onSteel ? f.p.y - 0.40 : onBridge ? f.p.y - 1.9 : strip_height(rd, s, lat) - 0.5;
        return onBridge ? f.p.y + 8.0 - base.y : 9.0;
    };
    for (int i = (int)m_floor(s0 / pspan) + 1; i * pspan <= s1 && thirdHere; i++) {
        V3 a, b, ra, rb;
        double ha = poleAt(i * pspan, a, ra); if (ha < 0) continue;
        double hb = poleAt((i - 1) * pspan, b, rb);
        for (int back = 2; hb < 0 && back <= 4; back++) hb = poleAt((i - back) * pspan, b, rb);
        const double sunk = pole_sunk(rd, a, a.y); post(mb, a - anchor - V3{0, sunk, 0}, ha + sunk, 0.11, wood);
        for (int arm = 0; arm < 2; arm++) {
            double ya = ha - 0.9 - arm * 0.7, yb = hb - 0.9 - arm * 0.7;
            beam(mb, a - anchor + ra * -1.1 + V3{0, ya, 0}, a - anchor + ra * 1.1 + V3{0, ya, 0}, 0.05, 0.05, wood);
            for (int k = -2; k <= 2; k++) {
                if (!k || hb < 0) continue;
                V3 pa = a + ra * (k * 0.45) + V3{0, ya + 0.12, 0}, pb = b + rb * (k * 0.45) + V3{0, yb + 0.12, 0}, mid = (pa + pb) * 0.5 + V3{0, -0.35, 0};
                wire(mb, pb - anchor, mid - anchor, 0.010, rgb(0.15, 0.15, 0.16)); wire(mb, mid - anchor, pa - anchor, 0.010, rgb(0.15, 0.15, 0.16));
            }
        }
    }
    // railway bridges: plate girders outside and between the tracks (their piers and abutments: bridge_piers, rail_abutments).
    // A concrete subway of the track elevation has none: its slab and fascia are subway_decks'.
    Col girder = rgb(0.16, 0.17, 0.18), lgirder = rgb(0.25, 0.20, 0.16), conc = rgb(0.58, 0.57, 0.53);
    for (int k = 0; k < 2 + ROUTE_TRACKS; k++) {                                  // outside on the right, outside on the left, and between each pair of tracks
        double x = k == 0 ? 2.3 : k == 1 ? -2.3 : 0;
        for (int pass = 1; pass <= 2; pass++) {                                   // plate-girder bridges: girders standing above the rails outside; the 'L' structure: all below the deck
            double top = k < 2 && pass == 1 ? 1.1 : -0.37;                         // (below: a hair under the decks, so that a deck laid across a girder at a junction hides it)
            SWEEP_SPANS = pass;
            SWEEP_LAT = k == 0 ? lat_girder_r : k == 1 ? lat_girder_l : LAT_MID[k - 2];
            Col gc = pass == 2 ? lgirder : girder;
            ProfPt g[] = {{x - 0.13, -2.0, gc}, {x - 0.13, top, gc}, {x - 0.13, top, scale(gc, 1.3)}, {x + 0.13, top, scale(gc, 1.3)}, {x + 0.13, top, gc}, {x + 0.13, -2.0, gc}};
            const double st = track_step(rd, s0, s1);
            but_over(s0, s1, [&](double a, double b) { sweep(mb, rd, anchor, a, b, st, 0, g, 2, false, 0, 2); sweep(mb, rd, anchor, a, b, st, 0, g + 2, 2, false, 0, 2); sweep(mb, rd, anchor, a, b, st, 0, g + 4, 2, false, 0, 2); });
        }
    }
    SWEEP_SPANS = 0;
    SWEEP_LAT = nullptr;
    if (OVER_OWN.b > 0 && (OVER_OWN.a + OVER_OWN.b) / 2 > s0 && (OVER_OWN.a + OVER_OWN.b) / 2 <= s1) over_bridge(mb, rd, OVER_OWN, anchor, false);
    for (int i = 0; i < rd.nspans; i++) {
        const RouteSpan& sp = rd.spans[i];
        if (sp.kind != SPAN_BRIDGE) continue;
        if (sp.s1 - sp.s0 > LONG_SPAN) {
            // The steel elevated structure: a bent every 50 ft, its columns standing in the street
            // or alley below, a cross girder over them, knee braces. Generic 'L' practice; the
            // columns' real places are not known.
            const double bay = 15.24; Col lsteel = rgb(0.27, 0.21, 0.17), timberc = snowed(rgb(0.36, 0.30, 0.24), 0.4);      // steel in a dull brown paint, as colour photographs of the 1950s show it
            // The viaduct over the North Shore Channel (1925, 835 ft): deck girders on steel bents and
            // towers, and over the water a 130 ft double-intersection Warren deck truss on concrete
            // piers (johnmarvigbridges.org). The truss's depth and panel lengths are ASSUMED.
            double sw = -1, depth = 0;
            if (sp.s0 > ROUTE_HOWARD) {
                double low = 1e9;
                for (double q = sp.s0 + 30; q < sp.s1 - 30; q += 5) { double gy = m_min(strip_height(rd, q, 4), strip_height(rd, q, route_left(rd, q) - 4)); if (gy < low) { low = gy; sw = q; } }
                depth = sw > 0 ? m_min(5.6, route_frame(rd, sw).p.y - low - 4.0) : 0;
                if (depth < 2.5) sw = -1;
            }
            if (sw > s0 && sw <= s1) {
                const double half = 19.8; const int NP = 8;
                for (int e = -1; e <= 1; e += 2) {                                 // the two piers
                    Frame f = route_frame(rd, sw + e * half);
                    double y1 = f.p.y - 2.0 - depth * 0.15, y0 = m_min(strip_height(rd, sw + e * half, 4), strip_height(rd, sw + e * half, route_left(rd, sw) - 4)) - 2.0;
                    V3 c = f.p - anchor, l = f.r * (route_left(rd, sw) - 3.2), r = f.r * 3.2, t = f.t * 1.1;
                    V3 q4[4] = {c + l - t, c + r - t, c + r + t, c + l + t};
                    for (int k = 0; k < 4; k++) { V3 a = q4[k], b = q4[(k + 1) % 4]; a.y = b.y = y0 - anchor.y; V3 a1 = a, b1 = b; a1.y = b1.y = y1 - anchor.y; mb.quad(b, a, a1, b1, scale(conc, k & 1 ? 0.85 : 1.0)); }
                    mb.quad(V3{q4[0].x, y1 - anchor.y, q4[0].z}, V3{q4[1].x, y1 - anchor.y, q4[1].z}, V3{q4[2].x, y1 - anchor.y, q4[2].z}, V3{q4[3].x, y1 - anchor.y, q4[3].z}, conc);
                }
                for (int side = 0; side < 2; side++) {                             // a truss under each side of the deck
                    V3 top[NP + 1], bot[NP + 1];
                    for (int k = 0; k <= NP; k++) {
                        Frame f = route_frame(rd, sw - half + 2 * half * k / NP);
                        V3 o = f.p + f.r * (side ? route_left(rd, sw) - 1.6 : 1.6) - anchor;
                        top[k] = o + V3{0, -2.0, 0}; bot[k] = o + V3{0, -2.0 - depth, 0};
                    }
                    for (int k = 0; k < NP; k++) {
                        beam(mb, top[k], top[k + 1], 0.22, 0.16, lsteel); beam(mb, bot[k], bot[k + 1], 0.20, 0.16, lsteel);
                        beam(mb, top[k], bot[k + 1], 0.10, 0.10, lsteel); beam(mb, bot[k], top[k + 1], 0.10, 0.10, lsteel);      // the two systems of diagonals
                    }
                    for (int k = 0; k <= NP; k++) beam(mb, bot[k] + V3{0, 0.1, 0}, top[k] - V3{0, 0.1, 0}, 0.0, 0.0, lsteel), post(mb, bot[k], depth, 0.09, lsteel);
                }
                for (int k = 0; k <= NP; k++) {                                    // cross frames between the trusses
                    Frame f = route_frame(rd, sw - half + 2 * half * k / NP);
                    V3 a = f.p + f.r * 1.6 - anchor + V3{0, -2.0 - depth, 0}, b = f.p + f.r * (route_left(rd, sw) - 1.6) - anchor + V3{0, -2.0 - depth, 0};
                    beam(mb, a, b, 0.10, 0.10, lsteel); beam(mb, a + V3{0, depth, 0}, b, 0.07, 0.07, lsteel);
                }
            }
            for (int q = (int)m_floor((sp.s0 + 8) / bay) + 1; q * bay < sp.s1 - 8; q++) {
                double s = q * bay;
                if (s <= s0 || s > s1) continue;
                { bool own = false;                                                // a junction's own bents carry our track here (tools/tower18.py)
                  for (int z = 0; z < NJUNCTION_ZONES; z++) if (line_on_main(s) && s > JUNCTION_ZONES[z][0] && s < JUNCTION_ZONES[z][1]) own = true;
                  if (own) continue; }
                if (s > OVER_OWN.a + 1 && s < OVER_OWN.b - 1) continue;            // (the C&NW's tracks)
                const bool truss = sw > 0 && m_abs(s - sw) < 19.0;                 // the truss spans the water: no bents there
                // On a line's own structure no column stands in the roadway of a street it crosses: the bent is moved to the nearest place, up to 12 m along, where none does (on the main line they stand every 50 ft, whatever is under them)
                if (AREAS && !line_on_main(s) && !street_run(s)) {
                    auto stands = [&](double q) {
                        const Frame h = route_frame(rd, q); const double a = route_left(rd, q) - 2.4 + SLIM_IN * line_slim(q), b = 2.4; const int n = 2 + (int)(-route_left(rd, q) / 7.5);
                        for (int c = 0; c < n; c++) { const V3 p = h.p + h.r * (b - 0.7 + (a - b + 1.4) * c / (n - 1)); if (world_in_roadway(*AREAS, (int)(q / SECTION_LEN), p.x, p.z)) return false; }
                        return true;
                    };
                    if (!stands(s)) for (double o = 0.5; o <= 12; o += 0.5) { if (stands(s - o)) { s -= o; break; } if (stands(s + o)) { s += o; break; } }
                }
                Frame f = route_frame(rd, s);
                double left = route_left(rd, s), under = f.p.y - 2.0;
                const StreetRun* road = street_run(s);                             // Milwaukee's 6th Street viaduct: the bents as wide as the roadway and its walks
                double bl = road ? lat_street(rd, s) - road->half - 1.6 : left - 2.4 + SLIM_IN * line_slim(s), br = road ? lat_street(rd, s) + road->half + 1.6 : 2.4;
                int nc = road ? 4 : 2 + (int)(-left / 7.5);
                // Where the subway's incline comes down between our two tracks (17th to 14th Street) each
                // stands on a bent of its own, clear of the incline; their columns go down into its cut.
                const bool split = !road && s > SPLIT_BENTS[0] && s < SPLIT_BENTS[1];
                const double ow = road ? 0 : outer_w(s);                           // (the outer pair, Chicago Avenue to Armitage: the bents carry all four tracks)
                if (ow > 0) { bl -= ow; br += ow; nc = 2 + (int)((br - bl - 4.8) / 7.5); }
                for (int half = 0; !truss && half < (split ? 2 : 1); half++) {
                if (split) { nc = 2; bl = half ? left - 2.55 : -2.2; br = half ? left + 2.55 : 2.4; }
                beam(mb, f.p + f.r * bl - anchor + V3{0, -2.45, 0}, f.p + f.r * br - anchor + V3{0, -2.45, 0}, 0.9, 0.42, lsteel);
                const bool housed = AREAS && ev_no_column(rd, *AREAS, s);          // (a station house stands under this bent: no column through its rooms, src/ev_stations.cpp)
                for (int c = 0; c < nc && !housed; c++) {
                    double lat = br - 0.7 + (bl - br + 1.4) * c / (nc - 1);
                    V3 b = f.p + f.r * lat; b.y = strip_height(rd, s, lat) - (split ? 3.4 : 0.6);
                    if (split && track_within(V3{b.x, f.p.y - 6.0, b.z}, 1.75, -1, true, 9.0)) continue;      // (none in the incline's own track as it curves away beneath)
                    // (no column where the ground comes up to the girder, as at a viaduct's end: one of less than no height was
                    // drawn all the same, its foot standing up through the roadway of the 6th Street viaduct at 92.95 mi)
                    if (under - 0.4 - b.y < 0.5) continue;
                    post(mb, b - anchor, under - 0.4 - b.y, 0.40, lsteel);
                    for (int sd = -1; sd <= 1; sd += 2) {
                        if ((c == 0 && sd > 0) || (c == nc - 1 && sd < 0)) continue;
                        // a curved knee brace from the column up to the cross girder
                        V3 k0 = f.p + f.r * (lat + sd * 0.25) - anchor + V3{0, -5.2, 0}, k1 = f.p + f.r * (lat + sd * 0.55) - anchor + V3{0, -4.1, 0};
                        V3 k2 = f.p + f.r * (lat + sd * 1.15) - anchor + V3{0, -3.35, 0}, k3 = f.p + f.r * (lat + sd * 2.1) - anchor + V3{0, -3.0, 0};
                        beam(mb, k0, k1, 0.12, 0.13, lsteel); beam(mb, k1, k2, 0.12, 0.13, lsteel); beam(mb, k2, k3, 0.12, 0.13, lsteel);
                    }
                }
                }
                // a plank walk outside the outer track, with a timber railing: on the 'L' only about the subway's inclines
                // (incline_walk); on the North Shore's own steel north of Howard (the Skokie Valley Route's viaduct over the
                // North Shore Channel, 18.68 mi) each side as before, though not through a platform nor on a street's viaduct
                bool ownSteel = s > ROUTE_HOWARD && line_on_main(s) && !road;          // (on a line of its own north of Howard it is the 'L': none)
                if (ownSteel && AREAS) for (int k = 0; k < AREAS->nstations; k++) if (m_abs(AREAS->stations[k].s - s - bay / 2) < 75 && AREAS->stations[k].kind >= STATION_L) ownSteel = false;
                if (s + bay < sp.s1 - 8) {
                    for (int sd = -1; sd <= 1; sd += 2) {
                        if (!ownSteel && !incline_walk(s, sd)) continue;
                        for (int m = 0; m < 3; m++) {
                            double sa = s + bay * m / 3, sb2 = s + bay * (m + 1) / 3;
                            Frame A = route_frame(rd, sa), B = route_frame(rd, sb2);
                            double la = sd > 0 ? 2.05 + outer_w(sa) : route_left(rd, sa) - 2.05 - outer_w(sa), lb = sd > 0 ? 2.05 + outer_w(sb2) : route_left(rd, sb2) - 2.05 - outer_w(sb2);
                            // No walk or railing across a track that leaves the structure on this side: where one of the other
                            // tracks comes within 3 m of the railing's line (a switch drawing away, a junction) the piece is left out.
                            // (0.2.4: the test for this was never made once the outer pair became tracks of the line itself, and
                            // every switch off the 'L' ran through a fence.)
                            { bool across = false;
                              for (int e = 0; e <= 2 && !across; e++) { V3 q = (A.p + A.r * (la + sd * 0.85)) * (1 - e * 0.5) + (B.p + B.r * (lb + sd * 0.85)) * (e * 0.5); across = track_within(q, 3.0, -1, true, 1.5); }
                              if (across) continue; }
                            V3 a0 = A.p + A.r * la - anchor + V3{0, -0.30, 0}, b0 = B.p + B.r * lb - anchor + V3{0, -0.30, 0};
                            V3 a1 = A.p + A.r * (la + sd * 0.85) - anchor + V3{0, -0.30, 0}, b1 = B.p + B.r * (lb + sd * 0.85) - anchor + V3{0, -0.30, 0};
                            if (sd > 0) mb.quad(a0, a1, b1, b0, timberc); else mb.quad(a1, a0, b0, b1, timberc);
                            beam(mb, a1 + V3{0, 1.05, 0}, b1 + V3{0, 1.05, 0}, 0.04, 0.04, timberc); beam(mb, a1 + V3{0, 0.55, 0}, b1 + V3{0, 0.55, 0}, 0.03, 0.03, timberc);
                            post(mb, a1, 1.08, 0.045, timberc); post(mb, (a1 + b1) * 0.5, 1.08, 0.045, timberc);
                        }
                    }
                }
            }
            continue;
        }
    }
}

// ---- the high-tension line ----
// Other tracks: the branches and yards of the 'L', the steam railroads, lines since abandoned.
// Plain track, drawn simply: a bed of ties, two rails, and under it either the steel
// structure (girders, a bent every 50 ft) or ballast, with a bank where the track stands
// above the ground as the wide grid has it.
// ---- The end of a high platform (not yet published; src/world.h says what is drawn) ----
bool PLAT_ENDS_ON = false;
static Vec<PlatEnd> PLAT_ENDS; static int PLAT_ENDS_SEEN = 0;
static void plat_end_note(int kind, int station, V3 a, V3 b, double foot, V3 out, bool rail, V3 ra, V3 rb) {
    if (!PLAT_ENDS_ON) return;
    out.y = 0; PLAT_ENDS.push(PlatEnd{kind, station, a, b, foot, normalize(out), rail, ra, rb, 0});
}
void plat_end_seen(int kind, int station, V3 a, V3 b, double foot, V3 out, V3 ra, V3 rb) { plat_end_note(kind, station, a, b, foot, out, true, ra, rb); }
void plat_end(MeshBuilder& mb, V3 anchor, const RouteData& rd, const PlatEndSpec& e) {
    const V3 up = {0, 1, 0}, A = e.a - anchor, B = e.b - anchor, out = normalize(V3{e.out.x, 0, e.out.z});
    auto face = [&](V3 p0, V3 p1, V3 p2, V3 p3, V3 want, Col c) { if (dot(cross(p1 - p0, p3 - p0), want) < 0) mb.quad(p0, p3, p2, p1, c); else mb.quad(p0, p1, p2, p3, c); };
    const double EDGE = 0.24;
    if (e.faces) {
        face(A - up * EDGE, B - up * EDGE, B, A, out, scale(e.wood, 0.80));                                     // the edge board under the deck's last plank
        if (e.dropA > EDGE + 0.02 || e.dropB > EDGE + 0.02) face(A - up * m_max(e.dropA, EDGE), B - up * m_max(e.dropB, EDGE), B - up * EDGE, A - up * EDGE, out, scale(e.wood, 0.60));      // the framing's end
    }
    // the railing across, clear of every track
    const double W = length(e.b - e.a), NEED = 1.7, railY = e.a.y - 1.15; const V3 w = (e.b - e.a) * (1 / m_max(W, 1e-6));
    V3 ra = e.a + w * e.inA, rb = e.b - w * e.inB; bool pa = e.postA, pb = e.postB, on = W - e.inA - e.inB >= 0.9;
    const int kinds = e.ownTracks ? 7 : 6;
    if (on) {
        const V3 c = (ra + rb) * 0.5;
        if (world_track_distance(rd, c.x, c.z, railY, 3.0, 2.3, kinds) < length(rb - ra) / 2 + NEED) {      // a track near: the longest part of it that stands clear
            const int N = 8; int best0 = 0, bestN = 0, run0 = 0, run = 0;
            for (int k = 0; k <= N; k++) {
                const V3 q = ra + (rb - ra) * ((double)k / N);
                if (world_track_distance(rd, q.x, q.z, railY, 3.0, 2.3, kinds) >= NEED) { if (!run) run0 = k; run++; if (run > bestN) { bestN = run; best0 = run0; } } else run = 0;
            }
            const V3 r0 = ra, r1 = rb;
            if (bestN < 2 || length(r1 - r0) * (bestN - 1) / N < 0.9) on = false;
            else { ra = r0 + (r1 - r0) * ((double)best0 / N); rb = r0 + (r1 - r0) * ((double)(best0 + bestN - 1) / N); if (best0 > 0) pa = true; if (best0 + bestN - 1 < N) pb = true; }
        }
    }
    if (on) {
        const V3 p = ra - anchor, q = rb - anchor;
        mb.quad(p + up * 0.95, q + up * 0.95, q + up * 1.05, p + up * 1.05, e.railc); mb.quad(p + up * 0.50, q + up * 0.50, q + up * 0.57, p + up * 0.57, e.railc);
        for (int k = 0; k < 2; k++) {
            if (!(k ? pb : pa)) continue;
            const V3 o = k ? q : p, x = w * 0.05, z = out * 0.05, h = up * 1.05;
            face(o - x + z, o + x + z, o + x + z + h, o - x + z + h, out, scale(e.railc, 0.85)); face(o - x - z, o + x - z, o + x - z + h, o - x - z + h, out * -1.0, scale(e.railc, 0.85));
            face(o - x - z, o - x + z, o - x + z + h, o - x - z + h, w * -1.0, e.railc); face(o + x - z, o + x + z, o + x + z + h, o + x - z + h, w, e.railc);
            face(o - x - z + h, o + x - z + h, o + x + z + h, o - x + z + h, up, e.railc);
        }
    }
    plat_end_note(e.kind, e.station, e.a, e.b, e.a.y - (e.faces ? m_max(m_min(e.dropA, e.dropB), EDGE) : m_min(e.dropA, e.dropB)), out, on, on ? ra : e.a, on ? rb : e.a);
}
// ---- platforms of the old elevated lines (src/gen/old_stations.cpp) ----
// A wooden deck at car-floor height on steel posts, a railing along the side away from the track,
// a peaked canopy on a row of posts down the middle, and a stair to the street. Generic forms.
// (not yet published) A cap across each pair of posts under the deck, a railing across each end (plat_end), and the
// railing along the back open at the stair's head.
static bool OLD_ENDS_NOTED = false;      // (the audit's own pass over them, world_old_platform_ends: their ends are noted then, not as the sections about the train are built)
static void build_old_platforms(MeshBuilder& mb, const World& w, int idx, V3 anchor) {
    const RouteData& rd = *w.route;
    const Col wood = snowed(rgb(0.44, 0.38, 0.31), 0.5), woodLo = rgb(0.33, 0.28, 0.23), iron = rgb(0.20, 0.25, 0.22), roofc = snowed(rgb(0.30, 0.31, 0.31), 0.6), under = rgb(0.24, 0.25, 0.24);
    auto face = [&](V3 a, V3 b, V3 c, V3 d, V3 n, Col col) {
        if (dot(cross(b - a, c - a), n) < 0) mb.quad(d - anchor, c - anchor, b - anchor, a - anchor, col); else mb.quad(a - anchor, b - anchor, c - anchor, d - anchor, col);
    };
    auto box = [&](V3 c, V3 U, V3 V, double y0, double y1, Col top, Col sidec) {      // c: middle (y ignored); U, V: half extents along and across
        V3 p[8]; int k = 0;
        for (int yy = 0; yy < 2; yy++) for (int vv = -1; vv <= 1; vv += 2) for (int uu = -1; uu <= 1; uu += 2) { p[k] = c + U * uu + V * vv; p[k].y = yy ? y1 : y0; k++; }
        V3 up = {0, 1, 0}, nu = normalize(U), nv = normalize(V);
        face(p[4], p[5], p[7], p[6], up, top); face(p[0], p[1], p[3], p[2], up * -1.0, scale(sidec, 0.7));
        face(p[0], p[1], p[5], p[4], nv * -1.0, sidec); face(p[2], p[3], p[7], p[6], nv, sidec);
        face(p[0], p[2], p[6], p[4], nu * -1.0, scale(sidec, 0.9)); face(p[1], p[3], p[7], p[5], nu, scale(sidec, 0.9));
    };
    for (int i = 0; i < NOLD_PLATS + NNSL_PLATS; i++) {
        const ScenePlat& s = i < NOLD_PLATS ? OLD_PLATS[i] : NSL_PLATS[i - NOLD_PLATS];
        if (s.sec != idx) continue;
        const bool low = (s.flags & 32) != 0;                           // a North Shore country platform: a low one of cinders and planks, a step up from the rail
        const double deck = s.y + (low ? 0.22 : 1.15);                   // (else car-floor height above the rails)
        V3 a = {s.ax, 0, s.az}, b = {s.bx, 0, s.bz}, c = (a + b) * 0.5, d = normalize(b - a), nl = {d.z, 0, -d.x};
        double L = length(b - a), hw = s.half;
        if (low) {
            double g0 = m_min(m_min(world_ground(rd, a.x, a.z), world_ground(rd, b.x, b.z)), world_ground(rd, c.x, c.z));
            box(c, d * (L / 2), nl * hw, m_min(g0, deck - 0.5) - 0.3, deck, rgb(0.52, 0.50, 0.46), rgb(0.40, 0.38, 0.35));
            if (s.flags & 64) {                                          // the station: a small frame building behind the platform, hipped roof
                double sd = (s.flags & 2) ? 1 : -1, bw = 3.4, bl = m_min(11.0, L * 0.3);
                V3 bc = a + d * (L * 0.72) + nl * (sd * (hw + bw + 0.4));
                box(bc, d * bl, nl * bw, deck - 0.6, deck + 3.3, rgb(0.78, 0.74, 0.62), rgb(0.62, 0.58, 0.48));
                V3 r0 = bc - d * (bl - bw * 0.8), r1 = bc + d * (bl - bw * 0.8); r0.y = r1.y = deck + 5.0;
                Col rc = rgb(0.36, 0.20, 0.16);
                for (int sg = -1; sg <= 1; sg += 2) {
                    V3 e0 = bc - d * (bl + 0.6) + nl * (sg * (bw + 0.6)), e1 = bc + d * (bl + 0.6) + nl * (sg * (bw + 0.6)); e0.y = e1.y = deck + 3.3;
                    V3 n = normalize(cross(r1 - r0, e0 - r0)); if (n.y < 0) n = n * -1.0;
                    face(r0, r1, e1, e0, n, rc);
                }
                for (int en = 0; en < 2; en++) {                         // the hips
                    V3 rr = en ? r1 : r0, dd = d * (en ? 1.0 : -1.0);
                    V3 e0 = bc + dd * (bl + 0.6) + nl * (bw + 0.6), e1 = bc + dd * (bl + 0.6) - nl * (bw + 0.6); e0.y = e1.y = deck + 3.3;
                    V3 n = normalize(cross(e1 - rr, e0 - rr)); if (n.y < 0) n = n * -1.0;
                    face(rr, rr, e1, e0, n, scale(rc, 0.92));
                }
            }
        } else
        box(c, d * (L / 2), nl * hw, deck - 0.22, deck, wood, woodLo);
        bool capped[2] = {false, false};
        if (s.flags & 8)                                                 // on posts down to the street, a pair every 9 m or so
            for (int k = 0, n = (int)(L / 9) + 1; k <= n; k++) {
                bool any = false;
                for (int sd = -1; sd <= 1; sd += 2) {
                    V3 q = a + d * (L * k / n) + nl * (sd * (hw - 0.35)); double g = world_ground(rd, q.x, q.z);
                    if (deck - 0.22 - g > 0.6) { box(q, d * 0.13, nl * 0.13, g - 0.3, deck - 0.22, iron, iron); any = true; }
                }
                // (not yet published) and a cap across each pair under the deck: the end of the framing, seen where the platform stops
                if (any) {      // (its two faces and its underside: its top lies under the deck, its ends in the posts)
                    const V3 m = a + d * (L * k / n), u = d * 0.14, v = nl * (hw - 0.23); V3 p[4] = {m - u - v, m - u + v, m + u + v, m + u - v};
                    for (int q = 0; q < 4; q++) p[q].y = deck - 0.42;
                    const V3 hh = {0, 0.20, 0};
                    face(p[0], p[1], p[1] + hh, p[0] + hh, d * -1.0, scale(iron, 0.9)); face(p[3], p[2], p[2] + hh, p[3] + hh, d, scale(iron, 0.9)); face(p[0], p[1], p[2], p[3], V3{0, -1, 0}, scale(iron, 0.7));
                    if (k == 0) capped[0] = true; if (k == n) capped[1] = true;
                }
            }
        if (!low) {
            // (not yet published) a railing across each end (plat_end): from the corner post of the railing along a side, or
            // from 0.3 m in from a side a track runs along. (The audit notes these ends only on its own pass over them.)
            const bool was = PLAT_ENDS_ON, rl = (s.flags & 2) != 0, rr = (s.flags & 4) != 0; if (!OLD_ENDS_NOTED) PLAT_ENDS_ON = false;
            for (int e = 0; e < 2; e++) {
                V3 q = e ? b : a; q.y = deck; const double drop = capped[e] ? 0.42 : 0.22;
                plat_end(mb, anchor, rd, PlatEndSpec{PE_OLD, i, q + nl * hw, q - nl * hw, d * (e ? 1.0 : -1.0), drop, drop, false, rl ? 0.06 : 0.30, rr ? 0.06 : 0.30, !rl, !rr, true, wood, iron});
            }
            PLAT_ENDS_ON = was;
        }
        // (not yet published) where the stair to the street leaves the platform's back, 3 m from its end, the railing along the
        // back is open for it (it ran on across the stair's head): from 2.0 to 4.0 m, a post each side of the opening
        int stairSd = 0;
        if ((s.flags & 16) && !low && L > 10) { const int sd = (s.flags & 2) ? 1 : (s.flags & 4) ? -1 : 0; const V3 top = a + d * 3.0 + nl * (sd * hw); if (sd && deck - world_ground(rd, top.x, top.z) > 1.0) stairSd = sd; }
        for (int sd = -1; sd <= 1; sd += 2) {                            // the railing: left (flag 2) is +nl
            if (low || !(s.flags & (sd > 0 ? 2 : 4))) continue;
            const V3 off = nl * (sd * (hw - 0.06)); const double G0 = 2.0, G1 = 4.0; const bool gap = sd == stairSd;
            for (int part = gap ? 0 : 1; part < 2; part++) {             // (part 0: the short piece before the stair's head; 1: the rest, or all of it)
                const double u0 = part && gap ? G1 : 0, u1 = part ? L : G0; const V3 e = a + d * ((u0 + u1) / 2) + off;
                box(e, d * ((u1 - u0) / 2), nl * 0.03, deck + 1.02, deck + 1.08, iron, iron); box(e, d * ((u1 - u0) / 2), nl * 0.02, deck + 0.52, deck + 0.56, iron, iron);
            }
            for (int k = 0, n = (int)(L / 2.4) + 1; k <= n; k++) { const double u = L * k / n; if (gap && u > G0 - 0.3 && u < G1 + 0.3) continue; box(a + d * u + off, d * 0.03, nl * 0.03, deck, deck + 1.05, iron, iron); }
            if (gap) for (int q = 0; q < 2; q++) box(a + d * (q ? G1 : G0) + off, d * 0.03, nl * 0.03, deck, deck + 1.05, iron, iron);
        }
        if (s.flags & 1) {                                               // the canopy over the middle three-fifths
            double c0 = L * 0.2, c1 = L * 0.8, eave = deck + 3.0, ridge = deck + 3.7, ow = m_min(hw * 0.92, 2.6);
            for (int k = 0, n = (int)((c1 - c0) / 7.5) + 1; k <= n; k++) box(a + d * (c0 + (c1 - c0) * k / n), d * 0.09, nl * 0.09, deck, ridge - 0.05, iron, iron);
            V3 r0 = a + d * (c0 - 0.6), r1 = a + d * (c1 + 0.6); r0.y = r1.y = ridge;
            for (int sd = -1; sd <= 1; sd += 2) {
                V3 e0 = r0 + nl * (sd * ow), e1 = r1 + nl * (sd * ow); e0.y = e1.y = eave;
                V3 n = normalize(cross(r1 - r0, e0 - r0)); if (n.y < 0) n = n * -1.0;
                const V3 lo = {0, -0.10, 0};                             // (its underside a little under the roof: the two in one plane showed through each other)
                face(r0, r1, e1, e0, n, roofc); face(r0 + lo, r1 + lo, e1 + lo, e0 + lo, n * -1.0, under);
            }
        }
        if (s.flags & 16) {                                              // a stair down to the street from the end, behind the platform
            int sd = (s.flags & 2) ? 1 : (s.flags & 4) ? -1 : 0;
            V3 top = a + d * 3.0 + nl * (sd * hw); double g = world_ground(rd, top.x, top.z), h = deck - g;
            if (sd && h > 1.0) {
                V3 out = nl * (double)sd, foot = top + out * (h * 1.6);
                V3 t0 = top - d * 0.9, t1 = top + d * 0.9, f0 = foot - d * 0.9, f1 = foot + d * 0.9; t0.y = t1.y = deck; f0.y = f1.y = g + 0.05;
                V3 n = normalize(cross(t1 - t0, f0 - t0)); if (n.y < 0) n = n * -1.0;
                const V3 lo = {0, -0.08, 0};                             // (its underside a little under the treads: the two in one plane showed through each other)
                face(t0, t1, f1, f0, n, wood); face(t0 + lo, t1 + lo, f1 + lo, f0 + lo, n * -1.0, woodLo);
                for (int e = -1; e <= 1; e += 2) {                       // a stringer and a handrail each side
                    V3 ta = top + d * (e * 0.9), fa = foot + d * (e * 0.9); ta.y = deck; fa.y = g + 0.05;
                    V3 tb = ta, fb = fa; tb.y += 0.95; fb.y += 0.95;
                    const V3 in = d * (e * -0.04);                       // (its inner side 4 cm in: the two in one plane showed through each other)
                    face(ta, fa, fb, tb, d * (double)e, iron); face(ta + in, fa + in, fb + in, tb + in, d * (double)-e, iron);
                }
            }
        }
    }
}
// ---- (for the tools' audit, tools/shot.cpp PLATENDS) the ends of the high platforms as they are drawn: what closes each ----
int plat_ends(const PlatEnd** list) { *list = PLAT_ENDS.d; return PLAT_ENDS.n; }
// does the segment from p to q pass through one of these opaque triangles of the mesh, one that stands within 45 degrees of
// square to it?
static bool seg_hits(const MeshBuilder& mb, const Vec<int>& cand, V3 p, V3 q) {
    const V3 d = q - p; const double ld = length(d);
    for (int c = 0; c < cand.n; c++) {
        V3 v[3]; for (int k = 0; k < 3; k++) { const Vertex& x = mb.v[(int)mb.io[cand[c] + k]]; v[k] = V3{x.p[0], x.p[1], x.p[2]}; }
        const V3 e1 = v[1] - v[0], e2 = v[2] - v[0], n = cross(e1, e2); const double ln = length(n), den = dot(n, d);
        if (ln < 1e-9 || m_abs(den) < 0.7 * ln * ld) continue;
        const double t = dot(n, v[0] - p) / den; if (t < 0 || t > 1) continue;
        const V3 h = p + d * t - v[0];
        const double d11 = dot(e1, e1), d12 = dot(e1, e2), d22 = dot(e2, e2), h1 = dot(h, e1), h2 = dot(h, e2), det = d11 * d22 - d12 * d12;
        if (det < 1e-12) continue;
        const double u = (d22 * h1 - d12 * h2) / det, w = (d11 * h2 - d12 * h1) / det;
        if (u >= -1e-4 && w >= -1e-4 && u + w <= 1 + 1e-4) return true;
    }
    return false;
}
// What closes each end noted since the last probe, in the mesh as built (its points relative to `anchor`):
//  - the deck's end: at three places across it, 0.10 m under the deck's top, a face square to the platform within 0.35 m
//    of the end;
//  - the framing's: the same half way down from the deck's underside (0.25 m under its top) to the foot noted; where no
//    more than 0.3 m is noted under the deck's top there is none to close, and it goes with the deck's end;
//  - a railing across it: at 0.35 and 0.65 of the way across, a bar between 0.3 and 1.2 m over the deck, from 0.45 m
//    inside the end to 0.15 m beyond it (looked for along the platform and upwards, every 14 mm).
static int PROBED_TRIS[2] = {0, 0}, PROBES = 0;
int plat_ends_triangles(int which) { return PROBED_TRIS[which ? 1 : 0]; }
void plat_ends_probe(const MeshBuilder& mb, V3 anchor) {
    PROBED_TRIS[PROBES++ ? 1 : 0] += mb.io.n / 3;
    Vec<int> cand;
    for (int e = PLAT_ENDS_SEEN; e < PLAT_ENDS.n; e++) {
        PlatEnd& E = PLAT_ENDS[e]; const V3 a = E.a - anchor, b = E.b - anchor, c = (a + b) * 0.5; const double R = length(b - a) / 2 + 1.5, deck = a.y, foot = E.foot - anchor.y;
        cand.n = 0;
        for (int i = 0; i + 2 < mb.io.n; i += 3) {
            double lo[3] = {1e30, 1e30, 1e30}, hi[3] = {-1e30, -1e30, -1e30};
            for (int k = 0; k < 3; k++) { const Vertex& x = mb.v[(int)mb.io[i + k]]; for (int q = 0; q < 3; q++) { lo[q] = m_min(lo[q], (double)x.p[q]); hi[q] = m_max(hi[q], (double)x.p[q]); } }
            if (hi[0] < c.x - R || lo[0] > c.x + R || hi[2] < c.z - R || lo[2] > c.z + R || hi[1] < foot - 1 || lo[1] > deck + 2) continue;
            cand.push(i);
        }
        auto across = [&](double u, double y) { V3 p = a + (b - a) * u; p.y = y; return seg_hits(mb, cand, p + E.out * 0.35, p - E.out * 0.35); };
        int f = 0;
        if (across(0.2, deck - 0.10) && across(0.5, deck - 0.10) && across(0.8, deck - 0.10)) f |= 1;
        const double fy = (deck - 0.25 + foot) / 2;
        if (deck - foot <= 0.3 ? (f & 1) != 0 : across(0.2, fy) && across(0.5, fy) && across(0.8, fy)) f |= 2;
        bool bar = true;
        for (int q = 0; q < 2 && bar; q++) {
            V3 p = a + (b - a) * (q ? 0.65 : 0.35); bool hit = false;
            for (double o = 0.0037; o < 0.9 && !hit; o += 0.0137) {
                V3 h0 = p + E.out * 0.15, h1 = p - E.out * 0.45; h0.y = h1.y = deck + 0.3 + o;
                V3 v0 = p + E.out * (0.15 - o * (0.6 / 0.9)), v1 = v0; v0.y = deck + 0.3; v1.y = deck + 1.2;
                hit = seg_hits(mb, cand, h0, h1) || seg_hits(mb, cand, v0, v1);
            }
            bar = hit;
        }
        if (bar) f |= 4;
        E.found = f;
    }
    PLAT_ENDS_SEEN = PLAT_ENDS.n; cand.release();
}
void world_old_platform_ends(const World& w) {
    for (int idx = 0; idx < w.nsections; idx++) {
        bool any = false; V3 anchor = {0, 0, 0};
        for (int i = 0; i < NOLD_PLATS + NNSL_PLATS && !any; i++) { const ScenePlat& s = i < NOLD_PLATS ? OLD_PLATS[i] : NSL_PLATS[i - NOLD_PLATS]; if (s.sec == idx) { any = true; anchor = V3{s.ax, s.y, s.az}; } }
        if (!any) continue;
        MeshBuilder mb; OLD_ENDS_NOTED = true; build_old_platforms(mb, w, idx, anchor); OLD_ENDS_NOTED = false; plat_ends_probe(mb, anchor);
        mb.v.release(); mb.io.release(); mb.ib.release();
    }
}
double world_track_distance(const RouteData& rd, double x, double z, double y, double below, double above, int kinds, int* which, double* railY) {
    double best = 1e9, s = 0, lat = 1e9; int id = -1; double ry = 0; if (kinds & 1) route_locate(rd, x, z, s, lat);
    const Frame f = route_frame(rd, s);
    if (m_abs(lat) < 60 && f.p.y > y - below && f.p.y < y + above) {
        best = m_abs(lat); id = 0; ry = f.p.y;
        for (int k = 0; k < ROUTE_TRACKS; k++) { const double t = trk_drawn(rd, s, k); if (t < TRACK_ABSENT && m_abs(lat - t) < best) { best = m_abs(lat - t); id = k + 1; } }
    }
    if ((kinds & 2) && rd.nalt >= 4) {                             // (the southbound Loop line: about the nearest of its own points, every half metre)
        int near = -1; double nd = 1e30;
        for (int k = 0; k < rd.nalt; k++) { const double dx = rd.alt[k * 3] - x, dz = rd.alt[k * 3 + 2] - z, d2 = dx * dx + dz * dz; if (d2 < nd) { nd = d2; near = k; } }
        const double sp = (rd.altS1 - rd.altS0) / (rd.nalt - 1);
        if (nd < (15 + sp) * (15 + sp))
            for (double q = rd.altS0 + (near - 1.5) * sp; q <= rd.altS0 + (near + 1.5) * sp; q += 0.5) {
                Frame g; if (!route_alt_frame(rd, q, g) || g.p.y < y - below || g.p.y > y + above) continue;
                const double dx = g.p.x - x, dz = g.p.z - z, dd = m_sqrt(dx * dx + dz * dz); if (dd < best) { best = dd; id = 9; ry = g.p.y; }
            }
    }
    for (int i = 0; (kinds & 4) && i < NBRANCH_RAILS; i++) {
        const SceneRail& p = BRANCH_RAILS[i];
        if (p.next < 0 || m_abs(p.x - x) > 30 || m_abs(p.z - z) > 30 || !rail_here(i) || (p.kind & 8192)) continue;
        const SceneRail& q = BRANCH_RAILS[p.next];
        const double dx = q.x - p.x, dz = q.z - p.z, l2 = dx * dx + dz * dz, u = l2 > 1e-9 ? m_clamp(((x - p.x) * dx + (z - p.z) * dz) / l2, 0, 1) : 0;
        const double ex = p.x + dx * u - x, ez = p.z + dz * u - z, d = m_sqrt(ex * ex + ez * ez), ty = branch_height(rd, p) + (branch_height(rd, q) - branch_height(rd, p)) * u;
        if (d < best && ty > y - below && ty < y + above) { best = d; id = 10 + i; ry = ty; }
    }
    if (which) *which = id;
    if (railY) *railY = ry;
    return best < 15 ? best : 1e9;
}
// The subway's portal at 13th Street (SUBWAY_PORTAL, from tools/old_l.py): a concrete headwall across the
// cut with an opening for each track, dark within, and behind it the box of the tunnel's roof, as far in
// as the ground about the cut lies low. Its form is generic.
static void build_portal(MeshBuilder& mb, const World& w, int idx, V3 anchor) {
    if ((int)SUBWAY_PORTAL[6] != idx) return;
    const RouteData& rd = *w.route;
    V3 P = {SUBWAY_PORTAL[0], SUBWAY_PORTAL[2], SUBWAY_PORTAL[1]}, T = normalize(V3{SUBWAY_PORTAL[3], 0, SUBWAY_PORTAL[4]}), up = {0, 1, 0}, R = cross(T, up);
    double hs = SUBWAY_PORTAL[5], G = -1e9;
    for (double a = -14; a <= 14; a += 7) for (double b = -4; b <= 16; b += 5) { V3 q = P + R * a + T * b; G = m_max(G, world_ground(rd, q.x, q.z)); }
    const double W2 = 21.0, open = hs + 1.75, hgt = 4.45, topY = m_max(G + 1.0 - P.y, hgt + 0.6), lidY = topY - 0.97, lowY = -0.7, deep = 19.5, in = 0.9;
    Col conc = snowed(rgb(0.60, 0.59, 0.55), 0.2), concLo = scale(conc, 0.85), dark = rgb(0.03, 0.03, 0.035);
    V3 o = P - anchor;
    auto pt = [&](double lat, double y, double d) { return o + R * lat + up * y + T * d; };
    auto face = [&](double l0, double y0, double l1, double y1, double d, Col c) { mb.quad(pt(l0, y0, d), pt(l1, y0, d), pt(l1, y1, d), pt(l0, y1, d), c); };
    face(-W2, lowY, -open, topY, 0, conc); face(open, lowY, W2, topY, 0, conc);          // either side of the openings
    face(-open, hgt, open, topY, 0, conc);                                             // over them
    face(-0.14, lowY, 0.14, hgt, 0, concLo);                                           // the pier between the two
    face(-open, lowY, open, hgt, in, dark);                                            // the dark within
    mb.quad(pt(-W2, topY, 0), pt(W2, topY, 0), pt(W2, topY, 0.5), pt(-W2, topY, 0.5), scale(conc, 1.05));        // the parapet's top and back
    mb.quad(pt(W2, lidY, 0.5), pt(-W2, lidY, 0.5), pt(-W2, topY, 0.5), pt(W2, topY, 0.5), concLo);
    // Behind it the ground lies as it did before the cut was dug (the cutting's banks reach round the
    // headwall, the ground's points being far apart): a lid of ground over the tunnel, 5 m apart in squares
    const int NA = 8, NB = 4;
    for (int i = 0; i < NA; i++) for (int j = 0; j < NB; j++) {
        V3 q[4];
        for (int e = 0; e < 4; e++) {
            double la = -W2 + 2 * W2 * (i + (e == 1 || e == 2)) / NA, d = 0.5 + (deep - 0.5) * (j + (e >= 2)) / NB;
            V3 wq = P + R * la + T * d; double ts, tl; route_locate(rd, wq.x, wq.z, ts, tl);
            q[e] = pt(la, world_ground(rd, wq.x, wq.z) + 0.04 - P.y, d);
        }
        V3 wm = P + R * (-W2 + 2 * W2 * (i + 0.5) / NA) + T * (0.5 + (deep - 0.5) * (j + 0.5) / NB); double ts, tl; route_locate(rd, wm.x, wm.z, ts, tl);
        mb.quad(q[0], q[1], q[2], q[3], ground_colour(wm.x, wm.z, ts, 0.5, 0.5, 0.15));
    }
    mb.quad(pt(-W2, lowY - 6, deep), pt(-W2, lowY - 6, 0), pt(-W2, lidY, 0), pt(-W2, lidY, deep), concLo);       // its sides and back, down into the ground
    mb.quad(pt(W2, lowY - 6, 0), pt(W2, lowY - 6, deep), pt(W2, lidY, deep), pt(W2, lidY, 0), concLo);
    mb.quad(pt(W2, lowY - 6, deep), pt(-W2, lowY - 6, deep), pt(-W2, lidY, deep), pt(W2, lidY, deep), concLo);
    for (int sd = -1; sd <= 1; sd += 2) mb.quad(pt(sd * open, lowY, 0), pt(sd * open, lowY, in), pt(sd * open, hgt, in), pt(sd * open, hgt, 0), concLo);      // the jambs
    mb.quad(pt(-open, hgt, 0), pt(open, hgt, 0), pt(open, hgt, in), pt(-open, hgt, in), scale(conc, 0.6));       // the soffit
}
// 0.2.35: a steel catenary bridge over a pair of the North Shore's other tracks (flag 131072: the Mundelein branch's two
// connections at South Upton), drawn by the right-hand track of the pair on every tenth piece (75 m): whether piece i has
// one, and where. None among our own line's bridges, where the wire comes down under a bridge, where another of these
// tracks lies on this one (a crossover, or the north leg's end on the branch: the track drawn first has it), or where a
// mast would stand in a track even moved out 3 m. With crossarms for the feeders on its masts, as on the main line where
// the high-tension line's towers do not carry the wire (a power line beside the track or not).
struct SideBridge { V3 o, t, r; double latL, latR, ybL, ybR; int kind; };
static bool side_bridge_at(const RouteData& rd, const SceneData& /*sc*/, int i, SideBridge& b) {
    if (i < 0 || i >= NBRANCH_RAILS || i % 10) return false;
    const SceneRail& p = BRANCH_RAILS[i];
    if (!(p.kind & 16384) || !(p.kind & 131072) || (p.kind & (32768 | 4096)) || p.next < 0 || under_bridge_steps(i) <= 10 || branch_piece(rd, i).hidden) return false;
    double ps, plat; route_locate(rd, p.x, p.z, ps, plat);
    if (plat < right_pole(ps) + 4.5 && plat > route_left(rd, ps) - 8.1) return false;
    const SceneRail& q = BRANCH_RAILS[p.next];
    const V3 up = {0, 1, 0}, dir = normalize(V3{q.x - p.x, 0, q.z - p.z}), rt = cross(dir, up), pw = V3{p.x, branch_height(rd, p), p.z};
    const int self = 10 + CHAIN_OF[i];
    if (!track_within(pw - rt * 3.96, 1.3, self, true, 1.5)) return false;
    bool lies = false;
    tracks_scan(pw.x, pw.z, 1.0, [&](const TrackSeg& g) {
        if (lies || g.id < 10 || g.id >= self) return;
        double dx = g.bx - g.ax, dz = g.bz - g.az, l2 = dx * dx + dz * dz, v = l2 > 1e-9 ? m_clamp(((pw.x - g.ax) * dx + (pw.z - g.az) * dz) / l2, 0, 1) : 0;
        double ex = g.ax + dx * v - pw.x, ez = g.az + dz * v - pw.z;
        if (ex * ex + ez * ez < 1.0) lies = true;
    });
    if (lies) return false;
    double lat[2] = {-(3.96 + 3.6), 3.6};
    for (int e = 0; e < 2; e++) {
        int st = 0;
        while (st < 4 && track_within(pw + rt * lat[e] + V3{0, 2.0, 0}, 2.5, self, false, 6.0)) { lat[e] += e ? 1.0 : -1.0; st++; }
        if (st == 4) return false;
    }
    b.o = pw; b.t = dir; b.r = rt; b.latL = lat[0]; b.latR = lat[1];
    for (int e = 0; e < 2; e++) {
        const V3 f = pw + rt * lat[e];
        (e ? b.ybR : b.ybL) = m_max(m_min(pw.y - 0.8, world_ground(rd, f.x, f.z) - 0.3), pw.y - 7.0);
    }
    b.kind = 3;
    return true;
}
// ---- the overhead of the North Shore's Harrison Street yard, Milwaukee ----
// One trolley wire over every track of the yard (flag YARD_WIRED of a side track, drawn with the track in build_branches), hung
// from cross-span wires: each span between two wooden poles standing clear of the tracks, or from an eyebolt in a building's
// wall (the shop's south wall over the storage tracks, and inside the shop wall to wall under the roof, over the door tracks).
// Where a span crosses a track the track's wire hangs 0.3 m under it on a hanger, and the span is drawn down to it there.
// The spans' places are data/harrison_yard_1950.json's (tools/harrison_yard.py); their spacing is ASSUMED, the 1951 air
// photograph being too coarse to show a wire. The poles are the North Shore's wooden poles with a crossarm for the feeders,
// guyed where a span pulls on them, as photographs of the yard and its ladder show (The Trolley Dodger; Don's Depot, 1948).
const int YARD_WIRED = 262144;
static void harrison_spans(MeshBuilder& mb, const World& w, int idx, V3 anchor) {
    if (LINE != LINE_MAIN) return;                       // (the spans' sections are the main line's)
    const RouteData& rd = *w.route;
    const Col wood = rgb(0.30, 0.24, 0.18), copper = rgb(0.24, 0.20, 0.16), steel = rgb(0.30, 0.32, 0.33), ins = rgb(0.30, 0.16, 0.10);
    const V3 up = {0, 1, 0};
    for (int k = 0; k < NHARRISON_SPANS; k++) {
        const YardSpan& sp = HARRISON_SPANS[k];
        if (sp.sec != idx) continue;
        struct Hit { double u; V3 p; } hit[24]; int nh = 0;
        const double ex = sp.bx - sp.ax, ez = sp.bz - sp.az, len = m_sqrt(ex * ex + ez * ez);
        if (len < 1) continue;
        for (int i = 0; i < NBRANCH_RAILS && nh < 24; i++) {
            const SceneRail& p = BRANCH_RAILS[i];
            if (!(p.kind & YARD_WIRED) || p.next < 0 || rail_sec(i) < idx - 1 || rail_sec(i) > idx + 1) continue;
            const SceneRail& q = BRANCH_RAILS[p.next];
            const double dx = q.x - p.x, dz = q.z - p.z, den = dx * ez - dz * ex;
            if (m_abs(den) < 1e-9) continue;
            const double v = ((sp.ax - p.x) * ez - (sp.az - p.z) * ex) / den, u = ((sp.ax - p.x) * dz - (sp.az - p.z) * dx) / den;
            if (v < 0 || v >= 1 || u < 0 || u > 1) continue;
            bool dup = false;                                   // (two wires meeting at a switch share a hanger)
            for (int j = 0; j < nh; j++) if (m_abs(hit[j].u - u) * len < 0.4) dup = true;
            if (dup) continue;
            const double ya = branch_height(rd, p), y = ya + (branch_height(rd, q) - ya) * v;
            int j = nh++;
            while (j > 0 && hit[j - 1].u > u) { hit[j] = hit[j - 1]; j--; }
            hit[j] = Hit{u, V3{p.x + dx * v, y + WIRE_HEIGHT, p.z + dz * v} - anchor};
        }
        if (!nh) continue;
        double top = -1e9;
        for (int j = 0; j < nh; j++) top = m_max(top, hit[j].p.y);
        const V3 along = V3{ex / len, 0, ez / len}, side = cross(along, up);
        V3 endp[2];
        for (int e = 0; e < 2; e++) {
            const double x = e ? sp.bx : sp.ax, z = e ? sp.bz : sp.az;
            const V3 out = along * (e ? 1.0 : -1.0);                       // away from the yard, along the span
            endp[e] = V3{x, 0, z} - anchor; endp[e].y = top + 0.9;
            if ((sp.ends >> e) & 1) {
                // an eyebolt in the wall, and a strain insulator on the span a little way out from it
                beam(mb, endp[e], endp[e] - out * 0.22, 0.025, 0.025, steel);
                beam(mb, endp[e] - out * 0.55, endp[e] - out * 0.85, 0.045, 0.045, ins);
                continue;
            }
            const double g = world_ground(rd, x, z) - anchor.y;
            const V3 b = V3{endp[e].x, g - 0.6, endp[e].z};
            post(mb, b, top + 2.5 - b.y, 0.13, wood);
            const V3 c = V3{b.x, top + 2.1, b.z};
            beam(mb, c - side * 1.1, c + side * 1.1, 0.06, 0.06, wood);      // the crossarm, with the feeders' pins
            for (int pin = -1; pin <= 1; pin += 2) post(mb, c + side * (pin * 0.9) + V3{0, 0.06, 0}, 0.16, 0.025, rgb(0.55, 0.62, 0.58));
            wire(mb, V3{b.x, top + 2.3, b.z}, V3{b.x, g - 0.1, b.z} + out * 3.2, 0.012, steel);      // the guy, against the span's pull
            beam(mb, endp[e] + along * (e ? -0.5 : 0.5), endp[e] + along * (e ? -0.8 : 0.8), 0.045, 0.045, ins);
        }
        // the span, end to end, drawn down to each hanger; the hangers
        V3 prev = endp[0];
        for (int j = 0; j < nh; j++) {
            const V3 h = hit[j].p + V3{0, 0.30, 0};
            wire(mb, prev, h, 0.010, steel); wire(mb, h, hit[j].p, 0.012, copper); prev = h;
        }
        wire(mb, prev, endp[1], 0.010, steel);
    }
}
// What carries a junction and lies between its tracks (tools/tower18.py: Tower 18, Lake and Wells Streets). The bents
// are of the route's own members (a cross girder, 0.4 m columns, curved knee braces), set out one by one, their columns
// in the rows of the two streets' own or outside them; the floor is the deck's own steel between tracks that part or
// meet less than a deck's width apart, a hair under the decks so that each deck's edge lies on it.
static void build_junctions_steel(MeshBuilder& mb, const World& w, int idx, V3 anchor) {
    const RouteData& rd = *w.route; const Col lsteel = rgb(0.27, 0.21, 0.17), dsteel = rgb(0.20, 0.21, 0.22), timberc = snowed(rgb(0.36, 0.30, 0.24), 0.4);
    for (int i = 0; i < NJUNCTION_BENTS; i++) {
        const JunctionBent& b = JUNCTION_BENTS[i];
        if (b.sec != idx) continue;
        const V3 P = {b.px, b.y, b.pz}, Q = {b.qx, b.y, b.qz}, d = level(Q - P);
        beam(mb, P - d * b.oa - anchor + V3{0, -2.45, 0}, Q + d * b.ob - anchor + V3{0, -2.45, 0}, 0.9, 0.42, lsteel);
        for (int e = 0; e < 2; e++) {
            if (!(b.cols & (1 << e))) continue;
            const V3 c = e ? Q : P, in = d * (e ? -1.0 : 1.0); const double g = world_ground(rd, c.x, c.z) - 0.6, over = e ? b.ob : b.oa;
            post(mb, V3{c.x - anchor.x, g - anchor.y, c.z - anchor.z}, b.y - 2.4 - g, 0.40, lsteel);
            for (int sd = 0; sd < 2; sd++) {                                   // a knee brace inwards, and outwards too where the girder runs well on beyond the column
                if (sd && over < 2.3) continue;
                const V3 a = in * (sd ? -1.0 : 1.0), o = c - anchor;
                const V3 k0 = o + a * 0.25 + V3{0, -5.2, 0}, k1 = o + a * 0.55 + V3{0, -4.1, 0}, k2 = o + a * 1.15 + V3{0, -3.35, 0}, k3 = o + a * 2.1 + V3{0, -3.0, 0};
                beam(mb, k0, k1, 0.12, 0.13, lsteel); beam(mb, k1, k2, 0.12, 0.13, lsteel); beam(mb, k2, k3, 0.12, 0.13, lsteel);
            }
        }
    }
    const V3 up = {0, 1, 0};
    for (int i = 0; i < NJUNCTION_FLOORS; i++) {
        const JunctionFloor& f = JUNCTION_FLOORS[i];
        if (f.sec != idx) continue;
        const double y = f.y - RAIL_H - TIE_H - 0.014 - anchor.y; const Col c = f.kind ? timberc : dsteel;
        V3 a = {f.x0 - anchor.x, y, f.z0 - anchor.z}, b = {f.x1 - anchor.x, y, f.z1 - anchor.z}, q = {f.x2 - anchor.x, y, f.z2 - anchor.z};
        if (cross(b - a, q - a).y < 0) { V3 t = b; b = q; q = t; }
        u32 v = mb.vert(a, up, c); mb.vert(b, up, c); mb.vert(q, up, c); mb.tri(v, v + 1, v + 2);
    }
}
// ---- what stands at a dead end of a side track (docs/DATA.md, "Bumping posts at the ends of the spurs and stub tracks") ----
// The track list marks an end that meets nothing (flag 256) and, of those, the ends of yard tracks, sidings, spurs and 'L'
// stubs near the route (flag 128). What stands there is chosen here, from what the list already says of the track:
//   on the steel structure          a steel bumping post bolted to the rails on the deck; a red target on it where the end
//                                   stands alone (a running track's stub), none in a yard of stub tracks side by side
//   in a yard (another dead end within 25 m), the North Shore's Harrison Street yard, a siding beside our own tracks
//                                   a steel bumping post, no target
//   a spur on its own, under 130 m  a pair of wheel stops clamped to the rails (a team track, a short industry spur)
//   a spur on its own, longer       a timber bumping post (an industry's spur ending away from the line)
//   an 'L' stub on the ground       a steel post with a target
// and one kind of end the list gives no post: a stub siding of the North Shore's own lying beside our tracks north of
// Howard Street, its far end dead (the stub passing tracks of the bulletin's track maps): a steel post. A through line
// that reaches the edge of the map has flag 256 alone and keeps nothing. All of it ASSUMED from the practice of the time:
// no photograph of one of these ends was found.
enum { BUMP_NONE = 0, BUMP_STEEL = 1, BUMP_STOPS = 2, BUMP_TIMBER = 3, BUMP_KIND = 7, BUMP_TARGET = 8 };
// a box of a post at a track's end, its front face towards the car (in: level, from the end back along the track)
static void bump_block(MeshBuilder& mb, V3 c, V3 in, double hx, double hy, double hz, Col side, Col front) {
    const V3 up = {0, 1, 0}, X = cross(in, up) * hx, Y = up * hy, Z = in * hz;
    mb.quad(c + Z + X - Y, c + Z - X - Y, c + Z - X + Y, c + Z + X + Y, front); mb.quad(c - Z - X - Y, c - Z + X - Y, c - Z + X + Y, c - Z - X + Y, scale(side, 0.8));
    mb.quad(c + X - Z - Y, c + X + Z - Y, c + X + Z + Y, c + X - Z + Y, scale(side, 0.9)); mb.quad(c - X + Z - Y, c - X - Z - Y, c - X - Z + Y, c - X + Z + Y, scale(side, 0.9));
    mb.quad(c + Y - X - Z, c + Y + X - Z, c + Y + X + Z, c + Y - X + Z, side);
}
// the steel post (the rail's top at the track's end is e; rr: across the track); returns where a target's staff stands on it
static V3 bump_steel(MeshBuilder& mb, V3 e, V3 in, V3 rr, bool lean) {
    const V3 up = {0, 1, 0}; const double G = 1.435 / 2 + 0.035;
    const Col stl = snowed(rgb(0.13, 0.12, 0.12), 0.2), worn = rgb(0.34, 0.24, 0.18);
    const V3 h = e + in * 1.19 + up * 0.90;
    bump_block(mb, h, in, 0.17, 0.19, 0.11, stl, worn);
    for (int sd = -1; sd <= 1; sd += 2) {
        beam(mb, e + in * 3.10 + rr * (sd * G) + up * 0.03, h + in * 0.06 + rr * (sd * 0.20) - up * 0.03, 0.05, 0.04, stl);
        beam(mb, h - in * 0.07 + rr * (sd * 0.20) - up * 0.04, e + in * 0.28 + rr * (sd * G) + up * 0.03, 0.07, 0.05, stl);
        if (!lean) bump_block(mb, e + in * 3.10 + rr * (sd * G) + up * 0.02, in, 0.10, 0.05, 0.16, stl, stl);      // the clamp on the rail
    }
    if (!lean) beam(mb, e + in * 0.22 - rr * (G + 0.14) + up * 0.05, e + in * 0.22 + rr * (G + 0.14) + up * 0.05, 0.06, 0.05, stl);
    return h + up * 0.19;
}
static void bump_target(MeshBuilder& mb, V3 staff, V3 in) {
    const V3 up = {0, 1, 0}; const Col red = rgb(0.70, 0.12, 0.10), iron = rgb(0.12, 0.12, 0.12);
    const V3 f = staff + up * 0.55, X = cross(in, up) * 0.20, Y = up * 0.20;
    bump_block(mb, staff + up * 0.17, in, 0.02, 0.19, 0.02, iron, iron);
    mb.quad(f + X - Y + in * 0.01, f - X - Y + in * 0.01, f - X + Y + in * 0.01, f + X + Y + in * 0.01, red);
    mb.quad(f - X - Y - in * 0.01, f + X - Y - in * 0.01, f + X + Y - in * 0.01, f - X + Y - in * 0.01, scale(red, 0.8));
}
void world_bumping_post(MeshBuilder& mb, V3 e, V3 in, bool lean) { const V3 staff = bump_steel(mb, e, in, cross(in, V3{0, 1, 0}), lean); if (!lean) bump_target(mb, staff, in); }
static int* DEAD_ENDS = nullptr; static int NDEAD_ENDS = 0, DEAD_ENDS_OF = -1;      // every end of a side track that meets nothing, on any line (the list is one for all)
static bool dead_end_near(int ei, double r) {
    if (!DEAD_ENDS || DEAD_ENDS_OF != NBRANCH_RAILS) {
        if (DEAD_ENDS) el_free(DEAD_ENDS);
        DEAD_ENDS_OF = NBRANCH_RAILS; NDEAD_ENDS = 0;
        for (int pass = 0; pass < 2; pass++) {
            int n = 0;
            for (int i = 0; i < NBRANCH_RAILS; i++) if ((BRANCH_RAILS[i].kind & 256) && (BRANCH_RAILS[i].next < 0 || chain_prev(i) < 0)) { if (pass) DEAD_ENDS[n] = i; n++; }
            if (!pass) DEAD_ENDS = (int*)el_alloc(sizeof(int) * (usize)(n + 1)); else NDEAD_ENDS = n;
        }
    }
    const SceneRail& a = BRANCH_RAILS[ei];
    for (int k = 0; k < NDEAD_ENDS; k++) {
        const SceneRail& b = BRANCH_RAILS[DEAD_ENDS[k]];
        if (DEAD_ENDS[k] != ei && (b.x - a.x) * (b.x - a.x) + (b.z - a.z) * (b.z - a.z) < r * r && m_abs(b.y - a.y) < 2.5) return true;
    }
    return false;
}
// ---- A side track's bed where it joins another track (0.2.85) ----
// A yard's or a spur's bed is cinders, dark, and the track it leaves may lie in pale gravel: the dark began at the switch
// with a hard line, and a yard's wide bed with a square corner. Within BED_BLEND metres of an end that joins another
// track the bed goes over to that track's ballast, and a yard's wide bed narrows to an ordinary track's shoulder.
// bed_join: is the end a joined one, and the ballast of the track it joins (ours, or the nearest other track's).
const double BED_BLEND = 30.0;
// The ballast of the track that lies beside a place within r, if one does: the line's own where the place is on its bed
// (ours), else that of the nearest other side track. (For the bed of a track laid for the freight yards: its shoulder on
// that side runs into the neighbour's ballast, so that a dark bed and a pale one lying side by side meet in no line.
// The owner, 25 December 2026.)
static bool beside_ballast(const RouteData& rd, V3 w, double r, int self, Ballast& nb, bool& ours) {
    if (RAILS_AWAY) return false;
    static int* FIRST = nullptr; static int FOF = -1, NCH = 0;
    if (FOF != NBRANCH_RAILS) {
        if (FIRST) el_free(FIRST);
        FOF = NBRANCH_RAILS; NCH = 0; for (int i = 0; i < NBRANCH_RAILS; i++) if (CHAIN_OF[i] >= NCH) NCH = CHAIN_OF[i] + 1;
        FIRST = (int*)el_alloc(sizeof(int) * (usize)(NCH + 1)); for (int c = 0; c < NCH; c++) FIRST[c] = -1;
        for (int i = 0; i < NBRANCH_RAILS; i++) if (FIRST[CHAIN_OF[i]] < 0) FIRST[CHAIN_OF[i]] = i;
    }
    double s, lat; route_locate(rd, w.x, w.z, s, lat); ours = false;
    if (s > 1 && s < route_length(rd) - 1 && lat > route_left(rd, s) - 2.0 && lat < 2.0) { nb = ballast_own(s); ours = true; return true; }
    double best = r * r; int ch = -1;
    tracks_scan(w.x, w.z, r, [&](const TrackSeg& g) {
        if (g.id == self || g.id < 10) return;
        double dx = g.bx - g.ax, dz = g.bz - g.az, l2 = dx * dx + dz * dz, v = l2 > 1e-9 ? m_clamp(((w.x - g.ax) * dx + (w.z - g.az) * dz) / l2, 0, 1) : 0;
        double ex = g.ax + dx * v - w.x, ez = g.az + dz * v - w.z, d2 = ex * ex + ez * ez;
        if (d2 < best && m_abs(g.ay + (g.by - g.ay) * v - w.y) < 1.5) { best = d2; ch = g.id - 10; }
    });
    if (ch < 0 || ch >= NCH || FIRST[ch] < 0) return false;
    nb = ballast_rail(rd, BRANCH_RAILS[FIRST[ch]]); return true;
}
static bool bed_join(const RouteData& rd, int ei, Ballast& nb) {
    if (RAILS_AWAY) return false;                                // (what is kept below is the list in use's)
    static int AT[4096], N = 0, OF = -1; static Ballast B[4096]; static bool OK[4096];
    if (OF != NBRANCH_RAILS) { OF = NBRANCH_RAILS; N = 0; }
    for (int k = 0; k < N; k++) if (AT[k] == ei) { nb = B[k]; return OK[k]; }
    const SceneRail& e = BRANCH_RAILS[ei]; bool ok = false; Ballast b = ballast_rail(rd, e);
    if (!(e.kind & 256)) {
        double s, lat; route_locate(rd, e.x, e.z, s, lat);
        if (s > 1 && s < route_length(rd) - 1 && lat > route_left(rd, s) - 3.0 && lat < 3.0) { b = ballast_own(s); ok = true; }
        else {
            double best = 4.5 * 4.5; int at = -1;
            for (int k = 0; k < NBRANCH_RAILS; k++) {
                const SceneRail& o = BRANCH_RAILS[k]; const double d = (o.x - e.x) * (o.x - e.x) + (o.z - e.z) * (o.z - e.z);
                if (d < best && CHAIN_OF[k] != CHAIN_OF[ei]) { best = d; at = k; }
            }
            if (at >= 0 && (!(BRANCH_RAILS[at].kind & BED_GRADED) || (e.kind & 4))) { b = ballast_rail(rd, BRANCH_RAILS[at]); ok = true; }      // (the track that leads to a level yard and ends where the yard's begins keeps its own: it is the yard's that goes over to it, and were it both, each had the other's)
        }
    }
    if (N < 4096) { AT[N] = ei; B[N] = b; OK[N] = ok; N++; }
    nb = b; return ok;
}
// the end of its track that the point i comes to that way (tail: towards its last point), if within `reach` along it, and how far: else -1
static int bed_end(int i, bool tail, double reach, double& dist) {
    dist = 0;
    for (int k = i;;) {
        const int nk = tail ? BRANCH_RAILS[k].next : chain_prev(k);
        if (nk < 0) return k;
        dist += m_sqrt((BRANCH_RAILS[nk].x - BRANCH_RAILS[k].x) * (BRANCH_RAILS[nk].x - BRANCH_RAILS[k].x) + (BRANCH_RAILS[nk].z - BRANCH_RAILS[k].z) * (BRANCH_RAILS[nk].z - BRANCH_RAILS[k].z));
        if (dist > reach) return -1;
        k = nk;
    }
}
// ei: the end's point; tail: it is its track's last point (else its first); s, lat: where it lies by our line.
static int bumper_form(const RouteData& rd, int ei, bool tail, bool onSteel, double s, double lat) {
    const int kind = BRANCH_RAILS[ei].kind;
    if (!(kind & 256)) return BUMP_NONE;
    double len = 0;                                                     // the track's length back from the end, as far as matters
    for (int k = ei; len < 700;) {
        const int nk = tail ? chain_prev(k) : BRANCH_RAILS[k].next;
        if (nk < 0) break;
        len += m_sqrt((BRANCH_RAILS[nk].x - BRANCH_RAILS[k].x) * (BRANCH_RAILS[nk].x - BRANCH_RAILS[k].x) + (BRANCH_RAILS[nk].z - BRANCH_RAILS[k].z) * (BRANCH_RAILS[nk].z - BRANCH_RAILS[k].z));
        k = nk;
    }
    const double left = route_left(rd, s); const bool yard = (kind & 4) != 0;
    if (!(kind & 128))
        return !yard && !onSteel && s > ROUTE_HOWARD + 1500 && s < route_length(rd) - 1 && lat > left - 9.0 && lat < 9.0 && len < 700 ? BUMP_STEEL : BUMP_NONE;
    if (onSteel) return dead_end_near(ei, 9.0) ? BUMP_STEEL : BUMP_STEEL | BUMP_TARGET;
    if (kind & YARD_WIRED) return BUMP_STEEL;
    if (!yard) return BUMP_STEEL | BUMP_TARGET;
    if (dead_end_near(ei, 25.0) || (lat > left - 15.0 && lat < 15.0)) return BUMP_STEEL;
    // (every yard track's dead end has a post that is seen, whatever its length: until 0.2.84 one under 130 m long had a pair
    // of wheel stops on the rails, which read as no bumper at all; the owner, 25 December 2026)
    return BUMP_TIMBER;
}
// ---- What stands at a switch ----
// Every switch has what throws its points beside it (the owner, 29 December 2026; src/switch_stand.cpp draws the five
// forms, docs/DATA.md has the sources). One rule for every track:
//  - A switch is where a side track's end lies on another track and leaves it gradually: on it within SW_ON at its end,
//    more than SW_ON off it only after SW_LEAST or more along. (An end that leaves at once is the same track going on, or a
//    track met at an angle; an end that never leaves is one track drawn twice.) Two ends that make one switch (a track
//    that divides into two) give one stand: of those whose stands would be within SW_SAME, the first in the list.
//  - The head block lies SW_BACK before the tracks stand SW_ON apart: about where the points begin; beside our line it
//    keeps SW_POLE along the track from the overhead's poles and bridge legs and from the signals.
//  - The stand is on the side away from where the track goes; if another track, a platform or a high-tension tower's legs
//    (within SW_TOWER of its middle) are in its way there, on the other side; if that is taken too, a low throw half way to the next track where there is room for one; else none. A
//    machine or a crank is low and near and stands on either side.
//  - The form: worked from a tower within its reach (SW_TOWERS: by power or by hand), in a running track only; else thrown
//    by hand: a high stand in a running track on the ground (a main track of ours, another line's or railroad's own track, a
//    track over SW_THROUGH long that is no yard track), with the push-button indicator where the block signals of 1938
//    were (Howard Street to within half a mile of North Chicago Junction, main tracks only); a low stand with its lamp at a
//    switch within SW_BESIDE of a running track of ours, in the wired yard at Harrison Street (as it was drawn there), and in
//    a running track on the 'L' (south of Howard Street and on the Evanston line; ASSUMED: no photograph found); a ground
//    throw at every other switch.
//  - None where the track lies in a street's paving (a tongue switch, thrown with a bar), and none in a lean section.
const double SW_ON = 0.30, SW_LEAST = 1.5, SW_BACK = 6.0, SW_SAME = 7.0, SW_THROUGH = 1200.0, SW_BESIDE = 9.0, SW_POLE = 2.4, SW_TOWER = 5.5;
const double SW_BLOCK_1938_END = 41100.0;      // beyond Howard Street: where the automatic signals of 1938 ended, about half a mile short of North Chicago Junction
enum { SWT_NONE = 0, SWT_POWER, SWT_HAND };
struct SwTower { const char* name; int works; double reach; };
// what each tower worked and how far from it [power at Tower 8, Tower 18, Howard, North Water, South Upton and Skokie
// Junction, levers and pipes at Wilson and Dempster Street: Railway Signaling 1926 and 1935, chicago-l.org; Kenosha, Racine
// and Ryan guarded crossings of other railroads and worked no switch of ours; every other tower's plant and every reach ASSUMED]
static const SwTower SW_TOWERS[] = {
    {"Wilson", SWT_HAND, 230}, {"Dempster", SWT_HAND, 260}, {"Kenosha", SWT_NONE, 0}, {"Racine", SWT_NONE, 0}, {"Ryan", SWT_NONE, 0},
    {"Howard", SWT_POWER, 380}, {"South Upton", SWT_POWER, 450}, {"Tower KO", SWT_POWER, 260}, {"", SWT_POWER, 200}};
static const SwTower& sw_tower(const char* name) {
    for (const SwTower& t : SW_TOWERS) { int k = 0; while (t.name[k] && t.name[k] == name[k]) k++; if (!t.name[k]) return t; }
    return SW_TOWERS[0];
}
struct NearTrack { double d; int id, piece; V3 c, dir; };      // the nearest track's middle line: how far, whose (TrackSeg::id), its piece, the place on it and its way
// the nearest middle line to w within `reach` at about its height, but for the track `skip`; only: of that track alone (-1: any)
static NearTrack track_nearest(V3 w, double reach, int skip, int only = -1, int skip2 = -1) {
    NearTrack o; o.d = reach; o.id = -1; o.piece = -1; o.c = w; o.dir = V3{0, 0, 1};
    tracks_scan(w.x, w.z, reach, [&](const TrackSeg& g) {
        if (g.id == skip || g.id == skip2 || (only >= 0 && g.id != only)) return;
        const double dx = g.bx - g.ax, dz = g.bz - g.az, l2 = dx * dx + dz * dz; if (l2 < 1e-6) return;
        const double v = m_clamp(((w.x - g.ax) * dx + (w.z - g.az) * dz) / l2, 0, 1), ex = g.ax + dx * v - w.x, ez = g.az + dz * v - w.z, y = g.ay + (g.by - g.ay) * v, d = m_sqrt(ex * ex + ez * ez);
        if (d < o.d && m_abs(y - w.y) < 1.5) { o.d = d; o.id = g.id; o.piece = g.piece; o.c = V3{g.ax + dx * v, y, g.az + dz * v}; const double l = m_sqrt(l2); o.dir = V3{dx / l, 0, dz / l}; }
    });
    return o;
}
// the place x metres along a side track from its end ei (tail: its last point), on the straight lines from point to point, and its way there
static bool chain_along(const RouteData& rd, int ei, bool tail, double x, V3& p, V3& dir) {
    for (int k = ei;;) {
        const int nk = tail ? chain_prev(k) : BRANCH_RAILS[k].next; if (nk < 0) return false;
        const SceneRail& a = BRANCH_RAILS[k]; const SceneRail& b = BRANCH_RAILS[nk];
        const double dx = b.x - a.x, dz = b.z - a.z, l = m_sqrt(dx * dx + dz * dz);
        if (x <= l && l > 1e-6) { const double u = x / l, ya = branch_height(rd, a), yb = branch_height(rd, b); p = V3{a.x + dx * u, ya + (yb - ya) * u, a.z + dz * u}; dir = V3{dx / l, 0, dz / l}; return true; }
        x -= l; k = nk;
    }
}
static double chain_length(int chain) {
    static float* LEN = nullptr; static int OF = -1, OFG = -1, NCH = 0;
    if (OF != NBRANCH_RAILS || OFG != LINE_GEN) {
        if (LEN) el_free(LEN);
        OF = NBRANCH_RAILS; OFG = LINE_GEN; NCH = 0; for (int i = 0; i < NBRANCH_RAILS; i++) if (CHAIN_OF[i] >= NCH) NCH = CHAIN_OF[i] + 1;
        LEN = (float*)el_alloc(sizeof(float) * (usize)(NCH + 1)); for (int c = 0; c <= NCH; c++) LEN[c] = 0;
        for (int i = 0; i < NBRANCH_RAILS; i++) { const SceneRail& a = BRANCH_RAILS[i]; if (a.next < 0) continue; const SceneRail& b = BRANCH_RAILS[a.next]; LEN[CHAIN_OF[i]] += (float)m_sqrt((b.x - a.x) * (b.x - a.x) + (b.z - a.z) * (b.z - a.z)); }
    }
    return chain >= 0 && chain < NCH ? LEN[chain] : 0;
}
// what stands at the switch the end ei of a side track makes, if it makes one (sw.o in the world, not yet from an anchor)
static bool switch_find(const World& w, int ei, bool tail, SwitchStand& sw) {
    const RouteData& rd = *w.route; const SceneRail& e = BRANCH_RAILS[ei]; if (e.kind & 256) return false;
    const int self = 10 + CHAIN_OF[ei]; V3 p, dir;
    if (!chain_along(rd, ei, tail, 0.3, p, dir) || track_nearest(p, 3.0, self).d > SW_ON) return false;
    double X = -1;
    for (double x = 0.5; x <= 42.0 && X < 0; x += 0.5) { if (!chain_along(rd, ei, tail, x, p, dir)) break; if (track_nearest(p, 3.0, self).d > SW_ON) X = x; }
    double xs = m_max(0.6, X - SW_BACK);
    if (X < SW_LEAST || !chain_along(rd, ei, tail, xs, p, dir)) return false;
    NearTrack par = track_nearest(p, 3.0, self); if (par.id < 0) return false;
    V3 t = par.dir; if (dot(t, dir) < 0) t = t * -1.0;
    {   // beside our line the head block keeps SW_POLE along the track from the overhead's poles and bridge legs and from the signals
        double s0, l0; route_locate(rd, par.c.x, par.c.z, s0, l0);
        if (s0 > 1 && s0 < route_length(rd) - 1 && l0 > route_left(rd, s0) - SW_BESIDE && l0 < SW_BESIDE) {
            double near = 1e9;                                                  // the nearest of them: how far along the line (signed)
            for (int k = wire_index(s0 - SW_POLE); k < NWIRE && WIRE_S[k] < s0 + SW_POLE; k++) if (m_abs(WIRE_S[k] - s0) < m_abs(near)) near = WIRE_S[k] - s0;
            for (int k = 0; k < w.scene->nsignals; k++) { const double d = w.scene->signals[k].s - s0; if (m_abs(d) < SW_POLE && m_abs(d) < m_abs(near)) near = d; }
            if (m_abs(near) < SW_POLE) {
                const double way = dot(t, route_frame(rd, s0).t) >= 0 ? 1.0 : -1.0;      // along the side track is this way along the line
                const double back = xs + way * (near - SW_POLE), on = xs + way * (near + SW_POLE);      // the two places SW_POLE from it, along the side track
                const double lo = 0.4, hi = m_max(lo, X - 1.0); const bool okB = back >= lo && back <= hi, okO = on >= lo && on <= hi;
                if (okB || okO) {
                    xs = okB && (!okO || m_abs(back - xs) <= m_abs(on - xs)) ? back : on;
                    if (!chain_along(rd, ei, tail, xs, p, dir)) return false;
                    par = track_nearest(p, 3.0, self); if (par.id < 0) return false;
                    t = par.dir; if (dot(t, dir) < 0) t = t * -1.0;
                }
            }
        }
    }
    const V3 r = cross(t, V3{0, 1, 0});
    V3 pX, dX; if (!chain_along(rd, ei, tail, X + 3.0, pX, dX) && !chain_along(rd, ei, tail, X, pX, dX)) return false;
    const NearTrack px = track_nearest(pX, 8.0, self, par.id);
    const double bend = dot(pX - (px.id >= 0 ? px.c : par.c), r) >= 0 ? 1.0 : -1.0;       // the side the track goes off to
    double s, lat; route_locate(rd, par.c.x, par.c.z, s, lat);
    const bool byLine = s > 1 && s < route_length(rd) - 1 && lat > route_left(rd, s) - SW_BESIDE && lat < SW_BESIDE;
    if (byLine && world_track_paved(s)) return false;
    auto running = [&](int id, int piece) {                               // a running track: no siding, no yard track
        if (id < 10) return true;
        const int kind = BRANCH_RAILS[piece >= 0 ? piece : ei].kind;
        if (kind & (4 | YARD_WIRED | YARD_GRADED)) return false;
        return (kind & (16384 | 524288 | 1048576)) != 0 || chain_length(id - 10) > SW_THROUGH;
    };
    const bool run = running(par.id, par.piece) || running(self, ei);
    const bool wired = ((e.kind | (par.piece >= 0 ? BRANCH_RAILS[par.piece].kind : 0)) & YARD_WIRED) != 0;
    const bool el = LINE == LINE_EVANSTON || s < ROUTE_HOWARD + 400 || (e.kind & 1);
    sw.form = SWS_NONE; sw.indicator = false; sw.pipe = 1;
    if (run) {                                                             // within a tower's reach?
        double best = 1e18; int works = SWT_NONE; V3 at = {0, 0, 0};
        auto tower = [&](const char* name, double x, double z) {
            const SwTower& tw = sw_tower(name); const double d2 = (x - par.c.x) * (x - par.c.x) + (z - par.c.z) * (z - par.c.z);
            if (d2 < tw.reach * tw.reach && d2 < best) { best = d2; works = tw.works; at = V3{x, 0, z}; }
        };
        for (int k = 0; k < NSWITCH_TOWERS; k++) tower(SWITCH_TOWERS[k].name, SWITCH_TOWERS[k].x, SWITCH_TOWERS[k].z);
        tower("Tower 18", TOWER18[0], TOWER18[1]);
        if (works == SWT_POWER) sw.form = SWS_MACHINE;
        if (works == SWT_HAND) { sw.form = SWS_CRANK; sw.pipe = dot(at - V3{par.c.x, 0, par.c.z}, t) >= 0 ? 1.0 : -1.0; }
    }
    if (sw.form == SWS_NONE) sw.form = wired ? SWS_LOW : run ? (el ? SWS_LOW : SWS_HIGH) : byLine && !el ? SWS_LOW : SWS_THROW;
    const bool low = sw.form == SWS_MACHINE || sw.form == SWS_CRANK;
    const double reach = low ? 1.55 : el ? 1.80 : 2.30, clear = sw.form == SWS_HIGH ? 2.15 : low ? 1.75 : 1.90;
    const StationPlat* plats; const int nplats = world_platforms(&plats);
    auto free_at = [&](V3 q) {
        if (track_nearest(V3{q.x, par.c.y, q.z}, clear, self, -1, par.id).id >= 0) return false;
        for (int k = 0; k < w.scene->ntowers; k++) { const SceneTower& tw = w.scene->towers[k]; if ((tw.x - q.x) * (tw.x - q.x) + (tw.z - q.z) * (tw.z - q.z) < SW_TOWER * SW_TOWER) return false; }      // within a high-tension tower's legs
        double qs, ql; route_locate(rd, q.x, q.z, qs, ql); if (high_platform_at(qs, ql, 0.4)) return false;
        for (int k = 0; k < nplats; k++) { const StationPlat& pl = plats[k]; if (qs > pl.s0 - 1.5 && qs < pl.s1 + 1.5 && ql > m_min(pl.in, pl.out) - 0.6 && ql < m_max(pl.in, pl.out) + 0.6) return false; }
        return true;
    };
    double side = 0, out = reach;
    for (int k = 0; k < 2 && side == 0; k++) { const double sd = k ? bend : -bend; if (free_at(par.c + r * (sd * reach))) side = sd; }
    if (side == 0 && !low) {                                               // between two tracks: a low throw, where they stand far enough apart
        for (int k = 0; k < 2 && side == 0; k++) {
            const double sd = k ? bend : -bend; const V3 q = par.c + r * (sd * 3.0);
            const NearTrack n = track_nearest(V3{q.x, par.c.y, q.z}, 3.5, self, -1, par.id); if (n.id < 0) continue;
            const double gap = dot(n.c - par.c, r) * sd;
            if (gap >= 3.5 && gap < 6.6) { side = sd; out = gap / 2; sw.form = SWS_THROW; sw.indicator = false; }
        }
    }
    if (side == 0) return false;
    sw.indicator = sw.form == SWS_HIGH && par.id < 10 && LINE != LINE_EVANSTON && s > ROUTE_HOWARD + 400 && s < ROUTE_HOWARD + SW_BLOCK_1938_END;
    if (sw.indicator && !free_at(par.c + r * (side * (out + 0.95)) + t * 0.95)) sw.indicator = false;
    sw.o = par.c; sw.t = t; sw.out = r * side; sw.reach = out;
    return true;
}
void (*WORLD_SWITCH_SEEN)(V3 at, int form, bool indicator, int end) = nullptr;
static void build_switch_stands(MeshBuilder& mb, const World& w, int idx, V3 anchor) {
    if (LEAN) return;
    static int* ENDS = nullptr; static int NENDS = 0, OF = -1, OFG = -1;      // every end of a side track that is no dead end: its point twice over, and 1 if it is the track's last
    if (OF != NBRANCH_RAILS || OFG != LINE_GEN) {
        if (ENDS) el_free(ENDS);
        OF = NBRANCH_RAILS; OFG = LINE_GEN; NENDS = 0; int cap = 0;
        for (int pass = 0; pass < 2; pass++) {
            if (pass) { ENDS = (int*)el_alloc(sizeof(int) * (usize)(cap + 1)); }
            for (int i = 0; i < NBRANCH_RAILS; i++) {
                const SceneRail& a = BRANCH_RAILS[i]; if (a.kind & 256) continue;
                const int pv = chain_prev(i);
                if (pv < 0 && a.next >= 0) { if (pass) ENDS[NENDS++] = i * 2; else cap++; }
                if (a.next < 0 && pv >= 0) { if (pass) ENDS[NENDS++] = i * 2 + 1; else cap++; }
            }
        }
    }
    for (int a = 0; a < NENDS; a++) {
        const int ei = ENDS[a] >> 1; if (rail_sec(ei) != idx) continue;
        SwitchStand sw; if (!switch_find(w, ei, (ENDS[a] & 1) != 0, sw)) continue;
        bool twice = false;
        for (int b = 0; b < a && !twice; b++) {
            const int ej = ENDS[b] >> 1; const double dx = BRANCH_RAILS[ej].x - BRANCH_RAILS[ei].x, dz = BRANCH_RAILS[ej].z - BRANCH_RAILS[ei].z;
            if (dx * dx + dz * dz > 60.0 * 60.0) continue;
            SwitchStand o; if (switch_find(w, ej, (ENDS[b] & 1) != 0, o)) { const V3 d = o.o - sw.o; twice = d.x * d.x + d.z * d.z < SW_SAME * SW_SAME; }
        }
        if (twice) continue;
        if (WORLD_SWITCH_SEEN) WORLD_SWITCH_SEEN(sw.o + sw.out * sw.reach, sw.form, sw.indicator, ei);
        sw.o = sw.o - anchor; switch_stand(mb, sw);
    }
}
// Tower 18, the interlocking tower inside the junction at Lake and Wells Streets (taken down in 1969: it stood where the
// eastbound Lake Street track was then carried through). A two-storey frame building with a hipped roof, a band of
// windows all round its upper floor, a door at track level and an outside stair to the upper floor (chicago-l.org, Tower
// 18: the text, and photographs from about 1900 to 1969). It is src/tower18.cpp's: the whole tower with its room near to, a
// plain form far off, its windows' glass in the section's own mesh (tower18_build, called below with the junction's tracks).
// Tower 8, the interlocking tower at Wells and Van Buren Streets (taken down in 1955), and every other switch tower are
// src/switch_tower.cpp's, each drawn from its row of settings (switch_towers_build, called below). The plain stand-in that
// stood for Tower 8 here from 0.2.63 (build_tower8) is gone; its place is still tools/tower8.py's (TOWER8).
// ---- Another railroad's track on the ground: its bank, and where the bank comes to a span ----
// Such a track (rail_other) was given the bank every side track has: from the shoulder's edge down to the land as surveyed, as
// far out as one look at that land 1 m beyond the shoulder said. Where the ground one sees is not that land (cut down to a
// street the track bridges, or to our own bridge's opening) the bank's foot hung in the air or stood metres short of the
// ground, each rail length's at another distance; and where the track went on over a street on its steel the bank simply
// stopped, open, with no abutment (the two-track lines under our bridges at 89.83 and 90.47 mi in Milwaukee, each of which
// crosses South 6th Street beside ours). Now:
//  - its bank falls at 1 in BANK_RUN from the shoulder's edge to the ground as it is drawn (bank_out: the section's own mesh,
//    stand_from), at most BANK_MOST out;
//  - where the bank comes to a span of the track's own (the next piece is on steel) and the rails stand RETURN_LEAST or more
//    over the ground under the span's end, the last RETURN_BACK of it stand between concrete return walls, an abutment closes
//    its end (the one a walled fill has where it goes on over steel: breast, seat and back wall), and at the walls' far end the bank's
//    slope is carried round onto the wall's face. A street crosses such a track on the slant as often as not, and a bank
//    with open slopes ran down into its roadway; between return walls it does not. ASSUMED: the form (a U abutment of
//    concrete; no photograph of either bridge is in hand).
const double BANK_RUN = 1.5, BANK_MOST = 21.0, RETURN_BACK = 12.0, RETURN_LEAST = 1.8;
// how far out a bank that falls from `top` at (x, z), going the level way (ox, oz), comes to the ground as section idx draws it
static double bank_out(const RouteData& rd, int idx, double x, double z, double top, double ox, double oz) {
    const double step = 0.75; double h0 = top - stand_from(rd, x, z, idx);
    if (h0 <= 0) return 0;
    for (double o = step; o < BANK_MOST + 0.01; o += step) {
        const double h1 = top - o / BANK_RUN - stand_from(rd, x + ox * o, z + oz * o, idx);
        if (h1 <= 0) return o - step + step * h0 / (h0 - h1);
        h0 = h1;
    }
    return BANK_MOST;
}
// ---- The bridges of the Chicago & North Western's bank over the streets (cnw_bank.h) ----
// One bridge for all the tracks abreast: a shallow steel floor, 0.8 to 1.05 m from the rail to its underside as the posted headroom leaves it, between two plate girders at its edges, on rows of steel columns at the
// kerbs; and at each end an abutment of masonry along the street, with a pier under each girder's end and a wing that holds the bank's slope, square to the tracks. The abutments' places are the map's, the form of
// floor and columns is the usual one of the City's track elevation [ASSUMED: no photograph of one from below is in hand; the wings and the dark floor are on the photograph of 1938-39]. Over the river it stands on two piers.
// It is drawn once, with the piece of the westernmost track that passes its middle, wherever that is drawn: in a section, in a square of another line's railway, and from far off (`plain`).
static const BankSpan* bank_span(const SceneRail& p, const SceneRail& q) {      // the bridge that this piece of track draws, or none
    for (int i = 0; i < NCNW_SPANS; i++) {
        const BankSpan& S = CNW_SPANS[i]; if (m_abs(S.lz - p.z) > 12 || m_abs(S.lx - p.x) > 12) continue;
        const double dx = q.x - p.x, dz = q.z - p.z, l2 = dx * dx + dz * dz, u = ((S.lx - p.x) * dx + (S.lz - p.z) * dz) / m_max(l2, 1e-6), off = m_abs((S.lx - p.x) * dz - (S.lz - p.z) * dx) / m_sqrt(m_max(l2, 1e-6));
        if (u >= 0 && u < 1 && off < 1.5) return &S;
    }
    return nullptr;
}
static void bank_bridge(MeshBuilder& mb, const World& world, const BankSpan& S, int idx, V3 anchor, bool plain) {
    const RouteData& rd = *world.route;
    const V3 up = {0, 1, 0}, t = {S.tx, 0, S.tz}, r = {S.tz, 0, -S.tx}, C = V3{S.x, S.rail, S.z} - anchor;      // t south along the tracks, r east across them
    const Col steel = snowed(rgb(0.20, 0.205, 0.21), 0.15), lit = scale(steel, 1.35), under = rgb(0.165, 0.165, 0.17), stone = snowed(rgb(0.60, 0.585, 0.54), 0.2), cap = snowed(rgb(0.68, 0.665, 0.62), 0.3);
    const double EDGE = 2.32, dk = -RAIL_H - TIE_H - 0.03, SEAT = 0.7, w = S.west - EDGE, e = S.east + EDGE;
    auto P = [&](double lat, double along, double y) { return C + r * lat + t * along + up * (S.rise * along + y); };
    auto face = [&](int k, double lat) { return k ? S.f1 + S.g1 * lat : S.f0 + S.g0 * lat; };
    auto low = [&](double lat, double along) { const V3 q = P(lat, along, 0) + anchor; return stand_from(rd, q.x, q.z, idx) - S.rail - S.rise * along; };      // the ground there, from the rails down
    const double road = S.road - S.rail; const bool wet = S.road < 177.0;
    // the floor, and the girders at its edges
    auto deck = [&](double y, Col c, V3 n) { face4(mb, P(w, face(0, w) - SEAT, y), P(e, face(0, e) - SEAT, y), P(e, face(1, e) + SEAT, y), P(w, face(1, w) + SEAT, y), n, c); };
    deck(dk, steel, up); deck(-S.under, under, up * -1.0);
    const double gt = 0.32, gb = -S.under - 0.10;
    for (int sd = 0; sd < 2; sd++) {
        const double l = sd ? e : w, a = face(0, l) - (plain ? 0 : SEAT), b = face(1, l) + (plain ? 0 : SEAT), sg = sd ? 1 : -1; const V3 out = r * sg;
        if (plain) { mb.quad(P(l, a, gb), P(l, b, gb), P(l, b, gt), P(l, a, gt), steel, false, true); continue; }
        auto slab = [&](double y0, double y1, double h) {      // a flange: its top and underside, its two edges
            face4(mb, P(l - h, a, y1), P(l + h, a, y1), P(l + h, b, y1), P(l - h, b, y1), up, lit); face4(mb, P(l - h, a, y0), P(l + h, a, y0), P(l + h, b, y0), P(l - h, b, y0), up * -1.0, under);
            for (int q = -1; q <= 1; q += 2) face4(mb, P(l + h * q, a, y0), P(l + h * q, b, y0), P(l + h * q, b, y1), P(l + h * q, a, y1), r * (double)q, steel);
        };
        slab(gt - 0.05, gt, 0.17); slab(gb, gb + 0.05, 0.17);
        for (int q = -1; q <= 1; q += 2) face4(mb, P(l + 0.03 * q, a, gb + 0.05), P(l + 0.03 * q, b, gb + 0.05), P(l + 0.03 * q, b, gt - 0.05), P(l + 0.03 * q, a, gt - 0.05), r * (double)q, steel);
        const int n = (int)((b - a) / 1.5) + 1;                 // its stiffeners, on the outer face (the inner one is seen from the tracks alone)
        for (int k = 0; k <= n; k++) {
            const double s = a + 0.1 + (b - a - 0.2) * k / n, x0 = l + 0.03 * sg, x1 = l + 0.15 * sg;
            face4(mb, P(x1, s - 0.05, gb + 0.05), P(x1, s + 0.05, gb + 0.05), P(x1, s + 0.05, gt - 0.05), P(x1, s - 0.05, gt - 0.05), out, lit);
            for (int q = -1; q <= 1; q += 2) face4(mb, P(x0, s + 0.05 * q, gb + 0.05), P(x1, s + 0.05 * q, gb + 0.05), P(x1, s + 0.05 * q, gt - 0.05), P(x0, s + 0.05 * q, gt - 0.05), t * (double)q, steel);
        }
    }
    if (!plain) {                                               // the floor's beams, seen from the street: from girder to girder, on the slant where the street is
        const double A = m_max(face(0, w), face(0, e)), B = m_min(face(1, w), face(1, e)); const int n = m_abs(S.g0 - S.g1) < 0.05 ? (int)((S.f1 - S.f0) / 1.4) : (int)((B - A) / 1.4);
        for (int k = 1; k < n; k++) {
            auto at = [&](double lat, double d) { return m_abs(S.g0 - S.g1) < 0.05 ? S.f0 + (S.f1 - S.f0) * k / n + S.g0 * lat + d : A + (B - A) * k / n + d; };
            const double y0 = -S.under - 0.09, y1 = -S.under; face4(mb, P(w, at(w, -0.13), y0), P(e, at(e, -0.13), y0), P(e, at(e, 0.13), y0), P(w, at(w, 0.13), y0), up * -1.0, scale(under, 0.85));
            for (int q = -1; q <= 1; q += 2) face4(mb, P(w, at(w, 0.13 * q), y0), P(e, at(e, 0.13 * q), y0), P(e, at(e, 0.13 * q), y1), P(w, at(w, 0.13 * q), y1), t * (double)q, under);
        }
    }
    // the rows of columns, each under a cap; in the river two piers
    for (int k = S.row; k < S.row + S.nrow; k++) {
        const BankRow& R = CNW_ROWS[k]; const V3 d = normalize(r + t * R.g), nn = V3{d.z, 0, -d.x} * (dot(V3{d.z, 0, -d.x}, t) < 0 ? -1.0 : 1.0); const double ct = -S.under, cb = ct - 0.42;
        auto Q = [&](double lat, double o, double y) { return P(lat, R.c + R.g * lat, 0) + nn * o + up * (y - S.rise * (R.c + R.g * lat)) ; };
        if (wet) {
            const double a = w - 0.5, b = e + 0.5, h = plain ? 0.9 : 0.8, yb = road - 2.0;
            for (int q = -1; q <= 1; q += 2) { face4(mb, Q(a, h * q, yb), Q(b, h * q, yb), Q(b, h * q, ct), Q(a, h * q, ct), nn * (double)q, stone); const double l = q > 0 ? b : a; face4(mb, Q(l, -h, yb), Q(l, h, yb), Q(l, h, ct), Q(l, -h, ct), r * (double)q, stone); }
            face4(mb, Q(a, -h, ct), Q(b, -h, ct), Q(b, h, ct), Q(a, h, ct), up, cap); continue;
        }
        const double a = R.from - 0.35, b = R.to + 0.35, h = 0.19;
        if (plain) { for (int i = 0; i < R.n; i++) { const double l = R.from + (R.to - R.from) * i / (R.n - 1); mb.quad(Q(l - 0.2, 0, road - 0.3), Q(l + 0.2, 0, road - 0.3), Q(l + 0.2, 0, ct), Q(l - 0.2, 0, ct), steel, false, true); } continue; }
        face4(mb, Q(a, -h, cb), Q(b, -h, cb), Q(b, h, cb), Q(a, h, cb), up * -1.0, under);
        for (int q = -1; q <= 1; q += 2) { face4(mb, Q(a, h * q, cb), Q(b, h * q, cb), Q(b, h * q, ct), Q(a, h * q, ct), nn * (double)q, steel); const double l = q > 0 ? b : a; face4(mb, Q(l, -h, cb), Q(l, h, cb), Q(l, h, ct), Q(l, -h, ct), r * (double)q, steel); }
        for (int i = 0; i < R.n; i++) {
            const double l = R.from + (R.to - R.from) * i / (R.n - 1);
            auto pillar = [&](double hw, double y0, double y1, Col c, bool top) {
                for (int q = -1; q <= 1; q += 2) { face4(mb, Q(l - hw, hw * q, y0), Q(l + hw, hw * q, y0), Q(l + hw, hw * q, y1), Q(l - hw, hw * q, y1), nn * (double)q, c); face4(mb, Q(l + hw * q, -hw, y0), Q(l + hw * q, hw, y0), Q(l + hw * q, hw, y1), Q(l + hw * q, -hw, y1), d * (double)q, c); }
                if (top) face4(mb, Q(l - hw, -hw, y1), Q(l + hw, -hw, y1), Q(l + hw, hw, y1), Q(l - hw, hw, y1), up, cap);
            };
            pillar(0.30, road - 0.8, road + 0.45, stone, true); pillar(0.16, road + 0.45, cb, steel, false); pillar(0.24, cb - 0.22, cb, lit, false);
        }
    }
    // the walks are paved from the kerb to the wall, a hand's breadth over the roadway, as far as the bridge covers them
    if (!plain && !wet && S.nrow > 1 && m_abs(S.g0 - S.g1) < 0.05) for (int k = 0; k < 2; k++) {
        const BankRow& R = CNW_ROWS[k ? S.row + S.nrow - 1 : S.row]; const double in = k ? -0.70 : 0.70, x0 = w - 1.4, x1 = e + 1.4; if (m_abs(R.g - S.g0) > 0.2 || m_abs(face(k, 0) - R.c - in) < 1.0) continue;
        const Col walk = snowed(rgb(0.62, 0.61, 0.58), 0.6), kerbc = snowed(rgb(0.70, 0.69, 0.66), 0.4); V3 a[6], b[6];      // at the kerb, at the wall
        for (int j = 0; j < 6; j++) {
            const double l = x0 + (x1 - x0) * j / 5; a[j] = P(l, R.c + R.g * l + in, 0); b[j] = P(l, face(k, l) + (k ? 0.05 : -0.05), 0); const V3 q = a[j] + anchor;
            a[j].y = b[j].y = world_road_ground(world, q.x, q.z, true) + 0.19 - anchor.y;
        }
        for (int j = 0; j < 5; j++) {
            face4(mb, a[j], a[j + 1], b[j + 1], b[j], up, walk); face4(mb, a[j] - up * 0.3, a[j + 1] - up * 0.3, a[j + 1], a[j], t * (k ? -1.0 : 1.0), kerbc);
        }
        for (int j = 0; j < 6; j += 5) face4(mb, a[j] - up * 0.3, b[j] - up * 0.3, b[j], a[j], r * (j ? 1.0 : -1.0), kerbc);
    }
    // the abutments
    for (int k = 0; k < 2; k++) {
        const double sg = k ? -1 : 1, g = k ? S.g1 : S.g0; const V3 d = normalize(r + t * g); V3 out = {-d.z, 0, d.x}; if (dot(out, t) * sg < 0) out = out * -1.0;      // out: from the wall under the bridge
        const double seat = -S.under - 0.02, foot = m_min(road, m_min(low(w, face(k, w) + sg), low(e, face(k, e) + sg))) - 1.0;
        auto W = [&](double lat, double o, double y) { const double a = face(k, lat); return P(lat, a, 0) + out * o + up * (y - S.rise * a); };      // on the wall's line, o before it
        face4(mb, W(w, 0, foot), W(e, 0, foot), W(e, 0, seat), W(w, 0, seat), out, stone);
        if (!plain) { face4(mb, W(w, 0, seat), W(e, 0, seat), W(e, -SEAT, seat), W(w, -SEAT, seat), up, cap); face4(mb, W(w, -SEAT, seat), W(e, -SEAT, seat), W(e, -SEAT, dk), W(w, -SEAT, dk), out, scale(stone, 0.8)); }
        for (int sd = 0; sd < 2; sd++) {                        // its two ends: the pier, and the wing down the bank's slope
            const double s = sd ? 1 : -1, l0 = sd ? e : w, edge = (sd ? S.east : S.west) + s * 2.35, at = face(k, l0), th = 0.55; const V3 o = r * s;
            auto G = [&](double lat, double along, double y) { return P(lat, at + sg * along, y); };      // along: before the wall
            double end = edge; for (double q = 0.5; q <= 16; q += 0.5) { end = edge + s * q; if (-FORM_DROP - q / BANK_RUN < low(end, at - sg * 0.6)) break; }
            const double yb = m_min(foot, low(end, at + sg * 0.5) - 1.0), ye = m_max(low(end, at - sg * 0.6), low(end, at + sg * 0.5)), yt = -FORM_DROP + 0.18, x0 = l0 + s * (plain ? 0 : 0.35);
            face4(mb, G(x0, 0.0, yb), G(end, 0.0, yb), G(end, 0.0, ye), G(x0, 0.0, yt), t * sg, stone);
            if (plain) continue;
            face4(mb, G(x0, 0.0, yt), G(end, 0.0, ye), G(end, -th, ye), G(x0, -th, yt), up, cap); face4(mb, G(x0, -th, yt - 1.2), G(end, -th, ye - 1.2), G(end, -th, ye), G(x0, -th, yt), t * -sg, stone);
            // (the pier stands a hand's breadth out from wall and wing, and a little over the girder it takes the end of)
            const double p0 = l0 - s * 0.35, p1 = l0 + s * 0.45, pf = 0.22, pb = -SEAT - 0.25, ph = gt + 0.10;
            face4(mb, G(p0, pf, yb), G(p1, pf, yb), G(p1, pf, ph), G(p0, pf, ph), t * sg, stone); face4(mb, G(p1, pf, yb), G(p1, pb, yb), G(p1, pb, ph), G(p1, pf, ph), o, stone);
            face4(mb, G(p0, pf, yb), G(p0, 0.0, yb), G(p0, 0.0, ph), G(p0, pf, ph), o * -1.0, stone); face4(mb, G(p0, 0.0, -0.40), G(p0, pb, -0.40), G(p0, pb, ph), G(p0, 0.0, ph), o * -1.0, stone);
            face4(mb, G(p0, pb, -0.60), G(p1, pb, -0.60), G(p1, pb, ph), G(p0, pb, ph), t * -sg, stone); face4(mb, G(p0, pf, ph), G(p1, pf, ph), G(p1, pb, ph), G(p0, pb, ph), up, cap);
        }
    }
}
// the mottle of the ballast of a level yard's tracks (BED_GRADED), by the place and not by the length of track: where two of them part or lie side by side it is the same on both
static double bed_mottle(V3 w) {
    const double u = w.x / 7.0, v = w.z / 7.0, i = m_floor(u), j = m_floor(v), a = ease01(u - i), b = ease01(v - j); auto h = [&](int p, int q) { return hash2((int)i + p, (int)j + q + 7001); };
    return 1 + 0.16 * ((h(0, 0) * (1 - a) + h(1, 0) * a) * (1 - b) + (h(0, 1) * (1 - a) + h(1, 1) * a) * b - 0.5);
}
// The colour of the wide ground at a place as it is drawn (build_tile: each of its points has one, and its squares go over from the one to the other), where no water, beach or far land is; the last square's points are kept.
struct WideLook {
    int i = -1, j = -1; Col c[4];
    Col at(const RouteData& rd, double x, double z) {
        const double fx = (x - rd.gx0) / rd.gstep, fz = (z - rd.gz0) / rd.gstep; const int a = (int)m_floor(fx), b = (int)m_floor(fz);
        if (a != i || b != j) for (int k = 0; k < 4; k++) {
            const int gi = a + (k & 1), gj = b + (k >> 1); const double px = rd.gx0 + gi * rd.gstep, pz = rd.gz0 + gj * rd.gstep; double s, lat; route_locate(rd, px, pz, s, lat);
            const V3 n = normalize(V3{(grid_at(rd, gi - 1, gj) - grid_at(rd, gi + 1, gj)) * 0.1, 2 * rd.gstep, (grid_at(rd, gi, gj - 1) - grid_at(rd, gi, gj + 1)) * 0.1});
            c[k] = ground_colour(px, pz, s, hash2(gi, gj), hash2(gi / 3, gj / 3 + 9), m_clamp((1 - n.y) * 6, 0, 1));
        }
        i = a; j = b; return blend(blend(c[0], c[1], fx - a), blend(c[2], c[3], fx - a), fz - b);
    }
};
static void build_branches(MeshBuilder& mb, MeshBuilder& nb, MeshBuilder& fb, const World& w, int idx, V3 anchor, int share, int of) {
    if (!share) {
        build_junctions_steel(mb, w, idx, anchor);
        tower18_build(mb, nb, fb, idx, anchor, SE.snow);
        switch_towers_build(mb, nb, fb, *w.route, idx, anchor, SE.snow);      // every other switch tower, each from its row of settings (src/switch_tower.cpp)
        build_switch_stands(mb, w, idx, anchor);                                // what stands at each switch (switch_find)
    }
    // Drawn as the route's own tracks are, by the same measures: the same ballast and its mottle,
    // ties at the same pitch, rails with a bright head; on the 'L' the same solid deck under each
    // track, the same brown girders beside it, a bent of the same members every 50 ft. A curve is
    // drawn as a curve (a cubic through the track's points, cut finer the sharper it bends), so a
    // track is one unbroken ribbon; where it leaves another track it leaves along it; and through
    // a switch the timbers are common (tie_extent). A track's height near the route is the route's
    // (the generator's weight in the upper bits of kind), so that it joins.
    const RouteData& rd = *w.route;
    const Col head = rgb(0.62, 0.63, 0.66), web = rgb(0.33, 0.22, 0.16), lsteel = rgb(0.27, 0.21, 0.17), lgirder = rgb(0.25, 0.20, 0.16);
    const Col dsteel = rgb(0.20, 0.21, 0.22), dsteelLo = rgb(0.14, 0.15, 0.16);
    V3 up = {0, 1, 0};
    int pieces = 0, piece = 0;
    for (int i = 0; i < NBRANCH_RAILS; i++) pieces += rail_sec(i) == idx && BRANCH_RAILS[i].next >= 0;
    const int from = share_at(pieces, share, of), to = share_at(pieces, share + 1, of);
    for (int i = 0; i < NBRANCH_RAILS && piece < to; i++) {
        const SceneRail& p = BRANCH_RAILS[i];
        if (rail_sec(i) != idx || p.next < 0) continue;
        if (piece++ < from) continue;
        const SceneRail& q = BRANCH_RAILS[p.next];
        BPiece bp = branch_piece(rd, i);
        if (p.kind & RAIL_BANK_SPAN) if (const BankSpan* S = bank_span(p, q)) bank_bridge(mb, w, *S, idx, anchor, false);
        if (p.kind & YARD_WIRED) {
            // a track of the Harrison Street yard: its trolley wire, straight from point to point over it (the yard's span
            // wires and their hangers are harrison_spans'); over a switch it runs on to meet the wire of the track it leaves
            const V3 pa = V3{p.x, branch_height(rd, p), p.z} - anchor, pb = V3{q.x, branch_height(rd, q), q.z} - anchor;
            wire(mb, pa + V3{0, WIRE_HEIGHT, 0}, pb + V3{0, WIRE_HEIGHT, 0}, 0.016, rgb(0.24, 0.20, 0.16));
        }
        if (p.kind & 16384) {
            // The North Shore's own overhead on its other lines: one trolley wire over each track, hung from bracket arms on
            // wooden poles beside it (flag 32768: on its left). ASSUMED: the form of the supports (the wire is certain).
            const Col wood = rgb(0.30, 0.24, 0.18), copper = rgb(0.24, 0.20, 0.16);
            double ya = branch_height(rd, p), yb = branch_height(rd, q);
            V3 pa = V3{p.x, ya, p.z} - anchor, pb = V3{q.x, yb, q.z} - anchor;
            // (Over the switch that joins it to ours the wire runs on to meet our own: it stopped in the air where the
            // switch began. Under a bridge - flag 65536 - it comes down to 4.7 m, eased over ten pieces each way.)
            auto wireH = [&](int at) {
                int n = under_bridge_steps(at);
                if (n > 10) return WIRE_HEIGHT;
                double t = 1.0 - n / 10.0; t = t * t * (3 - 2 * t);
                return WIRE_HEIGHT - (WIRE_HEIGHT - 4.7) * t;
            };
            double ha = wireH(i), hb = wireH(p.next);
            wire(mb, pa + V3{0, ha, 0}, pb + V3{0, hb, 0}, 0.016, copper);
            double ps, plat; route_locate(rd, p.x, p.z, ps, plat);
            bool byOurs = plat < right_pole(ps) + 4.5 && plat > route_left(rd, ps) - 8.1;      // among our own line's poles and wires
            const bool cat = (p.kind & 131072) != 0;
            if (cat && !(p.kind & 32768)) {
                // 0.2.35: the Mundelein branch's two connections at South Upton (the wye's north leg, and the branch from
                // South Upton Tower to Green Bay Junction) had the Skokie Valley's overhead: compound catenary on steel
                // bridges spanning both tracks, about 250 ft apart (docs/NSL_BRANCHES_1950.md, section 5). The right-hand
                // track of the pair draws the bridges and both tracks' messengers between them; a span without a bridge at
                // either end keeps the plain contact wire.
                SideBridge B, B0, B1;
                if (side_bridge_at(rd, *w.scene, i, B)) {
                    const double hl[2] = {0.0, -3.96};
                    catenary_bridge_at(mb, nb, fb, B.o, B.t, B.r, B.latL, B.latR, B.ybL, B.ybR, hl, 2, B.kind, anchor);
                    if (B.kind == 3 && side_bridge_at(rd, *w.scene, i + 10, B1) && B1.kind == 3 && CHAIN_OF[i + 10] == CHAIN_OF[i])
                        for (int e = 0; e < 2; e++) for (int fq = 0; fq < 6; fq++) {                   // the feeders on to the next bridge, sagging
                            const V3 a0 = B.o + B.r * ((e ? B.latR : B.latL) + FEED_X[fq]) + V3{0, GIRDER_HI + FEED_Y[fq] + 0.25, 0} - anchor;
                            const V3 a1 = B1.o + B1.r * ((e ? B1.latR : B1.latL) + FEED_X[fq]) + V3{0, GIRDER_HI + FEED_Y[fq] + 0.25, 0} - anchor;
                            V3 pv = a0;
                            for (int j = 1; j <= 3; j++) { double u = j / 3.0; V3 pj = a0 + (a1 - a0) * u + V3{0, -0.55 * 4 * u * (1 - u), 0}; wire(mb, pv, pj, 0.012, copper); pv = pj; }
                        }
                }
                const int b0 = i - i % 10, b1 = b0 + 10;
                if (b1 < NBRANCH_RAILS && CHAIN_OF[b0] == CHAIN_OF[i] && CHAIN_OF[b1] == CHAIN_OF[i] && side_bridge_at(rd, *w.scene, b0, B0) && side_bridge_at(rd, *w.scene, b1, B1)) {
                    const double ua = (i - b0) / 10.0, ub = (i + 1 - b0) / 10.0, dip = 0.62 * m_min(1.0, length(B1.o - B0.o) / CAT_SPAN);
                    const V3 rta = cross(normalize(V3{q.x - p.x, 0, q.z - p.z}), V3{0, 1, 0});
                    V3 rtb = rta;
                    if (q.next >= 0) { const SceneRail& q2 = BRANCH_RAILS[q.next]; rtb = cross(normalize(V3{q2.x - q.x, 0, q2.z - q.z}), V3{0, 1, 0}); }
                    for (int tr = 0; tr < 2; tr++) {
                        const V3 ca = pa + V3{0, ha, 0} - rta * (tr * 3.96), cb = pb + V3{0, hb, 0} - rtb * (tr * 3.96);
                        wire(mb, ca + V3{0, 0.22, 0}, cb + V3{0, 0.22, 0}, 0.011, copper);                                   // the secondary messenger
                        const V3 ma = ca + V3{0, 1.0 - dip * 4 * ua * (1 - ua), 0}, mz = cb + V3{0, 1.0 - dip * 4 * ub * (1 - ub), 0};
                        wire(mb, ma, mz, 0.013, copper);                                                                     // the primary messenger, sagging
                        if (i != b0) wire(nb, ma, ca + V3{0, 0.22, 0}, 0.007, copper);                                       // a hanger
                    }
                }
            }
            if (!cat && i % 6 == 0 && !(p.kind & 4096) && !byOurs && !bp.hidden && ha > WIRE_HEIGHT - 0.01) {
                const int selfId = 10 + CHAIN_OF[i];
                const bool leftSide = (p.kind & 32768) != 0;
                V3 dir = normalize(V3{q.x - p.x, 0, q.z - p.z}), rt = cross(dir, up);          // the track's own right
                V3 pw = V3{p.x, ya, p.z};
                // Double track (the other track of the pair lies 4 m off on the inner side): supported as our main line is,
                // by a wooden pole either side of the two tracks with crossarms for the feeders near its top and a span wire
                // between the pair from which the two trolley wires hang (no messenger: these lines had plain trolley wire).
                // The right-hand track of the pair draws it. A single track has a pole and bracket arm on its outer side.
                const bool paired = track_within(pw + rt * (leftSide ? 3.96 : -3.96), 1.3, selfId, true, 1.5);
                if (paired) {
                    if (!leftSide) {
                        const double poleTop = WIRE_HEIGHT + 4.2, lats[2] = {3.6, -(3.96 + 3.6)};
                        auto support = [&](V3 cw, V3 r, V3* foot) {                                 // the two poles' feet at a place, or false if one would stand in a track
                            for (int e = 0; e < 2; e++) {
                                V3 bw = cw + r * lats[e];
                                if (track_within(bw + V3{0, 2.0, 0}, 2.5, selfId, false, 6.0)) return false;
                                bw.y = m_min(world_ground(rd, bw.x, bw.z), cw.y) - 0.8; foot[e] = bw;
                            }
                            return true;
                        };
                        V3 foot[2];
                        if (support(pw, rt, foot)) {
                            for (int e = 0; e < 2; e++) {
                                V3 b = foot[e] - anchor;
                                post(mb, b, pa.y + poleTop - b.y, 0.14, wood);
                                for (int arm = 0; arm < 2; arm++) { V3 c = V3{b.x, pa.y + poleTop - 0.5 - arm * 0.75, b.z}; beam(mb, c - rt * 1.15, c + rt * 1.15, 0.07, 0.07, wood); }
                            }
                            V3 t0 = V3{foot[0].x - anchor.x, pa.y + WIRE_HEIGHT + 1.3, foot[0].z - anchor.z}, t1 = V3{foot[1].x - anchor.x, pa.y + WIRE_HEIGHT + 1.3, foot[1].z - anchor.z};
                            V3 w0 = pa + V3{0, WIRE_HEIGHT + 0.30, 0}, w1 = pa - rt * 3.96 + V3{0, WIRE_HEIGHT + 0.30, 0};
                            wire(mb, t0, w0, 0.011, copper); wire(mb, w0, w1, 0.011, copper); wire(mb, w1, t1, 0.011, copper);
                            wire(mb, w0, w0 - V3{0, 0.30, 0}, 0.012, copper); wire(mb, w1, w1 - V3{0, 0.30, 0}, 0.012, copper);
                            // the feeders on to the next pair of poles, sagging
                            int kn = i; for (int st = 0; st < 6 && kn >= 0; st++) kn = BRANCH_RAILS[kn].next;
                            if (kn >= 0 && BRANCH_RAILS[kn].next >= 0 && !(BRANCH_RAILS[kn].kind & 4096) && wireH(kn) > WIRE_HEIGHT - 0.01) {
                                const SceneRail& pn = BRANCH_RAILS[kn]; const SceneRail& qn = BRANCH_RAILS[pn.next];
                                V3 dn = normalize(V3{qn.x - pn.x, 0, qn.z - pn.z}), rn = cross(dn, up), nw = V3{pn.x, branch_height(rd, pn), pn.z}, fn[2];
                                double ns, nlat; route_locate(rd, pn.x, pn.z, ns, nlat);
                                bool nOurs = nlat < right_pole(ns) + 4.5 && nlat > route_left(rd, ns) - 8.1;
                                if (!nOurs && !branch_piece(rd, kn).hidden && support(nw, rn, fn))
                                    for (int e = 0; e < 2; e++) for (int arm = 0; arm < 2; arm++) for (int sg = -1; sg <= 1; sg += 2) {
                                        V3 a0 = V3{foot[e].x, pw.y + poleTop - 0.4 - arm * 0.75, foot[e].z} + rt * (sg * 0.95) - anchor, a1 = V3{fn[e].x, nw.y + poleTop - 0.4 - arm * 0.75, fn[e].z} + rn * (sg * 0.95) - anchor, mid = (a0 + a1) * 0.5 + V3{0, -0.4, 0};
                                        wire(mb, a0, mid, 0.012, copper); wire(mb, mid, a1, 0.012, copper);
                                    }
                            }
                        }
                    }
                } else {
                    V3 r = rt * (leftSide ? -1.0 : 1.0);
                    V3 base = pa + r * 2.75; double gy = world_ground(rd, p.x + r.x * 2.75, p.z + r.z * 2.75) - anchor.y;
                    if (!track_within(V3{p.x + r.x * 2.75, ya + 2.0, p.z + r.z * 2.75}, 2.2, selfId, false, 6.0)) {      // (no pole in another track)
                        base.y = m_min(gy, pa.y) - 0.6;
                        double top = pa.y + WIRE_HEIGHT + 1.5;
                        post(mb, base, top - base.y, 0.13, wood);
                        V3 arm0 = V3{base.x, pa.y + WIRE_HEIGHT + 0.55, base.z}, arm1 = pa + V3{0, WIRE_HEIGHT + 0.55, 0} - r * 0.5;
                        beam(mb, arm0, arm1, 0.06, 0.06, wood);
                        wire(mb, V3{base.x, top - 0.1, base.z}, arm1, 0.012, copper);            // the stay from the pole's top to the arm's end
                        wire(mb, pa + V3{0, WIRE_HEIGHT + 0.52, 0}, pa + V3{0, WIRE_HEIGHT, 0}, 0.012, copper);
                    }
                }
            }
        }
        // The first pieces of a switch off one of our own tracks lie on that track, and are left out as
        // a second bed on the same ground. Their rails are drawn all the same, so that the turnout's
        // rails begin at the track's own rails and draw away from them (they began a hand's breadth
        // off, square-ended, two or three rail lengths along, where the first piece clear of the track started).
        bool railsOnly = false;
        if (bp.hidden) {
            if (p.kind & 8192) continue;
            bool leaves = false;
            for (int k = p.next, st = 0; k >= 0 && st < 5 && !leaves; st++) { if (BRANCH_RAILS[k].next < 0) break; if (!branch_piece(rd, k).hidden) leaves = true; k = BRANCH_RAILS[k].next; }
            for (int k = chain_prev(i), st = 0; k >= 0 && st < 5 && !leaves; st++) { if (!branch_piece(rd, k).hidden) leaves = true; k = chain_prev(k); }
            if (!leaves) continue;
            railsOnly = true;
        }
        const int self = 10 + CHAIN_OF[i], prev = chain_prev(i);
        bool onSteel = (p.kind & 1) != 0, yard = (p.kind & 4) != 0;
        // North of Howard a railroad running beside ours stood on fill and crossed the streets on girder
        // bridges as ours does, not on a steel trestle (which is what a track well above the ground is
        // otherwise drawn on): only the 'L' structure, and the spans over our own track, are steel there.
        if (onSteel && bp.beside && bp.sA > ROUTE_HOWARD + 400 && !(p.kind & 512)) onSteel = false;
        // Over a street's subway dug through the banks (route.h: SUBWAY_BOX) a track is on its steel from walk to walk, so that
        // no bank runs down into the roadway (0.2.83)
        const double subw = subway_street(p.x, p.z);
        if (subw < 15.0 && !(p.kind & (4 | 4096 | 8192))) onSteel = true;
        const bool beside = bp.beside;
        // (another railroad's track on the ground, and what its bank has at a span's end: see bank_out)
        auto steel_drawn = [&](int k) {                                    // is the piece from point k on its steel, as this one is judged above
            const SceneRail& a = BRANCH_RAILS[k]; if (a.next < 0) return false;
            bool st = (a.kind & 1) != 0;
            if (st && !(a.kind & 512)) { const BPiece b = branch_piece(rd, k); if (b.beside && b.sA > ROUTE_HOWARD + 400) st = false; }
            if (!st && !(a.kind & (4 | 4096 | 8192)) && subway_street(a.x, a.z) < 15.0) st = true;
            return st;
        };
        struct EndWalls { bool walled, abutA, abutB; };                   // between return walls; an abutment across its first end, across its last
        auto end_walls = [&](int k) {
            EndWalls o = {false, false, false}; const SceneRail& a = BRANCH_RAILS[k];
            if (WORLD_BED_OLD || a.next < 0 || !rail_other(a) || steel_drawn(k)) return o;
            auto len = [](int u, int v) { const double dx = BRANCH_RAILS[v].x - BRANCH_RAILS[u].x, dz = BRANCH_RAILS[v].z - BRANCH_RAILS[u].z; return m_sqrt(dx * dx + dz * dz); };
            auto high = [&](int pt, int toward) {                          // the rails at a span's end over the ground under its first 6 m (as surveyed: the same answer whichever section asks)
                const SceneRail& e = BRANCH_RAILS[pt]; const V3 d = level(V3{BRANCH_RAILS[toward].x - e.x, 0, BRANCH_RAILS[toward].z - e.z});
                double low = world_ground(rd, e.x, e.z); for (int k = 1; k <= 2; k++) low = m_min(low, world_ground(rd, e.x + d.x * (3.0 * k), e.z + d.z * (3.0 * k)));
                return branch_height(rd, e) - low >= RETURN_LEAST;
            };
            double dist = 0;
            for (int kk = a.next, pt = a.next; kk >= 0 && BRANCH_RAILS[kk].next >= 0 && dist < RETURN_BACK - 0.5;) {      // ahead
                if (steel_drawn(kk)) { if (!(BRANCH_RAILS[kk].kind & 512) && high(pt, BRANCH_RAILS[kk].next)) { o.walled = true; o.abutB = dist == 0; } break; }
                if (!rail_other(BRANCH_RAILS[kk])) break;
                dist += len(kk, BRANCH_RAILS[kk].next); kk = BRANCH_RAILS[kk].next; pt = kk;
            }
            dist = 0;
            for (int kk = chain_prev(k), pt = k; kk >= 0 && dist < RETURN_BACK - 0.5;) {                                 // behind
                if (steel_drawn(kk)) { if (!(BRANCH_RAILS[kk].kind & 512) && high(pt, kk)) { o.walled = true; o.abutA = dist == 0; } break; }
                if (!rail_other(BRANCH_RAILS[kk])) break;
                dist += len(kk, pt); pt = kk; kk = chain_prev(kk);
            }
            return o;
        };
        const bool other = !WORLD_BED_OLD && (rail_other(p) || ((p.kind & (RAIL_DUG | 4 | TRACK_LEVELLED)) == RAIL_DUG)) && !onSteel && !railsOnly;      // (the North Shore's own other lines too where they lie in a cutting: its floor is the foot of the shoulder there, and a bank run out by the old rule lay under it)
        const EndWalls EW = other ? end_walls(i) : EndWalls{false, false, false};
        const bool coneA = EW.walled && !EW.abutA && !(prev >= 0 && (steel_drawn(prev) || end_walls(prev).walled));
        const bool coneB = EW.walled && !EW.abutB && !(q.next >= 0 && (steel_drawn(p.next) || end_walls(p.next).walled));
        auto G = [&](double x, double z) { return other ? stand_from(rd, x, z, idx) : world_ground(rd, x, z); };      // the ground its bank stands on
        WideLook wide; auto ground_look = [&](double x, double z, Col& c, V3& n) {        // the colour and the light of that ground where the section's own mesh has it (a field's own colour on a field)
            if (!stand_look(rd, idx, x, z, c, n)) return false;
            const int f = field_at(x, z); if (f) c = field_land(f, x, z);
            return true;
        };
        auto ground_within = [&](V3 c, double r, double above) {          // track_within, but a track that is on its steel there is no neighbour on the ground
            return track_within_but(c, r, self, false, above, [&](const TrackSeg& g) { return other && g.piece >= 0 && steel_drawn(g.piece); });
        };
        V3 A = bp.A, B = bp.B, chord = level(B - A);
        double L = m_sqrt((B.x - A.x) * (B.x - A.x) + (B.z - A.z) * (B.z - A.z));
        // the curve through the points: at each, heading for the next from the one before; at an end, along the track it meets
        V3 m1, m2;
        if (prev >= 0) m1 = V3{(q.x - BRANCH_RAILS[prev].x) * 0.5, 0, (q.z - BRANCH_RAILS[prev].z) * 0.5}; else m1 = join_dir(A, chord, self) * L;
        if (q.next >= 0) m2 = V3{(BRANCH_RAILS[q.next].x - p.x) * 0.5, 0, (BRANCH_RAILS[q.next].z - p.z) * 0.5}; else m2 = join_dir(B, chord, self) * L;
        V3 d1 = level(m1), d2 = level(m2);
        double bend = m_max(m_abs(d1.x * chord.z - d1.z * chord.x), m_abs(d2.x * chord.z - d2.z * chord.x));     // the sine of the angle between chord and curve at its ends
        if (dot(d1, chord) < 0.5 || dot(d2, chord) < 0.5) { m1 = m2 = chord * L; bend = 0; }                        // a kink in the data: straight
        int n = 1 + (int)(bend / 0.023); if (n > 8) n = 8;
        struct Fr { V3 p, r; double d; } F[9];
        for (int j = 0; j <= n; j++) {
            double u = (double)j / n, u2 = u * u, u3 = u2 * u;
            V3 P = A * (2 * u3 - 3 * u2 + 1) + m1 * (u3 - 2 * u2 + u) + B * (-2 * u3 + 3 * u2) + m2 * (u3 - u2);
            V3 T = level(A * (6 * u2 - 6 * u) + m1 * (3 * u2 - 4 * u + 1) + B * (-6 * u2 + 6 * u) + m2 * (3 * u2 - 2 * u));
            if (dot(T, T) < 0.5) T = chord;
            P.y = A.y + (B.y - A.y) * u;
            F[j].p = P; F[j].r = cross(T, up);
            F[j].d = j ? F[j - 1].d + m_sqrt((P.x - F[j - 1].p.x) * (P.x - F[j - 1].p.x) + (P.z - F[j - 1].p.z) * (P.z - F[j - 1].p.z)) : 0;
        }
        const double lower = 0.006 + 0.002 * (CHAIN_OF[i] % 3);        // a side track's bed lies a hair under the route's, so that where two overlap one shows, not a flicker of both
        // (the Harrison Street yard lies in cinders, as the 1951 air photograph shows it: dark between the rails and between the tracks)
        const bool cinder = (p.kind & (YARD_WIRED | YARD_GRADED)) != 0;
        const Ballast BL = ballast_rail(rd, p);
        const Col bal = snowed(BL.top, 0.5), balLo = snowed(BL.low, 0.5);
        // (the bed where its track joins another: bed_join) the joined ends within BED_BLEND of this piece, and the bed's
        // colour at `along` metres from the piece's start
        double dP = 1e9, dN = 1e9; Ballast nbP = BL, nbN = BL; bool jP = false, jN = false; const double over = (p.kind & BED_GRADED) ? 60.0 : BED_BLEND;      // (a level yard's tracks leave the main at easy turnouts: one comes clear of the other's ballast 20 to 45 m on)
        if (!onSteel && !railsOnly) {
            double d; const int e0 = bed_end(i, false, over, d); if (e0 >= 0 && bed_join(rd, e0, nbP)) { jP = true; dP = d; }
            const int e1 = bed_end(p.next >= 0 ? p.next : i, true, over, d); if (e1 >= 0 && bed_join(rd, e1, nbN)) { jN = true; dN = d; }
        }
        const Col jPt = snowed(nbP.top, 0.5), jPl = snowed(nbP.low, 0.5), jNt = snowed(nbN.top, 0.5), jNl = snowed(nbN.low, 0.5);
        auto sstep = [](double t) { t = m_clamp(t, 0, 1); return t * t * (3 - 2 * t); };
        auto bedc = [&](bool low, double along) {
            Col c = low ? balLo : bal;
            if (jP) c = blend(low ? jPl : jPt, c, sstep((dP + along) / over));
            if (jN) c = blend(low ? jNl : jNt, c, sstep((dN + F[n].d - along) / over));
            return c;
        };
        // an end that meets nothing: the ballast tapers off beyond it, and what stands at such an end stands there (bumper_form)
        for (int end = 0; end < 2; end++) {
            const SceneRail& ep = end ? q : p;
            if (railsOnly || !(ep.kind & 256) || (end ? q.next >= 0 : prev >= 0)) continue;
            V3 rr = end ? F[n].r : F[0].r, e = (end ? F[n].p : F[0].p) - anchor, out = cross(up, rr) * (end ? 1.0 : -1.0);
            if (!onSteel) {
                const double al = end ? F[n].d : 0.0; const Col cb = bedc(false, al), cl = bedc(true, al);
                if (rail_level(ep)) {
                    // A track laid for the freight yards ends square: the bed runs BED_PAST beyond the rails' ends and comes down
                    // there as it does at its sides, corners and all, and its foot runs out onto the ground as the sides' does.
                    // (It ended in a point 7 m beyond, three flat triangles on the ground: in a yard a row of grey triangles
                    // behind the bumping posts. The owner, 26 December 2026.)
                    const double hw2 = 1.5, fw2 = hw2 + 0.85, top2 = -RAIL_H - 0.03 - lower, yb = -FORM_DROP, BED_PAST = 1.2;
                    const V3 ew = e + anchor; double ts, tl; route_locate(rd, ew.x, ew.z, ts, tl);
                    auto P = [&](double lat, double along, double y) { return e + rr * lat + out * along + up * y; };
                    auto gcol = [&](V3 lp) { const V3 w = lp + anchor; return ground_colour(w.x, w.z, ts, 0.5, 0.5, 0.15); };
                    const bool floor = (ep.kind & YARD_GRADED) != 0;
                    auto lowc = [&](V3 lp) { return floor ? blend(cl, gcol(lp), 0.5) : cl; };
                    auto tri = [&](V3 a, Col ca, V3 b, Col cc, V3 c, Col cd, V3 nm) { const u32 v = mb.vert(a, nm, ca); mb.vert(b, nm, cc); mb.vert(c, nm, cd); if (end) mb.tri(v, v + 1, v + 2); else mb.tri(v, v + 2, v + 1); };
                    auto quad = [&](V3 a, Col ca, V3 b, Col cc, V3 c, Col cd, V3 d, Col ce, V3 nm) { tri(a, ca, b, cc, c, cd, nm); tri(a, ca, c, cd, d, ce, nm); };      // (left near, left far, right far, right near)
                    const V3 Al = P(-hw2, 0, top2), Ar = P(hw2, 0, top2), Bl = P(-hw2, BED_PAST, top2), Br = P(hw2, BED_PAST, top2);
                    const V3 Cl = P(-fw2, 0, yb), Cr = P(fw2, 0, yb), Dl = P(-fw2, BED_PAST, yb), Dr = P(fw2, BED_PAST, yb), El = P(-fw2, BED_PAST + 0.85, yb), Er = P(fw2, BED_PAST + 0.85, yb);
                    const double rise = FORM_DROP + top2;
                    const V3 nl = normalize(rr * -rise + up * 0.85), nr = normalize(rr * rise + up * 0.85), ne = normalize(out * rise + up * 0.85);
                    quad(Al, cb, Bl, cb, Br, cb, Ar, cb, up);
                    quad(Cl, lowc(Cl), Dl, lowc(Dl), Bl, cb, Al, cb, nl); quad(Ar, cb, Br, cb, Dr, lowc(Dr), Cr, lowc(Cr), nr);
                    quad(Bl, cb, El, lowc(El), Er, lowc(Er), Br, cb, ne);
                    tri(Dl, lowc(Dl), El, lowc(El), Bl, cb, normalize(nl + ne)); tri(Br, cb, Er, lowc(Er), Dr, lowc(Dr), normalize(nr + ne));
                    // the foot, out onto the ground: from the bed's lower edge all round the end
                    const V3 ring[6] = {Cl, Dl, El, Er, Dr, Cr}; const V3 dirs[6] = {rr * -1.0, rr * -1.0, normalize(out - rr), normalize(out + rr), rr, rr}; V3 foot[6]; Col fc[6];
                    for (int k = 0; k < 6; k++) {
                        const V3 w0 = ring[k] + anchor, pr = w0 + dirs[k] * 1.0; const double d = w0.y - world_ground(rd, pr.x, pr.z), wdt = m_clamp(1.5 * (d + 0.15), 0.9, 14.0);
                        V3 f = w0 + dirs[k] * wdt; f.y = m_min(world_ground(rd, f.x, f.z) - 0.06, w0.y); foot[k] = f - anchor; fc[k] = gcol(foot[k]);
                    }
                    for (int k = 0; k < 5; k++) quad(foot[k], fc[k], foot[k + 1], fc[k + 1], ring[k + 1], lowc(ring[k + 1]), ring[k], lowc(ring[k]), up);
                } else {
                    double hw2 = 1.5, top2 = -RAIL_H - 0.03 - lower;
                    V3 l0 = e - rr * hw2 + up * top2, r0 = e + rr * hw2 + up * top2, tip = e + out * 7.0 + up * (-FORM_DROP - 0.05);
                    V3 l1 = e - rr * (hw2 + 0.85) + up * -FORM_DROP, r1 = e + rr * (hw2 + 0.85) + up * -FORM_DROP;
                    if (end) { mb.tri(mb.vert(l0, up, cb), mb.vert(tip, up, cl), mb.vert(r0, up, cb)); mb.tri(mb.vert(l1, up, cl), mb.vert(tip, up, cl), mb.vert(l0, up, cb)); mb.tri(mb.vert(r0, up, cb), mb.vert(tip, up, cl), mb.vert(r1, up, cl)); }
                    else { mb.tri(mb.vert(r0, up, cb), mb.vert(tip, up, cl), mb.vert(l0, up, cb)); mb.tri(mb.vert(l0, up, cb), mb.vert(tip, up, cl), mb.vert(l1, up, cl)); mb.tri(mb.vert(r1, up, cl), mb.vert(tip, up, cl), mb.vert(r0, up, cb)); }
                }
            }
            const int form = bumper_form(rd, end ? p.next : i, end != 0, onSteel, end ? bp.sB : bp.sA, end ? bp.lB : bp.lA);
            if (!form) continue;
            // (y = 0 is the top of the rail; `in` runs from the track's end back along it, towards a car coming up to the end)
            const V3 in = out * -1.0, xr = cross(in, up); const double G = 1.435 / 2 + 0.035;
            auto block = [&](V3 c, double hx, double hy, double hz, Col side, Col front) { bump_block(mb, c, in, hx, hy, hz, side, front); };
            V3 staff = e;                                                // where a target's staff stands
            if ((form & BUMP_KIND) == BUMP_STEEL) {
                // A steel bumping post of the commercial pattern (the Hayes Track Appliance Company's and the Buda Company's
                // were the common ones): a cast head at coupler height, 0.90 m over the rail; from it two tension
                // members run down and forward to the running rails 1.8 m ahead, and two compression legs down and back
                // to the rails by the track's end, an angle across their feet. Bolted to the rails, so the same on the
                // ground and on a deck. Black, its struck face worn to rust. ASSUMED: every size but the head's height.
                staff = bump_steel(mb, e, in, rr, LEAN);
            } else if ((form & BUMP_KIND) == BUMP_STOPS) {
                // A pair of wheel stops (the Hayes and the Q & C patterns): a steel casting clamped on each rail a metre from
                // its end, a curved face to the wheel's tread and a heel behind. ASSUMED sizes.
                if (LEAN) continue;
                const Col stl = snowed(rgb(0.15, 0.13, 0.12), 0.2);
                for (int sd = -1; sd <= 1; sd += 2) {
                    const V3 c = e + in * 0.95 + rr * (sd * G), X = xr * 0.055;
                    const V3 a0 = c + in * 0.30 + up * 0.01, a1 = c + in * 0.10 + up * 0.12, a2 = c - in * 0.02 + up * 0.30, a3 = c - in * 0.22 + up * 0.30, a4 = c - in * 0.30 + up * 0.01;
                    mb.quad(a0 + X, a0 - X, a1 - X, a1 + X, stl); mb.quad(a1 + X, a1 - X, a2 - X, a2 + X, scale(stl, 1.25));      // the face to the wheel, in two slopes
                    mb.quad(a2 - X, a3 - X, a3 + X, a2 + X, stl); mb.quad(a3 - X, a4 - X, a4 + X, a3 + X, scale(stl, 0.8));      // its top and its heel
                    for (int f = -1; f <= 1; f += 2) {                   // the two cheeks
                        const V3 o = X * (double)f, nm = xr * (double)f; const Col cc = scale(stl, 0.9);
                        const u32 v = mb.vert(a4 + o, nm, cc); mb.vert(a0 + o, nm, cc); mb.vert(a1 + o, nm, cc); mb.vert(a2 + o, nm, cc); mb.vert(a3 + o, nm, cc);      // (a fan from the heel's foot: the face is hollow)
                        for (u32 k = 1; k < 4; k++) { if (f > 0) mb.tri(v, v + k, v + k + 1); else mb.tri(v, v + k + 1, v + k); }
                    }
                }
            } else {
                // A timber bumping post: two uprights set in the ground between the rails' ends, a striking timber across
                // their faces at coupler height, each upright braced from behind down to the ground beyond the track's end.
                const Col tim = snowed(rgb(0.30, 0.22, 0.15), 0.3);
                const V3 c = e + in * 0.6;
                for (int sd = -1; sd <= 1; sd += 2) {
                    block(c + rr * (sd * 0.62) + up * 0.50, 0.11, 0.65, 0.11, tim, scale(tim, 0.9));
                    beam(mb, c + rr * (sd * 0.62) + up * 0.95, c + rr * (sd * 0.62) + out * 1.6 - up * 0.10, 0.09, 0.09, tim);
                }
                block(c + in * 0.25 + up * 0.90, 1.15, 0.15, 0.14, tim, scale(tim, 1.1));
                staff = c + up * 1.15;
            }
            if ((form & BUMP_TARGET) && !LEAN) {
                // a red target on a staff over the post, facing along the track both ways: at the stub end of a running track
                bump_target(mb, staff, in);
            }
        }
        // ties, at the pitch of the route's own and square to the track; through a switch the senior track's run under both
        const bool tieBand = LEAN && !quality().leanTies;
        if (!railsOnly && tieBand)
            for (int j = 0; j < n; j++) {
                Col TIE_BAND = snowed(Col{::TIE_BAND.r, ::TIE_BAND.g, ::TIE_BAND.b, 255}, 0.3); TIE_BAND.a = ::TIE_BAND.a;
                const V3 a = F[j].p - anchor - up * RAIL_H, b = F[j + 1].p - anchor - up * RAIL_H;
                u32 v = mb.vert(a - F[j].r * 1.3, up, TIE_BAND); mb.vert(a + F[j].r * 1.3, up, TIE_BAND); mb.vert(b + F[j + 1].r * 1.3, up, TIE_BAND); mb.vert(b - F[j + 1].r * 1.3, up, TIE_BAND);
                mb.tri(v, v + 2, v + 1, true); mb.tri(v, v + 3, v + 2, true);
            }
        if (!railsOnly && !tieBand) {
            double len = F[n].d; int nt = (int)(len / 0.55 + 0.5); if (nt < 1) nt = 1;
            for (int k = 0, j = 0; k < nt; k++) {
                double dd = (k + 0.5) / nt * len;
                while (j < n - 1 && F[j + 1].d < dd) j++;
                double u = (dd - F[j].d) / m_max(1e-6, F[j + 1].d - F[j].d), h = hash2(i * 17 + k, 9);
                V3 pw = F[j].p + (F[j + 1].p - F[j].p) * u, r = normalize(F[j].r + (F[j + 1].r - F[j].r) * u), wd = cross(up, r) * 0.115;
                double iv[8]; int np = tie_pieces(pw, r, self, iv);
                V3 o = pw - anchor - up * RAIL_H;
                Col c = snowed(rgb(0.25 + 0.08 * h, 0.19 + 0.06 * h, 0.14 + 0.04 * h), 0.3);
                for (int q = 0; q < np; q++) {
                    V3 l0 = r * iv[2 * q], l1 = r * iv[2 * q + 1];
                    // (wound as the route's own ties are: they were wound the other way, their tops facing down, and so stood
                    // unlit, near black beside the route's brown)
                    mb.quad(o + l0 - wd, o + l1 - wd, o + l1 + wd, o + l0 + wd, c);
                    if (onSteel) { V3 d = up * -TIE_H; Col cs = scale(c, 0.8); mb.quad(o + l0 - wd + d, o + l1 - wd + d, o + l1 - wd, o + l0 - wd, cs); mb.quad(o + l1 + wd + d, o + l0 + wd + d, o + l0 + wd, o + l1 + wd, cs); }
                }
            }
        }
        // (another line's railway, seen from this one, may cross a river that lies on no section here: the bents' feet stand under its water)
        auto footing = [&](double x, double z) { const double g = world_ground(rd, x, z), wl = RAILS_AWAY ? world_water_near(rd, x, z, 6.0) : 1e30; return wl < 1e29 ? m_min(g, wl - 1.2) : g; };
        if (!railsOnly && onSteel && (p.kind & 2) && !(p.kind & 512) && subw > 9.0 && A.y - footing(p.x, p.z) > 2.6 && !(prev >= 0 && end_walls(prev).abutB)) {      // (none where a bank's abutment carries the span's end)
            // a bent, of the members of the route's own: a cross girder on two columns with curved knee
            // braces. No column stands where another track runs, nor in our own track bed, nor in the roadway of a
            // street's subway (subw: the bents either side of it stand at its kerbs).
            V3 c = F[0].p - anchor, r = F[0].r;
            double sc_, lc_; route_locate(rd, p.x, p.z, sc_, lc_);
            if (!(lc_ > route_left(rd, sc_) - 1.0 && lc_ < 1.0 && m_abs(A.y - route_frame(rd, sc_).p.y) < 1.0)) {      // (within the route's own structure its bents carry this track)
                beam(mb, c - r * 2.4 + V3{0, -2.45, 0}, c + r * 2.4 + V3{0, -2.45, 0}, 0.9, 0.42, lsteel);
                for (int sd = -1; sd <= 1; sd += 2) {
                    V3 fw = F[0].p + r * (sd * 1.7);
                    double sf, lf; route_locate(rd, fw.x, fw.z, sf, lf);
                    if (lf > route_left(rd, sf) - 2.3 && lf < 2.3 && sf > 1 && sf < route_length(rd) - 1) continue;
                    if (track_within(fw, 2.2, self, false, 0.6)) continue;
                    double g = footing(fw.x, fw.z) - 0.6;
                    post(mb, V3{fw.x - anchor.x, g - anchor.y, fw.z - anchor.z}, A.y - 2.4 - g, 0.40, lsteel);
                    V3 k0 = c + r * (sd * 1.45) + V3{0, -5.2, 0}, k1 = c + r * (sd * 1.15) + V3{0, -4.1, 0}, k2 = c + r * (sd * 0.55) + V3{0, -3.35, 0}, k3 = c + r * (sd * -0.4) + V3{0, -3.0, 0};
                    beam(mb, k0, k1, 0.12, 0.13, lsteel); beam(mb, k1, k2, 0.12, 0.13, lsteel); beam(mb, k2, k3, 0.12, 0.13, lsteel);
                }
            }
        }
        for (int j = 0; j < n; j++) {
            const V3 a = F[j].p - anchor, b = F[j + 1].p - anchor, ra = F[j].r, rb = F[j + 1].r, t = level(b - a);
            const V3 Aw = F[j].p, Bw = F[j + 1].p;
            const bool bedded = (p.kind & BED_GRADED) != 0;        // (a level yard's)
            const double ka = bedded ? bed_mottle(Aw) : 1 + 0.16 * (hash2(i, j * 3 + 1) - 0.5), kb = bedded ? bed_mottle(Bw) : j + 1 < n ? 1 + 0.16 * (hash2(i, j * 3 + 4) - 0.5) : 1 + 0.16 * (hash2(p.next, 1) - 0.5);      // the ballast's mottle, one value at each station
            auto at = [&](int end, double lat, double y) { return (end ? b + rb * lat : a + ra * lat) + up * y; };
            auto strip = [&](double l0, double y0, double l1, double y1, Col c0, Col c1, bool mottle = false) {
                V3 nm = normalize(ra * -(y1 - y0) + up * (l1 - l0));
                u32 v = mb.vert(at(0, l0, y0), nm, mottle ? scale(c0, ka) : c0); mb.vert(at(0, l1, y1), nm, mottle ? scale(c1, ka) : c1); mb.vert(at(1, l1, y1), nm, mottle ? scale(c1, kb) : c1); mb.vert(at(1, l0, y0), nm, mottle ? scale(c0, kb) : c0);
                mb.tri(v, v + 2, v + 1); mb.tri(v, v + 3, v + 2);
            };
            // rails: a brown web either side and the bright head on top, unbroken through any switch
            for (int sd = -1; sd <= 1; sd += 2) {
                double x = sd * (1.435 / 2 + 0.035);
                strip(x - 0.06, -RAIL_H, x - 0.035, 0, web, web); strip(x - 0.035, 0, x + 0.035, 0, head, head); strip(x + 0.035, 0, x + 0.06, -RAIL_H, web, web);
            }
            // a third rail beside it (flags 2097152 on its left, 4194304 on its right: the tracks of Tower 18, tools/tower18.py), of
            // the route's own section, broken as the route's is where another track comes within 1.75 m of the rail itself
            if (p.kind & (2097152 | 4194304)) {
                const double x3 = (p.kind & 2097152) ? -1.02 : 1.02;
                if (!track_within((Aw + Bw) * 0.5 + (ra + rb) * (0.5 * x3), 1.75, self, false, 0.5) && !track_within(Aw + ra * x3, 1.75, self, false, 0.5) && !track_within(Bw + rb * x3, 1.75, self, false, 0.5)) {
                    const Col rust = rgb(0.36, 0.25, 0.19), top3 = rgb(0.55, 0.55, 0.57);
                    strip(x3 - 0.045, 0.03, x3 - 0.045, 0.17, rust, rust); strip(x3 - 0.045, 0.17, x3 + 0.045, 0.17, top3, top3); strip(x3 + 0.045, 0.17, x3 + 0.045, 0.03, rust, rust);
                }
            }
            if (railsOnly) continue;
            if (p.kind & RAIL_BANK_SPAN) continue;                 // (on a bridge of the C&NW's bank: what carries it is drawn once for all its tracks, bank_bridge)
            if (onSteel) {
                // the deck under the track and a girder either side of it, as under each of the route's own
                // tracks. Where two tracks' decks overlap (a junction) they are one floor.
                double dk = -RAIL_H - TIE_H - lower;
                if (p.kind & 65536) {
                    // a railroad's span over one of the North Shore's lines: through plate girders standing either side of
                    // the track and a shallow floor between (0.75 m from rail to the underside), for the height beneath
                    strip(-2.15, dk, 2.15, dk, dsteel, dsteel); strip(-2.15, -0.75, 2.15, -0.75, dsteelLo, dsteelLo);
                    for (int sd = -1; sd <= 1; sd += 2) {
                        double x = sd * 2.3;
                        strip(x - 0.15, -0.75, x - 0.15, 1.15, lgirder, lgirder); strip(x - 0.15, 1.15, x + 0.15, 1.15, scale(lgirder, 1.3), scale(lgirder, 1.3)); strip(x + 0.15, 1.15, x + 0.15, -0.75, lgirder, lgirder);
                        strip(x - 0.15, -0.75, x + 0.15, -0.75, dsteelLo, dsteelLo);
                    }
                    continue;
                }
                strip(-1.9, dk, 1.9, dk, dsteel, dsteel); strip(-1.9, -1.9, -1.9, dk, dsteelLo, dsteel); strip(1.9, dk, 1.9, -1.9, dsteel, dsteelLo);
                for (int sd = -1; sd <= 1; sd += 2) {
                    double x = sd * 2.3;
                    strip(x - 0.13, -2.0, x - 0.13, -0.37, lgirder, lgirder); strip(x - 0.13, -0.37, x + 0.13, -0.37, scale(lgirder, 1.3), scale(lgirder, 1.3)); strip(x + 0.13, -0.37, x + 0.13, -2.0, lgirder, lgirder);
                }
                // (no plank walk beside it: the 'L' had none outside its tracks; see incline_walk)
                continue;
            }
            // ballast, shouldered as on the route; a yard's tracks lie in one bed, track to track
            // (a graded yard's floor is the ground itself, brought to 5 cm under this bed and coloured as cinders: yard_grade. A flat
            // bed laid on it cut through it in patches and teeth, so there the bed is the ballast's own section and no more.
            // The owner, 25 December 2026: nothing jagged, anywhere.)
            const bool graded = (p.kind & YARD_GRADED) != 0;
            double top = -RAIL_H - 0.03 - lower, hw = 1.5, fw = hw + 0.85, edge = graded ? fw : yard ? (cinder ? 5.2 : 3.3) : fw;      // (the Harrison Street yard: one bed of cinders between tracks up to 10 m apart)
            // (the bed's colours at this length's two ends, and a yard bed's half widths: see bed_join)
            const Col balA = bedc(false, F[j].d), balB = bedc(false, F[j + 1].d), loA = bedc(true, F[j].d), loB = bedc(true, F[j + 1].d);
            auto bedU = [&](bool low, double u) { return blend(low ? loA : balA, low ? loB : balB, u); };
            const double edgeA = edge, edgeB = edge;
            { const u32 v = mb.vert(at(0, -hw, top), up, scale(balA, ka)); mb.vert(at(0, hw, top), up, scale(balA, ka)); mb.vert(at(1, hw, top), up, scale(balB, kb)); mb.vert(at(1, -hw, top), up, scale(balB, kb)); mb.tri(v, v + 2, v + 1); mb.tri(v, v + 3, v + 2); }
            if (yard && !graded) { const double yb = -FORM_DROP - lower; const u32 v = mb.vert(at(0, -fw, yb), up, loA); mb.vert(at(0, fw, yb), up, loA); mb.vert(at(1, fw, yb), up, loB); mb.vert(at(1, -fw, yb), up, loB); mb.tri(v, v + 2, v + 1); mb.tri(v, v + 3, v + 2); }      // (the middle of a yard's bed: its two sides are run_out's)
            double ga = world_ground(rd, Aw.x, Aw.z), gb = world_ground(rd, Bw.x, Bw.z), ha = Aw.y - ga, hb = Bw.y - gb;
            auto lerpAt = [&](double u, double lat, double y) { V3 r = normalize(ra + (rb - ra) * u); return a + (b - a) * u + r * lat + up * y; };
            auto stripU = [&](double ua, double ub, double l0, double y0, double l1, double y1, Col c0, Col c1) {
                V3 nm = normalize(ra * -(y1 - y0) + up * (l1 - l0));
                u32 v = mb.vert(lerpAt(ua, l0, y0), nm, c0); mb.vert(lerpAt(ua, l1, y1), nm, c1); mb.vert(lerpAt(ub, l1, y1), nm, c1); mb.vert(lerpAt(ub, l0, y0), nm, c0);
                mb.tri(v, v + 2, v + 1); mb.tri(v, v + 3, v + 2);
            };
            // Where the route crosses a street on a girder bridge, a track running beside it crosses on one
            // like it: plate girders standing above the rails either side, a floor between, and a concrete
            // abutment at each end, in the place of its shoulders and banks (which ran down into the street).
            double u0 = 0, u1 = 0; bool bridged = false; int face0 = 0, face1 = 0, spanK = -1, endAt[2] = {0, 1};
            double sA = bp.sA, sB = bp.sB, lA = bp.lA, lB = bp.lB;
            if (n > 1) { route_locate(rd, Aw.x, Aw.z, sA, lA); route_locate(rd, Bw.x, Bw.z, sB, lB); }
            if (!(p.kind & 1024) && beside && m_abs(sB - sA) > 0.5)
                for (int k = 0; k < rd.nspans && !bridged; k++) {
                    const RouteSpan& sp = rd.spans[k];
                    if (sp.kind != SPAN_BRIDGE || sp.s1 - sp.s0 > LONG_SPAN) continue;
                    // (the span's ends where this track meets the abutments' own lines, which lie on the slant where the street does)
                    const double e0 = sweep_cross(rd, k, 0, (lA + lB) * 0.5), e1 = sweep_cross(rd, k, 1, (lA + lB) * 0.5);
                    if (m_max(sA, sB) <= e0 || m_min(sA, sB) >= e1) continue;
                    double f0 = (e0 - sA) / (sB - sA), f1 = (e1 - sA) / (sB - sA);
                    spanK = k; endAt[0] = 0; endAt[1] = 1;
                    if (f0 > f1) { double tt = f0; f0 = f1; f1 = tt; endAt[0] = 1; endAt[1] = 0; }
                    face0 = f0 >= 0 && f0 < 1; face1 = f1 > 0 && f1 <= 1;                  // the span's ends that fall within this piece of track
                    u0 = m_clamp(f0, 0, 1); u1 = m_clamp(f1, 0, 1); bridged = u1 - u0 > 0.01;
                }
            // Either side the shoulder runs out onto the ground as the route's own does: from the ballast
            // through cinders to the colour of the ground it meets, its foot set on the ground there (not at
            // the level under the rails, which left a dark crack or a brown bank standing clear of the grass).
            // Between tracks that lie close together there is no grass: the bed runs from track to track.
            auto run_out = [&](double ua, double ub) {
                if (ub - ua < 0.01) return;
                auto stripB = [&](double l0, double y0, double l1, double y1, bool low0, bool low1, double k) {      // a strip of the bed, in its colours at ua and ub
                    V3 nm = normalize(ra * -(y1 - y0) + up * (l1 - l0));
                    const u32 v = mb.vert(lerpAt(ua, l0, y0), nm, scale(bedU(low0, ua), k)); mb.vert(lerpAt(ua, l1, y1), nm, scale(bedU(low1, ua), k)); mb.vert(lerpAt(ub, l1, y1), nm, scale(bedU(low1, ub), k)); mb.vert(lerpAt(ub, l0, y0), nm, scale(bedU(low0, ub), k));
                    mb.tri(v, v + 2, v + 1); mb.tri(v, v + 3, v + 2);
                };
                const bool lev = rail_level(p);      // (a track laid for the freight yards: its bed blends sideways too, below)
                const double mA = bedded ? ka + (kb - ka) * ua : ka, mB = bedded ? ka + (kb - ka) * ub : ka;      // (the mottle on its shoulders: by a level yard's tracks it goes over from one length to the next, as it does between the rails)
                // Another railroad's track: where the ground one sees stands a little above the foot of its shoulder (it is cut down to the
                // bed at its own points, which lie 10 to 20 m apart) the shoulder ends on that ground, up to SHOULDER_UP above its usual foot,
                // not under it: the ground lay over the lower shoulder and showed as a bright line along the bed.
                const double SHOULDER_UP = FORM_DROP + top - 0.02; double rise[2][2] = {{0, 0}, {0, 0}};      // [left, right][at ua, at ub]
                if ((other && !EW.walled) || (bedded && graded))         // (a level yard's tracks too, where the next one lies a little higher and the floor goes up to it)
                    for (int sd = -1; sd <= 1; sd += 2) {
                        if (other && ground_within((Aw + Bw) * 0.5 + ra * (sd * 5.0), 4.2, 0.5)) continue;
                        for (int e = 0; e < 2; e++) {
                            const double u = e ? ub : ua; const V3 rr = normalize(ra + (rb - ra) * u), c0 = Aw + (Bw - Aw) * u, P = c0 + rr * (sd * fw);
                            rise[sd > 0][e] = m_clamp(G(P.x, P.z) + 0.03 - (c0.y - FORM_DROP), 0, SHOULDER_UP);
                        }
                    }
                if (other)
                    for (int sd = -1; sd <= 1; sd += 2) {
                        const V3 nm = normalize(ra * (sd * (FORM_DROP + top)) + up * (fw - hw)); const double* r = rise[sd > 0];
                        const u32 v = mb.vert(lerpAt(ua, sd * hw, top), nm, scale(bedU(false, ua), mA)); mb.vert(lerpAt(ua, sd * fw, -FORM_DROP + r[0]), nm, scale(bedU(true, ua), mA)); mb.vert(lerpAt(ub, sd * fw, -FORM_DROP + r[1]), nm, scale(bedU(true, ub), mB)); mb.vert(lerpAt(ub, sd * hw, top), nm, scale(bedU(false, ub), mB));
                        if (sd > 0) { mb.tri(v, v + 2, v + 1); mb.tri(v, v + 3, v + 2); } else { mb.tri(v, v + 1, v + 2); mb.tri(v, v + 2, v + 3); }
                    }
                else if (!lev || (p.kind & 1024)) { stripB(-fw, -FORM_DROP, -hw, top, true, false, ka); stripB(hw, top, fw, -FORM_DROP, false, true, ka); }
                if (p.kind & 1024) return;
                for (int sd = -1; sd <= 1; sd += 2) {
                    V3 tp[2], mid[2], foot[2], lit[2]; Col gc[2]; bool ok = true, asGround[2] = {false, false};
                    V3 cm = (Aw + Bw) * 0.5 + ra * (sd * 5.0);
                    bool among = ground_within(cm, 4.2, 0.5);                                   // another track close on this side: no grass between
                    // The bed's colour at the foot of its shoulder on this side. A levelled track's runs into what lies beside it:
                    // the ballast of a track whose bed adjoins (the line's own in full, as the line's bed does not change; another
                    // side track's half way, as that one comes half way to this), or in a graded yard half way to the floor.
                    Col sA = bedU(true, ua), sB = bedU(true, ub); bool adj[2] = {false, false};
                    if (lev) {
                        // (By a level yard's tracks the two ends of a length are asked one by one, and the bed goes over from the one colour to the other: where tracks draw apart, or one ends before the next, the dark bed between them
                        // stopped at the end of a length with a hard slanting edge.)
                        Ballast nb; bool ours = false; const bool whole = !bedded && beside_ballast(rd, (Aw + Bw) * 0.5 + ra * (sd * 2.6), 2.4, self, nb, ours);
                        for (int e = 0; e < 2; e++) {
                            const double u = e ? ub : ua; const V3 rr = normalize(ra + (rb - ra) * u), c = Aw + (Bw - Aw) * u; Col& foot = e ? sB : sA;
                            if (bedded ? beside_ballast(rd, c + rr * (sd * 2.6), 2.4, self, nb, ours) : whole) { adj[e] = true; const Col nl = snowed(nb.low, 0.5); foot = ours ? nl : blend(foot, nl, 0.5); }
                            else if (graded) {
                                const V3 f = c + rr * (sd * (fw + 0.9)); Col gl; V3 li; if (!bedded) { double ts, tl; route_locate(rd, f.x, f.z, ts, tl); gl = ground_colour(f.x, f.z, ts, 0.5, 0.5, 0.15); } else if (!ground_look(f.x, f.z, gl, li)) gl = wide.at(rd, f.x, f.z);
                                foot = blend(foot, gl, 0.5);
                            }
                        }
                        const V3 nm = normalize(ra * (sd * (FORM_DROP + top)) + up * (fw - hw)); const Col tA = scale(bedU(false, ua), mA), tB = scale(bedU(false, ub), mB); const double* r = rise[sd > 0];
                        const u32 v = mb.vert(lerpAt(ua, sd * hw, top), nm, tA); mb.vert(lerpAt(ua, sd * fw, -FORM_DROP + r[0]), nm, scale(sA, mA)); mb.vert(lerpAt(ub, sd * fw, -FORM_DROP + r[1]), nm, scale(sB, mB)); mb.vert(lerpAt(ub, sd * hw, top), nm, tB);
                        if (sd > 0) { mb.tri(v, v + 2, v + 1); mb.tri(v, v + 3, v + 2); } else { mb.tri(v, v + 1, v + 2); mb.tri(v, v + 2, v + 3); }
                    }
                    // A yard bed's side beyond an ordinary track's shoulder; and where another track is close the bed runs level
                    // to it. Where that track is one of our own line's the bed's edge is in our line's ballast: no hard line between a
                    // dark bed and a pale one lying side by side.
                    if ((yard || among) && !graded) {
                        const double yb = -FORM_DROP - lower, o0 = yard ? edgeA + (edgeB - edgeA) * ua : 3.3, o1 = yard ? edgeA + (edgeB - edgeA) * ub : 3.3;
                        const Col i0c = sA, i1c = sB; Col c0c = i0c, c1c = i1c;
                        if (among) { double ss, ll; route_locate(rd, cm.x, cm.z, ss, ll); if (ss > 1 && ss < route_length(rd) - 1 && ll > route_left(rd, ss) - 3.5 && ll < 3.5) c0c = c1c = snowed(ballast_own(ss).low, 0.5); }
                        u32 v;
                        if (sd > 0) { v = mb.vert(lerpAt(ua, fw, yb), up, i0c); mb.vert(lerpAt(ua, o0, yb), up, c0c); mb.vert(lerpAt(ub, o1, yb), up, c1c); mb.vert(lerpAt(ub, fw, yb), up, i1c); }
                        else { v = mb.vert(lerpAt(ua, -o0, yb), up, c0c); mb.vert(lerpAt(ua, -fw, yb), up, i0c); mb.vert(lerpAt(ub, -fw, yb), up, i1c); mb.vert(lerpAt(ub, -o1, yb), up, c1c); }
                        mb.tri(v, v + 2, v + 1); mb.tri(v, v + 3, v + 2);
                    }
                    if (among && !graded) continue;
                    if (EW.walled) continue;                                                    // (between its return walls, below)
                    for (int e = 0; e < 2 && ok; e++) {
                        double u = e ? ub : ua; V3 rr = normalize(ra + (rb - ra) * u), c0 = Aw + (Bw - Aw) * u;      // world coordinates
                        double sh = c0.y - FORM_DROP + rise[sd > 0][e];                         // the shoulder's edge
                        const double eg = edgeA + (edgeB - edgeA) * u; V3 probe = c0 + rr * (sd * (eg + 1.0));
                        double d = sh - G(probe.x, probe.z);
                        if (d < -0.6) { ok = false; break; }                                    // the ground stands above the shoulder here: nothing to run out
                        // (another railroad's track: at one slope to the ground as it is drawn, bank_out)
                        double wdt = other ? m_clamp(bank_out(rd, idx, c0.x + rr.x * (sd * eg), c0.z + rr.z * (sd * eg), sh, rr.x * sd, rr.z * sd), 0.9, BANK_MOST) : m_clamp(1.5 * (d + 0.15), 0.9, 14.0);
                        V3 f = c0 + rr * (sd * (eg + wdt)); f.y = G(f.x, f.z) + (graded && bedded ? 0.03 : -0.06);      // (a level yard's, where no stain lies over it, comes down onto the floor, not into it: it went under it half way, before its colour was the floor's, and its edge was wavy)
                        if (f.y > sh) f.y = sh;
                        double ts, tl; route_locate(rd, f.x, f.z, ts, tl);
                        gc[e] = lev ? (adj[e] ? (e ? sB : sA) : ground_colour(f.x, f.z, ts, 0.5, 0.5, 0.15)) : among ? balLo : ground_colour(f.x, f.z, ts, 0.5, 0.5, 0.15);
                        if (other && !among) asGround[e] = ground_look(f.x, f.z, gc[e], lit[e]);      // (another railroad's track: its bank's foot is coloured and lit as the ground it comes down to)
                        if (bedded && (!among || graded) && !adj[e] && !asGround[e]) { if (!ground_look(f.x, f.z, gc[e], lit[e])) { gc[e] = wide.at(rd, f.x, f.z); lit[e] = up; } asGround[e] = true; }      // (and so is a level yard's, out on the wide ground too: the floor comes up to it in pieces of its own, and where their colours were not the same the edge between the two showed, wavy)
                        tp[e] = lerpAt(u, sd * eg, -FORM_DROP + rise[sd > 0][e] - (yard ? lower : 0)); foot[e] = f - anchor;
                        mid[e] = tp[e] + (foot[e] - tp[e]) * 0.45;
                    }
                    if (!ok) continue;
                    // (the C&NW's banks through the city are grown over: cinders on the shoulder's edge and a step down from it, below that the grass of the land at its foot, a little uneven from length to length; nothing dark lies on them)
                    const bool grown = (p.kind & RAIL_BANKED) && m_min(tp[0].y - foot[0].y, tp[1].y - foot[1].y) > 1.3;
                    if (grown) for (int e = 0; e < 2; e++) mid[e] = tp[e] + (foot[e] - tp[e]) * m_min(0.45, 0.6 / (tp[e].y - foot[e].y));
                    const double inMix = grown ? 1.0 : other ? 0.35 : 0.55;      // (another railroad's track: half way down, the bank is the colour the stain beside it begins with, so that no brighter band lies between the two)
                    const Col e0 = sA, e1 = sB, cin0 = grown ? scale(gc[0], 0.90 * (ka + (kb - ka) * ua)) : blend(e0, gc[0], inMix), cin1 = grown ? scale(gc[1], 0.90 * (ka + (kb - ka) * ub)) : blend(e1, gc[1], inMix);
                    V3 nm = normalize(cross(tp[1] - tp[0], foot[0] - tp[0])); if (nm.y < 0) nm = nm * -1.0;
                    // (another railroad's track: a low bank is lit as the ground and the stain beside it are, a high one as the slope it is. Set on the
                    // ground one sees, the foot of a shoulder 0.4 m high made a face of its own that caught the sun, a bright line along the bed.)
                    if (other) nm = normalize(up + (nm - up) * m_clamp(m_max(tp[0].y - foot[0].y, tp[1].y - foot[1].y) / BANK_RUN, 0, 1));
                    u32 v = mb.vert(tp[0], nm, e0); mb.vert(tp[1], nm, e1); mb.vert(mid[0], nm, cin0); mb.vert(mid[1], nm, cin1); mb.vert(foot[0], asGround[0] ? lit[0] : nm, gc[0]); mb.vert(foot[1], asGround[1] ? lit[1] : nm, gc[1]);
                    if (sd < 0) { mb.tri(v, v + 1, v + 3); mb.tri(v, v + 3, v + 2); mb.tri(v + 2, v + 3, v + 5); mb.tri(v + 2, v + 5, v + 4); }
                    else { mb.tri(v, v + 3, v + 1); mb.tri(v, v + 2, v + 3); mb.tri(v + 2, v + 5, v + 3); mb.tri(v + 2, v + 4, v + 5); }
                    if (among || graded || grown) continue;      // (a graded yard: nothing dark is laid on the floor beside the ballast. The owner, 25 December 2026)
                    // And beyond the shoulder's foot the ground itself is stained, as it is beside the route's own
                    // track: cinders and scattered ballast lying on the grass, thinning out over APRON metres. Laid
                    // on the ground as it is there, and faded to nothing at its outer edge, so it has no edge.
                    // In a railroad's cutting (RAIL_DUG) only as far as the foot of its side: laid on up the side, straight from there to its rim and beyond, it lay under the earth here and over it there, in patches.
                    const double APRON = (p.kind & RAIL_DUG) || bedded ? m_max(0.9, DUG_IN - 0.1 - (edge + 0.9)) : 3.6, lie = bedded ? 0.10 : 0.05;      // (lie: how far over the ground it lies. A level yard's floor is drawn in pieces of 2.5 m and is a few centimetres higher here and there than where it is asked for)
                    V3 in[2], md[2], ot[2]; bool flat = true;
                    for (int e = 0; e < 2; e++) {
                        double u = e ? ub : ua; V3 rr = normalize(ra + (rb - ra) * u);
                        V3 f = foot[e] + anchor, m = f + rr * (sd * APRON * 0.45), o = f + rr * (sd * APRON);
                        m.y = G(m.x, m.z) + lie; o.y = G(o.x, o.z) + lie;
                        if (m_abs(m.y - f.y) > 1.2 || m_abs(o.y - m.y) > 1.2) flat = false;      // a bank or a wall there: nothing to stain
                        in[e] = (other ? tp[e] : mid[e]) + up * 0.04; md[e] = m - anchor; ot[e] = o - anchor;      // (another railroad's track: the stain begins at the shoulder's edge. Begun half way down a bank that now stands on the ground one sees, it left a hand's breadth of that ground bare between the two, a bright line along the bed)
                        V3 ft = foot[e]; ft.y += 0.06 + lie; foot[e] = ft;                              // (the foot was set a little into the ground: the stain lies on it)
                    }
                    if (!flat) continue;
                    Col s0 = blend(e0, gc[0], 0.35), s1 = blend(e1, gc[1], 0.35), z0 = s0, z1 = s1, w0 = s0, w1 = s1; s0.a = s1.a = 235; w0.a = w1.a = 150; z0.a = z1.a = 0;
                    u32 q = mb.vert(in[0], up, s0); mb.vert(in[1], up, s1); mb.vert(foot[0], up, s0); mb.vert(foot[1], up, s1); mb.vert(md[0], up, w0); mb.vert(md[1], up, w1); mb.vert(ot[0], up, z0); mb.vert(ot[1], up, z1);
                    for (u32 k = 0; k < 6; k += 2) {
                        if (sd < 0) { mb.tri(q + k, q + k + 1, q + k + 3, true); mb.tri(q + k, q + k + 3, q + k + 2, true); }
                        else { mb.tri(q + k, q + k + 3, q + k + 1, true); mb.tri(q + k, q + k + 2, q + k + 3, true); }
                    }
                }
            };
            // Where this bank ends at a span over one of the North Shore's lines (flags 512 and 65536 on the span): a concrete
            // abutment across it, the full section of the bank, from the bridge seat down to the ground under the bridge.
            for (int e = 0; e < 2; e++) {
                if (e ? j != n - 1 : j != 0) continue;
                int nk = e ? (q.next >= 0 ? q.kind : 0) : (prev >= 0 ? BRANCH_RAILS[prev].kind : 0);
                if (!((nk & 512) && (nk & 65536)) || (p.kind & 512)) continue;
                Col conc = snowed(rgb(0.70, 0.69, 0.65), 0.2), concLo = scale(conc, 0.92);
                V3 c0 = e ? Bw : Aw, rr = e ? rb : ra, out = t * (e ? 0.30 : -0.30);
                V3 foot[2];
                for (int sd = -1; sd <= 1; sd += 2) {
                    double sh = c0.y - FORM_DROP; V3 probe = c0 + rr * (sd * (edge + 1.0));
                    double d = sh - world_ground(rd, probe.x, probe.z), wdt = m_clamp(1.5 * (d + 0.15), 0.9, 14.0);
                    V3 f = c0 + rr * (sd * (edge + wdt + 0.6)); f.y = m_min(world_ground(rd, f.x, f.z), c0.y - FORM_DROP) - 0.5;
                    foot[sd > 0] = f - anchor + out;
                }
                V3 tl = at(e, -(edge + 0.7), -0.10) + out, tr = at(e, edge + 0.7, -0.10) + out, sl = at(e, -(edge + 0.7), -1.0) + out, sr = at(e, edge + 0.7, -1.0) + out;
                V3 nm = normalize(t * (e ? 1.0 : -1.0) + up * 0.9);          // (lit as open concrete is, whichever way it faces: under a bridge it is seen against the sky beyond)
                auto face = [&](V3 a0, V3 a1, V3 a2, V3 a3, Col c) { u32 v = mb.vert(a0, nm, c); mb.vert(a1, nm, c); mb.vert(a2, nm, c); mb.vert(a3, nm, c); mb.tri(v, v + 1, v + 2); mb.tri(v, v + 2, v + 3); mb.tri(v, v + 2, v + 1); mb.tri(v, v + 3, v + 2); };
                face(tl, tr, sr, sl, conc);                                   // the backwall and seat
                face(sl, sr, foot[1], foot[0], concLo);                      // the body and its wings, the bank's own section
                V3 back = t * (e ? -0.9 : 0.9);                               // its top, back into the bank
                mb.quad(tl, tr, tr + back, tl + back, conc); mb.quad(tr, tl, tl + back, tr + back, conc);
            }
            if (p.kind & 2048) {                                         // an embankment between concrete walls, on level ground
                Col wallc = snowed(rgb(0.60, 0.59, 0.55), 0.2), wallLo = scale(wallc, 0.88), cop = snowed(rgb(0.70, 0.69, 0.65), 0.3);
                const double wtop = 0.55, wx = fw + 0.25;                 // a parapet standing a little above the rails
                for (int sd = -1; sd <= 1; sd += 2) {
                    if (track_within((Aw + Bw) * 0.5 + ra * (sd * 4.6), 4.0, self, false, 0.5)) continue;      // (not between the tracks on the same fill)
                    V3 t0 = at(0, sd * wx, wtop), t1 = at(1, sd * wx, wtop), b0 = at(0, sd * wx, -EMBANK_DROP - 0.5), b1 = at(1, sd * wx, -EMBANK_DROP - 0.5);
                    V3 i0 = at(0, sd * (wx - 0.4), wtop), i1 = at(1, sd * (wx - 0.4), wtop), j0 = at(0, sd * (wx - 0.4), -FORM_DROP), j1 = at(1, sd * (wx - 0.4), -FORM_DROP);
                    if (sd < 0) { mb.quad(b0, b1, t1, t0, wallc); mb.quad(t0, t1, i1, i0, cop); mb.quad(i0, i1, j1, j0, wallLo); }
                    else { mb.quad(t0, t1, b1, b0, wallc); mb.quad(i0, i1, t1, t0, cop); mb.quad(j0, j1, i1, i0, wallLo); }
                }
                // where it ends at a street's girder span: the abutment's face across the fill
                int pv = chain_prev(i); bool e0 = pv < 0 || !(BRANCH_RAILS[pv].kind & 2048), e1 = !(BRANCH_RAILS[p.next].kind & 2048);
                for (int e = 0; e < 2; e++) {
                    if (!(e ? e1 : e0)) continue;
                    V3 l0 = at(e, -wx, -FORM_DROP), r0 = at(e, wx, -FORM_DROP), l1 = at(e, -wx, -EMBANK_DROP - 0.5), r1 = at(e, wx, -EMBANK_DROP - 0.5);
                    mb.quad(l1, r1, r0, l0, wallLo); mb.quad(r1, l1, l0, r0, wallLo);
                }
            }
            // (Not on the North Shore's own lines where they dip under a railroad: there the hollow is dug wide and the bank
            // of the line above comes down to the track's own shoulder, with no kerb between.)
            if ((p.kind & 4096) && !(p.kind & 16384) && (ha < 0.25 || hb < 0.25)) {            // in an open cut: a concrete wall either side, up to a parapet above the street
                Col wallc = snowed(rgb(0.58, 0.57, 0.53), 0.2), wallLo = scale(wallc, 0.86), cop = snowed(rgb(0.68, 0.67, 0.63), 0.3);
                const double wx = fw + 0.30;
                for (int sd = -1; sd <= 1; sd += 2) {
                    if (track_within((Aw + Bw) * 0.5 + ra * (sd * 4.0), 3.4, self, false, 0.5)) continue;      // (not between the two tracks)
                    double ya = m_clamp(0.9 - ha, 0.45, 1.1), yb = m_clamp(0.9 - hb, 0.45, 1.1);      // (a kerb wall: beyond it the earth banks)
                    V3 t0 = at(0, sd * wx, ya), t1 = at(1, sd * wx, yb), b0 = at(0, sd * wx, -FORM_DROP - 0.1), b1 = at(1, sd * wx, -FORM_DROP - 0.1);
                    V3 o0 = at(0, sd * (wx + 0.4), ya), o1 = at(1, sd * (wx + 0.4), yb), p0 = at(0, sd * (wx + 0.4), -FORM_DROP - 0.1), p1 = at(1, sd * (wx + 0.4), -FORM_DROP - 0.1);
                    if (sd < 0) { mb.quad(t0, t1, b1, b0, wallc); mb.quad(o0, o1, t1, t0, cop); mb.quad(p0, p1, o1, o0, wallLo); }
                    else { mb.quad(b0, b1, t1, t0, wallc); mb.quad(t0, t1, o1, o0, cop); mb.quad(o0, o1, p1, p0, wallLo); }
                }
            }
            // (the abutment across a fill's end where the track goes on over steel: `ground` the ground it stands on)
            auto end_abutment = [&](int e, Col wallc, auto&& ground) {
                const V3 outv = t * (e ? 1.0 : -1.0), o6 = outv * 0.6, c0 = e ? Bw : Aw, r0 = e ? rb : ra;
                const double wx = fw + 0.12, h0 = c0.y - ground(c0.x, c0.z);
                double low = h0;                                                  // how far down the ground lies: under the end's middle, its corners, and before it
                for (int k = -1; k <= 1; k++) for (int f2 = 0; f2 <= 1; f2++) { V3 g2 = c0 + r0 * (k * wx) + outv * (f2 * 1.5); low = m_max(low, c0.y - ground(g2.x, g2.z)); }
                const double yb = -(low + 0.6);
                if (yb > -2.3) return;                                            // (no height to speak of: the steel's own girder closes it)
                V3 l0 = at(e, -wx, -2.03), r1 = at(e, wx, -2.03);
                auto Y = [&](V3 v, double y) { v.y += y + 2.03; return v; };      // (a point of the end's line at height y under the rails)
                face4(mb, Y(l0, yb) + o6, Y(r1, yb) + o6, r1 + o6, l0 + o6, outv, wallc);
                face4(mb, l0 + o6, r1 + o6, r1, l0, up, scale(wallc, 1.08));
                face4(mb, l0, r1, Y(r1, -0.23), Y(l0, -0.23), outv, scale(wallc, 0.96));
                face4(mb, Y(l0, yb), Y(l0, yb) + o6, l0 + o6, l0, r0 * -1.0, scale(wallc, 0.94));
                face4(mb, Y(r1, yb), Y(r1, yb) + o6, r1 + o6, r1, r0, scale(wallc, 0.94));
            };
            if ((p.kind & 1024) && !(p.kind & 2048) && (ha > 0.60 || hb > 0.60)) {           // beside our cut: a concrete wall straight down either side
                Col wallc = snowed(rgb(0.58, 0.57, 0.53), 0.2);
                for (int sd = -1; sd <= 1; sd += 2) {
                    if (track_within((Aw + Bw) * 0.5 + ra * (sd * 4.0), 3.4, self, false, 0.5)) continue;      // (not between tracks that stand on the same fill)
                    V3 t0 = at(0, sd * fw, -FORM_DROP), t1 = at(1, sd * fw, -FORM_DROP), b0 = at(0, sd * fw, -(ha + 0.4)), b1 = at(1, sd * fw, -(hb + 0.4));
                    face4(mb, b0, b1, t1, t0, ra * (double)sd, wallc);              // (its face turned outward: it had been lit from inside the fill)
                }
                // Where such a fill ends and the track goes on over steel (the tracks carried over our cut north of Howard
                // Street), an abutment across its end from wall to wall: the breast down into the ground, the seat under
                // the steel's girders, the back wall up to the ballast. (One looked into an open box from our track.)
                for (int e = 0; e < 2; e++) {
                    if (e ? j != n - 1 : j != 0) continue;
                    const int nk = e ? (q.next >= 0 ? q.kind : 0) : (prev >= 0 ? BRANCH_RAILS[prev].kind : 0);
                    if (!(nk & 1) || (nk & 1024)) continue;
                    end_abutment(e, wallc, [&](double x, double z) { return world_ground(rd, x, z); });
                }
            }
            if (EW.walled) {
                // Another railroad's bank where it comes to a span (end_walls, bank_out): a return wall straight down either side, the same
                // abutment across its end, and at the walls' far end the bank's slope carried round onto the wall's face.
                const Col wallc = snowed(rgb(0.58, 0.57, 0.53), 0.2);
                for (int sd = -1; sd <= 1; sd += 2) {
                    if (ground_within((Aw + Bw) * 0.5 + ra * (sd * 4.0), 3.4, 0.5)) continue;      // (not between tracks that stand on the same fill)
                    auto deep = [&](int e) {                                          // how far down the wall goes: to the ground at its foot and a little way out, as it is drawn
                        const V3 c = e ? Bw : Aw, r = e ? rb : ra; double most = FORM_DROP;
                        for (int k = 0; k < 3; k++) { const V3 g2 = c + r * (sd * (fw + 0.8 * k)); most = m_max(most, c.y - G(g2.x, g2.z)); }
                        return most + 0.4;
                    };
                    face4(mb, at(0, sd * fw, -deep(0)), at(1, sd * fw, -deep(1)), at(1, sd * fw, -FORM_DROP), at(0, sd * fw, -FORM_DROP), ra * (double)sd, wallc);
                    for (int e = 0; e < 2; e++) {
                        if ((e ? j != n - 1 : j != 0) || !(e ? coneB : coneA)) continue;
                        const V3 c = e ? Bw : Aw, r = e ? rb : ra, into = t * (e ? -1.0 : 1.0);      // (into: along the wall, back from its end)
                        V3 E = c + r * (sd * fw); E.y = c.y - FORM_DROP;
                        const double h = E.y - G(E.x, E.z);
                        if (h < 0.3) continue;
                        V3 Fo = E + r * (sd * m_clamp(bank_out(rd, idx, E.x, E.z, E.y, r.x * sd, r.z * sd), 0.9, BANK_MOST)), K = E + into * m_min(BANK_RUN * h, RETURN_BACK * 0.75);
                        Fo.y = m_min(G(Fo.x, Fo.z) - 0.06, E.y); K.y = m_min(G(K.x, K.z) - 0.06, E.y);
                        double ts, tl; route_locate(rd, Fo.x, Fo.z, ts, tl);
                        Col cf = ground_colour(Fo.x, Fo.z, ts, 0.5, 0.5, 0.15), ck = cf; const Col ce = blend(e ? loB : loA, cf, 0.55);
                        V3 nm = normalize(cross(Fo - E, K - E)); const bool flip = nm.y < 0; if (flip) nm = nm * -1.0;
                        V3 nf = nm, nk = nm; ground_look(Fo.x, Fo.z, cf, nf); ground_look(K.x, K.z, ck, nk);
                        const u32 v = mb.vert(E - anchor, nm, ce); mb.vert(Fo - anchor, nf, cf); mb.vert(K - anchor, nk, ck);
                        if (flip) mb.tri(v, v + 2, v + 1); else mb.tri(v, v + 1, v + 2);
                    }
                }
                for (int e = 0; e < 2; e++) if ((e ? j == n - 1 : j == 0) && (e ? EW.abutB : EW.abutA)) end_abutment(e, wallc, G);
            }
            if (!bridged) { run_out(0, 1); continue; }
            run_out(0, u0); run_out(u1, 1);
            {
                const Col girder = rgb(0.16, 0.17, 0.18), gtop = scale(girder, 1.3);
                Frame rf = route_frame(rd, (sA + sB) * 0.5);
                double left = route_left(rd, (sA + sB) * 0.5), fromOurs = lA > 0 ? lA : lA < left ? left - lA : 0;      // how far from the nearest of our own tracks
                int inner = (lA > 0 ? -1 : 1) * (dot(ra, rf.r) > 0 ? 1 : -1);                   // the side of this track that faces ours
                stripU(u0, u1, -2.17, top, -hw, top, bal, bal); stripU(u0, u1, hw, top, 2.17, top, bal, bal);          // the floor's ballast, girder to girder
                stripU(u0, u1, 2.17, -2.0, -2.17, -2.0, scale(girder, 0.8), scale(girder, 0.8));                       // and its underside
                for (int sd = -1; sd <= 1; sd += 2) {
                    if (sd == inner && fromOurs < 5.5) continue;                                // there our own bridge's outside girder stands between the two
                    double x = sd * 2.3;
                    stripU(u0, u1, x - 0.13, -2.0, x - 0.13, 1.1, girder, girder); stripU(u0, u1, x - 0.13, 1.1, x + 0.13, 1.1, gtop, gtop); stripU(u0, u1, x + 0.13, 1.1, x + 0.13, -2.0, girder, girder);
                }
                for (int e = 0; e < 2; e++) {
                    if (!(e ? face1 : face0) || spanK < 0) continue;
                    // Its abutment, in the plane of the main line's own at this end of the span and of the same concrete: the
                    // breast under the track with the seat for its girders, a pier each side, and wings in line whose tops
                    // fall with its shoulders' slope to the ground (rail_abutments has the form's sources).
                    const Abut& ab = ABUTS[spanK][endAt[e]];
                    const double u = e ? u1 : u0, pour = 0.96 + 0.07 * hash2(spanK, 11 + endAt[e]);
                    const Col cc = scale(CONCRETE, pour), cs = scale(cc, 0.96), cp = scale(COPING, pour);
                    const V3 c0 = Aw + (Bw - Aw) * u, along = normalize(ab.r + ab.t * ab.tan);
                    V3 in = cross(up, along); if (dot(in, ab.t) * ab.dir < 0) in = in * -1.0;
                    const V3 outv = in * -1.0;
                    auto Q = [&](double l, double o, double y) { V3 q = c0 + along * l + outv * o; q.y = c0.y + y; return q - anchor; };
                    auto gnd = [&](double l, double o) { V3 q = c0 + along * l + outv * o; return world_ground(rd, q.x, q.z) - c0.y; };
                    double bot = m_min(m_min(gnd(-3, 1.5), gnd(3, 1.5)), gnd(0, 1.5)) - 2.0;
                    if (bot > -2.6) bot = -2.6;
                    const double S = 0.77, PR = 0.87, WG = 0.62, BK = 0.35, hw2 = 2.45, pw = 3.05;
                    face4(mb, Q(-hw2, S, bot), Q(hw2, S, bot), Q(hw2, S, -2.03), Q(-hw2, S, -2.03), outv, cc);
                    face4(mb, Q(-hw2, S, -2.03), Q(hw2, S, -2.03), Q(hw2, 0, -2.03), Q(-hw2, 0, -2.03), up, cp);
                    face4(mb, Q(-hw2, 0, -2.03), Q(hw2, 0, -2.03), Q(hw2, 0, -0.23), Q(-hw2, 0, -0.23), outv, cs);
                    face4(mb, Q(-hw2, 0, -0.23), Q(hw2, 0, -0.23), Q(hw2, -BK, -0.23), Q(-hw2, -BK, -0.23), up, cp);
                    face4(mb, Q(-hw2, -BK, -0.75), Q(hw2, -BK, -0.75), Q(hw2, -BK, -0.23), Q(-hw2, -BK, -0.23), in, cs);
                    for (int sd = -1; sd <= 1; sd += 2) {
                        const V3 side = along * (double)sd;
                        face4(mb, Q(sd * hw2, PR, bot), Q(sd * pw, PR, bot), Q(sd * pw, PR, -0.25), Q(sd * hw2, PR, -0.25), outv, cc);
                        face4(mb, Q(sd * hw2, S, bot), Q(sd * hw2, PR, bot), Q(sd * hw2, PR, -2.03), Q(sd * hw2, S, -2.03), side * -1.0, cs);
                        face4(mb, Q(sd * hw2, -BK, -2.03), Q(sd * hw2, PR, -2.03), Q(sd * hw2, PR, -0.25), Q(sd * hw2, -BK, -0.25), side * -1.0, cs);
                        face4(mb, Q(sd * pw, -BK, bot), Q(sd * pw, PR, bot), Q(sd * pw, PR, -0.25), Q(sd * pw, -BK, -0.25), side, cs);
                        face4(mb, Q(sd * hw2, PR, -0.25), Q(sd * pw, PR, -0.25), Q(sd * pw, -BK, -0.25), Q(sd * hw2, -BK, -0.25), up, cp);
                        face4(mb, Q(sd * hw2, -BK, -2.6), Q(sd * pw, -BK, -2.6), Q(sd * pw, -BK, -0.25), Q(sd * hw2, -BK, -0.25), in, cs);
                        // the wing, down the shoulder's own slope (as run_out lays it) to the ground
                        const double dsh = -FORM_DROP - gnd(sd * (edge + 1.0), -1.5), wdt = m_clamp(1.5 * (dsh + 0.15), 0.9, 14.0), lf = edge + wdt;
                        if (dsh < 0.5 || lf < pw + 0.8) continue;
                        const double yf = m_min(gnd(sd * lf, -1.5), -FORM_DROP), y1 = -FORM_DROP + (yf + FORM_DROP) * (pw - edge) / (lf - edge);
                        const double wb = m_min(bot, gnd(sd * lf, 1.5) - 2.0);
                        face4(mb, Q(sd * pw, WG, wb), Q(sd * lf, WG, wb), Q(sd * lf, WG, yf), Q(sd * pw, WG, y1 + 0.25), outv, cc);
                        face4(mb, Q(sd * pw, WG, y1 + 0.25), Q(sd * lf, WG, yf), Q(sd * lf, -0.10, yf), Q(sd * pw, -0.10, y1 + 0.25), up, cp);
                        face4(mb, Q(sd * pw, -0.10, y1 - 0.4), Q(sd * lf, -0.10, yf - 0.4), Q(sd * lf, -0.10, yf), Q(sd * pw, -0.10, y1 + 0.25), in, cs);
                    }
                }
            }
        }
    }
}
// Steel lattice towers at the places today's map gives for the line beside the right of
// way (see tools/build_scene.py), each with three crossarms and six conductors run on to
// the next. (0.2.34) A tower of the power company's line on the Skokie Valley strip (flag 1) stands square to the track
// beside it and carries a catenary bridge. The towers' two forms are those of the company's cross-section (TowerForm,
// above; until then one generic tower 30 m high): the bracing, arms and cap as drawn go to nb (drawn near), a plain
// version to fb (drawn far), the legs and the insulator strings to mb.
static void build_substations(MeshBuilder& mb, const World& w, int idx, V3 anchor);
static void build_yards(MeshBuilder& mb, MeshBuilder& nbm, MeshBuilder& fbm, const World& w, int idx, V3 anchor);
static V3 track_square(const RouteData& rd, double x, double z, V3 ref) {       // the track's direction at a point, the same way as ref
    double ts, tl; route_locate(rd, x, z, ts, tl);
    Frame f = route_frame(rd, ts); V3 t = normalize(V3{f.t.x, 0, f.t.z});
    return dot(t, ref) < 0 ? t * -1.0 : t;
}
// ---- take-off gantries (flag 4) ----
// Where a line ends at one of the power company's substations its conductors come down from the last tower to a gantry
// inside the fence: lattice columns with a lattice girder across them, the pattern of the outdoor stations of the
// 1920s to the 1950s, and the "towers" today's map marks in and round a yard (tools/power_yards.py; docs/DATA.md).
// Two bays, one for each circuit of the tower line: three columns 11 m apart, the girder's top 13.7 m up, the three
// conductors of a circuit made off on strain insulators 3.35 m apart and jumpered down to disconnecting switches on a
// lower beam; a peak over each column for the ground wire. Every size is ESTIMATED from the practice of the time (132 kV:
// bays of 30 to 36 ft, phases 10 to 12 ft apart, the girder 40 to 50 ft up). The open lattice goes to nb (drawn near),
// plain members to fb (drawn far), the rest to mb.
static const double GANTRY_H = 13.7, GANTRY_D = 0.9, GANTRY_BAY = 11.0, GANTRY_PH = 3.35, GANTRY_COL = 0.42, GANTRY_GW = 0.34, GANTRY_SW = 7.6, GANTRY_STR = 1.7;
static bool tower_gantry(const SceneTower& tw) { return (tw.flags & 4) != 0; }
// the line's direction at a support: on to its next, or on from the one before. A tower whose line ends on a gantry
// turns to it there: its arms halve the angle, as an angle tower's do, so that no conductor runs through its own body.
static V3 support_dir(const SceneData& sc, const RouteData& rd, int i) {
    const SceneTower& tw = sc.towers[i];
    auto to = [&](int a, int b) { return V3{sc.towers[b].x - sc.towers[a].x, 0, sc.towers[b].z - sc.towers[a].z}; };
    V3 t = {0, 0, 1}; int gan = -1, other = -1, nother = 0;
    if (tw.next >= 0) { t = to(i, tw.next); if (tower_gantry(sc.towers[tw.next])) gan = tw.next; else { other = tw.next; nother++; } }
    for (int k = 0; k < sc.ntowers; k++) if (sc.towers[k].next == i) {
        if (tw.next < 0) t = to(k, i);
        if (tower_gantry(sc.towers[k])) gan = k; else { other = k; nother++; }
    }
    if (!tower_gantry(tw) && gan >= 0 && nother == 1) {
        V3 s = normalize(to(other, i)) + normalize(to(i, gan));
        if (length(s) > 0.3) t = s;
    }
    t = normalize(t);
    if (tw.flags & 1) t = track_square(rd, tw.x, tw.z, t);
    return t;
}
// where the conductor of an arm (0 the top one) on side sd is made off: on a tower at the foot of the arm's insulator
// string; on a gantry (toward: the way the span runs from it) at the end of a strain string out from its girder
static V3 support_wire(V3 b, V3 r, const TowerForm* f, int arm, int sd, V3 toward) {       // (f: the tower's form; none: a gantry)
    if (!f) return b + V3{0, GANTRY_H - 0.5 * GANTRY_D - 0.15, 0} + r * (sd * (0.5 * GANTRY_BAY + (arm - 1) * GANTRY_PH)) + toward * (GANTRY_GW + GANTRY_STR);
    return b + V3{0, tower_arm_y(*f, arm) - f->str, 0} + r * (sd * TOWER_ARM[arm]);
}
// a gantry standing at b (anchor-relative, on the ground at its middle), its girder along r; spans leave it toward
// tow[0..ntow-1]; plain: no open lattice even near (one far out from the track)
static void yard_gantry(MeshBuilder& mb, MeshBuilder& nb, MeshBuilder& fb, const RouteData& rd, V3 b, V3 t, V3 r, const V3* tow, int ntow, bool plain, V3 anchor) {
    const V3 up = {0, 1, 0};
    const Col galv = rgb(0.52, 0.55, 0.57), conc = rgb(0.58, 0.57, 0.53), ins = rgb(0.36, 0.23, 0.17), cond = rgb(0.20, 0.20, 0.21);
    const double yT = b.y + GANTRY_H, yB = yT - GANTRY_D, e = GANTRY_COL - 0.04;
    const double gA = -GANTRY_BAY - GANTRY_COL, gB = GANTRY_BAY + GANTRY_COL, gw = GANTRY_GW - 0.04;
    auto P = [&](double lat, double y) { return V3{b.x + r.x * lat, y, b.z + r.z * lat}; };
    for (int lod = 0; lod < 2; lod++) {
        MeshBuilder& m = lod ? fb : nb; const bool open = !lod && !plain;
        for (int c = -1; c <= 1; c++) {                                             // the columns, each on its own footing, a peak over each
            const V3 o = b + r * (c * GANTRY_BAY);
            const double yg = world_ground(rd, o.x + anchor.x, o.z + anchor.z) - anchor.y, y0 = yg + 0.4, h = yT - y0;
            if (!lod) tbox(mb, o, t, r, 0.62, 0.62, yg - 0.4, y0, conc);
            if (!open) { tbox(m, o, t, r, GANTRY_COL, GANTRY_COL, y0, yT, galv); post(m, V3{o.x, yT, o.z}, 1.7, 0.07, galv); continue; }
            const V3 cn[4] = {o - t * e - r * e, o + t * e - r * e, o + t * e + r * e, o - t * e + r * e};
            for (int q = 0; q < 4; q++) post(m, V3{cn[q].x, y0, cn[q].z}, h, 0.045, galv);
            const int np = (int)(h / 1.1);
            for (int q = 0; q < 4; q++) {
                const V3 a = cn[q], d = cn[(q + 1) & 3], n = normalize(cross(d - a, up));
                for (int j = 0; j < np; j++) {
                    const double ya = y0 + h * j / np, yc = y0 + h * (j + 1) / np;
                    const V3 u0 = j & 1 ? d : a, u1 = j & 1 ? a : d;
                    flatbar(m, V3{u0.x, ya, u0.z}, V3{u1.x, yc, u1.z}, n, 0.032, galv);
                    if (j % 4 == 0) flatbar(m, V3{a.x, ya, a.z}, V3{d.x, ya, d.z}, n, 0.045, galv);
                }
            }
            const V3 apex = V3{o.x, yT + 1.7, o.z};
            for (int q = 0; q < 4; q++) beam(m, V3{cn[q].x, yT, cn[q].z}, apex, 0.035, 0.035, galv);
        }
        // the girder: four chords laced on every face
        if (!open) { tbox(m, b, t, r, GANTRY_GW, GANTRY_BAY + GANTRY_COL, yB, yT, galv); continue; }
        const int npn = 20;
        for (int fc = -1; fc <= 1; fc += 2) {
            const V3 o = t * (fc * gw);
            beam(m, P(gA, yT - 0.05) + o, P(gB, yT - 0.05) + o, 0.05, 0.045, galv);
            beam(m, P(gA, yB + 0.05) + o, P(gB, yB + 0.05) + o, 0.05, 0.045, galv);
            for (int j = 0; j < npn; j++) {
                const double l0 = gA + (gB - gA) * j / npn, l1 = gA + (gB - gA) * (j + 1) / npn;
                flatbar(m, P(l0, j & 1 ? yT - 0.05 : yB + 0.05) + o, P(l1, j & 1 ? yB + 0.05 : yT - 0.05) + o, t, 0.04, galv);
            }
        }
        for (int j = 0; j < npn; j++) {
            const double l0 = gA + (gB - gA) * j / npn, l1 = gA + (gB - gA) * (j + 1) / npn;
            for (int tb = 0; tb < 2; tb++) flatbar(m, P(l0, tb ? yT - 0.03 : yB + 0.03) + t * (j & 1 ? gw : -gw), P(l1, tb ? yT - 0.03 : yB + 0.03) + t * (j & 1 ? -gw : gw), up, 0.03, galv);
        }
    }
    // the switch beam below, and for each conductor a strain string out from the girder, a jumper down, a post insulator
    beam(mb, P(gA, b.y + GANTRY_SW), P(gB, b.y + GANTRY_SW), 0.07, 0.06, galv);
    for (int sd = -1; sd <= 1; sd += 2) for (int arm = 0; arm < 3; arm++) {
        const double lat = sd * (0.5 * GANTRY_BAY + (arm - 1) * GANTRY_PH);
        const V3 sw = P(lat, b.y + GANTRY_SW + 0.07), top = sw + V3{0, 1.1, 0};
        wire(mb, sw, top, 0.09, ins);
        for (int k = 0; k < ntow; k++) {
            const V3 a = support_wire(b, r, nullptr, arm, sd, tow[k]);
            wire(mb, P(lat, yB + 0.5 * GANTRY_D) + tow[k] * GANTRY_GW, a, 0.07, ins);
            if (k == 0) { const V3 q = (a + top) * 0.5 + tow[k] * 0.35 - V3{0, 0.5, 0}; wire(mb, a, q, 0.02, cond); wire(mb, q, top, 0.02, cond); }
        }
    }
}
// a square bar from a to b whose sides run along s and u (half sizes, both across it)
static void sqbar(MeshBuilder& mb, V3 a, V3 b, V3 s, V3 u, Col c) {
    facet(mb, a - s + u, b - s + u, b + s + u, a + s + u, c); facet(mb, a + s - u, b + s - u, b - s - u, a - s - u, c);
    facet(mb, a - s - u, b - s - u, b - s + u, a - s + u, scale(c, 0.85)); facet(mb, a + s + u, b + s + u, b + s - u, a + s - u, scale(c, 0.85));
}
// an angle iron from a to b: one flange, w wide, in the plane whose normal is n, the other standing back from it
static void angle(MeshBuilder& mb, V3 a, V3 b, V3 n, double w, Col c) {
    const V3 sd = normalize(cross(b - a, n)) * w, in = n * (-0.75 * w);
    facet(mb, a, b, b + sd, a + sd, c); facet(mb, a, b, b + in, a + in, scale(c, 0.85));
}
// One tower of form f at b (the ground at its middle), the line running along t, its arms along r. As drawn (nb): every
// panel's crossed diagonals and level members as angles, the lighter level members and centre posts as flat bars, each
// arm two foot members and two upper members to its tip, the cap. Plain (fb): three crossings in the body and two in
// the shaft on each face, an arm one member through the shaft and its upper members, the cap's outline. Members are
// drawn stouter than steel angles are (legs 0.22 m, bracing 0.10 to 0.13 m), as before, to show from a train far off.
static void tower_draw(MeshBuilder& mb, MeshBuilder& nb, MeshBuilder& fb, const TowerForm& f, V3 b, V3 t, V3 r, bool plainNear) {
    const Col galv = rgb(0.52, 0.55, 0.57), ins = rgb(0.35, 0.22, 0.16);
    const V3 up = {0, 1, 0};
    const double yT = f.arm0 + 6 * f.panel, yC = yT + f.capH, ws = f.w1;
    auto P = [&](double lr, double lt, double y) { return b + r * lr + t * lt + V3{0, y, 0}; };
    auto corner = [&](int k, double y) { const double ww = tower_half(f, y); return P((k & 1 ? 1 : -1) * ww, (k & 2 ? 1 : -1) * ww, y); };
    for (int k = 0; k < 4; k++) {                                                  // the legs
        sqbar(mb, corner(k, -0.6), corner(k, f.arm0), r * 0.11, t * 0.11, galv);
        sqbar(mb, corner(k, f.arm0), corner(k, yT), r * 0.09, t * 0.09, galv);
    }
    for (int arm = 0; arm < 3; arm++) for (int sd = -1; sd <= 1; sd += 2) {        // the insulator strings: two crossed strips
        const V3 a = P(sd * TOWER_ARM[arm], 0, tower_arm_y(f, arm) - 0.08), c = P(sd * TOWER_ARM[arm], 0, tower_arm_y(f, arm) - f.str);
        facet(mb, a - r * 0.11, c - r * 0.11, c + r * 0.11, a + r * 0.11, ins); facet(mb, a - t * 0.11, c - t * 0.11, c + t * 0.11, a + t * 0.11, ins);
    }
    // the four faces: corners ka and kb, and the way each looks
    static const int FA[4] = {0, 3, 2, 1}, FB[4] = {1, 2, 0, 3};
    const V3 fn[4] = {t * -1.0, t, r * -1.0, r};
    auto draw = [&](MeshBuilder& mm, bool plain) {
        for (int q = 0; q < 4; q++) {
            const int ka = FA[q], kb = FB[q]; const V3 n = fn[q];
            auto X = [&](double y0, double y1, double wd, bool ang) {
                if (ang) { angle(mm, corner(ka, y0), corner(kb, y1), n, wd, galv); angle(mm, corner(kb, y0), corner(ka, y1), n, wd, galv); }
                else { flatbar(mm, corner(ka, y0), corner(kb, y1), n, 0.5 * wd, galv); flatbar(mm, corner(kb, y0), corner(ka, y1), n, 0.5 * wd, galv); }
            };
            if (plain) {
                const double yb[4] = {0, f.lev[1], f.lev[3], f.arm0};
                for (int j = 0; j < 3; j++) X(yb[j], yb[j + 1], 0.22, false);
                for (int j = 0; j < 2; j++) X(f.arm0 + 3 * f.panel * j, f.arm0 + 3 * f.panel * (j + 1), 0.18, false);
                continue;
            }
            double y0 = 0;
            for (int j = 0; j < f.nlev; j++) {                                  // the body, panel by panel
                const double y1 = f.lev[j], a0 = tower_half(f, y0), a1 = tower_half(f, y1), yx = y0 + (y1 - y0) * a0 / (a0 + a1);
                X(y0, y1, 0.12, true);
                angle(mm, corner(ka, y1), corner(kb, y1), n, 0.13, galv);
                if (f.sub[j] > 0) flatbar(mm, corner(ka, f.sub[j]), corner(kb, f.sub[j]), n, 0.045, galv);
                if (f.post[j]) {
                    const V3 c0 = (corner(ka, yx) + corner(kb, yx)) * 0.5, c1 = f.post[j] == 1 ? (corner(ka, y1) + corner(kb, y1)) * 0.5 : (corner(ka, y0) + corner(kb, y0)) * 0.5;
                    flatbar(mm, c0, c1, n, 0.045, galv);
                }
                y0 = y1;
            }
            for (int j = 0; j < 6; j++) {                                       // the shaft
                const double ya = f.arm0 + f.panel * j, yc = ya + f.panel;
                X(ya, yc, 0.10, true);
                angle(mm, corner(ka, yc), corner(kb, yc), n, 0.11, galv);
            }
        }
        // the arms and the cap
        for (int arm = 0; arm < 3; arm++) {
            const double y = tower_arm_y(f, arm), reach = TOWER_ARM[arm];
            if (plain) {
                wire(mm, P(-reach, 0, y), P(reach, 0, y), 0.09, galv);
                if (arm) for (int sd = -1; sd <= 1; sd += 2) wire(mm, P(sd * reach, 0, y), P(sd * ws, 0, y + f.panel), 0.06, galv);
                continue;
            }
            for (int sd = -1; sd <= 1; sd += 2) for (int fc = -1; fc <= 1; fc += 2) {
                const V3 a = P(sd * ws, fc * ws, y), c = P(sd * reach, 0, y);
                sqbar(mm, a, c, normalize(cross(c - a, up)) * 0.07, up * 0.07, galv);
                if (arm) wire(mm, c, P(sd * ws, fc * ws, y + f.panel), 0.04, galv);
            }
        }
        const double reach = TOWER_ARM[0];
        if (plain) {
            wire(mm, P(-TOWER_CAPW, 0, yC), P(TOWER_CAPW, 0, yC), 0.07, galv);
            for (int sd = -1; sd <= 1; sd += 2) {
                wire(mm, P(sd * reach, 0, yT), P(f.cap ? 0 : sd * TOWER_CAPW, 0, yC), 0.06, galv);
                if (f.cap) wire(mm, P(sd * TOWER_CAPW, 0, yC), P(sd * ws, 0, yT), 0.06, galv);
            }
            return;
        }
        for (int fc = -1; fc <= 1; fc += 2) {
            const V3 n = t * (double)fc;
            angle(mm, P(-TOWER_CAPW, fc * ws, yC), P(TOWER_CAPW, fc * ws, yC), n, 0.11, galv);
            for (int sd = -1; sd <= 1; sd += 2) {
                flatbar(mm, P(sd * reach, 0, yT), P(f.cap ? 0 : sd * TOWER_CAPW, fc * ws, yC), n, 0.045, galv);
                flatbar(mm, P(sd * TOWER_CAPW, fc * ws, yC), P(sd * ws, fc * ws, yT), n, 0.04, galv);
                flatbar(mm, P(0, fc * ws, yC), P(sd * ws, fc * ws, yT), n, 0.04, galv);
            }
        }
        for (int sd = -1; sd <= 1; sd += 2) flatbar(mm, P(sd * TOWER_CAPW, -ws, yC), P(sd * TOWER_CAPW, ws, yC), up, 0.04, galv);
    };
    draw(nb, plainNear); draw(fb, true);                                            // (a tower far out from the track: the plain version near too)
}
void world_tower_sample(MeshBuilder& mb, MeshBuilder& nb, MeshBuilder& fb, int k) { tower_draw(mb, nb, fb, TOWER_FORMS[k & 1], V3{0, 0, 0}, V3{0, 0, -1}, V3{1, 0, 0}, false); }
static void build_towers(MeshBuilder& mb, MeshBuilder& nbm, MeshBuilder& fbm, const World& w, int idx, V3 anchor) {
    const SceneData& sc = *w.scene; const RouteData& rd = *w.route;
    for (int i = 0; i < sc.ntowers; i++) {
        const SceneTower& tw = sc.towers[i];
        if (tw.sec != idx) continue;
        const bool gan = tower_gantry(tw);
        double tws, twl; route_locate(rd, tw.x, tw.z, tws, twl);
        const bool farT = m_abs(twl) > 1500;                                    // (far out from the track: its bracing plain even near)
        V3 b = V3{tw.x, world_ground(rd, tw.x, tw.z), tw.z}, nb = b; const bool hasNext = tw.next >= 0;
        // the line's direction here, and at the next support, for where its conductors are made off
        const V3 t = support_dir(sc, rd, i), r = cross(t, V3{0, 1, 0});
        V3 nt = t; bool ngan = false;
        if (hasNext) {
            const SceneTower& n1 = sc.towers[tw.next];
            nb = V3{n1.x, world_ground(rd, n1.x, n1.z), n1.z}; nt = support_dir(sc, rd, tw.next); ngan = tower_gantry(n1);
        }
        const V3 nr = cross(nt, V3{0, 1, 0});
        const V3 span = hasNext ? normalize(V3{nb.x - b.x, 0, nb.z - b.z}) : t;   // the way the span to the next runs
        b = b - anchor; nb = nb - anchor;
        if (gan) {
            V3 tow[4]; int ntow = 0;
            if (hasNext) tow[ntow++] = span;
            for (int k = 0; k < sc.ntowers && ntow < 4; k++) if (sc.towers[k].next == i) tow[ntow++] = normalize(V3{sc.towers[k].x - tw.x, 0, sc.towers[k].z - tw.z});
            yard_gantry(mb, nbm, fbm, rd, b, t, r, tow, ntow, farT, anchor);
        } else tower_draw(mb, nbm, fbm, tower_form(i), b, t, r, farT);
        if (!hasNext) continue;
        // the conductors on to the next support, each to the same side of it (the two may be drawn facing opposite ways)
        const int flip = dot(t, nt) < 0 ? -1 : 1;
        const TowerForm* f0 = gan ? nullptr : &tower_form(i); const TowerForm* f1 = ngan ? nullptr : &tower_form(tw.next);
        for (int arm = 0; arm < 3; arm++) for (int sd = -1; sd <= 1; sd += 2) {
            const V3 a0 = support_wire(b, r, f0, arm, sd, span), a1 = support_wire(nb, nr, f1, arm, sd * flip, span * -1.0);
            V3 prev = a0; const double sag = m_min(length(a1 - a0), TOWER_SAG_SPAN) * TOWER_SAG;
            for (int q = 1; q <= 6; q++) { double u = q / 6.0; V3 p = a0 + (a1 - a0) * u + V3{0, -sag * 4 * u * (1 - u), 0}; wire(mb, prev, p, 0.02, rgb(0.20, 0.20, 0.21)); prev = p; }
        }
    }
    build_substations(mb, w, idx, anchor);
    build_yards(mb, nbm, fbm, w, idx, anchor);
}
// ---- the power company's substations (0.2.44) ----
// A switchyard where the high-tension lines end or pass through (tools/build_scene.py, from today's outlines): a level
// gravelled pad on the rectangle that best fits the outline, fenced in; a row of lattice frames down its middle with the
// bus strung between them on insulators; transformers along one side, oil switches on legs along the other, and a small
// brick control house at one end. The layout and every size are ASSUMED, after the pattern of the yards of the 1920s to
// the 1950s.
static void build_yards(MeshBuilder& mb, MeshBuilder& nbm, MeshBuilder& fbm, const World& w, int idx, V3 anchor) {
    const SceneData& sc = *w.scene; const RouteData& rd = *w.route;
    if (!sc.yards) return;
    const Col galv = rgb(0.52, 0.55, 0.57), gravel = rgb(0.55, 0.53, 0.49), mesh = rgb(0.55, 0.57, 0.58, 0.40), steel = rgb(0.32, 0.34, 0.35);
    const Col tank = rgb(0.33, 0.37, 0.34), brick = rgb(0.58, 0.33, 0.24), stone = rgb(0.72, 0.69, 0.62), glass = rgb(0.10, 0.12, 0.13);
    const Col ins = rgb(0.36, 0.23, 0.17), cond = rgb(0.22, 0.22, 0.23), roof = rgb(0.25, 0.24, 0.23);
    for (int i = 0; i < sc.nyards; i++) {
        const SceneYard& y = sc.yards[i];
        if (y.sec != idx) continue;
        const V3 t = normalize(V3{y.ux, 0, y.uz}), r = cross(V3{0, 1, 0}, t);
        const double hl = y.hl, hw = y.hw;
        // everything stands on the ground where it is: the gravel lies on it, a little above
        auto GH = [&](double a, double b) { return world_ground(rd, y.x + t.x * a + r.x * b, y.z + t.z * a + r.z * b); };
        auto P = [&](double a, double b, double h) { return V3{y.x + t.x * a + r.x * b - anchor.x, GH(a, b) + h - anchor.y, y.z + t.z * a + r.z * b - anchor.z}; };
        const double top = 0.12;
        // its outline (today's map): what stands in the yard stands inside it
        const float* op = sc.ypts + 2 * y.first; const int on = y.n;
        auto inside = [&](double a, double b) {
            const double px = y.x + t.x * a + r.x * b, pz = y.z + t.z * a + r.z * b; bool in = false;
            for (int k = 0, l = on - 1; k < on; l = k++) {
                const double xk = op[2 * k], zk = op[2 * k + 1], xl = op[2 * l], zl = op[2 * l + 1];
                if ((zk > pz) != (zl > pz) && px < (xl - xk) * (pz - zk) / (zl - zk) + xk) in = !in;
            }
            return in;
        };
        // the gantries the lines come down to (build_towers draws them): nothing else stands under one
        struct { double a, b, da, db; } gan[8]; int ngan = 0;
        for (int k = 0; k < sc.ntowers && ngan < 8; k++) {
            const SceneTower& g = sc.towers[k];
            if (!tower_gantry(g)) continue;
            const double dx = g.x - y.x, dz = g.z - y.z, ga = dx * t.x + dz * t.z, gb = dx * r.x + dz * r.z;
            if (m_abs(ga) > hl + 20 || m_abs(gb) > hw + 20) continue;
            const V3 gr = cross(support_dir(sc, rd, k), V3{0, 1, 0});
            gan[ngan].a = ga; gan[ngan].b = gb; gan[ngan].da = gr.x * t.x + gr.z * t.z; gan[ngan].db = gr.x * r.x + gr.z * r.z; ngan++;
        }
        auto clearG = [&](double a, double b, double m) {            // is (a, b) at least m from every gantry's girder
            for (int k = 0; k < ngan; k++) {
                const double u = m_clamp((a - gan[k].a) * gan[k].da + (b - gan[k].b) * gan[k].db, -GANTRY_BAY - 1.0, GANTRY_BAY + 1.0);
                const double ea = a - gan[k].a - u * gan[k].da, eb = b - gan[k].b - u * gan[k].db;
                if (ea * ea + eb * eb < m * m) return false;
            }
            return true;
        };
        auto inside4 = [&](double a, double b, double m) { return clearG(a, b, m + 3.5) && inside(a - m, b - m) && inside(a + m, b - m) && inside(a + m, b + m) && inside(a - m, b + m); };
        {
            const int na = (int)(2 * hl / 6.0) + 1, nb = (int)(2 * hw / 6.0) + 1; Vec<V3> pad; for (int k = 0; k < (na + 1) * (nb + 1); k++) pad.push(V3{0, 1e30, 0});
            auto at = [&](int ia, int ib) { V3& q = pad[ia * (nb + 1) + ib]; if (q.y > 1e29) q = P(-hl + 2 * hl * ia / na, -hw + 2 * hw * ib / nb, top); return q; };      // (each place of the pad once, for its four squares)
            for (int ia = 0; ia < na; ia++) for (int ib = 0; ib < nb; ib++) {
                const double a0 = -hl + 2 * hl * ia / na, a1 = -hl + 2 * hl * (ia + 1) / na, b0 = -hw + 2 * hw * ib / nb, b1 = -hw + 2 * hw * (ib + 1) / nb;
                if (!inside((a0 + a1) / 2, (b0 + b1) / 2)) continue;
                mb.quad(at(ia, ib), at(ia + 1, ib), at(ia + 1, ib + 1), at(ia, ib + 1), scale(gravel, 0.985 + 0.025 * hash2(ia + 7 * i, ib)));
            }
            pad.release();
        }
        // the fence round the outline: a post every 3 m or so on the ground, a top rail, the mesh
        for (int q = 0; q < on; q++) {
            const double xa = op[2 * q], za = op[2 * q + 1], xb = op[2 * ((q + 1) % on)], zb = op[2 * ((q + 1) % on) + 1];
            const int n = (int)(m_sqrt((xb - xa) * (xb - xa) + (zb - za) * (zb - za)) / 3.0) + 1;
            V3 prev{};
            for (int j = 0; j <= n; j++) {
                const double fx = xa + (xb - xa) * j / n, fz = za + (zb - za) * j / n;
                const V3 f = V3{fx - anchor.x, world_ground(rd, fx, fz) + 0.05 - anchor.y, fz - anchor.z};
                post(mb, f, 2.3, 0.035, steel);
                if (j > 0) { beam(mb, prev + V3{0, 2.25, 0}, f + V3{0, 2.25, 0}, 0.025, 0.025, steel); mb.quad(prev, f, f + V3{0, 2.2, 0}, prev + V3{0, 2.2, 0}, mesh, true); }
                prev = f;
            }
        }
        // the control house at one end: brick, a flat roof behind a stone coping, windows down its side, a door
        {
            const double ha = -hl + 6.5, hb = -hw + 5.0, H = 4.8, gh = GH(ha, hb);
            if (inside4(ha, hb, 5.5)) {
            tbox(mb, P(ha, hb, 0), t, r, 4.5, 3.2, gh - 0.6 - anchor.y, gh + H - anchor.y, brick);
            tbox(mb, P(ha, hb, 0), t, r, 4.62, 3.32, gh + H - anchor.y, gh + H + 0.35 - anchor.y, stone);
            tbox(mb, P(ha, hb, 0), t, r, 4.4, 3.1, gh + H + 0.3 - anchor.y, gh + H + 0.4 - anchor.y, roof);
            for (int q = -1; q <= 1; q++) {
                const V3 c = P(ha + q * 2.7, hb + 3.22, 0);
                mb.quad(c - t * 0.6 + V3{0, 1.2, 0}, c + t * 0.6 + V3{0, 1.2, 0}, c + t * 0.6 + V3{0, 3.6, 0}, c - t * 0.6 + V3{0, 3.6, 0}, glass);
            }
            const V3 d = P(ha + 4.52, hb, 0);
            mb.quad(d - r * 0.6, d + r * 0.6, d + r * 0.6 + V3{0, 2.4, 0}, d - r * 0.6 + V3{0, 2.4, 0}, rgb(0.20, 0.17, 0.14));
            }
        }
        // the frames: two lattice columns and a lattice beam across, in a row down the middle
        const double FY = 12.0, fw = m_min(hw - 3.0, 9.0), cs = 0.45, a0 = -hl + 15.0, a1 = hl - 6.0;
        const int nf = (int)m_clamp((a1 - a0) / 14.0 + 1, 1, 9);
        auto column = [&](V3 b0, double h) {
            const V3 c[4] = {b0 - t * cs - r * cs, b0 + t * cs - r * cs, b0 + t * cs + r * cs, b0 - t * cs + r * cs};
            for (int q = 0; q < 4; q++) beam(mb, c[q], c[q] + V3{0, h, 0}, 0.05, 0.05, galv);
            for (int lod = 0; lod < 2; lod++) {
                MeshBuilder& m = lod ? fbm : nbm; const int np = lod ? 2 : (int)(h / 1.4);
                for (int p = 0; p < np; p++) {
                    const double y0 = h * p / np, y1 = h * (p + 1) / np;
                    for (int q = 0; q < 4; q++) beam(m, c[q] + V3{0, y0, 0}, c[(q + 1) & 3] + V3{0, y1, 0}, 0.025, 0.025, galv);
                }
            }
        };
        for (int k = 0; k < nf; k++) {
            const double a = nf > 1 ? a0 + (a1 - a0) * k / (nf - 1) : (a0 + a1) / 2;
            if (!inside4(a, -fw, 1.5) || !inside4(a, fw, 1.5) || !clearG(a, 0, 5.0)) continue;
            column(P(a, -fw, top), FY); column(P(a, fw, top), FY);
            beam(mb, P(a, -fw, FY), P(a, fw, FY), 0.06, 0.06, galv); beam(mb, P(a, -fw, FY - 0.9), P(a, fw, FY - 0.9), 0.05, 0.05, galv);
            for (int lod = 0; lod < 2; lod++) {
                MeshBuilder& m = lod ? fbm : nbm; const int np = lod ? 3 : 10;
                for (int p = 0; p < np; p++) {
                    const double b0 = -fw + 2 * fw * p / np, b1 = -fw + 2 * fw * (p + 1) / np;
                    beam(m, P(a, b0, FY - 0.9), P(a, b1, FY), 0.02, 0.02, galv);
                }
            }
            for (int ph = -1; ph <= 1; ph++) {                                // insulator strings, and the bus on to the next frame
                const V3 hang = P(a, ph * fw * 0.55, FY - 0.9), low = hang - V3{0, 1.3, 0};
                wire(mb, hang, low, 0.07, ins);
                if (k + 1 < nf) {
                    const double an = a0 + (a1 - a0) * (k + 1) / (nf - 1);
                    if (!inside4(an, -fw, 1.5) || !inside4(an, fw, 1.5) || !clearG(an, 0, 5.0)) continue;
                    wire(mb, low, P(an, ph * fw * 0.55, FY - 2.2), 0.03, cond);
                }
            }
        }
        // transformers along one side: tank, radiators, bushings, the conservator on top
        const int nt = (int)m_clamp(hl / 14.0, 1, 4);
        for (int k = 0; k < nt; k++) {
            const double a = a0 + (a1 - a0) * (k + 0.5) / nt, b = m_min(fw + 4.0, hw - 2.5), gt = GH(a, b);
            if (!inside4(a, b, 2.2)) continue;
            tbox(mb, P(a, b, 0), t, r, 1.6, 1.2, gt - 0.2 - anchor.y, gt + 3.0 - anchor.y, tank);
            tbox(mb, P(a, b, 0) + r * 1.45, t, r, 1.3, 0.22, gt + 0.4 - anchor.y, gt + 2.6 - anchor.y, scale(tank, 0.8));
            tbox(mb, P(a, b, 0) - r * 1.45, t, r, 1.3, 0.22, gt + 0.4 - anchor.y, gt + 2.6 - anchor.y, scale(tank, 0.8));
            tbox(mb, P(a, b, 0), t, r, 1.2, 0.35, gt + 3.25 - anchor.y, gt + 3.85 - anchor.y, scale(tank, 0.9));
            for (int q = -1; q <= 1; q++) { const V3 bc = P(a + q * 0.8, b - 0.6, 3.0); wire(mb, bc, bc + V3{0, 1.4, 0}, 0.07, ins); }
        }
        // oil switches on legs along the other side
        for (int k = 0; k + 1 < nf; k++) {
            const double a = a0 + (a1 - a0) * (k + 0.5) / (nf - 1), b = -m_min(fw + 3.0, hw - 2.5);
            if (!inside4(a, b, 3.0)) continue;
            for (int q = -1; q <= 1; q++) {
                const V3 c = P(a + q * 1.6, b, 0);
                for (int l = 0; l < 4; l++) post(mb, c + t * ((l & 1) ? 0.4 : -0.4) + r * ((l & 2) ? 0.4 : -0.4) + V3{0, top, 0}, 1.4, 0.04, steel);
                tbox(mb, c, t, r, 0.55, 0.55, c.y + 1.45, c.y + 2.9, tank);
                wire(mb, c + V3{0, 2.9, 0}, c + V3{0, 3.9, 0}, 0.06, ins);
            }
        }
    }
}
// ---- the railway's substations (0.2.34) ----
// The automatic substations built for the Skokie Valley line in 1925-26 were all to one pattern (company photographs,
// IRM): a small single-room brick building beside the track, a fenced outdoor yard of transformers, and a steel
// structure bringing down the 33 kV lines. Here: the house 9 m along the track by 7 m and 6.5 m high, with tall steel
// sash windows and a parapet; the yard beside it, 9 m by 10 m, with three transformers and a lattice frame 9 m high.
// Sizes and the layout on the lot are ASSUMED; where each stood is tools/build_scene.py's.
static void build_substations(MeshBuilder& mb, const World& w, int idx, V3 anchor) {
    const SceneData& sc = *w.scene; const RouteData& rd = *w.route;
    const Col brick = rgb(0.62, 0.36, 0.26), roof = rgb(0.25, 0.24, 0.23), stone = rgb(0.74, 0.70, 0.62), glass = rgb(0.10, 0.12, 0.13), steel = rgb(0.30, 0.32, 0.33);
    const Col tank = rgb(0.30, 0.34, 0.31), gravel = rgb(0.52, 0.50, 0.46), fence = rgb(0.55, 0.57, 0.58, 0.45), ins = rgb(0.35, 0.22, 0.16);
    const V3 up = {0, 1, 0};
    for (int i = 0; i < sc.nsubs; i++) {
        const SceneSub& sb = sc.subs[i];
        if (sb.sec != idx) continue;
        const V3 t = normalize(V3{sb.ux, 0, sb.uz}), r = cross(t, up) * (double)sb.side;       // r: away from the track
        const double g = world_ground(rd, sb.x, sb.z), ay = anchor.y;
        auto P = [&](double along, double out, double y) { return V3{sb.x + t.x * along + r.x * out - anchor.x, g + y - ay, sb.z + t.z * along + r.z * out - anchor.z}; };
        // the house: south of the middle
        const V3 hc = P(-4.5, 0, 0);
        tbox(mb, hc, t, r, 4.5, 3.5, g - 0.4 - ay, g + 6.5 - ay, brick);
        tbox(mb, hc, t, r, 4.6, 3.6, g + 6.5 - ay, g + 6.9 - ay, stone);                       // the coping of the parapet
        tbox(mb, hc, t, r, 4.3, 3.3, g + 6.5 - ay, g + 6.6 - ay, roof);
        for (int sd = -1; sd <= 1; sd += 2)                                                  // tall windows on the long sides
            for (int q = 0; q < 3; q++) {
                double a = -4.5 - 2.8 + q * 2.8;
                V3 o = r * (sd * 3.52);
                V3 w0 = P(a - 0.7, 0, 1.4) + o, w1 = P(a + 0.7, 0, 1.4) + o, w2 = P(a + 0.7, 0, 5.2) + o, w3 = P(a - 0.7, 0, 5.2) + o;
                mb.quad(w0, w1, w2, w3, glass);
            }
        { V3 o = r * -3.52; mb.quad(P(-4.5 - 0.6, 0, 0) + o, P(-4.5 + 0.6, 0, 0) + o, P(-4.5 + 0.6, 0, 2.4) + o, P(-4.5 - 0.6, 0, 2.4) + o, rgb(0.20, 0.17, 0.14)); }   // the door, toward the track
        // the yard: north of the middle, gravelled and fenced
        const V3 yc = P(4.5, 0, 0);
        tbox(mb, yc, t, r, 4.5, 5.0, g - 0.2 - ay, g + 0.05 - ay, gravel);
        const double fa[5] = {0, 4.5, 9.0, 9.0, 0}, fo[5] = {-5.0, -5.0, -5.0, 5.0, 5.0};
        for (int q = 0; q < 4; q++) {                                                         // fence: posts, rail, mesh
            V3 a = P(fa[q], fo[q], 0), b2 = P(fa[q + 1], fo[q + 1], 0);
            for (int j = 0; j <= 3; j++) { V3 pp = a + (b2 - a) * (j / 3.0); post(mb, pp, 2.2, 0.03, steel); }
            beam(mb, a + V3{0, 2.15, 0}, b2 + V3{0, 2.15, 0}, 0.025, 0.025, steel);
            mb.quad(a, b2, b2 + V3{0, 2.1, 0}, a + V3{0, 2.1, 0}, fence, true);
        }
        for (int q = 0; q < 3; q++) {                                                         // three transformers
            V3 c = P(2.0 + q * 2.6, 1.6, 0);
            tbox(mb, c, t, r, 0.7, 0.6, g - ay, g + 2.0 - ay, tank);
            tbox(mb, c + r * 0.75, t, r, 0.55, 0.12, g + 0.2 - ay, g + 1.7 - ay, scale(tank, 0.8));    // its radiators
            for (int b3 = -1; b3 <= 1; b3++) { V3 bc = c + t * (b3 * 0.35); wire(mb, bc + V3{0, 2.0, 0}, bc + V3{0, 2.6, 0}, 0.05, ins); }   // bushings
        }
        // the frame that brings down the 33 kV lines: two lattice posts and a beam, insulators, and the drops to the transformers
        for (int sd = -1; sd <= 1; sd += 2) {
            V3 pb = P(4.5 + sd * 3.6, -2.8, 0);
            for (int q = 0; q < 4; q++) post(mb, pb + t * ((q & 1 ? 1 : -1) * 0.22) + r * ((q & 2 ? 1 : -1) * 0.22), 9.0, 0.025, steel);
            for (int j = 0; j < 9; j++) flatbar(mb, pb + t * -0.22 + V3{0, (double)j, 0}, pb + t * 0.22 + V3{0, j + 1.0, 0}, r, 0.02, steel);
        }
        beam(mb, P(4.5 - 3.8, -2.8, 9.0), P(4.5 + 3.8, -2.8, 9.0), 0.12, 0.12, steel);
        for (int q = 0; q < 3; q++) {
            V3 a = P(2.0 + q * 2.6, -2.8, 9.0 - 0.12);
            wire(mb, a, a - V3{0, 0.9, 0}, 0.06, ins);
            wire(mb, a - V3{0, 0.9, 0}, P(2.0 + q * 2.6, 1.6, 2.6), 0.015, rgb(0.24, 0.20, 0.16));
        }
    }
}

// ---- retaining walls ----
// The walls either side of the 'L' embankment: mass concrete, vertical, with a coping at
// the level of the tracks and no railing on it: the walls "extend up to track height" (HAER
// IL-1197-B), and a photograph of 1953 from Loyola's platform shows the coping bare (docs/DATA.md).
// At a bridge the wall ends on the abutment's own line (where its face, on the slant or square, meets the wall's), and the
// abutment's pier carries its face on to the street (rail_abutments). (Before: the walls and their copings were lit from
// the wrong side, their faces turned into the fill: dark in the sun and bright in the shade. And a wall ran on up to 10 m
// past an abutment into the street, or stopped short of it.)
// The top of the fill runs level out to each wall: from under the slope of the outer track's ballast to the inside of
// the coping, at the foot of the ties (WALL_FILL under the rail head, a bridge's deck level), in the ballast's own
// colour going over to cinders at the wall, as the same photograph of 1953 has it (the stone lies level from the outer
// rail to a low concrete kerb). The coping stands 0.34 m above it (ASSUMED: the photograph shows a kerb of about a
// foot, no figure). The ground's own mesh cannot do this: its first column beyond the formation's edge is the street
// at the wall's foot, 1.2 m out, so that under this top it still falls from the formation to the street, as it did
// in plain sight before, behind a coping that overhung it. Where the wall ends with the fill (no wall in the next
// piece, and no bridge there) the top comes down over the last 10 m to the formation's own level and edge, and the wall
// has a return across its end; where a side track leaves across the wall's line there is none, as there is no coping.
const double WALL_FILL = 0.36;                              // the fill's top beside a wall, under the rail head (RAIL_H + TIE_H + 0.01)
const double WALL_FILL_IN = 2.25;                           // where it begins, in from the wall's face: 1.70 m from the outer track's centre, under its ballast's slope
const double WALL_COPE_IN = 0.50;                           // the coping's inner edge, in from the wall's face
bool world_walled(const RouteData& rd, double s, int side) { return walled(rd, s, side); }
// its colours at s: at its inner edge the ballast's lower shoulder, at the wall cinders and what has drifted there
static void fill_top_colours(double s, int side, Col& in, Col& out) {
    const double f = s / 10, i = m_floor(f), h0 = hash2((int)i, side + 9), h1 = hash2((int)i + 1, side + 9), h = h0 + (h1 - h0) * (f - i);
    in = ballast_own(s).low;
    out = snowed(blend(in, rgb(0.40 + 0.05 * h, 0.37 + 0.05 * h, 0.33 + 0.04 * h), 0.6), 0.55, h);
}
// a face seen from above, a colour at each corner (two of its corners may be one place)
static void top4(MeshBuilder& mb, V3 a, V3 b, V3 c, V3 d, Col ca, Col cb, Col cc, Col cd) {
    const V3 up = {0, 1, 0};
    u32 v = mb.vert(a, up, ca); mb.vert(b, up, cb); mb.vert(c, up, cc); mb.vert(d, up, cd);
    if (cross(c - a, d - b).y < 0) { mb.tri(v, v + 3, v + 2); mb.tri(v, v + 2, v + 1); } else { mb.tri(v, v + 1, v + 2); mb.tri(v, v + 2, v + 3); }
}
static void retaining_walls(MeshBuilder& mb, const RouteData& rd, V3 anchor, double s0) {
    const Col conc = {168, 163, 150, 255}, cope = {186, 182, 170, 255};
    const V3 upv = {0, 1, 0};
    int half = rd.noffs / 2;
    for (int side = -1; side <= 1; side += 2) {
        auto wall_lat = [&](double s) { return side > 0 ? FORM_R + WALL_OUT : form_l(rd, s) - WALL_OUT; };
        // a point `in` metres inside the wall's face at s, y above the rail there
        auto pt = [&](double s, double in, double y) { Frame f = route_frame(rd, s); V3 p = f.p + f.r * (wall_lat(s) - side * in); p.y = f.p.y + y; return p - anchor; };
        // the piece of 10 m from a: a wall with its coping (2), a wall cut down where a side track leaves across it (1), none (0)
        auto piece = [&](double a) {
            if (!walled(rd, a, side) || !walled(rd, a + 10, side)) return 0;
            Frame fa = route_frame(rd, a), fb = route_frame(rd, a + 10);
            return track_within((fa.p + fa.r * wall_lat(a) + fb.p + fb.r * wall_lat(a + 10)) * 0.5, 7.0, -1, true, 0.5) ? 1 : 2;
        };
        auto bridge_by = [&](double s) {
            for (int i = 0; i < rd.nspans && i < 256; i++) if (rd.spans[i].kind == SPAN_BRIDGE && s > rd.spans[i].s0 - 14 && s < rd.spans[i].s1 + 14) return true;
            return false;
        };
        for (int j = 0; j < (int)(SECTION_LEN / 10); j++) {
            double a = s0 + j * 10.0, b = a + 10.0;
            if (!walled(rd, a, side) || !walled(rd, b, side)) continue;
            // the piece from a to b, or the parts of it that are not under a bridge: cut where an abutment's line crosses the wall's
            double cutAt[4]; int cutI[4], cutE[4], nc = 0;
            for (int i = 0; i < rd.nspans && i < 256 && nc < 4; i++) {
                if (rd.spans[i].kind != SPAN_BRIDGE) continue;
                for (int e = 0; e < 2 && nc < 4; e++) {
                    if (m_abs(ABUTS[i][e].face - (a + 5)) > abut_reach(ABUTS[i][e]) + 6) continue;
                    double l = side > 0 ? FORM_R + WALL_OUT : form_l(rd, ABUTS[i][e].face) - WALL_OUT, c = sweep_cross(rd, i, e, l);
                    if (c > a + 0.01 && c < b - 0.01) { cutAt[nc] = c; cutI[nc] = i; cutE[nc++] = e; }
                }
            }
            for (int x = 1; x < nc; x++) for (int y = x; y > 0 && cutAt[y] < cutAt[y - 1]; y--) {
                double tmp = cutAt[y]; cutAt[y] = cutAt[y - 1]; cutAt[y - 1] = tmp;
                int ti = cutI[y]; cutI[y] = cutI[y - 1]; cutI[y - 1] = ti; ti = cutE[y]; cutE[y] = cutE[y - 1]; cutE[y - 1] = ti;
            }
            // does the wall go on with its coping beyond each end of the piece? (0: it ends there with the fill; 1: it is cut down)
            const int next[2] = {piece(a - 10), piece(b)};
            const double full[2] = {next[0] == 2 || bridge_by(a) ? 1.0 : 0.0, next[1] == 2 || bridge_by(b) ? 1.0 : 0.0};
            for (int part = 0; part <= nc; part++) {
                double pa = part ? cutAt[part - 1] : a, pb = part < nc ? cutAt[part] : b;
                if (pb - pa < 0.02) continue;
                Frame fa = route_frame(rd, pa), fb = route_frame(rd, pb), fm = route_frame(rd, (pa + pb) / 2);
                double la = side > 0 ? FORM_R + WALL_OUT : form_l(rd, pa) - WALL_OUT, lb = side > 0 ? FORM_R + WALL_OUT : form_l(rd, pb) - WALL_OUT;
                if (span_under(rd, (pa + pb) / 2, fm.p + fm.r * ((la + lb) / 2)) >= 0) continue;      // open under the bridges
                V3 pA = fa.p + fa.r * la - anchor, pB = fb.p + fb.r * lb - anchor;
                // where a side track leaves across the wall's line the wall stops under its bed: no coping across it
                bool crossed = track_within((fa.p + fa.r * la + fb.p + fb.r * lb) * 0.5, 7.0, -1, true, 0.5);
                double ta = fa.p.y - (crossed ? 0.62 : 0.30) - anchor.y, tb = fb.p.y - (crossed ? 0.62 : 0.30) - anchor.y;
                double ga = m_min(route_ground(rd, a, side > 0 ? half : half - 1), route_ground(rd, b, side > 0 ? half : half - 1)) - 2.5 - anchor.y;
                V3 a0 = pA, b0 = pB, a1 = pA, b1 = pB; a0.y = b0.y = ga; a1.y = ta; b1.y = tb;
                double h = 0.92 + 0.12 * hash2((int)(a / 10), side + 5);                             // pour to pour, the concrete weathers differently
                V3 outv = (side > 0 ? fm.r : fm.r * -1.0);
                face4(mb, a0, b0, b1, a1, outv, scale(conc, h));
                if (crossed) continue;
                V3 up = {0, 0.28, 0}, out = outv * 0.07;
                face4(mb, a1 + out, b1 + out, b1 + out + up, a1 + out + up, outv, cope);
                // The coping's top and inner face, and the fill's top behind it. Each line along the wall ends where it
                // meets the abutment's own line (on the slant, further on or back than the wall's face does), at a cut
                // or wherever the piece's end lies under a bridge at that distance in.
                const int ci[2] = {part ? cutI[part - 1] : -1, part < nc ? cutI[part] : -1}, ce[2] = {part ? cutE[part - 1] : 0, part < nc ? cutE[part] : 0};
                auto stn = [&](int k, double in) {
                    const double se = k ? pb : pa, l = wall_lat(se) - side * in; int sp = ci[k], e = ce[k];
                    if (sp < 0) {
                        Frame f = route_frame(rd, se); sp = span_under(rd, se, f.p + f.r * l); if (sp < 0) return se;
                        e = m_abs(se - sweep_cross(rd, sp, 0, l)) < m_abs(se - sweep_cross(rd, sp, 1, l)) ? 0 : 1;
                    }
                    return sweep_cross(rd, sp, e, wall_lat(sweep_cross(rd, sp, e, l)) - side * in);
                };
                const double COPE = -0.02, LOW = -FORM_DROP + 0.01;
                double w[2], y[2], in[2], sc[2], si[2]; Col cin[2], cout[2];
                for (int k = 0; k < 2; k++) {
                    w[k] = full[0] + (full[1] - full[0]) * m_clamp(((k ? pb : pa) - a) / 10.0, 0, 1);
                    y[k] = LOW + (-WALL_FILL - LOW) * w[k]; in[k] = WALL_OUT + (WALL_FILL_IN - WALL_OUT) * w[k];
                    sc[k] = stn(k, WALL_COPE_IN); si[k] = stn(k, in[k]);
                    fill_top_colours(k ? pb : pa, side, cin[k], cout[k]);
                }
                if (sc[1] < sc[0]) sc[0] = sc[1] = ci[0] >= 0 ? sc[0] : ci[1] >= 0 ? sc[1] : (sc[0] + sc[1]) / 2;
                if (si[1] < si[0]) si[0] = si[1] = ci[0] >= 0 ? si[0] : ci[1] >= 0 ? si[1] : (si[0] + si[1]) / 2;
                const V3 cA = pt(sc[0], WALL_COPE_IN, COPE), cB = pt(sc[1], WALL_COPE_IN, COPE), fA = pt(sc[0], WALL_COPE_IN, y[0]), fB = pt(sc[1], WALL_COPE_IN, y[1]);
                face4(mb, a1 + out + up, b1 + out + up, cB, cA, upv, cope);
                if (sc[1] - sc[0] > 0.02) face4(mb, fA, fB, cB, cA, outv * -1.0, scale(conc, h * 0.95));
                top4(mb, fA, fB, pt(si[1], in[1], y[1]), pt(si[0], in[0], y[0]), cout[0], cout[1], cin[1], cin[0]);
                // an end of the wall (no cut, no wall with a coping beyond): the coping's end; and, where the wall ends
                // with the fill, its return across the end, from the formation's edge out and down into the ground
                for (int k = 0; k < 2; k++) {
                    if (ci[k] >= 0 || next[k] == 2) continue;
                    const double se = k ? pb : pa; const V3 away = level(route_frame(rd, se).t) * (k ? 1.0 : -1.0);
                    if (span_under(rd, se, route_frame(rd, se).p + route_frame(rd, se).r * wall_lat(se)) >= 0) continue;
                    face4(mb, pt(se, WALL_COPE_IN, y[k]), pt(se, 0, y[k]), pt(se, 0, COPE), pt(se, WALL_COPE_IN, COPE), away, scale(cope, 0.95));
                    face4(mb, pt(se, 0, -0.30), pt(se, -0.07, -0.30), pt(se, -0.07, COPE), pt(se, 0, COPE), away, scale(cope, 0.95));
                    if (next[k] != 0) continue;
                    V3 e0 = pt(se, in[k], y[k]), e1 = pt(se, 0, y[k]), g0 = e0, g1 = e1; g0.y = g1.y = ga;
                    face4(mb, g0, g1, e1, e0, away, scale(conc, h * 0.97));
                }
            }
        }
    }
}

// ---- abutments ----
// Railway over a street, a stream or another railway: one mass-concrete abutment at each end of the span, a single wall
// in the plane of the bridge's end that closes the whole section of the bank (docs/DATA.md, "Bridge abutments rebuilt",
// for the photographs each part is from). Across the tracks: the breast wall, vertical, with the bridge seat on it under
// the girders' ends and the back wall behind them up to the ballast; a pier at each end of the seat standing a little
// forward of it and up to the top of the bank; and beyond, in line with the breast, the wings, whose tops fall with the
// bank's own slope to nothing at its foot (the Elgin, Joliet & Eastern's abutments over the North Shore at North Chicago,
// 1905, are this; so is the Evanston embankment's Colfax Street, 1930). Between retaining walls (the North Side and
// Evanston embankments) the wall runs from one retaining wall to the other and they end on it; a wing goes on beyond
// only where earth is banked against the retaining wall's foot.
// Everything is built on the two rows of ground build_terrain laid along the wall (ABUT_ROWS): the wall's top is the
// bank's row and a coping, its foot is below the street's row, so nothing shows between wall and ground whatever the
// bank. Faces are vertical. ASSUMED: the dimensions (seat 0.75 m, piers 0.6 m square in plan, wings 0.7 m thick, coping
// 0.25 m proud of the bank) and that every bridge not otherwise known was built so.
const double ABUT_SEAT = 0.75, ABUT_PIER = 0.85, ABUT_WING = 0.60, ABUT_BACK = 0.35, ABUT_GIRDER = 2.03;
// How far out from our track the girders' seat reaches each side, and where the concrete across the tracks ends: at the retaining wall's face, or a pier's width out.
static void abut_ends(const RouteData& rd, const Abut& ab, double seat[2], double end[2], bool wall[2]) {
    const double fl = form_l(rd, ab.face), fr = FORM_R; const bool subway = ab.type == BRIDGE_SUBWAY;
    seat[0] = fl - 0.45; seat[1] = fr + 0.45;
    if (const StreetRun* sr = street_run(ab.face)) { seat[0] = m_min(seat[0], lat_street(rd, ab.face) - sr->half - 1.6); seat[1] = m_max(seat[1], lat_street(rd, ab.face) + sr->half + 1.6); }
    for (int sd = 0; sd < 2; sd++) {
        double edge = sd ? fr : fl, sg = sd ? 1 : -1; wall[sd] = walled(rd, ab.face + ab.dir * 6, sd ? 1 : -1);
        if (wall[sd]) { end[sd] = edge + sg * WALL_OUT; if (subway) seat[sd] = end[sd]; }
        else { if (subway) seat[sd] = edge + sg * 1.05; end[sd] = subway ? seat[sd] : seat[sd] + sg * 0.6; }
        if (sg * (end[sd] - seat[sd]) < 0) end[sd] = seat[sd];
    }
}
// A piece of a wing, from the column i to the next (part 0: left of the concrete across the tracks, 1: right of it): the bank's line A to B, and the ground before it, fa to fb. false: nothing to hold there
static bool wing_piece(const AbutRow& ar, const double end[2], int i, int part, V3& A, V3& B, double& fa, double& fb) {
    if (ar.src[i] == COL_GRID || ar.src[i + 1] == COL_GRID) return false;
    const double la = ar.lat[i], lb = ar.lat[i + 1], a0 = part ? m_max(la, end[1]) : la, b0 = part ? lb : m_min(lb, end[0]);
    if (b0 - a0 < 0.02) return false;
    const double ua = (a0 - la) / (lb - la), ub = (b0 - la) / (lb - la);
    A = ar.back[i] + (ar.back[i + 1] - ar.back[i]) * ua; B = ar.back[i] + (ar.back[i + 1] - ar.back[i]) * ub;
    fa = ar.front[i].y + (ar.front[i + 1].y - ar.front[i].y) * ua; fb = ar.front[i].y + (ar.front[i + 1].y - ar.front[i].y) * ub;
    return A.y - fa >= 0.02 || B.y - fb >= 0.02;
}
// (for the tests) the wings of the abutments between s0 and s1 as they are drawn, piece by piece: where along the line, how far out from our track its two ends lie, how high the bank stands at each over the
// ground or the water before it, and whether it joins on to the concrete, itself or by the pieces between (0: it hangs alone). Six numbers each
int world_wings(const World& w, double s0, double s1, double* out, int cap) {
    static Vec<RoadCut> cuts; static Vec<AbutRow> rows; const RouteData& rd = *w.route; int n = 0;
    for (int i = (int)m_max(0.0, s0 / SECTION_LEN); i <= (int)(s1 / SECTION_LEN) && i < w.nsections; i++) {
        bool any = false; for (int k = 0; k < rd.nspans && k < 256; k++) for (int e = 0; e < 2; e++) any |= rd.spans[k].kind == SPAN_BRIDGE && (int)(ABUTS[k][e].face / SECTION_LEN) == i;
        if (!any) continue;
        StripNet net; cuts.n = 0; gather_cuts(w, i, cuts, true, false); strip_net(net, rd, i * SECTION_LEN, cuts, rows); net.release();
        for (int q = 0; q < rows.n; q++) {
            const AbutRow& ar = rows[q]; const Abut& ab = ABUTS[ar.span][ar.end]; double seat[2], end[2]; bool wall[2]; abut_ends(rd, ab, seat, end, wall);
            for (int sd = 0; sd < 2; sd++) {
                bool joined = true;
                for (int k = 0; k + 1 < ar.n; k++) {
                    const int c = sd ? k : ar.n - 2 - k; V3 A, B; double fa, fb;                                 // (outward from the tracks)
                    if (sd ? ar.lat[c + 1] <= end[1] : ar.lat[c] >= end[0]) continue;
                    if (!wing_piece(ar, end, c, sd, A, B, fa, fb)) { joined = false; continue; }
                    const float wa = m_min(ar.water[c], ar.water[c + 1]); if (wa < 1e29f) { fa = m_max(fa, (double)wa); fb = m_max(fb, (double)wa); }
                    if (n < cap) { double* o = out + n * 6; o[0] = ab.face; o[1] = sd ? m_max(ar.lat[c], end[1]) : ar.lat[c]; o[2] = sd ? ar.lat[c + 1] : m_min(ar.lat[c + 1], end[0]); o[3] = A.y - fa; o[4] = B.y - fb; o[5] = joined; n++; }
                }
            }
        }
    }
    return n;
}
// A timber trestle (line.h, LineData::trestle: the Ravenswood's over the North Branch, until 1981): a bent of piles under a cap about every 15 ft, square to the track, the outer piles on a batter and planks
// across them where they stand high; a stringer under each rail from cap to cap; the ties open on the stringers, a guard timber along their ends. Nothing stands above or beside the track. Of this one it is
// only written that it was of timber, low and "rather makeshift": its dimensions are ASSUMED, those of the common pile trestle of its time.
static const Col TRESTLE_WOOD = {74, 60, 47, 255};
const double TRESTLE_BAY = 4.6, TRESTLE_STRINGER = 0.42, TRESTLE_CAP = 0.34, TRESTLE_PILE = 0.15;
static void build_trestle(MeshBuilder& mb, const RouteData& rd, V3 anchor, double s0) {
    if (TRESTLE < 0) return;
    const RouteSpan& sp = rd.spans[TRESTLE]; if (sp.s1 <= s0 || sp.s0 > s0 + SECTION_LEN) return;
    const int n = (int)((sp.s1 - sp.s0) / TRESTLE_BAY + 0.5); const Col wood = TRESTLE_WOOD, dark = scale(wood, 0.82), pale = snowed(scale(wood, 1.15), 0.5);
    auto bent = [&](int k) { return sp.s0 + m_clamp((sp.s1 - sp.s0) * k / n, 0.25, sp.s1 - sp.s0 - 0.25); };
    for (int k = 0; k <= n; k++) {
        const double s = bent(k); if (s <= s0 || s > s0 + SECTION_LEN) continue;
        const Frame f = route_frame(rd, s); const double sb = route_southbound(rd, s), deck = -RAIL_H - TIE_H, seat = deck - TRESTLE_STRINGER, foot = seat - TRESTLE_CAP;
        auto at = [&](const Frame& g, double lat, double y) { return g.p + g.r * lat + V3{0, y, 0} - anchor; };
        if (k < n) {      // the stringers to the next bent, and the guard timbers
            const Frame g = route_frame(rd, bent(k + 1)); const double sb1 = route_southbound(rd, bent(k + 1));
            for (int tr = 0; tr < 2; tr++) for (int sd = -1; sd <= 1; sd += 2) {
                const double a = (tr ? sb : 0), b = (tr ? sb1 : 0);
                beam(mb, at(f, a + sd * 0.753, seat + TRESTLE_STRINGER / 2), at(g, b + sd * 0.753, seat + TRESTLE_STRINGER / 2), TRESTLE_STRINGER / 2, 0.20, dark);
                beam(mb, at(f, a + sd * 1.24, -RAIL_H + 0.07), at(g, b + sd * 1.24, -RAIL_H + 0.07), 0.07, 0.08, pale);
            }
        }
        beam(mb, at(f, sb - 1.95, foot + TRESTLE_CAP / 2), at(f, 1.95, foot + TRESTLE_CAP / 2), TRESTLE_CAP / 2, 0.17, wood);
        const double lat[7] = {sb - 1.55, sb - 0.5, sb + 0.55, sb / 2, -0.55, 0.5, 1.55}; double low = 1e9;
        for (int q = 0; q < 7 && k > 0 && k < n; q++) {                             // (none at either end: the bulkhead carries it there)
            const double y0 = strip_height(rd, s, lat[q]) - 1.5 - f.p.y, h = foot - y0, out = q == 0 ? -h / 7 : q == 6 ? h / 7 : 0; low = m_min(low, h);
            if (h > 0.2) beam(mb, at(f, lat[q] + out, y0), at(f, lat[q], foot), TRESTLE_PILE, TRESTLE_PILE, scale(wood, 0.90 + 0.16 * hash2(k, q + 5)));
        }
        if (low > 3.0 && low < 1e8)      // the sway braces, one each way across the bent's two faces
            for (int e = -1; e <= 1; e += 2) { const V3 o = f.t * (e * (TRESTLE_PILE + 0.05)); const double y1 = foot - 0.15, y0 = foot - low + 1.9; beam(mb, at(f, e > 0 ? lat[0] : lat[6], y1) + o, at(f, e > 0 ? lat[6] : lat[0], y0) + o, 0.12, 0.04, dark); }
    }
}
static void rail_abutments(MeshBuilder& mb, const RouteData& rd, V3 anchor, double /*s0*/) {
    const V3 up = {0, 1, 0};
    for (int q = 0; q < ABUT_ROWS.n; q++) {
        const AbutRow& ar = ABUT_ROWS[q]; const Abut& ab = ABUTS[ar.span][ar.end];
        const V3 along = normalize(ab.r + ab.t * ab.tan); V3 in = cross(up, along); if (dot(in, ab.t) * ab.dir < 0) in = in * -1.0;
        const V3 out = in * -1.0;                                                // toward the span
        const bool subway = ab.type == BRIDGE_SUBWAY; double seat[2], end[2]; bool wall[2]; abut_ends(rd, ab, seat, end, wall);
        auto rail = [&](double l) { return route_frame(rd, ab.face + ab.tan * m_clamp(l, ab.lo, ab.hi)).p.y; };
        // a point of the wall: l out from our track, o before its line (toward the span), at height y
        auto P = [&](double l, double o, double y) { V3 p = abut_point(ab, l) + out * o; p.y = y; return p - anchor; };
        double bot = 1e30;
        for (int i = 0; i < ar.n; i++) if (ar.src[i] != COL_GRID && ar.lat[i] > end[0] - 12 && ar.lat[i] < end[1] + 12) bot = m_min(bot, (double)ar.front[i].y);
        bot -= 2.5;
        const double pour = 0.96 + 0.07 * hash2(ar.span, 11 + ar.end);            // (each abutment's concrete weathered a little differently)
        const bool timber = ab.type == BRIDGE_TRESTLE;                            // (a trestle's: a bulkhead of planks)
        const Col conc = timber ? TRESTLE_WOOD : scale(CONCRETE, pour), cope = timber ? scale(TRESTLE_WOOD, 1.15) : scale(COPING, pour), concS = scale(conc, 0.96);
        const double yl = rail(seat[0]), yr = rail(seat[1]);
        const double drop = subway ? 1.95 : timber ? RAIL_H + TIE_H + TRESTLE_STRINGER + TRESTLE_CAP : ABUT_GIRDER;      // the seat, under the girders' ends (a subway's slab: under its soffit)
        // the breast wall, the seat on it, and the back wall behind the girders' ends up to the ballast
        face4(mb, P(seat[0], ABUT_SEAT, bot), P(seat[1], ABUT_SEAT, bot), P(seat[1], ABUT_SEAT, yr - drop), P(seat[0], ABUT_SEAT, yl - drop), out, conc);
        face4(mb, P(seat[0], ABUT_SEAT, yl - drop), P(seat[1], ABUT_SEAT, yr - drop), P(seat[1], 0, yr - drop), P(seat[0], 0, yl - drop), up, cope);
        face4(mb, P(seat[0], 0, yl - drop), P(seat[1], 0, yr - drop), P(seat[1], 0, yr - 0.23), P(seat[0], 0, yl - 0.23), out, concS);
        face4(mb, P(seat[0], 0, yl - 0.23), P(seat[1], 0, yr - 0.23), P(seat[1], -ABUT_BACK, yr - 0.23), P(seat[0], -ABUT_BACK, yl - 0.23), up, cope);
        face4(mb, P(seat[0], -ABUT_BACK, yl - 0.75), P(seat[1], -ABUT_BACK, yr - 0.75), P(seat[1], -ABUT_BACK, yr - 0.23), P(seat[0], -ABUT_BACK, yl - 0.23), in, concS);
        for (int sd = 0; sd < 2; sd++) {
            const double sg = sd ? 1 : -1, ls = seat[sd], le = end[sd], y = rail(ls);
            const V3 side = along * sg;                                           // outward along the wall
            if (subway || sg * (le - ls) < 0.05) {
                // no pier: the breast's own end, and the back wall's
                face4(mb, P(ls, 0, bot), P(ls, ABUT_SEAT, bot), P(ls, ABUT_SEAT, y - drop), P(ls, 0, y - drop), side, concS);
                if (!wall[sd]) face4(mb, P(ls, -ABUT_BACK, y - 2.6), P(ls, 0, y - 2.6), P(ls, 0, y - 0.23), P(ls, -ABUT_BACK, y - 0.23), side, concS);
            } else {
                // the pier at the seat's end: up to the top of the bank (or of the retaining wall's coping), a little forward of the breast
                const double top = y - (wall[sd] ? 0.02 : 0.25);
                face4(mb, P(ls, ABUT_PIER, bot), P(le, ABUT_PIER, bot), P(le, ABUT_PIER, top), P(ls, ABUT_PIER, top), out, conc);
                face4(mb, P(ls, ABUT_SEAT, bot), P(ls, ABUT_PIER, bot), P(ls, ABUT_PIER, y - drop), P(ls, ABUT_SEAT, y - drop), side * -1.0, concS);
                face4(mb, P(ls, -ABUT_BACK, y - drop), P(ls, ABUT_PIER, y - drop), P(ls, ABUT_PIER, top), P(ls, -ABUT_BACK, top), side * -1.0, concS);
                face4(mb, P(le, wall[sd] ? 0 : -ABUT_BACK, bot), P(le, ABUT_PIER, bot), P(le, ABUT_PIER, top), P(le, wall[sd] ? 0 : -ABUT_BACK, top), side, concS);
                face4(mb, P(ls, ABUT_PIER, top), P(le, ABUT_PIER, top), P(le, -ABUT_BACK, top), P(ls, -ABUT_BACK, top), up, cope);
                face4(mb, P(ls, -ABUT_BACK, y - 2.6), P(le, -ABUT_BACK, y - 2.6), P(le, -ABUT_BACK, top), P(ls, -ABUT_BACK, top), in, concS);
            }
        }
        // The wings: over every stretch of the wall's line where the bank stands above the street's ground and the
        // concrete across the tracks does not already close it. Their tops are the bank's own line, a coping's height
        // above it where the bank is half a metre high or more, down to the ground itself where it runs out.
        for (int i = 0; i + 1 < ar.n; i++) {
            for (int part = 0; part < 2; part++) {
                V3 A, B; double fa, fb; if (!wing_piece(ar, end, i, part, A, B, fa, fb)) continue;
                if (timber) {                                                         // (a trestle's: planks 3 m out from the bulkhead; beyond them the bank itself, steep down to the ground before it)
                    const double a0 = part ? m_max((double)ar.lat[i], end[1]) : ar.lat[i], b0 = part ? ar.lat[i + 1] : m_min((double)ar.lat[i + 1], end[0]);
                    const double u = m_clamp(((part ? end[1] + 3.0 : end[0] - 3.0) - a0) / m_max(b0 - a0, 1e-6), 0, 1), fm = fa + (fb - fa) * u; const V3 M = A + (B - A) * u;
                    if ((part ? 1 - u : u) > 1e-3) {
                        const V3 q0 = part ? M : A, q1 = part ? B : M; const double g0 = part ? fm : fa, g1 = part ? fb : fm;
                        face4(mb, V3{q0.x, g0 - 0.5, q0.z} - anchor, V3{q1.x, g1 - 0.5, q1.z} - anchor, q1 - anchor, q0 - anchor, out, scale(bankc(), 0.94));
                    }
                    if ((part ? u : 1 - u) < 1e-3) continue;
                    if (u > 1e-3 && u < 1 - 1e-3) {                                   // the wing's own end
                        auto E = [&](double off, double y) { V3 r = M + out * off; r.y = y; return r - anchor; }; const double top = M.y + 0.25 * m_clamp((M.y - fm) / 0.5, 0, 1);
                        face4(mb, E(ABUT_WING, fm - 2.0), E(-0.10, fm - 2.0), E(-0.10, top), E(ABUT_WING, top), along * (part ? 1.0 : -1.0), concS);
                    }
                    if (part) { B = M; fb = fm; } else { A = M; fa = fm; }
                }
                const double ha = A.y - fa, hb = B.y - fb;
                double ta = A.y + 0.25 * m_clamp(ha / 0.5, 0, 1), tb = B.y + 0.25 * m_clamp(hb / 0.5, 0, 1);
                const V3 o = out;                                                     // (one plane: the wall's own)
                auto W = [&](const V3& p, double off, double y) { V3 r = p + o * off; r.y = y; return r - anchor; };
                if (ha < 0.35 && hb < 0.35) {                                         // a step of a foot or so in the ground: no wall, a kerb's face
                    face4(mb, W(A, 0, fa - 0.3), W(B, 0, fb - 0.3), W(B, 0, B.y), W(A, 0, A.y), o, concS);
                    continue;
                }
                face4(mb, W(A, ABUT_WING, fa - 2.0), W(B, ABUT_WING, fb - 2.0), W(B, ABUT_WING, tb), W(A, ABUT_WING, ta), o, conc);
                face4(mb, W(A, ABUT_WING, ta), W(B, ABUT_WING, tb), W(B, -0.10, tb), W(A, -0.10, ta), up, cope);
                face4(mb, W(A, -0.10, A.y - 0.3), W(B, -0.10, B.y - 0.3), W(B, -0.10, tb), W(A, -0.10, ta), o * -1.0, concS);
            }
        }
    }
}
// The piers of a railway bridge. Over a street (found where the widest street passes under: abut_init) none stands in
// the roadway: a bent stands along each kerb where both abutments are 2.4 m or more behind the kerbs (the walks pass between),
// parallel to the street as the abutments are. On a plate-girder bridge it is of steel: a cross girder on columns with
// knee braces, as at Dodge Avenue (1925) and Ridge Avenue, Evanston (1930). A concrete subway of the track elevation
// has concrete bents, a row of square columns under a deep beam with haunches that read as arches (Jarvis, Loyola and
// Granville of 1914-22; Colfax Street of 1930), and one more down the middle of a roadway 11 m wide or more. Over
// water or nothing known, a concrete wall pier about every 24 m as before; over a railroad, one either side of its tracks. ASSUMED: every dimension.
static void bridge_piers(MeshBuilder& mb, const RouteData& rd, V3 anchor, double s0) {
    const V3 up = {0, 1, 0};
    const Col lsteel = rgb(0.16, 0.17, 0.18);
    for (int i = 0; i < rd.nspans && i < 256; i++) {
        const RouteSpan& sp = rd.spans[i];
        if (sp.kind != SPAN_BRIDGE || sp.s1 - sp.s0 > LONG_SPAN || i == TRESTLE) continue;
        const Abut& ab = ABUTS[i][0]; const Abut& ab1 = ABUTS[i][1];
        const double sk = m_sqrt(1 + ab.tan * ab.tan);
        double at[8]; int kind[8]; int n = 0;                                    // where each stands along our centre line; 0 a wall pier, 1 a kerb's bent, 2 the middle's
        if (ab.kerb > 0) {
            const double ka = ab.sx - (ab.kerb + 0.55) * sk, kb = ab.sx + (ab.kerb + 0.55) * sk;
            if (ka - sp.s0 >= 2.4 * sk && sp.s1 - kb >= 2.4 * sk) { at[n] = ka; kind[n++] = 1; at[n] = kb; kind[n++] = 1; }      // (a bent at both kerbs, or at neither)
            if (ab.type == BRIDGE_SUBWAY && ab.kerb >= 5.5) { at[n] = ab.sx; kind[n++] = 2; }
        } else if (ab.rw > 0) {                                                  // a railroad: a wall pier either side of its tracks, where the wall behind it is 2.4 m or more off
            const double ka = ab.sx - (ab.rw + 0.6) * sk, kb = ab.sx + (ab.rw + 0.6) * sk;
            if (ka - sp.s0 >= 2.4 * sk) { at[n] = ka; kind[n++] = 0; }
            if (sp.s1 - kb >= 2.4 * sk) { at[n] = kb; kind[n++] = 0; }
        } else {
            int m = (int)((sp.s1 - sp.s0) / 24) + 1;
            for (int k = 1; k < m; k++) { at[n] = sp.s0 + (sp.s1 - sp.s0) * k / m; kind[n++] = 0; }
        }
        for (int k = 0; k < n; k++) {
            double s = at[k];
            if (s <= s0 || s > s0 + SECTION_LEN) continue;
            if (AREAS && ev_no_pier(*AREAS, s)) continue;                         // a station house under the deck carries it (src/ev_stations.cpp)
            // the bent's own line, parallel to the abutments: l metres out from our track it stands at s + tan * l
            const double u = m_clamp((s - sp.s0) / m_max(1e-6, sp.s1 - sp.s0), 0, 1), tn = ab.tan + (ab1.tan - ab.tan) * u;
            Frame f = route_frame(rd, s);
            const V3 r = level(f.r), t = level(f.t), along = normalize(r + t * tn);
            const double left = route_left(rd, s), under = f.p.y - 2.0;
            auto at_l = [&](double l) { return f.p + r * l + t * (tn * l); };
            auto ground = [&](double l) { V3 p = at_l(l); double ps, pl; route_locate(rd, p.x, p.z, ps, pl); return strip_height(rd, ps, pl); };
            if (kind[k] == 0) {
                // a wall pier across under all the tracks
                double y1 = under, y0 = m_min(m_min(ground(left - 3.0), ground(3.0)), m_min(ground(left / 2), m_min(strip_height(rd, s, left - 8), strip_height(rd, s, 8)))) - 1.5;
                if (y0 > y1 - 0.5) y0 = y1 - 0.5;
                V3 a = at_l(left - 3.0) - anchor, b = at_l(3.0) - anchor, w = cross(up, along) * 0.6; a.y = b.y = 0;
                const Col conc = scale(CONCRETE, 0.97);
                V3 lo = {0, y0 - anchor.y, 0}, hi = {0, y1 - anchor.y, 0};
                face4(mb, a - w + lo, b - w + lo, b - w + hi, a - w + hi, w * -1.0, conc); face4(mb, a + w + lo, b + w + lo, b + w + hi, a + w + hi, w, conc);
                face4(mb, a - w + lo, a + w + lo, a + w + hi, a - w + hi, along * -1.0, scale(conc, 0.94)); face4(mb, b - w + lo, b + w + lo, b + w + hi, b - w + hi, along, scale(conc, 0.94));
                continue;
            }
            if (ab.type == BRIDGE_SUBWAY) {
                // a concrete bent: square columns about 3.4 m apart under a beam 0.75 m deep, a haunch each side of each column
                const double l0 = form_l(rd, s) - WALL_OUT + 0.45, l1 = FORM_R + WALL_OUT - 0.45, cw = 0.36, beamTop = under + 0.05, beamBot = under - 0.75;
                const int nc = (int)m_max(2.0, (double)((int)((l1 - l0) / 3.4 + 0.5) + 1));
                const Col conc = scale(CONCRETE, 1.0), concS = scale(CONCRETE, 0.93), dark = scale(CONCRETE, 0.62);
                const V3 w = cross(up, along) * cw;
                auto Q = [&](double l, double y) { V3 p = at_l(l) - anchor; p.y = y - anchor.y; return p; };
                face4(mb, Q(l0 - cw, beamBot) - w, Q(l1 + cw, beamBot) - w, Q(l1 + cw, beamTop) - w, Q(l0 - cw, beamTop) - w, w * -1.0, conc);
                face4(mb, Q(l0 - cw, beamBot) + w, Q(l1 + cw, beamBot) + w, Q(l1 + cw, beamTop) + w, Q(l0 - cw, beamTop) + w, w, conc);
                face4(mb, Q(l0 - cw, beamBot) - w, Q(l1 + cw, beamBot) - w, Q(l1 + cw, beamBot) + w, Q(l0 - cw, beamBot) + w, up * -1.0, dark);
                face4(mb, Q(l0 - cw, beamBot) - w, Q(l0 - cw, beamBot) + w, Q(l0 - cw, beamTop) + w, Q(l0 - cw, beamTop) - w, along * -1.0, concS);
                face4(mb, Q(l1 + cw, beamBot) - w, Q(l1 + cw, beamBot) + w, Q(l1 + cw, beamTop) + w, Q(l1 + cw, beamTop) - w, along, concS);
                for (int c = 0; c < nc; c++) {
                    const double l = l0 + (l1 - l0) * c / (nc - 1), y0 = ground(l) - 0.6;
                    if (beamBot - y0 < 0.6) continue;
                    face4(mb, Q(l - cw, y0) - w, Q(l + cw, y0) - w, Q(l + cw, beamBot) - w, Q(l - cw, beamBot) - w, w * -1.0, conc);
                    face4(mb, Q(l - cw, y0) + w, Q(l + cw, y0) + w, Q(l + cw, beamBot) + w, Q(l - cw, beamBot) + w, w, conc);
                    face4(mb, Q(l - cw, y0) - w, Q(l - cw, y0) + w, Q(l - cw, beamBot) + w, Q(l - cw, beamBot) - w, along * -1.0, concS);
                    face4(mb, Q(l + cw, y0) - w, Q(l + cw, y0) + w, Q(l + cw, beamBot) + w, Q(l + cw, beamBot) - w, along, concS);
                    for (int hs = -1; hs <= 1; hs += 2) {                         // the haunches, on both faces of the bent
                        if ((c == 0 && hs < 0) || (c == nc - 1 && hs > 0)) continue;
                        for (int fc = -1; fc <= 1; fc += 2)
                            face3(mb, Q(l + hs * cw, beamBot - 0.9) + w * (double)fc, Q(l + hs * cw, beamBot) + w * (double)fc, Q(l + hs * (cw + 0.9), beamBot) + w * (double)fc, w * (double)fc, conc);
                    }
                }
                continue;
            }
            // a steel bent: a cross girder under the girders' feet on two columns (three under four tracks), knee-braced
            const double bl = left - 2.4, br = 2.4;
            const int nc = 2 + (int)(-left / 7.5);
            V3 a = at_l(bl) - anchor, b = at_l(br) - anchor; a.y = b.y = under - 0.45 - anchor.y;
            beam(mb, a, b, 0.42, 0.21, lsteel);
            for (int c = 0; c < nc; c++) {
                const double l = br - 0.5 + (bl - br + 1.0) * c / (nc - 1), g = ground(l) - 0.6;
                if (under - 0.87 - g < 0.5) continue;
                V3 base = at_l(l) - anchor; base.y = g - anchor.y;
                post(mb, base, under - 0.87 - g, 0.19, lsteel);
                for (int sd = -1; sd <= 1; sd += 2) {
                    if ((c == 0 && sd > 0) || (c == nc - 1 && sd < 0)) continue;
                    V3 k0 = base + along * (sd * 0.19), k1 = base + along * (sd * 1.3); k0.y = under - 2.2 - anchor.y; k1.y = under - 0.9 - anchor.y;
                    beam(mb, k0, k1, 0.08, 0.07, lsteel);
                }
            }
        }
    }
}
// The deck of a concrete subway of the track elevation: a slab from abutment to abutment over the piers, its soffit
// 1.95 m under the rails, and along each edge the fascia, a concrete girder in the plane of the retaining wall whose
// top is the wall's own coping at the level of the tracks, with no railing on it (the photographs of Jarvis, Granville,
// Loyola and Berwyn at chicago-l.org show the wall's line carried straight across each street so). ASSUMED: depths.
const double PAIRS_APART = 20.3, SLAB_FILL = 0.62;         // wider from fascia to fascia than four tracks side by side; the gravel between the pairs, under the rail head
static void subway_decks(MeshBuilder& mb, const RouteData& rd, V3 anchor, double s0) {
    const V3 up = {0, 1, 0};
    for (int i = 0; i < rd.nspans && i < 256; i++) {
        const RouteSpan& sp = rd.spans[i];
        if (sp.kind != SPAN_BRIDGE || ABUTS[i][0].type != BRIDGE_SUBWAY) continue;
        if (sp.s0 < s0 || sp.s0 >= s0 + SECTION_LEN) continue;                    // (drawn whole, with the section its near end is in)
        const int M = (int)m_max(2.0, (double)((int)((sp.s1 - sp.s0) / 6.0) + 1));
        const double pour = 0.96 + 0.07 * hash2(i, 11);
        const Col conc = scale(CONCRETE, pour), cope = scale(COPING, pour), soffit = scale(CONCRETE, 0.55 * pour), concS = scale(conc, 0.95);
        // a point of the deck: the share u of the way from the near abutment's line to the far one's, l metres out from our track
        auto at = [&](int m, double l, double y) {
            double u = (double)m / M, sa = sweep_cross(rd, i, 0, l), sb = sweep_cross(rd, i, 1, l), s = sa + (sb - sa) * u;
            Frame f = route_frame(rd, s); V3 p = f.p + f.r * l; p.y = f.p.y + y; return p - anchor;
        };
        for (int m = 0; m < M; m++) {
            const double sm = sp.s0 + (sp.s1 - sp.s0) * (m + 0.5) / M;
            const double la = form_l(rd, sm) - WALL_OUT, lb = FORM_R + WALL_OUT;
            Frame f = route_frame(rd, sm); const V3 r = level(f.r);
            face4(mb, at(m, la, -1.95), at(m, lb, -1.95), at(m + 1, lb, -1.95), at(m + 1, la, -1.95), up * -1.0, soffit);
            // Where the two pairs of tracks stand apart the slab goes on between their decks with the fill's gravel on it, a little under their tops (0.3.47: nothing was drawn there, and one looked down on
            // the back of the soffit, a black pit across every street of the four-track embankment)
            if (lb - la > PAIRS_APART) {
                Col ia, oa, ib, ob; fill_top_colours(sp.s0 + (sp.s1 - sp.s0) * m / M, 1, ia, oa); fill_top_colours(sp.s0 + (sp.s1 - sp.s0) * (m + 1) / M, 1, ib, ob);
                top4(mb, at(m, la + 0.5, -SLAB_FILL), at(m + 1, la + 0.5, -SLAB_FILL), at(m + 1, lb - 0.5, -SLAB_FILL), at(m, lb - 0.5, -SLAB_FILL), oa, ob, ob, oa);
            }
            for (int sd = -1; sd <= 1; sd += 2) {
                const double l = sd > 0 ? lb : la, li = l - sd * 0.5; const V3 o = r * (double)sd;
                face4(mb, at(m, l, -2.35), at(m + 1, l, -2.35), at(m + 1, l, -0.02), at(m, l, -0.02), o, conc);                 // the fascia's outer face
                face4(mb, at(m, l, -0.02), at(m + 1, l, -0.02), at(m + 1, li, -0.02), at(m, li, -0.02), up, cope);              // its top, the coping
                face4(mb, at(m, li, -0.60), at(m + 1, li, -0.60), at(m + 1, li, -0.02), at(m, li, -0.02), o * -1.0, concS);     // its inner face, down to the ballast
                face4(mb, at(m, l, -2.35), at(m + 1, l, -2.35), at(m + 1, li, -2.35), at(m, li, -2.35), up * -1.0, soffit);     // its underside
                face4(mb, at(m, li, -2.35), at(m + 1, li, -2.35), at(m + 1, li, -1.95), at(m, li, -1.95), o * -1.0, soffit);    // and its inner face below the slab
                // the slab's top between the fascia and the outer track's deck: ballast, level with the fill's top behind the walls (retaining_walls)
                const double lt = l - sd * WALL_FILL_IN, sa = sp.s0 + (sp.s1 - sp.s0) * m / M, sb = sp.s0 + (sp.s1 - sp.s0) * (m + 1) / M;
                Col ia, oa, ib, ob; fill_top_colours(sa, sd, ia, oa); fill_top_colours(sb, sd, ib, ob);
                top4(mb, at(m, li, -WALL_FILL), at(m + 1, li, -WALL_FILL), at(m + 1, lt, -WALL_FILL), at(m, lt, -WALL_FILL), oa, ob, ib, ia);
            }
        }
    }
}
// What carries a street over another railroad or over water (landings, above): an abutment at each end of the deck, its wings
// closing the fill's end down to the ground or the water, and bents of columns under a cap between them, each where it stands
// clear of every track and out of the water.
// ASSUMED in form: plain concrete, as the viaducts of the track elevations and the lake front were built from 1910 to 1930.
static void bridge_works(MeshBuilder& mb, const World& w, int idx, V3 anchor) {
    const SceneData& sc = *w.scene; const RouteData& rd = *w.route; const V3 up = {0, 1, 0};
    if (idx >= sc.nsec) return;
    static Vec<V3> pts, seg; static Vec<double> drop;
    for (int r = sc.roadSec[idx]; r < sc.roadSec[idx + 1]; r++) {
        const SceneRoad& road = sc.roads[r]; bool bridge = false, over = false;
        if (!(road.flags & ROAD_BRIDGE) || road.kind > 3 || road.n < 2 || (rails_under(w, road) < -1e8 && !over_water(w, road))) continue;
        if (!road_points(w, road, pts, drop, bridge, over) || !bridge || over || pts.n < 2) continue;      // (over: a bridge over our own line, street_abutments)
        const double hw = road.width / 2, pour = 0.96 + 0.07 * hash2(r, 29); const Col conc = scale(CONCRETE, pour), under = scale(conc, 0.55), side = scale(conc, 0.92);
        double L = 0, x0 = 1e9, x1 = -1e9, z0 = 1e9, z1 = -1e9;
        for (int i = 0; i < pts.n; i++) { if (i) L += m_sqrt((pts[i].x - pts[i - 1].x) * (pts[i].x - pts[i - 1].x) + (pts[i].z - pts[i - 1].z) * (pts[i].z - pts[i - 1].z)); x0 = m_min(x0, pts[i].x); x1 = m_max(x1, pts[i].x); z0 = m_min(z0, pts[i].z); z1 = m_max(z1, pts[i].z); }
        seg.n = 0;                                                    // the tracks about it
        for (int k = 0; k < NBRANCH_RAILS; k++) {
            const SceneRail& p = BRANCH_RAILS[k];
            if (p.x < x0 - 60 || p.x > x1 + 60 || p.z < z0 - 60 || p.z > z1 + 60 || p.next < 0) continue;
            seg.push(V3{p.x, 0, p.z}); seg.push(V3{BRANCH_RAILS[p.next].x, 0, BRANCH_RAILS[p.next].z});
        }
        auto clear = [&](V3 c) {                                      // how far from the nearest track's middle
            double d = 1e9;
            for (int k = 0; k + 1 < seg.n; k += 2) {
                const V3 a = seg[k], b = seg[k + 1]; const double dx = b.x - a.x, dz = b.z - a.z, l2 = dx * dx + dz * dz, t = l2 > 1e-9 ? m_clamp(((c.x - a.x) * dx + (c.z - a.z) * dz) / l2, 0, 1) : 0;
                d = m_min(d, (a.x + dx * t - c.x) * (a.x + dx * t - c.x) + (a.z + dz * t - c.z) * (a.z + dz * t - c.z));
            }
            return m_sqrt(d);
        };
        auto at = [&](double s, V3& t) {                              // the deck's middle, s from its first end, and the way along
            double run = 0;
            for (int i = 0; i + 1 < pts.n; i++) {
                const V3 d = pts[i + 1] - pts[i]; const double l = m_sqrt(d.x * d.x + d.z * d.z);
                if (run + l >= s || i + 2 == pts.n) { t = normalize(V3{d.x, 0, d.z}); return pts[i] + d * (l > 1e-6 ? m_clamp((s - run) / l, 0, 1) : 0); }
                run += l;
            }
            return pts[0];
        };
        auto box = [&](V3 c, V3 t, double along, double across, double y0, double y1, Col col) {
            const V3 rt = normalize(cross(t, up)), a = t * (along / 2), b = rt * (across / 2), o = c - anchor;
            auto P = [&](double i, double j, double y) { V3 q = o + a * i + b * j; q.y = y - anchor.y; return q; };
            face4(mb, P(-1, -1, y0), P(-1, 1, y0), P(-1, 1, y1), P(-1, -1, y1), t * -1.0, scale(col, 0.92)); face4(mb, P(1, -1, y0), P(1, 1, y0), P(1, 1, y1), P(1, -1, y1), t, scale(col, 0.92));
            face4(mb, P(-1, -1, y0), P(1, -1, y0), P(1, -1, y1), P(-1, -1, y1), rt * -1.0, col); face4(mb, P(-1, 1, y0), P(1, 1, y0), P(1, 1, y1), P(-1, 1, y1), rt, col);
            face4(mb, P(-1, -1, y0), P(1, -1, y0), P(1, 1, y0), P(-1, 1, y0), up * -1.0, scale(col, 0.6));
        };
        const double DK = 0.9;                                        // the deck's depth, as its sides are drawn (road_points: drop)
        for (int i = 0; i + 1 < pts.n; i++) {                         // its underside
            const V3 rt = normalize(cross(V3{pts[i + 1].x - pts[i].x, 0, pts[i + 1].z - pts[i].z}, up)) * hw, dn = {0, -DK + 0.02, 0};
            face4(mb, pts[i] - rt + dn - anchor, pts[i + 1] - rt + dn - anchor, pts[i + 1] + rt + dn - anchor, pts[i] + rt + dn - anchor, up * -1.0, under);
        }
        for (int e = 0; e < 2; e++) {
            V3 t; const V3 E = at(e ? L : 0, t); const V3 in = e ? t * -1.0 : t, rt = normalize(cross(t, up)); const double top = E.y + 0.1, hwf = hw + X_WALKS; double low = 1e9;
            for (int k = -4; k <= 4; k++) { const double gx = E.x + rt.x * (hwf + 6) * k / 4, gz = E.z + rt.z * (hwf + 6) * k / 4; low = m_min(low, world_ground(rd, gx, gz) - water_drop(rd, gx, gz)); }      // (by the water the ground is drawn lower)
            if (low > E.y - DK - 0.3) continue;                       // (the deck ends on the land)
            const double foot = low - 0.8, out = 1.5 * (top - foot); const V3 F = E + in * 0.06 - anchor;
            auto P = [&](double x, double y) { V3 q = F + rt * x; q.y = y - anchor.y; return q; };
            face4(mb, P(-hwf, top), P(hwf, top), P(hwf + out, foot), P(-hwf - out, foot), in, conc);
            box(E + in * 0.45, t, 0.9, hw * 2, foot, E.y - DK, side);      // the seat the deck lies on
        }
        const int nb = (int)(L / 13.0); const int nc = road.width > 9 ? 3 : 2;
        for (int b = 1; b < nb; b++)
            for (int k = 0; k < 11; k++) {                            // each bent where it was to stand, or as near as it is clear
                const double s = L * b / nb + ((k + 1) / 2) * (k & 1 ? 1.0 : -1.0); if (s < 5 || s > L - 5) continue;
                V3 t; const V3 c = at(s, t), rt = normalize(cross(t, up)); bool ok = true;
                for (int j = 0; j < nc && ok; j++) { const V3 q = c + rt * ((hw - 0.6) * (nc == 1 ? 0 : 2.0 * j / (nc - 1) - 1)); ok = clear(q) > 2.5 && !in_water(q.x, q.z); }
                if (!ok) continue;
                box(c, t, 1.0, hw * 2 - 0.3, c.y - DK - 0.75, c.y - DK, conc);
                for (int j = 0; j < nc; j++) { const V3 q = c + rt * ((hw - 0.6) * (2.0 * j / (nc - 1) - 1)); const double g = world_ground(rd, q.x, q.z); if (g < c.y - DK - 0.75) box(q, t, 0.8, 0.8, g - 0.8, c.y - DK - 0.75, side); }
                break;
            }
    }
}
// A street over the railway. Where it comes on fill: at each edge of the tracks a closed abutment, one wall parallel to
// the track across the whole section of the fill, vertical: the breast under the deck's end with the seat on it, a post
// at each corner of the deck standing up past the parapet, and beyond the posts the wings in line with the breast, their
// tops falling with the fill's own banks (which ribbon cut on this wall's face: RIBBON_CUTS) down into the ground.
// Where the line lies in a cut: no wall; a concrete bent at each edge of the tracks, two columns under a beam, and the
// deck carried on over the cut's slopes to its rim (see OverGeo). A long deck over many tracks has a bent wherever 12 m
// pass without a track. ASSUMED: all dimensions; that the bridges not photographed were built like those that were.
static void street_abutments(MeshBuilder& mb, const World& w, int idx, V3 anchor) {
    const RouteData& rd = *w.route; const SceneData& sc = *w.scene;
    const V3 up = {0, 1, 0};
    static Vec<V3> pts; static Vec<double> drop;
    for (int o = 0; o < sc.novers && o < MAX_OVERS; o++) {
        const SceneOver& ov = sc.overs[o];
        if ((int)(ov.s / SECTION_LEN) != idx) continue;
        const OverGeo& g = over_geo(w, o);
        if (m_abs(dot(g.u, g.r)) < 0.3) continue;                                // a street almost along the track has no such bridge
        const double pour = 0.96 + 0.07 * hash2(o, 23);
        const Col conc = scale(CONCRETE, pour), cope = scale(COPING, pour), concS = scale(conc, 0.95), dark = scale(conc, 0.6);
        double width = 9;                                                        // of the street here, kerb to kerb
        for (int k = idx - 1; k <= idx + 1; k++) {
            if (k < 0 || k >= sc.nsec) continue;
            for (int r = sc.roadSec[k]; r < sc.roadSec[k + 1]; r++) {
                const SceneRoad& road = sc.roads[r]; const float* q = sc.rpts + road.first * 2;
                if (road.kind > 3) continue;
                for (int j = 0; j + 1 < road.n; j++) {                                // (by its pieces: a straight street's points lie far apart)
                    const double ax = q[j * 2], az = q[j * 2 + 1], dx = q[j * 2 + 2] - ax, dz = q[j * 2 + 3] - az, l2 = dx * dx + dz * dz;
                    const double tt = l2 > 1e-9 ? m_clamp(((g.c.x - ax) * dx + (g.c.z - az) * dz) / l2, 0, 1) : 0, ex = ax + dx * tt - g.c.x, ez = az + dz * tt - g.c.z;
                    if (ex * ex + ez * ez < 15 * 15) width = m_max(width, (double)road.width);
                }
            }
        }
        const double full = width + 3.6, halfT = (full / 2) / m_abs(g.ur);       // with its walks; and half of that measured along the track
        // a bent under the deck, parallel to the track, where the street's middle is t along it from our line
        auto bent = [&](double t) {
            V3 c = g.c + g.u * t;
            const double top = g.deck + 0.13 - 0.9, cw = 0.38;
            auto Q = [&](double a, double b, double y) { V3 q = c + g.t * a + g.r * b; q.y = y; return q - anchor; };
            face4(mb, Q(-halfT, -cw, top - 0.75), Q(halfT, -cw, top - 0.75), Q(halfT, -cw, top), Q(-halfT, -cw, top), g.r * -1.0, conc);
            face4(mb, Q(-halfT, cw, top - 0.75), Q(halfT, cw, top - 0.75), Q(halfT, cw, top), Q(-halfT, cw, top), g.r, conc);
            face4(mb, Q(-halfT, -cw, top - 0.75), Q(halfT, -cw, top - 0.75), Q(halfT, cw, top - 0.75), Q(-halfT, cw, top - 0.75), up * -1.0, dark);
            face4(mb, Q(-halfT, -cw, top - 0.75), Q(-halfT, cw, top - 0.75), Q(-halfT, cw, top), Q(-halfT, -cw, top), g.t * -1.0, concS);
            face4(mb, Q(halfT, -cw, top - 0.75), Q(halfT, cw, top - 0.75), Q(halfT, cw, top), Q(halfT, -cw, top), g.t, concS);
            for (int sd = -1; sd <= 1; sd += 2) {
                const double a = sd * (halfT - 1.3); V3 foot = c + g.t * a;
                const double y0 = over_ground(w, foot.x, foot.z) - 0.6;
                if (top - 0.75 - y0 < 0.5) continue;
                face4(mb, Q(a - cw, -cw, y0), Q(a + cw, -cw, y0), Q(a + cw, -cw, top - 0.75), Q(a - cw, -cw, top - 0.75), g.r * -1.0, conc);
                face4(mb, Q(a - cw, cw, y0), Q(a + cw, cw, y0), Q(a + cw, cw, top - 0.75), Q(a - cw, cw, top - 0.75), g.r, conc);
                face4(mb, Q(a - cw, -cw, y0), Q(a - cw, cw, y0), Q(a - cw, cw, top - 0.75), Q(a - cw, -cw, top - 0.75), g.t * -1.0, concS);
                face4(mb, Q(a + cw, -cw, y0), Q(a + cw, cw, y0), Q(a + cw, cw, top - 0.75), Q(a + cw, -cw, top - 0.75), g.t, concS);
                for (int hs = -1; hs <= 1; hs += 2) for (int fc = -1; fc <= 1; fc += 2)                    // the haunches under the beam
                    face3(mb, Q(a + hs * cw, fc * cw, top - 1.55), Q(a + hs * cw, fc * cw, top - 0.75), Q(a + hs * (cw + 0.8), fc * cw, top - 0.75), g.r * (double)fc, conc);
            }
        };
        // no bent within 2.9 m of a track's middle (ours, the route's others, the side tracks beside them)
        auto clear = [&](double t) {
            for (int k = -2; k <= 2; k++) { V3 q = g.c + g.u * t + g.t * (halfT * k / 2.0); q.y = route_frame(rd, ov.s).p.y; if (track_clear(rd, q.x, q.z) < 2.9 || track_within(q, 2.9, -1, false, 3.0)) return false; }
            return true;
        };
        for (int e = 0; e < 2; e++) {
            if (!g.cut[e]) continue;
            const double sg = e ? 1 : -1, len = m_abs(g.tEnd[e] - g.tAb[e]); const int nb = (int)(len / 12.5);      // (and along a long end span over the cut's slope)
            if (len >= 4.5 && clear(g.tAb[e])) bent(g.tAb[e]);                    // (no bent a step before the deck's end: the rim, or the wall there, carries it)
            for (int k = 1; k <= nb; k++) { double tb = g.tAb[e] + sg * len * k / (nb + 1); if (clear(tb)) bent(tb); }
        }
        for (double t = g.tAb[0] + 12, last = g.tAb[0]; t < g.tAb[1] - 5.9; t += 1.0) if (t - last >= 12 && clear(t)) { bent(t); last = t; }
        // the closed abutments: the fill's banks as ribbon lays them, cut on each wall's face
        for (int e = 0; e < 2; e++) {
            const V3 C = g.c + g.u * g.tEnd[e], nIn = g.r * (dot(g.u * g.tEnd[e], g.r) > 0 ? 1.0 : -1.0), outv = nIn * -1.0;
            static Vec<BankCut> cuts; static Vec<int> cutRoad; cuts.n = 0; cutRoad.n = 0;
            double roadY = g.deck; V3 X = C; const V3 dRoad = g.u * (e ? 1.0 : -1.0); bool have = false;
            for (int k = idx - 1; k <= idx + 1; k++) {
                if (k < 0 || k >= sc.nsec) continue;
                for (int r = sc.roadSec[k]; r < sc.roadSec[k + 1]; r++) {
                    const SceneRoad& road = sc.roads[r]; const float* q = sc.rpts + road.first * 2;
                    if (road.kind > 3) continue;
                    bool near = false;                                            // (by its pieces, not its points: a straight street's points lie far apart)
                    for (int j = 0; j + 1 < road.n && !near; j++) {
                        const double ax = q[j * 2], az = q[j * 2 + 1], dx = q[j * 2 + 2] - ax, dz = q[j * 2 + 3] - az, l2 = dx * dx + dz * dz;
                        const double tt = l2 > 1e-9 ? m_clamp(((C.x - ax) * dx + (C.z - az) * dz) / l2, 0, 1) : 0, ex = ax + dx * tt - C.x, ez = az + dz * tt - C.z;
                        near = ex * ex + ez * ez < 60.0 * 60.0;
                    }
                    bool bridge, over;
                    if (!near || !road_points(w, road, pts, drop, bridge, over) || !over) continue;
                    MeshBuilder dry;                                              // (laid for its notes only: the same banks build_roads lays)
                    ribbon_clips(w, pts.d, pts.n);
                    deck_joints(w, k, r, RIBBON_ENDS);                            // (its ends as build_roads lays them)
                    ribbon(dry, pts.d, pts.n, road.width + 3.6, road.kind <= 1 ? 0.15 : 0.13, Col{}, anchor, drop.d, true, Col{});
                    RIBBON_ENDS[0] = RIBBON_ENDS[1] = V3{0, 0, 0};
                    dry.v.release(); dry.io.release(); dry.ib.release();
                    for (int x = 0; x < RIBBON_CUTS.n; x++) if (RIBBON_CUTS[x].id == o * 2 + e) { cuts.push(RIBBON_CUTS[x]); cutRoad.push(r); }
                    for (int j = 0; j < pts.n; j++) {
                        double tj = over_t(g, pts[j]);
                        if (m_abs(tj - g.tEnd[e]) < 0.06 && m_abs((pts[j].x - g.c.x) * g.u.z - (pts[j].z - g.c.z) * g.u.x) < OVER_ACROSS) { roadY = pts[j].y + (road.kind <= 1 ? 0.15 : 0.13); X = pts[j]; have = true; }
                    }
                }
            }
            RIBBON_CLIP.n = 0; RIBBON_CUTS.n = 0;
            if (!have) continue;
            // along the wall: q metres along the track from C; o metres before the wall's line (toward the track)
            auto Q = [&](double q, double oo, double y) { V3 p = C + g.t * q + outv * oo; p.y = y; return p - anchor; };
            auto along = [&](V3 p) { return (p.x - C.x) * g.t.x + (p.z - C.z) * g.t.z; };
            // where each bank's top and foot meet the wall (the highest and the lowest noted), by the street's side
            bool has[2] = {false, false}; V3 hi[2] = {X, X}, lo[2] = {X, X};
            for (int x = 0; x < cuts.n; x++) {
                const BankCut& bc = cuts[x];
                if (!has[bc.side] || bc.hi.y > hi[bc.side].y) hi[bc.side] = bc.hi;
                if (!has[bc.side] || bc.lo.y < lo[bc.side].y) lo[bc.side] = bc.lo;
                has[bc.side] = true;
            }
            // (Where two streets meet on the bridge and one of them slants through it, the banks of both end on this wall, far apart along the
            // track: Howell Avenue's west bank 60 m north of Rawson Avenue's south one. The wall runs from the first bank's top to the last's, and
            // each wing follows its own bank down.)
            bool several = false; for (int x = 1; x < cuts.n && g.slant; x++) if (cutRoad[x] != cutRoad[0]) several = true;
            if (several) {
                double first = 1e30, last = -1e30;
                for (int x = 0; x < cuts.n; x++) {
                    V3 h = cuts[x].hi, l = cuts[x].lo;
                    for (int y = 0; y < cuts.n; y++) if (cutRoad[y] == cutRoad[x] && cuts[y].side == cuts[x].side) { if (cuts[y].hi.y > h.y) h = cuts[y].hi; if (cuts[y].lo.y < l.y) l = cuts[y].lo; }
                    const double q = along(h);
                    if (q < first) { first = q; hi[0] = h; lo[0] = l; }
                    if (q > last) { last = q; hi[1] = h; lo[1] = l; }
                }
                has[0] = has[1] = true;
            }
            // the deck's two corners on the wall: where the street's edges meet it (the banks' tops; or, with no bank, by the street's own line)
            const double ctn = dot(dRoad, g.t) / m_max(0.3, m_abs(dot(dRoad, g.r)));      // (how much further along the track for each metre across it)
            const V3 rv = normalize(cross(dRoad, up));
            double qc[2];
            for (int sd = 0; sd < 2; sd++) {
                if (has[sd]) { qc[sd] = along(hi[sd]); continue; }
                V3 eg = X + rv * ((sd ? 1.0 : -1.0) * full / 2); double back = (eg.x - C.x) * nIn.x + (eg.z - C.z) * nIn.z;
                qc[sd] = along(eg) - back * ctn * (dot(dRoad, nIn) > 0 ? 1.0 : -1.0);
            }
            const double qa = m_min(qc[0], qc[1]), qb = m_max(qc[0], qc[1]);
            const double seatY = roadY - 0.92;
            double bot = 1e30, front = 1e30;
            for (int k = 0; k <= 8; k++) { V3 q = C + g.t * (qa - 12 + (qb - qa + 24) * k / 8.0) + outv * 1.2; bot = m_min(bot, over_ground(w, q.x, q.z)); }
            for (int k = 0; k <= 4; k++) { V3 q = C + g.t * (qa + (qb - qa) * k / 4.0) + outv * 1.2; front = m_min(front, over_ground(w, q.x, q.z)); }
            if (seatY - front < 0.35) continue;                                   // (at a cut's rim the ground itself carries the deck's end)
            bot -= 2.5;
            const double SEAT = 0.55, POST = 0.72, WING = 0.42, BACK = 0.30;
            // the breast and its seat
            face4(mb, Q(qa, SEAT, bot), Q(qb, SEAT, bot), Q(qb, SEAT, seatY), Q(qa, SEAT, seatY), outv, conc);
            face4(mb, Q(qa, SEAT, seatY), Q(qb, SEAT, seatY), Q(qb, -BACK, seatY), Q(qa, -BACK, seatY), up, cope);
            // the deck's soffit carried to the wall (the deck's own ends square to the street)
            if (!several) { const double back = halfT * m_abs(ctn) * 2 + 1;      // (a slanting street's deck is cut on the wall itself, its own soffit with it)
              face4(mb, Q(qa, 0, seatY + 0.016), Q(qb, 0, seatY + 0.016), Q(qb, -back, seatY + 0.016), Q(qa, -back, seatY + 0.016), up * -1.0, dark); }
            for (int sd = 0; sd < 2; sd++) {
                const double sg = qc[sd] <= qc[1 - sd] ? -1 : 1, q0 = qc[sd], q1 = q0 + sg * 0.9, top = roadY + 1.15;
                // the post at the deck's corner
                face4(mb, Q(q0 - sg * 0.1, POST, bot), Q(q1, POST, bot), Q(q1, POST, top), Q(q0 - sg * 0.1, POST, top), outv, conc);
                face4(mb, Q(q0 - sg * 0.1, POST, bot), Q(q0 - sg * 0.1, -BACK, bot), Q(q0 - sg * 0.1, -BACK, top), Q(q0 - sg * 0.1, POST, top), g.t * -sg, concS);
                face4(mb, Q(q1, POST, bot), Q(q1, -BACK, bot), Q(q1, -BACK, top), Q(q1, POST, top), g.t * sg, concS);
                face4(mb, Q(q0 - sg * 0.1, -BACK, roadY - 1.0), Q(q1, -BACK, roadY - 1.0), Q(q1, -BACK, top), Q(q0 - sg * 0.1, -BACK, top), nIn, concS);
                face4(mb, Q(q0 - sg * 0.1, POST, top), Q(q1, POST, top), Q(q1, -BACK, top), Q(q0 - sg * 0.1, -BACK, top), up, cope);
                if (!has[sd]) continue;
                // the wing: from the post out along the bank's own line, a coping's height above it, into the ground
                const double qf = along(lo[sd]), yh = hi[sd].y, yl = lo[sd].y;
                if (m_abs(qf - q0) < 1.0 || (qf - q1) * sg <= 0) continue;
                const double u1 = m_clamp((q1 - q0) / (qf - q0), 0, 1), y1 = yh + (yl - yh) * u1;
                double gf = 1e30; for (int k = 0; k <= 4; k++) { V3 q = C + g.t * (q1 + (qf - q1) * k / 4.0) + outv * 1.0; gf = m_min(gf, over_ground(w, q.x, q.z)); }
                const double wb = m_min(bot, gf - 2.5);
                face4(mb, Q(q1, WING, wb), Q(qf, WING, wb), Q(qf, WING, yl + 0.25), Q(q1, WING, y1 + 0.25), outv, conc);
                face4(mb, Q(q1, WING, y1 + 0.25), Q(qf, WING, yl + 0.25), Q(qf, -BACK, yl + 0.25), Q(q1, -BACK, y1 + 0.25), up, cope);
                face4(mb, Q(q1, -BACK, y1 - 0.3), Q(qf, -BACK, yl - 0.3), Q(qf, -BACK, yl + 0.25), Q(q1, -BACK, y1 + 0.25), nIn, concS);
                face4(mb, Q(qf, WING, wb), Q(qf, -BACK, wb), Q(qf, -BACK, yl + 0.25), Q(qf, WING, yl + 0.25), g.t * sg, concS);
            }
        }
    }
}

// A vehicle driving along a street the track lies in keeps to its own side of the tracks, between
// the track and the cars at the kerb (on South 5th Street there was barely room: traffic really
// used the track lane and gave way to the trains; here it keeps just clear of them).
// pos: where the street's map centre line would put it; fwd: the way it is going.
// Is a place on a street the track lies in, kerb to kerb (and a little over)?
bool world_street_on(const RouteData& rd, double x, double z) {
    double s, lat; route_locate(rd, x, z, s, lat);
    const StreetRun* sr = street_run(s);
    return sr && m_abs(lat - lat_street(rd, s)) <= sr->half + 1.5;
}
// weight (if asked for): how far the vehicle has turned into the street, 0 to 1: one turning in from a cross street (0.2.18:
// Clybourn Street, at the terminal) is eased into its lane as it comes round, not set there at a jump.
bool world_street_lane(const RouteData& rd, V3& pos, V3 fwd, double halfWidth, double* weight) {
    double s, lat; route_locate(rd, pos.x, pos.z, s, lat);
    const StreetRun* sr = street_run(s);
    if (!sr) return false;
    Frame f = route_frame(rd, s);
    double along = fwd.x * f.t.x + fwd.z * f.t.z, c = lat_street(rd, s);
    if (m_abs(along) < (weight ? 0.5 : 0.9) || m_abs(lat - c) > sr->half + 1.5) return false;          // crossing it, or on another street
    if (weight) {
        double k = m_clamp((m_abs(along) - 0.5) / 0.45, 0, 1);
        *weight = k * k * (3 - 2 * k);
    }
    // clear of a train on the track (its side is 1.4 m from the track's centre) and of the cars at the kerb
    // (half the tracks' own distance apart there: where they stand wider than 3.96 m, coming into 6th Street off the
    // private right-of-way, a car in its lane was 0.36 m inside the side of a train)
    double off = m_max(TRACK_SPACING, m_abs(route_southbound(rd, s))) / 2 + (sr->pave == 0 ? 1.42 : 1.55) + halfWidth;
    pos = f.p + f.r * (c + (along > 0 ? off : -off)) + f.u * -0.015;
    return true;
}
// ---- Milwaukee: the street and the track in it, as one piece ----
// Kerb to kerb with the two tracks in the middle, a kerb and a sidewalk either side (broken where a
// cross street comes in), and at both kerbs the poles whose span wires carry the trolley wires.
static void build_street(MeshBuilder& mb, MeshBuilder& lt, const World& w, int idx, V3 anchor) {
    const RouteData& rd = *w.route; const SceneData& sc = *w.scene;
    double s0 = idx * SECTION_LEN, s1 = s0 + SECTION_LEN;
    const Col brick = rgb(0.42, 0.27, 0.22), asphalt = rgb(0.31, 0.31, 0.32), slab = rgb(0.60, 0.59, 0.56), deckc = rgb(0.64, 0.63, 0.60);
    const Col walk = snowed(rgb(0.62, 0.61, 0.58), 0.6), kerbc = rgb(0.70, 0.69, 0.66), iron = rgb(0.20, 0.25, 0.22), steel = rgb(0.30, 0.32, 0.33), vsteel = rgb(0.27, 0.21, 0.17);
    // Milwaukee's streets (from ROUTE_STREET0) and a line's own (Greenleaf Avenue: from where along the line they are)
    line_runs();
    const StreetRun* RUNS[4 + 8]; double RA[4 + 8], RB[4 + 8]; int NR = 0;
    for (const StreetRun& R : STREET_RUNS) { RUNS[NR] = &R; RA[NR] = ROUTE_STREET0 + R.a; RB[NR] = ROUTE_STREET0 + R.b; NR++; }
    for (int i = 0; i < NLRUNS; i++) { RUNS[NR] = &LRUNS[i]; RA[NR] = LRUNS[i].a; RB[NR] = LRUNS[i].b; NR++; }
    for (int q_ = 0; q_ < NR; q_++) {
        const StreetRun& R = *RUNS[q_];
        double a = m_max(s0, RA[q_]), b = m_min(s1, RB[q_]);
        if (b - a < 2) continue;
        const double hw = R.half, strip = TRACK_SPACING / 2 + 1.45;
        SWEEP_LAT = lat_street;
        auto run = [&](double u0, double u1, const ProfPt* p, int n, double noise) {
            if (u1 - u0 < 0.5) return;
            double step = (u1 - u0) / m_max(1.0, m_floor((u1 - u0) / 5 + 0.5));
            sweep(mb, rd, anchor, u0, u1, step, 0, p, n, false, noise, 0);
        };
        // the roadway
        Col outer = R.pave == 0 ? brick : R.pave == 1 ? asphalt : deckc, mid = R.pave == 0 ? brick : R.pave == 1 ? slab : deckc;
        outer = snowed(outer, 0.32); mid = snowed(mid, 0.32);
        ProfPt road[] = {{-hw, -0.015, outer}, {-strip, -0.015, outer}, {-strip, -0.015, mid}, {strip, -0.015, mid}, {strip, -0.015, outer}, {hw, -0.015, outer}};
        run(a, b, road, 2, 0.05); run(a, b, road + 2, 2, 0.04); run(a, b, road + 4, 2, 0.05);
        if (R.pave == 2) {
            // the viaduct: sidewalks behind a kerb, a concrete parapet, the deck's edge and its underside
            const double e = hw + 1.6;
            for (int side = -1; side <= 1; side += 2) {
                ProfPt r_[] = {{hw, -0.015, kerbc}, {hw, 0.135, kerbc}, {e, 0.135, walk}, {e, 1.15, deckc}, {e + 0.25, 1.15, deckc}, {e + 0.25, -0.35, scale(deckc, 0.8)}};
                ProfPt l_[] = {{-e - 0.25, -0.35, scale(deckc, 0.8)}, {-e - 0.25, 1.15, deckc}, {-e, 1.15, deckc}, {-e, 0.135, walk}, {-hw, 0.135, kerbc}, {-hw, -0.015, kerbc}};
                const double ga = ROUTE_STREET0 + VIADUCT_RAMP_A, gb = ROUTE_STREET0 + VIADUCT_RAMP_B;
                if (side < 0 || a >= gb || b <= ga) run(a, b, side > 0 ? r_ : l_, 6, 0.03);
                else {
                    run(a, m_min(b, ga), r_, 6, 0.03); run(m_max(a, gb), b, r_, 6, 0.03);
                    ProfPt mouth[] = {{hw, -0.015, outer}, {e + 0.25, -0.015, outer}, {e + 0.25, -0.35, scale(deckc, 0.8)}}; run(m_max(a, ga), m_min(b, gb), mouth, 3, 0.03);
                    for (int k = 0; k < 2; k++) {                                // (the ends of the walk and the parapet at the mouth)
                        const double u = k ? gb : ga; if (u <= a || u >= b) continue;
                        const Frame f = route_frame(rd, u); const V3 o = f.p + f.r * lat_street(rd, u) - anchor, n = f.t * (k ? -1.0 : 1.0);
                        auto cap = [&](double x0, double x1, double y0, double y1, Col c) { const V3 p0 = o + f.r * x0 + f.u * y0, p1 = o + f.r * x1 + f.u * y0, p2 = o + f.r * x1 + f.u * y1, p3 = o + f.r * x0 + f.u * y1; if (k) face4(mb, p0, p1, p2, p3, n, c); else face4(mb, p1, p0, p3, p2, n, c); };
                        cap(hw, e, -0.015, 0.135, kerbc); cap(e, e + 0.25, -0.35, 1.15, deckc);
                    }
                }
                // and under the deck's edge a plate girder down to the bents (ASSUMED: the viaduct of 1908 was steel; its real form is not drawn)
                double x = side * (e + 0.1);
                ProfPt g[] = {{x - 0.12, -2.0, vsteel}, {x - 0.12, -0.35, vsteel}}, g2[] = {{x + 0.12, -0.35, vsteel}, {x + 0.12, -2.0, vsteel}};
                run(a, b, g, 2, 0.04); run(a, b, g2, 2, 0.04);
            }
            ProfPt under[] = {{e + 0.25, -0.35, scale(deckc, 0.5)}, {-e - 0.25, -0.35, scale(deckc, 0.5)}};
            run(a, b, under, 2, 0);
            // the crossover at the viaduct's north end: its two rails and their flangeways in the paving
            double xa = m_max(a, ROUTE_STREET0 + TERMINAL_XO_A), xb = m_min(b, ROUTE_STREET0 + TERMINAL_XO_B);
            if (xb - xa > 0.5) {
                const Col groove = rgb(0.20, 0.19, 0.18), head = rgb(0.56, 0.57, 0.60);
                SWEEP_LAT = route_terminal_xo;
                for (int side = -1; side <= 1; side += 2) {
                    double x = side * (1.435 / 2 + 0.035);
                    ProfPt rail[] = {{x - 0.035, 0.001, head}, {x + 0.035, 0.001, head}};
                    ProfPt fl[] = {{x - side * 0.035, -0.004, groove}, {x - side * 0.085, -0.004, groove}};
                    sweep(mb, rd, anchor, xa, xb, 2.5, 0, rail, 2, false, 0, 0);
                    sweep(mb, rd, anchor, xa, xb, 2.5, 0, fl, 2, false, 0, 0);
                }
                SWEEP_LAT = lat_street;
            }
        } else {
            // where cross streets come in: no kerb or sidewalk, the paving running out to meet them
            double g0[24], g1[24]; int ng = 0;
            for (int k = idx - 1; k <= idx + 1 && sc.junctionSec; k++) {
                if (k < 0 || k >= sc.nsec) continue;
                for (int j = sc.junctionSec[k]; j < sc.junctionSec[k + 1] && ng < 24; j++) {
                    const SceneJunction& J = sc.junctions[j];
                    double js, jl; route_locate(rd, J.x, J.z, js, jl);
                    if (m_abs(jl - lat_street(rd, js)) > hw + 4 || js < a - 30 || js > b + 30) continue;
                    Frame f = route_frame(rd, js);
                    double da = m_abs(J.ax * f.t.x + J.az * f.t.z), db = m_abs(J.bx * f.t.x + J.bz * f.t.z);
                    double half = (da < db ? J.aw : J.bw) + 2.0;                 // the street that crosses, and its kerbs' returns
                    g0[ng] = js - half; g1[ng] = js + half; ng++;
                }
            }
            for (int k = idx - 1; k <= idx + 1; k++) {         // and any other street that comes in, whether or not the map's junctions have it
                if (k < 0 || k >= sc.nsec) continue;
                for (int r = sc.roadSec[k]; r < sc.roadSec[k + 1] && ng < 24; r++) {
                    const SceneRoad& road = sc.roads[r];
                    if (road.kind > 3 || (road.flags & (ROAD_WITH_TRACK | ROAD_BRIDGE))) continue;
                    const float* q = sc.rpts + road.first * 2;
                    for (int i = 0; i + 1 < road.n && ng < 24; i++) {
                        double len = m_sqrt((q[i * 2 + 2] - q[i * 2]) * (q[i * 2 + 2] - q[i * 2]) + (q[i * 2 + 3] - q[i * 2 + 1]) * (q[i * 2 + 3] - q[i * 2 + 1]));
                        int nq = (int)(len / 4) + 1; double sa = 1e30, sb2 = -1e30; bool hit = false;
                        for (int u = 0; u <= nq; u++) {
                            double x = q[i * 2] + (q[i * 2 + 2] - q[i * 2]) * u / nq, z = q[i * 2 + 1] + (q[i * 2 + 3] - q[i * 2 + 1]) * u / nq, ss, ll;
                            route_locate(rd, x, z, ss, ll);
                            if (ss < a - 20 || ss > b + 20 || m_abs(ll - lat_street(rd, ss)) > hw + 2.5) continue;
                            // (not the street itself running on from this stretch's end, as 5th Street does north of where the
                            // tracks leave it: that left the last 9 m of the stretch without kerbs, as if a street came in)
                            { V3 tt = route_frame(rd, ss).t; if (len > 0.5 && m_abs(((q[i * 2 + 2] - q[i * 2]) * tt.x + (q[i * 2 + 3] - q[i * 2 + 1]) * tt.z) / len) > 0.7) continue; }
                            hit = true; sa = m_min(sa, ss); sb2 = m_max(sb2, ss);
                        }
                        if (hit && sb2 - sa < road.width + 12) { g0[ng] = sa - road.width / 2 - 1.5; g1[ng] = sb2 + road.width / 2 + 1.5; ng++; }
                    }
                }
            }
            // (5th Street, Chase Avenue and Hayes Avenue, 91.14 mi: one gap from end to end of the paved place there, which
            // has the streets' mouths and the walks round its corners itself, pave_chase: no apron either)
            double ca = 0, cb = 0; const bool chase = chase_street_gap(rd, ca, cb) && cb > a && ca < b;
            if (chase) {
                int m = 0;
                for (int i = 0; i < ng; i++) if (g1[i] <= ca || g0[i] >= cb) { g0[m] = g0[i]; g1[m] = g1[i]; m++; }      // (a gap that reaches into it is one of its own streets')
                ng = m; g0[ng] = ca; g1[ng] = cb; ng++;
            }
            for (int i = 1; i < ng; i++) for (int j = i; j > 0 && g0[j] < g0[j - 1]; j--) { double t = g0[j]; g0[j] = g0[j - 1]; g0[j - 1] = t; t = g1[j]; g1[j] = g1[j - 1]; g1[j - 1] = t; }
            ProfPt kr[] = {{hw, -0.015, kerbc}, {hw, 0.135, kerbc}, {hw + 0.18, 0.135, kerbc}, {hw + 0.18, 0.135, walk}, {hw + 2.7, 0.135, walk}, {hw + 2.7, -0.40, scale(walk, 0.8)}};
            ProfPt kl[] = {{-hw - 2.7, -0.40, scale(walk, 0.8)}, {-hw - 2.7, 0.135, walk}, {-hw - 0.18, 0.135, walk}, {-hw - 0.18, 0.135, kerbc}, {-hw, 0.135, kerbc}, {-hw, -0.015, kerbc}};
            ProfPt ar[] = {{hw, -0.015, outer}, {hw + 3.4, -0.11, snowed(asphalt, 0.32)}}, al[] = {{-hw - 3.4, -0.11, snowed(asphalt, 0.32)}, {-hw, -0.015, outer}};
            double u = a;
            for (int i = 0; i <= ng; i++) {
                double e0 = i < ng ? m_clamp(g0[i], a, b) : b, e1 = i < ng ? m_clamp(g1[i], a, b) : b;
                if (e0 > u) { run(u, e0, kr, 3, 0.03); run(u, e0, kr + 3, 3, 0.03); run(u, e0, kl, 3, 0.03); run(u, e0, kl + 3, 3, 0.03); }
                if (e1 > m_max(e0, u) && !(chase && i < ng && g0[i] == ca && g1[i] == cb)) { run(m_max(e0, u), e1, ar, 2, 0.04); run(m_max(e0, u), e1, al, 2, 0.04); }
                u = m_max(u, e1);
            }
            // cars standing at both kerbs, facing the way the traffic runs (ASSUMED how many: about two slots in five)
            for (int q = (int)m_floor(a / 6.5) + 1; q * 6.5 < b - 3; q++) {
                double sq = q * 6.5; bool clear = true;
                for (int i = 0; i < ng; i++) if (sq > g0[i] - 4 && sq < g1[i] + 4) clear = false;
                if (!clear) continue;
                Frame f = route_frame(rd, sq);
                for (int side = -1; side <= 1; side += 2) {
                    if (hash2(q, 77 + side) > 0.40) continue;
                    V3 o = f.p + f.r * (lat_street(rd, sq) + side * (hw - 1.05)) + f.u * -0.015 - anchor;
                    // (not yet published: about one in ten of them a delivery van, in a paint met in the town, never two within three places; ASSUMED how many)
                    if (hash2(q, 90 + side) < 0.11 && hash2(q - 1, 90 + side) >= 0.11 && hash2(q - 2, 90 + side) >= 0.11) van_emit(mb, o - f.r * (side * 0.06), f.t * (double)side, q * 2 + side, f.p.z);
                    else car_emit(mb, o, f.t * (double)side, (int)(hash2(q, 80 + side) * 5.99));
                }
            }
        }
        SWEEP_LAT = nullptr;
        // the overhead's poles: one at each kerb, a span wire between them with the two trolley wires
        // hung from it; a lantern on a bracket at every other pair, on alternate sides (ASSUMED rhythm)
        for (int k = wire_index(a); k < NWIRE && WIRE_S[k] < b; k++) {
            double s = WIRE_S[k];
            Frame f = route_frame(rd, s);
            double c = lat_street(rd, s), out = hw + (R.pave == 2 ? 1.35 : 0.55), top = WIRE_HEIGHT + 2.3;
            V3 pl = f.p + f.r * (c - out) - anchor, pr = f.p + f.r * (c + out) - anchor;
            // (5th Street, Chase Avenue and Hayes Avenue: a pole that would stand in a street's mouth stands at the nearest
            // corner within 6 m along the kerb, or failing that straight out, a metre at a time, on the far side of the
            // mouth: one stood in Chase Avenue's roadway)
            { double ca = 0, cb = 0;
              if (R.pave == 0 && chase_street_gap(rd, ca, cb) && s > ca - 2 && s < cb + 2)
                  for (int side = -1; side <= 1; side += 2) {
                      V3 q0 = f.p + f.r * (c + side * out); bool ok = !pave_blocked(rd, q0.x, q0.z); V3 q = q0;
                      for (int st = 1; st <= 24 && !ok; st++) { double d = (st + 1) / 2 * 0.5 * (st & 1 ? 1 : -1); Frame g = route_frame(rd, s + d); q = g.p + g.r * (lat_street(rd, s + d) + side * out); ok = !pave_blocked(rd, q.x, q.z); }
                      for (int st = 1; st <= 18 && !ok; st++) { q = f.p + f.r * (c + side * (out + st)); ok = !pave_blocked(rd, q.x, q.z); }
                      if (ok) (side < 0 ? pl : pr) = q - anchor;
                  } }
            post(mb, pl + V3{0, -0.3, 0}, top + 0.3, 0.13, iron); post(mb, pr + V3{0, -0.3, 0}, top + 0.3, 0.13, iron);
            V3 hl = pl + V3{0, top - 0.25, 0}, hr = pr + V3{0, top - 0.25, 0};
            V3 w0 = wire_at_support(rd, k, 1) - anchor + V3{0, 0.22, 0}, w1 = wire_at_support(rd, k, 0) - anchor + V3{0, 0.22, 0};
            wire(mb, hl, w0, 0.011, steel); wire(mb, w0, w1, 0.011, steel); wire(mb, w1, hr, 0.011, steel);
            wire(mb, w0, w0 - V3{0, 0.22, 0}, 0.012, steel); wire(mb, w1, w1 - V3{0, 0.22, 0}, 0.012, steel);
            if (k % 2 == 0) {
                int side = (k / 2) % 2 ? 1 : -1;
                V3 o = side > 0 ? pr : pl, rt = f.r * (double)side, p0 = o + V3{0, 7.0, 0}, p1 = p0 - rt * 1.6 + V3{0, 0.35, 0};
                beam(mb, p0, p1, 0.05, 0.05, iron);
                V3 head = p1;
                V3 lo = head + V3{-0.17, -0.30, -0.17}, hi = head + V3{0.17, -0.04, 0.17}; Col bulb = rgb(0.93, 0.90, 0.78, 0);
                mb.quad(V3{lo.x, lo.y, lo.z}, V3{hi.x, lo.y, lo.z}, V3{hi.x, lo.y, hi.z}, V3{lo.x, lo.y, hi.z}, bulb);
                mb.quad(V3{lo.x, lo.y, lo.z}, V3{lo.x, hi.y, lo.z}, V3{hi.x, hi.y, lo.z}, V3{hi.x, lo.y, lo.z}, bulb); mb.quad(V3{lo.x, lo.y, hi.z}, V3{hi.x, lo.y, hi.z}, V3{hi.x, hi.y, hi.z}, V3{lo.x, hi.y, hi.z}, bulb);
                mb.quad(V3{lo.x, lo.y, lo.z}, V3{lo.x, lo.y, hi.z}, V3{lo.x, hi.y, hi.z}, V3{lo.x, hi.y, lo.z}, bulb); mb.quad(V3{hi.x, lo.y, lo.z}, V3{hi.x, hi.y, lo.z}, V3{hi.x, hi.y, hi.z}, V3{hi.x, lo.y, hi.z}, bulb);
                post(mb, head + V3{0, -0.04, 0}, 0.10, 0.26, iron);
                lamp_halo(lt, head + V3{0, -0.17, 0}, 1.35, 0.55, HALO_SHADE);
                light_pool(lt, o - rt * 2.6 + V3{0, 0.02, 0}, 11, 0.24);
            }
        }
    }
}

// Does a wall face a street or a parking lot? (For src/buildings.cpp: a store has its shop windows on
// those sides and plain wall on the others.) The streets of the section being built and its neighbours,
// as short pieces; a wall faces one if a street's line passes 3 to 30 m out from its middle part.
struct StreetSeg { float ax, az, bx, bz; };
static Vec<StreetSeg> STREET_SEGS;
static void street_segs_gather(const World& w, int idx) {
    const SceneData& sc = *w.scene; STREET_SEGS.n = 0;
    for (int k = idx - 1; k <= idx + 1; k++) {
        if (k < 0 || k >= sc.nsec) continue;
        for (int r = sc.roadSec[k]; r < sc.roadSec[k + 1]; r++) {
            const SceneRoad& road = sc.roads[r];
            if (road.kind > 3) continue;
            const float* q = sc.rpts + road.first * 2;
            for (int i = 0; i + 1 < road.n; i++) STREET_SEGS.push(StreetSeg{q[i * 2], q[i * 2 + 1], q[i * 2 + 2], q[i * 2 + 3]});
        }
    }
    for (int k = idx - 1; k <= idx + 1; k++) {                       // a parking lot counts as a street does: its two middle lines
        if (k < 0 || k >= sc.nsec) continue;
        for (int l = sc.lotSec[k]; l < sc.lotSec[k + 1]; l++) {
            const SceneLot& L = sc.lots[l];
            STREET_SEGS.push(StreetSeg{L.x - L.ux * L.hl, L.z - L.uz * L.hl, L.x + L.ux * L.hl, L.z + L.uz * L.hl});
            STREET_SEGS.push(StreetSeg{L.x + L.uz * L.hw, L.z - L.ux * L.hw, L.x - L.uz * L.hw, L.z + L.ux * L.hw});
        }
    }
    // Milwaukee: the street the track lies in, and on past its end the terminal's platforms, which a building
    // beside them fronts on as it would a street
    for (double s = m_max((idx - 1) * SECTION_LEN, ROUTE_STREET0 - 20); s < (idx + 2) * SECTION_LEN && s + 20 < route_length(*w.route); s += 20) {
        Frame f0 = route_frame(*w.route, s), f1 = route_frame(*w.route, s + 20); double l0 = lat_street(*w.route, s), l1 = lat_street(*w.route, s + 20);
        V3 a = f0.p + f0.r * l0, b = f1.p + f1.r * l1; STREET_SEGS.push(StreetSeg{(float)a.x, (float)a.z, (float)b.x, (float)b.z});
    }
    // and the streets a line of its own lies in (Greenleaf Avenue)
    line_runs();
    for (int k = 0; k < NLRUNS; k++)
        for (double s = m_max((idx - 1) * SECTION_LEN, LRUNS[k].a); s < m_min((idx + 2) * SECTION_LEN, LRUNS[k].b) && s + 20 < route_length(*w.route); s += 20) {
            Frame f0 = route_frame(*w.route, s), f1 = route_frame(*w.route, s + 20); double l0 = lat_street(*w.route, s), l1 = lat_street(*w.route, s + 20);
            V3 a = f0.p + f0.r * l0, b = f1.p + f1.r * l1; STREET_SEGS.push(StreetSeg{(float)a.x, (float)a.z, (float)b.x, (float)b.z});
        }
}
static bool faces_street(double x, double z, double nx, double nz, double len) {
    double half = m_max(len * 0.5 - 1.0, 1.0);
    for (int i = 0; i < STREET_SEGS.n; i++) {
        const StreetSeg& g = STREET_SEGS[i];
        // the street's piece in the wall's own frame: u along the wall from its middle, v out from it
        double au = -(g.ax - x) * nz + (g.az - z) * nx, av = (g.ax - x) * nx + (g.az - z) * nz, bu = -(g.bx - x) * nz + (g.bz - z) * nx, bv = (g.bx - x) * nx + (g.bz - z) * nz;
        for (int k = 0; k <= 4; k++) { double u = au + (bu - au) * k / 4, v = av + (bv - av) * k / 4; if (v > 3 && v < 30 && m_abs(u) < half) return true; }
    }
    return false;
}
// a building of the scene standing where one of the Evanston or Ravenswood lines' modelled station houses does (src/ev_stations.cpp)
static bool ev_cleared(const World& w, const SceneBuilding& b, const float* pts) {
    if (LINE == LINE_MAIN || b.n <= 0) return false;
    double x = 0, z = 0; for (int i = 0; i < b.n; i++) { x += pts[i * 2]; z += pts[i * 2 + 1]; }
    return ev_clears(*w.route, *w.scene, x / b.n, z / b.n);
}
// the level direction of the line at a section's middle: the long axis of the boxes that hold its lamplight and its buildings
static V3 section_axis(const RouteData& rd, int idx) {
    const Frame fm = route_frame(rd, (idx + 0.5) * SECTION_LEN); V3 t = {fm.t.x, 0, fm.t.z}; const double tl = length(t);
    return tl > 1e-6 ? t * (1 / tl) : V3{0, 0, -1};
}
// the box that holds what a builder has made from vertex v0 on, lying along t: its corners as x along t, y up, z across to the right
static void builder_box(const MeshBuilder& b, V3 t, V3& lo, V3& hi, int v0 = 0) {
    const V3 r = {-t.z, 0, t.x}; lo = V3{1e30, 1e30, 1e30}; hi = V3{-1e30, -1e30, -1e30};
    for (int i = v0; i < b.v.n; i++) {
        const float* q = b.v[i].p; const V3 p = {q[0], q[1], q[2]}, c = {dot(p, t), p.y, dot(p, r)}; const double h = halo_reach(b.v[i]); const V3 e = {h, h, h};      // (a halo's corner: as far off its lamp as it may be turned)
        lo = V3{m_min(lo.x, c.x - e.x), m_min(lo.y, c.y - e.y), m_min(lo.z, c.z - e.z)}; hi = V3{m_max(hi.x, c.x + e.x), m_max(hi.y, c.y + e.y), m_max(hi.z, c.z + e.z)};
    }
}
// how far a point is from such a box of a section's (0 inside it)
static double box_from(const Section& s, V3 lo, V3 hi, V3 eye) {
    const V3 d = eye - s.anchor, t = s.lightT, r = {-t.z, 0, t.x}, e = {dot(d, t), d.y, dot(d, r)};
    return length(V3{m_max(m_max(lo.x - e.x, e.x - hi.x), 0.0), m_max(m_max(lo.y - e.y, e.y - hi.y), 0.0), m_max(m_max(lo.z - e.z, e.z - hi.z), 0.0)});
}
// a building of the scene standing where one of the farms' own does, on a farm whose buildings are all known (farm.h), or with a corner of it in a
// glasshouse, where it is seen through the glass (one a metre in at most is the workroom built against it)
static bool farm_cleared(const SceneBuilding& b, const float* pts) {
    if (b.n <= 0 || !fields_in(pts[0], pts[1], pts[0], pts[1])) return false;
    double x = 0, z = 0; for (int i = 0; i < b.n; i++) { x += pts[i * 2]; z += pts[i * 2 + 1]; }
    if (farm_clears(x / b.n, z / b.n, 3.0)) return true;
    for (int i = 0; i < b.n; i++) if (glass_holds(pts[i * 2], pts[i * 2 + 1], 1.0)) return true;
    return false;
}
// A building that no record dates and that cannot have stood where it does, in the water: left out. A stand-in of one storey or two with a quarter of its walls or more in the water as it is
// drawn (which runs some way past the mapped outline by a high bank); any other whose own middle lies in the mapped water. A city's lofts stood on the dock's edge and stay, their walls carried
// down to the water; so does a works or a store traced from a map or a photograph of the time; and a bridge tender's house (tender_floor) stands in the river by its bridge.
static bool building_drowned(const World& w, const SceneBuilding& b, const float* pts) {
    if (b.n <= 0 || (b.src & SRC_RECORD)) return false;
    const RouteData& rd = *w.route; double x = 0, z = 0; for (int i = 0; i < b.n; i++) { x += pts[i * 2] / (double)b.n; z += pts[i * 2 + 1] / (double)b.n; }
    if (!water_close(x, z, 45)) return false;
    double area = 0; for (int i = 0; i < b.n; i++) { const int j = (i + 1) % b.n; area += ((double)pts[i * 2] - x) * (pts[j * 2 + 1] - z) - ((double)pts[j * 2] - x) * (pts[i * 2 + 1] - z); }
    if (m_abs(area) / 2 < 60 && b.levels <= 2 && tender_floor(x, z) > -1e8) return false;
    if (b.src & SRC_INVENTED) {
        if (b.levels > 2) return false;
        int wet = 0; for (int i = 0; i < b.n; i++) for (int k = 0; k < 4; k++) { const int j = (i + 1) % b.n; wet += world_wet(rd, pts[i * 2] + (pts[j * 2] - pts[i * 2]) * k / 4.0, pts[i * 2 + 1] + (pts[j * 2 + 1] - pts[i * 2 + 1]) * k / 4.0); }
        return wet >= b.n;
    }
    if ((b.src & (SRC_MAP | SRC_OUTLINE_AIR)) && b.type != B_HOUSE && b.type != B_FLAT && b.type != B_GARAGE) return false;
    return in_water(x, z);
}
// Does an outline of n corners (x, z) run into a landmark, by more than a metre? (As tools/build_scene.py asks of the scene's own buildings.)
static bool outline_in_landmark(const float* q, int n) {
    double cx = 0, cz = 0; for (int i = 0; i < n; i++) { cx += q[i * 2] / n; cz += q[i * 2 + 1] / n; } int in = 0;
    for (int i = 0; i < n; i++) {
        const double ax = q[i * 2], az = q[i * 2 + 1], bx = q[(i + 1) % n * 2], bz = q[(i + 1) % n * 2 + 1], dx = bx - ax, dz = bz - az; const int m = (int)(m_sqrt(dx * dx + dz * dz) / 2) + 1;
        for (int k = 0; k < m; k++) { const double x = ax + dx * k / m, z = az + dz * k / m, d = m_max(1.0, m_sqrt((cx - x) * (cx - x) + (cz - z) * (cz - z))), u = m_min(1.5 / d, 1); in += skyline_room(x + (cx - x) * u, z + (cz - z) * u, 0.5) <= 0; }
    }
    return in > 1 || skyline_room(cx, cz, 0.5) <= 0;
}
// The farms beside the section: the barns, sheds and silos by their own models, the houses drawn as the scene's other houses, the trees about them.
// (Not one that a landmark has been modelled in the place of since: the wings of Lake Forest's hospital, Crab Tree Farm's barns.)
static void build_farms(MeshBuilder& mb, MeshBuilder* lights, const World& w, int idx, V3 anchor, int share, int of) {
    const RouteData& rd = *w.route; const double s0 = idx * SECTION_LEN; const V3 mid = route_frame(rd, s0 + SECTION_LEN / 2).p;
    for (int i = farms_from(mid.z - 1300); i < NFARMS && FARMS[i].z < mid.z + 1300; i++) {
        if (i % of != share || m_abs(FARMS[i].x - mid.x) > 1300) continue;      // (every third of them in each share: a florist's range is up to 36 bays)
        const Farm f = farm_at(i);
        double s, lat; route_locate(rd, f.x, f.z, s, lat); if (s < s0 || s >= s0 + SECTION_LEN) continue;
        if (f.kind == FARM_TREE) { plant(mb, rd, f.x, f.z, anchor, f.len, f.seed * 41 + i, LEAN || m_abs(lat) > 250); continue; }
        if (f.kind == FARM_GLASS) { farm_glasshouse(mb, V3{f.x, 0, f.z} - anchor, f, glass_bay(rd, i), !LEAN && (w.roam || m_abs(lat) < 420)); continue; }
        float q[8]; double lo = 1e30, hi = -1e30, sum = 0;
        for (int k = 0; k < 4; k++) {
            const double l = (k == 1 || k == 2 ? 1 : -1) * f.len / 2, n = (k >= 2 ? 1 : -1) * f.wid / 2, x = f.x + f.ex * l - f.ez * n, z = f.z + f.ez * l + f.ex * n, g = world_stand(rd, x, z);
            q[k * 2] = (float)x; q[k * 2 + 1] = (float)z; lo = m_min(lo, g); hi = m_max(hi, g); sum += g / 4;
        }
        if (!WORLD_TREES_ANYWHERE && outline_in_landmark(q, 4)) continue;
        if (f.kind == FARM_HOUSE && f.len < 17.5) {                      // (the long ones are the country estates' and have a form of their own)
            const SceneBuilding b = {0, 4, B_HOUSE, 2, M_FRAME, 2, 1905, (unsigned short)(f.seed * 131 + i), 0};
            building_emit(mb, rd, b, q, anchor, false, w.season.snow, lights);
        } else { const double y = (hi + sum) / 2 + 0.08; farm_building(mb, V3{f.x, y, f.z} - anchor, f, lo - y, !LEAN && (w.roam || m_abs(lat) < 420), w.season.snow); }
    }
}
// the level a building of the navy's camps is laid to (a little way into the bank where the ground slopes, not stilted up over it), and the lowest ground under it
static double camp_floor(const RouteData& rd, const CampRec& r, double& lo) {
    V3 p, q; camp_axes(r.turn, p, q); double hi = -1e30, sum = 0; lo = 1e30;
    for (int k = 0; k < 25; k++) { const V3 c = p * ((k % 5 - 2) * r.hp / 20.0) + q * ((k / 5 - 2) * r.hq / 20.0); const double g = world_stand(rd, r.x + c.x, r.z + c.z); lo = m_min(lo, g); hi = m_max(hi, g); sum += g; }
    return m_max(sum / 25 + 0.15, hi - 0.45);
}
void world_camps_smoke(const RouteData& rd, V3 from) { for (int i = 0; i < NCAMPS; i++) if (CAMPS[i].kind == CAMP_BOILER) { double lo; const double y = camp_floor(rd, CAMPS[i], lo); camp_smoke(V3{CAMPS[i].x, y, CAMPS[i].z} - from, CAMPS[i]); } }
// The navy's camps at Great Lakes beside the section (navy_camps.h): each building on a level floor over its own ground, those next to the track with their
// window frames, those far off plain.
static void build_camps(MeshBuilder& mb, const World& w, int idx, V3 anchor) {
    const RouteData& rd = *w.route; const double s0 = idx * SECTION_LEN; const V3 mid = route_frame(rd, s0 + SECTION_LEN / 2).p;
    if (NCAMPS && (mid.z > CAMPS[NCAMPS - 1].z + 1200 || mid.z < CAMPS[0].z - 1200)) return;
    for (int i = 0; i < NCAMP_TREES; i++) {
        const float* t = CAMP_TREES[i]; if (m_abs(t[0] - mid.x) > 1200 || m_abs(t[1] - mid.z) > 1200) continue;
        double s, lat; route_locate(rd, t[0], t[1], s, lat); if (s < s0 || s >= s0 + SECTION_LEN) continue;
        plant(mb, rd, t[0], t[1], anchor, 3.2 + 2.1 * t[2], i * 37 + 11, LEAN || m_abs(lat) > 250);
    }
    for (int i = 0; i < NCAMP_FENCE; i++) {
        const float* e = CAMP_FENCE[i]; if (m_max(e[0], e[2]) < mid.x - 1200 || m_min(e[0], e[2]) > mid.x + 1200 || m_max(e[1], e[3]) < mid.z - 1200 || m_min(e[1], e[3]) > mid.z + 1200) continue;
        const double dx = e[2] - e[0], dz = e[3] - e[1], len = m_sqrt(dx * dx + dz * dz); double s, lat; route_locate(rd, (e[0] + e[2]) / 2.0, (e[1] + e[3]) / 2.0, s, lat);
        const bool full = !LEAN && (w.roam || m_abs(lat) < 320); const int n = (int)m_max(1, m_floor(len / (full ? 3.05 : 9.15) + 0.5));      // (a post every ten feet)
        auto at = [&](int k) { const double x = e[0] + dx * k / n, z = e[1] + dz * k / n; return V3{x, world_stand(rd, x, z), z} - anchor; };
        for (int k = 0; k < n; k++) { route_locate(rd, e[0] + dx * (k + 0.5) / n, e[1] + dz * (k + 0.5) / n, s, lat); if (s >= s0 && s < s0 + SECTION_LEN) camp_fence(mb, at(k), at(k + 1), full); }
    }
    for (int i = camps_from(mid.z - 1200); i < NCAMPS && CAMPS[i].z < mid.z + 1200; i++) {
        const CampRec& r = CAMPS[i]; if (m_abs(r.x - mid.x) > 1200) continue;
        double s, lat; route_locate(rd, r.x, r.z, s, lat); if (s < s0 || s >= s0 + SECTION_LEN) continue;
        double lo; const double floor = camp_floor(rd, r, lo);
        camp_building(mb, V3{r.x, floor, r.z} - anchor, r, i, lo - floor, LEAN || (!w.roam && m_abs(lat) > 420) ? 0 : m_abs(lat) < 170 && quality_level() != QUALITY_LOW ? 2 : 1, w.season.snow);
    }
}
// does the world show this building of the scene (the Settings' switches; the Evanston line's modelled station houses)?
bool (*WORLD_BUILDING_OUT)(const SceneBuilding& b, const float* pts) = nullptr;     // (the render tool's: a landmark drawn before the scene has been built again round it)
static bool building_shown(const World& w, const SceneBuilding& b, const float* pts) {
    if (WORLD_BUILDING_OUT && WORLD_BUILDING_OUT(b, pts)) return false;
    return !(w.hideUndated && b.year == 0) && !(b.src & w.hideSrc) && !ev_cleared(w, b, pts) && !farm_cleared(b, pts) && !building_drowned(w, b, pts);
}
// World::roam: which of a section's bands a building belongs to (side * WIDE_BANDS + band, world.h), or -1: it is not shown, or
// a train passes it closely and it is in the section's own mesh
static int building_band(const World& w, const SceneBuilding& b, const float* pts) {
    double lat;
    if (!building_shown(w, b, pts) || building_near_track(*w.route, b, pts, &lat)) return -1;
    const int band = (int)m_clamp((m_abs(lat) - quality().buildingNear) / WIDE_BAND, 0, WIDE_BANDS - 1);
    return (lat > 0 ? WIDE_BANDS : 0) + band;
}
// which edges of a building of the scene lie in a neighbour's wall (scene.h, ScenePartyWall)
static const SceneData* PARTY_OF = nullptr;
static unsigned party_edges(const SceneBuilding& b, const float* pts) {
    const SceneData& sc = *PARTY_OF; if (!sc.nparty || pts != sc.bpts + b.first * 2) return 0;      // (a building that is not the scene's own: a farm's house)
    int lo = 0, hi = sc.nparty; while (lo < hi) { const int m = (lo + hi) / 2; if (sc.party[m].first < b.first) lo = m + 1; else hi = m; }
    return lo < sc.nparty && sc.party[lo].first == b.first ? sc.party[lo].edges : 0;
}
// ... and the buildings of one band modelled in full (WideBand::close)
static void build_band_close(World& w, int idx, int code) {
    const RouteData& rd = *w.route; const SceneData& sc = *w.scene; Section& sec = w.sections[idx];
    street_segs_gather(w, idx); building_faces_street = faces_street; PARTY_OF = w.scene; building_party = party_edges; if (LAND_FOR != w.scene || LAND_GEN != LINE_GEN) landings(w); building_floor = tender_floor;
    LEAN = false; building_lean(false);
    MeshBuilder mb, lt;         // (lt: their yard lamps' pools lie in the section's lamplight already; made again here with the lamps, and let go)
    for (int b = sc.bldSec[idx]; b < sc.bldSec[idx + 1]; b++) {
        const float* pts = sc.bpts + sc.blds[b].first * 2;
        if (building_band(w, sc.blds[b], pts) == code) building_emit(mb, rd, sc.blds[b], pts, sec.anchor, w.showConfidence, w.season.snow, &lt, true);
    }
    sec.bands[code].close = mb.finish();
    lt.v.release(); lt.io.release(); lt.ib.release();
}
// (the tools' measure, tools/shot.cpp VIEWCOST_PARTS: the triangles each step of build_section has added to the sections' own
// meshes, over every section built since the counts were last cleared)
long WORLD_PART_TRIS[WORLD_PARTS]; double WORLD_PART_MS[WORLD_PARTS]; double (*WORLD_CLOCK)() = nullptr;      // (and, where a tool gives a clock in milliseconds, the time each took)
const char* const WORLD_PART_NAMES[WORLD_PARTS] = {"ground", "track", "walls, abutments, piers, decks", "wire and poles", "towers, yards, substations", "side tracks", "old platforms", "streets", "paved places, street track", "trees", "grave markers", "water", "parking lots", "buildings"};
// full: as ever; otherwise lean, the render quality's form for a section far ahead (quality.h): LEAN is set while it is built,
// and each builder that has a lean form reads it.
// Where the render quality has lean sections, what is the same in both forms (the ground, the streets and their lamps,
// the wire and its supports, the bridges, walls and platforms, the water) is built apart from what differs (the tracks
// with their ties, the side tracks, the trees, the grave markers, the parking lots and the buildings): into Section::base,
// its lamplight into lights and its lattice into lodNear and lodFar, the rest into mesh, lights2, lodNear2 and lodFar2.
// keepBase: the section is being built again in its other form, and the first group is kept as it stands; that group is
// some three quarters of a section's building time in the city (the streets cut into the ground, most of all). Without lean
// sections (Ultra) everything goes into the one mesh, in the order it always did.
int WORLD_FORCE_FORM = 0;           // (the tools: 1 every section built in full, 2 every one lean, whatever the render quality would have there)
bool WORLD_NO_BUILD = false;        // (the tools: trains run over the line with nothing built about them)
bool WORLD_SPLIT_TEST = false;      // (the tools: build every section in two parts, lean first and then again in full, to prove the two parts make the one)
// A section is built in steps: all at once where the world is made ready for a run, and one a frame in a run (0.2.94: built
// whole in one frame, it held the picture up for a moment every 200 m). What is made is kept in the SectionWork until the
// last step, which puts it in the section: until then the section is as it was, not there or in its other form. Between two
// steps of one section no other section is begun and no far ground is built (world_update), so what the ground leaves for the
// walls, the streets and the water (ABUT_ROWS, SEC_XR, WFILL) and the tracks gathered about the section stand as they were.
// The steps that would take long are done in shares, a frame each.
// A turntable's open pit (turntables.h), in the middle of the floor its tracks lie on (pit_hole): the apron over the hole's rough edge, the concrete ring with its coping, the floor with its pivot and the rail the bridge's ends
// run on. The bridge itself is the roundhouse's model's, a deck; here are its two girders, the trucks under its ends and the rails on it. ASSUMED: every size but the pit's width and the bridge's place and length.
static void build_turn_pits(MeshBuilder& mb, const World& w, int idx, V3 anchor) {
    const RouteData& rd = *w.route; const V3 up = {0, 1, 0}; WideLook look;
    for (int k = 0; k < NTURN_PITS; k++) {
        const TurnPit& p = TURN_PITS[k]; double s, lat; route_locate(rd, p.x, p.z, s, lat); if (s < idx * SECTION_LEN || s >= (idx + 1) * SECTION_LEN || m_abs(lat) > 400) continue;
        const int N = LEAN ? 24 : 48; const double PI2 = 6.283185307179586, rail = p.rails, seat = rail - 0.19, r1 = p.r + 0.55;      // (seat: the coping's top, under the rails' foot)
        const Col conc = snowed(rgb(0.56, 0.545, 0.505), 0.2), cope = snowed(rgb(0.62, 0.605, 0.56), 0.5), low = scale(conc, 0.84), bed = snowed(rgb(0.25, 0.24, 0.23), 0.6), iron = rgb(0.13, 0.125, 0.12), head = rgb(0.55, 0.55, 0.57), web = rgb(0.30, 0.22, 0.17);
        auto P = [&](double r, double a, double y) { return V3{p.x + r * m_cos(a) - anchor.x, y - anchor.y, p.z + r * m_sin(a) - anchor.z}; };
        auto ring = [&](double ra, double ya, double rb, double yb, Col ca, Col cb, int n) {      // a band all the way round, from one circle to another, smooth along it; seen from above, or if it stands upright from inside
            const u32 v0 = (u32)mb.v.n; const double dr = rb - ra, dy = yb - ya, l = m_sqrt(dr * dr + dy * dy);
            for (int i = 0; i <= n; i++) { const double a = PI2 * i / n, c = m_cos(a), q = m_sin(a); const V3 nm = {-dy / l * c, dr / l, -dy / l * q}; mb.vert(P(ra, a, ya), nm, ca); mb.vert(P(rb, a, yb), nm, cb); }
            for (int i = 0; i < n; i++) { const u32 v = v0 + (u32)i * 2; mb.tri(v, v + 3, v + 1); mb.tri(v, v + 2, v + 3); }
        };
        // the apron: the floor of the court as it lies there and in its own colours, a hand's breadth over the pieces beyond the hole and under them at its edge
        { const double R[5] = {r1 - 0.05, p.r + 2.2, p.r + 4.2, p.r + 6.2, p.r + PIT_APRON}; const u32 v0 = (u32)mb.v.n; double ts, tl;
          for (int i = 0; i <= N; i++) for (int j = 0; j < 5; j++) { const double a = PI2 * (i % N) / N, x = p.x + R[j] * m_cos(a), z = p.z + R[j] * m_sin(a); route_locate(rd, x, z, ts, tl); Col gc; V3 light; if (!stand_look(rd, idx, x, z, gc, light)) { gc = look.at(rd, x, z); light = up; } mb.vert(P(R[j], a, world_ground(rd, x, z) + (j < 4 ? 0.03 : -0.05)), light, gc); }
          for (int i = 0; i < N; i++) for (int j = 0; j < 4; j++) { const u32 v = v0 + (u32)(i * 5 + j); mb.tri(v, v + 6, v + 1); mb.tri(v, v + 5, v + 6); } }
        ring(p.r, seat, r1, seat, cope, cope, N);                       // the coping, its outer face down into the floor, and the wall
        { const u32 v0 = (u32)mb.v.n; for (int i = 0; i <= N; i++) { const double a = PI2 * i / N; const V3 nm = {m_cos(a), 0, m_sin(a)}; mb.vert(P(r1, a, seat), nm, conc); mb.vert(P(r1, a, seat - 0.8), nm, conc); } for (int i = 0; i < N; i++) { const u32 v = v0 + (u32)i * 2; mb.tri(v, v + 2, v + 3); mb.tri(v, v + 3, v + 1); } }
        ring(p.r, p.floor, p.r, seat, low, conc, N);
        // the floor, falling a little to the middle; the ring the bridge's ends run on, a rail on a concrete curb
        const double rr = p.r - 1.15, fl = p.floor; ring(0.3, fl - 0.10, p.r, fl, bed, bed, N);
        { const double c0 = rr - 0.42, c1 = rr + 0.42, yc = fl + 0.14; ring(c0, yc, c1, yc, low, low, N);
          auto side = [&](double r, double y0, double y1, double out, Col c) { const u32 v0 = (u32)mb.v.n; for (int i = 0; i <= N; i++) { const double a = PI2 * i / N; const V3 nm = {out * m_cos(a), 0, out * m_sin(a)}; mb.vert(P(r, a, y1), nm, c); mb.vert(P(r, a, y0), nm, c); } for (int i = 0; i < N; i++) { const u32 v = v0 + (u32)i * 2; if (out > 0) { mb.tri(v, v + 2, v + 3); mb.tri(v, v + 3, v + 1); } else { mb.tri(v, v + 3, v + 2); mb.tri(v, v + 1, v + 3); } } };
          side(c0, fl - 0.12, yc, -1, scale(low, 0.8)); side(c1, fl - 0.12, yc, 1, scale(low, 0.8));
          side(rr - 0.035, yc, yc + 0.15, -1, web); side(rr + 0.035, yc, yc + 0.15, 1, web); ring(rr - 0.035, yc + 0.15, rr + 0.035, yc + 0.15, head, head, N); }
        // the pivot, and what of the bridge the model has not
        const V3 c = P(0, 0, 0), t = {p.tx, 0, p.tz}, r = cross(t, up); const double deck = rail - RAIL_H, under = p.under; auto Q = [&](double l, double a, double y) { V3 q = c + r * l + t * a; q.y = y - anchor.y; return q; };
        auto box = [&](double l0, double l1, double a0, double a1, double y0, double y1, Col col) {
            const V3 a = Q(l0, a0, y0), b = Q(l1, a0, y0), d = Q(l1, a1, y0), e = Q(l0, a1, y0), h = up * (y1 - y0);
            face4(mb, a + h, b + h, d + h, e + h, up, col); face4(mb, a, b, b + h, a + h, t * -1.0, scale(col, 0.85)); face4(mb, e, d, d + h, e + h, t, scale(col, 0.85)); face4(mb, a, e, e + h, a + h, r * -1.0, scale(col, 0.92)); face4(mb, b, d, d + h, b + h, r, scale(col, 0.92));
        };
        box(-1.15, 1.15, -1.15, 1.15, fl - 0.2, under - 0.95, conc); box(-0.55, 0.55, -0.55, 0.55, under - 0.95, under - 0.55, iron);
        const double half = p.half, tip = p.r - 0.12;
        for (int sd = -1; sd <= 1; sd += 2) {
            // a girder under each rail, deepest over the pivot
            const double l0 = sd * 0.75 - 0.16, l1 = sd * 0.75 + 0.16, e = half - 0.9, d0 = under - 0.95, d1 = under - 0.42;
            for (int en = -1; en <= 1; en += 2) {
                for (int f = 0; f < 2; f++) { const double l = f ? l1 : l0; face4(mb, Q(l, 0, d0), Q(l, en * 3.0, d0), Q(l, en * 3.0, under + 0.02), Q(l, 0, under + 0.02), r * (f ? 1.0 : -1.0), iron); face4(mb, Q(l, en * 3.0, d0), Q(l, en * e, d1), Q(l, en * e, under + 0.02), Q(l, en * 3.0, under + 0.02), r * (f ? 1.0 : -1.0), iron); }
                face4(mb, Q(l0, 0, d0), Q(l1, 0, d0), Q(l1, en * 3.0, d0), Q(l0, en * 3.0, d0), up * -1.0, iron); face4(mb, Q(l0, en * 3.0, d0), Q(l1, en * 3.0, d0), Q(l1, en * e, d1), Q(l0, en * e, d1), up * -1.0, iron);
                face4(mb, Q(l0, en * e, d1), Q(l1, en * e, d1), Q(l1, en * e, under + 0.02), Q(l0, en * e, under + 0.02), t * (double)en, iron);
            }
            // the rail, over the deck's ends to the coping
            const double x = sd * (1.435 / 2 + 0.035);
            face4(mb, Q(x - 0.035, -tip, rail), Q(x + 0.035, -tip, rail), Q(x + 0.035, tip, rail), Q(x - 0.035, tip, rail), up, head);
            for (int f = -1; f <= 1; f += 2) { const V3 n = normalize(r * (double)f + up * 0.15); face4(mb, Q(x + f * 0.06, -tip, deck), Q(x + f * 0.06, tip, deck), Q(x + f * 0.035, tip, rail), Q(x + f * 0.035, -tip, rail), n, web); }
        }
        for (int en = -1; en <= 1; en += 2) {                            // at each end a cross beam under the deck, its two wheels on the ring, and the deck's last half metre
            const double a = en * rr; box(-1.45, 1.45, m_min(a - 0.28, a + 0.28), m_max(a - 0.28, a + 0.28), fl + 0.75, under - 0.02, iron);
            for (int sd = -1; sd <= 1; sd += 2) { const double y0 = fl + 0.29, R = 0.34; for (int f = -1; f <= 1; f += 2) { const V3 m = Q(sd * 1.0, a + f * 0.06, y0 + R); const u32 v = mb.vert(m, t * (double)f, web); for (int q = 0; q <= 12; q++) { const double g = PI2 * q / 12; mb.vert(m + r * (R * m_cos(g)) + up * (R * m_sin(g)), t * (double)f, web); } for (int q = 1; q <= 12; q++) { if (f > 0) mb.tri(v, v + q, v + q + 1); else mb.tri(v, v + q + 1, v + q); } } }
            box(-1.6, 1.6, m_min(en * half, en * tip), m_max(en * half, en * tip), under + 0.35, deck - 0.01, rgb(0.27, 0.21, 0.155));
        }
    }
}
enum { STEP_NEAR, STEP_CUTS, STEP_GROUND, STEP_TRACK, STEP_SIDE, STEP_WORKS, STEP_STREETS, STEP_PAVED, STEP_STREET, STEP_GREEN, STEP_FARM, STEP_LOTS, STEP_BUILDINGS, STEP_PACK, STEP_HAND, STEP_PUT, SECTION_STEPS };
static const int STEP_SHARES[SECTION_STEPS] = {2, 1, 1, 5, 8, 1, 8, 1, 1, 3, 4, 8, 8, 1, 1, 1};      // (after 0.2.99: finer, the tracks about the section a step of their own)
const int PACK_AT_ONCE = 160000;                                 // (vertices: a frame's share of the packing)
// (bytes: a frame's share of what is handed to the graphics card. After 0.2.99: a section went over whole in the frame that put it in
// its place, 1 to 2 MB of it as the line was then and 3 to 7 north of Lake Bluff since the farms, the woods and the camps, and at 85 mph the
// picture caught at every one, every five seconds. The largest takes half a second so)
const int HAND_AT_ONCE = 262144;
struct SectionWork { int idx, step, share; bool on, full, keepBase, split; Vec<RoadCut> cuts; MeshBuilder mb, lt, nb, fb, wm, bm, lt2, nb2, fb2, cb; WideBand* bands; Vec<signed char> code; V3 cropLo, cropHi; };
static SectionWork WORK;                                         // the section being built in a run
static void section_begin(SectionWork& j, int idx, bool full, bool keepBase) {      // (it holds nothing: new, or its last section put in its place or let go)
    j.idx = idx; j.step = j.share = 0; j.on = true; j.full = full; j.keepBase = keepBase; j.split = quality().fullAhead < QUALITY_ALL || WORLD_SPLIT_TEST; j.bands = nullptr;
}
static MeshBuilder* const WORK_MESH[10] = {&WORK.mb, &WORK.lt, &WORK.nb, &WORK.fb, &WORK.wm, &WORK.bm, &WORK.lt2, &WORK.nb2, &WORK.fb2, &WORK.cb};
static void section_drop() {                                     // let go, unfinished
    if (!WORK.on) return;
    for (MeshBuilder* b : WORK_MESH) b->clear();
    if (!WORK.keepBase) { stand_drop(WORK.idx); frogs_drop(WORK.idx); }
    WORK.cuts.release(); WORK.code.release();
    if (WORK.bands) el_free(WORK.bands);
    WORK.bands = nullptr; WORK.on = false; WFILL.n = 0; FIELD_TRIS.n = 0;
}
static void section_free(World& w, Section& sec, bool keepBase = false);
int WORLD_DID[3];                                                // (the tools: what the last world_update built: a section, its step and share; or a far tile, -1 and which; or a street made ready, -3, which and of how many points)
// The next step of a section, or the next share of it. False: there was nothing for it to do.
static bool section_step(World& w, SectionWork& j) {
    WORLD_DID[0] = j.idx; WORLD_DID[1] = j.step; WORLD_DID[2] = j.share;
    const RouteData& rd = *w.route; const SceneData& sc = *w.scene; const int idx = j.idx, share = j.share, of = STEP_SHARES[j.step];
    LEAN = !j.full; building_lean(LEAN);
    const bool split = j.split, base = !j.keepBase; const double s0 = idx * SECTION_LEN; const V3 anchor = route_frame(rd, s0).p;
    MeshBuilder &mb = j.mb, &lt = j.lt, &nb = j.nb, &fb = j.fb, &wm = j.wm, &bm = j.bm, &lt2 = j.lt2, &nb2 = j.nb2, &fb2 = j.fb2;
    MeshBuilder &B = split ? bm : mb, &L2 = split ? lt2 : lt, &N2 = split ? nb2 : nb, &F2 = split ? fb2 : fb;
    auto tris = [&]() { return (long)(mb.io.n + mb.ib.n + wm.io.n + wm.ib.n + bm.io.n + bm.ib.n) / 3; };
    const long trisAt = tris(); long partLast = trisAt; double partT = WORLD_CLOCK ? WORLD_CLOCK() : 0;
    auto part = [&](int k) { const long now = tris(); WORLD_PART_TRIS[k] += now - partLast; partLast = now; if (WORLD_CLOCK) { const double t = WORLD_CLOCK(); WORLD_PART_MS[k] += t - partT; partT = t; } };
    bool worked = false, more = false;                           // (it did something, whatever it added; this share is to go on in the next frame)
    switch (j.step) {
    case STEP_NEAR:
        if (share == 1) { frogs_find(rd, idx); worked = true; break; }
        if (base) road_memo_window(w, idx);                      // (one made again in its other form asks for no street, and leaves those made ready for the next as they are)
        tracks_near_build(w, idx); worked = true;
        part(0);
        break;
    case STEP_CUTS:
        if (base && &j == &WORK && road_memo_ahead(w, idx)) { worked = more = true; break; }      // (what of its streets the frames before have not made ready comes first, a few a frame)
        if (base) { gather_cuts(w, idx, j.cuts, true); worked = true; }
        part(0);
        break;
    case STEP_GROUND:
        if (base) { const int ia = B.io.n; build_terrain(B, rd, anchor, s0, j.cuts); audit_tris(B, ia, B.io.n, anchor, 0); }
        j.cuts.release(); part(0);
        break;
    case STEP_TRACK:
        if (share == 0) build_track(mb, rd, anchor, s0, nullptr, 1);
        if (share == 1) for (int k = 0; k < ROUTE_TRACKS; k++) build_track(mb, rd, anchor, s0, LAT_TRK[k], 2 + k);
        part(1); if (share == 2 && base) retaining_walls(B, rd, anchor, s0);
        part(2); if (share == 3 && base) build_fixtures(B, nb, fb, rd, anchor, s0);
        part(3); if (share == 4 && base) build_towers(B, nb, fb, w, idx, anchor);
        part(4);
        break;
    case STEP_SIDE: build_branches(mb, N2, F2, w, idx, anchor, share, of); part(5); break;
    case STEP_WORKS:
        if (base) harrison_spans(B, w, idx, anchor);
        part(2); if (base) build_old_platforms(B, w, idx, anchor); part(6);
        if (base) {
            build_portal(B, w, idx, anchor);
            rail_abutments(B, rd, anchor, s0);
            bridge_piers(B, rd, anchor, s0); build_trestle(B, rd, anchor, s0);
            subway_decks(B, rd, anchor, s0);
            street_abutments(B, w, idx, anchor);
            bridge_works(B, w, idx, anchor);
            build_culverts(B, w, idx, anchor);
            build_turn_pits(B, w, idx, anchor);
        }
        part(2);
        break;
    case STEP_STREETS: if (base) build_roads(B, lt, w, idx, anchor, share, of); part(7); break;
    case STEP_PAVED: if (base) build_paved_places(B, w, idx, anchor); part(8); break;
    case STEP_STREET:
        if (base && (s0 + SECTION_LEN > ROUTE_STREET0 - 20 || line_street_overlaps(s0 - 20, s0 + SECTION_LEN + 20))) build_street(B, lt, w, idx, anchor);
        part(8);
        break;
    case STEP_GREEN:
        if (share == 0) build_trees(mb, w, idx, anchor);
        part(9); if (share == 1) build_stones(mb, w, idx, anchor);
        part(10); if (share == 2 && base) { const int ia = B.io.n; build_water(B, anchor); audit_tris(B, ia, B.io.n, anchor, 1); }
        if (share == 2) WFILL.n = 0;
        part(11);
        break;
    case STEP_FARM: if (base) { build_farmland(B, j.cb, w, idx, anchor, share, of); if (share == of - 1) builder_box(j.cb, section_axis(rd, idx), j.cropLo, j.cropHi); } part(9); break;
    case STEP_LOTS:
        if (idx < sc.nsec) {                                     // (shared out by their cars and their ground: one lot downtown is 17 rows, 1,650 cars)
            const int l0 = sc.lotSec[idx], l1 = sc.lotSec[idx + 1]; int all = 0, at = 0;
            auto takes = [&](const SceneLot& L) { return L.ncars + (int)(L.hl * L.hw / 25) + 1; };      // (a car's worth is 100 m2 of its ground)
            for (int l = l0; l < l1; l++) all += takes(sc.lots[l]);
            for (int l = l0; l < l1; l++) { const int k = all ? at * of / all : 0; at += takes(sc.lots[l]); if ((k < of ? k : of - 1) == share && !lot_on_track(sc, l)) lot_emit(mb, w, sc.lots[l], anchor); }
        }
        part(12);
        break;
    case STEP_BUILDINGS: {
        if (idx >= sc.nsec) break;
        const int b0 = sc.bldSec[idx], count = sc.bldSec[idx + 1] - b0;
        street_segs_gather(w, idx); building_faces_street = faces_street; PARTY_OF = w.scene; building_party = party_edges; if (LAND_FOR != w.scene || LAND_GEN != LINE_GEN) landings(w); building_floor = tender_floor;
        build_farms(mb, &L2, w, idx, anchor, share, of);
        if (share == of - 1) build_camps(mb, w, idx, anchor);
        if (!w.roam)
            for (int b = share_at(count, share, of); b < share_at(count, share + 1, of); b++) {
                const float* pts = sc.bpts + sc.blds[b0 + b].first * 2;
                if (building_shown(w, sc.blds[b0 + b], pts)) building_emit(mb, rd, sc.blds[b0 + b], pts, anchor, w.showConfidence, w.season.snow, &L2);
            }
        // Where the eye roams, the buildings a train does not pass closely go into a mesh of their own, band by band, so
        // that the eye coming to a band can have it modelled in full in its place (world_eye). The rest go into the
        // section's own mesh as ever, in the first share; then the bands on each side of the line in one more.
        else if (!share) {
            int far = 0; j.code.reserve(count + 1);
            for (int b = 0; b < count; b++) {
                const float* pts = sc.bpts + sc.blds[b0 + b].first * 2; const bool shown = building_shown(w, sc.blds[b0 + b], pts);
                j.code.push((signed char)(shown ? building_band(w, sc.blds[b0 + b], pts) : -2)); if (j.code[b] >= 0) far++;
                if (j.code[b] == -1) building_emit(mb, rd, sc.blds[b0 + b], pts, anchor, w.showConfidence, w.season.snow, &L2);
            }
            if (far) { j.bands = (WideBand*)el_alloc(sizeof(WideBand) * 2 * WIDE_BANDS); memset((void*)j.bands, 0, sizeof(WideBand) * 2 * WIDE_BANDS); }
        } else if (j.bands) {
            const V3 axis = section_axis(rd, idx);
            for (int c = share_at(2 * WIDE_BANDS, share - 1, of - 1); c < share_at(2 * WIDE_BANDS, share, of - 1); c++) {
                WideBand& bd = j.bands[c]; const int v0 = wm.v.n; bd.first = wm.io.n;
                for (int b = 0; b < count; b++) if (j.code[b] == c) building_emit(wm, rd, sc.blds[b0 + b], sc.bpts + sc.blds[b0 + b].first * 2, anchor, w.showConfidence, w.season.snow, &L2);
                bd.count = wm.io.n - bd.first;
                V3 lo, hi; builder_box(wm, axis, lo, hi, v0);
                bd.lo[0] = (float)lo.x; bd.lo[1] = (float)lo.y; bd.lo[2] = (float)lo.z; bd.hi[0] = (float)hi.x; bd.hi[1] = (float)hi.y; bd.hi[2] = (float)hi.z;
            }
        }
        if (share == of - 1) j.code.release();
        part(13);
        break; }
    case STEP_PACK: more = !(mb.pack(PACK_AT_ONCE) && wm.pack(PACK_AT_ONCE) && bm.pack(PACK_AT_ONCE) && j.cb.pack(PACK_AT_ONCE)); worked = true; break;
    case STEP_HAND: {
        if (&j != &WORK) break;                                  // (built whole, it is handed over whole: finish(), below)
        int most = HAND_AT_ONCE; more = !(mb.hand(most) && wm.hand(most) && bm.hand(most) && j.cb.hand(most) && nb.hand(most) && fb.hand(most) && nb2.hand(most) && fb2.hand(most)); worked = true;      // (the lamplight, whose box is measured below, goes over then: it is small)
        break; }
    default: {
        Section& sec = w.sections[idx];
        if (j.keepBase) section_free(w, sec, true);              // (its other form, in place until now)
        sec.anchor = anchor; sec.full = j.full; sec.lightT = section_axis(rd, idx); sec.bands = j.bands; j.bands = nullptr;
        sec.mesh = mb.finish();
        sec.wide = wm.finish();
        if (base) {
            sec.base = bm.finish(); sec.crops = j.cb.finish(); sec.cropLo = j.cropLo; sec.cropHi = j.cropHi;
            builder_box(lt, sec.lightT, sec.lightLo, sec.lightHi);      // the box that holds its lamplight, lying along the track here
            sec.lightLo = sec.lightLo - V3{0.5, 0.5, 0.5}; sec.lightHi = sec.lightHi + V3{0.5, 0.5, 0.5};
            sec.lights = lt.finish();
            sec.lodNear = nb.finish();
            sec.lodFar = fb.finish();
        }
        if (split) {
            // (a lean section has no lamplight but its streets': lamplight fades out 380 m from the eye, and a section is lean
            // only much further off than that; world_update. The buildings' lamps themselves are in the mesh, and light as ever.)
            if (LEAN) lt2.clear();
            builder_box(lt2, sec.lightT, sec.light2Lo, sec.light2Hi);
            sec.light2Lo = sec.light2Lo - V3{0.5, 0.5, 0.5}; sec.light2Hi = sec.light2Hi + V3{0.5, 0.5, 0.5};
            sec.lights2 = lt2.finish();
            sec.lodNear2 = nb2.finish();
            sec.lodFar2 = fb2.finish();
        }
        w.buildsTotal++;
        if (base) { sec.loaded = true; w.loadedCount++; }
        j.on = false; worked = true;
        break; }
    }
    LEAN = false; building_lean(false);
    if (j.step < STEP_PACK) worked = worked || tris() != trisAt;
    if (!more && ++j.share >= of) { j.step++; j.share = 0; }
    return worked;
}
static void build_section(World& w, int idx, bool full, bool keepBase = false) {      // all its steps, here and now
    SectionWork j; section_begin(j, idx, full, keepBase);
    while (j.on) section_step(w, j);
}

// ---- the far lake's shore ----
// Where the lake begins at z for the great sheet that lies out to the horizon (src/sim.cpp, build_far_ground), 60 m inland of the water's edge, where the tiles' own ground hides it: read off the wide grid every 200 m, from
// each row's end westward over the water, piers, breakwaters and islands of up to 250 m left aside. A row that does not reach the lake has none of its own: there the shore goes by a rough line, good to a few hundred
// metres, which lies beyond the ground that is drawn. The tiles lay the lake's surface only near the shore and leave the open lake to the great sheet (build_tile): two sheets, one with the near haze and one
// with the far, showed every tile's edge as a step in the blue.
static const double SHORE_ROUGH[][2] = {{12713, 35505}, {10800, 29700}, {9500, 28400}, {8750, 27150}, {8050, 26150}, {7850, 25400}, {7700, 24398}, {5093, 15512}, {3768, 10514}, {3106, 6293}, {1946, 3849}, {1449, 1850}, {952, -38}, {290, -3926},
                                        {-704, -6703}, {-4017, -9702}, {-6502, -12812}, {-9401, -18365}, {-12134, -26140}, {-11720, -37803},
                                        {-10726, -42246}, {-10395, -52243}, {-11389, -62795}, {-10561, -73347}, {-8738, -78900}, {-6916, -84454}, {-12300, -91119}, {-14453, -98894},
                                        {-16276, -106669}, {-18263, -112223}, {-16772, -115555}, {-15944, -122219}, {-17932, -136659}};      // on up the Wisconsin shore to north of Milwaukee
const int SHORE_ROWS = 8, SHORE_N = sizeof(SHORE_ROUGH) / sizeof(SHORE_ROUGH[0]);
static Vec<float> SHORE_X; static int SHORE_GEN = -1;
static double shore_rough(double z) { int k = 0; while (k + 2 < SHORE_N && SHORE_ROUGH[k + 1][1] > z) k++; const double *a = SHORE_ROUGH[k], *b = SHORE_ROUGH[k + 1], t = m_clamp((z - a[1]) / (b[1] - a[1]), 0, 1); return a[0] + (b[0] - a[0]) * t; }
static void shore_read(const RouteData& rd) {
    if (SHORE_GEN == LINE_GEN && SHORE_X.n) return;
    SHORE_GEN = LINE_GEN; SHORE_X.n = 0;
    for (int j = 0; j < rd.gnz; j += SHORE_ROWS) {
        const int first = rd.grow0[j], last = rd.gnx - 1; int at = -1, dry = 0; auto wet = [&](int i) { return grid_at(rd, i, j) * 0.1 + rd.gbase < LAKE_LEVEL; };
        if (wet(last)) for (int i = last; i >= first && dry <= 10; i--) { if (wet(i)) { at = i; dry = 0; } else dry++; }
        SHORE_X.push(at > first ? (float)(rd.gx0 + at * rd.gstep - 60) : 1e9f);
    }
}
double world_shore(const RouteData& rd, double z, bool* own) {
    shore_read(rd); const double f = (z - rd.gz0) / (rd.gstep * SHORE_ROWS); const int k = (int)m_floor(f); if (own) *own = false;
    if (k < 0 || k + 1 >= SHORE_X.n || SHORE_X[k] > 1e8f || SHORE_X[k + 1] > 1e8f) return shore_rough(z);
    if (own) *own = true; return SHORE_X[k] + (SHORE_X[k + 1] - SHORE_X[k]) * (f - k);
}
void world_shore_span(double& north, double& south) { north = SHORE_ROUGH[SHORE_N - 1][1]; south = SHORE_ROUGH[0][1]; }

// ---- distant ground ----
static double tile_x(const World& w, int i) { return w.route->gx0 + i * TILE_CELLS * w.route->gstep; }
static double tile_z(const World& w, int j) { return w.route->gz0 + j * TILE_CELLS * w.route->gstep; }
static void build_tile(World& w, int ti, int tj) {
    const RouteData& rd = *w.route;
    Tile& t = w.tiles[tj * w.ntx + ti];
    const int N = TILE_CELLS + 1, i0 = ti * TILE_CELLS, j0 = tj * TILE_CELLS;
    t.anchor = {tile_x(w, ti), rd.gbase, tile_z(w, tj)};
    MeshBuilder mb;
    bool nearTrack[N * N], wetNode[N * N]; double OFF[N * N];    // (how far from our track, along the line; 1e9 beyond its ends)
    // The tile's nodes and two more each way, as they are drawn: the data's ground, the lake's bed where the data has the
    // lake (below), the Harrison Street yard's bed; and then brought under every mapped water body whose outline passes
    // (water_caps: two more each way, so that neighbouring tiles make the same of the nodes they share and of the slopes
    // at them).
    const int M = N + 4;
    V3 LP[M * M]; float LV[M * M], Y0[M * M]; bool lakeNode[M * M];
    for (int j = 0; j < M; j++)
        for (int i = 0; i < M; i++) LP[j * M + i] = wide_node(rd, i0 + i - 2, j0 + j - 2, &lakeNode[j * M + i]);
    for (int k = 0; k < M * M; k++) Y0[k] = (float)LP[k].y;
    const bool watery = water_caps(rd, M, M, LP, nullptr, nullptr, LV);
    bool pit = false; for (int k = 0; k < M * M && watery; k++) pit = pit || (LV[k] < 1e29f && LP[k].y < LAKE_SURFACE - 4);      // (pit: a node brought down far under a mapped water close behind its bank)
    // (the slope at a node, for its light and its colour, is the data's ground's as ever, and the bed's where the water has lowered it)
    auto H = [&](int i, int j) { const int k = (j - j0 + 2) * M + (i - i0 + 2); return grid_at(rd, i, j) * 0.1 - (Y0[k] - LP[k].y); };
    double end = strip_end(rd); float away[N * N]; const bool beach = !SE.snow && shore_beach(LP[2 * M + 2].x, LP[2 * M + 2].z, N, away);      // (the lake's beach of 1950: shore_land.h)
    for (int j = 0; j < N; j++)
        for (int i = 0; i < N; i++) {
            int gi = i0 + i, gj = j0 + j;
            double x = rd.gx0 + gi * rd.gstep, z = rd.gz0 + gj * rd.gstep;
            V3 n = normalize(V3{H(gi - 1, gj) - H(gi + 1, gj), 2 * rd.gstep, H(gi, gj - 1) - H(gi, gj + 1)});
            double s, lat;
            route_locate(rd, x, z, s, lat);
            // Lake Michigan: the elevation data gives its surface, dead level and lower than any land here
            // Under water the ground is the bed, drawn below the surface and in the ground's own colour, so
            // that every bank is ground-coloured down to the water's edge. The water is a flat sheet laid
            // over it (below for the lake and all that stands at its level; build_water for mapped bodies).
            // On the lake's edge of 1950 (route.h: shore1950_zone) the bed rises to the water's edge where the lake is to end
            // and the beach on from there: the lake there is all that lies below the surface as it is drawn, and the beach is sand
            // (beyond its ends, where it goes over into today's shore, the lake there is what lies below a level going over to LAKE_LEVEL)
            double sw; const int sz = shore1950_zone(x, z, &sw);
            const bool lake = lakeNode[(j + 2) * M + i + 2];
            wetNode[j * N + i] = lake;
            double steep = m_clamp((1 - n.y) * 6, 0, 1);
            // (under a mapped water body the ground is the land's own colour, as beside it: the water's surface alone is blue; and so is the lake's bed at the lakefront: far_city.h, cover)
            Col gc = t.bare ? SE.snow ? rgb(0.84, 0.86, 0.90) : fields_far() : lake && !far_cover(x, z) ? grass(hash2(gi, gj), hash2(gi / 3, gj / 3 + 9), steep, prairie(s)) : ground_colour(x, z, s, hash2(gi, gj), hash2(gi / 3, gj / 3 + 9), steep);
            if (sz >= 2 && !SE.snow) gc = blend(gc, beach_sand(hash2(gi, gj), H(gi, gj) + rd.gbase - LAKE_SURFACE), sw);
            if (beach && !lake) gc = world_sandy(gc, away[j * N + i], LP[(j + 2) * M + i + 2].y - LAKE_SURFACE);
            mb.vert(V3{x - t.anchor.x, LP[(j + 2) * M + i + 2].y - rd.gbase, z - t.anchor.z}, n, gc);
            bool nr = false;
            if (t.near) { nr = s >= 40 && s <= end - 40 && m_abs(lat) < TILE_IN; }      // the strip stops at the ends of the line
            nearTrack[j * N + i] = nr; OFF[j * N + i] = s >= 40 && s <= end - 40 ? m_abs(lat) : 1e9;
        }
    Vec<V3> fill; FieldMesh fm = {&mb, t.anchor, {}, {}};
    const bool farm = fields_in(LP[2 * M + 2].x, LP[2 * M + 2].z, LP[(N + 1) * M + N + 1].x, LP[(N + 1) * M + N + 1].z);
    auto lay = [&](int a, int b, int c, int la, int lb, int lc) {                 // farm land (fields.h): cut along the fields' edges
        if (!farm) { mb.tri((u32)a, (u32)b, (u32)c); return; }
        const u32 ix[3] = {(u32)a, (u32)b, (u32)c}; const V3 Q[3] = {LP[la], LP[lb], LP[lc]}; field_tri(fm, ix, Q);
    };
    // The squares that a railroad's cutting runs through (track_cut, RAIL_DUG) are laid in DUG_N by DUG_N pieces: the square's own two triangles as its neighbours have them, with the cutting in them. Where it crosses a square's
    // edge the square beyond is laid so too, so no seam opens; the ground about it keeps its height, its light and its colour, and a field lies up to the cutting's rim.
    // The depth of it is worked out once for the whole tile, on the net of those pieces and DUG_M more each way, track by track over the places each can reach: a yard of a dozen tracks asked for place by place took 80 ms.
    const int DUG_N = 10, DUG_W = TILE_CELLS * DUG_N + 1 + 2 * DUG_M; static float DUG_D[DUG_W * DUG_W], DUG_S[DUG_W * DUG_W], DUG_H[DUG_W * DUG_W];      // (how far the nearest track is, and then the depth; the weights; the heights)
    const double tx0 = LP[2 * M + 2].x, tz0 = LP[2 * M + 2].z, size = TILE_CELLS * rd.gstep, st = rd.gstep / DUG_N; bool dug = false; cut_index();
    for (int pass = 0; pass < 2; pass++)
        for (int k = CNPLAIN; k < CNDUG; k++) {
            const YardSeg& g = CSEG[k]; const double far = DUG_M * st + DUG_OUT;
            if (m_max(g.ax, g.bx) < tx0 - far || m_min(g.ax, g.bx) > tx0 + size + far || m_max(g.az, g.bz) < tz0 - far || m_min(g.az, g.bz) > tz0 + size + far) continue;
            if (!dug) { dug = true; for (int q = 0; q < DUG_W * DUG_W; q++) { DUG_D[q] = 1e9f; DUG_S[q] = DUG_H[q] = 0; } }
            auto at = [&](double v, double o) { return m_clamp((v - o) / st + DUG_M, 0, DUG_W - 1); };
            const int p0 = -(int)m_floor(-at(m_min(g.ax, g.bx) - DUG_OUT, tx0)), p1 = (int)m_floor(at(m_max(g.ax, g.bx) + DUG_OUT, tx0)), q0 = -(int)m_floor(-at(m_min(g.az, g.bz) - DUG_OUT, tz0)), q1 = (int)m_floor(at(m_max(g.az, g.bz) + DUG_OUT, tz0));
            const double dx = g.bx - g.ax, dz = g.bz - g.az, l2 = dx * dx + dz * dz;
            for (int q = q0; q <= q1; q++) for (int p = p0; p <= p1; p++) {
                const double x = tx0 + (p - DUG_M) * st, z = tz0 + (q - DUG_M) * st, u = l2 > 1e-9 ? m_clamp(((x - g.ax) * dx + (z - g.az) * dz) / l2, 0, 1) : 0, ex = g.ax + dx * u - x, ez = g.az + dz * u - z, d = m_sqrt(ex * ex + ez * ez); const int c = q * DUG_W + p;
                if (!pass) { if (d < DUG_D[c]) DUG_D[c] = (float)d; }
                else if (d < DUG_D[c] + BED_NEAR) { const double wgt = bed_weight(d); DUG_S[c] += (float)wgt; DUG_H[c] += (float)((g.ay + (g.by - g.ay) * u - rd.gbase) * wgt); }
            }
        }
    auto land = [&](int p, int q) {                                  // the squares' own height at a place of that net (beyond the tile's edge from the nodes beyond it)
        const int i = (p + 2 * DUG_N - DUG_M) / DUG_N, j = (q + 2 * DUG_N - DUG_M) / DUG_N; const double u = (p + 2 * DUG_N - DUG_M) % DUG_N / (double)DUG_N, v = (q + 2 * DUG_N - DUG_M) % DUG_N / (double)DUG_N;
        const int i1 = u > 0 ? i + 1 : i, j1 = v > 0 ? j + 1 : j; const double ha = LP[j * M + i].y, hb = LP[j * M + i1].y, hd = LP[j1 * M + i].y, he = LP[j1 * M + i1].y; return u >= v ? ha + (hb - ha) * u + (he - hb) * v : ha + (hd - ha) * v + (he - hd) * u;
    };
    if (dug) for (int q = 0; q < DUG_W; q++) for (int p = 0; p < DUG_W; p++) { float& d = DUG_D[q * DUG_W + p]; if (d >= DUG_OUT) { d = 0; continue; } const double h = land(p, q), y = dug_bed(DUG_H[q * DUG_W + p] / DUG_S[q * DUG_W + p] + rd.gbase, d); d = y < h ? (float)(y - h) : 0; }
    // A level yard's floor (BED_GRADED) the same way, over the cuttings: bed_cut, track by track.
    Vec<BedAt> BED; bool lakes = false; for (int k = 0; k < M * M; k++) lakes = lakes || lakeNode[k];
    for (int round = 0; round < 2; round++)
        for (int k = CNDUG; k < CNBED; k++) {
            const YardSeg& g = CSEG[k]; const double far = DUG_M * st + BED_OUT;
            if (m_max(g.ax, g.bx) < tx0 - far || m_min(g.ax, g.bx) > tx0 + size + far || m_max(g.az, g.bz) < tz0 - far || m_min(g.az, g.bz) > tz0 + size + far) continue;
            if (!BED.n) { BedAt none; none.clear(); BED.reserve(DUG_W * DUG_W); for (int q = 0; q < DUG_W * DUG_W; q++) BED.push(none); }
            auto at = [&](double v, double o) { return m_clamp((v - o) / st + DUG_M, 0, DUG_W - 1); };
            const int p0 = -(int)m_floor(-at(m_min(g.ax, g.bx) - BED_OUT, tx0)), p1 = (int)m_floor(at(m_max(g.ax, g.bx) + BED_OUT, tx0)), q0 = -(int)m_floor(-at(m_min(g.az, g.bz) - BED_OUT, tz0)), q1 = (int)m_floor(at(m_max(g.az, g.bz) + BED_OUT, tz0));
            const double dx = g.bx - g.ax, dz = g.bz - g.az, l2 = dx * dx + dz * dz;
            for (int q = q0; q <= q1; q++) for (int p = p0; p <= p1; p++) {
                const double x = tx0 + (p - DUG_M) * st, z = tz0 + (q - DUG_M) * st, u = l2 > 1e-9 ? m_clamp(((x - g.ax) * dx + (z - g.az) * dz) / l2, 0, 1) : 0, ex = g.ax + dx * u - x, ez = g.az + dz * u - z, h = g.ay + (g.by - g.ay) * u - rd.gbase;
                BedAt& b = BED[q * DUG_W + p]; if (round) b.second(ex, ez, h); else b.first(ex, ez, h);
            }
        }
    const bool floor = BED.n > 0;
    if (floor) {
        if (!dug) { dug = true; for (int q = 0; q < DUG_W * DUG_W; q++) DUG_D[q] = 0; }
        for (int q = 0; q < DUG_W; q++) for (int p = 0; p < DUG_W; p++) {
            const int c = q * DUG_W + p; BedAt& b = BED[c]; if (!b.near()) continue; const double x = tx0 + (p - DUG_M) * st, z = tz0 + (q - DUG_M) * st;
            const int oi = (int)m_clamp((p - DUG_M) / DUG_N, 0, TILE_CELLS - 1), oj = (int)m_clamp((q - DUG_M) / DUG_N, 0, TILE_CELLS - 1); const double* const o = OFF + oj * N + oi; double own = 1;
            if (m_min(m_min(o[0], o[1]), m_min(o[N], o[N + 1])) < BED_WHOLE + 50) { double s, lat; route_locate(rd, x, z, s, lat); own = bed_ours(beside_ours(rd, s, lat)); if (own <= 0) continue; }      // (far from our line all of it is the yard's)
            const double h = land(p, q), y = h + DUG_D[c];
            // (in the water the bank goes on down under it, whatever shelf the land has there: ended on that, its edge ran along the water's in teeth. But not where the land's own bank stands before it)
            if (const double bed = b.bed() + rd.gbase, bank = bed_bank(bed, b.d), top = LAKE_SURFACE + 0.08; (watery || lakes) && h < top + 0.1 && bank < top && bank > top - 6 && (h < LAKE_SURFACE || in_water(x, z))) {
                const double t = (b.d - (BED_IN + 1 + (bed - top) / BED_SIDE)) / (b.d * st);      // (back to where it would meet the water)
                if (land(p + (int)m_floor(b.x * t + 0.5), q + (int)m_floor(b.z * t + 0.5)) < top + 0.3) { b.wet = true; DUG_D[c] = (float)(m_max(bank, top - 1.5) - h); continue; }
            }
            DUG_D[c] = (float)(y + (b.ground(y - rd.gbase) + rd.gbase - y) * own - h);
        }
    }
    auto cut_in = [&](int i, int j) { for (int q = 0; q <= DUG_N; q++) for (int p = 0; p <= DUG_N; p++) if (m_abs(DUG_D[(j * DUG_N + DUG_M + q) * DUG_W + i * DUG_N + DUG_M + p]) > 0.02f) return true; return false; };
    // (about a yard's tracks the strip along our line lies over this ground, and the two nets cut up its banks differently: how near to one each corner lies under the strip, 1 within 45 m, 0 from 75 m on)
    float NIGH[N * N]; for (int k = 0; k < N * N; k++) {
        NIGH[k] = 0; if (!floor || OFF[k] > STRIP_HALF + 40) continue; const V3& v = LP[(k / N + 2) * M + k % N + 2]; double d2 = 1e18;
        for (int e = CNDUG; e < CNBED; e++) { const YardSeg& g = CSEG[e]; const double dx = g.bx - g.ax, dz = g.bz - g.az, l2 = dx * dx + dz * dz, u = l2 > 1e-9 ? m_clamp(((v.x - g.ax) * dx + (v.z - g.az) * dz) / l2, 0, 1) : 0, ex = g.ax + dx * u - v.x, ez = g.az + dz * u - v.z; d2 = m_min(d2, ex * ex + ez * ez); }
        NIGH[k] = (float)(1 - ease01((m_sqrt(d2) - 45) / 30));
    }
    auto wet_square = [&](int la, int lb, int ld, int le) { return (watery && (LV[la] < 1e29f || LV[lb] < 1e29f || LV[ld] < 1e29f || LV[le] < 1e29f)) || lakeNode[la] || lakeNode[lb] || lakeNode[ld] || lakeNode[le]; };
    auto dug_square = [&](int i, int j, int la, int lb, int ld, int le) {                 // laid so: true; left to its two triangles: false
        const bool wet = wet_square(la, lb, ld, le);
        if (!dug || (wet && !floor)) return false;                       // (by the water nothing is cut, but a level yard's bank may come down to it: the water lies over the square as it was)
        // (the strip's own ground, 12 cm over this one, reaches out to STRIP_HALF and has the same cutting: under it this one lies a little lower, so that the two do not flicker. About a yard's tracks, whose banks the two nets
        // cut up differently, it lies lower still, changed there or not: it came through the strip's in brown and gray shards)
        const int P0 = i * DUG_N + DUG_M, Q0 = j * DUG_N + DUG_M; const double x0 = LP[la].x, z0 = LP[la].z, *const off = OFF + j * N + i; const bool strip = off[0] < STRIP_HALF || off[1] < STRIP_HALF || off[N] < STRIP_HALF || off[N + 1] < STRIP_HALF;
        auto deep = [&](int p, int q) { const int c = (Q0 + q) * DUG_W + P0 + p; const double v = DUG_D[c]; return wet && !BED[c].wet ? m_max(v, 0.0) : v; };
        auto under = [&](int p, int q) { const double u = (double)p / DUG_N, v = (double)q / DUG_N; return m_clamp((STRIP_HALF - (off[0] * (1 - u) * (1 - v) + off[1] * u * (1 - v) + off[N] * (1 - u) * v + off[N + 1] * u * v)) / 2.5, 0, 1); }; const float* const nigh = NIGH + j * N + i;
        auto low = [&](int p, int q) { if (!strip) return 0.0; const double u = (double)p / DUG_N, v = (double)q / DUG_N, by = nigh[0] * (1 - u) * (1 - v) + nigh[1] * u * (1 - v) + nigh[N] * (1 - u) * v + nigh[N + 1] * u * v; return under(p, q) * m_max(by > 0 || m_abs(deep(p, q)) > 0.02 ? 0.15 : 0.0, wet ? 0.0 : 1.6 * by); };
        const Vertex corner[4] = {mb.v[j * N + i], mb.v[j * N + i + 1], mb.v[(j + 1) * N + i], mb.v[(j + 1) * N + i + 1]};
        return dug_lay(mb, V3{t.anchor.x, rd.gbase, t.anchor.z}, corner, DUG_N, DUG_N,
                       [&](int p, int q) { const bool in = strip && !floor && p >= 0 && q >= 0 && p <= DUG_N && q <= DUG_N && m_abs(deep(p, q)) > 0.02; return V3{x0 + p * st, land(P0 + p, Q0 + q) - (in ? 0.15 * under(p, q) : 0), z0 + q * st}; }, deep,
                       [&](const u32* ix, const V3* Q, bool cut, const double*) { if (farm && !cut) field_tri(fm, ix, Q); else mb.tri(ix[0], ix[1], ix[2]); }, floor, low);
    };
    for (int j = 0; j < TILE_CELLS; j++)
        for (int i = 0; i < TILE_CELLS; i++) {
            if (i0 + i >= rd.gnx - 1 || j0 + j >= rd.gnz - 1) continue;
            int a = j * N + i, b = a + 1, d = a + N, e = d + 1;
            const int la = (j + 2) * M + i + 2, lb = la + 1, ld = la + M, le = ld + 1;
            // the same diagonal as grid_height(); leave out what the track's own strip covers
            // (no bed under the open lake: its surface hides it from above, and at that surface's outer edge it showed from the lake as a line of land)
            if (lakeNode[la] && lakeNode[lb] && lakeNode[ld] && lakeNode[le]) continue;
            // (a square that the lake's edge of 1950 runs through: its land as far as that, and no bed beyond)
            ShoreCut cut; if (shore_square(LP[la].x, LP[la].z, cut)) {
                const int at[4] = {a, d, e, b}, lp[4] = {la, ld, le, lb}; u32 ix[8]; int n = 0;
                for (int q = 0; q < 4; q++) {
                    const int f = (q + 1) & 3; if (cut.dry[q]) ix[n++] = (u32)at[q];
                    if (cut.cut[q] < 0) continue;
                    const int dry = cut.dry[q] ? q : f; const Vertex v = mb.v[at[dry]]; const V3 o = LP[lp[q]] + (LP[lp[f]] - LP[lp[q]]) * cut.cut[q]; const Col was = {v.c[0], v.c[1], v.c[2], 255};
                    ix[n++] = mb.vert(V3{o.x - t.anchor.x, LAKE_SURFACE + 0.17 - rd.gbase, o.z - t.anchor.z}, normalize(V3{v.n[0], v.n[1] + 1.0, v.n[2]}), SE.snow || !cut.open[q] ? was : world_wet_sand(was, LP[lp[dry]].y - LAKE_SURFACE));
                }
                for (int q = 1; q + 1 < n; q++) mb.tri(ix[0], ix[q], ix[q + 1]);
                continue;
            }
            const int ours = nearTrack[a] + nearTrack[b] + nearTrack[d] + nearTrack[e];
            if (!ours && dug_square(i, j, la, lb, ld, le)) { if (watery) { water_fill(fill, LP[la], LP[le], LP[lb], LV[la], LV[le], LV[lb]); water_fill(fill, LP[la], LP[ld], LP[le], LV[la], LV[ld], LV[le]); } continue; }
            if (ours && ours < 4 && dug && (cut_in(i, j) || (floor && !wet_square(la, lb, ld, le) && NIGH[a] + NIGH[b] + NIGH[d] + NIGH[e] > 2))) continue;      // (a square half under the strip's inner part, with a cutting in it or by a yard: all of it is left to the strip, which has the cutting)
            if (!nearTrack[a] && !nearTrack[b] && !nearTrack[e]) { lay(a, e, b, la, le, lb); if (watery) water_fill(fill, LP[la], LP[le], LP[lb], LV[la], LV[le], LV[lb]); }
            if (!nearTrack[a] && !nearTrack[e] && !nearTrack[d]) { lay(a, d, e, la, ld, le); if (watery) water_fill(fill, LP[la], LP[ld], LP[le], LV[la], LV[ld], LV[le]); }
        }
    fm.release(); BED.release();
    const int auditGround = mb.io.n;
    // the mapped water bodies' surface: over what of each triangle of the ground lies under it (water_fill)
    water_emit(mb, fill, t.anchor); fill.release();
    // the lake's surface, and that of every river and harbour at its level: one flat sheet over each cell
    // of ground that has a corner under water; where the bank rises through it is the water's edge
    for (int j = 0; j < TILE_CELLS; j++)
        for (int i = 0; i < TILE_CELLS; i++) {
            if (i0 + i >= rd.gnx - 1 || j0 + j >= rd.gnz - 1) continue;
            int a = j * N + i, b = a + 1, d = a + N, e = d + 1;
            if (!(wetNode[a] || wetNode[b] || wetNode[d] || wetNode[e])) continue;
            // (not over a cell a mapped body's own surface is laid on, above: that covers all of the cell that lies under the water, and a bank
            // brought down to the water's level beside it must not be flooded by this sheet)
            { const int la = (j + 2) * M + i + 2; if (watery && !(lakeNode[la] && lakeNode[la + 1] && lakeNode[la + M] && lakeNode[la + M + 1]) && (LV[la] < 1e29f || LV[la + 1] < 1e29f || LV[la + M] < 1e29f || LV[la + M + 1] < 1e29f)) continue; }
            // (nor out on the open lake, 50 m and more from any land, where the great sheet lies: world_shore; but all over a tile that has a pit in its bed, which one saw through that sheet)
            bool out = !pit; for (int q = j; q < j + 6 && out; q++) for (int p = i; p < i + 6; p++) if (!lakeNode[q * M + p]) { out = false; break; }
            if (out) { bool own; const double gx = rd.gx0 + (i0 + i) * rd.gstep, gz = rd.gz0 + (j0 + j) * rd.gstep; if (gx > world_shore(rd, gz, &own) + 20 && own && gx > world_shore(rd, gz + rd.gstep, &own) + 20 && own) continue; }
            double x0 = rd.gx0 + (i0 + i) * rd.gstep - t.anchor.x, z0 = rd.gz0 + (j0 + j) * rd.gstep - t.anchor.z, y = LAKE_SURFACE + 0.05 - rd.gbase;
            Col c = world_water_colour(hash2(i0 + i, j0 + j)); V3 up = {0, 1, 0};
            u32 v = mb.vert(V3{x0, y, z0}, up, c); mb.vert(V3{x0 + rd.gstep, y, z0}, up, c); mb.vert(V3{x0 + rd.gstep, y, z0 + rd.gstep}, up, c); mb.vert(V3{x0, y, z0 + rd.gstep}, up, c);
            mb.tri(v, v + 2, v + 1); mb.tri(v, v + 3, v + 2);
        }
    audit_tris(mb, 0, auditGround, t.anchor, 0); audit_tris(mb, auditGround, mb.io.n, t.anchor, 1);
    t.mesh = mb.finish();
    t.loaded = true;
    w.tilesLoaded++;
}
// ---- the city beyond the two bends of the 'L' (far_city.h) ----
// A tile of it is one mesh, made in five steps, one a frame in a run: the buildings a quarter of the tile at a time, then its streets and trees. Up to FAR_PLAIN from the track the buildings have the form that
// every building away from the track has (building_emit); beyond it, where to anyone in a train a storey is less than two pixels high, the plainest (building_far; by the lake, where all are tall, none has it). A train
// has no street lamps and no lamplight on the ground there; the free camera has the lamps as lights from afar (far_glows), and what it comes close to as it looks beside a line (far_yard). Nothing of it is held or drawn but while the train is within FarCity::about of the place it is seen from.
const double FAR_PLAIN = 1200.0, FAR_PLAIN_OTHER = 800.0;      // (the second in the city about another line, most of which the houses beside the train's own hide)
const int FAR_STEPS = 5;
struct FarWork { int cell, step; bool on; MeshBuilder mb; }; static FarWork FARW;
static int far_city_at(int ti, int tj) { int on = 0; for (int k = 0; k < NFAR_CITY; k++) if (const FarCity* c = FAR_CITY[k]) for (int i = 0; i < c->ncells; i++) if (c->cells[i].ti == ti && c->cells[i].tj == tj) { on |= 1 << k; break; } return on; }      // which areas have the tile, a bit each (0: none)
static int far_first(const FarCell& C, int quarter) { int b = C.bld; for (int k = 0; k < quarter; k++) b += C.nb[k]; return b; }
// its streets, for a store's front to be laid on (building_faces_street)
static void far_segs(const FarCity& F, const FarCell& C) {
    STREET_SEGS.n = 0;
    for (int r = C.road; r < C.road + C.nroad; r++) { const SceneRoad& R = far_road(F, r); if (R.kind >= FAR_RAILROAD) continue; const float* q = F.rpts + R.first * 2; for (int i = 0; i + 1 < R.n; i++) STREET_SEGS.push(StreetSeg{q[i * 2], q[i * 2 + 1], q[i * 2 + 2], q[i * 2 + 3]}); }
}
// What the far form shows of a table: FAR_TREES of its trees, and no garage, no shed, nothing smaller than FAR_LEAST (m2)
const double FAR_TREES = 0.4, FAR_LEAST = 55.0;
static bool far_tree_shown(const SceneTree& t) { return hash2((int)m_floor(t.x * 10 + 0.5) * 31 + t.seed, (int)m_floor(t.z * 10 + 0.5)) < FAR_TREES; }
static bool far_house_shown(const SceneBuilding& B, const float* p) {      // (no garage, no shed, nothing smaller than FAR_LEAST)
    if (B.type == B_GARAGE && B.levels < 4) return false;
    double a = 0; for (int i = 0, j = B.n - 1; i < B.n; j = i++) a += (double)p[j * 2] * p[i * 2 + 1] - (double)p[i * 2] * p[j * 2 + 1];
    return m_abs(a) * 0.5 >= FAR_LEAST;
}
static void far_buildings(MeshBuilder& mb, const World& w, const FarCity& F, const FarCell& C, int quarter, V3 anchor, bool close) {
    const RouteData& rd = *w.route; const V3 from = route_frame(rd, F.seen).p; const int b0 = far_first(C, quarter); far_segs(F, C); LEAN = false; building_lean(false); building_sides(F.sides || w.roam);
    // The free camera sees them from any side: all their windows are there however far off, or the city lies dark round the houses near it (the owner, 31 December 2026: "the lights dont draw on the buildings until the camera is close").
    const bool rows = close || !F.plain || (w.roam && quality().backWindows);
    auto faces = building_faces_street; auto floor = building_floor; building_faces_street = faces_street; building_floor = nullptr;      // (no bridge tender's house is among them)
    for (int b = b0; b < b0 + C.nb[quarter]; b++) {
        const SceneBuilding& B = far_bld(F, b); const float* pts = F.bpts + B.first * 2; if (!building_shown(w, B, pts) || (!close && F.bix && !far_house_shown(B, pts))) continue;
        double x = 0, z = 0, s, lat; for (int i = 0; i < B.n; i++) { x += pts[i * 2] / B.n; z += pts[i * 2 + 1] / B.n; } route_locate(rd, x, z, s, lat);
        if (rows || m_abs(lat) < (F.bix ? FAR_PLAIN_OTHER : FAR_PLAIN)) building_emit(mb, rd, B, pts, anchor, w.showConfidence, w.season.snow, nullptr, close); else building_far(mb, rd, B, pts, anchor, from, w.showConfidence, w.season.snow);
    }
    building_faces_street = faces; building_floor = floor; building_sides(false);
}
// A sea wall, a pier or a breakwater: a flat top at one level over the lake, and its two sides and its ends down into the water.
static void far_quay(MeshBuilder& mb, const RouteData& rd, const SceneRoad& R, const float* q, V3 anchor) {
    if (R.n < 2) return; const double top = LAKE_SURFACE + R.flags * 0.1 - rd.gbase, foot = LAKE_SURFACE - 1.4 - rd.gbase, hw = R.width / 2; const Col c = snowed(rgb(0.665, 0.65, 0.60), 0.8), face = snowed(rgb(0.55, 0.53, 0.485), 0.1);
    auto at = [&](int i) { return V3{q[i * 2] - anchor.x, 0, q[i * 2 + 1] - anchor.z}; }; V3 l0 = {}, r0 = {};
    for (int i = 0; i < R.n; i++) {
        const V3 a = i ? normalize(at(i) - at(i - 1)) : V3{0, 0, 0}, b = i + 1 < R.n ? normalize(at(i + 1) - at(i)) : V3{0, 0, 0}, d = normalize(a + b), r = {-d.z, 0, d.x}; const double k = i && i + 1 < R.n ? m_min(1.0 / m_max(dot(d, b), 0.3), 2.0) : 1.0;      // (mitred where it bends)
        const V3 o = at(i), l = o - r * (hw * k), t = o + r * (hw * k); auto P = [&](V3 p, double y) { return V3{p.x, y, p.z}; };
        if (i) { mb.quad(P(l0, top), P(r0, top), P(t, top), P(l, top), c, false, true); mb.quad(P(l0, foot), P(l, foot), P(l, top), P(l0, top), face, false, true); mb.quad(P(r0, foot), P(t, foot), P(t, top), P(r0, top), face, false, true); }
        if (!i || i + 1 == R.n) mb.quad(P(l, foot), P(t, foot), P(t, top), P(l, top), face, false, true);
        l0 = l; r0 = t;
    }
}
// A roadway raised over the ground: even in its rise from one end to the other, with a parapet at each side (flags 2: none), or with a height at each of its points (flags 4); on walls down to the ground, or (flags 1: a bridge) on girders with nothing under them.
static void far_deck(MeshBuilder& mb, const RouteData& rd, const SceneRoad& R, const float* q, V3 anchor) {
    static Vec<V3> P; P.n = 0; double L = 0, at = 0; for (int i = 0; i + 1 < R.n; i++) { const double x = q[i * 2 + 2] - q[i * 2], z = q[i * 2 + 3] - q[i * 2 + 1]; L += m_sqrt(x * x + z * z); } if (L < 1) return;
    const double y0 = q[R.n * 2] + LAKE_SURFACE - rd.gbase, y1 = q[R.n * 2 + 1] + LAKE_SURFACE - rd.gbase, hw = R.width / 2, up = R.flags & 2 ? 0.0 : 1.0; const bool open = R.flags & 1; const Col road = snowed(rgb(0.49, 0.48, 0.46), 0.32), walk = snowed(rgb(0.60, 0.585, 0.55), 0.8), side = snowed(rgb(0.60, 0.585, 0.54), 0.15);
    for (int i = 0; i < R.n; i++) { if (i) { const double x = q[i * 2] - q[i * 2 - 2], z = q[i * 2 + 1] - q[i * 2 - 1]; at += m_sqrt(x * x + z * z); } P.push(V3{q[i * 2] - anchor.x, R.flags & 4 ? q[R.n * 2 + i] + LAKE_SURFACE - rd.gbase : y0 + (y1 - y0) * at / L, q[i * 2 + 1] - anchor.z}); }
    V3 r0 = {};
    for (int i = 0; i < P.n; i++) {
        V3 d = {0, 0, 0}; if (i) d = d + normalize(V3{P[i].x - P[i - 1].x, 0, P[i].z - P[i - 1].z}); if (i + 1 < P.n) d = d + normalize(V3{P[i + 1].x - P[i].x, 0, P[i + 1].z - P[i].z}); d = normalize(d); const V3 r = {-d.z, 0, d.x};
        if (i) {
            const V3 a = P[i - 1], b = P[i]; auto on = [&](V3 p, V3 n, double u, double y) { return p + n * u + V3{0, y, 0}; }; const double in = hw - 2.2;
            mb.quad(on(a, r0, -in, 0), on(a, r0, in, 0), on(b, r, in, 0), on(b, r, -in, 0), road, false, true);
            for (int sd = -1; sd <= 1; sd += 2) {
                auto foot = [&](V3 p, V3 n) { const V3 w = on(p, n, sd * hw, 0); return V3{w.x, open ? w.y - 1.8 : m_min(w.y - 0.5, world_ground(rd, w.x + anchor.x, w.z + anchor.z) - rd.gbase - 0.5), w.z}; };
                mb.quad(on(a, r0, sd * in, 0), on(a, r0, sd * hw, 0.0), on(b, r, sd * hw, 0.0), on(b, r, sd * in, 0), walk, false, true);
                mb.quad(foot(a, r0), foot(b, r), on(b, r, sd * hw, up), on(a, r0, sd * hw, up), side, false, true);
            }
        }
        r0 = r;
    }
}
// The ground's level there as it is drawn, which its streets are laid at and its trees stand on (from the route's base; whatever lowers the wide ground belongs in here too)
static double far_level(const RouteData& rd, double x, double z) { return grid_height(rd, x, z); }
// A street there: its roadway and, wider and under it, its walks, as two flat strips that lie all but on the ground (gfx.h, marks); on a bridge over water the deck's two sides as well. A railroad: the cinders its tracks
// lie on, over the streets it crosses, and no track.
// (A railroad's strip is not laid where its tracks are: where one of the world's side tracks runs along it on a bank of its own, or the C&NW's bank lies there: cnw_bank.h.)
extern const SceneRail BRANCH_RAILS_MAIN[]; extern const int NBRANCH_RAILS_MAIN;      // src/gen/branches.cpp
static bool far_rail_laid(const RouteData& rd, const SceneRoad& R, const float* q) {
    if (R.width > 24) return false;                               // (a yard's floor)
    const int m = R.n / 2; const double x = (q[m * 2] + q[m * 2 - 2]) / 2, z = (q[m * 2 + 1] + q[m * 2 - 1]) / 2; if (bank_off(x, z) < 30) return true;
    const double g = grid_height(rd, x, z); for (int i = 0; i < NBRANCH_RAILS_MAIN; i++) { const SceneRail& p = BRANCH_RAILS_MAIN[i]; if (m_abs(p.x - x) < 14 && m_abs(p.z - z) < 14 && p.y - g > 1.5 && !(p.kind & 8192)) return true; }
    return false;
}
static void far_street(MeshBuilder& mb, const RouteData& rd, const SceneRoad& R, const float* q, V3 anchor) {
    if (R.kind == FAR_RAILROAD && R.n > 1 && far_rail_laid(rd, R, q)) return;
    static Vec<V3> P; P.n = 0; const bool deck = R.flags & ROAD_BRIDGE;
    auto level = [&](V3 p) { p.y = far_level(rd, p.x, p.z) + 0.10; return p; };
    for (int i = 0; i + 1 < R.n; i++) {                          // a point every 25 m or so, but for those that lie in line with the ones about them
        const V3 a = {q[i * 2], 0, q[i * 2 + 1]}, b = {q[i * 2 + 2], 0, q[i * 2 + 3]}; const int n = (int)(length(b - a) / 25) + 1; V3 last = level(a); P.push(last);
        for (int k = 1; k < n; k++) { const V3 c = level(a + (b - a) * ((double)k / n)), e = level(a + (b - a) * ((k + 1.0) / n)); if (!deck && m_abs(c.y - (last.y * 1 + e.y * (length(c - last) / m_max(length(e - c), 1e-6))) / (1 + length(c - last) / m_max(length(e - c), 1e-6))) > 0.04) { P.push(c); last = c; } }
    }
    P.push(level(V3{q[(R.n - 1) * 2], 0, q[(R.n - 1) * 2 + 1]})); if (P.n < 2) return;
    const bool rail = R.kind == FAR_RAILROAD; const Col road = rail ? snowed(rgb(0.30, 0.285, 0.27), 0.75) : snowed(R.kind <= 1 ? rgb(0.49, 0.48, 0.46) : rgb(0.385, 0.385, 0.385), 0.32), walk = snowed(rgb(0.60, 0.585, 0.55), 0.8);
    auto strip = [&](double half, double lift, int mark, Col col) {
        u32 was = 0;
        for (int i = 0; i < P.n; i++) {
            V3 d = {0, 0, 0}; if (i) d = d + normalize(V3{P[i].x - P[i - 1].x, 0, P[i].z - P[i - 1].z}); if (i + 1 < P.n) d = d + normalize(V3{P[i + 1].x - P[i].x, 0, P[i + 1].z - P[i].z});
            d = normalize(d); const V3 r = {-d.z, 0, d.x}, o = P[i] - anchor + V3{0, lift, 0}, up = marked(V3{0, 1, 0}, mark);
            const u32 v = mb.vert(o - r * half, up, col); mb.vert(o + r * half, up, col); if (i) { mb.tri(was, was + 1, v + 1); mb.tri(was, v + 1, v); } was = v;
        }
    };
    const double hw = R.width / 2; if (!rail && street_edge(R.flags).walks) strip(hw + X_WALKS, 0, 1, walk);
    strip(hw, rail ? 0.5 : 0.05, R.kind <= 1 || rail ? 3 : 2, road);
    if (deck) for (int i = 0; i + 1 < P.n; i++) for (int sd = -1; sd <= 1; sd += 2) {
        const V3 d = normalize(V3{P[i + 1].x - P[i].x, 0, P[i + 1].z - P[i].z}), o = V3{-d.z, 0, d.x} * (sd * (hw + X_WALKS)), a = P[i] - anchor + o, b = P[i + 1] - anchor + o; mb.quad(a + V3{0, -1.3, 0}, b + V3{0, -1.3, 0}, b + V3{0, 0.95, 0}, a + V3{0, 0.95, 0}, snowed(CONCRETE, 0.2), false, true);
    }
}
// A tree there: its crown alone, one smooth lump of ten triangles; none when the leaves are down (its limbs are a tenth of a pixel wide from the nearest train).
static void far_tree(MeshBuilder& mb, const RouteData& rd, const SceneTree& t, double H, V3 anchor) {
    if (SE.leaves == LEAF_BARE) return;
    static const double FALL[5][3] = {{0.80, 0.56, 0.12}, {0.76, 0.36, 0.10}, {0.60, 0.19, 0.10}, {0.55, 0.42, 0.15}, {0.36, 0.42, 0.15}};      // (tree()'s colours)
    const double r = H * 0.31, tone = 0.80 + 0.3 * hash2(t.seed, 77), turn = 2 * PI * hash2(t.seed, 20); const double* leaf = FALL[(int)(hash2(t.seed, 91) * 4.99)];
    double c[3] = {0.20, 0.38, 0.15}; if (SE.leaves == LEAF_NEW) { c[0] = 0.34; c[1] = 0.50; c[2] = 0.18; } if (SE.leaves == LEAF_TURNING) for (int k = 0; k < 3; k++) c[k] = leaf[k] * 0.75;
    auto col = [&](double k) { return rgb(c[0] * tone * k, c[1] * tone * k, c[2] * tone * k); };
    const V3 o = V3{t.x, far_level(rd, t.x, t.z), t.z} - anchor; const u32 top = mb.vert(o + V3{0, H * 0.98, 0}, V3{0, 1, 0}, col(1.12)), low = mb.vert(o + V3{0, H * 0.10, 0}, V3{0, -1, 0}, col(0.75)); u32 ring = 0;
    for (int k = 0; k < 5; k++) { const double a = turn + 2 * PI * k / 5; const V3 d = {m_cos(a), 0, m_sin(a)}; const u32 v = mb.vert(o + d * (r * (0.85 + 0.3 * hash2(t.seed, k))) + V3{0, H * (0.50 + 0.16 * hash2(t.seed, 40 + k)), 0}, normalize(d + V3{0, 0.25, 0}), col(0.95)); if (!k) ring = v; }
    for (u32 k = 0; k < 5; k++) { const u32 a = ring + k, b = ring + (k + 1) % 5; mb.tri(top, a, b); mb.tri(low, b, a); }
}
// ---- what lies between its houses, where the free camera comes close to them (world_eye): the ground as it looks beside a line. Every tree in full; the streets with their verges and walks, clear of each other's roadway where they
// meet, and lamps along them with their lamplight; and, where the table has them (another line's own scene), the lanes and the garages. The far form leaves these out, and shows FAR_TREES of the trees. ----
// The streets about a tile, its own and those round it of every area and of the line's own scene, each with a number of its own; and a corner of every house there.
struct FarNear { const SceneRoad* R; const float* q; int id; };
static Vec<FarNear> FNEAR; static Vec<V3> FDOORS; static int FNEAR_FOR = -1, FNEAR_GEN = -1;
static void far_gather(const World& w, int cell) {
    if (FNEAR_FOR == cell && FNEAR_GEN == LINE_GEN) return;
    FNEAR_FOR = cell; FNEAR_GEN = LINE_GEN; FNEAR.n = 0; FDOORS.n = 0; const RouteData& rd = *w.route; const SceneData& sc = *w.scene;
    const FarCell& C = *far_ref(cell).cell; const double side = TILE_CELLS * rd.gstep, x0 = tile_x(w, C.ti) - 80, z0 = tile_z(w, C.tj) - 80, x1 = x0 + side + 160, z1 = z0 + side + 160;
    auto road = [&](const SceneRoad& R, const float* q, int id) {
        if (R.kind > 3 || R.n < 2 || (R.flags & (ROAD_TUNNEL | ROAD_WITH_TRACK))) return;
        double a0 = 1e18, b0 = 1e18, a1 = -1e18, b1 = -1e18; for (int i = 0; i < R.n; i++) { a0 = m_min(a0, q[i * 2]); a1 = m_max(a1, q[i * 2]); b0 = m_min(b0, q[i * 2 + 1]); b1 = m_max(b1, q[i * 2 + 1]); }
        if (a1 > x0 && a0 < x1 && b1 > z0 && b0 < z1) FNEAR.push(FarNear{&R, q, id});
    };
    auto door = [&](const SceneBuilding& B, const float* p) { if (B.type != B_GARAGE && p[0] > x0 && p[0] < x1 && p[1] > z0 && p[1] < z1) FDOORS.push(V3{p[0], 0, p[1]}); };
    for (int k = 0; k < NFAR_CITY; k++) if (const FarCity* F = FAR_CITY[k]) for (int i = 0; i < F->ncells; i++) {
        const FarCell& c = F->cells[i]; if (c.ti < C.ti - 1 || c.ti > C.ti + 1 || c.tj < C.tj - 1 || c.tj > C.tj + 1) continue;
        for (int r = c.road; r < c.road + c.nroad; r++) { const SceneRoad& R = far_road(*F, r); road(R, F->rpts + R.first * 2, k << 24 | r); }
        for (int b = c.bld, e = far_first(c, 4); b < e; b++) { const SceneBuilding& B = far_bld(*F, b); door(B, F->bpts + B.first * 2); }
    }
    double s, lat; route_locate(rd, (x0 + x1) / 2, (z0 + z1) / 2, s, lat); const int mid = (int)(s / SECTION_LEN);
    for (int k = mid < 5 ? 0 : mid - 5; k <= mid + 5 && k < sc.nsec; k++) {
        for (int r = sc.roadSec[k]; r < sc.roadSec[k + 1]; r++) road(sc.roads[r], sc.rpts + sc.roads[r].first * 2, NFAR_CITY << 24 | r);
        for (int b = sc.bldSec[k]; b < sc.bldSec[k + 1]; b++) door(sc.blds[b], sc.bpts + sc.blds[b].first * 2);
    }
}
// How a piece of street goes on at its two ends (piece_joints, for the streets of far_gather)
static void far_joints(const SceneRoad& R, const float* q, int id, V3 J[2]) {
    J[0] = J[1] = V3{0, 0, 0}; auto end_of = [](const SceneRoad& o, const float* f, int e, V3& p, V3& in) { const float *a = f + (e ? o.n - 1 : 0) * 2, *b = f + (e ? o.n - 2 : 1) * 2; p = V3{a[0], 0, a[1]}; const V3 c = {b[0], 0, b[1]}; in = p + (c - p) * (1.0 / ((int)(length(c - p) / 5) + 1)); };
    for (int e = 0; e < 2; e++) {
        V3 p, in; end_of(R, q, e, p, in); const V3 u = normalize(in - p); double best = -2; int ends = 0; V3 way = {0, 0, 0};
        for (int k = 0; k < FNEAR.n; k++) {
            const FarNear& o = FNEAR[k]; if (o.id == id) continue; const bool like = o.R->kind == R.kind && m_abs(o.R->width - R.width) < 0.05 && !(o.R->flags & ROAD_BRIDGE);
            for (int e2 = 0; e2 < 2; e2++) {
                V3 p2, in2; end_of(*o.R, o.q, e2, p2, in2); if (m_abs(p2.x - p.x) > 0.1 || m_abs(p2.z - p.z) > 0.1) continue;
                ends++; if (!like) continue; const double c = -dot(u, normalize(in2 - p2)); if (c > best) { best = c; way = e ? in2 - in : in - in2; }
            }
        }
        if (best > (ends == 1 ? -0.2 : 0.55)) J[e] = way;
    }
}
// the streets whose roadway a street stays clear of (carriages_gather)
static void far_carriages(const World& w, const SceneRoad& R, const float* q, int id) {
    CARRIAGES_IN = &w; CARRIAGES_NEAR.n = 0; CARRIAGE_OWN = Carriage{0, 0, 0, 0, R.width / 2, id, R.kind}; const double m = R.width / 2 + 4;
    double x0 = 1e18, z0 = 1e18, x1 = -1e18, z1 = -1e18; for (int i = 0; i < R.n; i++) { x0 = m_min(x0, q[i * 2]); x1 = m_max(x1, q[i * 2]); z0 = m_min(z0, q[i * 2 + 1]); z1 = m_max(z1, q[i * 2 + 1]); }
    for (int k = 0; k < FNEAR.n; k++) {
        const FarNear& o = FNEAR[k]; if (o.id == id || (o.R->flags & ROAD_BRIDGE)) continue; const double h = o.R->width / 2 + m; const float* f = o.q;
        for (int i = 0; i + 1 < o.R->n; i++, f += 2) if (m_max(f[0], f[2]) > x0 - h && m_min(f[0], f[2]) < x1 + h && m_max(f[1], f[3]) > z0 - h && m_min(f[1], f[3]) < z1 + h) CARRIAGES_NEAR.push(Carriage{f[0], f[1], f[2], f[3], o.R->width / 2, o.id, o.R->kind});
    }
}
// The lamps along it, as street_lamps sets them: where somebody lives, none in the mouth of another street. each(the place on its middle, the way it runs, which side)
template <class F> static void far_lamp_spots(const SceneRoad& R, int id, const Vec<V3>& P, F each) {
    if (R.kind > 3 || (R.flags & ROAD_BRIDGE)) return;
    const double gap = R.kind <= 1 ? 42 : 58; double next = gap * hash2(id, 31), run = 0; int side = hash2(id, 32) < 0.5 ? -1 : 1;
    for (int i = 1; i < P.n; i++) {
        V3 d = P[i] - P[i - 1]; d.y = 0; const double len = length(d); if (len < 1e-6) continue; const V3 u = d * (1 / len);
        for (; next <= run + len; next += gap, side = -side) {
            const V3 c = P[i - 1] + (P[i] - P[i - 1]) * ((next - run) / len), foot = c + cross(u, V3{0, 1, 0}) * (side * (R.width / 2 + 0.7)); bool home = false, mouth = false;
            for (int k = 0; k < FDOORS.n && !home; k++) home = (FDOORS[k].x - c.x) * (FDOORS[k].x - c.x) + (FDOORS[k].z - c.z) * (FDOORS[k].z - c.z) < 50 * 50;
            for (int k = 0; k < CARRIAGES_NEAR.n && home && !mouth; k++) { const Carriage& o = CARRIAGES_NEAR[k]; const double x = o.bx - o.ax, z = o.bz - o.az, l = m_sqrt(x * x + z * z); mouth = l > 0.01 && ((m_abs(u.x * x + u.z * z) < 0.9 * l && seg_dist(c.x, c.z, o.ax, o.az, o.bx, o.bz) < o.hw + 6) || seg_dist(foot.x, foot.z, o.ax, o.az, o.bx, o.bz) < o.hw + 0.5); }
            if (home && !mouth && !lamp_in_track(foot.x, foot.z, false)) each(c, u, side);
        }
        run += len;
    }
}
// From farther off than that, after dark: of every lamp its light alone, two small faces crossed where its lantern hangs (LAMP_FAR: half as wide). In the free camera's world only.
const double LAMP_FAR = 0.45;
static void far_glows(MeshBuilder& gb, const RouteData& rd, const SceneRoad& R, const float* q, int id, V3 anchor) {
    static Vec<V3> P; P.n = 0; for (int i = 0; i < R.n; i++) P.push(V3{q[i * 2], 0, q[i * 2 + 1]});
    far_lamp_spots(R, id, P, [&](V3 c, V3 u, int side) {
        V3 o = c + cross(u, V3{0, 1, 0}) * (side * (R.width / 2 - 1.4)); o.y = far_level(rd, c.x, c.z) + 7.3; o = o - anchor;
        for (int k = 0; k < 2; k++) { const double s = LAMP_FAR * 0.7071; const V3 a = V3{s, 0, k ? s : -s}; const u32 v = gb.vert(o - a + V3{0, -LAMP_FAR * 0.6, 0}, V3{0, 1, 0}, rgb(0.93, 0.90, 0.78, 0)); gb.vert(o + a + V3{0, -LAMP_FAR * 0.6, 0}, V3{0, 1, 0}, rgb(0.93, 0.90, 0.78, 0)); gb.vert(o + V3{0, LAMP_FAR * 0.9, 0}, V3{0, 1, 0}, rgb(0.93, 0.90, 0.78, 0)); gb.tri(v, v + 1, v + 2); }
    });
}
static void far_street_near(MeshBuilder& mb, MeshBuilder& lt, const World& w, const SceneRoad& R, const float* q, int id, V3 anchor) {
    const RouteData& rd = *w.route; static Vec<V3> P, sw; static Vec<double> G; P.n = 0; G.n = 0; if (R.n < 2 || (R.flags & (ROAD_TUNNEL | ROAD_WITH_TRACK))) return;
    for (int i = 0; i + 1 < R.n; i++) {
        const V3 a = {q[i * 2], 0, q[i * 2 + 1]}, b = {q[i * 2 + 2], 0, q[i * 2 + 3]}; const int n = (int)(length(b - a) / 5) + 1;
        for (int k = i ? 1 : 0; k <= n; k++) P.push(a + (b - a) * ((double)k / n));
    }
    far_carriages(w, R, q, id);
    if (R.kind == ROAD_PATH) {      // (a lane, or a walk in a park: as build_roads lays it)
        const bool lane = R.width > 4 || m_abs(R.width - 2.2) < 0.01; const Col earth = snowed(rgb(0.55, 0.52, 0.45), 0.6); for (int i = 0; i < P.n; i++) P[i].y = far_level(rd, P[i].x, P[i].z);
        off_lake(P, [&](const Vec<V3>& Q) { off_roadways(Q, [&](const Vec<V3>& L) { if (lane) lane_on_ground(mb, w, L, R.width, 0.09, earth, anchor); else ribbon(mb, L.d, L.n, R.width, 0.07, earth, anchor, nullptr, false, Col{}); }); }); return;
    }
    // its level: on the highest of the ground across its whole width, evened out along it (no ground is cut away under it here, as there is beside the line)
    const StreetEdge edge = street_edge(R); const double lift = R.kind <= 1 ? 0.15 : 0.13; const Col c = roadway_colour(R, id); const bool deck = R.flags & ROAD_BRIDGE;
    for (int i = 0; i < P.n; i++) {
        V3 d = P[i + 1 < P.n ? i + 1 : i] - P[i ? i - 1 : i]; const V3 r = normalize(cross(d, V3{0, 1, 0})); double y = -1e9;
        for (int k = -2; k <= 2; k++) { const double o = k == 0 ? 0 : (k < 0 ? -1 : 1) * (m_abs((double)k) < 1.5 ? R.width / 2 : R.width / 2 + edge.out); y = m_max(y, far_level(rd, P[i].x + r.x * o, P[i].z + r.z * o) - (k == -2 || k == 2 ? 0.08 : 0.04)); }
        G.push(y);
    }
    if (deck) for (int i = 0; i < P.n; i++) P[i].y = G[0] + (G[P.n - 1] - G[0]) * i / (P.n - 1);      // (over the water: straight from one end to the other)
    else {
        for (int i = 0; i < P.n; i++) P[i].y = G[i];
        for (int pass = 0; pass < 6; pass++) { double was = P[0].y; for (int i = 1; i + 1 < P.n; i++) { const double y = P[i].y; P[i].y = m_max(G[i], (was + 2 * y + P[i + 1].y) / 4); was = y; } }
    }
    if (deck) { G.n = 0; for (int i = 0; i < P.n; i++) G.push(0.9); ribbon(mb, P.d, P.n, R.width, lift, c, anchor, G.d, true, CONCRETE); return; }
    STREETS_SEC = -1; far_joints(R, q, id, PIECE_ENDS); const int n = P.n;
    road_ribbon(mb, P.d, n, R.width, lift, c, anchor); CARRIAGES_LEVEL = true; street_banks(mb, rd, P.d, nullptr, nullptr, nullptr, n, R.width, lift, edge, anchor); CARRIAGES_LEVEL = false;
    for (int side = -1; side <= 1 && edge.walks; side += 2) { sw.n = 0; for (int i = 0; i < n; i++) sw.push(P[i] + normalize(cross(piece_way(P.d, n, i), V3{0, 1, 0})) * (side * (R.width / 2 + 1.7))); walk_ribbon(mb, sw, anchor, true, true); }
    PIECE_ENDS[0] = PIECE_ENDS[1] = V3{0, 0, 0};
    far_lamp_spots(R, id, P, [&](V3 at, V3 u, int side) {
        const V3 rt = cross(u, V3{0, 1, 0}) * (double)side; V3 o = at + rt * (R.width / 2 + 0.7) - anchor; if (!edge.walks) o.y -= 0.3;
        lamp_post(mb, lt, o, u, rt, false, at + rt * (R.width / 2 - 0.8) - anchor + V3{0, 0.24, 0});
    });
}
static void far_plant(MeshBuilder& mb, const RouteData& rd, const FarCity& F, int i, V3 anchor, bool close) {
    SceneTree t = far_tree_at(F, i); if (close) { plant(mb, rd, t.x, t.z, anchor, t.size * 0.5, t.seed + (F.tix ? F.tix[i] : i) * 7, quality().treeNear < QUALITY_ALL); return; }
    double H = t.size * 0.5, wide = 1; if (!far_tree_shown(t) || !tree_fits(rd, t.x, t.z, H, wide)) return;
    if (WORLD_TREE) WORLD_TREE(t.x, t.z, H, TREE_REACH * H, true);
    far_tree(mb, rd, t, H, anchor);
}
// (the tests': the trees of a section, or from nsections on of a tile of the far city, planted alone, for WORLD_TREE to see)
int world_plantings(const World& w) { return w.nsections + w.nfar; }
void world_plant(const World& w, int k) {
    static MeshBuilder mb; const RouteData& rd = *w.route; const V3 at = route_frame(rd, k < w.nsections ? k * SECTION_LEN : 0).p; mb.clear();
    if (k < w.nsections) { build_trees(mb, w, k, at); build_woods(mb, w, k, at, 0, 1); build_farms(mb, nullptr, w, k, at, 0, 1); build_camps(mb, w, k, at); }
    else { const FarRef W = far_ref(k - w.nsections); for (int i = W.cell->tree; i < W.cell->tree + W.cell->ntree; i++) { far_plant(mb, rd, *W.city, i, at, false); far_plant(mb, rd, *W.city, i, at, true); } }
    mb.clear();
}
// All of that in one quarter of a tile (where the middle of a street, the foot of a tree lies), in the far form or in full. lt: its lamplight, in the far form the lamps' lights themselves (none asked for: null); lo, hi: a box, grown
// to what it holds.
static void far_yard(MeshBuilder& mb, MeshBuilder* lt, const World& w, int cell, int quarter, V3 anchor, bool close, float lo[3], float hi[3]) {
    const FarRef W = far_ref(cell); const FarCity& F = *W.city; const FarCell& C = *W.cell; const RouteData& rd = *w.route; if (lt) far_gather(w, cell);
    int area = 0; while (area < FAR_OTHER && FAR_CITY[area] != &F) area++;
    auto here = [&](double x, double z) { return (x >= anchor.x ? 1 : 0) + (z >= anchor.z ? 2 : 0) == quarter; };
    auto grow = [&](double x, double z, double y0, double y1) { const double y = far_level(rd, x, z) - anchor.y, p[3] = {x - anchor.x, 0, z - anchor.z}; for (int a = 0; a < 3; a++) { lo[a] = (float)m_min(lo[a], a == 1 ? y + y0 : p[a]); hi[a] = (float)m_max(hi[a], a == 1 ? y + y1 : p[a]); } };
    for (int r = C.road; r < C.road + C.nroad; r++) {
        const SceneRoad& R = far_road(F, r); const float* q = F.rpts + R.first * 2; double x = 0, z = 0; for (int i = 0; i < R.n; i++) { x += q[i * 2] / R.n; z += q[i * 2 + 1] / R.n; }
        if (!here(x, z)) continue;
        const bool plain = R.kind >= FAR_RAILROAD; if (!close && lo && !plain) for (int i = 0; i < R.n; i++) grow(q[i * 2], q[i * 2 + 1], 0, 0.3);
        if (plain) (R.kind == FAR_QUAY ? far_quay : R.kind == FAR_DECK ? far_deck : far_street)(mb, rd, R, q, anchor);
        else if (close) far_street_near(mb, *lt, w, R, q, area << 24 | r, anchor);
        else if (R.kind <= 3) { far_street(mb, rd, R, q, anchor); if (lt) { far_carriages(w, R, q, area << 24 | r); far_glows(*lt, rd, R, q, area << 24 | r, anchor); } }
    }
    for (int i = C.tree; i < C.tree + C.ntree; i++) {
        const SceneTree& t = far_tree_at(F, i); if (!here(t.x, t.z)) continue;
        if (lo && !close) grow(t.x, t.z, 0, t.size * 0.5);
        far_plant(mb, rd, F, i, anchor, close);
    }
}
static void far_step(World& w, FarWork& j) {
    const FarRef W = far_ref(j.cell); const FarCity& F = *W.city; const FarCell& C = *W.cell; FarPart& P = w.far[j.cell]; MeshBuilder& mb = j.mb; const RouteData& rd = *w.route; const int k = j.step, v0 = mb.v.n;
    if (!k) P.anchor = V3{tile_x(w, C.ti) + TILE_CELLS * rd.gstep / 2, rd.gbase, tile_z(w, C.tj) + TILE_CELLS * rd.gstep / 2};
    if (k < 4) {
        P.first[k] = mb.io.n; far_buildings(mb, w, F, C, k, P.anchor, false); P.count[k] = mb.io.n - P.first[k];
        for (int a = 0; a < 3; a++) { P.lo[k][a] = 1e30f; P.hi[k][a] = -1e30f; for (int i = v0; i < mb.v.n; i++) { P.lo[k][a] = (float)m_min(P.lo[k][a], mb.v[i].p[a]); P.hi[k][a] = (float)m_max(P.hi[k][a], mb.v[i].p[a]); } }
    } else {
        MeshBuilder gb;
        for (int q = 4; q < 8; q++) {
            for (int a = 0; a < 3; a++) { P.lo[q][a] = 1e30f; P.hi[q][a] = -1e30f; }
            P.first[q] = mb.io.n; P.gfirst[q - 4] = gb.io.n; far_yard(mb, w.roam ? &gb : nullptr, w, j.cell, q - 4, P.anchor, false, P.lo[q], P.hi[q]); P.count[q] = mb.io.n - P.first[q]; P.gcount[q - 4] = gb.io.n - P.gfirst[q - 4];
        }
        P.glows = gb.finish();
    }
    if (++j.step < FAR_STEPS) return;
    P.mesh = mb.finish(); P.loaded = true; j.on = false;
}
static void far_drop() { if (FARW.on) { FARW.mb.clear(); FARW.on = false; } }
static void far_free(FarPart& P) { mesh_free(P.mesh); mesh_free(P.glows); for (Mesh& m : P.close) mesh_free(m); for (Mesh& m : P.lamps) mesh_free(m); P.loaded = false; }
static void far_free_all(World& w) { far_drop(); for (int i = 0; i < w.nfar; i++) far_free(w.far[i]); }
// how far a place lies from the track, along it or off its ends
static double off_track(const RouteData& rd, double x, double z) {
    double s, lat; route_locate(rd, x, z, s, lat); const V3 p = route_frame(rd, m_clamp(s, 0, route_length(rd))).p; return m_sqrt((x - p.x) * (x - p.x) + (z - p.z) * (z - p.z));
}
// a tile that a train has not, being farther from its track than it sees that area (FarCity::off)
static bool far_too_far(World& w, int i) {
    const FarRef r = far_ref(i); if (w.roam || r.city->off > 1e8) return false;
    FarPart& p = w.far[i]; if (!p.off) { const double h = TILE_CELLS * w.route->gstep / 2; p.off = (float)m_max(off_track(*w.route, tile_x(w, r.cell->ti) + h, tile_z(w, r.cell->tj) + h), 1.0); }
    return p.off > r.city->off;
}
static double far_away(const World& w, int i, V3 here) { const FarCell& C = *far_ref(i).cell; const double h = TILE_CELLS * w.route->gstep / 2, x = tile_x(w, C.ti) + h - here.x, z = tile_z(w, C.tj) + h - here.z; return m_sqrt(x * x + z * z); }
// how far from the train its tiles are wanted, and the ground under them (over: how much farther off than that the train may be)
// (over: so much farther before it is let go. The free camera has it wherever that is, as far off as there is ground under it. A view high over a train has it from farther along the line: 150 m for every metre over 8.)
static double far_reach(const World& w, const FarCity& F, V3 here, double over) {
    const Quality& Q = quality(); if (w.roam) return m_min(2.2 * Q.farCity, Q.farRadius - 400) + over;
    const V3 f = route_frame(*w.route, F.seen).p; const double x = f.x - here.x, z = f.z - here.z, r = F.about + m_clamp((w.high - 8) * 150, 0.0, 3500.0) + over; return x * x + z * z < r * r ? Q.farCity : -1e9;
}
static void tile_measure(const World& w, Tile& t, int ti, int tj);
const int FAR_AT_ONCE = 4, FAR_BLDS = 120;         // steps of it a frame, in a run: they are small, 30 buildings each; and in a train's run none begun when so many buildings have been made in that frame
// What of it is wanted about the train, the nearest first: a step of one tile a frame in a run (idle: the frame has built nothing else), a whole tile at a call for `piece`, all of it with maxBuilds 0. The tiles of it still to come.
static int far_build(World& w, V3 here, int maxBuilds, bool piece, bool idle) {
    int want = 0, n = 0; double reach[NFAR_CITY], hold[NFAR_CITY]; int own[NFAR_CITY];      // each area's own reach; own: the first of World::far beyond it
    for (int k = 0; k < NFAR_CITY; k++) { const FarCity* F = FAR_CITY[k]; reach[k] = F ? far_reach(w, *F, here, 0) : -1e9; hold[k] = (F ? far_reach(w, *F, here, 200) : -1e9) + TILE_CELLS * w.route->gstep; own[k] = n += F ? F->ncells : 0; }
    auto of = [&](int i) { int k = 0; while (k + 1 < NFAR_CITY && i >= own[k]) k++; return k; };
    for (int i = 0; i < w.nfar; i++) if (far_away(w, i, here) > hold[of(i)] || far_too_far(w, i)) { if (w.far[i].loaded) far_free(w.far[i]); if (FARW.on && FARW.cell == i) far_drop(); }
    for (;;) {
        int at = -1; double best = 1e30; want = 0;
        for (int i = 0; i < w.nfar; i++) if (!w.far[i].loaded) { const double d = far_away(w, i, here); if (d > reach[of(i)] || far_too_far(w, i)) continue; want++; if (d < best) { best = d; at = i; } }
        if (at < 0 && !FARW.on) return 0;
        if (maxBuilds < 0 || !idle) return want;                 // (they are only counted; or the frame has had its work)
        if (!FARW.on) { FARW.cell = at; FARW.step = 0; FARW.on = true; }
        if (maxBuilds && !piece) { for (int k = 0, made = 0; k < FAR_AT_ONCE && FARW.on && (w.roam || made < FAR_BLDS); k++) { made += FARW.step < 4 ? far_ref(FARW.cell).cell->nb[FARW.step] : 0; far_step(w, FARW); } return want; }
        while (FARW.on) far_step(w, FARW);
        if (piece) return want - 1;
    }
}
// ---- another line's railway (line.h, OtherRailway; world.h, RailPart) ----
// From far off: under each track of the 'L' its deck with the girders' two sides, and the two columns of every bent; on the ground its bed, the bank down to the land, and the track itself as one brown band. Pieces that lie in line are drawn as one.
static int* OTHER_CHAIN = nullptr;
static void rails_plain(MeshBuilder& mb, const World& w, int c, V3 anchor) {
    const RouteData& rd = *w.route; const OtherRailway& O = OTHER_RAIL; const V3 up = {0, 1, 0};
    const Col deck = snowed(rgb(0.255, 0.23, 0.21), 0.45), side = rgb(0.25, 0.20, 0.16), post_ = rgb(0.26, 0.205, 0.165);
    auto at = [&](int i) { const SceneRail& p = O.rails[i]; return V3{p.x, branch_height(rd, p), p.z}; };
    for (int i = 0; i < O.n; i++) {
        if (O.rails[i].sec != RAIL_SEC + c || O.rails[i].next < 0) continue;
        const int kind = O.rails[i].kind; const bool steel = kind & 1, yard = kind & 4, wall = kind & 1024; const V3 a = at(i); V3 b = at(i + 1); const V3 d = level(b - a); int e = i + 1;
        while (O.rails[e].next == e + 1 && O.rails[e].sec == RAIL_SEC + c && ((O.rails[e].kind ^ kind) & (1 | 4 | 1024 | RAIL_BANK_SPAN)) == 0) {      // (on while it runs straight on and even in height)
            const V3 n = at(e + 1); const double l = length(V3{n.x - a.x, 0, n.z - a.z}); if (l > 40) break;
            const V3 q = at(e); const double off = m_abs((q.x - a.x) * (n.z - a.z) - (q.z - a.z) * (n.x - a.x)) / l, u = length(V3{q.x - a.x, 0, q.z - a.z}) / l; if (off > 0.10 || m_abs(a.y + (n.y - a.y) * u - q.y) > 0.08 || dot(d, level(n - q)) < 0.99) break;
            e++; b = n;
        }
        // (its ends' ways: along the track from the point before to the one after)
        auto way = [&](int k) { const int p = k && O.rails[k - 1].next == k ? k - 1 : k, n = O.rails[k].next >= 0 ? k + 1 : k; return level(at(n) - at(p)); };
        const V3 ra = cross(way(i), up), rb = cross(way(e), up), A = a - anchor, B = b - anchor;
        auto strip = [&](double l0, double y0a, double y0b, double l1, double y1a, double y1b, Col col) { mb.quad(A + ra * l0 + up * y0a, A + ra * l1 + up * y1a, B + rb * l1 + up * y1b, B + rb * l0 + up * y0b, col, false, true); };
        auto bents = [&](int k0, int k1) {
            for (int k = k0; k < k1; k++) if ((O.rails[k].kind & (2 | 512)) == 2) {
                const V3 p = at(k), r = cross(way(k), up), t = way(k);
                for (int sd = -1; sd <= 1; sd += 2) {
                    const V3 f = p + r * (sd * 1.7); const double wl = world_water_near(rd, f.x, f.z, 6.0), g = m_min(world_ground(rd, f.x, f.z), wl < 1e29 ? wl - 1.2 : 1e30) - 0.6, top = p.y - 1.9; if (top - g < 1.5) continue;
                    const V3 lo = V3{f.x, g, f.z} - anchor, hi = V3{f.x, top, f.z} - anchor; mb.quad(lo - r * 0.2, lo + r * 0.2, hi + r * 0.2, hi - r * 0.2, post_, false, true); mb.quad(lo - t * 0.2, lo + t * 0.2, hi + t * 0.2, hi - t * 0.2, scale(post_, 0.85), false, true);
                }
            }
        };
        if (kind & RAIL_BANK_SPAN) {      // (on a bridge of the C&NW's bank, which carries all its tracks, or on the 'L's over that bank)
            strip(-1.3, -0.17, -0.17, 1.3, -0.17, -0.17, deck); bents(i, e); for (int k = i; k < e; k++) if (const BankSpan* S = bank_span(O.rails[k], O.rails[k + 1])) bank_bridge(mb, w, *S, RAIL_SEC + c, anchor, true);
        } else if (steel) {
            strip(-1.95, -0.22, -0.22, 1.95, -0.22, -0.22, deck); for (int sd = -1; sd <= 1; sd += 2) strip(sd * 2.2, -2.0, -2.0, sd * 2.2, -0.35, -0.35, side);
            bents(i, e);
        } else {
            const Ballast BL = ballast_rail(rd, O.rails[i]); const Col bed = snowed(BL.top, 0.5), low = snowed(BL.low, 0.5), tie = blend(bed, snowed(rgb(0.29, 0.22, 0.165), 0.4), 0.5); const double hw = yard ? 2.6 : 1.5;
            strip(-hw, -0.24, -0.24, hw, -0.24, -0.24, bed); strip(-1.3, -0.17, -0.17, 1.3, -0.17, -0.17, tie);
            for (int sd = -1; sd <= 1; sd += 2) {
                auto foot = [&](V3 p, V3 r) { const V3 f = p + r * (sd * (hw + 0.85)); const double h = p.y - 0.6 - world_ground(rd, f.x, f.z), o = wall ? 0.0 : m_clamp(h * 1.5, 0.0, 12.0); const V3 q = f + r * (sd * o); return V3{hw + 0.85 + o, m_min(world_ground(rd, q.x, q.z) - 0.1 - p.y, -0.6), 0}; };
                const V3 fa = foot(a, ra), fb = foot(b, rb); const Col bank = wall ? snowed(rgb(0.58, 0.57, 0.53), 0.2) : low;
                if ((kind & RAIL_BANKED) && fa.y < -1.9 && fb.y < -1.9) {      // (grown over below the shoulder, as it is near to)
                    const double mx = hw + 1.5, my = -0.95; mb.quad(A + ra * (sd * hw) + up * -0.24, A + ra * (sd * mx) + up * my, B + rb * (sd * mx) + up * my, B + rb * (sd * hw) + up * -0.24, bank, false, true);
                    double ts, tl; const V3 f = a + ra * (sd * fa.x); route_locate(rd, f.x, f.z, ts, tl); const Col g = scale(ground_colour(f.x, f.z, ts, 0.5, 0.5, 0.3), 0.93);
                    mb.quad(A + ra * (sd * mx) + up * my, A + ra * (sd * fa.x) + up * fa.y, B + rb * (sd * fb.x) + up * fb.y, B + rb * (sd * mx) + up * my, g, false, true); continue;
                }
                mb.quad(A + ra * (sd * hw) + up * -0.24, A + ra * (sd * fa.x) + up * fa.y, B + rb * (sd * fb.x) + up * fb.y, B + rb * (sd * hw) + up * -0.24, bank, false, true);
            }
        }
        i = e - 1;
    }
}
// ... and the streets that cross it on the level, laid over its tracks a finger under the rails' heads
static void other_crossings_init(const World& w) {
    NOX = 0; const OtherRailway& O = OTHER_RAIL; const RouteData& rd = *w.route;
    for (int k = 0; k < O.ncross && NOX < 16; k++) {
        const SceneCrossing& C = O.cross[k]; const Frame f = route_frame(*O.rd, C.s); const double left = route_southbound(*O.rd, C.s); OtherX& o = OX[NOX]; o.c = f.p + f.r * (left / 2); o.r = normalize(V3{f.r.x, 0, f.r.z}); o.u = normalize(V3{C.ux, 0, C.uz});
        double y = -1e9; for (int i = 0; i < O.n; i++) { const SceneRail& p = O.rails[i]; if (m_abs(p.x - o.c.x) < 12 && m_abs(p.z - o.c.z) < 12) y = m_max(y, branch_height(rd, p)); } if (y < -1e8 || m_abs(dot(o.u, o.r)) < 0.3) continue;
        o.c.y = y - 0.02; o.hw = C.width / 2; o.out = -left / 2 + 2.3; NOX++;
    }
}
static void rails_crossings(MeshBuilder& mb, const World& w, int c, V3 anchor) {
    const RouteData& rd = *w.route; const RailCell& C = OTHER_RAIL.cells[c]; const Col road = snowed(rgb(0.42, 0.415, 0.405), 0.32), side = snowed(rgb(0.50, 0.49, 0.46), 0.3);
    for (int k = 0; k < NOX; k++) {
        const OtherX& o = OX[k]; if ((int)m_floor(o.c.x / RAIL_CELL) != C.i || (int)m_floor(o.c.z / RAIL_CELL) != C.j) continue;
        const double ur = dot(o.u, o.r); const V3 n = {-o.u.z, 0, o.u.x};
        auto at = [&](int e, double l, bool down) { const V3 k0 = o.c + n * (e * o.hw); V3 p = k0 + o.u * ((l - dot(k0 - o.c, o.r)) / ur); if (down) p.y = grid_height(rd, p.x, p.z) + 0.16; return p - anchor; };      // (a kerb's place l metres to the right)
        const double L[4] = {-o.out - OX_RAMP, -o.out, o.out, o.out + OX_RAMP}; const V3 dn = {0, -0.7, 0};
        for (int s = 0; s < 3; s++) { const V3 a = at(-1, L[s], s == 0), b = at(1, L[s], s == 0), d = at(1, L[s + 1], s == 2), e = at(-1, L[s + 1], s == 2); mb.quad(a, b, d, e, road, false, true); mb.quad(a, e, e + dn, a + dn, side, false, true); mb.quad(b, d, d + dn, b + dn, side, false, true); }
    }
}
// (the bridge of that line's over the C&NW's bank is drawn with the square its middle lies in)
static void rails_over(MeshBuilder& mb, int c, V3 anchor, bool plain) {
    if (OVER_OTHER.b <= 0) return;
    const V3 m = route_frame(*OTHER_RAIL.rd, (OVER_OTHER.a + OVER_OTHER.b) / 2).p; const RailCell& C = OTHER_RAIL.cells[c]; if ((int)m_floor(m.x / RAIL_CELL) == C.i && (int)m_floor(m.z / RAIL_CELL) == C.j) over_bridge(mb, *OTHER_RAIL.rd, OVER_OTHER, anchor, plain);
}
struct RailWork { int cell = -1, share, of; MeshBuilder mb; }; static RailWork RAILW;      // the square that is being built near the eye, a share of it a frame
static void rails_drop() { if (RAILW.cell >= 0) { RAILW.mb.clear(); RAILW.cell = -1; } }
static void rails_free(World& w) { rails_drop(); mesh_free(w.railFar); w.railMade = false; for (int c = 0; c < w.nrail; c++) { mesh_free(w.rail[c].near); w.rail[c].built = false; } }
static void rails_make(World& w) {                               // all of it, plainly
    MeshBuilder mb; w.railMade = true; if (!w.nrail) return;
    for (int c = 0; c < w.nrail; c++) {
        RailPart& P = w.rail[c]; const RailCell& C = OTHER_RAIL.cells[c]; P.anchor = V3{(C.i + 0.5) * RAIL_CELL, w.route->gbase, (C.j + 0.5) * RAIL_CELL}; const int v0 = mb.v.n; P.first = mb.io.n; rails_plain(mb, w, c, w.rail[0].anchor); rails_over(mb, c, w.rail[0].anchor, true); rails_crossings(mb, w, c, w.rail[0].anchor); P.count = mb.io.n - P.first; P.beyond = FAR_CITY[FAR_OTHER] && off_track(*w.route, P.anchor.x, P.anchor.z) > FAR_CITY[FAR_OTHER]->off + 200;
        for (int k = 0; k < 3; k++) { P.lo[k] = 1e30f; P.hi[k] = -1e30f; const double o = k == 0 ? w.rail[0].anchor.x : k == 1 ? w.rail[0].anchor.y : w.rail[0].anchor.z; for (int i = v0; i < mb.v.n; i++) { P.lo[k] = (float)m_min((double)P.lo[k], mb.v[i].p[k] + o); P.hi[k] = (float)m_max((double)P.hi[k], mb.v[i].p[k] + o); } }
    }
    w.railFar = mb.finish();
}
// A square of it near the eye: the routine that draws every section's side tracks (build_branches) draws it, with the list of side tracks put aside for this one while it does. The next share of it (RAIL_SHARE pieces of track; the
// stands at its switches come with the first), or with `whole` all of it. True: it is there.
const int RAIL_SHARE = 45;
static bool rails_near(World& w, int c, bool whole) {
    RailWork& j = RAILW; if (j.cell != c) { rails_drop(); int n = 0; for (int i = 0; i < OTHER_RAIL.n; i++) n += OTHER_RAIL.rails[i].sec == RAIL_SEC + c && OTHER_RAIL.rails[i].next >= 0; j.cell = c; j.share = 0; j.of = n <= RAIL_SHARE ? 1 : 2 + n / RAIL_SHARE; }
    const SceneRail* rails = BRANCH_RAILS; const short* sec = BRANCH_SEC; int* chain = CHAIN_OF; const int n = NBRANCH_RAILS; const bool lean = LEAN; MeshBuilder nb, fb;
    BRANCH_RAILS = OTHER_RAIL.rails; NBRANCH_RAILS = OTHER_RAIL.n; BRANCH_SEC = nullptr; CHAIN_OF = OTHER_CHAIN; RAILS_AWAY = true; LEAN = false;
    tracks_near_build(w, RAIL_SEC + c); do build_branches(j.mb, nb, fb, w, RAIL_SEC + c, w.rail[c].anchor, j.share, j.of); while (++j.share < j.of && whole);
    BRANCH_RAILS = rails; NBRANCH_RAILS = n; BRANCH_SEC = sec; CHAIN_OF = chain; RAILS_AWAY = false; LEAN = lean;
    if (WORK.on) tracks_near_build(w, WORK.idx);                 // (a section in the making has the tracks about it gathered)
    nb.v.release(); nb.io.release(); nb.ib.release(); fb.v.release(); fb.io.release(); fb.ib.release();
    if (j.share < j.of) return false;
    rails_crossings(j.mb, w, c, w.rail[c].anchor); rails_over(j.mb, c, w.rail[c].anchor, false); w.rail[c].near = j.mb.finish(); w.rail[c].built = true; j.cell = -1; return true;
}
const double RAIL_NEAR = 300.0, RAIL_KEEP = 380.0;
int world_rails_eye(World& w, V3 eye, int maxBuilds) {
    if (!w.roam || !w.railMade) return 0;
    for (int builds = 0;; builds++) {
        int at = -1; double best = RAIL_NEAR;
        for (int c = 0; c < w.nrail; c++) {
            RailPart& P = w.rail[c]; const double d = length(V3{m_max(m_max(P.lo[0] - eye.x, eye.x - P.hi[0]), 0.0), m_max(m_max(P.lo[1] - eye.y, eye.y - P.hi[1]), 0.0), m_max(m_max(P.lo[2] - eye.z, eye.z - P.hi[2]), 0.0)});
            if (P.built) { if (d > RAIL_KEEP) { mesh_free(P.near); P.built = false; } } else if (d < RAIL_NEAR && c == RAILW.cell) { best = -1; at = c; } else if (d < best) { best = d; at = c; }      // (the one begun is made to its end)
        }
        if (at < 0) rails_drop();
        if (at < 0 || (maxBuilds && builds >= maxBuilds)) return builds;
        rails_near(w, at, !maxBuilds);
    }
}
// (the tools' audit of the water: world.h)
void (*WORLD_AUDIT_MESH)(int kind, int which) = nullptr; void (*WORLD_AUDIT_ROWS)(const MeshBuilder& crops, V3 anchor, bool stands) = nullptr;
// the tools' list of what stands at each switch from `from` to `to` along the line (tools/shot.cpp, SWITCHES): each is told to WORLD_SWITCH_SEEN
void world_switches(World& w, double from, double to) {
    for (int idx = 0; idx < w.nsections; idx++) {
        if ((idx + 1) * SECTION_LEN <= from || idx * SECTION_LEN >= to) continue;
        LEAN = false; MeshBuilder mb; tracks_near_build(w, idx); build_switch_stands(mb, w, idx, route_frame(*w.route, idx * SECTION_LEN).p);
    }
}
void world_audit(World& w, double from, double to) {
    const RouteData& rd = *w.route;
    for (int idx = 0; idx < w.nsections; idx++) {
        Section& sec = w.sections[idx]; if (sec.loaded || (idx + 1) * SECTION_LEN <= from || idx * SECTION_LEN >= to) continue;
        if (WORLD_AUDIT_MESH) WORLD_AUDIT_MESH(0, idx);
        const double s0 = idx * SECTION_LEN; sec.anchor = route_frame(rd, s0).p; LEAN = false;
        MeshBuilder mb; Vec<RoadCut> cuts;
        tracks_near_build(w, idx); street_segs_gather(w, idx);
        gather_cuts(w, idx, cuts, true); build_terrain(mb, rd, sec.anchor, s0, cuts); audit_tris(mb, 0, mb.io.n, sec.anchor, 0);
        const int ia = mb.io.n; build_water(mb, sec.anchor); audit_tris(mb, ia, mb.io.n, sec.anchor, 1);
        if (WORLD_AUDIT_ROWS) {
            MeshBuilder cb; for (int i = 0; i < FIELD_TRIS.n; i++) field_rows(cb, sec.anchor, FIELD_TRIS[i]);
            WORLD_AUDIT_ROWS(cb, sec.anchor, false); cb.clear(); for (int i = 0; i < FIELD_TRIS.n; i++) field_stand(cb, sec.anchor, FIELD_TRIS[i]);
            WORLD_AUDIT_ROWS(cb, sec.anchor, true); cb.clear();
        }
        FIELD_TRIS.n = 0;
        cuts.release(); mb.v.release(); mb.io.release(); mb.ib.release();
    }
    const double size = TILE_CELLS * rd.gstep, reach = quality().farReach;
    for (int tj = 0; tj < w.ntz; tj++)
        for (int ti = 0; ti < w.ntx; ti++) {
            Tile& t = w.tiles[tj * w.ntx + ti]; if (t.loaded) continue;
            const double cx = tile_x(w, ti) + size / 2, cz = tile_z(w, tj) + size / 2; double ts, lat;
            route_locate(rd, cx, cz, ts, lat);
            const V3 np = route_frame(rd, m_clamp(ts, 0, route_length(rd))).p;
            const double dt = m_sqrt((cx - np.x) * (cx - np.x) + (cz - np.z) * (cz - np.z));
            if (dt > reach + size * 0.71 || ts < from || ts > to) continue;
            t.near = dt < size * 0.71 + 60; if (WORLD_AUDIT_MESH) WORLD_AUDIT_MESH(1, tj * w.ntx + ti);
            build_tile(w, ti, tj); mesh_free(t.mesh); t.loaded = false; w.tilesLoaded--;
        }
}

void world_init(World& w, const RouteData& rd, const SceneData& sc) {
    AREAS = &sc;
    crossings_scan(rd, sc);
    crossings_scan_joints(rd, sc);
    wire_supports(rd, sc);
    for (int i = 0; i < rd.nstops; i++) {
        if (!rd.stops[i].name) continue;
        if (same_name(rd.stops[i].name, "Kenosha")) CITY_S[0] = rd.stops[i].s;
        if (same_name(rd.stops[i].name, "Racine")) CITY_S[1] = rd.stops[i].s;
    }
    w.route = &rd; w.scene = &sc;
    static int chainGen = -1;
    if (!CHAIN_OF || chainGen != LINE_GEN) {
        if (CHAIN_OF) el_free(CHAIN_OF);
        chainGen = LINE_GEN;
        CHAIN_OF = (int*)el_alloc(sizeof(int) * (usize)(NBRANCH_RAILS + 1));
        for (int i = 0, c = -1; i < NBRANCH_RAILS; i++) { if (chain_prev(i) < 0) c++; CHAIN_OF[i] = c; }
    }
    w.nsections = (int)(route_length(rd) / SECTION_LEN) + 1;   // the last one runs past the end
    w.sections = (Section*)el_alloc(sizeof(Section) * (usize)w.nsections);
    memset((void*)w.sections, 0, sizeof(Section) * (usize)w.nsections);
    w.ntx = (rd.gnx - 1 + TILE_CELLS - 1) / TILE_CELLS; w.ntz = (rd.gnz - 1 + TILE_CELLS - 1) / TILE_CELLS;
    w.tiles = (Tile*)el_alloc(sizeof(Tile) * (usize)(w.ntx * w.ntz));
    memset((void*)w.tiles, 0, sizeof(Tile) * (usize)(w.ntx * w.ntz));
    w.loadedCount = w.tilesLoaded = w.buildsTotal = 0;
    w.nfar = far_cells(); w.far = nullptr;      // the city beyond the line's reach (far_city.h)
    if (w.nfar) { w.far = (FarPart*)el_alloc(sizeof(FarPart) * (usize)w.nfar); memset((void*)w.far, 0, sizeof(FarPart) * (usize)w.nfar); }
    w.shore = nullptr;
    w.nrail = OTHER_RAIL.ncells; w.rail = nullptr; w.railFar = Mesh{}; w.railMade = false;      // another line's railway
    OVER_OWN = bank_over(rd, 0, 15.24); OVER_OTHER = OTHER_RAIL.rd ? bank_over(*OTHER_RAIL.rd, OTHER_RAIL.s0, 15.24) : BankOver{0, 0};      // (the bents' places: a line's own stand by its distances, the other line's as src/line.cpp sets them)
    if (OTHER_CHAIN) { el_free(OTHER_CHAIN); OTHER_CHAIN = nullptr; }
    if (w.nrail) {
        w.rail = (RailPart*)el_alloc(sizeof(RailPart) * (usize)w.nrail); memset((void*)w.rail, 0, sizeof(RailPart) * (usize)w.nrail); OTHER_CHAIN = (int*)el_alloc(sizeof(int) * (usize)(OTHER_RAIL.n + 1));
        for (int i = 0, c = -1; i < OTHER_RAIL.n; i++) { if (!i || OTHER_RAIL.rails[i - 1].next != i) c++; OTHER_CHAIN[i] = c; }
    }
    abut_init(w);
    plats_init(rd, sc);
    dip_lids_init(w);
    for (int i = 0; i < sc.novers && i < MAX_OVERS; i++) {
        OVER_L[i] = 0; OVER_R[i] = 0;
        for (int k = 0; k < NBRANCH_RAILS; k++) {
            const SceneRail& p = BRANCH_RAILS[k];
            Frame f = route_frame(rd, sc.overs[i].s);
            if ((p.x - f.p.x) * (p.x - f.p.x) + (p.z - f.p.z) * (p.z - f.p.z) > 60 * 60 || (p.kind & 1) || !rail_here(k)) continue;
            double s_, lat; route_locate(rd, p.x, p.z, s_, lat);
            if (m_abs(s_ - sc.overs[i].s) > 25 || m_abs(lat) > 50) continue;
            if (lat < 0) OVER_L[i] = (float)m_min((double)OVER_L[i], lat - 3.6); else OVER_R[i] = (float)m_max((double)OVER_R[i], lat + 3.6);
        }
    }
    w.showConfidence = false; w.hideUndated = false; w.hideSrc = 0; w.roam = false;
    w.season = SE = Season{LEAF_FULL, false, 1.0}; fields_season(0, false, 1);
    w.dir = 1; other_yards_init(); other_crossings_init(w);
}

double world_lamplight_from(const Section& s, V3 eye, int which) {
    if (which) return s.loaded && s.lights2.id ? box_from(s, s.light2Lo, s.light2Hi, eye) : 1e30;
    return s.loaded && s.lights.id ? box_from(s, s.lightLo, s.lightHi, eye) : 1e30;
}
double world_crops_off(const World& w, int i, V3 eye) { const Section& s = w.sections[i]; return s.loaded && s.crops.id ? box_from(s, s.cropLo, s.cropHi, eye) : 1e30; }
// keepBase: only what differs between a section's two forms is let go, to be built again in the other (build_section)
static void section_free(World& w, Section& sec, bool keepBase) {
    mesh_free(sec.mesh); mesh_free(sec.lights2); mesh_free(sec.lodNear2); mesh_free(sec.lodFar2);
    mesh_free(sec.wide);
    if (sec.bands) { for (int c = 0; c < 2 * WIDE_BANDS; c++) mesh_free(sec.bands[c].close); el_free(sec.bands); sec.bands = nullptr; }
    if (keepBase) return;
    mesh_free(sec.base); mesh_free(sec.lights); mesh_free(sec.lodNear); mesh_free(sec.lodFar); mesh_free(sec.crops);
    sec.loaded = false; w.loadedCount--; stand_drop((int)(&sec - w.sections)); frogs_drop((int)(&sec - w.sections));
}
void world_roam(World& w, bool on) { if (w.roam != on) { w.roam = on; world_reload(w); } }
int world_eye(World& w, V3 eye, int maxBuilds) {
    if (!w.roam) return 0;
    int builds = 0;
    for (;;) {
        int bi = -1, bc = 0; double bd = WIDE_NEAR;         // the nearest band wanted and not yet built
        for (int i = 0; i < w.nsections; i++) {
            Section& sec = w.sections[i];
            if (!sec.loaded || !sec.bands) continue;
            for (int c = 0; c < 2 * WIDE_BANDS; c++) {
                WideBand& b = sec.bands[c];
                if (!b.count) continue;
                const double d = box_from(sec, V3{b.lo[0], b.lo[1], b.lo[2]}, V3{b.hi[0], b.hi[1], b.hi[2]}, eye);
                if (b.close.id) { if (d > WIDE_KEEP) mesh_free(b.close); }
                else if (d < bd) { bd = d; bi = i; bc = c; }
            }
        }
        // (and the quarters of the far city's tiles, in the same way: of each the houses, and what lies between them)
        int fi = -1, fq = 0;
        for (int i = 0; i < w.nfar; i++) {
            FarPart& P = w.far[i]; if (!P.loaded) continue;
            for (int k = 0; k < 8; k++) {
                if (k < 4 ? !P.count[k] : P.lo[k][0] > P.hi[k][0]) continue;
                const V3 e = eye - P.anchor; const double d = length(V3{m_max(m_max(P.lo[k][0] - e.x, e.x - P.hi[k][0]), 0.0), m_max(m_max(P.lo[k][1] - e.y, e.y - P.hi[k][1]), 0.0), m_max(m_max(P.lo[k][2] - e.z, e.z - P.hi[k][2]), 0.0)});
                if (P.close[k].id) { if (d > WIDE_KEEP) { mesh_free(P.close[k]); if (k >= 4) mesh_free(P.lamps[k - 4]); } }
                else if (d < bd) { bd = d; fi = i; fq = k; }
            }
        }
        if ((bi < 0 && fi < 0) || (maxBuilds && builds >= maxBuilds)) break;
        if (fi >= 0 && fq >= 4) {
            MeshBuilder mb, lt; FarPart& P = w.far[fi]; far_yard(mb, &lt, w, fi, fq - 4, P.anchor, true, nullptr, nullptr); P.close[fq] = mb.finish(); P.lamps[fq - 4] = lt.finish(); builds++;
            if (!P.close[fq].id) P.lo[fq][0] = 1e30f, P.hi[fq][0] = -1e30f;      // (nothing came of it: not asked for again)
            continue;
        }
        if (fi >= 0) { MeshBuilder mb; const FarRef W = far_ref(fi); far_buildings(mb, w, *W.city, *W.cell, fq, w.far[fi].anchor, true); w.far[fi].close[fq] = mb.finish(); builds++; if (!w.far[fi].close[fq].id) w.far[fi].count[fq] = 0; continue; }
        build_band_close(w, bi, bc); builds++;
        if (!w.sections[bi].bands[bc].close.id) w.sections[bi].bands[bc].lo[0] = w.sections[bi].bands[bc].hi[0] = 1e30f;      // (nothing came of it: its box put out of reach, so that it is not asked for again; its plain run stays)
    }
    return builds;
}
bool world_loaded_at(const World& w, double s) {
    int i = (int)(s / SECTION_LEN);
    return i >= 0 && i < w.nsections && w.sections[i].loaded;
}
// Is the section from a to b along the line to be in full for a train at s: within `back` behind it and `fore` ahead? Round
// the Loop the player's train may be on the southbound line (Wells and Van Buren Streets), up to 650 m from the place
// the line has at its s, with the buildings beside it in the sections of the line's own sides of the Loop: while the
// train is anywhere on that round, every section of it is in full.
static bool form_full(const RouteData& rd, double a, double b, double s, double back, double fore) {
    if (b > s - back && a < s + fore) return true;
    return rd.nalt > 1 && s > rd.altS0 - 100 && s < rd.altS1 + 100 && b > rd.altS0 && a < rd.altS1;
}
const double SECTION_AT_ONCE = 600;      // m: a section not there and nearer the train than this is built whole in the one frame
// piece: a section is built whole, as with maxBuilds 0, but one at a call; with none left to build, a tile of the far ground. left: how many sections and tiles wanted are not there yet (maxBuilds -1: they are only counted).
static void world_build(World& w, double s, int maxBuilds, bool piece, int left[2]) {
    left[0] = left[1] = 0;
    if (WORLD_NO_BUILD) return;
    if (maxBuilds >= 0 && !w.railMade) rails_make(w);
    const Quality& Q = quality();
    int builds = 0;
    if (!maxBuilds || piece) section_drop();                     // (everything wanted is built here and now)
    const double lean = w.roam ? w.along : w.dir > 0 ? 1 : -1;   // (a train has the more of the line ahead of it; the free camera as much more the way it looks as it looks along it, and the same all told)
    auto share = [&](double ahead, double behind, double way) { return (ahead + behind) / 2 + (ahead - behind) / 2 * way; };
    const double back = share(Q.loadAhead, Q.loadBehind, -lean), fore = share(Q.loadAhead, Q.loadBehind, lean);
    // (the form: in full within fullAhead and fullBehind, lean beyond; a section is built again in the other form when
    // it comes within them, or has gone KEEP_MARGIN beyond them. At Ultra every section is in full.)
    const double fback = share(Q.fullAhead, Q.fullBehind, -lean), ffore = share(Q.fullAhead, Q.fullBehind, lean);
    int nearest = -1;                                            // (the free camera, which may have come from anywhere: of the sections not there the nearest to it is built first)
    if (w.roam && maxBuilds && !piece && !WORK.on) { double best = 1e30; for (int i = 0; i < w.nsections; i++) { const double a = i * SECTION_LEN, b = a + SECTION_LEN, d = m_abs((a + b) / 2 - s); if (!w.sections[i].loaded && b > s - back && a < s + fore && d < best) { best = d; nearest = i; } } }
    for (int i = 0; i < w.nsections; i++) {
        double a = i * SECTION_LEN, b = a + SECTION_LEN;
        Section& sec = w.sections[i];
        bool want = b > s - back && a < s + fore;
        bool keep = b > s - back - KEEP_MARGIN && a < s + fore + KEEP_MARGIN;
        if (sec.loaded && !keep) { if (WORK.on && WORK.idx == i) section_drop(); section_free(w, sec); continue; }
        if (!want && !sec.loaded) continue;
        const bool full = WORLD_FORCE_FORM ? WORLD_FORCE_FORM == 1 : form_full(*w.route, a, b, s, fback, ffore), again = sec.loaded;
        if (again && (sec.full == full || (!full && form_full(*w.route, a, b, s, fback + KEEP_MARGIN, ffore + KEEP_MARGIN)))) continue;
        if (WORK.on || (maxBuilds && builds >= maxBuilds) || (nearest >= 0 && i != nearest)) { left[0]++; continue; }
        if (!again && WORLD_SPLIT_TEST) { build_section(w, i, false); section_free(w, sec, true); build_section(w, i, true, true); }
        else if (maxBuilds && !piece) section_begin(WORK, i, full, again);
        else build_section(w, i, full, again);
        builds++;
    }
    if (WORK.on) {                                               // (a run: a step a frame, those with nothing to do passed over)
        // (one missing close to the train, as a leap or a machine that cannot keep up may leave it, is not waited for)
        const double a = WORK.idx * SECTION_LEN; const bool now = !w.sections[WORK.idx].loaded && a < s + SECTION_AT_ONCE && a + SECTION_LEN > s - SECTION_AT_ONCE;
        // (after 0.2.99, the steps being finer: a machine of few frames a second at a high speed would fall behind with one a frame. How far
        // short of the edge of what is held the one in hand has come says how late it is: a step more for every 400 m of that, four at most)
        const double edge = w.dir > 0 ? s + fore - a : a + SECTION_LEN - (s - back); int steps = w.sections[WORK.idx].loaded ? 1 : 1 + (int)(w.roam ? m_clamp(left[0] / 2.0, 0, 3) : m_clamp(edge / (2 * SECTION_LEN), 0, 3));      // (the free camera: a step more for every two still to come)
        while (WORK.on) if (section_step(w, WORK) && !now && --steps <= 0) break;
        builds = 1;
    }
    // a frame of a run that builds none makes ready one street of those the next will want
    if (maxBuilds && !piece && !builds) road_memo_ahead(w, w.dir > 0 ? (int)(-m_floor(-(s + fore) / SECTION_LEN)) : (int)m_floor((s - back) / SECTION_LEN) - 1);
    // distant ground: tiles within reach of the track and within sight of the train
    const V3 here = w.roam ? w.roamAt : route_frame(*w.route, s).p;
    double size = TILE_CELLS * w.route->gstep; double farWant[2 << NFAR_CITY], farHold[2 << NFAR_CITY]; farWant[0] = farHold[0] = -1e9;      // (by the areas that have a tile: as far as any of them asks for it. One bit more than there are areas: the last area's where only the free camera has it)
    for (int k = 0; k <= NFAR_CITY; k++) { const FarCity* F = k < NFAR_CITY ? FAR_CITY[k] : w.roam ? FAR_CITY[FAR_OTHER] : nullptr; const double a = F ? far_reach(w, *F, here, 0) : -1e9, h = m_min(F ? far_reach(w, *F, here, 200) : -1e9, Q.farRadius); for (int m = 0; m < 1 << k; m++) { farWant[m | 1 << k] = m_max(farWant[m], a); farHold[m | 1 << k] = m_max(farHold[m], h); } }
    const bool busy = !w.roam && maxBuilds && builds;         // (in a run, a frame that has built a section builds no tile as well: 0.2.94. For the free camera it does, and the nearest tile first)
    builds = 0; const bool choose = w.roam && maxBuilds && !piece; int ci = -1, cj = 0; double cd = 1e30;
    for (int tj = 0; tj < w.ntz; tj++)
        for (int ti = 0; ti < w.ntx; ti++) {
            Tile& t = w.tiles[tj * w.ntx + ti];
            double cx = tile_x(w, ti) + size / 2, cz = tile_z(w, tj) + size / 2;
            double d = m_sqrt((cx - here.x) * (cx - here.x) + (cz - here.z) * (cz - here.z));
            if (t.loaded && d > (t.reach >= 3 ? farHold[t.reach - 2] : Q.farRadius) + size) { mesh_free(t.mesh); t.loaded = false; w.tilesLoaded--; continue; }
            if (t.loaded || d > Q.farRadius) continue;
            if (t.reach == 2 || (t.reach >= 3 && d > farWant[t.reach - 2])) continue;
            if (busy || (maxBuilds && builds >= maxBuilds)) { left[1]++; continue; }
            if (!t.reach) { tile_measure(w, t, ti, tj); if (t.reach == 2 || (t.reach >= 3 && d > farWant[t.reach - 2])) continue; }
            if (choose) { left[1]++; if (d < cd) { cd = d; ci = ti; cj = tj; } continue; }
            WORLD_DID[0] = -1; WORLD_DID[1] = ti; WORLD_DID[2] = tj; build_tile(w, ti, tj); builds++;
        }
    if (ci >= 0) { WORLD_DID[0] = -1; WORLD_DID[1] = ci; WORLD_DID[2] = cj; build_tile(w, ci, cj); left[1]--; }
    if (w.nfar) left[1] += far_build(w, here, maxBuilds, piece, w.roam || (!WORK.on && !busy && !(maxBuilds > 0 && builds)));
    left[1] += shore_land_build(w, here, maxBuilds, piece, !WORK.on && !busy && !(maxBuilds > 0 && (builds || ci >= 0)));      // (the land out to the lake: a piece in a frame that has built nothing else)
}
void world_update(World& w, double s, int maxBuilds) { int left[2]; world_build(w, s, maxBuilds, false, left); }
bool world_update_piece(World& w, double s, bool count, int left[2]) { world_build(w, s, count ? -1 : 1, true, left); return !left[0] && !left[1]; }

// How far a tile is from the track, measured once, as that does not change: whether it is drawn at all, and on what account (Tile::reach)
static void tile_measure(const World& w, Tile& t, int ti, int tj) {
    const double size = TILE_CELLS * w.route->gstep, cx = tile_x(w, ti) + size / 2, cz = tile_z(w, tj) + size / 2, reach = quality().farReach; double ts, lat; route_locate(*w.route, cx, cz, ts, lat); const V3 np = route_frame(*w.route, m_clamp(ts, 0, route_length(*w.route))).p;
    const double dt = m_sqrt((cx - np.x) * (cx - np.x) + (cz - np.z) * (cz - np.z));
    int fc = far_city_at(ti, tj); if ((fc >> FAR_OTHER & 1) && dt > FAR_CITY[FAR_OTHER]->off) fc ^= 3 << FAR_OTHER;
    const double bx = m_clamp(cx, BANK_BOX[0], BANK_BOX[2]), bz = m_clamp(cz, BANK_BOX[1], BANK_BOX[3]);      // (the C&NW's bank stands on its ground wherever the free camera comes to it, however far from the line in use it runs: cnw_bank.h)
    t.bare = !fc && dt > reach + size * 0.71 && m_abs(cx - bx) + m_abs(cz - bz) + bank_off(bx, bz) < size; if (t.bare) fc = 2 << FAR_OTHER;
    t.reach = (signed char)(dt <= reach + size * 0.71 ? 1 : 2 + fc); t.near = dt < size * 0.71 + 60;      // (3 and on: the ground of the city beyond the line's reach)
}
// ---- what the land out to the lake is lent (shore_land.h) ----
bool world_tile_there(World& w, int ti, int tj) { if (ti < 0 || tj < 0 || ti >= w.ntx || tj >= w.ntz) return false; Tile& t = w.tiles[tj * w.ntx + ti]; if (!t.reach) tile_measure(w, t, ti, tj); return t.reach == 1 || (t.reach >= 3 && !t.bare); }
bool world_corner_drawn(const RouteData& rd, int gi, int gj, V3& p) { bool lake; p = wide_node(rd, gi, gj, &lake); return !lake; }
Col world_land_colour(const RouteData& rd, double x, double z, double steep, double over) {
    // (the great plain's, a little lighter and darker in turn every few hundred metres, and browner where it falls steeply away, as the ground near the line is)
    auto tone = [&](double size, int seed) { const double fx = x / size, fz = z / size; const int i = (int)m_floor(fx), j = (int)m_floor(fz); auto e = [](double t) { return t * t * (3 - 2 * t); }; const double u = e(fx - i), v = e(fz - j); return (hash2(i + seed, j) * (1 - u) + hash2(i + 1 + seed, j) * u) * (1 - v) + (hash2(i + seed, j + 1) * (1 - u) + hash2(i + 1 + seed, j + 1) * u) * v; };
    const double g = 0.94 + 0.08 * tone(700, 11) + 0.05 * tone(260, 57); const Col plain = SE.snow ? rgb(0.84, 0.86, 0.90) : fields_far(), far = blend(SE.snow ? plain : rgb(plain.r / 255.0 * g, plain.g / 255.0 * g, plain.b / 255.0 * g), grass(0.4, 0.5, 1, 0), 0.55 * steep);
    // (from where the farthest corner of a tile lies: of this line's own, or from another line of the main line's, whose ground is laid there as well)
    const RouteData& M = route_howard_dempster; double s, lat, l; auto off = [&](const RouteData& r) { double q; route_locate(r, x, z, q, lat); if (&r == &rd) s = q; const V3 p = route_frame(r, m_clamp(q, 0, route_length(r))).p; return m_sqrt((x - p.x) * (x - p.x) + (z - p.z) * (z - p.z)); };
    l = &rd != &M ? off(rd) : 1e9; const double m = off(M); l = m_min(l, m);
    // (towards its last edge, west of the line and past Milwaukee, the plain's own colour: `past` of tools/shore_land.py)
    auto hypot = [](double a, double b) { a = m_max(a, 0); b = m_max(b, 0); return m_sqrt(a * a + b * b); }; const bool north = z < route_frame(M, route_length(M)).p.z;
    double past = lat < 0 || north ? hypot(m - SHORE_ENDS[2], z - SHORE_ENDS[3]) : 0; if (north) past = m_min(past, hypot(SHORE_ENDS[0] - x, SHORE_ENDS[1] - z)); past = m_max(past, z - SHORE_ENDS[5] + SHORE_ENDS[4]);
    const double t = m_clamp(past / (0.85 * SHORE_ENDS[4]), 0, 1); auto last = [&](Col c) { return t > 0 ? blend(c, plain, t * t * (3 - 2 * t)) : c; };
    const double d = m_clamp((l - (quality().farReach + TILE_CELLS * rd.gstep * 1.42)) / 1100, 0, 1); if (d >= 1) return last(far);
    const int gi = (int)m_floor((x - rd.gx0) / rd.gstep + 0.5), gj = (int)m_floor((z - rd.gz0) / rd.gstep + 0.5); const Col near = ground_colour(x, z, s, hash2(gi, gj), hash2(gi / 3, gj / 3 + 9), steep);
    double sw; return last(blend(!SE.snow && shore1950_zone(x, z, &sw) >= 2 ? blend(near, beach_sand(hash2(gi, gj), over), sw) : near, far, d * d * (3 - 2 * d)));      // (the beach at Foster Avenue has its own sand, as in the wide ground)
}

void world_reload(World& w) {
    section_drop(); far_free_all(w); rails_free(w);
    for (int i = 0; i < w.nsections; i++)
        if (w.sections[i].loaded) section_free(w, w.sections[i]);
}

// The render quality has changed: everything built to the old level is let go (the sections, the tiles of far ground and
// what was measured of the tiles' reach), to be built again by world_update.
void world_requality(World& w) {
    world_reload(w); shore_land_drop(w);
    for (int i = 0; i < w.ntx * w.ntz; i++) {
        if (w.tiles[i].loaded) { mesh_free(w.tiles[i].mesh); w.tiles[i].loaded = false; w.tilesLoaded--; }
        w.tiles[i].reach = 0;
    }
}
void world_set_season(World& w, Season s) {
    w.season = SE = s; fields_season(s.day, s.snow, s.green);
    world_reload(w); shore_land_drop(w);
    for (int i = 0; i < w.ntx * w.ntz; i++)
        if (w.tiles[i].loaded) { mesh_free(w.tiles[i].mesh); w.tiles[i].loaded = false; w.tilesLoaded--; }
}
int world_mesh_count(const World& w) {
    int n = shore_land_meshes(w);
    for (int i = 0; i < w.nsections; i++) if (w.sections[i].loaded) {
        const Section& c = w.sections[i]; n += (c.mesh.id != 0) + (c.lights.id != 0) + (c.lodNear.id != 0) + (c.lodFar.id != 0) + (c.wide.id != 0) + (c.crops.id != 0);
        n += (c.base.id != 0) + (c.lights2.id != 0) + (c.lodNear2.id != 0) + (c.lodFar2.id != 0);
        if (c.bands) for (int k = 0; k < 2 * WIDE_BANDS; k++) n += c.bands[k].close.id != 0;
    }
    for (int i = 0; i < w.ntx * w.ntz; i++) if (w.tiles[i].loaded) n += w.tiles[i].mesh.id != 0;
    for (int i = 0; i < w.nfar; i++) { n += (w.far[i].mesh.id != 0) + (w.far[i].glows.id != 0); for (const Mesh& m : w.far[i].close) n += m.id != 0; for (const Mesh& m : w.far[i].lamps) n += m.id != 0; }
    n += w.railFar.id != 0; for (int c = 0; c < w.nrail; c++) n += w.rail[c].near.id != 0;
    if (WORK.on) for (const MeshBuilder* b : WORK_MESH) n += b->gid != 0;      // (begun, and not all handed over yet)
    return n;
}
void world_free(World& w) {
    world_reload(w);
    for (int i = 0; i < w.ntx * w.ntz; i++)
        if (w.tiles[i].loaded) mesh_free(w.tiles[i].mesh);
    shore_land_drop(w);
    el_free(w.sections); el_free(w.tiles); if (w.far) el_free(w.far); if (w.rail) el_free(w.rail); w.rail = nullptr; w.nrail = 0;
    w.sections = nullptr; w.tiles = nullptr; w.far = nullptr; w.nfar = 0; w.nsections = w.loadedCount = w.tilesLoaded = 0;
}
