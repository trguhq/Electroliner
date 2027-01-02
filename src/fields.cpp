#include "fields.h"

extern const FieldRow FIELD_ROW; extern const int FIELD_FROM[][2];
extern const FieldRec FIELDS[]; extern const int NFIELDS;
extern const FieldEdge FIELD_EDGES[]; extern const int NFIELD_EDGES;
FieldFaults FIELD_FAULTS = {0, 0, 0, 0, 0, 0, 0};
bool FIELDS_OFF = false;

namespace {
// ---- where the edges are ----
// The edges lie in the squares of a grid, each listed in every square its box touches. (Until 0.3.58 in bands right across the map, and every small piece of ground by a stream or a cutting was tried with the 500 edges of its band: half the time of
// the slowest tiles of ground.) They are given out in the order of bands of the world's z and, in a band, as they are numbered, as they always were: the ground is cut up in that order. (All are moved by a millimetre or so, the
// same for all, so that none runs exactly through a corner of the ground's own grid, which stands at round figures.)
const double BAND = 64.0, SQX = 256.0, SQZ = 128.0, OFFX = 0.00137, OFFZ = 0.00071;
struct Edge { double x0, z0, x1, z1; int l, r; };
double LOX, LOZ, HIX, HIZ; int NSQX = 0, NSQZ = 0; int *SQ_AT = nullptr, *SQ_LIST = nullptr; float* BOX = nullptr; Vec<int> TREED;      // (TREED: the boundaries with a row of trees)
int DAY = 185; bool SNOW = false; double GREEN = 1;
// (summed in whole tenths before anything else: a point that two edges share comes out the same from both)
Edge edge(int i) { const FieldEdge& e = FIELD_EDGES[i]; const int *o = FIELD_FROM[i >> 8]; return Edge{(o[0] + e.x0) * 0.1 + OFFX, (o[1] + e.z0) * 0.1 + OFFZ, (o[0] + e.x1) * 0.1 + OFFX, (o[1] + e.z1) * 0.1 + OFFZ, e.l & 16383, e.r}; }
int band_of(double z) { return (int)m_floor((z - LOZ) / BAND); }
int first_band(const Edge& e) { return band_of(m_min(e.z0, e.z1)); }
int sqx(double x) { return (int)m_floor((x - LOX) / SQX); }
int sqz(double z) { return (int)m_floor((z - LOZ) / SQZ); }
void bands() {
    if (NSQZ || !NFIELD_EDGES) return;
    LOX = LOZ = 1e30; HIX = HIZ = -1e30; BOX = (float*)el_alloc(sizeof(float) * 4 * (usize)NFIELDS);
    for (int f = 0; f < NFIELDS; f++) { float* b = BOX + f * 4; b[0] = b[1] = 1e30f; b[2] = b[3] = -1e30f; }
    for (int i = 0; i < NFIELD_EDGES; i++) {
        const Edge e = edge(i); const double x0 = m_min(e.x0, e.x1), x1 = m_max(e.x0, e.x1), z0 = m_min(e.z0, e.z1), z1 = m_max(e.z0, e.z1);
        if (FIELD_EDGES[i].l >> 14) TREED.push(i);
        LOX = m_min(LOX, x0); HIX = m_max(HIX, x1); LOZ = m_min(LOZ, z0); HIZ = m_max(HIZ, z1);
        for (int s = 0; s < 2; s++) { float* b = BOX + (s ? e.r : e.l) * 4; b[0] = (float)m_min(b[0], x0); b[1] = (float)m_min(b[1], z0); b[2] = (float)m_max(b[2], x1); b[3] = (float)m_max(b[3], z1); }
    }
    NSQX = sqx(HIX) + 1; NSQZ = sqz(HIZ) + 1; const int n = NSQX * NSQZ; SQ_AT = (int*)el_alloc(sizeof(int) * (usize)(n + 1));
    auto each = [&](auto f) { for (int i = 0; i < NFIELD_EDGES; i++) { const Edge e = edge(i); for (int b = sqz(m_min(e.z0, e.z1)); b <= sqz(m_max(e.z0, e.z1)); b++) for (int a = sqx(m_min(e.x0, e.x1)); a <= sqx(m_max(e.x0, e.x1)); a++) f(i, b * NSQX + a); } };
    for (int k = 0; k <= n; k++) SQ_AT[k] = 0;
    each([&](int, int k) { SQ_AT[k + 1]++; }); for (int k = 0; k < n; k++) SQ_AT[k + 1] += SQ_AT[k];
    SQ_LIST = (int*)el_alloc(sizeof(int) * (usize)(SQ_AT[n] + 1)); int* at = (int*)el_alloc(sizeof(int) * (usize)(n + 1)); memcpy(at, SQ_AT, sizeof(int) * (usize)(n + 1));
    each([&](int i, int k) { SQ_LIST[at[k]++] = i; });
    el_free(at);
}
// the edges whose boxes meet a box, each once
const int ORDER_MOST = 4096; int ORDER[ORDER_MOST + 1];
int edges_in(double x0, double z0, double x1, double z1, int* out, int most) {
    bands(); if (!NSQZ || x1 < LOX || x0 > HIX || z1 < LOZ || z0 > HIZ) return 0;
    const int a0 = sqx(m_max(x0, LOX)), a1 = sqx(m_min(x1, HIX)), b0 = sqz(m_max(z0, LOZ)), b1 = sqz(m_min(z1, HIZ)), band = band_of(m_max(z0, LOZ)); int n = 0;
    static Vec<int> key; key.n = 0; auto later = [&](int i, int k) { return key[i] > k; };
    for (int b = b0; b <= b1; b++) for (int a = a0; a <= a1; a++)
        for (int q = SQ_AT[b * NSQX + a]; q < SQ_AT[b * NSQX + a + 1]; q++) {
            const Edge e = edge(SQ_LIST[q]); const double ex0 = m_min(e.x0, e.x1), ez0 = m_min(e.z0, e.z1);
            if (m_max(e.x0, e.x1) < x0 || ex0 > x1 || m_max(e.z0, e.z1) < z0 || ez0 > z1) continue;
            const int fa = sqx(ex0), fb = sqz(ez0); if ((fa > a0 ? fa : a0) != a || (fb > b0 ? fb : b0) != b) continue;      // (seen in the square before)
            const int f = first_band(e), k = f > band ? f : band; int at = n; key.push(0); while (at > 0 && (later(at - 1, k) || (key[at - 1] == k && ORDER[at - 1] > SQ_LIST[q]))) { key[at] = key[at - 1]; ORDER[at] = ORDER[at - 1]; at--; }
            key[at] = k; if (n + 1 >= ORDER_MOST) return most; ORDER[at] = SQ_LIST[q]; n++;
        }
    for (int i = 0; i < n && i < most; i++) out[i] = ORDER[i];
    return n < most ? n : most;
}
// on which side of a -> b a point lies: above 0 on its right as seen on the map (x east, z south)
double side(double ax, double az, double bx, double bz, double px, double pz) { return (bx - ax) * (pz - az) - (bz - az) * (px - ax); }

// ---- how a field looks on the day ----
double ease(double t) { t = m_clamp(t, 0, 1); return t * t * (3 - 2 * t); }
double along(const double (*q)[2], int n, double d) {               // a figure that goes by the day: given at some days, even between
    if (d <= q[0][0]) return q[0][1];
    for (int i = 0; i + 1 < n; i++) if (d <= q[i + 1][0]) return q[i][1] + (q[i + 1][1] - q[i][1]) * (d - q[i][0]) / (q[i + 1][0] - q[i][0]);
    return q[n - 1][1];
}
struct Hue { double r, g, b; };
Hue mix(Hue a, Hue b, double t) { return Hue{a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t}; }
Hue operator*(Hue a, double k) { return Hue{a.r * k, a.g * k, a.b * k}; }
Hue operator+(Hue a, Hue b) { return Hue{a.r + b.r, a.g + b.g, a.b + b.b}; }
Col col(Hue h) { return rgb(h.r, h.g, h.b); }
// ground: the field's own colour; rows: of the crop as it stands, at the ground and at its top; space between rows, half the width
// of one and its height; blot: how blotchy the ground is; shocks: 1 of oats, 2 of corn
struct Look { Hue ground, foot, top; double space, half, high, blot; int shocks; };
struct Known { int field, stamp; Look look; } LOOKS[128]; int STAMP = 1;      // the last ones asked for (a field's look goes by the field and the day alone)
// ASSUMED throughout: the usual round of the year on a Wisconsin dairy farm of the time. The ground ploughed in the fall or from the end of
// March; oats sown in April, cut and shocked about the end of July and threshed by the middle of August, clover coming up in their stubble; corn
// planted about the 20th of May, "knee high by the fourth of July", over a man's head by August, cut and shocked from the middle of
// September, and some shocks left out for the winter; hay cut three times from the middle of June. Grass and hay green and fade with the
// grass beside the railroad (GREEN: world.h, Season).
Look look_of(int f) {
    const int c = FIELDS[f].crop; const double d = DAY, u = hash2(f, 11), v = hash2(f, 12), tone = 0.94 + 0.12 * hash2(f, 13), t = hash2(f, 14);
    const Hue soil = Hue{0.405, 0.325, 0.240} * (0.92 + 0.16 * v), dead = {0.50, 0.44, 0.27}, straw = {0.70, 0.615, 0.40}, stub = mix(soil, straw, 0.50);
    const double alive = m_clamp((GREEN - 0.2) / 0.7, 0.10, 1);
    const bool fall = t < 0.35; const double ploughed = fall ? 296 + 34 * u : 90 + 38 * u;      // a third of the corn and oat ground is ploughed in the fall; the day it is
    double snowed = 0.95;                                                // how well snow covers it
    Look k = {{0, 0, 0}, {0, 0, 0}, {0, 0, 0}, 0, 0, 0, 0.05, 0};
    if (c == CROP_PASTURE) k.ground = mix(dead, mix(Hue{0.365, 0.420, 0.210}, Hue{0.45, 0.43, 0.24}, 0.5 * ease((d - 190) / 40)), alive), k.blot = 0.09;
    else if (c == CROP_HAY) {
        const double cuts[3] = {156 + 18 * u, 201 + 14 * u, 246 + 14 * u}; double since = 60;
        for (int i = 0; i < 3; i++) if (d >= cuts[i]) since = d - cuts[i];
        const double grown = d < 105 ? 0.05 : m_min(0.10 + 0.40 * (since < 60 ? since / 36 : (d - 105) / 50), 0.46) * (d > 290 ? 0.4 : 1);
        const Hue lush = v < 0.4 ? Hue{0.275, 0.375, 0.185} : v < 0.75 ? Hue{0.305, 0.400, 0.195} : Hue{0.350, 0.415, 0.230}, cut = {0.49, 0.485, 0.285}, fresh = {0.345, 0.445, 0.200};
        k.ground = mix(dead, mix(cut, mix(fresh, lush, ease((d - 112) / 34)), ease((since - 2) / 10)), alive); k.blot = 0.04;
        if (since < 4) k.foot = Hue{0.42, 0.45, 0.24}, k.top = Hue{0.56, 0.56, 0.33}, k.space = 5.2, k.half = 0.62, k.high = 0.34;      // mown, and raked into windrows
        else if (grown > 0.2) k.foot = k.ground * 0.92, k.top = k.ground * 1.05, k.space = 2.4, k.half = 1.2, k.high = grown;
    } else if (c == CROP_OATS) {
        static const double H[][2] = {{108, 0}, {130, 0.12}, {157, 0.42}, {182, 0.95}, {198, 0.90}};
        const double reaped = 203 + 10 * u, gone = reaped + 14 + 6 * v; const Hue green = mix(Hue{0.375, 0.450, 0.250}, Hue{0.460, 0.490, 0.305}, ease((d - 165) / 20)), gold = {0.73, 0.61, 0.35};
        if (d < 108) k.ground = fall || d >= ploughed - 14 ? soil : stub, k.blot = 0.10, snowed = fall ? 0.62 : 0.84;      // (on last year's corn ground)
        else if (d < reaped) {
            const double h = along(H, 5, d); k.ground = mix(soil, mix(green, gold, ease((d - 183) / 18)), ease((h - 0.02) / 0.2)); k.blot = 0.05;
            if (h > 0.2) k.foot = k.ground * 0.92, k.top = k.ground * 1.05, k.space = 2.4, k.half = 1.2, k.high = h;
        } else { k.ground = mix(dead, mix(straw, Hue{0.42, 0.46, 0.23}, 0.75 * ease((d - reaped - 12) / 40)), d < 285 ? 1 : m_max(alive, 0.25)); k.shocks = d < gone ? 1 : 0; }
    } else if (c == CROP_CORN) {
        static const double H[][2] = {{140, 0.02}, {157, 0.17}, {170, 0.36}, {185, 0.80}, {200, 1.70}, {214, 2.30}};
        const double cut = 262 + 26 * u; const Hue young = {0.310, 0.415, 0.185}, full = {0.220, 0.335, 0.140}, ripe = {0.62, 0.52, 0.33};
        const bool silage = v < 0.45, left = v < 0.10;                   // cut for the silo or shocked; the rest stands ripe to be husked in the field; a few keep their shocks till spring
        if (d < 140) k.ground = fall || d >= ploughed ? soil : stub, k.blot = 0.10, snowed = fall ? 0.62 : 0.80;
        else if (d < cut || (!silage && d < 318)) {
            const double h = along(H, 6, d), dry = ease((d - 248) / 26); const Hue crop = mix(mix(young, full, ease((h - 0.3) / 1.2)), ripe, dry);
            k.ground = mix(soil, crop * 0.86, m_clamp(0.14 + 0.62 * h, 0, 0.88)); k.blot = 0.10 - 0.05 * m_min(h, 1);
            k.foot = crop * 0.72; k.top = mix(crop * 1.06, Hue{0.52, 0.50, 0.27}, 0.55 * ease((d - 203) / 8) * (1 - dry)); k.space = 1.07; k.half = m_min(0.10 + 0.14 * h, 0.40); k.high = h;
        } else k.ground = d >= (silage ? ploughed : 332) && fall ? soil : stub, k.blot = 0.08, k.shocks = silage && v < 0.25 && d < (left ? 400 : 324) ? 2 : 0, snowed = fall ? 0.62 : 0.80;
        if (d < 80 && left && !fall) k.shocks = 2;
        if (!k.space && k.ground.r == stub.r) k.foot = straw * 0.74, k.top = straw * 0.96, k.space = 1.07, k.half = 0.055, k.high = 0.15;      // its stubble, in the rows it stood in
    } else if (c == CROP_VEG) {
        const Hue kinds[3] = {{0.420, 0.495, 0.415}, {0.250, 0.355, 0.175}, {0.320, 0.415, 0.195}}; const Hue crop = kinds[(int)(u * 2.99)], muck = soil * 0.84;      // cabbage, potatoes, beets or onions
        const double g = ease((d - 135) / 65), end = 268 + 25 * v; snowed = 0.70;
        if (d < 135 || d > end) k.ground = muck, k.blot = 0.09;
        else k.ground = mix(muck, crop * 0.88, 0.12 + 0.62 * g), k.blot = 0.08, k.foot = crop * 0.74, k.top = crop * 1.05, k.space = 0.92, k.half = 0.12 + 0.20 * g, k.high = 0.10 + 0.34 * g;
    } else if (c == CROP_WOODS) k.ground = Hue{0.275, 0.272, 0.165}, k.blot = 0.10, snowed = 0.72;      // the floor of a wood
    else if (c == CROP_STREET) { k.ground = Hue{0.500, 0.492, 0.470}, k.blot = 0.025; if (SNOW) k.ground = Hue{0.560, 0.565, 0.580}, k.blot = 0.06; return k; }      // the camps' streets and walks; the snow swept off them
    else if (c == CROP_SLAB) { k.ground = Hue{0.765, 0.755, 0.720}, k.blot = 0.015; if (SNOW) k.ground = Hue{0.800, 0.815, 0.850}; return k; }                      // and their concrete slabs
    else k.ground = Hue{0.475, 0.430, 0.330}, k.blot = 0.07, snowed = 0.78;                             // a farmyard's trodden ground, a drill ground
    if (SNOW) {
        const Hue snow = {0.86, 0.88, 0.93}; k.ground = mix(k.ground, snow, snowed); k.blot *= 0.5;
        if (c == CROP_CORN && k.high > 0 && k.high < 0.2) k.foot = mix(k.foot, snow, 0.35), k.high = 0.17; else k.space = 0;      // (only the stubble stands out of it)
    }
    k.ground = k.ground * tone; k.foot = k.foot * tone; k.top = k.top * tone; return k;
}
Hue woods_far() {                                                        // a wood's crowns, or its bare branches over its floor
    if (SNOW) return Hue{0.60, 0.60, 0.62};
    return DAY < 110 || DAY >= 310 ? Hue{0.34, 0.30, 0.23} : DAY < 150 ? Hue{0.31, 0.43, 0.17} : DAY < 265 ? Hue{0.19, 0.33, 0.14} : Hue{0.46, 0.31, 0.12};      // (when they turn: world.cpp, season_of, tree())
}
const Look& look(int f) { Known& k = LOOKS[f & 127]; if (k.field != f || k.stamp != STAMP) k = Known{f, STAMP, look_of(f)}; return k.look; }
// a slow, smooth unevenness of the ground, -1 to 1: it goes by the place alone
double lie(double x, double z) {
    const double g = 74.0, a = x / g, b = z / g; const int i = (int)m_floor(a), j = (int)m_floor(b); const double u = ease(a - i), v = ease(b - j);
    auto h = [&](int p, int q) { return hash2(p, q + 5000) * 2 - 1; };
    return (h(i, j) * (1 - u) + h(i + 1, j) * u) * (1 - v) + (h(i, j + 1) * (1 - u) + h(i + 1, j + 1) * u) * v;
}
Col ground_of(int f, double x, double z) { const Look& k = look(f); return col(k.ground * (1 + k.blot * lie(x, z))); }

// ---- cutting a triangle ----
const int MOST_EDGES = 64, MOST_NODES = 96, MOST_HALVES = 384;
struct Node { double x, z, y; int corner, k; double t; };               // a corner of the triangle; or on its side k, t of the way from the side's first end; or within it (k -1)
struct Side { V3 a, b; int ia, ib; bool flip, in; };                    // a side of the triangle, its ends in an order of their own (by x, then z), so that the triangle across it finds the same points on it
struct Half { int from, to, label; double ang; bool used; int on; };      // on: the side of the triangle it lies on, -1 within
double turn_of(double dx, double dz) { const double s = m_abs(dx) + m_abs(dz); if (s < 1e-30) return 0; const double p = dz / s; return dx < 0 ? 2 - p : dz < 0 ? 4 + p : p; }      // grows with the angle, 0 to 4 once round
}

