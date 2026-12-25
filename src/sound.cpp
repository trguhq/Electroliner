// What can be heard: the simulator's account of every sound source for the page to synthesize
// (web/sound.js: FM voices and filtered noise). Nothing is played here. Each frame it fills
// g->snd: the player's own train (speed, power, brake, horn, bell, what it runs on), then the
// nearest other sources (trains, crossing bells, sirens, church bells), each with its distance
// from the ear, the way to it in the camera's frame (right, up, behind: the page places each
// sound around the listener by it), and its Doppler factor: the pitch a source is heard at, from
// how fast the distance between it and the ear is closing or opening.
#include "sim.h"
#include "freight_run.h"
#include "skyline.h"

const double SOUND_C = 343.0;                   // m/s, the speed of sound
struct Heard { int id; float d, rate; int seen; };
static Heard heard[64]; static int stamp;

// the Doppler factor of source `id`, now d metres off: its distance is remembered from frame to frame
static double doppler(int id, double d, double dt) {
    Heard* h = nullptr; Heard* old = &heard[0];
    for (Heard& e : heard) { if (e.id == id && e.seen >= stamp - 1) { h = &e; break; } if (e.seen < old->seen) old = &e; }
    if (!h) { h = old; h->id = id; h->d = (float)d; h->rate = 0; }                 // first heard: no shift yet
    else if (dt > 1e-4) {
        double r = m_clamp((d - h->d) / dt, -70.0, 70.0), k = m_min(dt / 0.12, 1.0);      // metres a second the gap opens (+) or closes (-), smoothed
        h->rate += (float)((r - h->rate) * k); h->d = (float)d;
    }
    h->seen = stamp;
    return SOUND_C / (SOUND_C + h->rate);
}

// A North Shore train's whistle for a grade crossing: two longs, a short and a long, begun a
// quarter of a minute off and the last held onto the crossing (the standard rule 14(l)).
static bool crossing_whistle(const SceneData& sc, double front, int dir, double v) {
    if (v < 4) return false;
    double best = 1e9;
    for (int i = 0; i < sc.ncross; i++) { double a = (sc.cross[i].s - front) * dir; if (a > -8 && a < best) best = a; }
    double tt = best / v;
    if (tt > 15) return false;
    double ph = 15 - tt;
    return ph < 2.6 || (ph > 3.6 && ph < 6.2) || (ph > 7.2 && ph < 8.0) || ph > 9.0;
}

// the way from the ear to p in the camera's frame: x right, y up, z behind; nothing at the ear itself
static void bearing(V3 p, V3 ear, V3 right, V3 up, V3 back, double out[3]) {
    V3 w = p - ear; double d = length(w);
    if (d < 0.5) { out[0] = out[1] = out[2] = 0; return; }
    w = w * (1.0 / d); out[0] = m_clamp(dot(w, right), -1.0, 1.0); out[1] = m_clamp(dot(w, up), -1.0, 1.0); out[2] = m_clamp(dot(w, back), -1.0, 1.0);
}

// The midnights the churches' clocks strike through their night silence: Christmas (1: then Joy to the World), the
// night nearest the winter solstice (2: then the Dance of the Sugar Plum Fairy) and the New Year (3: the chime alone);
// 0 any other time. Told from two minutes before that midnight (when its chime begins) through the hour after it.
static int midnight_piece(const Sim& S, bool leap) {
    int doy = S.dayOfYear;
    if (S.clock >= 86400 - 120) doy++;
    else if (S.clock >= 3600) return 0;
    if (doy == 359 + (leap ? 1 : 0)) return 1;
    if (doy == 1 || doy == 366 + (leap ? 1 : 0)) return 3;
    static int year = -1, day = 0;
    if (year != S.year) { year = S.year; day = ghost_season_day(S.year, 3) + 1; }
    return doy == day ? 2 : 0;
}

