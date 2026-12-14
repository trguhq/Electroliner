#include "sim.h"

static Sim* g;
Sim& sim_get() { return *g; }

static const V3 SUN = {-0.42, 0.74, 0.52};      // from the south-west, mid afternoon
static const double FOG_K = 1.0 / 1700.0;

static Mesh build_sky() {
    MeshBuilder mb;
    const int NA = 24, NE = 10;
    Col horizon = rgb(0.74, 0.80, 0.86), zenith = rgb(0.27, 0.46, 0.76);
    for (int e = 0; e <= NE; e++)
        for (int a = 0; a <= NA; a++) {
            double el = -0.35 + (PI / 2 + 0.35) * e / NE, az = 2 * PI * a / NA;
            double t = m_clamp(el / (PI / 2), 0, 1);
            t = 1 - (1 - t) * (1 - t) * (1 - t);
            Col c = rgb(horizon.r / 255.0 + (zenith.r - horizon.r) / 255.0 * t,
                        horizon.g / 255.0 + (zenith.g - horizon.g) / 255.0 * t,
                        horizon.b / 255.0 + (zenith.b - horizon.b) / 255.0 * t);
            mb.vert(V3{m_cos(el) * m_cos(az), m_sin(el), m_cos(el) * m_sin(az)} * 50.0, V3{0, 1, 0}, c);
        }
    for (int e = 0; e < NE; e++)
        for (int a = 0; a < NA; a++) {
            u32 i = (u32)(e * (NA + 1) + a);
            mb.tri(i, i + 1, i + NA + 2); mb.tri(i, i + NA + 2, i + NA + 1);
        }
    return mb.finish();
}

void sim_init() {
    g = (Sim*)el_alloc(sizeof(Sim));
    memset((void*)g, 0, sizeof(Sim));
    world_init(g->world, route_howard_dempster);
    g->train.s = TRAIN_LENGTH + 4;
    g->train.lever = -1;
    train_build(g->meshes);
    g->sky = build_sky();
    world_update(g->world, g->train.s, 0);
}

void sim_key(int key, int down) {
    if (key == KEY_POWER) g->keyPower = down != 0;
    if (key == KEY_BRAKE) g->keyBrake = down != 0;
    if (!down) return;
    if (key == KEY_EMERGENCY) { g->train.emergency = true; g->train.lever = -1; }
    if (key == KEY_CAMERA) g->camera = (g->camera + 1) % CAM_COUNT;
    if (key == KEY_RESET) { g->train.s = TRAIN_LENGTH + 4; g->train.v = 0; g->train.lever = -1; world_update(g->world, g->train.s, 0); }
}

void sim_step(double dt) {
    Train& t = g->train;
    if (g->keyPower) t.lever = m_min(t.lever + 0.7 * dt, 1);
    if (g->keyBrake) t.lever = m_max(t.lever - 0.7 * dt, -1);
    const RouteData& rd = *g->world.route;
    for (double left = dt; left > 1e-9;) {              // fixed small steps keep the physics stable
        double h = left > 1.0 / 120 ? 1.0 / 120 : left;
        train_step(t, rd, h);
        left -= h;
    }
    world_update(g->world, t.s, 1);
    float* H = g->hud;
    H[HUD_SPEED] = (float)t.v; H[HUD_S] = (float)t.s; H[HUD_LENGTH] = (float)route_length(rd);
    H[HUD_GRADE] = (float)t.grade; H[HUD_LEVER] = (float)t.lever; H[HUD_ACCEL] = (float)t.accel;
    H[HUD_SECTIONS] = (float)g->world.loadedCount; H[HUD_CAMERA] = (float)g->camera;
    H[HUD_EMERGENCY] = t.emergency ? 1 : 0;
    double next = -1;
    for (int i = 0; i < rd.nstops; i++)
        if (rd.stops[i].s > t.s + 1) { next = rd.stops[i].s - t.s; break; }
    H[HUD_NEXT_STOP] = (float)next;
}

struct View { V3 eye, r, u, b; };

static void draw(const View& v, const Mesh& m, const Placement& p, bool blend, int flags = 0) {
    int count = blend ? m.nBlend : m.nOpaque;
    if (!m.id || !count) return;
    float xf[22];
    V3 ax[3] = {p.x, p.y, p.z}, d = p.o - v.eye;      // the subtraction is where precision matters
    for (int c = 0; c < 3; c++) {
        xf[c * 4] = (float)dot(v.r, ax[c]); xf[c * 4 + 1] = (float)dot(v.u, ax[c]); xf[c * 4 + 2] = (float)dot(v.b, ax[c]); xf[c * 4 + 3] = 0;
    }
    xf[12] = (float)dot(v.r, d); xf[13] = (float)dot(v.u, d); xf[14] = (float)dot(v.b, d); xf[15] = 1;
    V3 up = {0, 1, 0};
    for (int c = 0; c < 3; c++) { xf[16 + c] = (float)dot(SUN, ax[c]) / (float)length(SUN); xf[19 + c] = (float)dot(up, ax[c]); }
    gfx_draw(m.id, xf, blend ? m.nOpaque : 0, count, flags | (blend ? DRAW_BLEND : 0));
}