void fields_season(int day, bool snow, double green) { DAY = day > 0 ? day : 185; SNOW = snow; GREEN = m_clamp(green, 0, 1); STAMP++; }
bool fields_in(double x0, double z0, double x1, double z1) { bands(); return !FIELDS_OFF && NSQZ && x1 >= LOX && x0 <= HIX && z1 >= LOZ && z0 <= HIZ; }
int field_crop(int f) { return FIELDS[f].crop; }
Col field_land(int f, double x, double z) { return ground_of(f, x, z); }
Col fields_far() {
    static int at = -1; static Col was; if (at == STAMP) return was;      // (the ground of the far tiles asks for it node by node)
    Hue s = {0, 0, 0}; const int n = 300; if (NFIELDS < 2 * n) return rgb(0.31, 0.40, 0.21);
    for (int i = 0; i < n; i++) {
        const int f = 1 + (int)((long long)(NFIELDS - 1) * i / n); const Look& k = look(f); const double cover = k.space > 0 ? m_min(k.high, 1) * (k.half > 1 ? 1 : 0.8) : 0;      // (what stands high hides the ground under it)
        s = s + (FIELDS[f].crop == CROP_WOODS ? woods_far() : mix(k.ground, k.top, cover)) * (1.0 / n);
    }
    at = STAMP; return was = col(s);
}
bool field_box(int f, double& x0, double& z0, double& x1, double& z1) { bands(); if (!NSQZ || f <= 0 || f >= NFIELDS) return false; const float* b = BOX + f * 4; x0 = b[0]; z0 = b[1]; x1 = b[2]; z1 = b[3]; return true; }
bool field_tree_row(int k, double& x0, double& z0, double& x1, double& z1, int& thick) {
    bands(); if (FIELDS_OFF || k >= TREED.n) return false;
    const Edge e = edge(TREED[k]); x0 = e.x0; z0 = e.z0; x1 = e.x1; z1 = e.z1; thick = FIELD_EDGES[TREED[k]].l >> 14; return true;
}
int field_at(double x, double z) {
    bands(); if (!NSQZ || x < LOX || x > HIX || z < LOZ || z > HIZ) return 0;
    const int b = sqz(z); double near = 1e30; int f = 0, which = -1;     // the first edge met with going east: the field on this side of it
    for (int a = sqx(x); a < NSQX && near >= LOX + a * SQX; a++)
        for (int q = SQ_AT[b * NSQX + a]; q < SQ_AT[b * NSQX + a + 1]; q++) {
            const int i = SQ_LIST[q]; const Edge e = edge(i); if ((e.z0 > z) == (e.z1 > z)) continue;
            const double at = e.x0 + (e.x1 - e.x0) * (z - e.z0) / (e.z1 - e.z0);
            if (at > x && (at < near || (at == near && i < which))) { near = at; which = i; f = side(e.x0, e.z0, e.x1, e.z1, x, z) > 0 ? e.r : e.l; }
        }
    return f;
}
double field_edge_near(double x, double z, double most) {
    int el[MOST_EDGES]; const int n = edges_in(x - most, z - most, x + most, z + most, el, MOST_EDGES); double d2 = most * most;
    for (int i = 0; i < n; i++) {
        const Edge e = edge(el[i]); const double dx = e.x1 - e.x0, dz = e.z1 - e.z0, t = m_clamp(((x - e.x0) * dx + (z - e.z0) * dz) / (dx * dx + dz * dz), 0, 1), px = e.x0 + dx * t - x, pz = e.z0 + dz * t - z;
        d2 = m_min(d2, px * px + pz * pz);
    }
    return m_sqrt(d2);
}
extern const int FENCED_EDGES; extern const unsigned char FENCES[]; extern const FenceGap FENCE_GAPS[]; extern const int NFENCE_GAPS;
extern const unsigned FENCED_FOR;
bool fences_fit() {
    unsigned sum = 0; for (int i = 0; i < NFIELD_EDGES; i++) { const FieldEdge& e = FIELD_EDGES[i]; const int* o = FIELD_FROM[i >> 8]; sum += (unsigned)(i + 1) * ((unsigned)(o[0] + e.x0) + 3u * (unsigned)(o[1] + e.z0) + 5u * (unsigned)(o[0] + e.x1) + 7u * (unsigned)(o[1] + e.z1)); }
    return FENCED_EDGES == NFIELD_EDGES && sum == FENCED_FOR;
}
int fences_in(double x0, double z0, double x1, double z1, int* out, int most) {
    if (FIELDS_OFF || FENCED_EDGES != NFIELD_EDGES) return 0;            // (made for other fields than these: tests/test_main.cpp asks)
    const int n = edges_in(x0, z0, x1, z1, out, most); int m = 0; for (int i = 0; i < n; i++) if (FENCES[out[i]] & 1) out[m++] = out[i];
    return m;
}
int fence_runs(int e, FenceRun* out, int most) {
    const Edge q = edge(e); const int m = FENCES[e]; const double L = m_sqrt((q.x1 - q.x0) * (q.x1 - q.x0) + (q.z1 - q.z0) * (q.z1 - q.z0)), ux = (q.x1 - q.x0) / L, uz = (q.z1 - q.z0) / L;
    int g = 0, hi = NFENCE_GAPS, n = 0; while (g < hi) { const int c = (g + hi) / 2; if (FENCE_GAPS[c].edge < e) g = c + 1; else hi = c; }
    auto put = [&](double a, double b, int end0, int end1, bool gate) { if (n < most) out[n++] = FenceRun{q.x0 + ux * a, q.z0 + uz * a, q.x0 + ux * b, q.z0 + uz * b, end0, end1, gate}; };
    const int from = (m & 2 ? m & 8 ? 2 : 1 : 0) | (m & 32 ? 4 : 0), to = (m & 4 ? m & 16 ? 2 : 1 : 0) | (m & 64 ? 4 : 0);
    for (double at = 0;; g++) {
        const bool more = g < NFENCE_GAPS && FENCE_GAPS[g].edge == e; const double a = more ? FENCE_GAPS[g].a * 0.1 : L, b = more ? (FENCE_GAPS[g].b & 32767) * 0.1 : L;
        if (a - at > 0.05) put(at, a, at <= 0 ? from : 2, a >= L - 0.05 ? to : 2, false);
        if (!more) return n;
        if (FENCE_GAPS[g].b >> 15) put(a, b, 0, 0, true);
        at = b;
    }
}
double fields_railroad(double s, int sd) {
    const double k = (s - FIELD_ROW.from) / FIELD_ROW.every; if (k < 0 || k > FIELD_ROW.n - 1) return 0;
    const int i = k >= FIELD_ROW.n - 1 ? FIELD_ROW.n - 2 : (int)k; const double u = k - i; const unsigned char* w = FIELD_ROW.wide + (sd > 0 ? 1 : 0); return (w[i * 2] + ((double)w[i * 2 + 2] - w[i * 2]) * u) / 8;
}