void sound_update(Sim& S, V3 ear, V3 right, V3 up, double dt) {
    const RouteData& rd = *S.world.route; const SceneData& sc = *S.world.scene; const Train& t = S.train;
    float* o = S.snd; stamp++;
    const V3 back = cross(right, up);
    for (int i = 0; i < SND_FLOATS; i++) o[i] = 0;
    double v = m_abs(t.v), len = S.freight ? freight_run_length(S.freight - 1) : S.ctaCars ? S.ctaCars * (CTA_CAR_L + CTA_CAR_GAP) : S.coachCars ? S.coachCars * (NSL_CAR_L + NSL_CAR_GAP) : TRAIN_LENGTH;
    bool inside = !S.freeCam && (S.camera == CAM_CAB || S.camera == CAM_COACH || S.camera == CAM_LOUNGE);
    // the player's train: heard from its nearest part
    double od = 1e9; V3 op = ear;
    for (int k = 0; k <= 4; k++) { Frame f = route_frame(rd, t.s - t.dir * len * k / 4.0); V3 q = f.p + V3{0, 1.5, 0}; double d = length(q - ear); if (d < od) { od = d; op = q; } }
    double mid = t.s - t.dir * len / 2;
    double bridge = 0;
    for (int i = 0; i < rd.nspans; i++) if (rd.spans[i].kind == SPAN_BRIDGE && mid > rd.spans[i].s0 - 10 && mid < rd.spans[i].s1 + 10) bridge = 1;
    Frame fa = route_frame(rd, mid - 12), fb = route_frame(rd, mid + 12);
    double turn = length(cross(fa.t, fb.t)), radius = turn > 1e-5 ? 24.0 / turn : 1e9;       // the curve under the train
    o[SND_N] = 0; o[SND_SPEED] = (float)v;
    o[SND_POWER] = (float)(t.emergency ? 0 : m_max(t.lever, 0.0)); o[SND_BRAKE] = (float)(t.emergency ? 1 : m_max(-t.lever, 0.0));
    o[SND_INSIDE] = inside ? 1 : 0; o[SND_HORN] = S.keyHorn ? 1 : 0; o[SND_BELL] = S.bell && !S.ctaCars ? 1 : 0;
    o[SND_KIND] = S.ctaCars ? 2 : S.coachCars || S.freight ? 1 : 0;      // (a freight makes the steel cars' sound for now)
    o[SND_OWN_DIST] = (float)(inside ? 0 : od);
    if (S.freeCam) { o[SND_SPEED] = o[SND_POWER] = o[SND_BRAKE] = o[SND_HORN] = o[SND_BELL] = 0; o[SND_OWN_DIST] = 1e6f; }      // (the free camera: no train of the player's to hear)
    if (!inside && od >= 1) { double b[3]; bearing(op, ear, right, up, back, b); o[SND_OWN_PAN] = (float)b[0]; o[SND_OWN_UP] = (float)b[1]; o[SND_OWN_BACK] = (float)b[2]; }      // (inside: heard all round)
    o[SND_STREET] = mid > ROUTE_STREET0 - 10 || world_track_paved(mid) ? 1.0f : 0.0f;
    o[SND_BRIDGE] = (float)bridge; o[SND_CURVE] = (float)m_clamp((220.0 - radius) / 160.0, 0.0, 1.0);
    o[SND_CARS] = (float)(S.freight ? 8 : S.ctaCars ? S.ctaCars : S.coachCars ? S.coachCars : 4); o[SND_ACCEL] = (float)t.accel; o[SND_EMERGENCY] = t.emergency ? 1 : 0;

    // the others: gathered, then the nearest kept. Those found by their place on the line are looked for about the ear's
    // place on it: the train's, or with the free camera the camera's (the parked train stands far off the map)
    const double es = S.freeCam ? S.freeS : t.s;
    struct Src { int id, kind; double d, dir[3], a; int flags; };
    Src all[96]; int n = 0;
    auto add = [&](int id, int kind, V3 p, double reach, double a, int flags) {
        double d = length(p - ear);
        if (d > reach || n >= 96) return;
        Src& s = all[n++]; s.id = id; s.kind = kind; s.d = d; s.a = a; s.flags = flags;
        bearing(p, ear, right, up, back, s.dir);
    };
    for (int k = 0; k < NSL_MAX_TRAINS && S.nsl.on; k++) {
        double f, tv, tl; int d;
        if (!nsl_train(S.nsl, k, f, d, tv, tl)) {
            V3 mp; double mv;      // (after 0.2.82) a freight on the yards' tracks: heard from its middle, its gong going while it moves
            if (nsl_on_move(S.nsl, k, &mp, &mv)) add(100 + k, SND_TRAIN, mp + V3{0, 1.5, 0}, 900, m_abs(mv), m_abs(mv) > 0.3 ? SND_F_BELL : 0);
            continue;
        }
        double m = f - d * tl / 2;
        if (m_abs(m - es) > 1500) continue;
        Frame fr = route_frame(rd, m); double lat = d < 0 ? route_southbound(rd, m) : 0; if (lat >= TRACK_ABSENT) lat = 0;
        int fl = S.nsl.trains[k].electro ? SND_F_HORN_TYPE : 0;
        if (crossing_whistle(sc, f, d, m_abs(tv))) fl |= SND_F_HORN;
        if ((f > ROUTE_STREET0 - 60 || world_track_paved(f)) && m_abs(tv) > 0.5) fl |= SND_F_BELL;                 // in Milwaukee's streets (and Greenleaf Avenue) the gong is kept going
        add(100 + k, SND_TRAIN, fr.p + fr.r * lat + V3{0, 1.5, 0}, 900, m_abs(tv), fl);
    }
    for (int k = 0; k < BRANCH_MAX_TRAINS; k++) {
        if (!branch_car_count(S.branches, k)) continue;
        add(200 + k, SND_TRAIN, branch_train_point(S.branches, k) + V3{0, 1.5, 0}, 900, m_abs(S.branches.trains[k].v), 0);
    }
    for (int k = 0; k < CTA_MAX_TRAINS && S.ctaOn; k++) {
        const CtaTrain& c = S.cta.trains[k];
        if (!c.live) continue;
        V3 p = cta_train_point(S.cta, rd, k);
        add(300 + k, SND_TRAIN, p + V3{0, 1.5, 0}, 700, m_abs(c.v), SND_F_CTA);
    }
    for (int i = 0; i < sc.ncross && i < MAX_CROSSINGS; i++) {
        if (!S.crossings[i].active || m_abs(sc.cross[i].s - es) > 900) continue;
        Frame fr = route_frame(rd, sc.cross[i].s);
        add(1000 + i, SND_CROSSING, fr.p + fr.r * 7.0 + V3{0, 3, 0}, 600, 1, 0);
    }
    if (S.traffic) for (int i = 0, nc = traffic_count(*S.traffic); i < nc; i++) {
        int k = traffic_siren(*S.traffic, i);
        if (!k || m_abs(traffic_car_s(*S.traffic, i) - es) > 900) continue;
        V3 fw; V3 p = traffic_car(*S.traffic, sc, i, fw);
        add(4000 + i, SND_SIREN, p + V3{0, 1.5, 0}, 700, k, 0);
    }
    // the landmark churches, as far as their bells carry (web/music.js rings them, and in December plays their music)
    const bool leap = (S.year % 4 == 0 && S.year % 100 != 0) || S.year % 400 == 0, december = S.dayOfYear >= 335 + (leap ? 1 : 0);
    const int midnight = midnight_piece(S, leap);
    for (int k = 0; k < NSKYLINE_CHURCH; k++) {
        const SkyChurch& c = SKYLINE_CHURCH[k]; V3 p = skyline_position(c.building);
        p.y = world_ground(rd, p.x, p.z) + c.belfry;
        add(5000 + k, SND_CHURCH, p, 3000, S.clock, (december ? 1 : 0) | (c.size << 1) | (S.dayOfYear << 6) | (midnight << 15) | (c.catholic << 17));
    }
    int m = 0;
    for (; m < SND_MAX && m < n; m++) {
        int b = m;
        for (int j = m + 1; j < n; j++) if (all[j].d < all[b].d) b = j;
        Src s = all[b]; all[b] = all[m]; all[m] = s;
        float* q = o + SND_HEAD + m * SND_W;
        q[0] = (float)s.id; q[1] = (float)s.kind; q[2] = (float)s.d; q[3] = (float)s.dir[0]; q[4] = (float)doppler(s.id, s.d, dt); q[5] = (float)s.a; q[6] = (float)s.flags;
        q[7] = (float)s.dir[1]; q[8] = (float)s.dir[2];
    }
    o[SND_N] = (float)m;
}
