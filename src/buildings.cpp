// Generic buildings: each is generated from its footprint, type, storeys and wall
// material in the manner of the district (Chicago's north side and near suburbs:
// brick bungalows and frame houses with their ridge running back from the street,
// brick two- and three-flats and apartment blocks with flat roofs and stone
// copings, one- and two-storey brick shopfronts, alley garages).
#include "world.h"

struct P2 { double x, z; };
static const double STOREY = 3.1, WORKS_STOREY = 5.5;

static Col pick(const Col* pal, int n, int seed, int salt) { return pal[(int)(hash2(seed, salt) * n * 0.999)]; }
static const Col BRICK[] = {{142, 78, 58, 255}, {118, 66, 52, 255}, {160, 122, 92, 255}, {178, 152, 114, 255}, {128, 92, 72, 255}, {150, 96, 70, 255}};
// (white lead paint on clapboard first, as most frame houses of 1950 were: four of the nine)
static const Col FRAME[] = {{232, 230, 222, 255}, {224, 222, 212, 255}, {236, 234, 228, 255}, {228, 226, 214, 255}, {222, 212, 178, 255}, {198, 200, 196, 255}, {212, 200, 154, 255}, {150, 164, 140, 255}, {196, 178, 160, 255}};
static const Col STUCCO[] = {{214, 204, 180, 255}, {196, 188, 170, 255}};
static const Col SHINGLE[] = {{64, 64, 66, 255}, {82, 70, 58, 255}, {58, 72, 62, 255}, {98, 58, 48, 255}, {74, 76, 82, 255}};
static const Col RATING[] = {{200, 40, 40, 255}, {230, 130, 40, 255}, {230, 210, 60, 255}, {150, 200, 80, 255}, {60, 170, 80, 255}};
static const Col STONE = WIN_STONE, PANE = WIN_GLASS, TAR = {56, 56, 58, 255}, TRIM = WIN_WOOD;

struct Ctx { MeshBuilder* mb; V3 anchor; };
static V3 at(const Ctx& c, P2 p, double y) { return V3{p.x, y, p.z} - c.anchor; }

// a wall from a to b (outward to the right of a->b seen from above with x right, z down... the caller
// passes the outward normal), with windows if asked
// (ma, mb: a mark for each end, gfx.h)
static void wall(const Ctx& c, P2 a, P2 b, P2 n, double y0, double y1, Col col, int ma = 0, int mb = 0) {
    const V3 na = marked(V3{n.x, 0, n.z}, ma), nb = marked(V3{n.x, 0, n.z}, mb);
    u32 v = c.mb->vert(at(c, a, y0), na, col); c.mb->vert(at(c, b, y0), nb, col); c.mb->vert(at(c, b, y1), nb, col); c.mb->vert(at(c, a, y1), na, col);
    c.mb->tri(v, v + 1, v + 2); c.mb->tri(v, v + 2, v + 3);
}
// what lies on a wall from a the way d, u0 to u1 along it: all but flat, `up` layers (1 to 3) up on it (gfx.h, marks)
static void panel(const Ctx& c, P2 a, P2 d, P2 n, double u0, double u1, double y0, double y1, int up, Col col, int ma = 0, int mb = 0) {
    const double out = 0.012 * up; P2 p = {a.x + d.x * u0 + n.x * out, a.z + d.z * u0 + n.z * out}, q = {a.x + d.x * u1 + n.x * out, a.z + d.z * u1 + n.z * out};
    wall(c, p, q, n, y0, y1, col, ma ? ma : up, mb ? mb : up);
}
// A window's parts. Where they are too small to be drawn they blend into one another and into the wall (gfx.h, marks), whose
// colour wallc is.
static void win_frame(const Ctx& c, P2 a, P2 d, P2 n, double u0, double u1, double y0, double y1, bool stone, Col wallc) {
    wallc.a = 255; const int m = WIN_FRAME + (stone ? 0 : 1); panel(c, a, d, n, u0, u1, y0, y1, 1, wallc, m, m);
}
static void win_pane(const Ctx& c, P2 a, P2 d, P2 n, double u0, double u1, double y0, double y1, Col pane, int type, bool shop, Col wallc) {
    const int kind = shop ? WIN_SHOP : type == B_INDUSTRIAL ? WIN_WORKS : type == B_HOUSE ? WIN_HOUSE : WIN_FLAT, m = WIN_PANE + 2 * kind, far = d.z * n.x - d.x * n.z > 0 ? 1 : 0;      // (far: u1 is the end that lies along (-n.z, n.x))
    const int w = (int)(wallc.r * 31 / 255.0 + 0.5) << 11 | (int)(wallc.g * 63 / 255.0 + 0.5) << 5 | (int)(wallc.b * 31 / 255.0 + 0.5);
    panel(c, a, d, n, u0, u1, y0, y1, 2, Col{pane.r, (u8)(w >> 8), (u8)(w & 255), pane.a}, m + 1 - far, m + far);
}
static void win_bar(const Ctx& c, P2 a, P2 d, P2 n, double u0, double u1, double y0, double y1, bool steel, Col pane) {
    const int m = WIN_BAR + (steel ? 0 : 1); panel(c, a, d, n, u0, u1, y0, y1, 3, pane, m, m);
}
// rows of windows along a wall
// A works' storeys are high ones (WORKS_STOREY). Until 0.3.0 its rows of windows were set a dwelling's storey apart all the
// same, so that one of two storeys had both rows in its lower half and a blank band above, where the upper storey is. They
// stand a works' storey apart now, each window the taller for it (0.3.1 north of Howard Street, 0.3.2 everywhere).
struct WindowRow { double y, w, h, sill; };
static WindowRow window_row(double floorY, int k, int type, double sp) {
    const bool shop = type == B_STORE && k == 0;
    if (type == B_INDUSTRIAL) return {floorY + k * WORKS_STOREY, 2.4, 2.9, 1.3};
    return {floorY + k * STOREY, shop ? sp - 0.7 : 0.95, shop ? 2.2 : 1.55, shop ? 0.55 : 0.85};
}
// When a window's lamp comes on, as a threshold on how far lamps have come on (see
// gfx.h): homes light up through dusk and nearly all are dark by the small hours, shop
// windows are the first lights of the evening and many burn all night, a works keeps a few lights for the night shift.
static Col pane_lamp(Col c, int type, bool shop, double h) {
    double k = shop ? 0.03 + 0.12 * h : type == B_INDUSTRIAL ? 0.10 + 1.2 * h : type == B_STORE ? 0.30 + 1.4 * h : 0.05 + 1.5 * h;
    c.a = (u8)(m_clamp(k, 0, 1) * 255);
    // no two rooms are lit alike: the pane's shade, which the renderer takes its brightness from when lit (gfx.h), runs from
    // half to a third over; one window in seven has only a small lamp on somewhere
    double f = h * 9.73; f -= m_floor(f); double g2 = h * 23.1; g2 -= m_floor(g2);
    double v = g2 < 0.14 ? 0.22 + 0.25 * f : 0.55 + 0.80 * f;
    c.r = (u8)m_clamp(c.r * v, 0, 62); c.g = (u8)m_clamp(c.g * v, 0, 62); c.b = (u8)m_clamp(c.b * v, 0, 62);
    return c;
}
// trimmed: with its stone surround (or painted frame) and, on a dwelling, its sash bar; without, the pane alone (the render
// quality's windows away from the track, and above its trimLevels storeys: quality.h)
static void windows(const Ctx& c, P2 a, P2 b, P2 n, double floorY, int levels, int type, int seed, Col wallc, int k0 = 0, bool trimmed = true) {
    double len = m_sqrt((b.x - a.x) * (b.x - a.x) + (b.z - a.z) * (b.z - a.z));
    if (len < 2.6) return;
    P2 d = {(b.x - a.x) / len, (b.z - a.z) / len};
    for (int k = k0; k < levels; k++) {
        bool shop = type == B_STORE && k == 0, works = type == B_INDUSTRIAL;
        const bool trim = trimmed && k < quality().trimLevels;
        double pitch = shop ? 4.2 : works ? 3.6 : type == B_HOUSE ? 2.9 : 2.5;
        int nw = (int)((len - 0.6) / pitch);
        if (nw < 1) continue;
        const double sp = len / nw; const WindowRow R = window_row(floorY, k, type, sp); const double y = R.y, ww = R.w, wh = R.h, sill = R.sill;
        for (int i = 0; i < nw; i++) {
            if (!shop && hash2(seed + k * 31, i * 7 + (int)(a.x * 3)) < 0.12) continue;      // the odd blank bay
            double u = (i + 0.5) * sp;
            const Col pane = pane_lamp(PANE, type, shop, hash2(seed * 7 + k * 131 + i, (int)(a.z * 5)));
            if (trim) win_frame(c, a, d, n, u - ww / 2 - 0.07, u + ww / 2 + 0.07, y + sill - 0.12, y + sill + wh + 0.10, type == B_HOUSE || type == B_FLAT || type == B_APARTMENT, wallc);
            win_pane(c, a, d, n, u - ww / 2, u + ww / 2, y + sill, y + sill + wh, pane, type, shop, wallc);
            if (trim && !shop && !works) win_bar(c, a, d, n, u - ww / 2, u + ww / 2, y + sill + wh * 0.5 - 0.03, y + sill + wh * 0.5 + 0.03, false, pane);   // sash bar
            if (trim && works) {                                                                                                                          // a works' steel sash
                for (int q = 1; q < 3; q++) win_bar(c, a, d, n, u - ww / 2, u + ww / 2, y + sill + wh * q / 3 - 0.03, y + sill + wh * q / 3 + 0.03, true, pane);
                win_bar(c, a, d, n, u - 0.03, u + 0.03, y + sill, y + sill + wh, true, pane);
            }
        }
        if (shop) panel(c, a, d, n, 0.1, len - 0.1, y + 2.95, y + 3.55, 3, rgb(0.20 + 0.3 * hash2(seed, 3), 0.22, 0.20 + 0.2 * hash2(seed, 4)));   // sign board
    }
}