// one of the mesh's vertices again, in a field's colour
static u32 again(FieldMesh& m, u32 v, int f) {
    if (!f) return v;
    while (m.head.n <= (int)v) m.head.push(-1);
    for (int i = m.head[(int)v]; i >= 0; i = m.list[i].next) if (m.list[i].field == f) return m.list[i].v;
    const Vertex o = m.mb->v[(int)v]; const u32 n = m.mb->vert(V3{o.p[0], o.p[1], o.p[2]}, V3{o.n[0], o.n[1], o.n[2]}, ground_of(f, o.p[0] + m.anchor.x, o.p[2] + m.anchor.z));
    m.list.push(FieldMesh::Again{f, n, m.head[(int)v]}); m.head[(int)v] = m.list.n - 1; return n;
}
// A triangle cut along the edges that pass through it. Gives the field it lies in if it lies in one (or could not be cut), and then nothing else happens; else -1,
// after face(loop, n, f) for each piece, a loop of points of N in field f, and tri(a, b, c, across) for each triangle that piece is cut up into: places in the loop,
// and for its sides ab, bc and ca the field across it where the side lies on a field's edge, -1 where it lies within a field, -2, -3 or -4 on the triangle's own
// first, second or third side.
struct Cut { Node N[MOST_NODES]; int nn; Side S[3]; double area; };
template <class Face, class Tri> static int cut_up(Cut& C, const V3 P[3], Face face, Tri tri) {
    Node* const N = C.N; int& nn = C.nn; Side* const S = C.S; const double area = C.area = side(P[0].x, P[0].z, P[1].x, P[1].z, P[2].x, P[2].z);
    const double x0 = m_min(m_min(P[0].x, P[1].x), P[2].x), x1 = m_max(m_max(P[0].x, P[1].x), P[2].x), z0 = m_min(m_min(P[0].z, P[1].z), P[2].z), z1 = m_max(m_max(P[0].z, P[1].z), P[2].z);
    int el[MOST_EDGES]; const int ne = edges_in(x0, z0, x1, z1, el, MOST_EDGES); nn = 3;
    struct Seg { int a, b, l, r; } G[MOST_EDGES]; int ng = 0; bool odd = ne >= MOST_EDGES;
    for (int k = 0; k < 3; k++) {
        const int i = k, j = (k + 1) % 3; const bool flip = P[j].x < P[i].x || (P[j].x == P[i].x && P[j].z < P[i].z);
        S[k] = Side{flip ? P[j] : P[i], flip ? P[i] : P[j], flip ? j : i, flip ? i : j, flip, false};
        S[k].in = side(S[k].a.x, S[k].a.z, S[k].b.x, S[k].b.z, P[(k + 2) % 3].x, P[(k + 2) % 3].z) > 0; N[k] = Node{P[k].x, P[k].z, P[k].y, k, -1, 0};
    }
    auto within = [&](double x, double z, double y) { for (int i = 3; i < nn; i++) if (N[i].k < 0 && N[i].x == x && N[i].z == z) return i; if (nn < MOST_NODES) N[nn++] = Node{x, z, y, -1, -1, 0}; else odd = true; return nn - 1; };
    auto height = [&](double x, double z) { const double b = side(P[0].x, P[0].z, x, z, P[2].x, P[2].z) / area, c = side(P[0].x, P[0].z, P[1].x, P[1].z, x, z) / area; return P[0].y + (P[1].y - P[0].y) * b + (P[2].y - P[0].y) * c; };
    for (int i = 0; i < ne && !odd; i++) {
        const Edge e = edge(el[i]); bool ia = true, ib = true; int hit[3], nh = 0;
        for (int k = 0; k < 3; k++) {
            const Side& q = S[k]; const bool sa = side(q.a.x, q.a.z, q.b.x, q.b.z, e.x0, e.z0) > 0, sb = side(q.a.x, q.a.z, q.b.x, q.b.z, e.x1, e.z1) > 0;
            if (sa != q.in) ia = false;
            if (sb != q.in) ib = false;
            if (sa == sb) continue;
            const double oa = side(e.x0, e.z0, e.x1, e.z1, q.a.x, q.a.z), ob = side(e.x0, e.z0, e.x1, e.z1, q.b.x, q.b.z);
            if ((oa > 0) == (ob > 0)) continue;
            const double t = oa / (oa - ob); if (nn >= MOST_NODES) { odd = true; break; }
            N[nn] = Node{q.a.x + (q.b.x - q.a.x) * t, q.a.z + (q.b.z - q.a.z) * t, q.a.y + (q.b.y - q.a.y) * t, -1, k, t}; hit[nh++] = nn++;
        }
        if (nh != (ia && ib ? 0 : ia != ib ? 1 : 2)) { if (nh || ia || ib) odd = true; continue; }      // (none within and none crossed: it only passes near)
        int a, b;
        if (nh == 2) { a = hit[0]; b = hit[1]; if ((N[b].x - N[a].x) * (e.x1 - e.x0) + (N[b].z - N[a].z) * (e.z1 - e.z0) < 0) { const int h = a; a = b; b = h; } }
        else { a = ia ? within(e.x0, e.z0, height(e.x0, e.z0)) : hit[0]; b = ib ? within(e.x1, e.z1, height(e.x1, e.z1)) : hit[0]; }
        G[ng++] = Seg{a, b, e.l, e.r};
    }
    if (odd || !ng) {
        if (odd) FIELD_FAULTS.odd++;
        return field_at((P[0].x + P[1].x + P[2].x) / 3, (P[0].z + P[1].z + P[2].z) / 3);
    }
    // the lines within the triangle and its sides, each both ways, with what lies on its left as x and z are drawn on paper (the map's right)
    Half H[MOST_HALVES]; int nh = 0;
    auto both = [&](int a, int b, int left, int right, int on) {
        if (a == b || nh + 2 > MOST_HALVES) return;
        const double dx = N[b].x - N[a].x, dz = N[b].z - N[a].z; H[nh++] = Half{a, b, left, turn_of(dx, dz), false, on}; H[nh++] = Half{b, a, right, turn_of(-dx, -dz), false, on};
    };
    for (int i = 0; i < ng; i++) both(G[i].a, G[i].b, G[i].r, G[i].l, -1);
    for (int k = 0; k < 3; k++) {
        int on[MOST_NODES], c = 0; on[c++] = k;
        for (int i = 3; i < nn; i++) if (N[i].k == k) { int at = c++; const double t = S[k].flip ? 1 - N[i].t : N[i].t; while (at > 1 && (S[k].flip ? 1 - N[on[at - 1]].t : N[on[at - 1]].t) > t) { on[at] = on[at - 1]; at--; } on[at] = i; }
        on[c++] = (k + 1) % 3;
        for (int i = 0; i + 1 < c; i++) both(on[i], on[i + 1], area > 0 ? -1 : -2, area > 0 ? -2 : -1, k);      // (-1: within, not known; -2: outside)
    }
    for (int s = 0; s < nh; s++) {
        if (H[s].used || H[s].label == -2) continue;
        int loop[MOST_NODES * 2], over[MOST_NODES * 2], n = 0, f = -1, h = s; bool outer = false;
        do {
            H[h].used = true; if (n < MOST_NODES * 2) { over[n] = H[h].on >= 0 ? -2 - H[h].on : H[h ^ 1].label; loop[n++] = H[h].from; }
            if (H[h].label == -2) outer = true; else if (H[h].label >= 0) { if (f >= 0 && f != H[h].label) FIELD_FAULTS.labels++; f = H[h].label; }
            int best = h ^ 1; double turn = 9;                           // on by the way next to the one just come, clockwise from it: round the face on the left
            for (int i = 0; i < nh; i++) if (H[i].from == H[h].to && i != (h ^ 1)) { double d = H[h ^ 1].ang - H[i].ang; if (d <= 0) d += 4; if (d < turn) { turn = d; best = i; } }
            h = best;
        } while (h != s && !H[h].used);
        if (outer || n < 3) continue;
        if (f < 0) { FIELD_FAULTS.labels++; f = 0; }
        face(loop, n, f);
        // cut up into triangles, the best-shaped corner first; every point on its edge keeps its place in one, so that nothing gapes
        int at[MOST_NODES * 2]; for (int i = 0; i < n; i++) at[i] = i;
        while (n >= 3) {
            int best = -1; double shape = -1; bool clean = false;
            for (int i = 0; i < n; i++) {
                const Node &a = N[loop[at[(i + n - 1) % n]]], &b = N[loop[at[i]]], &c = N[loop[at[(i + 1) % n]]]; const double ar = side(a.x, a.z, b.x, b.z, c.x, c.z);
                if (ar <= 0) continue;
                bool bare = true;
                for (int j = 0; j < n && bare; j++) {
                    if (j == i || j == (i + 1) % n || j == (i + n - 1) % n) continue;
                    const Node& p = N[loop[at[j]]]; if (&p == &a || &p == &b || &p == &c) continue;
                    if (side(a.x, a.z, b.x, b.z, p.x, p.z) >= 0 && side(b.x, b.z, c.x, c.z, p.x, p.z) >= 0 && side(c.x, c.z, a.x, a.z, p.x, p.z) >= 0) bare = false;
                }
                const double l = m_max(m_max((a.x - b.x) * (a.x - b.x) + (a.z - b.z) * (a.z - b.z), (b.x - c.x) * (b.x - c.x) + (b.z - c.z) * (b.z - c.z)), (c.x - a.x) * (c.x - a.x) + (c.z - a.z) * (c.z - a.z)), q = ar / l;
                if ((bare && !clean) || (bare == clean && q > shape)) { best = i; shape = q; clean = bare; }
            }
            if (best < 0) break;                                          // (what is left lies in one line)
            if (!clean) FIELD_FAULTS.ears++;
            const int i = best, a = at[(i + n - 1) % n], b = at[i], c = at[(i + 1) % n];
            const int across[3] = {over[a], over[b], n == 3 ? over[c] : -1}; tri(a, b, c, across); over[a] = -1;      // (from a the way round now goes straight to c)
            for (int j = i; j + 1 < n; j++) at[j] = at[j + 1];
            n--;
        }
    }
    return -1;
}

