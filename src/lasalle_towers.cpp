// The Chicago Board of Trade Building (1930), the Chicago Temple Building (1924) and the LaSalle-Wacker Building (1930) in the
// Loop, as they stood in June 1950 (MODEL_BOARD_OF_TRADE, MODEL_CHICAGO_TEMPLE, MODEL_LASALLE_WACKER).
//  - The Chicago Board of Trade Building (Holabird & Root, 1929-30), 141 W. Jackson Boulevard at the foot of LaSalle Street:
//    "a nine-story base that support a rear tower and twin projecting wings ... This creates a deep setback above the base of the
//    north facade" (the Commission on Chicago Landmarks' report, 2004); the wings rise 13 storeys above the base, the tower 36,
//    44 storeys and 605 ft to the top of John Storrs's aluminium Ceres (31 ft) on the pyramidal roof. Red granite on the ground
//    storey, gray Indiana (Bedford) limestone over it, dark terra cotta in many spandrels; on the base's front the tall windows
//    of the six-storey trading room, CHICAGO BOARD OF TRADE over them between two bull's heads, the clock (13 ft) between Alvin
//    Meyer's hooded figures with the eagle over it; hooded figures again at the tower's top corners (the National Register's
//    nomination, 1977; the landmark report; Wikipedia). The plan from OpenStreetMap's outline (way 28951633, the 1930 building's
//    part, 52.5 by 57.2 m; the annexes of 1980 and 1997 behind and east of it did not exist) and its building parts (ways
//    685519267, 685519270, 1425860168), checked against an orthophotograph (Esri World Imagery) and photographs of 1930 to 2016.
//  - The Chicago Temple Building (Holabird & Roche, 1922-24), 77 W. Washington Street at the south-east corner of Clark Street,
//    the First Methodist Episcopal Church's: a 21-storey office block of limestone in a Gothic dress, the church's sanctuary on
//    the ground floor, and on the block's north end a tower, an octagonal lantern and a spire, the cross on it 568 ft over the
//    sidewalk. The parsonage in the tower was finished in January 1950; the Sky Chapel (1952) was not yet built. The cross was lit
//    from 7 December 1925; the Turner Memorial Chimes (1935) rang from the tower (the church's own timeline); "Its spire,
//    floodlighted at night, is an impressive sight. The chimes are heard throughout the downtown area." (the church's card of
//    about 1951). OpenStreetMap's outline (way 137060374, 25.3 by 56.0 m), postcards of the 1930s-40s, photographs of 2006-2018.
//  - The LaSalle-Wacker Building (Holabird & Root with Andrew Rebori, 1930), 221 N. LaSalle Street at the south-east corner of
//    Wacker Drive: 41 storeys, 512 ft; "H-shaped with two deep interior window wells", "a slender upper tower" between "two lower
//    shoulders", carved black panels between the window bands, a lighted beacon on the roof first lit the day after the Palmolive
//    Building's (WBEZ, 2026); limestone and granite (Wikipedia); its beacon "could be seen from as far as 200 miles". A mast on
//    its top in 1950 (the Archie family's photograph). OpenStreetMap's outline (way 124873924, 42.2 by 45.1 m), the orthophotograph,
//    photographs of 1950 and 2016.
// Night: the offices' windows light one by one, the shops and lobbies at dusk. The tops lit by the rule the skyline's towers
// follow (floodlit if the research says it ever was; 1950 itself not always verified): the Board of Trade's setbacks and Ceres,
// the Temple's lantern and spire and its cross, the LaSalle-Wacker's tower and beacon. docs/DATA.md says what is ESTIMATED and
// what is ASSUMED.
#include "skyline.h"
#include "lettering.h"