void sim_draw(int w, int h) {
    const RouteData& rd = *g->world.route;
    const Train& t = g->train;
    // camera
    V3 eye, look;
    if (g->camCustom) {
        Frame f = route_frame(rd, t.s - g->camS);
        eye = f.p + f.r * g->camR + V3{0, g->camH, 0};
        look = route_frame(rd, t.s - g->lookS).p + V3{0, g->lookH, 0};
    } else if (g->camera == CAM_BROAD) {
        Frame f = route_frame(rd, t.s - TRAIN_LENGTH / 2);
        eye = f.p + f.r * -31.0 + V3{0, 2.4, 0};
        look = f.p + V3{0, 2.2, 0};
    } else if (g->camera == CAM_CAB) {
        Frame f = route_frame(rd, t.s - 1.6);
        eye = f.p + f.u * 2.55;
        look = route_frame(rd, t.s + 60).p + V3{0, 1.6, 0};
    } else if (g->camera == CAM_CHASE) {
        Frame f = route_frame(rd, t.s - TRAIN_LENGTH - 16);
        eye = f.p + f.r * 5.5 + V3{0, 5.2, 0};
        look = route_frame(rd, t.s + 15).p + V3{0, 1.5, 0};
    } else if (g->camera == CAM_SIDE) {
        Frame f = route_frame(rd, t.s + 13);
        eye = f.p + f.r * -12.0 + V3{0, 2.3, 0};
        look = route_frame(rd, t.s - 13).p + V3{0, 1.8, 0};
    } else if (g->camera == CAM_FRONT) {
        Frame f = route_frame(rd, t.s + 5.5);
        eye = f.p + f.r * -3.6 + V3{0, 1.9, 0};
        look = route_frame(rd, t.s - 5).p + V3{0, 2.1, 0};
    } else {
        Frame f = route_frame(rd, t.s - 150);
        eye = f.p + f.r * 60 + V3{0, 90, 0};
        look = route_frame(rd, t.s + 200).p;
    }
    View v;
    V3 fwd = normalize(look - eye);
    v.eye = eye; v.r = normalize(cross(fwd, V3{0, 1, 0})); v.u = cross(v.r, fwd); v.b = fwd * -1.0;

    float env[29];
    memset(env, 0, sizeof(env));
    double fovy = 55 * PI / 180, nearZ = 1.0, farZ = 9000, fl = 1 / m_tan(fovy / 2);
    env[0] = (float)(fl * h / w); env[5] = (float)fl; env[10] = (float)((farZ + nearZ) / (nearZ - farZ));
    env[11] = -1; env[14] = (float)(2 * farZ * nearZ / (nearZ - farZ));
    const float light[] = {0.85f, 0.80f, 0.70f, 0.36f, 0.42f, 0.52f, 0.22f, 0.21f, 0.18f, 0.74f, 0.80f, 0.86f, (float)FOG_K};
    for (int i = 0; i < 13; i++) env[16 + i] = light[i];
    gfx_begin(w, h, env);

    Placement id = {eye, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
    draw(v, g->sky, id, false, DRAW_SKY);

    struct Item { const Mesh* m; Placement p; double d; };
    Item items[96]; int n = 0;
    for (int i = 0; i < g->world.nsections; i++) {
        const Section& s = g->world.sections[i];
        if (!s.loaded) continue;
        Placement p = {s.anchor, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
        draw(v, s.mesh, p, false);
        if (n < 96) items[n++] = {&s.mesh, p, length(route_frame(rd, (i + 0.5) * SECTION_LEN).p - eye) + 1e4};
    }
    for (int i = 0; i < TRAIN_TRUCKS; i++) draw(v, g->meshes.truck, train_truck_placement(t, rd, i), false);
    for (int i = 1; i < TRAIN_TRUCKS - 1; i++) draw(v, g->meshes.gangway, train_truck_placement(t, rd, i), false);
    for (int i = 0; i < TRAIN_TRUCKS - 1; i++) {
        if (g->camera == CAM_CAB && i == 0) continue;       // the cab view looks out of the first body
        Placement p = train_body_placement(t, rd, i);
        draw(v, g->meshes.body[i], p, false);
        if (n < 96) items[n++] = {&g->meshes.body[i], p, length(p.o - eye)};   // glass sorts in front of ground decals
    }
    // blended pass, far to near (ground decals are offset so they always draw before glass)
    for (int i = 1; i < n; i++) {
        Item it = items[i]; int j = i - 1;
        while (j >= 0 && items[j].d < it.d) { items[j + 1] = items[j]; j--; }
        items[j + 1] = it;
    }
    for (int i = 0; i < n; i++) draw(v, *items[i].m, items[i].p, true);
    gfx_end();
}

void sim_frame(double dt, int w, int h) {
    if (dt > 0.1) dt = 0.1;
    sim_step(dt);
    sim_draw(w, h);
}
const float* sim_hud() { return g->hud; }