bool (*building_faces_street)(double x, double z, double nx, double nz, double len) = nullptr;
unsigned (*building_party)(const SceneBuilding& b, const float* pts) = nullptr;
// how far a parapet stands in from its wall where that lies in a neighbour's: in one plane the two took turns from frame to frame (tools/neighbours.py)
const double PARTY_IN = 0.2;
double (*building_floor)(double x, double z) = nullptr;
// ---- shop interiors ----
// A store's front toward the track is open: its windows are glass, and behind each shop (one to
// three windows wide, a few metres to most of the building deep) is its room, furnished as one of
// six trades from plain boxes. Everything in a room carries the room's lamp (the alpha of an
// opaque vertex: see gfx.h), so it lights of an evening and goes dark again when that trade shuts:
// a diner or a tavern late, a shop early. By day it is seen by daylight through the glass. From
// far off a room is a few dark pixels behind its glass: nothing is swapped, so nothing pops.
struct Room { const Ctx* c; P2 o, d, in; double y; u8 lamp; double dim; bool surf; };      // surf: its faces are lamplit surfaces (normals of length 2, gfx.h), not lamps      // o: the front corner (u = 0, w = 0); d along the front, in into the building
static V3 rp(const Room& r, double u, double w, double y) { return at(*r.c, P2{r.o.x + r.d.x * u + r.in.x * w, r.o.z + r.d.z * u + r.in.z * w}, r.y + y); }
static void rq(const Room& r, V3 a, V3 b, V3 cc, V3 dd, V3 want, Col col) {     // a face, turned to face `want`
    col = scale(col, r.dim); col.a = r.lamp;
    int v0 = r.c->mb->v.n;
    if (dot(cross(b - a, cc - a), want) < 0) r.c->mb->quad(dd, cc, b, a, col); else r.c->mb->quad(a, b, cc, dd, col);
    if (r.surf) for (int i = v0; i < r.c->mb->v.n; i++) for (int k = 0; k < 3; k++) r.c->mb->v[i].n[k] *= 2;
}
static void rbox(const Room& r, double u0, double u1, double w0, double w1, double y0, double y1, Col col) {
    V3 D = {r.d.x, 0, r.d.z}, I = {r.in.x, 0, r.in.z}, up = {0, 1, 0};
    rq(r, rp(r, u0, w0, y1), rp(r, u1, w0, y1), rp(r, u1, w1, y1), rp(r, u0, w1, y1), up, col);
    rq(r, rp(r, u0, w0, y0), rp(r, u1, w0, y0), rp(r, u1, w0, y1), rp(r, u0, w0, y1), I * -1.0, scale(col, 0.86));
    rq(r, rp(r, u0, w1, y0), rp(r, u1, w1, y0), rp(r, u1, w1, y1), rp(r, u0, w1, y1), I, scale(col, 0.78));
    rq(r, rp(r, u0, w0, y0), rp(r, u0, w1, y0), rp(r, u0, w1, y1), rp(r, u0, w0, y1), D * -1.0, scale(col, 0.82));
    rq(r, rp(r, u1, w0, y0), rp(r, u1, w1, y0), rp(r, u1, w1, y1), rp(r, u1, w0, y1), D, scale(col, 0.82));
}
enum { SHOP_GROCERY, SHOP_DINER, SHOP_CLOTHING, SHOP_DRUG, SHOP_BARBER, SHOP_TAVERN };
static void shop_room(const Ctx& c, P2 o, P2 d, P2 in, double y, double W, double D, int kind, int seed, int openSides = 0) {      // openSides: 1 no left wall, 2 no right wall (the building's own wall, with its windows, stands there)
    const double H = 2.95;
    static const Col WALLS[] = {{206, 196, 160, 255}, {178, 198, 174, 255}, {214, 190, 178, 255}, {198, 204, 196, 255}, {186, 204, 214, 255}, {96, 70, 52, 255}};
    static const Col FLOORS[] = {{112, 100, 84, 255}, {128, 116, 104, 255}, {120, 96, 86, 255}, {132, 128, 118, 255}, {150, 150, 144, 255}, {70, 56, 46, 255}};
    static const Col GOODS[] = {{178, 52, 44, 255}, {214, 178, 60, 255}, {64, 120, 72, 255}, {58, 86, 150, 255}, {224, 220, 206, 255}, {196, 112, 48, 255}};
    const Col wood = {112, 80, 54, 255}, dark = {62, 46, 36, 255}, steel = {168, 172, 174, 255}, white = {226, 224, 214, 255}, red = {150, 44, 40, 255};
    // when the lamps come on and go out (a low threshold: early on, late off): all are lit from the first of the dusk; a
    // diner and a tavern all night, about half the shops until the small hours. By day a diner is bright, a shop dimmer
    double thr = kind == SHOP_TAVERN ? 0.05 : kind == SHOP_DINER ? 0.04 : 0.02 + 0.13 * hash2(seed, 71);
    // A lit surface is drawn at its own colour, so that colour is what the room's lamps make of it: a wall by lamplight,
    // not a lamp. (At the surfaces' full colours the back wall of every shop shone like a lit panel.) The lamps themselves
    // are the only bright things: bowls on the ceiling.
    // (0.2.16) Not every room is lit alike: stores from rather dim to bright (a drug store or a grocery brighter than a
    // barber's), four eating places in ten a dim dining room where the rest are bright lunch counters, taverns dim and
    // dimmer. (They were three fixed levels: 0.90 a diner, 0.76 a store, 0.50 a tavern.)
    const double hb = hash2(seed, 83);
    const double lit = kind == SHOP_DINER ? (hb < 0.4 ? 0.50 + 0.45 * hb : 0.72 + 0.20 * hb) : kind == SHOP_TAVERN ? 0.36 + 0.22 * hb
                     : m_min(0.92, 0.56 + 0.30 * hb + (kind == SHOP_DRUG || kind == SHOP_GROCERY ? 0.07 : kind == SHOP_BARBER ? -0.04 : 0));
    Room r = {&c, o, d, in, y, (u8)(thr * 255), lit, true};
    V3 Dv = {d.x, 0, d.z}, I = {in.x, 0, in.z}, up = {0, 1, 0};
    Col wc = WALLS[kind], fc = FLOORS[kind];
    rq(r, rp(r, 0, 0, 0), rp(r, W, 0, 0), rp(r, W, D, 0), rp(r, 0, D, 0), up, fc);
    rq(r, rp(r, 0, 0, H), rp(r, W, 0, H), rp(r, W, D, H), rp(r, 0, D, H), up * -1.0, scale(white, 0.8));
    rq(r, rp(r, 0, D, 0), rp(r, W, D, 0), rp(r, W, D, H), rp(r, 0, D, H), I * -1.0, scale(wc, 0.84));      // the back wall, furthest from the window and the lamps' pools
    { Room lampR = r; lampR.dim = 0.55 + 0.5 * lit; lampR.surf = false;                                                         // the lamps: a bowl every three metres or so, down the middle
      int nl = (int)(D / 3.2) + 1;
      for (int k = 0; k < nl; k++) { double w = D * (k + 0.5) / nl; rbox(lampR, W * 0.5 - 0.22, W * 0.5 + 0.22, w - 0.22, w + 0.22, H - 0.16, H - 0.04, Col{255, 244, 214, 255}); } }
    if (!(openSides & 1)) rq(r, rp(r, 0, 0, 0), rp(r, 0, D, 0), rp(r, 0, D, H), rp(r, 0, 0, H), Dv, scale(wc, 0.93));
    if (!(openSides & 2)) rq(r, rp(r, W, 0, 0), rp(r, W, D, 0), rp(r, W, D, H), rp(r, W, 0, H), Dv * -1.0, scale(wc, 0.93));
    rbox(r, W * 0.5 - 0.45, W * 0.5 + 0.45, D - 0.06, D, 0, 2.05, dark);                     // the door to the back room
    auto goods = [&](double u0, double u1, double w0, double w1, double y0, int rows, int salt) {      // shelves of goods: a board and a band of colour to each
        for (int k = 0; k < rows; k++) {
            double yy = y0 + k * 0.48;
            rbox(r, u0, u1, w0, w1, yy, yy + 0.04, wood);
            rbox(r, u0 + 0.04, u1 - 0.04, w0 + 0.04, w1 - 0.04, yy + 0.04, yy + 0.34, GOODS[(int)(hash2(seed + k * 7, salt) * 5.99)]);
        }
    };
    bool wide = W > 5.2;
    if (kind == SHOP_GROCERY) {
        goods(0.03, 0.48, 1.3, D - 0.4, 0.25, 4, 1); goods(W - 0.48, W - 0.03, 1.3, D - 0.4, 0.25, 4, 2);
        rbox(r, W * 0.28, W * 0.72, D - 2.1, D - 1.5, 0, 0.95, wood); rbox(r, W * 0.6, W * 0.6 + 0.35, D - 2.0, D - 1.65, 0.95, 1.3, steel);      // the counter, its scale
        for (int k = 0; k < (wide ? 3 : 2); k++) {                                             // bins of produce inside the window
            double u = 0.8 + (W - 1.6) * (k + 0.5) / (wide ? 3 : 2);
            rbox(r, u - 0.55, u + 0.55, 0.35, 1.05, 0, 0.6, wood); rbox(r, u - 0.5, u + 0.5, 0.4, 1.0, 0.6, 0.72, GOODS[(seed + k * 2) % 6]);
        }
    } else if (kind == SHOP_DINER) {
        rbox(r, 0.03, 0.5, 1.0, D - 0.8, 0, 1.85, steel);                                      // the back bar: urns and pie cases
        rbox(r, 0.06, 0.5, 1.2, D - 1.0, 1.85, 2.2, white);
        rbox(r, 1.35, 1.95, 0.9, D - 0.8, 0, 1.05, Col{176, 60, 50, 255}); rbox(r, 1.3, 2.0, 0.85, D - 0.75, 1.05, 1.09, white);      // the counter
        for (double w = 1.3; w < D - 1.2; w += 1.0) { rbox(r, 2.42, 2.48, w + 0.12, w + 0.18, 0, 0.6, steel); rbox(r, 2.28, 2.62, w, w + 0.3, 0.6, 0.68, red); }      // stools
        if (W > 4.4) for (double w = 1.1; w < D - 1.6; w += 2.0) {                             // tables for four along the other wall
            rbox(r, W - 1.65, W - 0.15, w, w + 0.8, 0.70, 0.75, white); rbox(r, W - 0.95, W - 0.85, w + 0.35, w + 0.45, 0, 0.70, dark);
            for (int sd = 0; sd < 2; sd++) { double ww = sd ? w + 0.95 : w - 0.5; rbox(r, W - 1.5, W - 0.3, ww, ww + 0.35, 0, 0.45, red); rbox(r, W - 1.5, W - 0.3, sd ? ww + 0.29 : ww, sd ? ww + 0.35 : ww + 0.06, 0.45, 0.95, red); }
        }
    } else if (kind == SHOP_CLOTHING) {
        rbox(r, 0.3, W - 0.3, 0.25, 1.0, 0, 0.35, white);                                      // the window's platform, and figures on it
        for (int k = 0; k < (wide ? 3 : 2); k++) {
            double u = 0.9 + (W - 1.8) * (k + 0.5) / (wide ? 3 : 2); Col g = GOODS[(int)(hash2(seed, 80 + k) * 5.99)];
            rbox(r, u - 0.2, u + 0.2, 0.5, 0.75, 0.35, 1.25, scale(g, 0.9)); rbox(r, u - 0.17, u + 0.17, 0.52, 0.73, 1.25, 1.7, g); rbox(r, u - 0.09, u + 0.09, 0.56, 0.7, 1.7, 1.95, Col{214, 184, 160, 255});
        }
        for (double w = 2.0; w < D - 2.2; w += 1.7)                                            // racks of garments
            for (int sd = 0; sd < (wide ? 2 : 1); sd++) {
                double u0 = sd ? W * 0.55 : 0.5, u1 = sd ? W - 0.5 : (wide ? W * 0.45 : W - 0.5);
                rbox(r, u0, u1, w + 0.2, w + 0.25, 1.5, 1.55, steel);
                for (double u = u0 + 0.05; u < u1 - 0.3; u += 0.34) rbox(r, u, u + 0.28, w, w + 0.45, 0.6, 1.5, GOODS[(int)(hash2(seed + (int)(u * 9), (int)(w * 5) + sd) * 5.99)]);
            }
        rbox(r, W * 0.3, W * 0.7, D - 1.5, D - 0.95, 0, 0.95, wood);
    } else if (kind == SHOP_DRUG) {
        goods(0.03, 0.45, 1.0, D - 0.3, 0.2, 5, 3); goods(W - 0.45, W - 0.03, 1.0, D - 0.3, 0.2, 5, 4);
        int aisles = W > 7.5 ? 2 : 1;
        for (int k = 0; k < aisles; k++) { double u = W * (k + 1) / (aisles + 1); rbox(r, u - 0.32, u + 0.32, 1.6, D - 2.4, 0, 0.2, wood); goods(u - 0.3, u + 0.3, 1.6, D - 2.4, 0.2, 3, 5 + k); }
        rbox(r, 0.8, W - 0.8, D - 1.6, D - 1.05, 0, 1.0, white); rbox(r, 0.8, W - 0.8, D - 0.5, D - 0.08, 0, 2.3, wood); goods(0.85, W - 0.85, D - 0.5, D - 0.12, 1.05, 3, 9);      // the prescription counter and the shelves behind it
    } else if (kind == SHOP_BARBER) {
        rbox(r, 0.02, 0.06, 0.9, D - 0.9, 1.0, 1.95, Col{196, 214, 224, 255}); rbox(r, 0.02, 0.4, 0.9, D - 0.9, 0.82, 0.9, white);      // the mirror and its shelf
        for (double w = 1.3; w < D - 1.6; w += 1.7) {                                          // the chairs
            rbox(r, 1.05, 1.15, w + 0.25, w + 0.35, 0, 0.5, steel); rbox(r, 0.8, 1.4, w, w + 0.6, 0.5, 0.64, red); rbox(r, 1.32, 1.4, w, w + 0.6, 0.64, 1.25, red);
        }
        rbox(r, W - 0.5, W - 0.05, 1.0, D - 1.4, 0, 0.45, wood); rbox(r, W - 0.12, W - 0.05, 1.0, D - 1.4, 0.45, 0.9, wood);      // the bench for those waiting
    } else {
        rbox(r, W - 0.45, W - 0.03, 0.8, D - 0.6, 0, 2.2, dark); goods(W - 0.42, W - 0.06, 0.9, D - 0.7, 1.1, 2, 11);      // the back bar and its bottles
        rbox(r, W - 1.9, W - 1.3, 0.8, D - 0.6, 0, 1.1, wood); rbox(r, W - 1.95, W - 1.25, 0.75, D - 0.55, 1.1, 1.14, dark);
        for (double w = 1.1; w < D - 1.0; w += 0.95) { rbox(r, W - 2.4, W - 2.34, w + 0.12, w + 0.18, 0, 0.7, steel); rbox(r, W - 2.54, W - 2.2, w, w + 0.3, 0.7, 0.78, dark); }
        if (W > 4.6) for (double w = 1.6; w < D - 1.5; w += 2.1) { rbox(r, 0.5, 1.3, w, w + 0.8, 0.70, 0.75, dark); rbox(r, 0.85, 0.95, w + 0.35, w + 0.45, 0, 0.70, dark); rbox(r, 0.15, 0.45, w + 0.2, w + 0.6, 0, 0.45, wood); rbox(r, 1.35, 1.65, w + 0.2, w + 0.6, 0, 0.45, wood); }
    }
}
// The rooms already laid out in a building, so that the next does not run into them: each a box in plan.
struct Placed { P2 o, d, in; double W, D; };
static bool in_poly(const P2* p, int n, P2 q) {
    bool in = false;
    for (int i = 0, j = n - 1; i < n; j = i++) if ((p[i].z > q.z) != (p[j].z > q.z) && q.x < (p[j].x - p[i].x) * (q.z - p[i].z) / (p[j].z - p[i].z) + p[i].x) in = !in;
    return in;
}
// 0: the box is free; 1: it runs into a room already there; 2: it runs out of the building
static int room_fit(const P2* poly, int np, const Placed* pl, int npl, P2 o, P2 d, P2 in, double W, double D) {
    int hit = 0;
    for (int a = 0; a <= 4; a++) for (int b = 0; b <= 4; b++) {
        double u = 0.25 + (W - 0.5) * a / 4, w = 0.3 + (D - 0.5) * b / 4;
        P2 q = {o.x + d.x * u + in.x * w, o.z + d.z * u + in.z * w};
        if (!in_poly(poly, np, q)) return 2;
        for (int k = 0; k < npl; k++) {
            double rx = q.x - pl[k].o.x, rz = q.z - pl[k].o.z, uu = rx * pl[k].d.x + rz * pl[k].d.z, ww = rx * pl[k].in.x + rz * pl[k].in.z;
            if (uu > -0.15 && uu < pl[k].W + 0.15 && ww > -0.15 && ww < pl[k].D + 0.15) hit = 1;
        }
    }
    return hit;
}
// A store's wall on a street: the wall about its windows, their frames and glass, the shops behind
// and a sign board over each. A shop's room is as deep as the rooms already in the building allow;
// where a window opens on a room that is there already (round the corner from that shop's own
// front) it is simply glazed, and shows that room; a shop in eight is shut, its windows dark.
// False (and nothing drawn) if the wall is too short.
static bool shopfront(const Ctx& c, P2 a, P2 b, P2 n, double base, double floorY, double wallTop, Col wallc, int seed, double depthMax, const P2* poly, int np, Placed* pl, int& npl) {
    double len = m_sqrt((b.x - a.x) * (b.x - a.x) + (b.z - a.z) * (b.z - a.z));
    int nw = (int)((len - 0.6) / 4.2);
    if (nw < 1 || nw > 40) return false;
    P2 d = {(b.x - a.x) / len, (b.z - a.z) / len}, in = {-n.x, -n.z};
    auto P = [&](double u) { return P2{a.x + d.x * u, a.z + d.z * u}; };
    const double sp = len / nw, ww = sp - 0.7, wh = 2.2, y0 = floorY + 0.55, y1 = y0 + wh;
    wall(c, a, b, n, base, y0, wallc); wall(c, a, b, n, y1, wallTop, wallc);
    signed char state[40];                                                                     // of each window: 0 glazed, 1 shut
    static const Col SIGNS[] = {{58, 92, 64, 255}, {150, 52, 44, 255}, {44, 60, 104, 255}, {206, 196, 150, 255}, {52, 50, 50, 255}, {96, 60, 40, 255}};
    for (int i0 = 0, unit = 0; i0 < nw; unit++) {                                              // the shops: one to three windows each
        int span = 1 + (int)(hash2(seed * 13 + unit, 61) * 2.999); if (span > nw - i0) span = nw - i0;
        bool first = i0 == 0, last = i0 + span == nw;
        double u0 = i0 * sp + (first ? 0.04 : 0.12), u1 = (i0 + span) * sp - (last ? 0.04 : 0.12), W = u1 - u0;
        double h = hash2(seed * 19 + unit, 63);
        int kind = h < 0.24 ? SHOP_GROCERY : h < 0.46 ? SHOP_DINER : h < 0.62 ? SHOP_CLOTHING : h < 0.80 ? SHOP_DRUG : h < 0.90 ? (W < 6.5 ? SHOP_BARBER : SHOP_CLOTHING) : SHOP_TAVERN;
        P2 o = {P(u0).x + in.x * 0.05, P(u0).z + in.z * 0.05};
        int st = hash2(seed * 29 + unit, 65) < 0.12 ? 1 : 0;
        if (!st) {
            double D = m_clamp(4.0 + (span + 1) * 4.5 * hash2(seed * 17 + unit, 62), 4.0, m_max(depthMax * 0.8, 4.0));
            int fit = room_fit(poly, np, pl, npl, o, d, in, W, D);
            while (fit && D > 2.7) { D = m_max(D * 0.72, 2.6); fit = room_fit(poly, np, pl, npl, o, d, in, W, D); }
            if (!fit) {
                shop_room(c, o, d, in, floorY, W, D, kind, seed * 23 + unit, (first ? 1 : 0) | (last ? 2 : 0));
                if (npl < 24) pl[npl++] = Placed{o, d, in, W, D};
            } else if (fit == 2) st = 1;                                                       // (no room for one: shut)
            // (fit 1: another shop's room lies behind these windows, the corner shop seen from its other street)
        }
        for (int i = i0; i < i0 + span; i++) state[i] = (signed char)st;
        if (!st) panel(c, a, d, n, i0 * sp + 0.1, (i0 + span) * sp - 0.1, floorY + 2.95, floorY + 3.55, 3, SIGNS[(kind + (int)(hash2(seed + unit, 64) * 3)) % 6]);
        i0 += span;
    }
    for (int i = 0; i < nw; i++) {
        double u = (i + 0.5) * sp, l = u - ww / 2, r = u + ww / 2;
        wall(c, P(i * sp), P(l), n, y0, y1, wallc); wall(c, P(r), P((i + 1) * sp), n, y0, y1, wallc);
        if (state[i]) {                                                                        // shut: a dark pane that never lights
            wall(c, P(l), P(r), n, y0, y1, wallc);
            win_frame(c, a, d, n, l - 0.07, r + 0.07, y0 - 0.12, y1 + 0.10, false, wallc);
            Col dk = PANE; dk.a = 255; win_pane(c, a, d, n, l, r, y0, y1, dk, B_STORE, true, wallc);
            continue;
        }
        win_frame(c, a, d, n, l - 0.07, l + 0.03, y0 - 0.12, y1 + 0.10, false, wallc); win_frame(c, a, d, n, r - 0.03, r + 0.07, y0 - 0.12, y1 + 0.10, false, wallc);
        win_frame(c, a, d, n, l, r, y0 - 0.12, y0 + 0.02, false, wallc); win_frame(c, a, d, n, l, r, y1 - 0.02, y1 + 0.10, false, wallc);
        V3 nn = {n.x, 0, n.z}; Col glass = {150, 172, 174, 44};                                // the glass
        P2 gl = {P(l).x + n.x * 0.005, P(l).z + n.z * 0.005}, gr = {P(r).x + n.x * 0.005, P(r).z + n.z * 0.005};
        u32 v = c.mb->vert(at(c, gl, y0), nn, glass); c.mb->vert(at(c, gr, y0), nn, glass); c.mb->vert(at(c, gr, y1), nn, glass); c.mb->vert(at(c, gl, y1), nn, glass);
        c.mb->tri(v, v + 1, v + 2, true); c.mb->tri(v, v + 2, v + 3, true);
    }
    return true;
}