namespace {
const V3 UP = {0, 1, 0};
V3 C, E, S;                     // the frame: the plan's centre on its ground; east and south along the street grid
double FY = -3;                 // the footings' depth (below the ground at the centre)
bool CLOSE = true;              // close to: every storey's windows, the street fronts, the ornament; far off: the masses
int SEED = 1;
V3 P(double u, double v, double y) { return C + E * u + S * v + UP * y; }
V3 H(double du, double dv) { return E * du + S * dv; }
Col K(double r, double g, double b) { return rgb(r, g, b); }
Col A(Col c, double a) { c.a = (u8)(m_clamp(a, 0, 1) * 255 + 0.5); return c; }      // a lamp's threshold (gfx.h)

// ---- floodlighting ----
// Floodlit after dark: the faces in the bands of height given (LZ) are surfaces a lamp lights (a normal of length 2, gfx.h) that
// come on once it is properly dark (a lamp's threshold of 150, as the skyline's floodlit tops: src/skyline.cpp); the windows in
// them keep their own lamps.
// A band's third figure, when given, is how bright its top is against its foot: the light of floodlights at the foot of a tall
// wall thrown all the way up it, fading as it goes (the LaSalle-Wacker's shaft); without it the light fades only a little.
double LZ[12][3]; int NLZ = 0;
void lit_clear() { NLZ = 0; }
void lit_band(double y0, double y1, double to = -1) { if (NLZ < 12) { LZ[NLZ][0] = y0; LZ[NLZ][1] = y1; LZ[NLZ][2] = to; NLZ++; } }
bool lit_at(double y) { for (int i = 0; i < NLZ; i++) if (y > LZ[i][0] && y < LZ[i][1]) return true; return false; }
Col FL(Col c) { c.a = 150; return c; }
// the floodlights stand at the foot of each band and throw their light up the wall: brightest just over them, fading upward
double fade(double y) {
    for (int i = 0; i < NLZ; i++) if (y >= LZ[i][0] - 1e-6 && y <= LZ[i][1] + 1e-6) {
        if (LZ[i][2] >= 0) return 1.0 - (1.0 - LZ[i][2]) * m_clamp((y - LZ[i][0]) / (LZ[i][1] - LZ[i][0]), 0, 1);
        return 1.0 - 0.12 * m_clamp((y - LZ[i][0]) / 15.0, 0, 1);
    }
    return 1.0;
}
// a colour as floodlight shows it at height y. Where a band's light fades far, no face is let go so dark that the page would
// take it for a lamp-lit room's (the floodlight rule wants its brightest channel at 0.25 or more: web/electroliner.js; 0.30
// leaves room for a face's own shading, down to 0.86)
bool far_band(double y) { for (int i = 0; i < NLZ; i++) if (y >= LZ[i][0] - 1e-6 && y <= LZ[i][1] + 1e-6) return LZ[i][2] >= 0; return false; }
Col litc(Col c, double y) {
    double f = fade(y);
    if (far_band(y)) { const int mx = c.r > c.g ? (c.r > c.b ? c.r : c.b) : (c.g > c.b ? c.g : c.b); if (mx > 0) f = m_min(1.0, m_max(f, 0.30 * 255.0 / mx)); }
    return FL(scale(c, f));
}

// a flat face, its normal from its diagonals, turned to look along `want`; nl 2: a surface a lamp lights (gfx.h)
void face(MeshBuilder& mb, V3 a, V3 b, V3 c, V3 d, Col col, V3 want, double nl = 1) {
    V3 n = cross(c - a, d - b);
    if (dot(n, want) < 0) { V3 t = a; a = d; d = t; t = b; b = c; c = t; n = n * -1.0; }
    n = normalize(n) * nl;
    u32 i = mb.vert(a, n, col); mb.vert(b, n, col); mb.vert(c, n, col); mb.vert(d, n, col);
    mb.tri(i, i + 1, i + 2); mb.tri(i, i + 2, i + 3);
}
void tri(MeshBuilder& mb, V3 a, V3 b, V3 c, Col col, V3 want, double nl = 1) {
    V3 n = cross(b - a, c - a);
    if (dot(n, want) < 0) { V3 t = b; b = c; c = t; n = n * -1.0; }
    n = normalize(n) * nl;
    mb.tri(mb.vert(a, n, col), mb.vert(b, n, col), mb.vert(c, n, col));
}
// a colour as the band its height lies in shows it: floodlit there (fading upward from the lamps), plain elsewhere
Col zc(Col c, double y, double& nl) { if (lit_at(y)) { nl = 2; return litc(c, y); } nl = 1; return c; }
// a flat face with a colour to each corner (a floodlit wall's light fading up it)
void face4(MeshBuilder& mb, V3 a, V3 b, V3 c, V3 d, Col ca, Col cb, Col cc, Col cd, V3 want, double nl) {
    V3 n = cross(c - a, d - b);
    if (dot(n, want) < 0) { V3 t = a; a = d; d = t; t = b; b = c; c = t; Col u = ca; ca = cd; cd = u; u = cb; cb = cc; cc = u; n = n * -1.0; }
    n = normalize(n) * nl;
    u32 i = mb.vert(a, n, ca); mb.vert(b, n, cb); mb.vert(c, n, cc); mb.vert(d, n, cd);
    mb.tri(i, i + 1, i + 2); mb.tri(i, i + 2, i + 3);
}
// a box in the frame, u0..u1 by v0..v1, y0 to y1: its four sides and its top
void box(MeshBuilder& mb, double u0, double u1, double v0, double v1, double y0, double y1, Col c, Col top, double nl = 1) {
    face(mb, P(u0, v0, y0), P(u1, v0, y0), P(u1, v0, y1), P(u0, v0, y1), scale(c, 0.97), S * -1.0, nl);
    face(mb, P(u0, v1, y0), P(u1, v1, y0), P(u1, v1, y1), P(u0, v1, y1), scale(c, 0.93), S, nl);
    face(mb, P(u0, v0, y0), P(u0, v1, y0), P(u0, v1, y1), P(u0, v0, y1), scale(c, 0.90), E * -1.0, nl);
    face(mb, P(u1, v0, y0), P(u1, v1, y0), P(u1, v1, y1), P(u1, v0, y1), c, E, nl);
    face(mb, P(u0, v0, y1), P(u1, v0, y1), P(u1, v1, y1), P(u0, v1, y1), top, UP, nl);
}
// a box whose sides are cut into the floodlit bands (each band its own faces)
void zbox(MeshBuilder& mb, double u0, double u1, double v0, double v1, double y0, double y1, Col c, Col top) {
    double cuts[32]; int nc = 0; cuts[nc++] = y0;
    for (int i = 0; i < NLZ; i++) for (int k = 0; k < 2; k++) if (LZ[i][k] > y0 + 1e-6 && LZ[i][k] < y1 - 1e-6 && nc < 30) cuts[nc++] = LZ[i][k];
    cuts[nc++] = y1;
    for (int i = 1; i < nc; i++) for (int j = i; j > 0 && cuts[j] < cuts[j - 1]; j--) { const double t = cuts[j]; cuts[j] = cuts[j - 1]; cuts[j - 1] = t; }
    for (int i = 0; i + 1 < nc; i++) {
        double nl; const Col cc = zc(c, (cuts[i] + cuts[i + 1]) / 2, nl);
        const double a = cuts[i], b = cuts[i + 1];
        face(mb, P(u0, v0, a), P(u1, v0, a), P(u1, v0, b), P(u0, v0, b), scale(cc, 0.97), S * -1.0, nl);
        face(mb, P(u0, v1, a), P(u1, v1, a), P(u1, v1, b), P(u0, v1, b), scale(cc, 0.93), S, nl);
        face(mb, P(u0, v0, a), P(u0, v1, a), P(u0, v1, b), P(u0, v0, b), scale(cc, 0.90), E * -1.0, nl);
        face(mb, P(u1, v0, a), P(u1, v1, a), P(u1, v1, b), P(u1, v0, b), cc, E, nl);
    }
    double nl; const Col tc = zc(top, y1 - 0.01, nl);
    face(mb, P(u0, v0, y1), P(u1, v0, y1), P(u1, v1, y1), P(u0, v1, y1), tc, UP, nl);
}
// a quad lying level, corners in the plan
void flat(MeshBuilder& mb, double u0, double v0, double u1, double v1, double y, Col c) {
    face(mb, P(u0, v0, y), P(u1, v0, y), P(u1, v1, y), P(u0, v1, y), c, UP);
}

// ---- walls ----
// A wall's plane: its foot at s = 0 on the ground of the frame, running along t, facing n (out of the building).
struct Wall {
    V3 o, t, n; double len;
    V3 W(double s, double y, double d = 0) const { return o + t * s + UP * y + n * d; }
};
// the wall from (u0, v0) to (u1, v1), facing `out` (a direction in the plan)
Wall wall_out(double u0, double v0, double u1, double v1, double ou, double ov) {
    double du = u1 - u0, dv = v1 - v0, l = m_sqrt(du * du + dv * dv);
    V3 t = H(du / l, dv / l), n = H(dv / l, -du / l);
    if (dot(n, H(ou, ov)) < 0) n = n * -1.0;
    return Wall{P(u0, v0, 0), t, n, l};
}
// a rectangle in the wall's plane, d out of it
void rect(MeshBuilder& mb, const Wall& w, double s0, double s1, double y0, double y1, double d, Col c, double nl = 1) {
    face(mb, w.W(s0, y0, d), w.W(s1, y0, d), w.W(s1, y1, d), w.W(s0, y1, d), c, w.n, nl);
}
// the same, cut into the floodlit bands
void zrect(MeshBuilder& mb, const Wall& w, double s0, double s1, double y0, double y1, double d, Col c) {
    double cuts[32]; int nc = 0; cuts[nc++] = y0;
    for (int i = 0; i < NLZ; i++) for (int k = 0; k < 2; k++) if (LZ[i][k] > y0 + 1e-6 && LZ[i][k] < y1 - 1e-6 && nc < 30) cuts[nc++] = LZ[i][k];
    cuts[nc++] = y1;
    for (int i = 1; i < nc; i++) for (int j = i; j > 0 && cuts[j] < cuts[j - 1]; j--) { const double t = cuts[j]; cuts[j] = cuts[j - 1]; cuts[j - 1] = t; }
    for (int i = 0; i + 1 < nc; i++) {
        const double a = cuts[i], b = cuts[i + 1];
        if (!lit_at((a + b) / 2)) { rect(mb, w, s0, s1, a, b, d, c); continue; }
        const Col lo = litc(c, a + 1e-4), hi = litc(c, b - 1e-4);
        face4(mb, w.W(s0, a, d), w.W(s1, a, d), w.W(s1, b, d), w.W(s0, b, d), lo, lo, hi, hi, w.n, 2);
    }
}
// a face square to the wall (a reveal, a pier's side), from d0 to d1 out of it at s, looking along `look`, cut into the bands
void zside(MeshBuilder& mb, const Wall& w, double s, double y0, double y1, double d0, double d1, Col c, V3 look) {
    double cuts[32]; int nc = 0; cuts[nc++] = y0;
    for (int i = 0; i < NLZ; i++) for (int k = 0; k < 2; k++) if (LZ[i][k] > y0 + 1e-6 && LZ[i][k] < y1 - 1e-6 && nc < 30) cuts[nc++] = LZ[i][k];
    cuts[nc++] = y1;
    for (int i = 1; i < nc; i++) for (int j = i; j > 0 && cuts[j] < cuts[j - 1]; j--) { const double t = cuts[j]; cuts[j] = cuts[j - 1]; cuts[j - 1] = t; }
    for (int i = 0; i + 1 < nc; i++) {
        const double a = cuts[i], b = cuts[i + 1];
        if (!lit_at((a + b) / 2)) { face(mb, w.W(s, a, d0), w.W(s, b, d0), w.W(s, b, d1), w.W(s, a, d1), c, look); continue; }
        const Col lo = litc(c, a + 1e-4), hi = litc(c, b - 1e-4);
        face4(mb, w.W(s, a, d0), w.W(s, b, d0), w.W(s, b, d1), w.W(s, a, d1), lo, hi, hi, lo, look, 2);
    }
}
// a block standing out of the wall from d0 to d1: its front, ends, top and (if `under`) its underside
void block(MeshBuilder& mb, const Wall& w, double s0, double s1, double y0, double y1, double d0, double d1, Col c, bool under = true, double nl = 1) {
    rect(mb, w, s0, s1, y0, y1, d1, c, nl);
    face(mb, w.W(s0, y0, d0), w.W(s0, y0, d1), w.W(s0, y1, d1), w.W(s0, y1, d0), scale(c, 0.86), w.t * -1.0, nl);
    face(mb, w.W(s1, y0, d0), w.W(s1, y0, d1), w.W(s1, y1, d1), w.W(s1, y1, d0), scale(c, 0.86), w.t, nl);
    face(mb, w.W(s0, y1, d0), w.W(s1, y1, d0), w.W(s1, y1, d1), w.W(s0, y1, d1), scale(c, 1.04), UP, nl);
    if (under) face(mb, w.W(s0, y0, d0), w.W(s1, y0, d0), w.W(s1, y0, d1), w.W(s0, y0, d1), scale(c, 0.66), UP * -1.0, nl);
}
// a block whose colour follows the floodlit bands (by its middle)
void zblock(MeshBuilder& mb, const Wall& w, double s0, double s1, double y0, double y1, double d0, double d1, Col c, bool under = true) {
    double nl; const Col cc = zc(c, (y0 + y1) / 2, nl); block(mb, w, s0, s1, y0, y1, d0, d1, cc, under, nl);
}
// a triangle in the wall's plane (a gable's face), d out of it
void wtri(MeshBuilder& mb, const Wall& w, double s0, double y0, double s1, double y1, double s2, double y2, double d, Col c, double nl = 1) {
    tri(mb, w.W(s0, y0, d), w.W(s1, y1, d), w.W(s2, y2, d), c, w.n, nl);
}
// an opening through the wall's face, `in` deep: its reveals, soffit and sill, and what fills it at the back
void opening(MeshBuilder& mb, const Wall& w, double s0, double s1, double y0, double y1, double in, Col wallc, Col fill, double d = 0) {
    rect(mb, w, s0, s1, y0, y1, d - in, fill);
    if (!CLOSE) return;
    face(mb, w.W(s0, y0, d), w.W(s0, y1, d), w.W(s0, y1, d - in), w.W(s0, y0, d - in), scale(wallc, 0.78), w.t);
    face(mb, w.W(s1, y0, d), w.W(s1, y1, d), w.W(s1, y1, d - in), w.W(s1, y0, d - in), scale(wallc, 0.78), w.t * -1.0);
    face(mb, w.W(s0, y1, d), w.W(s1, y1, d), w.W(s1, y1, d - in), w.W(s0, y1, d - in), scale(wallc, 0.58), UP * -1.0);
    face(mb, w.W(s0, y0, d), w.W(s1, y0, d), w.W(s1, y0, d - in), w.W(s0, y0, d - in), scale(wallc, 1.02), UP);
}
// stroke lettering in a plane, centred on o, reading along r with u up, seen from the side n
void text3(MeshBuilder& mb, V3 o, V3 r, V3 u, V3 n, const char* s, double height, double th, double gap, Col c, double nl = 1) {
    double un = height / 6, W = -gap * un, w;
    for (const char* p = s; *p; p++) { glyph(*p, w); W += (w + gap) * un; }
    double pen = -W / 2;
    for (const char* p = s; *p; p++) {
        const char* g = glyph(*p, w); bool have = false; double pu = 0, pv = 0;
        for (; *g; g += (*g == ' ' ? 1 : 2)) {
            if (*g == ' ') { have = false; continue; }
            double gu = pen + (g[0] - 'a') / 2.0 * un, gv = -height / 2 + (g[1] - 'a') / 2.0 * un;
            if (have) {
                double du = gu - pu, dv = gv - pv, l = m_sqrt(du * du + dv * dv);
                if (l > 1e-6) {
                    du /= l; dv /= l; const double hu = -dv * th / 2, hv = du * th / 2, eu = du * th / 2, ev = dv * th / 2;
                    auto Q = [&](double a, double b) { return o + r * a + u * b; };
                    face(mb, Q(pu - eu - hu, pv - ev - hv), Q(gu + eu - hu, gv + ev - hv), Q(gu + eu + hu, gv + ev + hv), Q(pu - eu + hu, pv - ev + hv), c, n, nl);
                }
            }
            pu = gu; pv = gv; have = true;
        }
        pen += (w + gap) * un;
    }
}
// lettering on a wall, centred at (s, y), d out of it, reading left to right as one faces the wall from outside
void letters(MeshBuilder& mb, const Wall& w, double s, double y, const char* str, double height, double th, double gap, Col c, double d, double nl = 1) {
    const V3 right = cross(w.n * -1.0, UP);
    text3(mb, w.W(s, y, d), right, UP, w.n, str, height, th, gap, c, nl);
}

// ---- glass ----
// an office's window: about `share` of the rooms lit after dark, each from its own time in the evening (an opaque vertex's
// alpha is a lamp's threshold); its glass a little lighter or darker from room to room
double GT = 1.0;               // the glass's shade (the LaSalle-Wacker's large panes show a little lighter by day)
Col office(int id, int i, int j, double share) {
    const double h = hash2(SEED * 977 + id * 131 + i * 13, j * 131 + SEED), t = hash2(id * 31 + i * 7 + SEED * 7, j * 17 + 7 * SEED);
    Col c = scale(Col{29, 33, 37, 255}, (0.82 + 0.36 * t) * GT); c.a = (u8)(h < share ? (0.06 + 0.84 * t) * 255 : 255);
    return c;
}
// a shop's window: lit from dusk, most of them late into the night
Col shopglass(double h) {
    double f = h * 7.31; f -= m_floor(f);
    return f < 0.22 ? A(K(0.12, 0.12, 0.11), 1.0) : A(K(0.17, 0.155, 0.13), 0.02 + 0.10 * h);
}
const Col LAMPW = rgb(0.98, 0.93, 0.78, 0.0);          // an electric lamp, on from dusk

// ---- a face of windows: the strips (each a column of windows, its spandrels the stone or dark terra cotta) ----
struct Strip { double c, w; int dark; int pair; };      // centre along the wall, width (a pair: the whole strip, two sashes)
struct Strips { Strip s[64]; int n; };
void add(Strips& st, double c, double w, int dark, int pair = 0) { if (st.n < 64) st.s[st.n++] = Strip{c, w, dark, pair}; }
// a row of bays from s0 to s1: `pattern` one letter a bay, S a single window in the stone, P a pair in a recessed strip with dark
// spandrels, Q a pair with spandrels of the stone, D a single in a strip with dark spandrels, s a narrow single; the bays share
// the length by their weights (S, D 1, P, Q 1.45, s 0.8)
Strips bays(double s0, double s1, const char* pattern, double ws = 1.35) {
    Strips st; st.n = 0;
    double tot = 0; for (const char* p = pattern; *p; p++) tot += *p == 'P' || *p == 'Q' ? 1.45 : *p == 's' ? 0.8 : 1.0;
    double s = s0;
    for (const char* p = pattern; *p; p++) {
        const double k = *p == 'P' || *p == 'Q' ? 1.45 : *p == 's' ? 0.8 : 1.0, bw = (s1 - s0) * k / tot;
        if (*p == 'P' || *p == 'Q') add(st, s + bw / 2, 2 * ws + 0.32, *p == 'P', 1);
        else if (*p == 'D') add(st, s + bw / 2, ws, 1);
        else if (*p == 's') add(st, s + bw / 2, ws * 0.85, 0);
        else add(st, s + bw / 2, ws, 0);
        s += bw;
    }
    return st;
}
// Storeys of windows on a face from s0 to s1, from y0 up nfl storeys fh high: the wall (its piers) between the strips; in each
// strip and storey the spandrel from the floor to the sill (wy0 over it) and from the head (wy1) to the next floor, the glass
// between, `rec` behind the face; the reveals. Spandrels of the stone, or dark (terra cotta, carved: a sunk panel). Far off: the
// wall and a pane to every `far` storeys over two strips at a time, so lit rooms show as blocks.
void deco(MeshBuilder& mb, const Wall& w, double s0, double s1, double y0, int nfl, double fh, const Strips& st, double wy0, double wy1,
          double rec, Col wallc, Col stone, Col dark, int id, double share, int far = 4) {
    if (nfl <= 0) return;
    const double y1 = y0 + nfl * fh;
    if (!CLOSE) {
        zrect(mb, w, s0, s1, y0, y1, 0, wallc);
        for (int i = 0; i < st.n; i += 2) {
            const Strip& a = st.s[i]; const Strip& b = st.s[i + 1 < st.n ? i + 1 : i];
            double l = a.c - a.w / 2, r = b.c + b.w / 2;
            if (r < s0 || l > s1) continue;
            if (l < s0) l = s0;
            if (r > s1) r = s1;
            if (r - l < 0.3) continue;
            for (int j = 0; j < nfl; j += far) {
                const int k = j + far < nfl ? j + far : nfl;
                rect(mb, w, l, r, y0 + j * fh + wy0 * 0.6, y0 + k * fh - (fh - wy1) * 0.6, 0.06, office(id, i, j, share));
            }
        }
        return;
    }
    double s = s0;
    for (int i = 0; i < st.n; i++) {
        const double a = st.s[i].c - st.s[i].w / 2;
        if (st.s[i].c <= s0 || st.s[i].c >= s1) continue;
        if (a > s + 1e-6) zrect(mb, w, s, a, y0, y1, 0, wallc);
        s = st.s[i].c + st.s[i].w / 2;
    }
    if (s1 > s + 1e-6) zrect(mb, w, s, s1, y0, y1, 0, wallc);
    for (int i = 0; i < st.n; i++) {
        const Strip& q = st.s[i];
        if (q.c <= s0 || q.c >= s1) continue;
        const double a = q.c - q.w / 2, b = q.c + q.w / 2, dr = -rec;
        zside(mb, w, a, y0, y1, 0, dr, scale(wallc, 0.80), w.t);
        zside(mb, w, b, y0, y1, 0, dr, scale(wallc, 0.80), w.t * -1.0);
        double nl; Col cc = zc(scale(wallc, 0.6), y1 - 0.01, nl);
        face(mb, w.W(a, y1, 0), w.W(b, y1, 0), w.W(b, y1, dr), w.W(a, y1, dr), cc, UP * -1.0, nl);
        cc = zc(scale(wallc, 1.02), y0 + 0.01, nl);
        face(mb, w.W(a, y0, 0), w.W(b, y0, 0), w.W(b, y0, dr), w.W(a, y0, dr), cc, UP, nl);
        const Col sp = q.dark ? dark : stone;
        double yb = y0;
        for (int j = 0; j < nfl; j++) {
            const double g0 = y0 + j * fh + wy0, g1 = y0 + j * fh + wy1;
            if (g0 > yb + 1e-6) {
                Col c2 = zc(sp, (yb + g0) / 2, nl); rect(mb, w, a, b, yb, g0, dr, c2, nl);
                if (q.dark && g0 - yb > 0.6) {
                    Col c3 = zc(scale(sp, 1.25), (yb + g0) / 2, nl); rect(mb, w, a + 0.15, b - 0.15, yb + 0.15, g0 - 0.15, dr + 0.03, c3, nl);
                    Col c4 = zc(scale(sp, 1.7), (yb + g0) / 2, nl); const double m = (a + b) / 2, hy = (yb + g0) / 2;      // the carving: a chevron
                    wtri(mb, w, a + 0.3, g0 - 0.25, m, hy - 0.1, m, hy + 0.12, dr + 0.05, c4, nl); wtri(mb, w, b - 0.3, g0 - 0.25, m, hy + 0.12, m, hy - 0.1, dr + 0.05, c4, nl);
                }
            }
            const Col g = office(id, i, j, share);
            if (q.pair) {
                const double m = q.c;
                rect(mb, w, a, m - 0.16, g0, g1, dr - 0.06, g); rect(mb, w, m + 0.16, b, g0, g1, dr - 0.06, office(id + 7, i, j, share));
                Col c2 = zc(sp, (g0 + g1) / 2, nl); rect(mb, w, m - 0.16, m + 0.16, g0, g1, dr - 0.03, scale(c2, 1.08), nl);
            } else rect(mb, w, a, b, g0, g1, dr - 0.06, g);
            const double ym = (g0 + g1) / 2; rect(mb, w, a, b, ym - 0.035, ym + 0.035, dr - 0.03, K(0.12, 0.12, 0.12));
            yb = g1;
        }
        if (y1 > yb + 1e-6) { Col c2 = zc(sp, (yb + y1) / 2, nl); rect(mb, w, a, b, yb, y1, dr, c2, nl); }
    }
}
// ---- roofs and ornament ----
// the point of the frame a wall's point stands over: (u, v)
void uv_of(const Wall& w, double s, double d, double& u, double& v) { const V3 p = w.W(s, 0, d) - C; u = dot(p, E); v = dot(p, S); }
// a square pinnacle centred at (u, v): its shaft w square from y0 to y1, a pyramidal spirelet to yt; close to, a little gable
// each way at the spirelet's foot
void pinnacle(MeshBuilder& mb, double u, double v, double w, double y0, double y1, double yt, Col c, double nl = 1) {
    box(mb, u - w / 2, u + w / 2, v - w / 2, v + w / 2, y0, y1, c, c, nl);
    const double h = w / 2 + 0.04;
    const V3 a = P(u - h, v - h, y1), b = P(u + h, v - h, y1), cc = P(u + h, v + h, y1), d = P(u - h, v + h, y1), apex = P(u, v, yt);
    tri(mb, a, b, apex, scale(c, 0.95), S * -1.0, nl); tri(mb, b, cc, apex, c, E, nl); tri(mb, cc, d, apex, scale(c, 0.9), S, nl); tri(mb, d, a, apex, scale(c, 0.86), E * -1.0, nl);
    if (CLOSE && yt - y1 > 0.6) for (int k = 0; k < 4; k++) {
        const double ang = PI / 2 * k; const V3 o = H(m_cos(ang), m_sin(ang)), side = H(-m_sin(ang), m_cos(ang));
        const V3 base = P(u, v, y1) + o * h;
        tri(mb, base - side * h, base + side * h, base + UP * (w * 0.75), c, o, nl);
        if (yt - y1 > 2.0) for (int q = 1; q <= 3; q++) {                      // crockets up the spirelet's edges
            const double f = q / 4.0; const V3 e = mix(P(u, v, y1) + o * h + side * h, apex, f);
            tri(mb, e, e + (o + side) * (0.18 * (1 - f) + 0.06), e + UP * 0.28, scale(c, 1.06), o, nl);
        }
    }
}
// a pinnacle standing on a wall's top: at s along it, d out of its face
void wall_pinnacle(MeshBuilder& mb, const Wall& w, double s, double d, double wd, double y0, double y1, double yt, Col c, double nl = 1) {
    double u, v; uv_of(w, s, d, u, v); pinnacle(mb, u, v, wd, y0, y1, yt, c, nl);
}
// a parapet on the wall's top at y: the face carried up h, its coping a little proud, its back toward the roof
void parapet(MeshBuilder& mb, const Wall& w, double s0, double s1, double y, double h, Col c, Col cope, double th = 0.45) {
    double nl; const Col cc = zc(c, y + h / 2, nl), cp = zc(cope, y + h / 2, nl);
    rect(mb, w, s0, s1, y, y + h - 0.22, 0, cc, nl);
    block(mb, w, s0, s1, y + h - 0.22, y + h, -th, 0.10, cp, CLOSE, nl);
    if (CLOSE) face(mb, w.W(s0, y, -th), w.W(s1, y, -th), w.W(s1, y + h - 0.22, -th), w.W(s0, y + h - 0.22, -th), scale(cc, 0.78), w.n * -1.0, nl);
}
// a pointed (lancet) window: the glass in a recess from y0 to the springing ys, its head a triangle to the apex ya, the
// reveals; the wall about it is the caller's (a hole left from y0 to ya; the wall's face over the head's slopes is drawn here)
void lancet(MeshBuilder& mb, const Wall& w, double s, double hw, double y0, double ys, double ya, double in, Col wallc, Col g, double gnl = 1, double nl = 1) {
    rect(mb, w, s - hw, s + hw, y0, ys, -in, g, gnl);
    tri(mb, w.W(s - hw, ys, -in), w.W(s + hw, ys, -in), w.W(s, ya, -in), g, w.n, gnl);
    tri(mb, w.W(s - hw, ya, 0), w.W(s - hw, ys, 0), w.W(s, ya, 0), wallc, w.n, nl);
    tri(mb, w.W(s + hw, ya, 0), w.W(s, ya, 0), w.W(s + hw, ys, 0), wallc, w.n, nl);
    if (!CLOSE) return;
    face(mb, w.W(s - hw, y0, 0), w.W(s - hw, ys, 0), w.W(s - hw, ys, -in), w.W(s - hw, y0, -in), scale(wallc, 0.78), w.t, nl);
    face(mb, w.W(s + hw, y0, 0), w.W(s + hw, ys, 0), w.W(s + hw, ys, -in), w.W(s + hw, y0, -in), scale(wallc, 0.78), w.t * -1.0, nl);
    face(mb, w.W(s - hw, ys, 0), w.W(s, ya, 0), w.W(s, ya, -in), w.W(s - hw, ys, -in), scale(wallc, 0.62), UP * -1.0 + w.t, nl);
    face(mb, w.W(s + hw, ys, 0), w.W(s, ya, 0), w.W(s, ya, -in), w.W(s + hw, ys, -in), scale(wallc, 0.62), UP * -1.0 - w.t, nl);
    face(mb, w.W(s - hw, y0, 0), w.W(s + hw, y0, 0), w.W(s + hw, y0, -in), w.W(s - hw, y0, -in), scale(wallc, 1.02), UP, nl);
}
// A wall from s0 to s1, y0 to y1, with pointed windows cut through it at the centres given (each hw half wide, from wy0 to the
// springing ws and the apex wa): the wall's pieces between and over them, and the windows
void lancet_wall(MeshBuilder& mb, const Wall& w, double s0, double s1, double y0, double y1, const double* at, int n, double hw,
                 double wy0, double ws, double wa, double in, Col wallc, Col g, double gnl = 1, double nl = 1) {
    double s = s0;
    for (int i = 0; i < n; i++) {
        if (at[i] - hw > s) rect(mb, w, s, at[i] - hw, y0, y1, 0, wallc, nl);
        rect(mb, w, at[i] - hw, at[i] + hw, y0, wy0, 0, wallc, nl);
        rect(mb, w, at[i] - hw, at[i] + hw, wa, y1, 0, wallc, nl);
        lancet(mb, w, at[i], hw, wy0, ws, wa, in, wallc, g, gnl, nl);
        s = at[i] + hw;
    }
    if (s1 > s) rect(mb, w, s, s1, y0, y1, 0, wallc, nl);
}
// a solid of revolution about the upright through (u, v): rings of n sides, radius r[i] at height y[i] (squashed by sq across
// the frame's south axis), each band a ring of flat quads; a cap on top if the last radius is not 0
void lathe(MeshBuilder& mb, double u, double v, const double* y, const double* r, int nr, int n, double sq, Col c, double nl = 1, double rot = 0) {
    for (int i = 0; i + 1 < nr; i++)
        for (int k = 0; k < n; k++) {
            const double a0 = rot + 2 * PI * k / n, a1 = rot + 2 * PI * (k + 1) / n, am = (a0 + a1) / 2;
            const V3 p00 = P(u + r[i] * m_cos(a0), v + sq * r[i] * m_sin(a0), y[i]), p01 = P(u + r[i] * m_cos(a1), v + sq * r[i] * m_sin(a1), y[i]);
            const V3 p10 = P(u + r[i + 1] * m_cos(a0), v + sq * r[i + 1] * m_sin(a0), y[i + 1]), p11 = P(u + r[i + 1] * m_cos(a1), v + sq * r[i + 1] * m_sin(a1), y[i + 1]);
            const V3 out = H(m_cos(am), m_sin(am) / (sq > 0.05 ? sq : 0.05));
            const double sh = 0.86 + 0.14 * (0.5 + 0.5 * m_cos(am - 0.9));
            if (r[i + 1] < 1e-4) tri(mb, p00, p01, p10, scale(c, sh), out + UP * ((r[i] - r[i + 1]) / (y[i + 1] - y[i] + 1e-6)), nl);
            else if (r[i] < 1e-4) tri(mb, p00, p11, p10, scale(c, sh), out, nl);
            else face(mb, p00, p01, p11, p10, scale(c, sh), out + UP * ((r[i] - r[i + 1]) / (y[i + 1] - y[i] + 1e-6)), nl);
        }
    if (r[nr - 1] > 1e-4) for (int k = 0; k < n; k++) {
        const double a0 = rot + 2 * PI * k / n, a1 = rot + 2 * PI * (k + 1) / n;
        tri(mb, P(u, v, y[nr - 1]), P(u + r[nr - 1] * m_cos(a0), v + sq * r[nr - 1] * m_sin(a0), y[nr - 1]), P(u + r[nr - 1] * m_cos(a1), v + sq * r[nr - 1] * m_sin(a1), y[nr - 1]), c, UP, nl);
    }
}
// a hipped roof over the rectangle u0..u1 by v0..v1 at y0, its ridge from ru0 to ru1 (along u) at v = rv, y1; close to, each
// slope in panels a shade lighter and darker by turns (the copper's standing seams and weathering)
void hip(MeshBuilder& mb, double u0, double u1, double v0, double v1, double y0, double ru0, double ru1, double rv, double y1, Col c, int seams) {
    const V3 a = P(u0, v0, y0), b = P(u1, v0, y0), cc = P(u1, v1, y0), d = P(u0, v1, y0), r0 = P(ru0, rv, y1), r1 = P(ru1, rv, y1);
    const int n = CLOSE ? seams : 1;
    for (int i = 0; i < n; i++) {                                              // the long slopes, north and south
        const double f0 = (double)i / n, f1 = (double)(i + 1) / n, sh = n > 1 ? (i % 2 ? 1.04 : 0.96) : 1.0;
        face(mb, mix(a, b, f0), mix(a, b, f1), mix(r0, r1, f1), mix(r0, r1, f0), scale(c, 0.97 * sh), S * -1.0 + UP * 0.5);
        face(mb, mix(d, cc, f0), mix(d, cc, f1), mix(r0, r1, f1), mix(r0, r1, f0), scale(c, 0.90 * sh), S + UP * 0.5);
    }
    const int m = CLOSE ? seams / 3 + 1 : 1;
    for (int i = 0; i < m; i++) {                                              // the hip ends, east and west
        const double f0 = (double)i / m, f1 = (double)(i + 1) / m, sh = m > 1 ? (i % 2 ? 1.04 : 0.96) : 1.0;
        tri(mb, mix(a, d, f0), mix(a, d, f1), r0, scale(c, 0.88 * sh), E * -1.0 + UP * 0.5);
        tri(mb, mix(b, cc, f0), mix(b, cc, f1), r1, scale(c, 1.0 * sh), E + UP * 0.5);
    }
}
}   // namespace

