#include "shore_land.h"
#include "sim.h"
#include "line.h"
#include "sky.h"
#include "skyline.h"
#include "lettering.h"
#include "placards.h"
#include "branch.h"
#include "limits.h"
#include "freight.h"
#include "freight_run.h"
#include "freight_move.h"
#include "fields.h"

static Sim* g;
Sim& sim_get() { return *g; }

static const double FOG_K = 1.0 / 4200.0;
const double LATITUDE = 42.03 * PI / 180, LONGITUDE = -87.72, ZONE_MERIDIAN = -90.0;     // Central time

static double smooth(double a, double b, double x) { double t = m_clamp((x - a) / (b - a), 0, 1); return t * t * (3 - 2 * t); }
// ---- the sky: sun, moon and stars for the date and hour ----
// Days from J2000.0 (noon, 1 January 2000, Universal Time) to a moment by the Chicago clock.
double sky_days(int year, int dayOfYear, double clockSeconds, double dstHours) {
    int back = 2000 - year;                                                       // years 1941..1963
    double jan1 = -(365.0 * back + back / 4);                                     // midnight UT, 1 January of the year
    return jan1 + (dayOfYear - 1) + (clockSeconds / 3600 - dstHours + 6) / 24 - 0.5;
}
// An equatorial direction (x to the equinox, z to the pole) as seen from the line: x east, y up, z south.
static V3 sky_local(V3 e, double D) {
    double lst = (280.46061837 + 360.98564736629 * D + LONGITUDE) * PI / 180, c = m_cos(lst), s = m_sin(lst);
    double a = e.x * c + e.y * s, b = e.x * s - e.y * c;
    return {-b, m_sin(LATITUDE) * e.z + m_cos(LATITUDE) * a, -(m_cos(LATITUDE) * e.z - m_sin(LATITUDE) * a)};
}
static V3 ecliptic(double lonDeg, double latDeg) {
    double l = lonDeg * PI / 180, b = latDeg * PI / 180, ce = 0.91748, se = 0.39778;         // obliquity 23.44 degrees
    return {m_cos(b) * m_cos(l), ce * m_cos(b) * m_sin(l) - se * m_sin(b), se * m_cos(b) * m_sin(l) + ce * m_sin(b)};
}
// The sun, by the Astronomical Almanac's low-precision formula (about 0.01 degree).
static V3 sun_equatorial(double D) {
    double g = (357.528 + 0.9856003 * D) * PI / 180;
    return ecliptic(280.460 + 0.9856474 * D + 1.915 * m_sin(g) + 0.020 * m_sin(2 * g), 0);
}
// The moon, by the Almanac's low-precision series (about 0.3 degree), then shifted for
// where on the Earth we stand: the moon is near enough for that to move it up to a degree.
static V3 moon_equatorial(double D) {
    double T = D / 36525, R = PI / 180;
    auto S = [&](double a, double b) { return m_sin((a + b * T) * R); };
    double lon = 218.32 + 481267.881 * T + 6.29 * S(135.0, 477198.87) - 1.27 * S(259.3, -413335.36) + 0.66 * S(235.7, 890534.22)
               + 0.21 * S(269.9, 954397.74) - 0.19 * S(357.5, 35999.05) - 0.11 * S(186.5, 966404.03);
    double lat = 5.13 * S(93.3, 483202.02) + 0.28 * S(228.2, 960400.89) - 0.28 * S(318.3, 6003.15) - 0.17 * S(217.6, -407332.21);
    V3 m = ecliptic(lon, lat) * 60.3;                                             // in Earth radii
    double lst = (280.46061837 + 360.98564736629 * D + LONGITUDE) * R;
    return normalize(m - V3{m_cos(LATITUDE) * m_cos(lst), m_cos(LATITUDE) * m_sin(lst), m_sin(LATITUDE)});
}
// The naked-eye planets, from the mean orbital elements and rates of E. M. Standish's
// "Keplerian elements for approximate positions of the major planets" (JPL; good to a few
// minutes of arc for 1800-2050): a (au), e, inclination, mean longitude, longitude of
// perihelion, longitude of node (degrees), each with its change per century.
static const double ORBIT[6][12] = {
    {0.38709927, 0.20563593, 7.00497902, 252.25032350, 77.45779628, 48.33076593, 0.00000037, 0.00001906, -0.00594749, 149472.67411175, 0.16047689, -0.12534081},   // Mercury
    {0.72333566, 0.00677672, 3.39467605, 181.97909950, 131.60246718, 76.67984255, 0.00000390, -0.00004107, -0.00078890, 58517.81538729, 0.00268329, -0.27769418},   // Venus
    {1.52371034, 0.09339410, 1.84969142, -4.55343205, -23.94362959, 49.55953891, 0.00001847, 0.00007882, -0.00813131, 19140.30268499, 0.44441088, -0.29257343},    // Mars
    {5.20288700, 0.04838624, 1.30439695, 34.39644051, 14.72847983, 100.47390909, -0.00011607, -0.00013253, -0.00183714, 3034.74612775, 0.21252668, 0.20469106},    // Jupiter
    {9.53667594, 0.05386179, 2.48599187, 49.95424423, 92.59887831, 113.66242448, -0.00125060, -0.00050991, 0.00193609, 1222.49362201, -0.41897216, -0.28867794},   // Saturn
    {1.00000261, 0.01671123, -0.00001531, 100.46457166, 102.93768193, 0.0, 0.00000562, -0.00004392, -0.01294668, 35999.37244981, 0.32327364, 0.0},                  // Earth-Moon barycentre
};
static const double PLANET_H[5] = {-0.42, -4.40, -1.52, -9.40, -8.88};            // magnitude at 1 au from sun and Earth
static const double PLANET_RGB[5][3] = {{1.0, 0.90, 0.80}, {1.0, 1.0, 0.93}, {1.0, 0.62, 0.42}, {1.0, 0.95, 0.82}, {1.0, 0.90, 0.66}};
static V3 heliocentric(int k, double T) {                                         // ecliptic of J2000, au
    const double* o = ORBIT[k]; const double R = PI / 180;
    double a = o[0] + o[6] * T, e = o[1] + o[7] * T, I = (o[2] + o[8] * T) * R, L = o[3] + o[9] * T, peri = o[4] + o[10] * T, node = (o[5] + o[11] * T) * R;
    double M = (L - peri) * R, w = peri * R - node, E = M;
    for (int i = 0; i < 8; i++) E = E - (E - e * m_sin(E) - M) / (1 - e * m_cos(E));      // Kepler's equation
    double x = a * (m_cos(E) - e), y = a * m_sqrt(1 - e * e) * m_sin(E);
    double cw = m_cos(w), sw = m_sin(w), cn = m_cos(node), sn = m_sin(node), ci = m_cos(I), si = m_sin(I);
    return {(cw * cn - sw * sn * ci) * x + (-sw * cn - cw * sn * ci) * y, (cw * sn + sw * cn * ci) * x + (-sw * sn + cw * cn * ci) * y, sw * si * x + cw * si * y};
}
// Planet k (0 Mercury, 1 Venus, 2 Mars, 3 Jupiter, 4 Saturn) as seen from the Earth, in the
// equator and equinox of date, with its approximate magnitude.
static V3 planet_equatorial(int k, double D, double* mag) {
    double T = D / 36525;
    V3 p = heliocentric(k, T), g = p - heliocentric(5, T);
    if (mag) *mag = PLANET_H[k] + 5 * m_log(length(p) * length(g)) / m_log(10.0);
    double pr = 1.397 * T * PI / 180, c = m_cos(pr), s = m_sin(pr);               // precession, J2000 to the date
    V3 e = normalize(V3{g.x * c - g.y * s, g.x * s + g.y * c, g.z});
    return {e.x, 0.91748 * e.y - 0.39778 * e.z, 0.39778 * e.y + 0.91748 * e.z};
}
V3 planet_direction(int k, int year, int dayOfYear, double clockSeconds, double dstHours, double* mag) {
    double D = sky_days(year, dayOfYear, clockSeconds, dstHours);
    return sky_local(planet_equatorial(k, D, mag), D);
}
V3 sun_direction(int year, int dayOfYear, double clockSeconds, double dstHours) {
    double D = sky_days(year, dayOfYear, clockSeconds, dstHours);
    return sky_local(sun_equatorial(D), D);
}
V3 moon_direction(int year, int dayOfYear, double clockSeconds, double dstHours, double* litFraction) {
    double D = sky_days(year, dayOfYear, clockSeconds, dstHours);
    V3 m = moon_equatorial(D);
    if (litFraction) *litFraction = (1 - dot(m, sun_equatorial(D))) / 2;
    return sky_local(m, D);
}
// How far lamps have come on at this hour once it is dark: most homes lit through the
// evening, few after midnight, some again before a winter dawn. ASSUMED, by common sense.
static double lamps_at(double hour) {
    static const double T[][2] = {{0, 0.16}, {1, 0.09}, {4.5, 0.08}, {6, 0.34}, {8, 0.42}, {16, 0.50}, {18, 0.72}, {21.5, 0.70}, {23, 0.40}, {24, 0.16}};
    for (int i = 0; i + 1 < 10; i++)
        if (hour <= T[i + 1][0]) return T[i][1] + (T[i + 1][1] - T[i][1]) * (hour - T[i][0]) / (T[i + 1][0] - T[i][0]);
    return 0.16;
}
static void mix3(float* o, const double* a, const double* b, double t) { for (int i = 0; i < 3; i++) o[i] = (float)(a[i] + (b[i] - a[i]) * t); }

static Mesh build_sky(V3 sun, V3 moon, double D, double day, double night) {
    MeshBuilder mb;
    const int NA = 32, NE = 12;
    const double hzD[3] = {0.74, 0.80, 0.86}, znD[3] = {0.27, 0.46, 0.76}, hzN[3] = {0.030, 0.040, 0.070}, znN[3] = {0.008, 0.012, 0.034};
    float hz[3], zn[3];
    mix3(hz, hzN, hzD, day); mix3(zn, znN, znD, day);
    double glow = (1 - smooth(0.0, 0.32, m_abs(sun.y))) * smooth(-0.30, -0.02, sun.y);       // sunrise and sunset
    V3 sh = normalize(V3{sun.x, 0, sun.z});
    // the sky's own colour in the direction d, at the elevation el
    auto air = [&](V3 d, double el, double* c) {
        double t = m_clamp(el / (PI / 2), 0, 1);
        double toward = m_max(d.x * sh.x + d.z * sh.z, 0), w = glow * (1 - t) * (1 - t) * (1 - t) * (0.25 + 0.75 * toward * toward * toward);
        t = 1 - (1 - t) * (1 - t) * (1 - t);
        const double warm[3] = {0.98, 0.52, 0.24};
        for (int k = 0; k < 3; k++) { c[k] = hz[k] + (zn[k] - hz[k]) * t; c[k] += (warm[k] - c[k]) * w; }
    };
    // A star's light comes on top of the sky's that it stands in: one that is only just coming out at dusk is hardly brighter than the
    // sky about it, and never darker (drawn in its own faint colour alone it was a black spot on the evening sky, until 0.3.49).
    auto over = [&](V3 d, double r, double g, double b) { double c[3]; air(d, PI / 2 - m_sqrt(1 - d.y) * (1.5707288 + d.y * (-0.2121144 + d.y * (0.0742610 - 0.0187293 * d.y))), c);      /* (its elevation, the arc sine of d.y) */ return rgb(m_min(c[0] + r, 1), m_min(c[1] + g, 1), m_min(c[2] + b, 1)); };
    for (int e = 0; e <= NE; e++)
        for (int a = 0; a <= NA; a++) {
            double el = -0.35 + (PI / 2 + 0.35) * e / NE, az = 2 * PI * a / NA, c[3];
            V3 d = {m_cos(el) * m_cos(az), m_sin(el), m_cos(el) * m_sin(az)}; air(d, el, c);
            mb.vert(d * 50.0, V3{0, 1, 0}, rgb(c[0], c[1], c[2]));
        }
    for (int e = 0; e < NE; e++)
        for (int a = 0; a < NA; a++) {
            u32 i = (u32)(e * (NA + 1) + a);
            mb.tri(i, i + 1, i + NA + 2); mb.tri(i, i + NA + 2, i + NA + 1);
        }
    // (STAR_SIZE: every star and planet a tenth smaller than it was drawn until 0.3.21; the owner, 29 December 2026: "can you easily
    // make the stars just a bit smaller like maybe 10%?")
    const double STAR_SIZE = 0.9;
    // The stars, each where it stands at this hour, coming out brightest first as the sky
    // darkens, coloured by its B-V index, dimmed toward the horizon. A bright moon hides the faint ones.
    double moonGlare = moon.y > 0 ? 0.35 * (1 - dot(moon_equatorial(D), sun_equatorial(D))) / 2 : 0;
    double dark = (night - 0.2) / 0.8 - moonGlare * 0.5;
    if (dark > 0)
        for (int i = 0; i < NSTARS; i++) {
            const Star& st = STARS[i];
            V3 d = sky_local(V3{st.x, st.y, st.z}, D);
            if (d.y < 0.02) continue;
            double b = m_clamp(1.15 - 0.17 * st.mag, 0.30, 1.0) * smooth(0.02, 0.22, d.y);
            double show = (dark - (1 - b) * 0.85) / 0.15;                         // fainter stars need a darker sky
            if (show <= 0) continue;
            b *= m_min(show, 1) * (0.55 + 0.45 * dark);
            double t = m_clamp((st.bv + 0.3) / 1.9, 0, 1);                        // blue-white through yellow to orange
            double cr = 0.72 + 0.28 * m_min(t * 2.2, 1), cg = 0.80 + 0.16 * (t < 0.45 ? t / 0.45 : 1) - 0.26 * m_max(t - 0.45, 0) / 0.55, cb = 1.0 - 0.60 * t;
            V3 x = normalize(cross(d, V3{0, 1, 0})) * (STAR_SIZE * (0.060 + 0.115 * m_clamp((3.6 - st.mag) / 5.0, 0, 1))), y = cross(d, x);
            Col c = over(d, cr * b, cg * b, cb * b);
            u32 v = mb.vert(d * 49.0 + y, V3{0, 1, 0}, c); mb.vert(d * 49.0 + x, V3{0, 1, 0}, c); mb.vert(d * 49.0 - y, V3{0, 1, 0}, c); mb.vert(d * 49.0 - x, V3{0, 1, 0}, c);
            mb.tri(v, v + 1, v + 2); mb.tri(v, v + 2, v + 3);
        }
    // The planets: steady, a little larger than a star of the same brightness, and the bright
    // ones out well before the sky is dark.
    for (int k = 0; k < 5; k++) {
        double mag;
        V3 d = sky_local(planet_equatorial(k, D, &mag), D);
        if (d.y < 0.02) continue;
        double b = m_clamp(1.15 - 0.17 * mag, 0.30, 1.6) * smooth(0.02, 0.20, d.y);
        double show = (night + 0.25 * b - 0.45) / 0.15;                           // Venus and Jupiter show in twilight
        if (show <= 0) continue;
        b = m_min(b * m_min(show, 1), 1.0);
        V3 x = normalize(cross(d, V3{0, 1, 0})) * (STAR_SIZE * (0.10 + 0.05 * m_clamp(-mag / 4, 0, 1))), y = cross(d, x);
        Col c = over(d, PLANET_RGB[k][0] * b, PLANET_RGB[k][1] * b, PLANET_RGB[k][2] * b);
        u32 v = mb.vert(d * 48.5, V3{0, 1, 0}, c);
        for (int q = 0; q <= 8; q++) { double a = 2 * PI * q / 8; mb.vert(d * 48.5 + x * m_cos(a) + y * m_sin(a), V3{0, 1, 0}, c); }
        for (int q = 0; q < 8; q++) mb.tri(v, v + 1 + (u32)q, v + 2 + (u32)q);
    }
    // The moon where it stands, showing its phase: the lit part lies toward the sun, bounded
    // by the terminator, an ellipse across the disc. Drawn a little over life size to be seen.
    if (moon.y > -0.03) {
        V3 ms = sky_local(sun_equatorial(D), D);                                  // the sun, even below the horizon
        double k = dot(moon, ms);                                                 // cosine of the angle between them
        V3 x = normalize(ms - moon * k), y = cross(moon, x);
        const double r = 0.62; const int N = 14;
        double lum = 0.45 + 0.55 * night, sky[3];
        for (int c = 0; c < 3; c++) sky[c] = hz[c] + (zn[c] - hz[c]) * m_clamp(moon.y * 1.6, 0, 1);
        Col lit = rgb(sky[0] + (0.95 - sky[0]) * lum, sky[1] + (0.94 - sky[1]) * lum, sky[2] + (0.86 - sky[2]) * lum);
        Col shade = rgb(sky[0] + 0.035 * night, sky[1] + 0.040 * night, sky[2] + 0.050 * night);    // earthshine, barely there
        auto P = [&](double px, double py) { return moon * 48.0 + (x * px + y * py) * r; };
        for (int j = 0; j < N; j++) {
            double a0 = -PI / 2 + PI * j / N, a1 = -PI / 2 + PI * (j + 1) / N, y0 = m_sin(a0), y1 = m_sin(a1), c0 = m_cos(a0), c1 = m_cos(a1);
            V3 n = {0, 1, 0};
            u32 v = mb.vert(P(k * c0, y0), n, lit); mb.vert(P(c0, y0), n, lit); mb.vert(P(c1, y1), n, lit); mb.vert(P(k * c1, y1), n, lit);
            mb.tri(v, v + 1, v + 2); mb.tri(v, v + 2, v + 3);
            if (night > 0.85) {
                v = mb.vert(P(-c0, y0), n, shade); mb.vert(P(k * c0, y0), n, shade); mb.vert(P(k * c1, y1), n, shade); mb.vert(P(-c1, y1), n, shade);
                mb.tri(v, v + 1, v + 2); mb.tri(v, v + 2, v + 3);
            }
        }
    }
    if (sun.y > -0.06) {
        double low = 1 - smooth(0.0, 0.3, sun.y);
        V3 dir = normalize(sun), x = normalize(cross(dir, V3{0.1, 1, 0.2})), y = cross(dir, x);
        Col c = rgb(1.0, 0.97 - 0.35 * low, 0.86 - 0.6 * low);
        u32 v = mb.vert(dir * 48.0, V3{0, 1, 0}, c);
        for (int q = 0; q <= 16; q++) { double a = 2 * PI * q / 16; mb.vert(dir * 48.0 + (x * m_cos(a) + y * m_sin(a)) * 0.62, V3{0, 1, 0}, c); }
        for (int q = 0; q < 16; q++) mb.tri(v, v + 1 + (u32)q, v + 2 + (u32)q);
    }
    return mb.finish();
}

// Work out the light for the hour, in every step, and draw the sky anew once a second, as the clock's second changes: its colours, the sun, the moon, the stars that are out and each planet on its own course,
// all reckoned for that moment (the owner, 31 December 2026: "i think the stars should update once a second like the sun rather than continuously, but each second the planets be animated in their courses as
// well as rotating the stars"). In a second the heavens turn by 15 seconds of arc, less than a tenth of a pixel. (Until 0.3.48 it was drawn once a minute.)
static void light_update() {
    double D = sky_days(g->year, g->dayOfYear, g->clock, g->dstHours), moonLit;
    V3 sun = sky_local(sun_equatorial(D), D), moonDir = moon_direction(g->year, g->dayOfYear, g->clock, g->dstHours, &moonLit);
    g->sun = sun; g->moon = moonDir; g->moonLit = moonLit;
    double direct = smooth(-0.02, 0.18, sun.y), day = smooth(-0.28, 0.10, sun.y), night = 1 - smooth(-0.30, -0.06, sun.y);
    g->night = night;
    bool snow = g->world.season.snow;
    const double sunLow[3] = {1.0, 0.50, 0.22}, sunHigh[3] = {0.85, 0.80, 0.70}, moon[3] = {0.050, 0.060, 0.085};
    const double skyN[3] = {0.030, 0.038, 0.066}, skyD[3] = {0.36, 0.42, 0.52}, gndN[3] = {0.012, 0.014, 0.022}, gndD[3] = {0.22, 0.21, 0.18};
    const double fogN[3] = {0.030, 0.040, 0.070}, fogD[3] = {0.74, 0.80, 0.86};
    float* L = g->light;
    mix3(L, sunLow, sunHigh, smooth(0.0, 0.35, sun.y));
    // moonlight by the moon's phase and height; with no moon, a trace of starlight from overhead
    double moonUp = smooth(-0.02, 0.25, moonDir.y) * moonLit * moonLit, nightLight = 0.25 + 1.5 * moonUp;
    for (int i = 0; i < 3; i++) L[i] = (float)(L[i] * direct + moon[i] * night * nightLight * (snow ? 1.6 : 1.0));
    mix3(L + 3, skyN, skyD, day); mix3(L + 6, gndN, gndD, day); mix3(L + 9, fogN, fogD, day);
    if (snow) for (int i = 6; i < 9; i++) L[i] *= 1.5f;                              // light thrown back up off the snow
    double glow = (1 - smooth(0.0, 0.32, m_abs(sun.y))) * smooth(-0.30, -0.02, sun.y) * 0.25;
    L[9] += (float)((0.95 - L[9]) * glow); L[10] += (float)((0.60 - L[10]) * glow * 0.6f);
    L[12] = (float)FOG_K;
    double hour = g->clock / 3600;
    const double dusk = 1 - smooth(-0.05, 0.16, sun.y); L[13] = (float)(dusk * lamps_at(hour - 24 * m_floor(hour / 24)));      // (lamps begin to come on with the sun nine degrees up, a little before they did)
    g->hours = riverview_open(g->dayOfYear, g->clock) ? (float)dusk : 0;
    g->lightDir = direct > 0 ? normalize(V3{sun.x, m_max(sun.y, 0.04), sun.z}) : moonUp > 0.02 ? normalize(V3{moonDir.x, m_max(moonDir.y, 0.08), moonDir.z}) : V3{0, 1, 0};
    if (!g->sky.id || m_floor(D * 86400 + 1e-3) != m_floor(g->skyD * 86400 + 1e-3)) {
        if (g->sky.id) mesh_free(g->sky);
        g->sky = build_sky(sun, moonDir, D, day, night);
        g->skyD = D;
    }
}

static void sbox(MeshBuilder& mb, V3 lo, V3 hi, Col c) {
    V3 p[8];
    for (int i = 0; i < 8; i++) p[i] = {i & 1 ? hi.x : lo.x, i & 2 ? hi.y : lo.y, i & 4 ? hi.z : lo.z};
    mb.quad(p[2], p[6], p[7], p[3], c); mb.quad(p[0], p[1], p[5], p[4], scale(c, 0.6));
    mb.quad(p[1], p[3], p[7], p[5], scale(c, 0.85)); mb.quad(p[0], p[4], p[6], p[2], scale(c, 0.85));
    mb.quad(p[4], p[5], p[7], p[6], scale(c, 0.75)); mb.quad(p[0], p[2], p[3], p[1], scale(c, 0.75));
}
static void disc(MeshBuilder& mb, V3 c, double r, double facing, Col col) {
    const int S = 14; V3 n = {0, 0, facing};
    u32 v = mb.vert(c, n, col);
    for (int k = 0; k <= S; k++) { double a = 2 * PI * k / S; mb.vert(c + V3{r * m_cos(a), r * m_sin(a), 0}, n, col); }
    for (int k = 0; k < S; k++) mb.tri(v, v + 1 + (u32)k, v + 2 + (u32)k);
}
// Crossing signal, generic for the period: a mast with a crossbuck, a pair of
// flashing lamps back to back, and a gate arm. Local x runs along the arm (across
// the road), z faces the traffic. The arm and the lit lamp are separate meshes.
// Two more kinds, where CERA Bulletin 107's maps give them: flashers on a mast without a gate, and the automatic
// wigwag: a taller mast with the crossbuck at its top and a bracket arm towards the road, from whose motor case a banner
// (a red disc with a white rim, a black cross and a lamp at its centre) hangs and swings across when a train is coming.
// Generic for the kind: no drawing or photograph of a North Shore wigwag was found.
const double SIG_ARM_Y = 1.25, SIG_LAMP_Y = 2.45, SIG_LAMP_X = 0.40, SIG_ARM_LEN = 5.0;
const double WIG_PIVOT_X = 1.20, WIG_PIVOT_Y = 4.10, WIG_ROD = 1.12, WIG_SWING = 0.55, WIG_RATE = 4.7;      // the banner's pivot from the mast's foot; pivot to disc; the swing each way (radians) and its rate (radians a second)
static void build_signals() {
    Col alu = rgb(0.62, 0.63, 0.64), black = rgb(0.08, 0.08, 0.09), white = rgb(0.92, 0.92, 0.88);
    auto crossbuck = [&](MeshBuilder& mb, double y) {
        for (int k = -1; k <= 1; k += 2)
            for (int f = -1; f <= 1; f += 2) {
                V3 d = normalize(V3{1.0, k * 0.62, 0}) * 0.95, t = normalize(V3{-k * 0.62, 1.0, 0}) * 0.11, o = {0, y, f * 0.09};
                if (f > 0) mb.quad(o - d - t, o + d - t, o + d + t, o - d + t, white); else mb.quad(o + d - t, o - d - t, o - d + t, o + d + t, white);
            }
    };
    for (int gate = 1; gate >= 0; gate--) {                                       // with a gate's mechanism, and without (flashers only)
        MeshBuilder mb;
        sbox(mb, V3{-0.07, 0, -0.07}, V3{0.07, 4.2, 0.07}, alu);                    // mast
        sbox(mb, V3{-0.28, 0, -0.28}, V3{0.28, 0.35, 0.28}, rgb(0.55, 0.55, 0.52)); // footing
        if (gate) sbox(mb, V3{-0.30, 0.9, -0.42}, V3{0.22, 1.6, -0.08}, alu);       // gate mechanism
        sbox(mb, V3{-0.62, SIG_LAMP_Y - 0.04, -0.05}, V3{0.62, SIG_LAMP_Y + 0.04, 0.05}, alu);
        for (int sd = -1; sd <= 1; sd += 2)
            for (int f = -1; f <= 1; f += 2) {
                disc(mb, V3{sd * SIG_LAMP_X, SIG_LAMP_Y, f * 0.10}, 0.26, f, black);        // backgrounds
                disc(mb, V3{sd * SIG_LAMP_X, SIG_LAMP_Y, f * 0.11}, 0.11, f, rgb(0.30, 0.04, 0.03));   // dark lenses
            }
        crossbuck(mb, 3.55);
        (gate ? g->sigMast : g->sigPlain) = mb.finish();
    }
    {
        MeshBuilder mb;
        sbox(mb, V3{-0.08, 0, -0.08}, V3{0.08, 5.35, 0.08}, alu);                   // mast
        sbox(mb, V3{-0.30, 0, -0.30}, V3{0.30, 0.35, 0.30}, rgb(0.55, 0.55, 0.52)); // footing
        sbox(mb, V3{0.0, 4.30, -0.05}, V3{WIG_PIVOT_X + 0.25, 4.42, 0.05}, alu);    // bracket arm
        for (int f = -1; f <= 1; f += 2) {                                          // its brace, a flat bar up from the mast
            V3 a = {0.06, 3.55, f * 0.03}, b = {0.95, 4.30, f * 0.03}, w = {0, 0.09, 0};
            if (f > 0) mb.quad(a, b, b + w, a + w, alu); else mb.quad(b, a, a + w, b + w, alu);
        }
        sbox(mb, V3{WIG_PIVOT_X - 0.26, WIG_PIVOT_Y, -0.17}, V3{WIG_PIVOT_X + 0.26, WIG_PIVOT_Y + 0.42, 0.17}, black);      // motor case
        crossbuck(mb, 4.90);
        g->wigMast = mb.finish();
        MeshBuilder wb;                                                             // the banner: pivot at the origin, hanging down
        sbox(wb, V3{-0.03, -WIG_ROD + 0.25, -0.02}, V3{0.03, 0, 0.02}, black);
        for (int f = -1; f <= 1; f += 2) {
            disc(wb, V3{0, -WIG_ROD, f * 0.030}, 0.31, f, white);
            disc(wb, V3{0, -WIG_ROD, f * 0.034}, 0.265, f, rgb(0.62, 0.07, 0.05));
            for (int q = 0; q < 2; q++) {                                           // the black cross
                V3 d = q ? V3{0.255, 0, 0} : V3{0, 0.255, 0}, t = q ? V3{0, 0.035, 0} : V3{-0.035, 0, 0}, o = {0, -WIG_ROD, f * 0.038};
                if (f > 0) wb.quad(o - d - t, o + d - t, o + d + t, o - d + t, black); else wb.quad(o + d - t, o - d - t, o - d + t, o + d + t, black);
            }
            disc(wb, V3{0, -WIG_ROD, f * 0.042}, 0.085, f, rgb(0.30, 0.04, 0.03));  // dark lens
        }
        g->wigBanner = wb.finish();
    }
    MeshBuilder arm;                                                              // pivot at the origin, along +x
    sbox(arm, V3{-0.9, -0.09, -0.06}, V3{-0.1, 0.09, 0.06}, black);              // counterweight
    for (int k = 0; k < 10; k++) sbox(arm, V3{k * SIG_ARM_LEN / 10, -0.07, -0.025}, V3{(k + 1) * SIG_ARM_LEN / 10, 0.07, 0.025}, k & 1 ? black : white);
    g->sigArm = arm.finish();
    MeshBuilder lamp;
    for (int f = -1; f <= 1; f += 2) disc(lamp, V3{0, 0, f * 0.115}, 0.12, f, rgb(1.0, 0.16, 0.08));
    g->sigLamp = lamp.finish();
}

// ---- A platform on the ground as it is drawn (not yet published) ----
// The platforms were slabs at the rail's level with a skirt 1.6 m deep, whatever the ground did: on a bank the skirt hung
// over the slope, in a cutting the slab lay in the bank. Each is now built piece by piece (5 m) on the ground under it:
//  - a low platform (the North Shore's: a step above the rail) lies on its bench (src/world.cpp), its curb by the track
//    and its back down into the ground, a ramp at each end; where the bank is too high for the fill to be widened it is
//    a timber deck on posts with caps across, a railing along its back and across its end;
//  - in a cutting a retaining wall stands behind it, as high as the ground it holds, and returns towards the track
//    beyond the platform's ends as the bench does;
//  - a high platform (the 'L''s closed local stations: wooden, at the cars' floor) is a deck on two rows of posts down
//    to the ground, with a railing along its back, as the Rapid Transit's wooden platforms were.
// ASSUMED: every size here (posts 0.2 m square a piece apart, a deck 0.25 m deep, railings 1.05 m, walls 0.35 m thick).
static void pface(MeshBuilder& mb, V3 p0, V3 p1, V3 p2, V3 p3, V3 want, Col c) { if (dot(cross(p1 - p0, p3 - p0), want) < 0) mb.quad(p0, p3, p2, p1, c); else mb.quad(p0, p1, p2, p3, c); }
// an upright post of square section (half its side h) standing at c (already relative to the anchor), turned to r and t
static void ppost(MeshBuilder& mb, V3 c, V3 r, V3 t, double h, double y0, double y1, Col col) {
    V3 a = c - r * h - t * h, b = c + r * h - t * h, d = c + r * h + t * h, e = c - r * h + t * h, lo = {0, y0 - c.y, 0}, hi = {0, y1 - c.y, 0};
    pface(mb, a + lo, b + lo, b + hi, a + hi, t * -1.0, scale(col, 0.85)); pface(mb, b + lo, d + lo, d + hi, b + hi, r, col);
    pface(mb, d + lo, e + lo, e + hi, d + hi, t, scale(col, 0.85)); pface(mb, e + lo, a + lo, a + hi, e + hi, r * -1.0, col);
    pface(mb, a + hi, b + hi, d + hi, e + hi, V3{0, 1, 0}, col);
}
// a rail or a plank from a to b: `deep` high, seen from both sides: one face, lit on the side one sees (gfx.h, LIT_SEEN).
// (Until 0.3.15 two faces in one place, turned opposite ways, the sunlit one and the shaded one: a graphics card cannot tell
// which is nearer, and every rail of every timber platform flickered between the two from the cab. The owner, 29 December
// 2026, at Ridge, Asbury and Dodge Avenue: "z fighting. doubled models".)
static void prail(MeshBuilder& mb, V3 a, V3 b, double deep, Col col) { V3 up = {0, deep, 0}; mb.quad(a, b, b + up, a + up, col, false, true); }
// The way down from a platform that stands above the ground about it (station_way, further on): steps from its back edge
// at `s` (their middle line), HEAD_W wide; on: there are steps. Where: at the end by a street that passes under the line
// (the platform begins beyond the bridge), or where one of the scene's cinder paths to a station begins.
struct PlatSteps { bool on; double s; bool bridge; int span, end; };      // bridge: a path runs on from their foot to the street under the railway bridge `span`, round its abutment `end`
static const double HEAD_W = 1.5;
static void platform_fitted(MeshBuilder& mb, const RouteData& rd, const StationPlat& p, V3 anchor, Col c, bool snow, const PlatSteps& steps) {
    const double L = p.s1 - p.s0, sd = p.side; const int n = (int)(L / 5 + 0.999);
    const Col wood = rgb(0.40, 0.34, 0.27), postc = rgb(0.31, 0.26, 0.21), railc = rgb(0.34, 0.30, 0.25), wallc = snow ? rgb(0.70, 0.70, 0.71) : rgb(0.63, 0.62, 0.58);
    const V3 up = {0, 1, 0};
    struct J { V3 I, O, r, t; double y, gO, gI, gM, form; };
    J* j = (J*)el_alloc(sizeof(J) * (usize)(n + 1));
    for (int k = 0; k <= n; k++) {
        const double s = p.s0 + L * k / n; const Frame f = route_frame(rd, s); J& q = j[k];
        q.r = f.r; q.t = f.t; q.I = f.p + f.r * p.in; q.O = f.p + f.r * p.out; q.y = f.p.y + p.h; q.form = world_form_level(rd, s);
        const V3 b = q.O + f.r * (sd * 0.15), m = (q.I + q.O) * 0.5;
        q.gO = world_stand(rd, b.x, b.z); q.gI = world_stand(rd, q.I.x, q.I.z); q.gM = world_stand(rd, m.x, m.z);
    }
    auto at = [&](V3 w, double y) { return V3{w.x - anchor.x, y - anchor.y, w.z - anchor.z}; };
    const double DECK = 0.25, HOLD = 1.3;                     // a timber deck's depth; how far under its top a low platform's back still stands in the ground
    auto timber = [&](int k) { return p.high || j[k].y - j[k].gO > HOLD || j[k + 1].y - j[k + 1].gO > HOLD; };
    // from a to b (the world's), a post at each end unless one stands there already (postA, postB: every stretch set a post at
    // both its ends, so that two stood in one place wherever one stretch went on in the next, and at the corners of the ends)
    auto railing = [&](V3 a, double ya, V3 b, double yb, bool postA = true, bool postB = true) {
        for (int e = 0; e < 2; e++) { if (!(e ? postB : postA)) continue; const V3 q = e ? b : a; ppost(mb, at(q, e ? yb : ya), V3{1, 0, 0}, V3{0, 0, 1}, 0.05, (e ? yb : ya) - anchor.y, (e ? yb : ya) + 1.05 - anchor.y, railc); }
        prail(mb, at(a, ya + 0.95), at(b, yb + 0.95), 0.10, railc); prail(mb, at(a, ya + 0.50), at(b, yb + 0.50), 0.08, railc);
    };
    bool carried = false;                                     // the last stretch of the railing along the back ended in a post where the next begins
    for (int k = 0; k < n; k++) {
        const J &a = j[k], &b = j[k + 1]; const bool tb = timber(k);
        const Col top = tb ? (snow ? rgb(0.80, 0.81, 0.84) : (p.high ? c : wood)) : c;
        pface(mb, at(a.I, a.y), at(a.O, a.y), at(b.O, b.y), at(b.I, b.y), up, top);
        if (!tb) carried = false;
        if (!tb) {
            pface(mb, at(a.I, a.form - 0.25), at(a.I, a.y), at(b.I, b.y), at(b.I, b.form - 0.25), a.r * -sd, scale(c, 0.7));      // the curb by the track
            if (a.gO < a.y || b.gO < b.y) pface(mb, at(a.O, m_min(a.gO, a.y) - 0.3), at(a.O, a.y), at(b.O, b.y), at(b.O, m_min(b.gO, b.y) - 0.3), a.r * sd, scale(c, 0.7));      // its back, into the ground
            continue;
        }
        const Col fc = scale(p.high ? c : wood, 0.75);
        pface(mb, at(a.I, a.y - DECK), at(a.I, a.y), at(b.I, b.y), at(b.I, b.y - DECK), a.r * -sd, fc);
        pface(mb, at(a.O, a.y - DECK), at(a.O, a.y), at(b.O, b.y), at(b.O, b.y - DECK), a.r * sd, fc);
        pface(mb, at(a.I, a.y - DECK), at(a.O, a.y - DECK), at(b.O, b.y - DECK), at(b.I, b.y - DECK), up * -1.0, scale(fc, 0.6));
        for (int e = 0; e < 2; e++) {                                // its posts, at the piece's first joint and at its last where no timber piece follows
            if (e && k + 1 < n && timber(k + 1)) continue;
            const J& q = e ? b : a; const double yu = q.y - DECK - 0.22;
            const V3 pi = q.I + q.r * (sd * 0.30), po = q.O - q.r * (sd * 0.22), pm = (q.I + q.O) * 0.5;
            if (yu - q.gO > 0.15) ppost(mb, at(po, q.gO), q.r, q.t, 0.10, q.gO - 0.4 - anchor.y, yu - anchor.y, postc);
            if (yu - q.gI > 0.15) ppost(mb, at(pi, q.gI), q.r, q.t, 0.10, q.gI - 0.4 - anchor.y, yu - anchor.y, postc);
            if (!p.high && yu - q.gM > 0.6) ppost(mb, at(pm, q.gM), q.r, q.t, 0.10, q.gM - 0.4 - anchor.y, yu - anchor.y, postc);
            const V3 c0 = q.I + q.r * (sd * 0.12) - q.t * 0.11, c1 = q.O - q.r * (sd * 0.06) - q.t * 0.11, c2 = c1 + q.t * 0.22, c3 = c0 + q.t * 0.22;      // the cap across them
            pface(mb, at(c0, yu), at(c1, yu), at(c1, yu + 0.22), at(c0, yu + 0.22), q.t * -1.0, postc); pface(mb, at(c3, yu), at(c2, yu), at(c2, yu + 0.22), at(c3, yu + 0.22), q.t, postc);
            pface(mb, at(c0, yu), at(c1, yu), at(c2, yu), at(c3, yu), up * -1.0, scale(postc, 0.7));
        }
        // the railing along its back, open at the head of the steps
        const double sa = p.s0 + L * k / n, sb = p.s0 + L * (k + 1) / n, g0 = steps.s - HEAD_W / 2 - 0.1, g1 = steps.s + HEAD_W / 2 + 0.1;
        const V3 ra = a.O - a.r * (sd * 0.08), rb = b.O - b.r * (sd * 0.08);
        auto along = [&](double s) { const double u = (s - sa) / (sb - sa); return ra + (rb - ra) * u; };
        auto yAt = [&](double s) { const double u = (s - sa) / (sb - sa); return a.y + (b.y - a.y) * u; };
        if (!steps.on || g1 <= sa || g0 >= sb) { railing(ra, a.y, rb, b.y, !carried); carried = true; }
        else { if (g0 - sa > 0.4) railing(ra, a.y, along(g0), yAt(g0), !carried); carried = false; if (sb - g1 > 0.4) { railing(along(g1), yAt(g1), rb, b.y); carried = true; } }
    }
    for (int e = 0; e < 2; e++) {                                    // its ends: a ramp down to the ground, or a timber deck's end closed and railed
        const J& q = j[e ? n : 0]; const V3 out = q.t * (e ? 1.0 : -1.0);
        if (timber(e ? n - 1 : 0)) {
            pface(mb, at(q.I, q.y - DECK), at(q.O, q.y - DECK), at(q.O, q.y), at(q.I, q.y), out, scale(p.high ? c : wood, 0.6));
            railing(q.I + q.r * (sd * 0.5), q.y, q.O - q.r * (sd * 0.08), q.y, true, false);      // (the post at the back corner is the back railing's)
            { const V3 yy = {0, q.y - q.I.y, 0}; plat_end_seen(PE_FITTED, p.station, q.I + yy, q.O + V3{0, q.y - q.O.y, 0}, q.y - DECK, out, q.I + q.r * (sd * 0.5) + yy, q.O - q.r * (sd * 0.08) + yy); }      // (for the tools' audit of the platforms' ends)
            continue;
        }
        const double run = 1.8; const V3 fi = q.I + out * run, fo = q.O + out * run;
        const double yi = world_stand(rd, fi.x, fi.z) + 0.04, yo = world_stand(rd, fo.x, fo.z) + 0.04, lo = m_min(m_min(yi, yo), m_min(q.gO, q.gI)) - 0.3;
        pface(mb, at(q.I, q.y), at(q.O, q.y), at(fo, yo), at(fi, yi), up, scale(c, 0.93));
        pface(mb, at(q.I, lo), at(q.I, q.y), at(fi, yi), at(fi, lo), q.r * -sd, scale(c, 0.7)); pface(mb, at(q.O, lo), at(q.O, q.y), at(fo, yo), at(fo, lo), q.r * sd, scale(c, 0.7));
        pface(mb, at(fi, lo), at(fo, lo), at(fo, yo), at(fi, yi), out, scale(c, 0.6));
    }
    el_free(j);
    if (p.high) return;
    // the retaining wall behind it where the bench is cut into a bank: along the bench's edge, through its tapers
    struct Wp { V3 f, b; double y0, y1; bool on; }; Wp prev = {}; bool have = false;
    for (double s = p.s0 - 8; s <= p.s1 + 8.01; s += 1) {
        double edge; Wp w = {}; const Frame f = route_frame(rd, s);
        if (world_bench(rd, s, p.side, edge)) {
            w.f = f.p + f.r * (edge + sd * 0.03); w.b = f.p + f.r * (edge + sd * 0.38);
            const V3 g = f.p + f.r * (edge + sd * 0.45); const double gw = world_stand(rd, g.x, g.z), zb = world_form_level(rd, s);      // (after 0.3.0: as high as the ground one sees behind it. At Horlicks Road it stood 4 m up with nothing behind: the bank there is cut down to the street)
            w.y0 = zb - 0.3; w.y1 = gw + 0.15; w.on = gw - zb > 0.45;
            if (!w.on) w.y1 = zb;
        }
        if (have && (w.on || prev.on) && (w.y1 > w.y0 || prev.y1 > prev.y0) && w.y0 != 0 && prev.y0 != 0) {
            pface(mb, at(prev.f, prev.y0), at(w.f, w.y0), at(w.f, w.y1), at(prev.f, prev.y1), f.r * -sd, wallc);
            pface(mb, at(prev.f, prev.y1), at(w.f, w.y1), at(w.b, w.y1), at(prev.b, prev.y1), up, scale(wallc, 1.08));
        }
        prev = w; have = true;
    }
}

// ---- The way to a low platform (not yet published) ----
// Nothing led to most of them: a platform began 14 m beyond its street with bare ballast between, or stood on a bank
// with the street under a bridge beside it. Now, at each end of a low platform:
//  - a street that crosses on the level within 45 m: a beaten cinder path along the shoulder from the crossing to the
//    foot of the platform's ramp;
//  - a street that passes under the line there (the platform begins beyond the bridge): steps down the bank from the
//    platform's back edge, and a cinder path from their foot along the bank to the street;
// and where one of the scene's cinder paths to a station begins behind the platform (tools/build_scene.py lays one where
// the nearest road passes at a distance), steps down the bank to it if it lies lower.
// ASSUMED: all of it. The steps are timber, 7 1/2 in risers on 11 in treads, with a handrail each side, on posts where
// the bank falls away faster than they do.
static PlatSteps platform_steps(const World& w, const StationPlat& p) {
    const RouteData& rd = *w.route; const SceneData& sc = *w.scene; PlatSteps st = {false, 0, false, 0, 0};
    if (p.high) return st;
    for (int e = 0; e < 2; e++) {                                  // a street on the level at this end: no steps wanted for it
        const double end = e ? p.s1 : p.s0;
        for (int i = 0; i < sc.ncross; i++) { const double d = e ? sc.cross[i].s - end : end - sc.cross[i].s; if (d > 0 && d < 45) return st; }
    }
    for (int e = 0; e < 2 && !st.on; e++) {                        // a street under the line just beyond this end
        const double end = e ? p.s1 : p.s0;
        for (int k = 0; k < rd.nspans; k++) {
            const RouteSpan& sp = rd.spans[k]; if (sp.kind != SPAN_BRIDGE || sp.s1 - sp.s0 > 400) continue;
            const double d = e ? sp.s0 - end : end - sp.s1;          // (a platform keeps world_platform_clear from the bridge: further where the bridge stands on the slant)
            double walk; if (d > 0 && d < world_platform_clear(k, e ? 0 : 1) + 9 && world_street_walk(rd, k, e ? 0 : 1, 0, walk)) { st.on = true; st.bridge = true; st.s = e ? end - 1.5 : end + 1.5; st.span = k; st.end = e ? 0 : 1; }
        }
    }
    if (st.on) return st;
    const int sec = (int)(p.s0 / SECTION_LEN);                       // one of the scene's paths beginning behind the platform
    for (int q = sec - 1; q <= sec + 1; q++) {
        if (q < 0 || q >= sc.nsec) continue;
        for (int r = sc.roadSec[q]; r < sc.roadSec[q + 1]; r++) {
            const SceneRoad& road = sc.roads[r]; if (road.kind != ROAD_PATH || road.n < 2) continue;
            const float* pt = sc.rpts + road.first * 2; double ps, pl; route_locate(rd, pt[0], pt[1], ps, pl);
            if (ps < p.s0 - 3 || ps > p.s1 + 3 || pl * p.side < 3.0 || pl * p.side > m_abs(p.out) + 6) continue;      // (they begin 7 m out from our track: behind the east platform, on the west one)
            st.on = true; st.s = m_clamp(ps, p.s0 + 1.5, p.s1 - 1.5);
        }
    }
    return st;
}
// (for the tools' audit) what leads to a low platform: 0 nothing, 1 a path from a level crossing, 2 steps and a path to the street under a bridge, 3 steps to one of the scene's paths
int sim_platform_way(const World& w, const StationPlat& p) {
    if (p.high) return 0;
    for (int e = 0; e < 2; e++) for (int i = 0; i < w.scene->ncross; i++) { const double d = e ? w.scene->cross[i].s - p.s1 : p.s0 - w.scene->cross[i].s; if (d > 0 && d < 45) return 1; }
    const PlatSteps st = platform_steps(w, p);
    return st.on ? (st.bridge ? 2 : 3) : 0;
}
static void station_way(MeshBuilder& mb, const World& w, const StationPlat& p, const PlatSteps& steps, V3 anchor, bool snow) {
    const RouteData& rd = *w.route; const SceneData& sc = *w.scene; const double sd = p.side; const V3 up = {0, 1, 0};
    const Col pathc = snow ? rgb(0.78, 0.79, 0.81) : rgb(0.53, 0.50, 0.45), wood = snow ? rgb(0.74, 0.75, 0.78) : rgb(0.42, 0.36, 0.28), postc = rgb(0.31, 0.26, 0.21), railc = rgb(0.34, 0.30, 0.25);
    auto at = [&](V3 q, double y) { return V3{q.x - anchor.x, y - anchor.y, q.z - anchor.z}; };
    if (p.high) return;
    for (int e = 0; e < 2; e++) {                                  // the path along the shoulder from a level crossing
        const double end = e ? p.s1 : p.s0, dir = e ? 1 : -1;
        int best = -1; double bd = 45;
        for (int i = 0; i < sc.ncross; i++) { const double d = e ? sc.cross[i].s - end : end - sc.cross[i].s; if (d > 0 && d < bd) { bd = d; best = i; } }
        if (best < 0) continue;
        const SceneCrossing& c = sc.cross[best]; const Frame fc = route_frame(rd, c.s);
        const double ul = m_sqrt(c.ux * c.ux + c.uz * c.uz), across = ul > 1e-6 ? m_abs((c.ux * fc.r.x + c.uz * fc.r.z) / ul) : 1;
        const double reach = m_min((c.width / 2 + 0.6) / m_max(across, 0.3), 14.0);       // how far along the line the street's paving reaches from its middle
        const double a = end + dir * 1.8, b = c.s - dir * reach;
        if ((b - a) * dir < 1.0) continue;
        const int n = (int)(m_abs(b - a) / 2.5) + 1; V3 pi = {0, 0, 0}, po = {0, 0, 0}; double yi = 0, yo = 0;
        for (int k = 0; k <= n; k++) {
            const double s = a + (b - a) * k / n; const Frame f = route_frame(rd, s);
            const V3 qi = f.p + f.r * (p.in + sd * 0.05), qo = f.p + f.r * (p.in + sd * 0.80);
            const double zi = world_stand(rd, qi.x, qi.z) + 0.05, zo = world_stand(rd, qo.x, qo.z) + 0.05;
            if (k) pface(mb, at(pi, yi), at(po, yo), at(qo, zo), at(qi, zi), up, pathc);
            pi = qi; po = qo; yi = zi; yo = zo;
        }
    }
    if (!steps.on) return;
    // the steps: from the back edge at steps.s, straight out and down at 7 1/2 in 11 until they meet the ground
    const Frame f = route_frame(rd, steps.s); const V3 out = f.r * sd, head = f.p + f.r * p.out; const double deck = f.p.y + p.h;
    const double RISE = 0.19, GO = 0.28;
    int nt = 0; double footG = deck;
    for (int k = 1; k <= 60; k++) { const V3 q = head + out * (k * GO); const double g = world_stand(rd, q.x, q.z); if (deck - k * RISE <= g + 0.06) { nt = k; footG = g; break; } if (k == 60) { nt = 60; footG = g; } }
    if (deck - footG < 0.35 || nt < 2) return;
    const V3 half = f.t * (HEAD_W / 2);
    for (int k = 0; k < nt; k++) {
        const double y = deck - (k + 1) * RISE; const V3 a = head + out * (k * GO), b = head + out * ((k + 1) * GO);
        pface(mb, at(a - half, y), at(a + half, y), at(b + half, y), at(b - half, y), up, wood);                               // the tread
        pface(mb, at(a - half, y), at(a + half, y), at(a + half, y + RISE), at(a - half, y + RISE), out, scale(wood, 0.72));   // the riser
    }
    for (int e = -1; e <= 1; e += 2) {                               // a stringer and a handrail each side, posts under them
        const V3 h0 = head + f.t * (e * HEAD_W / 2), h1 = h0 + out * (nt * GO); const double y1 = deck - nt * RISE;
        mb.quad(at(h0, deck - 0.32), at(h1, y1 - 0.32), at(h1, y1), at(h0, deck), scale(wood, 0.8), false, true);      // (one face, lit on the side one sees: prail)
        prail(mb, at(h0, deck + 0.90), at(h1, y1 + 0.90), 0.09, railc);
        for (int k = 0; k <= nt; k += 6) {
            const int kk = k > nt - 3 ? nt : k; const V3 q = head + f.t * (e * HEAD_W / 2) + out * (kk * GO); const double y = deck - kk * RISE, g = world_stand(rd, q.x, q.z);
            ppost(mb, at(q, y), f.r, f.t, 0.045, y - anchor.y, y + 0.95 - anchor.y, railc);
            if (y - 0.32 - g > 0.35) ppost(mb, at(q, g), f.r, f.t, 0.09, g - 0.4 - anchor.y, y - 0.30 - anchor.y, postc);
            if (kk == nt) break;
        }
    }
    if (!steps.bridge) return;
    // and from their foot along the bank to the street under the bridge. The abutment is a wall across the whole of the
    // bank (src/world.cpp): the path keeps to the bank's side at the distance out at which the steps came down, and near
    // the wall bears out to where the wall has run down to nothing (the ground behind it no more than a step above the
    // ground before it), passes its end and goes on to the walk of the street. If the wall is nowhere that low within 24 m, the path
    // ends at the top of the bank a metre short of it.
    const double lat = p.out + sd * (nt * GO + 0.7), dir = steps.end ? -1.0 : 1.0;      // dir: the way along the line from the platform to the bridge
    auto wall = [&](double l) { return world_abutment_at(rd, steps.span, steps.end, l); };
    auto ground = [&](double s, double l) { const Frame g = route_frame(rd, s); const V3 q = g.p + g.r * l; return world_stand(rd, q.x, q.z); };
    double free_l = 0; bool round = false;
    for (double o = 0; o <= 24.0 && !round; o += 1.0) { const double l = lat + sd * o, sw = wall(l); if (ground(sw - dir * 0.8, l) - ground(sw + dir * 0.8, l) < 0.35) { free_l = l; round = true; } }
    double ps[40], pl[40]; int np = 0;
    const double a = steps.s - dir * (HEAD_W / 2 + 0.3), sw0 = wall(round ? free_l : lat);       // (from just behind the steps' foot)
    double turn = round ? sw0 - dir * (m_abs(free_l - lat) * 1.5 + 1.5) : sw0 - dir * 1.0;            // where it begins to bear out (1 out in 1.5 along)
    if (round && (turn - a) * dir < 0) turn = a;                                                      // (from the steps' foot at once, where the wall runs far out: it had gone back up the line first)
    if ((turn - a) * dir > 0.5) { const int n = (int)(m_abs(turn - a) / 2.5) + 1; for (int k = 0; k <= n && np < 30; k++) { ps[np] = a + (turn - a) * k / n; pl[np++] = lat; } }
    else { ps[np] = a; pl[np++] = lat; }
    if (round) {
        const int n = (int)(m_abs(free_l - lat) / 1.5) + 1;
        for (int k = 1; k <= n && np < 38; k++) { ps[np] = turn + (sw0 - turn) * k / n; pl[np++] = lat + (free_l - lat) * k / n; }
        double walk; ps[np] = world_street_walk(rd, steps.span, steps.end, free_l, walk) && (walk - sw0) * dir > 1.0 ? walk : sw0 + dir * 3.0; pl[np++] = free_l;
    }
    // (after 0.2.98: a point every 0.6 m and not at the corners alone, 2.5 m apart: the bank came up through it, and of State Line's path three pieces showed)
    V3 pi = {0, 0, 0}, po = {0, 0, 0}; double yi = 0, yo = 0;
    for (int k = 0; k < np; k++) {
        const int n = k ? (int)((m_abs(ps[k] - ps[k - 1]) + m_abs(pl[k] - pl[k - 1])) / 0.6) + 1 : 1;
        for (int j = 1; j <= n; j++) {
            const double u = (double)j / n, s = k ? ps[k - 1] + (ps[k] - ps[k - 1]) * u : ps[0], l = k ? pl[k - 1] + (pl[k] - pl[k - 1]) * u : pl[0]; const Frame g = route_frame(rd, s);
            const V3 qi = g.p + g.r * (l - sd * 0.6), qo = g.p + g.r * (l + sd * 0.6);
            const double zi = world_stand(rd, qi.x, qi.z) + 0.16, zo = world_stand(rd, qo.x, qo.z) + 0.16;
            if (k) pface(mb, at(pi, yi), at(po, yo), at(qo, zo), at(qi, zi), up, pathc);
            pi = qi; po = qo; yi = zi; yo = zo;
        }
    }
}

// Stations, as guesses until photographs or plans are to hand: platforms of the right
// kind in the right place, and at Dempster Street a plain station building.
static void build_stations(const World& w) {
    struct { const RouteData* r; operator const RouteData&() const { return *r; } } rd = {w.route}; const SceneData* from = w.scene;      // whose stations are being built: the line's, then those of each other line seen from it (line.h, OtherRailway)
    int whose = -1; bool listed = true; double after = -1e30, upto = 1e30;      // (-1: the line in use; else the k-th of OTHER_RAIL.of, its stations from `after` on and short of `upto`. listed: the world is told of their platforms, which the rest of what stands by the track keeps clear of)
    auto stands = [&](const SceneStation& st) { return whose < 0 || (st.s >= after && st.s < upto && other_station(whose, st)); };
    MeshBuilder mb, lights;
    bool snow = w.season.snow;
    Col conc = rgb(0.60, 0.59, 0.56), timber = rgb(0.42, 0.33, 0.24), brick = rgb(0.56, 0.38, 0.28), roof = rgb(0.24, 0.30, 0.27);
    if (snow) { roof = rgb(0.86, 0.88, 0.92); conc = rgb(0.74, 0.75, 0.77); }
    V3 anchor = route_frame(rd, 0).p;
    auto platform = [&](double s0, double s1, double lat0, double lat1, double h, Col c) {
        V3 up = {0, h, 0}, dn = {0, -1.6, 0};
        for (double s = s0; s < s1 - 0.01; s += 5) {
            Frame a = route_frame(rd, s), b = route_frame(rd, m_min(s + 5, s1));
            V3 a0 = a.p + a.r * lat0 - anchor, a1 = a.p + a.r * lat1 - anchor, b0 = b.p + b.r * lat0 - anchor, b1 = b.p + b.r * lat1 - anchor;
            mb.quad(a0 + up, a1 + up, b1 + up, b0 + up, c);
            mb.quad(a0 + dn, a0 + up, b0 + up, b0 + dn, scale(c, 0.7)); mb.quad(a1 + up, a1 + dn, b1 + dn, b1 + up, scale(c, 0.7));
        }
        for (int e = 0; e < 2; e++) {                                               // closed ends
            Frame a = route_frame(rd, e ? s1 : s0);
            V3 a0 = a.p + a.r * lat0 - anchor, a1 = a.p + a.r * lat1 - anchor;
            if (e) mb.quad(a0 + dn, a1 + dn, a1 + up, a0 + up, scale(c, 0.6)); else mb.quad(a1 + dn, a0 + dn, a0 + up, a1 + up, scale(c, 0.6));
        }
    };
    auto canopy = [&](double s0, double s1, double lat, double h) {
        for (double s = s0; s < s1 - 0.1; s += 5) {
            Frame a = route_frame(rd, s), b = route_frame(rd, m_min(s + 5, s1));
            V3 up = {0, h + 3.3, 0}, a0 = a.p + a.r * (lat - 1.7) - anchor + up, a1 = a.p + a.r * (lat + 1.7) - anchor + up, b0 = b.p + b.r * (lat - 1.7) - anchor + up, b1 = b.p + b.r * (lat + 1.7) - anchor + up;
            mb.quad(a0, a1, b1, b0, roof); { V3 lo = {0, -0.10, 0}; mb.quad(a0 + lo, b0 + lo, b1 + lo, a1 + lo, scale(roof, 0.6)); }
            V3 post = a.p + a.r * lat - anchor;
            sbox(mb, post + V3{-0.08, h, -0.08}, post + V3{0.08, h + 3.3, 0.08}, timber);
        }
    };
    // A station lamp at distance s, lat to the right of the track, over a platform h above the
    // rail: on a post in the open, or hung under a canopy. The bulb glows after dark, and a
    // pool of light lies on the platform under it (drawn only at night).
    auto lamp = [&](double sAt, double lat, double h, bool onPost) {
        Frame f = route_frame(rd, sAt);
        V3 o = f.p + f.r * lat - anchor + V3{0, h, 0};
        double top = onPost ? 3.7 : 2.75;                          // under a canopy: hung 0.45 m below its underside on a rod, well clear of it
        if (!onPost) sbox(mb, o + V3{-0.015, top + 0.08, -0.015}, o + V3{0.015, 3.2, 0.015}, rgb(0.20, 0.24, 0.22));
        if (onPost) { sbox(mb, o + V3{-0.05, 0, -0.05}, o + V3{0.05, top + 0.1, 0.05}, rgb(0.20, 0.24, 0.22)); sbox(mb, o + V3{-0.22, top + 0.1, -0.22}, o + V3{0.22, top + 0.16, 0.22}, rgb(0.20, 0.24, 0.22)); }
        sbox(mb, o + V3{-0.09, top - 0.14, -0.09}, o + V3{0.09, top + 0.08, 0.09}, rgb(0.92, 0.90, 0.80, 0));
        lamp_halo(lights, o + V3{0, top - 0.03, 0}, onPost ? 0.95 : 0.60, 0.50, HALO_SHADE);      // (under the plate on its post, or under the canopy)
        V3 c = o + V3{0, 0.05, 0}, n = {0, 1, 0};
        u32 v = lights.vert(c, n, rgb(1.0, 0.84, 0.52, 0.34));
        for (int k = 0; k <= 14; k++) { double a = 2 * PI * k / 14; lights.vert(c + f.t * (m_cos(a) * 6.5) + f.r * (m_sin(a) * 1.55), n, rgb(1.0, 0.84, 0.52, 0)); }
        for (int k = 0; k < 14; k++) lights.tri(v, v + 2 + (u32)k, v + 1 + (u32)k, true);
    };
    // An 'L' station on the four-track main line: a high-level island platform wherever two
    // tracks stand far enough apart there (between the middle pair at the local stations;
    // either side of them at Wilson and Howard), a canopy over its middle with lights under
    // it, lanterns on the open ends. Their place is from today's map; the rest is generic.
    auto tracksAt = [&](double s, double* T) {
        int n = 0; T[n++] = 0;
        for (int k = 0; k < ROUTE_TRACKS; k++) { double t = route_track(rd, s, k); if (t < TRACK_ABSENT) T[n++] = t; }
        return n;
    };
    int curSt = -1;                                              // the station being built (for the audit of the platforms' ends)
    auto islands = [&](double at, const EvPlan* plan) {      // plan: a station modelled in src/ev_stations.cpp (its canopy and stairs its own)
        double T[4]; int nt = tracksAt(at, T), built = 0;
        for (int i = 0; i + 1 < nt; i++) {
            if (T[i] - T[i + 1] < 5.4) continue;
            auto gap = [&](double s, double& a, double& b) { double U[4]; if (s < 4 || tracksAt(s, U) != nt) return 0.0; a = U[i]; b = U[i + 1]; return a - b; };
            double a, b, s0 = at, s1 = at;
            while (s0 > at - 105 && gap(s0 - 5, a, b) > 4.9) s0 -= 5;
            while (s1 < at + 105 && s1 + 5 <= (line_cta_end() > 0 ? m_min(line_cta_end(), route_length(rd)) : route_length(rd)) - 3 && gap(s1 + 5, a, b) > 4.9) s1 += 5;      // (not past the end of the track, at a terminal: the CTA's, Linden, on a line going on as the North Shore's)
            if (plan && plan->p1 > plan->p0) { s0 = m_max(s0, at + plan->p0); s1 = m_min(s1, at + plan->p1); }      // (its ends as its record has them)
            const double h = 1.15, edge = 1.55;
            // (not yet published) Not into the path of a side track that crosses between the two (a crossover beyond the
            // platform at Berwyn; at Howard the lead that leaves across its north end): each end is drawn back 5 m at a time
            // until every side track's centre line stands 1.45 m clear of it (the platform's own tracks stand 1.55 m off)
            for (int e = 0; e < 2; e++)
                for (int st = 0; st < 10 && s1 - s0 > 45; st++) {
                    double ae = 0, be = 0; const double se = e ? s1 : s0; gap(se, ae, be); const Frame E = route_frame(rd, se); bool foul = false;
                    for (int k = 0; k <= 4 && !foul; k++) { const V3 q = E.p + E.r * (be + edge + (ae - be - 2 * edge) * k / 4); foul = world_track_distance(rd, q.x, q.z, E.p.y, 3.0, 2.3, 4) < 1.45; }
                    if (!foul) break;
                    if (e) s1 -= 5; else s0 += 5;
                }
            if (s1 - s0 < 40) continue;
            built++; if (listed) { double am = 0, bm = 0; gap((s0 + s1) / 2, am, bm); world_high_platform(s0, s1, bm + edge, am - edge); }
            V3 up = {0, h, 0}, dn = {0, -0.5, 0};
            for (int e = 0; e < 2; e++) {      // (not yet published) its ends: the edge board, the framing's end, a railing across between the two tracks (plat_end, src/world.cpp)
                double ae = 0, be = 0; const double se = e ? s1 : s0; gap(se, ae, be); const Frame E = route_frame(rd, se); const double in = plan && plan->way == (e ? 1 : -1) ? 9.0 : 0.30;      // (no railing across where one comes in)
                plat_end(mb, anchor, rd, PlatEndSpec{PE_ISLAND, curSt, E.p + E.r * (be + edge) + up, E.p + E.r * (ae - edge) + up, E.t * (e ? 1.0 : -1.0), h + 0.5, h + 0.5, true, in, in, true, true, false, timber, rgb(0.22, 0.27, 0.24)});
            }
            for (double s = s0; s < s1 - 0.01; s += 5) {
                const double sn = plan && plan->p1 > plan->p0 ? m_min(s + 5, s1) : s + 5;
                double a0, b0, a1, b1; gap(s, a0, b0); gap(sn, a1, b1);
                Frame A = route_frame(rd, s), B = route_frame(rd, sn);
                V3 l0 = A.p + A.r * (b0 + edge) - anchor, r0 = A.p + A.r * (a0 - edge) - anchor, l1 = B.p + B.r * (b1 + edge) - anchor, r1 = B.p + B.r * (a1 - edge) - anchor;
                mb.quad(l0 + up, r0 + up, r1 + up, l1 + up, snow ? rgb(0.80, 0.81, 0.84) : timber);
                mb.quad(l0 + dn, l0 + up, l1 + up, l1 + dn, scale(timber, 0.7)); mb.quad(r0 + up, r0 + dn, r1 + dn, r1 + up, scale(timber, 0.7));
            }
            double c0 = s0 + (s1 - s0) * 0.22, c1 = s1 - (s1 - s0) * 0.22;                 // canopy
            if (plan) { c0 = m_max(s0, at + plan->c0); c1 = m_min(s1, at + plan->c1); }
            for (double s = c0; s < c1 - 0.1 && !(plan && plan->ownCanopy); s += 5) {
                double a0, b0, a1, b1; gap(s, a0, b0); gap(m_min(s + 5, c1), a1, b1);
                Frame A = route_frame(rd, s), B = route_frame(rd, m_min(s + 5, c1));
                double m0 = (a0 + b0) / 2, m1 = (a1 + b1) / 2, w0 = m_min((a0 - b0) / 2 - 1.3, 2.4), w1 = m_min((a1 - b1) / 2 - 1.3, 2.4);
                V3 top = {0, h + 3.3, 0}, ridge = {0, h + 2.95, 0};                         // gull-wing: lowest along the middle
                V3 l0 = A.p + A.r * (m0 - w0) - anchor + top, c0p = A.p + A.r * m0 - anchor + ridge, r0 = A.p + A.r * (m0 + w0) - anchor + top;
                V3 l1 = B.p + B.r * (m1 - w1) - anchor + top, c1p = B.p + B.r * m1 - anchor + ridge, r1 = B.p + B.r * (m1 + w1) - anchor + top;
                V3 lo = {0, -0.10, 0}; mb.quad(l0, c0p, c1p, l1, roof); mb.quad(c0p, r0, r1, c1p, roof); mb.quad(l0 + lo, l1 + lo, c1p + lo, c0p + lo, scale(roof, 0.6)); mb.quad(c0p + lo, c1p + lo, r1 + lo, r0 + lo, scale(roof, 0.6));
                V3 post = A.p + A.r * m0 - anchor;
                sbox(mb, post + V3{-0.09, h, -0.09}, post + V3{0.09, h + 2.95, 0.09}, rgb(0.22, 0.27, 0.24));
            }
            for (double s = s0 + 4; s < s1 - 2 && !(plan && plan->dark); s += 11) {        // lights: under the canopy, or lanterns in the open
                double a2, b2; gap(s, a2, b2);
                bool under = s > c0 && s < c1;
                lamp(s, (a2 + b2) / 2 + (under ? 0.9 : 0), h, !under);
            }
            if (plan && plan->ownStairs) continue;
            double a2, b2; gap(at, a2, b2);                                                 // the stairs down to the street, in a wooden enclosure
            Frame F = route_frame(rd, at);
            V3 o = F.p + F.r * ((a2 + b2) / 2) - anchor + V3{0, h, 0};
            V3 x = F.r * 0.9, z = F.t * 3.0, y = {0, 2.3, 0};
            Col board = rgb(0.38, 0.40, 0.34);
            mb.quad(o - x - z, o - x + z, o - x + z + y, o - x - z + y, board); mb.quad(o + x + z, o + x - z, o + x - z + y, o + x + z + y, board);
            mb.quad(o + x - z, o - x - z, o - x - z + y, o + x - z + y, scale(board, 0.9)); mb.quad(o - x - z + y, o - x + z + y, o + x + z + y, o + x - z + y, roof);
        }
        return built;
    };
    // A Loop station: a high-level side platform outside the track (side +1 right, -1 left of
    // the way s grows), a canopy over its middle with lights under it, lanterns at the ends.
    // On the southbound line round the Loop where alt is set. Place from the 1949 timetable's
    // station list; the structure is generic.
    auto sidePlatform = [&](double at, double side, bool alt, bool leftmost = false, double out = 0, const EvPlan* plan = nullptr) {      // out: further out by this much (the platform of an outer track); plan: a station modelled in src/ev_stations.cpp
        // (leftmost: measured from the leftmost track, for the platform on the far side of a two-track station)
        auto fr = [&](double s) { Frame f; if (alt && route_alt_frame(rd, s, f)) return f; f = route_frame(rd, s); if (leftmost) f.p = f.p + f.r * route_left(rd, s); return f; };
        const double h = 1.15, e0 = 1.55 + out, e1 = 4.7 + out, half = 50;
        const bool set = plan && plan->p1 > plan->p0; const double pa = set ? at + plan->p0 : at - half, pb = set ? at + plan->p1 : at + half;      // (its ends as its record has them)
        if (!alt && listed) { const double base = leftmost ? route_left(rd, at) : 0; world_high_platform(pa, pb, side > 0 ? base + e0 : base - e1, side > 0 ? base + e1 : base - e0); }
        V3 up = {0, h, 0}, dn = {0, -0.5, 0}, top = {0, h + 3.2, 0};
        // A street that crosses on the level within a stand-in's length (Isabella Street, Evanston): its roadway and its walks stay free. The platform is parted there, and the house stands beyond the street, on the side
        // that is nearer to its place, the outbound one where neither is (at Isabella Street "atop of the south end of the southbound platform near the street", chicago-l.org: north of it). ASSUMED at any other.
        double free0 = 1e18, free1 = -1e18, houseAt = at; const double HOUSE_HALF = 7.0;
        if (!plan) for (int i = 0; i < from->ncross; i++) {
            const SceneCrossing& c = from->cross[i]; if (m_abs(c.s - at) > half + 25) continue;
            V3 way; const double cs = world_crossing_place(c, way); const Frame fc = route_frame(rd, cs); const double hl = (c.width / 2 + 2.45 + 0.6) / m_max(m_abs(dot(way, fc.r)), 0.3);      // (the walks go 2.45 m out beyond the roadway: world.cpp, X_WALKS)
            if (cs + hl < pa || cs - hl > pb) continue;
            free0 = m_min(free0, cs - hl); free1 = m_max(free1, cs + hl);
        }
        if (at + HOUSE_HALF + 0.6 > free0 && at - HOUSE_HALF - 0.6 < free1) houseAt = at - free0 < free1 - at - 0.5 ? free0 - HOUSE_HALF - 0.6 : free1 + HOUSE_HALF + 0.6;
        auto taken = [&](double s, double sn) { return sn > free0 && s < free1; };
        for (double s = pa; s < pb - 0.01; s += 4) {
            const double sn = set ? m_min(s + 4, pb) : s + 4; const int bay = (int)((set ? s - pa : s - at + half) / 4);
            if (taken(s, sn)) continue;
            for (int e = 0; e < 2; e++) if (e ? taken(sn, sn + 4) && sn < pb - 0.01 : taken(s - 4, s) && s > pa + 0.01) {      // (its ends at the street: as at its two ends, below)
                const Frame E = fr(e ? sn : s); plat_end(mb, anchor, rd, PlatEndSpec{PE_SIDE, curSt, E.p + E.r * (side * e0) + up, E.p + E.r * (side * e1) + up, E.t * (e ? 1.0 : -1.0), h + 0.5, h + 0.5, true, 0.30, 0.0, true, e != 0, false, timber, rgb(0.22, 0.27, 0.24)});
            }
            Frame A = fr(s), B = fr(sn);
            V3 i0 = A.p + A.r * (side * e0) - anchor, o0 = A.p + A.r * (side * e1) - anchor, i1 = B.p + B.r * (side * e0) - anchor, o1 = B.p + B.r * (side * e1) - anchor;
            Col deck = snow ? rgb(0.80, 0.81, 0.84) : timber, face = scale(timber, 0.7);
            if (side > 0) mb.quad(i0 + up, o0 + up, o1 + up, i1 + up, deck); else mb.quad(o0 + up, i0 + up, i1 + up, o1 + up, deck);
            if (side > 0) mb.quad(i0 + dn, i0 + up, i1 + up, i1 + dn, face); else mb.quad(i1 + dn, i1 + up, i0 + up, i0 + dn, face);
            if (side < 0) mb.quad(o0 + dn, o0 + up, o1 + up, o1 + dn, face); else mb.quad(o1 + dn, o1 + up, o0 + up, o0 + dn, face);
            sbox(mb, o0 + up + V3{-0.05, 0, -0.05}, o0 + up + V3{0.05, 1.05, 0.05}, rgb(0.22, 0.27, 0.24));        // railing posts along the back
            mb.quad(o0 + up + V3{0, 0.95, 0}, o1 + up + V3{0, 0.95, 0}, o1 + up + V3{0, 1.05, 0}, o0 + up + V3{0, 1.05, 0}, rgb(0.22, 0.27, 0.24));
            bool under = set ? s > at + plan->c0 && sn < at + plan->c1 : s > at - half * 0.6 && s < at + half * 0.6 - 4;
            if (under && !(set && plan->ownCanopy)) {
                V3 a0 = A.p + A.r * (side * (e0 - 0.2)) - anchor + top, a1 = o0 + top + A.r * (side * 0.3), b0 = B.p + B.r * (side * (e0 - 0.2)) - anchor + top, b1 = o1 + top + B.r * (side * 0.3);
                if (side > 0) mb.quad(a0, a1, b1, b0, roof); else mb.quad(a1, a0, b0, b1, roof);
                V3 lo = {0, -0.10, 0}; if (side > 0) mb.quad(a1 + lo, a0 + lo, b0 + lo, b1 + lo, scale(roof, 0.6)); else mb.quad(a0 + lo, a1 + lo, b1 + lo, b0 + lo, scale(roof, 0.6));
                if (bay % 2 == 0) sbox(mb, o0 + V3{-0.08, h, -0.08}, o0 + V3{0.08, h + 3.2, 0.08}, rgb(0.22, 0.27, 0.24));
            }
            if (bay % 3 == 1 && !(plan && plan->dark)) {                                                           // a lamp: hung under the canopy, or a lantern on a post
                V3 o = (i0 + o0) * 0.5 + up; double tp = under ? 2.65 : 3.6;       // (under the canopy: on a rod, clear of its underside)
                if (under) sbox(mb, o + V3{-0.015, tp + 0.08, -0.015}, o + V3{0.015, 3.1, 0.015}, rgb(0.20, 0.24, 0.22));
                if (!under) sbox(mb, o + V3{-0.05, 0, -0.05}, o + V3{0.05, tp + 0.1, 0.05}, rgb(0.20, 0.24, 0.22));
                sbox(mb, o + V3{-0.09, tp - 0.14, -0.09}, o + V3{0.09, tp + 0.08, 0.09}, rgb(0.92, 0.90, 0.80, 0));
                lamp_halo(lights, o + V3{0, tp - 0.03, 0}, under ? 0.60 : 0.95, 0.50, under ? HALO_SHADE : HALO_BARE);      // (the canopy over it; a lantern on a post has nothing over it)
                V3 c = o + V3{0, 0.05, 0}, n = {0, 1, 0};
                u32 v = lights.vert(c, n, rgb(1.0, 0.84, 0.52, 0.34));
                for (int k = 0; k <= 14; k++) { double a = 2 * PI * k / 14; lights.vert(c + A.t * (m_cos(a) * 6.5) + A.r * (m_sin(a) * 1.55), n, rgb(1.0, 0.84, 0.52, 0)); }
                for (int k = 0; k < 14; k++) lights.tri(v, v + 2 + (u32)k, v + 1 + (u32)k, true);
            }
        }
        for (int e = 0; e < 2; e++) {      // (not yet published) its ends, which stood open: the edge board, the framing's end, a railing across from 0.3 m in from the track's edge to the railing along the back, whose post stands at the first corner (plat_end, src/world.cpp)
            const Frame E = fr(e ? pb : pa);
            plat_end(mb, anchor, rd, PlatEndSpec{PE_SIDE, curSt, E.p + E.r * (side * e0) + up, E.p + E.r * (side * e1) + up, E.t * (e ? 1.0 : -1.0), h + 0.5, h + 0.5, true, 0.30, 0.0, true, e != 0, false, timber, rgb(0.22, 0.27, 0.24)});
        }
        if (plan && plan->ownHouse) return;
        // The station house and the stairs, after photographs of the Loop and North Side stations
        // (chicago-l.org): a sheet-metal house at platform level behind the middle of the platform,
        // five window bays between pilasters under a low hipped roof, standing out over the walk on
        // posts; and a covered stair down to the street at each end of it. Dark green and cream, as
        // the CTA painted in the 1950s. Sizes scaled from photographs: about 14 x 4.5 x 4.5 m.
        {
            const Col greenc = rgb(0.17, 0.24, 0.19), cream = rgb(0.74, 0.71, 0.60), glassc = rgb(0.10, 0.12, 0.13), roofd = rgb(0.20, 0.20, 0.19);
            Frame F = fr(houseAt);
            V3 X = F.r * side, Z = F.t, Y = {0, 1, 0}, o = F.p - anchor;
            auto P = [&](double a2, double b2, double c2) { return o + X * a2 + Y * b2 + Z * c2; };
            auto face = [&](V3 p0, V3 p1, V3 p2, V3 p3, V3 want, Col c2) { V3 n = cross(p1 - p0, p3 - p0); if (dot(n, want) < 0) mb.quad(p0, p3, p2, p1, c2); else mb.quad(p0, p1, p2, p3, c2); };
            const double x0 = e1, x1 = e1 + 4.5, hz = HOUSE_HALF, y0 = h, y1 = h + 3.3;
            face(P(x1, y0, -hz), P(x1, y0, hz), P(x1, y1, hz), P(x1, y1, -hz), X, greenc);                   // back wall
            face(P(x0, y0, -hz), P(x0, y0, hz), P(x0, y1, hz), P(x0, y1, -hz), X * -1.0, cream);              // the wall on the platform
            face(P(x0, y0, -hz), P(x1, y0, -hz), P(x1, y1, -hz), P(x0, y1, -hz), Z * -1.0, greenc); face(P(x0, y0, hz), P(x1, y0, hz), P(x1, y1, hz), P(x0, y1, hz), Z, greenc);
            face(P(x0, y0 - 0.25, -hz), P(x1, y0 - 0.25, -hz), P(x1, y0 - 0.25, hz), P(x0, y0 - 0.25, hz), Y * -1.0, scale(greenc, 0.6));      // its floor, seen from the street
            for (int k = 0; k < 5; k++) {                                                                      // five bays
                double zc = -hz + 1.4 + k * 2.8;
                face(P(x1 + 0.03, y0 + 0.95, zc - 0.5), P(x1 + 0.03, y0 + 0.95, zc + 0.5), P(x1 + 0.03, y0 + 2.75, zc + 0.5), P(x1 + 0.03, y0 + 2.75, zc - 0.5), X, glassc);
                if (k != 2) face(P(x0 - 0.03, y0 + 0.95, zc - 0.5), P(x0 - 0.03, y0 + 0.95, zc + 0.5), P(x0 - 0.03, y0 + 2.75, zc + 0.5), P(x0 - 0.03, y0 + 2.75, zc - 0.5), X * -1.0, glassc);
                else face(P(x0 - 0.03, y0, zc - 0.6), P(x0 - 0.03, y0, zc + 0.6), P(x0 - 0.03, y0 + 2.3, zc + 0.6), P(x0 - 0.03, y0 + 2.3, zc - 0.6), X * -1.0, rgb(0.14, 0.11, 0.09));        // the doorway
            }
            for (int k = 0; k <= 5; k++) { double zp = -hz + k * 2.8; face(P(x1 + 0.05, y0, zp - 0.17), P(x1 + 0.05, y0, zp + 0.17), P(x1 + 0.05, y1, zp + 0.17), P(x1 + 0.05, y1, zp - 0.17), X, cream); }      // pilasters
            face(P(x1 + 0.35, y1, -hz - 0.35), P(x1 + 0.35, y1, hz + 0.35), P(x1 + 0.35, y1 + 0.3, hz + 0.35), P(x1 + 0.35, y1 + 0.3, -hz - 0.35), X, cream);                                               // cornice
            double xm = (x0 + x1) / 2, top = y1 + 1.2;                                                         // low hipped roof
            face(P(x0 - 0.35, y1 + 0.3, -hz - 0.35), P(x0 - 0.35, y1 + 0.3, hz + 0.35), P(xm, top, hz - 2.0), P(xm, top, -hz + 2.0), Y, roofd);
            face(P(x1 + 0.35, y1 + 0.3, -hz - 0.35), P(x1 + 0.35, y1 + 0.3, hz + 0.35), P(xm, top, hz - 2.0), P(xm, top, -hz + 2.0), Y, scale(roofd, 0.9));
            mb.tri(mb.vert(P(x0 - 0.35, y1 + 0.3, -hz - 0.35), Z * -1.0, scale(roofd, 0.8)), mb.vert(P(x1 + 0.35, y1 + 0.3, -hz - 0.35), Z * -1.0, scale(roofd, 0.8)), mb.vert(P(xm, top, -hz + 2.0), Z * -1.0, scale(roofd, 0.8)));
            mb.tri(mb.vert(P(x0 - 0.35, y1 + 0.3, hz + 0.35), Z, scale(roofd, 0.8)), mb.vert(P(x1 + 0.35, y1 + 0.3, hz + 0.35), Z, scale(roofd, 0.8)), mb.vert(P(xm, top, hz - 2.0), Z, scale(roofd, 0.8)));
            // the street below, the posts the house stands on, and the two stairs
            V3 gp = F.p + F.r * (side * (x1 - 0.3)); double gy = world_ground(*w.route, gp.x, gp.z) - F.p.y;      // street level, relative to the rail
            if (gy < -3.0) {
                for (int e = -1; e <= 1; e += 2) sbox(mb, P(x1 - 0.45, gy, e * (hz - 0.3) - 0.15) , P(x1 - 0.15, y0 - 0.25, e * (hz - 0.3) + 0.15), greenc);
                for (int e = -1; e <= 1; e += 2) {
                    double za = e * (hz + 0.3), zb = e * (hz + 0.3 + (y0 - gy) * 1.55);                        // 7 in risers on 11 in treads
                    V3 a0 = P(x0 + 1.2, y0, za), a1 = P(x0 + 2.5, y0, za), b0 = P(x0 + 1.2, gy, zb), b1 = P(x0 + 2.5, gy, zb);
                    face(a0, a1, b1, b0, Y, timber);
                    V3 up2 = {0, 1.0, 0}, rf = {0, 2.5, 0};
                    face(a0, b0, b0 + up2, a0 + up2, X * -1.0, greenc); face(a1, b1, b1 + up2, a1 + up2, X, greenc);      // solid balustrades
                    face(a0 + rf, a1 + rf, b1 + rf, b0 + rf, Y, roofd);                                                    // and a roof over the flight
                    for (int q = 0; q < 2; q++) { V3 c0 = q ? b0 : a0, c1 = q ? b1 : a1; sbox(mb, c0 - V3{0.05, 0, 0.05}, c0 + V3{0.05, 2.5, 0.05}, greenc); sbox(mb, c1 - V3{0.05, 0, 0.05}, c1 + V3{0.05, 2.5, 0.05}, greenc); }
                }
            }
        }
    };
    auto elevated = [&]() {
    const RouteData* by = whose < 0 ? nullptr : rd.r;
    for (int i = 0; i < from->nstations; i++) {
        const SceneStation& st = from->stations[i]; if (!stands(st)) continue;
        EvPlan plan; const int ev = ev_station(st.name, st.s, by); const bool own = ev >= 0 && ev_plan(ev, st.s, plan, by);      // a station modelled in src/ev_stations.cpp: the Evanston line's, the Ravenswood's
        curSt = whose < 0 ? i : -1;
        if (st.kind == STATION_ALT_STOP) {
            // The southbound Loop line is the Outer track: its platform outside it; and the Inner Loop's platform outside the
            // track beside it (a side track, 3.95 m off in Wells Street and 4.0 m in Van Buren Street: found here by its
            // points), where the Lake Street and Metropolitan trains call, and the Ravenswood's in the hours they ran round
            // the Inner Loop. Each Loop station had both, each with its own house and agent (chicago-l.org, the Loop).
            sidePlatform(st.s, -1, true);
            Frame fa; double out = 0, best = 1e9;
            if (route_alt_frame(rd, st.s, fa)) for (int k = 0; k < NBRANCH_RAILS; k++) {
                if (!rail_here(k)) continue;
                const SceneRail& q = BRANCH_RAILS[k]; const double dx = q.x - fa.p.x, dz = q.z - fa.p.z;
                if (dx * dx + dz * dz > 100) continue;
                const double along = m_abs(dx * fa.t.x + dz * fa.t.z), lat = dx * fa.r.x + dz * fa.r.z;
                if (lat > 3.0 && lat < 5.5 && along < best) { best = along; out = lat; }
            }
            if (out > 0) sidePlatform(st.s, 1, true, false, out);
        }
        else if ((st.kind == STATION_L || st.kind == STATION_L_STOP || st.kind == STATION_CLOSED) && ((st.s > ROOSEVELT_POCKET[3] && st.s < ROOSEVELT_POCKET[4] + 60) || (own && plan.side) || !islands(st.s, own ? &plan : nullptr))) {      // (Roosevelt Road: side platforms, its centre track between the running tracks)
            double out = st.s > OUTER_PAIR[0] && st.s < OUTER_PAIR[1] ? OUTER_PAIR[2] : 0;      // between Chicago Avenue and Armitage the platforms stand on the outer (local) tracks
            sidePlatform(st.s, 1, false, false, out, own ? &plan : nullptr); sidePlatform(st.s, -1, false, true, out, own ? &plan : nullptr);
        }      // two tracks: a platform outside each
    }
    };
    // (not yet published) Low platforms beside the track, and what stands at them: further on
    auto wayside = [&](const World& w) {
    // (not yet published) The platforms beside the track are world.cpp's list (each clear of the bridges, on the ground as
    // it is drawn: platform_fitted, above); a station's lamps and shelter stand only where its platforms are
    const StationPlat* PL = nullptr; const int NPL = world_platforms(&PL);
    auto platsOf = [&](int station, Col c) {
        for (int k = 0; k < NPL; k++) if (PL[k].station == station) world_stand_ready(w, PL[k].s0 - 60, PL[k].s1 + 60);      // (the ground as its sections will draw it, for all that stands about the station)
        for (int k = 0; k < NPL; k++) if (PL[k].station == station) { const PlatSteps steps = platform_steps(w, PL[k]); platform_fitted(mb, rd, PL[k], anchor, c, snow, steps); station_way(mb, w, PL[k], steps, anchor, snow); }
    };
    auto extentOf = [&](int station, double& a, double& b) { for (int k = 0; k < NPL; k++) if (PL[k].station == station) { a = PL[k].s0; b = PL[k].s1; return true; } return false; };
    // ---- A station as the period air photographs have it (29 December 2026; data/stations_1950.json, src/scene.h) ----
    // Its platforms are world.cpp's, each from where to where the photograph has it. Here what stands at them:
    //  - a canopy on posts over the platform where the record gives one (Dempster Street's, on from the house);
    //  - a shelter where it gives one: an open-fronted timber shed behind the platform's back edge, a bench in it. Its form is
    //    ASSUMED (the photographs show a roof some 4 m by 3 m and no more); ASSUMED too that it stood behind the platform, not on it;
    //  - lamps along each platform as it lies: one to about every 26 m, one at least;
    //  - the station house at its own place, on its own side, as long and as deep as the roof on the photograph: the stand-in
    //    house's form, brick or stucco as its kind's. Where the photograph has none made out, the stand-in beside the platform on
    //    the side the record names (ASSUMED, as at the other stations). A halt has no house;
    //  - a lot of cars where the record gives one (tools/stations_1950.py gives the stand-in lot too, beside a recorded house), else
    //    the stand-in lot beyond the stand-in house; none nearer the tracks than 9 m, as every station's.
    // A wall of the house may stand as near as half a metre inside the platform's back edge (the platform runs up to it), no nearer.
    const SceneData& scr = *w.scene;
    auto platOn = [&](int station, int side, double& a, double& b) { for (int k = 0; k < NPL; k++) if (PL[k].station == station && PL[k].side == side) { a = PL[k].s0; b = PL[k].s1; return true; } return false; };
    // the building: walls and a hipped roof with broad eaves (the stand-in house's, below, at any size). fh: the track's frame at
    // its middle; latC: its middle, metres right of our track; hx, hz: half its depth and half its length, or, where it stands
    // across (its long side square to the tracks), half its length along the track and half its depth
    auto house_at = [&](const Frame& fh, double latC, double hx, double hz, bool across, Col wallc, Col roofc) {
        const double hs = latC < 0 ? -1.0 : 1.0, wallH = m_max(hx, hz) >= 12.5 ? 3.9 : 2.9;      // (a long building's walls higher)
        const V3 oh = fh.p + fh.r * latC; V3 o = oh - anchor;
        V3 X = across ? fh.t : fh.r * hs, Z = across ? fh.r * -1.0 : fh.t * hs, Yv = {0, 1, 0};
        auto P = [&](double a, double b, double c2) { return o + X * a + Yv * b + Z * c2; };
        double g0 = 1e9, g1 = -1e9;
        for (int ca = -1; ca <= 1; ca++) for (int cb = -1; cb <= 1; cb++) { const V3 q = oh + X * (ca * hx) + Z * (cb * hz); const double gq = world_stand(rd, q.x, q.z) - fh.p.y; g0 = m_min(g0, gq); g1 = m_max(g1, gq); }
        if (g1 > 0.25) { o.y += g1 - 0.15; g0 -= g1 - 0.15; }
        const double yb = m_min(-0.4, g0 - 0.3);
        mb.quad(P(-hx, yb, -hz), P(hx, yb, -hz), P(hx, wallH, -hz), P(-hx, wallH, -hz), scale(wallc, 0.9)); mb.quad(P(hx, yb, hz), P(-hx, yb, hz), P(-hx, wallH, hz), P(hx, wallH, hz), scale(wallc, 0.9));
        mb.quad(P(-hx, yb, hz), P(-hx, yb, -hz), P(-hx, wallH, -hz), P(-hx, wallH, hz), wallc); mb.quad(P(hx, yb, -hz), P(hx, yb, hz), P(hx, wallH, hz), P(hx, wallH, -hz), wallc);
        const double ex = hx + 0.9, ez = hz + 0.9, rz = m_max(hz - hx * 0.8, 0.0), top = wallH + m_min(hx * 0.55, 3.6);      // (a deep house's roof no steeper for its depth than 3.6 m of rise)
        mb.quad(P(-ex, wallH - 0.1, ez), P(-ex, wallH - 0.1, -ez), P(0, top, -rz), P(0, top, rz), roofc); mb.quad(P(ex, wallH - 0.1, -ez), P(ex, wallH - 0.1, ez), P(0, top, rz), P(0, top, -rz), scale(roofc, 0.9));
        mb.tri(mb.vert(P(-ex, wallH - 0.1, -ez), Z * -1.0, scale(roofc, 0.8)), mb.vert(P(ex, wallH - 0.1, -ez), Z * -1.0, scale(roofc, 0.8)), mb.vert(P(0, top, -rz), Z * -1.0, scale(roofc, 0.8)));
        mb.tri(mb.vert(P(ex, wallH - 0.1, ez), Z, scale(roofc, 0.8)), mb.vert(P(-ex, wallH - 0.1, ez), Z, scale(roofc, 0.8)), mb.vert(P(0, top, rz), Z, scale(roofc, 0.8)));
        for (double wz = -hz + 1.4; wz < hz - 1.0; wz += 2.2) mb.quad(P(-hx - 0.04, 0.9, wz + 0.5), P(-hx - 0.04, 0.9, wz - 0.5), P(-hx - 0.04, 2.2, wz - 0.5), P(-hx - 0.04, 2.2, wz + 0.5), rgb(0.20, 0.24, 0.27));
    };
    // a lot of cars beside a station: not where the line curves round in front of it, nor over a side track, nor in a crop
    // (seen: it is on the photograph, whatever the fields' table has there; second: only its other row of cars, along the opposite edge of the paving that is there. Until 0.3.45
    // Dempster Street's large lot was paved twice at one height, and flickered: the owner, 31 December 2026)
    auto station_lot = [&](double sAt, double latC, double hl, double hw, int ncars, int seed, bool seen, bool second = false) {
        const Frame fl = route_frame(rd, sAt); const V3 c = fl.p + fl.r * latC; const double way = second ? -1 : 1;
        SceneLot lot = {(float)c.x, (float)c.z, (float)(fl.t.x * way), (float)(fl.t.z * way), (float)hl, (float)hw, (unsigned char)ncars, (unsigned char)seed, 0};
        bool clear = true;
        for (int ca = -1; ca <= 1; ca++) for (int cb = -1; cb <= 1; cb += 2) {
            V3 q = c + fl.t * (ca * hl) + fl.r * (cb * hw); double qs, ql;
            route_locate(rd, q.x, q.z, qs, ql);
            if (ql < 9 && ql > -(TRACK_SPACING + 9)) clear = false;
        }
        if (clear && world_side_track_in(c.x, c.z, fl.t.x, fl.t.z, hl + 2.5, hw + 2.5)) clear = false;
        for (int ca = -1; ca <= 1 && clear && !seen; ca++) for (int cb = -1; cb <= 1; cb++) {
            const V3 q = c + fl.t * (ca * hl) + fl.r * (cb * hw); const int fd = field_at(q.x, q.z), crop = fd ? field_crop(fd) : CROP_PASTURE;
            if (crop == CROP_CORN || crop == CROP_OATS || crop == CROP_HAY || crop == CROP_VEG || crop == CROP_WOODS) clear = false;
        }
        if (clear) lot_emit(mb, w, lot, anchor, !second);
        return clear;
    };
    // the shelter: from s0 to s1 behind the back edge of the platform on `side`, whose top is h over the rail and whose back edge is `out` from its track
    auto shelter = [&](double s0, double s1, int side, double out, double h) {
        const double sd = side, deep = 2.3, front = 2.35, back = 2.05, lat0 = side > 0 ? out + 0.05 : -TRACK_SPACING - out - 0.05;
        const Frame fa = route_frame(rd, s0), fb = route_frame(rd, s1); const double y0 = (fa.p.y + fb.p.y) / 2 + h;
        const Col board = snow ? rgb(0.44, 0.46, 0.42) : rgb(0.36, 0.40, 0.33), in = scale(board, 0.72), floorc = rgb(0.40, 0.34, 0.27);
        auto Q = [&](int e, double l, double y) { const Frame& f = e ? fb : fa; const V3 q = f.p + f.r * (lat0 + sd * l); return V3{q.x - anchor.x, y0 + y - anchor.y, q.z - anchor.z}; };
        double low = 1e9;
        for (int e = 0; e < 2; e++) for (int c = 0; c < 2; c++) { const Frame& f = e ? fb : fa; const V3 q = f.p + f.r * (lat0 + sd * deep * c); low = m_min(low, world_stand(rd, q.x, q.z) - y0); }
        const double yb = m_min(-0.3, low - 0.3);
        const V3 outw = fa.r * sd, along = fa.t; const double th = 0.07;                                                // (its boards have thickness: the two faces of a wall do not lie in one plane)
        auto Qi = [&](int e, double l, double y) { return Q(e, l, y) + along * (e ? -th : th); };
        pface(mb, Q(0, deep, yb), Q(1, deep, yb), Q(1, deep, back), Q(0, deep, back), outw, board);                           // the back wall, outside and in
        pface(mb, Qi(1, deep - th, 0), Qi(0, deep - th, 0), Qi(0, deep - th, back), Qi(1, deep - th, back), outw * -1.0, in);
        for (int e = 0; e < 2; e++) {                                                                                       // the end walls, and their edges towards the platform
            const V3 n = along * (e ? 1.0 : -1.0);
            pface(mb, Q(e, 0, yb), Q(e, deep, yb), Q(e, deep, back), Q(e, 0, front), n, scale(board, 0.9));
            pface(mb, Qi(e, deep - th, 0), Qi(e, 0, 0), Qi(e, 0, front), Qi(e, deep - th, back), n * -1.0, in);
            pface(mb, Q(e, 0, yb), Qi(e, 0, yb), Qi(e, 0, front), Q(e, 0, front), outw * -1.0, scale(board, 0.8));
        }
        pface(mb, Q(0, 0, yb), Q(1, 0, yb), Q(1, 0, 0), Q(0, 0, 0), outw * -1.0, scale(board, 0.8));                         // its sill towards the platform, under the floor
        pface(mb, Q(0, 0, 0.02), Q(0, deep, 0.02), Q(1, deep, 0.02), Q(1, 0, 0.02), V3{0, 1, 0}, floorc);                     // the floor
        pface(mb, Q(0, -0.35, front + 0.14), Q(0, deep + 0.2, back + 0.04), Q(1, deep + 0.2, back + 0.04), Q(1, -0.35, front + 0.14), V3{0, 1, 0}, roof);      // the roof, falling to the back, its underside and its edge over the platform
        pface(mb, Q(1, -0.35, front + 0.04), Q(1, deep + 0.2, back - 0.06), Q(0, deep + 0.2, back - 0.06), Q(0, -0.35, front + 0.04), V3{0, -1, 0}, scale(roof, 0.6));
        pface(mb, Q(0, -0.35, front + 0.04), Q(0, -0.35, front + 0.14), Q(1, -0.35, front + 0.14), Q(1, -0.35, front + 0.04), outw * -1.0, scale(roof, 0.8));
        pface(mb, Q(0, deep + 0.2, back - 0.06), Q(0, deep + 0.2, back + 0.04), Q(1, deep + 0.2, back + 0.04), Q(1, deep + 0.2, back - 0.06), outw, scale(roof, 0.8));
        for (int e = 0; e < 2; e++) pface(mb, Q(e, -0.35, front + 0.04), Q(e, deep + 0.2, back - 0.06), Q(e, deep + 0.2, back + 0.04), Q(e, -0.35, front + 0.14), along * (e ? 1.0 : -1.0), scale(roof, 0.7));
        pface(mb, Qi(0, deep - 0.55, 0.45), Qi(0, deep - th, 0.45), Qi(1, deep - th, 0.45), Qi(1, deep - 0.55, 0.45), V3{0, 1, 0}, floorc);      // the bench along the back
        pface(mb, Qi(0, deep - 0.55, 0.02), Qi(1, deep - 0.55, 0.02), Qi(1, deep - 0.55, 0.45), Qi(0, deep - 0.55, 0.45), outw * -1.0, scale(floorc, 0.8));
    };
    auto recorded = [&](int i) {
        const SceneStation& st = scr.stations[i]; const bool halt = st.kind == STATION_HALT, principal = st.kind == STATION_MAIN, spanish = st.kind == STATION_LOCAL;
        const double h = 0.22, out = principal ? 5.5 : halt ? 4.6 : 5.0, lampLat = principal ? 4.6 : halt ? 4.0 : 4.3;
        const int hside = st.side ? st.side : 1;
        platsOf(i, conc);
        double ca = 0, cb = 0, pa = 0, pb = 0; bool can = false, own = false;      // own: its house is a model of its own with its own canopy (data/kit: Dempster Street)
        if (st.house.b > st.house.a) { const Frame fo = route_frame(rd, (st.house.a + st.house.b) / 2); own = skyline_kit_station_near(fo.p.x, fo.p.z, 60); }
        if (!own && st.canopy.b > st.canopy.a && platOn(i, hside, pa, pb)) {
            ca = m_max(st.canopy.a, pa + 1); cb = m_min(st.canopy.b, pb - 1);
            if (cb - ca > 4) { canopy(ca, cb, hside > 0 ? 3.7 : -TRACK_SPACING - 3.7, h); can = true; }
        }
        double sa = 0, sb = 0; bool shel = false;
        if (st.shelter.b > st.shelter.a && st.shelterSide && platOn(i, st.shelterSide, pa, pb) && pb - pa > 5) {
            const double len = m_clamp(st.shelter.b - st.shelter.a, 3.0, m_min(9.0, pb - pa - 1)), mid = m_clamp((st.shelter.a + st.shelter.b) / 2, pa + 0.5 + len / 2, pb - 0.5 - len / 2);
            sa = mid - len / 2; sb = mid + len / 2; shel = true;
            shelter(sa, sb, st.shelterSide, out, h);
        }
        for (int k = 0; k < NPL; k++) {
            if (PL[k].station != i) continue;
            const StationPlat& p = PL[k]; const double len = p.s1 - p.s0; const int n = len < 30 ? 1 : (int)(len / 26 + 0.5);
            for (int j = 0; j < n; j++) {
                double q = p.s0 + len * (j + 0.5) / n;
                if (shel && p.side == st.shelterSide && q > sa - 1.2 && q < sb + 1.2) q = sb + 2.0 < p.s1 - 1 ? sb + 2.0 : sa - 2.0 > p.s0 + 1 ? sa - 2.0 : q;      // (not in the mouth of the shelter)
                const bool under = can && p.side == hside && q > ca + 1 && q < cb - 1;
                lamp(q, p.side > 0 ? lampLat : -TRACK_SPACING - lampLat, h, !under);
            }
        }
        if (halt) return;
        const Col wallc = spanish ? rgb(0.86, 0.80, 0.66) : brick, roofc = spanish ? rgb(0.62, 0.27, 0.18) : roof;
        const bool hasPlat = platOn(i, hside, pa, pb) || platOn(i, -hside, pa, pb);
        // the house: the record's, or the stand-in beside the platform
        double hsAt, latC, hx, hz; bool across = false;
        if (st.house.b > st.house.a) {
            const double la = st.house.b - st.house.a, deep = m_max((double)st.house.w, 3.0), d = m_max((double)st.house.d, out - 0.5);
            hsAt = (st.house.a + st.house.b) / 2; across = deep > la * 1.15;
            hx = across ? la / 2 : deep / 2; hz = across ? deep / 2 : la / 2;
            latC = hside > 0 ? d + deep / 2 : -(TRACK_SPACING + d + deep / 2);
        } else {
            hx = spanish ? 3.2 : 2.2; hz = spanish ? 6.0 : 3.2;
            hsAt = hasPlat ? m_clamp(st.s - 45, pa + hz + 2.0, m_max(pa + hz + 2.0, pb - hz - 2.0)) : st.s - 45;
            latC = hside > 0 ? 9.0 : -(TRACK_SPACING + 9.0);
        }
        const Frame fh = route_frame(rd, hsAt);
        if (skyline_depot_near(fh.p.x, fh.p.z, 90) || skyline_station_near(fh.p.x, fh.p.z, 90, nullptr)) return;      // (a station drawn as a landmark of its own, src/depot.cpp: none has a record yet)
        if (own) {}
        else if ((st.form & STATION_TWO_ROOFS) && !across && hz > 8) {      // two buildings end to end, 3 m between them (Deerpath's "two dark roofs")
            const double h2 = (hz - 1.5) / 2;
            house_at(route_frame(rd, hsAt - hz + h2), latC, hx, h2, false, wallc, roofc); house_at(route_frame(rd, hsAt + hz - h2), latC, hx, h2, false, wallc, roofc);
        } else house_at(fh, latC, hx, hz, across, wallc, roofc);
        if (st.lot.b > st.lot.a) {
            const double hl = (st.lot.b - st.lot.a) / 2, hw = m_max((double)st.lot.w, 6.0) / 2, d = m_max((double)st.lot.d, 9.1), lc = hside > 0 ? d + hw : -(TRACK_SPACING + d + hw);
            const int cars = (int)m_clamp(hl * hw * 4 / 150, 5, 24);
            const bool seen = (st.form & STATION_LOT_SEEN) != 0;
            if (station_lot((st.lot.a + st.lot.b) / 2, lc, hl, hw, cars, principal ? 50 : 77, seen) && cars > 16) station_lot((st.lot.a + st.lot.b) / 2, lc, hl, hw, cars * 2 / 3, 51, seen, true);      // (a large lot fuller, as Dempster Street's was drawn)
        } else station_lot(hsAt, hside > 0 ? 26.0 : -(TRACK_SPACING + 26.0), 20.0, 9.0, 5, 77, false);
    };
    // Dempster Street: low platforms, a shelter, and the station building on the east side
    double e = route_length(rd); int mainAt = -1; bool ended = false;      // (ended: a line without it whose last station has a house of its own, Kimball: nothing of this at its end)
    for (int i = 0; i < w.scene->nstations; i++) if (w.scene->stations[i].kind == STATION_MAIN && stands(w.scene->stations[i])) { e = w.scene->stations[i].s + 10; mainAt = i; }
    for (int i = 0; i < w.scene->nstations; i++) if (whose >= 0 || (e - w.scene->stations[i].s < 100 && ev_station(w.scene->stations[i].name, w.scene->stations[i].s) >= EV_KINDS)) ended = mainAt < 0;
    // (29 December 2026) As the 1938 air photograph has it, where it has a record: its platforms up to Dempster Street, the
    // house east of them and the long canopy on from the house's south end over the east platform (recorded, above). Without
    // one, as it was drawn until then:
    if (mainAt >= 0 && station_recorded(w.scene->stations[mainAt])) recorded(mainAt);
    else if (!ended) {
        platsOf(mainAt, conc);
        canopy(e - 90, e - 40, -TRACK_SPACING - 3.7, 0.22);
        for (double q = e - 118; q < e - 8; q += 18) { lamp(q, 4.6, 0.22, true); lamp(q + 9, -TRACK_SPACING - 4.6, 0.22, q + 9 < e - 90 || q + 9 > e - 40); }
        Frame f = route_frame(rd, e - 40);
        V3 o = f.p + f.r * 12.5 - anchor;
        V3 ax = f.t, ay = f.r;
        auto P = [&](double u, double v, double y) { return o + ax * u + ay * v + V3{0, y, 0}; };
        double hu = 15, hv = 5.5, wall = 4.6;
        mb.quad(P(-hu, -hv, -0.6), P(hu, -hv, -0.6), P(hu, -hv, wall), P(-hu, -hv, wall), brick);
        mb.quad(P(hu, hv, -0.6), P(-hu, hv, -0.6), P(-hu, hv, wall), P(hu, hv, wall), brick);
        mb.quad(P(-hu, hv, -0.6), P(-hu, -hv, -0.6), P(-hu, -hv, wall), P(-hu, hv, wall), scale(brick, 0.9));
        mb.quad(P(hu, -hv, -0.6), P(hu, hv, -0.6), P(hu, hv, wall), P(hu, -hv, wall), scale(brick, 0.9));
        double ov = 1.6;                                                              // broad hipped roof with deep eaves
        V3 r0 = P(-hu + hv, 0, wall + 3.0), r1 = P(hu - hv, 0, wall + 3.0);
        V3 e0 = P(-hu - ov, -hv - ov, wall - 0.3), e1 = P(hu + ov, -hv - ov, wall - 0.3), e2 = P(hu + ov, hv + ov, wall - 0.3), e3 = P(-hu - ov, hv + ov, wall - 0.3);
        mb.quad(e0, e1, r1, r0, roof); mb.quad(e2, e3, r0, r1, roof);
        u32 v = mb.vert(e3, normalize(cross(r0 - e3, e0 - e3)), scale(roof, 0.9)); mb.vert(e0, V3{0, 1, 0}, scale(roof, 0.9)); mb.vert(r0, V3{0, 1, 0}, scale(roof, 0.9)); mb.tri(v, v + 1, v + 2);
        v = mb.vert(e1, V3{0, 1, 0}, scale(roof, 0.9)); mb.vert(e2, V3{0, 1, 0}, scale(roof, 0.9)); mb.vert(r1, V3{0, 1, 0}, scale(roof, 0.9)); mb.tri(v, v + 1, v + 2);
        for (int k = -5; k <= 5; k++)                                                 // windows on the track side
            mb.quad(P(k * 2.6 - 0.6, -hv - 0.05, 1.0), P(k * 2.6 + 0.6, -hv - 0.05, 1.0), P(k * 2.6 + 0.6, -hv - 0.05, 3.2), P(k * 2.6 - 0.6, -hv - 0.05, 3.2), rgb(0.13, 0.15, 0.17, 0));
        // Dempster Street's parking lot (the CERA map marks one), beyond the station building
        {
            Frame fl = route_frame(rd, e - 62);
            V3 c = fl.p + fl.r * 44;
            SceneLot lot = {(float)c.x, (float)c.z, (float)fl.t.x, (float)fl.t.z, 46, 19, 22, 50, 0};
            lot_emit(mb, w, lot, anchor);
            SceneLot lot2 = {(float)(c.x + fl.r.x * 3), (float)(c.z + fl.r.z * 3), (float)-fl.t.x, (float)-fl.t.z, 46, 16, 14, 51, 0};
            lot_emit(mb, w, lot2, anchor, false);                                     // (its other row, on the same paving: two pavings at one height flickered)
        }
    }
    // The local stations closed 3/27/48 (CERA track map 1 shows high-level platforms at
    // each). Taken as still standing, disused, in 1950; everything but their place is a guess.
    const SceneData& sc = *w.scene;
    Col weathered = rgb(0.40, 0.36, 0.30);
    for (int i = 0; i < sc.nstations; i++) {
        const SceneStation& st = sc.stations[i]; if (!stands(st)) continue;
        if (st.kind == STATION_MAIN || st.kind == STATION_L || st.kind == STATION_L_STOP || st.kind == STATION_STREET || st.kind == STATION_CLOSED) continue;      // (a car stop in the street has nothing built)
        // (Nor the stations of the southbound Loop line, whose place is given along that line and not along ours: they fell
        // through to the closed local stations below, and a pair of weathered platforms stood beside our own track 14 m
        // to 90 m beyond the same figure along it: in Lake Street at LaSalle Street and at Dearborn Street, and in Wabash
        // Avenue at three places.)
        if (st.kind == STATION_ALT_STOP) continue;
        if (st.kind == STATION_TERMINAL) {
            // The Milwaukee terminal, 6th and Michigan: stub tracks at high-level platforms running south from the head
            // house (a landmark model of its own, src/depot.cpp), each platform under its own umbrella canopy on one row of
            // riveted steel columns with curved ribs; the decks wooden planks at the cars' floor, with pipe railings at
            // their south ends ("three stub tracks at high level platforms", Railfan & Railroad, January 1988; the
            // photographs). Two tracks of the three are modelled; the canopies' sizes and colours are ASSUMED.
            // (0.2.18) The platforms begin north of Clybourn Street, which crosses the tracks at their foot: they were 115 m
            // long and their south end stood out into that street. Now from the street's far walk.
            double e = st.s + 5, a0 = m_max(e - 115, ROUTE_STREET0 + TERMINAL_PLATFORM_A);
            const Col plank = rgb(0.46, 0.39, 0.30), steelc = rgb(0.17, 0.25, 0.20), shed = rgb(0.25, 0.27, 0.25);
            const double PH = 1.05;
            platform(a0, e, 1.65, 5.6, PH, plank); platform(a0, e, -TRACK_SPACING - 5.6, -TRACK_SPACING - 1.65, PH, plank);
            // an umbrella canopy: its roof arched down to both edges from the crown over the columns, clear of the cars
            auto umbrella = [&](double s0, double s1, double lat) {
                const double crown = PH + 3.85, edge = PH + 3.35, half = 1.85;
                auto Y = [&](double d) { return crown - (crown - edge) * (d / half) * (d / half); };
                for (double s = s0; s < s1 - 0.1; s += 5) {
                    Frame a = route_frame(rd, s), b = route_frame(rd, m_min(s + 5, s1));
                    for (int side = -1; side <= 1; side += 2)
                        for (int k = 0; k < 3; k++) {
                            double d0 = half * k / 3, d1 = half * (k + 1) / 3;
                            V3 a0p = a.p + a.r * (lat + side * d0) - anchor + V3{0, Y(d0), 0}, a1p = a.p + a.r * (lat + side * d1) - anchor + V3{0, Y(d1), 0};
                            V3 b0p = b.p + b.r * (lat + side * d0) - anchor + V3{0, Y(d0), 0}, b1p = b.p + b.r * (lat + side * d1) - anchor + V3{0, Y(d1), 0};
                            if (side > 0) mb.quad(a0p, a1p, b1p, b0p, scale(shed, 1.0 - 0.05 * k)); else mb.quad(a1p, a0p, b0p, b1p, scale(shed, 1.0 - 0.05 * k));
                            V3 lo = {0, -0.08, 0};
                            if (side > 0) mb.quad(a0p + lo, b0p + lo, b1p + lo, a1p + lo, scale(shed, 0.55)); else mb.quad(a1p + lo, b1p + lo, b0p + lo, a0p + lo, scale(shed, 0.55));
                        }
                    if (((int)((s - s0) / 5 + 0.5)) % 2) continue;                 // a column every 10 m, its ribs curving out under the roof
                    V3 c0 = a.p + a.r * lat - anchor;
                    sbox(mb, c0 + V3{-0.11, PH, -0.11}, c0 + V3{0.11, crown - 0.1, 0.11}, steelc);
                    for (int side = -1; side <= 1; side += 2)
                        for (int k = 0; k < 3; k++) {
                            double d0 = half * k / 3, d1 = half * (k + 1) / 3, drop0 = 0.55 * (1 - k / 3.0) * (1 - k / 3.0), drop1 = 0.55 * (1 - (k + 1) / 3.0) * (1 - (k + 1) / 3.0);
                            V3 p0 = a.p + a.r * (lat + side * d0) - anchor + V3{0, Y(d0) - 0.1 - drop0, 0}, p1 = a.p + a.r * (lat + side * d1) - anchor + V3{0, Y(d1) - 0.1 - drop1, 0};
                            V3 q0 = p0 + V3{0, 0.12 + drop0, 0}, q1 = p1 + V3{0, 0.12 + drop1, 0};
                            mb.quad(p0, p1, q1, q0, steelc); mb.quad(q0, q1, p1, p0, steelc);
                        }
                }
            };
            umbrella(a0 + 4, e - 1, 3.6); umbrella(a0 + 4, e - 1, -TRACK_SPACING - 3.6);
            for (double q = a0 + 9; q < e - 4; q += 10) {
                for (int sd = 0; sd < 2; sd++) {
                    double lat = sd ? -TRACK_SPACING - 3.6 : 3.6;
                    lamp(q, lat, PH, false);
                    Frame f = route_frame(rd, q); V3 o = f.p + f.r * lat - anchor;
                    sbox(mb, o + V3{-0.015, PH + 3.2, -0.015}, o + V3{0.015, PH + 3.8, 0.015}, steelc);
                }
            }
            for (int sd = 0; sd < 2; sd++) {                                      // pipe railings across the platforms' south ends
                double l0 = sd ? -TRACK_SPACING - 5.5 : 1.75, l1 = sd ? -TRACK_SPACING - 1.75 : 5.5;
                Frame f = route_frame(rd, a0 + 0.25);
                for (int k = 0; k < 2; k++) {
                    double y = PH + (k ? 1.0 : 0.5);
                    V3 p0 = f.p + f.r * l0 - anchor + V3{0, y, 0}, p1 = f.p + f.r * l1 - anchor + V3{0, y, 0};
                    mb.quad(p0, p1, p1 + V3{0, 0.05, 0}, p0 + V3{0, 0.05, 0}, steelc); mb.quad(p1, p0, p0 + V3{0, 0.05, 0}, p1 + V3{0, 0.05, 0}, steelc);
                }
                for (double l = l0; l <= l1 + 0.01; l += (l1 - l0) / 3) { V3 o = f.p + f.r * l - anchor; sbox(mb, o + V3{-0.025, PH, -0.025}, o + V3{0.025, PH + 1.05, 0.025}, steelc); }
            }
            Frame fe = route_frame(rd, e);
            for (int tr = 0; tr < 2; tr++) {                                      // a bumping post at the end of each track
                V3 o = fe.p + fe.r * (tr ? -TRACK_SPACING : 0.0) - anchor; Col bc = rgb(0.16, 0.15, 0.14), tc = rgb(0.78, 0.66, 0.14);
                V3 X = fe.r * 0.95, Z = fe.t * 0.35, Yv = {0, 1.15, 0}, o2 = o + fe.t * 0.6;
                mb.quad(o2 - X - Z, o2 + X - Z, o2 + X - Z + Yv, o2 - X - Z + Yv, tc); mb.quad(o2 + X + Z, o2 - X + Z, o2 - X + Z + Yv, o2 + X + Z + Yv, bc);
                mb.quad(o2 - X + Z, o2 - X - Z, o2 - X - Z + Yv, o2 - X + Z + Yv, bc); mb.quad(o2 + X - Z, o2 + X + Z, o2 + X + Z + Yv, o2 + X - Z + Yv, bc);
                mb.quad(o2 - X - Z + Yv, o2 + X - Z + Yv, o2 + X + Z + Yv, o2 - X + Z + Yv, bc);
            }
            continue;
        }
        if (station_recorded(st) && (st.kind == STATION_HALT || st.kind == STATION_STOP || st.kind == STATION_LOCAL)) { recorded(i); continue; }      // (29 December 2026) as the period air photograph has it: above
        double pa = st.s, pb = st.s; const bool hasPlat = extentOf(i, pa, pb);      // where its platforms lie (cut short or moved clear of a bridge)
        auto on = [&](double q) { return q > pa + 0.6 && q < pb - 0.6; };
        if (st.kind == STATION_HALT) {                                            // a Wisconsin local: low platforms, a small shelter, lamps
            platsOf(i, conc);
            if (hasPlat) canopy(m_max(st.s - 46, pa + 2), st.s - 36, 3.4, 0.22);
            for (double q = st.s - 60; q < st.s + 2; q += 28) { if (on(q)) lamp(q, 4.0, 0.22, q < st.s - 46 || q > st.s - 36); if (on(q + 14)) lamp(q + 14, -TRACK_SPACING - 4.0, 0.22, true); }
            continue;
        }
        if (st.kind == STATION_STOP || st.kind == STATION_LOCAL) {                // a wayside station: low platforms, a shelter, a few cars
            // (the Skokie Valley stations of 1926 were stucco with red tile roofs: "Insull Spanish")
            bool spanish = st.kind == STATION_LOCAL;
            Col wallc = spanish ? rgb(0.86, 0.80, 0.66) : brick, roofc = spanish ? rgb(0.62, 0.27, 0.18) : roof;
            platsOf(i, conc);
            // (the stand-in house stands beside the platform: where the platform begins further on, clear of a bridge on the slant, the house with it)
            // (which side of the tracks, how far out and how far along the house and its lot of cars stood is ASSUMED, but for those known)
            struct House { const char* name; double lat, along, hx, hz; bool across; double lotLat, lotAlong, lotHl, lotHw; };       // metres right of our track, and from the platform's south end; half the depth and half the length; the length across the tracks, not beside them; the same for the lot
            static const House HOUSES[] = {{"Briergate", -16.0, 7.3, 3.7, 7.45, true, -20.5, 24.0, 10.0, 7.0}};                      // the building stands today; its lot as on the 1939 and 1946 air photographs
            const double sLot = hasPlat ? m_max(st.s - 45, pa + (spanish ? 6.0 : 3.2) + 2.0) : st.s - 45;
            House ho = {nullptr, 9.0, 0, spanish ? 3.2 : 2.2, spanish ? 6.0 : 3.2, false, 26.0, 0, 20.0, 9.0};
            for (const auto& h : HOUSES) if (same_name(st.name, h.name)) ho = h;
            Frame fh = route_frame(rd, ho.name ? pa + ho.along : sLot);
            // A station drawn as a landmark of its own (src/depot.cpp: its building, canopy and shelters, at Racine, Zion,
            // Edison Court and North Chicago Junction) has no stand-in canopy, and its platforms' lamps hang under its canopies
            V3 oc; const SkyDepot* own = skyline_station_near(fh.p.x, fh.p.z, 90, &oc);
            const StationSpec* sp = own ? station_spec(own->style) : nullptr;
            if (!sp) {
                canopy(m_max(st.s - 60, pa + 2), st.s - 35, 3.6, 0.22);
                for (double q = st.s - 85; q < st.s + 5; q += 26) { if (on(q)) lamp(q, 4.3, 0.22, q < st.s - 60 || q > st.s - 35); if (on(q + 13)) lamp(q + 13, -TRACK_SPACING - 4.3, 0.22, true); }
            } else {
                double sb, lb; route_locate(rd, oc.x, oc.z, sb, lb);
                const double latB = lb > 0 ? 4.3 : -TRACK_SPACING - 4.3, latF = lb > 0 ? -TRACK_SPACING - 4.3 : 4.3;
                for (double q = st.s - 85; q < st.s + 5; q += 13) {
                    const double q2 = q + 6.5;
                    if (on(q)) {
                        if (q > sb + sp->cA + 1 && q < sb + sp->cB - 1) lamp(q, latB, 0.22, false);
                        else if (((int)((q - st.s + 85) / 13)) % 2 == 0) lamp(q, latB, 0.22, true);
                    }
                    if (!on(q2)) continue;
                    if (sp->sB > sp->sA && q2 > sb + sp->sA + 1 && q2 < sb + sp->sB - 1) lamp(q2, latF, 0.22, false);
                    else if (((int)((q - st.s + 85) / 13)) % 2 == 1) lamp(q2, latF, 0.22, true);
                }
            }
            // Where the station's own building stands as a landmark model (Kenosha's depot, src/depot.cpp) there is
            // no stand-in house here, and no lot of cars beside it
            if (skyline_depot_near(fh.p.x, fh.p.z, 90)) continue;
            const double hs = ho.lat < 0 ? -1.0 : 1.0;                                            // (its windowed side towards the tracks; to the south where it stands across)
            const V3 oh = fh.p + fh.r * ho.lat; V3 o = oh - anchor;
            // the building: walls and a hipped roof with broad eaves
            double hx = ho.hx, hz = ho.hz;
            V3 X = ho.across ? fh.t : fh.r * hs, Z = ho.across ? fh.r * -1.0 : fh.t * hs, Yv = {0, 1, 0};
            auto P = [&](double a, double b, double c2) { return o + X * a + Yv * b + Z * c2; };
            // (not yet published) Its floor at the platform's level, its walls down into the ground under it wherever that
            // lies (they stopped 0.4 m under the rail: on a bank the house hung in the air, 2.5 m at Highmoor); where the
            // ground stands higher than the rail, the house on that ground
            double g0 = 1e9, g1 = -1e9;
            for (int ca = -1; ca <= 1; ca++) for (int cb = -1; cb <= 1; cb++) { const V3 q = oh + X * (ca * hx) + Z * (cb * hz); const double g = world_stand(rd, q.x, q.z) - fh.p.y; g0 = m_min(g0, g); g1 = m_max(g1, g); }
            if (g1 > 0.25) { o.y += g1 - 0.15; g0 -= g1 - 0.15; }
            const double yb = m_min(-0.4, g0 - 0.3);
            mb.quad(P(-hx, yb, -hz), P(hx, yb, -hz), P(hx, 2.9, -hz), P(-hx, 2.9, -hz), scale(wallc, 0.9)); mb.quad(P(hx, yb, hz), P(-hx, yb, hz), P(-hx, 2.9, hz), P(hx, 2.9, hz), scale(wallc, 0.9));
            mb.quad(P(-hx, yb, hz), P(-hx, yb, -hz), P(-hx, 2.9, -hz), P(-hx, 2.9, hz), wallc); mb.quad(P(hx, yb, -hz), P(hx, yb, hz), P(hx, 2.9, hz), P(hx, 2.9, -hz), wallc);
            double ex = hx + 0.9, ez = hz + 0.9, rz = hz - hx * 0.8, top = 2.9 + hx * 0.55;
            mb.quad(P(-ex, 2.8, ez), P(-ex, 2.8, -ez), P(0, top, -rz), P(0, top, rz), roofc); mb.quad(P(ex, 2.8, -ez), P(ex, 2.8, ez), P(0, top, rz), P(0, top, -rz), scale(roofc, 0.9));
            mb.tri(mb.vert(P(-ex, 2.8, -ez), Z * -1.0, scale(roofc, 0.8)), mb.vert(P(ex, 2.8, -ez), Z * -1.0, scale(roofc, 0.8)), mb.vert(P(0, top, -rz), Z * -1.0, scale(roofc, 0.8)));
            mb.tri(mb.vert(P(ex, 2.8, ez), Z, scale(roofc, 0.8)), mb.vert(P(-ex, 2.8, ez), Z, scale(roofc, 0.8)), mb.vert(P(0, top, rz), Z, scale(roofc, 0.8)));
            for (double wz = -hz + 1.4; wz < hz - 1.0; wz += 2.2) mb.quad(P(-hx - 0.04, 0.9, wz + 0.5), P(-hx - 0.04, 0.9, wz - 0.5), P(-hx - 0.04, 2.2, wz - 0.5), P(-hx - 0.04, 2.2, wz + 0.5), rgb(0.20, 0.24, 0.27));
            fh = route_frame(rd, ho.name ? pa + ho.lotAlong : sLot);
            V3 c = fh.p + fh.r * ho.lotLat;
            SceneLot lot = {(float)c.x, (float)c.z, (float)fh.t.x, (float)fh.t.z, (float)ho.lotHl, (float)ho.lotHw, 5, 77, 0};
            // (not where the line curves round in front of it, as at North Chicago Junction: the lot must lie clear of the tracks)
            bool clearOfTrack = true;
            for (int ca = -1; ca <= 1; ca++) for (int cb = -1; cb <= 1; cb += 2) {
                V3 q = c + fh.t * (ca * ho.lotHl) + fh.r * (cb * ho.lotHw); double qs, ql;
                route_locate(rd, q.x, q.z, qs, ql);
                if (ql < 9 && ql > -(TRACK_SPACING + 9)) clearOfTrack = false;
            }
            // (nor over a branch or a siding: at Downey's the lot lay across the branch east of the station, its cars on the rails)
            if (clearOfTrack && world_side_track_in(c.x, c.z, fh.t.x, fh.t.z, ho.lotHl + 2.5, ho.lotHw + 2.5)) clearOfTrack = false;
            // (nor in a crop: where the photographs have a field under plough or in hay, no lot was)
            for (int ca = -1; ca <= 1 && clearOfTrack; ca++) for (int cb = -1; cb <= 1; cb++) {
                const V3 q = c + fh.t * (ca * ho.lotHl) + fh.r * (cb * ho.lotHw); const int f = field_at(q.x, q.z), crop = f ? field_crop(f) : CROP_PASTURE;
                if (crop == CROP_CORN || crop == CROP_OATS || crop == CROP_HAY || crop == CROP_VEG || crop == CROP_WOODS) clearOfTrack = false;
            }
            if (clearOfTrack) lot_emit(mb, w, lot, anchor);
            continue;
        }
        bool cut = st.kind == STATION_CUT;
        if (!hasPlat) continue;
        double a = pa, b = pb;
        platsOf(i, weathered);
        // standing lanterns (none beyond a platform's end: the west one's last stood up to 6 m past it, on nothing; at Dodge Avenue 2 m)
        if (!cut) for (double q = a + 8; q < b - 4; q += 20) { lamp(q, 3.9, 1.05, true); if (q + 10 < b - 2) lamp(q + 10, -TRACK_SPACING - 3.9, 1.05, true); }
        // (a closed station with a record: its house as far along the platform as the photograph has it. It stood between the
        // tracks, in the island platform the two tracks parted round; the model's tracks do not part, its platforms are two side
        // platforms at the island's place, and the house stands beside the east one: ASSUMED so)
        Frame fs = route_frame(rd, cut ? st.s : m_clamp(st.house.b > st.house.a ? (st.house.a + st.house.b) / 2 : st.s + 30, a + 6, b - 6));
        if (cut) {
            // ---- A station in the cutting: Ridge Avenue, Asbury Avenue (not yet published) ----
            // The station house stood over the tracks beside the street's viaduct, east of Ridge Avenue and west of Asbury
            // Avenue, the platforms below with one end under the viaduct (chicago-l.org, as docs/DATA.md gives it). Until 0.3.15
            // the stand-in was a brick box in the roadway on the bridge, its floor in the deck, and two flights of single faces
            // from the platforms up into the underside of the deck: black from behind, a lamp post in the foot of one, another
            // under the bridge as tall as its soffit.
            // Now the house stands over the tracks on the platforms' side of the bridge: its front on the bridge's walk, its
            // back square to the tracks on two concrete posts outside the platforms, its floor at the walk's level. A flight
            // of timber stairs goes down from its back to each platform, along the platform's back half: 7 1/2 in risers on
            // 11 in treads between two closed strings, boarded in below them down to the platform (nothing of it is seen from
            // underneath), a handrail each side. The lanterns stand on the open part of each platform, beyond the stairs.
            // ASSUMED: all of it but the place (no photograph of either house was found): one storey of brick under a flat roof,
            // 5 m deep, as wide as the two platforms; the stairs open to the sky.
            int ov = -1; for (int o = 0; o < sc.novers; o++) if (m_abs(sc.overs[o].s - st.s) < 30) ov = o;
            const double way = (a + b) / 2 < st.s ? -1 : 1;                      // the platforms lie on this side of the bridge
            const V3 T = normalize(V3{fs.t.x, 0, fs.t.z}) * way, R = normalize(V3{fs.r.x, 0, fs.r.z}), upv = {0, 1, 0};
            V3 E = fs.p + T * 8.3, U = R; E.y = fs.p.y + 5.55;                   // the deck's edge on that side (no street found: square to the track)
            if (ov >= 0) { V3 e2, u2; if (world_over_edge(w, ov, way > 0 ? 1 : -1, e2, u2)) { E = e2; U = u2; } else E.y = world_over_level(w, ov) + 0.15; }
            V3 Vn = {-U.z, 0, U.x}; if (dot(Vn, T) < 0) Vn = Vn * -1.0;           // level, away from the bridge
            const double L = E.y, lE = dot(E - fs.p, R), ur = m_max(0.5, dot(U, R));
            const double lW = -TRACK_SPACING - 5.4, lO = 5.4, lm = -TRACK_SPACING / 2, DEEP = 5.0, WH = 3.0, GO = 0.28;
            auto edge = [&](double l) { return E + U * ((l - lE) / ur); };       // the deck's edge, l metres right of our track
            const double dFar = dot(edge(lm) - fs.p, T) + DEEP;                  // the house's back, so far along the line from the station's place
            auto S = [&](double d, double l) { const Frame q = route_frame(rd, st.s + way * d); return q.p + q.r * l; };
            auto pt = [&](V3 q, double y) { return V3{q.x - anchor.x, L + y - anchor.y, q.z - anchor.z}; };
            auto F = [&](double l) { return edge(l) - Vn * 0.35; };              // its front, on the walk
            auto B = [&](double l) { return S(dFar, l); };
            const Col pane = rgb(0.20, 0.24, 0.27), door = rgb(0.14, 0.11, 0.09), band = conc, railc = rgb(0.34, 0.30, 0.25), boards = snow ? rgb(0.62, 0.62, 0.60) : rgb(0.56, 0.53, 0.47);      // (the stairs' boarding: grey boards, lighter than the decks, which in the shade were black)
            // the walls; under the floor, beyond the deck's edge, the slab's edge and its underside
            pface(mb, pt(F(lW), -0.3), pt(F(lO), -0.3), pt(F(lO), WH), pt(F(lW), WH), Vn * -1.0, brick);
            pface(mb, pt(B(lW), 0), pt(B(lO), 0), pt(B(lO), WH), pt(B(lW), WH), T, brick);
            pface(mb, pt(B(lW), -0.5), pt(B(lO), -0.5), pt(B(lO), 0), pt(B(lW), 0), T, band);
            for (int e = 0; e < 2; e++) {
                const double l = e ? lO : lW; const V3 n = R * (e ? 1.0 : -1.0);
                pface(mb, pt(F(l), 0), pt(B(l), 0), pt(B(l), WH), pt(F(l), WH), n, scale(brick, 0.9));
                pface(mb, pt(edge(l), -0.5), pt(B(l), -0.5), pt(B(l), 0), pt(edge(l), 0), n, scale(band, 0.9));
            }
            pface(mb, pt(edge(lW), -0.5), pt(edge(lO), -0.5), pt(B(lO), -0.5), pt(B(lW), -0.5), upv * -1.0, scale(band, 0.6));
            {   // the roof: a flat slab, its eaves 0.45 m out all round
                const double ev = 0.45; const V3 c[4] = {F(lW) - Vn * ev - U * ev, F(lO) - Vn * ev + U * ev, B(lO) + T * ev + R * ev, B(lW) + T * ev - R * ev};
                pface(mb, pt(c[0], WH + 0.25), pt(c[1], WH + 0.25), pt(c[2], WH + 0.25), pt(c[3], WH + 0.25), upv, roof);
                pface(mb, pt(c[0], WH), pt(c[1], WH), pt(c[2], WH), pt(c[3], WH), upv * -1.0, scale(roof, 0.6));
                const V3 nn[4] = {Vn * -1.0, R, T, R * -1.0};
                for (int k = 0; k < 4; k++) pface(mb, pt(c[k], WH), pt(c[(k + 1) % 4], WH), pt(c[(k + 1) % 4], WH + 0.25), pt(c[k], WH + 0.25), nn[k], scale(roof, 0.85));
            }
            // windows and doors, a hand's breadth proud of the walls: three windows to the tracks between the two doors to the
            // stairs; a door and two windows to the street; a window in each end
            auto opening = [&](V3 c, V3 al, V3 n, double hw, double y0, double y1, Col col) { const V3 o = c + n * 0.04; pface(mb, pt(o - al * hw, y0), pt(o + al * hw, y0), pt(o + al * hw, y1), pt(o - al * hw, y1), n, col); };
            for (int k = -1; k <= 1; k++) opening(B(lm + k * 2.6), R, T, 0.5, 1.0, 2.2, pane);
            opening(F(lm), U, Vn * -1.0, 0.65, 0.02, 2.15, door);
            for (int k = -1; k <= 1; k += 2) opening(F(lm + k * 3.6), U, Vn * -1.0, 0.5, 1.0, 2.2, pane);
            for (int e = 0; e < 2; e++) { const double l = e ? lO : lW; const V3 m = (F(l) + B(l)) * 0.5; opening(m, normalize(B(l) - F(l)), R * (e ? 1.0 : -1.0), 0.5, 1.0, 2.2, pane); }
            // the posts under its back corners, outside the platforms, down into the ground
            for (int e = 0; e < 2; e++) {
                const V3 q = S(dFar - 0.45, e ? lO - 0.45 : lW + 0.45); const double g = world_stand(rd, q.x, q.z);
                ppost(mb, V3{q.x - anchor.x, g - anchor.y, q.z - anchor.z}, R, T, 0.25, g - 0.5 - anchor.y, L - 0.45 - anchor.y, band);
            }
            // the stairs
            double foot = dFar;
            for (int side = -1; side <= 1; side += 2) {
                const double l0 = side > 0 ? 3.0 : -TRACK_SPACING - 4.2, l1 = l0 + 1.2;
                opening(B((l0 + l1) / 2), R, T, 0.5, 0.02, 2.1, door);
                const Frame ff = route_frame(rd, st.s + way * (dFar + 6.5)); const double platY = ff.p.y + 1.05 - L, H = -platY;      // the platform's top, from the floor
                if (H < 1.0) continue;
                const int N = m_max(2, (int)(H / 0.19 + 0.5)); const double rise = H / N;
                auto Q = [&](double d, double l, double y) { return pt(S(dFar + d, l), y); };
                pface(mb, Q(0, l0, 0), Q(0, l1, 0), Q(GO, l1, 0), Q(GO, l0, 0), upv, weathered);                      // the head, at the floor's level
                for (int k = 1; k <= N; k++) {
                    const double d = k * GO, y = -k * rise;
                    pface(mb, Q(d, l0, y), Q(d, l1, y), Q(d, l1, y + rise), Q(d, l0, y + rise), T, scale(weathered, 0.8));      // a riser
                    if (k < N) pface(mb, Q(d, l0, y), Q(d, l1, y), Q(d + GO, l1, y), Q(d + GO, l0, y), upv, weathered);           // and the tread at its foot
                }
                // its sides: the strings along the treads' noses and the boarding under them, down to the platform; and the
                // boarding's end under the head of the flight, below the house's floor
                const double dNose = (N + 1) * GO, dMid = GO * (int)(N * 0.5);
                for (int e = 0; e < 2; e++) {
                    const double l = e ? l1 : l0; const V3 n = marked(R * (e ? 1.0 : -1.0), LIT_SEEN); const Col sc2 = boards;
                    const u32 v0 = mb.vert(Q(0, l, 0), n, sc2); mb.vert(Q(GO, l, 0), n, sc2); mb.vert(Q(dNose, l, platY), n, sc2); mb.vert(Q(0, l, platY), n, sc2);
                    mb.tri(v0, v0 + 1, v0 + 2); mb.tri(v0, v0 + 2, v0 + 3);
                    // the handrail, and its posts on the string
                    prail(mb, Q(0, l, 0.90), Q(GO, l, 0.90), 0.09, railc); prail(mb, Q(GO, l, 0.90), Q(dNose, l, platY + 0.90), 0.09, railc);
                    for (int k = 0; k < 3; k++) { const double d = k == 0 ? GO : k == 1 ? dMid + GO : dNose, y = k == 0 ? 0 : k == 1 ? -(dMid / GO) * rise : platY; const V3 c = Q(d, l, y); ppost(mb, c, R, T, 0.045, c.y, c.y + 0.95, railc); }
                }
                pface(mb, Q(0, l0, platY), Q(0, l1, platY), Q(0, l1, -0.5), Q(0, l0, -0.5), T * -1.0, scale(boards, 0.9));
                foot = m_max(foot, dFar + dNose);
            }
            // the lanterns: on the open part of each platform, from the foot of the stairs to its end
            const double oa = way < 0 ? a : st.s + foot + 1.5, ob = way < 0 ? st.s - foot - 1.5 : b;
            if (ob - oa > 5) { const int n = m_max(1, (int)((ob - oa) / 20 + 0.5)); for (int k = 0; k < n; k++) { lamp(oa + (ob - oa) * (k + 0.35) / n, 3.9, 1.05, true); lamp(oa + (ob - oa) * (k + 0.65) / n, -TRACK_SPACING - 3.9, 1.05, true); } }
        } else {
            // (not yet published) The house and its stair stand square to the track. (They stood square to the map's north and
            // east whatever way the line ran: at Dodge Avenue askew to their own stair.) Each face is drawn once: the walls' top
            // and the two slabs of the roof lay in one another's faces. And the covered stair is boarded down to the bank under
            // it, piece by piece: it was a floor and two boards from the platform straight to the house, over the bank on nothing.
            const V3 X = normalize(V3{fs.r.x, 0, fs.r.z}), Z = normalize(V3{fs.t.x, 0, fs.t.z}), upv = {0, 1, 0};
            V3 o = fs.p + fs.r * 8.5 - anchor;
            // a box square to the track about c: its sides, and its top and its underside where they are seen
            auto tbox = [&](V3 c, double x0, double x1, double y0, double y1, double z0, double z1, Col col, bool top, bool under) {
                auto Q = [&](double x, double y, double z) { return c + X * x + upv * y + Z * z; };
                if (top) pface(mb, Q(x0, y1, z0), Q(x1, y1, z0), Q(x1, y1, z1), Q(x0, y1, z1), upv, col);
                if (under) pface(mb, Q(x0, y0, z0), Q(x1, y0, z0), Q(x1, y0, z1), Q(x0, y0, z1), upv * -1.0, scale(col, 0.6));
                pface(mb, Q(x1, y0, z0), Q(x1, y0, z1), Q(x1, y1, z1), Q(x1, y1, z0), X, scale(col, 0.85)); pface(mb, Q(x0, y0, z0), Q(x0, y0, z1), Q(x0, y1, z1), Q(x0, y1, z0), X * -1.0, scale(col, 0.85));
                pface(mb, Q(x0, y0, z1), Q(x1, y0, z1), Q(x1, y1, z1), Q(x0, y1, z1), Z, scale(col, 0.75)); pface(mb, Q(x0, y0, z0), Q(x1, y0, z0), Q(x1, y1, z0), Q(x0, y1, z0), Z * -1.0, scale(col, 0.75));
            };
            // On an embankment the house stands down at the foot of it, on the ground, with a
            // covered stair up the bank to the platform (at Dodge Avenue the line is 6 m up).
            V3 hw = fs.p + fs.r * 8.5; double gy = world_stand(rd, hw.x, hw.z);
            if (fs.p.y - gy > 2.0) {
                double lat = 8.5;
                for (int k = 0; k < 12 && fs.p.y - gy > 1.0; k++) { lat += 1.5; hw = fs.p + fs.r * lat; gy = world_stand(rd, hw.x, hw.z); if (k > 2 && fs.p.y - world_stand(rd, hw.x + fs.r.x * 3, hw.z + fs.r.z * 3) > fs.p.y - gy - 0.3) break; }
                lat += 3.5; hw = fs.p + fs.r * lat; gy = world_stand(rd, hw.x, hw.z);
                o = V3{hw.x, gy + 0.5, hw.z} - anchor;
                const V3 top = fs.p + fs.r * 4.4 + V3{0, 1.05, 0}, foot = V3{hw.x, gy + 0.9, hw.z} - X * 3.2, wd = Z * 0.9, rf = {0, 2.3, 0};      // (the world's)
                const Col board = rgb(0.38, 0.40, 0.34); const int n = m_max(2, (int)(length(foot - top) / 3.0 + 0.5));
                auto rel = [&](V3 q) { return q - anchor; };
                auto base = [&](V3 q) { return V3{q.x, m_min(world_stand(rd, q.x, q.z) - 0.3, q.y - 0.05), q.z}; };      // under a point of the floor's edge: in the ground
                for (int k = 0; k < n; k++) {
                    const V3 c0 = top + (foot - top) * ((double)k / n), c1 = top + (foot - top) * ((double)(k + 1) / n);
                    pface(mb, rel(c0 - wd), rel(c0 + wd), rel(c1 + wd), rel(c1 - wd), upv, weathered);
                    pface(mb, rel(c0 - wd + rf), rel(c0 + wd + rf), rel(c1 + wd + rf), rel(c1 - wd + rf), upv, roof);
                    for (int e = -1; e <= 1; e += 2) { const V3 a0 = c0 + wd * (double)e, a1 = c1 + wd * (double)e; pface(mb, rel(base(a0)), rel(base(a1)), rel(a1 + rf), rel(a0 + rf), Z * (double)e, board); }
                }
            }
            double low = 1e9;                                             // (its walls down into the ground under every corner)
            for (int ca = -1; ca <= 1; ca += 2) for (int cb = -1; cb <= 1; cb += 2) { const V3 q = o + anchor + X * (ca * 3.2) + Z * (cb * 4.5); low = m_min(low, world_stand(rd, q.x, q.z) - anchor.y); }
            tbox(o, -3.2, 3.2, m_min(-0.5, low - 0.3 - o.y), 3.3, -4.5, 4.5, brick, false, false);
            tbox(o, -4.0, 4.0, 3.3, 3.55, -5.3, 5.3, roof, true, true);
            tbox(o, -2.4, 2.4, 3.55, 4.3, -3.6, 3.6, roof, true, false);
        }
    }
    };
    // The Evanston and Ravenswood lines' station buildings, canopies and stairs as they stood in 1950 (src/ev_stations.cpp): the fixtures on
    // the platforms into this mesh, each building into meshes of its own (drawn by distance, sim_draw)
    elevated(); g->nev = ev_stations_build(w, mb, lights, anchor, g->ev, EV_MAX); wayside(w); g->stationOwn = mb.io.n;
    for (whose = 0; whose < OTHER_RAIL.lines; whose++) {         // and every other line's: where its sections are laid as on that line itself, so are its stations
        const OtherLine& O = OTHER_RAIL.of[whose]; rd.r = O.rd; from = O.sc;
        listed = false; upto = O.own; elevated(); g->nev += ev_stations_build(w, mb, lights, anchor, g->ev + g->nev, EV_MAX - g->nev, whose, after, upto);
        if (O.own < O.s1) world_as(w, whose, [&](const World& v) { listed = true; after = O.own; upto = 1e30; elevated(); g->nev += ev_stations_build(v, mb, lights, anchor, g->ev + g->nev, EV_MAX - g->nev, whose, after, upto); wayside(v); });
        after = -1e30;
    }
    whose = -1; rd.r = w.route;
    if (PLAT_ENDS_ON) plat_ends_probe(mb, anchor);
    // one mesh for the whole line, and one of its lamplight: each cut into parts by place, as they were made, so that a
    // frame draws only the stations the eye can see (draw_parts)
    mesh_parts(mb, false, STATION_PART, g->stationParts); mesh_parts(lights, true, STATION_PART, g->stationLightParts);
    world_stand_done(w);
    g->stations = mb.finish();
    g->stationLights = lights.finish();
}

// Automatic block signals, one for our direction at each place the CERA track map
// shows a pair. The type is a guess: a three-light colour signal on a mast.
const double SIG_HEAD_Y = 4.3, SIG_HOME_DROP = 1.45;      // a home signal's second head hangs this far under the first
static void build_block_signals() {
    // after a period colour photograph: a dark mast carrying three round black targets, one
    // above another and stepped a little to the side, each with a single lamp
    // The Skokie Valley's automatic signals of 1926: three-light colour-light heads (Union
    // Switch & Signal style N-2), black faces, on aluminium-painted masts of their own 9 ft
    // from the track (Railway Signaling, June 1938). Lens order top to bottom ASSUMED green,
    // yellow, red.
    MeshBuilder mb;
    Col alu = rgb(0.68, 0.69, 0.70), black = rgb(0.05, 0.05, 0.06);
    sbox(mb, V3{-0.07, -0.6, -0.07}, V3{0.07, SIG_HEAD_Y + 0.75, 0.07}, alu);
    sbox(mb, V3{-0.30, -0.6, -0.30}, V3{0.30, 0.5, 0.30}, rgb(0.50, 0.50, 0.47));  // concrete footing and relay case
    sbox(mb, V3{-0.42, 0.5, -0.22}, V3{-0.10, 1.25, 0.22}, alu);
    const double hy[3] = {SIG_HEAD_Y + 0.33, SIG_HEAD_Y, SIG_HEAD_Y - 0.33};
    sbox(mb, V3{-0.20, SIG_HEAD_Y - 0.58, 0.04}, V3{0.20, SIG_HEAD_Y + 0.58, 0.24}, black);
    mb.quad(V3{-0.34, SIG_HEAD_Y - 0.66, 0.245}, V3{0.34, SIG_HEAD_Y - 0.66, 0.245}, V3{0.34, SIG_HEAD_Y + 0.66, 0.245}, V3{-0.34, SIG_HEAD_Y + 0.66, 0.245}, black);      // the background plate
    for (int k = 0; k < 3; k++) {
        disc(mb, V3{0, hy[k], 0.25}, 0.105, 1, rgb(0.12, 0.10, 0.10));
        sbox(mb, V3{-0.12, hy[k] + 0.10, 0.245}, V3{0.12, hy[k] + 0.13, 0.42}, black);       // a hood over each lens
    }
    sbox(mb, V3{-0.10, SIG_HEAD_Y - 1.05, 0.06}, V3{0.10, SIG_HEAD_Y - 0.80, 0.09}, rgb(0.85, 0.85, 0.80));      // the number plate
    g->blockSignal = mb.finish();
    {   // an interlocking home (or absolute, or manual-block) signal: the same head and under it a second, which shows red while the
        // upper gives the indication. ASSUMED form: CERA's maps give two discs for these and no more; no photograph was found.
        MeshBuilder hb;
        sbox(hb, V3{-0.07, -0.6, -0.07}, V3{0.07, SIG_HEAD_Y + 0.75, 0.07}, alu);
        sbox(hb, V3{-0.30, -0.6, -0.30}, V3{0.30, 0.5, 0.30}, rgb(0.50, 0.50, 0.47));
        sbox(hb, V3{-0.42, 0.5, -0.22}, V3{-0.10, 1.25, 0.22}, alu);
        for (int h = 0; h < 2; h++) {
            const double y0 = SIG_HEAD_Y - h * SIG_HOME_DROP;
            sbox(hb, V3{-0.20, y0 - 0.58, 0.04}, V3{0.20, y0 + 0.58, 0.24}, black);
            hb.quad(V3{-0.34, y0 - 0.66, 0.245}, V3{0.34, y0 - 0.66, 0.245}, V3{0.34, y0 + 0.66, 0.245}, V3{-0.34, y0 + 0.66, 0.245}, black);
            for (int k = 0; k < 3; k++) {
                disc(hb, V3{0, y0 + 0.33 - 0.33 * k, 0.25}, 0.105, 1, rgb(0.12, 0.10, 0.10));
                sbox(hb, V3{-0.12, y0 + 0.33 - 0.33 * k + 0.10, 0.245}, V3{0.12, y0 + 0.33 - 0.33 * k + 0.13, 0.42}, black);
            }
        }
        g->homeSignal = hb.finish();
        MeshBuilder l;
        disc(l, V3{0, SIG_HEAD_Y - SIG_HOME_DROP - 0.33, 0.255}, 0.10, 1, rgb(1.0, 0.15, 0.08));
        g->homeLamp = l.finish();
    }
    const Col lit[3] = {rgb(0.25, 1.0, 0.45), rgb(1.0, 0.80, 0.15), rgb(1.0, 0.15, 0.08)};
    for (int k = 0; k < 3; k++) {
        MeshBuilder l;
        disc(l, V3{0, hy[k], 0.255}, 0.10, 1, lit[k]);
        // and a soft glow round it, so the aspect can be read from as far off as a motorman could read it (gfx.h, halo: turned to the eye, and seen only from before the lens)
        halo_cored(l, V3{0, hy[k], 0.27}, HALO_BEAM, V3{0, 0, 1}, 0.85, lit[k], 215 / 255.0, 0, Col{}, 12);
        g->blockLamp[k] = l.finish();
    }
}
static double train_len();
static Frame track_ahead(double ahead);
static V3 fly_place();
// what the CTA's trains need to know of the player's: which of the route's tracks it is on, and where
static const double FREE_PARK_S = -60000;     // where the player's train stands while the free camera is out (sim_free_camera)
static void nsl_tell_player();
// The track of the line the computer's North Shore train k runs on (NslTrain::way), whichever is driven
static const RouteData& nsl_way(int k) { return line_route_of(g->nsl.trains[k].way); }
static void cta_tell_player() {
    if (g->freeCam) { cta_player(g->cta, 0, FREE_PARK_S, 1, 0, 0, g->freeEye); return; }      // (no train in their way; the eye, for where they may come on unseen)
    const Train& t = g->train; const RouteData& rd = *g->world.route;
    if (route_wrong) {      // (on the other direction's track: told as a train at a stand on that track, as the North Shore's trains are)
        const double s = t.s - t.dir * train_len(); Frame f = route_frame(rd, s); if (t.dir > 0) f.p = f.p + f.r * route_southbound(rd, s);
        cta_player(g->cta, t.dir > 0 ? 1 : 0, s, -t.dir, train_len(), 0, f.p); return;
    }
    Frame f; bool alt = t.dir < 0 && route_alt_frame(rd, t.s, f);
    if (!alt) { f = route_frame(rd, t.s); if (t.dir < 0) f.p = f.p + f.r * route_southbound(rd, t.s); }
    cta_player(g->cta, t.dir > 0 ? 0 : alt ? 4 : 1, t.s, t.dir, train_len(), m_abs(t.v), f.p);
}
static double train_len() { return g->freight ? freight_run_length(g->freight - 1) : g->ctaCars ? g->ctaCars * (CTA_CAR_L + CTA_CAR_GAP) : g->coachCars ? g->coachCars * (NSL_CAR_L + NSL_CAR_GAP) : TRAIN_LENGTH; }      // the player's train
// The two families of trains the computer runs know of one another (after 0.2.63). The CTA's are told of each of the North
// Shore's that is on the tracks their courses use, as they are told of the player's (clear: as a run begins, whatever the
// filling of the CTA's lines left in the way of one is taken off); the North Shore's ask what the CTA has on the track
// ahead of them (nsl_room, which src/nsl.cpp calls through Nsl.room).
static void cta_tell_others(bool clear = false) {
    CtaRoute list[CTA_MAX_ROUTE]; int n = 0;
    if (g->nsl.on && g->cta.on) {
        for (int w = 0; w < LINE_COUNT; w++) g->nsl.reach[w] = CTA_BLIND ? 0 : cta_reach(g->cta, w);
        for (int k = 0; k < NSL_MAX_TRAINS && n < CTA_MAX_ROUTE; k++) {
            const NslTrain& t = g->nsl.trains[k]; double f, v, l; int d; if (!nsl_train(g->nsl, k, f, d, v, l, t.way)) continue;
            if (t.clear || t.aside || m_min(f, f - d * l) > g->nsl.reach[t.way]) continue;
            const RouteData& rd = nsl_way(k); Frame fr; if (!(d < 0 && route_alt_frame(rd, f, fr))) { fr = route_frame(rd, f); if (d < 0) fr.p = fr.p + fr.r * route_southbound(rd, f); }
            list[n++] = CtaRoute{t.way, d, f, l, t.vr, t.stop, fr.p};
        }
    }
    cta_route_trains(g->cta, list, n, clear);
}
static double nsl_room(int way, int dir, double s, double len, double v, double look) { return cta_ahead(g->cta, way, dir, s, len, v, look); }
static bool nsl_free(int way, int dir, double s, double len) { return cta_free(g->cta, way, dir, s, len); }
// ---- speed restrictions ----
// The North Shore Line had no general speed limit, only restrictions at named places (Employee
// Time Table No. 58, 1 January 1956, the nearest found to 1950; a few figures of December 1950
// from J. Horachek in Trains, November 1982). On the 'L' its trains ran under the Rapid Transit's
// rules. What is shown is the lower of the restriction where the train is and a curve restriction
// worked out from the track's own radius: the 'L' had curve speeds, but no table of them was found.
// Sources and what is ASSUMED: docs/REFERENCES.md, "Speeds". 0: no restriction.
struct Zone { double to; float nsl, cta; };               // up to this place (m beyond Howard), mph for a North Shore train and for 'L' cars
static const Zone ZONES[] = {
    {-18250, 35, 45},       // Roosevelt Road to the Loop: North Shore trains "not beyond the full series point" (ASSUMED to mean about 35 mph)
    {-16650, 15, 15},       // round the Loop (ASSUMED: no figure found)
    { -6500, 35, 45},       // to Wilson Avenue: series running still
    {  -100, 45, 45},       // Wilson Avenue to Howard Street: 45 mph
    {118240,  0,  0},       // Howard Street to Oklahoma Avenue, Milwaukee: no restriction but at the places below
    {119290, 30, 30},       // Oklahoma Avenue to Harrison Avenue. From the schedule: trains passed Austin, Oklahoma and Harrison a minute apart (1.4 miles in two minutes), so not at the yard limits' 15 mph
    {123440, 25, 25},       // in the streets of Milwaukee: "series only on the street" (ASSUMED to mean about 25 mph: the Electroliner was given 13 minutes for 2.8 miles with three stops; one was logged at 40 downhill)
    {   1e9, 10, 10},       // into the terminal: 4 mph over its switches (taken as 10 for the last 300 m)
};
struct Spot { double a, b; float north, south; };          // from, to (m beyond Howard); mph northbound and southbound, 0 none
static const Spot SPOTS[] = {
    {  6070,   6570, 35, 35},       // the curve at Oakton Street, Skokie
    {  7420,   7870,  0, 40},       // Dempster Street to Niles Center Road, southbound only
    { 33770,  33970, 40, 40},       // Tower KO: the Chicago & North Western's crossing
    { 35870,  37820, 30, 30},       // South Upton Junction to Lake Bluff
    { 41710,  42110, 15, 15},       // North Chicago Junction: through the switches and both curves (0.2.5: the line is laid on its true curves here, and is 40 m longer from here north)
    { 46550,  46750, 10, 10},       // Edison Court, Waukegan, across Washington Street: 10 mph in December 1950 (20 by 1956)
    { 71040,  71190, 40, 40},       // Kenosha: the Chicago & North Western's crossing (40 in 1950, 50 for passenger trains by 1956)
    { 85670,  85810, 50, 50},       // Racine: the Milwaukee Road's crossing
    { 86930,  87030, 20, 20},       // Racine: across Lindermann Avenue
    {104800, 104940, 50, 50},       // Ryan: the Chicago & North Western's crossing
    {117210, 117410, 30, 20},       // Austin
    {118140, 118290, 15, 30},       // Oklahoma: northbound at restricted speed onto the double track, southbound 30
};
// A line's own part (the Evanston 'L', Howard to Linden): 'L' running, 45 mph as on the North Side main line north of Wilson
// (ASSUMED: no figure for the Evanston line was found), and 15 mph over the last 150 m into the terminal's track. Beyond
// Linden, the North Shore's own line: 15 mph through Linden, round into Greenleaf Avenue and along it ("Fifteen (15) miles per
// hour on Greenleaf Ave.": its rule book, CERA Bulletin 107), and 35 on its right of way beside the C&NW (ASSUMED).
static double zone_limit(const RouteData& rd, double s, int dir, bool cta) {          // cta: for a train of 'L' cars
    if (!line_on_main(s)) {
        const double ce = line_cta_end(), end = cta && ce > 0 ? ce : route_length(rd);
        double mph = 45;
        if (ce > 0 && s > ce - 150) {
            mph = s < ce + 150 ? 15 : 35;
            const float* runs = nullptr; int nr = line_streets(&runs);
            for (int i = 0; i < nr; i++) if (s > runs[i * 4] - 150 && s < runs[i * 4 + 1] + 100) mph = 15;
        }
        if (s > end - 150) mph = 15;
        return mph * 0.44704;
    }
    double d = s - ROUTE_HOWARD; int k = 0;
    while (d > ZONES[k].to) k++;
    double mph = cta ? ZONES[k].cta : ZONES[k].nsl;
    for (const Spot& sp : SPOTS) if (d >= sp.a && d <= sp.b) { double m = dir > 0 ? sp.north : sp.south; if (m > 0 && (mph == 0 || m < mph)) mph = m; }
    return mph > 0 ? mph * 0.44704 : 1e9;
}
// The restrictions' signs. The timetable: "indicated by diagonal signs, showing letters 'S.R.' and
// figures denoting maximum speed in miles per hour"; a 1960 log notes "SR 30" and "SR 35" at the
// permanent ones too. Nothing more was found: the board (a square set on its corner, yellow with
// black letters, on a post to the right of the track, 150 m before the restriction) is ASSUMED
// from general practice. No sign marks a restriction's end.
// Each board is a small model of its own, set where it stands (built into one mesh for the whole
// line, 150 km from that mesh's origin the lettering fought the board: the coordinates were good
// to a centimetre and a half there). Its local frame is the block signals': the face to +z.
struct SpeedBoard { double s; int dir, mph; };
static SpeedBoard BOARDS[64]; static int NBOARDS = -1;
static void speed_board_mesh(int mph) {
    static const char* const G[12] = {"0020240400", "1014", "042422020020", "04242000 0222", "040222 2420", "240402222000", "240400202202", "042420", "0020240400 0222", "220204242000", "240402222000", "0004242202 1220"};   // 0-9, S, R on a grid 2 wide, 4 high
    const Col yellow = rgb(0.86, 0.72, 0.16), black = rgb(0.06, 0.06, 0.07), back = rgb(0.30, 0.30, 0.31), postc = rgb(0.22, 0.22, 0.22);
    MeshBuilder mb;
    const V3 x = {-1, 0, 0}, y = {0, 1, 0}, n = {0, 0, 1};                 // x: to the right as the motorman sees it
    const V3 c = {0, 2.9, 0.06}; const double h = 0.62;
    sbox(mb, V3{-0.05, 0, -0.05}, V3{0.05, 2.9, 0.05}, postc);
    mb.quad(c - x * h, c - y * h, c + x * h, c + y * h, yellow);
    V3 cb = c - n * 0.05; mb.quad(cb + x * h, cb - y * h, cb - x * h, cb + y * h, back);
    auto word = [&](const char* w, V3 o, double u) {                        // o: the word's lower left; u: the size of a grid unit
        for (; *w; w++, o = o + x * (3.1 * u)) {
            const char* gp = G[*w == 'S' ? 10 : *w == 'R' ? 11 : *w - '0']; bool have = false; V3 prev = o;
            for (; *gp; gp += (*gp == ' ' ? 1 : 2)) {
                if (*gp == ' ') { have = false; continue; }
                V3 q = o + x * ((gp[0] - '0') * u) + y * ((gp[1] - '0') * u) + n * 0.02;
                if (have) { V3 d = normalize(q - prev), e = cross(n, d) * (u * 0.28); mb.quad(prev - d * (u * 0.2) - e, q + d * (u * 0.2) - e, q + d * (u * 0.2) + e, prev - d * (u * 0.2) + e, black); }
                prev = q; have = true;
            }
        }
    };
    char fig[4]; int k = 0; if (mph >= 10) fig[k++] = (char)('0' + mph / 10); fig[k++] = (char)('0' + mph % 10); fig[k] = 0;
    word("SR", c - x * 0.21 + y * 0.10, 0.058);
    word(fig, c - x * (k == 2 ? 0.255 : 0.10) - y * 0.36, 0.085);
    g->srBoard[mph / 5] = mb.finish();
}
static void speed_board_list() {      // (the main line's, all of them north of Howard Street, whichever line is driven)
    NBOARDS = 0;
    auto add = [&](double s, int dir, int mph) {
        if (s < 60 || s > route_length(line_route_of(LINE_MAIN)) - 60 || NBOARDS >= 64 || mph < 5 || mph > 75) return;
        // not on a station's platform (its post stood in the middle of one): before the platform's near end instead
        const SceneData& sc_ = line_scene_of(LINE_MAIN);
        for (int i = 0; i < sc_.nstations; i++) {
            const SceneStation& st = sc_.stations[i];
            if (station_recorded(st)) {      // (a station with a record: its platforms as they lie, src/scene.h)
                const double a = m_min(st.east.b > st.east.a ? st.east.a : st.west.a, st.west.b > st.west.a ? st.west.a : st.east.a), b = m_max(st.east.b, st.west.b);
                if (s > a - 4 && s < b + 4) s = dir > 0 ? a - 8 : b + 8;
                continue;
            }
            double half = st.kind >= STATION_L && st.kind <= STATION_ALT_STOP ? 108 : 64; if (m_abs(s - st.s) < half) s = st.s - dir * (half + 4);
        }      // (an 'L' station's island platforms run up to 105 m either way)
        BOARDS[NBOARDS++] = {s, dir, mph};
        if (!g->srBoard[mph / 5].id) speed_board_mesh(mph);
    };
    for (const Spot& sp : SPOTS) {
        if (sp.north > 0) add(ROUTE_HOWARD + sp.a - 150, 1, (int)sp.north);
        if (sp.south > 0) add(ROUTE_HOWARD + sp.b + 150, -1, (int)sp.south);
    }
    for (int k = 4; ZONES[k].to < 1e8; k++) {                               // and where each of the Milwaukee restrictions begins, each way
        add(ROUTE_HOWARD + ZONES[k].to - 150, 1, (int)ZONES[k + 1].nsl);
        if (ZONES[k].nsl > 0) add(ROUTE_HOWARD + ZONES[k].to + 150, -1, (int)ZONES[k].nsl);
    }
}
static int weekday_of(int year, int doy);
// ---- The player's freight on the yards' tracks (after 0.2.82; src/freight_move.h) ----
// A run that begins at a yard begins standing on a yard track, and the player drives the train out over the yard's lead
// and its switches onto the main line. One that ends at a yard leaves the main line at the yard's switch and ends standing
// on its track there (at Racine by running past the crossover, backing through it and pulling into the interchange
// track). On such a move (g->mv) the train is where the move's line has it: the leg it is on, and how far along that leg
// its leading end is (the locomotive; the caboose on a leg that is backed over). The train's own s is then only the place
// along the line abreast of that end, for everything that asks where along the line the player is. Power moves the train
// along the leg whichever end leads: there is no reverser to throw. Where the move reverses, the train has only to be
// brought to a stand far enough along for its other end to be clear of the switch (fm_reverse_from): it is then on the
// next leg. The end of a leg is the end of the track for it: it is stopped there. The yard's speed is 10 mph (shown; not
// enforced, as no restriction is).
static int move_leg() { int first = 0; fm_legs(g->mv - 1, &first); return first + g->mvLeg; }
static Placement player_freight_car(const RouteData& rd, int car, int* kind, int* livery, double* mid) {
    const Train& t = g->train;
    if (!g->mv) return nsl_place_freight(rd, t.s, t.dir, g->freight - 1, car, kind, livery, mid);
    int n = 0; const FreightCar& f = freight_run_cars(g->freight - 1, &n)[car]; const int leg = move_leg(); const double len = train_len();
    *kind = f.kind; *livery = f.livery;
    if (mid) fm_point(leg, g->mvArc - (fm_leg_dir(leg) > 0 ? f.mid : len - f.mid), mid);
    return fm_place(leg, g->mvArc, len, f);
}
// the track `ahead` metres in front of the locomotive (behind it if negative), as train_frame gives it on the main line
static Frame move_frame(double ahead) {
    const int leg = move_leg(), d = fm_leg_dir(leg); const double len = train_len();
    const double u = d > 0 ? g->mvArc + ahead : g->mvArc - len - ahead;
    const V3 p = fm_point(leg, u), q = fm_point(leg, u + d * 2.0);
    Frame f; f.p = p; f.t = normalize(q - p); f.r = normalize(cross(f.t, V3{0, 1, 0})); f.u = cross(f.r, f.t);
    return f;
}
// is any of it within `reach` of p in plan, or will its leading end be within `seconds`
static bool player_move_near(V3 p, double reach, double seconds) {
    const int leg = move_leg(); const double len = train_len(), v = m_abs(g->train.v), ahead = v > 0.2 ? m_max(v * seconds, 30.0) : 0;
    const double a = g->mvArc - len, b = m_min(g->mvArc + ahead, m_max(fm_leg_length(leg), g->mvArc));
    const int n = (int)((b - a) / 4.0) + 2;
    for (int q = 0; q <= n; q++) { const V3 w = fm_point(leg, a + (b - a) * q / n); if ((w.x - p.x) * (w.x - p.x) + (w.z - p.z) * (w.z - p.z) < reach * reach) return true; }
    return false;
}
Placement sim_player_freight_car(int car, int* kind, int* livery) { return player_freight_car(*g->world.route, car, kind, livery, nullptr); }
// the train has run `ran` metres along its leg in this step
static void player_move_step(double ran) {
    Train& t = g->train; const int mv = g->mv - 1, leg = move_leg(); const double len = train_len();
    int first = 0; const int nl = fm_legs(mv, &first); const bool last = g->mvLeg == nl - 1;
    double a0, a1; fm_leg_run(mv, g->mvLeg, len, g->mvIn, &a0, &a1);
    const double L = fm_leg_length(leg);
    g->mvArc += ran;
    if (g->mvArc < len) { g->mvArc = len; if (t.v < 0) t.v = 0; }             // (it does not roll back off the leg's beginning)
    if (last && !g->mvIn && g->mvArc >= a1) {                                  // out on the main line: on from here as any train
        double s = 0; fm_point(leg, m_min(g->mvArc, L), &s); t.s = s; g->mv = 0; return;
    }
    const double end = last ? a1 : L;
    if (g->mvArc >= end) { g->mvArc = end; t.v = 0; if (t.lever > 0) t.lever = 0; }      // the end of its track: it stands
    if (!last && t.v == 0 && g->mvArc >= fm_reverse_from(mv, g->mvLeg, len) - 0.5) { g->mvArc = fm_reversed(mv, g->mvLeg, g->mvArc, len); g->mvLeg++; }      // clear of the switch and standing: the other end leads from here
    else if (last && g->mvIn && t.v == 0 && g->mvArc > a1 - 90) g->mvDone = true;      // in the yard: its run is over
    double s = 0; fm_point(move_leg(), g->mvArc, &s); t.s = s;
}
// What the player is told on a move, for the notice the page shows (HUD_ORDER, after the dispatcher's own 1 to 3):
//   4 in the yard, the main line clear: out at 10 mph (dist: how far to the main line)
//   5 in the yard, standing: wait, a train is due on the main line (no: which, if known)
//   6 on the main line, its yard's switch ahead (dist: how far)
//   7 run on past the crossover and stop (dist: how much further; 0: far enough, stop)
//   8 back through the crossover and stop (the same)
//   9 into the yard track at 10 mph (dist: how far to where it is to stand)
static int player_move_notice(const RouteData& rd, double* dist, int* no) {
    const Train& t = g->train; *dist = 0; *no = 0;
    if (!g->mv) {
        if (g->mvEnd && !g->mvDone) { const double d = (g->mvEndS - t.s) * t.dir; if (d > 0 && d < 1600) { *dist = d; return 6; } }
        return 0;
    }
    const int mv = g->mv - 1, leg = move_leg(); const double len = train_len();
    int first = 0; const int nl = fm_legs(mv, &first); const bool last = g->mvLeg == nl - 1;
    double a0, a1; fm_leg_run(mv, g->mvLeg, len, g->mvIn, &a0, &a1);
    if (!g->mvIn) {
        // How far to the main line: to where the leading end first stands on one of the line's own two tracks, the yard's
        // switch. (Until 0.2.88 it was the distance to where the move ends, some way up the main line, and the notice
        // counted on long after the train had joined it.) Found once for a leg.
        static int ofLeg = -1; static double sw = 0;
        if (ofLeg != leg) { ofLeg = leg; sw = a1; int on = 0; for (double a = a0; a < a1; a += 1.0) { fm_point(leg, a, nullptr, &on); if (on) { sw = a; break; } } }
        *dist = m_max(m_min(sw, a1) - g->mvArc, 0.0);
        if (m_abs(t.v) < 0.3 && g->mvArc < a0 + 3) {                           // standing where the move begins: is the main line clear for it (asked twice a second)
            static double asked = -1; static bool ok = true; static int by = 0;
            if (g->time - asked > 0.5 || g->time < asked) { asked = g->time; ok = nsl_move_ok(g->nsl, rd, mv, len, false, t.dir, g->clock, weekday_of(g->year, g->dayOfYear), g->dstHours > 0, &by); }
            *no = by; return ok ? 4 : 5;
        }
        return 4;
    }
    if (g->mvDone) return 0;
    if (!last) { *dist = m_max(fm_reverse_from(mv, g->mvLeg, len) - g->mvArc, 0.0); return fm_leg_dir(leg) > 0 ? 7 : 8; }
    *dist = m_max(a1 - g->mvArc, 0.0);
    return 9;
}
// round a curve: what gives about 1.3 m/s2 sideways (cant and what a passenger will bear), in steps of 5 mph, never under 10
static double curve_limit(const RouteData& rd, double s, int dir) {
    Train a = {}; a.dir = dir; a.s = s;
    V3 t0 = train_frame(a, rd, -30).t, t1 = train_frame(a, rd, 30).t;         // over 60 m: a kink in the surveyed line is no curve
    return limit_curve(t1.x - t0.x, t1.z - t0.z);                             // (src/limits.cpp: the one rule for every train and every track)
}
static double limit_at(const RouteData& rd, double s, int dir) {
    s = m_clamp(s, 20.0, route_length(rd) - 20);
    const double l = m_min(zone_limit(rd, s, dir, g->ctaCars != 0), curve_limit(rd, s, dir));
    if (!g->freight) return l;
    double a, top; freight_run_perf(g->freight - 1, &a, &top);      // (a freight: no more than its job is let run, whatever the line allows: 35 mph, a way freight 30, coal 25)
    return m_min(l, top);
}
// the same for a train of either class, whatever the player drives: what the computer-run trains keep on the line's own tracks (src/limits.h)
double sim_line_limit(const RouteData& rd, double s, int dir, int cls) {      // rd: the track of the line that is asked about (line.h, LineAs)
    s = m_clamp(s, 20.0, route_length(rd) - 20);
    return m_min(zone_limit(rd, s, dir, cls == LIM_CTA), curve_limit(rd, s, dir));
}
double sim_line_limit(double s, int dir, int cls) { return sim_line_limit(*g->world.route, s, dir, cls); }
// the limit over the whole train, and the next lower one ahead within 2 km (0: none) with the distance to it (src/limits.cpp, limit_line_ahead)
static void speed_limits(const RouteData& rd, const Train& t, double len, double& now, double& next, double& dist) {
    if (g->mv) { now = FM_SPEED; next = 0; dist = 0; return; }                // on the yards' tracks: 10 mph
    double a, top = 1e9; if (g->freight) freight_run_perf(g->freight - 1, &a, &top);      // (a freight: no more than its job is let run)
    limit_line_ahead(rd, t.s, len, t.dir, g->ctaCars ? LIM_CTA : LIM_NSL, top, now, next, dist);
    if (g->mvEnd && !g->mvDone && &t == &g->train) {                           // its yard's switch ahead: 10 mph from there
        const double d = (g->mvEndS - t.s) * t.dir;
        if (d > 0 && d < 2000 && FM_SPEED < now - 0.5 && (next <= 0 || d < dist)) { dist = d; next = FM_SPEED; }
    }
}
double sim_speed_limit() { return g->hud[HUD_LIMIT]; }
double sim_limit_at(double s, int dir) { return limit_at(*g->world.route, s, dir); }
// the same for a train of 'L' cars, whatever the player drives: what the computer-run CTA trains keep to
static double cta_limit_at(double s, int dir) { return sim_line_limit(s, dir, LIM_CTA); }

// Each direction has its own signals (odd numbers northbound, even southbound, at their own places): the next signal of signal i's own
// direction beyond it, the way its trains run; -1 if there is none
static int signal_beyond(const SceneData& sc, int i) {
    const int d = sc.signals[i].dir;
    for (int k = i + d; k >= 0 && k < sc.nsignals; k += d) if (sc.signals[k].dir == d) return k;
    return -1;
}
// Where the block of the last signal of a direction ends. Southbound the railroad's own signals end where its track joins the
// 'L' at Howard Street: from there to Roosevelt Road its trains run on the 'L', by that line's rules. The last southbound signal's
// block ran on without end, so that any North Shore train anywhere on the 'L' south of it, sixteen miles of line, held it at
// red and the one before it at yellow (the owner, 29 December 2026: "red signal at end of north shore line before howard
// street but no train ahead"; it came to be seen once the trains ahead were no longer taken off the line, 0.3.20).
static double signals_end(int line, double from, int dir) {
    if (dir > 0) return 1e9;
    return line == LINE_MAIN && from > ROUTE_HOWARD + 1 ? ROUTE_HOWARD : -1e9;
}
// what signal i shows trains of its own direction, 0 green, 1 yellow, 2 red: red with a train in the block beyond it (to the next signal
// of its direction), yellow with one in the block after. The player's own train counts where the signal is of its direction.
static int block_aspect_other(const SceneData& sc, int i, int line);
static int block_aspect(const SceneData& sc, int i, const Train& t) {
    const int d = sc.signals[i].dir;
    if (d != t.dir) return block_aspect_other(sc, i, LINE);
    double lo = t.dir > 0 ? t.s - train_len() : t.s, hi = lo + train_len();                 // what the train occupies
    const int j = signal_beyond(sc, i), k = j < 0 ? -1 : signal_beyond(sc, j);
    const double A = sc.signals[i].s, B = j < 0 ? signals_end(LINE, A, d) : sc.signals[j].s, C = j < 0 ? B : k < 0 ? signals_end(LINE, B, d) : sc.signals[k].s;      // this signal, the next, and the one after
    double a = A, b = B, c = C;
    if (d < 0) { a = -a; b = -b; c = -c; double l = -hi; hi = -lo; lo = l; }
    if (hi >= a && lo < b) return 2;
    // another North Shore train in the block ahead shows red too, and yellow in the one beyond
    if (nsl_occupies(g->nsl, LINE, d, m_min(A, B), m_max(A, B))) return 2;
    if (hi >= b && lo < c) return 1;
    if (nsl_occupies(g->nsl, LINE, d, m_min(B, C), m_max(B, C))) return 1;
    return 0;
}

int sim_block_aspect(int i) { return block_aspect(*g->world.scene, i, g->train); }
// a signal of the other track's direction, or of another line that is seen from the one driven: it answers to the other trains running that way on its line
static int block_aspect_other(const SceneData& sc, int i, int line) {
    const int dir = sc.signals[i].dir, j = signal_beyond(sc, i), k = j < 0 ? -1 : signal_beyond(sc, j);
    const double A = sc.signals[i].s, B = j < 0 ? signals_end(line, A, dir) : sc.signals[j].s, C = j < 0 ? B : k < 0 ? signals_end(line, B, dir) : sc.signals[k].s;
    if (nsl_occupies(g->nsl, line, dir, m_min(A, B), m_max(A, B))) return 2;
    if (nsl_occupies(g->nsl, line, dir, m_min(B, C), m_max(B, C))) return 1;
    return 0;
}

// Where the two signals of a crossing stand (k = 0, 1): one on each side of the
// tracks, on the right of the road as traffic approaches. However the road slants
// across, the mast and the whole lowered arm are kept clear of the trains.
const double SIGNAL_CLEAR = 2.9;      // from the nearest track centre
static void signal_stand(const RouteData& rd, const SceneData& scene, const SceneCrossing& c, int k, V3& o, V3& x, double& armLen) {
    V3 u; const double at = world_crossing_place(c, u); Frame f = route_frame(rd, at);
    double side = k ? -1 : 1;
    V3 toward = u * -side;                                                        // the way traffic approaches
    V3 right = normalize(cross(toward, V3{0, 1, 0}));
    armLen = c.width / 2 + 0.8;
    double off = c.width / 2 + 1.0, ur = dot(u, f.r), rr = dot(right, f.r);
    if (m_abs(ur) < 0.15) ur = ur < 0 ? -0.15 : 0.15;                             // a road almost along the track
    // going out this side of the crossing takes us to the right of the track, or to the left
    bool toRight = ur * side > 0;
    double mastLat = off * rr, tipLat = (off - armLen) * rr;                      // lateral position with no shift along the road
    double need = toRight ? SIGNAL_CLEAR - m_min(mastLat, tipLat) : -(TRACK_SPACING + SIGNAL_CLEAR) - m_max(mastLat, tipLat);
    double along = need / ur;                                                     // shift along the road to get clear
    if (along * side < 4) along = side * 4;                                       // and never closer than this to the middle
    x = right * -1.0;
    // on a curve the sums above are only nearly right: step further out along the road until
    // the mast and the tip of the lowered arm both measure clear of the tracks; and the mast off the
    // paving: up to 3 m further over, where its street bends there; if that does not do (a corner on the tracks), further out
    // (until 0.3.3 nothing kept it off: 61 of the 166 masts stood in a roadway)
    // (not yet published) ... and clear of every other track as drawn there, as far from its middle as from ours, where that takes the mast no more than SIGNAL_OUT further out along the
    // street than our own tracks have it. Nothing had asked: at 52nd Street, Kenosha (61.48 mi), the east mast stood between the rails of the siding 4.5 m outside our track; it stands 4 m
    // further out now, beyond the siding, and the gate guards all three tracks. Where no such place is that near (Glen Rock Avenue, 45.43 mi: two yard tracks on the slant with the
    // mouth of another street beyond them) the mast stays where our own tracks have it, and a crossbuck stands beyond the tracks outside it (src/world.cpp, build_crossing).
    const double SIGNAL_OUT = 10.0;
    auto stand = [&](bool others, double& al) {                                  // by our own tracks alone, or by the other tracks as well: where, and how far along the street
        double of = off; al = along; V3 q0 = f.p + u * al + right * of;
        for (int tries = 0, over = 0; tries < 80; tries++) {
            bool clear = true;
            V3 pts[2] = {q0, q0 - right * armLen};
            for (V3 q : pts) { double qs, lat; route_locate(rd, q.x, q.z, qs, lat); if (!(lat > SIGNAL_CLEAR - 0.1 || lat < -(TRACK_SPACING + SIGNAL_CLEAR - 0.1))) clear = false; }
            if (clear && others && world_tracks_clear(rd, pts, 2, 1.5) < SIGNAL_CLEAR - 0.1) clear = false;
            const bool paved = clear && world_in_roadway(scene, (int)(at / SECTION_LEN), q0.x, q0.z);
            if (clear && !paved) break;
            if (paved && over < 12) { over++; of += 0.25; }
            else { al += side * 0.5; if (over == 12) { over++; of -= 3; } }
            q0 = f.p + u * al + right * of;
        }
        return q0;
    };
    double alOwn, alAll; o = stand(false, alOwn);
    if (!WORLD_XT_OLD) { const V3 with = stand(true, alAll); if ((alAll - alOwn) * side <= SIGNAL_OUT) o = with; }
}
// (worked out once for each: neither the streets nor the tracks move)
Placement signal_place(const RouteData& rd, const SceneCrossing& c, int k, double& armLen) {
    const int i = (int)(&c - g->world.scene->cross); Crossing::Mast one = {}, &m = i >= 0 && i < MAX_CROSSINGS ? g->crossings[i].mast[k] : one;
    if (!m.known) { signal_stand(rd, *g->world.scene, c, k, m.o, m.x, m.len); m.known = true; }
    armLen = m.len; V3 o = m.o; o.y = world_stand(rd, o.x, o.z);
    return {o, m.x, {0, 1, 0}, cross(m.x, V3{0, 1, 0})};
}
static int own_crossings() { const int n = g->world.scene->ncross; return n < MAX_CROSSINGS ? n : MAX_CROSSINGS; }
// The other lines' (line.h, OtherRailway), one after another: the j-th of them all, and the line it is on (the whose-th)
static int other_crossings() { int n = 0; const int room = MAX_CROSSINGS - own_crossings(); for (int k = 0; k < OTHER_RAIL.lines; k++) n += OTHER_RAIL.of[k].ncross; return n < room ? n : room; }
static const SceneCrossing& other_crossing(int j, int& whose) { whose = 0; while (j >= OTHER_RAIL.of[whose].ncross) j -= OTHER_RAIL.of[whose++].ncross; return OTHER_RAIL.of[whose].cross[j]; }
static Placement other_signal(int j, int k, double& armLen) {
    Crossing::Mast& m = g->crossings[own_crossings() + j].mast[k];
    if (!m.known) {
        int whose; const SceneCrossing& X = other_crossing(j, whose); const OtherLine& O = OTHER_RAIL.of[whose]; auto stand = [&](const World&) { signal_stand(*O.rd, *O.sc, X, k, m.o, m.x, m.len); };
        if (X.s >= O.own) world_as(g->world, whose, stand); else stand(g->world);
        m.o.y = world_stand(*g->world.route, m.o.x, m.o.z); m.known = true;
    }
    armLen = m.len; return {m.o, m.x, {0, 1, 0}, cross(m.x, V3{0, 1, 0})};
}
bool sim_crossing(int i, Frame& f) {
    const int n = own_crossings(); if (i >= n + other_crossings()) return false;
    if (i < n) { f = route_frame(*g->world.route, g->world.scene->cross[i].s); return true; }
    int whose; const double s = other_crossing(i - n, whose).s; f = route_frame(*OTHER_RAIL.of[whose].rd, s); return true;
}
bool sim_other_crossing(int j, OtherCross& o) {
    if (!g || j < 0 || j >= other_crossings()) return false;
    int whose; const double s = other_crossing(j, whose).s; const RouteData& rd = *OTHER_RAIL.of[whose].rd; const Frame f = route_frame(rd, s); o.at = f.p + f.r * (route_southbound(rd, s) / 2); o.along = f.t; o.across = f.r; o.index = own_crossings() + j;
    for (int k = 0; k < 2; k++) o.gate[k] = other_signal(j, k, o.len[k]);
    return true;
}
// (for the world: a crossing's crossbucks stand where a track lies beyond its gates, src/world.cpp)
static bool gate_mast(const World& w, const SceneCrossing& c, int k, V3& at) {
    if (!g || &w != &g->world || &c < w.scene->cross || &c >= w.scene->cross + w.scene->ncross) return false;
    double len; at = signal_place(*w.route, c, k, len).o; return true;
}

// the CTA's trains the computer runs that are on the driven line's own part, beyond where it leaves the main line (none on the main line)
struct OwnTrain { double f, v, l; int d; };
static int own_trains(OwnTrain* o) { int n = 0; if (LINE != LINE_MAIN) for (int k = 0; k < CTA_MAX_TRAINS; k++) if (cta_on_line(g->cta, k, o[n].f, o[n].d, o[n].v, o[n].l)) n++; return n; }
// Does a train hold a crossing at s: its front so far along the line, running that way at v, so long
static bool crossing_near(double s, double front, int dir, double v, double len) {
    double ahead = (s - front) * dir, warn = m_max(v * 25, 120);
    // (after 0.2.98) a train standing within 30 m of the street, at Edison Court's platform, keeps the gates down: they take 10 s, and it is there in 8
    return (v > 0.5 && ahead > 0 && ahead < warn) || (ahead <= 30 && ahead > -(len + 15));
}
static void gates_go(Crossing& c, bool on, double dt) {
    if (on && !c.active) c.since = g->time;
    c.active = on;
    if (g->crossNew) c.gate = on;                    // (a run begins with the gates as the trains have them: the player's in the first step, the others in the second)
    if (on) { if (g->time - c.since > 3) c.gate = m_min(c.gate + dt / 7, 1); }
    else c.gate = m_max(c.gate - dt / 6, 0);
}
static V3 crossing_middle(const RouteData& rd, double s) { const Frame f = route_frame(rd, s); double sb = route_southbound(rd, s); if (sb >= TRACK_ABSENT) sb = 0; return f.p + f.r * (sb / 2); }      // (between a line's two tracks there)
// (not yet published) Does a train of the Chicago & North Western's hold the gates of the i-th crossing, at s of the line rd: its track runs through the same crossing, beside ours, and its trains bring the gates down too (ASSUMED: one set of gates for both roads' tracks, where theirs is within 26 m of the middle of ours)
static bool cnw_at_gate(int i, const RouteData& rd, double s) {
    Sim::CnwGate& q = g->cnwGate[i];
    if (q.n < 0) { int cs[3]; double ar[3]; q.n = (signed char)cnw_passes(crossing_middle(rd, s), 26.0, cs, ar, 3); for (int k = 0; k < q.n; k++) { q.course[k] = (short)cs[k]; q.arc[k] = (float)ar[k]; } }
    for (int k = 0; k < q.n; k++) if (cnw_on(g->cnw, q.course[k], q.arc[k], 25.0)) return true;
    return false;
}
// (after 0.2.82) Is a freight on the yards' tracks, which are the main line's, on the crossing at s of a line or beside it within the gates, or will it be in 25 s
static bool yard_at_gate(int line, double s) {
    for (int k = 0; line == LINE_MAIN && k < NSL_MAX_TRAINS; k++) if (nsl_on_move(g->nsl, k, nullptr, nullptr) && m_abs(g->nsl.trains[k].s - s) < 900 && nsl_move_near(g->nsl, k, crossing_middle(line_route_of(line), s), 13.0, 25.0)) return true;
    return false;
}
static void crossings_step(double dt) {
    const SceneData& sc = *g->world.scene;
    const Train& t = g->train;
    static OwnTrain ct[CTA_MAX_TRAINS + NSL_MAX_TRAINS]; const int nct = own_trains(ct);
    for (int i = 0; i < sc.ncross && i < MAX_CROSSINGS; i++) {
        Crossing& c = g->crossings[i];
        auto near = [&](double front, int dir, double v, double len) { return crossing_near(sc.cross[i].s, front, dir, v, len); };
        bool on = g->mv ? false : near(t.s, t.dir, t.v, train_len());
        if (g->mv && m_abs(t.s - sc.cross[i].s) < 900) {      // (after 0.2.82) the player's freight on the yards' tracks: as the computer's, below
            on = player_move_near(crossing_middle(*g->world.route, sc.cross[i].s), 13.0, 25.0);
        }
        for (int k = 0; k < NSL_MAX_TRAINS && !on; k++) { double f, v, l; int d; if (nsl_train(g->nsl, k, f, d, v, l)) on = near(f, d, v, l); }     // the other North Shore trains too
        for (int k = 0; k < nct && !on; k++) on = near(ct[k].f, ct[k].d, ct[k].v, ct[k].l);      // and the CTA's, on a line's own part
        gates_go(c, on || yard_at_gate(LINE, sc.cross[i].s) || cnw_at_gate(i, *g->world.route, sc.cross[i].s), dt);
    }
    // and those of the other lines that are seen from here, for the trains there
    for (int j = 0, was = -1, nt = 0; j < other_crossings(); j++) {
        int whose; const SceneCrossing& X = other_crossing(j, whose); const OtherLine& O = OTHER_RAIL.of[whose]; bool on = false;
        if (whose != was) {
            was = whose; nt = 0; for (int k = 0; k < CTA_MAX_TRAINS; k++) if (cta_on_other(g->cta, k, O.line, ct[nt].f, ct[nt].d, ct[nt].v, ct[nt].l)) nt++;
            for (int k = 0; k < NSL_MAX_TRAINS; k++) if (nsl_train(g->nsl, k, ct[nt].f, ct[nt].d, ct[nt].v, ct[nt].l, O.line)) nt++;
        }
        for (int k = 0; k < nt && !on; k++) on = crossing_near(X.s, ct[k].f, ct[k].d, ct[k].v, ct[k].l);
        gates_go(g->crossings[own_crossings() + j], on || yard_at_gate(O.line, X.s) || cnw_at_gate(own_crossings() + j, *O.rd, X.s), dt);
    }
    if (g->crossNew) g->crossNew--;
}

// Where the front of the train stands for a stop at each open station, in order along
// the line. Stations as of 1950: the local stops between were closed in 1948.
static int MARK_KIND[MAX_STOPS];
static double MARK_SOUTH[MAX_STOPS];      // where the front of a southbound train stands there, by the station's record (0: 40 m short of the northbound train's place, src/scene.h)
// The stops of the run being driven (the page sends them: a scheduled run's calls, or every station of a free run), and
// whether their stop areas are drawn; the next stop the HUD gives is the next of these
static bool saOn, saFlag[MAX_STOPS];
static int NO_STOP_AT[2] = {-1, -1};      // the marks where the driven freight joins or leaves the main line by a yard move: no stop strip there
static int station_marks(double* mark) {
    const SceneData& sc = *g->world.scene;
    int n = 0;
    if (g->freight) {
        // A freight: the stations north of Howard Street (it does not go on the 'L'), and among them, in order along the
        // line, the places its jobs begin and end (src/freight_run.cpp). The page's list for the freight is made the same
        // way (web/electroliner.js; web/freight.json has the places).
        int fp = 0; const int nfp = freight_points();
        for (int i = 0; i <= sc.nstations; i++) {
            const double s = i < sc.nstations ? sc.stations[i].s : 1e18;
            while (fp < nfp && freight_point_s(fp) < s && n < MAX_STOPS) { MARK_KIND[n] = -1; mark[n++] = freight_point_s(fp++); }
            if (i == sc.nstations) break;
            const int k = sc.stations[i].kind;
            if (s > ROUTE_HOWARD + 500 && n < MAX_STOPS && (k == STATION_MAIN || k == STATION_STOP || k == STATION_STREET || k == STATION_TERMINAL || k == STATION_LOCAL || k == STATION_HALT)) { MARK_KIND[n] = k; mark[n++] = g->train.dir < 0 ? station_south(sc.stations[i]) : s; }
        }
        return n;
    }
    for (int i = 0; i < sc.nstations && n < MAX_STOPS; i++) {
        int k = sc.stations[i].kind, n0 = n;
        if (k == STATION_MAIN || k == STATION_STOP || k == STATION_STREET || k == STATION_TERMINAL) mark[n++] = sc.stations[i].s;
        if ((g->coachCars || g->ctaCars) && (k == STATION_LOCAL || k == STATION_HALT)) mark[n++] = sc.stations[i].s;      // a train of coaches may be a local: it has the local stations too
        if (k == STATION_L_STOP || k == STATION_ALT_STOP || (g->ctaCars && k == STATION_L)) mark[n++] = sc.stations[i].s + 12;   // the 'L' stations are placed by the middle of their platforms; a CTA train has them all
        if (n > n0) { MARK_KIND[n0] = k; MARK_SOUTH[n0] = sc.stations[i].south; }
    }
    if (g->train.dir < 0) for (int i = 0; i < n; i++) mark[i] = MARK_SOUTH[i] > 0 ? MARK_SOUTH[i] : mark[i] - 40;      // the other way, the front is at the platform's other end (a station with a record: where the record has it)
    return n;
}
// Beyond the ground that is modelled the land runs on flat to the horizon west of the lake, and the lake at its own level east
// of its shore: two great sheets that meet where the westernmost of its water lies, row by row (shore_west, src/shore_land.cpp;
// until 0.3.55 a disc about the camera, and the lake's sheet 0.4 m over it: 4.4 m too high). The lake's runs on under the land
// for SHEET_UNDER, so that no gap shows at its edge. South of the land (shore_land.h) the plain lies at PLAIN_TOP, a little under
// Chicago's streets; under the land, from there north, below the lake's own level, so that it comes through in no river's valley.
// West of the land it is as high as that is there on the average (shore_plain), from PLAIN_UNDER within its last edge on, and from there it goes down, under the land, to the low one.
// Both are drawn with the horizon, from 120 m off (sim_draw): close about an eye that
// is flown over the open lake a square of it lies at the lake's own level, NEAR_LAKE to each side; over the western plain likewise.
const double NEAR_LAKE = 450, SHEET_UNDER = 300, PLAIN_UNDER = 550, PLAIN_DOWN = 400, PLAIN_TOP = SKYLINE_GROUND - 1.2, PLAIN_LOW = LAKE_SURFACE - 0.5;
static double plain_level(double z) { const double t = m_clamp((z - SHORE_ENDS[5] + 900) / 600, 0, 1); return PLAIN_LOW + (PLAIN_TOP - PLAIN_LOW) * t * t * (3 - 2 * t); }
static void build_far_ground() {
    if (g->farGround.id) { mesh_free(g->farGround); mesh_free(g->farLake); mesh_free(g->nearLake); mesh_free(g->nearPlain); }
    bool snow = g->world.season.snow;
    Col land = snow ? rgb(0.84, 0.86, 0.90) : fields_far(), water = snow ? rgb(0.695, 0.77, 0.81) : rgb(0.17, 0.31, 0.40);      // as world_water_colour()
    MeshBuilder mb, lk; double north, south; world_shore_span(north, south); const RouteData& rd = line_route(); const double WIDE = 70000;
    auto rows = [&](double z0, double x0, double z1, double x1) {
        const double y0 = plain_level(z0) - PLAIN_TOP, y1 = plain_level(z1) - PLAIN_TOP, FAR_W = -WIDE - 20000; double w0, w1; const double h0 = shore_plain(z0, &w0) - PLAIN_TOP, h1 = shore_plain(z1, &w1) - PLAIN_TOP; const bool two = m_max(w0, w1) < 1e8;
        auto sheet = [&](double a0, double a1, double p0, double p1, double b0, double b1, double q0, double q1) { mb.quad(V3{a1, p1, z1}, V3{b1, q1, z1}, V3{b0, q0, z0}, V3{a0, p0, z0}, land); };
        if (two) { w0 += PLAIN_UNDER; w1 += PLAIN_UNDER; sheet(FAR_W, FAR_W, h0, h1, w0, w1, h0, h1); sheet(w0, w1, h0, h1, w0 + PLAIN_DOWN, w1 + PLAIN_DOWN, y0, y1); }
        sheet(two ? w0 + PLAIN_DOWN : FAR_W, two ? w1 + PLAIN_DOWN : FAR_W, y0, y1, x0, x1, y0, y1);
        lk.quad(V3{x1 - SHEET_UNDER, 0, z1}, V3{WIDE, 0, z1}, V3{WIDE, 0, z0}, V3{x0 - SHEET_UNDER, 0, z0}, water);
    };
    double x = shore_west(rd, north, north + 200); rows(north - WIDE, x, north, x);
    for (double z = north; z < south;) { const double to = m_min(z + 200, south), xt = to < south ? shore_west(rd, to - 100, to + 100) : x; rows(z, x, to, xt); z = to; x = xt; }
    rows(south, x, south + WIDE, x); lk.quad(V3{-WIDE - 20000, -3, south + WIDE}, V3{WIDE, -3, south + WIDE}, V3{WIDE, -3, north - WIDE}, V3{-WIDE - 20000, -3, north - WIDE}, water);      // (and one more 3 m below it all, in the water's colour, so that no bright speck of sky shows where two rows meet)
    g->farGround = mb.finish(); g->farLake = lk.finish();
    MeshBuilder nl; for (int k = 0; k < 2; k++) nl.quad(V3{-NEAR_LAKE, -2.0 * k, NEAR_LAKE}, V3{NEAR_LAKE, -2.0 * k, NEAR_LAKE}, V3{NEAR_LAKE, -2.0 * k, -NEAR_LAKE}, V3{-NEAR_LAKE, -2.0 * k, -NEAR_LAKE}, water);
    g->nearLake = nl.finish();
    nl.quad(V3{0, 0, 1}, V3{1, 0, 1}, V3{1, 0, -1}, V3{0, 0, -1}, land); g->nearPlain = nl.finish();
}
// After dark, now and then, a woman in a long white dress in one of the cemeteries: pale and see-through, with a faint
// blue-green light about her. Five strengths of each mesh, for fading her in and out.
static u8 ghost_alpha(double a) { int b = (int)(m_clamp(a, 0, 1) * 255 + 0.5); return (u8)(b == 1 ? 2 : b); }     // (1/255 would read as a lamp)
static void ghost_figure(MeshBuilder& mb, double k) {        // x across, y up, z to her back: she looks along -z
    const double TAU = 6.2831853;
    auto col = [&](double a) { Col c = rgb(0.72, 0.86, 1.0); c.a = ghost_alpha(a * k * 0.75); return c; };
    // rings joined into a band: each ring's height, half widths across and front to back, its centre's offset back, and its
    // strength; th0..th1 the part of the round drawn (0 at her back); folds, and a train trailing behind
    auto band = [&](int nr, const double* y, const double* rx, const double* rz, const double* zc, const double* a, int nseg,
                    double th0, double th1, double folds, const double* fold, const double* trail) {
        const bool closed = th1 - th0 > 6.28; const int cols = closed ? nseg : nseg + 1;
        u32 first = 0;
        for (int r = 0; r < nr; r++)
            for (int j = 0; j < cols; j++) {
                const double th = th0 + (th1 - th0) * j / nseg, c = m_cos(th), s = m_sin(th);
                const double f = 1 + (fold ? fold[r] * m_sin(folds * th) : 0), tb = trail && c > 0 ? trail[r] * c * c : 0;
                const double shade = fold ? 0.80 + 0.20 * (0.5 + 0.5 * m_sin(folds * th)) : 1.0;
                const u32 v = mb.vert(V3{rx[r] * f * s, y[r], zc[r] + rz[r] * f * c + tb}, V3{s, 0, c}, col(a[r] * shade));
                if (r == 0 && j == 0) first = v;
            }
        for (int r = 0; r + 1 < nr; r++)
            for (int j = 0; j < nseg; j++) {
                const u32 a0 = first + (u32)(r * cols + j), a1 = first + (u32)(r * cols + (closed ? (j + 1) % nseg : j + 1)), b0 = a0 + (u32)cols, b1 = a1 + (u32)cols;
                mb.tri(a0, a1, b1, true); mb.tri(a0, b1, b0, true);
            }
    };
    {   // the skirt, from the waist to a hem that thins away to nothing just above the ground: its folds deeper below, its train behind
        const double y[8] = {1.03, 0.95, 0.81, 0.63, 0.43, 0.24, 0.09, 0.02}, rx[8] = {0.135, 0.17, 0.21, 0.265, 0.325, 0.385, 0.43, 0.45};
        double rz[8], zc[8];
        for (int i = 0; i < 8; i++) { rz[i] = rx[i] * (i ? 0.86 : 0.78); zc[i] = 0; }
        const double a[8] = {0.36, 0.35, 0.33, 0.30, 0.26, 0.19, 0.09, 0.0};
        const double fold[8] = {0, 0.012, 0.025, 0.04, 0.055, 0.07, 0.08, 0.085}, trail[8] = {0, 0, 0, 0.02, 0.05, 0.09, 0.13, 0.16};
        band(8, y, rx, rz, zc, a, 28, 0, TAU + 0.01, 9, fold, trail);
    }
    {   // the bodice: waist, bust, shoulders, closing in to the neck
        const double y[7] = {1.03, 1.12, 1.22, 1.29, 1.355, 1.40, 1.445}, rx[7] = {0.135, 0.14, 0.158, 0.163, 0.185, 0.165, 0.055};
        const double rz[7] = {0.105, 0.105, 0.122, 0.125, 0.105, 0.09, 0.048}, zc[7] = {0, 0, -0.008, -0.01, 0, 0.005, 0}, a[7] = {0.36, 0.36, 0.37, 0.37, 0.36, 0.35, 0.36};
        band(7, y, rx, rz, zc, a, 20, 0, TAU + 0.01, 0, nullptr, nullptr);
    }
    {   // the neck
        const double y[2] = {1.43, 1.53}, rx[2] = {0.045, 0.04}, rz[2] = {0.045, 0.042}, zc[2] = {0.005, 0.01}, a[2] = {0.38, 0.38};
        band(2, y, rx, rz, zc, a, 10, 0, TAU + 0.01, 0, nullptr, nullptr);
    }
    {   // the head
        double y[9], rx[9], rz[9], zc[9], a[9];
        for (int i = 0; i < 9; i++) { const double ph = -1.5707963 + 3.1415927 * i / 8; y[i] = 1.615 + 0.108 * m_sin(ph); rx[i] = 0.078 * m_cos(ph) + 0.001; rz[i] = 0.094 * m_cos(ph) + 0.001; zc[i] = -0.008; a[i] = 0.42; }
        band(9, y, rx, rz, zc, a, 14, 0, TAU + 0.01, 0, nullptr, nullptr);
    }
    {   // her hair, long, falling down her back from the crown
        const double y[7] = {1.725, 1.68, 1.60, 1.51, 1.41, 1.28, 1.14}, rx[7] = {0.05, 0.088, 0.098, 0.096, 0.12, 0.13, 0.12};
        const double rz[7] = {0.06, 0.10, 0.108, 0.10, 0.10, 0.10, 0.09}, zc[7] = {0.0, 0.0, 0.006, 0.03, 0.07, 0.09, 0.10}, a[7] = {0.34, 0.36, 0.36, 0.34, 0.30, 0.22, 0.0};
        band(7, y, rx, rz, zc, a, 12, -1.95, 1.95, 0, nullptr, nullptr);
    }
    for (int sd = -1; sd <= 1; sd += 2) {     // her arms in long sleeves, full at the wrists; her hands clasped before her waist
        const V3 pt[5] = {{sd * 0.172, 1.385, 0.0}, {sd * 0.205, 1.26, 0.01}, {sd * 0.215, 1.14, 0.0}, {sd * 0.10, 1.00, -0.12}, {sd * 0.035, 0.975, -0.165}};
        const double rad[5] = {0.048, 0.042, 0.037, 0.055, 0.026}, al[5] = {0.36, 0.36, 0.36, 0.30, 0.42};
        const int S = 9; u32 first = 0;
        for (int i = 0; i < 5; i++) {
            const V3 d = normalize(pt[i < 4 ? i + 1 : 4] - pt[i > 0 ? i - 1 : 0]), u = normalize(cross(d, V3{0, 0, 1})), w = cross(d, u);
            for (int j = 0; j < S; j++) {
                const double th = TAU * j / S; const V3 o = u * m_cos(th) + w * m_sin(th);
                const u32 v = mb.vert(pt[i] + o * rad[i], o, col(al[i]));
                if (i == 0 && j == 0) first = v;
            }
        }
        for (int i = 0; i < 4; i++)
            for (int j = 0; j < S; j++) {
                const u32 a0 = first + (u32)(i * S + j), a1 = first + (u32)(i * S + (j + 1) % S), b0 = a0 + (u32)S, b1 = a1 + (u32)S;
                mb.tri(a0, a1, b1, true); mb.tri(a0, b1, b0, true);
            }
    }
}
static void ghost_glow(MeshBuilder& mb, double k, bool ground) {     // the light about her (upright, facing +z) or on the ground at her feet
    const int S = 16; const double TAU = 6.2831853;
    Col c0 = rgb(0.42, 0.78, 1.0), c1 = rgb(0.36, 0.70, 1.0), c2 = c1;
    c0.a = ghost_alpha((ground ? 0.10 : 0.15) * k); c1.a = ghost_alpha((ground ? 0.045 : 0.07) * k); c2.a = 0;
    const V3 c = ground ? V3{0, 0.04, 0} : V3{0, 1.0, 0}, n = ground ? V3{0, 1, 0} : V3{0, 0, 1};
    auto at = [&](double a, double r1, double r2) { return ground ? c + V3{r1 * m_cos(a), 0, r1 * m_sin(a)} : c + V3{r1 * m_cos(a), r2 * m_sin(a), 0}; };
    const u32 v = mb.vert(c, n, c0);
    for (int j = 0; j < S; j++) mb.vert(at(TAU * j / S, ground ? 0.8 : 0.32, 0.62), n, c1);
    for (int j = 0; j < S; j++) mb.vert(at(TAU * j / S, ground ? 1.7 : 0.75, 1.25), n, c2);
    for (int j = 0; j < S; j++) {
        const u32 a0 = v + 1 + (u32)j, a1 = v + 1 + (u32)((j + 1) % S), b0 = a0 + (u32)S, b1 = a1 + (u32)S;
        mb.tri(v, a0, a1, true); mb.tri(a0, b0, b1, true); mb.tri(a0, b1, a1, true);
    }
}
// ---- names in the picture (0.2.37) ----
// Settings can put up the names of the stations and of the landmarks: a dark board with cream letters, one over the
// track at each station and one over each landmark, its top a little above its roof on a thin line. Each stands square
// to the camera (in the plane of the picture) and keeps the size it has 30 m off until it is nearer than that (letters 1.6 % of the picture's height), so it
// stays a small label far off and is a board of real size close by; at most two stations and three landmarks show at
// once, the nearest first, none over another, and each fades in at the edge of its reach (a station's 520 m, a
// landmark's twelve times its height, 600 m to 2.5 km). The parks and cemeteries and the waters (src/gen/placards.cpp's
// other kinds) have a landmark's board in their own colour, green and blue, on a line 12 or 10 m over the ground, each
// seen from as far as the table says; at most two of either at once. The switch towers likewise, in rust, on a line
// over the roof (the table gives that level itself: most stand on the 'L' structure, not on the ground).
enum { PL_STATION, PL_LANDMARK, PL_PARK, PL_WATER, PL_TOWER, PL_KINDS };       // (the bits of sim_placards' mask, in order)
struct PlName { char text[40]; V3 at, r; double reach; bool landmark; int kind; };     // landmark: any but a station's (a board on a line)
static PlName* plNames; static int plN;
static bool pl_same(const char* a, const char* b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }
static void pl_upper(char* out, const char* in, bool toComma) {
    int n = 0;
    for (; *in && n < 39; in++) {
        if (toComma && *in == ',') break;
        char c = *in; if (c >= 'a' && c <= 'z') c = (char)(c - 32);
        out[n++] = c;
    }
    while (n && out[n - 1] == ' ') n--;
    out[n] = 0;
}
static void pl_gather(const RouteData& rd, const SceneData& sc) {
    if (plNames) return;
    int cap = sc.nstations + NPLACARDS + 64; for (int k = 0; k < OTHER_RAIL.lines; k++) cap += OTHER_RAIL.of[k].sc->nstations; plNames = (PlName*)el_alloc(sizeof(PlName) * (usize)cap); plN = 0;
    for (int whose = -1; whose < OTHER_RAIL.lines; whose++) for (int i = 0; i < (whose < 0 ? &sc : OTHER_RAIL.of[whose].sc)->nstations && plN < cap; i++) {      // (this line's, and those of the other lines' railways that are seen from it: line.h)
        const RouteData& by = whose < 0 ? rd : *OTHER_RAIL.of[whose].rd; const SceneStation& st = (whose < 0 ? &sc : OTHER_RAIL.of[whose].sc)->stations[i];
        if (!st.name || !*st.name || (whose >= 0 && !other_station(whose, st))) continue;
        PlName& p = plNames[plN]; pl_upper(p.text, st.name, true);
        bool dup = false;
        for (int j = 0; j < plN; j++) if (!plNames[j].landmark && pl_same(plNames[j].text, p.text) && length(plNames[j].at - route_frame(by, st.s).p) < 300) dup = true;
        if (dup) continue;
        Frame f = route_frame(by, station_recorded(st) ? (m_min(st.east.b > st.east.a ? st.east.a : st.west.a, st.west.b > st.west.a ? st.west.a : st.east.a) + m_max(st.east.b, st.west.b)) / 2 : st.s + 12);      // (the 'L' stations' s is the near end of the platform; a station with a record: the middle of its platforms)
        if (st.kind == STATION_ALT_STOP && !route_alt_frame(by, st.s + 12, f)) continue;     // on the southbound line round the Loop
        p.at = f.p; p.r = f.r; p.reach = 520; p.landmark = false; p.kind = PL_STATION; plN++;
    }
    for (int c = 0; c < BRANCH_NCOURSES; c++) {                    // the Shore Line's and the Mundelein branch's own stations
        const BranchCourse& bc = BRANCH_COURSES[c];
        for (int k = 0; k < bc.nstops && plN < cap; k++) {
            const BranchStop& bs = bc.stops[k];
            if (!bs.name || !*bs.name) continue;
            double fi = bs.at / bc.step; int i0 = (int)m_clamp(fi, 0, bc.n - 2);
            const BranchPt &a = bc.pt[i0], &b = bc.pt[i0 + 1]; double t = m_clamp(fi - i0, 0, 1);
            V3 at = {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t}, d = {b.x - a.x, 0, b.z - a.z};
            PlName& p = plNames[plN]; pl_upper(p.text, bs.name, true);
            bool dup = false;
            for (int j = 0; j < plN; j++) if (!plNames[j].landmark && length(plNames[j].at - at) < 300 && pl_same(plNames[j].text, p.text)) dup = true;
            if (dup || length(d) < 1e-6) continue;
            d = normalize(d); p.at = at; p.r = V3{-d.z, 0, d.x}; p.reach = 520; p.landmark = false; p.kind = PL_STATION; plN++;
        }
    }
    for (int i = 0; i < NPLACARDS && plN < cap; i++) {
        const Placard& L = PLACARDS[i];
        PlName& p = plNames[plN]; pl_upper(p.text, L.name, false);
        p.at = V3{L.x, L.kind == 16 ? L.top : world_ground(rd, L.x, L.z) + L.top, L.z}; p.r = V3{1, 0, 0};
        p.reach = L.reach > 0 ? L.reach : m_clamp(L.top * 12, 600, 2500); p.landmark = true;
        p.kind = L.kind == 4 ? PL_PARK : L.kind == 8 ? PL_WATER : L.kind == 16 ? PL_TOWER : PL_LANDMARK; plN++;
    }
}
static const double PL_LETTER = 0.5, PL_PAD = 0.2, PL_GAP = 1.7, PL_LEAD = 1.3;
static double pl_text_w(const char* t) {
    double u = PL_LETTER / 6, W = -PL_GAP * u, w;
    for (const char* p = t; *p; p++) { glyph(*p, w); W += (w + PL_GAP) * u; }
    return W > 0 ? W : 0;
}
// the board for name i at fade level lv (1..4): its foot at the origin (a landmark's on its line, a station's at the
// board's lower edge), x to the right as it is read, y up, z towards the eye
static Mesh pl_mesh(int i, int lv) {
    const PlName& p = plNames[i];
    MeshBuilder mb; const double k = lv / 4.0, W = pl_text_w(p.text) + 2 * PL_PAD, H = PL_LETTER + 2 * PL_PAD, y0 = p.landmark ? PL_LEAD : 0;
    Col board = p.kind == PL_PARK ? rgb(0.17, 0.25, 0.09) : p.kind == PL_WATER ? rgb(0.07, 0.17, 0.31) : p.kind == PL_TOWER ? rgb(0.36, 0.17, 0.07) : p.landmark ? rgb(0.10, 0.12, 0.15) : rgb(0.07, 0.20, 0.14), ink = rgb(0.96, 0.92, 0.80);
    board.a = ghost_alpha(0.82 * k); ink.a = ghost_alpha(k);
    auto Q = [&](double x0, double ya, double x1, double yb, double z, Col c) { mb.quad(V3{x0, ya, z}, V3{x1, ya, z}, V3{x1, yb, z}, V3{x0, yb, z}, c, true); };
    Q(-W / 2, y0, W / 2, y0 + H, 0, board);
    if (p.landmark) { Col l = ink; l.a = ghost_alpha(0.7 * k); Q(-0.03, 0, 0.03, y0, 0, l); }
    else {                                                               // a station's board has a thin cream border
        const double b = 0.035, e = 0.07;
        Q(-W / 2 + e, y0 + e, W / 2 - e, y0 + e + b, 0.01, ink); Q(-W / 2 + e, y0 + H - e - b, W / 2 - e, y0 + H - e, 0.01, ink);
        Q(-W / 2 + e, y0 + e, -W / 2 + e + b, y0 + H - e, 0.01, ink); Q(W / 2 - e - b, y0 + e, W / 2 - e, y0 + H - e, 0.01, ink);
    }
    double u = PL_LETTER / 6, pen = -W / 2 + PL_PAD, w, th = 0.072, base = y0 + PL_PAD;
    for (const char* c = p.text; *c; c++) {
        const char* gl = glyph(*c, w);
        bool have = false; double pu = 0, pv = 0;
        for (; *gl; gl += (*gl == ' ' ? 1 : 2)) {
            if (*gl == ' ') { have = false; continue; }
            double gu = pen + (gl[0] - 'a') / 2.0 * u, gv = base + (gl[1] - 'a') / 2.0 * u;
            if (have) {
                double du = gu - pu, dv = gv - pv, l = m_sqrt(du * du + dv * dv);
                if (l > 1e-6) {
                    du /= l; dv /= l; const double hu = -dv * th / 2, hv = du * th / 2, eu = du * th / 2, ev = dv * th / 2;
                    mb.quad(V3{pu - eu - hu, pv - ev - hv, 0.02}, V3{gu + eu - hu, gv + ev - hv, 0.02}, V3{gu + eu + hu, gv + ev + hv, 0.02}, V3{pu - eu + hu, pv - ev + hv, 0.02}, ink, true);
                }
            }
            pu = gu; pv = gv; have = true;
        }
        pen += (w + PL_GAP) * u;
    }
    return mb.finish();
}
struct PlCached { int i, lv; double used; Mesh m; };
static PlCached plCache[40];
static const Mesh& pl_get(int i, int lv, double now) {
    int free_ = 0;
    for (int k = 0; k < 40; k++) {
        if (plCache[k].m.id && plCache[k].i == i && plCache[k].lv == lv) { plCache[k].used = now; return plCache[k].m; }
        if (!plCache[k].m.id) free_ = k; else if (plCache[free_].m.id && plCache[k].used < plCache[free_].used) free_ = k;
    }
    PlCached& c = plCache[free_];
    if (c.m.id) mesh_free(c.m);
    c.i = i; c.lv = lv; c.used = now; c.m = pl_mesh(i, lv);
    return c.m;
}
void sim_placards(int mask) { g->placards = mask & 31; }
static void build_ghost() {
    for (int lv = 0; lv < 5; lv++) {
        const double k = (lv + 1) / 5.0;
        MeshBuilder a, b, c; ghost_figure(a, k); ghost_glow(b, k, false); ghost_glow(c, k, true);
        g->ghost[lv] = a.finish(); g->ghostHalo[lv] = b.finish(); g->ghostPool[lv] = c.finish();
    }
}
static int weekday_of(int year, int doy);
// The days whose nights are nearest the year's equinoxes and solstices, by the game's own sun (the Almanac's formula, as
// sun_equatorial): the instant its longitude is 0, 90, 180 and 270 degrees, then the night whose midnight is nearer it
// (by standard time), named by the day of its evening
int ghost_season_day(int year, int k) {
    static int cachedYear = -1, days[4];
    if (cachedYear != year) {
        cachedYear = year;
        const int back = 2000 - year; const double jan1 = -(365.0 * back + back / 4);
        for (int q = 0; q < 4; q++) {
            double D = jan1 + 79 + 91.3 * q;
            for (int it = 0; it < 8; it++) {
                const double g = (357.528 + 0.9856003 * D) * PI / 180;
                double e = 280.460 + 0.9856474 * D + 1.915 * m_sin(g) + 0.020 * m_sin(2 * g) - 90.0 * q;
                e -= 360.0 * m_floor((e + 180.0) / 360.0);
                D -= e / (0.9856474 + 0.0334 * m_cos(g));
            }
            const double local = D - jan1 + 0.5 - 6.0 / 24;                     // days since local midnight, 1 January (standard time)
            const int day = (int)m_floor(local) + 1;
            days[q] = local - m_floor(local) < 0.5 ? day - 1 : day;
        }
    }
    return days[k & 3];
}
static bool ghost_date(int year, int doy) {          // 30 October to 2 November, a Friday the 13th, or a night nearest an equinox or solstice
    for (int k = 0; k < 4; k++) if (ghost_season_day(year, k) == doy) return true;
    const bool leap = (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
    static const int mdays[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    int d = doy, m = 0;
    while (m < 11 && d > mdays[m] + (m == 1 && leap ? 1 : 0)) { d -= mdays[m] + (m == 1 && leap ? 1 : 0); m++; }
    return (m == 9 && d >= 30) || (m == 10 && d <= 2) || (d == 13 && weekday_of(year, doy) == 5);
}
// One of her nights: from noon on such a day to noon the next. She is out far more often then, from its sundown; and the
// morning after she lingers in daylight, till noon.
static bool ghost_night(int year, int doy, double clock) {
    if (clock >= 12 * 3600) return ghost_date(year, doy);
    if (doy > 1) return ghost_date(year, doy - 1);
    const int py = year - 1; const bool leap = (py % 4 == 0 && py % 100 != 0) || py % 400 == 0;
    return ghost_date(py, leap ? 366 : 365);
}
static bool in_area(const SceneData& sc, const SceneArea& a, double x, double z) {
    bool in = false;
    for (int k = 0, j = a.n - 1; k < a.n; j = k++) {
        const double xk = sc.apts[(a.first + k) * 2], zk = sc.apts[(a.first + k) * 2 + 1], xj = sc.apts[(a.first + j) * 2], zj = sc.apts[(a.first + j) * 2 + 1];
        if ((zk > z) != (zj > z) && x < xk + (z - zk) * (xj - xk) / (zj - zk)) in = !in;
    }
    return in;
}
static bool in_pond(const SceneData& sc, double x, double z) {
    for (int j = 0; j < sc.nareas; j++) { const SceneArea& b = sc.areas[j]; if (b.kind == 2 && x > b.x0 && x < b.x1 && z > b.z0 && z < b.z1 && in_area(sc, b, x, z)) return true; }
    return false;
}
// The ground of cemetery i where she may come, in square metres: within 380 m of the track and clear of its ponds. Found
// once for each, the first time it is near, by testing it at some 600 points on a grid.
static double ghost_ground(const RouteData& rd, const SceneData& sc, int i) {
    struct G { int i; float m2; };
    static G tab[1024]; static const SceneData* tabFor = nullptr; static int tabGen = -1;
    if (tabFor != &sc || tabGen != LINE_GEN) { for (G& e : tab) e.i = -1; tabFor = &sc; tabGen = LINE_GEN; }
    for (unsigned k = 0, h = (unsigned)i * 2654435761u; k < 1024; k++) {
        G& e = tab[(h + k) & 1023];
        if (e.i == i) return e.m2;
        if (e.i >= 0) continue;
        const SceneArea& a = sc.areas[i];
        int ponds[32], np = 0;
        for (int j = 0; j < sc.nareas && np < 32; j++) { const SceneArea& b = sc.areas[j]; if (b.kind == 2 && b.x1 > a.x0 && b.x0 < a.x1 && b.z1 > a.z0 && b.z0 < a.z1) ponds[np++] = j; }
        const double step = m_max(3.0, m_sqrt((a.x1 - a.x0) * (a.z1 - a.z0) / 600)); int c = 0;
        for (double z = a.z0 + step * 0.5; z < a.z1; z += step)
            for (double x = a.x0 + step * 0.5; x < a.x1; x += step) {
                if (!in_area(sc, a, x, z)) continue;
                bool pond = false;
                for (int j = 0; j < np && !pond; j++) { const SceneArea& b = sc.areas[ponds[j]]; pond = x > b.x0 && x < b.x1 && z > b.z0 && z < b.z1 && in_area(sc, b, x, z); }
                if (pond) continue;
                double s_, lat_; route_locate(rd, x, z, s_, lat_);
                if (m_abs(lat_) <= 380) c++;
            }
        e.i = i; e.m2 = (float)(c * step * step);
        return e.m2;
    }
    return 0;
}
// How many are out at once, on average, to the hectare of that ground: the same for every cemetery, large or small. In
// Graceland, the largest by the line, one or two at any moment of an ordinary night, somewhere in all its ground (much of
// it out of sight over its rises), and in a churchyard of a hectare or two hardly ever one; on her nights four times as
// many. Her hours: from sundown (the sun's top edge on the horizon, as the almanac has it) to sunrise, and on into the
// morning after one of her nights, till noon.
static const double GHOST_PER_HA = 0.05, GHOST_HER_NIGHTS = 4, SUNDOWN = -0.01454;
static bool ghost_hours(double clock) {
    if (clock < 12 * 3600 && ghost_night(g->year, g->dayOfYear, clock)) return true;
    return sun_direction(g->year, g->dayOfYear, clock, g->dstHours).y <= SUNDOWN;
}
// Each cemetery has turns enough that so many are out on average: each turn comes round every 40 s, and in it she comes
// with chance p and stays on average 0.59 of it (0.82 on her nights). At most 12 turns.
static int ghost_turns(const RouteData& rd, const SceneData& sc, int i, bool night, double& p) {
    const double spell = night ? 0.82 : 0.5875, expect = ghost_ground(rd, sc, i) * 1e-4 * GHOST_PER_HA * (night ? GHOST_HER_NIGHTS : 1);
    const int n = (int)m_min(12.0, m_floor(expect / (0.95 * spell)) + 1);
    p = m_min(1.0, expect / (n * spell));
    return n;
}
// Whether she is out in cemetery i at `clock` in its turn `slot`, and where. The turns of one cemetery are out of step with
// each other. In each she comes with chance p, at a place picked at random within 380 m of the track and clear of its
// ponds, and stays 20 to 27 s (on her nights 30 to 36 s), drifting slowly, fading in and out over 3 s; but only if all
// of her stay is within her hours (so that at sundown they come out one by one, and are gone by sunrise).
static bool ghost_in(const RouteData& rd, const SceneData& sc, int i, double clock, bool night, int slot, double p, V3& at, double& fade) {
    const SceneArea& a = sc.areas[i];
    const double T = 40, c = clock + T * hash2(i * 131 + slot, 7); const int w = (int)m_floor(c / T); const double tw = c - w * T;
    const int seed = i * 7919 + (w & 65535) * 104729 + slot * 7777;
    if (hash2(seed, 1) >= p) return false;
    const double t0 = night ? 1 + 3 * hash2(seed, 2) : 2 + 10 * hash2(seed, 2), dur = m_min(night ? 30 + 6 * hash2(seed, 3) : 20 + 7 * hash2(seed, 3), T - 1 - t0);
    if (tw < t0 || tw > t0 + dur) return false;
    const double began = clock - tw + t0;
    if (!ghost_hours(began) || !ghost_hours(began + dur)) return false;
    // where: found once for each coming (kept, so the search is not made again every frame)
    struct Spot { int i, w, slot; double x, z; bool valid, found; };
    static Spot cache[256];
    Spot& sp = cache[((unsigned)(i * 16 + slot) * 2654435761u) >> 24];
    if (!sp.valid || sp.i != i || sp.w != w || sp.slot != slot) {
        sp.valid = true; sp.i = i; sp.w = w; sp.slot = slot; sp.found = false;
        // (of the first two places found, the nearer the track: she is more often where she can be seen from a train)
        double best = 1e9; int got = 0;
        for (int k = 0; k < 32 && got < 2; k++) {
            const double x = a.x0 + (a.x1 - a.x0) * hash2(seed, 10 + 2 * k), z = a.z0 + (a.z1 - a.z0) * hash2(seed, 11 + 2 * k);
            if (!in_area(sc, a, x, z) || in_pond(sc, x, z)) continue;
            double s_, lat_; route_locate(rd, x, z, s_, lat_);
            if (m_abs(lat_) > 380) continue;
            got++;
            if (m_abs(lat_) < best) { best = m_abs(lat_); sp.x = x; sp.z = z; sp.found = true; }
        }
    }
    if (!sp.found) return false;
    const double u = tw - t0, e0 = m_clamp(u / 3, 0, 1), e1 = m_clamp((dur - u) / 3, 0, 1), h = 6.2831853 * hash2(seed, 5);
    fade = e0 * e0 * (3 - 2 * e0) * e1 * e1 * (3 - 2 * e1);
    const double px = sp.x + m_cos(h) * 0.22 * u, pz = sp.z + m_sin(h) * 0.22 * u;
    at = V3{px, world_ground(rd, px, pz), pz};
    return true;
}
int sim_ghosts(double clock, V3 near, double reach, V3* at, double* fade, int max) {
    const SceneData& sc = *g->world.scene; const RouteData& rd = *g->world.route; int n = 0;
    const bool night = ghost_night(g->year, g->dayOfYear, clock);
    if (!ghost_hours(clock)) return 0;
    for (int i = 0; i < sc.nareas && n < max; i++) {
        const SceneArea& a = sc.areas[i];
        if (a.kind != 0 || a.n < 3 || near.x < a.x0 - reach || near.x > a.x1 + reach || near.z < a.z0 - reach || near.z > a.z1 + reach) continue;
        double p; const int turns = ghost_turns(rd, sc, i, night, p);
        for (int slot = 0; slot < turns && n < max; slot++) {
            V3 q; double f;
            if (ghost_in(rd, sc, i, clock, night, slot, p, q, f) && length(V3{q.x - near.x, 0, q.z - near.z}) < reach) { at[n] = q; fade[n] = f; n++; }
        }
    }
    return n;
}
double sim_ghost_expect(int i, bool night, double* m2) {
    const SceneData& sc = *g->world.scene; const RouteData& rd = *g->world.route;
    if (i < 0 || i >= sc.nareas || sc.areas[i].kind != 0 || sc.areas[i].n < 3) return 0;
    double p; const int turns = ghost_turns(rd, sc, i, night, p);
    if (m2) *m2 = ghost_ground(rd, sc, i);
    return turns * p * (night ? 0.82 : 0.5875);
}
static void build_head_beam() {
    MeshBuilder mb;                                                              // the headlight's reach along the track, -z ahead
    // Where the beam from the headlight (high in the forehead) reaches the track: nothing
    // close in under the nose, brightest some way ahead, fading out beyond.
    const int N = 12;
    auto alpha = [](double u) { return 0.16 * (u < 0.2 ? u / 0.2 : (1 - u) * (1 - u) / 0.64); };
    for (int k = 0; k < N; k++) {
        double u0 = (double)k / N, u1 = (double)(k + 1) / N;
        double z0 = -9 - 100 * u0 * u0, z1 = -9 - 100 * u1 * u1, w0 = 1.6 + 5.5 * u0, w1 = 1.6 + 5.5 * u1;
        Col c0 = rgb(1.0, 0.93, 0.72, alpha(u0)), c1 = rgb(1.0, 0.93, 0.72, alpha(u1));
        V3 n = {0, 1, 0};
        u32 v = mb.vert(V3{-w0, 0.24, z0}, n, c0); mb.vert(V3{w0, 0.24, z0}, n, c0); mb.vert(V3{w1, 0.24, z1}, n, c1); mb.vert(V3{-w1, 0.24, z1}, n, c1);
        mb.tri(v, v + 1, v + 2, true); mb.tri(v, v + 2, v + 3, true);
    }
    g->headBeam = mb.finish();
}
// ---- The dynamic lights (Settings: "Dynamic lights: self" and "Dynamic lights: other"; both off unless switched on:
// options being tried) ----
// With "self" on, after dark the driven train's headlight is a spotlight worked out for each pixel (gfx.h, ENV_BEAM) in
// place of the patch above: it lights the ties, the rails and the ballast ahead and equally what stands in the beam (poles
// and catenary bridges, platforms, signals, abutments, walls, trees, a train ahead), swings with the car on curves and
// climbs things as they come near. With "other" on, the other trains' headlights are such lights too: the timetable's
// North Shore trains, the other Electroliners and the CTA's trains, the nearest BEAM_OTHERS of them (beams_collect, further
// on), so that a train coming the other way throws its light along the line and over the front of one's own. Each lamp is
// where its car's model has it: the Electroliner's in the forehead of its leading end, a steel coach's hung on the train
// door of the leading car below its window, and for a CTA train midway between the two white marker lamps at the roof's
// corners (see BEAM_CTA). A light casts no shadows: what stands behind a wall, under a canopy or beyond another train is
// lit as if nothing stood between. The free camera, which has no train, has no light of its own. Road vehicles' headlamps
// are no part of this: they keep their painted pools.
// Every figure here is ASSUMED: no source was found for the Electroliner's headlight (its lamp, its wattage or how it was
// set), nor for the coaches'; they were chosen by eye, to read as a strong golden-glow headlight of the time on a dark line,
// lighting the track well for some tens of metres and showing poles and bridges a couple of hundred metres off, without
// flooding the country to either side or turning what is close to white. All the trains' lights are of the one form.
static int BEAM_MODE = 0;                                // 1: the driven train's own (self), 2: the other trains' (other)
// The driven train's main reservoir and its compressor's governor (until 0.3.30 the page's sound kept these to itself, web/sound.js,
// and the cab's main reservoir gauge stood at 95 lb; the owner, 29 December 2026, of that gauge: "should the air gauge move?",
// "model this so the gauge displays it"). The governor cuts the compressor in when the reservoir has fallen to 85 lb and out at 100;
// the recorded run of the Electroliner's took 33 s, which is the filling rate. ASSUMED, all but that: a full brake application draws
// 7 lb, the horn 1.2 a second, and 3 a minute leak away; a run begins at 93. The gauge shows g->air and the sound is told g->pumpOn.
const double AIR_IN = 85, AIR_OUT = 100, AIR_FILL = 0.45, AIR_LEAK = 0.05, AIR_STOP = 7, AIR_HORN = 1.2, AIR_START = 93, AIR_LEAST = 60;
static bool GAUGE_HUD = false, GAUGE_HUD_SHUT = false;      // the gauge HUD (Settings): drawn at the end of sim_frame. SHUT: on, but closed by its x, and a bar of the page's brings it back
static double GAUGE_HUD_SHARE = 0.345;      // how much of the picture's height its plate takes: the page says (0.345 on a desk, 0.399 on a phone: 15 and 33 per cent over the 0.30 it had until 0.3.31; the owner, 29 December 2026)
static double GAUGE_HUD_LEFT = 0;      // 0: in the middle under the top edge; else at the upper left, its left edge so many heights of the picture from the picture's: on a phone (the owner, 31 December 2026: "on mobile, the gauges should be at the top left, but should hide temporarily when the flying camera mode is active so the up/down buttons aren't occluded")
void sim_gauge_hud(bool on, double share, double left, bool shut) { GAUGE_HUD = on; GAUGE_HUD_SHUT = shut; if (share > 0) { GAUGE_HUD_SHARE = m_clamp(share, 0.15, 0.45); GAUGE_HUD_LEFT = m_clamp(left, 0, 1); } }
static bool PICTURE = false;           // (a screenshot is being drawn: sim_picture)
static bool gauge_hud_wanted() { return GAUGE_HUD && !g->freeCam && !g->coachCars && !g->ctaCars && !g->freight && !(GAUGE_HUD_LEFT > 0 && g->flying); }      // (the Electroliner's, whatever the view)
void sim_beam(int mask) { BEAM_MODE = mask & 3; }
// Smoke from the landmarks' stacks (smoke.h): its puffs are made anew each frame, into one of three meshes in turn, so that none is
// written to while the graphics card may still be drawing the frame before from it. The meshes have room for SMOKE_ROOM puffs, and are
// made anew, larger, when more come into the picture.
static bool SMOKE_ON = true; static int SMOKE_DRAWN = 0, SMOKE_RING[3], SMOKE_TURN = 0, SMOKE_ROOM = 0, NSMOKE = 0, SMOKE_NEXT = 0;
static GpuVertex* SMOKE_AT; static SmokeRun SMOKE_RUN[SMOKE_RUNS];
void sim_smoke(bool on) { SMOKE_ON = on; }
int sim_smoke_drawn() { return SMOKE_DRAWN; }
Wind sim_wind(V3 at) { const double loop = 15700, terminal = -113000; return smoke_wind(m_clamp((loop - at.z) / (loop - terminal), 0, 1), g->year, g->dayOfYear, g->clock); }      // (z of the Loop and of Milwaukee's terminal)
void sim_traffic(int level) { cta_traffic(level); }
const double BEAM_AIM = 40;                              // ASSUMED: the beam's middle meets the rails this far ahead of the lamp, m
const double BEAM_INNER = 6, BEAM_OUTER = 14;            // ASSUMED: full strength within this angle of its middle, nothing beyond that one (degrees)
const double BEAM_SPILL = 45, BEAM_SPILL_SHARE = 0.08;   // ASSUMED: a faint light round the beam out to this angle, this share of the beam's strength
const double BEAM_D0 = 45, BEAM_REACH = 300;             // ASSUMED: half its strength gone at d0 (1 / (1 + (d / d0)^2)), and nothing at its reach, m
const double BEAM_FACE = 0.30;                           // ASSUMED: what a face edge-on to the lamp still catches (one turned away from it catches nothing: gfx.h)
const double BEAM_STRENGTH = 1.5;                        // ASSUMED: the light added to a white face square to the lamp at no distance (it comes up as the daylight goes)
const double BEAM_RGB[3] = {1.0, 0.93, 0.72};            // the patch's warm white
// There are no shadows, but one stands in for the worst of their lack: a light reaches nothing far below the track its
// train stands on (measured square to the car's floor, so it follows a grade): in full down to BEAM_FLOOR_TOP below the
// rails, nothing from BEAM_FLOOR_END, so that the street under the 'L', the water under a bridge and the land at the foot
// of a fill are not lit through the structure, the deck or the bank. ASSUMED figures: the ditches and the ballast's
// shoulders beside a track on the ground lie within the first.
const double BEAM_FLOOR_TOP = 1.5, BEAM_FLOOR_END = 3.5;
// The other trains' lights. A forward renderer cannot carry a light for every train on the line: the nearest BEAM_OTHERS are
// taken (with the driven train's own that is BEAM_MAX, gfx.h), by how far the place where a train's light falls (BEAM_AIM
// ahead of its lamp) is from the eye. A light is at its full strength within BEAM_OTHER_NEAR of the eye and fades to
// nothing at BEAM_OTHER_FAR, where its lit ground is a few pixels; and where there are more trains than lights, each
// light is faded by how much nearer it is than the nearest train left out, over BEAM_OTHER_MARGIN, so that a light is
// at nothing when its train changes places with that one: none pops on or off. All three figures are chosen, not found.
const int BEAM_OTHERS = BEAM_MAX - 1;
const double BEAM_OTHER_NEAR = 350, BEAM_OTHER_FAR = 500, BEAM_OTHER_MARGIN = 60;
// The CTA's 4000-series cars carried no headlight in 1950, only oil marker lamps: sealed-beam headlights, a single lamp on
// the roof above the end door, were fitted as the cars came through Skokie Shops in the early 1950s, and by September 1953
// some fifty cars had them (chicago-l.org, the 4000-series roster page). The simulator already lays the headlight's patch
// before a driven CTA train, and its model shows two white markers ahead; so that the settings do for every train what
// they do for one, a CTA train is given a light of the common form midway between its markers, which is within a foot or
// two of where the later headlight sat. That is an anachronism for June 1950, kept by this one switch: false gives the
// CTA's trains no light, driven or not (a driven one then keeps the painted patch).
const bool BEAM_CTA = true;

// ---- The landmarks' near forms ----
// A landmark's near form (and, of a depot or a church that is seen into, the form with its windows cut through and its
// rooms) is made from where it stands, how far its walls go down and which way its track lies (sim_init). The render
// quality either holds every one from the start (quality.h, landmarksHeld: Ultra and High, as it always was) or makes
// each as the eye comes within landmarkMake of where its near form is drawn, nearest first, and lets it go landmarkDrop
// beyond: until it is made, and beyond towerNear, the landmark shows in its far form, which is always held.
// A landmark whose near form begins nearer than that (skyline.h, skyline_nearer) is held by no quality: at every level it is made as the eye comes within NEARER_MAKE of where it begins, and let go NEARER_DROP beyond.
// (There is one, and no train has it made: the line passes 3.16 km from it.)
static double landmark_near(int b) { const double n = skyline_nearer(b), q = quality().towerNear; return n > 0 && n < q ? n : q; }      // from how far off landmark b's near form is drawn
const double NEARER_MAKE = 200, NEARER_DROP = 600;
// The meshes of a landmark's moving parts, where it has some (skyline.h)
static Sim::SkyMoving* moving_of(int b) { for (auto& q : g->skyMoving) if (q.n && q.of == b) return &q; return nullptr; }
static void moving_make(int b) { if (const int n = moving_of(b) ? 0 : skyline_moving(b)) for (auto& q : g->skyMoving) if (!q.n) { q.of = b; q.n = n; skyline_moving_build(b, q.m); return; } }
static void moving_drop(int b) { if (Sim::SkyMoving* q = moving_of(b)) { for (int k = 0; k < q->n; k++) mesh_free(q->m[k]); q->n = 0; } }
// A landmark's near or finest form is made over several frames where the picture need not be whole at once (skyline.h, skyline_pieces): a piece of it to a frame, then its corners packed and handed over, a share
// to a frame, as a section of the line is. (Until 0.3.58 only Riverview Park's was, and each of the Loop's dozen close ones, model, snow and all, took one frame: 6 to 11 thousandths of a second of it.) One is in the making at a time: what was begun is finished before another is, and is let go where a frame has not asked for it (the eye has turned back).
static struct { int b; bool finest, kept; int piece; MeshBuilder mb; } FORM = {-1, false, false, 0, {}};
const int FORM_PACK = 60000, FORM_HAND = 1200000;        // (corners, bytes)
static void form_let_go() { FORM.mb.clear(); FORM.b = -1; }
static bool form_begun(int b, bool finest) { return FORM.b == b && FORM.finest == finest; }
static bool form_share(int b, bool finest, Mesh& out) {  // the next share of it; true: that was the last, and it is made
    if (!form_begun(b, finest)) { if (FORM.kept) return false; form_let_go(); FORM.b = b; FORM.finest = finest; FORM.piece = 0; }
    FORM.kept = true;
    if (FORM.piece < skyline_pieces(b)) { skyline_piece(FORM.mb, b, FORM.piece++, finest, g->skyPos[b], g->skySink[b], g->skyToTrack[b]); return false; }
    int most = FORM_HAND; if (!FORM.mb.pack(FORM_PACK) || !FORM.mb.hand(most)) return false;
    out = FORM.mb.finish(); FORM.b = -1; return true;
}
static void landmark_make(int b, bool share = false) {    // (share: only the next share of it)
    if (g->skyHave[b]) return;
    const bool rooms = skyline_depot(b) || skyline_church_model(b);
    if (!g->skyNear[b].id) {
        if (!share) g->skyNear[b] = skyline_build(g->skyPos[b], true, b, g->skySink[b], g->skyToTrack[b]);
        else if (!form_share(b, false, g->skyNear[b]) || rooms) return;      // (what is seen through its windows: in a frame of its own)
    }
    if (rooms) g->skySee[b] = skyline_build(g->skyPos[b], true, b, g->skySink[b], g->skyToTrack[b], &g->skyIn[b]);      // (seen into close to)
    if (skyline_nearer(b)) moving_make(b);
    g->skyHave[b] = true;
}
static void landmark_drop(int b) {
    if (!g->skyHave[b]) return;
    mesh_free(g->skyNear[b]); mesh_free(g->skySee[b]); mesh_free(g->skyIn[b]); if (skyline_nearer(b)) moving_drop(b);
    g->skyHave[b] = false;
}
static void landmarks_update(V3 eye, int maxBuilds) {       // at most maxBuilds made (0: every one wanted)
    const Quality& Q = quality();
    if (Q.landmarksHeld) for (int b = 0; b < g->nsky; b++) if (!skyline_nearer(b)) landmark_make(b);
    for (int built = 0;; built++) {
        int pick = -1; double best = QUALITY_ALL; bool begun = false;
        for (int b = 0; b < g->nsky; b++) {
            const bool nearer = skyline_nearer(b) > 0; if (Q.landmarksHeld && !nearer) continue;
            const double d = length(V3{g->skyPos[b].x - eye.x, 0, g->skyPos[b].z - eye.z}) - landmark_near(b);      // (how far the eye is from where its near form begins)
            if (g->skyHave[b]) { if (d > (nearer ? NEARER_DROP : Q.landmarkDrop)) landmark_drop(b); }
            else if (d < (nearer ? NEARER_MAKE : Q.landmarkMake)) { begun = begun || form_begun(b, false); if (d < best) { best = d; pick = b; } }
            else if (g->skyNear[b].id) mesh_free(g->skyNear[b]);      // (made so far, its rooms not, and the eye gone)
        }
        if (pick < 0 || (maxBuilds && built >= maxBuilds)) break;
        if (begun) pick = FORM.b;
        landmark_make(pick, maxBuilds > 0);
    }
}
// A building of the kit (src/kit.h) has a third form, finer than the near one, for right beside it, and so may a model of its own (skyline_finest). It is made as the eye comes within
// KIT_MAKE more than the quality's kitClose of its walls, the nearest first, one to a frame at most (all that are wanted at once where the
// picture has to be whole: maxBuilds 0), and let go KIT_DROP beyond: a dozen at a time in the Loop, one or none elsewhere.
const double KIT_MAKE = 60, KIT_DROP = 160;
static double kit_away(int b, V3 eye) { const V3 d = g->skyPos[b] - eye; return m_max(0.0, m_sqrt(d.x * d.x + d.z * d.z) - g->skyR[b]); }
static void kit_update(V3 eye, int maxBuilds) {
    const double near = quality().kitClose;
    for (int built = 0;; built++) {
        int pick = -1; double best = near + KIT_MAKE; bool begun = false;
        for (int b = 0; b < g->nsky; b++) {
            if (!skyline_finest(b)) continue;
            const double d = kit_away(b, eye);
            if (g->skyClose[b].id) { if (d > near + KIT_DROP) mesh_free(g->skyClose[b]); }
            else if (d < near + KIT_MAKE) { begun = begun || form_begun(b, true); if (d < best) { best = d; pick = b; } }
        }
        if (pick < 0 || (maxBuilds && built >= maxBuilds)) break;
        if (begun) pick = FORM.b;
        if (maxBuilds) { if (g->skyHave[pick]) form_share(pick, true, g->skyClose[pick]); break; }      // (its near form first)
        g->skyClose[pick] = skyline_build_close(g->skyPos[pick], pick, g->skySink[pick]);
        if (!g->skyClose[pick].id) break;
    }
}
// both, about an eye there: at most `maxBuilds` of either made in this frame (0: all that are wanted, whole)
static void landmarks_about(V3 eye, int maxBuilds) {
    if (!maxBuilds) form_let_go();
    FORM.kept = false; const bool fine = FORM.b >= 0 && FORM.finest;      // (the one begun goes on first)
    if (fine) kit_update(eye, maxBuilds);
    landmarks_update(eye, maxBuilds); if (!fine) kit_update(eye, maxBuilds);
    if (!FORM.kept) form_let_go();
}
static int freight_meshes_held();
static void cnw_rakes_free(int k);
int sim_mesh_count() {
    int n = world_mesh_count(g->world) + freight_meshes_held();
    for (int k = 0; k < 3; k++) n += SMOKE_RING[k] != 0;      // (made at the first puff in sight, and kept)
    for (int b = 0; b < g->nsky; b++) n += g->skyClose[b].id != 0;
    for (int b = 0; b < g->nsky; b++) if (!quality().landmarksHeld || skyline_nearer(b)) n += (g->skyNear[b].id != 0) + (g->skySee[b].id != 0) + (g->skyIn[b].id != 0);
    for (auto& q : g->skyMoving) if (q.n && skyline_nearer(q.of)) for (int k = 0; k < q.n; k++) n += q.m[k].id != 0;      // (the others' moving parts are held always, as their far forms are)
    return n + (FORM.mb.gid != 0);
}
// The eye, as near as it is known between frames: the front of the player's train, or the free camera.
static V3 eye_about() { return g->freeCam ? g->freeEye : route_frame(*g->world.route, m_clamp(g->train.s, 0, route_length(*g->world.route))).p; }
void sim_quality(int level) {
    if (!quality_set(level) || !g) return;
    // What was built to the old level is let go and built again to the new one, here and now (a pause): the sections
    // about the train (their forms, their buildings' detail, how far they are held), the tiles of far ground, and
    // the landmarks' near forms (all made if the new level holds them; otherwise those now too far are let go).
    world_requality(g->world);
    world_update(g->world, g->freeCam ? g->freeS : g->train.s, 0);
    if (g->freeCam) world_eye(g->world, g->freeEye, 0);
    world_rails_eye(g->world, eye_about(), 0); landmarks_about(eye_about(), 0);
}

// ---- The long jobs in pieces ----
// Setting the simulator up, and setting up a run, take seconds: the ground under every station, some thirty sections of the line, the landmarks. A page stands still while it waits for a call, so the
// loading screen's bar stayed where the download had left it until the first picture (the owner, 28 December 2026: "loading bar doesn't progress while loading (after starting run)"). So each is a list
// of small pieces. sim_init, sim_configure and sim_free_camera do them all, one after another; after sim_by_pieces(true) they only begin the job, and each sim_piece does the next one and says how much
// is done. A run is then set up only as the page asks for it: the simulator's own first one (sim_init) is left out.
// The sizes of the pieces, in thousandths of a second where they were timed: the simulator's tables, a landmark, the roads' traffic, the trains; the ground at a platform, the stations' mesh, a section,
// a tile of far ground, a part of the 'L' trains' filling (and how many parts it is done in), what remains. Only the bar goes by them.
enum { P_TABLES = 140, P_LANDMARK = 1, P_TRAFFIC = 290, P_TRAINS = 10, P_PLATFORM = 14, P_STATIONS = 100, P_SECTION = 75, P_TILE = 1, P_FILL = 45, P_FILLS = 10, P_REST = 10 };
static bool BY_PIECES = false;
static struct { int job, at, i; double done, all; bool pieces, stations; } JOB;      // job: 0 none, 1 the simulator's setting-up, 2 a run's; at, i: the piece that comes next; pieces: the page asks for them; stations: they are to be built (again)
static void init_piece(); static void run_piece();
void sim_by_pieces(bool on) { BY_PIECES = on; }
double sim_piece() {
    if (JOB.job == 1) init_piece(); else if (JOB.job == 2) run_piece();
    return JOB.job ? m_clamp(JOB.done / JOB.all, 0, 0.999) : 1;
}
static void job_begin(int job, double all) { JOB.job = job; JOB.at = JOB.i = 0; JOB.done = 0; JOB.all = all; JOB.pieces = BY_PIECES; if (!BY_PIECES) while (JOB.job) sim_piece(); }

static int weekday_of(int year, int doy) { int y = year - 1; return (1 + 5 * (y % 4) + 4 * (y % 100) + 6 * (y % 400) + doy - 1) % 7; }      // 0 Sunday
void sim_configure(int from, int to, int year, int dayOfYear, double clockSeconds, double dstHours) {
    Train& t = g->train;
    t.dir = 1;
    double mark[MAX_STOPS]; int n = station_marks(mark);
    from = from < 0 ? 0 : from >= n ? n - 1 : from; to = to < 0 ? 0 : to >= n ? n - 1 : to;
    if (to == from) to = from + 1 < n ? from + 1 : from - 1;
    g->from = from; g->to = to; g->year = year; g->dayOfYear = dayOfYear; g->clock = clockSeconds; g->dstHours = dstHours;
    t.dir = to > from ? 1 : -1;
    // A CTA train round the Loop: one that starts on Wells or Van Buren goes down them first (and
    // round by Wabash and Lake before going north), whatever lies beyond
    if (g->ctaCars && MARK_KIND[from] == STATION_ALT_STOP) t.dir = -1;
    g->loopTurned = false; g->turn = 0; g->keyHorn = g->bell = g->keyBell = false; g->bellFor = 0; g->cabLight = false;      // (the cab is dark when a run begins)
    g->air = AIR_START; g->airCyl = 1; g->pumpOn = false;
    g->gaugeLight = true; g->fan = g->buzzer = false; g->buzzFor = g->fanSpin = 0;      // (its gauges lit, its fan still: the owner, 29 December 2026, "gage lights default to on, cab lights default to off")
    route_turned = false; route_pocket = 0; route_wrong = false;
    station_marks(mark);
    t.s = mark[from]; t.v = 0; t.lever = -1; t.emergency = false; control_reset(g->ctl); g->ctlLever = -1;
    g->stoppedAt = from + 1; g->stopsMade = 0; g->wasMoving = false;
    // (After 0.2.82.) A freight whose run begins at a yard begins on its track there, and one whose run ends at a yard
    // leaves the main line at the yard's switch: the moves of src/freight_move.h, by the place and the way it runs.
    g->mv = g->mvLeg = g->mvEnd = 0; g->mvArc = g->mvEndS = 0; g->mvIn = g->mvDone = false; NO_STOP_AT[0] = NO_STOP_AT[1] = -1;
    if (g->freight && !g->freeCam && LINE == LINE_MAIN) {
        auto point = [&](int m) { if (MARK_KIND[m] != -1) return -1; int p = 0; for (int j = 0; j < m; j++) if (MARK_KIND[j] == -1) p++; return p; };
        const double len = train_len(); const int pf = point(from), pt = point(to);
        const int mo = pf >= 0 ? fm_for(pf, t.dir, false) : -1, mi = pt >= 0 ? fm_for(pt, t.dir, true) : -1;
        double out = t.s;
        if (mo >= 0) { double a0, a1; fm_leg_run(mo, 0, len, false, &a0, &a1); int first = 0; fm_legs(mo, &first); g->mv = mo + 1; g->mvArc = a0; fm_point(first, a0, &t.s); out = fm_main_front(mo, len, false, t.dir); NO_STOP_AT[0] = from; }
        if (mi >= 0 && (fm_main_front(mi, len, true, t.dir) - out) * t.dir > 200) { g->mvEnd = mi + 1; g->mvEndS = fm_main_front(mi, len, true, t.dir); NO_STOP_AT[1] = to; }
    }
    nsl_player_move(g->mv, g->mv ? move_leg() + 1 : 0, g->mvArc, train_len());
    g->flyP = fly_place();                  // (a flying camera left beside the train goes with it)
    // the free camera: the player has no train. It stands far beyond the south end, out of sight and hearing and in no
    // one's way, and the world is loaded about the camera instead
    if (g->freeCam) { t.s = FREE_PARK_S; t.lever = 0; g->stoppedAt = 0; }
    memset((void*)g->crossings, 0, sizeof(g->crossings)); g->crossNew = 2;
    g->world.dir = t.dir;
    Season se = season_of(dayOfYear);
    JOB.stations = !g->stations.id || se.snow != g->world.season.snow || se.leaves != g->world.season.leaves || se.green != g->world.season.green || se.day - g->world.season.day > 4 || g->world.season.day - se.day > 4;      // (the crops go by the day itself: src/fields.cpp)
    if (JOB.stations) {
        world_set_season(g->world, se);
        if (g->stations.id) { mesh_free(g->stations); mesh_free(g->stationLights); }
        for (int i = 0; i < g->nev; i++) { mesh_free(g->ev[i].nearM); mesh_free(g->ev[i].farM); mesh_free(g->ev[i].inM); }
        g->nev = 0;
    }
    const StationPlat* pl; int left[2]; world_update_piece(g->world, g->freeCam ? g->freeS : t.s, true, left);
    job_begin(2, (JOB.stations ? world_platforms(&pl) * P_PLATFORM + P_STATIONS : 0) + left[0] * P_SECTION + left[1] * P_TILE + (g->ctaOn ? P_FILL * P_FILLS : 0) + P_REST);
}
// The pieces of a run's setting-up (sim_configure has set where it begins, when, and with what train): the stations if they are to be built, the light, the world about the train or the free camera, the other trains and the traffic
static void run_piece() {
    if (JOB.at == 0) {                                               // the ground under the stations, a platform at a time (build_stations asks for it again, and has it at once)
        const StationPlat* pl; const int n = world_platforms(&pl);
        if (JOB.stations && JOB.i < n) { world_stand_ready(g->world, pl[JOB.i].s0 - 60, pl[JOB.i].s1 + 60); JOB.i++; JOB.done += P_PLATFORM; return; }
        if (JOB.stations) { build_stations(g->world); build_far_ground(); JOB.done += P_STATIONS; }
        if (g->sky.id) mesh_free(g->sky);
        light_update(); JOB.at = 1; return;
    }
    if (JOB.at == 1) {                                               // the sections of the line, and then the tiles of the ground far off
        int left[2]; if (world_update_piece(g->world, g->freeCam ? g->freeS : g->train.s, false, left)) JOB.at = 2;
        JOB.done = m_max(JOB.done, JOB.all - P_REST - (g->ctaOn ? P_FILL * P_FILLS : 0) - left[0] * P_SECTION - left[1] * P_TILE); return;
    }
    if (JOB.at == 2 && ((g->freeCam && world_eye(g->world, g->freeEye, 1)) || world_rails_eye(g->world, eye_about(), 1))) return;      // (the free camera's: the buildings near the eye in full, a band of them at a time; and the other lines' railways near it)
    const int day = weekday_of(g->year, g->dayOfYear);
    if (JOB.at == 2) {
        landmarks_about(eye_about(), 0);
        cta_tell_player();
        cta_fill_begin(g->cta, g->clock, day, g->ctaOn); JOB.at = 3; return;
    }
    if (!cta_fill(g->cta, *g->world.route, day, CTA_FILL / P_FILLS)) { JOB.done += P_FILL; return; }
    // (the North Shore's own timetable trains: each on its own line, whichever is driven; src/line.cpp, one_timetable)
    nsl_tell_player();
    nsl_reset(g->nsl, g->clock, day, g->dstHours > 0, g->ctaOn);
    cta_tell_others(true);
    g->branches = Branches{}; g->branches.lastClock = -1;
    { const bool only = g->cnw.only; cnw_reset(g->cnw); g->cnw.only = only; for (auto& q : g->cnwGate) q.n = -1; for (int k = 0; k < CNW_MAX_TRAINS; k++) cnw_rakes_free(k); }
    traffic_reset(*g->traffic, g->clock, day);
    JOB.job = 0;
}

// The CTA's trains set out afresh, as at the start of a run but at the clock's time now: the lines filled at the traffic
// level now set (Settings, on its closing, when the level was changed with a map loaded; the owner, 23 December 2026:
// "is there any way we could instantaneously put out an updated set of trains?"). Every CTA train is taken off and the
// lines filled again by 75 minutes of service run through at once, so the trains in sight jump; none is left where the
// player's train stands or close ahead or behind on its track, nor in the way of a North Shore train where it now is
// (cta_reset, cta_route_trains). The North Shore's trains, the branches' and the road traffic are not touched.
// Says whether there were trains to set out: a free run has no other trains (sim_other_trains).
bool sim_traffic_refill() {
    if (!g || !g->world.route || !g->ctaOn) return false;
    cta_tell_player();
    cta_reset(g->cta, *g->world.route, g->clock, weekday_of(g->year, g->dayOfYear), g->ctaOn);
    cta_tell_others(true);
    return true;
}

// the line the next sim_init makes the run on (line.h): set before it, the page starting the simulator again to change it
static int WANT_LINE = LINE_MAIN;
void sim_line(int id) { WANT_LINE = id >= 0 && id < LINE_COUNT ? id : LINE_MAIN; }
int sim_line_in_use() { return LINE; }

static void init_tables() {
    form_let_go();
    g = (Sim*)el_alloc(sizeof(Sim));
    memset((void*)g, 0, sizeof(Sim));
    line_use(WANT_LINE);
    world_init(g->world, line_route(), line_scene()); world_gate_mast = gate_mast;
    {   // Tower 12: the curve a CTA train going round the Loop counterclockwise takes from Van Buren up Wabash.
        // Our southbound line turns south there instead; the curve is a quarter circle from where that
        // line runs straight along Van Buren to our northbound track on Wabash.
        const RouteData& rd = *g->world.route; Frame fa;
        g->loopA = rd.altS0 + 65; g->loopR = 0;
        if (route_alt_frame(rd, g->loopA, fa)) {
            V3 h = normalize(V3{-fa.t.x, 0, -fa.t.z});                     // the train's heading along Van Buren, toward Wabash
            double sc, lat; route_locate(rd, fa.p.x, fa.p.z, sc, lat);
            Frame fm = route_frame(rd, sc); V3 m = normalize(V3{fm.t.x, 0, fm.t.z});
            double R = m_abs(dot(fm.p - fa.p, h));
            g->loopR = R; g->loopB = sc + R; g->loopH = h; g->loopM = m; g->loopC = fa.p + m * R;
        }
    }
    {   // North Shore service ended at Roosevelt Road: the 'L' carries on south, our trains do not
        const RouteData& rd = *g->world.route; g->southEnd = -1e9;
        for (int i = 0; i < rd.nstops; i++) {
            const char* n = rd.stops[i].name; bool hit = false;
            for (int k = 0; n && n[k]; k++) if (n[k] == 'R' && n[k + 1] == 'o' && n[k + 2] == 'o' && n[k + 3] == 's') hit = true;
            if (hit) g->southEnd = rd.stops[i].s - 60;
        }
    }
    build_signals();
    build_block_signals();
    speed_board_list();              // and the speed restrictions' boards: made here, not at the first frame (the tests count the meshes alive)
    {   // a street signal's lit lens, and its glow
        const Col cols[3] = {rgb(0.30, 1.0, 0.55, 0), rgb(1.0, 0.72, 0.14, 0), rgb(1.0, 0.14, 0.08, 0)};
        for (int k = 0; k < 3; k++) {
            MeshBuilder mb; V3 n = {0, 0, 1};
            u32 v0 = mb.vert(V3{0, 0, 0}, n, cols[k]);
            for (int j = 0; j <= 10; j++) { double a = 2 * PI * j / 10; mb.vert(V3{0.095 * m_cos(a), 0.095 * m_sin(a), 0}, n, cols[k]); }
            for (int j = 0; j < 10; j++) mb.tri(v0, v0 + 1 + (u32)j, v0 + 2 + (u32)j);
            halo_cored(mb, V3{0, 0, 0.02}, HALO_BEAM, V3{0, 0, 1}, 0.55, cols[k], 200 / 255.0, 0, Col{}, 12);      // (gfx.h, halo: turned to the eye, and seen only from before the lens)
            g->trafficLamp[k] = mb.finish();
        }
        {   // a signal's post and head by themselves, for the corners that no section of the line has (the free camera's: sim_draw)
            MeshBuilder mb; const Col green = rgb(0.13, 0.20, 0.14), olive = rgb(0.24, 0.27, 0.16); const double w = SIGNAL_HEAD_W / 2, y = SIGNAL_POST_H, h = SIGNAL_HEAD_H;
            auto shaft = [&](double r, double y0, double y1, Col c) { const V3 p[4] = {{-r, 0, -r}, {-r, 0, r}, {r, 0, r}, {r, 0, -r}}; for (int k = 0; k < 4; k++) { const V3 a = p[k], b = p[(k + 1) % 4]; mb.quad(V3{a.x, y0, a.z}, V3{b.x, y0, b.z}, V3{b.x, y1, b.z}, V3{a.x, y1, a.z}, c, false, true); } };
            shaft(0.07, -0.5, y, green); shaft(w, y, y + h, olive); mb.quad(V3{-w, y + h, -w}, V3{-w, y + h, w}, V3{w, y + h, w}, V3{w, y + h, -w}, olive); g->trafficPost = mb.finish();
        }
        int nj = g->world.scene->njunctions * 4 + 1;
        g->signalY = (float*)el_alloc(sizeof(float) * (usize)nj);
        for (int i = 0; i < nj; i++) g->signalY[i] = -1e30f;
    }
    build_head_beam();
    build_ghost();
    g->skyAnchor = skyline_centre();
    g->nsky = skyline_count();
}
static double land_ground(double x, double z, bool* known = nullptr);
static double landmark_ground(double x, double z) { return world_ground(*g->world.route, x, z); }      // (skyline.h, skyline_ground_at)
static void landmark_place(int b) {
    skyline_ground_at = landmark_ground;
    g->skyPos[b] = skyline_position(b);
    // Each stands on its own ground where the map has it (Kenosha's depot is 10 m above the Loop's streets, Racine's 17 m),
    // its walls going down as far as the ground falls away under it (7 m under Pabst's brewhouses); beyond the mapped
    // ground, at its ground's height in the elevation survey (skyline.h, SKYLINE_LEVEL; until 0.3.36 on the level of the
    // Loop's streets: the Techny seminary 18 m too low)
    const RouteData& rd = *g->world.route;
    double sink = 0;
    const SkyLevel lv = b < NSKYLINE_LEVEL ? SKYLINE_LEVEL[b] : SkyLevel{(float)SKYLINE_GROUND, 0};
    g->skyPos[b].y = lv.ground;
    double ly; if (skyline_ballpark(b) || world_has_ground(rd, g->skyPos[b].x, g->skyPos[b].z) || shore_land_at(g->skyPos[b].x, g->skyPos[b].z, ly) == SHORE_LAND) {
        if (!lv.over) g->skyPos[b].y = land_ground(g->skyPos[b].x, g->skyPos[b].z);
        if (skyline_church_model(b))        // a church seen into: its floor clear of the ground anywhere under it, its walls going down where it falls away
            for (int i = 0; i < NSKYLINE; i++) {
                const SkyTier& t = SKYLINE[i]; if (t.building != b) continue;
                for (int c = 0; c < 25; c++) g->skyPos[b].y = m_max(g->skyPos[b].y, world_ground(rd, t.x + (c % 5 - 2) * 0.22 * t.ew, t.z + (c / 5 - 2) * 0.22 * t.ns));
            }
        const SkyDepot* dp = skyline_depot(b);
        double ss = 0, ll = 1e9; if (dp && dp->style > 0) route_locate(rd, g->skyPos[b].x, g->skyPos[b].z, ss, ll);
        if (ss > 0 && ss < route_length(rd) && m_abs(ll) < 100) {      // a station of the line in use: its floor at its platform's level, and clear of the ground under it (its rooms are seen into)
            // (one of another line's stands on the ground as the rest do: until 0.3.36 the Evanston line set the main line's four by its own track carried on
            // beyond its end, 70 to 174 m up in the air)
            double hi = -1e9;
            const StationSpec* sp = station_spec(dp->style); const Frame sf = route_frame(rd, ss);
            for (int c = 0; c < 25; c++) {      // over the building, along the line and square to it as it stands
                const V3 q = g->skyPos[b] + sf.t * ((c % 5 - 2) * 0.24 * sp->L) + sf.r * ((c / 5 - 2) * 0.24 * sp->W);
                hi = m_max(hi, world_ground(rd, q.x, q.z));
            }
            g->skyPos[b].y = m_max(route_frame(rd, ss).p.y + 0.22, hi + 0.05) - 0.40;
        }
        for (int i = 0; i < NSKYLINE; i++) {
            const SkyTier& t = SKYLINE[i];
            if (t.building != b || t.y0 > 0.5 || t.shape == TIER_BALLPARK) continue;
            for (int c = 0; c < 9; c++) sink = m_max(sink, g->skyPos[b].y - land_ground(t.x + (c % 3 - 1) * t.ew / 2, t.z + (c / 3 - 1) * t.ns / 2));
        }
    }
    // a depot's paving runs out to the near platform's outer edge (sim.cpp's platforms: 5.0 m out on either side)
    V3 toTrack = {0, 0, 0};
    if (skyline_depot(b)) {
        double ds, dl; route_locate(rd, g->skyPos[b].x, g->skyPos[b].z, ds, dl);
        Frame df = route_frame(rd, ds); V3 q = df.p + df.r * (dl > 0 ? 5.0 : -TRACK_SPACING - 5.0);
        toTrack = V3{q.x - g->skyPos[b].x, 0, q.z - g->skyPos[b].z};
    }
    g->skySink[b] = sink; g->skyToTrack[b] = toTrack; g->skyR[b] = 0;
    for (int i = 0; i < NSKYLINE; i++) if (SKYLINE[i].building == b) g->skyR[b] = m_max(g->skyR[b], m_max(SKYLINE[i].ew, SKYLINE[i].ns) / 2);
    g->skyFar[b] = skyline_build(g->skyPos[b], false, b, sink, toTrack);
    const bool nearer = skyline_nearer(b) > 0; if (!nearer) moving_make(b);      // (what moves of it, held as long; where its near form begins nearer than the others', with that)
    if (quality().landmarksHeld) { if (!nearer) landmark_make(b); }      // (otherwise as the eye comes near: landmarks_update)
    // (... but the Lindbergh Beacon's lamp and beams are made with the Palmolive Building's near form and seen from any
    // distance: where that form is not held it is made once here for them, and let go)
    else if (skyline_model(b) && skyline_model(b)->kind == MODEL_PALMOLIVE) { landmark_make(b); landmark_drop(b); }
    if (skyline_model(b) && skyline_model(b)->kind == MODEL_NAVY_CAMPS) { SmokeNotes notes(b); world_camps_smoke(*g->world.route, g->skyPos[b]); }      // (they are drawn with the sections, which tell the smoke nothing)
}
void sim_init() { job_begin(1, P_TABLES + skyline_count() * P_LANDMARK + P_TRAFFIC + P_TRAINS); }
static void init_piece() {
    if (JOB.at == 0) { init_tables(); JOB.at = 1; JOB.done += P_TABLES; return; }
    if (JOB.at == 1) { if (JOB.i < g->nsky) { landmark_place(JOB.i++); JOB.done += P_LANDMARK; return; } JOB.at = 2; }
    if (JOB.at == 2) {
        cta_init(g->cta, line_through(), line_through_scene()); g->cta.limit = cta_limit_at;      // (the North-South's stations: the line's in use, or the main line's where they pass it by)
        nsl_init(g->nsl); g->nsl.room = nsl_room; g->nsl.free = nsl_free;
        g->traffic = traffic_create(g->world);
        JOB.at = 3; JOB.done += P_TRAFFIC; return;
    }
    train_build(g->meshes);
    JOB.job = 0;
    if (!JOB.pieces) sim_configure(0, 99, 1950, 157, 9 * 3600, 1);               // Wilson Avenue to the end of the line built, 9 a.m. on 6 June
}

void sim_other_trains(bool on) { g->ctaOn = on; }
void sim_hide_sources(int mask) { if (g->world.hideSrc != (unsigned short)mask) { g->world.hideSrc = (unsigned short)mask; world_reload(g->world); } }
void sim_player_train(int no) { g->nsl.playerNo = no; }
void sim_consist_cta(int cars) { g->ctaCars = cars <= 0 ? 0 : cars < 2 ? 2 : cars > CTA_MAX_CARS ? CTA_MAX_CARS : cars; if (g->ctaCars) g->coachCars = 0; }
int sim_marks(double* mark, int max) { double m[MAX_STOPS]; const int n = station_marks(m); for (int i = 0; i < n && i < max; i++) mark[i] = m[i]; return n < max ? n : max; }
// (a freight, on the main line only: the train of one of the freight runs, the locomotive's cab the player's)
// The advanced controls on or off. Turned on in a run, the handle stands on the point the motors are on and the valve as the
// brake is; turned off, the lever is where the pull or the brake has it.
void sim_advanced(bool on) {
    Control& c = g->ctl; if (c.advanced == on) return;
    c.advanced = on;
    if (on) { const CtlSpec& cs = control_spec(c.kind); const int P = control_points(c.kind); c.handle = cs.handle >= P ? c.point : c.point == 0 ? 0 : c.point == 1 ? 1 : c.point <= cs.group[0].points ? 2 : 3;
              c.valve = c.cyl > 0.5 ? BV_SERVICE : c.cyl > 0.02 ? BV_LAP : BV_RELEASE; c.step = (int)(m_clamp(c.cyl, 0, 1) * BRAKE_STEPS + 0.5); c.straight = c.cyl; c.place = c.cyl > 1e-3 ? m_clamp(c.cyl, 0, 1) * BRAKE_STEPS : HSC_RELEASE; c.moving = 0; g->ctlLever = g->train.lever; }
    g->keyPower = g->keyBrake = false;
}
void sim_consist_freight(int run) { g->freight = run < 0 || LINE != LINE_MAIN ? 0 : (run < freight_run_count() ? run : 0) + 1; if (g->freight) g->ctaCars = g->coachCars = 0; }
void sim_consist(int cars) { g->coachCars = cars <= 0 ? 0 : cars < 2 ? 2 : cars > NSL_MAX_CARS ? NSL_MAX_CARS : cars; }      // the timetable train the player drives (0: none), so the computer does not run it too
void sim_field_shunts(bool on) { g->fieldShunts = on; }      // the Electroliner with its field shunts connected (the test of 21 December 1950)
static void orbit_turn(double yaw, double pitch);
void sim_look(double yaw, double pitch) {
    pitch = m_clamp(pitch, -1.45, 1.45); if (g->camera == CAM_FLY && g->flyRound > 0) orbit_turn(yaw - g->lookYaw, pitch - g->lookPitch);      // (the camera that goes round the driver is turned round it by the free look)
    g->lookYaw = yaw; g->lookPitch = pitch;
}
void sim_reset_camera() { g->camera = 0; g->lookYaw = g->lookPitch = 0; g->flying = g->flyHas = false; g->flyRound = 0; for (bool& k : g->camKey) k = false; }      // a new run starts in the cab, looking ahead

// The motorman walks through to the other cab: at a stand only. What was the rear is now the
// front, the train faces the other way, and the run is now toward the terminal that way.
// At Roosevelt Road, the end of a North Shore train's run south, the train is turned on the centre
// track: the computer takes it south over the switch into that track, the motorman walks through
// to the other cab, and it comes north over the other switch to the northbound platform, where it
// is the player's again. (Before, it changed ends where it stood and was at once on the other track.)
static bool change_ends(bool walked = false);
static bool at_south_terminal() {
    const Train& t = g->train;
    return !g->ctaCars && t.dir < 0 && ROOSEVELT_POCKET[1] > 0 && g->southEnd > ROOSEVELT_POCKET[1] && m_abs(t.s - g->southEnd) < 20;
}
static void turn_drive(double target) {              // bring the front to a stand at `target`
    Train& t = g->train; double left = (target - t.s) * t.dir;
    double want = m_min(6.5, m_sqrt(m_max(2 * 0.40 * (left - 0.3), 0.0)));
    t.emergency = false; t.lever = left < 0.5 ? -1 : m_clamp((want - t.v) * 0.9, -1.0, 0.55);
}
static void turn_step(double dt) {
    Train& t = g->train; double len = train_len();
    g->turnT += dt;
    if (g->turn == 1) {                               // south into the centre track, clear of the switch
        double stop = m_max(ROOSEVELT_POCKET[0] - len - 6, ROOSEVELT_POCKET[3] + 4);
        turn_drive(stop);
        if (t.s - stop < 0.6 && t.v < 0.05) { t.v = 0; g->turn = 2; g->turnT = 0; }
    } else if (g->turn == 2) {                        // at a stand: the motorman walks through the train
        t.lever = -1;
        if (g->turnT > 6) { g->turn = 0; bool ok = change_ends(true); g->turn = ok ? 3 : 0; g->turnT = 0; route_pocket = ok ? 2 : 0; }
    } else if (g->turn == 3) {                        // in the other cab; not out onto the northbound track while a train stands at its platform
        t.lever = -1;
        bool busy = false;
        for (int k = 0; k < NSL_MAX_TRAINS; k++) { double f, v, l; int d; if (nsl_train(g->nsl, k, f, d, v, l) && d > 0 && f > ROOSEVELT_POCKET[0] && f - l < ROOSEVELT_POCKET[4] + 120) busy = true; }
        if (g->turnT > 5 && !busy) { g->turn = 4; g->turnT = 0; }
    } else if (g->turn == 4) {                        // north over the switch to the northbound platform
        double mark[MAX_STOPS]; int n = station_marks(mark); double stop = g->southEnd + 72;
        for (int i = 0; i < n; i++) if (m_abs(mark[i] - (g->southEnd + 60)) < 30) stop = mark[i];
        turn_drive(stop);
        if (stop - t.s < 0.6 && t.v < 0.05) { t.v = 0; t.lever = -1; g->turn = 0; }
    }
}
static bool change_ends(bool walked) {
    Train& t = g->train; const RouteData& rd = *g->world.route;
    if (m_abs(t.v) > 0.05 || g->loopTurned || g->turn) return false;
    if (g->freight) return false;                                             // (a freight is driven from its head end only: its locomotive is not run round its train)
    // (0.3.24, the owner, 29 December 2026: "make change ends work to simply switch the cabs if the train is stopped and braked",
    // "if it is at one of those stops, it should do the automatic reverse". So: only at a stand with the brake applied; at
    // Roosevelt Road's end of the line the turn on the centre track as before; anywhere else the other cab at once. Until
    // 0.3.23 it needed no brake, and anywhere else the motorman first walked through the train, six seconds, stage 5.)
    if (!walked && !(t.lever < -0.05 || t.emergency)) return false;
    if (!walked && !route_wrong && at_south_terminal()) { g->turn = 1; g->turnT = 0; route_pocket = 1; return true; }      // (a train that came down the northbound track is on the right one for going back: no turn on the centre track)
    double ns = t.s - t.dir * train_len();
    if (ns < 40 || ns > route_length(rd) - 40) return false;
    if (!g->ctaCars && t.dir > 0 && ns < g->southEnd) return false;          // a North Shore train does not go south of Roosevelt Road
    const double was = t.s; const bool wrong = route_wrong;
    t.s = ns; t.dir = -t.dir; t.lever = -1; t.emergency = false; g->world.dir = t.dir; control_reset(g->ctl); g->ctlLever = -1;
    // at the Milwaukee terminal the train stands on the track it came up: it goes back down it to the crossover on the viaduct
    route_turned = !wrong && t.dir < 0 && t.s - train_len() > ROUTE_STREET0 + TERMINAL_XO_B;
    // Out on the line the train stays on the track it stands on and runs it the other way (0.3.25; the owner, 29 December 2026:
    // "when you flip cabs in the middle of the line it should stay on the same track and just reverse direction. only at the
    // ends/auto posts should you end up on an opposite track"): route_wrong, until the ends are changed again. Not at the two
    // ends of the line, which have their own ways back (the centre track at Roosevelt Road: walked; the crossover at Milwaukee:
    // route_turned), not round the Loop, where the two ways are two lines and it is on the other at once as before, and not a
    // train of the 'L', whose tracks and ends are the CTA's own (as before).
    const bool loop = rd.nalt >= 4 && m_max(was, ns) > rd.altS0 - 80 && m_min(was, ns) < rd.altS1 + 80;
    route_wrong = !wrong && !walked && !route_turned && !loop && !g->ctaCars;
    double mark[MAX_STOPS]; int n = station_marks(mark);
    if (n > 0 && (mark[g->to] - t.s) * t.dir < 0) { int far = t.dir > 0 ? n - 1 : 0; g->from = g->to; g->to = far; }
    if (!g->flying) { g->camera = 0; g->lookYaw = g->lookPitch = 0; }      // (the flying camera stays where it is: fly_step)
    g->cabLight = false;                                                   // (the other cab's light is out, as every cab's is when a run begins)
    g->gaugeLight = true; g->fan = g->buzzer = false; g->buzzFor = g->fanSpin = 0;      // (and its gauges lit, its fan still)
    g->wasMoving = false; world_update(g->world, t.s, 0);
    return true;
}
// ---- the free camera ----
// The view starts FREE_START_H over the track FREE_START_BACK short of the station chosen, looking along the line the way it
// runs north, a little down, with the station's name board ahead (a board nearer than 8 m is not drawn); W A S D move it level, the way the view looks (turned by the free look), Q and E down and up, Shift four times as
// fast. Its pace grows with its height: a walk at the ground, a light aircraft's high up. It stays above the ground and the
// lake, below 2,500 m, and within FREE_REACH of the line, where the scenery is, or in Chicago over the land to the west, as far as that is whole (shore_land.h).
static const double FREE_START_H = 10, FREE_START_BACK = 45, FREE_REACH = 6000;
void sim_free_camera(double s, int year, int dayOfYear, double clockSeconds, double dstHours) {
    const RouteData& rd = *g->world.route;
    g->freeCam = true; g->ctaCars = g->coachCars = g->freight = 0; g->turn = 0;
    g->freeS = g->freeS0 = m_clamp(s, 0, route_length(rd));
    // The eye will go where it likes, away from the line: the world is built so that the buildings a train never passes
    // closely (plain walls, a lamp or two) can be modelled in full where the eye comes to them (world_eye, below and in sim_step)
    world_roam(g->world, true); if (!traffic_beyond(*g->traffic)) traffic_streets(*g->traffic, g->world);
    // the station as the scene has it (the page's maps can put it a platform's length away: Kenosha 119 m on), and its name
    // board 12 m beyond that, FREE_START_BACK ahead of the eye (sim_draw's placards)
    const SceneData& sc = *g->world.scene; double best = 300, at = g->freeS;
    for (int i = 0; i < sc.nstations; i++) { const double d = m_abs(sc.stations[i].s - g->freeS); if (d < best) { best = d; at = sc.stations[i].s; } }
    Frame f = route_frame(rd, m_max(0.0, at + 12 - FREE_START_BACK));
    V3 h = {f.t.x, 0, f.t.z}; const double hl = length(h);
    g->freeFwd = hl > 1e-6 ? h * (1 / hl) : V3{0, 0, -1};
    g->freeEye = f.p + V3{0, FREE_START_H, 0}; g->freePitch = -0.10; g->freeVel = V3{0, 0, 0}; g->world.roamAt = g->freeEye; g->world.along = 1;
    sim_reset_camera();
    sim_configure(0, 1, year, dayOfYear, clockSeconds, dstHours);      // (with the world about the eye)
}
void sim_free_camera_off() { g->freeCam = false; for (bool& k : g->camKey) k = false; world_roam(g->world, false); if (g->traffic && traffic_beyond(*g->traffic)) traffic_streets(*g->traffic, g->world); }
static V3 look_level(V3 f) {         // the level direction of a view that looks along f before the free look turns it (free_look)
    const double c = m_cos(g->lookYaw), sn = m_sin(g->lookYaw); f = normalize(V3{f.x, 0, f.z});
    return V3{f.x * c - f.z * sn, 0, f.x * sn + f.z * c};
}
// How high the land lies anywhere: the line's own ground, and beyond it the land out to the lake and in the west (shore_land.h), or the lake, or the great plain west of that land. known: false where there is none of them
static double land_ground(double x, double z, bool* known) {
    const RouteData& rd = *g->world.route; double y, west; const int k = shore_land_at(x, z, y); const bool own = world_has_ground(rd, x, z) && k != SHORE_LAKE; if (known) *known = true;
    if (own) return world_ground(rd, x, z);
    if (k) return k == SHORE_LAND ? y : LAKE_SURFACE;
    const double plain = shore_plain(z, &west); if (west < 1e8 && x < west + PLAIN_UNDER) return plain;
    if (known) *known = false;
    return world_ground(rd, x, z);
}
static double cam_ground(V3 e) { return m_max(land_ground(e.x, e.z), LAKE_SURFACE); }      // what a camera that is flown is kept above
// How fast the camera keys move the camera they are for (the free one, or the one flown beside the train) that stands at e and looks along h, level
static void cam_pull(V3 e, V3 h, double dt) {
    const V3 r = {-h.z, 0, h.x};
    const bool* k = g->camKey;
    auto on = [](bool b) { return b ? 1.0 : 0.0; };
    const double above = e.y - cam_ground(e);
    const double speed = m_clamp(6 + above * 0.4, 6, 120) * (k[6] ? 4 : 1);
    V3 want = (h * (on(k[0]) - on(k[1])) + r * (on(k[3]) - on(k[2]))) * speed + V3{0, (on(k[4]) - on(k[5])) * speed * 0.7, 0};
    g->freeVel = g->freeVel + (want - g->freeVel) * m_min(1.0, dt * 8);       // (about an eighth of a second to come up to speed, or to stop)
}
static void free_cam_step(double dt) {
    const RouteData& rd = *g->world.route;
    const V3 h = look_level(g->freeFwd);
    cam_pull(g->freeEye, h, dt);
    V3 e = g->freeEye + g->freeVel * dt;
    double s, lat; route_locate(rd, e.x, e.z, s, lat);
    s = m_clamp(s, 0, route_length(rd));
    if (m_abs(lat) > FREE_REACH) {                                            // back towards the line
        Frame f = route_frame(rd, s); V3 d = {e.x - f.p.x, 0, e.z - f.p.z}; const double dl = length(d);
        V3 a = e; if (dl > 1e-6) { a.x = f.p.x + d.x / dl * FREE_REACH; a.z = f.p.z + d.z / dl * FREE_REACH; }
        const V3 b = {m_clamp(e.x, SHORE_ENDS[6], 0.0), e.y, m_clamp(e.z, 0.0, SHORE_ENDS[5] - SHORE_ENDS[4])}; e = length(a - e) < length(b - e) ? a : b;      // (to whichever of the two is nearer)
    }
    const double floor = cam_ground(e) + 1.7;
    if (e.y < floor) { e.y = floor; if (g->freeVel.y < 0) g->freeVel.y = 0; }
    if (e.y > floor + 2500) e.y = floor + 2500;
    g->freeEye = e; g->freeS = s;
    const double along = dot(h, route_frame(rd, s).t); g->world.dir = along >= 0 ? 1 : -1;
    g->world.roamAt = e; if (m_abs(along - g->world.along) > 0.15) g->world.along = along;      // (more of the line loaded the way it looks; not for every small turn of the head)
}
// ---- the flying camera ----
// A view of the player's own (0.3.12; the owner: "a flying camera mode like the free camera, except that it would be bound to the moving location of the train like the cameras are"). The free
// camera's keys move it, but it is tied to the moving train as the other views are and keeps the place it is given beside it. While it is flown the driving keys do nothing and the train keeps the
// power or the brake it has; flown no longer, the train is driven again from where the eye was left, and that view is one more in the camera key's round, before the cab. It is begun from any view
// but the cab (the owner: "don't offer the flying camera in the main driver camera, just the rest"), the first time in its home, going round the driver ("have orbit be the default mode").
// Its place is kept by the track the train runs on: the point of it nearest to the eye, and the way from there. So over the caboose it goes with the caboose, and behind the train it follows the
// track round the curves. The way the track runs is taken over a length that grows with the eye's distance: a short curve does not fling a far eye about.
static const double FLY_REACH = 300, FLY_HIGH = 400, FLY_FLOOR = 1.5;      // m: how far from the train it may be, level and above the rails; how high above the ground at the least
static double level_length(V3 d) { return m_sqrt(d.x * d.x + d.z * d.z); }
static V3 cta_track_point(const RouteData& rd, double behind);
// The track `ahead` metres in front of the player's train (behind its front if negative), wherever that runs: on the line, on the yards' tracks, or with a CTA train round the Loop
static Frame track_ahead(double ahead) {
    const RouteData& rd = *g->world.route;
    if (g->mv && !g->freeCam) return move_frame(ahead);
    if (!g->ctaCars) return train_frame(g->train, rd, -ahead);
    Frame f; f.p = cta_track_point(rd, -ahead); f.t = normalize(cta_track_point(rd, -ahead - 0.5) - cta_track_point(rd, -ahead + 0.5));
    f.r = normalize(cross(f.t, V3{0, 1, 0})); f.u = cross(f.r, f.t);
    return f;
}
static bool view_inside() { return !g->camCustom && !g->freeCam && (g->camera == CAM_CAB || g->camera == CAM_COACH || g->camera == CAM_LOUNGE); }      // the eye is in the train
static void view_place(V3& eye, V3& look);
static V3 turned(V3 fwd, double yaw, double pitch, double up = 0.995), free_look(V3 fwd);
static void view_of(int cam, V3& eye, V3& look) { const int now = g->camera; g->camera = cam; view_place(eye, look); g->camera = now; }
static V3 drivers_eye() { V3 eye, look; view_of(CAM_CAB, eye, look); return eye; }
static void fly_axes(double at, double away, V3& p, V3& t, V3& r) {      // the track there, and the level way it runs and to the right of that, for an eye so far from it
    const double w = m_clamp(away / 2, 4, 60); const V3 d = track_ahead(at + w).p - track_ahead(at - w).p;
    p = track_ahead(at).p; t = normalize(V3{d.x, 0, d.z}); r = {-t.z, 0, t.x};
}
static void fly_view(V3& eye, V3& dir) {
    V3 p, t, r; const V3 o = g->flyOff, d = g->flyDir; const double round = g->flyRound; fly_axes(round > 0 ? 0 : g->flyAt, round > 0 ? round : level_length(o), p, t, r);
    dir = t * d.x + r * d.z + V3{0, d.y, 0};
    if (round > 0) { const V3 c = drivers_eye(); eye = c - dir * round + V3{0, g->flyLift, 0}; if (g->flyLift > 0) dir = normalize(c - eye); }
    else eye = p + t * o.x + r * o.z + V3{0, o.y + g->flyLift, 0};
}
static V3 fly_place() { return g->flyRound > 0 ? drivers_eye() : track_ahead(g->flyAt).p; }      // what it is tied to
static void fly_put(V3 e, V3 dir) {           // it is at e and looks along dir: the track nearest there, looked for downhill along it from where it was
    const double a0 = -train_len() - FLY_REACH, a1 = FLY_REACH;
    auto from = [&](double a) { return level_length(e - track_ahead(a).p); };
    double at = m_clamp(g->flyAt, a0, a1), d = from(at);
    for (int i = 0; i < 40; i++) {
        const Frame f = track_ahead(at); double step = m_clamp(dot(e - f.p, f.t), -40, 40); bool nearer = false;
        for (; m_abs(step) > 0.02 && !nearer; step *= 0.5) { const double a = m_clamp(at + step, a0, a1), q = from(a); if (q < d - 1e-6) { at = a; d = q; nearer = true; } }
        if (!nearer) break;
    }
    V3 p, t, r; fly_axes(at, d, p, t, r); const V3 o = e - p;
    g->flyAt = at; g->flyOff = {dot(o, t), o.y, dot(o, r)}; g->flyDir = {dot(dir, t), dir.y, dot(dir, r)}; g->flyLift = 0;
    g->flyP = p; g->flyEye = e; g->flyLook = dir; g->flyHas = true; g->flyRound = 0;
}
// Round the driver (the owner: "not only do you focus the driver, your controls rotate around the driver's camera location rather than move in space"): the eye is flyRound from the driver's place and always looks at it. Left
// and right take it around, up and down over and under, ahead and back nearer and farther, and the free look turns it round likewise. It stays so when the train is driven again, until it is flown otherwise.
static const double ORBIT_NEAR = 5, ORBIT_AROUND = 0.6, ORBIT_OVER = 0.4, ORBIT_CLOSER = 0.7;      // m; radians a second, and how fast the distance shrinks or grows (times itself, a second); fast, three times that
static void orbit_set(V3 dir) { V3 p, t, r; fly_axes(0, g->flyRound, p, t, r); g->flyDir = {dot(dir, t), dir.y, dot(dir, r)}; }
static void orbit_turn(double yaw, double pitch) {      // (from below no steeper than 30 degrees, and not down into the ground)
    V3 p, t, r; const V3 d = g->flyDir; fly_axes(0, g->flyRound, p, t, r); const V3 now = t * d.x + r * d.z + V3{0, d.y, 0}, next = turned(now, yaw, pitch, 0.5), e = drivers_eye() - next * g->flyRound;
    orbit_set(next.y > now.y && e.y < cam_ground(e) + FLY_FLOOR ? turned(now, yaw, 0) : next);
}
static void orbit(bool on) {                  // it stays where it is, and turns to the driver; or goes on from there as before
    V3 eye, dir; fly_view(eye, dir); g->freeVel = {0, 0, 0}; g->lookYaw = g->lookPitch = 0;
    if (!on) { fly_put(eye, dir); return; }
    const V3 c = drivers_eye(), to = c - eye; g->flyRound = m_max(length(to), ORBIT_NEAR); g->flyLift = 0; orbit_set(length(to) > 0.1 ? normalize(to) : dir); g->flyP = c;
}
static void orbit_step(double dt) {
    const bool* k = g->camKey; auto on = [](bool b) { return b ? 1.0 : 0.0; }; const double fast = k[6] ? 3 : 1;
    const V3 want = {(on(k[3]) - on(k[2])) * ORBIT_AROUND * fast, (on(k[4]) - on(k[5])) * ORBIT_OVER * fast, (on(k[0]) - on(k[1])) * ORBIT_CLOSER * fast};
    g->freeVel = g->freeVel + (want - g->freeVel) * m_min(1.0, dt * 8);
    const V3 v = g->freeVel; if (length(v) < 1e-4) { g->freeVel = {0, 0, 0}; return; }
    V3 eye, dir; const double lift = g->flyLift; g->flyLift = 0; fly_view(eye, dir); g->flyLift = lift; g->flyRound = m_clamp(g->flyRound * m_exp(-v.z * dt), ORBIT_NEAR, m_max(FLY_REACH, g->flyRound)); orbit_set(dir); orbit_turn(-v.x * dt, -v.y * dt);
}
static const V3 FLY_HOME = {-34, 13, -4.5};      // m from the driver's place: along the track, up, to the right (so over the other track, clear of the gantries below and of the power line's towers beside, and over the street downtown)
static void fly_home() {                      // to where it starts from, going round the driver: behind the cab and above it, looking the way the train runs
    g->flyRound = length(FLY_HOME); g->flyDir = FLY_HOME * (-1 / g->flyRound); g->flyAt = g->flyLift = 0; g->flyHas = true; g->flyP = drivers_eye(); g->freeVel = {0, 0, 0}; g->lookYaw = g->lookPitch = 0;
}
static void fly(bool on) {
    for (bool& k : g->camKey) k = false; g->freeVel = {0, 0, 0}; g->keyPower = g->keyBrake = g->keyHorn = g->keyBell = false; g->buzzer = false;
    if (on) {      // from where it was left, the first time from its home
        if (!g->flyHas) fly_home();
        if (g->camera == CAM_FLY && !g->flyRound) { V3 eye, look; fly_view(eye, look); fly_put(eye, free_look(look)); }      // (the free look it was left with is its own now)
        g->camera = CAM_FLY; g->flyP = fly_place(); g->lookYaw = g->lookPitch = 0;
    }
    g->flying = on;
}
int sim_flying() { return !g->flying ? 0 : g->flyRound > 0 ? 2 : 1; }
static void fly_aim() {                       // it stays where it is and looks at the driver's place in the cab
    V3 eye, dir; fly_view(eye, dir); V3 to = drivers_eye() - eye; if (g->flyRound > 0) { g->lookYaw = g->lookPitch = 0; return; }      // (going round it, it does already)
    const double least = 0.1 * m_abs(to.y); if (level_length(to) < least) to = to + look_level(dir) * least;      // (from right above: a little forward of straight down)
    if (length(to) > 1) fly_put(eye, normalize(to));
    g->lookYaw = g->lookPitch = 0;
}
static void fly_step(double dt) {             // after the train has moved
    if (g->camera != CAM_FLY || g->freeCam) return;
    const Train& t = g->train; const double ran = m_abs(t.v) * dt; V3 eye, dir;
    // (the ends changed over, a train out of its yard: the track in front of it or behind is another in one step. It stays where it is then, and goes on from there; a train set down elsewhere takes it along)
    const double leap = length(fly_place() - g->flyP); if (!g->flyRound && leap > 1 + 2 * ran && leap < 200) fly_put(g->flyEye, g->flyLook);
    if (g->flyRound > 0 && g->flying) orbit_step(dt);
    fly_view(eye, dir);
    const V3 h = g->flyRound > 0 ? normalize(V3{dir.x, 0, dir.z}) : look_level(dir);
    if (g->flying && !g->flyRound) cam_pull(eye, h, dt); else if (!g->flying) g->freeVel = {0, 0, 0};
    bool held = false; for (int k = 0; k < 6; k++) held |= g->camKey[k];
    if (!held && length(g->freeVel) < 0.02) g->freeVel = {0, 0, 0};
    if (length(g->freeVel) > 0 && !g->flyRound) {
        V3 e = eye + g->freeVel * dt; const V3 q = track_ahead(m_clamp(g->flyAt, -train_len(), 0.0)).p; const double l = level_length(e - q);
        if (l > FLY_REACH) { e.x = q.x + (e.x - q.x) / l * FLY_REACH; e.z = q.z + (e.z - q.z) / l * FLY_REACH; }
        e.y = m_max(m_min(e.y, q.y + FLY_HIGH), cam_ground(e) + FLY_FLOOR);
        fly_put(e, dir);
    } else {      // over ground that comes in its way it rises, and sinks back after it
        const double low = eye.y - g->flyLift, here = cam_ground(eye) + FLY_FLOOR; const V3 now = fly_place(), on = eye + (now - g->flyP) * (dt > 1e-6 && leap < 200 ? 0.7 / dt : 0);
        const double want = m_max(0.0, m_max(here, cam_ground(on) + FLY_FLOOR) - low);
        g->flyLift += (want - g->flyLift) * m_min(1.0, dt * (want > g->flyLift ? 6 : 1.5)); g->flyLift = m_max(g->flyLift, here - 1.0 - low); if (g->flyLift < 0.002 && want <= 0) g->flyLift = 0;
        fly_view(eye, dir); g->flyP = now; g->flyEye = eye; g->flyLook = dir;
    }
    // looking back from high up, it is the line behind that more is loaded of
    const Frame f = track_ahead(g->flyRound > 0 ? 0 : g->flyAt); const double c = dot(h, f.t); if (eye.y - f.p.y < 25 || c > 0.3) g->world.dir = t.dir; else if (c < -0.3) g->world.dir = -t.dir;
}

void sim_key(int key, int down) {
    const bool cam = g->freeCam || g->flying;      // the keys are a camera's: the free camera has no train to drive, and beside the flying one the train keeps its lever
    if (cam && key >= KEY_CAM_FWD && key <= KEY_CAM_FAST) g->camKey[key - KEY_CAM_FWD] = down != 0;
    const bool adv = g->ctl.advanced && !g->turn;      // (the advanced controls: each press a point of the controller, a position of the brake valve)
    if (!cam && key == KEY_POWER) g->keyPower = down != 0 && !adv;
    if (!cam && key == KEY_BRAKE) g->keyBrake = down != 0 && !adv;
    if (!cam && adv && down) {
        if (key == KEY_POWER) control_notch(g->ctl, 1);
        if (key == KEY_BRAKE) control_notch(g->ctl, -1);
        if (key == KEY_BRAKE_APPLY) control_valve(g->ctl, 1, g->train.emergency);
        if (key == KEY_BRAKE_RELEASE) control_valve(g->ctl, -1, g->train.emergency);
    }
    if (!down && (key == KEY_POWER || key == KEY_BRAKE)) control_notch_let_go(g->ctl);                 // (the controller's handle stays on its place)
    if (!down && (key == KEY_BRAKE_APPLY || key == KEY_BRAKE_RELEASE)) control_valve_let_go(g->ctl);      // (the Electroliner's handle stays where it is let go)
    if (!cam && key == KEY_HORN) g->keyHorn = down != 0;
    // (the bell rings while its key or button is held, and for a touch of it 0.45 s: an air ringer under the floor, which strikes
    // for as long as its valve is open. Until 0.3.22 the key turned an automatic bell on and off. The owner's recording from
    // the cab has the bell in bursts, the one pointed out a second long with eight uneven strokes: docs/DATA.md.)
    if (!cam && key == KEY_BELL) { g->keyBell = down != 0; if (down) { g->bellFor = 0.45; g->bell = true; } }
    if (!down) return;
    if (key == KEY_CONFIDENCE) { g->world.showConfidence = !g->world.showConfidence; world_reload(g->world); }
    if (key == KEY_UNDATED) { g->world.hideUndated = !g->world.hideUndated; world_reload(g->world); }
    if (key == KEY_RECONSTRUCTED) sim_hide_sources(g->world.hideSrc ^ SRC_INVENTED);
    if (key == KEY_RESET) { if (g->freeCam) sim_free_camera(g->freeS0, g->year, g->dayOfYear, g->clock, g->dstHours); else if (g->flying) fly_home(); else sim_configure(g->from, g->to, g->year, g->dayOfYear, g->clock, g->dstHours); }
    if (key == KEY_FLY && !g->freeCam && (g->flying || g->camera != CAM_CAB)) fly(!g->flying);
    if (key == KEY_AIM && g->flying) fly_aim();
    if (key == KEY_ORBIT && g->flying) orbit(!g->flyRound);
    if (cam) return;
    if (key == KEY_EMERGENCY && !g->turn) { g->train.emergency = true; g->train.lever = -1; if (g->ctl.advanced) { g->ctl.valve = BV_EMERGENCY; g->ctl.step = HSC_EMERGENCY; g->ctl.place = HSC_EMERGENCY; g->ctl.moving = 0; g->ctl.cyl = 1; g->ctlLever = -1; } }
    if (key == KEY_CAMERA) {
        g->camera = (g->camera + 1) % (g->flyHas ? CAM_COUNT + 1 : CAM_COUNT); g->lookYaw = g->lookPitch = 0; g->world.dir = g->train.dir;
    }
    if (key == KEY_ENDS) change_ends();
    if (key == KEY_CAB_LIGHT) g->cabLight = !g->cabLight;
}

// what the North Shore's own trains know of the player's (a freight on the yards' tracks is on the main line, for the trains
// that keep clear of the player's, only while some of it is on its own main track)
static void nsl_tell_player() {
    const Train& t = g->train; double plen = train_len(), h0, h1;
    if (g->mv && !fm_holds(move_leg(), g->mvArc, plen, t.dir > 0 ? 0 : 1, 0, &h0, &h1)) plen = 0;
    // (where the driven line and that of one of them are not one track, it is on theirs only about the junction: nsl_step, plDir. Its way across their southbound track they are told by the CTA's side: survey_player, src/cta.cpp)
    // (on the other direction's track, route_wrong: the trains whose track that is are told of a train of the first class at a
    // stand on it, its end toward them, and wait behind it; the trains of the way it runs have their own track clear)
    if (route_wrong) nsl_player(g->nsl, t.s - t.dir * train_len(), -t.dir, plen, 0, true, false);
    else nsl_player(g->nsl, t.s, t.dir, plen, m_abs(t.v), !g->coachCars && !g->ctaCars && !g->freight, g->freight != 0);
    nsl_player_move(g->mv, g->mv ? move_leg() + 1 : 0, g->mvArc, train_len());
}
double SIM_STEP_MS[SIM_STEP_PARTS];      // (the tools, which give a clock: WORLD_CLOCK. What each part of the last step took, ms: the CTA's trains, ours, the branches', the road vehicles, the world, the rest)
static void cab_step(double dt);
// What the gauges read: the cab's board, the gauge HUD and the page's readout go by these. The ammeter: the line's current
// (control.h) and 40 A with the controller on; without the controller, by the lever (ASSUMED scale: 520 A, the full
// parallel current, to the base speed, falling away above it).
static double ammeter() {
    const Train& t = g->train;
    if (t.ctl) return control_line_amps(g->ctl) + (g->ctl.point > 0 ? 40 : 0);
    const double pw = t.emergency ? 0 : m_max(t.lever, 0.0);
    return pw * 520 * m_min(1.0, 17.0 / m_max(m_abs(t.v), 17.0)) + (pw > 0.02 ? 40 : 0);
}
static int gauge_hands(CabHand* hand) {
    const Train& t = g->train;
    const double br = t.emergency ? 1 : t.ctl ? m_clamp(g->ctl.cyl, 0, 1) : m_max(-t.lever, 0.0);
    return train_cab_hands(ammeter(), m_abs(t.v) / 0.44704, br, g->air, hand, t.ctl ? g->ctl.pipe : -1);
}
void sim_step(double dt) {
    cab_step(dt);
    Train& t = g->train; double lapT = WORLD_CLOCK ? WORLD_CLOCK() : 0; if (WORLD_CLOCK) for (double& k : SIM_STEP_MS) k = 0;
    auto lap = [&](int k) { if (!WORLD_CLOCK) return; const double n = WORLD_CLOCK(); SIM_STEP_MS[k] += n - lapT; lapT = n; };
    if (g->freeCam) free_cam_step(dt);                  // (no train of the player's: the camera goes where it is sent)
    else if (g->turn) turn_step(dt);                    // (the computer has the train: Roosevelt Road's centre track)
    else {
        // (0.2.15) A dead band between power and brake: the handle's travel is the lever's and LEVER_DEAD more each side of
        // off, so that coming back from power it rests at off for a third of a second of the key before the brake comes on
        // (and the other way), instead of passing straight through.
        const double Z = LEVER_DEAD;
        double r = t.lever > 0 ? t.lever + Z : t.lever < 0 ? t.lever - Z : m_clamp(g->leverDead, -Z, Z);
        if (g->keyPower) r = m_min(r + 0.7 * dt, 1 + Z);
        if (g->keyBrake) r = m_max(r - 0.7 * dt, -1 - Z);
        t.lever = r > Z ? r - Z : r < -Z ? r + Z : 0; g->leverDead = m_clamp(r, -Z, Z);
    }
    const RouteData& rd = *g->world.route;
    double before = t.s;
    if (g->freight) { double locos = 0; const double mass = freight_run_mass(g->freight - 1, &locos); int nv = 0; freight_run_cars(g->freight - 1, &nv); train_use_freight(locos, mass, nv); }
    else train_use(g->ctaCars ? TRAIN_CTA : g->coachCars ? TRAIN_COACHES : TRAIN_ELECTROLINER, g->ctaCars ? g->ctaCars : g->coachCars, g->fieldShunts);
    // The controller and the brake valve (control.h) give the pull and the brake: worked by the lever, or by hand with the
    // advanced controls. (Not while the computer has the train, Roosevelt Road's turn: the lever's plain physics then.)
    const bool eng = !g->freeCam && !g->turn;
    t.ctl = eng;
    if (eng) {
        int ck = g->ctaCars ? CTL_CTA : g->coachCars ? CTL_COACH : CTL_ELECTROLINER;
        if (g->freight) { int nv = 0; const FreightCar* fc = freight_run_cars(g->freight - 1, &nv); const int lk = nv > 0 ? fc[0].kind : FR_LOCO_459; ck = lk == FR_LOCO_458 ? CTL_458 : lk == FR_LOCO_455 ? CTL_455 : lk == FR_LOCO_PUP ? CTL_453 : CTL_459; }
        control_use(g->ctl, ck);
        // (by hand the lever is only what the simulator shows of them: where something else has set it since, a new run's or a
        // change of ends' full brake, the end of the track's power off, the controller and the valve follow)
        if (g->ctl.advanced && m_abs(t.lever - g->ctlLever) > 1e-6) { if (t.lever <= -0.999) control_reset(g->ctl); else if (t.lever == 0 && g->ctlLever > 0) g->ctl.handle = 0; }
    }
    for (double left = g->freeCam ? 0 : dt; left > 1e-9;) {              // fixed small steps keep the physics stable
        double h = left > 1.0 / 120 ? 1.0 / 120 : left;
        if (eng) { control_step(g->ctl, t.v, t.lever, t.emergency, h); t.ctlEffort = g->ctl.effort; t.ctlDecel = g->ctl.decel; }
        train_step(t, rd, h);
        {   // the main reservoir: what the brake and the horn draw, what leaks away, what the compressor puts back while its governor has it running
            const double cyl = t.emergency ? 1 : eng ? m_clamp(g->ctl.cyl, 0, 1) : m_clamp(-t.lever, 0, 1);
            g->air = m_max(g->air - m_max(cyl - g->airCyl, 0.0) * AIR_STOP - (g->keyHorn ? AIR_HORN * h : 0) - AIR_LEAK * h + (g->pumpOn ? AIR_FILL * h : 0), AIR_LEAST);
            g->airCyl = cyl; if (g->air < AIR_IN) g->pumpOn = true; else if (g->air > AIR_OUT) g->pumpOn = false;
        }
        left -= h;
    }
    if (eng && g->ctl.advanced) { t.lever = g->ctl.effort > 0 ? m_clamp(g->ctl.effort / train_start_effort(), 0.02, 1) : -m_clamp(g->ctl.cyl, 0, 1); g->ctlLever = t.lever; }
    // On the Evanston line a CTA train's run ends at Linden: the line beyond is the North Shore's (line_cta_end)
    if (g->ctaCars && t.dir > 0 && line_cta_end() > 0 && t.s > line_cta_end()) { t.s = line_cta_end(); t.v = 0; if (t.lever > 0) t.lever = 0; }
    // The end of North Shore service going south: a train that comes down from the north stops
    // short of the 'L' tracks beyond Roosevelt Road (one that starts south of it may go on).
    if (route_pocket == 2 && !g->turn && (t.dir < 0 || t.s - train_len() > ROOSEVELT_POCKET[1] + 2)) route_pocket = 0;      // (out of the centre track and clear of its switch)
    if (!g->ctaCars && !g->turn && route_pocket != 1 && t.dir < 0 && before >= g->southEnd && t.s < g->southEnd) { t.s = g->southEnd; t.v = 0; if (t.lever > 0) t.lever = 0; }
    // A train on the other direction's track (route_wrong) goes no further that way than the Loop: it stops 80 m short of
    // where the two ways part into two lines, from the north as from the south.
    if (route_wrong && rd.nalt >= 4) {
        const double a = rd.altS0 - 80, b = rd.altS1 + 80;
        if (t.dir > 0 && before <= a && t.s > a) { t.s = a; t.v = 0; if (t.lever > 0) t.lever = 0; }
        if (t.dir < 0 && before >= b && t.s < b) { t.s = b; t.v = 0; if (t.lever > 0) t.lever = 0; }
    }
    // A CTA train goes round the Loop the other way about (counterclockwise, on the outer track): having
    // come down Wells and along Van Buren, at Tower 12 it turns north up Wabash instead of going on south.
    if (g->ctaCars && g->loopR > 0 && t.dir < 0 && before >= g->loopA && t.s < g->loopA) {
        double Lc = PI / 2 * g->loopR;
        g->loopTurned = true; g->turnS = g->loopB - Lc; t.s = g->turnS + (g->loopA - t.s); t.dir = 1; g->world.dir = 1;
    }
    if (g->loopTurned && t.dir > 0 && t.s - train_len() - 20 > g->loopB) g->loopTurned = false;
    if (g->freight && !g->freeCam) {                       // (after 0.2.82) a freight on the yards' tracks, or coming to its yard's switch
        if (g->mv) player_move_step((t.s - before) * t.dir);
        else if (g->mvEnd && !g->mvDone && (t.s - g->mvEndS) * t.dir >= 0 && (before - g->mvEndS) * t.dir < 0) {
            g->mv = g->mvEnd; g->mvIn = true; g->mvLeg = 0; g->mvArc = train_len() + 5 + (t.s - g->mvEndS) * t.dir;
        }
    }
    g->time += dt;
    g->clock += dt;
    if (g->clock >= 86400) { g->clock -= 86400; g->dayOfYear++; }
    light_update();
    crossings_step(dt);
    {   // the line held by trains, or about to be: where cars wait at a crossing without gates
        static double spans[2 * (2 * NSL_MAX_TRAINS + CTA_MAX_TRAINS + 4)]; int ns = 0;
        auto add = [&](double front, int dir, double v, double len) {
            double rear = front - dir * (len + 10), ahead = front + dir * m_max(v * 20, 60);
            spans[ns * 2] = m_min(rear, ahead); spans[ns * 2 + 1] = m_max(rear, ahead); ns++;
        };
        if (g->mv) { for (int tr = 0; tr < 2; tr++) { double a, b; if (fm_holds(move_leg(), g->mvArc, train_len(), tr, m_abs(t.v) > 0.2 ? m_max(m_abs(t.v) * 20, 30.0) : 0.0, &a, &b)) { spans[ns * 2] = a - 10; spans[ns * 2 + 1] = b + 10; ns++; } } }
        else add(t.s, t.dir, t.v, train_len());
        for (int k = 0; k < NSL_MAX_TRAINS; k++) { double f, v, l; int d; if (nsl_train(g->nsl, k, f, d, v, l)) add(f, d, v, l); }
        { static OwnTrain ct[CTA_MAX_TRAINS]; const int n = own_trains(ct); for (int k = 0; k < n; k++) add(ct[k].f, ct[k].d, ct[k].v, ct[k].l); }
        for (int k = 0; k < NSL_MAX_TRAINS; k++) {         // (after 0.2.82) a freight on the yards' tracks: what it has of the main, or will have in 20 s
            double sp[2][2]; const int n = nsl_move_holds(g->nsl, k, 20.0, sp);
            for (int q = 0; q < n; q++) { spans[ns * 2] = sp[q][0] - 10; spans[ns * 2 + 1] = sp[q][1] + 10; ns++; }
        }
        {   // (after 0.2.82) the trains on the yards' tracks, for the streets that cross those tracks
            int ml[TRAFFIC_MOVES], nm = 0; double ma[TRAFFIC_MOVES], mb[TRAFFIC_MOVES];
            if (g->mv && !g->freeCam) { ml[nm] = move_leg(); ma[nm] = g->mvArc - train_len() - 10; mb[nm] = g->mvArc + (m_abs(t.v) > 0.2 ? m_max(m_abs(t.v) * 20, 30.0) : 0.0); nm++; }
            for (int k = 0; k < NSL_MAX_TRAINS && nm < 8; k++) {
                const NslTrain& o = g->nsl.trains[k]; if (!g->nsl.on || !o.live || !o.move) continue;
                ml[nm] = o.leg - 1; ma[nm] = o.arc - nsl_length(g->nsl, k) - 10; mb[nm] = o.arc + (o.yard == 2 || o.yard == 3 ? m_max(o.v * 20, 30.0) : 0.0); nm++;
            }
            {   // (not yet published) ... and the Chicago & North Western's freights on its own tracks (src/cnw.h): what each has of its course, or will have in 20 s
                int cc[CNW_MAX_TRAINS]; double ca[CNW_MAX_TRAINS], cb[CNW_MAX_TRAINS]; const int n = cnw_holds(g->cnw, 20.0, cc, ca, cb, CNW_MAX_TRAINS);
                for (int q = 0; q < n && nm < TRAFFIC_MOVES; q++) { ml[nm] = CNW_LEG0 + cc[q]; ma[nm] = ca[q]; mb[nm] = cb[q]; nm++; }
            }
            traffic_moves(*g->traffic, ml, ma, mb, nm);
        }
        if (g->freeCam) traffic_about(*g->traffic, g->freeEye);
        lap(5); traffic_step(*g->traffic, g->crossings, spans, ns, g->clock, g->freeCam ? g->freeS : t.s, dt); lap(3);
    }
    cta_tell_player(); cta_tell_others();
    cta_step(g->cta, rd, g->clock, weekday_of(g->year, g->dayOfYear), dt); lap(0);
    nsl_tell_player();
    nsl_step(g->nsl, g->clock, weekday_of(g->year, g->dayOfYear), g->dstHours > 0); lap(1);
    { Frame pf = train_frame(t, rd, 0), pb = train_frame(t, rd, train_len()); if (g->mv) { pf.p = fm_point(move_leg(), g->mvArc); pb.p = fm_point(move_leg(), g->mvArc - train_len()); } g->branches.on = g->nsl.on; branch_step(g->branches, g->clock, weekday_of(g->year, g->dayOfYear), g->dstHours > 0, pf.p, pb.p); }
    {   // the Chicago & North Western's freights on its own tracks (src/cnw.h). They wait for every train of ours where the two railroads cross on the level, which is on the main line.
        static CnwOther ot[NSL_MAX_TRAINS + 1]; int no = 0;
        if (!g->freeCam && !g->mv && LINE == LINE_MAIN) ot[no++] = CnwOther{t.s, t.dir, m_abs(t.v), train_len()};
        for (int k = 0; k < NSL_MAX_TRAINS; k++) { double f, v, l; int d; if (nsl_train(g->nsl, k, f, d, v, l, LINE_MAIN)) ot[no++] = CnwOther{f, d, m_abs(v), l}; }
        g->cnw.on = g->nsl.on || g->cnw.only; cnw_step(g->cnw, g->clock, g->dayOfYear, ot, no);
    }
    fly_step(dt);
    lap(2); world_update(g->world, g->freeCam ? g->freeS : t.s, 1);
    if (g->freeCam ? !world_eye(g->world, g->freeEye, 1) : !g->world.busy) world_rails_eye(g->world, eye_about(), 1);
    lap(4); float* H = g->hud;
    H[HUD_SPEED] = (float)(g->freeCam ? 0 : t.v); H[HUD_S] = (float)(g->freeCam ? g->freeS : t.s); H[HUD_LENGTH] = (float)route_length(rd);
    H[HUD_GRADE] = (float)t.grade; H[HUD_LEVER] = (float)t.lever; H[HUD_ACCEL] = (float)t.accel;
    { const Control& c = g->ctl; const bool on = c.kind >= 0 && !g->freeCam; const CtlSpec& cs = control_spec(c.kind);
      H[HUD_CTL_ADVANCED] = c.advanced ? 1 : 0; H[HUD_CTL_POINT] = on ? (float)c.point : 0; H[HUD_CTL_POINTS] = on ? (float)control_points(c.kind) : 0;
      H[HUD_CTL_HANDLE] = on ? (float)c.handle : 0; H[HUD_CTL_HANDLES] = on ? (float)(c.advanced ? cs.handle : control_points(c.kind)) : 0;
      H[HUD_CTL_CIRCUIT] = on ? (float)control_circuit(c.kind, c.point) : 0; H[HUD_CTL_RUNNING] = on && control_running(c.kind, c.point) ? 1 : 0;
      H[HUD_CTL_AMPS] = on ? (float)ammeter() : 0; H[HUD_CTL_LOAD] = on ? (float)control_load(c) : 0; H[HUD_CTL_RUNS] = on ? (float)control_running_places(c.kind) : 0; H[HUD_CTL_TRIPPED] = on && c.tripped ? 1 : 0;
      H[HUD_BRAKE_KIND] = (float)cs.brake; H[HUD_BRAKE_POS] = (float)(cs.brake == BRAKE_SELF ? c.place : (double)c.valve); H[HUD_BRAKE_CYL] = on ? (float)c.cyl : 0; }
    H[HUD_GAUGES] = !gauge_hud_wanted() ? 0 : GAUGE_HUD_SHUT ? -1 : 1;
    H[HUD_SECTIONS] = (float)g->world.loadedCount; H[HUD_CAMERA] = (float)g->camera;
    H[HUD_EMERGENCY] = t.emergency ? 1 : 0; H[HUD_TURN] = (float)g->turn; H[HUD_WRONG] = route_wrong ? 1 : 0;
    g->limitClock -= dt;
    if (g->limitClock <= 0 && !g->freeCam) {
        double now, next, dist; speed_limits(rd, t, train_len(), now, next, dist);
        H[HUD_LIMIT] = (float)(now > 1e8 ? 0 : now); H[HUD_LIMIT_NEXT] = (float)next; H[HUD_LIMIT_DIST] = (float)dist; g->limitClock = 0.2;
    }
    // A stop counts when the train comes to a stand with its front within 25 m of the mark.
    double mark[MAX_STOPS]; int nmark = station_marks(mark);
    double next = -1; int nexti = -1; bool listed = false;
    for (int i = 0; i < nmark; i++) listed |= saFlag[i];
    for (int i = 0; i < nmark; i++) {
        if (listed && !saFlag[i]) continue;                                   // not a call of this run
        double ahead = (mark[i] - t.s) * t.dir;
        if (g->freight && g->mv && !g->mvIn && i == g->from) continue;        // (leaving its yard: the place it is leaving is not the next)
        if (g->freight && g->mvEnd && i == g->to) {                           // (its run ends in a yard: as far as where it is to stand there)
            if (g->mvDone) continue;
            ahead = g->mv && g->mvIn ? fm_remaining(g->mv - 1, g->mvLeg, g->mvArc, train_len(), true) : (g->mvEndS - t.s) * t.dir + fm_remaining(g->mvEnd - 1, 0, train_len() + 5, train_len(), true);
            if (ahead < 27) ahead = 27;
        }
        if (ahead > 26 && (next < 0 || ahead < next)) { next = ahead; nexti = i; }
    }
    H[HUD_NEXT_STOP] = (float)next; H[HUD_NEXT_STOP_NO] = (float)(nexti + 1);       // which: 1 the first of the stops the page lists for this train
    if (t.v != 0) { g->wasMoving = true; g->stoppedAt = 0; }
    else if (g->wasMoving) {
        g->wasMoving = false;
        if (g->freight && g->mv) { if (g->mvDone) { g->stoppedAt = g->to + 1; g->stopsMade++; } }      // (on the yards' tracks: only the end of its run there is a stop made)
        else for (int i = 0; i < nmark; i++) if (m_abs(t.s - mark[i]) < 25 && !(g->freight && g->mvEnd && i == g->to)) { g->stoppedAt = i + 1; g->stopsMade++; }
    }
    H[HUD_STOPPED_AT] = (float)g->stoppedAt; H[HUD_STOPS_MADE] = (float)g->stopsMade;
    H[HUD_DEST] = (float)(g->to + 1); H[HUD_CLOCK] = (float)g->clock; H[HUD_DIR] = (float)t.dir; H[HUD_LIT] = g->light[13];
    {   // the next block signal ahead and what it shows
        const SceneData& scn = *g->world.scene; int best = -1; double bd = 3000;
        for (int i = 0; i < scn.nsignals; i++) { if (scn.signals[i].dir != t.dir) continue; double ahead = (scn.signals[i].s - t.s) * t.dir; if (ahead > 0 && ahead < bd) { bd = ahead; best = i; } }
        H[HUD_SIGNAL] = best < 0 || g->mv ? -1.0f : (float)block_aspect(scn, best, t); H[HUD_SIGNAL_DIST] = (float)bd;
        { double od; int ono; int ost = nsl_order(&od, &ono); if (!ost && g->freight && !g->freeCam) ost = player_move_notice(rd, &od, &ono); H[HUD_ORDER] = (float)ost; H[HUD_ORDER_DIST] = (float)od; H[HUD_ORDER_NO] = (float)ono; }
    }
    lap(5);
}

struct View { V3 eye, r, u, b; double tanW, tanH, nearZ, farZ; };      // the eye, its right, up and back; half the picture's width and height at unit distance, its near and far planes

static void draw(const View& v, const Mesh& m, const Placement& p, bool blend, int flags = 0);
// Where the track is under the player's CTA train, `behind` metres back from its front: on the
// southbound line round the Loop, on the line beside ours going south, on ours going north; and
// while it turns from Van Buren up Wabash, behind the turn on Van Buren still, easing across to
// our track on Wabash.
// How far along the line the place lies that is `behind` metres back from s on the track beside ours, by that track's own length: outside a sharp curve it is longer than the line's
// measure (into Kimball, round a curve of 36 m, by a sixth: the cars of an inbound train stood 2.3 m apart there), inside one shorter.
static double southbound_back(const RouteData& rd, double s, double behind) {
    auto at = [&](double q) { const Frame f = route_frame(rd, q); return f.p + f.r * route_southbound(rd, q); };
    const double way = behind < 0 ? -1 : 1; double left = m_abs(behind); V3 p = at(s);
    while (left > 1e-6) {
        const double h = m_min(left, 5.0), q = s + way * h; const V3 n = at(q); double d = length(n - p); if (d < 0.6 * h || d > 1.6 * h) d = h;      // (where the second track begins or ends at once: by the line)
        if (d >= left) return s + way * h * left / d;
        left -= d; s = q; p = n;
    }
    return s;
}
// A place on the way round the Loop, by the count after the turn: on Van Buren, on the curve at Tower 12, then up Wabash on our own track. (Until 0.3.58 the track ahead of a train still to turn ran straight on, and as it turned a flying camera's
// bearings swung about with it: the view leapt by 150 m in one frame. 2 January 2027.)
static V3 loop_point(const RouteData& rd, double s) {
    const double turn = g->loopB - PI / 2 * g->loopR; Frame fa; if (s >= g->loopB) return route_frame(rd, s).p;
    if (s < turn && route_alt_frame(rd, g->loopA + (turn - s), fa)) return fa.p;
    const double u = m_max(0.0, (s - turn) / (g->loopB - turn)), a = u * PI / 2; const Frame fb = route_frame(rd, g->loopB); route_alt_frame(rd, g->loopA, fa);
    V3 p = g->loopC + g->loopM * (-g->loopR * m_cos(a)) + g->loopH * (g->loopR * m_sin(a)); p.y = fa.p.y + (fb.p.y - fa.p.y) * u; return p;
}
static V3 cta_track_point(const RouteData& rd, double behind) {
    const Train& t = g->train;
    double s = t.dir < 0 && t.s > line_split() - 200 ? southbound_back(rd, t.s, behind) : t.s - t.dir * behind; Frame f;
    if (g->loopTurned && t.dir > 0 && s < g->loopB) return loop_point(rd, s);
    if (t.dir < 0 && g->loopR > 0 && t.s >= g->loopA && s < g->loopA) return loop_point(rd, g->loopB - PI / 2 * g->loopR + (g->loopA - s));      // (ahead of a train that is still to turn: round with it)
    if (t.dir < 0) { if (route_alt_frame(rd, s, f)) return f.p; f = route_frame(rd, s); return f.p + f.r * route_southbound(rd, s); }
    f = route_frame(rd, s);
    return f.p;
}
Placement cta_player_car(const RouteData& rd, int car, int* type) {
    double mid = car * (CTA_CAR_L + CTA_CAR_GAP) + CTA_CAR_L / 2;
    V3 a = cta_track_point(rd, mid - CTA_TRUCK_C / 2), b = cta_track_point(rd, mid + CTA_TRUCK_C / 2);
    V3 fwd = normalize(a - b);
    Placement p; p.o = (a + b) * 0.5; p.x = normalize(cross(fwd, V3{0, 1, 0})); p.y = cross(p.x, fwd); p.z = fwd * -1.0;
    *type = cta_car_type(-1, car);
    return p;
}
// A raised trolley pole: from its base on the roof (lb, in the body's placement p) up to the
// wire, which it meets trailing behind; where there is no wire it lies back on its hook (lrest).
// line: the line the car is on (line.h), along which sBase is measured and whose wire it is; -1: none, the pole stays down
static Placement pole_placement(int line, const Placement& p, V3 lb, V3 lrest, double sBase, int dir, double L) {
    V3 base = p.o + p.x * lb.x + p.y * lb.y + p.z * lb.z, tip; bool up = false;
    if (line == LINE || (line >= 0 && sBase < line_shared(line, LINE))) up = world_pole_tip(g->world, base, sBase, dir, L, tip);
    else for (int k = 0; line >= 0 && k < OTHER_RAIL.lines; k++) if (OTHER_RAIL.of[k].line == line && sBase > OTHER_RAIL.of[k].own) world_as(g->world, k, [&](const World& w) { up = world_pole_tip(w, base, sBase, dir, L, tip); });
    if (!up) tip = p.o + p.x * lrest.x + p.y * lrest.y + p.z * lrest.z;
    V3 z = normalize(tip - base), x = normalize(cross(p.y, z)), y = cross(z, x);
    return {base, x, y, z};
}
// A CTA car's two poles: the one at its trailing end goes up where there is wire (raise), the other
// stays on its hook. mid is the car's middle along that line.
static void draw_cta_poles(const View& v, const Placement& p, int type, int line, double mid, int dir) {
    for (int e = -1; e <= 1; e += 2) {
        V3 b, r; double from;
        if (!cta_pole(type, e, b, r, from)) return;
        draw(v, g->cta.pole, pole_placement(e > 0 ? line : -1, p, b, r, mid - dir * from, dir, CTA_POLE_LEN), false);
    }
}
static void draw_electro_poles(const View& v, const Train& t, const RouteData& rd, int line) {
    for (int i = 0; i < TRAIN_TRUCKS - 1; i++) {
        V3 b, r; double behind;
        if (!train_pole(i, b, r, behind)) continue;
        draw(v, g->meshes.pole, pole_placement(line, train_body_placement(t, rd, i), b, r, t.s - t.dir * behind, t.dir, TRAIN_POLE_LEN), false);
    }
}
static void draw_nsl_pole(const View& v, const Placement& p, int type, double mid, int dir, int line) {
    V3 b, r; double behind;
    if (nsl_pole(type, b, r, behind)) draw(v, g->nsl.pole, pole_placement(line, p, b, r, mid - dir * behind, dir, NSL_POLE_LEN), false);
}
static void draw_run(const View& v, const Mesh& m, const Placement& p, bool blend, int flags, int first, int count);
static void draw(const View& v, const Mesh& m, const Placement& p, bool blend, int flags) {
    draw_run(v, m, p, blend, flags, 0, blend ? m.nBlend : m.nOpaque);
}
// a run of a mesh's triangles: `count` indices from `first` among its opaque ones, or among its see-through ones
// (the tools' measure, tools/shot.cpp VIEWCOST_PARTS: the draws and triangles of the last frame by what was drawn)
int SIM_DRAW_PART = 0; long SIM_DRAW_TRIS[SIM_DRAW_PARTS], SIM_DRAW_CALLS[SIM_DRAW_PARTS];
const char* const SIM_DRAW_NAMES[SIM_DRAW_PARTS] = {"sky and far skyline", "landmarks", "far ground", "stations", "gates, signals, boards, street signals", "road vehicles", "sections", "the player's train", "other trains", "glass and decals", "glows and lamplight", "the car's inside, name boards", "smoke", "the city beyond the bends"};
// Can any of a mesh, standing at p, be in the picture: not all of the box it lies in behind the eye or off one side of the view? False only when none of it can be, so nothing that would show is
// left out by it. (Until 0.3.4 whatever was loaded was drawn, the two kilometres behind the train with it: coming out of Milwaukee that was most of the city, every frame.)
bool SIM_DRAW_ALL = false;                                       // (for the tools: as it was until then)
static bool mesh_in_view(const View& v, const Mesh& m, const Placement& p) {
    const V3 mid = {(m.lo[0] + m.hi[0]) * 0.5, (m.lo[1] + m.hi[1]) * 0.5, (m.lo[2] + m.hi[2]) * 0.5}, half = {(m.hi[0] - m.lo[0]) * 0.5, (m.hi[1] - m.lo[1]) * 0.5, (m.hi[2] - m.lo[2]) * 0.5};
    const V3 c = p.o + p.x * mid.x + p.y * mid.y + p.z * mid.z - v.eye, f = v.b * -1.0;
    auto out = [&](V3 n) { return dot(n, c) + m_abs(dot(n, p.x)) * half.x + m_abs(dot(n, p.y)) * half.y + m_abs(dot(n, p.z)) * half.z < -0.5; };      // (all of it on the far side of a plane through the eye, by half a metre and more)
    return !(out(f) || out(f * v.tanW - v.r) || out(f * v.tanW + v.r) || out(f * v.tanH - v.u) || out(f * v.tanH + v.u));
}
static void draw_run(const View& v, const Mesh& m, const Placement& p, bool blend, int flags, int first, int count) {
    if (!m.id || count <= 0 || (!SIM_DRAW_ALL && !mesh_in_view(v, m, p))) return;
    SIM_DRAW_TRIS[SIM_DRAW_PART] += count / 3; SIM_DRAW_CALLS[SIM_DRAW_PART]++;
    if (g->alone && (usize)(const void*)&m - (usize)(const void*)&g->meshes >= sizeof(g->meshes)) return;      // tools: nothing but the Electroliner's own meshes (the other Electroliners are left out where they are drawn)
    if (g->alone == 2 && (&m == &g->meshes.headGlow || &m == &g->meshes.tailGlow)) return;                         // ... and not the glow of its lamps
    float xf[22];
    V3 ax[3] = {p.x, p.y, p.z}, d = p.o - v.eye;      // the subtraction is where precision matters
    for (int c = 0; c < 3; c++) {
        xf[c * 4] = (float)dot(v.r, ax[c]); xf[c * 4 + 1] = (float)dot(v.u, ax[c]); xf[c * 4 + 2] = (float)dot(v.b, ax[c]); xf[c * 4 + 3] = 0;
    }
    xf[12] = (float)dot(v.r, d); xf[13] = (float)dot(v.u, d); xf[14] = (float)dot(v.b, d); xf[15] = 1;
    V3 up = {0, 1, 0};
    for (int c = 0; c < 3; c++) { xf[16 + c] = (float)dot(g->lightDir, ax[c]); xf[19 + c] = (float)dot(up, ax[c]); }
    gfx_draw(m.id, xf, (blend ? m.nOpaque : 0) + first, count, flags | (blend ? DRAW_BLEND : 0));
}
static void smoke_room(int puffs) {
    if (SMOKE_AT) { el_free(SMOKE_AT); for (int k = 0; k < 3; k++) gfx_mesh_destroy(SMOKE_RING[k]); }
    SMOKE_ROOM = puffs; SMOKE_AT = (GpuVertex*)el_alloc(sizeof(GpuVertex) * (usize)(puffs * SMOKE_PUFF_V));
    u32* idx = (u32*)el_alloc(sizeof(u32) * (usize)(puffs * SMOKE_PUFF_I)); smoke_indices(idx, puffs);
    for (int k = 0; k < 3; k++) { SMOKE_RING[k] = gfx_mesh_room(puffs * SMOKE_PUFF_V, puffs * SMOKE_PUFF_I); gfx_mesh_fill(SMOKE_RING[k], 0, SMOKE_AT, 0, 0, idx, puffs * SMOKE_PUFF_I); }
    el_free(idx);
}
// This frame's smoke, made and sent; then its plumes drawn, the farthest first, as far as those that lie wholly beyond `near` metres (-1e9: all that are left): so each comes
// between what is seen through glass behind it and before it.
static void smoke_make(const View& v) {
    SMOKE_DRAWN = NSMOKE = SMOKE_NEXT = 0; if (!SMOKE_ON || g->alone || !smoke_stacks()) return;
    const Quality& Q = quality(); if (!SMOKE_ROOM) smoke_room(1024);
    SmokeFrame f = {}; f.eye = v.eye; f.r = v.r; f.u = v.u; f.b = v.b; f.tanW = v.tanW; f.tanH = v.tanH; f.light = g->light; f.lightDir = g->lightDir; f.wind = sim_wind(v.eye);
    f.time = g->time; f.day = g->dayOfYear; f.weekday = weekday_of(g->year, g->dayOfYear); f.clock = g->clock; f.reach = Q.smokeReach; f.share = Q.smokeShare; f.most = Q.smokePuffs;
    int n = smoke_fill(f, g->skyPos, g->nsky, SMOKE_AT, SMOKE_ROOM, SMOKE_RUN, &NSMOKE);
    if (n > SMOKE_ROOM) { smoke_room((n * 3 / 2 + 511) / 512 * 512); n = smoke_fill(f, g->skyPos, g->nsky, SMOKE_AT, SMOKE_ROOM, SMOKE_RUN, &NSMOKE); }      // (more than there has been room for: half as much again, and once more)
    if (!n) return;
    const int first = (SMOKE_ROOM - n) * SMOKE_PUFF_V; SMOKE_TURN = (SMOKE_TURN + 1) % 3; gfx_mesh_fill(SMOKE_RING[SMOKE_TURN], first, SMOKE_AT + first, n * SMOKE_PUFF_V, 0, nullptr, 0); SMOKE_DRAWN = n;
}
static void smoke_draw(const View& v, double near) {
    const int a = SMOKE_NEXT; while (SMOKE_NEXT < NSMOKE && SMOKE_RUN[SMOKE_NEXT].near > near) SMOKE_NEXT++;
    if (a == SMOKE_NEXT) return;
    const SmokeRun& last = SMOKE_RUN[SMOKE_NEXT - 1]; const int first = SMOKE_RUN[a].first, count = last.first + last.count - first; const int part = SIM_DRAW_PART; SIM_DRAW_PART = 12;
    Mesh m; m.id = SMOKE_RING[SMOKE_TURN]; m.nBlend = SMOKE_ROOM * SMOKE_PUFF_I; for (int c = 0; c < 3; c++) { m.lo[c] = -1e5f; m.hi[c] = 1e5f; }
    draw_run(v, m, Placement{v.eye, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}}, true, 0, first * SMOKE_PUFF_I, count * SMOKE_PUFF_I); SIM_DRAW_PART = part;
}
// Can any of a box (its corners lo and hi, in the world) be in the picture: not wholly behind the eye, beyond the far plane or
// off one side of the view? False only when none of it can be, so nothing that would show is left out by this.
static bool in_view(const View& v, V3 lo, V3 hi) {
    int out[6] = {0, 0, 0, 0, 0, 0};
    for (int k = 0; k < 8; k++) {
        const V3 d = V3{k & 1 ? hi.x : lo.x, k & 2 ? hi.y : lo.y, k & 4 ? hi.z : lo.z} - v.eye;
        const double x = dot(d, v.r), y = dot(d, v.u), z = -dot(d, v.b);
        out[0] += z < v.nearZ; out[1] += z > v.farZ; out[2] += x < -z * v.tanW; out[3] += x > z * v.tanW; out[4] += y < -z * v.tanH; out[5] += y > z * v.tanH;
    }
    for (int k = 0; k < 6; k++) if (out[k] == 8) return false;
    return true;
}
// A mesh cut into parts by place (mesh_parts): those parts drawn that can be in the picture and lie within `reach` of the eye (from the corner `first` on within `then`),
// parts that follow one another as one run. The mesh stands at o, unturned.
static void draw_parts(const View& v, const Mesh& m, V3 o, const Vec<MeshPart>& parts, bool blend, int flags, double reach, double then = 0, int first = 1 << 30) {
    const Placement p = {o, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}}; const V3 e = v.eye - o;
    int run0 = -1, run1 = 0;
    for (int i = 0; i <= parts.n; i++) {
        bool show = false;
        if (i < parts.n) {
            const MeshPart& q = parts[i]; const V3 lo = V3{q.lo[0], q.lo[1], q.lo[2]} - V3{0.5, 0.5, 0.5}, hi = V3{q.hi[0], q.hi[1], q.hi[2]} + V3{0.5, 0.5, 0.5};
            const V3 away = {m_max(m_max(lo.x - e.x, e.x - hi.x), 0.0), m_max(m_max(lo.y - e.y, e.y - hi.y), 0.0), m_max(m_max(lo.z - e.z, e.z - hi.z), 0.0)};
            const double far = q.first < first ? reach : then; show = dot(away, away) < far * far && in_view(v, lo + o, hi + o);
            if (show) { if (run0 < 0) run0 = q.first; run1 = q.first + q.count; continue; }
        }
        if (run0 >= 0) draw_run(v, m, p, blend, flags, run0, run1 - run0);
        run0 = -1;
    }
}

// ---- stop areas (0.2.37) ----
// Settings can lay a translucent green strip on the track at each stop of the run's timetable: where the front of the
// train must come to a stand for the stop to count (within 25 m of the mark, as sim_frame takes it), just above the ties
// so that the rails show over it, with a brighter bar across at the mark itself. Seen from 380 m off, it is clear from 140.
static int saSig = -1; static Mesh saMesh[MAX_STOPS]; static V3 saAt[MAX_STOPS];
void sim_stop_areas(int on) { saOn = on != 0; for (bool& f : saFlag) f = false; saSig = -1; }
void sim_stop_area(int i) { if (i >= 0 && i < MAX_STOPS) { saFlag[i] = true; saSig = -1; } }
static Frame player_track(const RouteData& rd, double s, int dir) {          // the track the player's train runs on at s, as cta_tell_player has it
    Frame f; if (dir < 0 && route_alt_frame(rd, s, f)) return f;
    f = route_frame(rd, s); if ((dir < 0) != route_wrong) f.p = f.p + f.r * route_southbound(rd, s);      // (route_wrong: on the other direction's track)
    return f;
}
static void stop_areas_draw(const View& v) {
    if (!saOn) return;
    const Train& t = g->train; const RouteData& rd = *g->world.route;
    const int sig = (t.dir > 0 ? 1 : 2) * 1000000 + g->freight * 10000 + g->coachCars * 1000 + g->ctaCars;       // what the marks depend on
    if (sig != saSig) {
        saSig = sig;
        for (Mesh& m : saMesh) if (m.id) mesh_free(m);
        double mark[MAX_STOPS]; const int n = station_marks(mark);
        for (int i = 0; i < n; i++) {
            if (!saFlag[i]) continue;
            const Frame c = player_track(rd, mark[i], t.dir); saAt[i] = c.p;
            MeshBuilder mb; Col body = rgb(0.28, 0.95, 0.45), edge = body, bar = rgb(0.55, 1.0, 0.65);
            body.a = 92; edge.a = 170; bar.a = 200;
            // (the ties' tops lie 0.17 m under the rails' heads: RAIL_H, world.cpp; in Milwaukee's streets the paving comes
            // up to the heads, and a strip down at the ties lay under it, unseen: there it lies on the paving)
            const double hw = 1.25, step = 2.5;
            auto P = [&](double s, double lat) { Frame f = player_track(rd, s, t.dir); return f.p + f.r * lat + f.u * (world_track_paved(s) ? 0.02 : -0.17 + 0.03) - c.p; };
            for (double s = mark[i] - 25; s < mark[i] + 25 - 1e-6; s += step) {
                const double s2 = m_min(s + step, mark[i] + 25);
                mb.quad(P(s, -hw), P(s2, -hw), P(s2, hw), P(s, hw), body, true);
                mb.quad(P(s, -hw), P(s2, -hw), P(s2, -hw + 0.12), P(s, -hw + 0.12), edge, true);
                mb.quad(P(s, hw - 0.12), P(s2, hw - 0.12), P(s2, hw), P(s, hw), edge, true);
            }
            mb.quad(P(mark[i] - 0.25, -hw), P(mark[i] + 0.25, -hw), P(mark[i] + 0.25, hw), P(mark[i] - 0.25, hw), bar, true);
            saMesh[i] = mb.finish();
        }
    }
    // (no strip where a freight leaves its yard for the main line or leaves the main line for it: the train does not stop
    // there, it begins and ends on the yard's track; a strip lay on the open main line at such a place until 0.2.84)
    for (int i = 0; i < MAX_STOPS; i++)
        if (saMesh[i].id && i != NO_STOP_AT[0] && i != NO_STOP_AT[1] && length(saAt[i] - v.eye) < 420) draw(v, saMesh[i], Placement{saAt[i], {1, 0, 0}, {0, 1, 0}, {0, 0, 1}}, true, DRAW_GLOW);
}
// ---- Freight cars standing in the yards and on the sidings (src/freight.h). A car's meshes are made the first time a form
// of it is wanted and kept: one for each kind, paint and form, shared by every car of that kind and paint. The cars the
// line itself has standing (NFIXED of them, in groups: the cars of one siding) come first; the tools' follow.
struct StandCar { Placement p; unsigned char kind, livery; signed char lod; };
static StandCar FCARS[1024]; static int NFCARS = 0, NFIXED = 0;
struct StandGroup { int first, n; V3 mid; double rad; Mesh far; };      // far: its cars' far forms in one mesh, about mid
static StandGroup FGROUP[192]; static int NFGROUP = 0, FSTAND_LINE = -1;
static Mesh FMESH[FR_KINDS][FR_MAX_LIVERIES][FR_LODS], FINSIDE[FR_KINDS];
static const Mesh& freight_inside(int kind) { Mesh& m = FINSIDE[kind]; if (!m.id) { MeshBuilder mb; freight_build_inside(mb, kind, 0); m = mb.finish(); } return m; }
static const Mesh& freight_mesh(int kind, int livery, int lod) {
    Mesh& m = FMESH[kind][livery][lod];
    if (!m.id) { MeshBuilder mb; freight_build(mb, kind, livery, lod); m = mb.finish(); }
    return m;
}
// a locomotive as it runs in a train (the pole it runs on is drawn apart, raised), and what a kind's lamps show after dark
static Mesh FWORK[FR_KINDS][FR_MAX_LIVERIES][FR_LODS], FGLOW[FR_KINDS]; static bool FGLOW_TRIED[FR_KINDS];
static const Mesh& freight_mesh_working(int kind, int livery, int lod) {
    Mesh& m = FWORK[kind][livery][lod];
    if (!m.id) { MeshBuilder mb; freight_build_working(mb, kind, livery, lod); m = mb.finish(); }
    return m;
}
static const Mesh* freight_glow(int kind) {
    Mesh& m = FGLOW[kind];
    if (!m.id && !FGLOW_TRIED[kind]) { FGLOW_TRIED[kind] = true; MeshBuilder mb; if (freight_build_glow(mb, kind)) m = mb.finish(); }
    return m.id ? &m : nullptr;
}
// A length of one of the Chicago & North Western's trains seen from far off (src/cnw.h): CNW_RAKE vehicles' far forms in one
// mesh, laid out straight about the middle of the length, so that a train of a hundred cars a kilometre away is a score of
// draws and not a hundred. (Six cars are 85 m: on the sharpest curve those trains take, a rake drawn straight stands a
// metre off the rails at its middle, at more than 380 m from the eye.) Made when it is first wanted and let go when its
// train is gone or is another.
const int CNW_RAKE = 6, CNW_RAKES = (CNW_MAX_CARS + CNW_RAKE - 1) / CNW_RAKE;
struct CnwRake { Mesh m; int made; };
static CnwRake CRAKE[CNW_MAX_TRAINS][CNW_RAKES]; static bool CRAKE_ANY[CNW_MAX_TRAINS];
static void cnw_rakes_free(int k) { for (CnwRake& r : CRAKE[k]) { if (r.m.id) mesh_free(r.m); r.m = Mesh{}; r.made = 0; } CRAKE_ANY[k] = false; }
static const Mesh& cnw_rake(int k, int r) {
    const CnwTrain& t = g->cnw.trains[k]; CnwRake& R = CRAKE[k][r];
    if (R.m.id && R.made == t.made) return R.m;
    if (R.m.id) mesh_free(R.m);
    const int a = r * CNW_RAKE, b = a + CNW_RAKE < t.n ? a + CNW_RAKE : t.n; const double mid = (t.cars[a].mid + t.cars[b - 1].mid) * 0.5;
    MeshBuilder all;
    for (int i = a; i < b; i++) {
        const FreightCar& c = t.cars[i]; MeshBuilder one; freight_build(one, c.kind, c.livery, FR_FAR);
        const u32 base = (u32)all.v.n; const double f = c.turned ? -1.0 : 1.0, dz = c.mid - mid;      // (-z is forward: a vehicle further back stands at +z)
        for (int q = 0; q < one.v.n; q++) { const Vertex& w = one.v[q]; all.vert(V3{f * w.p[0], w.p[1], f * w.p[2] + dz}, V3{f * w.n[0], w.n[1], f * w.n[2]}, Col{w.c[0], w.c[1], w.c[2], w.c[3]}); }
        for (int q = 0; q + 2 < one.io.n; q += 3) all.tri(base + one.io[q], base + one.io[q + 1], base + one.io[q + 2]);
        one.v.release(); one.io.release(); one.ib.release();
    }
    R.m = all.finish(); R.made = t.made; CRAKE_ANY[k] = true;
    return R.m;
}
// ---- The cab light (KEY_CAB_LIGHT; the owner, 29 December 2026: "cab light on/off for all trains though default to off - if
// there is no physical cab ... just toggle the nearest light so the driver isnt as blinded") ----
// After dark the inside of a car is lit by its lamps wherever the eye is in it (DRAW_INDOOR): from the motorman's place the
// lit lining, ceiling and floor round the eye stood bright against the night and the track ahead could hardly be seen. A
// motorman ran with his cab dark. So the light where the motorman is has a switch, and is out when a run begins:
//   - the Electroliner: its cab is a room of its own with its own lamp and switch (src/train.cpp, build_cab), dark until
//     the switch is turned, as it always was drawn; the dials keep their own light;
//   - a train of the steel coaches: there is no cab, the motorman stands on the leading car's front platform: the light of
//     that platform, from the car's front to the bulkhead of the body;
//   - an 'L' train: the motorman's corner is in the leading car's front vestibule, behind a low partition: the two bulbs
//     of that vestibule, from the car's front to the bulkhead of the saloon;
//   - a freight: the lamp of the leading locomotive's cab (of 458's two cabs, the one it is driven from).
// Behind the bulkhead the car's own lamps burn as ever. The inside of such a vehicle is one mesh, shared by every car of its
// type: for the one the player drives it is cut in two at the bulkhead (mesh_cut_z) the first time it is drawn from inside,
// the motorman's end twice over, with its lamps burning and with them out, and that end is drawn as the switch stands. From
// outside nothing is changed: the driven train is drawn as every other is, whatever the switch says.
struct LeadEnd { Mesh rest, end[2]; bool made; };      // rest: all but the motorman's end; end: that end with its lamps out (0) and burning (1)
static LeadEnd LEAD_COACH[3], LEAD_CTA[2], LEAD_LOCO[FR_KINDS];
static void lead_cut(LeadEnd& L, MeshBuilder& in, double zc) {
    MeshBuilder lit, dark, back, again;
    mesh_cut_z(in, zc, lit, back); mesh_cut_z(in, zc, dark, again); again.clear(); in.clear();
    mesh_lamps_out(dark);
    L.rest = back.finish(); L.end[0] = dark.finish(); L.end[1] = lit.finish(); L.made = true;
}
static const LeadEnd& lead_coach(int type) { LeadEnd& L = LEAD_COACH[type < 4 ? 0 : type - 3]; if (!L.made) { MeshBuilder in; const double zc = nsl_inside_builder(type, in); lead_cut(L, in, zc); } return L; }      // (the four coaches are one inside: src/nsl.cpp)
static const LeadEnd& lead_cta(int type) { LeadEnd& L = LEAD_CTA[type]; if (!L.made) { MeshBuilder in; const double zc = cta_inside_builder(type, in); lead_cut(L, in, zc); } return L; }
static const LeadEnd& lead_loco(int kind) { LeadEnd& L = LEAD_LOCO[kind]; if (!L.made) { MeshBuilder in; freight_build_inside(in, kind, 0); lead_cut(L, in, kind == FR_LOCO_458 ? 0.0 : 1e9); } return L; }      // (the eye is in the cab at the -z end: freight_cab_eye; the other kinds have the one cab)
// drawn from inside the train: what is behind the bulkhead by its own lamps, the motorman's end by its light or dark
static void draw_lead(const View& v, const LeadEnd& L, const Placement& p, bool blend) {
    draw(v, L.rest, p, blend, DRAW_INDOOR | DRAW_DIM);
    draw(v, L.end[g->cabLight ? 1 : 0], p, blend, g->cabLight ? DRAW_INDOOR | DRAW_DIM : DRAW_DIM);
}
int sim_cab_light() { return g->cabLight ? 1 : 0; }
// The Electroliner's own switch: where it was in the last picture drawn from the motorman's seat (sim_draw), and a click or a
// tap on it. The mark is the switch with the plate that names it under it; no more is asked than that the click is on it.
static struct { bool cab; V3 eye, r, u, f; double fl; int w, h; Placement p; } TAP;
static bool tap_seen() { return TAP.cab && !g->freeCam && !g->flying && g->camera == CAM_CAB && !g->coachCars && !g->ctaCars && !g->freight; }
// a point of the front section, in its own coordinates, in that picture; m: pixels to the metre there. Not if it is behind the eye
static bool tap_px(V3 q, double& x, double& y, double& m) {
    const V3 d = TAP.p.o + TAP.p.x * q.x + TAP.p.y * q.y + TAP.p.z * q.z - TAP.eye; const double z = dot(d, TAP.f);
    if (z < 0.05) return false;
    m = TAP.fl * TAP.h / 2 / z; x = TAP.w / 2.0 + dot(d, TAP.r) * m; y = TAP.h / 2.0 - dot(d, TAP.u) * m;
    return true;
}
static bool tap_within(double x, double y) { return x >= 0 && x <= TAP.w && y >= 0 && y <= TAP.h; }
// The cab's two handles in the hand (the owner, 30 December 2026: "make the very handles of the two controls on the
// electroliner draggable (for dragging in approximately the correct direction) and have that operate the throttle and
// brake"; "let the user move it as fast as they can but obviously the throttle will trip"). With the advanced controls the
// controller's arm or the brake valve's handle is taken hold of in the picture with the mouse or a finger (sim_press) and
// swung along its travel to where it is pulled (sim_drag), until it is let go (sim_release). Each has a hand of its own, so
// that two fingers work both at once. The hand has no rate: the points are taken as fast as it swings the arm, and too many
// too soon open the line breaker, as they do by the keys.
static struct Hand { bool on; double share, dx, dy; } HAND[2];      // share: of the travel (control.h), where the hand has it; dx, dy: how far from the grip's middle it took hold, in the picture
// how far each is turned about its pivot at a share of its travel, radians. ASSUMED: the arm sweeps 150 degrees from off to
// its last place, the brake handle 90 from release to emergency, to the motorman's right as the brake goes on
static double handle_turn(int which, double share) { return (which ? -5 - 90 * share : -150 * share) * PI / 180; }
static double handle_share(int which) { return HAND[which].on ? HAND[which].share : which ? control_valve_share(g->ctl) : control_notch_share(g->ctl); }
static bool handles_work() { return tap_seen() && g->ctl.advanced && !g->turn && g->ctl.kind == CTL_ELECTROLINER; }
// the middle of its grip (k 1), or the arm's root (k 0), at that share of its travel, in the last picture
static bool handle_px(int which, double share, double k, double& x, double& y, double& m) {
    V3 c, r, u, n, q; train_cab_handle(which, c, r, u, n, q); const double a = handle_turn(which, share), cs = m_cos(a), sn = m_sin(a);
    return tap_px(c + (r * cs + u * sn) * (q.x * k) + (u * cs - r * sn) * (q.y * k) + n * (q.z * (0.3 + 0.7 * k)), x, y, m);
}
bool sim_handle_at(int what, double share, double& x, double& y) { double m; return handles_work() && what >= CAB_CTL_POWER && what <= CAB_CTL_VALVE && handle_px(what - CAB_CTL_POWER, share, 1, x, y, m) && tap_within(x, y); }
int sim_over(double x, double y, double reach) {
    if (!tap_seen()) return 0;
    // on a control's handle or on its lettering (so far round each as train_cab_control says), or within `reach` of either;
    // of two that a finger's reach covers, the one it is nearer to
    reach = m_max(reach, 0.0); int best = 0; double bestD = 1e30;
    for (int which = 1; which <= CAB_CTLS; which++) {
        V3 c, tag; double r, tr; if (!train_cab_control(which, c, r, tag, tr)) continue;
        for (int k = 0; k < 2; k++) {
            double ax, ay, m; if (!tap_px(k ? tag : c, ax, ay, m) || !tap_within(ax, ay)) continue;
            const double dx = x - ax, dy = y - ay, within = (k ? tr : r) * m, far = m_sqrt(dx * dx + dy * dy) - within;
            if (far <= reach && far < bestD) { bestD = far; best = which; }
        }
    }
    // the two handles: anywhere on the arm that is in the picture, or on its grip. One that a hand has hold of is not there for
    // another; where both are under the pointer (the brake handle at release lies across the controller's arm, seen from the
    // seat) it is the one in front
    double front = 0;
    for (int k = 0; k < 2 && handles_work(); k++) {
        if (HAND[k].on) continue;
        double x0, y0, m0, x1, y1, m1; const double at = handle_share(k);
        if (!handle_px(k, at, 0, x0, y0, m0) || !handle_px(k, at, 1, x1, y1, m1)) continue;
        const double ex = x1 - x0, ey = y1 - y0, e2 = ex * ex + ey * ey, q = e2 > 1e-9 ? m_clamp(((x - x0) * ex + (y - y0) * ey) / e2, 0, 1) : 1;
        const double dx = x - x0 - ex * q, dy = y - y0 - ey * q, off = m_sqrt(dx * dx + dy * dy), mq = m0 + (m1 - m0) * q, far = off - CAB_GRIP_R * mq;
        const bool on = off <= CAB_ARM_R * mq;      // (on the thing itself, not only close by it)
        if (on ? mq > front : front == 0 && far <= reach && far < bestD) { bestD = far; best = CAB_CTL_POWER + k; if (on) front = mq; }
    }
    return best;
}
// A click or a tap: the cab light's switch and the gauge light's turn, the fan's toggle is thrown. (The SIGNAL button is
// worked by sim_press, as long as it is held.)
int sim_tap(double x, double y, double reach) {
    const int what = sim_over(x, y, reach);
    if (what == CAB_CTL_LIGHT) g->cabLight = !g->cabLight;
    if (what == CAB_CTL_GAUGE) g->gaugeLight = !g->gaugeLight;
    if (what == CAB_CTL_FAN) g->fan = !g->fan;
    return what;
}
int sim_press(double x, double y, double reach) {
    const int what = sim_over(x, y, reach), k = what - CAB_CTL_POWER;
    if (what == CAB_CTL_SIGNAL) { g->buzzer = true; g->buzzFor = 0.25; return what; }
    if (k < 0) return 0;
    double gx, gy, m; const double at = handle_share(k); if (!handle_px(k, at, 1, gx, gy, m)) return 0;
    HAND[k] = Hand{true, at, x - gx, y - gy};
    if (k) control_valve_to(g->ctl, at); else control_notch_to(g->ctl, at);      // (a key that moved it is let go)
    return what;
}
// The pointer that has hold of it is at (x, y) now: the handle goes to the place on its travel at which its grip is nearest,
// in the picture, to where the pointer pulls it. The travel is an arc seen from the seat, so there may be two such places,
// one on its near and one on its far side: then the one that is nearer, a place far along the arc counting a fifth of the
// way there against it, so that the handle does not leap across.
void sim_drag(int what, double x, double y) {
    const int k = what - CAB_CTL_POWER; if (k < 0 || k > 1 || !HAND[k].on) return;
    if (!handles_work()) { HAND[k].on = false; return; }
    Hand& h = HAND[k]; const double tx = x - h.dx, ty = y - h.dy; const int N = 96;
    auto off = [&](double at) { double gx, gy, m; return handle_px(k, at, 1, gx, gy, m) ? m_sqrt((gx - tx) * (gx - tx) + (gy - ty) * (gy - ty)) : 1e9; };
    double d[N + 1], along[N + 1], px = 0, py = 0; along[0] = 0;
    for (int i = 0; i <= N; i++) { double gx = px, gy = py, m; d[i] = off((double)i / N); handle_px(k, (double)i / N, 1, gx, gy, m); if (i) along[i] = along[i - 1] + m_sqrt((gx - px) * (gx - px) + (gy - py) * (gy - py)); px = gx; py = gy; }
    const double from = along[(int)(h.share * N + 0.5)]; int best = 0; double least = 1e30;
    for (int i = 0; i <= N; i++) {
        if ((i > 0 && d[i - 1] < d[i]) || (i < N && d[i + 1] < d[i])) continue;
        const double cost = d[i] + 0.2 * m_abs(along[i] - from); if (cost < least) { least = cost; best = i; }
    }
    double lo = m_max(0.0, (best - 1.0) / N), hi = m_min(1.0, (best + 1.0) / N);
    for (int i = 0; i < 16; i++) { const double a = lo + (hi - lo) / 3, b = hi - (hi - lo) / 3; if (off(a) < off(b)) hi = b; else lo = a; }
    h.share = (lo + hi) / 2; if (h.share < 1e-4) h.share = 0; if (h.share > 1 - 1e-4) h.share = 1;
    if (k) control_valve_to(g->ctl, h.share); else control_notch_to(g->ctl, h.share);
}
void sim_release(int what) {
    if (what == CAB_CTL_SIGNAL) g->buzzer = false;
    if (what >= CAB_CTL_POWER && what <= CAB_CTL_VALVE) HAND[what - CAB_CTL_POWER].on = false;      // (the brake handle stays where it is let go, the controller's arm falls into its notch)
}
int sim_cab_state() { return (g->cabLight ? 1 : 0) | (g->gaugeLight ? 2 : 0) | (g->fan ? 4 : 0) | (g->buzzer || g->buzzFor > 0 ? 8 : 0); }
// each frame: the bell's and the buzzer's least sounding runs out; the fan comes up to speed in a second or two and runs down in five
static void cab_step(double dt) {
    g->bellFor = m_max(0.0, g->bellFor - dt); g->bell = g->keyBell || g->bellFor > 0;
    g->buzzFor = m_max(0.0, g->buzzFor - dt);
    if (g->freeCam || g->flying || g->camera != CAM_CAB) g->buzzer = false;      // (the button is let go when the eye leaves the seat)
    // (so are the handles; and whatever else moves one, a key, the emergency brake, a change of ends, takes it out of the hand)
    const int most = control_spec(g->ctl.kind).handle;
    if (HAND[0].on && (!handles_work() || m_abs(HAND[0].share * most - g->ctl.handle) > 0.7)) HAND[0].on = false;
    if (HAND[1].on && (!handles_work() || m_abs(HAND[1].share - control_valve_share(g->ctl)) > 1e-6)) HAND[1].on = false;
    g->fanSpin += ((g->fan ? 1.0 : 0.0) - g->fanSpin) * m_min(1.0, dt * (g->fan ? 1.8 : 0.6)); if (!g->fan && g->fanSpin < 0.004) g->fanSpin = 0;
    g->fanTurn += g->fanSpin * 2 * PI * 17 * dt; if (g->fanTurn > 2 * PI) g->fanTurn -= 2 * PI * (int)(g->fanTurn / (2 * PI));      // (17 turns a second at speed, ASSUMED)
}
// The freight vehicles' meshes now held: each form of each kind is built when it is first drawn and kept (no more than
// the tables hold), and a stand of cars' far form is built with the stand and freed with it. They come as the train
// moves, so the count of meshes that come and go (sim_mesh_count, which the drives check for leaks) takes them in.
static int freight_meshes_held() {
    int n = 0;
    for (auto& a : FMESH) for (auto& b : a) for (Mesh& m : b) n += m.id != 0;
    for (auto& a : FWORK) for (auto& b : a) for (Mesh& m : b) n += m.id != 0;
    for (Mesh& m : FINSIDE) n += m.id != 0;
    for (Mesh& m : FGLOW) n += m.id != 0;
    auto lead = [&](const LeadEnd& L) { n += (L.rest.id != 0) + (L.end[0].id != 0) + (L.end[1].id != 0); };      // (the driven train's leading vehicle, cut in two for the cab light: made when first drawn from inside)
    for (const LeadEnd& L : LEAD_COACH) lead(L);
    for (const LeadEnd& L : LEAD_CTA) lead(L);
    for (const LeadEnd& L : LEAD_LOCO) lead(L);
    for (int i = 0; i < NFGROUP; i++) n += FGROUP[i].far.id != 0;
    for (auto& a : CRAKE) for (CnwRake& r : a) n += r.m.id != 0;
    return n;
}
void sim_freight_clear() { NFCARS = NFIXED; }
void sim_freight_stand(int kind, int livery, const Placement& p, int lod) {
    if (NFCARS < (int)(sizeof FCARS / sizeof FCARS[0])) FCARS[NFCARS++] = StandCar{p, (unsigned char)kind, (unsigned char)livery, (signed char)lod};
}
long sim_freight_triangles(int kind, int livery, int lod) { const Mesh& m = freight_mesh(kind, livery, lod); return (m.nOpaque + m.nBlend) / 3; }
// the form a car is drawn in at that distance from the eye: the close form is for a car one stands beside
static double freight_reach() { return quality().trains >= 3000 ? 1.0 : quality().trains >= 2000 ? 0.85 : 0.7; }
static int freight_form(double away) {
    const double k = freight_reach();
    return away < 28 * k ? FR_CLOSE : away < 95 * k ? FR_NEAR : away < 380 * k ? FR_MID : FR_FAR;
}
// Cars standing on the main line's stub sidings (src/gen/passing.cpp: the passing tracks of CERA Bulletin 107's maps that
// are joined to the main at one end only), from the dead end back: two letters a car, its kind (b box, a automobile,
// r refrigerator, h hopper, g gondola, t tank, f flat, c caboose) and its paint. A siding's cars are drawn afresh for each
// run from the cars its place took (FREIGHT_SEED: the page gives a new one when a run is begun; the tools' is always 0),
// between nmin and nmax of them: a team track's cars changed from day to day. The cars by the Nash plant are always the
// same four. ASSUMED, all of it: which cars stood where on a given day nobody recorded. They are what each place took:
// automobile cars by the Nash plant, coal and cinders in hoppers at Six Mile Road (the bulletin's cinder block plant,
// served from the team track there), house cars and a tank car at the team tracks. A siding with cars on it is not one a
// computer-run train backs into (nsl_siding_block).
struct StubCut { double mile; const char* cars; int nmin, nmax; };       // nmax 0: those cars, always
static const StubCut STUB_CUTS[] = {
    {54.02, "h2h4h0b3b0b1g2t1", 0, 3},            // Winthrop Harbor (the track as the photographs of 1946 and 1961 have it: 53.98 to 54.05 mi)
    {61.55, "a0a1b1a3", 0, 0},                    // 51st Street, Kenosha: beside the Nash plant
    {70.61, "b1b0b4b5r1r0b7b2t0b1", 2, 4},        // Racine
    {75.76, "g2g3h4h2f1f0b0b8g2", 1, 4},          // Four Mile Road
    {77.70, "h0h1h4h3h0g0g2f0f2b1", 2, 5},        // Six Mile Road (the track as the photograph of 1956 has it: dead at the road, 77.65 to 77.78 mi)
    {80.96, "t1t0t3b7b6h2t2", 0, 3},              // Oakwood Road
    {82.28, "b3b0b9h3h1t2g1r2b5", 1, 4},          // Oak Creek
};
static unsigned FREIGHT_SEED = 0;
void sim_freight_seed(unsigned seed) { freight_run_seed(seed); if (seed != FREIGHT_SEED) { FREIGHT_SEED = seed; FSTAND_LINE = -1; } }
extern const float PASSING_TRACKS[][PASS_N]; extern const int PASSING_NTRACKS;
static int freight_kind_of(char c) { const char* k = "barhgtfcLKEP"; for (int i = 0; k[i]; i++) if (k[i] == c) return i; return FR_BOX; }
// Cars standing on the side tracks (src/gen/branches.cpp: the yards, interchange tracks and spurs laid by tools/freight_tracks.py,
// docs/DATA.md "The freight trackage"). A cut is given by where it lies in the world, not by the track it is on: from (ax, az)
// (x east, z south, metres, as everywhere) the cars stand coupled along whatever side track lies under that point, towards
// (bx, bz), as far as the track runs. A cut with no side track within SIDE_REACH of its first point is passed over without a
// word: so the list can stand here before the tracks are generated, and a track taken up again takes its cars with it. The
// cars and their numbers are drawn from each cut's own list as the stub sidings' are (two letters a car; nmax 0: those cars,
// always, as by the Nash plant). ASSUMED, all of it, as above: what each place took, not what stood there on a given day.
struct SideCut { float ax, az, bx, bz; const char* cars; int nmin, nmax; };
#include "freight_cuts.h"
const double SIDE_REACH = 4.0, SIDE_GROUP = 12;
// the piece of side track nearest (x, z), if one lies within reach: the point that begins it, and how far along it (0 to 1)
static bool side_track_near(double x, double z, double reach, int& seg, double& u) {
    double best = reach * reach; bool hit = false;
    for (int i = 0; i < NBRANCH_RAILS; i++) {
        const SceneRail& p = BRANCH_RAILS[i];
        if (p.next < 0 || m_abs(p.x - x) > reach + 12 || m_abs(p.z - z) > reach + 12 || !rail_here(i) || (p.kind & (1 | 4096 | 8192))) continue;      // (not on the 'L' structure, in a cut or in tunnel)
        const SceneRail& q = BRANCH_RAILS[p.next];
        const double dx = q.x - p.x, dz = q.z - p.z, l2 = dx * dx + dz * dz, t = l2 > 1e-9 ? m_clamp(((x - p.x) * dx + (z - p.z) * dz) / l2, 0, 1) : 0;
        const double ex = p.x + dx * t - x, ez = p.z + dz * t - z, d2 = ex * ex + ez * ez;
        if (d2 < best) { best = d2; hit = true; seg = i; u = t; }
    }
    return hit;
}
// the point `dist` metres along that track from (seg, u), the way dir runs (+1 as its points run, -1 against them), at the
// height its rails are drawn at; false where the track ends first
static bool side_track_along(const RouteData& rd, int seg, double u, int dir, double dist, V3& out) {
    int i = seg; double t = u;
    for (int guard = 0; guard < 4000; guard++) {
        const SceneRail& p = BRANCH_RAILS[i]; if (p.next < 0) return false;
        const SceneRail& q = BRANCH_RAILS[p.next];
        const double L = m_sqrt((q.x - p.x) * (q.x - p.x) + (q.z - p.z) * (q.z - p.z)), left = dir > 0 ? (1 - t) * L : t * L;
        if (dist <= left) {
            const double t2 = L > 1e-6 ? t + dir * dist / L : t, ya = world_side_rail_height(rd, i), yb = world_side_rail_height(rd, p.next);
            out = V3{p.x + (q.x - p.x) * t2, ya + (yb - ya) * t2, p.z + (q.z - p.z) * t2}; return true;
        }
        dist -= left;
        if (dir > 0) { if (q.next < 0) return false; i = p.next; t = 0; }
        else { if (i == 0 || BRANCH_RAILS[i - 1].next != i) return false; i--; t = 1; }
    }
    return false;
}
static void freight_group_close(StandGroup& gr) {
    gr.mid = V3{0, 0, 0}; for (int i = 0; i < gr.n; i++) gr.mid = gr.mid + FCARS[gr.first + i].p.o * (1.0 / gr.n);
    gr.rad = 0; for (int i = 0; i < gr.n; i++) gr.rad = m_max(gr.rad, length(FCARS[gr.first + i].p.o - gr.mid) + 10.0);
}
static void freight_stand_side(const RouteData& rd) {
    const int NG = (int)(sizeof FGROUP / sizeof FGROUP[0]), seed = (int)(FREIGHT_SEED % 100003u);
    for (int ci = 0; ci < NSIDE_CUTS; ci++) {
        const SideCut& cut = SIDE_CUTS[ci]; int seg = 0; double u = 0;
        if (NFGROUP >= NG || !side_track_near(cut.ax, cut.az, SIDE_REACH, seg, u)) continue;
        const SceneRail& p = BRANCH_RAILS[seg]; const SceneRail& q = BRANCH_RAILS[p.next];
        const int dir = (q.x - p.x) * (cut.bx - cut.ax) + (q.z - p.z) * (cut.bz - cut.az) >= 0 ? 1 : -1;
        int pool = 0; while (cut.cars[pool * 2] && cut.cars[pool * 2 + 1]) pool++;
        const int want = cut.nmax ? cut.nmin + (int)(hash2(seed + ci * 137 + 71, 983) * (cut.nmax - cut.nmin + 0.999)) : pool;
        StandGroup* gr = nullptr; double pos = 0;
        for (int k = 0; k < want; k++) {
            const char* c = cut.cars + 2 * (cut.nmax ? (int)(hash2(seed + ci * 137 + k * 17 + 9, 617) * pool * 0.9999) : k);
            const int kind = freight_kind_of(c[0]), liv = (c[1] - '0') % freight_liveries(kind); const double len = freight_length(kind), tc = freight_truck_centres(kind);
            V3 a, b;
            if (NFCARS >= 1000 || !side_track_along(rd, seg, u, dir, pos + len / 2 + tc / 2, a) || !side_track_along(rd, seg, u, dir, pos + len / 2 - tc / 2, b)) break;      // the track ends: no more cars
            V3 e; if (!side_track_along(rd, seg, u, dir, pos + len + 1.5, e)) break;                    // (a car's length clear of the track's end, and a little more for a bumping post)
            if (!gr || gr->n >= SIDE_GROUP) {                                                          // a long cut is drawn far off in groups of a dozen
                if (gr) { freight_group_close(*gr); NFGROUP++; gr = nullptr; }
                if (NFGROUP >= NG) break;
                gr = &FGROUP[NFGROUP]; gr->first = NFCARS; gr->n = 0; gr->far = Mesh{};
            }
            if (hash2(k * 7 + ci * 13 + seed, 23) < 0.5) { const V3 t = a; a = b; b = t; }              // which way round a car stands is chance
            const V3 fwd = normalize(a - b); Placement pl; pl.o = (a + b) * 0.5; pl.x = normalize(cross(fwd, V3{0, 1, 0})); pl.y = cross(pl.x, fwd); pl.z = fwd * -1.0;
            FCARS[NFCARS++] = StandCar{pl, (unsigned char)kind, (unsigned char)liv, -1}; gr->n++;
            pos += len;
        }
        if (gr && gr->n) { freight_group_close(*gr); NFGROUP++; }
    }
}
static void freight_stand_line() {
    for (int i = 0; i < NFGROUP; i++) if (FGROUP[i].far.id) mesh_free(FGROUP[i].far);
    const int tools = NFCARS - NFIXED; StandCar keep[64]; const int nk = tools < 64 ? (tools > 0 ? tools : 0) : 64;
    for (int i = 0; i < nk; i++) keep[i] = FCARS[NFIXED + i];
    NFCARS = NFIXED = NFGROUP = 0; FSTAND_LINE = LINE;
    nsl_siding_block(-1);
    if (LINE == LINE_MAIN) {
        const RouteData& rd = line_route();
        for (const StubCut& cut : STUB_CUTS) {
            const double sc = cut.mile * 1609.344; const float* row = nullptr;
            for (int q = 0; q < PASSING_NTRACKS; q++) if (sc > PASSING_TRACKS[q][PASS_A] && sc < PASSING_TRACKS[q][PASS_B] && (int)PASSING_TRACKS[q][PASS_ENDS] != 3) row = PASSING_TRACKS[q];
            if (!row || NFGROUP >= (int)(sizeof FGROUP / sizeof FGROUP[0])) continue;
            const int ends = (int)row[PASS_ENDS], in = ends == 2 ? 1 : -1;                  // joined at the north end: the dead end is the south one, and the cars stand north from it
            const double dead = ends == 2 ? row[PASS_A] : row[PASS_B], limit = (ends == 2 ? row[PASS_B] : row[PASS_A]) - in * (row[PASS_TURN] + 14.0);
            auto at = [&](double s) { const Frame f = route_frame(rd, s); return f.p + f.r * route_passing_lat(rd, s, row); };
            StandGroup& gr = FGROUP[NFGROUP]; gr.first = NFCARS; gr.n = 0; gr.far = Mesh{};
            double pos = dead + in * 7.0; const int ci = (int)(&cut - STUB_CUTS), seed = (int)(FREIGHT_SEED % 100003u);
            int pool = 0; while (cut.cars[pool * 2] && cut.cars[pool * 2 + 1]) pool++;
            const int want = cut.nmax ? cut.nmin + (int)(hash2(seed + ci * 131, 977) * (cut.nmax - cut.nmin + 0.999)) : pool;
            for (int k = 0; k < want; k++) {
                const char* c = cut.cars + 2 * (cut.nmax ? (int)(hash2(seed + ci * 131 + k * 17 + 5, 613) * pool * 0.9999) : k);
                const int kind = freight_kind_of(c[0]), liv = (c[1] - '0') % freight_liveries(kind); const double len = freight_length(kind), tc = freight_truck_centres(kind);
                if ((limit - (pos + in * len)) * in < 0 || NFCARS >= 1000) break;
                const double mid = pos + in * len / 2; V3 a = at(mid + tc / 2), b = at(mid - tc / 2);
                if (hash2(k * 7 + (int)(cut.mile * 10) + seed, 19) < 0.5) { const V3 t = a; a = b; b = t; }      // which way round a car stands is chance
                const V3 fwd = normalize(a - b); Placement p; p.o = (a + b) * 0.5; p.x = normalize(cross(fwd, V3{0, 1, 0})); p.y = cross(p.x, fwd); p.z = fwd * -1.0;
                FCARS[NFCARS++] = StandCar{p, (unsigned char)kind, (unsigned char)liv, -1}; gr.n++;
                pos += in * len;
            }
            if (!gr.n) continue;
            gr.mid = V3{0, 0, 0}; for (int i = 0; i < gr.n; i++) gr.mid = gr.mid + FCARS[gr.first + i].p.o * (1.0 / gr.n);
            gr.rad = 0; for (int i = 0; i < gr.n; i++) gr.rad = m_max(gr.rad, length(FCARS[gr.first + i].p.o - gr.mid) + 10.0);
            NFGROUP++; nsl_siding_block(sc);
        }
    }
    freight_stand_side(line_route());
    NFIXED = NFCARS;
    for (int i = 0; i < nk; i++) FCARS[NFCARS++] = keep[i];
}
// a group's cars in their far forms as one mesh about its middle: a siding far off is one draw
static const Mesh& freight_group_far(StandGroup& gr) {
    if (gr.far.id) return gr.far;
    MeshBuilder all;
    for (int i = 0; i < gr.n; i++) {
        const StandCar& c = FCARS[gr.first + i]; MeshBuilder one; freight_build(one, c.kind, c.livery, FR_FAR);
        const u32 base = (u32)all.v.n; const V3 o = c.p.o - gr.mid;
        for (int k = 0; k < one.v.n; k++) {
            const Vertex& q = one.v[k];
            all.vert(o + c.p.x * q.p[0] + c.p.y * q.p[1] + c.p.z * q.p[2], c.p.x * q.n[0] + c.p.y * q.n[1] + c.p.z * q.n[2], Col{q.c[0], q.c[1], q.c[2], q.c[3]});
        }
        for (int k = 0; k + 2 < one.io.n; k += 3) all.tri(base + one.io[k], base + one.io[k + 1], base + one.io[k + 2]);
        one.v.release(); one.io.release(); one.ib.release();
    }
    gr.far = all.finish();
    return gr.far;
}
// a car standing in the Harrison Street yard in Milwaukee (HARRISON_CARS, tools/harrison_yard.py), if within `reach` of the eye
static bool yard_car(int i, V3 eye, double reach, Placement& p) {
    const YardCar& c = HARRISON_CARS[i]; const V3 a = {c.ax, c.ay, c.az}, b = {c.bx, c.by, c.bz};
    if (LINE != LINE_MAIN || length((a + b) * 0.5 - eye) > reach) return false;
    const V3 fwd = normalize(a - b); p.o = (a + b) * 0.5; p.x = normalize(cross(fwd, V3{0, 1, 0})); p.y = cross(p.x, fwd); p.z = fwd * -1.0;
    return true;
}
// The lights of this frame (the dynamic lights, above) into env at ENV_BEAM, for a frame in which the lamps are lit
// (sim_draw's lampsOn, the rule the headlight's patch goes by). The lamps begin to come on with the sun still nine degrees
// up, when a headlight shows nothing on the ground: the lights' strength comes up from nothing as the daylight goes (from
// the sun six degrees up to sixteen below), so that they do not jump on.
struct Beams { int n; bool self, electro[NSL_MAX_TRAINS]; };      // self: the driven train's headlight is a light (its patch is then not drawn, nor the cone of its beam); electro[k]: so is that of the other Electroliner k
static void beam_put(float* env, int i, const View& v, const Placement& p, V3 lamp, double strength) {
    const V3 at = p.o + p.x * lamp.x + p.y * lamp.y + p.z * lamp.z - v.eye;      // (the lamp from the eye)
    const V3 dir = normalize(p.z * -BEAM_AIM + p.y * -lamp.y);                  // along the car and down to the rails BEAM_AIM ahead: it turns with the car, not with the track
    float *ep = env + ENV_BEAM_POS + 3 * i, *ed = env + ENV_BEAM_DIR + 3 * i, *ec = env + ENV_BEAM_COL + 3 * i, *ef = env + ENV_BEAM_FLOOR + 4 * i;
    // its floor: the height of a place over the car's rails is dot(p.y, place - lamp) + lamp.y; the share of the light it gets is (that + END) / (END - TOP)
    const double fk = 1 / (BEAM_FLOOR_END - BEAM_FLOOR_TOP), fu[3] = {dot(v.r, p.y), dot(v.u, p.y), dot(v.b, p.y)};
    for (int c = 0; c < 3; c++) ef[c] = (float)(fu[c] * fk);
    ef[3] = (float)((lamp.y + BEAM_FLOOR_END - dot(p.y, at)) * fk);
    ep[0] = (float)dot(v.r, at); ep[1] = (float)dot(v.u, at); ep[2] = (float)dot(v.b, at);
    ed[0] = (float)dot(v.r, dir); ed[1] = (float)dot(v.u, dir); ed[2] = (float)dot(v.b, dir);
    for (int c = 0; c < 3; c++) ec[c] = (float)(BEAM_RGB[c] * BEAM_STRENGTH * strength);
}
static void beams_collect(const View& v, float* env, Beams& bm) {
    if (!BEAM_MODE || g->alone) return;
    const double dark = 1 - smooth(-0.28, 0.10, g->sun.y);                 // (the share of the daylight gone: light_update's own measure for the sky's and the ground's light)
    const RouteData& rd = *g->world.route; int type;
    if ((BEAM_MODE & 1) && !g->freeCam && (BEAM_CTA || !g->ctaCars)) {     // the driven train's own: at the leading end, whichever way it runs
        bm.self = true;
        if (dark > 0) {
            if (g->freight) { int kind, livery; V3 lamp; const Placement p = player_freight_car(rd, 0, &kind, &livery, nullptr); if (freight_headlamp(kind, lamp)) beam_put(env, bm.n++, v, p, lamp, dark); }
            else if (g->ctaCars) beam_put(env, bm.n++, v, cta_player_car(rd, 0, &type), cta_headlamp(), dark);
            else if (g->coachCars) beam_put(env, bm.n++, v, nsl_place_car(rd, g->train.s, g->train.dir, 0, g->coachCars, &type), nsl_headlamp(), dark);
            else beam_put(env, bm.n++, v, train_body_placement(g->train, rd, 0), train_headlamp(), dark);
        }
    }
    if ((BEAM_MODE & 2) && dark > 0) {                                     // the other trains': the nearest
        struct Cand { Placement p; V3 lamp; double d; int electro; };
        static Cand c[64]; int nc = 0;
        const double look = BEAM_OTHER_FAR + BEAM_AIM + 20;                // (a train whose front is within this of the eye: its lamp is looked at)
        auto add = [&](const Placement& p, V3 lamp, int electro) {
            const V3 falls = p.o + p.x * lamp.x + p.y * lamp.y + p.z * (lamp.z - BEAM_AIM);
            const double d = length(falls - v.eye);
            if (d >= BEAM_OTHER_FAR || nc >= 64) return;
            int j = nc++; while (j > 0 && c[j - 1].d > d) { c[j] = c[j - 1]; j--; }      // (kept in order, the nearest first)
            c[j] = {p, lamp, d, electro};
        };
        for (int k = 0; k < NSL_MAX_TRAINS; k++) {
            const RouteData& nrd = nsl_way(k); auto from_eye = [&](double s) { return length(route_frame(nrd, m_clamp(s, 0, route_length(nrd))).p - v.eye); };
            Train o = {};
            if (nsl_car_count(g->nsl, k)) { if (from_eye(g->nsl.trains[k].s) < look + 30) add(nsl_car_placement(g->nsl, k, 0, &type), nsl_headlamp(), -1); }      // (+30: one standing in a passing track is off the line's own middle)
            else if (nsl_electroliner(g->nsl, k, &o.s, &o.dir) && from_eye(o.s) < look) add(train_body_placement(o, nrd, 0), train_headlamp(), k);
            else if (nsl_freight(g->nsl, k) && from_eye(g->nsl.trains[k].s) < look + 30) { int kind, livery; V3 lamp; const Placement p = nsl_freight_car(g->nsl, k, 0, &kind, &livery, nullptr); if (freight_headlamp(kind, lamp)) add(p, lamp, -1); }
        }
        for (int k = 0; k < BRANCH_MAX_TRAINS; k++)
            if (branch_car_count(g->branches, k) && length(branch_train_point(g->branches, k) - v.eye) < look + 70) add(branch_car_placement(g->branches, k, 0, &type), nsl_headlamp(), -1);      // (+70: that point is the train's middle)
        for (int k = 0; BEAM_CTA && k < CTA_MAX_TRAINS; k++)
            if (cta_car_count(g->cta, k) && length(cta_train_point(g->cta, rd, k) - v.eye) < look) add(cta_car_placement(g->cta, rd, k, 0, &type), cta_headlamp(), -1);
        for (int k = 0; k < CNW_MAX_TRAINS; k++) {          // the Chicago & North Western's diesels: the leading unit's headlight, while it is on the map
            int kind, livery, which; V3 lamp; if (!cnw_cars(g->cnw, k)) continue;
            const Placement p = cnw_car(g->cnw, k, 0, &kind, &livery, &which);
            if (which == 0 && length(p.o - v.eye) < look + 30 && freight_headlamp(kind, lamp)) add(p, lamp, -1);
        }
        const double out = nc > BEAM_OTHERS ? c[BEAM_OTHERS].d : 1e9;        // the nearest train left without a light
        for (int i = 0; i < nc && i < BEAM_OTHERS && bm.n < BEAM_MAX; i++) {
            const double w = (1 - smooth(BEAM_OTHER_NEAR, BEAM_OTHER_FAR, c[i].d)) * m_clamp((out - c[i].d) / BEAM_OTHER_MARGIN, 0, 1);
            if (w <= 0) continue;
            beam_put(env, bm.n++, v, c[i].p, c[i].lamp, dark * w);
            if (c[i].electro >= 0) bm.electro[c[i].electro] = true;
        }
    }
    if (!bm.n) return;
    float* e = env + ENV_BEAM;
    e[0] = (float)bm.n; e[1] = (float)m_cos(BEAM_INNER * PI / 180); e[2] = (float)m_cos(BEAM_OUTER * PI / 180); e[3] = (float)m_cos(BEAM_SPILL * PI / 180);
    e[4] = (float)BEAM_SPILL_SHARE; e[5] = (float)(1 / (BEAM_D0 * BEAM_D0)); e[6] = (float)(1 / (BEAM_REACH * BEAM_REACH)); e[7] = (float)BEAM_FACE;
}
// where the view is taken from and what it looks at, before the free look turns it
static void view_place(V3& eye, V3& look) {
    const RouteData& rd = *g->world.route;
    const Train& t = g->train;
    if (g->freeCam) { eye = g->freeEye; const double cp = m_cos(g->freePitch); look = eye + V3{g->freeFwd.x * cp, m_sin(g->freePitch), g->freeFwd.z * cp} * 100.0; }
    else if (g->camWorld) { eye = g->camEye; look = g->camLook; }
    else if (g->camCustom) {
        Frame f = track_ahead(-g->camS);
        eye = f.p + f.r * g->camR + V3{0, g->camH, 0};
        Frame fl = track_ahead(-g->lookS); look = fl.p + fl.r * g->lookR + V3{0, g->lookH, 0};
    } else if (g->camera == CAM_FLY) { fly_view(eye, look); look = eye + look * 100.0; }
    else if (g->camera == CAM_BROAD) {
        Frame f = track_ahead(-train_len() / 2);
        eye = f.p + f.r * -(31.0 * m_max(1.0, train_len() / TRAIN_LENGTH)) + V3{0, 2.4, 0};
        look = f.p + V3{0, 2.2, 0};
    } else if (g->freight && (g->camera == CAM_CAB || g->camera == CAM_COACH || g->camera == CAM_LOUNGE)) {
        // a freight: at the right-hand front window of the leading locomotive's cab; or (the coach and lounge views) at the
        // cupola window of its caboose, looking forward along the train. Eye positions ASSUMED (src/freight.cpp).
        int nv = 0; const FreightCar* fc = freight_run_cars(g->freight - 1, &nv); int car = 0;
        if (g->camera != CAM_CAB) for (int c = 0; c < nv; c++) if (fc[c].kind == FR_CABOOSE) car = c;
        int kind, livery; const Placement b = player_freight_car(rd, car, &kind, &livery, nullptr);
        V3 e = {0.8, 3.0, 0}; freight_cab_eye(kind, e);
        eye = b.o + b.x * e.x + b.y * e.y + b.z * e.z;
        look = car ? eye + b.z * -70.0 + b.x * 15.0 + b.y * -2.5 : eye + b.z * -70.0 + b.y * -0.9;      // (from the cupola: forward and a little outward, past the car ahead)
    } else if (g->ctaCars && (g->camera == CAM_CAB || g->camera == CAM_COACH || g->camera == CAM_LOUNGE)) {
        // a CTA train: the motorman's cab in the right front corner of the first car, or standing in the
        // aisle of the first car or the second. Eye positions ASSUMED.
        int type; Placement b = cta_player_car(rd, g->camera == CAM_LOUNGE ? 1 : 0, &type);
        if (g->camera == CAM_CAB) { eye = b.o + b.x * 0.82 + b.y * 2.50 + b.z * -(CTA_CAR_L / 2 - 0.85); look = eye + b.z * -70.0 + b.y * -0.9; }
        else { eye = b.o + b.x * 0.10 + b.y * 2.62 + b.z * 2.4; look = b.o + b.x * -0.10 + b.y * 2.20 + b.z * -40.0; }
    } else if (g->coachCars && (g->camera == CAM_CAB || g->camera == CAM_COACH || g->camera == CAM_LOUNGE)) {
        // a train of coaches: the motorman's corner at the front of the first car (right side, standing),
        // or standing in the aisle of the first car or the second. Eye positions ASSUMED.
        int type, car = g->camera == CAM_LOUNGE ? 1 : 0;
        Placement b = nsl_place_car(rd, t.s, t.dir, car, g->coachCars, &type);
        if (g->camera == CAM_CAB) {
            // (behind the right-hand front window; the view is fixed to the car, looking straight ahead and a
            // little down, so the window frames do not slide about as the track curves)
            eye = b.o + b.x * 0.96 + b.y * 2.62 + b.z * -(NSL_CAR_L / 2 - 0.95);
            look = eye + b.z * -70.0 + b.y * -0.9;
        } else { eye = b.o + b.x * 0.10 + b.y * 2.72 + b.z * 2.4; look = b.o + b.x * -0.10 + b.y * 2.30 + b.z * -40.0; }      // standing in the aisle, looking forward
    } else if (g->camera == CAM_CAB) {
        // from the motorman's seat, looking along the track ahead
        Placement b0 = train_body_placement(t, rd, 0);
        double mid = (TRUCK_POS[0] + TRUCK_POS[1]) * 0.5;
        eye = b0.o + b0.x * (CAB_EYE_X + g->cabOff.x) + b0.y * (CAB_EYE_Y + g->cabOff.y) + b0.z * (CAB_EYE_D + g->cabOff.z - mid);
        look = eye + b0.z * -70.0 + b0.y * -0.9;                     // fixed to the car: straight ahead and a little down (the cab does not slide about on curves)
    } else if (g->camera == CAM_COACH || g->camera == CAM_LOUNGE) {
        // inside the train: a seat by the window in the first section, or standing in the tavern-lounge facing the bar
        bool coach = g->camera == CAM_COACH; int bi = coach ? 0 : 2;
        Placement b = train_body_placement(t, rd, bi);
        double mid = (TRUCK_POS[bi] + TRUCK_POS[bi + 1]) * 0.5;
        if (coach) { eye = b.o + b.x * COACH_EYE_X + b.y * COACH_EYE_Y + b.z * (COACH_EYE_D - mid); look = b.o + b.x * -0.55 + b.y * 2.20 + b.z * (-40.0 - mid); }
        else { eye = b.o + b.x * LOUNGE_EYE_X + b.y * LOUNGE_EYE_Y + b.z * (LOUNGE_EYE_D - mid); look = b.o + b.x * -0.30 + b.y * 2.25 + b.z * (31.4 - mid); }
    } else if (g->camera == CAM_CHASE) {
        Frame f = track_ahead(-train_len() - 16);
        eye = f.p + f.r * 5.5 + V3{0, 5.2, 0};
        look = track_ahead(15).p + V3{0, 1.5, 0};
    } else if (g->camera == CAM_SIDE) {
        Frame f = track_ahead(13);
        eye = f.p + f.r * -12.0 + V3{0, 2.3, 0};
        look = track_ahead(-13).p + V3{0, 1.8, 0};
    } else if (g->camera == CAM_FRONT) {
        Frame f = track_ahead(5.5);
        eye = f.p + f.r * -3.6 + V3{0, 1.9, 0};
        look = track_ahead(-5).p + V3{0, 2.1, 0};
    } else {
        Frame f = track_ahead(-150);
        eye = f.p + f.r * 60 + V3{0, 90, 0};
        look = track_ahead(200).p;
    }
}
static V3 turned(V3 fwd, double yaw, double pitch, double up) {      // turned about the vertical, then tilted, no steeper upward than that (a sine)
    double hl = m_sqrt(fwd.x * fwd.x + fwd.z * fwd.z), c = m_cos(yaw), sn = m_sin(yaw);
    V3 h = hl > 1e-6 ? V3{fwd.x / hl, 0, fwd.z / hl} : V3{0, 0, -1};
    h = {h.x * c - h.z * sn, 0, h.x * sn + h.z * c};
    double sp = m_clamp(fwd.y * m_cos(pitch) + hl * m_sin(pitch), -0.995, up), cp = m_sqrt(1 - sp * sp);
    return {h.x * cp, sp, h.z * cp};
}
// How high the eye is over the country about it: over the lowest ground under it and 100 m off on four sides (from a bank or the 'L' it looks out
// over the plain below), over the level of the streets where nothing is mapped, and never less than 2 m
double sim_eye_height(V3 eye) {
    double low = 1e9;
    for (int k = 0; k < 5; k++) {
        const double x = eye.x + (k == 1 ? 100 : k == 2 ? -100 : 0), z = eye.z + (k == 3 ? 100 : k == 4 ? -100 : 0);
        bool known; const double y = land_ground(x, z, &known); low = m_min(low, m_max(LAKE_SURFACE, known ? y : SKYLINE_GROUND));
    }
    return m_max(2.0, eye.y - low);
}
// Does landmark b show in the far layer to an eye there, and how far is it let down (metres)? (0.3.36; the owner, 30 December 2026: "ideally a landmark
// in the distance should be placed at its true elevation, and only visible as far as some part of it would be above the horizon") The world is drawn
// flat and the earth is not: so one beyond the eye's horizon is let down by as much of it as the earth's curve hides there, sinks foot first behind the
// ground as it is left behind, and is not drawn once its top has gone. Until 0.3.36 all of them stood whole up to 32 km off, a depot 12 m high as
// well as a tower of 180 m, and went out there at once. By day the haze has taken everything by 40 km (a hundredth of its contrast is left); lit windows
// carry farther through it (backends: a lamp's haze is 0.45 of its distance), and are drawn as far as the land is (build_far_ground: 55 km).
bool sim_landmark_far(int b, V3 eye, double eyeH, bool lamps, double* down) {
    const double d = length(V3{g->skyPos[b].x - eye.x, 0, g->skyPos[b].z - eye.z});
    if (d < quality().towerLayer || d >= (lamps ? SKYLINE_REACH_LIT : SKYLINE_REACH)) return false;
    *down = skyline_hidden(d, eyeH);
    return *down < g->skyFar[b].hi[1];
}
// A landmark's moving parts (skyline.h), as its own code has them at this day and clock: the landmark stands at `at`. What of them is under a pixel (`pixel` metres at one metre off) is left out.
static void draw_moving(const View& v, int b, V3 at, double pixel, int flags) {
    const Sim::SkyMoving* q = moving_of(b); if (!q) return;
    SkyPart part[SKY_PARTS]; const int n = skyline_moving_at(b, g->dayOfYear, g->clock, v.eye - at, part); if (skyline_hours(b, 0)) flags |= DRAW_HOURS;
    for (int i = 0; i < n; i++) { const V3 o = at + part[i].o; if (part[i].size > pixel * length(o - v.eye)) draw(v, q->m[part[i].mesh], Placement{o, part[i].x, part[i].y, part[i].z}, false, flags); }
}
// A landmark's form (0 its far one, 1 its near, 2 its finest). Of a place with hours of its own (Riverview Park, its parachute tower) the lamps come on and go out by those: what of its mesh they light comes first in it (skyline.h, skyline_hours)
static const Mesh& landmark_form(int b, int form) { return form == 2 ? g->skyClose[b] : form ? g->skyNear[b] : g->skyFar[b]; }
static void draw_landmark(const View& v, int b, int form, const Placement& p, bool blend, int flags) {
    const Mesh& m = landmark_form(b, form); const int n = blend ? m.nBlend : m.nOpaque, own = skyline_hours(b, form), k = blend ? (own ? n : 0) : own < n ? own : n;
    draw_run(v, m, p, blend, flags | DRAW_HOURS, 0, k); draw_run(v, m, p, blend, flags, k, n - k);
}
static V3 free_look(V3 fwd) { return (g->lookYaw == 0 && g->lookPitch == 0) || (g->camera == CAM_FLY && g->flyRound > 0 && !g->freeCam) ? fwd : turned(fwd, g->lookYaw, g->lookPitch); }      // the user's own turn of the view (the camera that goes round the driver: sim_look)
void sim_draw(int w, int h) {
    const RouteData& rd = *g->world.route;
    const Train& t = g->train;
    // camera
    V3 eye, look; view_place(eye, look);
    g->world.high = eye.y - route_frame(rd, m_clamp(t.s, 0, route_length(rd))).p.y;      // (what is loaded about a train goes by it from the next frame on: world.h)
    if (g->camMoon) look = eye + g->moon * 100.0;
    View v;
    const V3 fwd = free_look(normalize(look - eye));
    v.eye = eye; v.r = normalize(cross(fwd, V3{0, 1, 0})); v.u = cross(v.r, fwd); v.b = fwd * -1.0;
    sound_update(*g, v.eye, v.r, v.u, g->frameDt);
    const Quality& Q = quality();        // the render quality: every distance below is its (quality.h)
    // (a share of a landmark waits for a frame in which the line's own building has done little, half a second at the most)
    static int waited = 0; if (g->settle || g->world.effort < 4000 || ++waited > 30) { waited = 0; landmarks_about(eye, g->settle ? 0 : 1); }
    // What is drawn only near to (the crossings' gates, the signals, the boards, the other trains and their detail, the
    // lamplight) goes by its distance from the eye: the motorman's or the passenger's in a train, the free camera's where
    // that is out. (Until 0.2.63 it went by the distance along the line from the train's front, or from the point of the
    // line nearest the free camera, whatever the eye's own distance from the line.)
    auto away = [&](double s) { return length(route_frame(rd, m_clamp(s, 0, route_length(rd))).p - eye); };      // how far the place s along the line is from the eye
    auto awayN = [&](int k, double s) { const RouteData& way = nsl_way(k); return length(route_frame(way, m_clamp(s, 0, route_length(way))).p - eye); };      // ... by the line the North Shore's train k runs on

    float env[ENV_FLOATS];
    memset(env, 0, sizeof(env));
    const bool inside = view_inside();
    double fovy = (g->fovTool > 0 ? g->fovTool : inside && g->camera != CAM_CAB ? 68 : 55) * PI / 180, nearZ = inside ? 1.6 : g->freeCam || g->camera == CAM_FLY ? 1.0 : 2.0, farZ = VIEW_FAR, fl = 1 / m_tan(fovy / 2);
    v.tanH = 1 / fl; v.tanW = (double)w / (fl * h); v.nearZ = nearZ; v.farZ = farZ;
    TAP.cab = inside && g->camera == CAM_CAB && !g->coachCars && !g->ctaCars && !g->freight;      // (the Electroliner's cab: where its cab light's switch is in this picture, for sim_tap)
    if (TAP.cab) { TAP.eye = eye; TAP.r = v.r; TAP.u = v.u; TAP.f = fwd; TAP.fl = fl; TAP.w = w; TAP.h = h; TAP.p = train_body_placement(t, rd, 0); }
    env[0] = (float)(fl * h / w); env[5] = (float)fl; env[10] = (float)((farZ + nearZ) / (nearZ - farZ));
    env[11] = -1; env[14] = (float)(2 * farZ * nearZ / (nearZ - farZ));
    for (int i = 0; i < 14; i++) env[16 + i] = g->light[i];
    env[ENV_SNOW] = g->world.season.snow ? 1.0f : 0.0f; env[ENV_HOURS] = g->hours;
    if (g->alone) { for (int i = 0; i < 3; i++) env[25 + i] = g->aloneKey[i]; env[28] = 0; }      // tools: the train alone on a flat colour (the frame is cleared to the haze's colour), and no haze over it
    bool lampsOn = g->light[13] > 0.002f;
    Beams beams = {};                                                            // the dynamic lights (Settings): lit by the rule of the headlight's patch, which is then not drawn
    if (lampsOn) beams_collect(v, env, beams);
    // Two layers. The far one holds the sky and the skyline of the Loop, kilometres off
    // and seen through thin haze; then the depth buffer is cleared and everything near is
    // drawn over it with a projection that keeps its precision for what is close.
    float envFar[ENV_FLOATS];
    memcpy(envFar, env, sizeof(env));
    const double nearF = 120, farF = 60000;
    envFar[10] = (float)((farF + nearF) / (nearF - farF)); envFar[14] = (float)(2 * farF * nearF / (nearF - farF));
    gfx_begin(w, h, envFar);
    for (int k = 0; k < SIM_DRAW_PARTS; k++) SIM_DRAW_TRIS[k] = SIM_DRAW_CALLS[k] = 0;
    SIM_DRAW_PART = 0;

    // the sky is built 50 m round the eye; this layer's near limit is 120 m, so it is drawn 600
    // times that size, 30 km off (it has no fog and no depth: only its directions matter)
    draw(v, g->sky, Placement{eye, {600, 0, 0}, {0, 600, 0}, {0, 0, 600}}, false, DRAW_SKY);
    draw(v, g->farGround, Placement{V3{0, m_min(PLAIN_TOP, eye.y - 3.0), 0}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}}, false, DRAW_HAZE);      // (an eye close over the water still has both beneath it)
    draw(v, g->farLake, Placement{V3{0, m_min(LAKE_SURFACE, eye.y - 3.0), 0}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}}, false, DRAW_HAZE);
    // the land out to the lake, what lies far off of it here, before the landmarks, so that a hill hides what stands behind it
    static ShoreDraw SHORE[SHORE_DRAWS]; const int nshore = shore_land_draws(g->world, eye, Q.towerLayer, SHORE);
    auto shore = [&](bool far) { for (int i = 0; i < nshore; i++) if (SHORE[i].far == far) draw_run(v, *SHORE[i].mesh, Placement{SHORE[i].anchor, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}}, false, far ? DRAW_HAZE : 0, SHORE[i].first, SHORE[i].count); };
    shore(true);
    // The tall buildings: a distant skyline in the far layer; within 5 km they are drawn in
    // the near one instead, with the rest of the scene, as buildings standing on the ground.
    // (The render quality may draw the near form within less than that: from towerNear out to towerLayer, 4500 m, a
    // landmark then stands in the near layer in its far form, with the scene's own haze, as it also does until its near
    // form is made where the forms are not all held.)
    const double TOWER_NEAR = Q.towerNear, TOWER_LAYER = Q.towerLayer, SEE_NEAR = Q.seeNear;     // (SEE_NEAR: as close as a station's or a church's rooms are drawn through its windows)
    const double eyeH = sim_eye_height(eye), pixel = 2 * v.tanH / h;
    for (int b = 0; b < g->nsky; b++) {
        double down; if (!sim_landmark_far(b, eye, eyeH, lampsOn, &down)) continue;
        draw_landmark(v, b, 0, Placement{g->skyPos[b] - V3{0, down, 0}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}}, false, DRAW_HAZE);
        if (!skyline_nearer(b)) draw_moving(v, b, g->skyPos[b] - V3{0, down, 0}, pixel, DRAW_HAZE);
    }
    for (int b = 0; b < g->nsky; b++) {      // (a landmark's see-through part, where it has one: the half-clear sheets that stand for open timber or lattice far off)
        double down;
        if (g->skyFar[b].nBlend && skyline_sheer(b) && sim_landmark_far(b, eye, eyeH, lampsOn, &down)) draw_landmark(v, b, 0, Placement{g->skyPos[b] - V3{0, down, 0}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}}, true, DRAW_HAZE);
    }
    gfx_layer(env);
    SIM_DRAW_PART = 1;
    const Mesh* veil[8]; int veilOf[8], nveil = 0;      // the landmarks drawn here in a form that has a see-through part: that is drawn further on, with the glass
    for (int b = 0; b < g->nsky; b++) {
        const double d = length(V3{g->skyPos[b].x - eye.x, 0, g->skyPos[b].z - eye.z});
        if (d >= TOWER_LAYER) continue;
        const Placement sp = {g->skyPos[b], {1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
        auto whole = [&](int form) { const Mesh& m = landmark_form(b, form); draw_landmark(v, b, form, sp, false, 0); if (m.nBlend && nveil < 8 && skyline_sheer(b)) { veil[nveil] = &m; veilOf[nveil++] = b; } };
        const bool far = d >= landmark_near(b) || !g->skyHave[b]; if (!far || !skyline_nearer(b)) draw_moving(v, b, g->skyPos[b], pixel, 0);      // (what moves of it: its far form has it standing where its near form begins nearer than the others')
        if (far) { whole(0); continue; }
        if (g->skySee[b].id && d < SEE_NEAR) {
            draw(v, g->skyIn[b], sp, false, DRAW_INDOOR | DRAW_DIM);        // a depot's rooms, seen through its windows (their glass in the blended pass): by day a
            draw(v, g->skySee[b], sp, false);                               // little dimmer than out of doors, after dark in their own lamplight
        } else if (g->skyClose[b].id && kit_away(b, eye) < Q.kitClose) whole(2);      // (a building of the kit, or another with a finest form, right beside it)
        else whole(1);                                          // farther off, solid walls and dark panes that light at dusk
    }

    SIM_DRAW_PART = 2;
    for (int i = 0; i < g->world.ntx * g->world.ntz; i++) {
        const Tile& tl = g->world.tiles[i];
        if (tl.loaded) draw(v, tl.mesh, Placement{tl.anchor, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}}, false);
    }
    shore(false);
    if (eye.y < LAKE_SURFACE + 200 && eye.x > shore_west(rd, eye.z - NEAR_LAKE, eye.z + NEAR_LAKE) - NEAR_LAKE) draw(v, g->nearLake, Placement{V3{eye.x, LAKE_SURFACE, eye.z}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}}, false);
    double west; const double plain = shore_plain(eye.z, &west); if (west < 1e8 && eye.x < west + PLAIN_UNDER + NEAR_LAKE && eye.y < plain + 200)
        draw(v, g->nearPlain, Placement{V3{eye.x - NEAR_LAKE, plain, eye.z}, {m_min(2 * NEAR_LAKE, west + PLAIN_UNDER - eye.x + NEAR_LAKE), 0, 0}, {0, 1, 0}, {0, (shore_plain(eye.z + NEAR_LAKE) - shore_plain(eye.z - NEAR_LAKE)) / 2, NEAR_LAKE}}, false);
    // the city beyond the line's reach (far_city.h: at the two bends of the 'L', by the lake): whole, but for a quarter of a tile that the free camera is near and that is modelled in full (world_eye)
    SIM_DRAW_PART = 13;
    for (int i = 0; i < g->world.nfar; i++) {
        const FarPart& c = g->world.far[i]; if (!c.loaded) continue;
        const Placement p = {c.anchor, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}}; int run0 = -1, run1 = 0;
        for (int k = 0; k <= 8; k++) {
            const bool close = k < 8 && c.close[k].id;
            if (k < 8 && !close) { if (run0 < 0) run0 = c.first[k]; run1 = c.first[k] + c.count[k]; continue; }
            if (run0 >= 0) draw_run(v, c.mesh, p, false, 0, run0, run1 - run0);
            run0 = -1; if (close) draw(v, c.close[k], p, false);
        }
        for (int q = 0, a = -1; q <= 4 && lampsOn && c.glows.id; q++) {      // (its street lamps as seen from afar, where they do not stand there themselves)
            if (q < 4 && !c.close[4 + q].id) { if (a < 0) a = c.gfirst[q]; continue; }
            if (a >= 0) draw_run(v, c.glows, p, false, 0, a, (q ? c.gfirst[q - 1] + c.gcount[q - 1] : 0) - a);
            a = -1;
        }
    }
    // the other lines' railways (world.h, RailPart): plainly, part after part in one draw as long as they follow one another, and in full those that the eye is near
    for (int c = 0, run0 = -1, run1 = 0; c <= g->world.nrail && g->world.railFar.id; c++) {
        const RailPart* r = c < g->world.nrail ? &g->world.rail[c] : nullptr;
        const bool out = r && (!world_rail_seen(g->world, c) || !in_view(v, V3{r->lo[0], r->lo[1], r->lo[2]}, V3{r->hi[0], r->hi[1], r->hi[2]}));
        if (r && !r->built && !out) { if (run0 < 0) run0 = r->first; run1 = r->first + r->count; continue; }
        if (run0 >= 0) draw_run(v, g->world.railFar, Placement{g->world.railAt, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}}, false, 0, run0, run1 - run0);
        run0 = -1; if (r && !out) draw(v, r->near, Placement{r->anchor, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}}, false);
    }
    SIM_DRAW_PART = 3;
    draw_parts(v, g->stations, route_frame(rd, 0).p, g->stationParts, false, 0, Q.stationNear, m_min(Q.stationNear, Q.farRadius), g->stationOwn);       // the stations the eye can see (world.h); another line's no farther off than the ground about the eye is laid
    const double EV_NEAR = Q.evNear;      // the Evanston line's station buildings: whole, with their rooms seen through the glass, within this (1200 m at Ultra)
    for (int i = 0; i < g->nev; i++) {
        const EvBuilt& e = g->ev[i]; const double d = length(V3{e.at.x - eye.x, 0, e.at.z - eye.z});
        const Placement ep = {e.at, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
        if (d < EV_NEAR) { draw(v, e.inM, ep, false, DRAW_INDOOR | DRAW_DIM); draw(v, e.nearM, ep, false); }
        else if (d < Q.evFar) draw(v, e.farM, ep, false);
    }
    const SceneData& sc = *g->world.scene;
    SIM_DRAW_PART = 4;
    const int nown = own_crossings();
    for (int i = 0; i < nown + other_crossings(); i++) {
        const bool out = i >= nown; int whose = 0; const SceneCrossing& X = out ? other_crossing(i - nown, whose) : sc.cross[i]; if ((out ? length(route_frame(*OTHER_RAIL.of[whose].rd, X.s).p - eye) : away(X.s)) > Q.gates) continue;      // (out: another line's, seen from here)
        const Crossing& c = g->crossings[i];
        bool flash = c.active || c.gate > 0.02;
        int phase = (int)(g->time * 1.6) & 1;
        for (int k = 0; k < 2; k++) {
            double len;
            Placement p = out ? other_signal(i - nown, k, len) : signal_place(rd, X, k, len);
            const int prot = X.prot;
            if (prot == 1) {                                                        // a wigwag: its banner swings while the crossing is held, lamp lit
                draw(v, g->wigMast, p, false);
                const double w = flash ? WIG_SWING * m_sin((g->time - c.since) * WIG_RATE) : 0.0;
                const V3 bx = p.x * m_cos(w) + p.y * m_sin(w), by = p.y * m_cos(w) - p.x * m_sin(w), piv = p.o + p.x * WIG_PIVOT_X + p.y * WIG_PIVOT_Y;
                draw(v, g->wigBanner, Placement{piv, bx, by, p.z}, false);
                if (flash) draw(v, g->sigLamp, Placement{piv - by * WIG_ROD, bx, by, p.z}, false, DRAW_GLOW);
                continue;
            }
            draw(v, prot == 2 ? g->sigPlain : g->sigMast, p, false);
            double a = (1 - c.gate) * 1.48;
            Placement arm = {p.o + p.y * SIG_ARM_Y + p.z * -0.25, (p.x * m_cos(a) + p.y * m_sin(a)) * (len / SIG_ARM_LEN), p.y * m_cos(a) - p.x * m_sin(a), p.z};
            if (prot == 0 || prot == 3) draw(v, g->sigArm, arm, false);
            if (flash && prot != 3) draw(v, g->sigLamp, Placement{p.o + p.y * SIG_LAMP_Y + p.x * (phase ? SIG_LAMP_X : -SIG_LAMP_X), p.x, p.y, p.z}, false, DRAW_GLOW);
        }
    }
    Placement sigGlow[16]; int sigAsp[16], nsigGlow = 0;
    // what stands beside a line for its trains, its signals and the boards of its speed restrictions, between s0 and s1 of it: the line driven, and the others that are seen from it
    auto lineside = [&](int line, const RouteData& rd, const SceneData& sc, double s0, double s1) {
        for (int i = 0; i < sc.nsignals; i++) {
            if (sc.signals[i].s < s0 || sc.signals[i].s > s1) continue;
            Frame f = route_frame(rd, sc.signals[i].s);
            if (length(f.p - eye) > Q.signals) continue;
            // Each track is signalled for its own direction: a mast on the right of its track, facing the trains that come to it, at the
            // place CERA's map gives that signal (data/cera107_track.json). The lamps show only from in front. Where another track lies
            // on that side (a passing track) the mast stands beyond it.
            const SceneSignal& sg = sc.signals[i];
            const int d = sg.dir;
            double out = d > 0 ? 0.0 : route_left(rd, sg.s);
            for (int q = 0; q < ROUTE_TRACKS; q++) { const double l = route_track(rd, sg.s, q); if (l < TRACK_ABSENT && (d > 0 ? l > out : l < out) && m_abs(l) < 16) out = l; }
            { const double l = nsl_siding_lat(rd, sg.s, d); if (l < TRACK_ABSENT && (d > 0 ? l > out : l < out)) out = l; }
            Placement p = {f.p + f.r * (out + 2.9), f.r * -1.0, {0, 1, 0}, f.t * -1.0};
            if (d < 0) p = Placement{f.p + f.r * (out - 2.9), f.r, {0, 1, 0}, f.t};
            const bool two = sg.kind == SIGNAL_HOME || sg.kind == SIGNAL_MANUAL;
            draw(v, two ? g->homeSignal : g->blockSignal, p, false);
            if (dot(eye - p.o, p.z) <= 0) continue;
            const int asp = line == LINE ? block_aspect(sc, i, t) : block_aspect_other(sc, i, line);
            draw(v, g->blockLamp[asp], p, false, DRAW_GLOW);
            if (two) draw(v, g->homeLamp, p, false, DRAW_GLOW);
            if (nsigGlow < 16) { sigGlow[nsigGlow] = p; sigAsp[nsigGlow++] = asp; }
        }
        if (line != LINE_MAIN) return;                                           // (the passing tracks and the boards are the main line's)
        {   // a signal at the leaving end of each passing track that is joined to the main at both ends: at stop while a train ordered in there
            // waits for another to go by. ASSUMED: the form and the place (the maps show none)
            const double (*sd)[2]; int nsd = nsl_sidings(&sd);
            for (int q = 0; q < nsd; q++) {
                if (nsl_siding_ends(q) != 3) continue;
                const int side = nsl_siding_side(q);
                const double turn = nsl_siding_turn(q), at = side > 0 ? sd[q][1] - turn - 2 : sd[q][0] + turn + 2;
                Frame f = route_frame(rd, at); if (length(f.p - eye) > Q.signals) continue;
                double lat = nsl_siding_lat(rd, at, side); if (lat >= TRACK_ABSENT) continue;
                Placement p = {f.p + f.r * (lat + 2.9), f.r * -1.0, {0, 1, 0}, f.t * -1.0};
                if (side < 0) p = Placement{f.p + f.r * (lat - 2.9), f.r, {0, 1, 0}, f.t};
                draw(v, g->blockSignal, p, false);
                int asp = nsl_siding_held(q) || nsl_siding_waiting(g->nsl, q) ? 2 : 0;
                if (dot(eye - p.o, p.z) > 0) { draw(v, g->blockLamp[asp], p, false, DRAW_GLOW); if (nsigGlow < 16) { sigGlow[nsigGlow] = p; sigAsp[nsigGlow++] = asp; } }
            }
        }
        for (int i = 0; i < NBOARDS; i++) {                                     // the speed restrictions' boards
            const SpeedBoard& b = BOARDS[i]; if (b.s > s1) continue;
            Frame f = route_frame(rd, b.s);
            if (length(f.p - eye) > Q.boards) continue;
            double lat = b.dir > 0 ? 3.1 : route_left(rd, b.s) - 3.1, drop = -0.6;
            double ds = b.s - ROUTE_STREET0;
            if (ds > -20 && world_track_paved(b.s)) {            // in the streets of Milwaukee (not on the private right-of-way between 5th and 6th Streets): on the sidewalk at the kerb, not in the roadway (the widths are build_street's, src/world.cpp)
                double half = ds < 2360 ? 7.3 : ds < 3355 ? 7.8 : 6.2;
                lat = route_southbound(rd, b.s) * 0.5 + b.dir * (half + 0.7); drop = 0.1;
            }
            V3 foot = f.p + f.r * lat + V3{0, drop, 0};
            draw(v, g->srBoard[b.mph / 5], b.dir > 0 ? Placement{foot, f.r * -1.0, {0, 1, 0}, f.t * -1.0} : Placement{foot, f.r, {0, 1, 0}, f.t}, false);
        }
    };
    lineside(LINE, rd, sc, -1e18, 1e18); for (int k = 0; k < OTHER_RAIL.lines; k++) { const OtherLine& O = OTHER_RAIL.of[k]; lineside(O.line, *O.rd, *O.sc, O.s0, O.s1); }
    // the street signals' lit lamps: each face of each corner's head shows its street's colour
    static Placement lampP[640]; static int lampK[640]; int nlamp = 0;
    for (int i = 0; i < g->world.nsections && i < sc.nsec; i++) {
        if (!g->world.sections[i].loaded || !sc.junctionSec || sc.junctionSec[i] == sc.junctionSec[i + 1]) continue;
        { const V3 mid = route_frame(rd, (i + 0.5) * SECTION_LEN).p; if (length(V3{mid.x - eye.x, 0, mid.z - eye.z}) > Q.streetSignals) continue; }      // (a section's junctions lie within 1100 m of its middle)
        for (int j = sc.junctionSec[i]; j < sc.junctionSec[i + 1]; j++) {
            const SceneJunction& J = sc.junctions[j];
            if (J.ctrl != 2 || (J.x - eye.x) * (J.x - eye.x) + (J.z - eye.z) * (J.z - eye.z) > 380 * 380) continue;
            V3 a = {J.ax, 0, J.az}, b = {J.bx, 0, J.bz}, up = {0, 1, 0}, faces[4] = {a, a * -1.0, b, b * -1.0};
            int st[2] = {traffic_signal(j, 0, g->clock), traffic_signal(j, 1, g->clock)};
            for (int k = 0; k < 4; k++) {
                V3 foot = world_signal_corner(J, k);
                float& y = g->signalY[j * 4 + k];
                if (y < -1e29f) y = (float)(world_road_ground(g->world, foot.x, foot.z) + 0.16);
                foot.y = y;
                for (int f = 0; f < 4; f++) {
                    int lit = st[f < 2 ? 0 : 1];
                    V3 n = faces[f], pos = foot + V3{0, SIGNAL_POST_H + 0.2 + 0.3 * lit, 0} + n * (SIGNAL_HEAD_W / 2 + 0.015);
                    Placement P = {pos, normalize(cross(up, n)), up, n};
                    draw(v, g->trafficLamp[lit], P, false);
                    if (nlamp < 640) { lampP[nlamp] = P; lampK[nlamp++] = lit; }
                }
            }
        }
    }
    // (and the free camera's, at the corners out of the line's own scene that its traffic stops at: posts and heads as build_junctions has them, src/world.cpp)
    const int* corner; for (int i = 0, n = g->freeCam ? traffic_signals(*g->traffic, &corner) : 0; i < n; i++) {
        const SceneJunction& J = traffic_junction(*g->traffic, corner[i]); if ((J.x - eye.x) * (J.x - eye.x) + (J.z - eye.z) * (J.z - eye.z) > 380 * 380) continue;
        const V3 a = {J.ax, 0, J.az}, b = {J.bx, 0, J.bz}, up = {0, 1, 0}, faces[4] = {a, a * -1.0, b, b * -1.0}; const int st[2] = {traffic_signal(corner[i], 0, g->clock), traffic_signal(corner[i], 1, g->clock)};
        for (int k = 0; k < 4; k++) {
            V3 foot = world_signal_corner(J, k); foot.y = world_road_ground(g->world, foot.x, foot.z) + 0.16; draw(v, g->trafficPost, Placement{foot, {1, 0, 0}, up, {0, 0, 1}}, false);
            for (int f = 0; f < 4; f++) {
                const int lit = st[f < 2 ? 0 : 1]; const Placement P = {foot + V3{0, SIGNAL_POST_H + 0.2 + 0.3 * lit, 0} + faces[f] * (SIGNAL_HEAD_W / 2 + 0.015), normalize(cross(up, faces[f])), up, faces[f]};
                draw(v, g->trafficLamp[lit], P, false); if (nlamp < 640) { lampP[nlamp] = P; lampK[nlamp++] = lit; }
            }
        }
    }
    SIM_DRAW_PART = 5;
    auto vehicle_near = [&](int i, double reach) { return SIM_DRAW_ALL || traffic_car_near(*g->traffic, i, eye, reach); };
    for (int i = 0; i < traffic_count(*g->traffic); i++) {
        if (!traffic_active(*g->traffic, i) || !vehicle_near(i, Q.traffic)) continue;
        V3 fwd, pos = traffic_car(*g->traffic, sc, i, fwd);
        if (length(pos - eye) > Q.traffic || !world_loaded_at(g->world, traffic_car_s(*g->traffic, i))) continue;      // not on streets that are not drawn
        V3 right = cross(fwd, V3{0, 1, 0});
        V3 tilt = normalize(fwd + V3{0, traffic_car_slope(*g->traffic, i), 0});      // nose up or down with the street
        const Placement vp = {pos, right, cross(right, tilt), tilt * -1.0};
        draw(v, traffic_mesh(*g->traffic, i), vp, false);
        Placement tp; const bool semi = traffic_trailer(*g->traffic, i, pos, fwd, true, tp); if (semi) draw(v, traffic_trailer_mesh(*g->traffic, false, i), tp, false);      // a semi's trailer, turned about its coupling
        bool onTrailer; if (const Mesh* name = traffic_lettering(*g->traffic, i, length(pos - eye), &onTrailer)) draw(v, *name, onTrailer && semi ? tp : vp, false);      // its words, on its sides or its trailer's
    }
    SIM_DRAW_PART = 6;
    struct Item { const Mesh* m; Placement p; double d; int flags = 0; };
    Item items[128]; int n = 0;
    for (int b = 0; b < g->nsky && n < 100; b++) {                    // the depots' window glass
        double d = length(g->skyPos[b] - eye);
        if (g->skySee[b].nBlend && d < SEE_NEAR && g->skyHave[b] && length(V3{g->skyPos[b].x - eye.x, 0, g->skyPos[b].z - eye.z}) < TOWER_NEAR) items[n++] = {&g->skySee[b], Placement{g->skyPos[b], {1, 0, 0}, {0, 1, 0}, {0, 0, 1}}, d};
    }
    for (int k = 0; k < nveil && n < 100; k++) items[n++] = {veil[k], Placement{g->skyPos[veilOf[k]], {1, 0, 0}, {0, 1, 0}, {0, 0, 1}}, length(g->skyPos[veilOf[k]] - eye), skyline_hours(veilOf[k], 0) ? DRAW_HOURS : 0};      // (and the landmarks' see-through parts)
    for (int i = 0; i < g->nev && n < 110; i++) {                      // the Evanston line's station buildings' glass (EV_NEAR)
        double d = length(g->ev[i].at - eye);
        if (g->ev[i].nearM.nBlend && d < EV_NEAR) items[n++] = {&g->ev[i].nearM, Placement{g->ev[i].at, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}}, d};
    }
    // the crops in their rows beside the track, in every section whose own are near enough to be seen (gfx.h, DRAW_MELT): after the ground
    // of all of them, which shows through where they thin away
    auto crops = [&]() {
        for (int i = 0; i < g->world.nsections; i++) {
            const Section& s = g->world.sections[i]; if (!s.loaded || !s.crops.id) continue;
            if (world_crops_off(g->world, i, eye) < MELT_END) draw(v, s.crops, Placement{s.anchor, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}}, false, DRAW_MELT);
        }
    };
    for (int i = 0; i < g->world.nsections; i++) {
        const Section& s = g->world.sections[i];
        if (!s.loaded) continue;
        Placement p = {s.anchor, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
        draw(v, s.base, p, false);       // (what a section's two forms share, where the render quality has lean sections: world.h. Nothing at Ultra)
        draw(v, s.mesh, p, false);
        // steel towers and catenary bridges: their open lattice near the eye, plain solid members beyond (quality.h, lattice)
        V3 mid = route_frame(rd, (i + 0.5) * SECTION_LEN).p;
        const bool lattice = length(V3{mid.x - eye.x, 0, mid.z - eye.z}) < Q.lattice;
        draw(v, lattice ? s.lodNear : s.lodFar, p, false); draw(v, lattice ? s.lodNear2 : s.lodFar2, p, false);
        if (s.base.nBlend && n < 120) items[n++] = {&s.base, p, length(mid - eye) + 1e4 + 0.01};
        if (n < 120) items[n++] = {&s.mesh, p, length(mid - eye) + 1e4};
        // The free camera (World::roam): the buildings away from the line, in a mesh of their own. A band of them that the
        // eye is near is drawn modelled in full (world_eye built it), the others as runs of the plain mesh.
        if (s.bands) {
            int run0 = -1, run1 = 0;
            for (int c = 0; c <= 2 * WIDE_BANDS; c++) {
                const WideBand* wb = c < 2 * WIDE_BANDS ? &s.bands[c] : nullptr;
                const bool close = wb && wb->close.id;
                if (wb && !close) { if (wb->count > 0) { if (run0 < 0) run0 = wb->first; run1 = wb->first + wb->count; } continue; }
                if (run0 >= 0) draw_run(v, s.wide, p, false, 0, run0, run1 - run0);
                run0 = -1;
                if (close) { draw(v, wb->close, p, false); if (wb->close.nBlend && n < 120) items[n++] = {&wb->close, p, length(mid - eye) + 1e4 - 0.01}; }
            }
            if (s.wide.nBlend && n < 120) items[n++] = {&s.wide, p, length(mid - eye) + 1e4 - 0.02};
        }
    }
    for (int i = 0; i < g->world.nfar; i++) for (const Mesh& m : g->world.far[i].close)      // (the shops' glass in what of the city beyond the bends is modelled in full)
        if (m.nBlend && n < 120) items[n++] = {&m, Placement{g->world.far[i].anchor, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}}, length(g->world.far[i].anchor - eye) + 1e4};
    crops();
    SIM_DRAW_PART = 7;
    static Placement coachP[NSL_MAX_CARS]; static int coachT[NSL_MAX_CARS];
    for (int c = 0; c < g->coachCars; c++) {                         // the player's train of coaches
        coachP[c] = nsl_place_car(rd, t.s, t.dir, c, g->coachCars, &coachT[c]);
        if (inside) continue;
        draw(v, g->nsl.inside[coachT[c]], coachP[c], false, DRAW_INDOOR | DRAW_SHADE); draw(v, g->nsl.car[coachT[c]], coachP[c], false);
        draw_nsl_pole(v, coachP[c], coachT[c], nsl_car_mid_at(t.s, t.dir, c), t.dir, LINE);
        if (n < 128) items[n++] = {&g->nsl.car[coachT[c]], coachP[c], length(coachP[c].o - eye)};
    }
    static Placement ctaP[CTA_MAX_CARS]; static int ctaT[CTA_MAX_CARS];
    for (int c = 0; c < g->ctaCars; c++) {                           // the player's CTA train
        ctaP[c] = cta_player_car(rd, c, &ctaT[c]);
        if (inside) continue;
        draw(v, g->cta.inside[ctaT[c]], ctaP[c], false, DRAW_INDOOR | DRAW_SHADE); draw(v, g->cta.car[ctaT[c]], ctaP[c], false);
        draw_cta_poles(v, ctaP[c], ctaT[c], LINE, t.s - t.dir * (c * (CTA_CAR_L + CTA_CAR_GAP) + CTA_CAR_L / 2), t.dir);
        if (n < 128) items[n++] = {&g->cta.car[ctaT[c]], ctaP[c], length(ctaP[c].o - eye)};
    }
    // the player's freight train: each vehicle in the form its distance asks for, the locomotives with the trailing pole on the wire
    static Placement frP[FREIGHT_RUN_MAX_CARS]; static int frK[FREIGHT_RUN_MAX_CARS], frL[FREIGHT_RUN_MAX_CARS]; int frN = 0;
    if (g->freight) {
        freight_run_cars(g->freight - 1, &frN);
        for (int c = 0; c < frN; c++) {
            double mid; frP[c] = player_freight_car(rd, c, &frK[c], &frL[c], &mid);
            if (inside) continue;
            const double d = length(frP[c].o - eye); const int form = freight_form(d); const bool loco = frK[c] >= FR_LOCO_459;
            if (form <= FR_NEAR && freight_seen_into(frK[c])) draw(v, freight_inside(frK[c]), frP[c], false, DRAW_INDOOR | DRAW_SHADE);
            const Mesh& m = loco ? freight_mesh_working(frK[c], frL[c], form) : freight_mesh(frK[c], frL[c], form);
            draw(v, m, frP[c], false);
            if (loco) { V3 pb, pr; double behind; if (freight_pole(frK[c], pb, pr, behind)) draw(v, g->nsl.pole, pole_placement(LINE, frP[c], pb, pr, mid - t.dir * behind, t.dir, NSL_POLE_LEN), false); }
            if (form <= FR_NEAR && freight_seen_into(frK[c]) && n < 128) items[n++] = {&m, frP[c], d};      // (its glass, with the other glass by distance)
        }
    }
    const bool electro = !g->coachCars && !g->ctaCars && !g->freight;
    if (electro) for (int i = 0; i < TRAIN_TRUCKS; i++) draw(v, g->meshes.truck, train_truck_placement(t, rd, i), false);
    if (electro && !inside) for (int i = 1; i < TRAIN_TRUCKS - 1; i++) draw(v, g->meshes.gangway, train_truck_placement(t, rd, i), false);
    for (int i = 0; i < TRAIN_TRUCKS - 1 && electro; i++) {
        Placement p = train_body_placement(t, rd, i);
        if (inside) continue;                                        // from inside: the interior and the cab, in a pass of their own at the end
        draw(v, g->meshes.interior[i], p, false, DRAW_INDOOR | DRAW_SHADE);       // seen through the windows
        if (n < 126) items[n++] = {&g->meshes.interior[i], p, length(p.o - eye) + 0.05};
        const Mesh& bm = t.s - t.dir * TRAIN_LENGTH / 2 < third_rail_end() ? g->meshes.bodyDown[i] : g->meshes.body[i];    // poles go up where the wire begins
        draw(v, bm, p, false);
        if (n < 128) items[n++] = {&bm, p, length(p.o - eye)};   // glass sorts in front of ground decals
    }
    if (electro && !inside && t.s - t.dir * TRAIN_LENGTH / 2 >= third_rail_end()) draw_electro_poles(v, t, rd, LINE);
    SIM_DRAW_PART = 8;
    for (int k = 0; k < CTA_MAX_TRAINS; k++) {                       // the CTA's trains within sight
        int cars = cta_car_count(g->cta, k);
        if (!cars) continue;
        double away = length(cta_train_point(g->cta, rd, k) - eye);
        if (away > Q.trains) continue;
        for (int c = 0; c < cars; c++) { int type; Placement p = cta_car_placement(g->cta, rd, k, c, &type); draw(v, g->cta.inside[type], p, false, DRAW_INDOOR | DRAW_SHADE); draw(v, g->cta.car[type], p, false);
            // the trailing pole up where there is wire over the track (the Evanston line), both down on the third rail
            if (away < Q.ctaPoles) { double ms = 0; int md = 1; const int on = cta_car_route(g->cta, k, c, ms, md); draw_cta_poles(v, p, type, on, ms, md); } }
    }
    for (int k = 0; k < NSL_MAX_TRAINS; k++) {                       // other North Shore trains within sight
        int cars = nsl_car_count(g->nsl, k);
        const double far = cars ? awayN(k, g->nsl.trains[k].s) : 0;
        if (!cars || far > Q.trains) continue;
        for (int c = 0; c < cars; c++) {
            int type; Placement p = nsl_car_placement(g->nsl, k, c, &type); draw(v, g->nsl.inside[type], p, false, DRAW_INDOOR | DRAW_SHADE); draw(v, g->nsl.car[type], p, false);
            if (far < Q.trainPoles) draw_nsl_pole(v, p, type, nsl_car_mid(g->nsl.trains[k], c), g->nsl.trains[k].dir, g->nsl.trains[k].way);
        }
    }
    for (int k = 0; k < NSL_MAX_TRAINS; k++) {                       // the freight trains among them: each vehicle in the form its own distance asks for
        const int n = nsl_freight(g->nsl, k); if (!n) continue;
        const NslTrain& t = g->nsl.trains[k]; const double len = nsl_length(g->nsl, k);
        if (m_min(awayN(k, t.s), m_min(awayN(k, t.s - t.dir * len / 2), awayN(k, t.s - t.dir * len))) > Q.trains + 60) continue;
        for (int c = 0; c < n; c++) {
            int kind, livery; double mid; const Placement p = nsl_freight_car(g->nsl, k, c, &kind, &livery, &mid);
            const double d = length(p.o - eye); if (d > Q.trains) continue;
            const int form = freight_form(d); const bool loco = kind >= FR_LOCO_459;
            if (form <= FR_NEAR && freight_seen_into(kind)) draw(v, freight_inside(kind), p, false, DRAW_INDOOR | DRAW_SHADE);
            draw(v, loco ? freight_mesh_working(kind, livery, form) : freight_mesh(kind, livery, form), p, false);
            // its trailing pole up on the wire (on its hook where there is none)
            if (loco && d < Q.trainPoles) { V3 b, r; double behind; if (freight_pole(kind, b, r, behind)) draw(v, g->nsl.pole, pole_placement(t.way, p, b, r, mid - t.dir * behind, t.dir, NSL_POLE_LEN), false); }
        }
    }
    for (int k = 0; k < BRANCH_MAX_TRAINS; k++) {                    // North Shore trains on the Shore Line and the Mundelein branch
        int cars = branch_car_count(g->branches, k);
        if (!cars || length(branch_train_point(g->branches, k) - eye) > Q.trains) continue;
        for (int c = 0; c < cars; c++) { int type; Placement p = branch_car_placement(g->branches, k, c, &type); draw(v, g->nsl.inside[type], p, false, DRAW_INDOOR | DRAW_SHADE); draw(v, g->nsl.car[type], p, false); }
    }
    for (int k = 0; k < CNW_MAX_TRAINS; k++) {                       // the Chicago & North Western's freights (src/cnw.h): each vehicle in the form its own distance asks for
        const int n = cnw_cars(g->cnw, k); V3 fr, re;
        if (!n) { if (CRAKE_ANY[k]) cnw_rakes_free(k); continue; }
        if (!cnw_ends(g->cnw, k, &fr, &re) || m_min(length(fr - eye), length(re - eye)) > Q.trains + length(fr - re)) continue;
        const CnwTrain& ct = g->cnw.trains[k]; const double farFrom = 380 * freight_reach() + 60;
        for (int c = 0; c < n; c++) {
            int kind, livery, which; const Placement p = cnw_car(g->cnw, k, c, &kind, &livery, &which);
            // a whole rake of it far off, all of it on the map: one mesh, set on the line between its first and last vehicles
            if (which % CNW_RAKE == 0 && c + CNW_RAKE <= n && which + CNW_RAKE <= ct.n) {
                const Placement pl = cnw_car(g->cnw, k, c + CNW_RAKE - 1, nullptr, nullptr); const V3 mid = (p.o + pl.o) * 0.5; const double d = length(mid - eye);
                if (d > farFrom) {
                    if (d < Q.trains + 50) { const V3 fwd = normalize(p.o - pl.o); Placement rp; rp.o = mid; rp.x = normalize(cross(fwd, V3{0, 1, 0})); rp.y = cross(rp.x, fwd); rp.z = fwd * -1.0; draw(v, cnw_rake(k, which / CNW_RAKE), rp, false); }
                    c += CNW_RAKE - 1; continue;
                }
            }
            const double d = length(p.o - eye); if (d > Q.trains) continue;
            const int form = freight_form(d);
            if (form <= FR_NEAR && freight_seen_into(kind)) draw(v, freight_inside(kind), p, false, DRAW_INDOOR | DRAW_SHADE);
            draw(v, freight_mesh(kind, livery, form), p, false);
        }
    }
    if (FSTAND_LINE != LINE) freight_stand_line();
    {                                                                // freight cars standing in the yards and on the sidings
        auto one = [&](const StandCar& c) {
            const double away = length(c.p.o - eye); if (away > Q.trains) return;
            const int form = c.lod >= 0 ? c.lod : freight_form(away);
            if (freight_seen_into(c.kind) && form <= FR_NEAR) draw(v, freight_inside(c.kind), c.p, false, DRAW_INDOOR | DRAW_SHADE);      // a caboose and a locomotive's cab are seen into, and show a light after dark
            draw(v, freight_mesh(c.kind, c.livery, form), c.p, false);
        };
        for (int k = 0; k < NFGROUP; k++) {
            StandGroup& gr = FGROUP[k]; const double away = length(gr.mid - eye) - gr.rad;
            if (away > Q.trains) continue;
            if (away > 380 * freight_reach()) draw(v, freight_group_far(gr), Placement{gr.mid, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}}, false);
            else for (int i = 0; i < gr.n; i++) one(FCARS[gr.first + i]);
        }
        for (int i = NFIXED; i < NFCARS; i++) one(FCARS[i]);
    }
    for (int i = 0; i < NHARRISON_CARS; i++) {                       // cars standing in the Harrison Street yard: their lamps out
        Placement p; if (!yard_car(i, eye, Q.trains, p)) continue;
        draw(v, g->nsl.inside[HARRISON_CARS[i].type], p, false, DRAW_SHADE); draw(v, g->nsl.car[HARRISON_CARS[i].type], p, false);
    }
    for (int k = 0; k < NSL_MAX_TRAINS; k++) {                       // the other Electroliners, on their own schedules
        Train o = {}; if (g->alone || !nsl_electroliner(g->nsl, k, &o.s, &o.dir)) continue;
        const double far = awayN(k, o.s); if (far > Q.trains) continue; const RouteData& nrd = nsl_way(k);
        for (int i = 0; i < TRAIN_TRUCKS; i++) draw(v, g->meshes.truck, train_truck_placement(o, nrd, i), false);
        for (int i = 1; i < TRAIN_TRUCKS - 1; i++) draw(v, g->meshes.gangway, train_truck_placement(o, nrd, i), false);
        for (int i = 0; i < TRAIN_TRUCKS - 1; i++) {
            Placement p = train_body_placement(o, nrd, i);
            draw(v, g->meshes.interior[i], p, false, DRAW_INDOOR | DRAW_SHADE);
            draw(v, o.s - o.dir * TRAIN_LENGTH / 2 < third_rail_end() ? g->meshes.bodyDown[i] : g->meshes.body[i], p, false);
        }
        if (o.s - o.dir * TRAIN_LENGTH / 2 >= third_rail_end() && far < Q.trainPoles) draw_electro_poles(v, o, nrd, g->nsl.trains[k].way);
    }
    SIM_DRAW_PART = 9;
    // blended pass, far to near (ground decals are offset so they always draw before glass)
    for (int i = 1; i < n; i++) {
        Item it = items[i]; int j = i - 1;
        while (j >= 0 && items[j].d < it.d) { items[j + 1] = items[j]; j--; }
        items[j + 1] = it;
    }
    // (the sections' own come first: their ground's decals; then the glass, and the smoke among it by how near it comes: 60 m less, so that a building's own panes are never over its smoke)
    smoke_make(v);
    for (int i = 0; i < n; i++) { if (items[i].d < 1e4) smoke_draw(v, items[i].d + 60); draw(v, *items[i].m, items[i].p, true, items[i].flags); }
    smoke_draw(v, -1e9);
    { BeaconPart bp[BEACON_PARTS]; const int nb = lindbergh_beacon(g->skyPos, g->nsky, g->clock, g->light[13], g->night, eye, bp);      // the Lindbergh Beacon (src/michigan_towers.cpp)
      for (int k = 0; k < nb; k++) draw(v, *bp[k].m, Placement{bp[k].o, bp[k].x, bp[k].y, bp[k].z}, bp[k].blend, bp[k].flags); }
    SIM_DRAW_PART = 10;
    for (int k = 0; k < nsigGlow; k++) draw(v, g->blockLamp[sigAsp[k]], sigGlow[k], true, DRAW_GLOW | DRAW_FAR);       // the signals' glow
    for (int k = 0; k < NSL_MAX_TRAINS; k++) {                       // their glass, and after dark the headlight and markers
        int cars = nsl_car_count(g->nsl, k);
        const double far = cars ? awayN(k, g->nsl.trains[k].s) : 0;
        if (!cars || far > Q.trainGlow) continue;
        for (int c = 0; c < cars; c++) {
            int type; Placement p = nsl_car_placement(g->nsl, k, c, &type);
            if (far < Q.trainGlass) draw(v, g->nsl.car[type], p, true);
            if (c == 0) draw(v, g->nsl.glow[0], p, true, DRAW_GLOW | DRAW_FAR);
            if (c == cars - 1) draw(v, g->nsl.glow[1], p, true, DRAW_GLOW | DRAW_FAR);
        }
    }
    for (int k = 0; k < NSL_MAX_TRAINS; k++) {                       // the freights: the glass of the cab and the caboose, the headlight of the leading locomotive and the markers of a caboose at the rear
        const int n = nsl_freight(g->nsl, k); if (!n) continue;
        const NslTrain& t = g->nsl.trains[k]; const double len = nsl_length(g->nsl, k);
        if (m_min(awayN(k, t.s), awayN(k, t.s - t.dir * len)) > Q.trainGlow + 60) continue;
        for (int c = 0; c < n; c++) {
            int kind, livery; const Placement p = nsl_freight_car(g->nsl, k, c, &kind, &livery, nullptr);
            if (!freight_seen_into(kind)) continue;
            const double d = length(p.o - eye); const bool loco = kind >= FR_LOCO_459;
            if (d < Q.trainGlass) { const int form = freight_form(d); if (form <= FR_NEAR) draw(v, loco ? freight_mesh_working(kind, livery, form) : freight_mesh(kind, livery, form), p, true); }
            if (d < Q.trainGlow && (loco ? c == 0 : c == n - 1)) { const Mesh* gl = freight_glow(kind); if (gl) draw(v, *gl, p, true, DRAW_GLOW | DRAW_FAR); }
        }
    }
    for (int k = 0; k < BRANCH_MAX_TRAINS; k++) {
        int cars = branch_car_count(g->branches, k); double away = cars ? length(branch_train_point(g->branches, k) - eye) : 1e9;
        if (!cars || away > Q.trainGlow) continue;
        for (int c = 0; c < cars; c++) {
            int type; Placement p = branch_car_placement(g->branches, k, c, &type);
            if (away < Q.trainGlass) draw(v, g->nsl.car[type], p, true);
            if (c == 0) draw(v, g->nsl.glow[0], p, true, DRAW_GLOW | DRAW_FAR);
            if (c == cars - 1) draw(v, g->nsl.glow[1], p, true, DRAW_GLOW | DRAW_FAR);
        }
    }
    for (int k = 0; k < CNW_MAX_TRAINS; k++) {                       // the Chicago & North Western's: the glass of the cabs and of the way car, the leading unit's headlight, the way car's markers
        const int n = cnw_cars(g->cnw, k); if (!n) continue;
        const int total = g->cnw.trains[k].n;
        for (int c = 0; c < n; c++) {
            if (c == 3 && n > 4) c = n - 1;                          // (the locomotives are its first vehicles and the way car its last: the cars between have no glass)
            int kind, livery, which; const Placement p = cnw_car(g->cnw, k, c, &kind, &livery, &which);
            if (!freight_seen_into(kind)) continue;
            const double d = length(p.o - eye);
            if (d < Q.trainGlass) { const int form = freight_form(d); if (form <= FR_NEAR) draw(v, freight_mesh(kind, livery, form), p, true); }
            if (d < Q.trainGlow && (which == 0 || which == total - 1)) { const Mesh* gl = freight_glow(kind); if (gl) draw(v, *gl, p, true, DRAW_GLOW | DRAW_FAR); }
        }
    }
    for (int i = 0; i < NHARRISON_CARS; i++) { Placement p; if (yard_car(i, eye, Q.trainGlass, p)) draw(v, g->nsl.car[HARRISON_CARS[i].type], p, true); }
    for (int i = 0; i < NFCARS; i++) {                               // the window glass of a caboose and of a locomotive's cab
        const StandCar& c = FCARS[i]; const double away = length(c.p.o - eye);
        if (!freight_seen_into(c.kind) || away > Q.trainGlass) continue;
        const int form = c.lod >= 0 ? c.lod : freight_form(away);
        if (form <= FR_NEAR) draw(v, freight_mesh(c.kind, c.livery, form), c.p, true);
    }
    for (int k = 0; k < NSL_MAX_TRAINS; k++) {                       // the other Electroliners' glass, headlight and markers
        Train o = {}; if (g->alone || !nsl_electroliner(g->nsl, k, &o.s, &o.dir)) continue;
        const double far = awayN(k, o.s); if (far > Q.trainGlow) continue; const RouteData& nrd = nsl_way(k);
        if (far < Q.trainGlass) for (int i = 0; i < TRAIN_TRUCKS - 1; i++) draw(v, o.s - o.dir * TRAIN_LENGTH / 2 < third_rail_end() ? g->meshes.bodyDown[i] : g->meshes.body[i], train_body_placement(o, nrd, i), true);
        draw_run(v, g->meshes.headGlow, train_body_placement(o, nrd, 0), true, DRAW_GLOW | DRAW_FAR, 0, beams.electro[k] ? g->meshes.headHalo : g->meshes.headGlow.nBlend);      // (the lamp's glow, and the cone of its beam unless its headlight is a real light: the dynamic lights)
        draw(v, g->meshes.tailGlow, train_body_placement(o, nrd, TRAIN_TRUCKS - 2), true, DRAW_GLOW | DRAW_FAR);
    }
    for (int k = 0; k < CTA_MAX_TRAINS; k++) {                       // their glass, and after dark their marker lamps
        int cars = cta_car_count(g->cta, k);
        const double far = cars ? length(cta_train_point(g->cta, rd, k) - eye) : 0;
        if (!cars || far > Q.ctaGlow) continue;
        for (int c = 0; c < cars; c++) {
            int type; Placement p = cta_car_placement(g->cta, rd, k, c, &type);
            if (far <= Q.trainGlass) draw(v, g->cta.car[type], p, true);
            if (c == 0) draw(v, g->cta.glow[0], p, true, DRAW_GLOW | DRAW_FAR);
            if (c == cars - 1) draw(v, g->cta.glow[1], p, true, DRAW_GLOW | DRAW_FAR);
        }
    }
    for (int i = 0; i < nlamp; i++) draw(v, g->trafficLamp[lampK[i]], lampP[i], true, DRAW_GLOW | DRAW_FAR);
    for (int i = 0; i < traffic_count(*g->traffic); i++) {                        // a police car or fire engine with its lamp flashing
        if (!traffic_active(*g->traffic, i) || !vehicle_near(i, Q.trafficBeacon)) continue;
        const Mesh* bm = traffic_beacon(*g->traffic, i, g->clock);
        if (!bm) continue;
        V3 cf, pos = traffic_car(*g->traffic, sc, i, cf);
        if (length(pos - eye) > Q.trafficBeacon || !world_loaded_at(g->world, traffic_car_s(*g->traffic, i))) continue;
        // the glow is turned to the eye as it is drawn (gfx.h, halo); it is brought 1.3 m towards the eye (clear of the body's
        // side) so that the roof does not cut it (0.2.36)
        const V3 at = traffic_beacon_at(*g->traffic, i), lamp = pos + cross(cf, V3{0, 1, 0}) * at.x + V3{0, at.y, 0} - cf * at.z;
        V3 n = eye - lamp; const double dn = length(n);
        if (dn < 1.0) continue;
        n = n * (1.0 / dn);
        draw(v, *bm, Placement{lamp + n * m_min(1.3, dn * 0.5), {1, 0, 0}, {0, 1, 0}, {0, 0, 1}}, true, DRAW_GLOW | DRAW_FAR);
    }
    {                                                                            // (sim_ghosts keeps to her hours)
        V3 gat[12]; double gfade[12];
        const int ng = sim_ghosts(g->clock, eye, 900, gat, gfade, 12);
        for (int k = 0; k < ng; k++) {
            const double flick = 0.86 + 0.14 * m_sin(g->clock * 6.1 + k * 1.7) * m_sin(g->clock * 1.9 + k);
            const int lv = (int)m_clamp(gfade[k] * flick * 5 + 0.5, 0, 5);
            V3 n = eye - gat[k]; n.y = 0; const double dn = length(n);
            if (!lv || dn < 1.0) continue;
            n = n * (1.0 / dn);
            const V3 up = {0, 1, 0}, bx = normalize(cross(up, n)), base = gat[k] + V3{0, 0.12 + 0.05 * m_sin(g->clock * 0.8 + k * 2.0), 0};
            draw(v, g->ghostPool[lv - 1], Placement{gat[k], bx, up, n}, true, DRAW_GLOW | DRAW_FAR);
            draw(v, g->ghostHalo[lv - 1], Placement{base, bx, up, n}, true, DRAW_GLOW | DRAW_FAR);
            draw(v, g->ghost[lv - 1], Placement{base, cross(n, up), up, n * -1.0}, true, DRAW_GLOW | DRAW_FAR);
        }
    }
    if (!PICTURE) stop_areas_draw(v);                                                          // the stop areas (Settings)
    if (lampsOn) {                                                               // pools of lamplight, and the headlight's reach
        for (int i = 0; i < g->world.nsections; i++) {
            const Section& s = g->world.sections[i];
            // (lamplight on the ground and a lamp's halo fade out by 380 m from the eye, in both backends: a section's is
            // drawn while any of the box that holds it lies within that. It was drawn for every section within 2600 m
            // along the line, which at night was up to half a million triangles a frame that could not show.)
            if (world_lamplight_from(s, eye) < LAMPLIGHT_REACH) draw(v, s.lights, Placement{s.anchor, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}}, true, DRAW_GLOW);
            if (world_lamplight_from(s, eye, 1) < LAMPLIGHT_REACH) draw(v, s.lights2, Placement{s.anchor, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}}, true, DRAW_GLOW);
        }
        for (int i = 0; i < g->world.nfar; i++) for (const Mesh& m : g->world.far[i].lamps) if (m.id) draw(v, m, Placement{g->world.far[i].anchor, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}}, true, DRAW_GLOW);      // (the far city's streets that the free camera is near: let go before they are out of that reach)
        draw_parts(v, g->stationLights, route_frame(rd, 0).p, g->stationLightParts, true, DRAW_GLOW, LAMPLIGHT_REACH);
        for (int i = 0; i < traffic_count(*g->traffic); i++) {                    // vehicles on the move: headlamps, their beams, tail lamps
            if (!traffic_active(*g->traffic, i) || !vehicle_near(i, Q.trafficGlow)) continue;
            V3 cf, pos = traffic_car(*g->traffic, sc, i, cf);
            if (length(pos - eye) > Q.trafficGlow || !world_loaded_at(g->world, traffic_car_s(*g->traffic, i))) continue;
            V3 right = cross(cf, V3{0, 1, 0});
            draw(v, traffic_glow(*g->traffic, i), Placement{pos, right, {0, 1, 0}, cf * -1.0}, true, DRAW_GLOW | DRAW_FAR);
            Placement tp; if (traffic_trailer(*g->traffic, i, pos, cf, false, tp)) draw(v, traffic_trailer_mesh(*g->traffic, true), tp, true, DRAW_GLOW | DRAW_FAR);      // a semi's tail lamps go with its trailer
        }
        if (!beams.self) { Frame f = track_ahead(1.0); draw(v, g->headBeam, Placement{f.p, f.r, f.u, f.t * -1.0}, true, DRAW_GLOW); }
    }
    // the headlight and the red markers on the rear burn day and night, as on the other trains
    if (g->freight) {
        if (!inside && frN) { const Mesh* gl = freight_glow(frK[0]); if (gl) draw(v, *gl, frP[0], true, DRAW_GLOW | DRAW_FAR); }
        if (frN && frK[frN - 1] == FR_CABOOSE) { const Mesh* gl = freight_glow(FR_CABOOSE); if (gl) draw(v, *gl, frP[frN - 1], true, DRAW_GLOW | DRAW_FAR); }
    } else if (g->ctaCars) {
        if (!inside) draw(v, g->cta.glow[0], ctaP[0], true, DRAW_GLOW | DRAW_FAR);
        draw(v, g->cta.glow[1], ctaP[g->ctaCars - 1], true, DRAW_GLOW | DRAW_FAR);
    } else if (g->coachCars) {
        if (!inside) draw(v, g->nsl.glow[0], coachP[0], true, DRAW_GLOW | DRAW_FAR);
        draw(v, g->nsl.glow[1], coachP[g->coachCars - 1], true, DRAW_GLOW | DRAW_FAR);
    } else {
        if (!inside) draw_run(v, g->meshes.headGlow, train_body_placement(t, rd, 0), true, DRAW_GLOW | DRAW_FAR, 0, beams.self ? g->meshes.headHalo : g->meshes.headGlow.nBlend);      // (likewise)
        draw(v, g->meshes.tailGlow, train_body_placement(t, rd, TRAIN_TRUCKS - 2), true, DRAW_GLOW | DRAW_FAR);
    }
    SIM_DRAW_PART = 11;
    if (inside) {
        // Seen from inside, the car itself is centimetres away and the country miles: one depth
        // range cannot serve both (distant windows flicker against their walls). So the world is
        // drawn first with its near plane out past the car, and the car's interior over it with
        // a range of its own. Whatever is outside shows through the window openings.
        float envCar[ENV_FLOATS];
        memcpy(envCar, env, sizeof(env));
        const bool cabByLamp = g->cabLight && lampsOn && g->light[4] + 0.5f * g->light[1] < 0.52f;      // (the lamplight indoors: 0.52 of green, both backends)
        const int dialF = g->gaugeLight || g->cabLight ? DRAW_INDOOR | DRAW_DIM : DRAW_DIM;      // (the gauges by their own lamps, GAGE LT., or by the cab's)
        auto fan_placement = [&](const Placement& p) {      // the fan's blades: about its shaft, so far round
            V3 c, r, u, n; train_cab_fan(c, r, u, n); const double ca = m_cos(g->fanTurn), sa = m_sin(g->fanTurn);
            auto W = [&](V3 q) { return p.x * q.x + p.y * q.y + p.z * q.z; };
            return Placement{p.o + W(c), W(r * ca + u * sa), W(u * ca - r * sa), W(n)};
        };
        const double nearC = 0.10, farC = 300;
        envCar[10] = (float)((farC + nearC) / (nearC - farC)); envCar[14] = (float)(2 * farC * nearC / (nearC - farC));
        gfx_layer(envCar);
        // (a freight: the whole train over the world, the cab or the cupola the eye is in and whatever of the train shows from it)
        // (the leading vehicle of each train: its motorman's end by the cab light, "The cab light" above)
        for (int c = 0; c < frN; c++) {
            const int form = freight_form(length(frP[c].o - eye)); const bool loco = frK[c] >= FR_LOCO_459;
            if (form <= FR_NEAR && freight_seen_into(frK[c])) { if (c == 0 && loco && frK[c] <= FR_LOCO_PUP) draw_lead(v, lead_loco(frK[c]), frP[c], false); else draw(v, freight_inside(frK[c]), frP[c], false, DRAW_INDOOR | DRAW_DIM); }
            draw(v, loco ? freight_mesh_working(frK[c], frL[c], form) : freight_mesh(frK[c], frL[c], form), frP[c], false, DRAW_DIM);
        }
        for (int c = frN - 1; c >= 0; c--) {
            const int form = freight_form(length(frP[c].o - eye)); const bool loco = frK[c] >= FR_LOCO_459;
            if (form <= FR_NEAR && freight_seen_into(frK[c])) draw(v, loco ? freight_mesh_working(frK[c], frL[c], form) : freight_mesh(frK[c], frL[c], form), frP[c], true, DRAW_DIM);
        }
        for (int c = 0; c < g->coachCars; c++) { if (c) draw(v, g->nsl.inside[coachT[c]], coachP[c], false, DRAW_INDOOR | DRAW_DIM); else draw_lead(v, lead_coach(coachT[c]), coachP[c], false); draw(v, g->nsl.car[coachT[c]], coachP[c], false, DRAW_DIM); }
        for (int c = g->coachCars - 1; c >= 0; c--) { if (c) draw(v, g->nsl.inside[coachT[c]], coachP[c], true, DRAW_INDOOR | DRAW_DIM); else draw_lead(v, lead_coach(coachT[c]), coachP[c], true); draw(v, g->nsl.car[coachT[c]], coachP[c], true, DRAW_DIM); }
        for (int c = 0; c < g->ctaCars; c++) { if (c) draw(v, g->cta.inside[ctaT[c]], ctaP[c], false, DRAW_INDOOR | DRAW_DIM); else draw_lead(v, lead_cta(ctaT[c]), ctaP[c], false); draw(v, g->cta.car[ctaT[c]], ctaP[c], false, DRAW_DIM); }
        for (int c = g->ctaCars - 1; c >= 0; c--) { if (c) draw(v, g->cta.inside[ctaT[c]], ctaP[c], true, DRAW_INDOOR | DRAW_DIM); else draw_lead(v, lead_cta(ctaT[c]), ctaP[c], true); draw(v, g->cta.car[ctaT[c]], ctaP[c], true, DRAW_DIM); }
        for (int i = 0; i < TRAIN_TRUCKS - 1 && !g->coachCars && !g->ctaCars && !g->freight; i++) {
            Placement p = train_body_placement(t, rd, i);
            draw(v, i == 0 ? g->meshes.interiorIn : g->meshes.interior[i], p, false, DRAW_INDOOR | DRAW_DIM);
            // (the cab: dark after dark until its light is switched on, then lit by it; the knob of the switch as it stands, and the lamp burning once lamps burn: by day the switch's place is all that shows of it)
            // (cabByLamp: its lamp is what lights it, once the daylight in it is less than the lamp's: the cab as the lamp lights it is drawn then)
            if (i == 0) { const int on = g->cabLight ? 1 : 0, cabF = on ? DRAW_INDOOR | DRAW_DIM : DRAW_DIM; draw(v, cabByLamp ? g->meshes.cabLit : g->meshes.cab, p, false, cabF); draw(v, g->meshes.cabKnob[on], p, false, cabF); draw(v, g->meshes.cabLamp[on && lampsOn ? 1 : 0], p, false, cabF); draw(v, g->meshes.dials, p, false, dialF);       // the dials are lit after dark while their own lamps are switched on (or the cab's is)
                // (the other working controls as they stand: the gauge light's knob, the SIGNAL button, the fan's toggle; and the fan's blades, turned about its shaft)
                draw(v, g->meshes.gageKnob[g->gaugeLight ? 1 : 0], p, false, cabF); draw(v, g->meshes.signalBtn[g->buzzer ? 1 : 0], p, false, cabF); draw(v, g->meshes.fanTog[g->fan ? 1 : 0], p, false, cabF);
                {   // the controller's arm and the brake valve's handle, turned to where they stand or where the hand has them (handle_turn)
                    auto W = [&](V3 q) { return p.x * q.x + p.y * q.y + p.z * q.z; };
                    for (int k = 0; k < 2; k++) { V3 c, r, u, n, grip; train_cab_handle(k, c, r, u, n, grip); const double a = handle_turn(k, handle_share(k)), cs = m_cos(a), sn = m_sin(a);
                        const Placement hp = {p.o + W(c), W(r * cs + u * sn), W(u * cs - r * sn), W(n)}; draw(v, k ? g->meshes.brakeArm : g->meshes.ctlArm, hp, false, cabF); }
                }
                if (g->fanSpin < 0.55) draw(v, g->meshes.fanBlades, fan_placement(p), false, cabF); }
            if (i == 0) {      // the gauges' hands: amperes by the power taken, miles an hour, the air
                CabHand hand[8]; const int nh = gauge_hands(hand);
                for (int k = 0; k < nh; k++) {
                    const CabHand& h = hand[k];
                    V3 c, r, u; double rad; if (!train_cab_gauge(h.gauge, c, r, u, rad)) continue;
                    V3 n = cross(r, u), d = u * m_cos(h.a) + r * m_sin(h.a), s2 = r * m_cos(h.a) - u * m_sin(h.a);
                    auto W = [&](V3 q) { return p.x * q.x + p.y * q.y + p.z * q.z; };
                    Placement np = {p.o + W(c + n * h.lift), W(s2) * rad, W(d) * rad, W(n) * rad};
                    draw(v, g->meshes.needle[h.mesh], np, false, dialF);
                }
            }
        }
        for (int i = TRAIN_TRUCKS - 2; i >= 0 && !g->coachCars && !g->ctaCars && !g->freight; i--) {
            Placement p = train_body_placement(t, rd, i);
            draw(v, i == 0 ? g->meshes.interiorIn : g->meshes.interior[i], p, true, DRAW_INDOOR | DRAW_DIM);
            if (i == 0) { draw(v, cabByLamp ? g->meshes.cabLit : g->meshes.cab, p, true, g->cabLight ? DRAW_INDOOR | DRAW_DIM : DRAW_DIM); draw(v, g->meshes.dials, p, true, dialF);       // (the dials' glasses)
                if (g->fanSpin >= 0.2) draw(v, g->meshes.fanBlur, fan_placement(p), true, g->cabLight ? DRAW_INDOOR | DRAW_DIM : DRAW_DIM); }      // (the fan at speed)
        }
    }
    if (g->placards) {           // names in the picture (Settings): drawn last and over everything, the cab too; only the page's panels lie over them
        pl_gather(rd, *g->world.scene);
        const double tanH = 1 / fl, tanW = tanH * w / h, alpha = 0.016 * fovy;
        struct Pick { int i; double d; } pk[36]; int npk = 0;
        for (int pass = 0; pass < PL_KINDS; pass++) {
            if (!(g->placards & (1 << pass))) continue;
            // nearest first: the stations, then the landmarks, twelve of them together as before; then up to eight parks,
            // eight waters and eight switch towers. (At most two stations, three landmarks and two of each other kind
            // are shown, below.)
            const int first = pass <= PL_LANDMARK ? 0 : npk, room = pass <= PL_LANDMARK ? 12 : first + 8;
            for (int i = 0; i < plN; i++) {
                const PlName& p = plNames[i];
                if (p.kind != pass) continue;
                const double d = length(p.at - eye);
                // (too near and a board is left out: a landmark's within 60 m, where the building fills the picture and its
                // board would stand over the eye; a switch tower is a small thing beside the track, passed at a few
                // metres, and keeps its name until it is 10 m off: at 60 it went while the tower was still well ahead)
                if (d > p.reach || d < (p.kind == PL_TOWER ? 10 : p.landmark ? 60 : 8)) continue;
                int at = npk; while (at > first && pk[at - 1].d > d && plNames[pk[at - 1].i].kind == pass) at--;
                if (npk < room) { for (int k = npk; k > at; k--) pk[k] = pk[k - 1]; pk[at] = Pick{i, d}; npk++; }
                else if (at < room) { for (int k = room - 1; k > at; k--) pk[k] = pk[k - 1]; pk[at] = Pick{i, d}; }
            }
        }
        double rx0[12], rx1[12], ry0[12], ry1[12]; int nrect = 0, shown[PL_KINDS] = {0, 0, 0, 0, 0};
        static const int PL_MOST[PL_KINDS] = {2, 3, 2, 2, 2};
        // (The stations' boards and the switch towers' are placed first and the others round them: a tower's name went
        // for a moment whenever a landmark's, a park's or a water's board came to stand over it in the picture, since the
        // later of two that overlap is left out, and the towers were last.)
        for (int phase = 0; phase < 2; phase++)
        for (int k = 0; k < npk; k++) {
            const PlName& p = plNames[pk[k].i];
            if ((p.kind == PL_STATION || p.kind == PL_TOWER) != (phase == 0)) continue;
            if (shown[p.kind] >= PL_MOST[p.kind]) continue;
            // a station's board hangs over the middle of its track, its foot 6.4 m over the rail, clear of the platforms'
            // roofs and above the signals; a landmark's line stands on its roof. Either is brought towards the eye along
            // the line it is seen on, so that it is drawn where it is seen but smaller and nearer: a station's to no more
            // than 80 m off (grown to its picture size where it stands it would reach into the buildings by the track), a
            // landmark's a third of the way (so that its neighbours do not cut the board)
            V3 o = p.landmark ? p.at : p.at + V3{0, 6.4, 0};
            if (p.landmark) o = o + (eye - o) * m_min(0.33, 300 / m_max(pk[k].d, 1.0));
            else if (length(o - eye) > 80) o = eye + (o - eye) * (80 / length(o - eye));
            V3 dir = o - eye; const double dz = dot(dir, v.b * -1.0);
            if (dz < 4) continue;
            const double tx = dot(dir, v.r) / dz, S = m_max(1.0, dz * alpha / PL_LETTER);
            double ty = dot(dir, v.u) / dz;
            const double W = (pl_text_w(p.text) + 2 * PL_PAD) * S / dz, H = (PL_LETTER + 2 * PL_PAD) * S / dz, y0 = (p.landmark ? PL_LEAD : 0) * S / dz;
            // a switch tower's board stands over a low roof close beside the track: near to, it rose out of the top of
            // the picture while the tower was still in it. It is held down inside the picture instead (it then lies
            // over the tower's own roof, which is what it names)
            if (p.kind == PL_TOWER && ty + y0 + H > 0.94 * tanH && ty < tanH) { const double down = ty + y0 + H - 0.94 * tanH; ty -= down; o = o - v.u * (down * dz); }
            if (tx + W / 2 < -tanW || tx - W / 2 > tanW || ty + y0 + H < -tanH || ty > tanH) continue;
            bool over = false;
            for (int q = 0; q < nrect; q++) if (tx - W / 2 < rx1[q] && tx + W / 2 > rx0[q] && ty + y0 < ry1[q] && ty + y0 + H > ry0[q]) over = true;
            if (over) continue;
            rx0[nrect] = tx - W / 2 - 0.01; rx1[nrect] = tx + W / 2 + 0.01; ry0[nrect] = ty + y0 - 0.01; ry1[nrect] = ty + y0 + H + 0.01; nrect++;
            shown[p.kind]++;
            const double f = m_clamp((p.reach - pk[k].d) / (0.22 * p.reach), 0, 1);
            const int lv = (int)m_clamp(f * 4 + 0.999, 0, 4);
            if (!lv) continue;
            // square to the camera: in the plane of the picture, upright in it, wherever it stands in the picture
            draw(v, pl_get(pk[k].i, lv, g->clock), Placement{o, v.r * S, v.u * S, v.b * S}, true, DRAW_GLOW | DRAW_FAR | DRAW_TOP);
        }
    }
    // The gauge HUD (Settings; the owner, 29 December 2026: "gauge HUD mode for electroliner. render head-on shot of gauges at
    // top of screen as HUD. default to off"). The Electroliner's gauge board as it stands in the cab at this moment (its plate
    // and bezels, the dials lit as they are there, the hands where they point), seen square-on along the board's own normal and
    // drawn over everything in a layer of its own, GAUGE_HUD_SHARE of the picture's height, under its top edge in the middle.
    // Flat-on, with no perspective to be seen (the owner, the same day: "absolutely straight on to the gauges and their front
    // panel", "orthographic that's even better"): the eye stands GAUGE_HUD_FROM = 60 m off, from where the bezels' and the dials'
    // depth shifts nothing by more than 0.04 mm at the board's edge, a fiftieth of a pixel. (At 3 m, as first made, 0.8 mm.)
    if (gauge_hud_wanted() && !GAUGE_HUD_SHUT && !PICTURE && g->meshes.gaugeBoard.id) {
        // The board is the HUD's own (train.h, train_hud_gauge: a square plate, the four gauges of one size on an even square),
        // stood as the cab's board stands, so that the light falls on it as it does there.
        const double GAUGE_HUD_FROM = 60.0, GAUGE_HUD_TOP = 0.012, hh = TRAIN_HUD_HALF;
        const Placement car = train_body_placement(t, rd, 0);
        auto W = [&](V3 q) { return car.x * q.x + car.y * q.y + car.z * q.z; };
        V3 c, r, u, n; train_cab_board(c, r, u, n);
        const Placement p = {car.o + W(c), W(r), W(u), W(n)};      // the board's own frame in the world
        View hv; hv.r = p.x; hv.u = p.y; hv.b = p.z; hv.eye = p.o + hv.b * GAUGE_HUD_FROM; hv.tanW = hv.tanH = 4; hv.nearZ = 0.1; hv.farZ = 200;
        float envHud[ENV_FLOATS]; memcpy(envHud, env, sizeof(env));
        const double f5 = GAUGE_HUD_SHARE * GAUGE_HUD_FROM / hh, nearH = GAUGE_HUD_FROM * 0.9, farH = GAUGE_HUD_FROM * 1.1;      // (wide of the board by a tenth of the way each side: the software renderer keeps a hundredth clear of its near plane)
        envHud[5] = (float)f5; envHud[0] = (float)(f5 * h / w);
        envHud[8] = GAUGE_HUD_LEFT > 0 ? (float)(1 - (2 * GAUGE_HUD_LEFT + GAUGE_HUD_SHARE) * h / w) : 0; envHud[9] = (float)-(1 - GAUGE_HUD_SHARE - 2 * GAUGE_HUD_TOP);      // (the board's middle that far to the left of the picture's, and above it)
        envHud[10] = (float)((farH + nearH) / (nearH - farH)); envHud[14] = (float)(2 * farH * nearH / (nearH - farH));
        gfx_layer(envHud);
        // Its light is its own and always the same, day and night, whatever the cab's lamp and the gauges' lamps do (the owner, 29 December 2026: "gauge hud should
        // always have a basic illumination not be lit by the interior of the electroliner or the cab light"): every part is drawn in its own colours, unlit (DRAW_GLOW).
        const int cabF = DRAW_GLOW, dialF = DRAW_GLOW;
        draw(hv, g->meshes.gaugeBoard, p, false, cabF); draw(hv, g->meshes.hudDials, p, false, dialF);
        CabHand hand[8]; const int nh = gauge_hands(hand);
        for (int k = 0; k < nh; k++) {
            const double a = hand[k].a; const V3 piv = train_hud_gauge(hand[k].gauge);
            draw(hv, g->meshes.hudNeedle[hand[k].mesh], Placement{p.o + p.x * piv.x + p.y * piv.y + p.z * (piv.z + hand[k].lift), p.x * m_cos(a) - p.y * m_sin(a), p.y * m_cos(a) + p.x * m_sin(a), p.z}, false, dialF);
        }
        draw(hv, g->meshes.hudDials, p, true, dialF);       // (the dials' glasses)
    }
    gfx_end();
}

void sim_picture(int w, int h) { PICTURE = true; sim_draw(w, h); PICTURE = false; }
void sim_frame(double dt, int w, int h) {
    if (dt > 0.1) dt = 0.1;
    g->frameDt = dt;
    sim_step(dt);
    sim_draw(w, h);
}
const float* sim_hud() { return g->hud; }
const float* sim_sound() { return g->snd; }
