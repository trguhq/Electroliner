#include "skyline.h"
#include "kit.h"
#include "smoke.h"
#include "snow.h"

double (*skyline_ground_at)(double x, double z) = nullptr;      // (skyline.h)
V3 skyline_centre() {
    V3 c = {0, SKYLINE_GROUND, 0};
    for (int i = 0; i < NSKYLINE; i++) { c.x += SKYLINE[i].x / NSKYLINE; c.z += SKYLINE[i].z / NSKYLINE; }
    return c;
}
// Each tier is drawn plain, with rows of windows on the larger faces: dark by day, and
// after dark some of them lit (an opaque vertex's alpha is a lamp's threshold: see gfx.h).
int skyline_count() { int n = 0; for (int i = 0; i < NSKYLINE; i++) if (SKYLINE[i].building + 1 > n) n = SKYLINE[i].building + 1; return n < SKYLINE_MAX ? n : SKYLINE_MAX; }
bool skyline_ballpark(int b) { for (int i = 0; i < NSKYLINE; i++) if (SKYLINE[i].building == b && SKYLINE[i].shape == TIER_BALLPARK) return true; return false; }
V3 skyline_position(int b) {
    for (int i = 0; i < NSKYLINE; i++) if (SKYLINE[i].building == b) return V3{SKYLINE[i].x, SKYLINE_GROUND, SKYLINE[i].z};      // its lowest tier comes first
    return V3{0, SKYLINE_GROUND, 0};
}
double skyline_hidden(double d, double eyeH) {
    const double R2 = 2 * 6371000.0 * 7 / 6, beyond = d - m_sqrt(R2 * m_max(eyeH, 0.0));      // (the horizon's distance, and how far past it this stands)
    return beyond > 0 ? beyond * beyond / R2 : 0;
}
const SkyDepot* skyline_depot(int b) { for (int i = 0; i < NSKYLINE_DEPOT; i++) if (SKYLINE_DEPOT[i].building == b) return &SKYLINE_DEPOT[i]; return nullptr; }
const SkyChurchModel* skyline_church_model(int b) { for (int i = 0; i < NSKYLINE_CHMODEL; i++) if (SKYLINE_CHMODEL[i].building == b) return &SKYLINE_CHMODEL[i]; return nullptr; }
const SkyWater* skyline_water(int b) { for (int i = 0; i < NSKYLINE_WATER; i++) if (SKYLINE_WATER[i].building == b) return &SKYLINE_WATER[i]; return nullptr; }
const SkyModel* skyline_model(int b) { for (int i = 0; i < NSKYLINE_MODEL; i++) if (SKYLINE_MODEL[i].building == b) return &SKYLINE_MODEL[i]; return nullptr; }
const SkyDepot* skyline_station_near(double x, double z, double r, V3* at) {
    for (int i = 0; i < NSKYLINE; i++) {
        const SkyTier& t = SKYLINE[i]; const SkyDepot* d = skyline_depot(t.building);
        if (t.shape == TIER_DEPOT && d && d->style > 0 && (t.x - x) * (t.x - x) + (t.z - z) * (t.z - z) < r * r) { if (at) *at = V3{t.x, 0, t.z}; return d; }
    }
    return nullptr;
}
bool skyline_depot_near(double x, double z, double r) {
    for (int i = 0; i < NSKYLINE; i++) {
        const SkyTier& t = SKYLINE[i];
        if (t.shape == TIER_DEPOT && (t.x - x) * (t.x - x) + (t.z - z) * (t.z - z) < r * r) return true;
    }
    return false;
}
const SkyTank* skyline_tank(int b) { for (int i = 0; i < NSKYLINE_TANK; i++) if (SKYLINE_TANK[i].building == b) return &SKYLINE_TANK[i]; return nullptr; }
bool skyline_kit(int b) { const SkyModel* m = skyline_model(b); return m && m->kind >= MODEL_KIT; }
static bool riverview(int b) { const SkyModel* m = skyline_model(b); return m && (m->kind == MODEL_RIVERVIEW || m->kind == MODEL_PAIR_O_CHUTES); }
bool skyline_sheer(int b) { return riverview(b); }
bool skyline_finest(int b) { const SkyModel* m = skyline_model(b); return m && (m->kind >= MODEL_KIT || riverview(b)); }
double skyline_nearer(int b) { for (int i = 0; i < NSKYLINE_NEARER; i++) if (SKYLINE_NEARER[i].building == b) return SKYLINE_NEARER[i].near; return 0; }
static bool in_parts(int b) { const SkyModel* m = skyline_model(b); return m && m->kind == MODEL_RIVERVIEW; }      // (so much of it that the model itself is made in parts)
static void form_into(MeshBuilder& mb, MeshBuilder* rooms, V3 anchor, bool close, int building, double sink, V3 toTrack);
int skyline_pieces(int b) { return in_parts(b) ? RIVERVIEW_PIECES : 2; }
void skyline_piece(MeshBuilder& mb, int b, int k, bool finest, V3 anchor, double sink, V3 toTrack) {
    const V3 at = skyline_position(b), c = V3{at.x, anchor.y, at.z} - anchor;
    if (in_parts(b)) { const int first = mb.io.n / 3; riverview_model(mb, skyline_model(b)->kind, c, finest ? 2 : 1, k); snow_marks(mb, first); return; }
    if (k) { snow_marks(mb); return; }                        // (where snow lies on it in winter: snow.h)
    SmokeNotes notes(b);                                      // (its chimneys tell what comes out of them as they are built: smoke.h)
    if (!finest) { form_into(mb, nullptr, anchor, true, b, sink, toTrack); return; }
    if (riverview(b)) { riverview_model(mb, skyline_model(b)->kind, c, 2, 0); return; }
    for (int i = 0; i < NSKYLINE; i++) if (SKYLINE[i].building == b) { const SkyModel& md = *skyline_model(b); kit_model(mb, md.kind - MODEL_KIT, V3{SKYLINE[i].x, anchor.y, SKYLINE[i].z} - anchor, md.ex, md.ez, KIT_CLOSE, m_max(3.0, sink + 0.5)); break; }
}
int skyline_hours(int b, int form) {
    static int of[2] = {-2, -2};                              // the two that do: the park and its parachute tower
    if (of[0] == -2) { of[0] = of[1] = -1; for (int i = 0; i < NSKYLINE_MODEL; i++) for (int k = 0; k < 2; k++) if (SKYLINE_MODEL[i].kind == (k ? MODEL_PAIR_O_CHUTES : MODEL_RIVERVIEW)) of[k] = SKYLINE_MODEL[i].building; }
    return b == of[0] ? riverview_hours(MODEL_RIVERVIEW, form) : b == of[1] ? riverview_hours(MODEL_PAIR_O_CHUTES, form) : 0;
}
int skyline_moving(int b) { const SkyModel* m = skyline_model(b); return m ? riverview_moving(m->kind) : 0; }
void skyline_moving_build(int b, Mesh* out) { riverview_moving_build(skyline_model(b)->kind, out); }
int skyline_moving_at(int b, int day, double clock, V3 eye, SkyPart* out) { return riverview_moving_at(skyline_model(b)->kind, day, clock, eye, out); }
bool skyline_kit_station_near(double x, double z, double r) {
    for (int i = 0; i < NSKYLINE; i++) {
        const SkyTier& t = SKYLINE[i]; if ((t.x - x) * (t.x - x) + (t.z - z) * (t.z - z) > r * r) continue;
        const SkyModel* m = skyline_model(t.building); if (m && m->kind >= MODEL_KIT && (KIT_BUILDING[m->kind - MODEL_KIT].flags & KIT_STATION)) return true;
    }
    return false;
}
int skyline_in_kit(double x, double z, double over) {
    for (int i = 0; i < NSKYLINE_MODEL; i++) {
        const SkyModel& md = SKYLINE_MODEL[i]; if (md.kind < MODEL_KIT) continue;
        int t = 0; while (t < NSKYLINE && SKYLINE[t].building != md.building) t++;
        const double dx = x - SKYLINE[t].x, dz = z - SKYLINE[t].z; if (dx * dx + dz * dz > 400.0 * 400.0) continue;
        const double lx = dx * md.ex + dz * md.ez, lz = dz * md.ex - dx * md.ez; const KitBuilding& kb = KIT_BUILDING[md.kind - MODEL_KIT];
        for (int m = kb.mass; m < kb.mass + kb.nmass; m++) {
            const KitMass& ma = KIT_MASS[m]; if (ma.y0 > 1 || ma.y1 <= over) continue; bool odd = false;
            for (int f = ma.face; f < ma.face + ma.nface; f++) { const KitFace& w = KIT_FACE[f]; if ((w.az > lz) != (w.bz > lz) && lx < w.ax + (w.bx - w.ax) * (lz - w.az) / (w.bz - w.az)) odd = !odd; }
            if (odd) return md.building;
        }
    }
    return -1;
}
// ---- The plan of each landmark as it is modelled (skyline.h, skyline_room) ----
struct Plan { float x0, z0, cell; short nx, nz; int first; };      // its squares, row by row from its north-west corner, a bit each in PLAN_BITS
static Plan PLAN[SKYLINE_MAX]; static Vec<u32> PLAN_BITS; static u32 PLAN_NEAR[1024];      // (the last: a bit for every 128 m of the country that some plan comes within PLAN_MOST of, by a hash: nearly every place asked about has none)
const double PLAN_OVER = 2.2, PLAN_MOST = 16, PLAN_FIELD = 128;
static u32 plan_field(int i, int j) { return ((u32)i * 73856093u ^ (u32)j * 19349663u) & 32767u; }
// Taken once from its far form, whose corners are given from `at`, its place on its ground: all that lies over a place there, be it a roof, a deck or a canopy. (What stands upright covers nothing.)
static void plan_take(int b, V3 at, const MeshBuilder& mb) {
    if (b < 0 || b >= SKYLINE_MAX || PLAN[b].cell > 0) return;
    Plan& P = PLAN[b]; double lo[2] = {1e9, 1e9}, hi[2] = {-1e9, -1e9}; P.cell = 1;
    auto over = [&](int t, V3* p) {
        for (int k = 0; k < 3; k++) { const float* q = mb.v[(int)mb.io[t + k]].p; p[k] = {q[0], q[1], q[2]}; }
        if (m_min(p[0].y, m_min(p[1].y, p[2].y)) < PLAN_OVER) return false;
        const V3 n = cross(p[1] - p[0], p[2] - p[0]); return n.y * n.y > 0.04 * dot(n, n);
    };
    V3 p[3]; for (int t = 0; t + 2 < mb.io.n; t += 3) if (over(t, p)) for (int k = 0; k < 3; k++) { lo[0] = m_min(lo[0], p[k].x); hi[0] = m_max(hi[0], p[k].x); lo[1] = m_min(lo[1], p[k].z); hi[1] = m_max(hi[1], p[k].z); }
    if (lo[0] > hi[0]) return;
    P.cell = (float)m_max(1.0, m_max(hi[0] - lo[0], hi[1] - lo[1]) / 200); P.x0 = (float)(at.x + lo[0]); P.z0 = (float)(at.z + lo[1]);
    P.nx = (short)((hi[0] - lo[0]) / P.cell + 1); P.nz = (short)((hi[1] - lo[1]) / P.cell + 1); P.first = PLAN_BITS.n; for (int k = 0; k < (P.nx * P.nz + 31) / 32; k++) PLAN_BITS.push(0u);
    for (int t = 0; t + 2 < mb.io.n; t += 3) {
        if (!over(t, p)) continue;
        double x[3], z[3]; for (int k = 0; k < 3; k++) { x[k] = (p[k].x - lo[0]) / P.cell - 0.5; z[k] = (p[k].z - lo[1]) / P.cell - 0.5; }      // (in squares, from the middle of the first)
        const int j0 = (int)m_max(0, -m_floor(-m_min(z[0], m_min(z[1], z[2])))), j1 = (int)m_min(P.nz - 1, m_floor(m_max(z[0], m_max(z[1], z[2]))));
        for (int j = j0; j <= j1; j++) {
            double a = 1e9, e = -1e9; for (int k = 0; k < 3; k++) { const int q = (k + 1) % 3; if ((z[k] <= j) == (z[q] <= j)) continue; const double u = x[k] + (x[q] - x[k]) * (j - z[k]) / (z[q] - z[k]); a = m_min(a, u); e = m_max(e, u); }
            for (int i = (int)m_max(0, -m_floor(-a)); i <= e && i < P.nx; i++) { const int c = j * P.nx + i; PLAN_BITS[P.first + c / 32] |= 1u << (c & 31); }
        }
    }
    for (int j = (int)m_floor((P.z0 - PLAN_MOST) / PLAN_FIELD); j <= (int)m_floor((P.z0 + P.nz * P.cell + PLAN_MOST) / PLAN_FIELD); j++)
        for (int i = (int)m_floor((P.x0 - PLAN_MOST) / PLAN_FIELD); i <= (int)m_floor((P.x0 + P.nx * P.cell + PLAN_MOST) / PLAN_FIELD); i++) { const u32 f = plan_field(i, j); PLAN_NEAR[f / 32] |= 1u << (f & 31); }
}
double skyline_room(double x, double z, double most, int* building) {
    const u32 f = plan_field((int)m_floor(x / PLAN_FIELD), (int)m_floor(z / PLAN_FIELD)); if (!(PLAN_NEAR[f / 32] >> (f & 31) & 1)) return most;
    double room = m_min(most, PLAN_MOST); const double asked = room;
    for (int b = 0; b < SKYLINE_MAX; b++) {
        const Plan& P = PLAN[b]; if (!P.nx) continue;
        const double u = x - P.x0, v = z - P.z0, c = P.cell; if (u < -room || v < -room || u > P.nx * c + room || v > P.nz * c + room) continue;
        const int i0 = (int)m_max(0, m_floor((u - room) / c)), i1 = (int)m_min(P.nx - 1, m_floor((u + room) / c)), j0 = (int)m_max(0, m_floor((v - room) / c)), j1 = (int)m_min(P.nz - 1, m_floor((v + room) / c));
        for (int j = j0; j <= j1; j++) for (int i = i0; i <= i1; i++) {
            const int k = j * P.nx + i; if (!(PLAN_BITS[P.first + k / 32] >> (k & 31) & 1)) continue;
            const double dx = m_max(0, m_abs(u - (i + 0.5) * c) - c / 2), dz = m_max(0, m_abs(v - (j + 0.5) * c) - c / 2), d = m_sqrt(dx * dx + dz * dz); if (d < room) { room = d; if (building) *building = b; }
        }
    }
    return room < asked ? room : most;
}
Mesh skyline_build_close(V3 anchor, int b, double sink) { MeshBuilder mb; if (skyline_finest(b)) for (int k = 0; k < skyline_pieces(b); k++) skyline_piece(mb, b, k, true, anchor, sink); return mb.finish(); }
Mesh skyline_build(V3 anchor, bool close, int building, double sink, V3 toTrack, Mesh* interior) {
    MeshBuilder mb, rooms; if (close && !interior && building >= 0) { for (int k = 0; k < skyline_pieces(building); k++) skyline_piece(mb, building, k, false, anchor, sink, toTrack); return mb.finish(); }
    { SmokeNotes notes(building); form_into(mb, interior ? &rooms : nullptr, anchor, close, building, sink, toTrack); }
    if (interior) *interior = rooms.finish();
    if (!close) plan_take(building, anchor, mb);              // (what ground it covers: skyline_room)
    snow_marks(mb);
    return mb.finish();
}
// The model of one landmark, or (building -1) of them all, tier by tier. rooms: what of a depot or a church is seen through its windows, if that is asked for.
static void form_into(MeshBuilder& mb, MeshBuilder* rooms, V3 anchor, bool close, int building, double sink, V3 toTrack) {
    for (int i = 0; i < NSKYLINE; i++) {
        const SkyTier& t = SKYLINE[i];
        if (building >= 0 && t.building != building) continue;
        if (t.smoke) smoke_from(V3{t.x, anchor.y + t.y1, t.z} - anchor, t.ew * 0.38, t.smoke);
        if (t.shape == TIER_BALLPARK) { wrigley_model(mb, anchor, close); continue; }
        if (t.shape == TIER_TERMINAL) {
            terminal_model(mb, t, V3{t.x, anchor.y, t.z} - anchor, close, t.y0 < 0.5 && (close || sink > 0.5) ? m_max(close ? 4.0 : 0.0, sink + 0.5) : 0);
            continue;
        }
        if (t.shape == TIER_GASHOLDER || t.shape == TIER_GASTANK) {
            gasholder_model(mb, t, V3{t.x, anchor.y, t.z} - anchor, close, t.y0 < 0.5 && (close || sink > 0.5) ? m_max(close ? 4.0 : 0.0, sink + 0.5) : 0, i);
            continue;
        }
        if (t.shape == TIER_WATERTOWER && skyline_water(t.building)) {
            watertower_model(mb, t, *skyline_water(t.building), V3{t.x, anchor.y, t.z} - anchor, close, t.y0 < 0.5 && (close || sink > 0.5) ? m_max(close ? 2.0 : 0.0, sink + 0.5) : 0);
            continue;
        }
        if (t.shape == TIER_MODEL && skyline_model(t.building)) {
            const SkyModel& md = *skyline_model(t.building); const double ft = t.y0 < 0.5 && (close || sink > 0.5) ? m_max(close ? 3.0 : 0.0, sink + 0.5) : 0;
            const V3 mc = V3{t.x, anchor.y, t.z} - anchor;
            if (md.kind >= MODEL_KIT) kit_model(mb, md.kind - MODEL_KIT, mc, md.ex, md.ez, close ? KIT_NEAR : KIT_FAR, ft);
            else if (md.kind == MODEL_MART || md.kind == MODEL_AUDITORIUM) mart_auditorium_model(mb, t, md, mc, close, ft);
            else if (md.kind == MODEL_PITTSFIELD || md.kind == MODEL_CARBIDE) loop_towers_model(mb, t, md, mc, close, ft);
            else if (md.kind == MODEL_GRANADA || md.kind == MODEL_UPTOWN_THEATRE) theatres_model(mb, t, md, mc, close, ft);
            else if (md.kind == MODEL_EDGEWATER || md.kind == MODEL_NASH) edgewater_nash_model(mb, t, md, mc, close, ft);
            else if (md.kind == MODEL_OSCAR_MAYER) oscar_mayer_model(mb, t, md, mc, close, ft);
            else if (md.kind == MODEL_FIELD_GARDENS) field_gardens_model(mb, t, md, mc, close, ft);
            else if (md.kind == MODEL_BRYN_MAWR || md.kind == MODEL_BELLE_SHORE) bryn_mawr_model(mb, t, md, mc, close, ft);
            else if (md.kind == MODEL_WRIGLEY || md.kind == MODEL_JEWELERS) river_towers_model(mb, t, md, mc, close, ft);
            else if (md.kind == MODEL_TRIBUNE || md.kind == MODEL_PALMOLIVE) michigan_towers_model(mb, t, md, mc, close, ft);
            else if (md.kind == MODEL_BOARD_OF_TRADE || md.kind == MODEL_CHICAGO_TEMPLE || md.kind == MODEL_LASALLE_WACKER) lasalle_towers_model(mb, t, md, mc, close, ft);
            else if (md.kind == MODEL_STRAUS) straus_model(mb, t, md, mc, close, ft);
            else if (md.kind == MODEL_VIC_THEATRE || md.kind == MODEL_BELMONT_SHEFFIELD) belmont_model(mb, t, md, mc, close, ft);
            else if (md.kind == MODEL_WILSON_SHOPS || md.kind == MODEL_SHERIDAN_PLAZA) wilson_model(mb, t, md, mc, close, ft);
            else if (md.kind == MODEL_HARRISON_SHOPS) harrison_model(mb, t, md, mc, close, ft);
            else if (md.kind == MODEL_HOWARD_THEATRE || md.kind == MODEL_NORSHORE) howard_theatres_model(mb, t, md, mc, close, ft);
            else if (md.kind == MODEL_BROADWAY_ARMORY) armory_model(mb, t, md, mc, close, ft);
            else if (md.kind == MODEL_FIELD_BUILDING || md.kind == MODEL_ONE_LASALLE) field_onelasalle_model(mb, t, md, mc, close, ft);
            else if (md.kind == MODEL_FOREMAN || md.kind == MODEL_BANKERS) foreman_bankers_model(mb, t, md, mc, close, ft);
            else if (md.kind == MODEL_CIVIC_OPERA || md.kind == MODEL_MORRISON) opera_morrison_model(mb, t, md, mc, close, ft);
            else if (md.kind == MODEL_MATHER || md.kind == MODEL_FURNITURE_MART) mather_furniture_model(mb, t, md, mc, close, ft);
            else if (md.kind == MODEL_WIRT_DEXTER || md.kind == MODEL_ISABELLA) dexter_isabella_model(mb, t, md, mc, close, ft);
            else if (md.kind == MODEL_MCJUNKIN) mcjunkin_model(mb, t, md, mc, close, ft);
            else if (md.kind == MODEL_SEWAGE_WORKS) sewage_works_model(mb, t, md, mc, close, ft);
            else if (md.kind == MODEL_NAVY_CAMPS) navy_camps_model(mb, t, md, mc, close, ft);
            else if (md.kind == MODEL_NILES_HIGH || md.kind == MODEL_SEARLE) skokie_model(mb, t, md, mc, close, ft);
            else if (md.kind == MODEL_HOLY_NAME) holy_name_model(mb, t, md, mc, close, ft);
            else if (md.kind == MODEL_MKE_CITY_HALL || md.kind == MODEL_WIS_TELEPHONE || md.kind == MODEL_WIS_TOWER) milwaukee_towers1_model(mb, t, md, mc, close, ft);
            else if (md.kind == MODEL_SCHROEDER || md.kind == MODEL_GAS_LIGHT || md.kind == MODEL_GESU) milwaukee_towers2_model(mb, t, md, mc, close, ft);
            else if (md.kind == MODEL_RIVERVIEW || md.kind == MODEL_PAIR_O_CHUTES) riverview_model(mb, md.kind, mc, close ? 1 : 0, 0);
            else if (md.kind >= MODEL_DYCHE) evanston_model(mb, t, md, mc, close, ft);
            else uptown_model(mb, t, md, mc, close, ft);
            continue;
        }
        if (t.shape == TIER_CHURCH && skyline_church_model(t.building)) {
            church_model(mb, t, *skyline_church_model(t.building), V3{t.x, anchor.y, t.z} - anchor, close, t.y0 < 0.5 && (close || sink > 0.5) ? m_max(close ? 3.0 : 0.0, sink + 0.5) : 0,
                         close ? rooms : nullptr);
            continue;
        }
        if (t.shape == TIER_CAMPUS && skyline_campus(t.building)) {
            campus_model(mb, t, *skyline_campus(t.building), V3{t.x, anchor.y, t.z} - anchor, close, t.y0 < 0.5 && (close || sink > 0.5) ? m_max(close ? 2.0 : 0.0, sink + 0.5) : 0);
            continue;
        }
        if (t.shape == TIER_DEPOT && skyline_depot(t.building)) {
            depot_model(mb, t, *skyline_depot(t.building), V3{t.x, anchor.y, t.z} - anchor, close, toTrack, t.y0 < 0.5 && (close || sink > 0.5) ? m_max(close ? 4.0 : 0.0, sink + 0.5) : 0, close ? rooms : nullptr);
            continue;
        }
        // (a floodlit top or a beacon comes on when it is properly dark, not with the first lamps of dusk:
        // lit at the first trace of evening, the tops stood out gold against a sky still light)
        Col wall = {t.wall[0], t.wall[1], t.wall[2], (u8)(t.lit ? 150 : 255)};
        V3 c = V3{t.x, anchor.y, t.z} - anchor;                         // every tier on the ground its building's anchor stands on
        double hx = t.ew / 2, hz = t.ns / 2;
        // A roof over a long plan: hipped (its ridge along the longer side, the hips at 45 degrees in plan), gabled (the ridge
        // the plan's whole length, upright gable ends; or across the plan, along its shorter side, as a pediment over a
        // portico's front has it) or a mansard (steep sides to a flat top)
        const bool across = t.shape == TIER_GABLE_ACROSS;
        const bool hip = t.shape == TIER_HIP, gable = t.shape == TIER_GABLE || across, mansard = t.shape == TIER_MANSARD, roofed = hip || gable || mansard;
        int sides = t.shape == TIER_BOX || t.shape == TIER_PYRAMID || t.shape == TIER_SPIRE || t.shape == TIER_DEPOT || t.shape == TIER_TERMINAL || roofed ? 4 : t.shape == TIER_OCTAGON ? 8 : 12;
        bool taper = t.shape == TIER_PYRAMID || t.shape == TIER_SPIRE || roofed, dome = t.shape == TIER_DOME;
        double topx = 0.02, topz = 0.02;                                // the plan's share left at a tapering tier's head, east-west and north-south
        if (hip || gable) { if ((t.ew >= t.ns) != across) topx = gable ? 1.0 : m_max(0.02, (t.ew - t.ns) / t.ew); else topz = gable ? 1.0 : m_max(0.02, (t.ns - t.ew) / t.ns); }
        if (mansard) { const double in = m_min(0.42 * (t.y1 - t.y0), 0.28 * m_min(t.ew, t.ns)); topx = (t.ew - 2 * in) / t.ew; topz = (t.ns - 2 * in) / t.ns; }
        auto ring2 = [&](int k, double y, double fx, double fz) {
            double a = 2 * PI * (k + 0.5) / sides, r = sides == 4 ? 1.41421356 : 1.0 / m_cos(PI / sides);
            return c + V3{hx * fx * r * m_cos(a), y, hz * fz * r * m_sin(a)};
        };
        auto ring = [&](int k, double y, double f) { return ring2(k, y, f, f); };
        // A building goes down into whatever ground it stands on: close to, 4 m at least, and as far as the ground falls
        // away under it (sink) near and far
        double foot = t.y0 < 0.5 && (close || sink > 0.5) ? -m_max(close ? 4.0 : 0.0, sink + 0.5) : t.y0;
        int levels = dome ? 5 : 1;
        for (int l = 0; l < levels; l++) {
            double u0 = (double)l / levels, u1 = (double)(l + 1) / levels;
            double y0 = (l == 0 ? foot : t.y0) + (t.y1 - (l == 0 ? foot : t.y0)) * (dome ? m_sin(u0 * PI / 2) : u0), y1 = t.y0 + (t.y1 - t.y0) * (dome ? m_sin(u1 * PI / 2) : u1);
            double f0 = dome ? m_cos(u0 * PI / 2) : 1, f1 = dome ? m_cos(u1 * PI / 2) : taper ? 0.02 : 1;
            for (int k = 0; k < sides; k++) {
                V3 a = ring(k, y0, f0), b = ring(k + 1, y0, f0), b1 = taper ? ring2(k + 1, y1, topx, topz) : ring(k + 1, y1, f1), a1 = taper ? ring2(k, y1, topx, topz) : ring(k, y1, f1);
                V3 n = normalize(cross(b - a, a1 - a));
                V3 mid = (a + b) * 0.5 - c; mid.y = 0;
                if (dot(n, mid) < 0) { mb.quad(b, a, a1, b1, scale(wall, 0.86 + 0.14 * hash2(i, k))); n = n * -1.0; }
                else mb.quad(a, b, b1, a1, scale(wall, 0.86 + 0.14 * hash2(i, k)));
                // windows: two storeys to a row, on plain upright faces wide and tall enough to show them
                double w = length(b - a), h = t.y1 - t.y0;
                if (taper || dome) continue;
                V3 along = (b - a) * (1 / w);
                if (close) {
                    // Close to: a window to every storey and every bay, a cornice at the head of each tier, and
                    // on a business building a darker street front with shop windows under a band course.
                    // Storey height 3.8 m and bays of about 2.9 m are general for these buildings.
                    V3 out = n * 0.32, upv = {0, 1, 0};
                    double base = c.y + t.y0;
                    if (h > 3) { V3 p = a + out; p.y = base + h - 1.1; mb.quad(p, p + along * w, p + along * w + upv * 1.1, p + upv * 1.1, scale(wall, 1.12)); }
                    if (t.lit || w < 5 || h < 5) continue;
                    double first = 0;
                    if (t.shops && t.y0 < 0.5 && h > 12) {
                        first = 6.2;
                        V3 p = a + out; p.y = base;
                        mb.quad(p, p + along * w, p + along * w + upv * 5.4, p + upv * 5.4, scale(wall, 0.62));
                        V3 q = a + out * 1.5; q.y = base + 5.4; mb.quad(q, q + along * w, q + along * w + upv * 0.7, q + upv * 0.7, scale(wall, 1.10));
                        int bays = (int)(w / 5.2); double bw = w / (bays > 0 ? bays : 1);
                        for (int q2 = 0; q2 < bays; q2++) {
                            double hsh = hash2(i * 57 + k, q2 * 13 + t.building);
                            Col shop = {(u8)(34 + 30 * hsh), (u8)(38 + 30 * hsh), (u8)(42 + 28 * hsh), (u8)(m_clamp(0.02 + 0.9 * hsh, 0, 1) * 255)};
                            V3 s0 = a + along * (q2 * bw + bw * 0.12) + out * 2.0; s0.y = base + 0.7;
                            mb.quad(s0, s0 + along * (bw * 0.76), s0 + along * (bw * 0.76) + upv * 3.6, s0 + upv * 3.6, shop);
                        }
                    }
                    int cols = (int)(w / 2.9), rows = (int)((h - first - 1.3) / 3.8);
                    if (cols < 1 || rows < 1) continue;
                    double cw = w / cols;
                    for (int r = 0; r < rows; r++)
                        for (int q = 0; q < cols; q++) {
                            double hsh = hash2(i * 131 + k * 17 + r, q * 7 + t.building);
                            Col pane = {(u8)(t.wall[0] * 0.36), (u8)(t.wall[1] * 0.40), (u8)(t.wall[2] * 0.46), (u8)(m_clamp(0.10 + 1.6 * hsh, 0, 1) * 255)};
                            V3 p = a + along * (q * cw + cw * 0.24) + out; p.y = base + first + r * 3.8 + 1.0;
                            V3 e = along * (cw * 0.52);
                            mb.quad(p, p + e, p + e + upv * 2.1, p + upv * 2.1, pane);
                        }
                    continue;
                }
                if (t.lit || w < 9 || h < 9) continue;
                int cols = (int)(w / 4.6), rows = (int)(h / 7.6);
                double cw = w / cols;
                for (int r = 0; r < rows; r++)
                    for (int q = 0; q < cols; q++) {
                        double hsh = hash2(i * 131 + k * 17 + r, q * 7 + t.building);
                        Col pane = {(u8)(t.wall[0] * 0.42), (u8)(t.wall[1] * 0.45), (u8)(t.wall[2] * 0.50), (u8)(m_clamp(0.10 + 1.6 * hsh, 0, 1) * 255)};
                        V3 p = a + along * (q * cw + cw * 0.22) + n * 0.25; p.y = c.y + t.y0 + r * 7.6 + 1.6;
                        V3 e = along * (cw * 0.56), up = {0, 5.4, 0};
                        mb.quad(p, p + e, p + e + up, p + up, pane);
                    }
            }
        }
        if ((!taper && !dome) || mansard) {                                       // the roof (a mansard's flat top)
            u32 v = mb.vert(c + V3{0, t.y1, 0}, V3{0, 1, 0}, scale(wall, 0.7));
            for (int k = 0; k <= sides; k++) mb.vert(mansard ? ring2(k, t.y1, topx, topz) : ring(k, t.y1, 1), V3{0, 1, 0}, scale(wall, 0.7));
            for (int k = 0; k < sides; k++) mb.tri(v, v + 2 + (u32)k, v + 1 + (u32)k);
        }
        // A block carried clear of the ground, with none of its building's others under its middle (Gunsaulus Hall, over the
        // Illinois Central's tracks), is closed beneath.
        if (!taper && !dome && t.y0 >= 0.5) {
            bool borne = false;
            for (int j = 0; j < NSKYLINE && !borne; j++) {
                const SkyTier& u = SKYLINE[j];
                borne = u.building == t.building && u.y0 < t.y0 && u.ew * u.ns > 4 && m_abs(u.x - t.x) < u.ew / 2 && m_abs(u.z - t.z) < u.ns / 2;
            }
            if (!borne) {
                u32 v = mb.vert(c + V3{0, t.y0, 0}, V3{0, -1, 0}, scale(wall, 0.55));
                for (int k = 0; k <= sides; k++) mb.vert(ring(k, t.y0, 1), V3{0, -1, 0}, scale(wall, 0.55));
                for (int k = 0; k < sides; k++) mb.tri(v, v + 1 + (u32)k, v + 2 + (u32)k);
            }
        }
    }
}
