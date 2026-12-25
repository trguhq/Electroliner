// A freight train on the yards' tracks (src/freight_move.h). After 0.2.82.
#include "base.h"
#include "train.h"
#include "freight_move.h"

namespace {
float* CUM = nullptr;       // beside each point of the moves: metres along its leg
float (*BOX)[4] = nullptr;  // each leg's track off the main line: the least and most of x and of z
void ready() {
    if (CUM) return;
    CUM = (float*)el_alloc(sizeof(float) * (usize)(FREIGHT_NMOVE_PTS + 1));
    BOX = (float (*)[4])el_alloc(sizeof(float) * 4 * (usize)(FREIGHT_NLEGS + 1));
    for (int l = 0; l < FREIGHT_NLEGS; l++) {
        const FreightLeg& L = FREIGHT_LEGS[l]; double c = 0;
        BOX[l][0] = BOX[l][2] = 1e30f; BOX[l][1] = BOX[l][3] = -1e30f;
        for (int i = 0; i < L.n; i++) {
            const FreightMovePt& p = FREIGHT_MOVE_PTS[L.first + i];
            if (!p.on) { if (p.x < BOX[l][0]) BOX[l][0] = p.x; if (p.x > BOX[l][1]) BOX[l][1] = p.x; if (p.z < BOX[l][2]) BOX[l][2] = p.z; if (p.z > BOX[l][3]) BOX[l][3] = p.z; }
            if (i) { const FreightMovePt& q = FREIGHT_MOVE_PTS[L.first + i - 1]; const double dx = p.x - q.x, dy = p.y - q.y, dz = p.z - q.z; c += m_sqrt(dx * dx + dy * dy + dz * dz); }
            CUM[L.first + i] = (float)c;
        }
    }
}
bool same(const char* a, const char* b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }
int find(const char* name) { for (int i = 0; i < FREIGHT_NMOVES; i++) if (same(FREIGHT_MOVES[i].name, name)) return i; return -1; }
// how long a run of d metres from a stand to a stand takes at yard speed, and how far along it the train is after t seconds
const double ACC = 0.12, DEC = 0.20;
double run_time(double d) {
    const double da = FM_SPEED * FM_SPEED / (2 * ACC), db = FM_SPEED * FM_SPEED / (2 * DEC);
    if (d <= 0) return 0;
    if (d >= da + db) return (d - da - db) / FM_SPEED + FM_SPEED / ACC + FM_SPEED / DEC;
    const double vp = m_sqrt(2 * d * ACC * DEC / (ACC + DEC));      // it never reaches yard speed
    return vp / ACC + vp / DEC;
}
double run_dist(double d, double t, double* v) {
    double vp = FM_SPEED; const double da0 = FM_SPEED * FM_SPEED / (2 * ACC), db0 = FM_SPEED * FM_SPEED / (2 * DEC);
    if (d < da0 + db0) vp = m_sqrt(2 * d * ACC * DEC / (ACC + DEC));
    const double ta = vp / ACC, tb = vp / DEC, da = vp * vp / (2 * ACC), db = vp * vp / (2 * DEC), tc = (d - da - db) / vp;
    if (t <= 0) { if (v) *v = 0; return 0; }
    if (t < ta) { if (v) *v = ACC * t; return 0.5 * ACC * t * t; }
    if (t < ta + tc) { if (v) *v = vp; return da + vp * (t - ta); }
    if (t < ta + tc + tb) { const double u = ta + tc + tb - t; if (v) *v = DEC * u; return d - 0.5 * DEC * u * u; }
    if (v) *v = 0;
    return d;
}
// how long it is, on such a run of d metres, until x metres of it are run
double run_reach(double d, double x) {
    if (x <= 0) return 0;
    if (x >= d) return run_time(d);
    double vp = FM_SPEED; const double da0 = FM_SPEED * FM_SPEED / (2 * ACC), db0 = FM_SPEED * FM_SPEED / (2 * DEC);
    if (d < da0 + db0) vp = m_sqrt(2 * d * ACC * DEC / (ACC + DEC));
    const double da = vp * vp / (2 * ACC), db = vp * vp / (2 * DEC);
    if (x < da) return m_sqrt(2 * x / ACC);
    if (x < d - db) return vp / ACC + (x - da) / vp;
    return run_time(d) - m_sqrt(2 * (d - x) / DEC);
}
}   // namespace

