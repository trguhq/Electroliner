// Three of Milwaukee's tallest buildings as they stood in June 1950: Milwaukee City Hall (1895), the Wisconsin Telephone Company
// Building (1916, 1923, 1929) and the Wisconsin Tower (1930; the Mariner Tower until 1939) (MODEL_MKE_CITY_HALL,
// MODEL_WIS_TELEPHONE, MODEL_WIS_TOWER).
//  - Milwaukee City Hall (Henry C. Koch & Co., 1893-95), 200 East Wells Street: a wedge between Market Street (east), Water Street
//    (west, askew with the river), Kilbourn Avenue (north) and Wells Street, the tower in its point. The National Historic
//    Landmark nomination (2005) gives the fronts (south 57 ft 6 in and three bays, east 315 ft 4 1/2 in and west 327 ft 9 in, each
//    of nineteen bays with the tower's, north 112 ft 1 3/4 in and six bays; the central three bays and the northern three of the
//    long fronts stepped out, the north-west ones curved), the materials (gray granite, Berea sandstone to a cornice between the
//    2nd and 3rd floors, pink-brown St. Louis pressed brick and terra cotta for five storeys, slate roofs, the tower's roof copper
//    since 1923) and the tower stage by stage: polygonal corner piers, three recessed bays a side, the 8th-floor balcony, the dragon
//    frieze, the open bell chamber of grouped columns and arches, the bands of the 11th floor, the open balcony of the 12th, the
//    clock faces in Flemish gables on all four sides, the copper roof rising to a round cupola with balustrade and lantern, the
//    flagpole (393 ft from the sidewalk to its top; 353 ft to the lantern's). What differed in 1950: the two large central gables
//    stood truncated (cut down in the 1920s, rebuilt in the 1970s); the cast-iron cresting was still on the ridges (it fell in the
//    1950s); the steel chimney was gone (sold for scrap in 1943); the clock faces were the black steel ones with back-lit hour
//    marks put in after the fire of October 1929; the lighted sign of 1906 hung on the tower's south face (wood letters 42 in
//    high, each with fifteen 25-watt bulbs: the Milwaukee County Historical Society; "WELCOME" in the photograph of 1935, Wisconsin
//    Historical Society). The plan from OpenStreetMap's outline (way 66709384; the tower way 593478605) set on the street grid;
//    heights measured on the nomination's photographs of January 2004 (their verticals parallel), scaled on the 353 ft.
//  - The Wisconsin Telephone Company Building (Alexander C. Eschweiler; George A. Fuller Co.), 722 North Broadway: "an eighteen
//    story office building ... The main block is sixteen stories and from this rises a two story tower with a steeply pitched
//    copper clad hip roof. It was erected in three phases: floors 1-8 in 1916, floors 9-13 in 1923 and floors 14-18 in 1929",
//    russet-orange pressed brick and terra cotta in French Gothic dress, chamfered brick piers that end in "Gothicized lanterns
//    with pressed metal domes", smaller ones at the tower's four corners, a copper lantern on its roof; the first two floors a
//    carved limestone front with three arched entries until it was replaced with dark marble "in the 1950s" (the National
//    Register's East Side Commercial Historic District nomination, 1986). A U open to the east round a light court (the
//    orthophotograph; the county's air photograph of 1951 shows the same); 313 ft. The annex north of it (1953) did not exist.
//  - The Wisconsin Tower (Weary & Alford, 1929-30), 606 West Wisconsin Avenue at 6th Street: 22 storeys and 280 ft with the 35 ft
//    steel mast on its roof, "originally enclosed in glass and used as an airplane beacon"; Bedford limestone over two storeys
//    of polished stone with cast metal ornament, the piers set forward of the spandrels, no cornice, "the chamfered corners of the
//    eighteenth, nineteenth, and twentieth floors, and inset two top floors" (the state's Architecture and History Inventory,
//    41849). The tower stands on the south 20.7 m of its lot, a two-storey wing behind it along 6th Street (the orthophotograph
//    and the air photograph of 1951). The second, taller antenna mast of today and the balconies of 2005 are left out.
// Night: the offices' windows light one by one (the telephone exchange worked through the night: more of its windows lit); City
// Hall's clock dials and its sign's bulbs lit; the Wisconsin Tower's glazed mast lit from within [ASSUMED still so in 1950]. No
// floodlighting is on record for any of the three and none is shown. docs/DATA.md says what is ESTIMATED and what is ASSUMED.
#include "skyline.h"
#include "lettering.h"

