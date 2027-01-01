// Smoke from the landmarks' stacks: see smoke.h.
//
// A plume is a row of soft round puffs, each one face turned to the eye, dark at its middle and nothing at its rim, drawn over one another
// from the farthest to the nearest. A puff is known by its number, which says when it left the stack; where it is now, how wide, how dense and of
// what light follow from that and from the time:
//   - It leaves the stack at some metres a second, is taken along by the wind within a second or two, and rises as hot gas does in a wind
//     (Briggs: 1.6 F^(1/3) x^(2/3) / u, F the heat in it), which bends every plume over the way real ones bend: low in a wind, high in a calm.
//   - It widens by the air it takes in, by 0.42 of its rise and by 5.5 per cent of its way, and thins as it widens.
//   - Gusts and the wind's veering are sums of slow waves, the same for all the smoke in sight but later downwind; a puff has been carried by
//     them ever since it left, so what is drawn is their sum over its age. Its own turbulence it got at the stack, from waves in the time
//     it left: puffs that left together move together, so the plume winds and bulges as a whole.
//   - Farther out fewer puffs do: of every two one fades as the other takes its share over (`level`), so none comes or goes at once, and
//     the same rule thins the plumes farther from the eye.
// The light is worked out here, for each corner, as a round puff would have it: brighter towards the sun and the sky, darker below, and so the
// plume as a whole by where in it the puff lies. Both backends light what they draw by its normal, so every corner is given the sun's
// way as its normal and its colour divided by the light that makes: what comes out is the colour meant, with the scene's own haze over it.
#include "smoke.h"

// ---- the stacks ----
struct Stack { V3 mouth; float r; short of; u8 kind; };
static const int HELD_MAX = SMOKE_RUNS, NOTE_MAX = 64;
static Stack HELD[HELD_MAX], NOTE[NOTE_MAX]; static int nheld, nnote, noting = -1;
SmokeNotes::SmokeNotes(int landmark) { noting = landmark; nnote = 0; }
SmokeNotes::~SmokeNotes() {
    const int b = noting; noting = -1;
    if (b < 0 || !nnote) return;
    int had = 0; for (int i = 0; i < nheld; i++) had += HELD[i].of == b;
    if (nnote < had) return;                                  // (a far form that leaves some out: what the near one told stands)
    int k = 0; for (int i = 0; i < nheld; i++) if (HELD[i].of != b) HELD[k++] = HELD[i];
    for (int i = 0; i < nnote && k < HELD_MAX; i++) HELD[k++] = NOTE[i];
    nheld = k;
}
void smoke_from(V3 mouth, double radius, int kind) {
    if (noting >= 0 && kind > SMOKE_NONE && kind < SMOKE_KINDS && nnote < NOTE_MAX) NOTE[nnote++] = {mouth, (float)radius, (short)noting, (u8)kind};
}
int smoke_stacks() { return nheld; }
bool smoke_stack(int i, int* landmark, V3* mouth, double* radius, int* kind) {
    if (i < 0 || i >= nheld) return false;
    if (landmark) *landmark = HELD[i].of;
    if (mouth) *mouth = HELD[i].mouth;
    if (radius) *radius = HELD[i].r;
    if (kind) *kind = HELD[i].kind;
    return true;
}