int field_tri(FieldMesh& m, const u32 ix[3], const V3 P[3]) {
    MeshBuilder& mb = *m.mb;
    const double x0 = m_min(m_min(P[0].x, P[1].x), P[2].x), x1 = m_max(m_max(P[0].x, P[1].x), P[2].x), z0 = m_min(m_min(P[0].z, P[1].z), P[2].z), z1 = m_max(m_max(P[0].z, P[1].z), P[2].z);
    if (m_abs(side(P[0].x, P[0].z, P[1].x, P[1].z, P[2].x, P[2].z)) < 1e-3 || !fields_in(x0, z0, x1, z1)) { mb.tri(ix[0], ix[1], ix[2]); return 0; }
    Cut C; const Node* const N = C.N; const Side* const S = C.S; const double& area = C.area; const int* at = nullptr; u32 vi[MOST_NODES * 2];
    // colours and lights at the new points: the triangle's own, as they lie between its corners
    auto make = [&](int n, int f) -> u32 {
        const Node& q = N[n]; if (q.corner >= 0) return again(m, ix[q.corner], f);
        double nx, ny, nz, c[3];
        if (q.k >= 0) {
            const Vertex &a = mb.v[(int)ix[S[q.k].ia]], &b = mb.v[(int)ix[S[q.k].ib]]; const double t = q.t; nx = a.n[0] + (b.n[0] - a.n[0]) * t; ny = a.n[1] + (b.n[1] - a.n[1]) * t; nz = a.n[2] + (b.n[2] - a.n[2]) * t;
            for (int i = 0; i < 3; i++) c[i] = a.c[i] + ((double)b.c[i] - a.c[i]) * t;
        } else {
            const Vertex &a = mb.v[(int)ix[0]], &b = mb.v[(int)ix[1]], &d = mb.v[(int)ix[2]]; const double u = side(P[0].x, P[0].z, q.x, q.z, P[2].x, P[2].z) / area, v = side(P[0].x, P[0].z, P[1].x, P[1].z, q.x, q.z) / area, w = 1 - u - v;
            nx = a.n[0] * w + b.n[0] * u + d.n[0] * v; ny = a.n[1] * w + b.n[1] * u + d.n[1] * v; nz = a.n[2] * w + b.n[2] * u + d.n[2] * v;
            for (int i = 0; i < 3; i++) c[i] = a.c[i] * w + b.c[i] * u + d.c[i] * v;
        }
        const Col cl = f ? ground_of(f, q.x, q.z) : Col{(u8)(c[0] + 0.5), (u8)(c[1] + 0.5), (u8)(c[2] + 0.5), 255};
        return mb.vert(V3{q.x, q.y, q.z} - m.anchor, normalize(V3{nx, ny, nz}), cl);
    };
    const int f = cut_up(C, P, [&](const int* loop, int n, int field) { at = loop; for (int i = 0; i < n; i++) vi[i] = make(loop[i], field); },
        [&](int a, int b, int c, const int*) {
            FIELD_FAULTS.areaOut += side(N[at[a]].x, N[at[a]].z, N[at[b]].x, N[at[b]].z, N[at[c]].x, N[at[c]].z) / 2;
            if (area > 0) mb.tri(vi[a], vi[b], vi[c]); else mb.tri(vi[a], vi[c], vi[b]);
        });
    if (f < 0) { FIELD_FAULTS.cut++; FIELD_FAULTS.areaIn += m_abs(area) / 2; return -1; }
    mb.tri(again(m, ix[0], f), again(m, ix[1], f), again(m, ix[2], f)); if (f) FIELD_FAULTS.whole++;
    return f;
}