int fm_for(int point, int dir, bool in) {
    // (src/freight_run.cpp's POINTS: 0 the Oakton Street interchange, 1 and 2 Pettibone Yard's two ends, 5 the Racine interchange)
    const char* nm = nullptr;
    if (point == 0) nm = in ? (dir < 0 ? "oakton_in" : nullptr) : (dir > 0 ? "oakton_out_north" : nullptr);
    else if (point == 1 || point == 2) nm = in ? (dir > 0 ? "pettibone_in_from_south" : "pettibone_in_from_north") : (dir > 0 ? "pettibone_out_north" : "pettibone_out_south");
    else if (point == 5) nm = in ? (dir > 0 ? "racine_in" : nullptr) : (dir < 0 ? "racine_out_south" : nullptr);
    return nm ? find(nm) : -1;
}
int fm_legs(int move, int* first) { if (move < 0 || move >= FREIGHT_NMOVES) { if (first) *first = 0; return 0; } if (first) *first = FREIGHT_MOVES[move].firstLeg; return FREIGHT_MOVES[move].nlegs; }
int fm_leg_dir(int leg) { return FREIGHT_LEGS[leg].dir; }
double fm_leg_length(int leg) { ready(); const FreightLeg& L = FREIGHT_LEGS[leg]; return CUM[L.first + L.n - 1]; }
V3 fm_point(int leg, double arc, double* s, int* on) {
    ready();
    const FreightLeg& L = FREIGHT_LEGS[leg]; const float* c = CUM + L.first;
    int lo = 0, hi = L.n - 1;
    while (hi - lo > 1) { const int m = (lo + hi) / 2; if (c[m] <= arc) lo = m; else hi = m; }
    const FreightMovePt& a = FREIGHT_MOVE_PTS[L.first + lo]; const FreightMovePt& b = FREIGHT_MOVE_PTS[L.first + hi];
    const double span = c[hi] - c[lo], u = span > 1e-6 ? (arc - c[lo]) / span : 0, uc = m_clamp(u, 0.0, 1.0);
    if (s) *s = a.s + (b.s - a.s) * uc;
    if (on) *on = uc < 0.5 ? a.on : b.on;
    return V3{a.x + (b.x - a.x) * u, a.y + (b.y - a.y) * u, a.z + (b.z - a.z) * u};
}
Placement fm_place(int leg, double arc, double len, const FreightCar& f) {
    const int d = FREIGHT_LEGS[leg].dir;
    const double m = arc - (d > 0 ? f.mid : len - f.mid);         // the vehicle's middle: that far behind the leading end
    const V3 a = fm_point(leg, m + d * f.truckC / 2), b = fm_point(leg, m - d * f.truckC / 2);      // its truck towards the locomotive's end, and the other
    const V3 fwd = normalize(a - b) * (f.turned ? -1.0 : 1.0);
    Placement p; p.o = (a + b) * 0.5; p.x = normalize(cross(fwd, V3{0, 1, 0})); p.y = cross(p.x, fwd); p.z = fwd * -1.0;
    return p;
}
void fm_leg_run(int move, int k, double len, bool in, double* a0, double* a1) {
    const FreightMove& M = FREIGHT_MOVES[move]; const double L = fm_leg_length(M.firstLeg + k);
    *a0 = len; *a1 = L;
    if (k == 0) *a0 = len + (in ? 5.0 : 3.0);                    // (clear of the place its run ends at on the main; clear of the end of its yard track)
    if (k == M.nlegs - 1) *a1 = L - (in ? 3.0 : 5.0);
    if (*a1 < *a0) *a1 = *a0;
}
double fm_duration(int move, double len, bool in) {
    if (move < 0) return 0;
    const FreightMove& M = FREIGHT_MOVES[move]; double t = 0;
    for (int k = 0; k < M.nlegs; k++) { double a0, a1; fm_leg_run(move, k, len, in, &a0, &a1); t += run_time(a1 - a0) + (k ? FM_REVERSE_STAND : 0); }
    return t;
}
bool fm_at(int move, double len, bool in, double t, int* leg, double* arc, double* v) {
    if (move < 0 || FREIGHT_MOVES[move].nlegs < 1) return false;
    const FreightMove& M = FREIGHT_MOVES[move];
    for (int k = 0; k < M.nlegs; k++) {
        double a0, a1; fm_leg_run(move, k, len, in, &a0, &a1);
        if (k) { if (t < FM_REVERSE_STAND) { *leg = M.firstLeg + k; *arc = a0; if (v) *v = 0; return true; } t -= FM_REVERSE_STAND; }
        const double T = run_time(a1 - a0);
        if (t < T || k == M.nlegs - 1) { *leg = M.firstLeg + k; *arc = a0 + run_dist(a1 - a0, t, v); return true; }
        t -= T;
    }
    return false;
}
double fm_main_front(int move, double len, bool in, int dir) {
    const FreightMove& M = FREIGHT_MOVES[move]; double a0, a1, s = 0;
    if (in) { fm_leg_run(move, 0, len, true, &a0, &a1); fm_point(M.firstLeg, a0, &s); }
    else { fm_leg_run(move, M.nlegs - 1, len, false, &a0, &a1); fm_point(M.firstLeg + M.nlegs - 1, a1, &s); }
    (void)dir;
    return s;
}
bool fm_holds(int leg, double arc, double len, int track, double ahead, double* s0, double* s1) {
    bool any = false; double lo = 1e18, hi = -1e18;
    const double front = m_min(arc + m_max(ahead, 0.0), m_max(fm_leg_length(leg), arc)), span = front - (arc - len);
    const int n = (int)(span / 6.0) + 2;
    for (int i = 0; i <= n; i++) {
        double s; int on; fm_point(leg, m_max(front - span * i / n, 0.0), &s, &on);
        if (on != track + 1) continue;
        any = true; lo = m_min(lo, s); hi = m_max(hi, s);
    }
    if (any) { *s0 = lo; *s1 = hi; }
    return any;
}
bool fm_will_hold(int move, int k, double arc, double len, int track, double* s0, double* s1) {
    ready();
    const FreightMove& M = FREIGHT_MOVES[move]; bool any = false; double lo = 1e18, hi = -1e18;
    for (int q = k; q < M.nlegs; q++) {
        const FreightLeg& L = FREIGHT_LEGS[M.firstLeg + q]; const float* c = CUM + L.first;
        const double from = q == k ? arc - len : 0.0;              // (what lies behind the train's rear on this leg is done with)
        for (int i = 0; i < L.n; i++) {
            const FreightMovePt& p = FREIGHT_MOVE_PTS[L.first + i];
            if (c[i] < from || p.on != track + 1) continue;
            any = true; lo = m_min(lo, (double)p.s); hi = m_max(hi, (double)p.s);
        }
    }
    if (any) { *s0 = lo; *s1 = hi; }
    return any;
}
bool fm_track_near(int move, int k, double arc, double len, bool onward, V3 p, double reach) {
    ready();
    const FreightMove& M = FREIGHT_MOVES[move]; const double r2 = reach * reach;
    for (int q = k; q < M.nlegs; q++) {
        const FreightLeg& L = FREIGHT_LEGS[M.firstLeg + q]; const float* c = CUM + L.first;
        const double from = q == k ? arc - len : 0.0, to = q == k && !onward ? arc : 1e18;
        for (int i = 0; i + 1 < L.n; i++) {
            if (c[i + 1] < from || c[i] > to) continue;
            const FreightMovePt& a = FREIGHT_MOVE_PTS[L.first + i]; const FreightMovePt& b = FREIGHT_MOVE_PTS[L.first + i + 1];
            const double dx = b.x - a.x, dz = b.z - a.z, l2 = dx * dx + dz * dz, u = l2 > 1e-9 ? m_clamp(((p.x - a.x) * dx + (p.z - a.z) * dz) / l2, 0.0, 1.0) : 0.0;
            const double ex = a.x + dx * u - p.x, ez = a.z + dz * u - p.z;
            if (ex * ex + ez * ez < r2) return true;
        }
        if (!onward) break;
    }
    return false;
}
int fm_leg_of(int move, int leg) { return leg - FREIGHT_MOVES[move].firstLeg; }
double fm_done_with(int move, double len, bool in, int track) {
    ready();
    if (move < 0) return 0;
    const FreightMove& M = FREIGHT_MOVES[move]; double t = 0, done = 0;
    for (int k = 0; k < M.nlegs; k++) {
        const FreightLeg& L = FREIGHT_LEGS[M.firstLeg + k]; const float* c = CUM + L.first;
        double a0, a1; fm_leg_run(move, k, len, in, &a0, &a1);
        if (k) t += FM_REVERSE_STAND;
        double last = -1;                                   // the furthest point of this leg that is on the track and that the train comes to
        for (int i = 0; i < L.n; i++) if (FREIGHT_MOVE_PTS[L.first + i].on == track + 1 && c[i] >= a0 - len - 1 && c[i] <= a1 + 1) last = c[i];
        if (last >= 0) done = last + len >= a1 - 0.5 ? -1 : t + run_reach(a1 - a0, last + len - a0);      // (-1: it stands on it as this leg ends)
        t += run_time(a1 - a0);
    }
    return done < 0 ? t : done;
}
double fm_reverse_from(int move, int k, double len) {
    ready();
    const FreightMove& M = FREIGHT_MOVES[move]; const int a = M.firstLeg + k, b = a + 1;
    const double La = fm_leg_length(a); if (k + 1 >= M.nlegs) return La;
    // the next leg runs back over this one's track as far as its switch: how far the two lie together
    const FreightLeg& B = FREIGHT_LEGS[b]; const float* c = CUM + B.first; double common = 0;
    for (int i = 0; i < B.n; i++) {
        const FreightMovePt& p = FREIGHT_MOVE_PTS[B.first + i]; if (c[i] > La) break;
        const V3 q = fm_point(a, La - c[i]); const double dx = q.x - p.x, dz = q.z - p.z;
        if (dx * dx + dz * dz > 0.3 * 0.3) break;
        common = c[i];
    }
    return m_min(La, La + len - common + 8);
}
double fm_reversed(int move, int k, double arc, double len) { return fm_leg_length(FREIGHT_MOVES[move].firstLeg + k) - arc + len; }
double fm_remaining(int move, int k, double arc, double len, bool in) {
    const FreightMove& M = FREIGHT_MOVES[move]; double left = 0;
    for (int q = k; q < M.nlegs; q++) { double a0, a1; fm_leg_run(move, q, len, in, &a0, &a1); left += q == k ? m_max(a1 - arc, 0.0) : a1 - a0; }
    return left;
}
int fm_crossings(double ax, double az, double bx, double bz, int* leg, double* arc, double* along, double* y, double* cosine, int max) {
    ready(); int n = 0;
    const double x0 = m_min(ax, bx), x1 = m_max(ax, bx), z0 = m_min(az, bz), z1 = m_max(az, bz), rx = bx - ax, rz = bz - az;
    for (int l = 0; l < FREIGHT_NLEGS && n < max; l++) {
        if (x1 < BOX[l][0] || x0 > BOX[l][1] || z1 < BOX[l][2] || z0 > BOX[l][3]) continue;
        const FreightLeg& L = FREIGHT_LEGS[l]; const float* c = CUM + L.first;
        for (int i = 0; i + 1 < L.n && n < max; i++) {
            const FreightMovePt& p = FREIGHT_MOVE_PTS[L.first + i]; const FreightMovePt& q = FREIGHT_MOVE_PTS[L.first + i + 1];
            if (p.on || q.on) continue;
            const double sx = q.x - p.x, sz = q.z - p.z, den = rx * sz - rz * sx;
            if (m_abs(den) < 1e-9) continue;
            const double u = ((p.x - ax) * sz - (p.z - az) * sx) / den, w = ((p.x - ax) * rz - (p.z - az) * rx) / den;
            if (u < 0 || u >= 1 || w < 0 || w >= 1) continue;
            leg[n] = l; arc[n] = c[i] + (c[i + 1] - c[i]) * w; along[n] = u; y[n] = p.y + (q.y - p.y) * w;
            cosine[n] = m_abs(rx * sx + rz * sz) / m_max(m_sqrt((rx * rx + rz * rz) * (sx * sx + sz * sz)), 1e-9);
            n++;
        }
    }
    return n;
}
