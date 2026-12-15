// Generic buildings: each is generated from its footprint, type, storeys and wall
// material in the manner of the district (Chicago's north side and near suburbs:
// brick bungalows and frame houses with their ridge running back from the street,
// brick two- and three-flats and apartment blocks with flat roofs and stone
// copings, one- and two-storey brick shopfronts, alley garages).
#include "world.h"

struct P2 { double x, z; };
static const double STOREY = 3.1;

static Col pick(const Col* pal, int n, int seed, int salt) { return pal[(int)(hash2(seed, salt) * n * 0.999)]; }
static const Col BRICK[] = {{142, 78, 58, 255}, {118, 66, 52, 255}, {160, 122, 92, 255}, {178, 152, 114, 255}, {128, 92, 72, 255}, {150, 96, 70, 255}};
static const Col FRAME[] = {{220, 216, 204, 255}, {198, 200, 196, 255}, {212, 200, 154, 255}, {150, 164, 140, 255}, {196, 178, 160, 255}};
static const Col STUCCO[] = {{214, 204, 180, 255}, {196, 188, 170, 255}};
static const Col SHINGLE[] = {{64, 64, 66, 255}, {82, 70, 58, 255}, {58, 72, 62, 255}, {98, 58, 48, 255}, {74, 76, 82, 255}};
static const Col RATING[] = {{200, 40, 40, 255}, {230, 130, 40, 255}, {230, 210, 60, 255}, {150, 200, 80, 255}, {60, 170, 80, 255}};
static const Col STONE = {206, 200, 186, 255}, PANE = {34, 40, 46, 255}, TAR = {56, 56, 58, 255}, TRIM = {226, 224, 214, 255};

struct Ctx { MeshBuilder* mb; V3 anchor; };
static V3 at(const Ctx& c, P2 p, double y) { return V3{p.x, y, p.z} - c.anchor; }