// ---- the crops beside the track ----
// The rows are lines of the survey's own directions, the same for the whole country; on a triangle each has the piece that crosses it, on the
// triangle's own plane, so it stands on the ground everywhere and goes on without a break on the next. Short of a field's edge every row stops,
// the same way whichever triangle asks. They sink into the ground towards the strip's edge.
static void shock(MeshBuilder& mb, V3 b, double r, double h, Hue foot, Hue top, int seed) {      // sheaves of oats or bundles of corn stood together, tied near the top
    const double t = 2 * PI * hash2(seed, 3); const int K = 6; u32 v[K];
    for (int k = 0; k < K; k++) { const double a = t + 2 * PI * k / K; const V3 o = {m_cos(a), 0, m_sin(a)}; v[k] = mb.vert(b + o * r + V3{0, -0.08, 0}, normalize(o + V3{0, 0.35, 0}), col(foot * (0.88 + 0.24 * hash2(seed, 10 + k)))); }
    u32 w[K];
    for (int k = 0; k < K; k++) { const double a = t + 2 * PI * k / K; const V3 o = {m_cos(a), 0, m_sin(a)}; w[k] = mb.vert(b + o * (r * 0.34) + V3{0, h * 0.80, 0}, normalize(o + V3{0, 0.35, 0}), col(top * (0.92 + 0.16 * hash2(seed, 20 + k)))); }
    const u32 tip = mb.vert(b + V3{0, h, 0}, V3{0, 1, 0}, col(top * 1.05));
    for (int k = 0; k < K; k++) { const int j = (k + 1) % K; mb.tri(v[k], w[k], v[j]); mb.tri(v[j], w[k], w[j]); mb.tri(w[k], tip, w[j]); }
}
static const double FADE0 = 76, FADE1 = 93;                              // out from the track, where the crops sink into the ground (the strip ends at 95 m)
static double sunk(double out) { return m_clamp((FADE1 - out) / (FADE1 - FADE0), 0, 1); }
static bool stands(const Look& k) { return k.half > 1 && k.space > 0 && k.high > 0.01; }      // oats and hay: no rows to be seen, one level cover
static double stand_high(const Look& k, const V3& p, double out) { return k.high * sunk(out) * (0.96 + 0.07 * lie(p.x * 4, p.z * 4)); }      // at a corner of a triangle; within it, as it lies between them
// Oats and hay stand as one level cover, laid over the same pieces as the ground is cut into and upright along their field's edge
// (and where the ground itself breaks off, at a bridge's wall).
// Where two such fields meet only the higher has a side there: two would lie in one plane.
void field_stand(MeshBuilder& mb, V3 anchor, const RowTri& T) {
    if (m_min(m_min(T.out[0], T.out[1]), T.out[2]) >= FADE1 || m_abs(side(T.P[0].x, T.P[0].z, T.P[1].x, T.P[1].z, T.P[2].x, T.P[2].z)) < 1e-3) return;
    struct Corner { double w[3]; }; const V3* P = T.P;
    // a point's top and its foot on the ground, for a field; w: how it lies between the corners
    auto at = [&](const Corner& c, V3& foot, V3& n, double& out) { foot = P[0] * c.w[0] + P[1] * c.w[1] + P[2] * c.w[2]; n = normalize(T.N[0] * c.w[0] + T.N[1] * c.w[1] + T.N[2] * c.w[2]); out = T.out[0] * c.w[0] + T.out[1] * c.w[1] + T.out[2] * c.w[2]; };
    auto lay = [&](const Look& k, const Corner q[3], const int across[3]) {
        V3 foot[3], top[3], n[3]; double out[3], h[3]; bool any = false; const double H[3] = {stand_high(k, P[0], T.out[0]), stand_high(k, P[1], T.out[1]), stand_high(k, P[2], T.out[2])};
        for (int i = 0; i < 3; i++) { at(q[i], foot[i], n[i], out[i]); h[i] = H[0] * q[i].w[0] + H[1] * q[i].w[1] + H[2] * q[i].w[2]; top[i] = foot[i] + V3{0, h[i] - 0.05 * (1 - sunk(out[i])), 0}; any = any || top[i].y > foot[i].y; }
        if (!any) return;                                                // (all of it in the ground)
        auto tone = [&](int i, const Hue& c, double t) { return col(mix(k.ground * (1 + k.blot * lie(foot[i].x, foot[i].z)), c, sunk(out[i])) * t); };
        u32 v[3]; for (int i = 0; i < 3; i++) v[i] = mb.vert(top[i] - anchor, n[i], tone(i, k.top, 0.985 + 0.05 * lie(foot[i].x * 5, foot[i].z * 5)));
        mb.tri(v[0], v[1], v[2]);
        for (int i = 0; i < 3; i++) {
            const int g = across[i], j = (i + 1) % 3; if (g == -1 || (g < -1 && !(T.brk >> (-2 - g) & 1)) || m_max(top[i].y - foot[i].y, top[j].y - foot[j].y) < 0.005) continue;      // (sunk into the ground: no side)
            if (g > 0) { const Look o = look(g); if (stands(o) && o.high >= k.high) continue; }
            const V3 d = top[j] - top[i], c = top[(i + 2) % 3] - top[i]; V3 w = normalize(V3{d.z, 0, -d.x}); if (w.x * c.x + w.z * c.z > 0) w = w * -1.0;      // (away from the field)
            w = normalize(w * 0.55 + V3{0, 0.83, 0});                    // (stems and ears take the light from above too: not a wall's hard shade)
            const u32 a = mb.vert(foot[i] + V3{0, -0.06, 0} - anchor, w, tone(i, k.foot, 0.70)), b = mb.vert(foot[j] + V3{0, -0.06, 0} - anchor, w, tone(j, k.foot, 0.70)), e = mb.vert(top[j] - anchor, w, tone(j, k.top, 0.96)), f = mb.vert(top[i] - anchor, w, tone(i, k.top, 0.96));
            mb.tri(a, b, e); mb.tri(a, e, f);
        }
    };
    const Corner own[3] = {{{1, 0, 0}}, {{0, 1, 0}}, {{0, 0, 1}}}; const int own_sides[3] = {-2, -3, -4};
    if (T.field > 0) { const Look k = look(T.field); if (stands(k)) lay(k, own, own_sides); return; }
    Cut C; const int* loop = nullptr; Look k = {}; bool on = false;
    auto corner = [&](int i) {                                           // (one of the cut's points, by the triangle's corners)
        const Node& q = C.N[loop[i]]; if (q.corner >= 0) return own[q.corner];
        Corner c = {{0, 0, 0}};
        if (q.k >= 0) { c.w[C.S[q.k].ia] = 1 - q.t; c.w[C.S[q.k].ib] = q.t; }
        else { c.w[1] = side(P[0].x, P[0].z, q.x, q.z, P[2].x, P[2].z) / C.area; c.w[2] = side(P[0].x, P[0].z, P[1].x, P[1].z, q.x, q.z) / C.area; c.w[0] = 1 - c.w[1] - c.w[2]; }
        return c;
    };
    cut_up(C, P, [&](const int* l, int, int f) { loop = l; on = f > 0; if (on) { k = look(f); on = stands(k); } },
        [&](int a, int b, int c, const int* across) { if (on) { const Corner q[3] = {corner(a), corner(b), corner(c)}; lay(k, q, across); } });
}
void field_rows(MeshBuilder& mb, V3 anchor, const RowTri& T) {
    const V3* P = T.P; const double area = side(P[0].x, P[0].z, P[1].x, P[1].z, P[2].x, P[2].z); if (m_abs(area) < 0.05 || m_min(m_min(T.out[0], T.out[1]), T.out[2]) >= FADE1) return;
    const double x0 = m_min(m_min(P[0].x, P[1].x), P[2].x), x1 = m_max(m_max(P[0].x, P[1].x), P[2].x), z0 = m_min(m_min(P[0].z, P[1].z), P[2].z), z1 = m_max(m_max(P[0].z, P[1].z), P[2].z);
    int el[MOST_EDGES]; const int ne = edges_in(x0 - 3, z0 - 3, x1 + 3, z1 + 3, el, MOST_EDGES);
    int fs[16], nf = 0; if (T.field > 0) fs[nf++] = T.field;
    else for (int i = 0; i < ne; i++) { const Edge e = edge(el[i]); for (int s = 0; s < 2; s++) { const int f = s ? e.r : e.l; bool have = f == 0; for (int k = 0; k < nf; k++) have = have || fs[k] == f; if (!have && nf < 16) fs[nf++] = f; } }
    auto height = [&](double x, double z, double& out) {
        const double b = side(P[0].x, P[0].z, x, z, P[2].x, P[2].z) / area, c = side(P[0].x, P[0].z, P[1].x, P[1].z, x, z) / area;
        out = T.out[0] + (T.out[1] - T.out[0]) * b + (T.out[2] - T.out[0]) * c; return P[0].y + (P[1].y - P[0].y) * b + (P[2].y - P[0].y) * c;
    };
    for (int q = 0; q < nf; q++) {
        const int f = fs[q]; const Look k = look(f); const bool cover = stands(k); const double lean = cover ? 0.10 : 0.80, rise = m_sqrt(1 - lean * lean);
        const double H[3] = {cover ? stand_high(k, P[0], T.out[0]) : 0, cover ? stand_high(k, P[1], T.out[1]) : 0, cover ? stand_high(k, P[2], T.out[2]) : 0};      // (a stand's own height, field_stand: on it lie only low swells, every other width of the drill)
        auto on = [&](double x, double z) { if (!cover) return 0.0; const double b = side(P[0].x, P[0].z, x, z, P[2].x, P[2].z) / area, c = side(P[0].x, P[0].z, P[1].x, P[1].z, x, z) / area; return H[0] + (H[1] - H[0]) * b + (H[2] - H[0]) * c; };
        const double turn = FIELDS[f].turn * (PI / 3600), ct = m_cos(turn), st = m_sin(turn), dx = FIELDS[f].way ? -st : ct, dz = FIELDS[f].way ? ct : st, px = -dz, pz = dx;      // along a row, and across to the next
        if (k.shocks) {                                                   // in rows, as the binder dropped the sheaves
            const double su = k.shocks == 1 ? 9.0 : 11.0, sv = k.shocks == 1 ? 12.0 : 11.0; double u0 = 1e30, u1 = -1e30, v0 = 1e30, v1 = -1e30;
            for (int i = 0; i < 3; i++) { const double u = P[i].x * dx + P[i].z * dz, v = P[i].x * px + P[i].z * pz; u0 = m_min(u0, u); u1 = m_max(u1, u); v0 = m_min(v0, v); v1 = m_max(v1, v); }
            for (int i = (int)m_floor(u0 / su) - 1; i <= (int)m_floor(u1 / su) + 1; i++)
                for (int j = (int)m_floor(v0 / sv) - 1; j <= (int)m_floor(v1 / sv) + 1; j++) {
                    const double u = (i + 0.3 * hash2(i, j + 77)) * su, v = (j + 0.12 * hash2(j, i + 78)) * sv, x = u * dx + v * px, z = u * dz + v * pz; bool in = true;
                    for (int s = 0; s < 3 && in; s++) {                    // (on a side two triangles share it is in one of them, and only one)
                        const V3 &a = P[s], &b = P[(s + 1) % 3], &c = P[(s + 2) % 3]; const bool fl = b.x < a.x || (b.x == a.x && b.z < a.z); const V3 &p = fl ? b : a, &r = fl ? a : b;
                        in = (side(p.x, p.z, r.x, r.z, x, z) > 0) == (side(p.x, p.z, r.x, r.z, c.x, c.z) > 0);
                    }
                    if (!in || (ne && (field_at(x, z) != f || field_edge_near(x, z, 3.5) < 3.4))) continue;
                    double o; const double y = height(x, z, o); if (o > 94) continue;
                    if (k.shocks == 1) shock(mb, V3{x, y, z} - anchor, 0.72, 1.35, Hue{0.66, 0.55, 0.30}, Hue{0.82, 0.71, 0.42}, i * 131 + j); else shock(mb, V3{x, y, z} - anchor, 0.95, 2.15, Hue{0.55, 0.46, 0.28}, Hue{0.70, 0.60, 0.38}, i * 131 + j);
                }
        }
        if (k.space <= 0 || k.high <= 0.01) continue;
        const double clear = k.half > 1 ? 1.5 : k.half + 0.65; double w0 = 1e30, w1 = -1e30, W[3], U[3];
        for (int i = 0; i < 3; i++) { W[i] = P[i].x * px + P[i].z * pz; U[i] = P[i].x * dx + P[i].z * dz; w0 = m_min(w0, W[i]); w1 = m_max(w1, W[i]); }
        for (int r = (int)m_floor(w0 / k.space) + 1; r * k.space <= w1; r++) {
            if (cover && (r & 1)) continue;
            const double w = r * k.space; double t0 = 1e30, t1 = -1e30;
            for (int s = 0; s < 3; s++) {                                  // where it crosses the triangle's sides, reckoned from the same end whichever triangle it is
                int a = s, b = (s + 1) % 3; if (P[b].x < P[a].x || (P[b].x == P[a].x && P[b].z < P[a].z)) { const int h = a; a = b; b = h; }
                if ((W[a] > w) == (W[b] > w)) continue;
                const double t = U[a] + (U[b] - U[a]) * ((w - W[a]) / (W[b] - W[a])); t0 = m_min(t0, t); t1 = m_max(t1, t);
            }
            if (t1 - t0 < 0.02) continue;
            double A[12], B[12]; bool ca[12], cb[12]; int n = 1; A[0] = t0; B[0] = t1; ca[0] = cb[0] = false;
            for (int i = 0; i < ne; i++) {                                 // taken off it: what lies within `clear` of any edge, the shape of a rod with round ends
                const Edge e = edge(el[i]); const double lx = e.x1 - e.x0, lz = e.z1 - e.z0, l = m_sqrt(lx * lx + lz * lz), ex = lx / l, ez = lz / l, ox = w * px - e.x0, oz = w * pz - e.z0; double lo = 1e30, hi = -1e30;
                const double a0 = ox * ex + oz * ez, a1 = dx * ex + dz * ez, b0 = ex * oz - ez * ox, b1 = ex * dz - ez * dx; double p0 = -1e30, p1 = 1e30;
                if (m_abs(a1) > 1e-9) { const double c0 = -a0 / a1, c1 = (l - a0) / a1; p0 = m_min(c0, c1); p1 = m_max(c0, c1); } else if (a0 < 0 || a0 > l) p1 = -1e30;
                if (m_abs(b1) > 1e-9) { const double c0 = (-clear - b0) / b1, c1 = (clear - b0) / b1; p0 = m_max(p0, m_min(c0, c1)); p1 = m_min(p1, m_max(c0, c1)); } else if (m_abs(b0) > clear) p1 = -1e30;
                if (p1 > p0) { lo = p0; hi = p1; }
                for (int s = 0; s < 2; s++) { const double cx = w * px - (s ? e.x1 : e.x0), cz = w * pz - (s ? e.z1 : e.z0), h = cx * dx + cz * dz, disc = h * h - (cx * cx + cz * cz - clear * clear); if (disc > 0) { const double g = m_sqrt(disc); lo = m_min(lo, -h - g); hi = m_max(hi, -h + g); } }
                if (hi <= lo) continue;
                for (int j = 0, was = n; j < was; j++) {
                    if (hi <= A[j] || lo >= B[j]) continue;
                    if (lo > A[j] && hi < B[j]) { if (n < 12) { A[n] = hi; B[n] = B[j]; ca[n] = true; cb[n] = cb[j]; n++; } B[j] = lo; cb[j] = true; }
                    else if (lo > A[j]) { B[j] = lo; cb[j] = true; } else if (hi < B[j]) { A[j] = hi; ca[j] = true; } else B[j] = A[j];
                }
            }
            const double stand = 0.93 + 0.14 * hash2(r, f + 400);
            for (int i = 0; i < n; i++) {
                if (B[i] - A[i] < 0.10) continue;
                const double mt = (A[i] + B[i]) / 2; if (ne && field_at(w * px + mt * dx, w * pz + mt * dz) != f) continue;
                u32 v[6]; bool any = false; double hs[2];
                for (int e = 0; e < 2; e++) {
                    const double t = e ? B[i] : A[i], x = w * px + t * dx, z = w * pz + t * dz; double o, o2; const double y = height(x, z, o), in = sunk(o), h = hs[e] = (cover ? 0.02 + 0.16 * m_min(k.high, 1) : k.high) * in * (stand + 0.10 * lie(x * 9, z * 9)), hw = k.half;
                    if (in > 0) any = true;
                    const double xl = x - px * hw, zl = z - pz * hw, xr = x + px * hw, zr = z + pz * hw, yl = height(xl, zl, o2) + on(xl, zl), yr = height(xr, zr, o2) + on(xr, zr), yt = y + on(x, z); const Hue gr = k.ground * (1 + k.blot * lie(x, z));
                    const Col foot = col(mix(gr, cover ? k.top * 0.985 : k.foot, in) * (cover ? 1 : 0.96 + 0.08 * hash2(r, f + 401))), top = col(mix(gr, k.top, in) * (0.95 + 0.10 * hash2(r, f + 402)));
                    v[e * 3] = mb.vert(V3{xl, yl - 0.05, zl} - anchor, V3{-px * lean, rise, -pz * lean}, foot); v[e * 3 + 1] = mb.vert(V3{x, yt + h - 0.05 * (1 - in), z} - anchor, V3{0, 1, 0}, top); v[e * 3 + 2] = mb.vert(V3{xr, yr - 0.05, zr} - anchor, V3{px * lean, rise, pz * lean}, foot);
                }
                if (!any) { mb.v.n -= 6; continue; }
                mb.tri(v[0], v[1], v[3]); mb.tri(v[3], v[1], v[4]); mb.tri(v[1], v[2], v[4]); mb.tri(v[4], v[2], v[5]);
                if (ca[i] && hs[0] > 0.06) mb.tri(v[0], v[2], v[1]);
                if (cb[i] && hs[1] > 0.06) mb.tri(v[3], v[4], v[5]);
            }
        }
    }
}