namespace {
const V3 UP = {0, 1, 0};
V3 C, E, S;                     // the frame: its origin on the ground at the record's point; east and south along the street grid
double FY = -3;                 // how far the footings go down
bool CLOSE = true;              // close to: every window, the ornament; far off: the masses
int SEED = 1;
V3 P(double u, double v, double y) { return C + E * u + S * v + UP * y; }
V3 H(double du, double dv) { return E * du + S * dv; }
Col K(double r, double g, double b) { return rgb(r, g, b); }
Col A(Col c, double a) { c.a = (u8)(m_clamp(a, 0, 1) * 255 + 0.5); return c; }      // a lamp's threshold (gfx.h)

// a flat face, its normal from its diagonals, turned to look along `want`
void face(MeshBuilder& mb, V3 a, V3 b, V3 c, V3 d, Col col, V3 want) {
    V3 n = cross(c - a, d - b);
    if (dot(n, want) < 0) { V3 t = a; a = d; d = t; t = b; b = c; c = t; n = n * -1.0; }
    n = normalize(n);
    u32 i = mb.vert(a, n, col); mb.vert(b, n, col); mb.vert(c, n, col); mb.vert(d, n, col);
    mb.tri(i, i + 1, i + 2); mb.tri(i, i + 2, i + 3);
}
void tri(MeshBuilder& mb, V3 a, V3 b, V3 c, Col col, V3 want) {
    V3 n = cross(b - a, c - a);
    if (dot(n, want) < 0) { V3 t = b; b = c; c = t; n = n * -1.0; }
    n = normalize(n);
    mb.tri(mb.vert(a, n, col), mb.vert(b, n, col), mb.vert(c, n, col));
}
// a box in the frame, u0..u1 by v0..v1, y0 to y1: its four sides and its top
void box(MeshBuilder& mb, double u0, double u1, double v0, double v1, double y0, double y1, Col c, Col top) {
    face(mb, P(u0, v0, y0), P(u1, v0, y0), P(u1, v0, y1), P(u0, v0, y1), scale(c, 0.97), S * -1.0);
    face(mb, P(u0, v1, y0), P(u1, v1, y0), P(u1, v1, y1), P(u0, v1, y1), scale(c, 0.93), S);
    face(mb, P(u0, v0, y0), P(u0, v1, y0), P(u0, v1, y1), P(u0, v0, y1), scale(c, 0.90), E * -1.0);
    face(mb, P(u1, v0, y0), P(u1, v1, y0), P(u1, v1, y1), P(u1, v0, y1), c, E);
    face(mb, P(u0, v0, y1), P(u1, v0, y1), P(u1, v1, y1), P(u0, v1, y1), top, UP);
}
// a level face over the rectangle u0..u1 by v0..v1 at y
void lid(MeshBuilder& mb, double u0, double u1, double v0, double v1, double y, Col c) {
    face(mb, P(u0, v0, y), P(u1, v0, y), P(u1, v1, y), P(u0, v1, y), c, UP);
}
// a surface of revolution about the upright through (u, v): radii and heights from the bottom up, seg sides, smooth shaded
void lathe(MeshBuilder& mb, double u, double v, const double* rr, const double* yy, int np, int seg, Col col) {
    int v0 = mb.v.n, i0 = mb.io.n;
    auto at = [&](int j, int k) { double a = 2 * PI * k / seg; return P(u + rr[j] * m_cos(a), v + rr[j] * m_sin(a), yy[j]); };
    for (int j = 0; j + 1 < np; j++)
        for (int k = 0; k < seg; k++) {
            V3 p = at(j, k), q = at(j, k + 1), s2 = at(j + 1, k + 1), t = at(j + 1, k);
            V3 out = (p + q) * 0.5 - P(u, v, yy[j]); out.y = 0;
            const V3 want = out + UP * ((rr[j] - rr[j + 1]) * 2 + 0.01);
            if (rr[j + 1] < 0.001) tri(mb, p, q, s2, col, want); else if (rr[j] < 0.001) tri(mb, p, s2, t, col, want); else face(mb, p, q, s2, t, col, want);
        }
    mb.smooth(v0, i0);
}
// a regular prism of n sides about the upright through (u, v), r0 to its corners at y0 and r1 at y1 (0: a point), its first
// corner at the angle rot from the frame's east; flat sides, a shade apart, and a top where it is not a point
void ngon(MeshBuilder& mb, double u, double v, double r0, double r1, int n, double rot, double y0, double y1, Col c, bool top = true) {
    for (int k = 0; k < n; k++) {
        const double a0 = rot + 2 * PI * k / n, a1 = rot + 2 * PI * (k + 1) / n, am = (a0 + a1) / 2;
        const V3 p = P(u + r0 * m_cos(a0), v + r0 * m_sin(a0), y0), q = P(u + r0 * m_cos(a1), v + r0 * m_sin(a1), y0);
        const V3 p1 = P(u + r1 * m_cos(a0), v + r1 * m_sin(a0), y1), q1 = P(u + r1 * m_cos(a1), v + r1 * m_sin(a1), y1);
        const V3 want = H(m_cos(am), m_sin(am)) + UP * ((r0 - r1) / (m_abs(y1 - y0) + 1e-6));
        const Col cc = scale(c, 0.86 + 0.14 * (0.5 + 0.5 * m_cos(am - 0.9)));
        if (r1 < 0.001) tri(mb, p, q, p1, cc, want); else face(mb, p, q, q1, p1, cc, want);
        if (top && r1 >= 0.001) tri(mb, P(u, v, y1), p1, q1, scale(c, 1.04), UP);
    }
}
// a level disc of n sides about (u, v), r to its corners
void disc(MeshBuilder& mb, double u, double v, double r, int n, double y, Col c) {
    for (int k = 0; k < n; k++) { const double a0 = 2 * PI * k / n, a1 = 2 * PI * (k + 1) / n; tri(mb, P(u, v, y), P(u + r * m_cos(a0), v + r * m_sin(a0), y), P(u + r * m_cos(a1), v + r * m_sin(a1), y), c, UP); }
}
// a pole or post between two points (its four long faces), w square
void bar(MeshBuilder& mb, V3 a, V3 b, double w, Col c) {
    const V3 d = normalize(b - a);
    V3 p = cross(d, m_abs(d.y) > 0.9 ? V3{1, 0, 0} : UP); p = normalize(p) * (w / 2);
    const V3 q = normalize(cross(d, p)) * (w / 2);
    face(mb, a + p + q, b + p + q, b + p - q, a + p - q, c, p);
    face(mb, a - p + q, b - p + q, b - p - q, a - p - q, scale(c, 0.8), p * -1.0);
    face(mb, a + p + q, b + p + q, b - p + q, a - p + q, scale(c, 0.9), q);
    face(mb, a + p - q, b + p - q, b - p - q, a + p - q, scale(c, 0.7), q * -1.0);
}

// ---- walls ----
// A wall's plane: its foot at s = 0 on the ground of the frame, running along t, facing n (out of the building). Plans run
// clockwise as a map shows them (north up), so a wall from (u0, v0) to (u1, v1) faces to the left of its way.
struct Wall {
    V3 o, t, n; double len;
    V3 W(double s, double y, double d = 0) const { return o + t * s + UP * y + n * d; }
};
Wall wall(double u0, double v0, double u1, double v1) {
    double du = u1 - u0, dv = v1 - v0, l = m_sqrt(du * du + dv * dv);
    return Wall{P(u0, v0, 0), H(du / l, dv / l), H(dv / l, -du / l), l};
}
// the point of the frame a wall's point stands over
void uv_of(const Wall& w, double s, double d, double& u, double& v) { const V3 p = w.W(s, 0, d) - C; u = dot(p, E); v = dot(p, S); }
// a rectangle in the wall's plane, d out of it
void rect(MeshBuilder& mb, const Wall& w, double s0, double s1, double y0, double y1, double d, Col c) {
    face(mb, w.W(s0, y0, d), w.W(s1, y0, d), w.W(s1, y1, d), w.W(s0, y1, d), c, w.n);
}
// a triangle in the wall's plane, d out of it
void wtri(MeshBuilder& mb, const Wall& w, double s0, double y0, double s1, double y1, double s2, double y2, double d, Col c) {
    tri(mb, w.W(s0, y0, d), w.W(s1, y1, d), w.W(s2, y2, d), c, w.n);
}
// a block standing out of the wall from d0 to d1: its front, ends, top and (if `under`) its underside
void block(MeshBuilder& mb, const Wall& w, double s0, double s1, double y0, double y1, double d0, double d1, Col c, bool under = true) {
    rect(mb, w, s0, s1, y0, y1, d1, c);
    face(mb, w.W(s0, y0, d0), w.W(s0, y0, d1), w.W(s0, y1, d1), w.W(s0, y1, d0), scale(c, 0.86), w.t * -1.0);
    face(mb, w.W(s1, y0, d0), w.W(s1, y0, d1), w.W(s1, y1, d1), w.W(s1, y1, d0), scale(c, 0.86), w.t);
    face(mb, w.W(s0, y1, d0), w.W(s1, y1, d0), w.W(s1, y1, d1), w.W(s0, y1, d1), scale(c, 1.04), UP);
    if (under) face(mb, w.W(s0, y0, d0), w.W(s1, y0, d0), w.W(s1, y0, d1), w.W(s0, y0, d1), scale(c, 0.66), UP * -1.0);
}
// a parapet on the wall's top from y0 to y1, th thick: its face, its coping and its back toward the roof
void parapet(MeshBuilder& mb, const Wall& w, double s0, double s1, double y0, double y1, double th, Col c, Col cope) {
    rect(mb, w, s0, s1, y0, y1, 0, c);
    face(mb, w.W(s0, y1, -th), w.W(s1, y1, -th), w.W(s1, y1, 0.06), w.W(s0, y1, 0.06), cope, UP);
    face(mb, w.W(s0, y0, -th), w.W(s1, y0, -th), w.W(s1, y1, -th), w.W(s0, y1, -th), scale(c, 0.78), w.n * -1.0);
}
// a recess in the wall's face from s0 to s1, y0 to y1, `in` deep: its back (of colour back) and, close to, its reveals, head and sill
// (open: 1 it runs on below, without a sill; 2 it runs on above, without a head)
void recess(MeshBuilder& mb, const Wall& w, double s0, double s1, double y0, double y1, double in, Col wallc, Col back, double d = 0, int open = 0) {
    rect(mb, w, s0, s1, y0, y1, d - in, back);
    if (!CLOSE) return;
    face(mb, w.W(s0, y0, d), w.W(s0, y1, d), w.W(s0, y1, d - in), w.W(s0, y0, d - in), scale(wallc, 0.78), w.t);
    face(mb, w.W(s1, y0, d), w.W(s1, y1, d), w.W(s1, y1, d - in), w.W(s1, y0, d - in), scale(wallc, 0.78), w.t * -1.0);
    if (!(open & 2)) face(mb, w.W(s0, y1, d), w.W(s1, y1, d), w.W(s1, y1, d - in), w.W(s0, y1, d - in), scale(wallc, 0.58), UP * -1.0);
    if (!(open & 1)) face(mb, w.W(s0, y0, d), w.W(s1, y0, d), w.W(s1, y0, d - in), w.W(s0, y0, d - in), scale(wallc, 1.02), UP);
}
// What lies flat on a wall, d out of it and `up` layers up (gfx.h, marks): its two ends' marks m0 and m1
void laid(MeshBuilder& mb, const Wall& w, double s0, double s1, double y0, double y1, double d, int up, Col c, int m0, int m1) {
    const V3 n0 = marked(w.n, m0 ? m0 : up), n1 = marked(w.n, m1 ? m1 : up); const double q = d + 0.012 * up;
    u32 i = mb.vert(w.W(s0, y0, q), n0, c); mb.vert(w.W(s1, y0, q), n1, c); mb.vert(w.W(s1, y1, q), n1, c); mb.vert(w.W(s0, y1, q), n0, c);
    mb.tri(i, i + 1, i + 2); mb.tri(i, i + 2, i + 3);
}
// a plain patch lying flat on a wall, `up` layers up: a panel, a band, a mark on a dial
void flat(MeshBuilder& mb, const Wall& w, double s0, double s1, double y0, double y1, double d, int up, Col c) { laid(mb, w, s0, s1, y0, y1, d, up, c, 0, 0); }
// the same, a triangle or a four-sided patch of any shape (corners in the wall's s and y)
void ltri(MeshBuilder& mb, const Wall& w, double s0, double y0, double s1, double y1, double s2, double y2, double d, int up, Col c) {
    const V3 n = marked(w.n, up); const double q = d + 0.012 * up;
    V3 a = w.W(s0, y0, q), b = w.W(s1, y1, q), e = w.W(s2, y2, q);
    if (dot(cross(b - a, e - a), w.n) < 0) { const V3 t = b; b = e; e = t; }
    mb.tri(mb.vert(a, n, c), mb.vert(b, n, c), mb.vert(e, n, c));
}
void lquad(MeshBuilder& mb, const Wall& w, const double (*p)[2], double d, int up, Col c) {
    ltri(mb, w, p[0][0], p[0][1], p[1][0], p[1][1], p[2][0], p[2][1], d, up, c); ltri(mb, w, p[0][0], p[0][1], p[2][0], p[2][1], p[3][0], p[3][1], d, up, c);
}
// a pane's glass with a lamp of its own behind it: `share` of them lit of an evening, a few of those all night, no two alike
// (the red is the pane's shade, by which a lit one is brighter or dimmer: gfx.h)
Col glass(int id, double share, double late = 0.2) {
    const int k = id + SEED * 7919;
    const double h = hash2(977 + k * 13, k * 7 + 5), t = hash2(k * 31 + 7, k + 3), f = hash2(k, 91);
    Col c = {(u8)m_clamp(34 * (0.6 + 0.75 * f), 0, 62), 40, 46, 255};
    if (h < share) c.a = (u8)(255 * (t < late ? 0.04 + 0.1 * f : 0.22 + 0.6 * f));
    return c;
}
// a window's pane laid on a wall of colour wallc (the kind of its row: WIN_WORKS, WIN_HOUSE, WIN_FLAT, WIN_SHOP)
void pane(MeshBuilder& mb, const Wall& w, double s0, double s1, double y0, double y1, double d, int kind, Col g, Col wallc) {
    const int m = WIN_PANE + 2 * kind, far = w.t.z * w.n.x - w.t.x * w.n.z > 0 ? 1 : 0;
    const int wc = (int)(wallc.r * 31 / 255.0 + 0.5) << 11 | (int)(wallc.g * 63 / 255.0 + 0.5) << 5 | (int)(wallc.b * 31 / 255.0 + 0.5);
    laid(mb, w, s0, s1, y0, y1, d, 2, Col{g.r, (u8)(wc >> 8), (u8)(wc & 255), g.a}, m + 1 - far, m + far);
}
// a sash window: its pane and, close to, the meeting rail across it (nr - 1 bars) and nc - 1 upright bars
void window(MeshBuilder& mb, const Wall& w, double s0, double s1, double y0, double y1, double d, int kind, Col wallc, Col g, int nc = 1, int nr = 2) {
    pane(mb, w, s0, s1, y0, y1, d, kind, g, wallc);
    if (!CLOSE) return;
    const double b = 0.035;
    for (int i = 1; i < nc; i++) { const double x = s0 + (s1 - s0) * i / nc; laid(mb, w, x - b, x + b, y0, y1, d, 3, g, WIN_BAR + 1, WIN_BAR + 1); }
    for (int j = 1; j < nr; j++) { const double y = y0 + (y1 - y0) * j / nr; laid(mb, w, s0, s1, y - b, y + b, d, 3, g, WIN_BAR + 1, WIN_BAR + 1); }
}
// n windows side by side between s0 and s1 with mullions mw wide between them
void lights(MeshBuilder& mb, const Wall& w, double s0, double s1, double y0, double y1, double d, int n, double mw, Col wallc, int id, double share, int kind = WIN_FLAT) {
    const double lw = (s1 - s0 - (n - 1) * mw) / n;
    for (int i = 0; i < n; i++) { const double a = s0 + i * (lw + mw); window(mb, w, a, a + lw, y0, y1, d, kind, wallc, glass(id * 4 + i, share)); }
}
// A strip of a face that holds a column of windows: its centre along the wall, its width, and how many windows stand side by side in it
struct Bay { double c, w; int n; };
// Storeys of windows on a face from s0 to s1, from y0 up nfl storeys fh high: the wall (its piers) between the strips; each
// strip `rec` behind the face, its spandrels of colour sp, and in each storey its windows from `sill` to `head` over the floor.
// Far off: the wall, and in each strip a pane to every two storeys. (open: as a recess's, where storeys stand on storeys)
void storeys(MeshBuilder& mb, const Wall& w, double s0, double s1, double y0, int nfl, double fh, const Bay* b, int nb, double sill, double head,
             double rec, Col wallc, Col sp, int id, double share, double mw = 0.3, double d = 0, int open = 0) {
    if (nfl <= 0) return;
    const double y1 = y0 + nfl * fh;
    if (!CLOSE) {
        rect(mb, w, s0, s1, y0, y1, d, wallc);
        for (int i = 0; i < nb; i++) {
            if (b[i].c <= s0 || b[i].c >= s1) continue;
            for (int j = 0; j < nfl; j += 2) {
                const int k = j + 2 < nfl ? j + 2 : nfl;
                pane(mb, w, b[i].c - b[i].w / 2, b[i].c + b[i].w / 2, y0 + j * fh + sill * 0.8, y0 + (k - 1) * fh + head, d, WIN_FLAT, glass(id * 977 + i * 61 + j, share), wallc);
            }
        }
        return;
    }
    double s = s0;
    for (int i = 0; i < nb; i++) {
        if (b[i].c <= s0 || b[i].c >= s1) continue;
        const double a = b[i].c - b[i].w / 2, e = b[i].c + b[i].w / 2;
        if (a > s + 1e-6) rect(mb, w, s, a, y0, y1, d, wallc);
        s = e;
        if (rec > 0.01) recess(mb, w, a, e, y0, y1, rec, wallc, sp, d, open); else rect(mb, w, a, e, y0, y1, d, sp);
        for (int j = 0; j < nfl; j++)
            lights(mb, w, a + (rec > 0.01 ? 0 : 0.05), e - (rec > 0.01 ? 0 : 0.05), y0 + j * fh + sill, y0 + j * fh + head, d - rec, b[i].n, mw, sp, id * 977 + i * 61 + j, share);
    }
    if (s1 > s + 1e-6) rect(mb, w, s, s1, y0, y1, d, wallc);
}
// A round-arched opening in the wall's face: from y0 to the springing ys and a half round of radius hw over it, `in` deep, its
// back of colour fill; the wall's face round the head up to ys + hw (what is above is the caller's); close to, its reveals
void arch(MeshBuilder& mb, const Wall& w, double sc, double hw, double y0, double ys, double in, Col wallc, Col fill, double d = 0) {
    const int n = CLOSE ? 8 : 4;
    rect(mb, w, sc - hw, sc + hw, y0, ys, d - in, fill);
    for (int i = 0; i < n; i++) {
        const double a0 = PI * i / n, a1 = PI * (i + 1) / n;
        const double x0 = sc + hw * m_cos(a0), z0 = ys + hw * m_sin(a0), x1 = sc + hw * m_cos(a1), z1 = ys + hw * m_sin(a1);
        tri(mb, w.W(sc, ys, d - in), w.W(x0, z0, d - in), w.W(x1, z1, d - in), fill, w.n);
        face(mb, w.W(x0, z0, d), w.W(x1, z1, d), w.W(x1, ys + hw, d), w.W(x0, ys + hw, d), wallc, w.n);
        if (CLOSE) face(mb, w.W(x0, z0, d), w.W(x1, z1, d), w.W(x1, z1, d - in), w.W(x0, z0, d - in), scale(wallc, 0.62), UP * -1.0 + w.t * (sc - (x0 + x1) / 2));
    }
    if (!CLOSE) return;
    face(mb, w.W(sc - hw, y0, d), w.W(sc - hw, ys, d), w.W(sc - hw, ys, d - in), w.W(sc - hw, y0, d - in), scale(wallc, 0.78), w.t);
    face(mb, w.W(sc + hw, y0, d), w.W(sc + hw, ys, d), w.W(sc + hw, ys, d - in), w.W(sc + hw, y0, d - in), scale(wallc, 0.78), w.t * -1.0);
    face(mb, w.W(sc - hw, y0, d), w.W(sc + hw, y0, d), w.W(sc + hw, y0, d - in), w.W(sc - hw, y0, d - in), scale(wallc, 1.02), UP);
}
// A gable standing on a wall's top at y0, centred at sc: a slab whose outline runs through the half widths p[i][0] at the heights
// p[i][1] over y0, from its foot up (a step is two points at one height; the last point its head); its front d0 out of the
// wall, th thick; its edges of colour cope
void gable(MeshBuilder& mb, const Wall& w, double sc, const double (*p)[2], int n, double y0, double d0, double th, Col c, Col cope) {
    for (int i = 0; i + 1 < n; i++) {
        const double w0 = p[i][0], h0 = y0 + p[i][1], w1 = p[i + 1][0], h1 = y0 + p[i + 1][1];
        if (h1 > h0 + 1e-6) {
            if (w1 < 1e-6) { wtri(mb, w, sc - w0, h0, sc + w0, h0, sc, h1, d0, c); tri(mb, w.W(sc - w0, h0, d0 - th), w.W(sc + w0, h0, d0 - th), w.W(sc, h1, d0 - th), scale(c, 0.8), w.n * -1.0); }
            else { face(mb, w.W(sc - w0, h0, d0), w.W(sc + w0, h0, d0), w.W(sc + w1, h1, d0), w.W(sc - w1, h1, d0), c, w.n);
                   face(mb, w.W(sc - w0, h0, d0 - th), w.W(sc + w0, h0, d0 - th), w.W(sc + w1, h1, d0 - th), w.W(sc - w1, h1, d0 - th), scale(c, 0.8), w.n * -1.0); }
        }
        for (int e = -1; e <= 1; e += 2) {      // the edge on either side: a slope's coping, a step's ledge
            const V3 look = h1 > h0 + 1e-6 ? w.t * (e * (h1 - h0)) + UP * (w0 - w1) : UP;
            if (m_abs(w0 - w1) < 1e-6 && h1 <= h0 + 1e-6) continue;
            face(mb, w.W(sc + e * w0, h0, d0), w.W(sc + e * w1, h1, d0), w.W(sc + e * w1, h1, d0 - th), w.W(sc + e * w0, h0, d0 - th), scale(cope, e > 0 ? 1.0 : 0.9), look);
        }
    }
    if (p[n - 1][0] > 1e-6) face(mb, w.W(sc - p[n - 1][0], y0 + p[n - 1][1], d0), w.W(sc + p[n - 1][0], y0 + p[n - 1][1], d0), w.W(sc + p[n - 1][0], y0 + p[n - 1][1], d0 - th), w.W(sc - p[n - 1][0], y0 + p[n - 1][1], d0 - th), cope, UP);
}
// a line of lettering on a wall, centred on sc, its feet at y0 (stroke lettering, lettering.h). A wall's s runs from right to
// left as one faces it (plans run clockwise), so the letters are set out against it
void letters(MeshBuilder& mb, const Wall& w0, double sc, double y0, const char* text, double height, double gap, double th, double d, Col c) {
    const Wall w = {w0.W(2 * sc, 0), w0.t * -1.0, w0.n, w0.len};       // (the same plane, measured the other way from twice sc: the middle stays where it is)
    const double u = height / 6; double W = -gap * u, gw;
    for (const char* p = text; *p; p++) { glyph(*p, gw); W += (gw + gap) * u; }
    double pen = sc - W / 2;
    for (const char* p = text; *p; p++) {
        const char* g = glyph(*p, gw); bool have = false; double pu = 0, pv = 0;
        for (; *g; g += (*g == ' ' ? 1 : 2)) {
            if (*g == ' ') { have = false; continue; }
            const double gu = pen + (g[0] - 'a') / 2.0 * u, gv = (g[1] - 'a') / 2.0 * u;
            if (have) {
                double du = gu - pu, dv = gv - pv; const double l = m_sqrt(du * du + dv * dv);
                if (l > 1e-6) { du /= l; dv /= l; const double hu = -dv * th / 2, hv = du * th / 2, eu = du * th / 2, ev = dv * th / 2;
                    face(mb, w.W(pu - eu - hu, y0 + pv - ev - hv, d), w.W(gu + eu - hu, y0 + gv + ev - hv, d), w.W(gu + eu + hu, y0 + gv + ev + hv, d), w.W(pu - eu + hu, y0 + pv - ev + hv, d), c, w.n); }
            }
            pu = gu; pv = gv; have = true;
        }
        pen += (gw + gap) * u;
    }
}
const Col LAMP = {250, 238, 200, 8};           // an electric lamp, on from dusk
}   // namespace