// a wall from a to b (outward to the right of a->b seen from above with x right, z down... the caller
// passes the outward normal), with windows if asked
static void wall(const Ctx& c, P2 a, P2 b, P2 n, double y0, double y1, Col col) {
    V3 nn = {n.x, 0, n.z};
    u32 v = c.mb->vert(at(c, a, y0), nn, col); c.mb->vert(at(c, b, y0), nn, col); c.mb->vert(at(c, b, y1), nn, col); c.mb->vert(at(c, a, y1), nn, col);
    c.mb->tri(v, v + 1, v + 2); c.mb->tri(v, v + 2, v + 3);
}
static void panel(const Ctx& c, P2 a, P2 d, P2 n, double u0, double u1, double y0, double y1, double out, Col col) {
    out *= 2.6;        // well clear of the wall behind: at a mile off the depth buffer cannot tell a few centimetres apart
    P2 p = {a.x + d.x * u0 + n.x * out, a.z + d.z * u0 + n.z * out}, q = {a.x + d.x * u1 + n.x * out, a.z + d.z * u1 + n.z * out};
    wall(c, p, q, n, y0, y1, col);
}
// rows of windows along a wall
// When a window's lamp comes on, as a threshold on how far lamps have come on (see
// gfx.h): homes light up through dusk and nearly all are dark by the small hours, shop
// windows are lit through the evening only, a works keeps a few lights for the night shift.
static Col pane_lamp(Col c, int type, bool shop, double h) {
    double k = shop ? 0.22 + 0.25 * h : type == B_INDUSTRIAL ? 0.10 + 1.2 * h : type == B_STORE ? 0.30 + 1.4 * h : 0.05 + 1.5 * h;
    c.a = (u8)(m_clamp(k, 0, 1) * 255);
    return c;
}
static void windows(const Ctx& c, P2 a, P2 b, P2 n, double floorY, int levels, int type, int seed) {
    double len = m_sqrt((b.x - a.x) * (b.x - a.x) + (b.z - a.z) * (b.z - a.z));
    if (len < 2.6) return;
    P2 d = {(b.x - a.x) / len, (b.z - a.z) / len};
    for (int k = 0; k < levels; k++) {
        double y = floorY + k * STOREY;
        bool shop = type == B_STORE && k == 0, works = type == B_INDUSTRIAL;
        double pitch = shop ? 4.2 : works ? 3.6 : type == B_HOUSE ? 2.9 : 2.5;
        int nw = (int)((len - 0.6) / pitch);
        if (nw < 1) continue;
        double sp = len / nw, ww = shop ? sp - 0.7 : works ? 2.2 : 0.95, wh = shop ? 2.2 : works ? 2.0 : 1.55, sill = shop ? 0.55 : works ? 1.6 : 0.85;
        for (int i = 0; i < nw; i++) {
            if (!shop && hash2(seed + k * 31, i * 7 + (int)(a.x * 3)) < 0.12) continue;      // the odd blank bay
            double u = (i + 0.5) * sp;
            panel(c, a, d, n, u - ww / 2 - 0.07, u + ww / 2 + 0.07, y + sill - 0.12, y + sill + wh + 0.10, 0.03, type == B_HOUSE || type == B_FLAT || type == B_APARTMENT ? STONE : TRIM);
            panel(c, a, d, n, u - ww / 2, u + ww / 2, y + sill, y + sill + wh, 0.06, pane_lamp(PANE, type, shop, hash2(seed * 7 + k * 131 + i, (int)(a.z * 5))));
            if (!shop && !works) panel(c, a, d, n, u - ww / 2, u + ww / 2, y + sill + wh * 0.5 - 0.03, y + sill + wh * 0.5 + 0.03, 0.08, TRIM);   // sash bar
        }
        if (shop) panel(c, a, d, n, 0.1, len - 0.1, y + 2.95, y + 3.55, 0.10, rgb(0.20 + 0.3 * hash2(seed, 3), 0.22, 0.20 + 0.2 * hash2(seed, 4)));   // sign board
    }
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

void building_emit(MeshBuilder& mb, const RouteData& rd, const SceneBuilding& b, const float* pts, V3 anchor, bool showConfidence, bool snow, MeshBuilder* lights) {
    Ctx c = {&mb, anchor};
    P2 p[64]; int n = b.n > 64 ? 64 : b.n;
    for (int i = 0; i < n; i++) p[i] = {pts[i * 2], pts[i * 2 + 1]};
    double area = 0;
    for (int i = 0; i < n; i++) area += p[i].x * p[(i + 1) % n].z - p[(i + 1) % n].x * p[i].z;
    // seen from above with z toward the viewer, a positive area here runs clockwise; make it so, then the
    // outward normal of edge a->b is (dz, -dx)
    if (area < 0) for (int i = 0; i < n / 2; i++) { P2 t = p[i]; p[i] = p[n - 1 - i]; p[n - 1 - i] = t; }
    area = m_abs(area) / 2;
    double gmin = 1e30, gmax = -1e30, cx = 0, cz = 0;
    for (int i = 0; i < n; i++) {
        double g = world_ground(rd, p[i].x, p[i].z);
        gmin = m_min(gmin, g); gmax = m_max(gmax, g); cx += p[i].x / n; cz += p[i].z / n;
    }
    double ts, tlat;
    route_locate(rd, cx, cz, ts, tlat);
    bool detail = m_abs(tlat) < 230;
    // Round the Loop southbound trains run another way (Van Buren and Wells Streets), up to 650 m from
    // the line the distance above is measured from: the buildings along it are passed just as closely.
    if (!detail && rd.nalt > 1 && ts > rd.altS0 - 400 && ts < rd.altS1 + 400)
        for (int k = 0; k < rd.nalt && !detail; k++) { double dx = rd.alt[k * 3] - cx, dz = rd.alt[k * 3 + 2] - cz; if (dx * dx + dz * dz < 150.0 * 150.0) detail = true; }
    int seed = b.seed, type = b.type, levels = b.levels;
    bool raised = type == B_HOUSE || type == B_FLAT || type == B_APARTMENT;
    double base = gmin - 0.3, floorY = gmax + (raised ? 0.9 : type == B_GARAGE ? 0.05 : 0.25);
    double storey = type == B_INDUSTRIAL ? 5.5 : type == B_GARAGE ? 2.5 : STOREY;
    double eave = floorY + levels * storey;
    Col wallc = b.material == M_FRAME ? pick(FRAME, 5, seed, 1) : b.material == M_STUCCO ? pick(STUCCO, 2, seed, 1) : pick(BRICK, 6, seed, 1);
    if (type == B_GARAGE) wallc = hash2(seed, 2) < 0.5 ? pick(FRAME, 5, seed, 1) : pick(BRICK, 6, seed, 1);
    Col roofc = pick(SHINGLE, 5, seed, 6);
    if (showConfidence) wallc = RATING[b.confidence - 1];
    const Col SNOW = {224, 228, 238, 255};
    Col flatc = TAR;
    if (snow) { roofc = Col{(u8)(roofc.r * 0.12 + SNOW.r * 0.88), (u8)(roofc.g * 0.12 + SNOW.g * 0.88), (u8)(roofc.b * 0.12 + SNOW.b * 0.88), 255}; flatc = SNOW; }
    // away from the track a building gets no window detail, only a lamp or two for the night
    auto farLamps = [&](P2 a, P2 bb, P2 nn, int salt) {
        double l = m_sqrt((bb.x - a.x) * (bb.x - a.x) + (bb.z - a.z) * (bb.z - a.z));
        if (l < 3 || type == B_GARAGE) return;
        P2 d = {(bb.x - a.x) / l, (bb.z - a.z) / l};
        int nl = l > 14 ? 3 : l > 7 ? 2 : 1;
        for (int k = 0; k < nl; k++) {
            double u = l * (k + 0.3 + 0.4 * hash2(seed, salt * 9 + k)) / nl, y = floorY + 0.9 + STOREY * (int)(hash2(seed + k, salt) * levels * 0.999);
            panel(c, a, d, nn, u - 0.55, u + 0.55, y, y + 1.5, 0.05, pane_lamp(PANE, type, false, hash2(seed * 3 + k, salt + 17)));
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
            if (detail && type == B_HOUSE) windows(c, q[i], q[(i + 1) % 4], nrm[i], floorY, levels, type, seed + i);
            else if (!detail) farLamps(q[i], q[(i + 1) % 4], nrm[i], i);
        }
        if (type == B_GARAGE && detail) {                   // the door, on one end
            P2 d = {q[1].x - q[0].x, q[1].z - q[0].z}; double l = m_sqrt(d.x * d.x + d.z * d.z); d.x /= l; d.z /= l;
            if (l > 3.2) panel(c, q[0], d, nrm[0], l / 2 - 1.3, l / 2 + 1.3, floorY, floorY + 2.1, 0.05, scale(TRIM, 0.8));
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
        if (type == B_HOUSE && detail) {                    // chimney
            double u = a0 + (a1 - a0) * (0.3 + 0.4 * hash2(seed, 12)), v = (b0 + b1) / 2 + W * 0.22;
            P2 k[4] = {C(u - 0.3, v - 0.3), C(u - 0.3, v + 0.3), C(u + 0.3, v + 0.3), C(u + 0.3, v - 0.3)};
            for (int i = 0; i < 4; i++) wall(c, k[i], k[(i + 1) % 4], nrm[i], eave, ry + 0.7, pick(BRICK, 6, seed, 14));
            flat_roof(c, k, 4, ry + 0.7, TAR);
        }
        return;
    }
    // flat roof behind a parapet with a stone coping
    double parapet = type == B_GARAGE ? 0.15 : 0.75, top = eave + parapet;
    for (int i = 0; i < n; i++) {
        P2 a = p[i], bb = p[(i + 1) % n];
        double l = m_sqrt((bb.x - a.x) * (bb.x - a.x) + (bb.z - a.z) * (bb.z - a.z));
        if (l < 0.05) continue;
        P2 nn = {(bb.z - a.z) / l, -(bb.x - a.x) / l};
        wall(c, a, bb, nn, base, top - 0.22, wallc);
        wall(c, a, bb, nn, top - 0.22, top, showConfidence ? wallc : STONE);
        if (!detail) farLamps(a, bb, nn, i);
        if (detail && type != B_GARAGE) {
            windows(c, a, bb, nn, floorY, levels, type, seed + i);
            if (type != B_INDUSTRIAL && l > 3)              // a band course under the parapet
                panel(c, a, P2{(bb.x - a.x) / l, (bb.z - a.z) / l}, nn, 0, l, eave - 0.05, eave + 0.18, 0.07, showConfidence ? wallc : STONE);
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
                panel(c, a, d, nn, u - 0.16, u + 0.16, y, y + 0.28, 0.22, rgb(0.93, 0.90, 0.78, 0));
                P2 g = {a.x + d.x * u + nn.x * 3.2, a.z + d.z * u + nn.z * 3.2};
                light_pool(*lights, V3{g.x, world_ground(rd, g.x, g.z) + 0.3, g.z} - anchor, 8.5, 0.24);
            }
        }
    P2 r[64];
    for (int i = 0; i < n; i++) r[i] = p[n - 1 - i];        // counter-clockwise for the roof
    flat_roof(c, r, n, eave + 0.1, flatc);
}
