// Freight cars of about 1950.
//
// What they are. The North Shore's own freight cars stayed on its own rails (CERA Bulletin 107, p. 171: "restricted to
// the home road and not interchanged"), and its gondolas had been cut down to flats by the war: the cars in its yards and
// trains were other railroads', come over the interchanges (the Chicago & North Western at Oakton Street and North
// Chicago, the Milwaukee Road at Racine, the Elgin, Joliet & Eastern at Rondout, the Soo Line at Mundelein), behind one
// of its own red cabooses. So the kinds here are the common cars of the day, in the paint of the roads that handed them
// over and of the roads whose cars went everywhere:
//   - the 40 ft steel box car of the Association of American Railroads' 1937 design (40 ft 6 in by 9 ft 2 in by 10 ft
//     inside, truck centres 30 ft 8 1/2 in), Murphy panel roof, Dreadnaught ends, Youngstown door of 6 ft;
//   - the 50 ft 6 in automobile car with double doors (the 1942 standard, 10 ft 6 in inside height), for Nash at Kenosha;
//   - a 40 ft steel ice refrigerator car, hatches at the four corners of the roof;
//   - the AAR's 50-ton offset-side twin hopper, 33 ft inside, for the coal that was most of the line's freight;
//   - a 41 ft 6 in steel gondola with fixed ends; an 8,000 gallon single-dome tank car; a 53 ft 6 in flat car;
//   - the North Shore's steel cabooses 1002-1006 (American Car & Foundry, 1927-29), from the bulletin's photographs.
// ESTIMATED: every dimension but those given above. They are the usual figures for these designs as remembered, not
// read from the builders' drawings (the Car Builders' Cyclopedia of 1940-46 has them; not yet seen), and the caboose
// is scaled from a photograph by its 33 in wheels. Paint and lettering are each road's scheme of about 1950 in outline;
// the car numbers are made up within plausible series. Lettering and heralds are strokes and outlines (no textures).
//
// Forms. A car is built four times (freight.h): close, with ladders, brake gear, door corrugations, roof seams and the
// small stencilled lines; near, the same without the small work; mid, its main shapes and flat wheels; far, a block. The
// simulator picks one by the car's distance from the eye, so a yard of a hundred cars costs a few thousand triangles.
#include "freight.h"
#include "lettering.h"