// ============================================================================================================================
// The Wisconsin Tower
// ============================================================================================================================
namespace {
// The frame: u east, v south, its origin the middle of the lot (OpenStreetMap, way 397811675: 20.6 m on Wisconsin Avenue, the
// south side, by 45.7 m on 6th Street, the east side). The tower is the south 20.7 m (the outline's own break in its east side,
// the orthophotograph, the county's air photograph of 1951); behind it a wing of two storeys. Heights [ESTIMATED from the
// storeys and the photographs but the 280 ft and the mast's 35 ft]: the two storeys of polished stone to 9.0 m; eighteen
// storeys of 3.3 m (the 3rd to the 20th) to 68.4, the corners cut off at 45 degrees through the 18th, 19th and 20th; the 21st
// floor set in, to 71.7; the 22nd, the machinery's, a smaller block to 74.7 (245 ft); the mast to 85.4 (280 ft).
const double WT_HU = 10.3, WT_VN = -22.85, WT_VS = 22.85, WT_VT = 2.15;
const double WT_B = 9.0, WT_FH = 3.3;
const double WT_Y18 = WT_B + 15 * WT_FH, WT_Y21 = WT_B + 18 * WT_FH, WT_Y22 = WT_Y21 + WT_FH, WT_TOP = 74.7, WT_TIP = 85.4;
const double WT_CH = 2.3, WT_IN = 1.3, WT_CH21 = 1.55;                // the corners' cut; how far the 21st floor stands in, and its own corners' cut
const double WT_SHARE = 0.13;                                         // offices lit of an evening [ASSUMED]
const Col WT_LIME = K(0.60, 0.575, 0.52), WT_LIME_D = K(0.52, 0.50, 0.455), WT_GRAN = K(0.25, 0.20, 0.185), WT_MARB = K(0.36, 0.25, 0.19),
          WT_BRONZE = K(0.23, 0.20, 0.14), WT_BRICK = K(0.47, 0.39, 0.33), WT_ROOF = K(0.21, 0.21, 0.21), WT_STEEL = K(0.19, 0.20, 0.21);

// the seven bays of a face L long: a window to each
int wt_bays(Bay* b, double L, int first = 0, int last = 6, double off = 0) {
    int n = 0;
    for (int i = first; i <= last; i++) b[n++] = Bay{L * (i + 0.5) / 7 - off, 1.55, 1};
    return n;
}
// the fins a face's piers end in over its parapet: one over each pier between s0 and s1 (pitch apart from the first), stepped
void wt_fins(MeshBuilder& mb, const Wall& w, double first, double pitch, int n, double y, double h) {
    if (!CLOSE) return;
    for (int i = 0; i < n; i++) {
        const double s = first + i * pitch;
        block(mb, w, s - 0.46, s + 0.46, y, y + h * 0.55, -0.35, 0.14, WT_LIME, true);
        block(mb, w, s - 0.24, s + 0.24, y + h * 0.55, y + h, -0.30, 0.14, WT_LIME, false);
    }
}
// the two storeys of polished stone along a street: n bays of `pitch` from s0, a shop window and a pair of windows over it in
// each; `door`: the bay of the entrance (-1: none), its grille of cast metal over the doors
void wt_base(MeshBuilder& mb, const Wall& w, double s0, int n, double pitch, int door, int id) {
    rect(mb, w, s0, s0 + n * pitch, FY, 0.5, 0, WT_GRAN);
    for (int b = 0; b < n; b++) {
        const double a = s0 + b * pitch, c = a + pitch, pa = a + 0.42, pc = c - 0.42, m = (a + c) / 2;
        rect(mb, w, a, pa, 0.5, WT_B, 0, WT_GRAN); rect(mb, w, pc, c, 0.5, WT_B, 0, WT_GRAN);
        if (b == door) {
            // the entrance: brown marble round a tall opening, the doors of bronze and glass, the grille of birds and flowers over them
            recess(mb, w, pa, pc, 0, 4.3, 0.9, WT_MARB, WT_BRONZE);
            rect(mb, w, pa, pc, FY, 0, 0, WT_GRAN);
            if (CLOSE) {
                for (int q = 0; q < 2; q++) pane(mb, w, m - 0.95 + q * 1.0, m - 0.05 + q * 1.0, 0.25, 2.5, -0.9, WIN_SHOP, A(K(0.13, 0.13, 0.12), 0.03), WT_BRONZE);
                block(mb, w, pa - 0.12, pa + 0.1, 0, 8.2, 0, 0.12, WT_MARB, false); block(mb, w, pc - 0.1, pc + 0.12, 0, 8.2, 0, 0.12, WT_MARB, false);
                for (int q = 0; q < 5; q++) block(mb, w, pa + 0.15 + q * (pc - pa - 0.3) / 5 + 0.05, pa + 0.15 + (q + 1) * (pc - pa - 0.3) / 5 - 0.05, 4.6, 8.0, 0, 0.12, scale(WT_BRONZE, q % 2 ? 1.2 : 0.95), false);
                flat(mb, w, m - 0.5, m + 0.5, 3.0, 3.5, -0.9, 1, LAMP);
            }
            rect(mb, w, pa, pc, 4.3, WT_B, 0, WT_MARB);
            continue;
        }
        rect(mb, w, pa, pc, 0.5, 0.75, 0, WT_GRAN);
        recess(mb, w, pa, pc, 0.75, 3.9, 0.25, WT_GRAN, WT_BRONZE);
        const double h = hash2(id * 37 + b, SEED + 3);
        pane(mb, w, pa + 0.08, pc - 0.08, 0.85, 3.8, -0.25, WIN_SHOP, A(K(0.14, 0.135, 0.12), 0.02 + 0.3 * h), WT_BRONZE);
        rect(mb, w, pa, pc, 3.9, 6.0, 0, WT_GRAN);
        if (CLOSE) flat(mb, w, pa, pc, 4.25, 4.75, 0, 1, WT_BRONZE);                                // the cast metal band over the shop windows
        recess(mb, w, pa, pc, 6.0, 8.2, 0.2, WT_GRAN, WT_BRONZE);
        lights(mb, w, pa + 0.06, pc - 0.06, 6.08, 8.12, -0.2, 2, 0.14, WT_BRONZE, id * 53 + b, 0.3);
        rect(mb, w, pa, pc, 8.2, WT_B, 0, WT_GRAN);
    }
    if (CLOSE) block(mb, w, s0, s0 + n * pitch, WT_B - 0.3, WT_B, 0, 0.1, WT_LIME_D, true);     // the belt over the base
}

void wisconsin_tower(MeshBuilder& mb) {
    const double HU = WT_HU, VT = WT_VT, VS = WT_VS, VN = WT_VN, L = 2 * HU, D = VS - VT;
    const Wall wn = wall(-HU, VT, HU, VT), we = wall(HU, VT, HU, VS), ws = wall(HU, VS, -HU, VS), ww = wall(-HU, VS, -HU, VT);
    // ---- the two storeys of polished stone: the tower's and the wing's along 6th Street; the lot lines' walls of common brick ----
    wt_base(mb, ws, 0, 7, L / 7, 3, 1);
    wt_base(mb, we, 0, 7, D / 7, -1, 2);
    {
        const Wall e2 = wall(HU, VN, HU, VT), n2 = wall(-HU, VN, HU, VN), w2 = wall(-HU, VT, -HU, VN);
        wt_base(mb, e2, 0, 8, (VT - VN) / 8, -1, 3);
        rect(mb, n2, 0, L, FY, WT_B + 0.6, 0, WT_BRICK); rect(mb, w2, 0, VT - VN, FY, WT_B + 0.6, 0, WT_BRICK);
        rect(mb, e2, 0, VT - VN, WT_B, WT_B + 0.6, 0, WT_LIME_D);
        Bay b4[4]; for (int i = 0; i < 4; i++) b4[i] = Bay{L * (i + 0.5) / 4, 1.4, 1};
        if (CLOSE) for (int i = 0; i < 4; i++) window(mb, n2, b4[i].c - 0.7, b4[i].c + 0.7, 5.9, 7.9, 0, WIN_FLAT, WT_BRICK, glass(900 + i, 0.2));
        lid(mb, -HU + 0.3, HU - 0.3, VN + 0.3, VT, WT_B, WT_ROOF);
        if (CLOSE) { box(mb, -HU + 1.5, -HU + 6.5, VN + 1.5, VN + 6.0, WT_B, WT_B + 2.6, WT_BRICK, WT_ROOF);         // a penthouse over the wing's stairs [ASSUMED]
                     face(mb, P(-HU + 0.3, VN + 0.3, WT_B), P(HU - 0.3, VN + 0.3, WT_B), P(HU - 0.3, VN + 0.3, WT_B + 0.6), P(-HU + 0.3, VN + 0.3, WT_B + 0.6), scale(WT_BRICK, 0.8), S);
                     face(mb, P(-HU + 0.3, VN + 0.3, WT_B), P(-HU + 0.3, VT, WT_B), P(-HU + 0.3, VT, WT_B + 0.6), P(-HU + 0.3, VN + 0.3, WT_B + 0.6), scale(WT_BRICK, 0.8), E);
                     face(mb, P(HU - 0.3, VN + 0.3, WT_B), P(HU - 0.3, VT, WT_B), P(HU - 0.3, VT, WT_B + 0.6), P(HU - 0.3, VN + 0.3, WT_B + 0.6), scale(WT_LIME_D, 0.8), E * -1.0); }
        // the tower's own west wall below the belt, on the lot line: the stone carried round [ASSUMED]
        rect(mb, ww, 0, D, FY, WT_B, 0, WT_LIME_D);
    }
    // ---- the shaft, the 3rd to the 17th floors: seven bays a face, the piers forward of the windows' strips; on the west, the
    // lot line's side, the three middle bays blank (the photographs) ----
    {
        const Wall* f4[4] = {&ws, &we, &wn, &ww}; const double fl[4] = {L, D, L, D};
        for (int k = 0; k < 4; k++) {
            Bay b[7]; int nb = wt_bays(b, fl[k]);
            if (k == 3) { b[2] = b[5]; b[3] = b[6]; nb = 4; }
            // the 3rd to the 5th floors of the street fronts: spandrels of cast metal, a crest over the 5th floor's windows
            const bool street = k < 2;
            if (street) storeys(mb, *f4[k], 0, fl[k], WT_B, 3, WT_FH, b, nb, 0.95, 2.85, 0.16, WT_LIME, WT_BRONZE, 10 + k, WT_SHARE, 0.3, 0, 2);
            storeys(mb, *f4[k], 0, fl[k], WT_B + (street ? 3 : 0) * WT_FH, 15 - (street ? 3 : 0), WT_FH, b, nb, 0.95, 2.85, 0.16, WT_LIME, WT_LIME_D, 20 + k, WT_SHARE, 0.3, 0, street ? 3 : 2);
            if (street && CLOSE) for (int i = 0; i < nb; i++) {
                const double y = WT_B + 3 * WT_FH;
                ltri(mb, *f4[k], b[i].c - 0.75, y - 0.42, b[i].c + 0.75, y - 0.42, b[i].c, y + 0.5, -0.16, 1, WT_BRONZE);
                ltri(mb, *f4[k], b[i].c - 0.42, y - 0.42, b[i].c + 0.42, y - 0.42, b[i].c, y + 0.95, -0.16, 3, scale(WT_BRONZE, 1.25));
            }
        }
    }
    // ---- the 18th to the 20th floors: the corners cut off; five bays a face and a window in each cut [ASSUMED] ----
    {
        const double c = WT_CH, y0 = WT_Y18, y1 = WT_Y21;
        const double pu[8] = {-HU + c, HU - c, HU, HU, HU - c, -HU + c, -HU, -HU}, pv[8] = {VT, VT, VT + c, VS - c, VS, VS, VS - c, VT + c};
        for (int k = 0; k < 8; k++) {
            const int j = (k + 1) % 8; const Wall w = wall(pu[k], pv[k], pu[j], pv[j]);
            if (k % 2 == 0) {
                const double full = k == 0 || k == 4 ? L : D; Bay b[7]; int nb = wt_bays(b, full, 1, 5, c);
                if (k == 6) { b[1] = b[4]; nb = 2; }
                storeys(mb, w, 0, w.len, y0, 3, WT_FH, b, nb, 0.95, 2.85, 0.16, WT_LIME, WT_LIME_D, 40 + k, WT_SHARE, 0.3, 0, 3);
                rect(mb, w, 0, w.len, y1, y1 + 0.5, 0, WT_LIME);
                wt_fins(mb, w, full / 7 - c, full / 7, 6, y1, 1.5);
            } else {
                const Bay b1[1] = {{w.len / 2, 1.3, 1}};
                storeys(mb, w, 0, w.len, y0, 3, WT_FH, b1, 1, 0.95, 2.85, 0.16, WT_LIME, WT_LIME_D, 40 + k, WT_SHARE, 0.3, 0, 3);
                rect(mb, w, 0, w.len, y1, y1 + 0.5, 0, WT_LIME);
                // the ledge the cut leaves on the floor below
                tri(mb, P(pu[k], pv[k], y0), P(pu[j], pv[j], y0), P(k == 1 || k == 3 ? HU : -HU, k == 1 || k == 7 ? VT : VS, y0), scale(WT_LIME, 1.04), UP);
            }
        }
    }
    // ---- the 21st floor, set in, its corners cut; the roof round it ----
    {
        const double c = WT_CH21, q = WT_IN, y0 = WT_Y21, y1 = WT_Y22, a = HU - q, n = VT + q, s = VS - q;
        { const double k = WT_CH, ru[8] = {-HU + k, HU - k, HU, HU, HU - k, -HU + k, -HU, -HU}, rv[8] = {VT, VT, VT + k, VS - k, VS, VS, VS - k, VT + k};
          for (int i = 0; i < 8; i++) tri(mb, P(0, (VT + VS) / 2, y0), P(ru[i], rv[i], y0), P(ru[(i + 1) % 8], rv[(i + 1) % 8], y0), WT_ROOF, UP); }
        const double pu[8] = {-a + c, a - c, a, a, a - c, -a + c, -a, -a}, pv[8] = {n, n, n + c, s - c, s, s, s - c, n + c};
        for (int k = 0; k < 8; k++) {
            const int j = (k + 1) % 8; const Wall w = wall(pu[k], pv[k], pu[j], pv[j]);
            if (k % 2 == 0) {
                const double full = k == 0 || k == 4 ? L : D; Bay b[7]; int nb = wt_bays(b, full, 1, 5, q + c);
                if (k == 6) { b[1] = b[4]; nb = 2; }
                storeys(mb, w, 0, w.len, y0, 1, WT_FH, b, nb, 0.95, 2.6, 0.16, WT_LIME, WT_LIME_D, 60 + k, WT_SHARE, 0.3, 0, 3);
                wt_fins(mb, w, 2 * full / 7 - q - c, full / 7, 4, y1 - 0.5, 1.5);
            } else rect(mb, w, 0, w.len, y0, y1, 0, WT_LIME);
            rect(mb, w, 0, w.len, y1, y1 + 0.45, 0, WT_LIME);
            tri(mb, P(0, (n + s) / 2, y1), P(pu[k], pv[k], y1), P(pu[j], pv[j], y1), WT_ROOF, UP);
        }
    }
    // ---- the 22nd floor: the elevators' machinery, a blank block; the mast ----
    const double mu = 0, mv = (VT + VS) / 2 - 0.8;
    {
        const double hu = 6.3, hv = 6.1;
        box(mb, mu - hu, mu + hu, mv - hv, mv + hv, WT_Y22, WT_TOP, WT_LIME, WT_ROOF);
        if (CLOSE) {
            const Wall f4[4] = {wall(mu - hu, mv - hv, mu + hu, mv - hv), wall(mu + hu, mv - hv, mu + hu, mv + hv), wall(mu + hu, mv + hv, mu - hu, mv + hv), wall(mu - hu, mv + hv, mu - hu, mv - hv)};
            for (int k = 0; k < 4; k++) {
                wt_fins(mb, f4[k], f4[k].len / 8, f4[k].len / 4, 4, WT_TOP - 1.0, 1.6);
                for (int i = 0; i < 3; i++) flat(mb, f4[k], f4[k].len * (i + 1) / 4 - 0.6, f4[k].len * (i + 1) / 4 + 0.6, WT_Y22 + 0.8, WT_TOP - 0.7, 0, 1, WT_LIME_D);      // louvred panels
            }
        }
    }
    {
        // The mast: 35 ft of steel on a plinth, tapering, "originally enclosed in glass and used as an airplane beacon"; shown
        // glazed and lit from within after dark [ASSUMED for 1950]
        const double y0 = WT_TOP + 0.5, y1 = WT_TIP - 1.6, r0 = 1.15, r1 = 0.55;
        box(mb, mu - 1.6, mu + 1.6, mv - 1.6, mv + 1.6, WT_TOP, y0, WT_LIME_D, WT_ROOF);
        const Col gl = {168, 178, 172, 96};                        // the glass, lit once it is dark
        const int nl = CLOSE ? 5 : 1;
        for (int i = 0; i < nl; i++) {
            const double f0 = (double)i / nl, f1 = (double)(i + 1) / nl, a = r0 + (r1 - r0) * f0, b = r0 + (r1 - r0) * f1, ya = y0 + (y1 - y0) * f0, yb = y0 + (y1 - y0) * f1;
            ngon(mb, mu, mv, a * 1.41421, b * 1.41421, 4, PI / 4, ya, yb, gl, false);
            if (CLOSE) for (int k = 0; k < 4; k++) {
                const double su = k == 1 || k == 2 ? 1 : -1, sv = k >= 2 ? 1 : -1, tu = k == 0 || k == 3 ? 1 : -1;
                bar(mb, P(mu + su * a, mv + sv * a, ya), P(mu + su * b, mv + sv * b, yb), 0.14, WT_STEEL);                                       // a leg
                if (k % 2 == 0) { bar(mb, P(mu - a, mv + sv * a, ya), P(mu + a, mv + sv * a, ya), 0.1, WT_STEEL); bar(mb, P(mu + tu * a, mv - a, ya), P(mu + tu * a, mv + a, ya), 0.1, WT_STEEL); }
            }
        }
        ngon(mb, mu, mv, r1 * 1.41421 + 0.12, 0.0, 4, PI / 4, y1, y1 + 0.9, WT_STEEL, false);
        bar(mb, P(mu, mv, y1 + 0.8), P(mu, mv, WT_TIP), 0.08, WT_STEEL);
    }
}
}   // namespace