static bool ear_ok(const P2* p, const int* idx, int n, int i) {
    P2 a = p[idx[(i + n - 1) % n]], b = p[idx[i]], c = p[idx[(i + 1) % n]];
    double cr = (b.x - a.x) * (c.z - a.z) - (b.z - a.z) * (c.x - a.x);
    if (cr <= 1e-9) return false;
    for (int k = 0; k < n; k++) {
        if (k == i || k == (i + 1) % n || k == (i + n - 1) % n) continue;
        P2 q = p[idx[k]];
        double d0 = (b.x - a.x) * (q.z - a.z) - (b.z - a.z) * (q.x - a.x), d1 = (c.x - b.x) * (q.z - b.z) - (c.z - b.z) * (q.x - b.x),
               d2 = (a.x - c.x) * (q.z - c.z) - (a.z - c.z) * (q.x - c.x);
        if (d0 > 0 && d1 > 0 && d2 > 0) return false;
    }
    return true;
}
// flat roof over any footprint (ear clipping); p is counter-clockwise in (x, z). Points doubled or
// nearly so are dropped first. Where no clean ear is left (an outline that touches or crosses
// itself), the corner with the fewest other points inside it is cut all the same: a fan from one
// corner, as before, laid the roof across the outline's notches.
static inline double u1_span(double a, double b) { return b - a; }
static void flat_roof(const Ctx& c, const P2* p0, int n0, double y, Col col) {
    P2 p[64]; int n = 0;
    for (int i = 0; i < n0 && n < 64; i++) {
        if (n && m_abs(p0[i].x - p[n - 1].x) + m_abs(p0[i].z - p[n - 1].z) < 0.06) continue;
        p[n++] = p0[i];
    }
    while (n > 3 && m_abs(p[0].x - p[n - 1].x) + m_abs(p[0].z - p[n - 1].z) < 0.06) n--;
    if (n < 3) return;
    // The corners must run the way ear_ok() counts as convex. They used to arrive the other way round:
    // every notch of an L- or U-shaped building was then taken for an ear and roofed over.
    double sa = 0;
    for (int i = 0; i < n; i++) sa += p[i].x * p[(i + 1) % n].z - p[(i + 1) % n].x * p[i].z;
    if (sa < 0) for (int i = 0; i < n / 2; i++) { P2 t = p[i]; p[i] = p[n - 1 - i]; p[n - 1 - i] = t; }
    int idx[64];
    for (int i = 0; i < n; i++) idx[i] = i;
    u32 v0 = (u32)c.mb->v.n;
    for (int i = 0; i < n; i++) c.mb->vert(at(c, p[i], y), V3{0, 1, 0}, col);
    int m = n, guard = 0;
    while (m > 3 && guard++ < 4000) {
        int cut = -1;
        for (int i = 0; i < m && cut < 0; i++) if (ear_ok(p, idx, m, i)) cut = i;
        if (cut < 0) {
            int fewest = 1 << 30;
            for (int i = 0; i < m; i++) {
                P2 a = p[idx[(i + m - 1) % m]], b = p[idx[i]], d = p[idx[(i + 1) % m]];
                if ((b.x - a.x) * (d.z - a.z) - (b.z - a.z) * (d.x - a.x) <= 1e-9) continue;
                int in = 0;
                for (int q2 = 0; q2 < m; q2++) {
                    if (q2 == i || q2 == (i + 1) % m || q2 == (i + m - 1) % m) continue;
                    P2 q = p[idx[q2]];
                    double d0 = (b.x - a.x) * (q.z - a.z) - (b.z - a.z) * (q.x - a.x), d1 = (d.x - b.x) * (q.z - b.z) - (d.z - b.z) * (q.x - b.x), d2 = (a.x - d.x) * (q.z - d.z) - (a.z - d.z) * (q.x - d.x);
                    if (d0 > 0 && d1 > 0 && d2 > 0) in++;
                }
                if (in < fewest) { fewest = in; cut = i; }
            }
            if (cut < 0) cut = 0;                               // nothing convex left: a sliver; any corner will do
        }
        c.mb->tri(v0 + (u32)idx[(cut + m - 1) % m], v0 + (u32)idx[cut], v0 + (u32)idx[(cut + 1) % m]);
        for (int q2 = cut; q2 < m - 1; q2++) idx[q2] = idx[q2 + 1];
        m--;
    }
    if (m == 3) c.mb->tri(v0 + (u32)idx[0], v0 + (u32)idx[1], v0 + (u32)idx[2]);
}