// ---- the wind ----
static inline double smooth(double a, double b, double x) { const double t = m_clamp((x - a) / (b - a), 0, 1); return t * t * (3 - 2 * t); }
struct Month { short from; float mph; };                  // the prevailing quarter it blows from, degrees; the mean speed
static const Month CHICAGO[12] = {{270, 11.8f}, {270, 11.6f}, {270, 12.2f}, {22, 12.2f}, {45, 10.8f}, {225, 9.6f}, {225, 8.8f}, {225, 8.6f}, {180, 9.3f}, {180, 10.3f}, {202, 11.0f}, {270, 11.2f}};
static const Month MILWAUKEE[12] = {{292, 12.5f}, {292, 12.3f}, {292, 12.8f}, {22, 12.7f}, {22, 11.5f}, {22, 10.4f}, {225, 9.7f}, {225, 9.4f}, {202, 10.4f}, {202, 11.4f}, {292, 12.3f}, {292, 12.3f}};
static double turn_to(double a, double b, double t) { double d = b - a; d -= 360 * m_floor(d / 360 + 0.5); return a + d * t; }      // the shorter way round
// one day's: between the middles of two months the one or the other month's quarter, the likelier the nearer
static void day_wind(const Month* m, int year, int day, double* from, double* mph) {
    if (day < 1) { year--; day += 365; } else if (day > 365) { year++; day -= 365; }
    const int d = year * 366 + day; const double at = (day - 15.5) / 30.42 + 12, u = at - m_floor(at); const int a = (int)m_floor(at) % 12, b = (a + 1) % 12;
    *from = m[hash2(d, 71) < smooth(0, 1, u) ? b : a].from + 50 * (hash2(d, 72) - 0.5);
    *mph = (m[a].mph + (m[b].mph - m[a].mph) * u) * (0.75 + 0.55 * hash2(d, 73));
}
Wind smoke_wind(double share, int year, int day, double clock) {
    const double hour = clock / 3600; const int other = hour < 12 ? day - 1 : day + 1;      // one day's wind goes over into the next between nine in the evening and three
    const double over = hour < 12 ? 0.5 * (1 - smooth(0, 3, hour)) : 0.5 * smooth(21, 24, hour);
    double from[2], mph[2];
    for (int k = 0; k < 2; k++) {
        double f1, m1; day_wind(k ? MILWAUKEE : CHICAGO, year, day, &from[k], &mph[k]); day_wind(k ? MILWAUKEE : CHICAGO, year, other, &f1, &m1);
        from[k] = turn_to(from[k], f1, over); mph[k] += (m1 - mph[k]) * over;
    }
    // where the two cities' quarters differ, the one goes over into the other somewhere between them, another place each day
    const double where = 0.15 + 0.7 * hash2(year * 366 + day, 74), t = smooth(where - 0.12, where + 0.12, share);
    Wind w; w.from = turn_to(from[0], from[1], t); w.from -= 360 * m_floor(w.from / 360);
    w.speed = (mph[0] + (mph[1] - mph[0]) * m_clamp(share, 0, 1)) * 0.44704 * (1 + 0.22 * m_cos(2 * PI * (hour - 15) / 24));
    const double a = w.from * PI / 180; w.to = V3{-m_sin(a), 0, m_cos(a)};      // (x east, z south: a wind from the north blows towards +z)
    return w;
}