// ============================================================================================================================
// The Chicago Board of Trade Building
// ============================================================================================================================
namespace {
// The frame: u east along Jackson Boulevard, v south along the stub of LaSalle Street on its east side, centred on the 1930
// building's outline (OpenStreetMap, 52.5 by 57.2 m: 172 by 188 ft; the lot was 174 by 240 ft).
const double BU = 26.23, BV = 28.615;
// Heights [ESTIMATED from photographs, the storey counts sourced]: the ground storey of red granite to 5.0 m, the carved band to
// 6.4; the 2nd and 3rd floors to 14.2; the trading room's tall windows from 15.0 to 31.6; the attic to the base's top at 37.6
// (nine storeys of 3.9 m on the sides); the wings 13 storeys of 3.4 m to 81.8 (about the zoning's 264 ft), their inner blocks
// two more to 88.6; the tower's 36 storeys over the base to 160.0, set back at the 37th, 40th and 43rd floors, its parapet 162.4;
// the roof's ridge 171.0; Ceres from 175.0 to 184.4 (605 ft).
const double B_G = 5.0, B_BAND = 6.4, B_ATT = 33.0, B_TOP = 37.6, FH = 3.4;
const double W_TOP = B_TOP + 13 * FH, WI_TOP = W_TOP + 2 * FH;
const double T_B = B_TOP + 27 * FH, T_C = T_B + 3 * FH, T_D = T_C + 3 * FH, T_TOP = T_D + 3 * FH, T_PAR = T_TOP + 2.4;
const double R_RIDGE = 171.0, PED1 = 175.0, CERES_TOP = 184.4;
// The plan (OpenStreetMap's building parts and the orthophotograph): the wings at the front corners, |u| from WU0 to BU, from the
// front back to WV1, the deep setback over the base between them; their inner blocks |u| WU0..WIU, v WIV0..WV1, two storeys
// higher; the tower |u| < 19.2 from WV1 to the rear wall, its stages set in at each setback.
const double WU0 = 7.2, WV1 = 5.0, WIU = 16.0, WIV0 = -18.6;
const double TS_U[4] = {19.2, 18.8, 18.3, 17.7}, TS_V0[4] = {5.0, 6.6, 8.3, 9.9}, TS_V1[4] = {28.615, 27.0, 25.3, 23.7};
const double TS_Y[5] = {B_TOP, T_B, T_C, T_D, T_TOP};
// the gray limestone under the Loop's soot of 1950; the red granite; dark terra cotta in the spandrels; the roof's copper
// weathered [ASSUMED shade]; Ceres's aluminium
const Col LIME = K(0.60, 0.585, 0.54), LIME_L = K(0.67, 0.655, 0.61), GRAN = K(0.40, 0.255, 0.215), TCD = K(0.215, 0.205, 0.195),
          COPPER = K(0.25, 0.285, 0.265), ALU = K(0.74, 0.75, 0.77), TAR = K(0.24, 0.235, 0.22), METAL = K(0.33, 0.32, 0.30);
int BSEQ = 0;

// the ground storey of a front: granite piers on the bay lines, between them shop windows over granite bulkheads, or the
// entrance (revolving doors, a transom of glass, a lamp either side); a band of carved limestone over it
void b_ground(MeshBuilder& mb, const Wall& w, double s0, int nb, double bw, double pw, int door) {
    const int id = BSEQ++;
    const double L = s0 * 2 + nb * bw;
    if (!CLOSE) {
        rect(mb, w, 0, L, FY, B_G, 0, GRAN);
        for (int b = 0; b < nb; b++) rect(mb, w, s0 + b * bw + pw / 2, s0 + (b + 1) * bw - pw / 2, 0.6, 4.2, 0.05, b == door ? A(K(0.15, 0.14, 0.12), 0.02) : shopglass(hash2(id * 37 + b, SEED + 11)));
        rect(mb, w, 0, L, B_G, B_BAND, 0, LIME_L);
        return;
    }
    rect(mb, w, 0, s0 - pw / 2, FY, B_G, 0, GRAN); rect(mb, w, L - s0 + pw / 2, L, FY, B_G, 0, GRAN);
    for (int b = 0; b <= nb; b++) { const double x = s0 + b * bw; block(mb, w, x - pw / 2, x + pw / 2, FY, B_G, 0, 0.08, GRAN, false); }
    for (int b = 0; b < nb; b++) {
        const double a = s0 + b * bw + pw / 2, c = s0 + (b + 1) * bw - pw / 2;
        if (b == door) {
            const double top = 4.3, in = 1.6;
            rect(mb, w, a, c, top, B_G, 0, GRAN);
            opening(mb, w, a, c, FY, top, in, GRAN, A(K(0.14, 0.13, 0.11), 0.02));
            const double m = (a + c) / 2;
            for (int e = -1; e <= 1; e += 2) {                                  // two revolving doors under a nickel head
                const double dc = m + e * (c - a) / 4;
                block(mb, w, dc - 0.9, dc + 0.9, 0, 2.5, -in, -in + 0.06, A(K(0.16, 0.15, 0.13), 0.02), false);
                block(mb, w, dc - 0.95, dc + 0.95, 2.5, 2.75, -in, -in + 0.25, METAL, true);
                for (int q = -1; q <= 1; q++) rect(mb, w, dc + q * 0.85 - 0.04, dc + q * 0.85 + 0.04, 0, 2.5, -in + 0.08, METAL);
            }
            rect(mb, w, a, c, 2.75, top, -in + 0.02, A(K(0.15, 0.14, 0.12), 0.02));
            for (double x = a + 0.3; x < c - 0.1; x += 0.36) rect(mb, w, x - 0.025, x + 0.025, 2.75, top, -in + 0.06, METAL);
            for (int e = -1; e <= 1; e += 2) {
                const double x = e < 0 ? a - pw / 2 : c + pw / 2;
                block(mb, w, x - 0.16, x + 0.16, 2.6, 3.4, 0.08, 0.42, METAL, true);
                rect(mb, w, x - 0.11, x + 0.11, 2.7, 3.3, 0.43, LAMPW);
            }
            continue;
        }
        const double h = hash2(id * 37 + b, SEED + 11);
        block(mb, w, a, c, FY, 0.6, -0.30, -0.24, GRAN, false);
        rect(mb, w, a, c, 0.6, 3.6, -0.30, shopglass(h));
        rect(mb, w, a, c, 3.75, 4.5, -0.30, scale(shopglass(h), 0.85));
        rect(mb, w, a, c, 4.5, B_G, -0.22, scale(METAL, 0.8));
        face(mb, w.W(a, 0.6, 0), w.W(a, B_G, 0), w.W(a, B_G, -0.30), w.W(a, 0.6, -0.30), scale(GRAN, 1.2), w.t);
        face(mb, w.W(c, 0.6, 0), w.W(c, B_G, 0), w.W(c, B_G, -0.30), w.W(c, 0.6, -0.30), scale(GRAN, 1.2), w.t * -1.0);
        block(mb, w, a, c, 3.6, 3.75, -0.30, -0.20, METAL, true);
        for (int q = 1; q < 3; q++) { const double x = a + (c - a) * q / 3; rect(mb, w, x - 0.035, x + 0.035, 0.6, 3.6, -0.27, METAL); }
    }
    // the band of stylized foliage carved in the limestone between the granite and the limestone over it
    block(mb, w, 0, L, B_G, B_BAND, 0, 0.12, LIME_L, true);
    for (double x = 0.4; x < L - 0.3; x += 0.7) {
        block(mb, w, x - 0.2, x + 0.2, B_G + 0.25, B_BAND - 0.25, 0.12, 0.2, scale(LIME_L, 1.06), false);
        wtri(mb, w, x - 0.2, B_BAND - 0.25, x + 0.2, B_BAND - 0.25, x, B_BAND - 0.05, 0.2, scale(LIME_L, 0.94));
    }
}
// a bull's head carved in high relief, centred at (s, y) on the wall: the brow and muzzle, the horns sweeping out and up, the ears
void bull(MeshBuilder& mb, const Wall& w, double s, double y, double k) {
    if (!CLOSE) { rect(mb, w, s - 0.9 * k, s + 0.9 * k, y - 1.0 * k, y + 1.0 * k, 0.1, scale(LIME_L, 0.92)); return; }
    const Col c = scale(LIME_L, 1.02);
    block(mb, w, s - 1.3 * k, s + 1.3 * k, y - 1.3 * k, y + 1.3 * k, 0, 0.10, scale(LIME_L, 0.85), false);     // the round field
    block(mb, w, s - 0.45 * k, s + 0.45 * k, y - 0.9 * k, y + 0.45 * k, 0.1, 0.55 * k + 0.1, c, true);          // the face
    block(mb, w, s - 0.32 * k, s + 0.32 * k, y - 1.15 * k, y - 0.9 * k, 0.1, 0.5 * k + 0.1, scale(c, 0.95), true);    // the muzzle
    block(mb, w, s - 0.6 * k, s + 0.6 * k, y + 0.25 * k, y + 0.65 * k, 0.1, 0.45 * k + 0.1, scale(c, 0.97), true);    // the brow
    for (int e = -1; e <= 1; e += 2) {
        const double x0 = s + e * 0.6 * k, x1 = s + e * 1.15 * k;
        block(mb, w, m_min(x0, x1), m_max(x0, x1), y + 0.3 * k, y + 0.55 * k, 0.15, 0.4 * k + 0.1, scale(c, 1.05), true);     // a horn
        block(mb, w, m_min(x1, x1 + e * 0.2 * k), m_max(x1, x1 + e * 0.2 * k), y + 0.3 * k, y + 1.0 * k, 0.15, 0.35 * k + 0.1, scale(c, 1.05), true);
        block(mb, w, m_min(x0, s + e * 0.8 * k), m_max(x0, s + e * 0.8 * k), y - 0.05 * k, y + 0.2 * k, 0.12, 0.3 * k + 0.1, scale(c, 0.9), true);   // an ear
    }
}
// Alvin Meyer's hooded figure: a cloaked figure standing in the stone, its hood peaked, its hands holding grain before it
void hooded(MeshBuilder& mb, const Wall& w, double s, double y0, double y1, double wd, double d, Col c, double nl = 1) {
    const double hy = y0 + (y1 - y0) * 0.78;
    block(mb, w, s - wd / 2, s + wd / 2, y0, hy, 0, d, c, false, nl);
    if (!CLOSE) { wtri(mb, w, s - wd / 2, hy, s + wd / 2, hy, s, y1, d, c, nl); return; }
    const V3 a = w.W(s - wd / 2, hy, d), b = w.W(s + wd / 2, hy, d), t = w.W(s, y1, d * 0.6), a0 = w.W(s - wd / 2, hy, 0), b0 = w.W(s + wd / 2, hy, 0), t0 = w.W(s, y1, 0);
    tri(mb, a, b, t, scale(c, 1.04), w.n + UP * 0.3, nl);
    face(mb, a0, a, t, t0, scale(c, 0.9), w.t * -1.0 + UP * 0.4, nl); face(mb, b0, b, t, t0, scale(c, 0.9), w.t + UP * 0.4, nl);
    block(mb, w, s - wd * 0.22, s + wd * 0.22, hy - (y1 - y0) * 0.16, hy - 0.05, d, d + 0.06, scale(c, 0.55), false, nl);      // the face in the hood's shadow
    block(mb, w, s - wd * 0.3, s + wd * 0.3, y0 + (y1 - y0) * 0.35, y0 + (y1 - y0) * 0.55, d, d + 0.18, scale(c, 1.06), true, nl);  // the hands and the sheaf
    for (int q = -2; q <= 2; q++) rect(mb, w, s + q * wd * 0.12 - 0.04, s + q * wd * 0.12 + 0.04, y0 + 0.2, y0 + (y1 - y0) * 0.34, d + 0.02, scale(c, 0.9), nl);   // the robe's folds
}
// the clock over the inscription: a slab, the dial (lit at night [ASSUMED]: lit again since the 2010s, dark for some forty years before),
// its hands at ten past ten; the hooded figures either side (a Babylonian with wheat, an Indian with corn), the eagle over it
void b_clock(MeshBuilder& mb, const Wall& w, double s) {
    const double yc = B_TOP + 2.2, R = 2.0;
    block(mb, w, s - 4.6, s + 4.6, B_ATT + 2.6, B_TOP + 4.6, 0, 0.45, LIME_L, true);
    const int n = CLOSE ? 32 : 12;
    for (int k = 0; k < n; k++) {
        const double a0 = 2 * PI * k / n, a1 = 2 * PI * (k + 1) / n;
        tri(mb, w.W(s, yc, 0.56), w.W(s + R * m_cos(a0), yc + R * m_sin(a0), 0.56), w.W(s + R * m_cos(a1), yc + R * m_sin(a1), 0.56), A(K(0.80, 0.78, 0.70), 0.02), w.n);
        if (CLOSE) face(mb, w.W(s + R * m_cos(a0), yc + R * m_sin(a0), 0.58), w.W(s + R * m_cos(a1), yc + R * m_sin(a1), 0.58),
                        w.W(s + (R + 0.25) * m_cos(a1), yc + (R + 0.25) * m_sin(a1), 0.58), w.W(s + (R + 0.25) * m_cos(a0), yc + (R + 0.25) * m_sin(a0), 0.58), METAL, w.n);
    }
    if (CLOSE) {
        for (int h = 0; h < 12; h++) { const double a = 2 * PI * h / 12; const double x = s + (R - 0.3) * m_cos(a), y = yc + (R - 0.3) * m_sin(a);
            rect(mb, w, x - 0.09, x + 0.09, y - 0.09, y + 0.09, 0.6, K(0.12, 0.11, 0.10)); }
        const double ah = PI / 2 - 2 * PI * (10.17 / 12), am = PI / 2 - 2 * PI * (10.0 / 60);
        const V3 o = w.W(s, yc, 0.62), r = cross(w.n * -1.0, UP);
        auto hand = [&](double ang, double len, double th) { const V3 d = r * m_cos(ang) + UP * m_sin(ang), q = cross(w.n, d) * (th / 2);
            face(mb, o - q, o + q, o + d * len + q, o + d * len - q, K(0.10, 0.10, 0.10), w.n); };
        hand(ah, 1.1, 0.18); hand(am, 1.6, 0.12);
    }
    hooded(mb, w, s - 3.5, B_TOP - 1.6, B_TOP + 5.6, 1.5, 0.9, LIME_L);
    hooded(mb, w, s + 3.5, B_TOP - 1.6, B_TOP + 5.6, 1.5, 0.9, LIME_L);
    // the eagle: its body over the dial, the wings spread up and out in stepped feathers
    block(mb, w, s - 0.45, s + 0.45, yc + R + 0.2, yc + R + 2.0, 0.45, 0.95, LIME_L, true);
    if (CLOSE) for (int e = -1; e <= 1; e += 2) for (int f = 0; f < 4; f++) {
        const double x0 = s + e * (0.45 + f * 0.55), x1 = x0 + e * 0.55, yb = yc + R + 0.3 + f * 0.25, yt = yc + R + 2.6 - f * 0.25;
        block(mb, w, m_min(x0, x1), m_max(x0, x1), yb, yt, 0.45, 0.8 - f * 0.06, scale(LIME_L, 1.0 - 0.04 * f), true);
    }
}
// the parapet of a setback, edged with Art Deco ornament: a band of stepped blocks, a crest over each pier
void b_edge(MeshBuilder& mb, const Wall& w, double s0, double s1, double y, double h) {
    parapet(mb, w, s0, s1, y, h, LIME, LIME_L, 0.4);
    if (!CLOSE) return;
    double nl; const Col c = zc(scale(LIME_L, 1.04), y + h / 2, nl);
    for (double x = s0 + 0.7; x < s1 - 0.5; x += 1.4) {
        block(mb, w, x - 0.35, x + 0.35, y - 0.6, y + h - 0.25, 0, 0.12, c, true, nl);
        block(mb, w, x - 0.18, x + 0.18, y + h - 0.25, y + h + 0.35, -0.1, 0.12, c, false, nl);
    }
}
// one stage of the tower: its four faces of windows from y0, n storeys, the plan |u| < hu, v0..v1
void b_stage(MeshBuilder& mb, double hu, double v0, double v1, double y0, int n, bool north, bool south, bool sides) {
    const Wall wn = wall_out(-hu, v0, hu, v0, 0, -1), ws = wall_out(-hu, v1, hu, v1, 0, 1);
    const Wall ww = wall_out(-hu, v0, -hu, v1, -1, 0), we = wall_out(hu, v0, hu, v1, 1, 0);
    const double L = 2 * hu, D = v1 - v0, cw = 14.4;                            // the middle part of the long faces: three pairs
    Strips sn; sn.n = 0;
    { Strips a = bays(0.35, (L - cw) / 2, "SSS"), b = bays((L - cw) / 2, (L + cw) / 2, "PPP"), c = bays((L + cw) / 2, L - 0.35, "SSS");
      for (int i = 0; i < a.n; i++) sn.s[sn.n++] = a.s[i]; for (int i = 0; i < b.n; i++) sn.s[sn.n++] = b.s[i]; for (int i = 0; i < c.n; i++) sn.s[sn.n++] = c.s[i]; }
    const Strips se = bays(0.35, D - 0.35, D > 20 ? "SPSPS" : "SPS");
    if (north) deco(mb, wn, 0, L, y0, n, FH, sn, 0.9, 2.95, 0.38, LIME, LIME, TCD, BSEQ++, 0.2);
    if (south) deco(mb, ws, 0, L, y0, n, FH, sn, 0.9, 2.95, 0.38, LIME, LIME, TCD, BSEQ++, 0.2);
    if (sides) { deco(mb, ww, 0, D, y0, n, FH, se, 0.9, 2.95, 0.38, LIME, LIME, TCD, BSEQ++, 0.2); deco(mb, we, 0, D, y0, n, FH, se, 0.9, 2.95, 0.38, LIME, LIME, TCD, BSEQ++, 0.2); }
}
// Ceres (John Storrs, 1930; aluminium, 31 ft): the figure "suggested rather than rendered exactly", its lines the building's
// verticals: a fluted column of a body flaring at the hem, the shoulders, a small head under a close cap, no features; a sheaf of
// wheat in the left hand, a trader's sample bag in the right. Floodlit after dark [ASSUMED for 1950].
void ceres(MeshBuilder& mb, double u, double v, double nl) {
    const Col c = nl > 1.5 ? FL(ALU) : ALU;
    const double y0 = PED1;
    if (!CLOSE) {
        const double y[5] = {y0, y0 + 1.2, y0 + 6.8, y0 + 8.2, CERES_TOP}, r[5] = {0.85, 0.66, 0.62, 0.36, 0.0};
        lathe(mb, u, v, y, r, 5, 6, 0.65, c, nl, PI / 6);
        return;
    }
    const double y[16] = {y0, y0 + 0.4, y0 + 1.0, y0 + 2.2, y0 + 3.6, y0 + 4.8, y0 + 5.6, y0 + 6.4, y0 + 6.9, y0 + 7.3, y0 + 7.6, y0 + 7.85, y0 + 8.3, y0 + 8.8, y0 + 9.15, CERES_TOP};
    const double r[16] = {0.95, 0.9, 0.78, 0.66, 0.6, 0.55, 0.53, 0.6, 0.7, 0.72, 0.5, 0.31, 0.36, 0.42, 0.33, 0.0};
    lathe(mb, u, v, y, r, 16, 16, 0.62, c, nl, PI / 16);
    for (int k = 0; k < 8; k++) {                                              // the robe's flutes, down the front and back
        const double a = PI / 8 + PI * k / 8 + (k >= 4 ? PI / 2 : 0);
        const double cu = m_cos(a), cv = m_sin(a) * 0.62;
        box(mb, u + cu * 0.66 - 0.05, u + cu * 0.66 + 0.05, v + cv * 0.66 - 0.05, v + cv * 0.66 + 0.05, y0 + 0.6, y0 + 5.2, scale(c, 0.9), scale(c, 0.9), nl);
    }
    // the sheaf in her left hand (to the west as she faces north up LaSalle Street): stalks up to a head of ears over her shoulder
    const double su = u - 0.95;
    const double ys[6] = {y0 + 4.4, y0 + 4.6, y0 + 7.0, y0 + 7.6, y0 + 8.6, y0 + 9.0}, rs[6] = {0.1, 0.16, 0.14, 0.24, 0.2, 0.0};
    lathe(mb, su, v - 0.1, ys, rs, 6, 8, 1.0, scale(c, 1.05), nl);
    box(mb, su - 0.2, su + 0.45, v - 0.3, v + 0.1, y0 + 5.4, y0 + 5.9, c, c, nl);       // the hand
    // the sample bag in her right
    const double yb[5] = {y0 + 4.1, y0 + 4.3, y0 + 4.8, y0 + 5.4, y0 + 5.6}, rb[5] = {0.0, 0.3, 0.36, 0.22, 0.0};
    lathe(mb, u + 0.98, v - 0.1, yb, rb, 5, 8, 0.9, scale(c, 0.97), nl);
    box(mb, u + 0.45, u + 1.05, v - 0.3, v + 0.1, y0 + 5.5, y0 + 5.9, c, c, nl);
}
void board_of_trade(MeshBuilder& mb) {
    BSEQ = 0;
    const double L = 2 * BU, D = 2 * BV;
    const Wall wn = wall_out(-BU, -BV, BU, -BV, 0, -1);        // Jackson Boulevard (north), s from the west corner
    const Wall we = wall_out(BU, -BV, BU, BV, 1, 0);           // LaSalle Street's stub (east), s from the north
    const Wall ww = wall_out(-BU, -BV, -BU, BV, -1, 0);        // Sherman Street (west), s from the north
    const Wall ws = wall_out(-BU, BV, BU, BV, 0, 1);           // the rear (south), over the Postal Telegraph Building's ground, s from the west
    // ---- the base: nine storeys over the lot ----
    lit_clear();
    const double CP = 2.9, NBW = (L - 2 * CP) / 9, TW = 2.9;    // the front's nine bays, the corner piers
    b_ground(mb, wn, CP, 9, NBW, NBW - TW, 4);
    b_ground(mb, we, 1.6, 10, (D - 3.2) / 10, 1.6, 5);          // the LaSalle Street entrance [position ASSUMED]
    b_ground(mb, ww, 1.6, 10, (D - 3.2) / 10, 1.6, 5);          // the Sherman Street entrance [position ASSUMED]
    {   // the front: the 2nd and 3rd floors' windows; the trading room's nine tall windows with their mullions and transoms; the attic
        // with CHICAGO BOARD OF TRADE between the two bull's heads; the clock group over it
        Strips lo; lo.n = 0; for (int b = 0; b < 9; b++) add(lo, CP + (b + 0.5) * NBW, TW, 1);
        const int id = BSEQ++;
        double s = 0;
        for (int b = 0; b < 9; b++) {
            const double a = lo.s[b].c - TW / 2, c = lo.s[b].c + TW / 2;
            rect(mb, wn, s, a, B_BAND, B_TOP, 0, LIME); s = c;
            rect(mb, wn, a, c, B_BAND, 7.0, 0, LIME); rect(mb, wn, a, c, 13.6, 15.0, 0, LIME); rect(mb, wn, a, c, 31.6, B_TOP, 0, LIME);
            opening(mb, wn, a, c, 7.0, 13.6, 0.35, LIME, office(id, b, 0, 0.25));
            opening(mb, wn, a, c, 15.0, 31.6, 0.45, LIME, office(id, b, 1, 0.12));
            if (!CLOSE) continue;
            rect(mb, wn, a, c, 10.0, 10.6, -0.3, TCD);                                    // the spandrel between the 2nd and 3rd floors
            for (int q = 1; q < 3; q++) { const double x = a + (c - a) * q / 3; rect(mb, wn, x - 0.05, x + 0.05, 7.0, 13.6, -0.31, METAL); rect(mb, wn, x - 0.07, x + 0.07, 15.0, 31.6, -0.41, METAL); }
            for (double y = 17.4; y < 31.5; y += 2.4) rect(mb, wn, a, c, y - 0.06, y + 0.06, -0.41, METAL);
            block(mb, wn, a - 0.15, c + 0.15, 14.5, 15.0, 0, 0.2, LIME_L, true);           // the carved slip sill
            for (int q = 0; q < 5; q++) { const double x = a + (c - a) * (q + 0.5) / 5; block(mb, wn, x - 0.14, x + 0.14, 14.15, 14.5, 0, 0.14, scale(LIME_L, 0.92), true); }
        }
        rect(mb, wn, s, L, B_BAND, B_TOP, 0, LIME);
        block(mb, wn, 0, L, B_ATT - 0.3, B_ATT + 0.1, 0, 0.15, LIME_L, true);              // the band over the tall windows
        letters(mb, wn, BU, B_ATT + 1.45, "BOARD OF TRADE", 1.0, 0.16, 1.4, scale(LIME, 0.62), 0.03);      // (the exchange's full name is still its own and is not carved here: docs/DATA.md, "Names and emblems still in use taken off")
        bull(mb, wn, BU - 12.6, B_ATT + 1.5, 1.0); bull(mb, wn, BU + 12.6, B_ATT + 1.5, 1.0);
        b_clock(mb, wn, BU);
    }
    {   // the sides: over the band the trading room's tall windows along its 115 ft at the front [ASSUMED like the front's], the
        // 2nd and 3rd floors' windows, and offices behind; a bull's head near the front (the landmark report)
        const Wall* sw[2] = {&ww, &we};
        for (int e = 0; e < 2; e++) {
            const Wall& w = *sw[e]; const int id = BSEQ++;
            const double front = 35.0, SBW = (front - 1.6) / 6;
            double s = 0;
            for (int b = 0; b < 6; b++) {
                const double cc = 1.6 + (b + 0.5) * SBW, a = cc - 1.2, c = cc + 1.2;
                rect(mb, w, s, a, B_BAND, B_TOP, 0, LIME); s = c;
                rect(mb, w, a, c, B_BAND, 7.0, 0, LIME); rect(mb, w, a, c, 13.6, 15.0, 0, LIME); rect(mb, w, a, c, 31.6, B_TOP, 0, LIME);
                opening(mb, w, a, c, 7.0, 13.6, 0.35, LIME, office(id, b, 0, 0.25));
                opening(mb, w, a, c, 15.0, 31.6, 0.45, LIME, office(id, b, 1, 0.12));
                if (CLOSE) { rect(mb, w, a, c, 10.0, 10.6, -0.3, TCD); rect(mb, w, cc - 0.06, cc + 0.06, 15.0, 31.6, -0.41, METAL); for (double y = 17.4; y < 31.5; y += 2.4) rect(mb, w, a, c, y - 0.06, y + 0.06, -0.41, METAL); }
            }
            rect(mb, w, s, front, B_BAND, B_TOP, 0, LIME);
            const Strips so = bays(front, D - 0.4, "SPSPS");
            deco(mb, w, front, D, B_BAND, 8, 3.9, so, 0.95, 3.15, 0.38, LIME, LIME, TCD, BSEQ++, 0.18);
            block(mb, w, 0, front, B_ATT - 0.3, B_ATT + 0.1, 0, 0.15, LIME_L, true);
            bull(mb, w, 5.0, B_ATT + 1.5, 0.9);
        }
    }
    {   // the rear: the base's storeys (offices), the tower's south face rising from it
        const Strips sr = bays(0.4, L - 0.4, "SSPSSPSSPSS");
        deco(mb, ws, 0, L, B_BAND, 8, 3.9, sr, 0.95, 3.15, 0.38, LIME, LIME, TCD, BSEQ++, 0.15);
        rect(mb, ws, 0, L, FY, B_BAND, 0, scale(LIME, 0.9));
        for (int i = 0; i < 8; i++) { const double x = 3 + i * 6.6; opening(mb, ws, x, x + 2.4, 1.2, 4.2, 0.3, LIME, office(BSEQ, i, 0, 0.3)); }
        BSEQ++;
    }
    // ---- the roofs of the base: the floor of the deep setback between the wings, and behind the wings beside the tower ----
    flat(mb, -WU0, -BV + 0.4, WU0, WV1, B_TOP, TAR);
    flat(mb, -BU, WV1, -TS_U[0], BV, B_TOP, TAR); flat(mb, TS_U[0], WV1, BU, BV, B_TOP, TAR);
    parapet(mb, wn, BU - WU0, BU + WU0, B_TOP, 1.0, LIME, LIME_L, 0.4);
    { const Wall a = wall_out(-BU, WV1, -BU, BV, -1, 0), b = wall_out(BU, WV1, BU, BV, 1, 0);
      parapet(mb, a, 0, BV - WV1, B_TOP, 1.0, LIME, LIME_L, 0.4); parapet(mb, b, 0, BV - WV1, B_TOP, 1.0, LIME, LIME_L, 0.4);
      parapet(mb, ws, 0, BU - TS_U[0], B_TOP, 1.0, LIME, LIME_L, 0.4); parapet(mb, ws, BU + TS_U[0], L, B_TOP, 1.0, LIME, LIME_L, 0.4); }
    // ---- the wings: thirteen storeys over the base at the front corners, their inner blocks two more ----
    for (int e = -1; e <= 1; e += 2) {
        const double uo = e * BU, ui = e * WU0, um = e * WIU;
        const Wall wf = wall_out(e < 0 ? uo : ui, -BV, e < 0 ? ui : uo, -BV, 0, -1);          // the front, s from its west end
        const Wall wo = wall_out(uo, -BV, uo, WV1, e, 0);                                      // the outer side, s from the front
        const Wall wi = wall_out(ui, -BV, ui, WV1, -e, 0);                                     // the inner side, over the deep setback
        const Wall wr = wall_out(e * TS_U[0], WV1, uo, WV1, 0, 1);                             // the rear, over the base's roof beside the tower
        const double lf = BU - WU0, ld = WV1 + BV, lr = BU - TS_U[0];
        lit_clear();
        deco(mb, wf, 0, lf, B_TOP, 13, FH, bays(0.5, lf - 0.5, e < 0 ? "SPSPS" : "SPSPS"), 0.9, 2.95, 0.38, LIME, LIME, TCD, BSEQ++, 0.22);
        deco(mb, wo, 0, ld, B_TOP, 13, FH, bays(0.5, ld - 0.5, "SPSPSPS"), 0.9, 2.95, 0.38, LIME, LIME, TCD, BSEQ++, 0.22);
        lit_band(B_TOP, B_TOP + 5 * FH);                                                       // floodlit from the setbacks' roofs
        deco(mb, wi, 0, WIV0 + BV, B_TOP, 13, FH, bays(0.5, WIV0 + BV - 0.2, "SSS"), 0.9, 2.95, 0.38, LIME, LIME, TCD, BSEQ++, 0.22);
        deco(mb, wi, WIV0 + BV, ld, B_TOP, 15, FH, bays(WIV0 + BV + 0.2, ld - 0.4, "SSSSS"), 0.9, 2.95, 0.38, LIME, LIME, TCD, BSEQ++, 0.22);
        deco(mb, wr, 0, lr, B_TOP, 13, FH, bays(0.4, lr - 0.4, "SS"), 0.9, 2.95, 0.38, LIME, LIME, TCD, BSEQ++, 0.22);
        lit_clear();
        // the wing's roof (outer part) and its parapets, Art Deco edged; the inner block's faces, roof and parapets
        const double ua = e < 0 ? uo : um, ub = e < 0 ? um : uo;
        flat(mb, ua, -BV, ub, WV1, W_TOP, TAR);
        flat(mb, e < 0 ? um : ui, -BV, e < 0 ? ui : um, WIV0, W_TOP, TAR);
        b_edge(mb, wf, 0, lf, W_TOP, 1.2); b_edge(mb, wo, 0, ld, W_TOP, 1.2); b_edge(mb, wr, 0, lr, W_TOP, 1.2);
        b_edge(mb, wi, 0, WIV0 + BV, W_TOP, 1.2);
        const Wall bn = wall_out(e < 0 ? um : ui, WIV0, e < 0 ? ui : um, WIV0, 0, -1);      // the inner block's front
        const Wall bo = wall_out(um, WIV0, um, WV1, e, 0);                                     // its outer side
        lit_band(W_TOP, W_TOP + 4 * FH);
        deco(mb, bn, 0, WIU - WU0, W_TOP, 2, FH, bays(0.4, WIU - WU0 - 0.4, "SS"), 0.9, 2.95, 0.38, LIME, LIME, TCD, BSEQ++, 0.2);
        deco(mb, bo, 0, WV1 - WIV0, W_TOP, 2, FH, bays(0.4, WV1 - WIV0 - 0.4, "SSSSS"), 0.9, 2.95, 0.38, LIME, LIME, TCD, BSEQ++, 0.2);
        lit_clear();
        flat(mb, e < 0 ? um : ui, WIV0, e < 0 ? ui : um, WV1, WI_TOP, TAR);
        b_edge(mb, bn, 0, WIU - WU0, WI_TOP, 1.2); b_edge(mb, bo, 0, WV1 - WIV0, WI_TOP, 1.2);
        b_edge(mb, wi, WIV0 + BV, ld, WI_TOP, 1.2);
    }
    // ---- the tower ----
    {   // stage A, from the base's roof to the 37th floor. Its north face shows in the deep setback over the base, over the inner
        // blocks and over the wings; floodlit in the setback and over the wings' roofs, its sides over the base's roof beside it
        const double hu = TS_U[0], v0 = TS_V0[0], v1 = TS_V1[0], L2 = 2 * hu;
        const Wall tn = wall_out(-hu, v0, hu, v0, 0, -1);
        Strips sn; sn.n = 0;
        { const double cw = 14.4; Strips a = bays(0.35, (L2 - cw) / 2, "SSS"), b = bays((L2 - cw) / 2, (L2 + cw) / 2, "PPP"), c = bays((L2 + cw) / 2, L2 - 0.35, "SSS");
          for (int i = 0; i < a.n; i++) sn.s[sn.n++] = a.s[i]; for (int i = 0; i < b.n; i++) sn.s[sn.n++] = b.s[i]; for (int i = 0; i < c.n; i++) sn.s[sn.n++] = c.s[i]; }
        lit_clear(); lit_band(B_TOP, B_TOP + 5 * FH); lit_band(W_TOP, WI_TOP + 4 * FH);
        deco(mb, tn, hu - WU0, hu + WU0, B_TOP, 27, FH, sn, 0.9, 2.95, 0.38, LIME, LIME, TCD, BSEQ++, 0.2);
        deco(mb, tn, hu - WIU, hu - WU0, WI_TOP, 12, FH, sn, 0.9, 2.95, 0.38, LIME, LIME, TCD, BSEQ++, 0.2);
        deco(mb, tn, hu + WU0, hu + WIU, WI_TOP, 12, FH, sn, 0.9, 2.95, 0.38, LIME, LIME, TCD, BSEQ++, 0.2);
        deco(mb, tn, 0, hu - WIU, W_TOP, 14, FH, sn, 0.9, 2.95, 0.38, LIME, LIME, TCD, BSEQ++, 0.2);
        deco(mb, tn, hu + WIU, L2, W_TOP, 14, FH, sn, 0.9, 2.95, 0.38, LIME, LIME, TCD, BSEQ++, 0.2);
        lit_clear(); lit_band(B_TOP, B_TOP + 5 * FH);
        b_stage(mb, hu, v0, v1, B_TOP, 27, false, false, true);
        lit_clear();
        b_stage(mb, hu, v0, v1, B_TOP, 27, false, true, false);
    }
    // stages B to D: set in at the 37th, 40th and 43rd floors, each setback's parapet edged with ornament; all floodlit (the
    // setbacks "upwardly lit by floodlights") [ASSUMED for 1950]
    lit_clear(); lit_band(T_B - 0.01, T_C); lit_band(T_C, T_D); lit_band(T_D, T_PAR + 3);
    for (int k = 1; k < 4; k++) {
        const double hu = TS_U[k], v0 = TS_V0[k], v1 = TS_V1[k], pu = TS_U[k - 1], pv0 = TS_V0[k - 1], pv1 = TS_V1[k - 1], y = TS_Y[k];
        // the setback's roof: the ring between the stage under and this one
        flat(mb, -pu, pv0, pu, v0, y, TAR); flat(mb, -pu, v1, pu, pv1, y, TAR);
        flat(mb, -pu, v0, -hu, v1, y, TAR); flat(mb, hu, v0, pu, v1, y, TAR);
        const Wall en = wall_out(-pu, pv0, pu, pv0, 0, -1), es = wall_out(-pu, pv1, pu, pv1, 0, 1), ew = wall_out(-pu, pv0, -pu, pv1, -1, 0), ee = wall_out(pu, pv0, pu, pv1, 1, 0);
        b_edge(mb, en, 0, 2 * pu, y, 1.0); b_edge(mb, es, 0, 2 * pu, y, 1.0); b_edge(mb, ew, 0, pv1 - pv0, y, 1.0); b_edge(mb, ee, 0, pv1 - pv0, y, 1.0);
        b_stage(mb, hu, v0, v1, y, 3, true, true, true);
    }
    {   // the top: the attic over the 45th floor, a band of carved panels, the hooded figures at the corners; the roof
        const double hu = TS_U[3], v0 = TS_V0[3], v1 = TS_V1[3];
        const Wall tw4[4] = {wall_out(-hu, v0, hu, v0, 0, -1), wall_out(hu, v0, hu, v1, 1, 0), wall_out(hu, v1, -hu, v1, 0, 1), wall_out(-hu, v1, -hu, v0, -1, 0)};
        for (int k = 0; k < 4; k++) {
            const Wall& w = tw4[k]; const double Lw = w.len;
            zrect(mb, w, 0, Lw, T_TOP, T_PAR, 0, LIME);
            zblock(mb, w, 0, Lw, T_PAR - 0.3, T_PAR, -0.4, 0.12, LIME_L, CLOSE);
            if (CLOSE) for (double x = 1.6; x < Lw - 1.2; x += 2.4) {
                zblock(mb, w, x - 0.8, x + 0.8, T_TOP + 0.35, T_PAR - 0.55, 0, 0.1, scale(LIME_L, 1.03), false);
                zblock(mb, w, x - 0.3, x + 0.3, T_TOP + 0.6, T_PAR - 0.8, 0.1, 0.2, scale(LIME_L, 0.95), false);
            }
            double nl; const Col hc = zc(LIME_L, T_TOP, nl);
            hooded(mb, w, 0.9, T_TOP - 4.2, T_PAR + 0.8, 1.3, 0.8, hc, nl);
        }
        const double in = 0.3, rv = (v0 + v1) / 2;
        hip(mb, -hu + in, hu - in, v0 + in, v1 - in, T_PAR - 0.4, -3.0, 3.0, rv, R_RIDGE, COPPER, 24);
        lit_clear();
        // the pedestal on the ridge: a stepped plinth of the stone's colour [ASSUMED], floodlit with the statue
        const Col pc = FL(LIME_L);
        box(mb, -3.2, 3.2, rv - 1.5, rv + 1.5, R_RIDGE - 0.6, R_RIDGE + 0.8, pc, pc, 2);
        box(mb, -1.6, 1.6, rv - 1.4, rv + 1.4, R_RIDGE + 0.8, R_RIDGE + 2.4, pc, pc, 2);
        box(mb, -1.15, 1.15, rv - 1.05, rv + 1.05, R_RIDGE + 2.4, PED1, pc, pc, 2);
        ceres(mb, 0, rv, 2);
    }
}
}   // namespace