// ============================================================================================================================
// The Wisconsin Telephone Company Building
// ============================================================================================================================
namespace {
// The frame: u east, v south, its origin the middle of the outline (OpenStreetMap, way 588834826: 37.3 m east-west by 36.0 m on
// Broadway, the west side and the main front). A U open to the east (the orthophotograph; the county's air photograph of 1951):
// a bar 13.5 m deep on Broadway, a wing 11.4 m wide along the north and the south lot lines, the light court between them
// [ESTIMATED from the orthophotograph], built over to the height of the two-storey base [ASSUMED]. Heights [ESTIMATED from the
// storeys but the 313 ft: sixteen storeys in the main block and two in the tower are the nomination's; a telephone exchange's
// storeys are tall]: the base's two storeys to 9.5 m; fourteen of 4.43 m to the main roof at 71.5; the parapet 72.9; the tower's
// two storeys to its eaves at 81.3; the copper hip roof's ridge 89.6; its lantern to 94.2 and the finial to 95.4 (313 ft). The
// tower 12.5 m deep by 22 m on the front [the orthophotograph]: the front's five middle bays; an end bay of 7 m either side.
const double TB_HU = 18.65, TB_HV = 18.0, TB_UB = -TB_HU + 13.5, TB_VW = 6.6;
const double TB_B = 9.5, TB_ROOF = 71.5, TB_FH = (TB_ROOF - TB_B) / 14, TB_PAR = 72.9, TB_Y9 = TB_B + 6 * TB_FH;
const double TB_TV = 11.0, TB_TU = -TB_HU + 12.5, TB_EAVE = 81.3, TB_RIDGE = 89.6, TB_FL = 94.2, TB_TIP = 95.4;
const double TB_SHARE = 0.30;                                         // rooms lit of an evening: an exchange worked all night [ASSUMED]
const Col TB_BRICK = K(0.44, 0.305, 0.22), TB_BRICK_D = K(0.37, 0.26, 0.195), TB_TC = K(0.58, 0.50, 0.385), TB_LIME = K(0.57, 0.55, 0.50), TB_LIME_D = K(0.47, 0.455, 0.42),
          TB_COPPER = K(0.27, 0.35, 0.30), TB_ROOFC = K(0.20, 0.20, 0.20), TB_COMMON = K(0.49, 0.41, 0.33), TB_DARK = K(0.08, 0.08, 0.08), TB_DOOR = K(0.22, 0.16, 0.10);

// A brick pier's lantern: an eight-sided shaft from y0 to y1 about (u, v), r to its corners; on it the lantern, eight openings
// between colonnettes under a dome of pressed metal, and a finial ("Gothicized lanterns with pressed metal domes")
void tb_lantern(MeshBuilder& mb, double u, double v, double r, double y0, double y1) {
    ngon(mb, u, v, r, r, 8, PI / 8, y0, y1, TB_BRICK, false);
    ngon(mb, u, v, r + 0.16, r + 0.16, 8, PI / 8, y1 - 0.35, y1, TB_TC, true);
    const double h = r * 1.7;
    ngon(mb, u, v, r * 0.72, r * 0.72, 8, PI / 8, y1, y1 + h, TB_DARK, false);
    if (CLOSE) for (int k = 0; k < 8; k++) { const double a = PI / 8 + PI / 4 * k, cu = u + r * 0.86 * m_cos(a), cv = v + r * 0.86 * m_sin(a); bar(mb, P(cu, cv, y1), P(cu, cv, y1 + h), r * 0.22, TB_TC); }
    ngon(mb, u, v, r + 0.1, r + 0.1, 8, PI / 8, y1 + h, y1 + h + 0.25, TB_TC, true);
    const double rr[5] = {r * 0.98, r * 0.92, r * 0.66, r * 0.3, 0.05}, yy[5] = {y1 + h + 0.25, y1 + h + 0.7, y1 + h + 1.25, y1 + h + 1.65, y1 + h + 1.85};
    lathe(mb, u, v, rr, yy, 5, CLOSE ? 10 : 6, TB_COPPER);
    bar(mb, P(u, v, y1 + h + 1.8), P(u, v, y1 + h + 2.7), 0.09, TB_COPPER);
}
// a storey band of a brick face: the label moulding of terra cotta over each strip's windows (close to)
void tb_labels(MeshBuilder& mb, const Wall& w, const Bay* b, int nb, double y0, int nfl, double head, double d = 0) {
    if (!CLOSE) return;
    for (int i = 0; i < nb; i++) for (int j = 0; j < nfl; j++) {
        const double y = y0 + j * TB_FH + head;
        block(mb, w, b[i].c - b[i].w / 2 - 0.18, b[i].c + b[i].w / 2 + 0.18, y, y + 0.22, d, d + 0.1, TB_TC, true);
        block(mb, w, b[i].c - b[i].w / 2 - 0.1, b[i].c + b[i].w / 2 + 0.1, y0 + j * TB_FH + 0.82, y0 + j * TB_FH + 1.0, d, d + 0.12, TB_TC, true);      // the sill
    }
}

void telephone(MeshBuilder& mb) {
    const double HU = TB_HU, HV = TB_HV, UB = TB_UB, VW = TB_VW, L = 2 * HV, Ls = 2 * HU;
    const Wall ww = wall(-HU, HV, -HU, -HV), wn = wall(-HU, -HV, HU, -HV), ws = wall(HU, HV, -HU, HV);
    const double SILL = 1.0, HEAD = 3.7;
    // ---- the Broadway front ----
    Bay fb[7]; fb[0] = Bay{3.6, 3.0, 2}; for (int i = 0; i < 5; i++) fb[1 + i] = Bay{7.0 + 4.4 * (i + 0.5), 3.0, 2}; fb[6] = Bay{L - 3.6, 3.0, 2};
    {
        // the two storeys of carved limestone that stood until the 1950s: "a high style French Gothic entry ... three main entries
        // recessed behind arched openings" in the middle bays; a tall window in each of the others [their form ASSUMED]
        rect(mb, ww, 0, L, FY, 0.9, 0, TB_LIME_D);
        double s = 0;
        for (int i = 0; i < 7; i++) {
            const double a = fb[i].c - 1.6, e = fb[i].c + 1.6;
            rect(mb, ww, s, a, 0.9, TB_B, 0, TB_LIME); s = e;
            const bool door = i >= 2 && i <= 4;
            if (door) {
                arch(mb, ww, fb[i].c, 1.6, 0.0, 3.9, 1.3, TB_LIME, TB_DARK);
                rect(mb, ww, a, e, 5.5, 5.9, 0, TB_LIME);
                if (CLOSE) {
                    for (int q = 0; q < 2; q++) block(mb, ww, fb[i].c - 1.3 + q * 1.35, fb[i].c - 0.05 + q * 1.35, 0.0, 2.7, -1.3, -1.2, TB_DOOR, false);
                    flat(mb, ww, fb[i].c - 1.3, fb[i].c + 1.3, 2.8, 3.6, -1.3, 1, A(K(0.16, 0.15, 0.13), 0.02));
                    const double gp[4][2] = {{2.0, 0}, {2.0, 0.25}, {1.8, 0.25}, {0, 2.1}};                 // a crocketed gable over the arch
                    gable(mb, ww, fb[i].c, gp, 4, 5.55, 0.22, 0.2, TB_LIME, scale(TB_LIME, 1.06));
                }
            } else {
                rect(mb, ww, a, e, 0.9, 1.3, 0, TB_LIME);
                recess(mb, ww, a, e, 1.3, 5.1, 0.35, TB_LIME, TB_LIME_D);
                lights(mb, ww, a + 0.1, e - 0.1, 1.4, 5.0, -0.35, 2, 0.2, TB_LIME_D, 700 + i, 0.5);
                rect(mb, ww, a, e, 5.1, 5.9, 0, TB_LIME);
            }
            recess(mb, ww, a, e, 5.9, 8.5, 0.3, TB_LIME, TB_LIME_D);
            lights(mb, ww, a + 0.1, e - 0.1, 6.0, 8.4, -0.3, 2, 0.2, TB_LIME_D, 720 + i, 0.5);
            rect(mb, ww, a, e, 8.5, TB_B, 0, TB_LIME);
        }
        rect(mb, ww, s, L, 0.9, TB_B, 0, TB_LIME);
        block(mb, ww, 0, L, TB_B - 0.55, TB_B, 0, 0.35, scale(TB_LIME, 1.05), true);
        // the 3rd to the 8th floors: paired windows in recessed strips between the piers, terra cotta labels and sills
        storeys(mb, ww, 0, 7.0, TB_B, 6, TB_FH, fb, 1, SILL, HEAD, 0.3, TB_BRICK, TB_BRICK_D, 100, TB_SHARE);
        storeys(mb, ww, 29.0, L, TB_B, 6, TB_FH, fb + 6, 1, SILL, HEAD, 0.3, TB_BRICK, TB_BRICK_D, 101, TB_SHARE);
        storeys(mb, ww, 7.0, 29.0, TB_B, 6, TB_FH, fb + 1, 5, SILL, HEAD, 0.3, TB_BRICK, TB_BRICK_D, 102, TB_SHARE, 0.3, 0, 2);
        tb_labels(mb, ww, fb, 7, TB_B, 6, HEAD);
        // the 9th floor's band of terra cotta spandrels across the five middle bays, where the balcony had been
        block(mb, ww, 7.0, 29.0, TB_Y9 - 0.25, TB_Y9 + 0.75, 0, 0.12, TB_TC, true);
        // the 9th to the 16th floors: the middle bays as below; the end bays' wall stands back, between eight-sided piers
        storeys(mb, ww, 7.0, 29.0, TB_Y9, 8, TB_FH, fb + 1, 5, SILL, HEAD, 0.3, TB_BRICK, TB_BRICK_D, 110, TB_SHARE, 0.3, 0, 3);
        tb_labels(mb, ww, fb + 1, 5, TB_Y9, 8, HEAD);
        for (int e = 0; e < 2; e++) {
            const double a = e ? 29.0 : 0, c = e ? L : 7.0;
            storeys(mb, ww, a, c, TB_Y9, 8, TB_FH, fb + (e ? 6 : 0), 1, SILL, HEAD, 0.25, TB_BRICK, TB_BRICK_D, 120 + e, TB_SHARE, 0.3, -0.5, 2);
            tb_labels(mb, ww, fb + (e ? 6 : 0), 1, TB_Y9, 8, HEAD, -0.5);
            face(mb, ww.W(a, TB_Y9, -0.5), ww.W(c, TB_Y9, -0.5), ww.W(c, TB_Y9, 0), ww.W(a, TB_Y9, 0), TB_TC, UP);
            rect(mb, ww, a, c, TB_ROOF, TB_PAR, -0.5, TB_BRICK);
            face(mb, ww.W(a, TB_PAR, -0.95), ww.W(c, TB_PAR, -0.95), ww.W(c, TB_PAR, -0.44), ww.W(a, TB_PAR, -0.44), TB_TC, UP);
            face(mb, ww.W(a, TB_ROOF, -0.95), ww.W(c, TB_ROOF, -0.95), ww.W(c, TB_PAR, -0.95), ww.W(a, TB_PAR, -0.95), scale(TB_BRICK, 0.78), ww.n * -1.0);
            // the pier at the corner and its lantern over the parapet; the pier by the tower runs on up as the tower's own
            const double cv = e ? -(HV - 0.85) : HV - 0.85;
            tb_lantern(mb, -HU + 0.85, cv, 1.25, TB_Y9, TB_PAR + 0.3);
        }
        // terra cotta strapwork in the spandrels of the top three floors (close to: a lighter panel under each pair)
        if (CLOSE) for (int i = 1; i <= 5; i++) for (int j = 5; j < 8; j++)
            flat(mb, ww, fb[i].c - 1.3, fb[i].c + 1.3, TB_Y9 + j * TB_FH - 0.55, TB_Y9 + j * TB_FH + 0.75, -0.3, 1, TB_TC);
    }
    // ---- the north and south faces: six bays between piers, windows in pairs and threes (the photographs); common brick was
    // not used here: both faces show the front's pressed brick ----
    for (int f = 0; f < 2; f++) {
        const Wall& w = f ? wn : ws;
        Bay b[6]; const double bw = Ls / 6;
        for (int i = 0; i < 6; i++) { const bool three = i == 1 || i == 4; b[i] = Bay{bw * (i + 0.5), three ? 4.5 : 3.0, three ? 3 : 2}; }
        rect(mb, w, 0, Ls, FY, 0.6, 0, TB_BRICK_D);
        storeys(mb, w, 0, Ls, 0.6, 1, 4.9, b, 6, 0.8, 3.8, 0.2, TB_BRICK, TB_BRICK_D, 200 + f, 0.4, 0.3, 0, 2);
        storeys(mb, w, 0, Ls, 5.5, 1, TB_B - 5.5, b, 6, 0.6, 3.2, 0.2, TB_BRICK, TB_BRICK_D, 210 + f, 0.4, 0.3, 0, 3);
        storeys(mb, w, 0, Ls, TB_B, 14, TB_FH, b, 6, SILL, HEAD, 0.2, TB_BRICK, TB_BRICK_D, 220 + f, TB_SHARE, 0.3, 0, 3);
        parapet(mb, w, 0, Ls, TB_ROOF, TB_PAR, 0.45, TB_BRICK, TB_TC);
        if (CLOSE) {
            for (int i = 1; i < 6; i++) {                                   // the piers between the bays, a stub over the parapet
                block(mb, w, bw * i - 0.5, bw * i + 0.5, TB_B, TB_PAR + 0.75, 0, 0.14, TB_BRICK, false);
                block(mb, w, bw * i - 0.62, bw * i + 0.62, TB_PAR + 0.75, TB_PAR + 1.0, -0.2, 0.2, TB_TC, true);
            }
            block(mb, w, 0, Ls, TB_B - 0.3, TB_B, 0, 0.1, TB_TC, true);
            for (int i = 0; i < 6; i++) block(mb, w, b[i].c - b[i].w / 2 - 0.15, b[i].c + b[i].w / 2 + 0.15, TB_B + 13 * TB_FH + HEAD, TB_B + 13 * TB_FH + HEAD + 0.3, 0, 0.12, TB_TC, true);
        }
    }
    // ---- the wings' east ends, the court's walls and the court's floor: common brick [windows ASSUMED] ----
    {
        const Wall en = wall(HU, -HV, HU, -VW), es = wall(HU, VW, HU, HV), ec = wall(HU, -VW, HU, VW);
        const Wall cn = wall(HU, -VW, UB, -VW), cw = wall(UB, -VW, UB, VW), cs = wall(UB, VW, HU, VW);
        const Bay b2[2] = {{(HV - VW) * 0.27, 2.6, 2}, {(HV - VW) * 0.73, 2.6, 2}};
        for (int e = 0; e < 2; e++) {
            const Wall& w = e ? es : en;
            rect(mb, w, 0, w.len, FY, TB_B, 0, TB_COMMON);
            storeys(mb, w, 0, w.len, TB_B, 14, TB_FH, b2, 2, SILL, HEAD, 0.1, TB_COMMON, TB_COMMON, 300 + e, TB_SHARE, 0.3, 0, 2);
            parapet(mb, w, 0, w.len, TB_ROOF, TB_PAR, 0.45, TB_COMMON, TB_TC);
        }
        rect(mb, ec, 0, ec.len, FY, TB_B, 0, TB_COMMON);
        lid(mb, UB, HU, -VW, VW, TB_B, TB_ROOFC);
        Bay b4[4]; for (int i = 0; i < 4; i++) b4[i] = Bay{(HU - UB) * (i + 0.5) / 4, 2.6, 2};
        const Bay b3[2] = {{2 * VW * 0.27, 2.6, 2}, {2 * VW * 0.73, 2.6, 2}};
        storeys(mb, cn, 0, cn.len, TB_B, 14, TB_FH, b4, 4, SILL, HEAD, 0.1, TB_COMMON, TB_COMMON, 310, TB_SHARE, 0.3, 0, 3);
        storeys(mb, cs, 0, cs.len, TB_B, 14, TB_FH, b4, 4, SILL, HEAD, 0.1, TB_COMMON, TB_COMMON, 311, TB_SHARE, 0.3, 0, 3);
        storeys(mb, cw, 0, cw.len, TB_B, 14, TB_FH, b3, 2, SILL, HEAD, 0.1, TB_COMMON, TB_COMMON, 312, TB_SHARE, 0.3, 0, 3);
        parapet(mb, cn, 0, cn.len, TB_ROOF, TB_PAR, 0.45, TB_COMMON, TB_TC); parapet(mb, cs, 0, cs.len, TB_ROOF, TB_PAR, 0.45, TB_COMMON, TB_TC);
        rect(mb, cw, 0, cw.len, TB_ROOF, TB_PAR, 0, TB_COMMON);
    }
    // ---- the roofs: the bar's and the wings'; penthouses over the elevators and stairs [ASSUMED from the orthophotograph] ----
    lid(mb, -HU, UB, -HV, HV, TB_ROOF, TB_ROOFC); lid(mb, UB, HU, -HV, -VW, TB_ROOF, TB_ROOFC); lid(mb, UB, HU, VW, HV, TB_ROOF, TB_ROOFC);
    if (CLOSE) { box(mb, HU - 7.5, HU - 1.0, -VW - 5.0, -VW - 0.6, TB_ROOF, TB_ROOF + 4.2, TB_COMMON, TB_ROOFC); box(mb, HU - 7.0, HU - 1.0, VW + 0.6, VW + 5.5, TB_ROOF, TB_ROOF + 4.2, TB_COMMON, TB_ROOFC); }
    // ---- the tower: two storeys over the front's five middle bays, the 18th floor's windows round-headed; a segmental bay on
    // its north and south faces; a pier and lantern at each corner; the copper hip roof and its lantern ----
    {
        const double TU = TB_TU, TV = TB_TV, y0 = TB_ROOF, fh = (TB_EAVE - 1.0 - y0) / 2;
        const Wall te = wall(TU, -TV, TU, TV), tn = wall(-HU, -TV, TU, -TV), ts = wall(TU, TV, -HU, TV);
        storeys(mb, ww, 7.0, 29.0, y0, 2, fh, fb + 1, 5, 1.0, 3.5, 0.3, TB_BRICK, TB_BRICK_D, 400, TB_SHARE, 0.3, 0, 1);
        if (CLOSE) for (int i = 1; i <= 5; i++) {                             // the round heads of the 18th floor's windows, in terra cotta
            const double y = y0 + fh + 3.5;
            for (int q = 0; q < 2; q++) { const double m = fb[i].c + (q ? 0.82 : -0.82); ltri(mb, ww, m - 0.68, y, m + 0.68, y, m, y + 0.62, -0.3, 1, TB_TC); }
            block(mb, ww, fb[i].c - 1.6, fb[i].c + 1.6, y0 + 3.5, y0 + 3.72, 0, 0.1, TB_TC, true);
        }
        Bay eb[5]; for (int i = 0; i < 5; i++) eb[i] = Bay{2 * TV * (i + 0.5) / 5, 2.6, 2};
        storeys(mb, te, 0, 2 * TV, y0, 2, fh, eb, 5, 1.0, 3.5, 0.15, TB_BRICK, TB_BRICK_D, 401, TB_SHARE, 0.3, 0, 1);
        for (int f = 0; f < 2; f++) {
            const Wall& w = f ? tn : ts; const double Lt = w.len, m = Lt / 2;
            rect(mb, w, 0, Lt, y0, y0 + 2 * fh, 0, TB_BRICK);
            // the bay: three faces standing out of the wall, two round-headed windows a storey
            const double hw = 2.4, dp = 0.75;
            face(mb, w.W(m - hw, y0 + 0.9, 0), w.W(m - hw + 0.7, y0 + 0.9, dp), w.W(m - hw + 0.7, y0 + 2 * fh - 0.2, dp), w.W(m - hw, y0 + 2 * fh - 0.2, 0), scale(TB_BRICK, 0.9), w.n - w.t);
            face(mb, w.W(m + hw, y0 + 0.9, 0), w.W(m + hw - 0.7, y0 + 0.9, dp), w.W(m + hw - 0.7, y0 + 2 * fh - 0.2, dp), w.W(m + hw, y0 + 2 * fh - 0.2, 0), scale(TB_BRICK, 0.9), w.n + w.t);
            rect(mb, w, m - hw + 0.7, m + hw - 0.7, y0 + 0.9, y0 + 2 * fh - 0.2, dp, TB_BRICK);
            face(mb, w.W(m - hw, y0 + 2 * fh - 0.2, 0), w.W(m - hw + 0.7, y0 + 2 * fh - 0.2, dp), w.W(m + hw - 0.7, y0 + 2 * fh - 0.2, dp), w.W(m + hw, y0 + 2 * fh - 0.2, 0), TB_TC, UP);
            face(mb, w.W(m - hw, y0 + 0.9, 0), w.W(m - hw + 0.7, y0 + 0.9, dp), w.W(m + hw - 0.7, y0 + 0.9, dp), w.W(m + hw, y0 + 0.9, 0), scale(TB_TC, 0.7), UP * -1.0);
            for (int j = 0; j < 2; j++) for (int q = 0; q < 2; q++) {
                const double c = m + (q ? 0.8 : -0.8), ya = y0 + j * fh + 1.5, yb = y0 + j * fh + 3.6;
                window(mb, w, c - 0.6, c + 0.6, ya, yb, dp, WIN_FLAT, TB_BRICK, glass(4100 + f * 8 + j * 2 + q, TB_SHARE));
                if (CLOSE) ltri(mb, w, c - 0.66, yb, c + 0.66, yb, c, yb + 0.6, dp, 1, TB_TC);
            }
            // a window either side of the bay
            for (int j = 0; j < 2; j++) for (int q = 0; q < 2; q++) { const double c = q ? Lt - 2.3 : 2.3; window(mb, w, c - 0.6, c + 0.6, y0 + j * fh + 1.2, y0 + j * fh + 3.5, 0, WIN_FLAT, TB_BRICK, glass(4200 + f * 8 + j * 2 + q, TB_SHARE)); }
        }
        // the corbelled frieze under the eaves
        const Wall* t4[4] = {&tn, &te, &ts, nullptr};
        for (int k = 0; k < 4; k++) {
            if (t4[k]) { rect(mb, *t4[k], 0, t4[k]->len, y0 + 2 * fh, TB_EAVE, 0, TB_BRICK); block(mb, *t4[k], 0, t4[k]->len, TB_EAVE - 0.7, TB_EAVE, 0, 0.3, TB_TC, true); }
            else { rect(mb, ww, 7.0, 29.0, y0 + 2 * fh, TB_EAVE, 0, TB_BRICK); block(mb, ww, 7.0, 29.0, TB_EAVE - 0.7, TB_EAVE, 0, 0.3, TB_TC, true); }
        }
        // the roof: copper, hipped, its ridge along the front; close to, the standing seams as panels a shade apart
        const double o = 0.35, u0 = -HU - o, u1 = TU + o, v0 = -TV - o, v1 = TV + o, um = (u0 + u1) / 2, rv = (v1 - v0) / 2 - (u1 - u0) / 2;
        const V3 a = P(u0, v0, TB_EAVE), b = P(u1, v0, TB_EAVE), c = P(u1, v1, TB_EAVE), d = P(u0, v1, TB_EAVE), r0 = P(um, -rv, TB_RIDGE), r1 = P(um, rv, TB_RIDGE);
        const int n = CLOSE ? 16 : 1;
        for (int i = 0; i < n; i++) {
            const double f0 = (double)i / n, f1 = (double)(i + 1) / n, sh = n > 1 ? (i % 2 ? 1.05 : 0.95) : 1.0;
            const double g0 = m_clamp((f0 * (v1 - v0) - (u1 - u0) / 2) / (2 * rv), 0, 1), g1 = m_clamp((f1 * (v1 - v0) - (u1 - u0) / 2) / (2 * rv), 0, 1);
            face(mb, mix(a, d, f0), mix(a, d, f1), mix(r0, r1, g1), mix(r0, r1, g0), scale(TB_COPPER, 0.90 * sh), E * -1.0 + UP * 0.6);
            face(mb, mix(b, c, f0), mix(b, c, f1), mix(r0, r1, g1), mix(r0, r1, g0), scale(TB_COPPER, 1.0 * sh), E + UP * 0.6);
        }
        tri(mb, a, b, r0, scale(TB_COPPER, 0.95), S * -1.0 + UP * 0.6); tri(mb, d, c, r1, scale(TB_COPPER, 0.88), S + UP * 0.6);
        lid(mb, u0, u1, v0, v1, TB_EAVE - 0.02, scale(TB_TC, 0.7));
        face(mb, P(u0, v0, TB_EAVE - 0.02), P(u1, v0, TB_EAVE - 0.02), P(u1, v1, TB_EAVE - 0.02), P(u0, v1, TB_EAVE - 0.02), scale(TB_TC, 0.6), UP * -1.0);
        // the lantern on the ridge: copper, eight-sided, open, under a spirelet ("Crowning the tower roof is a copper clad lantern")
        ngon(mb, um, 0, 1.25, 1.1, 8, PI / 8, TB_RIDGE - 1.2, TB_RIDGE + 0.8, TB_COPPER, true);
        ngon(mb, um, 0, 0.75, 0.75, 8, PI / 8, TB_RIDGE + 0.8, TB_RIDGE + 2.3, TB_DARK, false);
        if (CLOSE) for (int k = 0; k < 8; k++) { const double ang = PI / 8 + PI / 4 * k, cu = um + 0.95 * m_cos(ang), cv = 0.95 * m_sin(ang); bar(mb, P(cu, cv, TB_RIDGE + 0.8), P(cu, cv, TB_RIDGE + 2.3), 0.16, TB_COPPER); }
        ngon(mb, um, 0, 1.2, 1.2, 8, PI / 8, TB_RIDGE + 2.3, TB_RIDGE + 2.5, TB_COPPER, true);
        ngon(mb, um, 0, 1.05, 0.0, 8, PI / 8, TB_RIDGE + 2.5, TB_FL, TB_COPPER, false);
        bar(mb, P(um, 0, TB_FL - 0.3), P(um, 0, TB_TIP), 0.07, TB_COPPER);
        // the four corner piers with their lanterns, "smaller in scale" than the main block's
        for (int k = 0; k < 4; k++) {
            const double cu = k == 1 || k == 2 ? TU - 0.35 : -HU + 0.35, cv = k >= 2 ? TV - 0.35 : -(TV - 0.35);
            tb_lantern(mb, cu, cv, 0.95, cu < -HU + 1 ? TB_Y9 : TB_ROOF, TB_EAVE + 1.6);
        }
    }
}
}   // namespace

