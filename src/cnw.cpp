// The Chicago & North Western's freight trains (cnw.h).
//
// What ran, and what is ASSUMED. The C&NW had three lines in what the model shows: its old main line by the lake
// (Chicago, Evanston, Waukegan, Kenosha, Racine, Milwaukee), which carried its passenger trains and the freight of the
// towns along it; the "New Line", built from 1903 to 1912 to take the through freight clear of them (Proviso, Valley,
// Tower KO, Bain, St. Francis and on to Butler: chicagorailfan.com's account of what is now the Union Pacific's
// Milwaukee Subdivision: double track throughout until 1960, "signaled for normal left hand operation"), which runs
// beside the North Shore's Skokie Valley Route from the county line to South Upton and crosses it twice in Wisconsin;
// and the Skokie branch from Mayfair, the freight line of 1903, which joined the New Line at Valley and by 1950 was a
// secondary line (it handed the North Shore its coal at Oakton Street). The road's first F7s came in sets of three
// (4067 to 4084: an A unit, a B unit and a second A unit lettered C, 4,500 hp, from March to December 1949) and of two
// (4085 to 4102, A and C, from December 1949 to April 1950: thedieselshop.us's roster), for freight. No employees'
// timetable or dispatcher's sheet of 1950 was found, so everything else is ASSUMED:
//   - that F7s were what a train on these lines had in June 1950. The road was far from dieselized (its last steam ran
//     in 1956), and its 2-8-2s and 4-6-2s were still the usual power of a freight; sets of F3s and F7s worked the
//     through freights of its main routes first, and the New Line was one of those: a set of three there is likely
//     on some trains and a stretch on all of them. On the Skokie branch and on a way freight of the lake line a pair
//     of F7s is a stretch: those trains more likely had steam.
//   - how many trains: eighteen each way in the twenty-four hours over the New Line beside ours (nine until
//     0.3.26; the owner asked for more if it is realistic, and for the road's freight main between Proviso and
//     Butler that many is still believable: no count of the time has been found), three each way over the Skokie
//     branch (which go on over the New Line north of Valley, so that twenty-one each way pass in Wisconsin), two
//     way freights each way over the lake line in Illinois and Wisconsin beyond Evanston. On the lake line's own way
//     into the city, by Ravenswood Avenue to Clybourn, thirty-six each way: one passes every twenty minutes. That is no
//     count of its freights, which were few; it is less than half of what ran there, for it was above all the suburban
//     trains' line, and those are not modelled. The times are the same every day, spread over the day and the night;
//   - how long: a time freight 60 to 105 cars, a drag of coal and ore empties 75 to 110, a Skokie branch train 25 to
//     55, a way freight 10 to 28, a train into the city 12 to 45; and how fast: 40 to 45 mph, 30 to 33, 28 to 32, 30, 30 to 38;
//   - the cars: the kinds and paints of src/freight.h in shares fitted to each train, cars of a kind riding together
//     as they were switched; a different train every day.
// Left-hand running is the road's own practice and is kept: on double track each train is on the left-hand track.
//
// How they run. A train comes onto the map at the edge its course begins at, at its time, runs the course at its speed
// and leaves at the other edge; it is placed car by car on the course, each on its two truck centres, and only the
// vehicles that are on the map are there to be drawn. The day's trains are planned once so that no two are due on a
// length of track that their courses have in common (CNW_ZONES: the one track of the Skokie branch, the lengths where
// today's map has one track of two) within four minutes of each other; a train that is nevertheless coming to such a
// length while another is on it, or will be first, stands short of it. Where a course crosses our own line on the level
// (South Upton's crossing is not run over; the model has one in Wisconsin, at 81.9 mi) the C&NW's train stands 35 m
// short while any train of ours is on the crossing or could be there before it is clear, and so never meets one.
#include "cnw.h"
#include "freight.h"
#include "scene.h"
#include "line.h"

extern const SceneRail BRANCH_RAILS_MAIN[]; extern const int NBRANCH_RAILS_MAIN;      // src/gen/branches.cpp