// ============================================================================================================================
// The Chicago Temple Building
// ============================================================================================================================
namespace {
// The frame: u east along Washington Street, v south along Clark Street, centred on the outline (OpenStreetMap, 25.3 by 56.0 m:
// 83 by 184 ft). Heights [ESTIMATED from photographs; the storeys and the cross's height sourced]: the ground storey's shops to
// 5.6 m with the church's name over them; the 2nd floor's pointed windows; the cornice at 11.6; seventeen storeys of 3.6 m to a
// string course at 72.8, two more with pointed heads to the main roof at 80.0, a parapet of blind arcading and pinnacles. The
// tower on the north end: a square stage of 18.6 m to 97.0 with buttressed corners and pinnacles; a square stage of 14.6 m set
// in, the parsonage's three floors (finished January 1950), to 113.0, flying buttresses to the pinnacles; the octagonal lantern,
// the bell stage where the chimes of 1935 rang (the Sky Chapel of 1952 was built in it), to 131.0; the octagonal spire to 170.6;
// the cross to 173.1 (568 ft).
const double CT_U = 12.665, CT_V = 27.995;
const double CT_G = 5.6, CT_2 = 11.6, CT_FH = 3.6, CT_SC = CT_2 + 17 * CT_FH, CT_ROOF = CT_SC + 2 * CT_FH, CT_PAR = CT_ROOF + 2.4;
const double CT_T1 = 97.0, CT_T2 = 113.0, CT_T3 = 131.0, CT_TIP = 170.6, CT_CROSS = 173.1;
const double CT_TV = -16.0, CT_W1 = 9.3, CT_W2 = 7.3, CT_RO = 5.2, CT_RS = 4.8;          // the tower's centre (v), half widths; the lantern's and the spire's radii (to the faces)
const Col TLIME = K(0.60, 0.58, 0.535), TLIME_L = K(0.66, 0.645, 0.60), TDARK = K(0.15, 0.15, 0.15), TBRICK = K(0.46, 0.36, 0.30);
const Col STAIN[4] = {rgb(0.20, 0.06, 0.07), rgb(0.06, 0.09, 0.20), rgb(0.17, 0.13, 0.04), rgb(0.07, 0.14, 0.09)};
int TSEQ = 0;

// a Gothic gable standing up from a wall's top at y0: centred at s, hw half wide, its apex `rise` over y0; a slab from the face
// d0 back `th`, its coping along the slopes; close to, crockets up the slopes and a finial on the apex
void gable(MeshBuilder& mb, const Wall& w, double s, double hw, double y0, double rise, double d0, double th, Col c, Col cope, double nl = 1) {
    const double ya = y0 + rise, db = d0 - th;
    wtri(mb, w, s - hw, y0, s + hw, y0, s, ya, d0, c, nl);
    tri(mb, w.W(s - hw, y0, db), w.W(s + hw, y0, db), w.W(s, ya, db), scale(c, 0.8), w.n * -1.0, nl);
    face(mb, w.W(s - hw, y0, d0 + 0.06), w.W(s, ya, d0 + 0.06), w.W(s, ya, db), w.W(s - hw, y0, db), cope, UP * hw + w.t * -rise, nl);
    face(mb, w.W(s + hw, y0, d0 + 0.06), w.W(s, ya, d0 + 0.06), w.W(s, ya, db), w.W(s + hw, y0, db), scale(cope, 0.92), UP * hw + w.t * rise, nl);
    if (!CLOSE) return;
    const int n = (int)(rise / 0.75);
    for (int i = 1; i < n; i++) for (int e = -1; e <= 1; e += 2) {
        const double f = (double)i / n, cs = s + e * hw * (1 - f), cy = y0 + rise * f;
        tri(mb, w.W(cs, cy, d0 - 0.05), w.W(cs + e * 0.16, cy + 0.06, d0 - 0.05), w.W(cs + e * 0.02, cy + 0.34, d0 - 0.05), scale(cope, 1.05), w.n, nl);
    }
    wall_pinnacle(mb, w, s, d0 - th / 2, 0.32, ya - 0.3, ya + 0.35, ya + 1.15, cope, nl);
}
// an octagon's corner k about (u, v), r to its faces (corner 0 at the angle a0 + 22.5 degrees from the frame's east)
V3 oct(double u, double v, double r, int k, double y) { const double a = PI / 8 + PI / 4 * k, rc = r / m_cos(PI / 8); return P(u + rc * m_cos(a), v + rc * m_sin(a), y); }
// a sloping slab from a to b (a flying buttress's arch), th thick across, its top and its sides
void strut(MeshBuilder& mb, V3 a0, V3 a1, V3 b0, V3 b1, double th, Col c, double nl) {
    const V3 side = normalize(cross(b0 - a0, UP)) * (th / 2);
    face(mb, a1 - side, b1 - side, b1 + side, a1 + side, scale(c, 1.05), UP, nl);
    face(mb, a0 - side, b0 - side, b1 - side, a1 - side, scale(c, 0.9), side * -1.0, nl);
    face(mb, a0 + side, b0 + side, b1 + side, a1 + side, scale(c, 0.9), side, nl);
    face(mb, a0 - side, b0 - side, b0 + side, a0 + side, scale(c, 0.7), UP * -1.0, nl);
}
void temple(MeshBuilder& mb) {
    TSEQ = 0;
    const double L = 2 * CT_U, D = 2 * CT_V;
    const Wall wn = wall_out(-CT_U, -CT_V, CT_U, -CT_V, 0, -1);    // Washington Street (north), s from Clark Street
    const Wall ww = wall_out(-CT_U, -CT_V, -CT_U, CT_V, -1, 0);    // Clark Street (west), s from Washington Street
    const Wall we = wall_out(CT_U, -CT_V, CT_U, CT_V, 1, 0);       // the east wall, on the lot line, s from the north
    const Wall ws = wall_out(-CT_U, CT_V, CT_U, CT_V, 0, 1);       // the south wall, on the lot line, s from the west
    lit_clear();
    const double CP = 2.2;
    // ---- the base: the shops under the church's name; the 2nd floor's pointed windows; the cornice ----
    {
        const Wall* fr[2] = {&wn, &ww}; const double fl[2] = {L, D}; const int nb[2] = {4, 10};
        for (int f = 0; f < 2; f++) {
            const Wall& w = *fr[f]; const double Lw = fl[f], bw = (Lw - 2 * CP) / nb[f]; const int id = TSEQ++;
            // the ground storey: piers, shop windows; on Washington Street the offices' entrance (the middle bays), on Clark Street
            // the church's portal under a pointed arch (the 3rd bay from Washington Street) [positions ASSUMED]
            rect(mb, w, 0, CP, FY, CT_G, 0, TLIME); rect(mb, w, Lw - CP, Lw, FY, CT_G, 0, TLIME);
            for (int b = 0; b < nb[f]; b++) {
                const double a = CP + b * bw, c = a + bw, pa = a + 0.35, pc = c - 0.35;
                rect(mb, w, a, pa, FY, CT_G, 0, TLIME); rect(mb, w, pc, c, FY, CT_G, 0, TLIME);
                const bool portal = f == 1 && b == 3, door = f == 0 && b == 1;
                if (portal) {                                              // the portal: a deep pointed arch, its doors, lamps either side
                    rect(mb, w, pa, pc, FY, 0.4, 0, TLIME);
                    const double at[1] = {(a + c) / 2};
                    lancet_wall(mb, w, pa, pc, 0.4, CT_2 - 1.0, at, 1, (pc - pa) / 2 - 0.3, 0.4, 5.2, 8.9, 1.2, TLIME_L, A(K(0.14, 0.12, 0.10), 0.02));
                    rect(mb, w, pa, pc, CT_2 - 1.0, CT_2, 0, TLIME);
                    if (CLOSE) {
                        for (int r = 1; r <= 3; r++) {                     // the arch's orders: mouldings stepping out round it
                            const double hw = (pc - pa) / 2 - 0.3 + r * 0.22, m = at[0], ys = 5.2, ya = 8.9 + r * 0.35, d = r * 0.07;
                            block(mb, w, m - hw - 0.12, m - hw + 0.04, 0.4, ys, 0, d + 0.06, scale(TLIME_L, 1.0 + 0.02 * r), false);
                            block(mb, w, m + hw - 0.04, m + hw + 0.12, 0.4, ys, 0, d + 0.06, scale(TLIME_L, 1.0 + 0.02 * r), false);
                            face(mb, w.W(m - hw - 0.12, ys, d + 0.06), w.W(m, ya + 0.12, d + 0.06), w.W(m, ya - 0.06, d + 0.06), w.W(m - hw + 0.04, ys, d + 0.06), scale(TLIME_L, 1.05), w.n);
                            face(mb, w.W(m + hw + 0.12, ys, d + 0.06), w.W(m, ya + 0.12, d + 0.06), w.W(m, ya - 0.06, d + 0.06), w.W(m + hw - 0.04, ys, d + 0.06), scale(TLIME_L, 1.05), w.n);
                        }
                        const double hw = (pc - pa) / 2 + 0.25;                // a hood moulding over the arch
                        for (int e = -1; e <= 1; e += 2) block(mb, w, m_min(at[0], at[0] + e * hw), m_max(at[0], at[0] + e * hw), 9.55, 9.75, 0, 0.3, TLIME_L, true);
                        for (int q = 0; q < 2; q++) block(mb, w, at[0] - 1.6 + q * 1.65, at[0] - 0.05 + q * 1.65, 0.4, 3.6, -1.2, -1.1, K(0.20, 0.13, 0.08), false);
                        rect(mb, w, at[0] - 1.65, at[0] + 1.65, 3.6, 3.8, -1.1, K(0.25, 0.2, 0.14));
                        for (int e = -1; e <= 1; e += 2) { const double x = e < 0 ? pa - 0.2 : pc + 0.2; block(mb, w, x - 0.15, x + 0.15, 2.8, 3.6, 0, 0.35, K(0.2, 0.18, 0.14), true); rect(mb, w, x - 0.1, x + 0.1, 2.9, 3.5, 0.36, LAMPW); }
                    }
                    continue;
                }
                const double h = hash2(id * 37 + b, SEED + 3);
                if (door) opening(mb, w, pa, pc, FY, 3.9, 1.2, TLIME, A(K(0.15, 0.14, 0.12), 0.02));
                else { rect(mb, w, pa, pc, FY, 0.6, 0, TLIME); opening(mb, w, pa, pc, 0.6, 3.9, 0.3, TLIME, shopglass(h)); }
                rect(mb, w, pa, pc, 3.9, CT_G, 0, TLIME);
                // the 2nd floor: two pointed windows to a bay (the church's offices and the Dixon Chapel)
                const double at2[2] = {a + bw * 0.3, a + bw * 0.7};
                lancet_wall(mb, w, a, c, CT_G, CT_2 - 0.6, at2, 2, bw * 0.13, CT_G + 0.9, CT_G + 3.6, CT_G + 4.5, 0.3, TLIME, office(id, b, 1, 0.3));
                rect(mb, w, a, c, CT_2 - 0.6, CT_2, 0, TLIME);
            }
            rect(mb, w, 0, CP, CT_G, CT_2, 0, TLIME); rect(mb, w, Lw - CP, Lw, CT_G, CT_2, 0, TLIME);
            // the band of the name over the shops (the Methodist Episcopal Church became the Methodist Church in 1939: the wording
            // of 1950 ASSUMED), broken by the portal
            const double pa0 = f == 1 ? CP + 3 * bw : Lw, pa1 = f == 1 ? CP + 4 * bw : Lw;
            block(mb, w, 0, pa0, 4.1, 4.9, 0, 0.1, TLIME_L, true);
            if (pa1 < Lw) block(mb, w, pa1, Lw, 4.1, 4.9, 0, 0.1, TLIME_L, true);
            if (CLOSE) letters(mb, w, f == 0 ? Lw / 2 : pa0 / 2, 4.5, "FIRST METHODIST CHURCH", 0.5, 0.08, 1.2, scale(TLIME, 0.55), 0.12);
            block(mb, w, 0, Lw, CT_2 - 0.2, CT_2 + 0.45, 0, 0.35, TLIME_L, true);                          // the cornice
        }
        // the lot lines' walls below the offices: plain
        rect(mb, we, 0, D, FY, CT_2, 0, scale(TLIME, 0.92)); rect(mb, ws, 0, L, FY, CT_2, 0, scale(TLIME, 0.92));
    }
    // ---- the offices, 3rd to 21st floors: pairs of windows between the piers that run up unbroken; the lot lines' walls plain
    // but for a column of windows at each end [ASSUMED] ----
    {
        Strips sn; sn.n = 0; { Strips a = bays(CP, L - CP, "QQQQ", 1.25); for (int i = 0; i < a.n; i++) sn.s[sn.n++] = a.s[i]; }
        Strips sw2 = bays(CP, D - CP, "QQQQQQQQQQ", 1.25);
        const double fl = (CT_SC - 0.15 - (CT_2 + 0.45)) / 17, fe = (CT_ROOF - (CT_2 + 0.45)) / 19;
        deco(mb, wn, 0, L, CT_2 + 0.45, 17, fl, sn, 0.85, 2.9, 0.3, TLIME, TLIME, TLIME, TSEQ++, 0.2);
        deco(mb, ww, 0, D, CT_2 + 0.45, 17, fl, sw2, 0.85, 2.9, 0.3, TLIME, TLIME, TLIME, TSEQ++, 0.2);
        // the lot lines: brick, a column of windows at each end [ASSUMED]
        rect(mb, we, 6.0, D - 6.0, CT_2, CT_ROOF, 0, TBRICK); rect(mb, ws, 4.0, L - 4.0, CT_2, CT_ROOF, 0, TBRICK);
        rect(mb, we, 0, 6.0, CT_2, CT_2 + 0.45, 0, TBRICK); rect(mb, we, D - 6.0, D, CT_2, CT_2 + 0.45, 0, TBRICK);
        rect(mb, ws, 0, 4.0, CT_2, CT_2 + 0.45, 0, TBRICK); rect(mb, ws, L - 4.0, L, CT_2, CT_2 + 0.45, 0, TBRICK);
        { Strips a = bays(0.6, 5.4, "SS"), b = bays(D - 5.4, D - 0.6, "SS"), c = bays(0.5, 3.5, "S"), d = bays(L - 3.5, L - 0.5, "S");
          deco(mb, we, 0, 6.0, CT_2 + 0.45, 19, fe, a, 0.85, 2.9, 0.08, TBRICK, TBRICK, TBRICK, TSEQ++, 0.2);
          deco(mb, we, D - 6.0, D, CT_2 + 0.45, 19, fe, b, 0.85, 2.9, 0.08, TBRICK, TBRICK, TBRICK, TSEQ++, 0.2);
          deco(mb, ws, 0, 4.0, CT_2 + 0.45, 19, fe, c, 0.85, 2.9, 0.08, TBRICK, TBRICK, TBRICK, TSEQ++, 0.2);
          deco(mb, ws, L - 4.0, L, CT_2 + 0.45, 19, fe, d, 0.85, 2.9, 0.08, TBRICK, TBRICK, TBRICK, TSEQ++, 0.2); }
        // Gothic dress: a shaft up each pier between the pairs, from the cornice to the string course, its foot and its head
        // carved; a sunk panel with a pointed head in each spandrel [ASSUMED from photographs]
        if (CLOSE) for (int f = 0; f < 2; f++) {
            const Wall& w = f ? ww : wn; const Strips& st = f ? sw2 : sn; const double Lw = f ? D : L;
            for (int i = 0; i <= st.n; i++) {
                const double x = i == 0 ? CP * 0.55 : i == st.n ? Lw - CP * 0.55 : (st.s[i - 1].c + st.s[i - 1].w / 2 + st.s[i].c - st.s[i].w / 2) / 2;
                const double hw = i == 0 || i == st.n ? 0.45 : 0.17;
                block(mb, w, x - hw, x + hw, CT_2 + 0.45, CT_SC - 0.15, 0, 0.14, TLIME_L, false);
                block(mb, w, x - hw - 0.08, x + hw + 0.08, CT_2 + 0.45, CT_2 + 1.3, 0, 0.22, TLIME_L, true);
                wall_pinnacle(mb, w, x, 0.05, hw * 2 + 0.1, CT_SC + 0.35, CT_SC + 0.9, CT_SC + 2.0, TLIME_L);
            }
            for (int i = 0; i < st.n; i++) for (int j = 0; j < 17; j++) {                             // each pair's sill
                const double a = st.s[i].c - st.s[i].w / 2, c = st.s[i].c + st.s[i].w / 2, y = CT_2 + 0.45 + j * fl + 0.85;
                block(mb, w, a - 0.06, c + 0.06, y - 0.16, y, -0.3, 0.06, TLIME_L, true);
            }
            for (int i = 0; i < st.n; i++) for (int j = 0; j < 16; j++) {
                const double a = st.s[i].c - st.s[i].w / 2 + 0.2, c = st.s[i].c + st.s[i].w / 2 - 0.2, y0 = CT_2 + 0.45 + (j + 1) * fl - 0.62, y1 = y0 + 0.5;
                rect(mb, w, a, c, y0, y1, -0.27, scale(TLIME, 0.86));
                const double m = (a + c) / 2;
                wtri(mb, w, a + 0.1, y0 + 0.08, m, y1 - 0.04, a + 0.1, y1 - 0.04, -0.26, scale(TLIME, 1.05));
                wtri(mb, w, c - 0.1, y0 + 0.08, c - 0.1, y1 - 0.04, m, y1 - 0.04, -0.26, scale(TLIME, 1.05));
            }
        }
        // the string course over the 19th floor; the 20th and 21st floors, their windows' heads pointed, a band of blind tracery
        block(mb, wn, 0, L, CT_SC - 0.15, CT_SC + 0.35, 0, 0.3, TLIME_L, true);
        block(mb, ww, 0, D, CT_SC - 0.15, CT_SC + 0.35, 0, 0.3, TLIME_L, true);
        deco(mb, wn, 0, L, CT_SC + 0.35, 2, CT_FH - 0.175, sn, 0.7, 2.9, 0.3, TLIME, TLIME, TLIME, TSEQ++, 0.2);
        deco(mb, ww, 0, D, CT_SC + 0.35, 2, CT_FH - 0.175, sw2, 0.7, 2.9, 0.3, TLIME, TLIME, TLIME, TSEQ++, 0.2);
        if (CLOSE) for (int f = 0; f < 2; f++) {
            const Wall& w = f ? ww : wn; const Strips& st = f ? sw2 : sn;
            for (int i = 0; i < st.n; i++) for (int e = -1; e <= 1; e += 2) {                       // the pointed heads of the 21st floor's windows
                const double x = st.s[i].c + e * (st.s[i].w / 4 + 0.08), hw = st.s[i].w / 4 - 0.08, y = CT_ROOF - 0.62;
                wtri(mb, w, x - hw, y - 0.05, x + hw, y - 0.05, x, y + 0.55, -0.25, TLIME_L);
            }
        }
    }
    // ---- the main roof and its parapet: blind arcading, a pinnacle over each pier, taller ones at the corners ----
    flat(mb, -CT_U, -CT_V, CT_U, CT_V, CT_ROOF, K(0.25, 0.245, 0.23));
    {
        const Wall pw4[4] = {wn, wall_out(CT_U, -CT_V, CT_U, CT_V, 1, 0), wall_out(CT_U, CT_V, -CT_U, CT_V, 0, 1), wall_out(-CT_U, CT_V, -CT_U, -CT_V, -1, 0)};
        for (int k = 0; k < 4; k++) {
            const Wall& w = pw4[k]; const double Lw = w.len; const bool front = k == 0 || k == 3;
            parapet(mb, w, 0, Lw, CT_ROOF, 2.4, TLIME, TLIME_L, 0.45);
            if (!CLOSE || !front) continue;
            const int na = (int)(Lw / 1.3);
            for (int i = 0; i < na; i++) {                                                          // the blind arcade
                const double a = Lw * i / na + 0.15, b = Lw * (i + 1) / na - 0.15, m = (a + b) / 2;
                rect(mb, w, a, b, CT_ROOF + 0.3, CT_ROOF + 1.4, -0.12, scale(TLIME, 0.8));
                wtri(mb, w, a, CT_ROOF + 1.4, b, CT_ROOF + 1.4, m, CT_ROOF + 1.95, -0.12, scale(TLIME, 0.8));
            }
            const double bw = (Lw - 2 * CP) / (k == 0 ? 4 : 10);
            for (int i = 1; i < (k == 0 ? 4 : 10); i++) wall_pinnacle(mb, w, CP + i * bw, -0.2, 0.55, CT_PAR - 0.3, CT_PAR + 0.9, CT_PAR + 2.6, TLIME_L);
        }
        const double cu[4] = {-CT_U, CT_U, CT_U, -CT_U}, cv[4] = {-CT_V, -CT_V, CT_V, CT_V};
        for (int k = 0; k < 4; k++) pinnacle(mb, cu[k] - (cu[k] > 0 ? 0.8 : -0.8), cv[k] - (cv[k] > 0 ? 0.8 : -0.8), 1.4, CT_ROOF, CT_PAR + 2.2, CT_PAR + 7.0, TLIME_L);
    }
    // ---- the tower ----
    const double tv = CT_TV;
    {   // the first stage: buttressed corners with pinnacles, two tall pointed windows to a face (the machinery's floors behind
        // louvres [ASSUMED])
        lit_clear();
        const double r = CT_W1, y0 = CT_ROOF, y1 = CT_T1;
        const Wall f4[4] = {wall_out(-r, tv - r, r, tv - r, 0, -1), wall_out(r, tv - r, r, tv + r, 1, 0), wall_out(r, tv + r, -r, tv + r, 0, 1), wall_out(-r, tv + r, -r, tv - r, -1, 0)};
        for (int k = 0; k < 4; k++) {
            const double at[2] = {2 * r * 0.32, 2 * r * 0.68};
            lancet_wall(mb, f4[k], 1.6, 2 * r - 1.6, y0, y1, at, 2, 1.25, y0 + 2.5, y1 - 4.2, y1 - 1.8, 0.5, TLIME, A(K(0.12, 0.12, 0.12), 1.0));
            rect(mb, f4[k], 0, 1.6, y0, y1, 0, TLIME); rect(mb, f4[k], 2 * r - 1.6, 2 * r, y0, y1, 0, TLIME);
            if (CLOSE) for (int i = 0; i < 2; i++) for (int q = 0; q < 6; q++) rect(mb, f4[k], at[i] - 1.15, at[i] + 1.15, y0 + 3.0 + q * 1.5, y0 + 3.15 + q * 1.5, -0.42, scale(TLIME, 0.7));
            gable(mb, f4[k], r, 3.2, y1, 3.4, 0.05, 0.6, TLIME, TLIME_L);
            parapet(mb, f4[k], 0, 2 * r, y1, 1.2, TLIME, TLIME_L, 0.4);
        }
        flat(mb, -r, tv - r, r, tv + r, y1, K(0.25, 0.245, 0.23));
        for (int k = 0; k < 4; k++) {                                                               // the corner buttresses and pinnacles
            const double su = k == 1 || k == 2 ? 1 : -1, sv = k >= 2 ? 1 : -1;
            box(mb, su * r - 1.0, su * r + 1.0, tv + sv * r - 1.0, tv + sv * r + 1.0, y0, y1 - 3.0, TLIME_L, TLIME_L);
            box(mb, su * r - 0.8, su * r + 0.8, tv + sv * r - 0.8, tv + sv * r + 0.8, y1 - 3.0, y1 + 1.0, TLIME_L, TLIME_L);
            pinnacle(mb, su * r, tv + sv * r, 1.3, y1 + 1.0, y1 + 4.0, y1 + 9.0, TLIME_L);
        }
    }
    // the stages above floodlit after dark (the church's card of about 1951: "Its spire, floodlighted at night")
    lit_clear(); lit_band(CT_T1 + 6.0, CT_T3); lit_band(CT_T3, CT_CROSS + 5);
    {   // the second stage, the parsonage: three floors of paired windows, a gable over each face, flying buttresses from the first
        // stage's pinnacles to its corners
        const double r = CT_W2, y0 = CT_T1, y1 = CT_T2;
        const Wall f4[4] = {wall_out(-r, tv - r, r, tv - r, 0, -1), wall_out(r, tv - r, r, tv + r, 1, 0), wall_out(r, tv + r, -r, tv + r, 0, 1), wall_out(-r, tv + r, -r, tv - r, -1, 0)};
        const Strips sp = bays(1.2, 2 * r - 1.2, "QQ", 1.0);
        for (int k = 0; k < 4; k++) {
            deco(mb, f4[k], 0, 2 * r, y0, 3, (y1 - y0 - 1.6) / 3, sp, 1.2, 4.0, 0.35, TLIME, TLIME, TLIME, TSEQ++, 0.6, 3);
            zrect(mb, f4[k], 0, 2 * r, y1 - 1.6, y1, 0, TLIME);
            double nl; const Col gc = zc(TLIME, y1 + 1, nl), cc = zc(TLIME_L, y1 + 1, nl);
            gable(mb, f4[k], r, 2.6, y1 - 0.6, 3.2, 0.1, 0.5, gc, cc, nl);
        }
        double nl; const Col tc = zc(TLIME_L, y1, nl);
        for (int k = 0; k < 4; k++) {
            const double su = k == 1 || k == 2 ? 1 : -1, sv = k >= 2 ? 1 : -1;
            pinnacle(mb, su * r, tv + sv * r, 1.0, y1 - 2.0, y1 + 1.5, y1 + 5.0, tc, nl);
            const V3 a0 = P(su * CT_W1, tv + sv * CT_W1, CT_T1 + 2.6), a1 = P(su * CT_W1, tv + sv * CT_W1, CT_T1 + 4.2);
            const V3 b0 = P(su * (r + 0.4), tv + sv * (r + 0.4), y0 + 9.0), b1 = P(su * (r + 0.4), tv + sv * (r + 0.4), y0 + 11.0);
            strut(mb, a0, a1, b0, b1, 0.7, tc, nl);
        }
        face(mb, P(-r, tv - r, y1), P(r, tv - r, y1), P(r, tv + r, y1), P(-r, tv + r, y1), K(0.25, 0.245, 0.23), UP);
    }
    {   // the lantern: eight faces, each a tall pointed opening with louvres (the bells behind them), a gable over it, pinnacles at
        // the corners; flying buttresses from the second stage's corner pinnacles to its diagonal faces
        const double y0 = CT_T2, y1 = CT_T3;
        for (int k = 0; k < 4; k++) {
            const double su = k == 1 || k == 2 ? 1 : -1, sv = k >= 2 ? 1 : -1, d = CT_RO * 0.7071 + 0.3;
            double nl; const Col tc = zc(TLIME_L, y0 + 4, nl);
            strut(mb, P(su * CT_W2, tv + sv * CT_W2, y0 + 1.2), P(su * CT_W2, tv + sv * CT_W2, y0 + 2.6), P(su * d, tv + sv * d, y0 + 7.5), P(su * d, tv + sv * d, y0 + 9.0), 0.55, tc, nl);
        }
        for (int k = 0; k < 8; k++) {
            const V3 a = oct(0, tv, CT_RO, k, 0), b = oct(0, tv, CT_RO, k + 1, 0);
            double au = dot(a - C, E), av = dot(a - C, S), bu = dot(b - C, E), bv = dot(b - C, S);
            const Wall w = wall_out(au, av, bu, bv, (au + bu) / 2, (av + bv) / 2 - tv);
            const double Lw = w.len, at[1] = {Lw / 2};
            double nl; const Col wc = zc(TLIME, (y0 + y1) / 2, nl);
            lancet_wall(mb, w, 0, Lw, y0, y1, at, 1, Lw * 0.27, y0 + 2.0, y1 - 4.5, y1 - 2.2, 0.5, wc, A(K(0.07, 0.07, 0.07), 1.0), 1, nl);
            if (CLOSE) {
                for (int q = 0; q < 9; q++) rect(mb, w, Lw / 2 - Lw * 0.25, Lw / 2 + Lw * 0.25, y0 + 2.4 + q * 1.25, y0 + 2.55 + q * 1.25, -0.42, scale(wc, 0.75), nl);
                rect(mb, w, Lw / 2 - 0.09, Lw / 2 + 0.09, y0 + 2.0, y1 - 3.2, -0.3, scale(wc, 0.95), nl);                       // the mullion
                const double qy = y1 - 3.3, qr = 0.5;                                                                         // a quatrefoil in the head
                for (int e = 0; e < 4; e++) { const double ang = PI / 2 * e, cx = Lw / 2 + m_cos(ang) * 0.32, cy = qy + m_sin(ang) * 0.32;
                    wtri(mb, w, cx - qr * 0.5, cy, cx + qr * 0.5, cy, cx, cy + qr * 0.5, -0.28, scale(wc, 1.05), nl); wtri(mb, w, cx - qr * 0.5, cy, cx, cy - qr * 0.5, cx + qr * 0.5, cy, -0.28, scale(wc, 1.05), nl); }
            }
            gable(mb, w, Lw / 2, Lw * 0.36, y1 - 0.6, 3.0, 0.15, 0.5, wc, zc(TLIME_L, y1, nl), nl);
            block(mb, w, 0, Lw, y1 - 0.8, y1, 0, 0.2, zc(TLIME_L, y1, nl), true, nl);
            const V3 pc = oct(0, tv, CT_RO + 0.2, k, 0); double pu = dot(pc - C, E), pv = dot(pc - C, S);
            pinnacle(mb, pu, pv, 0.75, y1 - 3.0, y1 + 1.2, y1 + 4.6, zc(TLIME_L, y1, nl), nl);
            double nl2; const Col rc = zc(K(0.3, 0.29, 0.27), y1, nl2);
            tri(mb, P(0, tv, y1), oct(0, tv, CT_RO, k, y1), oct(0, tv, CT_RO, k + 1, y1), rc, UP, nl2);       // its top, round the spire's foot
        }
    }
    {   // the spire: an octagonal pyramid of stone, crockets up its edges, two bands, a lucarne on four of its faces; the cross
        const double y0 = CT_T3, y1 = CT_TIP; double nl; const Col sc = zc(TLIME_L, (y0 + y1) / 2, nl);
        const int nb = CLOSE ? 10 : 1;
        for (int k = 0; k < 8; k++) {
            const V3 a = oct(0, tv, CT_RS, k, y0), b = oct(0, tv, CT_RS, k + 1, y0), t = P(0, tv, y1);
            const V3 out = normalize(H(dot((a + b) * 0.5 - C, E), dot((a + b) * 0.5 - C, S) - tv)) + UP * 0.12;
            for (int i = 0; i < nb; i++) {                                                          // the courses, a shade lighter and darker by turns
                const double f0 = (double)i / nb, f1 = (double)(i + 1) / nb;
                if (i == nb - 1) tri(mb, mix(a, t, f0), mix(b, t, f0), t, scale(sc, 0.97 + 0.06 * (k % 2)), out, nl);
                else face(mb, mix(a, t, f0), mix(b, t, f0), mix(b, t, f1), mix(a, t, f1), scale(sc, (0.95 + 0.06 * (k % 2)) * (i % 2 ? 1.03 : 0.97)), out, nl);
            }
            if (!CLOSE) continue;
            const V3 dir = normalize(t - a), side = normalize(cross(dir, a - P(0, tv, y0)));
            for (double f = 0.05; f < 0.96; f += 0.03) {                                          // the crockets
                const V3 p = mix(a, t, f), o = normalize(H(dot(a - C, E), dot(a - C, S) - tv));
                tri(mb, p, p + o * (0.42 * (1 - f) + 0.12) + UP * 0.08, p + UP * 0.5, scale(sc, 1.08), side, nl);
                tri(mb, p, p + o * (0.42 * (1 - f) + 0.12) + UP * 0.08, p + UP * 0.5, scale(sc, 0.92), side * -1.0, nl);
            }
        }
        if (CLOSE) for (int bnd = 0; bnd < 3; bnd++) {                                            // the bands
            const double f = bnd == 2 ? 0.74 : bnd ? 0.52 : 0.28, y = y0 + (y1 - y0) * f, r = CT_RS * (1 - f) + 0.15;
            for (int k = 0; k < 8; k++) {
                const V3 a = oct(0, tv, r, k, y), b = oct(0, tv, r, k + 1, y);
                const V3 out = normalize(H(dot((a + b) * 0.5 - C, E), dot((a + b) * 0.5 - C, S) - tv));
                face(mb, a, b, b + UP * 0.5, a + UP * 0.5, scale(sc, 1.06), out, nl);
            }
        }
        if (CLOSE) for (int k = 1; k < 8; k += 2) {                                               // four lucarnes at the spire's foot
            const double ang = PI / 4 * k + PI / 4, cu = m_cos(ang), cv = m_sin(ang);
            const double rr = CT_RS * 0.98, yl = y0 + 1.6;
            const Wall w = Wall{P(cu * rr, tv + cv * rr, 0) + H(-cv, cu) * 0.9, H(cv, -cu), H(cu, cv), 1.8};
            rect(mb, w, 0, 1.8, yl, yl + 2.2, 0, sc, nl);
            face(mb, w.W(0, yl, 0), w.W(0, yl + 2.2, 0), w.W(0, yl + 2.2, -1.2), w.W(0, yl, -1.2), scale(sc, 0.9), w.t * -1.0, nl);
            face(mb, w.W(1.8, yl, 0), w.W(1.8, yl + 2.2, 0), w.W(1.8, yl + 2.2, -1.2), w.W(1.8, yl, -1.2), scale(sc, 0.9), w.t, nl);
            rect(mb, w, 0.45, 1.35, yl + 0.2, yl + 1.9, 0.03, A(K(0.08, 0.08, 0.08), 1.0));
            gable(mb, w, 0.9, 1.0, yl + 2.2, 1.6, 0.05, 1.6, sc, scale(sc, 1.05), nl);
        }
        if (CLOSE) for (int k = 0; k < 8; k += 2) {                                               // smaller lucarnes higher up, on the other four faces
            const double ang = PI / 4 * k + PI / 4, cu = m_cos(ang), cv = m_sin(ang), f = 0.40, yl = y0 + (y1 - y0) * f;
            const double rr = CT_RS * (1 - f) * 0.995;
            const Wall w = Wall{P(cu * rr, tv + cv * rr, 0) + H(-cv, cu) * 0.55, H(cv, -cu), H(cu, cv), 1.1};
            rect(mb, w, 0, 1.1, yl, yl + 1.4, 0, sc, nl);
            rect(mb, w, 0.3, 0.8, yl + 0.15, yl + 1.2, 0.03, A(K(0.08, 0.08, 0.08), 1.0));
            gable(mb, w, 0.55, 0.62, yl + 1.4, 1.0, 0.05, 1.0, sc, scale(sc, 1.05), nl);
        }
        // the cross, lit from within since 1925 (by President Coolidge's hand, the church's timeline)
        const Col xc = A(K(0.95, 0.93, 0.85), 0.47);
        box(mb, -0.14, 0.14, tv - 0.14, tv + 0.14, y1 - 0.3, CT_CROSS, xc, xc);
        box(mb, -0.75, 0.75, tv - 0.13, tv + 0.13, CT_CROSS - 1.15, CT_CROSS - 0.85, xc, xc);
        box(mb, -0.13, 0.13, tv - 0.75, tv + 0.75, CT_CROSS - 1.15, CT_CROSS - 0.85, xc, xc);
    }
    lit_clear();
}
}   // namespace