// Is a building at (cx, cz), which lies tlat from our track at ts along it, passed closely by a train: within the render
// quality's buildingNear of our track (230 m at Ultra), or within its buildingNearLoop (150 m) of the southbound line round the Loop?
static bool passed_closely(const RouteData& rd, double cx, double cz, double ts, double tlat) {
    const double near = quality().buildingNear, nearLoop = quality().buildingNearLoop;
    if (m_abs(tlat) < near) return true;
    // Round the Loop southbound trains run another way (Van Buren and Wells Streets), up to 650 m from
    // the line the distance above is measured from: the buildings along it are passed just as closely.
    if (rd.nalt > 1 && ts > rd.altS0 - 400 && ts < rd.altS1 + 400)
        for (int k = 0; k < rd.nalt; k++) { double dx = rd.alt[k * 3] - cx, dz = rd.alt[k * 3 + 2] - cz; if (dx * dx + dz * dz < nearLoop * nearLoop) return true; }
    return false;
}
// how far it stands from the nearer of our track and the southbound line round the Loop
static double track_away(const RouteData& rd, double cx, double cz, double ts, double tlat) {
    double d2 = tlat * tlat;
    if (rd.nalt > 1 && ts > rd.altS0 - 400 && ts < rd.altS1 + 400)
        for (int k = 0; k < rd.nalt; k++) { double dx = rd.alt[k * 3] - cx, dz = rd.alt[k * 3 + 2] - cz; d2 = m_min(d2, dx * dx + dz * dz); }
    return m_sqrt(d2);
}
static bool LEAN = false;
void building_lean(bool on) { LEAN = on; }
static bool SIDES = false;
void building_sides(bool on) { SIDES = on; }
bool building_near_track(const RouteData& rd, const SceneBuilding& b, const float* pts, double* lat) {
    // (the footprint's middle as building_emit has it: its corners taken the same way round and summed in the same order)
    P2 p[64]; int n = b.n > 64 ? 64 : b.n;
    for (int i = 0; i < n; i++) p[i] = {pts[i * 2], pts[i * 2 + 1]};
    double area = 0, cx = 0, cz = 0;
    for (int i = 0; i < n; i++) area += p[i].x * p[(i + 1) % n].z - p[(i + 1) % n].x * p[i].z;
    if (area < 0) for (int i = 0; i < n / 2; i++) { P2 t = p[i]; p[i] = p[n - 1 - i]; p[n - 1 - i] = t; }
    for (int i = 0; i < n; i++) { cx += p[i].x / n; cz += p[i].z / n; }
    double ts, tlat; route_locate(rd, cx, cz, ts, tlat);
    if (lat) *lat = tlat;
    return passed_closely(rd, cx, cz, ts, tlat);
}
// A house or a garage is drawn as the tightest box round its plan, under a gable or a hip (`ax` along the box). Not one with a wall of more than SLANT_MOST that runs aslant of the box: cut off along a diagonal street or by an 'L', it would fill
// the corner that it has not (at Clark Junction the gable lay across the Ravenswood's outer track; the owner, 31 December 2026). It stands on its own outline, 143 of the main line's 72,695 do, and its roof rises from every wall to one point.
const double SLANT_MOST = 4.0;
static bool aslant(const P2* p, int n, P2 ax) {
    for (int i = 0; i < n; i++) {
        const double x = p[(i + 1) % n].x - p[i].x, z = p[(i + 1) % n].z - p[i].z, l = m_sqrt(x * x + z * z);
        if (l > SLANT_MOST && m_min(m_abs(x * ax.x + z * ax.z), m_abs(z * ax.x - x * ax.z)) > 0.26 * l) return true;
    }
    return false;
}
// The point that roof rises to: the middle of the plan's area, and how near the nearest wall is to it; 0 where a wall turns its back on it (the roof is flat then)
static double tent_point(const P2* p, int n, P2& m) {
    double A = 0, x = 0, z = 0; for (int i = 0; i < n; i++) { const P2 &a = p[i], &b = p[(i + 1) % n]; const double k = a.x * b.z - b.x * a.z; A += k; x += (a.x + b.x) * k; z += (a.z + b.z) * k; }
    if (m_abs(A) < 1e-6) return 0;
    m = P2{x / (3 * A), z / (3 * A)}; double d = 1e30;
    for (int i = 0; i < n; i++) { const P2 &a = p[i], &b = p[(i + 1) % n]; const double u = b.x - a.x, v = b.z - a.z, l = m_sqrt(u * u + v * v); if (l < 0.05) continue; d = m_min(d, ((m.z - a.z) * u - (m.x - a.x) * v) / l * (A < 0 ? -1.0 : 1.0)); }
    return d > 0.8 ? d : 0;
}
static void tent_roof(Ctx& c, const P2* p, int n, P2 m, double eave, double rise, Col col) {
    for (int i = 0; i < n; i++) {
        const V3 a = at(c, p[i], eave), b = at(c, p[(i + 1) % n], eave), t = at(c, m, eave + rise); V3 nn = cross(b - a, t - a); if (length(nn) < 1e-6) continue; nn = normalize(nn); if (nn.y < 0) nn = nn * -1.0;
        const u32 v = c.mb->vert(a, nn, col); c.mb->vert(b, nn, col); c.mb->vert(t, nn, col); c.mb->tri(v, v + 1, v + 2);
    }
}
// The plainest form: walls and roof, as high and of the colours the others are, with no parapet nor coping. On the walls turned to `from`, a place on the line, the windows as they are to an eye there, where a
// storey is less than two pixels high: the rows run into the wall's colour, with a dark pane here and there that lights of an evening as other windows do, a shop's front and the rows of a long wall in one
// strip each. Some twenty triangles, where a building in the form that others away from the track have takes sixty. (A garage there is a gas holder, high and without a window: tools/far_city.py leaves out the rest.)
void building_far(MeshBuilder& mb, const RouteData& rd, const SceneBuilding& b, const float* pts, V3 anchor, V3 from, bool showConfidence, bool snow) {
    Ctx c = {&mb, anchor}; P2 p[64]; const int n = b.n > 64 ? 64 : b.n; double area = 0, gmin = 1e30, gmax = -1e30, cx = 0, cz = 0; if (n < 3) return;
    for (int i = 0; i < n; i++) p[i] = {pts[i * 2], pts[i * 2 + 1]};
    for (int i = 0; i < n; i++) area += p[i].x * p[(i + 1) % n].z - p[(i + 1) % n].x * p[i].z;
    if (area < 0) for (int i = 0; i < n / 2; i++) { P2 t = p[i]; p[i] = p[n - 1 - i]; p[n - 1 - i] = t; }      // (clockwise from above, as building_emit has them)
    area = m_abs(area) / 2;
    for (int i = 0; i < n; i++) { const double g = world_far_level(rd, p[i].x, p[i].z); gmin = m_min(gmin, g); gmax = m_max(gmax, g); cx += p[i].x / n; cz += p[i].z / n; }
    double base = gmin - 0.3; for (int i = 0; i < n; i++) { const double wl = world_water_near(rd, p[i].x, p[i].z, 30.0); if (wl < 1e29) base = m_min(base, wl - 0.3); }      // (by the water's edge the walls are carried down to it)
    const int seed = b.seed, type = b.type, levels = b.levels; const bool works = type == B_INDUSTRIAL, blind = type == B_GARAGE;
    const double floorY = gmax + (type == B_HOUSE || type == B_FLAT || type == B_APARTMENT ? 0.9 : blind ? 0.05 : 0.25), eave = floorY + levels * (works ? WORKS_STOREY : blind ? 2.5 : STOREY), top = eave + (blind ? 0.15 : 0.75);
    Col wallc = blind ? (hash2(seed, 2) < 0.5 ? pick(FRAME, 9, seed, 1) : pick(BRICK, 6, seed, 1)) : b.material == M_FRAME ? pick(FRAME, 9, seed, 1) : b.material == M_STUCCO ? pick(STUCCO, 2, seed, 1) : pick(BRICK, 6, seed, 1), roofc = pick(SHINGLE, 5, seed, 6), flatc = TAR; if (showConfidence) wallc = RATING[b.confidence - 1];
    if (snow) { const Col W = {224, 228, 238, 255}; roofc = Col{(u8)(roofc.r * 0.12 + W.r * 0.88), (u8)(roofc.g * 0.12 + W.g * 0.88), (u8)(roofc.b * 0.12 + W.b * 0.88), 255}; flatc = W; }
    P2 to = {from.x - cx, from.z - cz}; { const double l = m_sqrt(to.x * to.x + to.z * to.z) + 1e-9; to.x /= l; to.z /= l; }
    auto toward = [&](Col a, Col g, double t) { return Col{(u8)(a.r + (g.r - a.r) * t), (u8)(a.g + (g.g - a.g) * t), (u8)(a.b + (g.b - a.b) * t), 255}; };
    auto side = [&](P2 a, P2 bb, P2 nn, double y1, int salt) {
        const double l = m_sqrt((bb.x - a.x) * (bb.x - a.x) + (bb.z - a.z) * (bb.z - a.z)); if (l < 0.05) return;
        const bool seen = (SIDES || nn.x * to.x + nn.z * to.z > 0.2) && l >= 3 && !blind && !showConfidence;
        wall(c, a, bb, nn, base, y1, seen ? toward(wallc, PANE, 0.13) : wallc); if (!seen) return;
        const P2 d = {(bb.x - a.x) / l, (bb.z - a.z) / l};
        for (int k = 0; k < levels; k++) {
            const bool shop = type == B_STORE && k == 0; const WindowRow R = window_row(floorY, k, type, 4.2); const double y = R.y + R.sill, h = hash2(seed * 7 + k * 131, salt);
            if (shop) { panel(c, a, d, nn, 0.7, l - 0.7, y, y + R.h, 2, pane_lamp(PANE, type, true, h)); continue; }
            if (l > 24) panel(c, a, d, nn, 0.6, l - 0.6, y, y + R.h, 1, toward(wallc, PANE, works ? 0.6 : 0.36));
            const int nl = l > 24 ? (int)m_min(l / 14, 5.0) : 1; const double w = works ? 2.4 : 1.9;
            for (int q = 0; q < nl; q++) { const double u = m_clamp(l * (q + 0.2 + 0.6 * hash2(seed + k * 31, salt * 7 + q)) / nl, w / 2 + 0.2, l - w / 2 - 0.2); panel(c, a, d, nn, u - w / 2, u + w / 2, y, y + R.h, 2, pane_lamp(PANE, type, false, hash2(seed * 7 + k * 131 + q, salt + 5))); }
        }
    };
    double best = 1e30, a0 = 0, a1 = 0, b0 = 0, b1 = 0; P2 ax = {1, 0};      // the tightest box round it, as building_emit finds it: a house's roof stands on that
    for (int i = 0; i < n; i++) {
        P2 e = {p[(i + 1) % n].x - p[i].x, p[(i + 1) % n].z - p[i].z}; const double l = m_sqrt(e.x * e.x + e.z * e.z); if (l < 0.5) continue;
        e.x /= l; e.z /= l; double u0 = 1e30, u1 = -1e30, v0 = 1e30, v1 = -1e30;
        for (int k = 0; k < n; k++) { const double u = p[k].x * e.x + p[k].z * e.z, v = -p[k].x * e.z + p[k].z * e.x; u0 = m_min(u0, u); u1 = m_max(u1, u); v0 = m_min(v0, v); v1 = m_max(v1, v); }
        if ((u1 - u0) * (v1 - v0) < best) { best = (u1 - u0) * (v1 - v0); ax = e; a0 = u0; a1 = u1; b0 = v0; b1 = v1; }
    }
    const bool gabled = type == B_HOUSE && area / best > 0.70 && m_min(a1 - a0, b1 - b0) <= 13.0 && area <= 330.0, own = gabled && aslant(p, n, ax); P2 peak = {0, 0}; const double in = own ? tent_point(p, n, peak) : 0;
    if (gabled && !own) {
        if (a1 - a0 < b1 - b0) { const P2 t = {-ax.z, ax.x}; const double ta0 = a0, ta1 = a1; ax = t; a0 = b0; a1 = b1; b0 = -ta1; b1 = -ta0; }
        const P2 ay = {-ax.z, ax.x}; auto C = [&](double u, double v) { return P2{ax.x * u + ay.x * v, ax.z * u + ay.z * v}; };
        const P2 q[4] = {C(a0, b0), C(a0, b1), C(a1, b1), C(a1, b0)}, nrm[4] = {{-ax.x, -ax.z}, {ay.x, ay.z}, {ax.x, ax.z}, {-ay.x, -ay.z}};
        const double W = b1 - b0, pitch = levels == 1 ? 0.62 : 0.75, ry = eave + W / 2 * pitch, inset = b.material != M_FRAME && hash2(seed, 9) < 0.6 ? m_min(W / 2, (a1 - a0) / 2 - 0.3) : 0;
        for (int i = 0; i < 4; i++) side(q[i], q[(i + 1) % 4], nrm[i], eave, i);
        const P2 r0 = C(a0 + inset, (b0 + b1) / 2), r1 = C(a1 - inset, (b0 + b1) / 2);
        auto slope = [&](P2 e0, P2 e1, P2 t1, P2 t0, V3 nn, Col col) { nn = normalize(nn); const u32 v = mb.vert(at(c, e0, eave), nn, col); mb.vert(at(c, e1, eave), nn, col); mb.vert(at(c, t1, ry), nn, col); mb.vert(at(c, t0, ry), nn, col); mb.tri(v, v + 1, v + 2); mb.tri(v, v + 2, v + 3); };
        slope(q[0], q[3], r1, r0, V3{-ay.x * pitch, 1, -ay.z * pitch}, roofc); slope(q[1], q[2], r1, r0, V3{ay.x * pitch, 1, ay.z * pitch}, roofc);
        auto end = [&](P2 e0, P2 e1, P2 t, P2 nn2) { const V3 nn = inset > 0 ? normalize(V3{nn2.x * pitch, 1, nn2.z * pitch}) : V3{nn2.x, 0, nn2.z}; const Col col = inset > 0 ? scale(roofc, 0.92) : wallc; const u32 v = mb.vert(at(c, e0, eave), nn, col); mb.vert(at(c, e1, eave), nn, col); mb.vert(at(c, t, ry), nn, col); mb.tri(v, v + 1, v + 2); };
        end(q[0], q[1], r0, nrm[0]); end(q[3], q[2], r1, nrm[2]);
        return;
    }
    for (int i = 0; i < n; i++) { const P2 a = p[i], bb = p[(i + 1) % n]; const double l = m_sqrt((bb.x - a.x) * (bb.x - a.x) + (bb.z - a.z) * (bb.z - a.z)) + 1e-9; side(a, bb, P2{(bb.z - a.z) / l, -(bb.x - a.x) / l}, in > 0 ? eave : top, i); }
    if (in > 0) { tent_roof(c, p, n, peak, eave, in * (levels == 1 ? 0.62 : 0.75), roofc); return; }
    P2 r[64]; for (int i = 0; i < n; i++) r[i] = p[n - 1 - i];
    flat_roof(c, r, n, top, flatc);
}
void building_emit(MeshBuilder& mb, const RouteData& rd, const SceneBuilding& b, const float* pts, V3 anchor, bool showConfidence, bool snow, MeshBuilder* lights, bool close) {
    Ctx c = {&mb, anchor};
    P2 p[64]; int n = b.n > 64 ? 64 : b.n;
    for (int i = 0; i < n; i++) p[i] = {pts[i * 2], pts[i * 2 + 1]};
    double area = 0;
    for (int i = 0; i < n; i++) area += p[i].x * p[(i + 1) % n].z - p[(i + 1) % n].x * p[i].z;
    // seen from above with z toward the viewer, a positive area here runs clockwise; make it so, then the
    // outward normal of edge a->b is (dz, -dx)
    const bool turned = area < 0;
    if (turned) for (int i = 0; i < n / 2; i++) { P2 t = p[i]; p[i] = p[n - 1 - i]; p[n - 1 - i] = t; }
    area = m_abs(area) / 2;
    double gmin = 1e30, gmax = -1e30, cx = 0, cz = 0;
    for (int i = 0; i < n; i++) {
        double g = world_ground(rd, p[i].x, p[i].z);
        gmin = m_min(gmin, g); gmax = m_max(gmax, g); cx += p[i].x / n; cz += p[i].z / n;
    }
    double ts, tlat;
    route_locate(rd, cx, cz, ts, tlat);
    // Its windows, doors, chimney and shops are modelled where a train passes it closely, or where the eye has come to it
    // away from the line (`close`: the free camera; src/world.cpp builds it so then)
    // The render quality (quality.h): in a lean section, far ahead, no building has them: one a train passes closely has
    // its windows' bare panes instead, on every wall but those turned from the track (leanPanes 2) or as a building far
    // from the track has them (1). In full, the windows' surrounds and sash bars, the band course and the chimney are for
    // those within trimNear of the track, and shops are seen into within shopNear.
    const Quality& Q = quality();
    const bool passed = close || passed_closely(rd, cx, cz, ts, tlat);
    bool detail = close || (passed && !LEAN);
    const bool leanPanes = passed && !detail && Q.leanPanes >= 2;
    const double away = close || (Q.trimNear >= QUALITY_ALL && Q.shopNear >= QUALITY_ALL) ? 0 : track_away(rd, cx, cz, ts, tlat);
    const bool trim = away < Q.trimNear, shopsSeen = away < Q.shopNear, backWindows = close || Q.backWindows;
    // (and whether it stands near enough for its shops to be seen into, and which way the track lies from it)
    bool shopNear = close || m_abs(tlat) < Q.buildingNear; P2 toTrack = {0, 0};
    { Frame tf = route_frame(rd, ts); double sg = tlat > 0 ? -1.0 : 1.0; toTrack = P2{tf.r.x * sg, tf.r.z * sg}; }
    if (rd.nalt > 1 && ts > rd.altS0 - 400 && ts < rd.altS1 + 400) {                // (round the Loop: the nearer of the two lines)
        double bd = m_abs(tlat) < 110 ? tlat * tlat : 1e18;
        for (int k = 0; k < rd.nalt; k++) { double dx = rd.alt[k * 3] - cx, dz = rd.alt[k * 3 + 2] - cz, d2 = dx * dx + dz * dz; if (d2 < 110.0 * 110.0 && d2 < bd) { bd = d2; shopNear = true; double dl = m_sqrt(d2) + 1e-9; toTrack = P2{dx / dl, dz / dl}; } }
    }
    int seed = b.seed, type = b.type, levels = b.levels;
    bool raised = type == B_HOUSE || type == B_FLAT || type == B_APARTMENT;
    // (its walls go down to the ground one sees all round it, which beside a street in a cutting lies lower than the land its corners were set by)
    double foot = gmin; if (m_abs(tlat) < 140 || world_other_strip(cx, cz)) for (int i = 0; i < n; i++) for (int k = 0; k < 3; k++) { const P2 &e0 = p[i], &e1 = p[(i + 1) % n]; const double u = k / 3.0; foot = m_min(foot, world_stand(rd, e0.x + (e1.x - e0.x) * u, e0.z + (e1.z - e0.z) * u)); }
    double base = m_max(foot, gmin - 8.0) - 0.3, floorY = gmax + (raised ? 0.9 : type == B_GARAGE ? 0.05 : 0.25);
    if (building_floor && area < 60 && b.levels <= 2) floorY = m_max(floorY, building_floor(cx, cz) + 0.15);      // (a bridge tender's house: a storey above the deck)
    // (by the water's edge the ground as drawn falls to the water within the last cell of its mesh: the walls are carried down to it)
    for (int i = 0; i < n; i++) { const double wl = world_water_near(rd, p[i].x, p[i].z, 30.0); if (wl < 1e29) base = m_min(base, wl - 0.3); }
    double storey = type == B_INDUSTRIAL ? WORKS_STOREY : type == B_GARAGE ? 2.5 : STOREY;
    double eave = floorY + levels * storey;
    Col wallc = b.material == M_FRAME ? pick(FRAME, 9, seed, 1) : b.material == M_STUCCO ? pick(STUCCO, 2, seed, 1) : pick(BRICK, 6, seed, 1);
    if (type == B_GARAGE) wallc = hash2(seed, 2) < 0.5 ? pick(FRAME, 9, seed, 1) : pick(BRICK, 6, seed, 1);
    Col roofc = pick(SHINGLE, 5, seed, 6);
    if (showConfidence) wallc = RATING[b.confidence - 1];
    const Col SNOW = {224, 228, 238, 255};
    Col flatc = TAR;
    if (snow) { roofc = Col{(u8)(roofc.r * 0.12 + SNOW.r * 0.88), (u8)(roofc.g * 0.12 + SNOW.g * 0.88), (u8)(roofc.b * 0.12 + SNOW.b * 0.88), 255}; flatc = SNOW; }
    // away from the track a building gets no window detail, only a lamp or two for the night
    auto farLamps = [&](P2 a, P2 bb, P2 nn, int salt, int k0 = 0) {
        double l = m_sqrt((bb.x - a.x) * (bb.x - a.x) + (bb.z - a.z) * (bb.z - a.z));
        if (l < 3 || type == B_GARAGE) return;
        P2 d = {(bb.x - a.x) / l, (bb.z - a.z) / l};
        // A wall turned toward the track is seen from it, however far off (from the 'L' whole districts are): it gets its
        // rows of windows as panes alone, where the near buildings' windows stand (no frames or sash bars: two triangles each).
        // (leanPanes: every wall but one turned from the track)
        if (SIDES || nn.x * toTrack.x + nn.z * toTrack.z > (leanPanes ? -0.5 : 0.25)) {
            bool works = type == B_INDUSTRIAL;
            double pitch = type == B_STORE ? 4.2 : works ? 3.6 : type == B_HOUSE ? 2.9 : 2.5;
            int nw = (int)((l - 0.6) / pitch);
            if (nw >= 1) {
                double sp = l / nw;
                for (int k = k0; k < levels; k++) {
                    bool shop = type == B_STORE && k == 0;
                    const WindowRow R = window_row(floorY, k, type, sp); const double y = R.y, ww = R.w, wh = R.h, sill = R.sill;
                    for (int i = 0; i < nw; i++) {
                        if (!shop && hash2(seed + salt + k * 31, i * 7 + (int)(a.x * 3)) < 0.12) continue;
                        double u = (i + 0.5) * sp;
                        win_pane(c, a, d, nn, u - ww / 2, u + ww / 2, y + sill, y + sill + wh, pane_lamp(PANE, type, shop, hash2((seed + salt) * 7 + k * 131 + i, (int)(a.z * 5))), type, shop, wallc);
                    }
                }
                return;
            }
        }
        int nl = l > 14 ? 3 : l > 7 ? 2 : 1;
        for (int k = 0; k < nl; k++) {
            double u = l * (k + 0.3 + 0.4 * hash2(seed, salt * 9 + k)) / nl, y = floorY + 0.9 + (type == B_INDUSTRIAL ? WORKS_STOREY : STOREY) * (int)(hash2(seed + k, salt) * levels * 0.999);
            panel(c, a, d, nn, u - 0.55, u + 0.55, y, y + 1.5, 2, pane_lamp(PANE, type, false, hash2(seed * 3 + k, salt + 17)));
        }
    };

    // the tightest box round the footprint
    double best = 1e30; P2 ax = {1, 0}; double a0 = 0, a1 = 0, b0 = 0, b1 = 0;
    for (int i = 0; i < n; i++) {
        P2 e = {p[(i + 1) % n].x - p[i].x, p[(i + 1) % n].z - p[i].z};
        double l = m_sqrt(e.x * e.x + e.z * e.z);
        if (l < 0.5) continue;
        e.x /= l; e.z /= l;
        double u0 = 1e30, u1 = -1e30, v0 = 1e30, v1 = -1e30;
        for (int k = 0; k < n; k++) {
            double u = p[k].x * e.x + p[k].z * e.z, v = -p[k].x * e.z + p[k].z * e.x;
            u0 = m_min(u0, u); u1 = m_max(u1, u); v0 = m_min(v0, v); v1 = m_max(v1, v);
        }
        if ((u1 - u0) * (v1 - v0) < best) { best = (u1 - u0) * (v1 - v0); ax = e; a0 = u0; a1 = u1; b0 = v0; b1 = v1; }
    }
    // A pitched roof is a house's or a garage's, and only one of a house's size: across more than about
    // 13 m, or over more than 330 m2, a building of the time had a flat (or all but flat) roof, whatever
    // today's map calls it. (A hall 40 m across was getting a ridge 15 m high.)
    double shortSide = m_min(u1_span(a0, a1), u1_span(b0, b1));
    bool pitched = (type == B_HOUSE || type == B_GARAGE) && area / best > 0.70 && shortSide <= 13.0 && area <= 330.0;
    P2 peak = {0, 0}; double tent = 0; if (pitched && aslant(p, n, ax)) { pitched = false; tent = tent_point(p, n, peak); }
    P2 q[4];
    if (pitched) {                                          // build on the box, long side first
        if (a1 - a0 < b1 - b0) { P2 t = {-ax.z, ax.x}; double ta0 = a0, ta1 = a1; ax = t; a0 = b0; a1 = b1; b0 = -ta1; b1 = -ta0; }
        P2 ay = {-ax.z, ax.x};
        auto C = [&](double u, double v) { return P2{ax.x * u + ay.x * v, ax.z * u + ay.z * v}; };
        q[0] = C(a0, b0); q[1] = C(a0, b1); q[2] = C(a1, b1); q[3] = C(a1, b0);          // clockwise from above
        double W = b1 - b0, pitch = type == B_GARAGE ? 0.45 : levels == 1 ? 0.62 : 0.75, rise = W / 2 * pitch, ov = 0.35;
        bool hip = type == B_HOUSE && b.material != M_FRAME && hash2(seed, 9) < 0.6;        // brick bungalows are mostly hipped
        P2 nrm[4] = {{-ax.x, -ax.z}, {ay.x, ay.z}, {ax.x, ax.z}, {-ay.x, -ay.z}};
        for (int i = 0; i < 4; i++) {
            wall(c, q[i], q[(i + 1) % 4], nrm[i], base, eave, wallc);
            const bool back = !backWindows && nrm[i].x * toTrack.x + nrm[i].z * toTrack.z < -0.5;      // (the render quality: no windows on the wall turned from the track)
            if (detail && type == B_HOUSE && !back) windows(c, q[i], q[(i + 1) % 4], nrm[i], floorY, levels, type, seed + i, wallc, 0, trim);
            else if (!detail || back) farLamps(q[i], q[(i + 1) % 4], nrm[i], i);
        }
        if (type == B_GARAGE && detail) {                   // the door, on one end
            P2 d = {q[1].x - q[0].x, q[1].z - q[0].z}; double l = m_sqrt(d.x * d.x + d.z * d.z); d.x /= l; d.z /= l;
            if (l > 3.2) panel(c, q[0], d, nrm[0], l / 2 - 1.3, l / 2 + 1.3, floorY, floorY + 2.1, 2, scale(TRIM, 0.8));
        }
        double inset = hip ? m_min(W / 2, (a1 - a0) / 2 - 0.3) : 0;
        P2 r0 = C(a0 + inset, (b0 + b1) / 2), r1 = C(a1 - inset, (b0 + b1) / 2);
        P2 e0 = C(a0 - ov, b0 - ov), e1 = C(a0 - ov, b1 + ov), e2 = C(a1 + ov, b1 + ov), e3 = C(a1 + ov, b0 - ov);
        double ey = eave - ov * pitch, ry = eave + rise;
        auto face = [&](P2 u0, double y0, P2 u1, double y1, P2 u2, double y2, Col col) {
            V3 A = at(c, u0, y0), B = at(c, u1, y1), Cc = at(c, u2, y2), nn = normalize(cross(B - A, Cc - A));
            if (nn.y < 0) nn = nn * -1.0;
            u32 v = mb.vert(A, nn, col); mb.vert(B, nn, col); mb.vert(Cc, nn, col);
            mb.tri(v, v + 1, v + 2);
        };
        face(e0, ey, e3, ey, r1, ry, roofc); face(e0, ey, r1, ry, r0, ry, roofc);
        face(e1, ey, r0, ry, r1, ry, roofc); face(e1, ey, r1, ry, e2, ey, roofc);
        if (hip) { face(e0, ey, r0, ry, e1, ey, scale(roofc, 0.92)); face(e3, ey, e2, ey, r1, ry, scale(roofc, 0.92)); }
        else {                                              // gable ends in the wall colour
            // (with the wall's own outward normal: worked out from the triangle it came out facing
            // inward as often as not, and a gable in shade was lit as if the sun were on it)
            auto gable = [&](P2 u0, P2 u1, P2 top, P2 nn2) {
                V3 nn = {nn2.x, 0, nn2.z};
                u32 v = mb.vert(at(c, u0, eave), nn, wallc); mb.vert(at(c, u1, eave), nn, wallc); mb.vert(at(c, top, ry), nn, wallc);
                mb.tri(v, v + 1, v + 2);
            };
            gable(q[0], q[1], C(a0, (b0 + b1) / 2), nrm[0]); gable(q[3], q[2], C(a1, (b0 + b1) / 2), nrm[2]);
        }
        if (type == B_HOUSE && detail && trim) {            // chimney
            double u = a0 + (a1 - a0) * (0.3 + 0.4 * hash2(seed, 12)), v = (b0 + b1) / 2 + W * 0.22;
            P2 k[4] = {C(u - 0.3, v - 0.3), C(u - 0.3, v + 0.3), C(u + 0.3, v + 0.3), C(u + 0.3, v - 0.3)};
            for (int i = 0; i < 4; i++) wall(c, k[i], k[(i + 1) % 4], nrm[i], eave, ry + 0.7, pick(BRICK, 6, seed, 14));
            flat_roof(c, k, 4, ry + 0.7, TAR);
        }
        return;
    }
    // flat roof behind a parapet with a stone coping
    double parapet = type == B_GARAGE ? 0.15 : 0.75, top = eave + parapet;
    const unsigned party = building_party && !(tent > 0) ? building_party(b, pts) : 0;
    // A store has its shop windows on the walls that face a street, and plain wall at that height on the others (a party
    // wall, the back on the alley). Near the track the shops themselves are seen through the windows. The wall that most
    // faces the track is laid out first, so its shops are the deepest; the others fit about them. A store that faces no
    // street the map knows of is given a front toward the track.
    bool shopEdge[64], street[64]; Placed placed[24]; int nplaced = 0, nstreet = 0;
    for (int i = 0; i < n && i < 64; i++) {
        shopEdge[i] = false; street[i] = false;
        if (type != B_STORE) continue;
        P2 a = p[i], bb = p[(i + 1) % n];
        double l = m_sqrt((bb.x - a.x) * (bb.x - a.x) + (bb.z - a.z) * (bb.z - a.z));
        if (l < 4.9) continue;
        P2 nn = {(bb.z - a.z) / l, -(bb.x - a.x) / l};
        street[i] = !building_faces_street || building_faces_street((a.x + bb.x) / 2, (a.z + bb.z) / 2, nn.x, nn.z, l);
        if (street[i]) nstreet++;
    }
    if (type == B_STORE && !nstreet && n <= 64) {
        int bi = -1; double bf = 0.2;
        for (int i = 0; i < n; i++) {
            P2 a = p[i], bb = p[(i + 1) % n];
            double l = m_sqrt((bb.x - a.x) * (bb.x - a.x) + (bb.z - a.z) * (bb.z - a.z));
            if (l < 4.9) continue;
            double f = ((bb.z - a.z) * toTrack.x - (bb.x - a.x) * toTrack.z) / l * (0.6 + 0.4 * m_min(l / 12, 1.0));
            if (f > bf) { bf = f; bi = i; }
        }
        if (bi >= 0) street[bi] = true;
    }
    if (type == B_STORE && detail && !showConfidence && shopNear && shopsSeen && n <= 64) {
        int order[64]; double score[64]; int ne = 0;
        for (int i = 0; i < n; i++) {
            P2 a = p[i], bb = p[(i + 1) % n];
            double l = m_sqrt((bb.x - a.x) * (bb.x - a.x) + (bb.z - a.z) * (bb.z - a.z));
            if (l < 4.9 || !street[i]) continue;
            P2 nn = {(bb.z - a.z) / l, -(bb.x - a.x) / l};
            double f = nn.x * toTrack.x + nn.z * toTrack.z;
            int k = ne++; score[k] = f * (0.6 + 0.4 * m_min(l / 12, 1.0)); order[k] = i;
            while (k > 0 && score[k - 1] < score[k]) { double ts_ = score[k]; score[k] = score[k - 1]; score[k - 1] = ts_; int to = order[k]; order[k] = order[k - 1]; order[k - 1] = to; k--; }
        }
        for (int e = 0; e < ne; e++) {
            int i = order[e]; P2 a = p[i], bb = p[(i + 1) % n];
            double l = m_sqrt((bb.x - a.x) * (bb.x - a.x) + (bb.z - a.z) * (bb.z - a.z));
            P2 nn = {(bb.z - a.z) / l, -(bb.x - a.x) / l};
            double depth = 0;
            for (int k = 0; k < n; k++) depth = m_max(depth, (a.x - p[k].x) * nn.x + (a.z - p[k].z) * nn.z);
            shopEdge[i] = shopfront(c, a, bb, nn, base, floorY, top - 0.22, wallc, seed + i, depth, p, n, placed, nplaced);
        }
    }
    for (int i = 0; i < n; i++) {
        P2 a = p[i], bb = p[(i + 1) % n];
        double l = m_sqrt((bb.x - a.x) * (bb.x - a.x) + (bb.z - a.z) * (bb.z - a.z));
        if (l < 0.05) continue;
        P2 nn = {(bb.z - a.z) / l, -(bb.x - a.x) / l};
        bool open = i < 64 && shopEdge[i];
        const int own = turned ? (2 * n - 2 - i) % n : i;       // (the edge's number in the scene's table)
        if (own < 32 && party >> own & 1) {                      // in a neighbour's wall: the parapet stands inside it
            const P2 a2 = {a.x - nn.x * PARTY_IN, a.z - nn.z * PARTY_IN}, b2 = {bb.x - nn.x * PARTY_IN, bb.z - nn.z * PARTY_IN};
            if (!open) wall(c, a, bb, nn, base, eave, wallc);
            wall(c, a2, b2, nn, eave, top - 0.22, wallc); wall(c, a2, b2, nn, top - 0.22, top, showConfidence ? wallc : STONE);
        } else if (tent > 0) wall(c, a, bb, nn, base, eave, wallc);      // (its roof comes down to the wall)
        else {
            if (!open) wall(c, a, bb, nn, base, top - 0.22, wallc);
            wall(c, a, bb, nn, top - 0.22, top, showConfidence ? wallc : STONE);
        }
        const bool back = !backWindows && !open && nn.x * toTrack.x + nn.z * toTrack.z < -0.5;
        if (!detail || back) farLamps(a, bb, nn, i, leanPanes && type == B_STORE && i < 64 && !street[i] ? 1 : 0);
        if (detail && type != B_GARAGE && !back) {
            windows(c, a, bb, nn, floorY, levels, type, seed + i, wallc, open || (type == B_STORE && i < 64 && !street[i]) ? 1 : 0, trim);      // (no shop windows on a wall that faces no street)
            if (type != B_INDUSTRIAL && l > 3 && trim && !(tent > 0))      // a band course under the parapet
                panel(c, a, P2{(bb.x - a.x) / l, (bb.z - a.z) / l}, nn, 0, l, eave - 0.05, eave + 0.18, 2, showConfidence ? wallc : STONE);
        }
    }
    // yard lights on the walls of the larger shops, works and public buildings
    if (lights && area > 450 && (type == B_STORE || type == B_INDUSTRIAL || type == B_CIVIC))
        for (int i = 0; i < n; i++) {
            P2 a = p[i], bb = p[(i + 1) % n];
            double l = m_sqrt((bb.x - a.x) * (bb.x - a.x) + (bb.z - a.z) * (bb.z - a.z));
            if (l < 11) continue;
            P2 d = {(bb.x - a.x) / l, (bb.z - a.z) / l}, nn = {d.z, -d.x};
            int nl = (int)(l / 22) + 1;
            for (int k = 0; k < nl; k++) {
                double u = l * (k + 0.5) / nl, y = floorY + (type == B_INDUSTRIAL ? 4.6 : 3.4);
                { const double out = 0.572; P2 l0 = {a.x + d.x * (u - 0.16) + nn.x * out, a.z + d.z * (u - 0.16) + nn.z * out}, l1 = {a.x + d.x * (u + 0.16) + nn.x * out, a.z + d.z * (u + 0.16) + nn.z * out}; wall(c, l0, l1, nn, y, y + 0.28, rgb(0.93, 0.90, 0.78, 0)); }
                P2 g = {a.x + d.x * u + nn.x * 3.2, a.z + d.z * u + nn.z * 3.2};
                light_pool(*lights, V3{g.x, world_ground(rd, g.x, g.z) + 0.3, g.z} - anchor, 8.5, 0.24);
            }
        }
    if (tent > 0) { tent_roof(c, p, n, peak, eave, tent * (type == B_GARAGE ? 0.45 : levels == 1 ? 0.62 : 0.75), roofc); return; }
    P2 r[64];
    for (int i = 0; i < n; i++) r[i] = p[n - 1 - i];        // counter-clockwise for the roof
    flat_roof(c, r, n, eave + 0.1, flatc);
}