namespace {
const double PITCH = 6.0;                // a course's points are this far apart
const double BLEND = 45.0;               // a step sideways from one track to the next is eased over this much either way
const double ACC = 0.10, BRAKE = 0.30;   // m/s2: how a freight gets up speed and comes down (ASSUMED)
const double SHORT = 35.0;               // it stands this far short of a crossing of our line
const double DAY = 86400.0;
struct Pt { float x, y, z; };
struct Built {
    Pt* p; int n; double len, last; bool made;      // last: how far along its last point is
    float bx0, bz0, bx1, bz1;            // the box it lies in
    int gen, ndia; float diaArc[4], diaS[4];      // where it crosses our line on the level (for the line in use: gen)
    int nst; float st[64];               // the streets with traffic that cross it
};
Built B[CNW_MAX_COURSES];
int TABLE = -1, NC = 0;

inline double smooth(double u) { u = m_clamp(u, 0, 1); return u * u * (3 - 2 * u); }
// Is the table made for these tracks? Every run within them, and every course beginning where it says it does and as long as
// it says it is. (A table made for other tracks is not used: no trains run, until tools/build_cnw_paths.py has been run again.)
bool table_ok() {
    if (TABLE >= 0) return TABLE > 0;
    TABLE = 0; NC = 0;
    if (CNW_RAILS_N != NBRANCH_RAILS_MAIN || CNW_NCOURSES > CNW_MAX_COURSES) return false;
    for (int c = 0; c < CNW_NCOURSES; c++) {
        const CnwCourse& C = CNW_COURSES[c];
        for (int k = 0; k < C.n; k++) { const CnwRun& r = CNW_RUNS[C.first + k]; if (r.from < 0 || r.to < 0 || r.from >= NBRANCH_RAILS_MAIN || r.to >= NBRANCH_RAILS_MAIN) return false; }
        const SceneRail& q = BRANCH_RAILS_MAIN[CNW_RUNS[C.first].from];
        if (m_abs(q.x - C.x0) > 0.05 || m_abs(q.z - C.z0) > 0.05) return false;
        // ... and as long, from point to point, as it was when the table was made, with no step between two points longer than a course takes
        double len = 0; const SceneRail* last = nullptr;
        for (int k = 0; k < C.n; k++) {
            const CnwRun& r = CNW_RUNS[C.first + k]; const int d = r.to >= r.from ? 1 : -1;
            for (int i = r.from;; i += d) {
                const SceneRail& p = BRANCH_RAILS_MAIN[i];
                if (last) { const double dx = p.x - last->x, dz = p.z - last->z, l = m_sqrt(dx * dx + dz * dz); if (l > 40) return false; len += l; }
                last = &p; if (i == r.to) break;
            }
        }
        if (m_abs(len - C.len) > 3 + 0.002 * C.len) return false;
    }
    TABLE = 1; NC = CNW_NCOURSES;
    return true;
}
// A course's points: its runs of the side tracks' points end to end, a step sideways between two of them eased, and the
// whole set out again PITCH apart.
void build(int c) {
    Built& b = B[c]; b.made = true; b.n = 0; b.p = nullptr; b.len = 0; b.gen = -1; b.ndia = 0; b.nst = 0;
    const CnwCourse& C = CNW_COURSES[c];
    int total = 0;
    for (int k = 0; k < C.n; k++) { const CnwRun& r = CNW_RUNS[C.first + k]; total += (r.to >= r.from ? r.to - r.from : r.from - r.to) + 1; }
    struct Raw { double x, y, z, a; };
    Raw* r = (Raw*)el_alloc(sizeof(Raw) * (usize)(total + 2)); int n = 0;
    struct Step { int at; double lx, lz, dy; }; Step steps[24]; int ns = 0;
    for (int k = 0; k < C.n; k++) {
        const CnwRun& R = CNW_RUNS[C.first + k]; const int d = R.to >= R.from ? 1 : -1; bool seam = k > 0 && n > 1;
        for (int i = R.from;; i += d) {
            const SceneRail& q = BRANCH_RAILS_MAIN[i]; const Raw p = {q.x, q.y, q.z, 0};
            bool take = true;
            if (seam) {
                // the first point of a run that is to be taken: not the last run's own end again, and further on along the track
                const double dx = p.x - r[n - 1].x, dz = p.z - r[n - 1].z, gap = m_sqrt(dx * dx + dz * dz);
                double tx = r[n - 1].x - r[n - 2].x, tz = r[n - 1].z - r[n - 2].z; const double tl = m_max(m_sqrt(tx * tx + tz * tz), 1e-6); tx /= tl; tz /= tl;
                const double along = dx * tx + dz * tz, lx = dx - tx * along, lz = dz - tz * along;
                if (gap <= 0.75 || along < 1.0) take = false;
                else { seam = false; if (lx * lx + lz * lz > 0.09 && ns < 24) steps[ns++] = Step{n, lx, lz, p.y - r[n - 1].y}; }
            }
            if (take) r[n++] = p;
            if (i == R.to) break;
        }
    }
    if (n < 2) { el_free(r); return; }
    auto arcs = [&]() { r[0].a = 0; for (int i = 1; i < n; i++) { const double dx = r[i].x - r[i - 1].x, dz = r[i].z - r[i - 1].z; r[i].a = r[i - 1].a + m_sqrt(dx * dx + dz * dz); } };
    arcs();
    for (int q = 0; q < ns; q++) {
        const Step& s = steps[q]; const int k = s.at;
        for (int j = k - 1; j >= 0 && r[k - 1].a - r[j].a < BLEND; j--) { const double w = 0.5 * smooth(1 - (r[k - 1].a - r[j].a) / BLEND); r[j].x += s.lx * w; r[j].z += s.lz * w; r[j].y += s.dy * w; }
        for (int j = k; j < n && r[j].a - r[k].a < BLEND; j++) { const double w = 0.5 * smooth(1 - (r[j].a - r[k].a) / BLEND); r[j].x -= s.lx * w; r[j].z -= s.lz * w; r[j].y -= s.dy * w; }
    }
    arcs();
    b.len = r[n - 1].a; const int whole = (int)(b.len / PITCH); const bool end = b.len - whole * PITCH >= 0.5;      // points PITCH apart, and one at the very end unless it would stand on the last of those
    b.n = whole + 1 + (end ? 1 : 0); b.last = end ? b.len : whole * PITCH; b.p = (Pt*)el_alloc(sizeof(Pt) * (usize)b.n);
    b.bx0 = b.bz0 = 1e30f; b.bx1 = b.bz1 = -1e30f;
    for (int i = 0, j = 0; i < b.n; i++) {
        const double a = i == b.n - 1 ? b.last : i * PITCH;
        while (j + 2 < n && r[j + 1].a < a) j++;
        const double u = m_clamp((a - r[j].a) / m_max(r[j + 1].a - r[j].a, 1e-6), 0, 1);
        Pt& o = b.p[i]; o.x = (float)(r[j].x + (r[j + 1].x - r[j].x) * u); o.y = (float)(r[j].y + (r[j + 1].y - r[j].y) * u); o.z = (float)(r[j].z + (r[j + 1].z - r[j].z) * u);
        if (o.x < b.bx0) b.bx0 = o.x; if (o.x > b.bx1) b.bx1 = o.x; if (o.z < b.bz0) b.bz0 = o.z; if (o.z > b.bz1) b.bz1 = o.z;
    }
    el_free(r);
}
const Built& course(int c) { if (!B[c].made) build(c); return B[c]; }
// The point `s` along a course (carried straight on beyond either end: a train's cars there are off the map and not drawn).
// The last point stands at the course's own end, not a whole pitch on from the one before it.
V3 at(const Built& b, double s) {
    if (b.n < 2) return V3{0, 0, 0};
    const double u = s / PITCH; int i = (int)m_floor(u); const int last = b.n - 1; const double lastA = b.last - (last - 1) * PITCH;
    auto P = [&](int k) { return V3{b.p[k].x, b.p[k].y, b.p[k].z}; };
    if (i < 0) return P(0) + (P(1) - P(0)) * u;
    if (i >= last - 1) { const double w = (s - (last - 1) * PITCH) / m_max(lastA, 0.05); return P(last - 1) + (P(last) - P(last - 1)) * w; }
    return P(i) + (P(i + 1) - P(i)) * (u - i);
}
// Where a course crosses the middle of our own tracks at their own height: a crossing of the two railroads on the level.
void diamonds(int c) {
    Built& b = B[c]; b.gen = LINE_GEN; b.ndia = 0;
    const RouteData& rd = line_route(); const double L = route_length(rd);
    double ps = 0, pl = 0; bool have = false;
    for (int i = 0; i < b.n; i++) {
        double s, lat; route_locate(rd, b.p[i].x, b.p[i].z, s, lat);
        if (m_abs(lat) > 80) { have = false; i += (int)((m_abs(lat) - 80) / PITCH); continue; }      // (far from our line: on by as much as it could have come nearer)
        const double sb = route_southbound(rd, s), l = lat - (sb < TRACK_ABSENT ? sb / 2 : 0);
        if (have && pl * l < 0 && m_abs(s - ps) < 60 && s > 1 && s < L - 1 && b.ndia < 4) {
            const double u = pl / (pl - l), y = b.p[i - 1].y + (b.p[i].y - b.p[i - 1].y) * u, sm = ps + (s - ps) * u;
            if (m_abs(y - route_frame(rd, sm).p.y) < 1.5) { b.diaArc[b.ndia] = (float)((i - 1 + u) * PITCH); b.diaS[b.ndia++] = (float)sm; }
        }
        ps = s; pl = l; have = true;
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// The day's trains. ASSUMED, all of it (above).
// A kind of train: its locomotives (true: an A, a B and an A; false: two A units), how many cars, mph, and the shares of
// the kinds of car in it (box, automobile, refrigerator, hopper, gondola, tank, flat: of a hundred).
struct Class { bool three; unsigned char nmin, nmax; float mph0, mph1; unsigned char share[7]; };
const Class CLASSES[5] = {
    {true, 60, 105, 40, 45, {46, 8, 14, 8, 8, 10, 6}},         // a time freight
    {true, 75, 110, 30, 33, {24, 2, 2, 40, 16, 10, 6}},        // a drag: coal north, empties south
    {false, 25, 55, 28, 32, {34, 4, 6, 28, 10, 12, 6}},        // a train of the Skokie branch
    {false, 10, 28, 30, 30, {40, 4, 8, 16, 12, 12, 8}},        // a way freight of the lake line
    {false, 12, 45, 30, 38, {44, 4, 10, 18, 10, 8, 6}},       // on the old main line into the city: way freights and transfers
};
struct Trip { short course; unsigned char cls; double enter, top, lmax; };
const int MOST_TRIPS = 288; Trip TRIPS[MOST_TRIPS]; int NTRIPS = 0; bool PLANNED = false; unsigned char DONE[MOST_TRIPS];
const double PAD = 120.0, MARGIN = 240.0;
double class_lmax(int cls) { const Class& K = CLASSES[cls]; return (K.three ? 3 : 2) * freight_length(FR_F7A) + K.nmax * 16.0 + freight_length(FR_CNW_CABOOSE); }
// when trip t has a length of its course (a0 to a1) to itself: from, to
void window(const Trip& t, double a0, double a1, double& in, double& out) { in = t.enter + m_max(a0 - PAD, 0.0) / t.top; out = t.enter + (a1 + t.lmax + PAD) / t.top; }
void plan() {
    if (PLANNED) return;
    PLANNED = true; NTRIPS = 0;
    for (int c = 0; c < NC; c++) {
        const CnwCourse& C = CNW_COURSES[c];
        // a New Line course that no Skokie branch course runs onto carries those trains too (Wisconsin)
        bool joined = false;
        for (int z = 0; z < CNW_NZONES; z++) { const CnwZone& Z = CNW_ZONES[z]; if (Z.same && ((Z.c == c && CNW_COURSES[Z.d].line == 1) || (Z.d == c && CNW_COURSES[Z.c].line == 1))) joined = true; }
        // the old main line into the city, by Ravenswood Avenue to Clybourn (its end lies in the city)
        bool city = false; if (C.line == 2) for (int e = 0; e < 2; e++) { const CnwRun& r = CNW_RUNS[C.first + (e ? C.n - 1 : 0)]; city = city || BRANCH_RAILS_MAIN[e ? r.to : r.from].z > 10000; }
        const int n = C.line == 0 ? (joined ? 18 : 21) : C.line == 1 ? 3 : city ? 36 : 2;
        const double phase[4][2] = {{0.61, 0.13}, {0.80, 0.35}, {0.29, 0.72}, {0.30, 0.10}};      // (the way freights out of Chicago in the morning and at night, back in the afternoon and before dawn; in the city the two ways in turn)
        for (int k = 0; k < n && NTRIPS < MOST_TRIPS; k++) {
            Trip& t = TRIPS[NTRIPS++]; t.course = (short)c;
            t.cls = (unsigned char)(C.line == 1 ? 2 : city ? 4 : C.line == 2 ? 3 : !joined && k % 4 == 3 ? 2 : k % 3 == 2 ? 1 : 0);
            const double gap = DAY / n, ph = phase[city ? 3 : C.line][C.out ? 1 : 0] + (city ? 0 : 0.2 * hash2(c * 31 + 5, 77));
            t.enter = (k + ph) * gap + (hash2(c * 131 + k, 911) - 0.5) * (city ? 0.15 : 0.45) * gap;
            const Class& K = CLASSES[t.cls]; t.top = (K.mph0 + (K.mph1 - K.mph0) * hash2(c * 17 + k, 53)) * 0.44704; t.lmax = class_lmax(t.cls);
        }
    }
    // no two due on the same length of track within MARGIN of each other: the one that would come second is put back
    for (int pass = 0; pass < 12; pass++) {
        bool moved = false;
        for (int i = 0; i < NTRIPS; i++) {
            Trip& t = TRIPS[i];
            for (int j = 0; j < NTRIPS; j++) {
                if (j == i) continue;
                const Trip& u = TRIPS[j];
                auto clash = [&](double a0, double a1, double b0, double b1) {
                    double ti, to, ui, uo; window(t, a0, a1, ti, to); window(u, b0, b1, ui, uo);
                    for (int w = -1; w <= 1; w++) {
                        const double i2 = ui + w * DAY, o2 = uo + w * DAY;
                        if (ti < o2 + MARGIN && i2 < to + MARGIN && (i2 < ti || (i2 == ti && j < i))) { t.enter += o2 + MARGIN - ti + 1; moved = true; window(t, a0, a1, ti, to); }
                    }
                };
                if (u.course == t.course) clash(0, CNW_COURSES[t.course].len, 0, CNW_COURSES[t.course].len);
                for (int z = 0; z < CNW_NZONES; z++) {
                    const CnwZone& Z = CNW_ZONES[z];
                    if (Z.c == t.course && Z.d == u.course) clash(Z.a0, Z.a1, Z.b0, Z.b1);
                    else if (Z.d == t.course && Z.c == u.course) clash(Z.b0, Z.b1, Z.a0, Z.a1);
                }
            }
        }
        if (!moved) break;
    }
    for (int i = 0; i < NTRIPS; i++) { while (TRIPS[i].enter >= DAY) TRIPS[i].enter -= DAY; while (TRIPS[i].enter < 0) TRIPS[i].enter += DAY; DONE[i] = 0; }
}
// The vehicles of trip i on day `day`, from its front.
int make(int trip, int day, FreightCar* out, int max, double* len) {
    const Trip& T = TRIPS[trip]; const Class& K = CLASSES[T.cls]; const int seed = trip * 7919 + day * 104729 + 13;
    int n = 0; double atl = 0;
    auto put = [&](int kind, int livery, bool turned) {
        if (n >= max) return;
        const double l = freight_length(kind);
        out[n++] = FreightCar{(unsigned char)kind, (unsigned char)livery, (unsigned char)(turned ? 1 : 0), (float)(atl + l / 2), (float)freight_truck_centres(kind)};
        atl += l;
    };
    // the locomotives: a set of one number (src/freight.cpp: an F7A's paints are its sets' A and C units, an F7B's their B units)
    const int nb = freight_liveries(FR_F7B), sets = freight_liveries(FR_F7A) / 2;
    const int set = K.three ? (int)(hash2(seed, 3) * nb * 0.9999) : nb + (int)(hash2(seed, 3) * (sets - nb) * 0.9999);
    put(FR_F7A, set * 2, false);
    if (K.three) put(FR_F7B, set, hash2(seed, 5) < 0.5);
    put(FR_F7A, set * 2 + 1, true);
    const int kinds[7] = {FR_BOX, FR_AUTO, FR_REEFER, FR_HOPPER, FR_GONDOLA, FR_TANK, FR_FLAT};
    const int want = K.nmin + (int)(hash2(seed, 977) * (K.nmax - K.nmin + 0.999));
    int kind = FR_BOX, livery = 0;
    for (int k = 0; k < want && n < max - 1; k++) {
        if (!k || hash2(seed + k * 29 + 3, 331) >= 0.45) {          // (cars of a kind ride together, as they were switched: 45 in a hundred as the car before)
            double pick = hash2(seed + k * 17 + 5, 613) * 100; int q = 0;
            while (q < 6 && pick >= K.share[q]) { pick -= K.share[q]; q++; }
            kind = kinds[q]; const int nl = freight_liveries(kind);
            // (three in ten of the house cars are the road's own: its paint is the first of each)
            livery = kind <= FR_REEFER && hash2(seed + k * 11, 71) < 0.3 ? 0 : (int)(hash2(seed + k * 13 + 1, 457) * nl * 0.9999);
        }
        put(kind, livery, hash2(seed + k * 7, 19) < 0.5);
    }
    put(FR_CNW_CABOOSE, (int)(hash2(seed, 23) * freight_liveries(FR_CNW_CABOOSE) * 0.9999), false);
    if (len) *len = atl;
    return n;
}
void shown(CnwTrain& t) {       // which of its vehicles are on the map
    const double L = course(t.course).len; int a = 0, b = t.n - 1;
    while (a < t.n && t.s - t.cars[a].mid > L) a++;
    while (b >= a && t.s - t.cars[b].mid < 0) b--;
    t.first = (short)a; t.shown = (short)(b - a + 1);
}
// how long a train of ours with its front `gap` metres off, running at v, takes to come that far at the very best (ASSUMED: 1 m/s2 to 40 m/s)
double soonest(double gap, double v) {
    if (gap <= 0) return 0;
    const double top = 40.0, a = 1.0; v = m_clamp(v, 0, top);
    const double t1 = (top - v) / a, d1 = v * t1 + 0.5 * a * t1 * t1;
    return gap <= d1 ? (m_sqrt(v * v + 2 * a * gap) - v) / a : t1 + (gap - d1) / top;
}
// how long a freight at v takes to run d metres more, getting up to its speed as it goes
double takes(double d, double v, double top) {
    if (d <= 0) return 0;
    v = m_clamp(v, 0, top); const double t1 = (top - v) / ACC, d1 = v * t1 + 0.5 * ACC * t1 * t1;
    return d <= d1 ? (m_sqrt(v * v + 2 * ACC * d) - v) / ACC : t1 + (d - d1) / m_max(top, 0.1);
}
}   // namespace

int cnw_courses() { return table_ok() ? NC : 0; }
double cnw_course_length(int c) { return table_ok() && c >= 0 && c < NC ? course(c).len : 0; }
V3 cnw_course_point(int c, double arc) { return table_ok() && c >= 0 && c < NC ? at(course(c), arc) : V3{0, 0, 0}; }
int cnw_trips() { if (!table_ok()) return 0; plan(); return NTRIPS; }
int cnw_trip(int i, int day, int* crs, double* enter, double* top, FreightCar* cars, int max, double* len) {
    if (!table_ok()) return 0;
    plan(); if (i < 0 || i >= NTRIPS) return 0;
    if (crs) *crs = TRIPS[i].course; if (enter) *enter = TRIPS[i].enter; if (top) *top = TRIPS[i].top;
    static FreightCar tmp[CNW_MAX_CARS];
    return make(i, day, cars ? cars : tmp, cars ? max : CNW_MAX_CARS, len);
}
int cnw_diamonds(int c, double* arc, double* s, int max) {
    if (!table_ok() || c < 0 || c >= NC) return 0;
    course(c); if (B[c].gen != LINE_GEN) diamonds(c);
    for (int k = 0; k < B[c].ndia && k < max; k++) { arc[k] = B[c].diaArc[k]; s[k] = B[c].diaS[k]; }
    return B[c].ndia;
}
void cnw_reset(Cnw& c) { for (CnwTrain& t : c.trains) t.live = false; c.lastClock = -1; c.day = -1; c.only = false; }
static int MADE = 0;
static void admit(Cnw& c, int trip, int day, double s) {
    for (CnwTrain& t : c.trains) if (!t.live) {
        const Trip& T = TRIPS[trip];
        t.live = true; t.held = false; t.course = T.course; t.trip = trip; t.top = T.top; t.v = T.top; t.s = s; t.wait = 0; t.made = ++MADE;
        t.n = make(trip, day, t.cars, CNW_MAX_CARS, &t.len); shown(t);
        return;
    }
}
void cnw_place(Cnw& c, int slot, int trip, int day, double arc) {
    if (!table_ok() || slot < 0 || slot >= CNW_MAX_TRAINS) return;
    plan(); if (trip < 0 || trip >= NTRIPS) return;
    CnwTrain& t = c.trains[slot]; const Trip& T = TRIPS[trip];
    t.live = true; t.held = false; t.course = T.course; t.trip = trip; t.top = T.top; t.v = T.top; t.s = arc; t.wait = 0; t.made = ++MADE;
    t.n = make(trip, day, t.cars, CNW_MAX_CARS, &t.len); shown(t); DONE[trip] = 1;
}
void cnw_step(Cnw& c, double clock, int day, const CnwOther* others, int nothers) {
    double dt = c.lastClock < 0 ? 0 : clock - c.lastClock;
    if (dt < -DAY / 2) dt += DAY;                                // (over midnight)
    const bool anew = c.lastClock < 0 || dt < 0 || dt > 5 || !c.on;
    if (anew) dt = 0;
    c.lastClock = clock; c.day = day;
    if (!c.on || !table_ok()) { for (CnwTrain& t : c.trains) t.live = false; c.lastClock = -1; return; }
    plan();
    if (anew && !c.only) { for (CnwTrain& t : c.trains) t.live = false; for (int i = 0; i < NTRIPS; i++) DONE[i] = 0; }
    // ---- the trains whose time it is: onto the map at their edge (a run begun in the middle of the day: where the clock has each)
    for (int i = 0; i < NTRIPS && !c.only; i++) {
        const Trip& T = TRIPS[i]; double tau = clock - T.enter; if (tau < 0) tau += DAY;
        const Built& b = course(T.course); const bool due = tau * T.top < b.len + T.lmax;
        if (!due) { DONE[i] = 0; continue; }
        bool live = false; for (const CnwTrain& t : c.trains) if (t.live && t.trip == i) live = true;
        if (live || DONE[i]) continue;
        DONE[i] = 1;                                             // (one chance: a train that cannot come on at its edge does not appear in the middle of its course)
        if (!anew && tau > 6) continue;
        // (begun in the middle: not where it would stand across our line with a train of ours close by)
        if (anew) {
            if (b.gen != LINE_GEN) diamonds(T.course);
            bool foul = false; const double s = tau * T.top;
            for (int q = 0; q < b.ndia; q++) if (s > b.diaArc[q] - 700 && s - T.lmax < b.diaArc[q] + 50) for (int o = 0; o < nothers; o++) if (m_abs(others[o].s - b.diaS[q]) < 4000) foul = true;
            if (foul) continue;
        }
        admit(c, i, day - (clock < T.enter ? 1 : 0), tau * T.top);
    }
    // ---- each on its way
    for (int k = 0; k < CNW_MAX_TRAINS; k++) {
        CnwTrain& t = c.trains[k]; if (!t.live) continue;
        Built& b = B[t.course]; if (b.gen != LINE_GEN) diamonds(t.course);
        double target = t.top; bool held = false, own = false;
        auto stand = [&](double need) {      // to be standing `need` metres on, if it still can
            if (need < t.v * t.v / (2 * BRAKE) - 2 && t.v > 0.5) return false;      // too near to stop: it goes on
            target = m_min(target, m_sqrt(2 * BRAKE * 0.85 * m_max(need, 0.0))); held = true; return true;
        };
        // a crossing of our line on the level: our trains first
        for (int q = 0; q < b.ndia; q++) {
            const double ahead = b.diaArc[q] - t.s;
            if (ahead <= 0) continue;                            // on it, or over: on
            const double clear = takes(ahead + t.len + 30, t.v, t.top);
            bool danger = false;
            for (int o = 0; o < nothers; o++) {
                const double gap = (b.diaS[q] - others[o].s) * others[o].dir;
                if (gap < -(others[o].len + 40)) continue;       // gone by
                if (gap <= 60 || soonest(gap - 60, m_abs(others[o].v)) < clear + 25) danger = true;
            }
            if (danger) stand(ahead - SHORT);
        }
        // a length of track it has in common with another course: one train at a time
        for (int z = 0; z < CNW_NZONES; z++) {
            const CnwZone& Z = CNW_ZONES[z]; const bool mine = Z.c == t.course;
            if (!mine && Z.d != t.course) continue;
            const double a0 = mine ? Z.a0 : Z.b0, b0 = mine ? Z.b0 : Z.a0, b1 = mine ? Z.b1 : Z.a1; const int oc = mine ? Z.d : Z.c;
            const double ahead = a0 - t.s;
            if (ahead <= 0) continue;                            // in it already, or through
            for (int j = 0; j < CNW_MAX_TRAINS; j++) {
                const CnwTrain& u = c.trains[j];
                if (j == k || !u.live || u.course != oc || u.s - u.len > b1 + 60) continue;
                if (Z.same) {
                    // the same way: it follows no nearer than 900 m behind the other's rear end
                    const double rear = a0 + (u.s - u.len - b0);         // where the other's rear end is, as this course counts
                    if (u.s > b0 - 80 && rear - t.s < 900) { if (stand(ahead - 80)) own = true; }
                    else if (u.s <= b0 - 80 && ((b0 - u.s) / m_max(u.v, 1.0) < ahead / m_max(t.v, 1.0) || ((b0 - u.s) / m_max(u.v, 1.0) == ahead / m_max(t.v, 1.0) && j < k)) && (b0 - u.s) < 1500) { if (stand(ahead - 80)) own = true; }
                } else {
                    // opposite ways: whichever is in it, or will be first, has it
                    const double mine_in = takes(ahead, t.v, t.top), his_in = u.s > b0 - 80 ? 0 : takes(b0 - 80 - u.s, u.v, u.top), his_out = takes(m_max(b1 + u.len + 60 - u.s, 0.0), u.v, u.top);
                    if (his_in <= mine_in && !(his_in == mine_in && k < j) && his_out + 20 > mine_in) { if (stand(ahead - 80)) own = true; }
                }
            }
        }
        t.held = held;
        t.wait = own && t.v < 0.3 ? t.wait + dt : 0;
        if (t.v < target) t.v = m_min(t.v + ACC * dt, target); else t.v = m_max(t.v - BRAKE * dt, target);
        t.s += t.v * dt;
        if (t.s - t.len > b.len || t.wait > 900) { t.live = false; continue; }      // off the map at the far edge (or, never yet: two trains each waiting on the other)
        shown(t);
    }
}
int cnw_cars(const Cnw& c, int k) { return k >= 0 && k < CNW_MAX_TRAINS && c.trains[k].live ? c.trains[k].shown : 0; }
Placement cnw_car(const Cnw& c, int k, int i, int* kind, int* livery, int* which) {
    const CnwTrain& t = c.trains[k]; const int j = t.first + i; const FreightCar& f = t.cars[j]; const Built& b = B[t.course];
    const double m = t.s - f.mid; const V3 a = at(b, m + f.truckC / 2), q = at(b, m - f.truckC / 2);
    const V3 fwd = normalize(a - q) * (f.turned ? -1.0 : 1.0);
    Placement p; p.o = (a + q) * 0.5; p.x = normalize(cross(fwd, V3{0, 1, 0})); p.y = cross(p.x, fwd); p.z = fwd * -1.0;
    if (kind) *kind = f.kind; if (livery) *livery = f.livery; if (which) *which = j;
    return p;
}
bool cnw_ends(const Cnw& c, int k, V3* front, V3* rear) {
    if (k < 0 || k >= CNW_MAX_TRAINS || !c.trains[k].live || c.trains[k].shown < 1) return false;
    const CnwTrain& t = c.trains[k]; const Built& b = B[t.course];
    *front = at(b, m_min(t.s, b.len)); *rear = at(b, m_max(t.s - t.len, 0.0));
    return true;
}
// ---- streets and gates ----
int cnw_crossings(double ax, double az, double bx, double bz, int* crs, double* arc, double* along, double* y, double* cosine, int max) {
    if (!table_ok()) return 0;
    int n = 0; const double x0 = m_min(ax, bx), x1 = m_max(ax, bx), z0 = m_min(az, bz), z1 = m_max(az, bz);
    const double ex = bx - ax, ez = bz - az, el = m_max(m_sqrt(ex * ex + ez * ez), 1e-9);
    for (int c = 0; c < NC && n < max; c++) {
        const Built& b = course(c);
        if (b.n < 2 || x1 < b.bx0 || x0 > b.bx1 || z1 < b.bz0 || z0 > b.bz1) continue;
        for (int i = 0; i + 1 < b.n && n < max; i++) {
            const Pt& p = b.p[i]; const Pt& q = b.p[i + 1];
            // (on by as far as the street's piece is from this point, less a piece's length)
            const double far = m_max(m_max(x0 - p.x, p.x - x1), m_max(z0 - p.z, p.z - z1));
            if (far > 2 * PITCH) { i += (int)(far / PITCH) - 2; continue; }
            const double dx = q.x - p.x, dz = q.z - p.z, den = ex * dz - ez * dx;
            if (m_abs(den) < 1e-9) continue;
            const double u = ((p.x - ax) * dz - (p.z - az) * dx) / den, w = ((p.x - ax) * ez - (p.z - az) * ex) / den;
            if (u < 0 || u > 1 || w < 0 || w >= 1) continue;
            crs[n] = c; arc[n] = (i + w) * PITCH; along[n] = u; y[n] = p.y + (q.y - p.y) * w; cosine[n] = m_abs(ex * dx + ez * dz) / (el * m_max(m_sqrt(dx * dx + dz * dz), 1e-9)); n++;
        }
    }
    return n;
}
void cnw_street(int c, double arc) {
    if (!table_ok() || c < 0 || c >= NC) return;
    Built& b = B[c]; course(c);
    for (int k = 0; k < b.nst; k++) if (m_abs(b.st[k] - arc) < 12) return;
    if (b.nst < 64) b.st[b.nst++] = (float)arc;
}
int cnw_holds(const Cnw& c, double seconds, int* crs, double* from, double* to, int max) {
    int n = 0;
    for (int k = 0; k < CNW_MAX_TRAINS && n < max; k++) {
        const CnwTrain& t = c.trains[k]; if (!t.live) continue;
        crs[n] = t.course; from[n] = t.s - t.len - 10; to[n] = t.s + (t.v > 0.2 ? m_max(t.v * seconds, 30.0) : 4.0); n++;
    }
    return n;
}
int cnw_passes(V3 p, double reach, int* crs, double* arc, int max) {
    if (!table_ok()) return 0;
    int n = 0;
    for (int c = 0; c < NC && n < max; c++) {
        const Built& b = course(c);
        if (b.n < 2 || p.x < b.bx0 - reach || p.x > b.bx1 + reach || p.z < b.bz0 - reach || p.z > b.bz1 + reach) continue;
        double best = reach; int bi = -1;
        for (int i = 0; i < b.n; i++) {
            const double dx = b.p[i].x - p.x, dz = b.p[i].z - p.z, d = m_sqrt(dx * dx + dz * dz);
            if (d > reach + 2 * PITCH) { i += (int)((d - reach) / PITCH) - 1; continue; }
            if (d < best && m_abs(b.p[i].y - p.y) < 2.0) { best = d; bi = i; }
        }
        if (bi >= 0) { crs[n] = c; arc[n] = bi * PITCH; n++; }
    }
    return n;
}
bool cnw_on(const Cnw& c, int crs, double arc, double seconds) {
    for (const CnwTrain& t : c.trains) if (t.live && t.course == crs && arc > t.s - t.len - 12 && arc < t.s + (t.v > 0.3 ? t.v * seconds : 6.0)) return true;
    return false;
}
bool cnw_whistling(const Cnw& c, int k) {
    if (k < 0 || k >= CNW_MAX_TRAINS || !c.trains[k].live || c.trains[k].v < 4) return false;
    const CnwTrain& t = c.trains[k]; const Built& b = B[t.course]; double best = 1e9;
    for (int q = 0; q < b.nst; q++) { const double a = b.st[q] - t.s; if (a > -8 && a < best) best = a; }
    const double tt = best / t.v;
    if (tt > 15) return false;
    const double ph = 15 - tt;
    return ph < 2.6 || (ph > 3.6 && ph < 6.2) || (ph > 7.2 && ph < 8.0) || ph > 9.0;
}