// ---- the puffs ----
static inline double wave(double t) { t -= m_floor(t + 0.5); const double y = t * (8 - 16 * m_abs(t)); return y * (0.775 + 0.225 * m_abs(y)); }      // a sine of so many turns, near enough
static inline double root3(double x) {                     // the cube root of x > 0
    float f = (float)x, g; u32 i; memcpy(&i, &f, 4); i = i / 3 + 709921077u; memcpy(&g, &i, 4);
    double y = g; for (int k = 0; k < 2; k++) y = (2 * y + x / (y * y)) / 3;
    return y;
}
static inline u32 scramble(u32 h) { h ^= h >> 16; h *= 0x7feb352du; h ^= h >> 15; h *= 0x846ca68bu; return h ^ (h >> 16); }
static inline double part(u32& h) { h = scramble(h + 0x9e3779b9u); return (h & 0xffffff) / 16777215.0; }      // 0 to 1, another each time
// The wind's gusts and its veering: waves of these periods, s, and shares of its speed. What a thing it carries has gained by them in `age` seconds:
static const double GUST_T[3] = {11, 29, 83}, GUST[3] = {0.10, 0.13, 0.12}, VEER_T[3] = {17, 41, 127}, VEER[3] = {0.07, 0.09, 0.12};
static double gained(const double* T, const double* A, double phase, double t, double age) {
    double s = 0; for (int k = 0; k < 3; k++) s += A[k] * T[k] / (2 * PI) * (wave((t - age) / T[k] + phase * (k + 1) + 0.25) - wave(t / T[k] + phase * (k + 1) + 0.25));
    return s;
}
static const double STIR_T[4] = {2.3, 5.1, 12.7, 31}, STIR[4] = {0.50, 0.62, 0.50, 0.40};      // the turbulence a puff leaves the stack with
static double stirred(double born, double phase) { double s = 0; for (int k = 0; k < 4; k++) s += STIR[k] * wave(born / STIR_T[k] + phase * (2 * k + 1)); return s; }
// How cold a day is, 0 in summer to 1 in the depth of winter (the mean temperature of the day at Chicago as a cosine, -5 C in late January to 23 C in late July)
static double cold(int day) { return m_clamp((17 - (9 - 14 * m_cos(2 * PI * (day - 22) / 365.25))) / 22, 0, 1); }
// m/s out of the stack; the share of the air's weight its heat takes off; how dense at the mouth (optical depth); how long its plume is; its colour at the mouth and when thinned;
// as far as what share of the picture's reach it is drawn at all; its widest flue, m (half across); how much coarser its puffs are
struct Sort { double exit, heat, thick, reach, young[3], old[3], seen, most, coarse; };
// Soft coal, fired by hand and by stoker, and nothing to clean the smoke: dark, and thick for a long way (the owner, the same day: "it should be fairly dark and thick i think, this was pre environmental controls").
static const Sort SORT[SMOKE_KINDS] = {
    {0, 0, 0, 0, {0, 0, 0}, {0, 0, 0}, 0, 9, 1},
    {7.0, 0.34, 4.2, 1.25, {0.085, 0.080, 0.075}, {0.25, 0.240, 0.23}, 1, 9, 1},    // a works'
    {8.5, 0.34, 3.8, 1.30, {0.100, 0.094, 0.088}, {0.28, 0.270, 0.26}, 1, 9, 1},    // a power house's
    {2.5, 0.12, 1.3, 0.90, {0.40, 0.42, 0.45}, {0.52, 0.54, 0.58}, 1, 9, 1},        // a smokehouse's flue
    {2.2, 0.20, 2.4, 0.90, {0.140, 0.134, 0.128}, {0.34, 0.330, 0.32}, 1, 9, 1},    // a roundhouse's jack
    {3.2, 0.24, 2.0, 0.72, {0.32, 0.313, 0.306}, {0.48, 0.476, 0.47}, 0.6, 0.85, 1.25},      // any other large building's: a wide chimney holds several flues, of which one or two are in use
    {3.0, 0.20, 1.5, 0.90, {0.33, 0.323, 0.316}, {0.49, 0.486, 0.48}, 0.6, 0.35, 1.25},      // a small chimney's: one flue, a wisp of some thirty metres
};
// how hard a stack smokes at this day and hour, 0 to 1
static double strength(const Stack& s, const SmokeFrame& f) {
    const double h = f.clock / 3600, work = f.weekday >= 1 && f.weekday <= 5 ? smooth(5.6, 6.6, h) * (1 - smooth(17.2, 18.4, h)) : f.weekday == 6 ? smooth(5.6, 6.6, h) * (1 - smooth(12, 13, h)) : 0;
    const u32 seed = (u32)(int)(s.mouth.x * 8) * 7919u + (u32)(int)(s.mouth.z * 8) * 104729u + (u32)s.of * 613u;
    switch (s.kind) {
        // the fire is made up early, kept through the day, made up again in the evening and banked for the night. A large building's boiler heats the water in summer too; a stove or a
        // fireplace only heats: cold() is nothing from 28 May to 17 September, little in May and early October, and the most in January
        case SMOKE_BOILER: case SMOKE_HOUSE: {
            const double fire = 0.45 + 0.55 * smooth(4.8, 6, h) - 0.30 * smooth(8.5, 10.5, h) + 0.20 * smooth(16, 17.5, h) - 0.45 * smooth(21, 23, h), least = s.kind == SMOKE_BOILER ? 0.55 : 0;
            return fire * (least + (1 - least) * cold(f.day)); }
        case SMOKE_WORKS: return 0.16 + 0.84 * work;
        case SMOKE_POWER: return 0.72 + 0.28 * work;
        case SMOKE_FLUE: return 0.25 + 0.75 * work;
        case SMOKE_JACK: { const double w = wave(f.clock / 13000 + (scramble(seed) & 1023) / 1024.0); return smooth(0.72, 0.86, w); }      // (over a third of a turn in every three and a half hours: about one in five)
    }
    return 0;
}
void smoke_indices(u32* idx, int puffs) {
    for (int p = 0, n = 0; p < puffs; p++) {
        const u32 v = (u32)(p * SMOKE_PUFF_V);
        for (u32 k = 0; k < 8; k++) {
            const u32 a = v + 1 + k, b = v + 1 + (k + 1) % 8, c = a + 8, d = b + 8;
            idx[n++] = v; idx[n++] = a; idx[n++] = b; idx[n++] = a; idx[n++] = c; idx[n++] = d; idx[n++] = a; idx[n++] = d; idx[n++] = b;
        }
    }
}
static const int ROW_MAX = 600;                           // the puffs of one plume: half as many are seen of the largest
struct Puff { V3 at; double r, a, turn, out[3], alb[3]; u32 shape; };      // from the eye; out: where in the plume it lies, for its light
int smoke_fill(const SmokeFrame& f, const V3* place, int nplace, GpuVertex* out, int room, SmokeRun* runs, int* nruns) {
    // the stacks near enough, the nearest first
    static short order[HELD_MAX]; static double away[HELD_MAX]; int n = 0;
    for (int i = 0; i < nheld; i++) {
        if (HELD[i].of >= nplace) continue;
        const V3 d = place[HELD[i].of] + HELD[i].mouth - f.eye; const double a = length(d);
        if (a > f.reach * SORT[HELD[i].kind].seen) continue;
        int j = n++; while (j > 0 && away[j - 1] > a) { away[j] = away[j - 1]; order[j] = order[j - 1]; j--; }
        away[j] = a; order[j] = (short)i;
    }
    // the light: what falls on a face by the way it is turned is made of the ground's and the sky's (by its height) and of the sun's (by its angle to it, wrapped round as in a cloud)
    const float* L = f.light; double full[3], mid[3], lift[3], sun[3];
    for (int c = 0; c < 3; c++) { mid[c] = (L[6 + c] + L[3 + c]) * 0.5; lift[c] = (L[3 + c] - L[6 + c]) * 0.5; sun[c] = L[c]; full[c] = mid[c] + lift[c] * f.lightDir.y + sun[c]; }
    auto lit = [&](V3 n, int c) { return mid[c] + lift[c] * n.y + sun[c] * (0.5 + 0.5 * dot(n, f.lightDir)); };
    signed char nb[4]; { const double v[3] = {f.lightDir.x, f.lightDir.y, f.lightDir.z}; for (int c = 0; c < 3; c++) nb[c] = (signed char)(v[c] * 127 + (v[c] < 0 ? -0.5 : 0.5)); nb[3] = 32; }      // (32: a plain surface, of length 1: gfx.h)
    const V3 way = f.wind.to, side = {-way.z, 0, way.x}; const double chill = cold(f.day);
    static Puff row[ROW_MAX]; int puffs = 0, nr = 0, light = 0;      // light: the ordinary chimneys' puffs among them
    for (int o = 0; o < n && puffs < f.most; o++) {
        const Stack& s = HELD[order[o]]; const Sort& k = SORT[s.kind]; const double force = strength(s, f), reach = f.reach * k.seen;
        // (the ordinary chimneys' smoke, the nearest first, has a third of the room and no more: a city's many of them never take it from a power house's behind them, and the farthest fade before it is gone)
        const double spare = s.kind >= SMOKE_BOILER ? 1 - smooth(0.24, 0.34, (double)light / f.most) : 1;
        const double fade = 1 - smooth(0.72 * reach, reach, away[o]), thick = k.thick * force * fade * spare;
        if (thick < 0.05) continue;
        const V3 mouth = place[s.of] + s.mouth - f.eye; const double r0 = m_clamp(s.r, 0.18, k.most), t = f.time;
        const u32 seed = scramble((u32)(int)(s.mouth.x * 8) * 7919u + (u32)(int)(s.mouth.z * 8) * 104729u + (u32)s.of * 613u);
        // the wind at the stack's height, and what comes of it: the rise at a second's age, the second it takes the smoke along
        const double u = m_max(1.2, f.wind.speed) * m_exp(0.22 * m_log(m_clamp(s.mouth.y, 5, 120) / 10)), heat = 9.8 * k.exit * r0 * r0 * k.heat;
        const double rise = 1.6 * root3(heat / u), start = m_pow(2 * rise / (3 * k.exit), 3) + 0.004, bend = 1.5 * r0 / u + 0.25, start23 = root3(start) * root3(start);
        const double far = 270 * k.reach * m_exp(1.15 * m_log(r0)) * (r0 < 0.6 ? r0 / 0.6 : 1.0) * (0.45 + 0.55 * force), life = m_clamp(far / u, 5, 75), levels = life * 1.6;
        const V3 there = place[s.of] + s.mouth; const double ph = (seed & 1023) / 1024.0, along = -dot(there, way) / (6.0 * 29.0) + dot(there, side) * 0.0011;      // (the same gusts, later downwind)
        const double every = 0.30 * r0 / k.exit, fine = (0.30 / f.share) * k.coarse * m_clamp(away[o] / 420, 1, 2.6) * (1 + 3 * smooth(0.6, 1, (double)puffs / f.most));
        int m = 0;
        for (int i = (int)m_floor(t / every);;) {
            const double age = t - i * every; if (age > life || m >= ROW_MAX) break;
            const double T = (age + start) / (1 + age / levels), t23 = root3(T) * root3(T), up = rise * (t23 - start23), on = u * age * age / (age + bend);
            const double wide = r0 + 0.42 * m_max(up, 0) + 0.055 * on, vx = u * age * (age + 2 * bend) / ((age + bend) * (age + bend)), vy = 0.667 * rise / root3(T), v = m_sqrt(vx * vx + vy * vy);
            // how many times farther apart than they leave the stack the puffs may be here: in whole doublings, and the way to the next
            float gap = (float)m_max(1.0, fine * wide / (v * every)); u32 bits; memcpy(&bits, &gap, 4); const int level = (int)(bits >> 23) - 127, step = 1 << level; const double next = (bits & 0x7fffff) / 8388608.0;
            if (i & (step - 1)) { i &= ~(step - 1); continue; }
            const double born = t - age, sh = (i >> level) & 1 ? 1 - next : 1 + next;
            const int id = i; i -= step;
            u32 h = seed ^ scramble((u32)id * 2654435761u); const double a1 = part(h), a2 = part(h), a3 = part(h), a4 = part(h), a5 = part(h), a6 = part(h);
            // where it is: drift, rise, gusts and veering, its own turbulence, and its place in the plume
            const double stir = 0.11 * u * age / (1 + age / 7), ox = m_sqrt(a1) * wave(a2), oy = m_sqrt(a1) * wave(a2 + 0.25);
            const double x = on + u * gained(GUST_T, GUST, along, t, age) * age / (age + 2) + (a3 - 0.5) * v * every * step, z = u * gained(VEER_T, VEER, along + 0.37, t, age) + stir * stirred(born, ph) + 0.45 * wide * ox;
            const double y = up - 0.4 * r0 + 0.75 * stir * stirred(born, ph + 0.61) * smooth(0, 1.5, age) + 0.45 * wide * oy;
            Puff& p = row[m];
            p.at = mouth + way * x + side * z + V3{0, y, 0}; p.r = wide * (0.62 + 0.36 * a4);
            const double deep = -dot(p.at, f.b); if (deep < 1.5) continue;      // (behind the eye)
            if (m_abs(dot(p.at, f.r)) - p.r * 1.2 > deep * f.tanW + p.r || m_abs(dot(p.at, f.u)) - p.r * 1.2 > deep * f.tanH + p.r) continue;
            // how dense: thinner as it widens, with the fire's own unevenness, and nothing at the end of its way. About the eye it thins to a third, so that who goes through a plume
            // sees it to the last and out through it, and is gone as its middle passes the eye (its face is turned to the eye, and would go out at once)
            const double thin = m_sqrt(r0 / wide), fire = 0.80 + 0.32 * stirred(born * 0.31, ph + 0.23), end = 1 - smooth(0.42, 1, age / life);
            const double depth = thick * thin * m_max(0.25, fire) * end * m_min(1, age / (2.5 * every)) * (v * every * step / wide) * 1.75 * sh * (0.65 + 0.7 * a5);
            p.a = (1 - m_exp(-depth)) * (0.35 + 0.65 * smooth(3 + 0.4 * p.r, 5 + 1.3 * p.r, length(p.at))) * smooth(1.5, 2.5 + 0.7 * p.r, deep); if (p.a < 0.004) continue;
            const double old = smooth(0, 9, age), white = 0.16 * chill * old;      // (steam in it, in the cold)
            for (int c = 0; c < 3; c++) { const double q = k.young[c] + (k.old[c] - k.young[c]) * old; p.alb[c] = q + (0.80 - q) * white; }
            const V3 lie = side * ox + V3{0, oy, 0}; for (int c = 0; c < 3; c++) p.out[c] = mid[c] + lift[c] * 0.8 * oy + sun[c] * (0.5 + 0.45 * dot(lie, f.lightDir));
            p.turn = a6 + (a3 - 0.5) * 0.9 * age / (1 + 0.12 * age); p.shape = h; m++;
        }
        if (!m) continue;
        if (s.kind >= SMOKE_BOILER) light += m;
        // from the near end of the plume to the far one, each before the last in the row of them all
        const bool ends = m > 1 && length(row[m - 1].at) > length(row[0].at);      // (its old end is the farther)
        double nearest = 1e9; for (int q = 0; q < m; q++) nearest = m_min(nearest, length(row[q].at) - row[q].r);
        const V3 rr = f.r, uu = f.u; double X[3], Y[3], F[3], N[3];
        for (int c = 0; c < 3; c++) { N[c] = mid[c] + sun[c] * 0.5; X[c] = lift[c] * rr.y + sun[c] * 0.5 * dot(rr, f.lightDir); Y[c] = lift[c] * uu.y + sun[c] * 0.5 * dot(uu, f.lightDir); F[c] = lit(f.b, c); }
        for (int q = 0; q < m; q++) {
            const Puff& p = row[ends ? q : m - 1 - q]; const int slot = room - ++puffs; if (slot < 0) continue;      // (no room: it is counted, and that is all)
            GpuVertex* w = out + slot * SMOKE_PUFF_V;
            double cs = wave(p.turn + 0.25), sn = wave(p.turn); u32 h = p.shape;
            auto put = [&](GpuVertex& g, V3 at, double alpha, const double* light, double share) {      // light: the corner's own, `share` of it, the rest the plume's where the puff lies
                g.p[0] = (float)at.x; g.p[1] = (float)at.y; g.p[2] = (float)at.z; for (int c = 0; c < 4; c++) g.n[c] = nb[c];
                u8 col[3]; for (int c = 0; c < 3; c++) col[c] = (u8)m_clamp(p.alb[c] * (light[c] * share + p.out[c] * (1 - share)) / full[c] * 255 + 0.5, 0, 255);
                const int a = (int)(alpha * 255 + 0.5); for (int c = 0; c < 3; c++) g.c[c] = col[c]; g.c[3] = (u8)(a == LAMP_ALWAYS ? 2 : a);      // (an alpha of 1 is a lamp's: base.h)
            };
            put(w[0], p.at, p.a, F, 0.5);
            for (int j = 0; j < 8; j++) {
                double light[3]; for (int c = 0; c < 3; c++) light[c] = N[c] + X[c] * cs + Y[c] * sn;
                const double bulge = 0.80 + 0.40 * part(h), rim = p.r * bulge; const V3 d = rr * cs + uu * sn;
                put(w[1 + j], p.at + d * (rim * 0.55), p.a * 0.60, light, 0.5); put(w[9 + j], p.at + d * rim, 0, light, 0.5);
                const double c2 = (cs - sn) * 0.70710678; sn = (cs + sn) * 0.70710678; cs = c2;
            }
        }
        if (runs && nr < SMOKE_RUNS && puffs - m < room) { const int first = puffs < room ? room - puffs : 0; runs[nr++] = {nearest, order[o], first, room - (puffs - m) - first}; }
    }
    for (int a = 0, b = nr - 1; a < b; a++, b--) { const SmokeRun t = runs[a]; runs[a] = runs[b]; runs[b] = t; }      // (the farthest first, as they lie)
    if (nruns) *nruns = nr;
    return puffs;
}