namespace {
typedef MeshBuilder MB;
// A locomotive at work (freight_build_working): the pole it runs on is left off its hook and out of the mesh, for the
// simulator to draw raised to the wire (freight_pole): the one that trails from the B end when the A end leads.
bool WORKING = false;
const double WR = 0.419, WB = 1.676;      // 33 in wheels on a 5 ft 6 in wheelbase
const double CPL = 0.876;                 // the coupler's centre above the rail, 34 1/2 in
const double TAU = 2 * PI;

struct C3 { float r, g, b; };
inline Col col(const C3& c, double k = 1) { return rgb(c.r * k, c.g * k, c.b * k); }
inline Col mixc(Col a, Col b, double t) { return Col{(u8)(a.r + (b.r - a.r) * t), (u8)(a.g + (b.g - a.g) * t), (u8)(a.b + (b.b - a.b) * t), a.a}; }

// a face with its outside towards `out`
void qf(MB& mb, V3 a, V3 b, V3 c, V3 d, Col k, V3 out) {
    if (dot(cross(b - a, d - a), out) >= 0) mb.quad(a, b, c, d, k); else mb.quad(d, c, b, a, k);
}
void tf(MB& mb, V3 a, V3 b, V3 c, Col k, V3 out) {
    V3 n = normalize(cross(b - a, c - a)); if (dot(n, out) < 0) n = n * -1.0;
    u32 i = mb.vert(a, n, k); mb.vert(b, n, k); mb.vert(c, n, k); mb.tri(i, i + 1, i + 2);
}
enum { NX = 1, PX = 2, NY = 4, PY = 8, NZ = 16, PZ = 32, ALLF = 63, AROUND = NX | PX | NZ | PZ };
void box(MB& mb, double x0, double x1, double y0, double y1, double z0, double z1, Col c, int f = ALLF) {
    if (x1 < x0) { double t = x0; x0 = x1; x1 = t; }
    if (z1 < z0) { double t = z0; z0 = z1; z1 = t; }
    if (f & NX) mb.quad(V3{x0, y0, z0}, V3{x0, y0, z1}, V3{x0, y1, z1}, V3{x0, y1, z0}, c);
    if (f & PX) mb.quad(V3{x1, y0, z1}, V3{x1, y0, z0}, V3{x1, y1, z0}, V3{x1, y1, z1}, c);
    if (f & NY) mb.quad(V3{x0, y0, z0}, V3{x1, y0, z0}, V3{x1, y0, z1}, V3{x0, y0, z1}, c);
    if (f & PY) mb.quad(V3{x0, y1, z1}, V3{x1, y1, z1}, V3{x1, y1, z0}, V3{x0, y1, z0}, c);
    if (f & NZ) mb.quad(V3{x1, y0, z0}, V3{x0, y0, z0}, V3{x0, y1, z0}, V3{x1, y1, z0}, c);
    if (f & PZ) mb.quad(V3{x0, y0, z1}, V3{x1, y0, z1}, V3{x1, y1, z1}, V3{x0, y1, z1}, c);
}
// A point of a side, sd +1 the car's right and -1 its left: u along it as it is read from outside, left to right;
// of an end, e +1 the B end and -1 the A end: w across it the same way.
inline V3 SP(int sd, double X, double u, double y) { return V3{sd * X, y, -sd * u}; }
inline V3 EP(int e, double Z, double w, double y) { return V3{e * w, y, e * Z}; }
void sq(MB& mb, int sd, double X, double u0, double u1, double y0, double y1, Col c) {
    qf(mb, SP(sd, X, u0, y0), SP(sd, X, u1, y0), SP(sd, X, u1, y1), SP(sd, X, u0, y1), c, V3{(double)sd, 0, 0});
}
void eq(MB& mb, int e, double Z, double w0, double w1, double y0, double y1, Col c) {
    qf(mb, EP(e, Z, w0, y0), EP(e, Z, w1, y0), EP(e, Z, w1, y1), EP(e, Z, w0, y1), c, V3{0, 0, (double)e});
}
// a ridge pressed out of a side or an end: along it (hrib) or up it (vrib), d proud, hh its half width
void hrib_s(MB& mb, int sd, double X, double u0, double u1, double yc, double hh, double d, Col c) {
    const V3 o = {(double)sd, 0, 0};
    qf(mb, SP(sd, X, u0, yc - hh), SP(sd, X, u1, yc - hh), SP(sd, X + d, u1, yc), SP(sd, X + d, u0, yc), c, o + V3{0, -0.6, 0});
    qf(mb, SP(sd, X + d, u0, yc), SP(sd, X + d, u1, yc), SP(sd, X, u1, yc + hh), SP(sd, X, u0, yc + hh), c, o + V3{0, 0.6, 0});
}
void hrib_e(MB& mb, int e, double Z, double w0, double w1, double yc, double hh, double d, Col c) {
    const V3 o = {0, 0, (double)e};
    qf(mb, EP(e, Z, w0, yc - hh), EP(e, Z, w1, yc - hh), EP(e, Z + d, w1 - hh, yc), EP(e, Z + d, w0 + hh, yc), c, o + V3{0, -0.6, 0});
    qf(mb, EP(e, Z + d, w0 + hh, yc), EP(e, Z + d, w1 - hh, yc), EP(e, Z, w1, yc + hh), EP(e, Z, w0, yc + hh), c, o + V3{0, 0.6, 0});
}
// a tube along the car, and its closed or dished ends
void tube_z(MB& mb, double xc, double yc, double r, double z0, double z1, int n, Col c, int caps = 3) {
    const u32 b = (u32)mb.v.n;
    for (int k = 0; k <= n; k++) {
        const double a = TAU * k / n; const V3 nr = {m_cos(a), m_sin(a), 0};
        mb.vert(V3{xc + r * nr.x, yc + r * nr.y, z0}, nr, c); mb.vert(V3{xc + r * nr.x, yc + r * nr.y, z1}, nr, c);
    }
    for (int k = 0; k < n; k++) { mb.tri(b + 2 * k, b + 2 * k + 1, b + 2 * k + 3); mb.tri(b + 2 * k, b + 2 * k + 3, b + 2 * k + 2); }
    for (int e = 0; e < 2; e++) {
        if (!(caps & (1 << e))) continue;
        const double z = e ? z1 : z0; const V3 nr = {0, 0, e ? 1.0 : -1.0};
        const u32 cb = mb.vert(V3{xc, yc, z}, nr, c);
        for (int k = 0; k <= n; k++) { const double a = TAU * k / n; mb.vert(V3{xc + r * m_cos(a), yc + r * m_sin(a), z}, nr, c); }
        for (int k = 0; k < n; k++) mb.tri(cb, cb + 1 + k, cb + 2 + k);
    }
}
void head_z(MB& mb, double xc, double yc, double r, double z, int dir, int n, Col c) {       // a dished head, bulging the way dir points
    const double rr[4] = {1.0, 0.86, 0.52, 0.0}, zz[4] = {0, 0.11, 0.24, 0.29}, sl[4] = {0.25, 0.62, 0.92, 1.0};
    const u32 b = (u32)mb.v.n;
    for (int j = 0; j < 4; j++) for (int k = 0; k <= n; k++) {
        const double a = TAU * k / n, cs = m_sqrt(1 - sl[j] * sl[j]);
        mb.vert(V3{xc + r * rr[j] * m_cos(a), yc + r * rr[j] * m_sin(a), z + dir * zz[j] * r}, V3{cs * m_cos(a), cs * m_sin(a), dir * sl[j]}, c);
    }
    for (int j = 0; j < 3; j++) for (int k = 0; k < n; k++) {
        const u32 p = b + j * (n + 1) + k, q = p + (n + 1);
        mb.tri(p, p + 1, q + 1); if (j < 2) mb.tri(p, q + 1, q);
    }
}
void tube_y(MB& mb, double xc, double zc, double r, double y0, double y1, int n, Col c, bool top) {
    const u32 b = (u32)mb.v.n;
    for (int k = 0; k <= n; k++) {
        const double a = TAU * k / n; const V3 nr = {m_cos(a), 0, m_sin(a)};
        mb.vert(V3{xc + r * nr.x, y0, zc + r * nr.z}, nr, c); mb.vert(V3{xc + r * nr.x, y1, zc + r * nr.z}, nr, c);
    }
    for (int k = 0; k < n; k++) { mb.tri(b + 2 * k, b + 2 * k + 1, b + 2 * k + 3); mb.tri(b + 2 * k, b + 2 * k + 3, b + 2 * k + 2); }
    if (top) {
        const V3 up = {0, 1, 0}; const u32 cb = mb.vert(V3{xc, y1 + r * 0.12, zc}, up, c);
        for (int k = 0; k <= n; k++) { const double a = TAU * k / n; mb.vert(V3{xc + r * m_cos(a), y1, zc + r * m_sin(a)}, normalize(V3{m_cos(a) * 0.5, 1, m_sin(a) * 0.5}), c); }
        for (int k = 0; k < n; k++) mb.tri(cb, cb + 1 + k, cb + 2 + k);
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// Stencilling: strokes on a sheet (a side, an end, or the round of a tank), from the car lettering's alphabet.
struct Sheet {
    V3 o, a, b, n;            // where its origin is; the way it is read, up, and out
    double cylR = 0, cylY = 0;  // on a tank: its radius and the height of its axis (the strokes are wrapped on it)
    V3 at(double u, double v) const {
        V3 p = o + a * u + b * v;
        if (cylR > 0) { double s = m_clamp((p.y - cylY) / cylR, -0.985, 0.985); p.x = (n.x > 0 ? 1 : -1) * (m_sqrt(1 - s * s) * cylR + 0.010); }
        return p;
    }
    V3 out(double v) const {
        if (cylR <= 0) return n;
        double s = m_clamp((o.y + v - cylY) / cylR, -0.985, 0.985); return V3{(n.x > 0 ? 1 : -1) * m_sqrt(1 - s * s), s, 0};
    }
};
Sheet side_sheet(int sd, double X, double uc, double yc) { Sheet s; s.o = SP(sd, X, uc, yc); s.a = V3{0, 0, -(double)sd}; s.b = V3{0, 1, 0}; s.n = V3{(double)sd, 0, 0}; return s; }
Sheet end_sheet(int e, double Z, double wc, double yc) { Sheet s; s.o = EP(e, Z, wc, yc); s.a = V3{(double)e, 0, 0}; s.b = V3{0, 1, 0}; s.n = V3{0, 0, (double)e}; return s; }
Sheet tank_sheet(int sd, double r, double axisY, double uc, double yc) { Sheet s = side_sheet(sd, r, uc, yc); s.cylR = r; s.cylY = axisY; return s; }

void stroke(MB& mb, const Sheet& S, double u0, double v0, double u1, double v1, double th, Col c, bool square = false) {
    double du = u1 - u0, dv = v1 - v0; const double l = m_sqrt(du * du + dv * dv); if (l < 1e-6) return;
    du /= l; dv /= l;
    const double hu = -dv * th / 2, hv = du * th / 2, eu = square ? 0 : du * th / 2, ev = square ? 0 : dv * th / 2;
    qf(mb, S.at(u0 - eu - hu, v0 - ev - hv), S.at(u1 + eu - hu, v1 + ev - hv), S.at(u1 + eu + hu, v1 + ev + hv), S.at(u0 - eu + hu, v0 - ev + hv), c, S.out((v0 + v1) / 2));
}
double text_width(const char* s, double h, double gap) {
    const double u = h / 6; double W = -gap * u, w;
    for (const char* p = s; *p; p++) { glyph(*p, w); W += (w + gap) * u; }
    return W;
}
// a line of lettering h high with its foot at (u, v): align 0 centred there, -1 beginning, +1 ending; rot turns it about that point
void text(MB& mb, const Sheet& S, const char* s, double u, double v, double h, Col c, int align = 0, double rot = 0, double weight = 0.15, double gap = 1.5) {
    const double g = h / 6, th = h * weight, W = text_width(s, h, gap), cr = m_cos(rot), sr = m_sin(rot);
    double pen = align == 0 ? -W / 2 : align < 0 ? 0 : -W, w;
    for (const char* p = s; *p; p++) {
        const char* gl = glyph(*p, w);
        bool have = false; double pu = 0, pv = 0;
        for (; *gl; gl += (*gl == ' ' ? 1 : 2)) {
            if (*gl == ' ') { have = false; continue; }
            const double gu = pen + (gl[0] - 'a') / 2.0 * g, gv = (gl[1] - 'a') / 2.0 * g;
            if (have) stroke(mb, S, u + pu * cr - pv * sr, v + pu * sr + pv * cr, u + gu * cr - gv * sr, v + gu * sr + gv * cr, th, c);
            pu = gu; pv = gv; have = true;
        }
        pen += (w + gap) * g;
    }
}
void ring(MB& mb, const Sheet& S, double u, double v, double ru, double rv, double th, int n, Col c) {
    for (int k = 0; k < n; k++) {
        const double a0 = TAU * k / n, a1 = TAU * (k + 1) / n;
        stroke(mb, S, u + ru * m_cos(a0), v + rv * m_sin(a0), u + ru * m_cos(a1), v + rv * m_sin(a1), th, c);
    }
}
void outline(MB& mb, const Sheet& S, double u, double v, const double (*pt)[2], int n, double k, double th, Col c, double rot = 0) {
    const double cr = m_cos(rot), sr = m_sin(rot);
    for (int i = 0; i < n; i++) {
        const double* p = pt[i]; const double* q = pt[(i + 1) % n];
        stroke(mb, S, u + (p[0] * cr - p[1] * sr) * k, v + (p[0] * sr + p[1] * cr) * k, u + (q[0] * cr - q[1] * sr) * k, v + (q[0] * sr + q[1] * cr) * k, th, c);
    }
}
// what lettering comes to at a distance: a pale patch the size of the line
void smudge(MB& mb, const Sheet& S, const char* s, double u, double v, double h, Col body, Col ink, int align = 0) {
    const double w = text_width(s, h, 1.5), a = align == 0 ? u - w / 2 : align < 0 ? u : u - w;
    qf(mb, S.at(a, v + h * 0.12), S.at(a + w, v + h * 0.12), S.at(a + w, v + h * 0.88), S.at(a, v + h * 0.88), mixc(body, ink, 0.42), S.out(v + h / 2));
}
// The roads' heralds, in outline as they were stencilled in one colour on a freight car: r is half the herald's height.
// full: with the words inside it (the close form); otherwise its outline and its chief word.
enum { H_NONE, H_CNW, H_MILW, H_PRR, H_NYC, H_ATSF, H_CBQ, H_IC, H_SOO, H_EJE, H_GTW, H_UP, H_SP, H_NSL };
void herald(MB& mb, const Sheet& S, int kind, double u, double v, double r, Col c, bool full) {
    const double th = r * 0.07; const int n = full ? 20 : 12;
    switch (kind) {
    case H_CNW: {         // the ball and bar: a circle crossed by a bar that climbs to the right, NORTH WESTERN on it
        const double rot = 0.21; const double bar[4][2] = {{-1.42, -0.20}, {1.42, -0.20}, {1.42, 0.20}, {-1.42, 0.20}};
        ring(mb, S, u, v, r, r, th, n, c); outline(mb, S, u, v, bar, 4, r, th, c, rot);
        if (full) {
            text(mb, S, "NORTH WESTERN", u + r * 0.03, v - r * 0.13, r * 0.25, c, 0, rot, 0.16, 1.1);
            text(mb, S, "CHICAGO &", u - r * 0.12, v + r * 0.42, r * 0.17, c, 0, rot, 0.16, 1.0); text(mb, S, "LINE", u + r * 0.14, v - r * 0.66, r * 0.19, c, 0, rot, 0.16, 1.2);
        }
        break; }
    case H_MILW: {        // the tilted rectangle: THE MILWAUKEE ROAD
        const double rot = 0.17; const double box4[4][2] = {{-1.30, -0.80}, {1.30, -0.80}, {1.30, 0.80}, {-1.30, 0.80}};
        outline(mb, S, u, v, box4, 4, r, th * 1.3, c, rot);
        text(mb, S, "MILWAUKEE", u + r * 0.03, v - r * 0.16, r * 0.34, c, 0, rot, 0.17, 1.0);
        if (full) { text(mb, S, "THE", u - r * 0.10, v + r * 0.34, r * 0.24, c, 0, rot, 0.17, 1.2); text(mb, S, "ROAD", u + r * 0.12, v - r * 0.62, r * 0.28, c, 0, rot, 0.17, 1.4); }
        break; }
    case H_PRR: {         // the keystone in a circle
        const double key[8][2] = {{-0.62, 0.52}, {0.62, 0.52}, {0.54, 0.20}, {0.36, 0.20}, {0.25, -0.58}, {-0.25, -0.58}, {-0.36, 0.20}, {-0.54, 0.20}};
        ring(mb, S, u, v, r, r, th, n, c); outline(mb, S, u, v, key, 8, r, th, c);
        if (full) text(mb, S, "PRR", u, v - r * 0.10, r * 0.30, c, 0, 0, 0.17, 0.8);
        break; }
    case H_NYC: {         // the oval: NEW YORK CENTRAL SYSTEM
        ring(mb, S, u, v, r * 1.55, r, th, n + 4, c);
        text(mb, S, "CENTRAL", u, v - r * 0.20, r * 0.40, c, 0, 0, 0.17, 1.0);
        if (full) { ring(mb, S, u, v, r * 1.40, r * 0.86, th * 0.6, n + 4, c); text(mb, S, "NEW YORK", u, v + r * 0.32, r * 0.25, c, 0, 0, 0.17, 1.0); text(mb, S, "SYSTEM", u, v - r * 0.60, r * 0.24, c, 0, 0, 0.17, 1.0); }
        break; }
    case H_ATSF: {        // the cross in a circle
        const double hb[4][2] = {{-1.0, -0.24}, {1.0, -0.24}, {1.0, 0.24}, {-1.0, 0.24}}, vb[4][2] = {{-0.24, -1.0}, {0.24, -1.0}, {0.24, 1.0}, {-0.24, 1.0}};
        ring(mb, S, u, v, r, r, th, n, c); outline(mb, S, u, v, hb, 4, r, th, c); outline(mb, S, u, v, vb, 4, r, th, c);
        text(mb, S, "SANTA FE", u, v - r * 0.13, r * 0.27, c, 0, 0, 0.17, 0.9);
        break; }
    case H_CBQ: {         // the rectangle: BURLINGTON ROUTE
        const double box4[4][2] = {{-1.45, -0.85}, {1.45, -0.85}, {1.45, 0.85}, {-1.45, 0.85}};
        outline(mb, S, u, v, box4, 4, r, th * 1.2, c);
        text(mb, S, "BURLINGTON", u, v + r * 0.06, r * 0.40, c, 0, 0, 0.17, 0.9);
        if (full) text(mb, S, "ROUTE", u, v - r * 0.56, r * 0.36, c, 0, 0, 0.17, 1.6);
        break; }
    case H_IC: {          // the diamond
        const double dia[4][2] = {{-1.55, 0}, {0, -0.95}, {1.55, 0}, {0, 0.95}};
        outline(mb, S, u, v, dia, 4, r, th * 1.2, c);
        text(mb, S, "ILLINOIS", u, v + r * 0.04, r * 0.26, c, 0, 0, 0.17, 1.0); text(mb, S, "CENTRAL", u, v - r * 0.34, r * 0.26, c, 0, 0, 0.17, 1.0);
        break; }
    case H_SOO: {
        const double box4[4][2] = {{-1.5, -0.55}, {1.5, -0.55}, {1.5, 0.55}, {-1.5, 0.55}};
        outline(mb, S, u, v, box4, 4, r, th, c); text(mb, S, "SOO LINE", u, v - r * 0.30, r * 0.60, c, 0, 0, 0.17, 1.0);
        break; }
    case H_EJE: {         // the Chicago Outer Belt's circle
        ring(mb, S, u, v, r, r, th, n, c); if (full) ring(mb, S, u, v, r * 0.70, r * 0.70, th * 0.7, n, c);
        text(mb, S, "EJ&E", u, v - r * 0.17, r * 0.34, c, 0, 0, 0.18, 0.8);
        break; }
    case H_GTW: {         // the tilted wafer
        const double rot = 0.20; const double box4[4][2] = {{-1.45, -0.70}, {1.45, -0.70}, {1.45, 0.70}, {-1.45, 0.70}};
        outline(mb, S, u, v, box4, 4, r, th * 1.2, c, rot);
        text(mb, S, "GRAND TRUNK", u + r * 0.02, v + r * 0.03, r * 0.30, c, 0, rot, 0.17, 0.9);
        if (full) text(mb, S, "WESTERN", u + r * 0.10, v - r * 0.46, r * 0.30, c, 0, rot, 0.17, 1.0);
        break; }
    case H_UP: {          // the shield
        const double sh[7][2] = {{-0.80, 1.0}, {0.80, 1.0}, {0.80, 0.05}, {0.52, -0.62}, {0, -1.0}, {-0.52, -0.62}, {-0.80, 0.05}};
        outline(mb, S, u, v, sh, 7, r, th, c);
        stroke(mb, S, u - r * 0.80, v + r * 0.52, u + r * 0.80, v + r * 0.52, th, c);
        if (full) { text(mb, S, "UNION", u, v + r * 0.62, r * 0.24, c, 0, 0, 0.17, 0.7); text(mb, S, "PACIFIC", u, v + r * 0.08, r * 0.24, c, 0, 0, 0.17, 0.5); }
        break; }
    case H_SP: {
        ring(mb, S, u, v, r, r, th, n, c); if (full) { ring(mb, S, u, v, r * 0.74, r * 0.74, th * 0.7, n, c); text(mb, S, "SP", u, v - r * 0.22, r * 0.44, c, 0, 0, 0.18, 1.0); }
        break; }
    default: break;
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// Running gear: the cast-steel truck with its side frames, springs and journal boxes; the coupler.
void wheel(MB& mb, int sd, double zc, int n, Col tread, Col face) {
    const double x0 = sd * 0.69, x1 = sd * 0.83; const u32 b = (u32)mb.v.n;
    for (int k = 0; k <= n; k++) {
        const double a = TAU * k / n; const V3 nr = {0, m_sin(a), m_cos(a)};
        mb.vert(V3{x0, WR + WR * nr.y, zc + WR * nr.z}, nr, tread); mb.vert(V3{x1, WR + WR * nr.y, zc + WR * nr.z}, nr, tread);
    }
    for (int k = 0; k < n; k++) { mb.tri(b + 2 * k, b + 2 * k + 1, b + 2 * k + 3); mb.tri(b + 2 * k, b + 2 * k + 3, b + 2 * k + 2); }
    const V3 nr = {(double)sd, 0, 0}; const u32 cb = mb.vert(V3{x1 + sd * 0.03, WR, zc}, nr, face);
    for (int k = 0; k <= n; k++) { const double a = TAU * k / n; mb.vert(V3{x1, WR + WR * 0.985 * m_sin(a), zc + WR * 0.985 * m_cos(a)}, nr, face); }
    for (int k = 0; k < n; k++) mb.tri(cb, cb + 1 + k, cb + 2 + k);
}
// a bar of a side frame, from (za, ya) to (zb, yb), t deep, its outer face at x1 (x0 the inner)
void bar(MB& mb, int sd, double x0, double x1, double za, double ya, double zb, double yb, double t, Col c) {
    double dz = zb - za, dy = yb - ya; const double l = m_sqrt(dz * dz + dy * dy); if (l < 1e-6) return;
    dz /= l; dy /= l; const double nz = -dy * t / 2, ny = dz * t / 2;
    const V3 A = {sd * x1, ya - ny, za - nz}, B = {sd * x1, yb - ny, zb - nz}, C = {sd * x1, yb + ny, zb + nz}, D = {sd * x1, ya + ny, za + nz}, in = {sd * (x0 - x1), 0, 0};
    qf(mb, A, B, C, D, c, V3{(double)sd, 0, 0});
    qf(mb, D, C, C + in, D + in, c, V3{0, ny, nz}); qf(mb, A, B, B + in, A + in, scale(c, 0.8), V3{0, -ny, -nz});
}
void truck(MB& mb, double zc, int lod, Col fr, Col tread, Col face) {
    if (lod == FR_FAR) { box(mb, -1.02, 1.02, 0.10, 0.72, zc - 1.25, zc + 1.25, fr, NX | PX); return; }
    if (lod == FR_MID) {
        for (int sd = -1; sd <= 1; sd += 2) {
            sq(mb, sd, 1.0, -sd * zc - 0.98, -sd * zc + 0.98, 0.26, 0.70, fr);
            for (int ax = -1; ax <= 1; ax += 2) {
                const double z = zc + ax * WB / 2, r = WR, h = r * 0.5, w = r * 0.866; const V3 o = {(double)sd, 0, 0};
                auto P = [&](double dz, double dy) { return V3{sd * 0.83, WR + dy, z + dz}; };
                qf(mb, P(-w, -h), P(0, -r), P(w, -h), P(w, h), face, o); qf(mb, P(-w, -h), P(w, h), P(0, r), P(-w, h), face, o);
            }
        }
        return;
    }
    const bool close = lod == FR_CLOSE; const int n = close ? 14 : 10;
    for (int sd = -1; sd <= 1; sd += 2) {
        for (int ax = -1; ax <= 1; ax += 2) wheel(mb, sd, zc + ax * WB / 2, n, tread, face);
        // the side frame: a top chord arched over the springs, a tension member below them, the two columns between
        const double xi = 0.93, xo = 1.035;
        bar(mb, sd, xi, xo, zc - 0.95, 0.535, zc - 0.40, 0.70, 0.13, fr); bar(mb, sd, xi, xo, zc + 0.40, 0.70, zc + 0.95, 0.535, 0.13, fr);
        bar(mb, sd, xi, xo, zc - 0.42, 0.70, zc + 0.42, 0.70, 0.13, fr);
        bar(mb, sd, xi, xo, zc - 0.74, 0.43, zc - 0.36, 0.225, 0.10, fr); bar(mb, sd, xi, xo, zc + 0.36, 0.225, zc + 0.74, 0.43, 0.10, fr);
        bar(mb, sd, xi, xo, zc - 0.38, 0.225, zc + 0.38, 0.225, 0.10, fr);
        bar(mb, sd, xi, xo, zc - 0.31, 0.24, zc - 0.31, 0.68, 0.07, fr); bar(mb, sd, xi, xo, zc + 0.31, 0.24, zc + 0.31, 0.68, 0.07, fr);
        for (int ax = -1; ax <= 1; ax += 2) {                       // journal boxes, their lids to the outside
            const double z = zc + ax * WB / 2;
            box(mb, sd * 0.90, sd * 1.075, 0.30, 0.545, z - 0.125, z + 0.125, fr, sd > 0 ? (PX | NZ | PZ | PY | NY) : (NX | NZ | PZ | PY | NY));
            if (close) box(mb, sd * 1.075, sd * 1.095, 0.33, 0.515, z - 0.095, z + 0.095, scale(fr, 1.25), sd > 0 ? (PX | NZ | PZ | PY) : (NX | NZ | PZ | PY));
        }
        // the bolster's end on its springs
        box(mb, sd * 0.88, sd * 1.02, 0.44, 0.62, zc - 0.24, zc + 0.24, scale(fr, 0.9), sd > 0 ? (PX | NZ | PZ | PY) : (NX | NZ | PZ | PY));
        for (int k = -1; k <= 1; k += 2) {
            box(mb, sd * 0.92, sd * 1.02, 0.275, 0.44, zc + k * 0.125 - 0.085, zc + k * 0.125 + 0.085, scale(fr, 1.35), sd > 0 ? (PX | NZ | PZ) : (NX | NZ | PZ));
            if (close) for (int j = 0; j < 3; j++) sq(mb, sd, 1.022, -sd * (zc + k * 0.125) - 0.085, -sd * (zc + k * 0.125) + 0.085, 0.30 + j * 0.05, 0.318 + j * 0.05, scale(fr, 0.6));      // the coils
        }
    }
    box(mb, -0.88, 0.88, 0.42, 0.63, zc - 0.20, zc + 0.20, scale(fr, 0.85), NZ | PZ | NY);                      // the bolster
    if (close) for (int ax = -1; ax <= 1; ax += 2) box(mb, -0.69, 0.69, WR - 0.07, WR + 0.07, zc + ax * WB / 2 - 0.07, zc + ax * WB / 2 + 0.07, scale(face, 0.9), NZ | PZ | NY | PY);     // the axles
}
void coupler(MB& mb, int e, double hb, double pull, int lod, Col c) {
    if (lod >= FR_MID) return;
    box(mb, -0.24, 0.24, CPL - 0.19, CPL + 0.19, e * (hb - 0.02), e * (hb + 0.11), c, (e > 0 ? PZ : NZ) | NX | PX | PY | NY);     // the striker
    box(mb, -0.085, 0.085, CPL - 0.095, CPL + 0.095, e * (hb + 0.11), e * (pull - 0.26), c, NX | PX | PY | NY);
    box(mb, -0.155, 0.155, CPL - 0.15, CPL + 0.14, e * (pull - 0.27), e * pull, scale(c, 1.15), ALLF);
    if (lod == FR_CLOSE) {      // the knuckle's jaw, and the uncoupling lever across the end
        box(mb, e * -0.155, e * -0.05, CPL - 0.11, CPL + 0.10, e * pull, e * (pull + 0.07), scale(c, 1.15), ALLF);
        qf(mb, EP(e, hb + 0.14, -1.30, CPL + 0.24), EP(e, hb + 0.14, 0.10, CPL + 0.24), EP(e, hb + 0.14, 0.10, CPL + 0.27), EP(e, hb + 0.14, -1.30, CPL + 0.27), c, V3{0, 0, (double)e});
        qf(mb, EP(e, hb + 0.14, -1.30, CPL + 0.02), EP(e, hb + 0.14, -1.27, CPL + 0.02), EP(e, hb + 0.14, -1.27, CPL + 0.27), EP(e, hb + 0.14, -1.30, CPL + 0.27), c, V3{0, 0, (double)e});
    }
}
// ladders, grab irons, sill steps: flat iron standing off the car
void ladder_s(MB& mb, int sd, double X, double u0, double u1, double y0, double y1, int rungs, Col c, bool close) {
    sq(mb, sd, X + 0.05, u0, u0 + 0.035, y0, y1, c); sq(mb, sd, X + 0.05, u1 - 0.035, u1, y0, y1, c);
    if (close) for (int k = 0; k < 2; k++) { const double u = k ? u1 : u0; qf(mb, SP(sd, X, u, y0), SP(sd, X + 0.05, u, y0), SP(sd, X + 0.05, u, y1), SP(sd, X, u, y1), scale(c, 0.85), V3{0, 0, sd * (k ? -1.0 : 1.0)}); }
    for (int k = 0; k < rungs; k++) { const double y = y0 + 0.10 + (y1 - y0 - 0.20) * k / (rungs - 1); sq(mb, sd, X + 0.065, u0, u1, y - 0.013, y + 0.013, c); }
}
void ladder_e(MB& mb, int e, double Z, double w0, double w1, double y0, double y1, int rungs, Col c, bool close) {
    eq(mb, e, Z + 0.05, w0, w0 + 0.035, y0, y1, c); eq(mb, e, Z + 0.05, w1 - 0.035, w1, y0, y1, c);
    if (close) for (int k = 0; k < 2; k++) { const double w = k ? w1 : w0; qf(mb, EP(e, Z, w, y0), EP(e, Z + 0.05, w, y0), EP(e, Z + 0.05, w, y1), EP(e, Z, w, y1), scale(c, 0.85), V3{e * (k ? 1.0 : -1.0), 0, 0}); }
    for (int k = 0; k < rungs; k++) { const double y = y0 + 0.10 + (y1 - y0 - 0.20) * k / (rungs - 1); eq(mb, e, Z + 0.065, w0, w1, y - 0.013, y + 0.013, c); }
}
void grab_s(MB& mb, int sd, double X, double u0, double u1, double y, Col c) { sq(mb, sd, X + 0.055, u0, u1, y - 0.013, y + 0.013, c); }
void grab_e(MB& mb, int e, double Z, double w0, double w1, double y, Col c) { eq(mb, e, Z + 0.055, w0, w1, y - 0.013, y + 0.013, c); }
void step_s(MB& mb, int sd, double X, double uc, double yTop, Col c) {       // the sill step under a corner
    sq(mb, sd, X, uc - 0.19, uc - 0.16, yTop - 0.40, yTop, c); sq(mb, sd, X, uc + 0.16, uc + 0.19, yTop - 0.40, yTop, c); sq(mb, sd, X, uc - 0.19, uc + 0.19, yTop - 0.43, yTop - 0.40, c);
}
// the hand brake on the B end: a wheel upright against the end, its case and the step below it
void brake_wheel(MB& mb, double Z, double wc, double yc, Col c, bool close, bool step = true) {
    const int e = 1; const double r1 = 0.27, r0 = 0.225; const V3 o = {0, 0, 1};
    for (int k = 0; k < 10; k++) {
        const double a0 = TAU * k / 10, a1 = TAU * (k + 1) / 10;
        qf(mb, EP(e, Z + 0.24, wc + r0 * m_cos(a0), yc + r0 * m_sin(a0)), EP(e, Z + 0.24, wc + r1 * m_cos(a0), yc + r1 * m_sin(a0)), EP(e, Z + 0.24, wc + r1 * m_cos(a1), yc + r1 * m_sin(a1)), EP(e, Z + 0.24, wc + r0 * m_cos(a1), yc + r0 * m_sin(a1)), c, o);
    }
    for (int k = 0; k < (close ? 6 : 3); k++) { const double a = PI * k / (close ? 6 : 3), cx = m_cos(a), sy = m_sin(a), t = 0.012; qf(mb, EP(e, Z + 0.235, wc - r0 * cx + t * sy, yc - r0 * sy - t * cx), EP(e, Z + 0.235, wc + r0 * cx + t * sy, yc + r0 * sy - t * cx), EP(e, Z + 0.235, wc + r0 * cx - t * sy, yc + r0 * sy + t * cx), EP(e, Z + 0.235, wc - r0 * cx - t * sy, yc - r0 * sy + t * cx), c, o); }
    box(mb, wc - 0.13, wc + 0.13, yc - 0.20, yc + 0.16, Z, Z + 0.19, scale(c, 0.9), NX | PX | PY | NY | PZ);                    // the gear case
    if (close) eq(mb, e, Z + 0.02, wc - 0.015, wc + 0.015, yc - 2.2, yc - 0.20, c);                                              // the rod down the end
    if (step) { box(mb, wc - 0.50, wc + 0.50, yc - 0.86, yc - 0.82, Z, Z + 0.33, scale(c, 1.1), PY | NY | PZ | NX | PX); if (close) for (int k = -1; k <= 1; k += 2) qf(mb, EP(e, Z, wc + k * 0.42, yc - 1.12), EP(e, Z + 0.30, wc + k * 0.42, yc - 0.84), EP(e, Z + 0.30, wc + k * 0.42 + 0.03, yc - 0.84), EP(e, Z, wc + k * 0.42 + 0.03, yc - 1.12), c, o + V3{0, -1, 0}); }
}
// the air brake under the floor: reservoir, cylinder and valve
void brake_gear(MB& mb, double sill, int lod, Col c) {
    if (lod >= FR_MID) return;
    const int n = lod == FR_CLOSE ? 10 : 6;
    tube_z(mb, -0.70, sill - 0.30, 0.19, -2.35, -1.40, n, c); tube_z(mb, 0.62, sill - 0.27, 0.14, 0.45, 1.10, n, c);
    box(mb, 0.48, 0.80, sill - 0.42, sill - 0.10, -0.60, -0.28, c, ALLF);
    if (lod == FR_CLOSE) { box(mb, 0.60, 0.64, sill - 0.29, sill - 0.25, 1.10, 2.60, c, NX | PX | PY | NY); box(mb, -0.02, 0.02, sill - 0.40, sill - 0.36, -3.2, 3.2, scale(c, 1.2), NX | PX | NY); }
}

// ---------------------------------------------------------------------------------------------------------------------
// Paint
struct Liv {
    const char* road; const char* mark; const char* num; const char* name;        // name: spelled out above the marks, or 0
    C3 body, roof, ends, ink; int herald; const char* s1; const char* s2;      // two lines of slogan to the right, or 0
    int load;                                                                    // an open car's: 0 empty, 1 coal, 2 gravel, 3 scrap, 4 lumber
};
const C3 BLACK = {0.105f, 0.10f, 0.10f}, WHITE = {0.90f, 0.89f, 0.85f}, UNDER = {0.135f, 0.125f, 0.115f};
const C3 RED_CNW = {0.40f, 0.165f, 0.12f}, RED_MILW = {0.43f, 0.20f, 0.13f}, RED_PRR = {0.48f, 0.205f, 0.14f}, RED_NYC = {0.43f, 0.18f, 0.135f};
const C3 BROWN_SF = {0.355f, 0.175f, 0.135f}, RED_CBQ = {0.46f, 0.19f, 0.14f}, RED_IC = {0.405f, 0.17f, 0.125f}, RED_SOO = {0.41f, 0.175f, 0.125f}, RED_UP = {0.43f, 0.185f, 0.13f};
const C3 YEL_UP = {0.92f, 0.76f, 0.22f}, ROOF_DK = {0.21f, 0.15f, 0.125f};
const Liv BOX[] = {
    {"Chicago & North Western", "C&NW", "71258", 0, RED_CNW, RED_CNW, RED_CNW, WHITE, H_CNW, "ROUTE OF THE 400", "STREAMLINERS", 0},
    {"Milwaukee Road", "MILW", "20416", 0, RED_MILW, RED_MILW, RED_MILW, WHITE, H_MILW, "ROUTE OF THE", "HIAWATHAS", 0},
    {"Elgin, Joliet & Eastern", "EJ&E", "60215", 0, RED_NYC, ROOF_DK, RED_NYC, WHITE, H_EJE, "CHICAGO OUTER BELT", 0, 0},
    {"Soo Line", "SOO", "44236", 0, RED_SOO, RED_SOO, RED_SOO, WHITE, H_SOO, 0, 0, 0},
    {"Pennsylvania", "PRR", "57312", "PENNSYLVANIA", RED_PRR, RED_PRR, RED_PRR, WHITE, H_PRR, 0, 0, 0},
    {"New York Central", "NYC", "159873", 0, RED_NYC, RED_NYC, RED_NYC, WHITE, H_NYC, 0, 0, 0},
    {"Santa Fe", "ATSF", "139762", 0, BROWN_SF, ROOF_DK, BROWN_SF, WHITE, H_ATSF, "THE CHIEF", "WEST", 0},
    {"Burlington", "CB&Q", "34718", 0, RED_CBQ, RED_CBQ, RED_CBQ, WHITE, H_CBQ, "EVERYWHERE WEST", 0, 0},
    {"Illinois Central", "IC", "17254", 0, RED_IC, ROOF_DK, RED_IC, WHITE, H_IC, "MAIN LINE OF", "MID-AMERICA", 0},
    {"Union Pacific", "UP", "187250", "UNION PACIFIC", RED_UP, RED_UP, RED_UP, YEL_UP, H_NONE, "ROAD OF THE", "STREAMLINERS", 0},
};
const Liv AUTO[] = {
    {"Chicago & North Western", "C&NW", "58402", 0, RED_CNW, RED_CNW, RED_CNW, WHITE, H_CNW, "ROUTE OF THE 400", "STREAMLINERS", 0},
    {"Grand Trunk Western", "GTW", "591134", 0, RED_NYC, ROOF_DK, RED_NYC, WHITE, H_GTW, 0, 0, 0},
    {"Milwaukee Road", "MILW", "13441", 0, RED_MILW, RED_MILW, RED_MILW, WHITE, H_MILW, "ROUTE OF THE", "HIAWATHAS", 0},
    {"New York Central", "NYC", "64120", 0, RED_NYC, RED_NYC, RED_NYC, WHITE, H_NYC, 0, 0, 0},
};
const C3 YEL_NWX = {0.89f, 0.70f, 0.20f}, ORG_URTX = {0.90f, 0.56f, 0.16f}, ORG_PFE = {0.92f, 0.50f, 0.13f}, RED_REEF = {0.40f, 0.17f, 0.125f};
const Liv REEFER[] = {
    {"North Western Refrigerator Line", "NWX", "8214", "NORTH WESTERN REFRIGERATOR LINE", YEL_NWX, RED_REEF, RED_REEF, BLACK, H_CNW, 0, 0, 0},
    {"Union Refrigerator Transit (Milwaukee Road)", "URTX", "37146", "UNION REFRIGERATOR TRANSIT LINES", ORG_URTX, RED_REEF, RED_REEF, BLACK, H_MILW, 0, 0, 0},
    {"Pacific Fruit Express", "PFE", "45702", "PACIFIC FRUIT EXPRESS", ORG_PFE, RED_REEF, RED_REEF, BLACK, H_SP, 0, 0, 0},
};

// ---------------------------------------------------------------------------------------------------------------------
// The house cars: box car, automobile car, refrigerator car.
struct House {
    double hb, W, sill, floor, eave, ridge, walk;       // half length over the ends, half width; heights from the rail
    double d0, d1, dTop;                                // the door opening along the side, and its head
    int pl, pr;                                         // side sheets left and right of the door
    double truckC, pull;                                // truck centres; half the length over the pulling faces
    int kind;
};
const House H_BOX = {6.22, 1.495, 1.00, 1.07, 4.19, 4.37, 4.45, -0.915, 0.915, 3.95, 5, 5, 9.36, 6.745, FR_BOX};
const House H_AUTO = {7.75, 1.495, 1.00, 1.07, 4.34, 4.52, 4.60, -2.75, 1.65, 4.10, 5, 6, 12.45, 8.29, FR_AUTO};
const House H_REEF = {6.35, 1.47, 1.00, 1.10, 4.02, 4.19, 4.27, -0.61, 0.61, 3.02, 5, 5, 9.40, 6.86, FR_REEFER};

void far_block(MB& mb, double hb, double W, double y0, double y1, double peak, Col body, Col top, Col under, double truckC) {
    box(mb, -W, W, y0, y1, -hb, hb, body, AROUND);
    if (peak > y1) { qf(mb, V3{-W, y1, -hb}, V3{0, peak, -hb}, V3{0, peak, hb}, V3{-W, y1, hb}, top, V3{-0.3, 1, 0}); qf(mb, V3{W, y1, -hb}, V3{0, peak, -hb}, V3{0, peak, hb}, V3{W, y1, hb}, top, V3{0.3, 1, 0}); }
    else box(mb, -W, W, y0, y1, -hb, hb, top, PY);
    for (int e = -1; e <= 1; e += 2) truck(mb, e * truckC / 2, FR_FAR, under, under, under);
}

void house(MB& mb, const House& H, const Liv& L, int lod) {
    const bool reefer = H.kind == FR_REEFER, autoc = H.kind == FR_AUTO, close = lod == FR_CLOSE, near = lod <= FR_NEAR;
    const Col body = col(L.body), roof = col(L.roof, 0.80), ends = col(L.ends, 0.95), ink = col(L.ink), under = col(UNDER);
    const Col hard = reefer ? col(BLACK) : scale(body, 0.90);             // ladders, grabs and door fittings: a reefer's were black
    const Col tread = rgb(0.46, 0.45, 0.44), wface = rgb(0.21, 0.17, 0.145), rust = rgb(0.21, 0.165, 0.14);
    const double hb = H.hb, W = H.W;
    if (lod == FR_FAR) { far_block(mb, hb, W, H.sill, H.eave, H.ridge, body, roof, under, H.truckC); return; }
    auto yr = [&](double x) { return H.ridge - (H.ridge - H.eave) * m_abs(x) / W; };      // the roof at x
    const double leaf = autoc ? (H.d1 - H.d0) / 2 : H.d1 - H.d0;
    // ---- the sides, their sheets riveted at the seams; the doors
    for (int sd = -1; sd <= 1; sd += 2) {
        if (near) {
            for (int part = 0; part < 2; part++) {
                const double a = part ? H.d1 : -hb, b = part ? hb : H.d0; const int n = part ? H.pr : H.pl;
                for (int k = 0; k < n; k++) {
                    const double u0 = a + (b - a) * k / n, u1 = a + (b - a) * (k + 1) / n;
                    sq(mb, sd, W, u0, u1, H.sill, H.eave, scale(body, 0.965 + 0.07 * hash2(k * 7 + part * 3 + sd, (int)(hb * 100))));
                    if (close && k) sq(mb, sd, W + 0.007, u0 - 0.022, u0 + 0.022, H.sill, H.eave, scale(body, 0.87));
                }
            }
            sq(mb, sd, W, H.d0, H.d1, H.sill, H.eave, body);
        } else sq(mb, sd, W, -hb, hb, H.sill, H.eave, body);
        if (!reefer) {
            const int leaves = autoc ? 2 : 1; const Col dc = scale(body, 0.955); const double X = W + 0.045, y0 = H.floor - 0.03, y1 = H.dTop + 0.03;
            for (int lf = 0; lf < leaves; lf++) {
                const double a = H.d0 + lf * leaf - 0.05, b = H.d0 + (lf + 1) * leaf + 0.05;
                sq(mb, sd, X, a, b, y0, y1, dc);
                if (!near) continue;
                qf(mb, SP(sd, W, a, y1), SP(sd, X, a, y1), SP(sd, X, b, y1), SP(sd, W, b, y1), dc, V3{0, 1, 0});
                for (int k = 0; k < 2; k++) { const double u = k ? b : a; qf(mb, SP(sd, W, u, y0), SP(sd, X, u, y0), SP(sd, X, u, y1), SP(sd, W, u, y1), scale(dc, 0.9), V3{0, 0, sd * (k ? -1.0 : 1.0)}); }
                const double sec = (y1 - y0) / 3;
                for (int j = 0; j < 3; j++) {                             // a Youngstown door: three pressed sections
                    if (j) sq(mb, sd, X + 0.004, a + 0.02, b - 0.02, y0 + j * sec - 0.02, y0 + j * sec + 0.02, scale(dc, 0.8));
                    if (close) for (int r = 0; r < 5; r++) hrib_s(mb, sd, X, a + 0.07, b - 0.07, y0 + j * sec + sec * (r + 0.75) / 5.5, 0.045, 0.028, dc);
                }
                // the tack board, and the hasp at the closing edge
                sq(mb, sd, X + 0.03, a + 0.22, a + 0.70, H.floor + 1.52, H.floor + 1.88, rgb(0.27, 0.215, 0.17));
                if (close) { const double ue = autoc && lf == 0 ? b - 0.16 : a + 0.06; box(mb, sd * (X), sd * (X + 0.05), H.floor + 1.05, H.floor + 1.30, -sd * ue - 0.05, -sd * ue + 0.05, hard, ALLF); }
            }
            if (near) {                                                    // the tracks the doors hang from and run on
                const double t0 = autoc ? H.d0 - leaf - 0.10 : H.d0 - 0.10, t1 = H.d1 + leaf + 0.10;
                sq(mb, sd, W + 0.085, t0, t1, H.dTop + 0.035, H.dTop + 0.105, hard); sq(mb, sd, W + 0.085, t0, t1, H.floor - 0.11, H.floor - 0.04, hard);
                if (close) { qf(mb, SP(sd, W, t0, H.floor - 0.04), SP(sd, W + 0.085, t0, H.floor - 0.04), SP(sd, W + 0.085, t1, H.floor - 0.04), SP(sd, W, t1, H.floor - 0.04), hard, V3{0, 1, 0}); qf(mb, SP(sd, W, t0, H.dTop + 0.105), SP(sd, W + 0.085, t0, H.dTop + 0.105), SP(sd, W + 0.085, t1, H.dTop + 0.105), SP(sd, W, t1, H.dTop + 0.105), hard, V3{0, 1, 0}); }
            }
        } else {                                                          // a pair of hinged doors, their strap hinges and the bar that locks them
            const double X = W + 0.05;
            sq(mb, sd, X, H.d0, H.d1, H.floor, H.dTop, scale(body, 0.94));
            if (near) {
                qf(mb, SP(sd, W, H.d0, H.dTop), SP(sd, X, H.d0, H.dTop), SP(sd, X, H.d1, H.dTop), SP(sd, W, H.d1, H.dTop), body, V3{0, 1, 0});
                for (int k = 0; k < 2; k++) { const double u = k ? H.d1 : H.d0; qf(mb, SP(sd, W, u, H.floor), SP(sd, X, u, H.floor), SP(sd, X, u, H.dTop), SP(sd, W, u, H.dTop), scale(body, 0.9), V3{0, 0, sd * (k ? -1.0 : 1.0)}); }
                sq(mb, sd, X + 0.004, -0.012, 0.012, H.floor, H.dTop, scale(body, 0.6));
                for (int k = 0; k < 2; k++) for (int j = 0; j < 3; j++) { const double y = H.floor + 0.22 + j * 0.74, u0 = k ? H.d1 - 0.34 : H.d0 - 0.10, u1 = k ? H.d1 + 0.10 : H.d0 + 0.34; sq(mb, sd, X + 0.012, u0, u1, y - 0.03, y + 0.03, hard); }
                sq(mb, sd, X + 0.03, 0.05, 0.085, H.floor + 0.05, H.dTop - 0.05, hard); sq(mb, sd, X + 0.035, -0.30, 0.12, H.floor + 0.95, H.floor + 1.0, hard);
                sq(mb, sd, W + 0.004, -hb, hb, H.sill, H.sill + 0.11, col(BLACK));                                      // the side sill, black
            }
        }
    }
    // ---- the ends: pressed steel, the Dreadnaught's ribs across them
    for (int e = -1; e <= 1; e += 2) {
        eq(mb, e, hb, -W, W, H.sill, H.eave, ends); tf(mb, EP(e, hb, -W, H.eave), EP(e, hb, W, H.eave), EP(e, hb, 0, H.ridge), ends, V3{0, 0, (double)e});
        if (!near) continue;
        const int nr = reefer ? 8 : 9; const double pitch = (H.eave - H.sill - 0.22) / nr;
        for (int k = 0; k < nr; k++) hrib_e(mb, e, hb, -W + 0.07, W - 0.07, H.sill + 0.17 + pitch * (k + 0.5), pitch * 0.37, 0.065, scale(ends, 0.97 + 0.04 * (k & 1)));
        box(mb, -W, W, H.sill - 0.20, H.sill, e * (hb - 0.02), e * (hb + 0.10), scale(ends, 0.85), (e > 0 ? PZ : NZ) | NY | PY | NX | PX);       // the end sill
        ladder_e(mb, e, hb + 0.03, -W + 0.07, -W + 0.50, H.sill + 0.08, H.eave - 0.03, 8, hard, close);
        grab_e(mb, e, hb + 0.04, W - 0.52, W - 0.08, H.sill + 0.22, hard); if (close) grab_e(mb, e, hb + 0.04, W - 0.52, W - 0.08, H.eave - 0.25, hard);
    }
    if (near) brake_wheel(mb, hb + 0.05, -0.50, H.eave - 0.62, hard, close);
    // ---- the roof: panels with raised seams, the running board along the ridge and its laterals over the ladders
    for (int sd = -1; sd <= 1; sd += 2) qf(mb, V3{sd * W, H.eave, -hb}, V3{0, H.ridge, -hb}, V3{0, H.ridge, hb}, V3{sd * W, H.eave, hb}, roof, V3{sd * 0.3, 1, 0});
    const Col plank = mixc(roof, rgb(0.34, 0.32, 0.30), 0.55);
    if (near) {
        const int np = autoc ? 16 : 13; const Col cap = scale(roof, 1.13);
        for (int k = 1; k < np; k++) for (int sd = -1; sd <= 1; sd += 2) {
            const double z = -hb + 2 * hb * k / np, xa = W - 0.02, xb = 0.33, ya = yr(xa) + 0.03, yb = yr(xb) + 0.03;
            qf(mb, V3{sd * xa, ya, z - 0.03}, V3{sd * xb, yb, z - 0.03}, V3{sd * xb, yb, z + 0.03}, V3{sd * xa, ya, z + 0.03}, cap, V3{0, 1, 0});
            if (close) for (int f = -1; f <= 1; f += 2) qf(mb, V3{sd * xa, ya, z + f * 0.03}, V3{sd * xb, yb, z + f * 0.03}, V3{sd * xb, yb - 0.03, z + f * 0.03}, V3{sd * xa, ya - 0.03, z + f * 0.03}, scale(cap, 0.9), V3{0, 0, (double)f});
        }
        if (close) for (int k = -1; k <= 1; k++) box(mb, k * 0.202 - 0.095, k * 0.202 + 0.095, H.walk - 0.035, H.walk, -hb - 0.13, hb + 0.13, scale(plank, 0.95 + 0.05 * (k & 1)), PY | NX | PX | NZ | PZ | NY);
        else box(mb, -0.30, 0.30, H.walk - 0.035, H.walk, -hb - 0.13, hb + 0.13, plank, PY | NX | PX | NZ | PZ);
        for (int sd = -1; sd <= 1; sd += 2) {
            const double ze = -sd * hb, yl = yr(0.9) + 0.085;
            box(mb, sd * 0.31, sd * (W - 0.05), yl - 0.03, yl, ze + sd * 0.07, ze + sd * 0.70, plank, PY | NX | PX | NZ | PZ | (close ? NY : 0));
            if (close) { const double xg = sd * (W - 0.10); box(mb, xg - 0.012, xg + 0.012, yl, yl + 0.09, ze + sd * 0.12, ze + sd * 0.65, hard, AROUND | PY); }      // its corner grab
        }
        if (reefer) for (int sx = -1; sx <= 1; sx += 2) for (int sz = -1; sz <= 1; sz += 2) {       // the ice hatches
            const double x0 = sx * 0.44, x1 = sx * (W - 0.10), z0 = sz * (hb - 1.22), z1 = sz * (hb - 0.24), yt = yr(0.44) + 0.10;
            box(mb, x0, x1, H.eave, yt, z0, z1, scale(roof, 1.08), PY | NX | PX | NZ | PZ);
            if (close) { box(mb, x0 + sx * 0.10, x1 - sx * 0.10, yt, yt + 0.035, (z0 + z1) / 2 - 0.04, (z0 + z1) / 2 + 0.04, hard, PY | AROUND); box(mb, sx * 0.31, sx * 0.44, yt - 0.04, yt - 0.01, z0, z1, plank, PY | NX | PX | NZ | PZ); }
        }
    } else box(mb, -0.30, 0.30, H.walk - 0.035, H.walk, -hb - 0.13, hb + 0.13, plank, PY | NX | PX);
    // ---- under the floor
    box(mb, -W, W, H.sill - 0.02, H.sill, -hb, hb, under, NY);
    if (near) {
        box(mb, -0.17, 0.17, 0.60, H.sill, -(hb - 0.08), hb - 0.08, under, NX | PX | NY);
        for (int e = -1; e <= 1; e += 2) box(mb, -(W - 0.06), W - 0.06, 0.68, H.sill, e * H.truckC / 2 - 0.17, e * H.truckC / 2 + 0.17, under, NZ | PZ | NY);
        if (close) for (int e = -1; e <= 1; e += 2) for (int sd = -1; sd <= 1; sd += 2) { const double z = e * 1.55; qf(mb, V3{sd * (W - 0.08), H.sill - 0.14, z}, V3{sd * 0.17, 0.62, z}, V3{sd * 0.17, H.sill, z}, V3{sd * (W - 0.08), H.sill, z}, under, V3{0, 0, (double)e}); }
        brake_gear(mb, H.sill, lod, under);
    } else box(mb, -0.5, 0.5, 0.55, H.sill, -(hb - 0.5), hb - 0.5, under, NX | PX);
    for (int e = -1; e <= 1; e += 2) { truck(mb, e * H.truckC / 2, lod, under, tread, wface); coupler(mb, e, hb, H.pull, lod, rust); }
    if (!near) {
        for (int sd = -1; sd <= 1; sd += 2) {
            const Sheet S = side_sheet(sd, W + 0.010, 0, 0); const double ul = (-hb + H.d0) / 2 - (reefer ? 0.0 : 0.05), ym = H.sill + (reefer ? 1.78 : 2.02);
            smudge(mb, S, L.mark, ul, ym, 0.23, body, ink); smudge(mb, S, L.num, ul, ym - 0.39, 0.23, body, ink);
            if (L.name && reefer) smudge(mb, S, L.name, ul, H.eave - 0.40, 0.145, body, ink);
        }
        return;
    }
    // ---- ladders at the right of each side, grabs at the left, a step under each corner
    for (int sd = -1; sd <= 1; sd += 2) {
        ladder_s(mb, sd, W, hb - 0.50, hb - 0.07, H.sill + 0.08, H.eave - 0.08, 8, hard, close);
        grab_s(mb, sd, W, -hb + 0.08, -hb + 0.52, H.sill + 0.22, hard); grab_s(mb, sd, W, -hb + 0.08, -hb + 0.52, H.sill + 0.68, hard);
        step_s(mb, sd, W + 0.012, hb - 0.29, H.sill, hard); step_s(mb, sd, W + 0.012, -hb + 0.29, H.sill, hard);
    }
    // ---- the stencilling
    for (int sd = -1; sd <= 1; sd += 2) {
        const Sheet S = side_sheet(sd, W + 0.010, 0, 0);
        const double ul = (-hb + H.d0) / 2 - (reefer ? 0.0 : 0.05), ur = (H.d1 + (autoc ? leaf : H.d1 - H.d0) + hb) / 2 > hb - 1.9 ? (H.d1 + hb) / 2 : (H.d1 + hb) / 2, ym = H.sill + (reefer ? 1.78 : 2.02);
        text(mb, S, L.mark, ul, ym, 0.23, ink, 0, 0, 0.16); text(mb, S, L.num, ul, ym - 0.39, 0.23, ink, 0, 0, 0.16);
        if (L.name) { const double h = reefer ? 0.145 : 0.20; text(mb, S, L.name, ul, reefer ? H.eave - 0.40 : ym + 0.48, h, ink, 0, 0, 0.16, 1.2); }
        if (!reefer) { stroke(mb, S, ul - 0.75, ym + 0.335, ul + 0.75, ym + 0.335, 0.025, ink, true); stroke(mb, S, ul - 0.75, ym - 0.495, ul + 0.75, ym - 0.495, 0.025, ink, true); }
        herald(mb, S, L.herald, ur, H.sill + (reefer ? 1.85 : 2.28), reefer ? 0.46 : 0.50, ink, close);
        if (L.s1) text(mb, S, L.s1, ur, H.sill + 1.30, 0.15, ink, 0, 0, 0.16, 1.2);
        if (L.s2) text(mb, S, L.s2, ur, H.sill + 1.05, 0.15, ink, 0, 0, 0.16, 1.2);
        if (close) {
            const char* cap[3] = {"CAPY 100000", autoc ? "LD LMT 113400" : reefer ? "LD LMT 78600" : "LD LMT 121800", autoc ? "LT WT 55600" : reefer ? "LT WT 57400" : "LT WT 47200"};
            for (int k = 0; k < 3; k++) text(mb, S, cap[k], ul, ym - 0.78 - k * 0.135, 0.078, ink, 0, 0, 0.15, 1.3);
            const char* dim[3] = {autoc ? "EX W 10-8 H 15-1" : reefer ? "EX W 10-4 H 13-11" : "EX W 10-8 H 14-7", autoc ? "IL 50-6 IW 9-2" : reefer ? "IL 33-3 IW 8-3" : "IL 40-6 IW 9-2", autoc ? "IH 10-6 CU FT 4840" : reefer ? "IH 7-2 ICE 10400" : "IH 10-0 CU FT 3712"};
            for (int k = 0; k < 3; k++) text(mb, S, dim[k], ur, H.sill + 0.62 - k * 0.125, 0.068, ink, 0, 0, 0.15, 1.3);
            text(mb, S, autoc ? "AUTOMOBILE" : reefer ? "REFRIGERATOR" : "BLT 4-41", reefer ? ur : ul, reefer ? H.eave - 0.40 : H.sill + 0.30, reefer ? 0.145 : 0.068, ink, 0, 0, 0.15, 1.3);
        } else if (reefer) text(mb, S, "REFRIGERATOR", ur, H.eave - 0.40, 0.145, ink, 0, 0, 0.16, 1.2);
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// The open cars: hopper, gondola, flat; the tank car.
const C3 COAL = {0.075f, 0.075f, 0.082f}, GRAVEL = {0.60f, 0.57f, 0.50f}, SCRAP = {0.33f, 0.21f, 0.15f}, DECK = {0.40f, 0.35f, 0.29f}, LUMBER = {0.80f, 0.68f, 0.46f};
const C3 BLK_CAR = {0.165f, 0.16f, 0.155f}, BLK_TANK = {0.115f, 0.11f, 0.105f};
const Liv HOPPER[] = {
    {"Chicago & Illinois Midland", "C&IM", "6124", "CHICAGO & ILLINOIS MIDLAND", BLK_CAR, BLK_CAR, BLK_CAR, WHITE, H_NONE, 0, 0, 1},
    {"Illinois Central", "IC", "216450", 0, BLK_CAR, BLK_CAR, BLK_CAR, WHITE, H_IC, 0, 0, 1},
    {"Chicago & North Western", "C&NW", "66318", 0, RED_CNW, RED_CNW, RED_CNW, WHITE, H_CNW, 0, 0, 0},
    {"Pennsylvania", "PRR", "253917", 0, RED_PRR, RED_PRR, RED_PRR, WHITE, H_PRR, 0, 0, 1},
    {"Chicago & Eastern Illinois", "C&EI", "95107", "CHICAGO & EASTERN ILLINOIS", BLK_CAR, BLK_CAR, BLK_CAR, WHITE, H_NONE, 0, 0, 0},
};
const Liv GONDOLA[] = {
    {"Elgin, Joliet & Eastern", "EJ&E", "32418", 0, BLK_CAR, BLK_CAR, BLK_CAR, WHITE, H_EJE, 0, 0, 3},
    {"Pennsylvania", "PRR", "357620", 0, RED_PRR, RED_PRR, RED_PRR, WHITE, H_PRR, 0, 0, 0},
    {"Chicago & North Western", "C&NW", "92114", 0, RED_CNW, RED_CNW, RED_CNW, WHITE, H_CNW, 0, 0, 2},
    {"Milwaukee Road", "MILW", "83250", 0, RED_MILW, RED_MILW, RED_MILW, WHITE, H_MILW, 0, 0, 0},
};
const Liv TANK[] = {
    {"Union Tank Car", "UTLX", "12847", 0, BLK_TANK, BLK_TANK, BLK_TANK, WHITE, H_NONE, 0, 0, 0},
    {"General American", "GATX", "30462", 0, BLK_TANK, BLK_TANK, BLK_TANK, WHITE, H_NONE, 0, 0, 0},
    {"Sinclair", "SDRX", "6145", "SINCLAIR", BLK_TANK, BLK_TANK, BLK_TANK, WHITE, H_NONE, 0, 0, 0},
    {"Cities Service", "CSOX", "2271", "CITIES SERVICE", BLK_TANK, BLK_TANK, BLK_TANK, WHITE, H_NONE, 0, 0, 0},
};
const Liv FLAT[] = {
    {"Milwaukee Road", "MILW", "64318", 0, RED_MILW, RED_MILW, RED_MILW, WHITE, H_NONE, 0, 0, 0},
    {"Chicago & North Western", "C&NW", "44772", 0, RED_CNW, RED_CNW, RED_CNW, WHITE, H_NONE, 0, 0, 4},
    {"Soo Line", "SOO", "5217", 0, RED_SOO, RED_SOO, RED_SOO, WHITE, H_NONE, 0, 0, 0},
};
// a heap in an open car: a ridge along the middle, lumpy, falling to the sides and the ends
void heap(MB& mb, double hw, double hl, double rim, double crest, int n, Col c, int seed) {
    double zp = -hl, yp = rim;
    for (int i = 1; i <= n + 1; i++) {
        const double z = i > n ? hl : -hl + 2 * hl * (i - 0.5) / n, y = i > n ? rim : crest - 0.16 * hash2(i, seed);
        for (int sd = -1; sd <= 1; sd += 2) {
            if (i == 1 || i > n) tf(mb, V3{sd * hw, rim, zp < z && i == 1 ? -hl : hl}, V3{0, i == 1 ? y : yp, i == 1 ? z : zp}, V3{0, rim, i == 1 ? -hl : hl}, c, V3{0, 1, i == 1 ? -0.4 : 0.4});
            if (i > 1 && i <= n) qf(mb, V3{sd * hw, rim, zp}, V3{sd * hw, rim, z}, V3{0, y, z}, V3{0, yp, zp}, scale(c, 0.9 + 0.2 * hash2(i * 3 + sd, seed)), V3{sd * 0.4, 1, 0});
            if (i == 1) tf(mb, V3{sd * hw, rim, -hl}, V3{sd * hw, rim, z}, V3{0, y, z}, c, V3{sd * 0.4, 1, -0.2});
            if (i > n) tf(mb, V3{sd * hw, rim, zp}, V3{sd * hw, rim, hl}, V3{0, yp, zp}, c, V3{sd * 0.4, 1, 0.2});
        }
        zp = z; yp = y;
    }
}
void open_marks(MB& mb, const Sheet& S, const Liv& L, double um, double ym, double h, bool close, const char* capy, const char* ldlmt, const char* ltwt, bool stacked) {
    const Col ink = col(L.ink);
    if (stacked) { text(mb, S, L.mark, um, ym, h, ink, 0, 0, 0.16); text(mb, S, L.num, um, ym - h * 1.6, h, ink, 0, 0, 0.16); }
    if (close) { const char* cap[3] = {capy, ldlmt, ltwt}; for (int k = 0; k < 3; k++) text(mb, S, cap[k], um, ym - h * 1.6 - 0.26 - k * 0.12, 0.068, ink, 0, 0, 0.15, 1.3); }
}

void hopper(MB& mb, const Liv& L, int lod) {
    const bool close = lod == FR_CLOSE, near = lod <= FR_NEAR;
    const Col body = col(L.body), ink = col(L.ink), under = col(UNDER), hard = scale(body, 0.92), in = mixc(body, rgb(0.20, 0.16, 0.14), 0.6), coal = col(COAL);
    const Col tread = rgb(0.46, 0.45, 0.44), wface = rgb(0.21, 0.17, 0.145), rust = rgb(0.21, 0.165, 0.14);
    const double hb = 5.18, he = 5.03, W = 1.52, Wl = 1.40, top = 3.25, sill = 1.30, yk = 2.45, ys = 1.95, yl = 1.62, u0 = 3.20, tc = 7.32;
    if (lod == FR_FAR) { far_block(mb, he, W, sill, top, top, body, L.load == 1 ? coal : scale(body, 0.6), under, tc); return; }
    auto us = [&](double y) { return u0 + (y - sill) / (yk - sill) * (he - u0); };      // where the end slope cuts the side at that height
    for (int sd = -1; sd <= 1; sd += 2) {
        const V3 o = {(double)sd, 0, 0};
        if (near) {
            for (int k = 0; k < 9; k++) {                          // the upper side, outside its posts: nine sheets
                const double a = -he + 2 * he * k / 9, b = -he + 2 * he * (k + 1) / 9;
                sq(mb, sd, W, a, b, yk, top, scale(body, 0.96 + 0.08 * hash2(k * 5 + sd, 77)));
                if (close && k) sq(mb, sd, W + 0.007, a - 0.02, a + 0.02, ys, top, scale(body, 0.86));
            }
            qf(mb, SP(sd, W, -us(ys), ys), SP(sd, W, us(ys), ys), SP(sd, W, he, yk), SP(sd, W, -he, yk), body, o);
            qf(mb, SP(sd, Wl, -us(yl), yl), SP(sd, Wl, us(yl), yl), SP(sd, W, us(ys), ys), SP(sd, W, -us(ys), ys), scale(body, 0.93), o + V3{0, -0.35, 0});      // the offset: the sheet turned in to the sill
            qf(mb, SP(sd, Wl, -u0, sill), SP(sd, Wl, u0, sill), SP(sd, Wl, us(yl), yl), SP(sd, Wl, -us(yl), yl), scale(body, 0.95), o);
            for (int k = -3; k <= 3; k++) {                        // the posts, standing out of the offset below
                const double u = k * 0.98, hw = 0.05;
                qf(mb, SP(sd, Wl + 0.105, u - hw, sill + 0.01), SP(sd, Wl + 0.105, u + hw, sill + 0.01), SP(sd, W + 0.012, u + hw, ys + 0.06), SP(sd, W + 0.012, u - hw, ys + 0.06), body, o);
                for (int f = -1; f <= 1; f += 2) qf(mb, SP(sd, Wl, u + f * hw, sill + 0.01), SP(sd, Wl + 0.105, u + f * hw, sill + 0.01), SP(sd, W + 0.012, u + f * hw, ys + 0.06), SP(sd, Wl, u + f * hw, yl), scale(body, 0.85), V3{0, 0, -sd * (double)f});
            }
            box(mb, sd * (W - 0.055), sd * (W + 0.04), top - 0.075, top + 0.02, -he - 0.02, he + 0.02, body, NX | PX | PY | NY);       // the top chord
            box(mb, sd * (Wl - 0.02), sd * (Wl + 0.03), sill - 0.07, sill + 0.03, -u0, u0, scale(body, 0.9), NX | PX | NY);
            for (int e = -1; e <= 1; e += 2) {
                box(mb, sd * (Wl - 0.07), sd * (Wl + 0.03), 1.04, 1.28, e * u0, e * hb, scale(body, 0.9), NX | PX | NY | PY);                 // the side sill out to the end
                box(mb, sd * 1.37, sd * 1.46, 1.27, yk, e * (he - 0.09), e * he, body, AROUND);                                              // the corner post
            }
            ladder_s(mb, sd, W, he - 0.46, he - 0.03, 1.32, top - 0.04, 7, hard, close);
            grab_s(mb, sd, W, -he + 0.03, -he + 0.45, yk + 0.12, hard); if (close) grab_s(mb, sd, W, -he + 0.03, -he + 0.45, 1.36, hard);
            step_s(mb, sd, 1.47, hb - 0.30, 1.06, hard); step_s(mb, sd, 1.47, -hb + 0.30, 1.06, hard);
        } else {
            sq(mb, sd, W, -he, he, yk, top, body);
            qf(mb, SP(sd, W, -u0, sill), SP(sd, W, u0, sill), SP(sd, W, he, yk), SP(sd, W, -he, yk), scale(body, 0.95), o);
        }
        for (int e = -1; e <= 1; e += 2)                           // the pockets' sides under the sill
            qf(mb, V3{sd * 1.10, sill, e * 0.06}, V3{sd * 1.05, 0.55, e * 0.95}, V3{sd * 1.05, 0.55, e * 1.83}, V3{sd * 1.32, sill, e * u0}, scale(body, 0.82), o);
    }
    for (int e = -1; e <= 1; e += 2) {
        eq(mb, e, he, -(W - 0.03), W - 0.03, yk, top, body);
        qf(mb, V3{-1.44, yk, e * he}, V3{1.44, yk, e * he}, V3{1.05, 0.55, e * 1.83}, V3{-1.05, 0.55, e * 1.83}, in, V3{0, 1, -e * 0.55});      // the end slope sheet
        qf(mb, V3{-1.05, 0.55, e * 0.95}, V3{1.05, 0.55, e * 0.95}, V3{1.30, 1.42, e * 0.02}, V3{-1.30, 1.42, e * 0.02}, in, V3{0, 1, e * 0.6});   // the slope up to the ridge between the pockets
        if (near) {
            qf(mb, V3{-1.05, 0.55, e * 0.95}, V3{1.05, 0.55, e * 0.95}, V3{1.05, 0.52, e * 1.83}, V3{-1.05, 0.52, e * 1.83}, scale(body, 0.7), V3{0, -1, 0});   // the doors
            box(mb, -1.46, 1.46, 1.02, 1.27, e * (hb - 0.13), e * hb, body, ALLF);                                                              // the end sill
            qf(mb, V3{-1.44, 1.275, e * 4.45}, V3{1.44, 1.275, e * 4.45}, V3{1.44, 1.275, e * hb}, V3{-1.44, 1.275, e * hb}, scale(body, 0.9), V3{0, 1, 0});
            box(mb, -1.46, 1.46, top - 0.075, top + 0.02, e * (he - 0.04), e * (he + 0.05), body, (e > 0 ? PZ : NZ) | PY | NY);               // the end's top chord
            ladder_e(mb, e, he + 0.02, -1.44, -1.02, 1.30, top - 0.03, 7, hard, close);
            if (close) for (int sd = -1; sd <= 1; sd += 2) { const V3 a = {sd * 0.25, 1.27, e * (hb - 0.10)}, b = {sd * 0.95, yk, e * (he - 0.02)}, w = {0.07, 0, 0}; qf(mb, a - w, a + w, b + w, b - w, body, V3{0, 0, (double)e}); }
            grab_e(mb, e, he + 0.01, 1.0, 1.42, yk + 0.12, hard);
        }
    }
    if (near) brake_wheel(mb, he + 0.03, -0.42, top - 0.33, hard, close);
    if (L.load == 1) heap(mb, W - 0.06, he - 0.08, top - 0.14, top + 0.22, near ? 6 : 2, coal, 5);
    box(mb, -0.17, 0.17, 0.62, 1.02, -(hb - 0.05), hb - 0.05, under, NX | PX | NY);
    if (near) {
        for (int e = -1; e <= 1; e += 2) box(mb, -1.38, 1.38, 0.70, 1.06, e * tc / 2 - 0.17, e * tc / 2 + 0.17, under, NZ | PZ | NY);
        const int n = close ? 10 : 6;                                // the air brake, on the B end under the slope
        tube_z(mb, -0.55, 1.52, 0.17, 3.95, 4.70, n, under); tube_z(mb, 0.50, 1.45, 0.13, 3.90, 4.50, n, under); box(mb, 0.05, 0.33, 1.28, 1.58, 4.45, 4.75, under, ALLF);
    }
    for (int e = -1; e <= 1; e += 2) { truck(mb, e * tc / 2, lod, under, tread, wface); coupler(mb, e, hb, 5.48, lod, rust); }
    if (!near) { for (int sd = -1; sd <= 1; sd += 2) { const Sheet S = side_sheet(sd, W + 0.010, 0, 0); smudge(mb, S, L.mark, -3.05, 2.86, 0.23, body, ink); smudge(mb, S, L.num, -3.05, 2.86 - 0.37, 0.23, body, ink); } return; }
    for (int sd = -1; sd <= 1; sd += 2) {
        const Sheet S = side_sheet(sd, W + 0.010, 0, 0); const double um = -3.05, ym = 2.86;
        open_marks(mb, S, L, um, ym, 0.23, close, "CAPY 100000", "LD LMT 126300", "LT WT 42700", true);
        stroke(mb, S, um - 0.72, ym + 0.33, um + 0.72, ym + 0.33, 0.025, ink, true); stroke(mb, S, um - 0.72, ym - 0.47, um + 0.72, ym - 0.47, 0.025, ink, true);
        if (L.name) text(mb, S, L.name, 1.55, 2.90, 0.15, ink, 0, 0, 0.16, 1.2); else herald(mb, S, L.herald, 2.5, 2.80, 0.36, ink, close);
        if (close) { text(mb, S, "IL 33-0 IW 9-5", 2.4, 2.16, 0.062, ink, 0, 0, 0.15, 1.3); text(mb, S, "CU FT 2145", 2.4, 2.05, 0.062, ink, 0, 0, 0.15, 1.3); }
    }
}

void gondola(MB& mb, const Liv& L, int lod) {
    const bool close = lod == FR_CLOSE, near = lod <= FR_NEAR;
    const Col body = col(L.body), ink = col(L.ink), under = col(UNDER), hard = scale(body, 0.92), deck = col(DECK, 0.85);
    const Col tread = rgb(0.46, 0.45, 0.44), wface = rgb(0.21, 0.17, 0.145), rust = rgb(0.21, 0.165, 0.14);
    const double hb = 6.50, W = 1.47, sill = 0.98, floor = 1.15, top = 2.56, tc = 9.68;
    const Col loadc = L.load == 2 ? col(GRAVEL) : col(SCRAP);
    if (lod == FR_FAR) { far_block(mb, hb, W + 0.05, sill, top, top, body, L.load ? loadc : deck, under, tc); return; }
    for (int sd = -1; sd <= 1; sd += 2) {
        if (near) {
            for (int k = 0; k < 13; k++) sq(mb, sd, W, -hb + k, -hb + k + 1, sill, top, scale(body, 0.96 + 0.08 * hash2(k * 3 + sd, 31)));
            for (int k = 0; k <= 13; k++) {                           // the stakes: pressed posts, deepest at the floor
                const double u = -hb + k + (k == 0 ? 0.07 : k == 13 ? -0.07 : 0), hw = 0.075; const V3 o = {(double)sd, 0, 0};
                qf(mb, SP(sd, W + 0.085, u - hw * 0.5, sill + 0.02), SP(sd, W + 0.085, u + hw * 0.5, sill + 0.02), SP(sd, W + 0.04, u + hw * 0.5, top - 0.10), SP(sd, W + 0.04, u - hw * 0.5, top - 0.10), body, o);
                for (int f = -1; f <= 1; f += 2) qf(mb, SP(sd, W, u + f * hw, sill + 0.02), SP(sd, W + 0.085, u + f * hw * 0.5, sill + 0.02), SP(sd, W + 0.04, u + f * hw * 0.5, top - 0.10), SP(sd, W, u + f * hw, top - 0.10), scale(body, 0.88), V3{0, 0, -sd * (double)f});
            }
            box(mb, sd * (W - 0.04), sd * (W + 0.09), top - 0.10, top + 0.02, -hb, hb, body, NX | PX | PY | NY);                    // the top chord
            box(mb, sd * W, sd * (W + 0.05), sill - 0.02, sill + 0.20, -hb, hb, scale(body, 0.93), (sd > 0 ? PX : NX) | NY | PY);      // the side sill
            ladder_s(mb, sd, W + 0.04, hb - 0.52, hb - 0.10, sill + 0.05, top - 0.02, 5, hard, close);
            grab_s(mb, sd, W + 0.04, -hb + 0.10, -hb + 0.52, sill + 0.30, hard);
            step_s(mb, sd, W + 0.06, hb - 0.31, sill, hard); step_s(mb, sd, W + 0.06, -hb + 0.31, sill, hard);
        } else sq(mb, sd, W + 0.04, -hb, hb, sill, top, body);
    }
    for (int e = -1; e <= 1; e += 2) {
        eq(mb, e, hb, -W, W, sill, top, body);
        if (!near) continue;
        for (int k = 0; k < 3; k++) hrib_e(mb, e, hb, -W + 0.06, W - 0.06, floor + 0.28 + k * 0.42, 0.15, 0.06, scale(body, 0.98));
        box(mb, -W, W, top - 0.10, top + 0.02, e * (hb - 0.04), e * (hb + 0.07), body, (e > 0 ? PZ : NZ) | PY | NY);
        box(mb, -W, W, sill - 0.20, sill, e * (hb - 0.02), e * (hb + 0.10), scale(body, 0.85), (e > 0 ? PZ : NZ) | NY | PY | NX | PX);
        ladder_e(mb, e, hb + 0.03, -W + 0.07, -W + 0.49, sill + 0.05, top - 0.02, 5, hard, close);
        grab_e(mb, e, hb + 0.03, W - 0.50, W - 0.08, sill + 0.25, hard);
    }
    if (near) brake_wheel(mb, hb + 0.05, -0.48, top - 0.34, hard, close, false);
    qf(mb, V3{-W, floor, -hb}, V3{W, floor, -hb}, V3{W, floor, hb}, V3{-W, floor, hb}, deck, V3{0, 1, 0});
    if (L.load == 2) heap(mb, W - 0.03, hb - 0.05, top - 0.42, top - 0.12, near ? 7 : 2, loadc, 9);
    if (L.load == 3) {                                                // scrap: plates and lumps thrown in
        const int n = near ? 14 : 5;
        for (int i = 0; i < n; i++) {
            const double z = -hb + 0.6 + (2 * hb - 1.2) * (i + hash2(i, 3) * 0.6) / n, x = (hash2(i, 4) - 0.5) * 1.7, w = 0.35 + 0.5 * hash2(i, 5), l = 0.5 + 0.9 * hash2(i, 6), y = floor + 0.25 + 0.75 * hash2(i, 7), t = (hash2(i, 8) - 0.5) * 0.7;
            qf(mb, V3{x - w, y - t * 0.4, z - l}, V3{x + w, y + t * 0.4, z - l * 0.8}, V3{x + w * 0.9, y + t * 0.6, z + l}, V3{x - w, y - t * 0.3, z + l * 0.9}, scale(loadc, 0.7 + 0.6 * hash2(i, 9)), V3{0, 1, 0});
        }
        qf(mb, V3{-W + 0.05, floor + 0.22, -hb + 0.1}, V3{W - 0.05, floor + 0.22, -hb + 0.1}, V3{W - 0.05, floor + 0.22, hb - 0.1}, V3{-W + 0.05, floor + 0.22, hb - 0.1}, scale(loadc, 0.6), V3{0, 1, 0});
    }
    box(mb, -W, W, sill - 0.02, sill, -hb, hb, under, NY);
    if (near) {
        box(mb, -0.17, 0.17, 0.60, sill, -(hb - 0.08), hb - 0.08, under, NX | PX | NY);
        for (int e = -1; e <= 1; e += 2) box(mb, -(W - 0.06), W - 0.06, 0.68, sill, e * tc / 2 - 0.17, e * tc / 2 + 0.17, under, NZ | PZ | NY);
        brake_gear(mb, sill, lod, under);
    } else box(mb, -0.5, 0.5, 0.55, sill, -(hb - 0.5), hb - 0.5, under, NX | PX);
    for (int e = -1; e <= 1; e += 2) { truck(mb, e * tc / 2, lod, under, tread, wface); coupler(mb, e, hb, 6.93, lod, rust); }
    if (!near) return;
    for (int sd = -1; sd <= 1; sd += 2) {                                 // lettered between the stakes
        const Sheet S = side_sheet(sd, W + 0.010, 0, 0);
        text(mb, S, L.mark, -4.0, 1.98, 0.20, ink, 0, 0, 0.16, 1.0); text(mb, S, L.num, -3.0, 1.98, 0.17, ink, 0, 0, 0.16, 0.6);
        herald(mb, S, L.herald, L.herald == H_MILW || L.herald == H_CNW ? 3.0 : 3.0, 1.82, L.herald == H_PRR || L.herald == H_EJE ? 0.36 : 0.27, ink, close);
        if (close) { const char* cap[3] = {"CAPY 100000", "LD LMT 123400", "LT WT 45600"}; for (int k = 0; k < 3; k++) text(mb, S, cap[k], -4.0, 1.72 - k * 0.12, 0.062, ink, 0, 0, 0.15, 0.9); text(mb, S, "IL 41-6", -2.0, 1.60, 0.062, ink, 0, 0, 0.15, 1.0); text(mb, S, "IW 9-6", -2.0, 1.48, 0.062, ink, 0, 0, 0.15, 1.0); }
    }
}

void flat(MB& mb, const Liv& L, int lod) {
    const bool close = lod == FR_CLOSE, near = lod <= FR_NEAR;
    const Col body = col(L.body), ink = col(L.ink), under = col(UNDER), hard = scale(body, 0.92), deck = col(DECK), lum = col(LUMBER);
    const Col tread = rgb(0.46, 0.45, 0.44), wface = rgb(0.21, 0.17, 0.145), rust = rgb(0.21, 0.165, 0.14);
    const double hb = 8.15, W = 1.46, dk = 1.14, tc = 13.18;
    if (lod == FR_FAR) { far_block(mb, hb, W, 0.80, dk, dk, body, deck, under, tc); if (L.load == 4) box(mb, -1.2, 1.2, dk, dk + 1.35, -7.4, 7.4, lum, AROUND | PY); return; }
    for (int sd = -1; sd <= 1; sd += 2) {                                 // the side sill, deep between the trucks
        const V3 o = {(double)sd, 0, 0};
        sq(mb, sd, W, -hb, hb, 0.86, dk - 0.03, body);
        qf(mb, SP(sd, W, -4.6, 0.52), SP(sd, W, 4.6, 0.52), SP(sd, W, 6.0, 0.86), SP(sd, W, -6.0, 0.86), scale(body, 0.97), o);
        if (near) {
            qf(mb, SP(sd, W - 0.10, -4.6, 0.52), SP(sd, W + 0.02, -4.6, 0.52), SP(sd, W + 0.02, 4.6, 0.52), SP(sd, W - 0.10, 4.6, 0.52), scale(body, 0.8), V3{0, -1, 0});
            for (int k = 0; k < 13; k++) { const double z = -7.5 + k * 1.25; box(mb, sd * W, sd * (W + 0.085), 0.90, dk - 0.03, z - 0.06, z + 0.06, body, (sd > 0 ? PX : NX) | NZ | PZ | NY | PY); }     // the stake pockets
            step_s(mb, sd, W + 0.012, hb - 0.30, 0.86, hard); step_s(mb, sd, W + 0.012, -hb + 0.30, 0.86, hard);
            grab_s(mb, sd, W, hb - 0.50, hb - 0.08, 0.98, hard); grab_s(mb, sd, W, -hb + 0.08, -hb + 0.50, 0.98, hard);
        }
    }
    for (int e = -1; e <= 1; e += 2) box(mb, -W, W, 0.80, dk - 0.03, e * (hb - 0.10), e * hb, body, (e > 0 ? PZ : NZ) | NY);
    // the deck: planks across the car
    const int np = close ? 56 : near ? 14 : 1;
    for (int k = 0; k < np; k++) {
        const double z0 = -hb + 2 * hb * k / np, z1 = -hb + 2 * hb * (k + 1) / np;
        qf(mb, V3{-W - 0.02, dk, z0}, V3{W + 0.02, dk, z0}, V3{W + 0.02, dk, z1}, V3{-W - 0.02, dk, z1}, scale(deck, 0.88 + 0.24 * hash2(k, np)), V3{0, 1, 0});
    }
    for (int sd = -1; sd <= 1; sd += 2) sq(mb, sd, W + 0.02, -hb, hb, dk - 0.035, dk, scale(deck, 0.8));
    for (int e = -1; e <= 1; e += 2) eq(mb, e, hb, -W - 0.02, W + 0.02, dk - 0.035, dk, scale(deck, 0.8));
    box(mb, -W, W, 0.84, 0.86, -hb, hb, under, NY);
    box(mb, -0.17, 0.17, 0.50, 0.86, -(hb - 0.08), hb - 0.08, under, NX | PX | NY);
    if (near) {
        for (int e = -1; e <= 1; e += 2) box(mb, -(W - 0.06), W - 0.06, 0.66, 0.86, e * tc / 2 - 0.17, e * tc / 2 + 0.17, under, NZ | PZ | NY);
        brake_gear(mb, 0.90, lod, under);
        // the hand brake: a staff at the B end's corner, its wheel flat above the deck
        const double bx = -1.05, bz = hb + 0.07, by = dk + 0.62, r1 = 0.25, r0 = 0.205;
        box(mb, bx - 0.02, bx + 0.02, 0.55, by, bz - 0.02, bz + 0.02, hard, AROUND);
        for (int k = 0; k < 10; k++) { const double a0 = TAU * k / 10, a1 = TAU * (k + 1) / 10; qf(mb, V3{bx + r0 * m_cos(a0), by, bz + r0 * m_sin(a0)}, V3{bx + r1 * m_cos(a0), by, bz + r1 * m_sin(a0)}, V3{bx + r1 * m_cos(a1), by, bz + r1 * m_sin(a1)}, V3{bx + r0 * m_cos(a1), by, bz + r0 * m_sin(a1)}, hard, V3{0, 1, 0}); }
        for (int k = 0; k < 3; k++) { const double a = PI * k / 3, cx = m_cos(a), sz = m_sin(a), t = 0.012; qf(mb, V3{bx - r0 * cx + t * sz, by - 0.004, bz - r0 * sz - t * cx}, V3{bx + r0 * cx + t * sz, by - 0.004, bz + r0 * sz - t * cx}, V3{bx + r0 * cx - t * sz, by - 0.004, bz + r0 * sz + t * cx}, V3{bx - r0 * cx - t * sz, by - 0.004, bz - r0 * sz + t * cx}, hard, V3{0, 1, 0}); }
    }
    if (L.load == 4) {                                                    // lumber: three stacks of boards between stakes
        for (int st = -1; st <= 1; st++) {
            const double zc = st * 4.95, hl = 2.40;
            for (int tier = 0; tier < (near ? 3 : 1); tier++) {
                const double y0 = dk + 0.09 + tier * 0.44, y1 = near ? y0 + 0.37 : dk + 1.34;
                box(mb, -1.20, 1.20, y0, y1, zc - hl, zc + hl, scale(lum, 0.92 + 0.14 * hash2(tier + st * 3, 12)), AROUND | PY);
                if (close) for (int j = 1; j < 3; j++) for (int sd = -1; sd <= 1; sd += 2) sq(mb, sd, 1.203, -sd * zc - hl, -sd * zc + hl, y0 + j * 0.123 - 0.006, y0 + j * 0.123 + 0.006, scale(lum, 0.6));
            }
            if (near) for (int sd = -1; sd <= 1; sd += 2) for (int k = -1; k <= 1; k += 2) box(mb, sd * 1.22, sd * 1.30, dk - 0.20, dk + 1.48, zc + k * 1.25 - 0.04, zc + k * 1.25 + 0.04, col(DECK, 1.3), AROUND | PY);
        }
    }
    for (int e = -1; e <= 1; e += 2) { truck(mb, e * tc / 2, lod, under, tread, wface); coupler(mb, e, hb, 8.60, lod, rust); }
    if (!near) return;
    for (int sd = -1; sd <= 1; sd += 2) {
        const Sheet S = side_sheet(sd, W + 0.010, 0, 0);
        text(mb, S, L.mark, -3.3, 0.915, 0.13, ink, 1, 0, 0.16, 1.2); text(mb, S, L.num, -3.0, 0.915, 0.13, ink, -1, 0, 0.16, 1.2);
        if (close) { text(mb, S, "CAPY 100000", 2.6, 0.99, 0.06, ink, 0, 0, 0.15, 1.3); text(mb, S, "LD LMT 114200 LT WT 54800", 2.6, 0.89, 0.06, ink, 0, 0, 0.15, 1.3); }
    }
}

void tank(MB& mb, const Liv& L, int lod) {
    const bool close = lod == FR_CLOSE, near = lod <= FR_NEAR;
    const Col body = col(L.body), ink = col(L.ink), under = col(UNDER), hard = scale(under, 1.1), walk = col(DECK, 0.8);
    const Col tread = rgb(0.46, 0.45, 0.44), wface = rgb(0.21, 0.17, 0.145), rust = rgb(0.21, 0.165, 0.14);
    const double hb = 5.18, R = 1.0, ax = 2.12, hl = 4.55, tc = 7.16, rb = 1.07;
    if (lod == FR_FAR) {
        box(mb, -R * 0.9, R * 0.9, ax - R * 0.9, ax + R * 0.9, -hl - 0.2, hl + 0.2, body, AROUND | PY); box(mb, -0.6, 0.6, ax + R * 0.9, ax + 1.55, -0.6, 0.6, body, AROUND | PY);
        box(mb, -1.4, 1.4, 0.9, rb, -hb, hb, under, AROUND); for (int e = -1; e <= 1; e += 2) truck(mb, e * tc / 2, FR_FAR, under, under, under);
        return;
    }
    const int n = close ? 22 : near ? 14 : 8;
    tube_z(mb, 0, ax, R, -hl, hl, n, body, 0); head_z(mb, 0, ax, R, hl, 1, n, body); head_z(mb, 0, ax, R, -hl, -1, n, body);
    tube_y(mb, 0, 0, 0.66, ax + R - 0.12, ax + R + 0.52, near ? 14 : 8, body, true);                                   // the dome
    if (near) {
        tube_y(mb, 0, 0, 0.27, ax + R + 0.52, ax + R + 0.69, 10, scale(body, 1.15), true);                               // its manway
        for (int k = -1; k <= 1; k += 2) tube_y(mb, 0.36, k * 0.34, 0.065, ax + R + 0.50, ax + R + 0.80, 6, scale(body, 1.2), true);   // the safety valves
        for (int e = -1; e <= 1; e += 2) tube_z(mb, 0, ax, R + 0.013, e * tc / 2 - 0.045, e * tc / 2 + 0.045, n, scale(body, 0.8), 0);   // the bands that hold the tank down
        if (close) for (int k = 1; k < 5; k++) { const double z = -hl + 2 * hl * k / 5; if (m_abs(m_abs(z) - tc / 2) > 0.3 && m_abs(z) > 0.7) tube_z(mb, 0, ax, R + 0.006, z - 0.02, z + 0.02, n, scale(body, 0.86), 0); }     // the courses' riveted seams
    }
    // the underframe: a centre sill the length of the car, the tank in saddles over the bolsters; running boards and a handrail round it
    box(mb, -0.18, 0.18, 0.62, 1.05, -(hb - 0.04), hb - 0.04, under, NX | PX | NY | PY);
    for (int e = -1; e <= 1; e += 2) {
        box(mb, -1.42, 1.42, 0.84, rb, e * (hb - 0.13), e * hb, under, ALLF);
        if (!near) continue;
        box(mb, -1.28, 1.28, 0.70, 1.05, e * tc / 2 - 0.17, e * tc / 2 + 0.17, under, NZ | PZ | NY | PY);
        for (int sd = -1; sd <= 1; sd += 2) box(mb, sd * 0.48, sd * 0.98, 1.05, 1.36, e * tc / 2 - 0.20, e * tc / 2 + 0.20, col(DECK, 0.7), ALLF);       // the saddle's blocks
        box(mb, -1.46, 1.46, rb - 0.04, rb, e * 4.72, e * (hb - 0.02), walk, PY | NY | NZ | PZ);
    }
    for (int sd = -1; sd <= 1; sd += 2) {
        box(mb, sd * 1.04, sd * 1.46, rb - 0.04, rb, -(hb - 0.02), hb - 0.02, walk, PY | NY | NX | PX);
        if (!near) continue;
        const double xr = sd * (R + 0.10), yr2 = ax + 0.02;
        box(mb, xr - 0.016, xr + 0.016, yr2 - 0.016, yr2 + 0.016, -4.98, 4.98, hard, NX | PX | PY | NY);
        for (int k = 0; k < 6; k++) { const double z = -4.6 + k * 1.84; box(mb, xr - 0.014, xr + 0.014, rb, yr2, z - 0.014, z + 0.014, hard, AROUND); }
        for (int k = 0; k < (close ? 5 : 3); k++) { const double z = (close ? -4.4 + k * 2.2 : -3.9 + k * 3.9); qf(mb, V3{sd * 0.25, 1.0, z}, V3{sd * 1.44, rb - 0.04, z}, V3{sd * 1.44, rb - 0.09, z}, V3{sd * 0.25, 0.88, z}, under, V3{0, 0, 1}); }     // the running board's brackets
        // the ladder up to the dome, and the step beside it
        const V3 a = {sd * 1.40, rb, 0}, b = {sd * 0.80, ax + R - 0.05, 0}, o = {sd * 0.9, 0.35, 0};
        for (int k = -1; k <= 1; k += 2) { const V3 w = {0, 0, 0.018}, zc = {0, 0, k * 0.21}; qf(mb, a + zc - w, a + zc + w, b + zc + w, b + zc - w, hard, o); }
        for (int k = 0; k < 6; k++) { const V3 pnt = mix(a, b, (k + 0.6) / 6.2), up = {0, 0.013, 0}; qf(mb, pnt - up + V3{0, 0, -0.21}, pnt - up + V3{0, 0, 0.21}, pnt + up + V3{0, 0, 0.21}, pnt + up + V3{0, 0, -0.21}, hard, o); }
        box(mb, sd * 0.68, sd * 1.06, ax + R - 0.07, ax + R - 0.04, -0.42, 0.42, walk, PY | NY | NX | PX | NZ | PZ);
        step_s(mb, sd, 1.46, hb - 0.30, rb - 0.04, hard); step_s(mb, sd, 1.46, -hb + 0.30, rb - 0.04, hard);
    }
    if (near) {
        for (int e = -1; e <= 1; e += 2) box(mb, -(R + 0.10), R + 0.10, ax + 0.004, ax + 0.036, e * 4.98 - 0.016, e * 4.98 + 0.016, hard, NZ | PZ | PY | NY);     // the handrail across the end
        box(mb, -0.80, -0.74, rb, 1.55, hb - 0.20, hb - 0.14, hard, AROUND);                                                 // the brake's stand on the B end
        brake_wheel(mb, hb - 0.14, -0.77, 1.75, hard, close, false);
        const int nb = close ? 10 : 6; tube_z(mb, -0.62, 0.80, 0.17, -1.6, -0.7, nb, under); tube_z(mb, 0.58, 0.82, 0.13, 0.5, 1.1, nb, under); box(mb, 0.42, 0.72, 0.66, 0.96, -0.5, -0.2, under, ALLF);
    }
    for (int e = -1; e <= 1; e += 2) { truck(mb, e * tc / 2, lod, under, tread, wface); coupler(mb, e, hb, 5.60, lod, rust); }
    if (!near) { for (int sd = -1; sd <= 1; sd += 2) { const Sheet S = tank_sheet(sd, R, ax, 0, 0); const double um = L.name ? -3.05 : -2.6; smudge(mb, S, L.mark, um, ax + 0.10, 0.22, body, ink); smudge(mb, S, L.num, um, ax - 0.27, 0.22, body, ink); if (L.name) smudge(mb, S, L.name, 2.15, ax - 0.17, 0.36, body, ink); } return; }
    for (int sd = -1; sd <= 1; sd += 2) {                                 // lettered round the tank
        const Sheet S = tank_sheet(sd, R, ax, 0, 0); const double um = L.name ? -3.05 : -2.6;
        text(mb, S, L.mark, um, ax + 0.10, 0.22, ink, 0, 0, 0.16); text(mb, S, L.num, um, ax - 0.27, 0.22, ink, 0, 0, 0.16);
        if (L.name) text(mb, S, L.name, 2.15, ax - 0.17, 0.36, ink, 0, 0, 0.17, 1.3);
        if (close) {
            const char* cap[3] = {"CAPY 100000", "LD LMT 126800", "LT WT 42200"};
            for (int k = 0; k < 3; k++) text(mb, S, cap[k], um, ax - 0.50 - k * 0.11, 0.06, ink, 0, 0, 0.15, 1.3);
            text(mb, S, "CAPACITY 8050 GALS", L.name ? 2.15 : 2.6, ax - 0.48, 0.06, ink, 0, 0, 0.15, 1.3); text(mb, S, "ICC-103", L.name ? 2.15 : 2.6, ax - 0.60, 0.06, ink, 0, 0, 0.15, 1.3);
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// The North Shore's steel cabooses 1002-1006 (American Car & Foundry, 1927-29), as the bulletin's photographs show 1003:
// smooth steel sides with three small windows and a larger one, a cupola a little off the middle with two windows a side,
// an arched roof carried out over the end platforms, steps at the four corners. ESTIMATED from the photograph by the
// 33 in wheels: a body of 29 ft on an underframe of 34 ft 6 in, 9 ft 4 in wide. ASSUMED: the paint (caboose red, dark
// roof, white lettering: "little red caboose" is all the bulletin says), the lettering's wording and place, everything
// inside (stove, desk, long seats, lockers, the cupola's seats), and that a standing caboose shows a light after dark.
struct Win { double u0, u1, y0, y1; };
const double CB_BH = 4.42, CB_HB = 5.25, CB_W = 1.42, CB_FLOOR = 1.17, CB_SILL = 1.04, CB_EAVE = 3.35, CB_RISE = 0.30;
const double CB_CZ = -0.95, CB_CL = 0.95, CB_CW = 1.20, CB_CE = 4.16, CB_CR = 0.17, CB_TC = 7.0, CB_PULL = 5.75;
const Win CB_SIDE[4] = {{-3.72, -3.22, 2.20, 2.95}, {-2.42, -1.92, 2.20, 2.95}, {-1.12, -0.62, 2.20, 2.95}, {2.52, 3.14, 2.15, 2.95}};
const Win CB_END[3] = {{-1.10, -0.62, 2.20, 2.95}, {-0.23, 0.23, 2.22, 2.95}, {0.62, 1.10, 2.20, 2.95}};
const Win CB_CUP_SIDE[2] = {{-0.80, -0.12, 3.68, 4.06}, {0.12, 0.80, 3.68, 4.06}}, CB_CUP_END[2] = {{-0.98, -0.16, 3.74, 4.06}, {0.16, 0.98, 3.74, 4.06}};
inline double cb_roof(double x) { const double k = x / (CB_W + 0.07); return CB_EAVE + CB_RISE * (1 - k * k); }
inline double cb_cup(double x) { const double k = x / (CB_CW + 0.10); return CB_CE + CB_CR * (1 - k * k); }
// a wall with its windows cut out: on a side (plane 0: u along it) or across the car (plane 1: w across, at z); in: its inner face
void pierced(MB& mb, int plane, int s, double X, double uoff, double u0, double u1, double y0, double y1, const Win* w, int n, Col c, bool in, bool flip = false) {
    auto P = [&](double u, double y) { return plane == 0 ? SP(s, X, u + uoff, y) : EP(s, X, u + uoff, y); };
    const V3 o = (plane == 0 ? V3{(double)s, 0, 0} : V3{0, 0, (double)s}) * (in ? -1.0 : 1.0);
    auto R = [&](double a, double b, double ya, double yb) { if (b - a > 1e-4 && yb - ya > 1e-4) qf(mb, P(a, ya), P(b, ya), P(b, yb), P(a, yb), c, o); };
    double u = u0;
    for (int k = 0; k < n; k++) {
        const Win& q = w[flip ? n - 1 - k : k]; const double a = flip ? -q.u1 : q.u0, b = flip ? -q.u0 : q.u1;
        R(u, a, y0, y1); R(a, b, y0, q.y0); R(a, b, q.y1, y1); u = b;
    }
    R(u, u1, y0, y1);
}
void panes(MB& mb, int plane, int s, double X, double uoff, const Win* w, int n, Col glass, Col sash, bool frames) {
    auto P = [&](double u, double y, double d) { return plane == 0 ? SP(s, X + d, u + uoff, y) : EP(s, X + d, u + uoff, y); };
    const V3 o = plane == 0 ? V3{(double)s, 0, 0} : V3{0, 0, (double)s};
    for (int k = 0; k < n; k++) {
        const Win& q = w[k];
        if (dot(cross(P(q.u1, q.y0, -0.02) - P(q.u0, q.y0, -0.02), P(q.u0, q.y1, -0.02) - P(q.u0, q.y0, -0.02)), o) >= 0) mb.quad(P(q.u0, q.y0, -0.02), P(q.u1, q.y0, -0.02), P(q.u1, q.y1, -0.02), P(q.u0, q.y1, -0.02), glass, true);
        else mb.quad(P(q.u0, q.y1, -0.02), P(q.u1, q.y1, -0.02), P(q.u1, q.y0, -0.02), P(q.u0, q.y0, -0.02), glass, true);
        if (!frames) continue;
        const double t = 0.035;
        qf(mb, P(q.u0 - t, q.y0 - t, 0.008), P(q.u1 + t, q.y0 - t, 0.008), P(q.u1 + t, q.y0, 0.008), P(q.u0 - t, q.y0, 0.008), sash, o); qf(mb, P(q.u0 - t, q.y1, 0.008), P(q.u1 + t, q.y1, 0.008), P(q.u1 + t, q.y1 + t, 0.008), P(q.u0 - t, q.y1 + t, 0.008), sash, o);
        qf(mb, P(q.u0 - t, q.y0, 0.008), P(q.u0, q.y0, 0.008), P(q.u0, q.y1, 0.008), P(q.u0 - t, q.y1, 0.008), sash, o); qf(mb, P(q.u1, q.y0, 0.008), P(q.u1 + t, q.y0, 0.008), P(q.u1 + t, q.y1, 0.008), P(q.u1, q.y1, 0.008), sash, o);
        qf(mb, P(q.u0, (q.y0 + q.y1) / 2 - 0.012, -0.015), P(q.u1, (q.y0 + q.y1) / 2 - 0.012, -0.015), P(q.u1, (q.y0 + q.y1) / 2 + 0.012, -0.015), P(q.u0, (q.y0 + q.y1) / 2 + 0.012, -0.015), sash, o);      // the sash's meeting rail
    }
}
// an arched roof from z0 to z1, its shape y(x) over half width hw
template <class F> void arch(MB& mb, F y, double hw, double z0, double z1, int n, Col c, double fascia) {
    const u32 b = (u32)mb.v.n;
    for (int k = 0; k <= n; k++) {
        const double x = -hw + 2 * hw * k / n, d = (y(x + 0.01) - y(x - 0.01)) / 0.02; const V3 nr = normalize(V3{-d, 1, 0});
        mb.vert(V3{x, y(x), z0}, nr, c); mb.vert(V3{x, y(x), z1}, nr, c);
    }
    for (int k = 0; k < n; k++) { mb.tri(b + 2 * k, b + 2 * k + 1, b + 2 * k + 3); mb.tri(b + 2 * k, b + 2 * k + 3, b + 2 * k + 2); }
    if (fascia > 0) for (int e = 0; e < 2; e++) for (int k = 0; k < n; k++) {
        const double xa = -hw + 2 * hw * k / n, xb = -hw + 2 * hw * (k + 1) / n, z = e ? z1 : z0, yb = y(hw) - fascia;
        qf(mb, V3{xa, yb, z}, V3{xb, yb, z}, V3{xb, y(xb), z}, V3{xa, y(xa), z}, scale(c, 0.9), V3{0, 0, e ? 1.0 : -1.0});
    }
}
const C3 CB_RED = {0.60f, 0.135f, 0.10f}, CB_ROOF = {0.22f, 0.135f, 0.11f}, CB_LINING = {0.50f, 0.56f, 0.48f};
void caboose(MB& mb, int lod) {
    const bool close = lod == FR_CLOSE, near = lod <= FR_NEAR;
    const Col body = col(CB_RED), roof = col(CB_ROOF), under = col(UNDER), hard = rgb(0.13, 0.12, 0.11), sash = col(CB_RED, 0.72), ink = col(WHITE), plank = rgb(0.30, 0.27, 0.24);
    const Col glass = rgb(0.55, 0.62, 0.62, 0.30), tread = rgb(0.46, 0.45, 0.44), wface = rgb(0.21, 0.17, 0.145), rust = rgb(0.21, 0.165, 0.14);
    const double bh = CB_BH, hb = CB_HB, W = CB_W, fl = CB_FLOOR;
    if (lod == FR_FAR) {
        box(mb, -W, W, CB_SILL, CB_EAVE, -bh, bh, body, AROUND); box(mb, -W, W, CB_EAVE, CB_EAVE + CB_RISE * 0.6, -hb, hb, roof, AROUND | PY);
        box(mb, -CB_CW, CB_CW, CB_EAVE, CB_CE + 0.1, CB_CZ - CB_CL, CB_CZ + CB_CL, body, AROUND | PY);
        for (int e = -1; e <= 1; e += 2) truck(mb, e * CB_TC / 2, FR_FAR, under, under, under);
        return;
    }
    // ---- the body, its windows; the cupola
    for (int sd = -1; sd <= 1; sd += 2) {
        if (near) {
            pierced(mb, 0, sd, W, 0, -bh, bh, CB_SILL, CB_EAVE, CB_SIDE, 4, body, false); panes(mb, 0, sd, W, 0, CB_SIDE, 4, glass, sash, close);
            pierced(mb, 0, sd, CB_CW, -sd * CB_CZ, -CB_CL, CB_CL, CB_EAVE + 0.05, CB_CE, CB_CUP_SIDE, 2, body, false); panes(mb, 0, sd, CB_CW, -sd * CB_CZ, CB_CUP_SIDE, 2, glass, sash, close);
            if (close) for (int k = 1; k < 7; k++) sq(mb, sd, W + 0.006, -bh + 2 * bh * k / 7 - 0.02, -bh + 2 * bh * k / 7 + 0.02, CB_SILL, CB_EAVE, scale(body, 0.88));     // the sheets' riveted seams
            sq(mb, sd, W + 0.012, -bh, bh, CB_SILL, CB_SILL + 0.10, scale(body, 0.8));
        } else {
            sq(mb, sd, W, -bh, bh, CB_SILL, CB_EAVE, body); sq(mb, sd, CB_CW, -sd * CB_CZ - CB_CL, -sd * CB_CZ + CB_CL, CB_EAVE, CB_CE, body);
            for (int k = 0; k < 4; k++) sq(mb, sd, W + 0.01, CB_SIDE[k].u0, CB_SIDE[k].u1, CB_SIDE[k].y0, CB_SIDE[k].y1, rgb(0.13, 0.15, 0.16));
            for (int k = 0; k < 2; k++) sq(mb, sd, CB_CW + 0.01, -sd * CB_CZ + CB_CUP_SIDE[k].u0, -sd * CB_CZ + CB_CUP_SIDE[k].u1, CB_CUP_SIDE[k].y0, CB_CUP_SIDE[k].y1, rgb(0.13, 0.15, 0.16));
        }
    }
    for (int e = -1; e <= 1; e += 2) {
        if (near) {
            pierced(mb, 1, e, bh, 0, -W, W, CB_SILL, CB_EAVE, CB_END, 3, body, false); panes(mb, 1, e, bh, 0, CB_END, 3, glass, sash, close);
            for (int k = 0; k < 6; k++) {                                // the wall's head under the arch of the roof
                const double xa = -W + 2 * W * k / 6, xb = -W + 2 * W * (k + 1) / 6;
                qf(mb, EP(e, bh, e * xa, CB_EAVE), EP(e, bh, e * xb, CB_EAVE), EP(e, bh, e * xb, cb_roof(xb)), EP(e, bh, e * xa, cb_roof(xa)), body, V3{0, 0, (double)e});
            }
            // the door, a step proud, its frame darker
            eq(mb, e, bh + 0.012, -0.36, -0.31, fl, fl + 1.98, sash); eq(mb, e, bh + 0.012, 0.31, 0.36, fl, fl + 1.98, sash); eq(mb, e, bh + 0.012, -0.36, 0.36, fl + 1.93, fl + 1.98, sash);
            if (close) box(mb, e * 0.22, e * 0.27, fl + 0.92, fl + 1.02, e * bh, e * (bh + 0.06), hard, ALLF);
            pierced(mb, 1, e, CB_CZ * e + CB_CL, 0, -CB_CW, CB_CW, CB_EAVE + 0.05, CB_CE, CB_CUP_END, 2, body, false); panes(mb, 1, e, CB_CZ * e + CB_CL, 0, CB_CUP_END, 2, glass, sash, close);
            for (int k = 0; k < 4; k++) { const double xa = -CB_CW + 2 * CB_CW * k / 4, xb = -CB_CW + 2 * CB_CW * (k + 1) / 4; qf(mb, EP(e, CB_CZ * e + CB_CL, e * xa, CB_CE), EP(e, CB_CZ * e + CB_CL, e * xb, CB_CE), EP(e, CB_CZ * e + CB_CL, e * xb, cb_cup(xb)), EP(e, CB_CZ * e + CB_CL, e * xa, cb_cup(xa)), body, V3{0, 0, (double)e}); }
        } else {
            eq(mb, e, bh, -W, W, CB_SILL, CB_EAVE + CB_RISE * 0.7, body); eq(mb, e, CB_CZ * e + CB_CL, -CB_CW, CB_CW, CB_EAVE, CB_CE + CB_CR * 0.7, body);
            eq(mb, e, bh + 0.01, -0.33, 0.33, fl, fl + 1.95, scale(body, 0.75));
        }
    }
    // ---- the roofs, the walk along them, the stove's pipe
    arch(mb, cb_roof, W + 0.07, -(hb - 0.03), hb - 0.03, near ? 8 : 4, roof, 0.05);
    arch(mb, cb_cup, CB_CW + 0.10, CB_CZ - CB_CL - 0.12, CB_CZ + CB_CL + 0.12, near ? 6 : 2, roof, 0.04);
    if (near) {
        for (int sd = -1; sd <= 1; sd += 2) { box(mb, sd * (W + 0.07), sd * (W + 0.02), CB_EAVE - 0.05, CB_EAVE + 0.005, -(hb - 0.03), hb - 0.03, scale(roof, 0.9), NX | PX | NY); box(mb, sd * (CB_CW + 0.10), sd * (CB_CW + 0.05), CB_CE - 0.04, CB_CE + 0.005, CB_CZ - CB_CL - 0.12, CB_CZ + CB_CL + 0.12, scale(roof, 0.9), NX | PX | NY); }
        const double yw = CB_EAVE + CB_RISE + 0.05;
        box(mb, -0.25, 0.25, yw - 0.03, yw, -(hb - 0.08), CB_CZ - CB_CL - 0.16, plank, PY | NX | PX | NZ | PZ); box(mb, -0.25, 0.25, yw - 0.03, yw, CB_CZ + CB_CL + 0.16, hb - 0.08, plank, PY | NX | PX | NZ | PZ);
        tube_y(mb, 0.62, 2.35, 0.075, cb_roof(0.62) - 0.02, cb_roof(0.62) + 0.52, 8, hard, false); tube_y(mb, 0.62, 2.35, 0.12, cb_roof(0.62) + 0.50, cb_roof(0.62) + 0.60, 8, hard, true);
        for (int e = -1; e <= 1; e += 2) qf(mb, V3{-W, CB_EAVE - 0.03, e * bh}, V3{W, CB_EAVE - 0.03, e * bh}, V3{W, CB_EAVE - 0.03, e * (hb - 0.03)}, V3{-W, CB_EAVE - 0.03, e * (hb - 0.03)}, scale(col(CB_LINING), 0.8), V3{0, -1, 0});      // the roof's underside over the platform
    }
    // ---- the platforms: floor, rails, the posts that carry the roof, steps at the corners, a ladder to the roof
    for (int e = -1; e <= 1; e += 2) {
        box(mb, -W, W, CB_SILL - 0.06, fl, e * bh, e * hb, scale(under, 1.25), (e > 0 ? PZ : NZ) | PY | NY | NX | PX);
        if (!near) continue;
        box(mb, -W, W, 0.84, CB_SILL - 0.06, e * (hb - 0.12), e * hb, under, (e > 0 ? PZ : NZ) | NY | NX | PX);
        for (int sd = -1; sd <= 1; sd += 2) {
            box(mb, sd * (W - 0.06), sd * (W - 0.01), fl, CB_EAVE - 0.03, e * (hb - 0.07), e * (hb - 0.02), hard, AROUND);                 // corner post
            box(mb, sd * 0.36, sd * 0.40, fl, fl + 1.00, e * (hb - 0.06), e * (hb - 0.02), hard, AROUND);
            for (int k = 0; k < 2; k++) box(mb, sd * 0.36, sd * (W - 0.01), fl + 0.50 + k * 0.48, fl + 0.535 + k * 0.48, e * (hb - 0.055), e * (hb - 0.02), hard, (e > 0 ? PZ | NZ : PZ | NZ) | PY | NY);
            box(mb, sd * (W - 0.035), sd * W, fl + 0.30, fl + 1.55, e * (bh + 0.03), e * (bh + 0.065), hard, AROUND);                            // the hand rail by the door
            for (int k = 0; k < 3; k++) {                                // steps: down and out to the side
                const double y = fl - 0.27 * (k + 1), xi = W - 0.56 + k * 0.17;
                box(mb, sd * xi, sd * (xi + 0.24), y - 0.03, y, e * (bh + 0.06), e * (hb - 0.10), scale(hard, 1.3), PY | NY | NX | PX);
            }
            for (int k = 0; k < 2; k++) { const double z = e * (k ? hb - 0.10 : bh + 0.06); qf(mb, V3{sd * (W - 0.58), fl - 0.06, z}, V3{sd * (W + 0.02), fl - 0.06, z}, V3{sd * (W + 0.02), fl - 0.84, z}, V3{sd * (W - 0.24), fl - 0.84, z}, hard, V3{0, 0, e * (k ? 1.0 : -1.0)}); }
        }
        if (close) eq(mb, e, hb - 0.04, -0.36, 0.36, fl + 0.90, fl + 0.92, hard);                                                              // the chain across the gap
        ladder_e(mb, e, hb - 0.05, -W + 0.10, -W + 0.48, fl + 0.05, CB_EAVE + 0.20, 8, hard, close);
        // the marker lamps on their brackets at the corners: red to the rear, green to the side and ahead
        for (int sd = -1; sd <= 1; sd += 2) {
            const double x0 = sd * (W + 0.03), x1 = sd * (W + 0.15), z0 = e * (bh - 0.10), z1 = e * (bh + 0.02);
            box(mb, x0, x1, 2.84, 3.02, z0, z1, hard, ALLF);
            eq(mb, e, bh + 0.025, e * (sd * (W + 0.09)) - 0.04, e * (sd * (W + 0.09)) + 0.04, 2.89, 2.97, rgb(0.42, 0.05, 0.04));
            sq(mb, sd, W + 0.155, -sd * (e * (bh - 0.04)) - 0.04, -sd * (e * (bh - 0.04)) + 0.04, 2.89, 2.97, rgb(0.05, 0.27, 0.12));
        }
    }
    if (near) brake_wheel(mb, hb - 0.03, 0.74, fl + 1.22, hard, close, false);
    // ---- under the floor
    box(mb, -W, W, CB_SILL - 0.02, CB_SILL, -bh, bh, under, NY);
    box(mb, -0.17, 0.17, 0.60, CB_SILL, -(hb - 0.08), hb - 0.08, under, NX | PX | NY);
    if (near) {
        for (int e = -1; e <= 1; e += 2) box(mb, -(W - 0.06), W - 0.06, 0.68, CB_SILL, e * CB_TC / 2 - 0.17, e * CB_TC / 2 + 0.17, under, NZ | PZ | NY);
        box(mb, -1.32, -0.62, 0.52, CB_SILL, -0.95, 0.95, scale(under, 1.2), ALLF); box(mb, 0.70, 1.30, 0.58, CB_SILL, 0.30, 1.40, scale(under, 1.2), ALLF);      // the tool box; the coal box
        const int n = close ? 10 : 6; tube_z(mb, 0.72, 0.74, 0.17, -1.9, -1.1, n, under);
    }
    for (int e = -1; e <= 1; e += 2) { truck(mb, e * CB_TC / 2, lod, under, tread, wface); coupler(mb, e, hb, CB_PULL, lod, rust); }
    if (!near) return;
    for (int sd = -1; sd <= 1; sd += 2) {
        const Sheet S = side_sheet(sd, W + 0.010, 0, 0);
        text(mb, S, "CHICAGO NORTH SHORE & MILWAUKEE", 0, 3.07, 0.125, ink, 0, 0, 0.16, 1.2);
        text(mb, S, "1003", 0.95, 1.58, 0.24, ink, 0, 0, 0.16);
        if (close) text(mb, S, "CAPY 60000", -2.9, 1.30, 0.06, ink, 0, 0, 0.15, 1.3);
    }
}
void caboose_inside(MB& mb) {
    const Col lining = col(CB_LINING), floorc = rgb(0.33, 0.27, 0.21), ceil = col(CB_LINING, 1.25), iron = rgb(0.10, 0.10, 0.11), seat = rgb(0.17, 0.26, 0.19), wood = rgb(0.38, 0.27, 0.18);
    const Col lamp = rgb(1.0, 0.86, 0.58, 0);
    const double bh = CB_BH - 0.04, W = CB_W - 0.04, fl = CB_FLOOR + 0.005, top = CB_EAVE + 0.06;
    qf(mb, V3{-W, fl, -bh}, V3{W, fl, -bh}, V3{W, fl, bh}, V3{-W, fl, bh}, floorc, V3{0, 1, 0});
    qf(mb, V3{-W, top, -bh}, V3{W, top, -bh}, V3{W, top, bh}, V3{-W, top, bh}, ceil, V3{0, -1, 0});
    for (int sd = -1; sd <= 1; sd += 2) pierced(mb, 0, sd, W, 0, -bh, bh, fl, top, CB_SIDE, 4, lining, true);
    for (int e = -1; e <= 1; e += 2) pierced(mb, 1, e, bh, 0, -W, W, fl, top, CB_END, 3, lining, true);
    // the stove and its pipe; the conductor's desk under the large window; long seats; lockers; the cupola's seats
    tube_y(mb, 0.62, 2.35, 0.23, fl, fl + 0.82, 10, iron, true); tube_y(mb, 0.62, 2.35, 0.07, fl + 0.82, top, 6, iron, false);
    box(mb, 0.72, W, fl + 0.72, fl + 0.76, -3.30, -2.36, wood, ALLF); box(mb, 0.98, W, fl, fl + 0.72, -3.30, -2.95, scale(wood, 0.85), ALLF);
    box(mb, 0.80, 1.15, fl, fl + 0.46, -2.80, -2.45, scale(wood, 0.7), ALLF);
    box(mb, -W, -0.80, fl, fl + 0.46, -4.25, -1.70, scale(wood, 0.8), ALLF); box(mb, -W, -0.80, fl + 0.46, fl + 0.56, -4.25, -1.70, seat, ALLF);
    box(mb, 0.80, W, fl, fl + 0.46, 0.25, 1.75, scale(wood, 0.8), ALLF); box(mb, 0.80, W, fl + 0.46, fl + 0.56, 0.25, 1.75, seat, ALLF);
    box(mb, -W, -0.86, fl, fl + 1.95, 3.45, bh, scale(lining, 0.9), ALLF); box(mb, 0.86, W, fl, fl + 1.95, 3.60, bh, scale(lining, 0.9), ALLF);
    for (int sd = -1; sd <= 1; sd += 2) { box(mb, sd * 0.55, sd * W, fl + 1.22, fl + 1.30, CB_CZ - 0.90, CB_CZ + 0.90, scale(wood, 0.9), ALLF); box(mb, sd * 0.58, sd * W, fl + 1.30, fl + 1.38, CB_CZ - 0.55, CB_CZ + 0.55, seat, ALLF); box(mb, sd * 0.55, sd * 0.60, fl, fl + 1.22, CB_CZ - 0.90, CB_CZ + 0.90, scale(lining, 0.85), ALLF); }
    // the cupola's inside, and the lamps
    for (int sd = -1; sd <= 1; sd += 2) pierced(mb, 0, sd, CB_CW - 0.04, -sd * CB_CZ, -CB_CL + 0.04, CB_CL - 0.04, top, CB_CE, CB_CUP_SIDE, 2, lining, true);
    for (int e = -1; e <= 1; e += 2) pierced(mb, 1, e, CB_CZ * e + CB_CL - 0.04, 0, -CB_CW + 0.04, CB_CW - 0.04, top, CB_CE, CB_CUP_END, 2, lining, true);
    qf(mb, V3{-CB_CW, CB_CE, CB_CZ - CB_CL}, V3{CB_CW, CB_CE, CB_CZ - CB_CL}, V3{CB_CW, CB_CE, CB_CZ + CB_CL}, V3{-CB_CW, CB_CE, CB_CZ + CB_CL}, ceil, V3{0, -1, 0});
    box(mb, -0.06, 0.06, top - 0.22, top - 0.08, 0.95, 1.07, lamp, ALLF); box(mb, 0.42, 0.54, top - 0.22, top - 0.08, -2.90, -2.78, lamp, ALLF);
}

// ---------------------------------------------------------------------------------------------------------------------
// Locomotive 459: built by the Spokane, Portland & Seattle in August 1941 as the Oregon Electric's No. 51, bought in
// December 1947 and in service on the North Shore from 22 November 1948 (the roster of the Illinois Railway Museum's
// "Don's Depot"). From the scale drawing in CERA Bulletin 107, p. 167 (side, end and plan at 3.5 mm to the foot, measured
// on a scan by its own scale bar, so good to 5 cm or so): 56 ft over the couplers; two frames of 26 ft 5 in coupled at
// the middle, each on two trucks of 6 ft 8 in wheelbase with 36 in wheels (truck centres 7 ft and 21 ft from the
// middle); a cab 10 ft long the full 9 ft 4 in of the frames, its roof 13 ft 3 in above the rail; a hood 17 ft long and
// 5 ft 5 in wide either side of it, 10 ft 7 in high, a walk beside each; a board over each hood for the trolley poles,
// two to an end (a wheel for switching and a shoe for the main line, the bulletin's caption says); sand boxes at the
// four corners; the resistors behind grilles in one side of each hood; a bell and two headlights. ASSUMED: the paint.
// The bulletin says 458 came in green with its slogans in salmon red; 459 is given the coaches' green, the slogan the
// drawing letters on it ("Travel the Electroliner Route", here in block letters, not the drawing's script) and its
// number in that salmon, black frames and trucks. The two frames are drawn as one: they do not bend at the middle on a
// curve. Its poles are drawn down, hooked, as a locomotive standing in the yard has them. The cab is seen into through
// clear glass (loco459_inside): ASSUMED throughout, for no drawing or photograph of the inside was found: a driving
// position in the right-hand corner for each way of running (a controller, a brake stand, a seat, two gauges under the
// end light), a locker and a heater between them, the lining a pale grey-green, a lamp overhead that burns after dark.
void motor_truck(MB& mb, double zc, int lod, Col fr, Col tread, Col face) {
    const double R = 0.457, wb = 2.02;
    if (lod == FR_FAR) { box(mb, -1.05, 1.05, 0.10, 0.95, zc - 1.55, zc + 1.55, fr, NX | PX); return; }
    if (lod == FR_MID) {
        for (int sd = -1; sd <= 1; sd += 2) {
            sq(mb, sd, 1.02, -sd * zc - 1.45, -sd * zc + 1.45, 0.30, 0.95, fr);
            for (int ax = -1; ax <= 1; ax += 2) { const double z = zc + ax * wb / 2, h = R * 0.5, w = R * 0.866; const V3 o = {(double)sd, 0, 0}; auto P = [&](double dz, double dy) { return V3{sd * 0.84, R + dy, z + dz}; }; qf(mb, P(-w, -h), P(0, -R), P(w, -h), P(w, h), face, o); qf(mb, P(-w, -h), P(w, h), P(0, R), P(-w, h), face, o); }
        }
        return;
    }
    const bool close = lod == FR_CLOSE; const int n = close ? 16 : 10;
    for (int sd = -1; sd <= 1; sd += 2) {
        for (int ax = -1; ax <= 1; ax += 2) {
            const double z = zc + ax * wb / 2, x0 = sd * 0.70, x1 = sd * 0.84; const u32 b = (u32)mb.v.n;
            for (int k = 0; k <= n; k++) { const double a = TAU * k / n; const V3 nr = {0, m_sin(a), m_cos(a)}; mb.vert(V3{x0, R + R * nr.y, z + R * nr.z}, nr, tread); mb.vert(V3{x1, R + R * nr.y, z + R * nr.z}, nr, tread); }
            for (int k = 0; k < n; k++) { mb.tri(b + 2 * k, b + 2 * k + 1, b + 2 * k + 3); mb.tri(b + 2 * k, b + 2 * k + 3, b + 2 * k + 2); }
            const V3 nr = {(double)sd, 0, 0}; const u32 cb = mb.vert(V3{x1 + sd * 0.03, R, z}, nr, face);
            for (int k = 0; k <= n; k++) { const double a = TAU * k / n; mb.vert(V3{x1, R + R * 0.985 * m_sin(a), z + R * 0.985 * m_cos(a)}, nr, face); }
            for (int k = 0; k < n; k++) mb.tri(cb, cb + 1 + k, cb + 2 + k);
            box(mb, sd * 0.92, sd * 1.10, 0.33, 0.60, z - 0.14, z + 0.14, fr, (sd > 0 ? PX : NX) | NZ | PZ | PY | NY);                  // journal box
            bar(mb, sd, 0.94, 1.06, z - 0.20, 0.60, z - 0.20, 0.92, 0.08, fr); bar(mb, sd, 0.94, 1.06, z + 0.20, 0.60, z + 0.20, 0.92, 0.08, fr);   // its pedestal
        }
        const double xi = 0.94, xo = 1.06;
        bar(mb, sd, xi, xo, zc - 1.42, 0.90, zc + 1.42, 0.90, 0.13, fr);                                                           // the frame's top member
        bar(mb, sd, xi + 0.02, xo + 0.03, zc - wb / 2, 0.47, zc - 0.55, 0.30, 0.09, fr); bar(mb, sd, xi + 0.02, xo + 0.03, zc + 0.55, 0.30, zc + wb / 2, 0.47, 0.09, fr);     // the equaliser, hung between the boxes
        bar(mb, sd, xi + 0.02, xo + 0.03, zc - 0.57, 0.30, zc + 0.57, 0.30, 0.09, fr);
        for (int k = -1; k <= 1; k += 2) { box(mb, sd * 0.93, sd * 1.05, 0.35, 0.83, zc + k * 0.40 - 0.09, zc + k * 0.40 + 0.09, scale(fr, 1.4), (sd > 0 ? PX : NX) | NZ | PZ); if (close) for (int j = 0; j < 5; j++) sq(mb, sd, 1.052, -sd * (zc + k * 0.40) - 0.09, -sd * (zc + k * 0.40) + 0.09, 0.40 + j * 0.085, 0.42 + j * 0.085, scale(fr, 0.6)); }
        box(mb, sd * 0.90, sd * 1.04, 0.52, 0.72, zc - 0.20, zc + 0.20, scale(fr, 0.9), (sd > 0 ? PX : NX) | NZ | PZ | PY);              // the bolster's end
    }
    box(mb, -0.92, 0.92, 0.50, 0.74, zc - 0.22, zc + 0.22, scale(fr, 0.85), NZ | PZ | NY);
    for (int ax = -1; ax <= 1; ax += 2) box(mb, -0.62, 0.62, 0.20, 0.78, zc + ax * 0.52 - 0.36, zc + ax * 0.52 + 0.36, scale(fr, 0.8), NZ | PZ | NY | NX | PX);     // the motors
}
void oe_loco(MB& mb, int lod, bool boxcab) {
    const bool close = lod == FR_CLOSE, near = lod <= FR_NEAR;
    const Col green = rgb(0.17, 0.33, 0.23), salmon = rgb(0.92, 0.50, 0.38), black = rgb(0.105, 0.10, 0.10), roofc = rgb(0.20, 0.21, 0.21), glass = rgb(0.11, 0.13, 0.14), iron = rgb(0.13, 0.13, 0.135), clear = rgb(0.55, 0.62, 0.62, 0.30);
    const Col tread = rgb(0.46, 0.45, 0.44), wface = rgb(0.19, 0.16, 0.14), rust = rgb(0.21, 0.165, 0.14), brass = rgb(0.62, 0.50, 0.22);
    const double FE = 8.35, FW = 1.41, FT = 1.36, HB = 1.40, HT = 3.22, HW = 0.83, HE = 6.75, CL = 1.52, CE = 3.71, CR = 4.05, PULL = 8.54;
    const double TZ[4] = {-6.38, -2.16, 2.16, 6.38};
    if (lod == FR_FAR) {
        box(mb, -FW, FW, 1.14, FT, -FE, FE, black, AROUND);
        if (boxcab) box(mb, -1.38, 1.38, HB, 3.85, -HE, HE, green, AROUND | PY);
        else { box(mb, -HW, HW, HB, HT, -HE, HE, green, AROUND | PY); box(mb, -FW, FW, HB, CR - 0.1, -CL, CL, green, AROUND | PY); }
        for (double z : TZ) motor_truck(mb, z, FR_FAR, black, black, black);
        return;
    }
    // ---- the two frames, the walks on them, the end platforms' rails and sand boxes, the footboards
    for (int e = -1; e <= 1; e += 2) {
        box(mb, -FW, FW, 1.14, FT, e * 0.29, e * FE, black, ALLF);
        if (!near) continue;
        box(mb, -1.30, 1.30, 0.86, 1.14, e * (FE - 0.10), e * (FE + 0.06), black, (e > 0 ? PZ : NZ) | NX | PX | NY);                 // the end sill, and the pilot under it
        for (int k = 0; k < (close ? 9 : 3); k++) { const double x = close ? -1.2 + k * 0.30 : -1.1 + k * 1.1; box(mb, x - (close ? 0.035 : 0.30), x + (close ? 0.035 : 0.30), 0.30, 0.88, e * (FE + 0.02), e * (FE + 0.07), black, (e > 0 ? PZ : NZ) | NX | PX); }
        box(mb, -1.32, 1.32, 0.24, 0.29, e * (FE + 0.02), e * (FE + 0.34), scale(black, 1.4), PY | NY | NX | PX | (e > 0 ? PZ : NZ));    // the footboard
        for (int sd = -1; sd <= 1; sd += 2) {
            box(mb, sd * 0.80, sd * 1.30, FT, FT + 0.86, e * 7.34, e * 8.08, scale(green, 0.9), ALLF);                                 // a sand box
            if (close) box(mb, sd * 0.86, sd * 1.24, FT + 0.86, FT + 0.90, e * 7.40, e * 8.02, black, AROUND | PY);
            // the rail round the platform's corner, and the post by the step
            box(mb, sd * (FW - 0.03), sd * FW, FT, FT + 0.95, e * (FE - 0.04), e * FE, iron, AROUND); box(mb, sd * (FW - 0.03), sd * FW, FT, FT + 0.95, e * (HE + 0.15), e * (HE + 0.19), iron, AROUND);
            box(mb, sd * (FW - 0.03), sd * FW, FT + 0.92, FT + 0.95, e * (HE + 0.15), e * FE, iron, NX | PX | PY | NY);
            box(mb, sd * 0.42, sd * FW, FT + 0.92, FT + 0.95, e * (FE - 0.04), e * FE, iron, NZ | PZ | PY | NY);
            box(mb, sd * 0.42, sd * 0.45, FT, FT + 0.92, e * (FE - 0.04), e * FE, iron, AROUND);     // (a post under the bar's inner end, by the opening: it hung in the air)
            if (!boxcab) {                                              // the hand rail along the hood (on its stand-offs in the close form; against the hood where they are not drawn)
                box(mb, sd * (HW + (close ? 0.045 : 0.0)), sd * (HW + (close ? 0.075 : 0.03)), 2.64, 2.67, e * 1.75, e * 6.5, iron, NX | PX | PY | NY);
                if (close) for (int k = 0; k < 4; k++) box(mb, sd * HW, sd * (HW + 0.06), 2.645, 2.665, e * (1.9 + k * 1.5) - 0.012, e * (1.9 + k * 1.5) + 0.012, iron, AROUND);
            }
            if (close) step_s(mb, sd, FW + 0.01, -sd * e * (FE - 0.32), 1.14, iron);
        }
        // the air tanks hung between the trucks
        if (near) for (int sd = -1; sd <= 1; sd += 2) tube_z(mb, sd * 0.98, 0.92, 0.17, e * 3.45, e * 5.10, close ? 10 : 6, black);
    }
    if (close) for (int sd = -1; sd <= 1; sd += 2) qf(mb, V3{sd * 0.9, 1.20, -0.29}, V3{sd * 0.9, 1.20, 0.29}, V3{sd * 0.9, 1.16, 0.29}, V3{sd * 0.9, 1.16, -0.29}, iron, V3{(double)sd, 0, 0});     // the safety chains across the joint
    if (boxcab) {
        // ---- 458: one body the length of the two hoods and the cab, a cab at each end (the bulletin's photographs, p. 164)
        const double BW = 1.38, BV = 3.55, BC = 3.95; const Col clr = rgb(0.55, 0.62, 0.62, 0.30);
        auto broof = [&](double x) { const double k = x / (BW + 0.07); return BV + (BC - BV) * (1 - k * k); };
        const Win sw[4] = {{-6.25, -5.35, 2.55, 3.30}, {-2.60, -2.00, 2.70, 3.20}, {2.00, 2.60, 2.70, 3.20}, {5.35, 6.25, 2.55, 3.30}}, cabw[2] = {sw[0], sw[3]};
        const Win ew[3] = {{-1.18, -0.42, 2.55, 3.30}, {-0.22, 0.22, 2.62, 3.25}, {0.42, 1.18, 2.55, 3.30}};
        for (int sd = -1; sd <= 1; sd += 2) {
            if (near) {
                pierced(mb, 0, sd, BW, 0, -HE, HE, HB, BV, sw, 4, green, false); panes(mb, 0, sd, BW, 0, cabw, 2, clr, scale(green, 0.7), close);
                for (int k = 1; k < 3; k++) sq(mb, sd, BW - 0.03, sw[k].u0, sw[k].u1, sw[k].y0, sw[k].y1, glass);
                if (close) for (int k = 1; k < 9; k++) sq(mb, sd, BW + 0.006, -HE + 2 * HE * k / 9 - 0.012, -HE + 2 * HE * k / 9 + 0.012, HB + 0.16, BV, scale(green, 0.84));
                sq(mb, sd, BW + 0.008, -HE, HE, HB, HB + 0.14, salmon);
                const Sheet S = side_sheet(sd, BW + 0.012, 0, 0);
                text(mb, S, "TRAVEL THE", -4.1, 2.62, 0.19, salmon, 0, 0, 0.15, 1.2); text(mb, S, "ELECTROLINER", -3.6, 2.20, 0.28, salmon, 0, 0, 0.16, 1.1); text(mb, S, "ROUTE", -3.0, 1.82, 0.19, salmon, 0, 0, 0.15, 1.2);
                text(mb, S, "FAST ELECTRIC", 3.6, 2.40, 0.20, salmon, 0, 0, 0.15, 1.2); text(mb, S, "FREIGHT SERVICE", 3.6, 2.02, 0.20, salmon, 0, 0, 0.15, 1.2);
                { const double hb[6][2] = {{-0.92, 2.02}, {0.92, 2.02}, {1.10, 2.28}, {0.92, 2.54}, {-0.92, 2.54}, {-1.10, 2.28}}; for (int k = 0; k < 6; k++) stroke(mb, S, hb[k][0], hb[k][1], hb[(k + 1) % 6][0], hb[(k + 1) % 6][1], 0.022, salmon); }
                text(mb, S, "NORTH SHORE", 0, 2.30, 0.13, salmon, 0, 0, 0.16, 1.0); text(mb, S, "LINE", 0, 2.10, 0.11, salmon, 0, 0, 0.16, 1.6);
                for (int k = -1; k <= 1; k += 2) text(mb, S, "458", k * 5.8, 2.08, 0.22, salmon, 0, 0, 0.16);
            } else { sq(mb, sd, BW, -HE, HE, HB, BV, green); sq(mb, sd, BW + 0.008, -HE, HE, HB, HB + 0.14, salmon); for (int k = 0; k < 4; k++) sq(mb, sd, BW + 0.01, sw[k].u0, sw[k].u1, sw[k].y0, sw[k].y1, glass); }
        }
        for (int e = -1; e <= 1; e += 2) {
            if (near) {
                pierced(mb, 1, e, HE, 0, -BW, BW, HB, BV, ew, 3, green, false); panes(mb, 1, e, HE, 0, ew, 3, clr, scale(green, 0.7), close);
                eq(mb, e, HE + 0.012, -0.36, -0.32, HB, 3.38, scale(green, 0.7)); eq(mb, e, HE + 0.012, 0.32, 0.36, HB, 3.38, scale(green, 0.7)); eq(mb, e, HE + 0.012, -0.36, 0.36, 3.34, 3.38, scale(green, 0.7));      // the door onto the platform
                text(mb, end_sheet(e, HE + 0.012, 0, 0), "458", 0.78, 2.12, 0.20, salmon, 0, 0, 0.16);
                box(mb, -0.17, 0.17, BV + 0.06, BV + 0.40, e * (HE - 0.10), e * (HE + 0.16), black, ALLF);                               // the headlight over the door
                { const double z = e * (HE + 0.165), r = 0.13; for (int k = 0; k < 10; k++) { const double a0 = TAU * k / 10, a1 = TAU * (k + 1) / 10; tf(mb, V3{0, BV + 0.23, z}, V3{r * m_cos(a0), BV + 0.23 + r * m_sin(a0), z}, V3{r * m_cos(a1), BV + 0.23 + r * m_sin(a1), z}, rgb(0.78, 0.80, 0.78), V3{0, 0, (double)e}); } }
            } else eq(mb, e, HE, -BW, BW, HB, BV, green);
            for (int k = 0; k < 6; k++) { const double xa = -BW + 2 * BW * k / 6, xb = -BW + 2 * BW * (k + 1) / 6; qf(mb, EP(e, HE, e * xa, BV), EP(e, HE, e * xb, BV), EP(e, HE, e * xb, broof(xb)), EP(e, HE, e * xa, broof(xa)), green, V3{0, 0, (double)e}); }
            const double z0 = e * 0.9, z1 = e * 4.6, by = BC + 0.20;                                                                     // the pole board, its two poles down
            box(mb, -0.46, 0.46, by - 0.04, by, z0, z1, rgb(0.30, 0.27, 0.24), PY | NY | NX | PX | NZ | PZ);
            if (!near) continue;
            for (int k = 0; k < 2; k++) {
                const double zb = e * (2.14 + k * 1.02), x = k ? 0.20 : -0.20; const V3 a = {x, by + 0.14, zb}, b = {x * 0.4, by + 0.32, zb + e * 4.62}, w = {0.022, 0, 0}, u = {0, 0.022, 0};
                box(mb, x - 0.14, x + 0.14, by, by + 0.14, zb - 0.20, zb + 0.20, iron, AROUND | PY);
                if (WORKING && e > 0 && k == 0) continue;
                qf(mb, a - w, a + w, b + w, b - w, iron, V3{0, 1, 0}); qf(mb, a - u, a + u, b + u, b - u, iron, V3{1, 0, 0});
            }
        }
        arch(mb, broof, BW + 0.07, -(HE + 0.05), HE + 0.05, near ? 8 : 4, roofc, 0.05);
        if (near) { tube_y(mb, 0.0, 5.4, 0.045, BC, BC + 0.28, 6, iron, false); tube_y(mb, 0.0, 5.4, 0.15, BC + 0.28, BC + 0.48, 8, brass, true); }
        for (double z : TZ) motor_truck(mb, z, lod, black, tread, wface);
        for (int e = -1; e <= 1; e += 2) coupler(mb, e, FE, PULL, lod, rust);
        return;
    }
    // ---- the hoods: narrow, their top corners rounded, doors along them; the resistors behind grilles in one side of each
    const double ch = 0.13;
    for (int e = -1; e <= 1; e += 2) {
        for (int sd = -1; sd <= 1; sd += 2) {
            const double u0 = -sd * e * CL < -sd * e * HE ? -sd * e * CL : -sd * e * HE, u1 = u0 + (HE - CL);
            const bool grille = u0 > 0;                                 // (read from outside, the grilles are in the hood to the right of the cab)
            if (near) {
                const int np = 5;
                for (int k = 0; k < np; k++) {
                    const double a = u0 + (u1 - u0) * k / np, b = u0 + (u1 - u0) * (k + 1) / np;
                    sq(mb, sd, HW, a, b, HB, HT - ch, scale(green, 0.97 + 0.06 * hash2(k + e * 3, sd + 9)));
                    if (close && k) sq(mb, sd, HW + 0.006, a - 0.012, a + 0.012, HB + 0.06, HT - ch - 0.05, scale(green, 0.8));
                    if (close && !grille) box(mb, sd * (HW + 0.005), sd * (HW + 0.03), 2.20, 2.32, -sd * (b - 0.14) - 0.02, -sd * (b - 0.14) + 0.02, iron, ALLF);      // a door's latch
                }
                if (grille) {
                    const double g0 = 1.80, g1 = 4.13;
                    sq(mb, sd, HW + 0.012, g0, g1, 1.86, 2.98, rgb(0.14, 0.15, 0.15));
                    for (int k = 0; k < 6; k++) { const double a = g0 + (g1 - g0) * (k + 0.12) / 6, b = g0 + (g1 - g0) * (k + 0.88) / 6; sq(mb, sd, HW + 0.03, a, b, 2.48, 2.94, rgb(0.30, 0.31, 0.31)); if (close) for (int j = 0; j < 5; j++) sq(mb, sd, HW + 0.04, a + 0.03, b - 0.03, 2.52 + j * 0.085, 2.555 + j * 0.085, rgb(0.10, 0.10, 0.10)); }
                    if (close) for (int k = 0; k <= 12; k++) { const double a = g0 + (g1 - g0) * k / 12; sq(mb, sd, HW + 0.03, a - 0.008, a + 0.008, 1.90, 2.44, rgb(0.33, 0.34, 0.34)); }
                    for (int j = 0; j < (close ? 6 : 2); j++) sq(mb, sd, HW + 0.03, g0, g1, 1.90 + j * (close ? 0.105 : 0.5), 1.916 + j * (close ? 0.105 : 0.5), rgb(0.33, 0.34, 0.34));
                }
            } else sq(mb, sd, HW, u0, u1, HB, HT - ch, green);
            qf(mb, SP(sd, HW, u0, HT - ch), SP(sd, HW, u1, HT - ch), SP(sd, HW - ch, u1, HT), SP(sd, HW - ch, u0, HT), scale(green, 1.04), V3{sd * 0.7, 0.7, 0});
        }
        box(mb, -(HW - ch), HW - ch, HT - 0.01, HT, e * CL, e * HE, scale(green, 0.92), PY);
        eq(mb, e, HE, -HW, HW, HB, HT - ch, green); qf(mb, EP(e, HE, -HW, HT - ch), EP(e, HE, HW, HT - ch), EP(e, HE, HW - ch, HT), EP(e, HE, -(HW - ch), HT), green, V3{0, 0, (double)e});
        if (!near) continue;
        // the headlight on the hood's end, the number under it
        box(mb, -0.16, 0.16, HT + 0.02, HT + 0.34, e * (HE - 0.42), e * (HE - 0.12), black, ALLF);
        { const double z = e * (HE - 0.115), r = 0.13; for (int k = 0; k < 10; k++) { const double a0 = TAU * k / 10, a1 = TAU * (k + 1) / 10; tf(mb, V3{0, HT + 0.18, z}, V3{r * m_cos(a0), HT + 0.18 + r * m_sin(a0), z}, V3{r * m_cos(a1), HT + 0.18 + r * m_sin(a1), z}, rgb(0.78, 0.80, 0.78), V3{0, 0, (double)e}); } }
        { const Sheet S = end_sheet(e, HE + 0.010, 0, 0); text(mb, S, "459", 0, 2.55, 0.26, salmon, 0, 0, 0.16); }
        if (close) for (int k = -1; k <= 1; k += 2) grab_e(mb, e, HE, k * 0.55 - 0.18, k * 0.55 + 0.18, 2.95, iron);
    }
    tube_y(mb, 0.0, 4.95, 0.045, HT, HT + 0.30, 6, iron, false);                                                                   // the bell on its stand
    if (near) { tube_y(mb, 0.0, 4.95, 0.15, HT + 0.30, HT + 0.50, 8, brass, true); box(mb, -0.20, 0.20, HT + 0.28, HT + 0.31, 4.93, 4.97, iron, ALLF); }
    // ---- the cab: the width of the frames, an arched roof, a pair of windows a side and a tall light either side of each hood
    auto roof = [&](double x) { const double k = x / (FW + 0.08); return CE + (CR - CE) * (1 - k * k); };
    for (int sd = -1; sd <= 1; sd += 2) {
        if (near) {
            const Win w2[2] = {{-0.97, -0.05, 2.83, 3.61}, {0.03, 0.92, 2.83, 3.61}};
            pierced(mb, 0, sd, FW, 0, -CL, CL, HB, CE, w2, 2, green, false);
            panes(mb, 0, sd, FW, 0, w2, 2, clear, scale(green, 0.7), close);
            if (close) for (int k = 0; k < 2; k++) sq(mb, sd, FW - 0.015, (w2[k].u0 + w2[k].u1) / 2 - 0.012, (w2[k].u0 + w2[k].u1) / 2 + 0.012, w2[k].y0, w2[k].y1, scale(green, 0.7));
            const Sheet S = side_sheet(sd, FW + 0.010, 0, 0);
            text(mb, S, "459", 0, 2.40, 0.24, salmon, 0, 0, 0.16);
            { const double hb[6][2] = {{-0.62, 1.86}, {0.62, 1.86}, {0.74, 2.02}, {0.62, 2.18}, {-0.62, 2.18}, {-0.74, 2.02}}; for (int k = 0; k < 6; k++) stroke(mb, S, hb[k][0], hb[k][1], hb[(k + 1) % 6][0], hb[(k + 1) % 6][1], 0.018, salmon); }
            text(mb, S, "NORTH SHORE", 0, 2.04, 0.085, salmon, 0, 0, 0.16, 1.0); if (close) text(mb, S, "LINE", 0, 1.92, 0.07, salmon, 0, 0, 0.16, 1.6);
            // the slogan along the hood to the left of the cab
            text(mb, side_sheet(sd, HW + 0.010, 0, 0), "TRAVEL THE", -5.2, 2.72, 0.20, salmon, 0, 0, 0.15, 1.2);
            text(mb, side_sheet(sd, HW + 0.010, 0, 0), "ELECTROLINER", -4.1, 2.28, 0.30, salmon, 0, 0, 0.16, 1.1);
            text(mb, side_sheet(sd, HW + 0.010, 0, 0), "ROUTE", -2.75, 1.86, 0.20, salmon, 0, 0, 0.15, 1.2);
        } else { sq(mb, sd, FW, -CL, CL, HB, CE, green); sq(mb, sd, FW + 0.01, -0.97, 0.92, 2.83, 3.61, glass); }
    }
    for (int e = -1; e <= 1; e += 2) {
        if (near) {
            const Win lights[2] = {{-1.30, -0.92, 2.50, 3.62}, {0.92, 1.30, 2.50, 3.62}};
            pierced(mb, 1, e, CL, 0, -FW, FW, HB, CE, lights, 2, green, false);
            panes(mb, 1, e, CL, 0, lights, 2, clear, scale(green, 0.7), false);
            if (close) { eq(mb, e, CL + 0.012, 0.88, 0.91, HB, 3.66, scale(green, 0.7)); eq(mb, e, CL + 0.012, 1.31, 1.34, HB, 3.66, scale(green, 0.7)); box(mb, e * 0.96, e * 1.00, 2.28, 2.38, e * CL, e * (CL + 0.05), iron, ALLF); }      // the door onto the walk, and its handle
        } else eq(mb, e, CL, -FW, FW, HB, CE, green);
        for (int k = 0; k < 6; k++) { const double xa = -FW + 2 * FW * k / 6, xb = -FW + 2 * FW * (k + 1) / 6; qf(mb, EP(e, CL, e * xa, CE), EP(e, CL, e * xb, CE), EP(e, CL, e * xb, roof(xb)), EP(e, CL, e * xa, roof(xa)), green, V3{0, 0, (double)e}); }
    }
    arch(mb, roof, FW + 0.08, -(CL + 0.10), CL + 0.10, near ? 8 : 4, roofc, 0.05);
    // ---- on the roofs: a board over each hood for its two poles, the poles down and hooked
    for (int e = -1; e <= 1; e += 2) {
        const double z0 = e * 0.85, z1 = e * 4.60, by = 4.22, catchY = boxcab ? 3.95 : HT; const Col ropec = rgb(0.50, 0.45, 0.36);
        box(mb, -0.46, 0.46, by - 0.04, by, z0, z1, rgb(0.30, 0.27, 0.24), PY | NY | NX | PX | NZ | PZ);
        if (!near) continue;
        for (int k = 0; k < 3; k++) for (int sd = -1; sd <= 1; sd += 2) { const double z = e * (1.9 + k * 1.25); box(mb, sd * 0.40, sd * 0.44, HT, by - 0.04, z - 0.02, z + 0.02, iron, AROUND); }
        for (int k = 0; k < 2; k++) {
            const double zb = e * (2.14 + k * 1.02), x = k ? 0.20 : -0.20; const V3 a = {x, by + 0.14, zb}, b = {x * 0.4, by + 0.32, zb + e * 4.62}, w = {0.022, 0, 0}, u = {0, 0.022, 0};
            box(mb, x - 0.14, x + 0.14, by, by + 0.14, zb - 0.20, zb + 0.20, iron, AROUND | PY);                                     // the trolley base
            if (WORKING && e > 0 && k == 0) continue;
            qf(mb, a - w, a + w, b + w, b - w, iron, V3{0, 1, 0}); qf(mb, a - u, a + u, b + u, b - u, iron, V3{1, 0, 0});
            if (close) box(mb, b.x - 0.03, b.x + 0.03, b.y - 0.07, b.y + 0.07, b.z - 0.10, b.z + 0.10, brass, ALLF);               // its wheel or shoe
            // Its rope, from the pole's head down to the catcher on the hood's end: that is what holds a lowered pole down
            // (the bulletin's drawing, p. 167, has both ropes of an end run to one point at the hood's end, and no hook).
            // Without it the pole's end stood out 2 to 3 m past the board with nothing under it.
            { const V3 c = {x * 0.4, catchY + 0.16, e * (HE - 0.10)}, rw = {0.012, 0, 0}, ru = {0, 0, 0.012}; qf(mb, b - rw, b + rw, c + rw, c - rw, ropec, V3{0, 0, (double)e}); qf(mb, b - ru, b + ru, c + ru, c - ru, ropec, V3{1, 0, 0}); }
        }
        box(mb, -0.16, 0.16, catchY - 0.01, catchY + 0.16, e * (HE - 0.17), e * (HE - 0.03), iron, ALLF);                       // the catchers
    }
    for (double z : TZ) motor_truck(mb, z, lod, black, tread, wface);
    for (int e = -1; e <= 1; e += 2) coupler(mb, e, FE, PULL, lod, rust);
}

// The inside of a locomotive's cab about zc: half width W, half length L, floor F, ceiling top; windows in its sides and in
// the ends named by `ends` (1 the -z end, 2 the +z end: the others are blank bulkheads), a driving position at each such
// end in the right-hand corner. ASSUMED throughout.
// The seat of the driving position at end e (-1 the -z end, +1 the +z end) of such a cab: the middle of its top.
// (close up to the end window and against the side wall, as a motorman sat in a cab whose end lights are narrow ones beside
// the hood; the controller and the brake stand are at his other hand, inboard of him)
// (The eye is 1.25 m behind the end wall where the cab is long enough, and never nearer than 0.40 m to the wall behind it.
// It was 0.6 m from the glass: no sill, post, gauge or ceiling showed round the window, and the view read as taken from
// outside the cab. The owner, 25 December 2026.)
static double cab_back(double L) { return m_min(1.25, 2 * L - 0.40); }
V3 cab_seat(double W, double L, double F, double zc, int e) { return V3{-e * (W - 0.30), F + 0.66, zc + e * (L - cab_back(L) - 0.12)}; }
// ... and the eye of the man sitting on it, facing that end: 0.68 m over the seat and a little forward of its middle
V3 cab_eye(double W, double L, double F, double zc, int e) { const V3 st = cab_seat(W, L, F, zc, e); return V3{st.x, st.y + 0.68, st.z + e * 0.12}; }
void cab_inside(MB& mb, double W, double L, double F, double top, double zc, const Win* sideNeg, const Win* sidePos, int nside, const Win* endw, int nend, int ends, bool heater) {
    double sill = top; for (int k = 0; k < nend; k++) if (endw[k].y0 < sill) sill = endw[k].y0;      // the gauges go on the wall under the end windows, not in their glass
    const Col lining = rgb(0.56, 0.61, 0.53), floorc = rgb(0.30, 0.25, 0.20), ceil = rgb(0.68, 0.71, 0.64), iron = rgb(0.11, 0.11, 0.12), grey = rgb(0.27, 0.28, 0.29), seat = rgb(0.22, 0.13, 0.09), brass = rgb(0.66, 0.53, 0.24), dial = rgb(0.86, 0.85, 0.78);
    const Col lamp = rgb(1.0, 0.88, 0.62, 0);
    qf(mb, V3{-W, F, zc - L}, V3{W, F, zc - L}, V3{W, F, zc + L}, V3{-W, F, zc + L}, floorc, V3{0, 1, 0});
    qf(mb, V3{-W, top, zc - L}, V3{W, top, zc - L}, V3{W, top, zc + L}, V3{-W, top, zc + L}, ceil, V3{0, -1, 0});
    for (int sd = -1; sd <= 1; sd += 2) pierced(mb, 0, sd, W, 0, -sd * zc - L, -sd * zc + L, F, top, -sd * zc < -1e-9 ? sideNeg : sidePos, nside, lining, true);      // (a side's windows are given as that side reads)
    for (int e = -1; e <= 1; e += 2) {
        const bool drive = ends & (e < 0 ? 1 : 2); const double Z = e * zc + L;
        pierced(mb, 1, e, Z, 0, -W, W, F, top, endw, drive ? nend : 0, lining, true);
        if (!drive) continue;
        const V3 st = cab_seat(W, L, F, zc, e); const double sx = st.x, cx = st.x + e * 0.46, bz = zc + e * (L - 0.32), sz = st.z;      // (cx: the controller, inboard of the seat)
        box(mb, cx - 0.17, cx + 0.17, F, F + 0.98, bz - 0.17, bz + 0.17, iron, ALLF); box(mb, cx - 0.20, cx + 0.20, F + 0.98, F + 1.02, bz - 0.20, bz + 0.20, grey, ALLF);       // the controller
        box(mb, cx - 0.02, cx + 0.02, F + 1.02, F + 1.10, bz - 0.02, bz + 0.02, brass, ALLF); box(mb, cx - 0.02, cx + 0.24, F + 1.08, F + 1.11, bz - 0.02, bz + 0.02, brass, ALLF);
        box(mb, cx + e * 0.36 - 0.05, cx + e * 0.36 + 0.05, F, F + 0.92, bz - 0.05, bz + 0.05, grey, ALLF); box(mb, cx + e * 0.36 - 0.09, cx + e * 0.36 + 0.09, F + 0.92, F + 1.00, bz - 0.09, bz + 0.09, iron, ALLF);      // the brake stand
        box(mb, cx + e * 0.36 - 0.015, cx + e * 0.36 + 0.20, F + 1.00, F + 1.025, bz - 0.015, bz + 0.015, brass, ALLF); box(mb, cx + e * 0.36 - 0.015, cx + e * 0.36 + 0.015, F + 1.00, F + 1.025, bz - e * 0.18, bz + e * 0.02, brass, ALLF);
        box(mb, sx - 0.03, sx + 0.03, F, F + 0.58, sz - 0.03, sz + 0.03, grey, ALLF); box(mb, sx - 0.19, sx + 0.19, F + 0.58, F + 0.66, sz - 0.19, sz + 0.19, seat, ALLF);                    // the seat
        for (int k = 0; k < 2; k++) {                                                                                   // two gauges on the end wall
            const double gx = -e * (0.42 + k * 0.26) * (W > 1.2 ? 1 : 0.8), gy = sill - 0.17, r = 0.085, gz = zc + e * (L - 0.02);
            for (int j = 0; j < 8; j++) { const double a0 = TAU * j / 8, a1 = TAU * (j + 1) / 8; tf(mb, V3{gx, gy, gz}, V3{gx + r * m_cos(a0), gy + r * m_sin(a0), gz}, V3{gx + r * m_cos(a1), gy + r * m_sin(a1), gz}, dial, V3{0, 0, -(double)e}); }
        }
    }
    if (heater) box(mb, -0.34, 0.34, F, F + 0.80, zc - 0.28, zc + 0.28, grey, ALLF);
    box(mb, -0.07, 0.07, top - 0.20, top - 0.06, zc - 0.07, zc + 0.07, lamp, ALLF);
}
// a cab's box: half width, half length, floor, ceiling, and where its middle is along the locomotive (458: either end's)
struct CabBox { double W, L, F, top, zc; };
const CabBox CAB_459 = {1.37, 1.48, 1.78, 3.76, 0}, CAB_458 = {1.34, 0.79, 1.78, 3.60, 5.92};
void loco459_inside(MB& mb) {
    const Win w2[2] = {{-0.97, -0.05, 2.83, 3.61}, {0.03, 0.92, 2.83, 3.61}}, lights[2] = {{-1.30, -0.92, 2.50, 3.62}, {0.92, 1.30, 2.50, 3.62}};
    cab_inside(mb, CAB_459.W, CAB_459.L, CAB_459.F, CAB_459.top, CAB_459.zc, w2, w2, 2, lights, 2, 3, true);
}
void loco458_inside(MB& mb) {          // a cab at each end, 1.6 m deep behind its windscreen; its side window is the body's end one
    const Win ew[3] = {{-1.18, -0.42, 2.55, 3.30}, {-0.22, 0.22, 2.62, 3.25}, {0.42, 1.18, 2.55, 3.30}}, s1[1] = {{-6.25, -5.35, 2.55, 3.30}}, s2[1] = {{5.35, 6.25, 2.55, 3.30}};
    for (int e = -1; e <= 1; e += 2) cab_inside(mb, CAB_458.W, CAB_458.L, CAB_458.F, CAB_458.top, e * CAB_458.zc, s1, s2, 1, ew, 3, e < 0 ? 1 : 2, false);
}

// ---------------------------------------------------------------------------------------------------------------------
// The steeple cabs: a cab in the middle of a deck on two trucks, a hood sloping down from it to each end.
//  - 455 and 456, the trolley-battery pair (General Electric, December 1927), from the scale drawing in CERA Bulletin
//    107, p. 161 (side and end at 3.5 mm to the foot, measured by its scale bar): 40 ft over the couplers, a deck of
//    36 ft 6 in, truck centres 21 ft 5 in, wheelbase 7 ft 7 in, 36 in wheels; a cab 11 ft 6 in long, its eaves 11 ft 4 in
//    up; hoods nearly the width of the deck for the batteries, 9 ft high at the cab and 6 ft 6 in at the ends; a door
//    and a ladder of rungs in the cab's side, one four-paned window; a pole each way.
//  - 452 to 454 (General Electric, 1917 to 1923) and 457 (1929, from the Arkansas Valley Interurban in 1942): the
//    crews' "pups". From the company's diagram card of 457 (the bulletin, p. 162): length overall 38 ft, over the
//    apparatus compartments 32 ft 7 in, cab 10 ft long and 9 ft 6 in wide, floor 4 ft 4 in and trolley boards 13 ft
//    above the rail, truck centres 18 ft 8 in, wheelbase 7 ft 2 in, 50 tons; the card's little elevation gives narrow
//    hoods and a group of eight panes in the cab's side. ASSUMED: that 452 to 454 looked as 457 did (the bulletin says
//    they were "not identical" and worked interchangeably; no drawing of them was found).
// ASSUMED for both: black, the lettering gold (the bulletin has 457 in "a neat black paint job" in 1942 and says the
// green on 456 was "of later years"; whether either had been repainted by June 1950 is not known), and the cab inside.
struct Steeple {
    double pull, FE, FW, deck, CL, CW, eave, crown, HE, HW, h0, h1, tz, wb, floor; bool battery;
};
const Steeple ST_455 = {6.10, 5.57, 1.48, 1.32, 1.75, 1.48, 3.46, 3.75, 5.18, 1.38, 2.74, 1.97, 3.26, 2.30, 1.40, true};
const Steeple ST_PUP = {5.95, 5.55, 1.45, 1.32, 1.52, 1.45, 3.70, 3.94, 4.96, 0.85, 2.71, 1.92, 2.845, 2.18, 1.40, false};
const Win W455_SIDE[2] = {{-0.98, -0.47, 2.55, 3.20}, {0.56, 1.36, 2.36, 3.27}}, W455_END[2] = {{-1.25, -0.35, 2.86, 3.34}, {0.35, 1.25, 2.86, 3.34}};
const Win WPUP_SIDE[2] = {{-0.85, 0.03, 2.60, 3.45}, {0.07, 0.95, 2.60, 3.45}}, WPUP_END[2] = {{-1.30, -0.92, 2.50, 3.52}, {0.92, 1.30, 2.50, 3.52}};
void steeple(MB& mb, const Steeple& T, const char* number, int lod) {
    const bool close = lod == FR_CLOSE, near = lod <= FR_NEAR, bat = T.battery;
    const Col body = rgb(0.115, 0.115, 0.12), gold = rgb(0.86, 0.70, 0.30), black = rgb(0.095, 0.09, 0.09), roofc = rgb(0.17, 0.17, 0.175), iron = rgb(0.16, 0.16, 0.165), glass = rgb(0.11, 0.13, 0.14), clr = rgb(0.55, 0.62, 0.62, 0.30);
    const Col tread = rgb(0.46, 0.45, 0.44), wface = rgb(0.19, 0.16, 0.14), rust = rgb(0.21, 0.165, 0.14), brass = rgb(0.62, 0.50, 0.22);
    const Win* sw = bat ? W455_SIDE : WPUP_SIDE; const Win* ew = bat ? W455_END : WPUP_END;
    if (lod == FR_FAR) {
        box(mb, -T.FW, T.FW, T.deck - 0.30, T.deck, -T.FE, T.FE, black, AROUND); box(mb, -T.HW, T.HW, T.deck, (T.h0 + T.h1) / 2, -T.HE, T.HE, body, AROUND | PY); box(mb, -T.CW, T.CW, T.deck, T.crown - 0.1, -T.CL, T.CL, body, AROUND | PY);
        for (int e = -1; e <= 1; e += 2) motor_truck(mb, e * T.tz, FR_FAR, black, black, black);
        return;
    }
    auto roof = [&](double x) { const double k = x / (T.CW + 0.08); return T.eave + (T.crown - T.eave) * (1 - k * k); };
    // the height of a hood's flat top at z from the middle (it runs from the cab's end to 22 cm short of the hood's end, then slopes away)
    auto hood_top = [&](double z) { return T.h0 + (T.h1 - T.h0) * m_clamp((z - T.CL) / (T.HE - 0.22 - T.CL), 0.0, 1.0); };
    // ---- the deck and what hangs from it; the footboards
    box(mb, -T.FW, T.FW, T.deck - 0.31, T.deck, -T.FE, T.FE, black, ALLF);
    if (near) {
        box(mb, -0.92, 0.92, 0.62, T.deck - 0.31, -0.92, 0.92, scale(black, 1.25), AROUND | NY);                          // the cases between the trucks
        box(mb, -0.70, 0.70, 0.26, 0.62, -0.62, 0.62, scale(black, 1.15), AROUND | NY);
        if (close) for (int sd = -1; sd <= 1; sd += 2) for (int k = 0; k < 6; k++) sq(mb, sd, 0.925, -0.82 + k * 0.28, -0.62 + k * 0.28, 0.70, 0.94, scale(black, 1.7));      // their louvres
        for (int sd = -1; sd <= 1; sd += 2) tube_z(mb, sd * 1.05, 0.80, 0.16, 1.05, 1.75, close ? 10 : 6, black);
        for (int e = -1; e <= 1; e += 2) {
            box(mb, -1.30, 1.30, 0.24, 0.29, e * (T.FE + 0.02), e * (T.FE + 0.34), scale(black, 1.4), PY | NY | NX | PX | (e > 0 ? PZ : NZ));
            for (int k = 0; k < (close ? 9 : 3); k++) { const double x = close ? -1.2 + k * 0.30 : -1.1 + k * 1.1; box(mb, x - (close ? 0.035 : 0.30), x + (close ? 0.035 : 0.30), 0.30, T.deck - 0.31, e * (T.FE + 0.02), e * (T.FE + 0.07), black, (e > 0 ? PZ : NZ) | NX | PX); }
            for (int sd = -1; sd <= 1; sd += 2) {                              // the rail at the end, and the rail along the hood on its posts
                box(mb, sd * (T.FW - 0.03), sd * T.FW, T.deck, T.deck + 0.98, e * (T.FE - 0.04), e * T.FE, iron, AROUND);
                box(mb, sd * 0.35, sd * T.FW, T.deck + 0.95, T.deck + 0.98, e * (T.FE - 0.04), e * T.FE, iron, NZ | PZ | PY | NY);
                box(mb, sd * 0.35, sd * 0.38, T.deck, T.deck + 0.95, e * (T.FE - 0.04), e * T.FE, iron, AROUND);     // (a post under the bar's inner end, by the opening: it hung in the air)
                // The rail along the hood: from the cab's own end wall (it began 15 cm short of it, in the air) to a post at its
                // outer end (it ran 55 cm on past its last post). The owner, 24 December 2026: no gaps between a railing and the body.
                // (Its posts stand ON something: on the battery hood's flat top, 3 cm in from the top's edge, and on the deck
                // beside the pup's narrow hood. They stood 2 cm outside the battery hood's side, level with a top that is
                // chamfered away there, so that from the cab their feet were seen in the air.)
                const double xr = sd * (bat ? T.HW - 0.13 : T.HW + 0.30), ya = T.h0 + (bat ? 0.62 : -0.25), yb = T.h1 + (bat ? 0.62 : 0.05);
                const V3 a = {xr, ya, e * (T.CL - 0.02)}, b = {xr, yb, e * (T.HE - 0.25)}, u = {0, 0.016, 0}, w = {0.016, 0, 0};
                qf(mb, a - u, a + u, b + u, b - u, iron, V3{(double)sd, 0, 0}); qf(mb, a - w, a + w, b + w, b - w, iron, V3{0, 1, 0});
                for (int k = 0; k < 3; k++) { const double t = (k + 1) / 3.0; const V3 q = mix(a, b, t); const double yf = (bat ? hood_top(m_abs(q.z)) : T.deck) - 0.012; box(mb, q.x - 0.014, q.x + 0.014, yf, q.y + 0.016, q.z - 0.014, q.z + 0.014, iron, AROUND); }
                // ... and on from its last post to the top of the end rail's corner post, so that the hood's rail and the end's are
                // one railing from the cab's wall round to the opening at the coupler. (It stopped at that last post, half a
                // metre short of the end rail and at another height. The owner, 25 December 2026: a railing does not end nowhere.)
                const V3 c = {sd * (T.FW - 0.015), T.deck + 0.965, e * (T.FE - 0.02)};
                qf(mb, b - u, b + u, c + u, c - u, iron, V3{(double)sd, 0, 0}); qf(mb, b - w, b + w, c + w, c - w, iron, V3{0, 1, 0});
                if (close) step_s(mb, sd, T.FW + 0.01, -sd * e * (T.FE - 0.30), T.deck - 0.31, iron);
            }
        }
    }
    // ---- the hoods, sloping to the ends
    for (int e = -1; e <= 1; e += 2) {
        const double zc = e * T.CL, ze = e * T.HE, zn = e * (T.HE - 0.22), ch = 0.10;
        for (int sd = -1; sd <= 1; sd += 2) {
            const V3 o = {(double)sd, 0, 0};
            qf(mb, V3{sd * T.HW, T.deck, zc}, V3{sd * T.HW, T.deck, ze}, V3{sd * T.HW, T.h1 - ch - 0.12, ze}, V3{sd * T.HW, T.h0 - ch, zc}, body, o);
            qf(mb, V3{sd * T.HW, T.h0 - ch, zc}, V3{sd * T.HW, T.h1 - ch - 0.12, ze}, V3{sd * (T.HW - ch), T.h1, zn}, V3{sd * (T.HW - ch), T.h0, zc}, scale(body, 1.1), V3{sd * 0.7, 0.7, 0});
            if (near) for (int k = 1; k < (bat ? 4 : 3); k++) { const double t = (double)k / (bat ? 4 : 3), z = zc + (ze - zc) * t, yt = T.h0 - ch + (T.h1 - 0.12 - T.h0) * t; qf(mb, V3{sd * (T.HW + 0.006), T.deck + 0.05, z - 0.012}, V3{sd * (T.HW + 0.006), T.deck + 0.05, z + 0.012}, V3{sd * (T.HW + 0.006), yt - 0.04, z + 0.012}, V3{sd * (T.HW + 0.006), yt - 0.04, z - 0.012}, scale(body, 1.5), o); }
            if (close && bat) for (int j = 0; j < 4; j++) qf(mb, V3{sd * (T.HW + 0.008), T.deck + 0.12 + j * 0.09, e * (T.CL + 0.10)}, V3{sd * (T.HW + 0.008), T.deck + 0.12 + j * 0.09, e * (T.CL + 0.85)}, V3{sd * (T.HW + 0.008), T.deck + 0.16 + j * 0.09, e * (T.CL + 0.85)}, V3{sd * (T.HW + 0.008), T.deck + 0.16 + j * 0.09, e * (T.CL + 0.10)}, scale(body, 1.7), o);      // a louvred panel by the cab
        }
        qf(mb, V3{-(T.HW - ch), T.h0, zc}, V3{T.HW - ch, T.h0, zc}, V3{T.HW - ch, T.h1, zn}, V3{-(T.HW - ch), T.h1, zn}, scale(body, 1.2), V3{0, 1, e * 0.2});
        qf(mb, V3{-T.HW, T.deck, ze}, V3{T.HW, T.deck, ze}, V3{T.HW, T.h1 - ch - 0.12, ze}, V3{-T.HW, T.h1 - ch - 0.12, ze}, body, V3{0, 0, (double)e});
        qf(mb, V3{-T.HW, T.h1 - ch - 0.12, ze}, V3{T.HW, T.h1 - ch - 0.12, ze}, V3{T.HW - ch, T.h1, zn}, V3{-(T.HW - ch), T.h1, zn}, scale(body, 1.1), V3{0, 0.6, (double)e});
        if (!near) continue;
        { const Sheet S = end_sheet(e, T.HE + 0.010, 0, 0); text(mb, S, number, 0, T.deck + 0.20, 0.20, gold, 0, 0, 0.16); }
        // the headlight: on the cab's end over the hood
        box(mb, -0.15, 0.15, T.eave - 0.36, T.eave - 0.04, e * T.CL, e * (T.CL + 0.24), black, ALLF);
        { const double z = e * (T.CL + 0.245), r = 0.12, yc = T.eave - 0.20; for (int k = 0; k < 10; k++) { const double a0 = TAU * k / 10, a1 = TAU * (k + 1) / 10; tf(mb, V3{0, yc, z}, V3{r * m_cos(a0), yc + r * m_sin(a0), z}, V3{r * m_cos(a1), yc + r * m_sin(a1), z}, rgb(0.78, 0.80, 0.78), V3{0, 0, (double)e}); } }
    }
    // ---- the cab
    for (int sd = -1; sd <= 1; sd += 2) {
        if (near) {
            if (bat) {                                                          // a door in the side with a light in it, the ladder of rungs beside it, one window
                const Win all[2] = {{sw[0].u0 + 0.08, sw[0].u1 - 0.08, 2.62, 3.14}, sw[1]};
                pierced(mb, 0, sd, T.CW, 0, -T.CL, T.CL, T.deck, T.eave, all, 2, body, false); panes(mb, 0, sd, T.CW, 0, all, 2, clr, scale(body, 1.8), close);
                sq(mb, sd, T.CW + 0.008, sw[0].u0 - 0.03, sw[0].u0, T.deck, 3.24, scale(body, 1.8)); sq(mb, sd, T.CW + 0.008, sw[0].u1, sw[0].u1 + 0.03, T.deck, 3.24, scale(body, 1.8)); sq(mb, sd, T.CW + 0.008, sw[0].u0, sw[0].u1, 3.21, 3.24, scale(body, 1.8));
                for (int k = 0; k < 6; k++) grab_s(mb, sd, T.CW, -1.62, -1.14, T.deck + 0.28 + k * 0.30, iron);
                if (close) sq(mb, sd, T.CW - 0.015, (sw[1].u0 + sw[1].u1) / 2 - 0.012, (sw[1].u0 + sw[1].u1) / 2 + 0.012, sw[1].y0, sw[1].y1, scale(body, 1.8));
            } else {
                pierced(mb, 0, sd, T.CW, 0, -T.CL, T.CL, T.deck, T.eave, sw, 2, body, false); panes(mb, 0, sd, T.CW, 0, sw, 2, clr, scale(body, 1.8), close);
                if (close) for (int k = 0; k < 2; k++) sq(mb, sd, T.CW - 0.015, (sw[k].u0 + sw[k].u1) / 2 - 0.012, (sw[k].u0 + sw[k].u1) / 2 + 0.012, sw[k].y0, sw[k].y1, scale(body, 1.8));
            }
            const Sheet S = side_sheet(sd, T.CW + 0.010, 0, 0); const double un = bat ? 0.05 : 0.0, yn = bat ? 2.72 : 2.18;
            text(mb, S, number, un, yn, 0.22, gold, 0, 0, 0.16);
            const double hu = bat ? 0.96 : 0.0, hy = bat ? 1.82 : 1.74;
            { const double hb[6][2] = {{-0.50, -0.13}, {0.50, -0.13}, {0.60, 0.0}, {0.50, 0.13}, {-0.50, 0.13}, {-0.60, 0.0}}; for (int k = 0; k < 6; k++) stroke(mb, S, hu + hb[k][0], hy + hb[k][1], hu + hb[(k + 1) % 6][0], hy + hb[(k + 1) % 6][1], 0.016, gold); }
            text(mb, S, "NORTH SHORE", hu, hy - 0.005, 0.07, gold, 0, 0, 0.16, 1.0); if (close) text(mb, S, "LINE", hu, hy - 0.10, 0.055, gold, 0, 0, 0.16, 1.6);
        } else { sq(mb, sd, T.CW, -T.CL, T.CL, T.deck, T.eave, body); for (int k = 0; k < 2; k++) sq(mb, sd, T.CW + 0.01, sw[k].u0, sw[k].u1, sw[k].y0, sw[k].y1, glass); }
    }
    for (int e = -1; e <= 1; e += 2) {
        if (near) { pierced(mb, 1, e, T.CL, 0, -T.CW, T.CW, T.deck, T.eave, ew, 2, body, false); panes(mb, 1, e, T.CL, 0, ew, 2, clr, scale(body, 1.8), false); }
        else eq(mb, e, T.CL, -T.CW, T.CW, T.deck, T.eave, body);
        for (int k = 0; k < 6; k++) { const double xa = -T.CW + 2 * T.CW * k / 6, xb = -T.CW + 2 * T.CW * (k + 1) / 6; qf(mb, EP(e, T.CL, e * xa, T.eave), EP(e, T.CL, e * xb, T.eave), EP(e, T.CL, e * xb, roof(xb)), EP(e, T.CL, e * xa, roof(xa)), body, V3{0, 0, (double)e}); }
        // A pole for each way of running. Lowered, it lies nearly level above the hood, a little higher at its head than at
        // its base, and what holds it there is its rope, drawn down to the catcher on the hood's end (the bulletin's drawing
        // of 455, p. 161: base 0.9 m from the cab's middle, head 4.26 m from it and 4.64 m above the rail). It was drawn
        // sloping down to the hood with its end in the air, and then on a hook of my own making: there is no hook.
        const double by = T.crown + 0.06; const V3 a = {e * 0.22, by + 0.14, e * 0.90}, b = {e * 0.10, T.crown + 0.89, e * 4.26}, w = {0.022, 0, 0}, u = {0, 0.022, 0};
        if (near) box(mb, a.x - 0.14, a.x + 0.14, by, by + 0.14, a.z - 0.20, a.z + 0.20, iron, AROUND | PY);
        if (near) box(mb, -0.10, 0.10, T.h1 - 0.012, T.h1 + 0.15, e * (T.HE - 0.36), e * (T.HE - 0.24), iron, ALLF);               // the catcher, on the hood's flat top by its end
        if (near && !(WORKING && e > 0)) {
            qf(mb, a - w, a + w, b + w, b - w, iron, V3{0, 1, 0}); qf(mb, a - u, a + u, b + u, b - u, iron, V3{1, 0, 0}); if (close) box(mb, b.x - 0.03, b.x + 0.03, b.y - 0.07, b.y + 0.07, b.z - 0.10, b.z + 0.10, brass, ALLF);
            const V3 c = {0.0, T.h1 + 0.15, e * (T.HE - 0.30)}, rw = {0.012, 0, 0}, ru = {0, 0, 0.012}; const Col ropec = rgb(0.50, 0.45, 0.36);
            qf(mb, b - rw, b + rw, c + rw, c - rw, ropec, V3{0, 0, (double)e}); qf(mb, b - ru, b + ru, c + ru, c - ru, ropec, V3{1, 0, 0});
        }
    }
    arch(mb, roof, T.CW + 0.08, -(T.CL + 0.14), T.CL + 0.14, near ? 8 : 4, roofc, 0.05);
    if (near) { box(mb, -0.42, 0.42, T.crown + 0.02, T.crown + 0.06, -T.CL, T.CL, rgb(0.28, 0.25, 0.22), PY | NX | PX | NZ | PZ); tube_y(mb, -0.55, 0.0, 0.045, roof(0.55), roof(0.55) + 0.22, 6, iron, false); tube_y(mb, -0.55, 0.0, 0.14, roof(0.55) + 0.22, roof(0.55) + 0.40, 8, brass, true); }
    for (int e = -1; e <= 1; e += 2) { motor_truck(mb, e * T.tz, lod, black, tread, wface); coupler(mb, e, T.FE, T.pull, lod, rust); }
}
CabBox steeple_cab(const Steeple& T) { return CabBox{T.CW - 0.04, T.CL - 0.04, T.deck + 0.42, T.eave + 0.05, 0}; }
void steeple_inside(MB& mb, const Steeple& T) {
    const Win* sw = T.battery ? W455_SIDE : WPUP_SIDE; const Win* ew = T.battery ? W455_END : WPUP_END; const CabBox C = steeple_cab(T);
    if (T.battery) { const Win all[2] = {{sw[0].u0 + 0.08, sw[0].u1 - 0.08, 2.62, 3.14}, sw[1]}; cab_inside(mb, C.W, C.L, C.F, C.top, C.zc, all, all, 2, ew, 2, 3, true); }
    else cab_inside(mb, C.W, C.L, C.F, C.top, C.zc, sw, sw, 2, ew, 2, 3, true);
}

// ---------------------------------------------------------------------------------------------------------------------
// The Chicago & North Western's F7s. Electro-Motive's 1,500 hp freight unit of 1949: the F7A with its cab and the F7B
// without. The road's first came in sets of three of one number (4067 to 4084: A, B and a second cab unit lettered C,
// March to December 1949) and of two (4085 to 4102, A and C, December 1949 to April 1950): thedieselshop.us's roster.
// Dimensions: 50 ft 8 in over the couplers (the B unit 50 ft), truck centres 30 ft, Blomberg trucks of 9 ft wheelbase
// on 40 in wheels, 15 ft over the fans, 10 ft 8 in wide over the grab irons (the Illinois Railway Museum's sheet for
// its 411, built as 4082-C; Electro-Motive's figures). ESTIMATED, everything else: the body's heights and the places of
// its doors, windows, portholes, louvres, fans and stacks are measured off a model maker's side elevations of an early
// F7A and F7B (the builder's drawings were not seen), by the wheelbase; the nose and the cab's front are shaped by eye
// to those elevations.
// Paint: the road's freight scheme of 1947, as its F3s were delivered and its F7s after them, from the same maker's
// drawing of F3 4061: dark green over the nose and round the cab's windows and behind the grilles, a yellow band
// through the portholes that widens to take the whole nose and the cab's side, black roof, lower side panels, pilot and
// running gear, a fine yellow line along the eaves and over the cab's front, CHICAGO AND NORTH WESTERN in yellow on
// the A unit's lower panel and the ball and bar ("Chicago and North Western System": so it read from 1944 to 1957) on
// the B unit's and on the nose, the number on the cab's side in black, in lit boards on the nose, and small at the rear.
// (The owner, 29 December 2026: railroads' names and emblems on trains stay in the game. Not lettered: a builder's
// plate, or the locomotive builder's or the engine maker's name anywhere.)
// ASSUMED: that an F7 of June 1950 was so painted and lettered in every particular; the stainless grilles of the
// builder left bright; a headlight in the nose door and the oscillating signal light above it (as the drawing has the
// F3's); no dynamic brake, no steam generator; which numbers ran together; the shape of the grey and red "wings" either
// side of the headlight (from the same drawing's front view). The lettering is the stroke alphabet drawn out wide, not
// the road's own roman. The cab's inside is ASSUMED throughout (two seats, a control stand, the engine room's bulkhead
// with its door, a lamp).
const C3 CN_YEL = {0.93f, 0.65f, 0.10f}, CN_GRN = {0.070f, 0.175f, 0.100f}, CN_BLK = {0.082f, 0.080f, 0.078f}, CN_RED = {0.72f, 0.10f, 0.07f}, CN_STEEL = {0.60f, 0.62f, 0.62f};
const double F_W = 1.50, F_SILL = 1.40, F_LOW = 2.46, F_BAND = 3.16, F_EAVE = 3.84, F_CROWN = 4.39, F_TC = 9.144, F_R = 0.508, F_WB = 2.743;
const double FA_HB = 7.42, FA_PULL = 7.72, FB_HB = 7.36, FB_PULL = 7.62, F_FLOOR = 2.28, F_CAB0 = -5.95, F_CAB1 = -3.80;
const char* const F7_SETS[6] = {"4072", "4076", "4080", "4083", "4089", "4097"};      // (the first four came with a B unit)
inline double f_roof(double x) { const double k = m_min(m_abs(x) / F_W, 1.0); return F_EAVE + (F_CROWN - F_EAVE) * m_pow(1 - m_pow(k, 2.5), 0.4); }
// a face of a side given along the unit: from z0 to z1 at x = sd X
void zq(MB& mb, int sd, double X, double z0, double z1, double y0, double y1, Col c) {
    qf(mb, V3{sd * X, y0, z0}, V3{sd * X, y0, z1}, V3{sd * X, y1, z1}, V3{sd * X, y1, z0}, c, V3{(double)sd, 0, 0});
}
void disc(MB& mb, V3 c, V3 u, V3 v, double r, int n, Col k, V3 out, double r0 = 0) {       // a disc, or a ring from r0
    for (int i = 0; i < n; i++) {
        const double a0 = TAU * i / n, a1 = TAU * (i + 1) / n; const V3 p0 = u * m_cos(a0) + v * m_sin(a0), p1 = u * m_cos(a1) + v * m_sin(a1);
        if (r0 > 0) qf(mb, c + p0 * r0, c + p0 * r, c + p1 * r, c + p1 * r0, k, out); else tf(mb, c, c + p0 * r, c + p1 * r, k, out);
    }
}
// lettering drawn out to a given length (the road's wide roman capitals), centred at u
void text_wide(MB& mb, const Sheet& S, const char* s, double u, double v, double h, double length, Col c, double weight = 0.17) {
    const double g = h / 6, th = h * weight, k = length / m_max(text_width(s, h, 1.5), 1e-6); double pen = -length / 2, w;
    for (const char* p = s; *p; p++) {
        const char* gl = glyph(*p, w); bool have = false; double pu = 0, pv = 0;
        for (; *gl; gl += (*gl == ' ' ? 1 : 2)) {
            if (*gl == ' ') { have = false; continue; }
            const double gu = pen + (gl[0] - 'a') / 2.0 * g * k, gv = (gl[1] - 'a') / 2.0 * g;
            if (have) stroke(mb, S, u + pu, v + pv, u + gu, v + gv, th, c);
            pu = gu; pv = gv; have = true;
        }
        pen += (w + 1.5) * g * k;
    }
}
// The ball and bar in its colours, as a locomotive carried it: a white ball in a red ring, the black bar across it climbing
// to the right; the words on it in the close and near forms (the freight cars' is the same emblem stencilled in one colour: herald).
void cnw_emblem(MB& mb, const Sheet& S, double u, double v, double r, int lod) {
    const Col white = col(WHITE), red = col(CN_RED), black = rgb(0.06, 0.06, 0.06); const int n = lod == FR_CLOSE ? 20 : 12; const double rot = 0.21, cr = m_cos(rot), sr = m_sin(rot);
    auto P = [&](double pu, double pv, double lift) { return S.at(u + pu, v + pv) + S.n * lift; };
    for (int i = 0; i < n; i++) {
        const double a0 = TAU * i / n, a1 = TAU * (i + 1) / n, c0 = m_cos(a0), s0 = m_sin(a0), c1 = m_cos(a1), s1 = m_sin(a1);
        tf(mb, P(0, 0, 0), P(r * 0.84 * c0, r * 0.84 * s0, 0), P(r * 0.84 * c1, r * 0.84 * s1, 0), white, S.n);
        qf(mb, P(r * 0.80 * c0, r * 0.80 * s0, 0.003), P(r * c0, r * s0, 0.003), P(r * c1, r * s1, 0.003), P(r * 0.80 * c1, r * 0.80 * s1, 0.003), red, S.n);
    }
    auto B = [&](double a, double b) { return P((a * cr - b * sr) * r, (a * sr + b * cr) * r, 0.006); };
    qf(mb, B(-1.40, -0.23), B(1.40, -0.23), B(1.40, 0.23), B(-1.40, 0.23), black, S.n);
    if (lod > FR_NEAR) return;
    Sheet T = S; T.o = T.o + S.n * 0.009;
    text(mb, T, "NORTH WESTERN", u + r * 0.03, v - r * 0.13, r * 0.26, white, 0, rot, 0.17, 1.1);
    if (lod == FR_CLOSE) { text(mb, T, "CHICAGO AND", u - r * 0.10, v + r * 0.36, r * 0.15, black, 0, rot, 0.17, 1.0); text(mb, T, "SYSTEM", u + r * 0.13, v - r * 0.60, r * 0.16, black, 0, rot, 0.17, 1.2); }
}
// The Blomberg truck: a cast frame over two journal boxes, a coil spring on each, the bolster on a leaf spring hung from
// the frame by swing hangers, a brake cylinder at each corner.
void blomberg(MB& mb, double zc, int lod, Col fr, Col tread, Col face) {
    const double R = F_R, wb = F_WB;
    if (lod == FR_FAR) { box(mb, -1.06, 1.06, 0.12, 1.06, zc - 2.0, zc + 2.0, fr, NX | PX); return; }
    if (lod == FR_MID) {
        for (int sd = -1; sd <= 1; sd += 2) {
            zq(mb, sd, 1.05, zc - 1.85, zc + 1.85, 0.42, 1.06, fr);
            for (int ax = -1; ax <= 1; ax += 2) { const double z = zc + ax * wb / 2, h = R * 0.5, w = R * 0.866; const V3 o = {(double)sd, 0, 0}; auto P = [&](double dz, double dy) { return V3{sd * 0.86, R + dy, z + dz}; }; qf(mb, P(-w, -h), P(0, -R), P(w, -h), P(w, h), face, o); qf(mb, P(-w, -h), P(w, h), P(0, R), P(-w, h), face, o); }
        }
        return;
    }
    const bool close = lod == FR_CLOSE; const int n = close ? 16 : 10; const Col lite = scale(fr, 1.5);
    for (int sd = -1; sd <= 1; sd += 2) {
        const int out = sd > 0 ? PX : NX;
        for (int ax = -1; ax <= 1; ax += 2) {
            const double z = zc + ax * wb / 2, x0 = sd * 0.70, x1 = sd * 0.84; const u32 b = (u32)mb.v.n;
            for (int k = 0; k <= n; k++) { const double a = TAU * k / n; const V3 nr = {0, m_sin(a), m_cos(a)}; mb.vert(V3{x0, R + R * nr.y, z + R * nr.z}, nr, tread); mb.vert(V3{x1, R + R * nr.y, z + R * nr.z}, nr, tread); }
            for (int k = 0; k < n; k++) { mb.tri(b + 2 * k, b + 2 * k + 1, b + 2 * k + 3); mb.tri(b + 2 * k, b + 2 * k + 3, b + 2 * k + 2); }
            const V3 nr = {(double)sd, 0, 0}; const u32 cb = mb.vert(V3{x1 + sd * 0.03, R, z}, nr, face);
            for (int k = 0; k <= n; k++) { const double a = TAU * k / n; mb.vert(V3{x1, R + R * 0.985 * m_sin(a), z + R * 0.985 * m_cos(a)}, nr, face); }
            for (int k = 0; k < n; k++) mb.tri(cb, cb + 1 + k, cb + 2 + k);
            box(mb, sd * 0.93, sd * 1.13, 0.36, 0.66, z - 0.17, z + 0.17, fr, out | NZ | PZ | PY | NY);                              // the journal box
            if (close) box(mb, sd * 1.13, sd * 1.15, 0.40, 0.62, z - 0.12, z + 0.12, lite, out | NZ | PZ | PY);
            box(mb, sd * 0.96, sd * 1.09, 0.66, 0.90, z - 0.11, z + 0.11, lite, out | NZ | PZ);                                      // its coil spring
            if (close) for (int j = 0; j < 4; j++) zq(mb, sd, 1.092, z - 0.11, z + 0.11, 0.69 + j * 0.055, 0.705 + j * 0.055, scale(fr, 0.6));
            bar(mb, sd, 0.94, 1.08, z + ax * 0.30, 0.42, z + ax * 0.30, 0.92, 0.07, fr);                                              // the pedestal's outer leg
            tube_z(mb, sd * 1.06, 1.16, 0.085, z + ax * 0.34 - 0.20, z + ax * 0.34 + 0.20, close ? 8 : 6, fr);                       // a brake cylinder
        }
        bar(mb, sd, 0.94, 1.09, zc - 1.78, 0.98, zc + 1.78, 0.98, 0.15, fr);                                                          // the frame's top member
        for (int k = -1; k <= 1; k += 2) bar(mb, sd, 0.98, 1.11, zc + k * 0.58, 0.94, zc + k * 0.44, 0.27, 0.085, fr);                // the swing hangers
        box(mb, sd * 0.97, sd * 1.12, 0.21, 0.29, zc - 0.56, zc + 0.56, fr, out | NZ | PZ | PY | NY);                                // the spring plank
        box(mb, sd * 0.98, sd * 1.11, 0.29, 0.50, zc - 0.40, zc + 0.40, lite, out | NZ | PZ | PY);                                   // the leaf spring
        if (close) for (int j = 0; j < 4; j++) zq(mb, sd, 1.113, zc - 0.40 + j * 0.03, zc + 0.40 - j * 0.03, 0.315 + j * 0.045, 0.325 + j * 0.045, scale(fr, 0.6));
        box(mb, sd * 0.90, sd * 1.10, 0.50, 0.76, zc - 0.24, zc + 0.24, scale(fr, 0.9), out | NZ | PZ | PY);                          // the bolster's end
    }
    box(mb, -0.92, 0.92, 0.50, 0.78, zc - 0.24, zc + 0.24, scale(fr, 0.85), NZ | PZ | NY);
    for (int ax = -1; ax <= 1; ax += 2) box(mb, -0.62, 0.62, 0.20, 0.82, zc + ax * 0.62 - 0.40, zc + ax * 0.62 + 0.40, scale(fr, 0.8), NZ | PZ | NY | NX | PX);     // the motors
    if (close) for (int ax = -1; ax <= 1; ax += 2) box(mb, -0.70, 0.70, R - 0.08, R + 0.08, zc + ax * wb / 2 - 0.08, zc + ax * wb / 2 + 0.08, scale(face, 0.9), NZ | PZ | NY | PY);
}
// The nose: sections across it from the cab's front to the tip. Each is upright from the sill to its belt and above that
// a rounded corner over to the middle (the squarer the nearer the cab).
const int NOSE_N = 9;
const double NOSE_Z[NOSE_N] = {-5.95, -6.30, -6.60, -6.85, -7.05, -7.20, -7.31, -7.38, -7.42};
const double NOSE_W[NOSE_N] = {1.50, 1.50, 1.47, 1.38, 1.23, 1.02, 0.75, 0.45, 0.04};
const double NOSE_H[NOSE_N] = {3.56, 3.52, 3.47, 3.40, 3.30, 3.17, 3.00, 2.82, 2.62};
const double NOSE_B[NOSE_N] = {2.90, 2.75, 2.60, 2.45, 2.30, 2.15, 2.05, 2.00, 2.00};
const double NOSE_E[NOSE_N] = {8.0, 6.0, 5.0, 4.2, 3.6, 3.2, 3.0, 3.0, 3.0};
// the point of section k at angle phi up its corner (0 at the belt, a quarter turn at the middle), on side sd
inline V3 nose_arc(int k, double phi, int sd) {
    const double e = 2 / NOSE_E[k], c = m_pow(m_max(m_cos(phi), 0.0), e), s = m_pow(m_max(m_sin(phi), 0.0), e);
    return V3{sd * NOSE_W[k] * c, NOSE_B[k] + (NOSE_H[k] - NOSE_B[k]) * s, NOSE_Z[k]};
}
// the angle at which section k comes up to the height y (a quarter turn where it never does)
inline double nose_phi(int k, double y) {
    if (y <= NOSE_B[k]) return 0; if (y >= NOSE_H[k]) return PI / 2;
    double a = 0, b = PI / 2;
    for (int i = 0; i < 24; i++) { const double m = (a + b) / 2; if (nose_arc(k, m, 1).y < y) a = m; else b = m; }
    return (a + b) / 2;
}
// how far forward the nose's skin is at height y on the middle line, and how wide the nose is there at a given z (for what is set on it)
double nose_front(double y) {
    for (int k = NOSE_N - 1; k > 0; k--) if (NOSE_H[k - 1] >= y) { const double u = m_clamp((y - NOSE_H[k]) / m_max(NOSE_H[k - 1] - NOSE_H[k], 1e-6), 0, 1); return NOSE_Z[k] + (NOSE_Z[k - 1] - NOSE_Z[k]) * u; }
    return NOSE_Z[0];
}
// how wide section k is at the height y, and how far forward the skin is at (x, y)
double nose_width(int k, double y) { return y <= NOSE_B[k] ? NOSE_W[k] : y >= NOSE_H[k] ? 0 : m_abs(nose_arc(k, nose_phi(k, y), 1).x); }
double nose_skin(double x, double y) {
    x = m_abs(x);
    for (int k = 0; k + 1 < NOSE_N; k++) { const double a = nose_width(k, y), b = nose_width(k + 1, y); if (x <= a && x >= b) return NOSE_Z[k] + (NOSE_Z[k + 1] - NOSE_Z[k]) * (a - b > 1e-6 ? (a - x) / (a - b) : 0); }
    return NOSE_Z[0];
}
void f7_nose(MB& mb, int lod, Col yel, Col grn) {
    const bool near = lod <= FR_NEAR; const int step = near ? 1 : 2, NA = near ? 5 : 3, NG = near ? 6 : 3;       // sections taken; points up the yellow corner; points over half the green top
    // the yellow below the band's top edge: each side's sill, belt and corner up to that height
    for (int sd = -1; sd <= 1; sd += 2) {
        const int v0 = mb.v.n, i0 = mb.io.n; int rows = 0; const int per = NA + 2;
        for (int k = 0; k < NOSE_N; k += step, rows++) {
            const double top = nose_phi(k, F_BAND);
            mb.vert(V3{sd * NOSE_W[k], F_SILL, NOSE_Z[k]}, V3{(double)sd, 0, 0}, yel);
            for (int j = 0; j <= NA; j++) mb.vert(nose_arc(k, top * j / NA, sd), V3{(double)sd, 0, 0}, yel);
        }
        for (int r = 0; r + 1 < rows; r++) for (int j = 0; j + 1 < per; j++) {
            const u32 a = (u32)(v0 + r * per + j), b = a + 1, c = a + per, d = c + 1;
            if (sd > 0) { mb.tri(a, c, d); mb.tri(a, d, b); } else { mb.tri(a, d, c); mb.tri(a, b, d); }
        }
        mb.smooth(v0, i0);
    }
    // the green above it, over the top from one side to the other
    {
        const int v0 = mb.v.n, i0 = mb.io.n; int rows = 0; const int per = 2 * NG + 1;
        for (int k = 0; k < NOSE_N; k += step, rows++) {
            const double from = nose_phi(k, F_BAND);
            for (int j = -NG; j <= NG; j++) { const int sd = j < 0 ? -1 : 1; const double u = 1 - (double)(j < 0 ? -j : j) / NG; mb.vert(nose_arc(k, from + (PI / 2 - from) * u, sd), V3{0, 1, 0}, grn); }
        }
        for (int r = 0; r + 1 < rows; r++) for (int j = 0; j + 1 < per; j++) {
            const u32 a = (u32)(v0 + r * per + j), b = a + 1, c = a + per, d = c + 1;
            mb.tri(a, d, c); mb.tri(a, b, d);
        }
        mb.smooth(v0, i0);
    }
}
void fan36(MB& mb, double z, double y, int lod, Col body) {
    if (lod >= FR_MID) return;
    const int n = lod == FR_CLOSE ? 16 : 10;
    tube_y(mb, 0, z, 0.50, y - 0.06, y + 0.12, n, body, false);
    disc(mb, V3{0, y + 0.12, z}, V3{1, 0, 0}, V3{0, 0, -1}, 0.50, n, scale(body, 1.5), V3{0, 1, 0}, 0.43);
    disc(mb, V3{0, y + 0.105, z}, V3{1, 0, 0}, V3{0, 0, -1}, 0.43, n, rgb(0.20, 0.20, 0.20), V3{0, 1, 0});
    if (lod == FR_CLOSE) {
        disc(mb, V3{0, y + 0.115, z}, V3{1, 0, 0}, V3{0, 0, -1}, 0.11, 8, scale(body, 1.3), V3{0, 1, 0});
        for (int k = 0; k < 4; k++) { const double a = PI * k / 4, cx = m_cos(a), cz = m_sin(a), t = 0.012; qf(mb, V3{-0.43 * cx + t * cz, y + 0.118, z - 0.43 * cz - t * cx}, V3{0.43 * cx + t * cz, y + 0.118, z + 0.43 * cz - t * cx}, V3{0.43 * cx - t * cz, y + 0.118, z + 0.43 * cz + t * cx}, V3{-0.43 * cx - t * cz, y + 0.118, z - 0.43 * cz + t * cx}, scale(body, 1.5), V3{0, 1, 0}); }
        disc(mb, V3{0, y + 0.116, z}, V3{1, 0, 0}, V3{0, 0, -1}, 0.30, n, scale(body, 1.5), V3{0, 1, 0}, 0.285);
    }
}
// an end without a cab: the black end sheet under the roof's arch, its door, and the diaphragm round it
void f7_end(MB& mb, int e, double hb, int lod, Col black) {
    const bool close = lod == FR_CLOSE, near = lod <= FR_NEAR; const V3 o = {0, 0, (double)e}; const int n = near ? 8 : 4;
    eq(mb, e, hb, -F_W, F_W, F_SILL, F_EAVE, black);
    for (int k = 0; k < n; k++) { const double xa = -F_W + 2 * F_W * k / n, xb = -F_W + 2 * F_W * (k + 1) / n; qf(mb, V3{xa, F_EAVE, e * hb}, V3{xb, F_EAVE, e * hb}, V3{xb, f_roof(xb), e * hb}, V3{xa, f_roof(xa), e * hb}, black, o); }
    if (!near) return;
    const Col dk = rgb(0.13, 0.13, 0.13), door = rgb(0.16, 0.16, 0.155);
    for (int sd = -1; sd <= 1; sd += 2) box(mb, sd * 0.46, sd * 0.60, F_SILL + 0.10, 3.72, e * hb, e * (hb + 0.22), dk, AROUND);              // the diaphragm's posts and head
    box(mb, -0.60, 0.60, 3.60, 3.74, e * hb, e * (hb + 0.22), dk, AROUND | NY | PY);
    box(mb, -0.62, 0.62, F_SILL - 0.02, F_SILL + 0.10, e * hb, e * (hb + 0.26), dk, AROUND | PY | NY);                                       // the walk plate
    eq(mb, e, hb + 0.012, -0.36, 0.36, F_SILL + 0.12, 3.52, door);
    if (close) { eq(mb, e, hb + 0.016, -0.17, 0.17, 2.95, 3.32, rgb(0.10, 0.12, 0.14)); box(mb, e * 0.24, e * 0.29, 2.45, 2.55, e * hb, e * (hb + 0.05), dk, ALLF); }
    if (close) for (int sd = -1; sd <= 1; sd += 2) for (int k = 0; k < 6; k++) grab_e(mb, e, hb, sd * 1.05 - 0.20, sd * 1.05 + 0.20, F_SILL + 0.35 + k * 0.38, dk);      // the rungs up the end
}
void f7(MB& mb, bool cab, int livery, int lod) {
    const bool close = lod == FR_CLOSE, near = lod <= FR_NEAR;
    const Col yel = col(CN_YEL), grn = col(CN_GRN), black = col(CN_BLK), steel = col(CN_STEEL), under = col(UNDER), iron = rgb(0.12, 0.12, 0.12);
    const Col tread = rgb(0.46, 0.45, 0.44), wface = rgb(0.17, 0.15, 0.14), rust = rgb(0.21, 0.165, 0.14), pane = rgb(0.085, 0.105, 0.125), clear = rgb(0.55, 0.62, 0.62, 0.30);
    const double hb = cab ? FA_HB : FB_HB, pull = cab ? FA_PULL : FB_PULL, W = F_W;
    const double z0 = cab ? F_CAB0 : -hb;                  // where the body's plain sides begin
    const double zr = cab ? -5.20 : -hb;                   // where its arched roof begins
    const double zp = cab ? F_CAB1 : -hb;                  // where the black lower panel begins
    char number[12]; { const char* st = F7_SETS[(cab ? livery / 2 : livery) % 6]; int k = 0; while (st[k]) { number[k] = st[k]; k++; } number[k++] = '-'; number[k++] = cab ? (livery & 1 ? 'C' : 'A') : 'B'; number[k] = 0; }
    if (lod == FR_FAR) {
        for (int sd = -1; sd <= 1; sd += 2) { zq(mb, sd, W, zp, hb, F_SILL, F_LOW, black); zq(mb, sd, W, z0, hb, F_LOW, F_BAND, yel); zq(mb, sd, W, z0, hb, F_BAND, F_EAVE, mixc(grn, steel, cab ? 0.55 : 0.7)); if (cab) zq(mb, sd, W, z0, zp, F_SILL, F_LOW, yel); }
        box(mb, -W * 0.8, W * 0.8, F_EAVE, F_CROWN - 0.05, cab ? -5.4 : -hb, hb, black, PY | NX | PX);
        eq(mb, 1, hb, -W, W, F_SILL, F_EAVE, black);
        if (cab) { box(mb, -W * 0.92, W * 0.92, F_SILL, 3.25, -7.25, z0, yel, NX | PX | NZ); box(mb, -W * 0.92, W * 0.92, 3.25, 3.50, -7.05, z0, grn, PY | NZ); box(mb, -W * 0.9, W * 0.9, 3.50, F_CROWN - 0.2, -5.85, -5.3, grn, NZ | NX | PX); }
        else eq(mb, -1, hb, -W, W, F_SILL, F_EAVE, black);
        for (int e = -1; e <= 1; e += 2) blomberg(mb, e * F_TC / 2, FR_FAR, under, under, under);
        return;
    }
    // ---- the sides: black below (behind the cab), the yellow band and its portholes, the grilles above
    const double gz0 = cab ? -3.74 : -hb + 0.30, gz1 = hb - 0.42;                       // the grilles' length
    const double ph[3] = {cab ? -2.59 : -2.75, cab ? 3.79 : 0.52, 3.75}; const int nph = cab ? 2 : 3;
    const double lv[4] = {-1.14, 0.50, 1.70, 2.38};                                    // the louvres between an A unit's portholes
    const double dz0 = 4.64, dz1 = 5.27;                                               // the engine room's side door, at the rear
    for (int sd = -1; sd <= 1; sd += 2) {
        zq(mb, sd, W, zp, hb, F_SILL, F_LOW, black);
        zq(mb, sd, W, cab ? F_CAB1 : -hb, hb, F_LOW, F_BAND, yel);
        zq(mb, sd, W, cab ? F_CAB1 : -hb, hb, F_BAND, F_EAVE, grn);
        // the grilles: bright bars over the dark behind them
        if (near) {
            zq(mb, sd, W + 0.010, gz0, gz1, F_BAND + 0.06, F_EAVE - 0.06, rgb(0.10, 0.11, 0.11));
            const int nb = close ? 11 : 5; const double pitch = (F_EAVE - F_BAND - 0.12) / nb;
            for (int k = 0; k < nb; k++) zq(mb, sd, W + 0.022, gz0, gz1, F_BAND + 0.06 + pitch * (k + 0.18), F_BAND + 0.06 + pitch * (k + 0.82), scale(steel, 0.92 + 0.08 * (k & 1)));
            const int nm = (int)((gz1 - gz0) / 1.22);
            for (int k = 0; k <= nm; k++) { const double z = gz0 + (gz1 - gz0) * k / nm; zq(mb, sd, W + 0.028, z - 0.022, z + 0.022, F_BAND + 0.04, F_EAVE - 0.04, steel); }
            zq(mb, sd, W + 0.028, gz0, gz1, F_BAND + 0.035, F_BAND + 0.075, steel); zq(mb, sd, W + 0.028, gz0, gz1, F_EAVE - 0.075, F_EAVE - 0.035, steel);
        } else zq(mb, sd, W + 0.010, gz0, gz1, F_BAND + 0.05, F_EAVE - 0.05, mixc(steel, rgb(0.10, 0.11, 0.11), 0.38));
        zq(mb, sd, W + 0.014, cab ? -5.50 : -hb, hb, F_EAVE - 0.012, F_EAVE + 0.03, yel);                                               // the fine line along the eaves
        // the portholes, in their bright rings
        for (int k = 0; k < nph; k++) {
            const V3 c = {sd * (W + 0.012), 2.79, ph[k]}, u = {0, 0, 1}, v = {0, 1, 0}, o = {(double)sd, 0, 0};
            if (near) { disc(mb, c, u, v, 0.27, close ? 16 : 10, pane, o); disc(mb, c + o * 0.006, u, v, 0.315, close ? 16 : 10, steel, o, 0.255); }
            else zq(mb, sd, W + 0.012, ph[k] - 0.24, ph[k] + 0.24, 2.55, 3.03, pane);
        }
        if (near) {
            if (cab) for (double z : lv) {                                             // louvres
                zq(mb, sd, W + 0.008, z - 0.22, z + 0.22, 2.53, 3.05, scale(yel, 0.86));
                if (close) for (int j = 0; j < 6; j++) zq(mb, sd, W + 0.014, z - 0.20, z + 0.20, 2.565 + j * 0.082, 2.59 + j * 0.082, scale(yel, 0.45));
            }
            // the door at the rear (both ends of a B unit), its sill plate, its handle; the panels' seams
            for (int e = cab ? 1 : -1; e <= 1; e += 2) {
                const double a = e * dz0, b = e * dz1, lo = m_min(a, b), hi = m_max(a, b);
                for (int q = 0; q < 2; q++) zq(mb, sd, W + 0.008, (q ? hi : lo) - 0.012, (q ? hi : lo) + 0.012, F_SILL + 0.02, F_BAND - 0.03, scale(black, 1.9));
                zq(mb, sd, W + 0.008, lo, hi, F_BAND - 0.045, F_BAND - 0.02, scale(yel, 0.5)); zq(mb, sd, W + 0.010, lo + 0.03, hi - 0.03, F_SILL + 0.03, F_SILL + 0.22, rgb(0.36, 0.36, 0.35));
                if (close) { box(mb, sd * W, sd * (W + 0.045), 2.28, 2.33, (e > 0 ? lo : hi) + e * 0.08 - 0.05, (e > 0 ? lo : hi) + e * 0.08 + 0.05, iron, ALLF); for (int q = 0; q < 2; q++) box(mb, sd * (W + 0.04), sd * (W + 0.065), 1.62, 3.05, (q ? hi + 0.10 : lo - 0.10) - 0.012, (q ? hi + 0.10 : lo - 0.10) + 0.012, iron, AROUND); }
                if (close) step_s(mb, sd, W + 0.01, -sd * (lo + hi) / 2, F_SILL - 0.02, iron);
            }
            if (close) for (double z = zp + 2.26; z < dz0 - 1.0; z += 2.30) zq(mb, sd, W + 0.006, z - 0.014, z + 0.014, F_SILL + 0.02, F_LOW - 0.02, scale(black, 1.9));
            zq(mb, sd, W + 0.012, zp, hb, F_SILL, F_SILL + 0.05, scale(black, 1.6));
        }
    }
    // ---- the roof, its fans and stacks
    arch(mb, f_roof, W, zr, hb, near ? 10 : 4, black, 0);
    if (near) {
        const double fz[4] = {0.11, 1.32, 2.38, 3.54};
        for (double z : fz) fan36(mb, z, F_CROWN, lod, black);
        for (int k = 0; k < 2; k++) { const double z = k ? 2.95 : 0.72; box(mb, -0.17, 0.17, F_CROWN - 0.04, F_CROWN + 0.13, z - 0.055, z + 0.055, scale(black, 1.3), AROUND); box(mb, -0.14, 0.14, F_CROWN + 0.125, F_CROWN + 0.13, z - 0.03, z + 0.03, rgb(0.02, 0.02, 0.02), PY); }      // the two exhaust stacks
        if (close) {                                                                   // the hatches' edges, and the lifting lugs
            for (int k = 0; k < 3; k++) { const double z = k == 0 ? -3.0 : k == 1 ? -0.55 : 4.25; for (int sd = -1; sd <= 1; sd += 2) qf(mb, V3{sd * 0.05, f_roof(0.05) + 0.008, z - 0.012}, V3{sd * 1.2, f_roof(1.2) + 0.008, z - 0.012}, V3{sd * 1.2, f_roof(1.2) + 0.008, z + 0.012}, V3{sd * 0.05, f_roof(0.05) + 0.008, z + 0.012}, scale(black, 1.8), V3{0, 1, 0}); }
            for (int sd = -1; sd <= 1; sd += 2) for (int e = -1; e <= 1; e += 2) box(mb, sd * 1.02, sd * 1.06, f_roof(1.04) - 0.02, f_roof(1.04) + 0.09, e * 5.6 - 0.07 + (cab && e < 0 ? 1.2 : 0), e * 5.6 + 0.07 + (cab && e < 0 ? 1.2 : 0), scale(black, 1.4), AROUND | PY);
        }
    } else box(mb, -0.50, 0.50, F_CROWN - 0.04, F_CROWN + 0.12, -0.40, 4.05, black, AROUND | PY);
    f7_end(mb, 1, hb, lod, black);
    if (!cab) f7_end(mb, -1, hb, lod, black);
    // ---- the cab and the nose
    if (cab) {
        const Win cw[2] = {{-5.44, -4.62, 3.27, 3.74}, {-4.42, -3.98, 3.22, 3.74}};      // the side window and the door's, along the unit
        const V3 Tc = {0, 4.20, -5.56};
        for (int sd = -1; sd <= 1; sd += 2) {
            const V3 o = {(double)sd, 0, 0};
            zq(mb, sd, W, F_CAB0, F_CAB1, F_SILL, F_BAND, yel);
            // the green round the windows: the upright part, and the piece ahead of it under the windscreen's post
            if (near) pierced(mb, 0, sd, W, 0, sd > 0 ? -F_CAB1 : -5.50, sd > 0 ? 5.50 : F_CAB1, F_BAND, F_EAVE, cw, 2, grn, false, sd > 0);
            else { zq(mb, sd, W, -5.50, F_CAB1, F_BAND, F_EAVE, grn); for (const Win& q : cw) zq(mb, sd, W + 0.01, q.u0, q.u1, q.y0, q.y1, pane); }
            if (near) for (const Win& q : cw) {          // the glass, and the sash round it
                const V3 a = {sd * (W - 0.02), q.y0, q.u0}, b = {sd * (W - 0.02), q.y0, q.u1}, c2 = {sd * (W - 0.02), q.y1, q.u1}, d = {sd * (W - 0.02), q.y1, q.u0};
                if (sd > 0) mb.quad(b, a, d, c2, clear, true); else mb.quad(a, b, c2, d, clear, true);
                if (close) { const double t = 0.03; zq(mb, sd, W + 0.008, q.u0 - t, q.u1 + t, q.y0 - t, q.y0, steel); zq(mb, sd, W + 0.008, q.u0 - t, q.u1 + t, q.y1, q.y1 + t, steel); zq(mb, sd, W + 0.008, q.u0 - t, q.u0, q.y0, q.y1, steel); zq(mb, sd, W + 0.008, q.u1, q.u1 + t, q.y0, q.y1, steel); }
            }
            if (close) zq(mb, sd, W + 0.008, -5.035, -5.015, 3.27, 3.74, steel);                                                      // the side window's two sashes
            qf(mb, V3{sd * W, F_BAND, F_CAB0}, V3{sd * W, F_BAND, -5.50}, V3{sd * W, F_EAVE, -5.50}, V3{sd * W, 3.30, F_CAB0}, grn, o);
            // the door: its edges, the steps let into the side below it, the grab irons
            if (near) {
                for (int q = 0; q < 2; q++) zq(mb, sd, W + 0.008, (q ? -3.90 : -4.50) - 0.012, (q ? -3.90 : -4.50) + 0.012, F_FLOOR, F_EAVE - 0.06, scale(q ? yel : yel, 0.5));
                zq(mb, sd, W + 0.008, -4.50, -3.90, F_FLOOR - 0.012, F_FLOOR + 0.012, scale(yel, 0.5));
                for (int k = 0; k < 2; k++) zq(mb, sd, W + 0.008, -4.44, -3.96, 1.56 + k * 0.38, 1.80 + k * 0.38, rgb(0.33, 0.32, 0.30));
                if (close) { for (int q = 0; q < 2; q++) box(mb, sd * (W + 0.045), sd * (W + 0.07), 1.50, 3.66, (q ? -3.80 : -4.60) - 0.013, (q ? -3.80 : -4.60) + 0.013, iron, AROUND); step_s(mb, sd, W + 0.01, sd * 4.20, F_SILL - 0.02, iron); box(mb, sd * W, sd * (W + 0.05), 2.86, 2.91, -4.02, -3.94, iron, ALLF); }
            }
            // the windscreen's glass, the post at its outer edge and the brow over it
            const V3 Bi = {sd * 0.05, 3.57, F_CAB0}, Bo = {sd * 1.27, 3.535, F_CAB0}, To = {sd * 1.30, 4.02, -5.36}, Ti = {sd * 0.05, 4.19, -5.555}, S0 = {sd * W, 3.30, F_CAB0}, S1 = {sd * W, F_EAVE, -5.50};
            const V3 fw = {sd * 0.25, 0.5, -1};
            if (near) { if (dot(cross(Bo - Bi, Ti - Bi), fw) >= 0) mb.quad(Bi, Bo, To, Ti, clear, true); else mb.quad(Ti, To, Bo, Bi, clear, true); }
            else qf(mb, Bi, Bo, To, Ti, pane, fw);
            qf(mb, Bo, S0, S1, To, grn, V3{sd * 1.0, 0.3, -0.6});
            tf(mb, Bo, V3{sd * 1.40, 3.49, F_CAB0}, S0, grn, V3{0, 0, -1});
            if (close) { const V3 up = {0, 0.03, 0.018}; qf(mb, Bi, Bo, Bo + up, Bi + up, steel, fw); qf(mb, Ti - up, To - up, To, Ti, steel, fw); const V3 in = {sd * -0.03, 0, 0}; qf(mb, Bo + in, Bo, To, To + in, steel, fw); }
            const double xs[8] = {0, 0.30, 0.60, 0.90, 1.12, 1.30, 1.42, 1.50};
            auto F = [&](double x) { return x <= 1.30 ? V3{sd * x, Tc.y + (To.y - Tc.y) * x / 1.30, Tc.z + (To.z - Tc.z) * x / 1.30} : V3{sd * x, To.y + (S1.y - To.y) * (x - 1.30) / 0.20, To.z + (S1.z - To.z) * (x - 1.30) / 0.20}; };
            for (int k = 0; k + 1 < 8; k++) {
                const V3 r0 = {sd * xs[k], f_roof(xs[k]), zr}, r1 = {sd * xs[k + 1], f_roof(xs[k + 1]), zr};
                qf(mb, F(xs[k]), F(xs[k + 1]), r1, r0, grn, V3{sd * 0.2, 1, -0.8});
                if (near) qf(mb, r0 + V3{0, 0.008, -0.03}, r1 + V3{0, 0.008, -0.03}, r1 + V3{0, 0.008, 0.02}, r0 + V3{0, 0.008, 0.02}, yel, V3{0, 1, 0});     // the fine line over the cab's front
            }
        }
        qf(mb, V3{-0.05, 3.57, F_CAB0 - 0.004}, V3{0.05, 3.57, F_CAB0 - 0.004}, V3{0.05, 4.19, -5.56}, V3{-0.05, 4.19, -5.56}, grn, V3{0, 0.5, -1});      // the post between the two panes
        f7_nose(mb, lod, yel, grn);
        // the pilot, sloping forward from under the nose; the step plate round the nose's foot
        {
            const int v0 = mb.v.n, i0 = mb.io.n; int rows = 0;
            for (int j = -(NOSE_N - 2); j <= NOSE_N - 2; j++, rows++) {
                const int k = NOSE_N - 1 - (j < 0 ? -j : j), sd = j < 0 ? -1 : 1; const double x = sd * NOSE_W[k], z = NOSE_Z[k], f = 1 - (double)(j < 0 ? -j : j) / (NOSE_N - 2);
                mb.vert(V3{x, F_SILL + 0.02, z - 0.03}, V3{0, 0, -1}, black); mb.vert(V3{x * 0.97, 0.26, z - 0.03 - 0.26 * f}, V3{0, 0, -1}, black);
            }
            for (int r = 0; r + 1 < rows; r++) { const u32 a = (u32)(v0 + 2 * r); mb.tri(a, a + 2, a + 3); mb.tri(a, a + 3, a + 1); }
            mb.smooth(v0, i0);
        }
        if (near) {
            box(mb, -0.30, 0.30, CPL - 0.24, CPL + 0.24, -7.74, -7.50, rgb(0.03, 0.03, 0.03), NZ);                                    // the coupler's pocket
            // the headlight in the door, the signal light over it, the number boards
            const Col lens = rgb(1.0, 0.95, 0.80, 0);
            tube_z(mb, 0, 2.52, 0.185, -7.50, -7.36, close ? 14 : 10, steel, 0); disc(mb, V3{0, 2.52, -7.50}, V3{-1, 0, 0}, V3{0, 1, 0}, 0.185, close ? 14 : 10, steel, V3{0, 0, -1}, 0.15); disc(mb, V3{0, 2.52, -7.49}, V3{-1, 0, 0}, V3{0, 1, 0}, 0.15, close ? 14 : 10, lens, V3{0, 0, -1});
            // the "wings" of the scheme: a grey stripe edged in red, out from the headlight either way and drooping a little, laid on the skin
            for (int sd = -1; sd <= 1; sd += 2) {
                const int nw = close ? 8 : 5; const Col grey = rgb(0.56, 0.57, 0.57), red = col(CN_RED);
                auto at = [&](double x, double y, double lift) { const double z = nose_skin(x, y); return V3{sd * (x + lift * 0.6), y, z - lift}; };
                for (int k = 0; k < nw; k++) {
                    const double x0 = 0.20 + (1.20 - 0.20) * k / nw, x1 = 0.20 + (1.20 - 0.20) * (k + 1) / nw;
                    auto mid = [](double x) { return 2.52 - 0.11 * (x / 1.2) * (x / 1.2); };
                    auto hh = [](double x) { return 0.035 + 0.085 * m_sqrt(m_max(1 - (x / 1.22) * (x / 1.22), 0.0)); };
                    const V3 o = {sd * 0.5, 0, -1};
                    qf(mb, at(x0, mid(x0) - hh(x0), 0.014), at(x1, mid(x1) - hh(x1), 0.014), at(x1, mid(x1) + hh(x1), 0.014), at(x0, mid(x0) + hh(x0), 0.014), red, o);
                    qf(mb, at(x0, mid(x0) - hh(x0) + 0.028, 0.020), at(x1, mid(x1) - hh(x1) + 0.028, 0.020), at(x1, mid(x1) + hh(x1) - 0.028, 0.020), at(x0, mid(x0) + hh(x0) - 0.028, 0.020), grey, o);
                }
            }
            cnw_emblem(mb, end_sheet(-1, 7.432, 0, 1.98), 0, 0, 0.30, lod);
            const double mz = nose_front(3.30);
            tube_z(mb, 0, 3.30, 0.20, mz - 0.14, mz + 0.30, close ? 14 : 10, grn, 0); disc(mb, V3{0, 3.30, mz - 0.14}, V3{-1, 0, 0}, V3{0, 1, 0}, 0.20, close ? 14 : 10, steel, V3{0, 0, -1}, 0.16); disc(mb, V3{0, 3.30, mz - 0.13}, V3{-1, 0, 0}, V3{0, 1, 0}, 0.16, close ? 14 : 10, lens, V3{0, 0, -1});
            for (int sd = -1; sd <= 1; sd += 2) {
                // a number board: a box standing out of the nose's flank at 45 degrees, its figures lit after dark
                const V3 n = normalize(V3{sd * 1.0, 0, -1.0}), a = cross(V3{0, 1, 0}, n), c = V3{sd * 1.31, 2.92, -7.01}, up = {0, 0.125, 0}, half = a * 0.28, back = n * -0.32;
                qf(mb, c - half - up, c + half - up, c + half + up, c - half + up, rgb(0.03, 0.03, 0.03), n);
                qf(mb, c - half + up, c + half + up, c + half + up + back, c - half + up + back, grn, V3{0, 1, 0}); qf(mb, c - half - up, c + half - up, c + half - up + back, c - half - up + back, yel, V3{0, -1, 0});
                for (int q = -1; q <= 1; q += 2) qf(mb, c + half * (double)q - up, c + half * (double)q + up, c + half * (double)q + up + back, c + half * (double)q - up + back, yel, a * (double)q);
                Sheet S; S.o = c + n * 0.006; S.a = a; S.b = V3{0, 1, 0}; S.n = n;
                char figs[8]; int k = 0; while (number[k] && number[k] != '-') { figs[k] = number[k]; k++; } figs[k] = 0;
                text(mb, S, figs, 0, -0.075, 0.15, rgb(1.0, 0.97, 0.88, 0), 0, 0, 0.17, 1.2);
            }
            if (close) {
                // the door in the nose; the grab irons; the wipers; the two horns
                for (int sd = -1; sd <= 1; sd += 2) { const double x = sd * 0.34; for (int k = 0; k < 6; k++) { const double ya = 1.55 + k * 0.26, yb = ya + 0.26; qf(mb, V3{x - 0.008, ya, nose_front(ya) - 0.012 + m_abs(x) * 0.02}, V3{x + 0.008, ya, nose_front(ya) - 0.012 + m_abs(x) * 0.02}, V3{x + 0.008, yb, nose_front(yb) - 0.012 + m_abs(x) * 0.02}, V3{x - 0.008, yb, nose_front(yb) - 0.012 + m_abs(x) * 0.02}, scale(yel, 0.5), V3{0, 0, -1}); } }
                for (int sd = -1; sd <= 1; sd += 2) { box(mb, sd * 1.05, sd * 1.09, 3.20, 3.24, -6.75, -6.20, iron, AROUND | PY); box(mb, sd * 0.62, sd * 0.645, 4.00, 4.02, -5.60, -5.50, iron, ALLF); qf(mb, V3{sd * 0.62, 4.01, -5.53}, V3{sd * 0.64, 4.01, -5.53}, V3{sd * 0.50, 3.66, -5.90}, V3{sd * 0.48, 3.66, -5.90}, iron, V3{0, 0.5, -1}); }
                for (int sd = -1; sd <= 1; sd += 2) { tube_z(mb, sd * 0.42, f_roof(0.42) + 0.14, 0.045, -4.95, -4.55, 8, steel); tube_z(mb, sd * 0.42, f_roof(0.42) + 0.14, 0.085, -5.05, -4.95, 8, steel); box(mb, sd * 0.42 - 0.03, sd * 0.42 + 0.03, f_roof(0.42) - 0.02, f_roof(0.42) + 0.10, -4.70, -4.62, iron, AROUND); }
            }
            // what stands in the windows from outside when the inside is not drawn: nothing; the cab's floor is drawn with its inside
        }
        coupler(mb, -1, 7.46, pull, lod, rust);
    } else coupler(mb, -1, hb, pull, lod, rust);
    coupler(mb, 1, hb, pull, lod, rust);
    // ---- under the floor: the frame, the fuel tank and the boxes and air tanks ahead of it, the trucks
    box(mb, -W, W, F_SILL - 0.02, F_SILL, cab ? -7.0 : -hb, hb, under, NY);
    if (near) {
        box(mb, -1.30, 1.30, F_SILL - 0.18, F_SILL, cab ? -7.0 : -hb, hb, black, NX | PX | NY | PZ | NZ);
        box(mb, -1.22, 1.22, 0.42, F_SILL - 0.18, -0.55, 2.05, black, ALLF);
        box(mb, -1.24, 1.24, 0.62, F_SILL - 0.18, -1.96, -0.72, black, ALLF);
        for (int sd = -1; sd <= 1; sd += 2) {
            tube_z(mb, sd * 0.95, 0.62, 0.17, -1.90, -0.78, close ? 10 : 6, scale(black, 1.3));
            if (close) { zq(mb, sd, 1.225, 0.55, 0.70, 0.80, 0.98, rgb(0.55, 0.10, 0.08)); box(mb, sd * 1.22, sd * 1.27, 0.86, 0.96, 0.30, 0.42, rgb(0.5, 0.5, 0.5), ALLF); }      // the fuel filler and its gauge
        }
    } else box(mb, -1.2, 1.2, 0.45, F_SILL, -1.9, 2.05, black, NX | PX | NY);
    for (int e = -1; e <= 1; e += 2) blomberg(mb, e * F_TC / 2, lod, under, tread, wface);
    // ---- the lettering: the road's name along an A unit's lower panel and its number on the cab's side; the emblem on a B unit's panel
    // (in the mid form a pale band and a patch for them; in the far form nothing)
    for (int sd = -1; sd <= 1; sd += 2) {
        const Sheet S = side_sheet(sd, W + 0.010, 0, 0);
        if (cab) {
            if (near) { text_wide(mb, S, "CHICAGO AND NORTH WESTERN", -sd * 0.28, 1.84, 0.215, 7.9, yel); text(mb, S, number, -sd * -5.22, 2.58, 0.235, black, 0, 0, 0.21, 1.3); }
            else { qf(mb, S.at(-sd * 0.28 - 3.95, 1.87), S.at(-sd * 0.28 + 3.95, 1.87), S.at(-sd * 0.28 + 3.95, 2.03), S.at(-sd * 0.28 - 3.95, 2.03), mixc(black, yel, 0.42), S.n); smudge(mb, S, number, -sd * -5.22, 2.58, 0.235, yel, black); }
        } else if (near) cnw_emblem(mb, S, -sd * 0.60, 1.93, 0.40, lod);
        else qf(mb, S.at(-sd * 0.60 - 0.36, 1.57), S.at(-sd * 0.60 + 0.36, 1.57), S.at(-sd * 0.60 + 0.36, 2.29), S.at(-sd * 0.60 - 0.36, 2.29), rgb(0.62, 0.36, 0.33), S.n);
        if (close) text(mb, S, number, -sd * (hb - 0.75), F_SILL + 0.13, 0.075, yel, 0, 0, 0.16, 1.3);
    }
}
void f7_inside(MB& mb) {
    const Col lining = rgb(0.47, 0.53, 0.47), floorc = rgb(0.20, 0.19, 0.18), ceil = rgb(0.60, 0.64, 0.58), iron = rgb(0.11, 0.11, 0.12), grey = rgb(0.30, 0.31, 0.31), seat = rgb(0.20, 0.11, 0.08), lamp = rgb(1.0, 0.88, 0.62, 0);
    const Win cw[2] = {{-5.44, -4.62, 3.27, 3.74}, {-4.42, -3.98, 3.22, 3.74}}; const double W = F_W - 0.04, F = F_FLOOR, top = 3.98, zb = F_CAB1 + 0.02;
    qf(mb, V3{-W, F, F_CAB0}, V3{W, F, F_CAB0}, V3{W, F, zb}, V3{-W, F, zb}, floorc, V3{0, 1, 0});
    qf(mb, V3{-W, top, -5.20}, V3{W, top, -5.20}, V3{W, top, zb}, V3{-W, top, zb}, ceil, V3{0, -1, 0});
    for (int sd = -1; sd <= 1; sd += 2) {
        pierced(mb, 0, sd, W, 0, sd > 0 ? -zb : -5.50, sd > 0 ? 5.50 : zb, F, 3.80, cw, 2, lining, true, sd > 0);
        qf(mb, V3{sd * W, 3.80, -5.20}, V3{sd * W, 3.80, zb}, V3{sd * W, top, zb}, V3{sd * W, top, -5.20}, lining, V3{-(double)sd, 0, 0});
        qf(mb, V3{sd * W, F, F_CAB0}, V3{sd * W, F, -5.50}, V3{sd * W, 3.28, -5.50}, V3{sd * W, 3.28, F_CAB0}, lining, V3{-(double)sd, 0, 0});
    }
    qf(mb, V3{-W, F, zb}, V3{W, F, zb}, V3{W, top, zb}, V3{-W, top, zb}, scale(lining, 0.92), V3{0, 0, -1});                                // the engine room's bulkhead, its door
    qf(mb, V3{-0.33, F, zb - 0.01}, V3{0.33, F, zb - 0.01}, V3{0.33, F + 1.85, zb - 0.01}, V3{-0.33, F + 1.85, zb - 0.01}, scale(lining, 0.72), V3{0, 0, -1});
    qf(mb, V3{-W, F, F_CAB0 + 0.03}, V3{W, F, F_CAB0 + 0.03}, V3{W, 3.26, F_CAB0 + 0.03}, V3{-W, 3.26, F_CAB0 + 0.03}, scale(lining, 0.85), V3{0, 0, 1});      // under the windscreen
    box(mb, -1.24, 1.24, 3.14, 3.26, F_CAB0 + 0.03, F_CAB0 + 0.40, rgb(0.14, 0.15, 0.15), PY | PZ);                                               // the shelf of the nose behind the glass
    for (int sd = -1; sd <= 1; sd += 2) {                                                                                                    // the two seats
        box(mb, sd * 0.86 - 0.04, sd * 0.86 + 0.04, F, F + 0.55, -4.86, -4.78, grey, ALLF); box(mb, sd * 0.86 - 0.24, sd * 0.86 + 0.24, F + 0.55, F + 0.66, -5.06, -4.58, seat, ALLF);
        box(mb, sd * 0.86 - 0.24, sd * 0.86 + 0.24, F + 0.66, F + 1.22, -4.62, -4.54, seat, ALLF);
    }
    box(mb, 0.18, 0.58, F, F + 1.02, -5.46, -5.00, iron, ALLF); box(mb, 0.14, 0.62, F + 1.02, F + 1.08, -5.50, -4.96, grey, ALLF);          // the control stand, by the engineer's left hand
    box(mb, 0.36, 0.40, F + 1.08, F + 1.24, -5.14, -5.10, rgb(0.62, 0.50, 0.22), ALLF); box(mb, 0.24, 0.52, F + 1.20, F + 1.24, -5.14, -5.10, rgb(0.62, 0.50, 0.22), ALLF);
    box(mb, -0.07, 0.07, top - 0.16, top - 0.04, -4.75, -4.61, lamp, ALLF);
}
// ---------------------------------------------------------------------------------------------------------------------
// A Chicago & North Western way car (the road's name for a caboose). In 1950 they were wooden cars built in the
// road's own shops, painted red; steel cars were first ordered in 1955 (the C&NW Historical Society's answers to
// questions). Modelled on No. 10494, built by the road in 1915 and kept at the Illinois Railway Museum, whose sheet
// gives 38 ft 4 in long, 9 ft 3 in wide and 14 ft 6 in high, a wooden body, a cupola "offset towards one end", and
// whose photograph shows upright tongue-and-groove sheathing, two windows towards one end of the side and one near the
// cupola, the cupola hard against the other end with two sashes a side, an arched roof carried out over the end
// platforms, a door with a light in each end, and truss rods. ESTIMATED from that one photograph by the car's known
// length and height: the body 30 ft long on platforms of 3 ft, every window's place and size, the cupola 6 ft 8 in by
// 8 ft. ASSUMED: the other side as this one; the red, a black roof, white lettering (C.&N.W. over the number: the
// photograph is too weathered to show any); numbers near the museum car's; cast trucks (the museum's sheet has wooden
// beam trucks, and such a car of 1915 may have kept arch bars at home); marker lamps at the cupola end's corners, red
// to the rear; everything inside (stove, desk, long seats and lockers, the cupola's seats, two lamps).
const double WC_BH = 4.57, WC_HB = 5.47, WC_W = 1.38, WC_FLOOR = 1.17, WC_SILL = 1.04, WC_EAVE = 3.28, WC_RISE = 0.26, WC_TC = 7.3, WC_PULL = 5.84;
const double WC_CZ = 3.42, WC_CL = 1.02, WC_CW = 1.22, WC_CE = 4.24, WC_CR = 0.18;
const Win WC_SIDE[3] = {{-3.75, -3.19, 2.15, 2.95}, {-2.28, -1.72, 2.15, 2.95}, {1.55, 2.11, 2.15, 2.95}};      // along the car (the cupola end at +z)
const Win WC_END[1] = {{-0.20, 0.20, 2.32, 2.95}};
const Win WC_CUP_SIDE[2] = {{-0.86, -0.10, 3.74, 4.12}, {0.10, 0.86, 3.74, 4.12}}, WC_CUP_END[2] = {{-1.02, -0.14, 3.76, 4.12}, {0.14, 1.02, 3.76, 4.12}};
inline double wc_roof(double x) { const double k = x / (WC_W + 0.09); return WC_EAVE + WC_RISE * (1 - k * k); }
inline double wc_cup(double x) { const double k = x / (WC_CW + 0.10); return WC_CE + WC_CR * (1 - k * k); }
const C3 WC_RED = {0.55f, 0.125f, 0.09f}, WC_ROOF = {0.115f, 0.105f, 0.10f}, WC_LINING = {0.52f, 0.55f, 0.45f};
const char* const WC_NUMBERS[3] = {"10494", "10527", "10436"};
void way_car(MB& mb, int livery, int lod) {
    const bool close = lod == FR_CLOSE, near = lod <= FR_NEAR;
    const Col body = col(WC_RED), roof = col(WC_ROOF), under = col(UNDER), hard = rgb(0.12, 0.11, 0.10), sash = col(WC_RED, 0.70), ink = col(WHITE), plank = rgb(0.28, 0.25, 0.22);
    const Col glass = rgb(0.55, 0.62, 0.62, 0.30), tread = rgb(0.46, 0.45, 0.44), wface = rgb(0.21, 0.17, 0.145), rust = rgb(0.21, 0.165, 0.14), dark = rgb(0.12, 0.14, 0.15);
    const double bh = WC_BH, hb = WC_HB, W = WC_W, fl = WC_FLOOR;
    if (lod == FR_FAR) {
        box(mb, -W, W, WC_SILL, WC_EAVE, -bh, bh, body, AROUND); box(mb, -W, W, WC_EAVE, WC_EAVE + WC_RISE * 0.6, -hb, hb, roof, AROUND | PY);
        box(mb, -WC_CW, WC_CW, WC_EAVE, WC_CE + 0.1, WC_CZ - WC_CL, WC_CZ + WC_CL, body, AROUND | PY);
        for (int e = -1; e <= 1; e += 2) truck(mb, e * WC_TC / 2, FR_FAR, under, under, under);
        return;
    }
    // ---- the body and the cupola: boards upright, the windows
    for (int sd = -1; sd <= 1; sd += 2) {
        if (near) {
            pierced(mb, 0, sd, W, 0, -bh, bh, WC_SILL, WC_EAVE, WC_SIDE, 3, body, false, sd > 0);
            for (const Win& q : WC_SIDE) {       // the glass and the sash
                const V3 a = {sd * (W - 0.02), q.y0, q.u0}, b = {sd * (W - 0.02), q.y0, q.u1}, c = {sd * (W - 0.02), q.y1, q.u1}, d = {sd * (W - 0.02), q.y1, q.u0};
                if (sd > 0) mb.quad(b, a, d, c, glass, true); else mb.quad(a, b, c, d, glass, true);
                const double t = 0.045; zq(mb, sd, W + 0.010, q.u0 - t, q.u1 + t, q.y0 - t, q.y0, sash); zq(mb, sd, W + 0.010, q.u0 - t, q.u1 + t, q.y1, q.y1 + t, sash); zq(mb, sd, W + 0.010, q.u0 - t, q.u0, q.y0, q.y1, sash); zq(mb, sd, W + 0.010, q.u1, q.u1 + t, q.y0, q.y1, sash);
                if (close) qf(mb, V3{sd * (W - 0.015), (q.y0 + q.y1) / 2 - 0.014, q.u0}, V3{sd * (W - 0.015), (q.y0 + q.y1) / 2 - 0.014, q.u1}, V3{sd * (W - 0.015), (q.y0 + q.y1) / 2 + 0.014, q.u1}, V3{sd * (W - 0.015), (q.y0 + q.y1) / 2 + 0.014, q.u0}, sash, V3{(double)sd, 0, 0});
            }
            pierced(mb, 0, sd, WC_CW, -sd * WC_CZ, -WC_CL, WC_CL, WC_EAVE + 0.05, WC_CE, WC_CUP_SIDE, 2, body, false); panes(mb, 0, sd, WC_CW, -sd * WC_CZ, WC_CUP_SIDE, 2, glass, sash, close);
            // the grooves between the boards (every third in the near form), let alone where a window is
            const double pitch = close ? 0.105 : 0.315;
            for (double z = -bh + pitch; z < bh - 0.02; z += pitch) {
                bool in = false; for (const Win& q : WC_SIDE) if (z > q.u0 - 0.06 && z < q.u1 + 0.06) in = true;
                if (in) { zq(mb, sd, W + 0.004, z - 0.006, z + 0.006, WC_SILL, 2.10, scale(body, 0.80)); zq(mb, sd, W + 0.004, z - 0.006, z + 0.006, 3.00, WC_EAVE, scale(body, 0.80)); }
                else zq(mb, sd, W + 0.004, z - 0.006, z + 0.006, WC_SILL, WC_EAVE, scale(body, 0.80));
            }
            if (close) for (double z = WC_CZ - WC_CL + 0.105; z < WC_CZ + WC_CL - 0.02; z += 0.105) zq(mb, sd, WC_CW + 0.004, z - 0.006, z + 0.006, WC_EAVE + 0.05, 3.70, scale(body, 0.80));
            zq(mb, sd, W + 0.014, -bh, bh, WC_SILL - 0.14, WC_SILL + 0.03, scale(body, 0.75));                                        // the side sill
            zq(mb, sd, W + 0.012, -bh, bh, WC_EAVE - 0.10, WC_EAVE, scale(body, 0.85));                                               // the letter board under the eave
        } else {
            zq(mb, sd, W, -bh, bh, WC_SILL, WC_EAVE, body); zq(mb, sd, WC_CW, WC_CZ - WC_CL, WC_CZ + WC_CL, WC_EAVE, WC_CE, body);
            for (const Win& q : WC_SIDE) zq(mb, sd, W + 0.01, q.u0, q.u1, q.y0, q.y1, dark);
            for (const Win& q : WC_CUP_SIDE) zq(mb, sd, WC_CW + 0.01, WC_CZ + q.u0, WC_CZ + q.u1, q.y0, q.y1, dark);
        }
    }
    for (int e = -1; e <= 1; e += 2) {
        if (near) {
            pierced(mb, 1, e, bh, 0, -W, W, WC_SILL, WC_EAVE, WC_END, 1, body, false); panes(mb, 1, e, bh, 0, WC_END, 1, glass, sash, close);
            for (int k = 0; k < 6; k++) { const double xa = -W + 2 * W * k / 6, xb = -W + 2 * W * (k + 1) / 6; qf(mb, EP(e, bh, e * xa, WC_EAVE), EP(e, bh, e * xb, WC_EAVE), EP(e, bh, e * xb, wc_roof(xb)), EP(e, bh, e * xa, wc_roof(xa)), body, V3{0, 0, (double)e}); }
            eq(mb, e, bh + 0.012, -0.38, -0.33, fl, fl + 1.98, sash); eq(mb, e, bh + 0.012, 0.33, 0.38, fl, fl + 1.98, sash); eq(mb, e, bh + 0.012, -0.38, 0.38, fl + 1.93, fl + 1.98, sash);      // the door's frame
            if (close) { box(mb, e * 0.24, e * 0.29, fl + 0.92, fl + 1.02, e * bh, e * (bh + 0.06), hard, ALLF); for (double x = -W + 0.105; x < W - 0.02; x += 0.105) if (m_abs(x) > 0.40) eq(mb, e, bh + 0.004, x - 0.006, x + 0.006, WC_SILL, WC_EAVE, scale(body, 0.80)); }
            pierced(mb, 1, e, WC_CZ * e + WC_CL, 0, -WC_CW, WC_CW, WC_EAVE + 0.05, WC_CE, WC_CUP_END, 2, body, false); panes(mb, 1, e, WC_CZ * e + WC_CL, 0, WC_CUP_END, 2, glass, sash, close);
            for (int k = 0; k < 4; k++) { const double xa = -WC_CW + 2 * WC_CW * k / 4, xb = -WC_CW + 2 * WC_CW * (k + 1) / 4; qf(mb, EP(e, WC_CZ * e + WC_CL, e * xa, WC_CE), EP(e, WC_CZ * e + WC_CL, e * xb, WC_CE), EP(e, WC_CZ * e + WC_CL, e * xb, wc_cup(xb)), EP(e, WC_CZ * e + WC_CL, e * xa, wc_cup(xa)), body, V3{0, 0, (double)e}); }
        } else {
            eq(mb, e, bh, -W, W, WC_SILL, WC_EAVE + WC_RISE * 0.7, body); eq(mb, e, WC_CZ * e + WC_CL, -WC_CW, WC_CW, WC_EAVE, WC_CE + WC_CR * 0.7, body);
            eq(mb, e, bh + 0.01, -0.35, 0.35, fl, fl + 1.95, scale(body, 0.75));
        }
    }
    // ---- the roofs, the running board, the stove's pipe
    arch(mb, wc_roof, W + 0.09, -(hb - 0.03), hb - 0.03, near ? 8 : 4, roof, 0.05);
    arch(mb, wc_cup, WC_CW + 0.10, WC_CZ - WC_CL - 0.12, WC_CZ + WC_CL + 0.12, near ? 6 : 2, roof, 0.04);
    if (near) {
        for (int sd = -1; sd <= 1; sd += 2) { box(mb, sd * (W + 0.09), sd * (W + 0.03), WC_EAVE - 0.06, WC_EAVE + 0.005, -(hb - 0.03), hb - 0.03, scale(body, 0.8), NX | PX | NY); box(mb, sd * (WC_CW + 0.10), sd * (WC_CW + 0.05), WC_CE - 0.05, WC_CE + 0.005, WC_CZ - WC_CL - 0.12, WC_CZ + WC_CL + 0.12, scale(body, 0.8), NX | PX | NY); }
        const double yw = WC_EAVE + WC_RISE + 0.05;
        box(mb, -0.25, 0.25, yw - 0.03, yw, -(hb - 0.08), WC_CZ - WC_CL - 0.16, plank, PY | NX | PX | NZ | PZ);
        tube_y(mb, -0.62, -0.40, 0.075, wc_roof(0.62) - 0.02, wc_roof(0.62) + 0.55, 8, hard, false); tube_y(mb, -0.62, -0.40, 0.12, wc_roof(0.62) + 0.53, wc_roof(0.62) + 0.63, 8, hard, true);
        for (int e = -1; e <= 1; e += 2) qf(mb, V3{-W, WC_EAVE - 0.03, e * bh}, V3{W, WC_EAVE - 0.03, e * bh}, V3{W, WC_EAVE - 0.03, e * (hb - 0.03)}, V3{-W, WC_EAVE - 0.03, e * (hb - 0.03)}, scale(col(WC_LINING), 0.8), V3{0, -1, 0});
    }
    // ---- the platforms: floor and end sill, the rail and its posts, steps at the corners, the brake staff, a ladder to the roof
    for (int e = -1; e <= 1; e += 2) {
        box(mb, -W, W, WC_SILL - 0.06, fl, e * bh, e * hb, scale(under, 1.25), (e > 0 ? PZ : NZ) | PY | NY | NX | PX);
        if (!near) continue;
        box(mb, -W, W, 0.82, WC_SILL - 0.06, e * (hb - 0.14), e * hb, scale(body, 0.7), (e > 0 ? PZ : NZ) | NY | NX | PX);
        for (int sd = -1; sd <= 1; sd += 2) {
            box(mb, sd * (W - 0.06), sd * (W - 0.01), fl, WC_EAVE - 0.03, e * (hb - 0.07), e * (hb - 0.02), hard, AROUND);                    // the post that carries the roof's corner
            box(mb, sd * 0.38, sd * 0.42, fl, fl + 0.98, e * (hb - 0.06), e * (hb - 0.02), hard, AROUND);
            for (int k = 0; k < 2; k++) box(mb, sd * 0.38, sd * (W - 0.01), fl + 0.48 + k * 0.48, fl + 0.515 + k * 0.48, e * (hb - 0.055), e * (hb - 0.02), hard, PZ | NZ | PY | NY);
            box(mb, sd * (W - 0.035), sd * W, fl + 0.30, fl + 1.55, e * (bh + 0.03), e * (bh + 0.065), hard, AROUND);
            for (int k = 0; k < 3; k++) { const double y = fl - 0.27 * (k + 1), xi = W - 0.58 + k * 0.17; box(mb, sd * xi, sd * (xi + 0.26), y - 0.04, y, e * (bh + 0.06), e * (hb - 0.10), rgb(0.26, 0.21, 0.17), PY | NY | NX | PX); }
            for (int k = 0; k < 2; k++) { const double z = e * (k ? hb - 0.10 : bh + 0.06); qf(mb, V3{sd * (W - 0.60), fl - 0.06, z}, V3{sd * (W + 0.02), fl - 0.06, z}, V3{sd * (W + 0.02), fl - 0.86, z}, V3{sd * (W - 0.24), fl - 0.86, z}, scale(body, 0.7), V3{0, 0, e * (k ? 1.0 : -1.0)}); }
        }
        if (close) eq(mb, e, hb - 0.04, -0.38, 0.38, fl + 0.90, fl + 0.92, hard);
        ladder_e(mb, e, hb - 0.05, -W + 0.10, -W + 0.48, fl + 0.05, WC_EAVE + 0.22, 8, hard, close);
        // the brake staff by the rail, its wheel flat on top
        box(mb, e * 0.72 - 0.018, e * 0.72 + 0.018, fl - 0.30, fl + 1.32, e * (hb - 0.05) - 0.018, e * (hb - 0.05) + 0.018, hard, AROUND);
        disc(mb, V3{e * 0.72, fl + 1.33, e * (hb - 0.05)}, V3{1, 0, 0}, V3{0, 0, -1}, 0.23, close ? 12 : 8, hard, V3{0, 1, 0}, 0.19);
        if (close) for (int k = 0; k < 3; k++) { const double a = PI * k / 3, cx = m_cos(a) * 0.19, cz = m_sin(a) * 0.19, t = 0.012; qf(mb, V3{e * 0.72 - cx + cz * t / 0.19, fl + 1.33, e * (hb - 0.05) - cz - cx * t / 0.19}, V3{e * 0.72 + cx + cz * t / 0.19, fl + 1.33, e * (hb - 0.05) + cz - cx * t / 0.19}, V3{e * 0.72 + cx - cz * t / 0.19, fl + 1.33, e * (hb - 0.05) + cz + cx * t / 0.19}, V3{e * 0.72 - cx - cz * t / 0.19, fl + 1.33, e * (hb - 0.05) - cz + cx * t / 0.19}, hard, V3{0, 1, 0}); }
    }
    // the marker lamps on their brackets at the corners of the cupola end: red to the rear, green to the side and ahead
    if (near) for (int sd = -1; sd <= 1; sd += 2) {
        const double x0 = sd * (W + 0.03), x1 = sd * (W + 0.15), z0 = bh - 0.10, z1 = bh + 0.02;
        box(mb, x0, x1, 2.84, 3.02, z0, z1, hard, ALLF);
        eq(mb, 1, bh + 0.025, sd * (W + 0.09) - 0.04, sd * (W + 0.09) + 0.04, 2.89, 2.97, rgb(0.42, 0.05, 0.04));
        zq(mb, sd, W + 0.155, bh - 0.08, bh, 2.89, 2.97, rgb(0.05, 0.27, 0.12));
    }
    // ---- under the floor: the sills, the truss rods over their queen posts, a tool box, the brake cylinder
    box(mb, -W, W, WC_SILL - 0.02, WC_SILL, -bh, bh, under, NY);
    box(mb, -0.17, 0.17, 0.62, WC_SILL, -(hb - 0.08), hb - 0.08, under, NX | PX | NY);
    if (near) {
        for (int e = -1; e <= 1; e += 2) box(mb, -(W - 0.06), W - 0.06, 0.70, WC_SILL, e * WC_TC / 2 - 0.17, e * WC_TC / 2 + 0.17, under, NZ | PZ | NY);
        for (int sd = -1; sd <= 1; sd += 2) {
            for (int q = -1; q <= 1; q += 2) { box(mb, sd * 0.78, sd * 0.86, 0.52, WC_SILL - 0.14, q * 1.20 - 0.04, q * 1.20 + 0.04, under, AROUND); bar(mb, sd, 0.80, 0.84, q * 1.20, 0.50, q * 3.05, WC_SILL - 0.16, 0.035, hard); }
            bar(mb, sd, 0.80, 0.84, -1.20, 0.50, 1.20, 0.50, 0.035, hard);
        }
        box(mb, -1.30, -0.66, 0.54, WC_SILL, -0.85, 0.85, rgb(0.30, 0.10, 0.08), ALLF);
        tube_z(mb, 0.70, 0.76, 0.16, 0.30, 1.05, close ? 10 : 6, under);
    }
    for (int e = -1; e <= 1; e += 2) { truck(mb, e * WC_TC / 2, lod, under, tread, wface); coupler(mb, e, hb, WC_PULL, lod, rust); }
    for (int sd = -1; sd <= 1; sd += 2) {
        const Sheet S = side_sheet(sd, W + 0.012, 0, 0);
        if (near) { text(mb, S, "C.&N.W.", -sd * -0.05, 2.58, 0.21, ink, 0, 0, 0.16, 1.5); text(mb, S, WC_NUMBERS[livery % 3], -sd * -0.05, 2.20, 0.21, ink, 0, 0, 0.16, 1.5); if (close) text(mb, S, "WT 36500", -sd * -3.6, 1.28, 0.055, ink, 0, 0, 0.15, 1.3); }
        else { smudge(mb, S, "C.&N.W.", -sd * -0.05, 2.58, 0.21, body, ink); smudge(mb, S, WC_NUMBERS[livery % 3], -sd * -0.05, 2.20, 0.21, body, ink); }
    }
}
void way_car_inside(MB& mb) {
    const Col lining = col(WC_LINING), floorc = rgb(0.31, 0.25, 0.20), ceil = col(WC_LINING, 1.2), iron = rgb(0.10, 0.10, 0.11), seat = rgb(0.30, 0.15, 0.10), wood = rgb(0.36, 0.26, 0.17);
    const Col lamp = rgb(1.0, 0.84, 0.54, 0);
    const double bh = WC_BH - 0.05, W = WC_W - 0.05, fl = WC_FLOOR + 0.005, top = WC_EAVE + 0.04;
    qf(mb, V3{-W, fl, -bh}, V3{W, fl, -bh}, V3{W, fl, bh}, V3{-W, fl, bh}, floorc, V3{0, 1, 0});
    qf(mb, V3{-W, top, -bh}, V3{W, top, -bh}, V3{W, top, WC_CZ - WC_CL}, V3{-W, top, WC_CZ - WC_CL}, ceil, V3{0, -1, 0});
    for (int sd = -1; sd <= 1; sd += 2) { pierced(mb, 0, sd, W, 0, -bh, bh, fl, top, WC_SIDE, 3, lining, true, sd > 0); qf(mb, V3{sd * W, top, WC_CZ - WC_CL}, V3{sd * (WC_CW - 0.05), top, WC_CZ - WC_CL}, V3{sd * (WC_CW - 0.05), top, bh}, V3{sd * W, top, bh}, ceil, V3{0, -1, 0}); }
    for (int e = -1; e <= 1; e += 2) pierced(mb, 1, e, bh, 0, -W, W, fl, top, WC_END, 1, lining, true);
    // the stove and its pipe; the conductor's desk by the two windows; long seats over lockers; the cupola's seats on their lockers
    tube_y(mb, -0.62, -0.40, 0.23, fl, fl + 0.82, 10, iron, true); tube_y(mb, -0.62, -0.40, 0.07, fl + 0.82, top, 6, iron, false);
    box(mb, 0.70, W, fl + 0.72, fl + 0.76, -3.90, -3.00, wood, ALLF); box(mb, 0.96, W, fl, fl + 0.72, -3.90, -3.60, scale(wood, 0.85), ALLF); box(mb, 0.78, 1.12, fl, fl + 0.46, -3.45, -3.10, scale(wood, 0.7), ALLF);
    box(mb, -W, -0.78, fl, fl + 0.46, -4.30, -1.50, scale(wood, 0.8), ALLF); box(mb, -W, -0.78, fl + 0.46, fl + 0.56, -4.30, -1.50, seat, ALLF);
    box(mb, 0.78, W, fl, fl + 0.46, -2.40, 0.60, scale(wood, 0.8), ALLF); box(mb, 0.78, W, fl + 0.46, fl + 0.56, -2.40, 0.60, seat, ALLF);
    for (int sd = -1; sd <= 1; sd += 2) { box(mb, sd * 0.52, sd * W, fl, fl + 1.24, WC_CZ - 0.95, WC_CZ + 0.95, scale(lining, 0.85), ALLF); box(mb, sd * 0.56, sd * W, fl + 1.24, fl + 1.34, WC_CZ - 0.60, WC_CZ + 0.60, seat, ALLF); }
    for (int sd = -1; sd <= 1; sd += 2) pierced(mb, 0, sd, WC_CW - 0.05, -sd * WC_CZ, -WC_CL + 0.05, WC_CL - 0.05, top, WC_CE, WC_CUP_SIDE, 2, lining, true);
    for (int e = -1; e <= 1; e += 2) pierced(mb, 1, e, WC_CZ * e + WC_CL - 0.05, 0, -WC_CW + 0.05, WC_CW - 0.05, top, WC_CE, WC_CUP_END, 2, lining, true);
    qf(mb, V3{-WC_CW, WC_CE, WC_CZ - WC_CL}, V3{WC_CW, WC_CE, WC_CZ - WC_CL}, V3{WC_CW, WC_CE, WC_CZ + WC_CL}, V3{-WC_CW, WC_CE, WC_CZ + WC_CL}, ceil, V3{0, -1, 0});
    box(mb, -0.06, 0.06, top - 0.22, top - 0.08, -1.00, -0.88, lamp, ALLF); box(mb, 0.40, 0.52, top - 0.22, top - 0.08, -3.50, -3.38, lamp, ALLF);
}

// ---------------------------------------------------------------------------------------------------------------------
struct KindInfo { const char* name; double len, truckC; int liveries; };
const KindInfo KINDS[FR_KINDS] = {
    {"40 ft steel box car (AAR 1937)", 2 * 6.745, 9.36, (int)(sizeof BOX / sizeof BOX[0])},
    {"50 ft automobile car, double doors", 2 * 8.29, 12.45, (int)(sizeof AUTO / sizeof AUTO[0])},
    {"40 ft steel refrigerator car", 2 * 6.86, 9.40, (int)(sizeof REEFER / sizeof REEFER[0])},
    {"50-ton offset-side twin hopper", 2 * 5.48, 7.32, (int)(sizeof HOPPER / sizeof HOPPER[0])},
    {"41 ft steel gondola", 2 * 6.93, 9.68, (int)(sizeof GONDOLA / sizeof GONDOLA[0])},
    {"8,000 gallon tank car", 2 * 5.60, 7.16, (int)(sizeof TANK / sizeof TANK[0])},
    {"53 ft flat car", 2 * 8.60, 13.18, (int)(sizeof FLAT / sizeof FLAT[0])},
    {"North Shore caboose", 2 * 5.75, 7.0, 1},
    {"North Shore locomotive 459 (ex Oregon Electric 51)", 2 * 8.54, 8.54, 1},
    {"North Shore locomotive 458 (ex Oregon Electric 50)", 2 * 8.54, 8.54, 1},
    {"North Shore trolley-battery locomotives 455 and 456", 2 * 6.10, 6.52, 2},
    {"North Shore steeple cabs 452-454 and 457 (the pups)", 2 * 5.95, 5.69, 4},
    {"Chicago & North Western F7A", 2 * FA_PULL, F_TC, 12},
    {"Chicago & North Western F7B", 2 * FB_PULL, F_TC, 4},
    {"Chicago & North Western way car", 2 * WC_PULL, WC_TC, 3},
};
const Liv* livery_of(int kind, int livery) {
    switch (kind) { case FR_BOX: return &BOX[livery]; case FR_AUTO: return &AUTO[livery]; case FR_REEFER: return &REEFER[livery]; case FR_HOPPER: return &HOPPER[livery];
                    case FR_GONDOLA: return &GONDOLA[livery]; case FR_TANK: return &TANK[livery]; case FR_FLAT: return &FLAT[livery]; default: return 0; }
}
}   // namespace

const char* freight_kind_name(int kind) { return KINDS[kind].name; }
double freight_length(int kind) { return KINDS[kind].len; }
double freight_truck_centres(int kind) { return KINDS[kind].truckC; }
int freight_liveries(int kind) { return KINDS[kind].liveries; }
const char* freight_livery_name(int kind, int livery) { const Liv* l = livery_of(kind, livery); return l ? l->road : "North Shore Line"; }
void freight_build(MeshBuilder& mb, int kind, int livery, int lod) {
    switch (kind) {
    case FR_BOX: house(mb, H_BOX, BOX[livery], lod); break;
    case FR_AUTO: house(mb, H_AUTO, AUTO[livery], lod); break;
    case FR_REEFER: house(mb, H_REEF, REEFER[livery], lod); break;
    case FR_HOPPER: hopper(mb, HOPPER[livery], lod); break;
    case FR_GONDOLA: gondola(mb, GONDOLA[livery], lod); break;
    case FR_TANK: tank(mb, TANK[livery], lod); break;
    case FR_FLAT: flat(mb, FLAT[livery], lod); break;
    case FR_LOCO_459: oe_loco(mb, lod, false); break;
    case FR_LOCO_458: oe_loco(mb, lod, true); break;
    case FR_LOCO_455: steeple(mb, ST_455, livery ? "456" : "455", lod); break;
    case FR_LOCO_PUP: { const char* no[4] = {"452", "453", "454", "457"}; steeple(mb, ST_PUP, no[livery & 3], lod); break; }
    case FR_F7A: f7(mb, true, livery, lod); break;
    case FR_F7B: f7(mb, false, livery, lod); break;
    case FR_CNW_CABOOSE: way_car(mb, livery, lod); break;
    default: caboose(mb, lod); break;
    }
}
void freight_build_inside(MeshBuilder& mb, int kind, int) {
    switch (kind) { case FR_CABOOSE: caboose_inside(mb); break; case FR_LOCO_459: loco459_inside(mb); break; case FR_LOCO_458: loco458_inside(mb); break;
                    case FR_LOCO_455: steeple_inside(mb, ST_455); break; case FR_LOCO_PUP: steeple_inside(mb, ST_PUP); break;
                    case FR_F7A: f7_inside(mb); break; case FR_CNW_CABOOSE: way_car_inside(mb); break; default: break; }
}
bool freight_seen_into(int kind) { return kind >= FR_CABOOSE && kind != FR_F7B; }
bool freight_is_loco(int kind) { return kind >= FR_LOCO_459 && kind <= FR_F7B; }
void freight_build_working(MeshBuilder& mb, int kind, int livery, int lod) { WORKING = true; freight_build(mb, kind, livery, lod); WORKING = false; }
// (the places the builders above put them: the trolley base and the hook of the B end's pole, the headlight of the A end,
// the caboose's markers at its B end)
bool freight_pole(int kind, V3& base, V3& rest, double& behindMid) {
    switch (kind) {
    case FR_LOCO_459: base = V3{-0.20, 4.36, 2.14}; rest = V3{-0.08, 4.54, 6.76}; break;
    case FR_LOCO_458: base = V3{-0.20, 4.29, 2.14}; rest = V3{-0.08, 4.47, 6.76}; break;
    case FR_LOCO_455: base = V3{0.22, ST_455.crown + 0.20, 0.90}; rest = V3{0.10, ST_455.crown + 0.89, 4.26}; break;
    case FR_LOCO_PUP: base = V3{0.22, ST_PUP.crown + 0.20, 0.90}; rest = V3{0.10, ST_PUP.crown + 0.89, 4.26}; break;
    default: return false;
    }
    behindMid = base.z;
    return true;
}
bool freight_headlamp(int kind, V3& lamp) {
    switch (kind) {
    case FR_LOCO_459: lamp = V3{0, 3.40, -6.64}; return true;
    case FR_LOCO_458: lamp = V3{0, 3.78, -6.92}; return true;
    case FR_LOCO_455: lamp = V3{0, ST_455.eave - 0.20, -(ST_455.CL + 0.25)}; return true;
    case FR_LOCO_PUP: lamp = V3{0, ST_PUP.eave - 0.20, -(ST_PUP.CL + 0.25)}; return true;
    case FR_F7A: lamp = V3{0, 2.52, -7.52}; return true;      // (the headlight in the nose door; the signal light above it glows with it)
    default: return false;
    }
}
// The motorman's eye in each locomotive: where he sits, on the seat of the driving position at its leading (A) end, in the
// right-hand corner of the cab (cab_eye: the one rule for every cab, from the seat the cab is drawn with). It was set
// by hand for each, up against the glass, until 0.2.83, and the view showed nothing of the cab. A trainman's is at the
// right-hand window of the caboose's cupola, looking forward along the train (ASSUMED).
bool freight_cab_eye(int kind, V3& eye) {
    auto at = [&](const CabBox& C, double zc) { eye = cab_eye(C.W, C.L, C.F, zc, -1); return true; };
    switch (kind) {
    case FR_LOCO_459: return at(CAB_459, CAB_459.zc);
    case FR_LOCO_458: return at(CAB_458, -CAB_458.zc);
    case FR_LOCO_455: return at(steeple_cab(ST_455), 0);
    case FR_LOCO_PUP: return at(steeple_cab(ST_PUP), 0);
    case FR_CABOOSE: eye = V3{0.98, 3.80, CB_CZ - 0.30}; return true;
    default: return false;
    }
}
static void glow_disc(MeshBuilder& mb, V3 c, double r, Col col, double strength) {
    const V3 n = {0, 0, c.z < 0 ? -1.0 : 1.0};
    Col in = col, out = col; in.a = (u8)(strength * 255); out.a = 0;
    const u32 v = mb.vert(c, n, in);
    for (int k = 0; k <= 16; k++) { const double a = TAU * k / 16; mb.vert(c + V3{r * m_cos(a), r * m_sin(a), 0}, n, out); }
    for (int k = 0; k < 16; k++) mb.tri(v, v + 1 + (u32)k, v + 2 + (u32)k, true);
}
// What its lamps show after dark, as the coaches' are shown (src/nsl.cpp, end_glow): a locomotive's headlight ahead of its
// A end, a caboose's two red markers behind its B end.
bool freight_build_glow(MeshBuilder& mb, int kind) {
    V3 lamp;
    if (freight_headlamp(kind, lamp)) {
        glow_disc(mb, lamp + V3{0, 0, -0.02}, 1.0, rgb(1.0, 0.94, 0.72), 0.85); glow_disc(mb, lamp + V3{0, 0, -0.03}, 0.26, rgb(1.0, 0.98, 0.88), 1.0);
        if (kind == FR_F7A) { const V3 m = {0, 3.30, nose_front(3.30) - 0.16}; glow_disc(mb, m, 0.55, rgb(1.0, 0.94, 0.72), 0.6); glow_disc(mb, m + V3{0, 0, -0.01}, 0.20, rgb(1.0, 0.98, 0.88), 1.0); }
        return true;
    }
    if (kind != FR_CABOOSE && kind != FR_CNW_CABOOSE) return false;
    const double w = kind == FR_CABOOSE ? CB_W : WC_W, z = kind == FR_CABOOSE ? CB_BH : WC_BH;
    for (int sd = -1; sd <= 1; sd += 2) { const V3 m = {sd * (w + 0.09), 2.93, z + 0.05}; glow_disc(mb, m, 0.34, rgb(1.0, 0.10, 0.05), 0.75); glow_disc(mb, m + V3{0, 0, 0.01}, 0.10, rgb(1.0, 0.35, 0.25), 1.0); }
    return true;
}