// ============================================================================================================================
// Milwaukee City Hall
// ============================================================================================================================
namespace {
// The frame: u east and v south along the street grid (Market Street and Kilbourn Avenue: 4.5 degrees off the compass), its origin
// the middle of the outline's bounding box (OpenStreetMap, way 66709384). The east wall lies on the grid at u = 14.95, the north
// wall at v = -47.9; the west wall runs askew with Water Street (u = -9.18 + 0.2627 (v + 2.86)); the tower, 17.5 m (57 ft 6 in)
// by 16.8 m, stands in the point about (8.22, 40.12), turned 4.5 degrees further (the outline's tower, way 593478605). The long
// fronts' middle three bays stand 0.7 to 0.8 m forward, the northern three as much (the north pavilion), those on the west
// curved [three flat faces here]. Bays: 5.38 m on the north front; on the east 4.7 m, the pavilions' 4.9 and 5.9; on the west
// 4.44 m south of the middle and 5.68 m north of it, the pavilions' 4.8 and 6 [from the outline: 3 + 5 + 3 + 5 + 3 = 19 bays].
// Heights [ESTIMATED: measured on the nomination's photographs of 2004, whose verticals are parallel, scaled on the 353 ft to the
// lantern's top]: the sandstone base's cornice 11.6 m; the arcades' heads 31.4; the 7th floor to 35.6; the main cornice 37.3; the
// flat roof 45.0; the north pavilion's roof 52.5 and its lantern 63; in the tower the 8th and 9th floors to 45.0, the dragon
// frieze, the bell chamber's floor 49.0 and its arches' crowns 59.1, the lion's head cornice and the 12th floor's balcony 67.5,
// the clocks' centres 76.4, the roof's eaves 81.2, the gables' heads 87, the cupola's gallery 98.9, the lantern to 103.5, its
// dome to 107.6 (353 ft); the flagpole to 119.8 (393 ft, sourced).
const double CH_VN = -47.9, CH_UE = 14.95, CH_PJ = 0.67;
const double CH_WU = -9.18, CH_WV = -2.86, CH_WK = 0.2627, CH_WL = 1.03393;     // the west wall's line; a metre across it is CH_WL along u
const double CH_TU = 8.22, CH_TV = 40.12, CH_TA = 4.5 * PI / 180, CH_HU = 8.75, CH_HV = 8.4;
const double CH_YB = 11.6, CH_YA = 31.4, CH_Y7 = 35.6, CH_YC = 37.3, CH_YF = 45.0, CH_YP = 52.5;
const double CH_PU = -1.3, CH_PV = -39.0;                                       // the north pavilion's lantern
const double CH_SHARE = 0.09;                                                   // offices lit of an evening [ASSUMED]
const Col CH_BRICK = K(0.40, 0.285, 0.24), CH_BRICK_D = K(0.33, 0.24, 0.205), CH_TC = K(0.45, 0.33, 0.27), CH_TC_L = K(0.50, 0.38, 0.31),
          CH_SAND = K(0.50, 0.47, 0.41), CH_SAND_D = K(0.41, 0.385, 0.34), CH_GRAN = K(0.42, 0.42, 0.42), CH_SLATE = K(0.24, 0.25, 0.28),
          CH_COPPER = K(0.31, 0.40, 0.35), CH_IRON = K(0.13, 0.13, 0.13), CH_DARK = K(0.07, 0.07, 0.07), CH_TAR = K(0.21, 0.21, 0.21);
double ch_west(double v) { return CH_WU + CH_WK * (v - CH_WV); }

// One bay of a front from s0 to s1: the sandstone base's round arch over the windows of the first two floors; four storeys of
// windows in a recess between brick piers under a round arch; the 7th floor's three lights between column mullions; the frieze
// and the cornice on its modillions. pav: a pavilion's bay (terra cotta spandrels). room: the bay's 3rd and 4th floors are one
// room's (the Common Council's chamber), whose windows light as one (room_lamp)
void ch_bay(MeshBuilder& mb, const Wall& w, double s0, double s1, bool pav, int id, int room = -1) {
    const double m = (s0 + s1) / 2, pw = 0.55, bw = 0.68, hw = (s1 - s0) / 2 - pw, hw2 = (s1 - s0) / 2 - bw;
    const double ys = m_min(7.4, CH_YB - 1.0 - hw), ys2 = CH_YA - 0.4 - hw2, fh = (CH_YA - CH_YB) / 4;
    const Col sp = pav ? CH_TC : CH_BRICK_D;
    if (!CLOSE) {
        rect(mb, w, s0, s1, FY, CH_YB, 0, CH_SAND); rect(mb, w, s0, s1, CH_YB, CH_YC, 0, CH_BRICK);
        rect(mb, w, s0, s1, CH_YB - 0.6, CH_YB, 0.2, scale(CH_SAND, 1.06)); rect(mb, w, s0, s1, CH_YC - 0.9, CH_YC, 0.5, CH_TC_L);
        pane(mb, w, m - hw, m + hw, 2.0, ys + hw * 0.6, 0, WIN_FLAT, glass(id * 97 + 1, CH_SHARE), CH_SAND);
        for (int j = 0; j < 2; j++) pane(mb, w, m - hw2, m + hw2, CH_YB + j * 2 * fh + 1.0, CH_YB + (j * 2 + 1) * fh + 3.6, 0, WIN_FLAT, glass(id * 97 + 2 + j, CH_SHARE), CH_BRICK);
        pane(mb, w, m - hw2, m + hw2, CH_YA + 0.9, CH_Y7 - 0.5, 0, WIN_FLAT, glass(id * 97 + 5, CH_SHARE), CH_BRICK);
        return;
    }
    // the base: granite to the basement windows' lintels, sandstone over it
    rect(mb, w, s0, s0 + pw, FY, 1.3, 0, CH_GRAN); rect(mb, w, s1 - pw, s1, FY, 1.3, 0, CH_GRAN); rect(mb, w, s0 + pw, s1 - pw, FY, 1.3, 0, CH_GRAN);
    rect(mb, w, s0, s0 + pw, 1.3, CH_YB - 0.6, 0, CH_SAND); rect(mb, w, s1 - pw, s1, 1.3, CH_YB - 0.6, 0, CH_SAND);
    arch(mb, w, m, hw, 1.3, ys, 0.55, CH_SAND, CH_SAND_D);
    rect(mb, w, s0 + pw, s1 - pw, ys + hw, CH_YB - 0.6, 0, CH_SAND);
    lights(mb, w, m - hw + 0.25, m + hw - 0.25, 2.1, 5.3, -0.55, 2, 0.25, CH_SAND_D, id * 97 + 1, CH_SHARE);
    lights(mb, w, m - hw + 0.25, m + hw - 0.25, 6.5, ys + hw * 0.45, -0.55, 2, 0.25, CH_SAND_D, id * 97 + 2, CH_SHARE);
    block(mb, w, m - hw, m + hw, 5.55, 6.0, -0.55, -0.4, CH_SAND, false);                         // the string course with its carved blocks
    block(mb, w, s0, s1, CH_YB - 0.6, CH_YB, 0, 0.38, scale(CH_SAND, 1.06), true);
    block(mb, w, s0 - 0.02, s0 + pw + 0.06, ys - 0.45, ys, 0, 0.1, scale(CH_SAND, 1.06), true); block(mb, w, s1 - pw - 0.06, s1 + 0.02, ys - 0.45, ys, 0, 0.1, scale(CH_SAND, 1.06), true);
    // the 3rd to the 6th floors
    rect(mb, w, s0, s0 + bw, CH_YB, CH_YA, 0, CH_BRICK); rect(mb, w, s1 - bw, s1, CH_YB, CH_YA, 0, CH_BRICK);
    arch(mb, w, m, hw2, CH_YB, ys2, 0.45, CH_BRICK, sp);
    rect(mb, w, s0 + bw, s1 - bw, ys2 + hw2, CH_YA, 0, CH_BRICK);
    for (int j = 0; j < 4; j++) {
        const double y0 = CH_YB + j * fh + 1.0, y1 = j < 3 ? CH_YB + j * fh + 3.7 : ys2 + hw2 * 0.5;
        if (room >= 0 && j < 2) {
            // the chamber's windows: three lights and the grid of small leaded squares over them, one room's
            const Col g = Col{30, 40, 46, room_lamp(room, 0.5)};
            for (int q = 0; q < 3; q++) { const double a = m - hw2 + 0.2 + q * (2 * hw2 - 0.4) / 3; window(mb, w, a + 0.06, a + (2 * hw2 - 0.4) / 3 - 0.06, y0, y1 + (j ? 0.4 : 0.9), -0.45, WIN_FLAT, sp, g, 2, j ? 4 : 2); }
        } else lights(mb, w, m - hw2 + 0.2, m + hw2 - 0.2, y0, y1, -0.45, 2, 0.22, sp, id * 97 + 3 + j, CH_SHARE);
        if (j > 0) block(mb, w, m - hw2, m + hw2, CH_YB + j * fh - 0.25, CH_YB + j * fh + 0.2, -0.45, -0.36, pav ? CH_TC_L : CH_TC, false);
    }
    block(mb, w, s0 - 0.02, s0 + bw + 0.05, ys2 - 0.5, ys2, 0, 0.1, CH_TC_L, true); block(mb, w, s1 - bw - 0.05, s1 + 0.02, ys2 - 0.5, ys2, 0, 0.1, CH_TC_L, true);
    // the 7th floor
    rect(mb, w, s0, s0 + bw, CH_YA, CH_Y7, 0, CH_BRICK); rect(mb, w, s1 - bw, s1, CH_YA, CH_Y7, 0, CH_BRICK);
    block(mb, w, s0, s1, CH_YA - 0.12, CH_YA + 0.22, 0, 0.12, CH_TC_L, true);
    rect(mb, w, s0 + bw, s1 - bw, CH_YA + 0.22, CH_YA + 0.8, 0, CH_BRICK);
    recess(mb, w, s0 + bw, s1 - bw, CH_YA + 0.8, CH_Y7 - 0.4, 0.35, CH_BRICK, CH_BRICK_D);
    lights(mb, w, s0 + bw + 0.1, s1 - bw - 0.1, CH_YA + 0.9, CH_Y7 - 0.5, -0.35, 3, 0.26, CH_BRICK_D, id * 97 + 8, CH_SHARE);
    rect(mb, w, s0 + bw, s1 - bw, CH_Y7 - 0.4, CH_Y7, 0, CH_BRICK);
    // the frieze and the cornice
    rect(mb, w, s0, s1, CH_Y7, CH_YC - 0.85, 0, CH_TC);
    block(mb, w, s0, s1, CH_YC - 0.45, CH_YC, 0, 0.85, CH_TC_L, true);
    block(mb, w, s0, s1, CH_YC - 0.85, CH_YC - 0.45, 0, 0.3, CH_TC, true);
    const int nm = (int)((s1 - s0) / 0.8);
    for (int i = 0; i < nm; i++) { const double x = s0 + (s1 - s0) * (i + 0.5) / nm; block(mb, w, x - 0.13, x + 0.13, CH_YC - 0.8, CH_YC - 0.45, 0.3, 0.75, CH_TC, true); }
}
// n bays of a front from s0, `pitch` apart
void ch_bays(MeshBuilder& mb, const Wall& w, double s0, int n, double pitch, bool pav, int id, int room0 = -1, int room1 = -1, int room = -1) {
    for (int i = 0; i < n; i++) ch_bay(mb, w, s0 + i * pitch, s0 + (i + 1) * pitch, pav, id * 16 + i, i >= room0 && i <= room1 ? room : -1);
}
// A Flemish gable on the eaves, centred at sc: hw half wide, h high over the cornice, its head stepped and scrolled; the block
// behind it reaching back into the roof; its windows (n lights: the 8th floor's) and, in a large one, an arched one over them.
// cut: as the two large central gables stood from the 1920s to the 1970s, truncated over their windows
void ch_gable(MeshBuilder& mb, const Wall& w, double sc, double hw, double h, int n, int id, bool big, bool cut = false) {
    const double y0 = CH_YC, d0 = 0.0, th = 0.5;
    if (!CLOSE) {
        const double p3[4][2] = {{hw, 0}, {hw, h * 0.55}, {hw * 0.45, h * 0.8}, {0, h}}, pc[2][2] = {{hw, 0}, {hw, h * 0.5}};
        if (cut) gable(mb, w, sc, pc, 2, y0, d0, th, CH_BRICK, CH_TC_L); else gable(mb, w, sc, p3, 4, y0, d0, th, CH_BRICK, CH_TC_L);
    } else if (cut) {
        const double pc[4][2] = {{hw, 0}, {hw, h * 0.46}, {hw * 0.93, h * 0.46}, {hw * 0.93, h * 0.52}};
        gable(mb, w, sc, pc, 4, y0, d0, th, CH_BRICK, CH_TC_L);
    } else {
        const double p[11][2] = {{hw, 0}, {hw, h * 0.52}, {hw * 0.80, h * 0.52}, {hw * 0.80, h * 0.60}, {hw * 0.60, h * 0.72}, {hw * 0.42, h * 0.72},
                                 {hw * 0.42, h * 0.80}, {hw * 0.26, h * 0.90}, {hw * 0.14, h * 0.90}, {hw * 0.14, h * 0.95}, {0, h}};
        gable(mb, w, sc, p, 11, y0, d0, th, CH_BRICK, CH_TC_L);
        double u, v; uv_of(w, sc, d0 - th / 2, u, v);
        ngon(mb, u, v, 0.16, 0.0, 4, 0, y0 + h - 0.1, y0 + h + (big ? 1.6 : 0.9), CH_TC_L, false);                    // the finial
        for (int e = -1; e <= 1; e += 2) { uv_of(w, sc + e * hw * 0.9, d0 - th / 2, u, v); ngon(mb, u, v, 0.2, 0.0, 4, PI / 4, y0 + h * 0.52, y0 + h * 0.52 + (big ? 1.5 : 0.8), CH_TC_L, false); }      // an urn at either shoulder
        block(mb, w, sc - hw, sc + hw, y0 + h * 0.52 - 0.3, y0 + h * 0.52, d0, d0 + 0.12, CH_TC_L, true);
    }
    // the block behind, into the roof
    const double hb = cut ? h * 0.46 : h * 0.52, back = hb / 1.85 + 0.9;
    face(mb, w.W(sc - hw, y0, d0 - th), w.W(sc - hw, y0 + hb, d0 - th), w.W(sc - hw, y0 + hb, d0 - back), w.W(sc - hw, y0, d0 - back), scale(CH_BRICK, 0.86), w.t * -1.0);
    face(mb, w.W(sc + hw, y0, d0 - th), w.W(sc + hw, y0 + hb, d0 - th), w.W(sc + hw, y0 + hb, d0 - back), w.W(sc + hw, y0, d0 - back), scale(CH_BRICK, 0.86), w.t);
    face(mb, w.W(sc - hw, y0 + hb, d0 - th), w.W(sc + hw, y0 + hb, d0 - th), w.W(sc + hw, y0 + hb, d0 - back), w.W(sc - hw, y0 + hb, d0 - back), CH_SLATE, UP);
    // its windows
    const double ww2 = m_min(hw * 2 - 0.9, n * 1.25);
    lights(mb, w, sc - ww2 / 2, sc + ww2 / 2, y0 + 0.9, y0 + (big ? 3.4 : 2.9), d0, n, 0.2, CH_BRICK, id * 7 + 1, CH_SHARE);
    if (CLOSE) { block(mb, w, sc - ww2 / 2 - 0.15, sc + ww2 / 2 + 0.15, y0 + 0.7, y0 + 0.9, d0, d0 + 0.1, CH_TC_L, true); block(mb, w, sc - ww2 / 2 - 0.15, sc + ww2 / 2 + 0.15, y0 + (big ? 3.4 : 2.9), y0 + (big ? 3.65 : 3.12), d0, d0 + 0.1, CH_TC_L, true); }
    if (big && !cut) { pane(mb, w, sc - 0.75, sc + 0.75, y0 + h * 0.52 + 0.5, y0 + h * 0.52 + 2.3, d0, WIN_FLAT, glass(id * 7 + 5, CH_SHARE), CH_BRICK);
                       if (CLOSE) ltri(mb, w, sc - 0.75, y0 + h * 0.52 + 2.3, sc + 0.75, y0 + h * 0.52 + 2.3, sc, y0 + h * 0.52 + 2.95, d0, 2, CH_DARK); }
}
// the iron cresting along a ridge from a to b (it stood until the 1950s): a low pierced band, seen from either side
void ch_cresting(MeshBuilder& mb, V3 a, V3 b) {
    if (!CLOSE) return;
    const V3 side = normalize(cross(b - a, UP));
    (void)side; mb.quad(a, b, b + UP * 0.22, a + UP * 0.22, CH_IRON, false, true);
    const int n = (int)(length(b - a) / 0.9);
    for (int i = 0; i <= n; i++) { const V3 p = mix(a, b, (double)i / (n > 0 ? n : 1)); bar(mb, p + UP * 0.2, p + UP * 0.85, 0.09, CH_IRON); }
}
// an onion-domed lantern on a square base about (u, v): the base from y0, bh high and bw half wide; eight columns round an
// open stage sh high; the dome dh high; a finial fh
void ch_lantern(MeshBuilder& mb, double u, double v, double y0, double bw, double bh, double r, double sh, double dh, double fin, Col metal) {
    box(mb, u - bw, u + bw, v - bw, v + bw, y0, y0 + bh, metal, scale(metal, 1.05));
    const double y1 = y0 + bh, y2 = y1 + sh;
    ngon(mb, u, v, r + 0.35, r + 0.35, 8, PI / 8, y1, y1 + 0.3, metal, true);
    ngon(mb, u, v, r * 0.55, r * 0.55, 8, PI / 8, y1 + 0.3, y2, CH_DARK, false);
    for (int k = 0; k < 8; k++) { const double a = PI / 8 + PI / 4 * k, cu = u + r * m_cos(a), cv = v + r * m_sin(a); if (CLOSE || k % 2 == 0) bar(mb, P(cu, cv, y1 + 0.3), P(cu, cv, y2), CLOSE ? r * 0.2 : r * 0.34, metal); }
    ngon(mb, u, v, r + 0.3, r + 0.3, 8, PI / 8, y2, y2 + 0.35, metal, true);
    const double rr[7] = {r * 1.0, r * 1.12, r * 1.05, r * 0.78, r * 0.42, r * 0.16, 0.05}, yy[7] = {y2 + 0.35, y2 + 0.35 + dh * 0.2, y2 + 0.35 + dh * 0.42, y2 + 0.35 + dh * 0.64, y2 + 0.35 + dh * 0.82, y2 + 0.35 + dh * 0.94, y2 + 0.35 + dh};
    lathe(mb, u, v, rr, yy, 7, CLOSE ? 12 : 8, metal);
    bar(mb, P(u, v, y2 + 0.3 + dh), P(u, v, y2 + 0.35 + dh + fin), 0.1, metal);
}

// ---- the tower, in its own frame: its centre at the origin, its faces square to the axes ----
void ch_tower(MeshBuilder& mb) {
    const double HU = CH_HU, HV = CH_HV, PR = 1.9, PO = 1.25;         // the corner piers: eight-sided, PR to their corners, their centres PO inside the faces
    const Wall f4[4] = {wall(-HU, -HV, HU, -HV), wall(HU, -HV, HU, HV), wall(HU, HV, -HU, HV), wall(-HU, HV, -HU, -HV)};      // north, east, south, west
    const double cu[4] = {-(HU - PO), HU - PO, HU - PO, -(HU - PO)}, cv[4] = {-(HV - PO), -(HV - PO), HV - PO, HV - PO};
    // the corner piers: sandstone to the base's cornice, brick and terra cotta to the 12th floor's balcony
    for (int k = 0; k < 4; k++) {
        ngon(mb, cu[k], cv[k], PR, PR, 8, PI / 8, FY, CH_YB, CH_SAND, false);
        ngon(mb, cu[k], cv[k], PR + 0.3, PR + 0.3, 8, PI / 8, CH_YB - 0.6, CH_YB, scale(CH_SAND, 1.06), true);
        ngon(mb, cu[k], cv[k], PR, PR, 8, PI / 8, CH_YB, 67.5, CH_BRICK, false);
        ngon(mb, cu[k], cv[k], PR + 0.75, PR + 0.75, 8, PI / 8, CH_YC - 0.85, CH_YC, CH_TC_L, true);
        if (CLOSE) { ngon(mb, cu[k], cv[k], PR + 0.12, PR + 0.12, 8, PI / 8, 45.0, 47.2, CH_TC_L, false); ngon(mb, cu[k], cv[k], PR + 0.12, PR + 0.12, 8, PI / 8, 60.4, 62.0, CH_TC_L, false); }
    }
    for (int k = 0; k < 4; k++) {
        const Wall& w = f4[k]; const double L = w.len, a = PO + 1.1, c = L - PO - 1.1, bw = (c - a) / 3, m = L / 2; const int id = 500 + k * 40;
        // the base: on the three open sides the porte-cochere's single massive arch; the 2nd floor's windows over it
        rect(mb, w, a - 1.2, c + 1.2, FY, 1.3, 0, CH_GRAN);
        if (k != 0) {
            const double hw = 4.3, ys = 2.9;
            rect(mb, w, a - 1.2, m - hw, 1.3, ys + hw, 0, CH_SAND); rect(mb, w, m + hw, c + 1.2, 1.3, ys + hw, 0, CH_SAND);
            arch(mb, w, m, hw, 0.0, ys, 2.4, CH_SAND, CH_DARK);
            if (CLOSE) { flat(mb, w, m - 0.5, m + 0.5, 3.6, 4.1, -2.4, 1, LAMP);                                     // a lamp under the vault
                         for (int r = 1; r <= 2; r++) for (int i = 0; i < 8; i++) {                               // the arch's rings of voussoirs
                             const double a0 = PI * i / 8, a1 = PI * (i + 1) / 8, r0 = hw + 0.05 + (r - 1) * 0.55, r1 = r0 + 0.45;
                             const double q4[4][2] = {{m + r0 * m_cos(a0), ys + r0 * m_sin(a0)}, {m + r0 * m_cos(a1), ys + r0 * m_sin(a1)}, {m + r1 * m_cos(a1), ys + r1 * m_sin(a1)}, {m + r1 * m_cos(a0), ys + r1 * m_sin(a0)}};
                             lquad(mb, w, q4, 0, 1, scale(CH_SAND, r == 1 ? 1.07 : 0.95)); } }
            rect(mb, w, a - 1.2, c + 1.2, ys + hw, 7.9, 0, CH_SAND);
        } else rect(mb, w, a - 1.2, c + 1.2, 1.3, 7.9, 0, CH_SAND);
        Bay b3[3]; for (int i = 0; i < 3; i++) b3[i] = Bay{a + bw * (i + 0.5), 2.7, 2};
        storeys(mb, w, a - 1.2, c + 1.2, 7.9, 1, CH_YB - 0.6 - 7.9, b3, 3, 0.35, 2.6, 0.4, CH_SAND, CH_SAND_D, id, CH_SHARE);
        block(mb, w, a - 1.2, c + 1.2, CH_YB - 0.6, CH_YB, 0, 0.38, scale(CH_SAND, 1.06), true);
        // the 3rd to the 6th floors: three bays recessed between piers under flat lintels; terra cotta spandrels
        for (int i = 0; i < 3; i++) b3[i].w = 2.9;
        const double fh = (CH_YA - CH_YB) / 4;
        if (CLOSE) {
            rect(mb, w, a - 1.2, c + 1.2, CH_YB, CH_YB + 0.7, 0, CH_BRICK);
            double s = a - 1.2;
            for (int i = 0; i < 3; i++) {
                const double p = b3[i].c - 1.45, q = b3[i].c + 1.45;
                rect(mb, w, s, p, CH_YB + 0.7, CH_YA, 0, CH_BRICK); s = q;
                recess(mb, w, p, q, CH_YB + 0.7, CH_YA - 0.45, 0.7, CH_BRICK, CH_TC);
                rect(mb, w, p, q, CH_YA - 0.45, CH_YA, 0, CH_TC_L);
                for (int j = 0; j < 4; j++) {
                    lights(mb, w, p + 0.15, q - 0.15, CH_YB + j * fh + 1.1, CH_YB + j * fh + 3.8, -0.7, 2, 0.22, CH_TC, id + 4 + i * 5 + j, CH_SHARE);
                    if (j) block(mb, w, p, q, CH_YB + j * fh - 0.3, CH_YB + j * fh + 0.3, -0.7, -0.6, CH_TC_L, false);
                }
            }
            rect(mb, w, s, c + 1.2, CH_YB + 0.7, CH_YA, 0, CH_BRICK);
        } else storeys(mb, w, a - 1.2, c + 1.2, CH_YB, 4, fh, b3, 3, 1.1, 3.8, 0, CH_BRICK, CH_TC, id + 4, CH_SHARE);
        // the 7th floor's paired windows; the frieze and the cornice carried round from the main building
        storeys(mb, w, a - 1.2, c + 1.2, CH_YA, 1, CH_Y7 - CH_YA, b3, 3, 0.9, 3.7, 0.35, CH_BRICK, CH_BRICK_D, id + 30, CH_SHARE);
        rect(mb, w, a - 1.2, c + 1.2, CH_Y7, CH_YC - 0.85, 0, CH_TC);
        block(mb, w, a - 1.2, c + 1.2, CH_YC - 0.85, CH_YC, 0, 0.85, CH_TC_L, true);
        // the 8th floor's balcony railing; the 8th and 9th floors
        if (CLOSE) block(mb, w, a - 1.0, c + 1.0, CH_YC, CH_YC + 1.1, 0.45, 0.62, CH_TC, false);
        storeys(mb, w, a - 1.2, c + 1.2, CH_YC, 2, (45.0 - CH_YC) / 2, b3, 3, 0.9, 3.3, 0.5, CH_BRICK, CH_TC, id + 32, CH_SHARE);
        // the frieze of dragons, the clerestory over it
        rect(mb, w, a - 1.2, c + 1.2, 45.0, 49.0, 0, CH_BRICK);
        block(mb, w, a - 1.2, c + 1.2, 45.0, 47.2, 0, 0.12, CH_TC_L, true);
        if (CLOSE) { for (int i = 0; i < 12; i++) { const double x = a - 0.8 + (c - a + 1.6) * (i + 0.5) / 12; ltri(mb, w, x - 0.42, 45.4, x + 0.42, 45.4, x + (i % 2 ? 0.25 : -0.25), 46.9, 0.12, 1, CH_TC); }
                     for (int i = 0; i < 9; i++) { const double x = a + (c - a) * (i + 0.5) / 9; pane(mb, w, x - 0.35, x + 0.35, 47.55, 48.45, 0, WIN_FLAT, glass(id + 36, 0.0), CH_BRICK); } }
        block(mb, w, a - 1.2, c + 1.2, 48.7, 49.0, 0, 0.3, CH_TC_L, true);
        // the bell chamber: an open promenade, three arches a side on grouped columns
        {
            const double hw = bw / 2 - 0.6, ys = 59.1 - hw;
            double s = a - 1.2;
            for (int i = 0; i < 3; i++) {
                const double mc = a + bw * (i + 0.5);
                rect(mb, w, s, mc - hw, 49.0, ys + hw, 0, CH_BRICK); s = mc + hw;
                arch(mb, w, mc, hw, 49.0, ys, 2.0, CH_BRICK, CH_DARK);
                if (CLOSE) { block(mb, w, mc - hw, mc + hw, 49.0, 50.1, -0.5, -0.3, CH_TC, false);                     // the parapet in the opening
                             for (int e = -1; e <= 1; e += 2) { double u, v; uv_of(w, mc + e * (hw + 0.3), 0.12, u, v); ngon(mb, u, v, 0.24, 0.24, 6, 0, 50.1, ys, CH_SAND, false); }
                             block(mb, w, mc - hw - 0.6, mc - hw, ys - 0.4, ys, 0, 0.3, CH_TC_L, true); block(mb, w, mc + hw, mc + hw + 0.6, ys - 0.4, ys, 0, 0.3, CH_TC_L, true); }
            }
            rect(mb, w, s, c + 1.2, 49.0, 59.1, 0, CH_BRICK);
        }
        // the bands of the 11th floor; the lion's head cornice; the 12th floor's balcony between the corner turrets
        rect(mb, w, a - 1.2, c + 1.2, 59.1, 66.3, 0, CH_BRICK);
        block(mb, w, a - 1.2, c + 1.2, 60.4, 62.0, 0, 0.12, CH_TC_L, true);
        block(mb, w, a - 1.2, c + 1.2, 63.4, 64.6, 0, 0.1, CH_TC, true);
        if (CLOSE) for (int i = 0; i < 9; i++) { const double x = a + (c - a) * (i + 0.5) / 9; pane(mb, w, x - 0.3, x + 0.3, 62.3, 63.2, 0, WIN_FLAT, glass(id + 37, 0.0), CH_BRICK); }
        block(mb, w, a - 1.6, c + 1.6, 66.3, 67.42, 0, 1.0, CH_TC_L, true);
        block(mb, w, a - 1.6, c + 1.6, 65.5, 66.3, 0, 0.45, CH_TC, true);
        if (CLOSE) { block(mb, w, a - 1.6, c + 1.6, 68.45, 68.7, 0.72, 0.98, CH_TC_L, true);
                     const int nb = 22; for (int i = 0; i < nb; i++) { const double x = a - 1.6 + (c - a + 3.2) * (i + 0.5) / nb; block(mb, w, x - 0.11, x + 0.11, 67.5, 68.45, 0.78, 0.94, CH_TC, false); } }
        else rect(mb, w, a - 1.6, c + 1.6, 67.5, 68.6, 0.9, CH_TC);
    }
    lid(mb, -HU - 1.02, HU + 1.02, -HV - 1.02, HV + 1.02, 67.5, CH_TAR);
    // the turrets on the corner piers: round, a band of colonnettes, a domed cap (the "beer steins"; their terra cotta pinnacles
    // sheathed in copper in 1928)
    for (int k = 0; k < 4; k++) {
        const double rr[4] = {PR, PR + 0.35, PR + 0.35, PR - 0.1}, yy[4] = {65.3, 66.6, 67.58, 67.58};
        lathe(mb, cu[k], cv[k], rr, yy, 4, CLOSE ? 12 : 8, CH_TC_L);
        const double r2[2] = {PR - 0.3, PR - 0.3}, y2[2] = {67.5, 72.0};
        lathe(mb, cu[k], cv[k], r2, y2, 2, CLOSE ? 12 : 8, CH_TC);
        if (CLOSE) for (int i = 0; i < 8; i++) { const double an = PI / 4 * i, r = PR - 0.14, t = 0.42;      // the openings between the colonnettes
            const V3 o = H(m_cos(an), m_sin(an)), sd = H(-m_sin(an), m_cos(an)), pc = P(cu[k], cv[k], 0) + o * r;
            face(mb, pc - sd * t + UP * 68.4, pc + sd * t + UP * 68.4, pc + sd * t + UP * 71.3, pc - sd * t + UP * 71.3, CH_DARK, o); }
        const double r3[7] = {PR - 0.3, PR + 0.05, PR + 0.05, PR - 0.35, PR - 1.0, PR - 1.5, 0.08}, y3[7] = {72.0, 72.25, 72.7, 74.2, 75.8, 76.9, 77.4};
        lathe(mb, cu[k], cv[k], r3, y3, 7, CLOSE ? 12 : 8, CH_COPPER);
        bar(mb, P(cu[k], cv[k], 77.3), P(cu[k], cv[k], 78.6), 0.1, CH_COPPER);
    }
    // ---- the clock stage, set in behind the balcony: the 12th floor's open colonnade, a dial in each face, a round turret at
    // each corner, a Flemish gable over each face ----
    const double hs = 6.5;
    const Wall c4[4] = {wall(-hs, -hs, hs, -hs), wall(hs, -hs, hs, hs), wall(hs, hs, -hs, hs), wall(-hs, hs, -hs, -hs)};
    for (int k = 0; k < 4; k++) {
        const Wall& w = c4[k]; const double L = 2 * hs, m = hs;
        rect(mb, w, 0, L, 67.5, 68.2, 0, CH_BRICK);
        recess(mb, w, 1.3, L - 1.3, 68.2, 71.0, 0.8, CH_BRICK, CH_DARK);
        rect(mb, w, 0, 1.3, 68.2, 71.0, 0, CH_BRICK); rect(mb, w, L - 1.3, L, 68.2, 71.0, 0, CH_BRICK);
        if (CLOSE) for (int i = 1; i < 7; i++) { double u, v; uv_of(w, 1.3 + (L - 2.6) * i / 7, -0.2, u, v); ngon(mb, u, v, 0.17, 0.17, 6, 0, 68.2, 71.0, CH_SAND, false); }
        rect(mb, w, 0, L, 71.0, 81.2, 0, CH_BRICK);
        block(mb, w, 0, L, 71.0, 71.8, 0, 0.15, CH_TC_L, true);
        block(mb, w, 0, L, 80.5, 81.2, 0, 0.45, CH_TC_L, true);
        // the dial: black steel since the fire of 1929, its hour marks cut through and lit from behind; the hands [their paint ASSUMED]
        {
            const double cy = 76.4, R = 2.6; const int n = CLOSE ? 24 : 12;
            const Col mark = {236, 228, 200, 26};
            for (int i = 0; i < n; i++) {
                const double a0 = 2 * PI * i / n, a1 = 2 * PI * (i + 1) / n;
                tri(mb, w.W(m, cy, 0.16), w.W(m + R * m_cos(a0), cy + R * m_sin(a0), 0.16), w.W(m + R * m_cos(a1), cy + R * m_sin(a1), 0.16), K(0.06, 0.06, 0.065), w.n);
                face(mb, w.W(m + R * m_cos(a0), cy + R * m_sin(a0), 0.2), w.W(m + R * m_cos(a1), cy + R * m_sin(a1), 0.2), w.W(m + (R + 0.45) * m_cos(a1), cy + (R + 0.45) * m_sin(a1), 0.2), w.W(m + (R + 0.45) * m_cos(a0), cy + (R + 0.45) * m_sin(a0), 0.2), CH_TC_L, w.n);
            }
            for (int i = 0; i < 12; i++) {
                const double an = 2 * PI * i / 12, r0 = R * 0.72, r1 = R * 0.93, t = i % 3 == 0 ? 0.16 : 0.1, ca = m_cos(an), sa = m_sin(an);
                const double q4[4][2] = {{m + r0 * ca + t * sa, cy + r0 * sa - t * ca}, {m + r1 * ca + t * sa, cy + r1 * sa - t * ca}, {m + r1 * ca - t * sa, cy + r1 * sa + t * ca}, {m + r0 * ca - t * sa, cy + r0 * sa + t * ca}};
                lquad(mb, w, q4, 0.16, 1, mark);
            }
            const double ha[2] = {PI / 2 - 2 * PI * (10.0 / 12 + 10.0 / 720), PI / 2 - 2 * PI * (10.0 / 60)}, hl[2] = {R * 0.52, R * 0.82};      // ten past ten
            for (int h = 0; h < 2; h++) { const double ca = -m_cos(ha[h]), sa = m_sin(ha[h]), t = h ? 0.08 : 0.11;       // (a wall's s runs to the left as one faces it)
                const double q4[4][2] = {{m - 0.3 * ca + t * sa, cy - 0.3 * sa - t * ca}, {m + hl[h] * ca + t * sa, cy + hl[h] * sa - t * ca}, {m + hl[h] * ca - t * sa, cy + hl[h] * sa + t * ca}, {m - 0.3 * ca - t * sa, cy - 0.3 * sa + t * ca}};
                lquad(mb, w, q4, 0.16, 3, mark); }
        }
        // the gable over the face
        const double gp[9][2] = {{5.0, 0}, {5.0, 1.0}, {4.1, 1.0}, {4.1, 1.9}, {2.7, 3.4}, {1.7, 3.4}, {1.7, 4.3}, {0.6, 5.5}, {0, 5.9}}, gf[4][2] = {{5.0, 0}, {5.0, 1.0}, {2.7, 3.4}, {0, 5.9}};
        if (CLOSE) gable(mb, w, m, gp, 9, 81.2, 0.1, 0.7, CH_BRICK, CH_TC_L); else gable(mb, w, m, gf, 4, 81.2, 0.1, 0.7, CH_BRICK, CH_TC_L);
        double u, v; uv_of(w, m, -0.25, u, v);
        ngon(mb, u, v, 0.28, 0.0, 4, 0, 87.0, 89.0, CH_COPPER, false);
        if (CLOSE) { for (int e = -1; e <= 1; e += 2) { uv_of(w, m + e * 4.5, -0.25, u, v); ngon(mb, u, v, 0.26, 0.0, 4, PI / 4, 82.2, 84.0, CH_COPPER, false); }
                     flat(mb, w, m - 0.9, m + 0.9, 82.3, 83.9, 0.1, 1, CH_TC_L); flat(mb, w, m - 0.55, m + 0.55, 82.55, 83.65, 0.1, 2, CH_DARK); }
    }
    for (int k = 0; k < 4; k++) {       // the clock stage's corner turrets
        const double tu = k == 1 || k == 2 ? hs : -hs, tv = k >= 2 ? hs : -hs;
        const double r2[2] = {1.05, 1.05}, y2[2] = {67.5, 81.6};
        lathe(mb, tu, tv, r2, y2, 2, CLOSE ? 10 : 6, CH_TC);
        const double r3[5] = {1.05, 1.3, 1.3, 0.75, 0.06}, y3[5] = {81.0, 81.4, 81.8, 83.6, 85.6};
        lathe(mb, tu, tv, r3, y3, 5, CLOSE ? 10 : 6, CH_COPPER);
        if (CLOSE) { const double r4[4] = {1.05, 1.22, 1.22, 1.05}, y4[4] = {75.5, 75.6, 76.2, 76.3}; lathe(mb, tu, tv, r4, y4, 4, 10, CH_TC_L); }
    }
    // ---- the roof: copper since 1923 (rebuilt after the fire of October 1929), four hollow slopes drawn in to the round cupola ----
    {
        const double rh[6] = {6.75, 5.3, 4.2, 3.35, 2.7, 2.25}, ry[6] = {81.2, 84.0, 87.0, 90.0, 93.0, 95.5};
        for (int i = 0; i < 5; i++) ngon(mb, 0, 0, rh[i] * 1.41421, rh[i + 1] * 1.41421, 4, PI / 4, ry[i], ry[i + 1], CH_COPPER, false);
        // the cupola: its gallery on a swelling base, the balustrade, the open lantern of eight columns, the dome
        const double r5[5] = {2.25 * 1.2, 2.3, 2.45, 3.0, 3.0}, y5[5] = {95.0, 96.6, 97.6, 98.5, 98.9};
        lathe(mb, 0, 0, r5, y5, 5, CLOSE ? 16 : 8, CH_COPPER);
        disc(mb, 0, 0, 3.0, CLOSE ? 16 : 8, 98.9, CH_COPPER);
        const double r6[2] = {2.9, 2.9}, y6[2] = {98.9, 99.95};
        lathe(mb, 0, 0, r6, y6, 2, CLOSE ? 16 : 8, scale(CH_COPPER, 0.9));
        disc(mb, 0, 0, 2.9, CLOSE ? 16 : 8, 99.95, scale(CH_COPPER, 0.8));
        const double r7[2] = {1.25, 1.25}, y7[2] = {99.9, 103.0};
        lathe(mb, 0, 0, r7, y7, 2, 8, CH_DARK);
        for (int k = 0; k < 8; k++) { const double an = PI / 4 * k, r = 1.85; if (CLOSE || k % 2 == 0) bar(mb, P(r * m_cos(an), r * m_sin(an), 99.9), P(r * m_cos(an), r * m_sin(an), 103.0), CLOSE ? 0.32 : 0.5, CH_COPPER); }
        const double r8[9] = {2.2, 2.35, 2.35, 2.05, 2.15, 1.85, 1.3, 0.6, 0.1}, y8[9] = {102.9, 103.1, 103.5, 103.6, 104.4, 105.4, 106.3, 107.0, 107.6};
        lathe(mb, 0, 0, r8, y8, 9, CLOSE ? 16 : 8, CH_COPPER);
        // the flagpole, 393 ft over the sidewalk at its top
        bar(mb, P(0, 0, 107.4), P(0, 0, 119.8), 0.16, K(0.75, 0.74, 0.70));
        ngon(mb, 0, 0, 0.22, 0.0, 6, 0, 119.7, 120.1, K(0.8, 0.7, 0.3), false);
    }
    // ---- the sign on the south face (1906 to 1988): a frame for three lines of wood letters 42 in high, each with fifteen 25-watt
    // bulbs; "WELCOME", the word it generally carried [the day's wording ASSUMED] ----
    {
        const Wall& w = f4[2]; const double m = w.len / 2, x0 = m - 5.6, x1 = m + 5.6;
        if (CLOSE) {
            for (int r = 0; r < 4; r++) { const double y = 39.2 + r * 1.75; block(mb, w, x0, x1, y - 0.06, y + 0.06, 0.55, 0.67, CH_IRON, true); }
            for (int i = 0; i <= 4; i++) { const double x = x0 + (x1 - x0) * i / 4; block(mb, w, x - 0.06, x + 0.06, 39.2, 44.45, 0.5, 0.62, CH_IRON, false); }
        }
        letters(mb, w, m, 40.95 + 0.34, "WELCOME", 1.07, 1.4, CLOSE ? 0.2 : 0.3, 0.7, Col{244, 240, 222, 20});
    }
}

void city_hall(MeshBuilder& mb) {
    const double VN = CH_VN, UE = CH_UE, PJ = CH_PJ, VT = 32.6;                 // (VT: where the long walls run into the tower)
    // ---- the east front (Market Street), north to south: the north pavilion's three bays, five, the middle pavilion's three, five ----
    {
        const Wall p1 = wall(UE + PJ, VN, UE + PJ, -30.18), r1 = wall(UE, -30.18, UE, -6.66), p2 = wall(UE + PJ, -6.66, UE + PJ, 8.07), r2 = wall(UE, 8.07, UE, VT);
        ch_bays(mb, p1, 0, 3, p1.len / 3, true, 1); ch_bays(mb, r1, 0, 5, r1.len / 5, false, 2); ch_bays(mb, p2, 0, 3, p2.len / 3, true, 3); ch_bays(mb, r2, 0, 5, 23.49 / 5, false, 4);
        rect(mb, r2, 23.49, r2.len, FY, CH_YC, 0, CH_BRICK);
        // the pavilions' returns
        const Wall q1 = wall(UE + PJ, -30.18, UE, -30.18), q2 = wall(UE, -6.66, UE + PJ, -6.66), q3 = wall(UE + PJ, 8.07, UE, 8.07);
        const Wall* q[3] = {&q1, &q2, &q3};
        for (int i = 0; i < 3; i++) { rect(mb, *q[i], 0, PJ, FY, CH_YB, 0, CH_SAND); rect(mb, *q[i], 0, PJ, CH_YB, CH_YC, 0, CH_BRICK); }
        for (int i = 0; i < 5; i++) { ch_gable(mb, r1, r1.len * (i + 0.5) / 5, 1.55, 5.6, 2, 20 + i, false); ch_gable(mb, r2, 23.49 * (i + 0.5) / 5, 1.55, 5.6, 2, 30 + i, false); }
        ch_gable(mb, p2, p2.len / 2, p2.len / 2 - 0.5, 11.5, 3, 40, true, true);            // the middle gable, truncated in 1950
        ch_gable(mb, p1, p1.len / 2, 4.3, 10.0, 3, 41, true);
        // the fire escape of 1914 by the north end: iron landings at the 2nd to the 8th floors, the stairs between
        if (CLOSE) for (int j = 0; j < 7; j++) {
            const double y = j == 0 ? 6.3 : CH_YB + (j - 1) * 4.95 + 0.6, s0 = r1.len / 5 * 0.15, s1 = r1.len / 5 * 1.85;
            block(mb, r1, s0, s1, y - 0.08, y, 0, 1.1, CH_IRON, true);
            block(mb, r1, s0, s1, y + 0.95, y + 1.02, 1.04, 1.1, CH_IRON, false);
            if (j < 6) bar(mb, r1.W(s0 + 0.3, y, 0.8), r1.W(s1 - 0.3, y + 4.95, 0.8), 0.12, CH_IRON);
        }
    }
    // ---- the north front (Kilbourn Avenue): six bays; the Common Council's chamber behind the middle four on the 3rd and 4th floors ----
    const double UNW = -16.65;
    {
        const Wall n1 = wall(UNW, VN, UE + PJ, VN);
        ch_bays(mb, n1, 0, 6, n1.len / 6, true, 5, 1, 4, SEED * 31 + 5);
        ch_gable(mb, n1, n1.len / 2, 5.3, 11.0, 3, 50, true);
        ch_gable(mb, n1, n1.len / 12 + 0.3, 1.7, 5.8, 2, 51, false); ch_gable(mb, n1, n1.len * 11 / 12 - 0.3, 1.7, 5.8, 2, 52, false);
    }
    // ---- the west front (Water Street), south to north: five bays, the middle pavilion's three, five, the north pavilion's three
    // on their curve ----
    const double q0u = -16.94, q0v = -30.30, q1u = -18.42, q1v = -36.2, q2u = -18.22, q2v = -42.4;
    {
        const double t0u = ch_west(VT), s5u = -5.49, s5v = 11.20, m0u = -6.30, m0v = 11.40, m1u = -9.99, m1v = -2.66, n0u = -9.18, n0v = -2.86, n1u = -16.39, n1v = -30.30;
        const Wall r1 = wall(t0u, VT, s5u, s5v), p2 = wall(m0u, m0v, m1u, m1v), r2 = wall(n0u, n0v, n1u, n1v);
        const double lead = r1.len - 22.24;
        rect(mb, r1, 0, lead, FY, CH_YC, 0, CH_BRICK);
        ch_bays(mb, r1, lead, 5, 22.24 / 5, false, 6); ch_bays(mb, p2, 0, 3, p2.len / 3, true, 7); ch_bays(mb, r2, 0, 5, r2.len / 5, false, 8);
        const Wall q1 = wall(s5u, s5v, m0u, m0v), q2 = wall(m1u, m1v, n0u, n0v), q3 = wall(n1u, n1v, q0u, q0v);
        const Wall* q[3] = {&q1, &q2, &q3};
        for (int i = 0; i < 3; i++) { rect(mb, *q[i], 0, q[i]->len, FY, CH_YB, 0, CH_SAND); rect(mb, *q[i], 0, q[i]->len, CH_YB, CH_YC, 0, CH_BRICK); }
        for (int i = 0; i < 5; i++) { ch_gable(mb, r1, lead + 22.24 * (i + 0.5) / 5, 1.55, 5.6, 2, 60 + i, false); ch_gable(mb, r2, r2.len * (i + 0.5) / 5, 1.55, 5.6, 2, 70 + i, false); }
        ch_gable(mb, p2, p2.len / 2, p2.len / 2 - 0.5, 11.5, 3, 80, true, true);            // truncated, as the east one
        face(mb, P(s5u, s5v, CH_YC - 0.2), P(m0u, m0v, CH_YC - 0.2), P(m1u, m1v, CH_YC - 0.2), P(n0u, n0v, CH_YC - 0.2), CH_TAR, UP);      // (the gutter behind the pavilion's cornice)
        // the main entrance under the middle pavilion: the three arches' doors, lamps either side [ASSUMED]
        if (CLOSE) for (int i = 0; i < 3; i++) { const double m = p2.len * (i + 0.5) / 3; block(mb, p2, m - 1.1, m + 1.1, 0.0, 3.3, -0.55, -0.45, K(0.22, 0.15, 0.09), false); }
        const Wall c1 = wall(q0u, q0v, q1u, q1v), c2 = wall(q1u, q1v, q2u, q2v), c3 = wall(q2u, q2v, UNW, VN);
        ch_bay(mb, c1, 0, c1.len, true, 90); ch_bay(mb, c2, 0, c2.len, true, 91); ch_bay(mb, c3, 0, c3.len, true, 92);
        ch_gable(mb, c2, c2.len / 2, 4.3, 10.0, 3, 81, true);
    }
    // ---- the roofs ----
    {
        const double ue0 = UE - 0.3, ue1 = UE - 4.5, in0 = 0.3 * CH_WL, in1 = 4.5 * CH_WL, va = -31.5, vb = 33.4;
        auto W0 = [&](double v) { return ch_west(v) + in0; }; auto W1 = [&](double v) { return ch_west(v) + in1; };
        // the ground under the roofs at the cornice's level: the whole outline (it closes the eaves' gutters)
        { const double pu[9] = {UNW, UE + PJ, UE + PJ, ch_west(vb), q0u, q0u, q1u, q2u, UNW}, pv[9] = {VN, VN, vb, vb, q0v, q0v, q1v, q2v, VN};
          for (int i = 1; i + 1 < 8; i++) tri(mb, P(pu[0], pv[0], CH_YC - 0.2), P(pu[i], pv[i], CH_YC - 0.2), P(pu[i + 1], pv[i + 1], CH_YC - 0.2), CH_TAR, UP); }
        // the main roof's slate slopes, east and west, and the flat roof between them with the atrium's skylight
        const int n = CLOSE ? 12 : 1;
        for (int i = 0; i < n; i++) {
            const double v0 = va + (vb - va) * i / n, v1 = va + (vb - va) * (i + 1) / n, sh = n > 1 ? (i % 2 ? 1.03 : 0.97) : 1.0;
            face(mb, P(ue0, v0, CH_YC), P(ue0, v1, CH_YC), P(ue1, v1, CH_YF), P(ue1, v0, CH_YF), scale(CH_SLATE, 1.0 * sh), E + UP * 0.5);
            face(mb, P(W0(v0), v0, CH_YC), P(W0(v1), v1, CH_YC), P(W1(v1), v1, CH_YF), P(W1(v0), v0, CH_YF), scale(CH_SLATE, 0.9 * sh), E * -1.0 + UP * 0.5);
        }
        face(mb, P(W1(va), va, CH_YF), P(ue1, va, CH_YF), P(ue1, vb, CH_YF), P(W1(vb), vb, CH_YF), CH_TAR, UP);
        ch_cresting(mb, P(ue1 - 0.15, -29.0, CH_YF), P(ue1 - 0.15, 31.0, CH_YF)); ch_cresting(mb, P(W1(-29.0) + 0.15, -29.0, CH_YF), P(W1(31.0) + 0.15, 31.0, CH_YF));
        {   // the skylight over the atrium: a low glazed ridge [its plan ESTIMATED from the orthophotograph]
            const double v0 = -20.0, v1 = 9.8, m0 = (W1(v0) + ue1) / 2, m1 = (W1(v1) + ue1) / 2, h0 = 5.0, h1 = 2.6, yc = CH_YF + 0.5, yr = CH_YF + 2.1;
            const Col gl = K(0.33, 0.40, 0.40), cb = K(0.3, 0.3, 0.3);
            const V3 a = P(m0 - h0, v0, yc), b = P(m0 + h0, v0, yc), c = P(m1 + h1, v1, yc), d = P(m1 - h1, v1, yc), r0 = P(m0, v0, yr), r1 = P(m1, v1, yr);
            face(mb, a, d, r1, r0, scale(gl, 0.9), E * -1.0 + UP); face(mb, b, c, r1, r0, gl, E + UP);
            tri(mb, a, b, r0, scale(gl, 0.95), S * -1.0); tri(mb, d, c, r1, scale(gl, 0.85), S);
            const V3 dn = UP * -0.5;
            face(mb, a + dn, b + dn, b, a, cb, S * -1.0); face(mb, d + dn, c + dn, c, d, cb, S); face(mb, a + dn, d + dn, d, a, cb, E * -1.0); face(mb, b + dn, c + dn, c, b, cb, E);
        }
        // the north pavilion's hipped roof and its lantern, which "echoes the lantern of the south tower"
        const double e0 = UE + PJ - 0.3, n0 = VN + 0.3, s0 = -30.4, tw = 6.0, tn = 2.2;
        const V3 A1 = P(UNW - 0.9, n0, CH_YC), B1 = P(e0, n0, CH_YC), C1 = P(e0, s0, CH_YC), D1 = P(q0u + 0.3, s0, CH_YC);
        const V3 a1 = P(CH_PU - tw, CH_PV - tn, CH_YP), b1 = P(CH_PU + tw, CH_PV - tn, CH_YP), c1 = P(CH_PU + tw, CH_PV + tn, CH_YP), d1 = P(CH_PU - tw, CH_PV + tn, CH_YP);
        face(mb, A1, B1, b1, a1, scale(CH_SLATE, 0.95), S * -1.0 + UP * 0.5); face(mb, B1, C1, c1, b1, CH_SLATE, E + UP * 0.5);
        face(mb, C1, D1, d1, c1, scale(CH_SLATE, 0.88), S + UP * 0.5); face(mb, D1, A1, a1, d1, scale(CH_SLATE, 0.85), E * -1.0 + UP * 0.5);
        face(mb, a1, b1, c1, d1, CH_TAR, UP);
        ch_cresting(mb, a1 + S * 0.15, b1 + S * 0.15); ch_cresting(mb, d1 - S * 0.15, c1 - S * 0.15);
        ch_lantern(mb, CH_PU, CH_PV, CH_YP, 2.2, 2.4, 1.6, 3.6, 3.6, 1.8, CH_COPPER);
    }
    // ---- the tower, in its own frame ----
    const V3 c0 = C, e0 = E, s0 = S;
    C = P(CH_TU, CH_TV, 0); E = e0 * m_cos(CH_TA) - s0 * m_sin(CH_TA); S = s0 * m_cos(CH_TA) + e0 * m_sin(CH_TA);
    ch_tower(mb);
    C = c0; E = e0; S = s0;
}
}   // namespace

void milwaukee_towers1_model(MeshBuilder& mb, const SkyTier& t, const SkyModel& m, V3 c, bool close, double foot) {
    (void)t;
    C = c; E = normalize(V3{m.ex, 0, m.ez}); S = V3{-E.z, 0, E.x}; FY = -m_max(foot, 0.3); CLOSE = close; SEED = m.building * 7 + 3;
    if (m.kind == MODEL_MKE_CITY_HALL) city_hall(mb);
    else if (m.kind == MODEL_WIS_TELEPHONE) telephone(mb);
    else wisconsin_tower(mb);
}