// ============================================================================================================================
// The LaSalle-Wacker Building
// ============================================================================================================================
namespace {
// The frame: u east along Wacker Drive, v south along LaSalle Street, centred on the outline (OpenStreetMap, 42.2 by 45.1 m).
// The plan [ESTIMATED from the orthophotograph and photographs]: an H, its two wings 15.3 m wide along the lot's east and west
// sides, the central bar between them from 12 m behind the Wacker Drive front to 17 m short of the rear, the "two deep interior
// window wells" open to the north and the south over a base of three storeys; the tower on the bar and over the wings' inner
// halves. Heights and the tower's plan from the lidar survey of 2022 (Illinois State Geological Survey, Cook County surface
// model; over the street at LaSalle Street and Wacker Drive, 182.4 m): the wings' roofs 81.5 m; the tower 27.7 m east and west
// by 15.7 m to 135.1 m, its top two storeys a slab 6.7 m deep set back 4.3 m from the north and south faces, their roof 142.9 m;
// a penthouse on it to 146.9 m and a plinth to 151.7 m, on which the beacon stood: its lamp's top comes at the cited 512 ft
// (156.1 m), which the model had taken for the parapet (and the tower for 18 by 16 m). The mast over it to 165.5 (543 ft
// today). [ESTIMATED: the base to 14.6 m, the storeys' number and height within the measured levels: twenty of 3.35 m in the
// wings, sixteen of 3.35 m and two of 3.9 m in the tower]
const double LW_U = 21.105, LW_V = 22.55, LW_WU = 5.8, LW_BV0 = -10.5, LW_BV1 = 5.5, LW_TU = 13.85;
const int LW_NW = 20, LW_NT = 16;                    // storeys of the wings over the base, and of the tower over the wings below its top two
const double LW_B = 14.6, LW_FH = 3.345, LW_WT = LW_B + LW_NW * LW_FH, LW_TFH = 3.35, LW_SET = LW_WT + LW_NT * LW_TFH;      // (81.5, 135.1)
const double LW_TF2 = 3.9, LW_TT = LW_SET + 2 * LW_TF2, LW_PAR = LW_TT + 1.3, LW_IN = 4.3;     // the top two storeys, set back LW_IN north and south
const double LW_PH = 146.9, LW_BK = 150.8;           // the penthouse's roof; the beacon's stand from LW_BK + 0.6, its lamp's top at LW_BK + 5.3
const Col LLIME = K(0.62, 0.60, 0.555), LLIME_L = K(0.68, 0.665, 0.62), LGRAN = K(0.43, 0.43, 0.42), LBLACK = K(0.13, 0.13, 0.135), LSTEEL = K(0.32, 0.33, 0.34);
int LSEQ = 0;

void lw_base(MeshBuilder& mb, const Wall& w, double L, int nb, int door) {
    const int id = LSEQ++;
    const double cp = 1.4, bw = (L - 2 * cp) / nb;
    rect(mb, w, 0, cp, FY, LW_B, 0, LGRAN); rect(mb, w, L - cp, L, FY, LW_B, 0, LGRAN);
    for (int b = 0; b < nb; b++) {
        const double a = cp + b * bw, c = a + bw, pa = a + 0.5, pc = c - 0.5;
        rect(mb, w, a, pa, FY, LW_B, 0, LGRAN); rect(mb, w, pc, c, FY, LW_B, 0, LGRAN);
        if (b == door) {                                                            // the entrance: a tall opening, a grille of steel over the doors
            opening(mb, w, pa, pc, FY, 9.6, 1.4, LGRAN, A(K(0.15, 0.14, 0.12), 0.02));
            rect(mb, w, pa, pc, 9.6, LW_B, 0, LGRAN);
            if (CLOSE) {
                for (double x = pa + 0.3; x < pc - 0.1; x += 0.3) rect(mb, w, x - 0.03, x + 0.03, 3.4, 9.6, -1.3, LSTEEL);
                for (int r = 0; r < 5; r++) rect(mb, w, pa, pc, 3.6 + r * 1.2, 3.68 + r * 1.2, -1.28, LSTEEL);
                block(mb, w, pa, pc, 3.0, 3.4, -1.4, -1.0, LSTEEL, true);
                for (int e = -1; e <= 1; e += 2) { const double x = e < 0 ? pa - 0.25 : pc + 0.25; block(mb, w, x - 0.15, x + 0.15, 2.6, 3.5, 0, 0.35, LSTEEL, true); rect(mb, w, x - 0.1, x + 0.1, 2.7, 3.4, 0.36, LAMPW); }
            }
            continue;
        }
        const double h = hash2(id * 41 + b, SEED + 5);
        rect(mb, w, pa, pc, FY, 0.7, 0, LGRAN);
        opening(mb, w, pa, pc, 0.7, 4.6, 0.3, LGRAN, shopglass(h));
        rect(mb, w, pa, pc, 4.6, 6.4, 0, LGRAN);
        opening(mb, w, pa, pc, 6.4, 9.6, 0.3, LGRAN, office(id, b, 0, 0.3));
        rect(mb, w, pa, pc, 9.6, 10.6, 0, LGRAN);
        opening(mb, w, pa, pc, 10.6, 13.6, 0.3, LGRAN, office(id, b, 1, 0.3));
        rect(mb, w, pa, pc, 13.6, LW_B, 0, LGRAN);
        if (CLOSE) { rect(mb, w, pa, pc, 4.55, 4.65, 0.02, LSTEEL); rect(mb, w, (pa + pc) / 2 - 0.04, (pa + pc) / 2 + 0.04, 0.7, 4.6, -0.27, LSTEEL); }
    }
    block(mb, w, 0, L, LW_B - 0.3, LW_B + 0.3, 0, 0.2, LLIME_L, true);
}
// the parapet over the wings: a coping, carved panels between the piers' heads [ASSUMED from photographs]
void lw_parapet(MeshBuilder& mb, const Wall& w, double s0, double s1, double y, double h) {
    parapet(mb, w, s0, s1, y, h, LLIME, LLIME_L, 0.4);
    if (!CLOSE) return;
    double nl; const Col c = zc(scale(LLIME_L, 1.03), y + h / 2, nl);
    for (double x = s0 + 1.2; x < s1 - 0.8; x += 2.4) zblock(mb, w, x - 0.5, x + 0.5, y + 0.2, y + h - 0.35, 0, 0.1, c, false);
}
void lasalle_wacker(MeshBuilder& mb) {
    LSEQ = 0; GT = 1.3;
    const double L = 2 * LW_U, D = 2 * LW_V, WW = LW_U - LW_WU;
    const Wall wn = wall_out(-LW_U, -LW_V, LW_U, -LW_V, 0, -1);       // Wacker Drive (north), s from LaSalle Street
    const Wall ww = wall_out(-LW_U, -LW_V, -LW_U, LW_V, -1, 0);       // LaSalle Street (west), s from Wacker Drive
    const Wall we = wall_out(LW_U, -LW_V, LW_U, LW_V, 1, 0);          // the east side, s from the north
    const Wall ws = wall_out(-LW_U, LW_V, LW_U, LW_V, 0, 1);          // the rear (south), s from the west
    lit_clear();
    // ---- the base of three storeys over the lot: granite, the shops, the entrances on Wacker Drive and on LaSalle Street ----
    lw_base(mb, wn, L, 7, 3); lw_base(mb, ww, D, 8, 4); lw_base(mb, we, D, 8, -1); lw_base(mb, ws, L, 7, -1);
    // ---- the wings: piers running up unbroken, the windows in bands between, black panels between them ----
    for (int e = -1; e <= 1; e += 2) {
        const double uo = e * LW_U, ui = e * LW_WU;
        const Wall fn = wall_out(e < 0 ? uo : ui, -LW_V, e < 0 ? ui : uo, -LW_V, 0, -1);
        const Wall fs = wall_out(e < 0 ? uo : ui, LW_V, e < 0 ? ui : uo, LW_V, 0, 1);
        const Wall fo = e < 0 ? ww : we;
        const Wall fi = wall_out(ui, -LW_V, ui, LW_V, -e, 0);                 // its inner side, in the wells
        deco(mb, fn, 0, WW, LW_B, LW_NW, LW_FH, bays(0.5, WW - 0.5, "DDDDDDD", 1.05), 0.8, 2.9, 0.32, LLIME, LLIME, LBLACK, LSEQ++, 0.22);
        deco(mb, fs, 0, WW, LW_B, LW_NW, LW_FH, bays(0.5, WW - 0.5, "DDDDDDD", 1.05), 0.8, 2.9, 0.32, LLIME, LLIME, LBLACK, LSEQ++, 0.2);
        deco(mb, fo, 0, D, LW_B, LW_NW, LW_FH, bays(0.5, D - 0.5, "DDDDDDDDDDDDDDDDDD", 1.05), 0.8, 2.9, 0.32, LLIME, LLIME, LBLACK, LSEQ++, 0.22);
        deco(mb, fi, 0, LW_BV0 + LW_V, LW_B, LW_NW, LW_FH, bays(0.4, LW_BV0 + LW_V - 0.4, "SSSS", 1.05), 0.8, 2.9, 0.25, LLIME, LLIME, LLIME, LSEQ++, 0.2);
        deco(mb, fi, LW_BV1 + LW_V, D, LW_B, LW_NW, LW_FH, bays(LW_BV1 + LW_V + 0.4, D - 0.4, "SSSSS", 1.05), 0.8, 2.9, 0.25, LLIME, LLIME, LLIME, LSEQ++, 0.2);
        // the inner side between the wells, over the bar's roof where the tower does not cover it: hidden under the tower
        flat(mb, e < 0 ? uo : ui, -LW_V, e < 0 ? ui : uo, LW_V, LW_WT, K(0.24, 0.235, 0.22));
        lw_parapet(mb, fn, 0, WW, LW_WT, 1.4); lw_parapet(mb, fs, 0, WW, LW_WT, 1.4); lw_parapet(mb, fo, 0, D, LW_WT, 1.4);
        lw_parapet(mb, fi, 0, LW_BV0 + LW_V, LW_WT, 1.4); lw_parapet(mb, fi, LW_BV1 + LW_V, D, LW_WT, 1.4);
    }
    // ---- the wells' floors over the base, and the bar's faces in them ----
    flat(mb, -LW_WU, -LW_V + 0.3, LW_WU, LW_BV0, LW_B + 0.3, K(0.26, 0.255, 0.24));
    flat(mb, -LW_WU, LW_BV1, LW_WU, LW_V - 0.3, LW_B + 0.3, K(0.26, 0.255, 0.24));
    parapet(mb, wn, LW_U - LW_WU, LW_U + LW_WU, LW_B + 0.3, 1.1, LGRAN, LLIME_L, 0.4);
    parapet(mb, ws, LW_U - LW_WU, LW_U + LW_WU, LW_B + 0.3, 1.1, LGRAN, LLIME_L, 0.4);
    {
        const Wall bn = wall_out(-LW_WU, LW_BV0, LW_WU, LW_BV0, 0, -1), bs = wall_out(-LW_WU, LW_BV1, LW_WU, LW_BV1, 0, 1);
        deco(mb, bn, 0, 2 * LW_WU, LW_B, LW_NW, LW_FH, bays(0.4, 2 * LW_WU - 0.4, "DDDD", 1.05), 0.8, 2.9, 0.32, LLIME, LLIME, LBLACK, LSEQ++, 0.22);
        deco(mb, bs, 0, 2 * LW_WU, LW_B, LW_NW, LW_FH, bays(0.4, 2 * LW_WU - 0.4, "DDDD", 1.05), 0.8, 2.9, 0.32, LLIME, LLIME, LBLACK, LSEQ++, 0.2);
    }
    // ---- the tower: over the wings' roofs, floodlit from them; its top two storeys set in at the corners, floodlit ----
    // [ASSUMED for 1950: "upward floodlighting" when new, its use then not verified]. The floodlights on the wings' roofs light
    // the shaft all the way up to the crown's own, fading as they go to some half at its top (before 0.2.53 only five storeys,
    // brightly, which left a dark band across the shaft under the lit crown)
    lit_clear(); lit_band(LW_WT, LW_SET - 2 * LW_TFH, 0.42); lit_band(LW_SET - 2 * LW_TFH, LW_PAR + 3);
    {
        const double hu = LW_TU, v0 = LW_BV0, v1 = LW_BV1;
        const Wall t4[4] = {wall_out(-hu, v0, hu, v0, 0, -1), wall_out(hu, v0, hu, v1, 1, 0), wall_out(hu, v1, -hu, v1, 0, 1), wall_out(-hu, v1, -hu, v0, -1, 0)};
        for (int k = 0; k < 4; k++) {
            const Wall& w = t4[k]; const double Lw = w.len;
            deco(mb, w, 0, Lw, LW_WT, LW_NT, LW_TFH, bays(0.6, Lw - 0.6, k % 2 ? "DDDDD" : "DDDDDDDDD", 1.05), 0.8, 2.9, 0.32, LLIME, LLIME, LBLACK, LSEQ++, 0.2);
            // the shoulders' parapets: the north and south faces' whole length, the ends' outer parts
            if (k % 2 == 0) lw_parapet(mb, w, 0, Lw, LW_SET, 1.2);
            else { lw_parapet(mb, w, 0, LW_IN, LW_SET, 1.2); lw_parapet(mb, w, Lw - LW_IN, Lw, LW_SET, 1.2); }
        }
        // the top two storeys: a slab the tower's whole length, set back from its north and south faces
        {
            const double a0 = v0 + LW_IN, a1 = v1 - LW_IN;
            const Wall s4[4] = {wall_out(-hu, a0, hu, a0, 0, -1), wall_out(hu, a0, hu, a1, 1, 0), wall_out(hu, a1, -hu, a1, 0, 1), wall_out(-hu, a1, -hu, a0, -1, 0)};
            for (int k = 0; k < 4; k++) {
                const Wall& w = s4[k]; const double Lw = w.len;
                deco(mb, w, 0, Lw, LW_SET, 2, LW_TF2, bays(0.6, Lw - 0.6, k % 2 ? "DD" : "DDDDDDDDD", 1.05), 0.8, 2.9, 0.32, LLIME, LLIME, LBLACK, LSEQ++, 0.2);
                lw_parapet(mb, w, 0, Lw, LW_TT, LW_PAR - LW_TT);
            }
            flat(mb, -hu, v0, hu, a0, LW_SET, K(0.24, 0.235, 0.22)); flat(mb, -hu, a1, hu, v1, LW_SET, K(0.24, 0.235, 0.22));
            flat(mb, -hu, a0, hu, a1, LW_TT, K(0.24, 0.235, 0.22));
            zbox(mb, -4.5, 4.5, (v0 + v1) / 2 - 2.2, (v0 + v1) / 2 + 2.2, LW_TT, LW_PH, LLIME, K(0.24, 0.235, 0.22));       // the penthouse
        }
        lit_clear();
        // the beacon: a steel stand on the roof, the lamp's drum (lit, a warm white [ASSUMED]: "visible 200 miles"), the mast over it with
        // a red lamp at its top [ASSUMED]; a mast stood there in 1950 (the photograph of 1950)
        const double vc = (v0 + v1) / 2;
        box(mb, -1.3, 1.3, vc - 1.3, vc + 1.3, LW_PH, LW_BK + 0.6, LLIME, LLIME);
        for (int k = 0; k < 4; k++) {
            const double su = k == 1 || k == 2 ? 1 : -1, sv = k >= 2 ? 1 : -1;
            box(mb, su * 0.9 - 0.09, su * 0.9 + 0.09, vc + sv * 0.9 - 0.09, vc + sv * 0.9 + 0.09, LW_BK + 0.6, LW_BK + 3.6, LSTEEL, LSTEEL);
        }
        if (CLOSE) for (int r = 0; r < 3; r++) box(mb, -0.95, 0.95, vc - 0.95, vc + 0.95, LW_BK + 1.2 + r * 0.8, LW_BK + 1.28 + r * 0.8, LSTEEL, LSTEEL);
        box(mb, -1.1, 1.1, vc - 1.1, vc + 1.1, LW_BK + 3.6, LW_BK + 3.8, LSTEEL, LSTEEL);
        const double yb[4] = {LW_BK + 3.8, LW_BK + 4.0, LW_BK + 5.1, LW_BK + 5.3}, rb[4] = {0.75, 0.85, 0.85, 0.5};
        lathe(mb, 0, vc, yb, rb, 4, CLOSE ? 12 : 6, 1.0, A(K(0.96, 0.92, 0.80), 0.59));
        const double ym[4] = {LW_BK + 5.3, LW_BK + 5.8, 164.9, 165.2}, rm[4] = {0.5, 0.14, 0.08, 0.08};
        lathe(mb, 0, vc, ym, rm, 4, CLOSE ? 8 : 4, 1.0, LSTEEL);
        box(mb, -0.16, 0.16, vc - 0.16, vc + 0.16, 165.2, 165.5, rgb(0.85, 0.08, 0.05, 0.59), rgb(0.85, 0.08, 0.05, 0.59));
    }
    lit_clear();
}
}   // namespace

void lasalle_towers_model(MeshBuilder& mb, const SkyTier& t, const SkyModel& m, V3 c, bool close, double foot) {
    (void)t;
    C = c; E = normalize(V3{m.ex, 0, m.ez}); S = V3{-E.z, 0, E.x}; FY = -m_max(foot, 0.3); CLOSE = close; SEED = m.building * 7 + 5;
    lit_clear(); GT = 1.0;
    if (m.kind == MODEL_BOARD_OF_TRADE) board_of_trade(mb);
    else if (m.kind == MODEL_CHICAGO_TEMPLE) temple(mb);
    else lasalle_wacker(mb);
    lit_clear();
}
