// The North Shore Line's freight trains, run by the computer with the trains of the public timetable (after 0.2.81).
//
// No public folder lists them: they ran as extras on the dispatcher's orders. What is known of the jobs is from CERA
// Bulletin 107's chapter on freight: every job worked out of Pettibone Yard at North Chicago; a turn went to Racine and
// back, leaving after the first northbound Electroliner; a local worked the Skokie Valley Route with a trolley-battery
// locomotive from about 8 a.m. and came home behind the 3 p.m. limited; a way freight went to Zion, caboose first; coal
// for the Naval Training Station came off the Chicago & North Western at Oakton Street in trains of up to 3,000 tons and
// was hauled to Great Lakes. The jobs to Rondout, Mundelein and Highland Park leave this line and are not run.
//
// ASSUMED, all of it beyond that: every time below (each fitted to a gap in the passenger trains of the folder of 5 June
// 1949), the train numbers (951-958, which no train of the folder has), the locomotive on each job, how many cars and of
// what kinds, that the coal moved at night and its empties went back before dawn, the days (Monday to Saturday), and the
// figures for how a freight gets up speed and the most it runs at (35 mph; a coal train 25).
//
// Until the yards' tracks are laid (Pettibone, the interchanges at Oakton Street and Racine) a train is on the line only
// between the two ends of its run: it stands made up on the main track by where its yard's lead will join, a minute and a
// half before its time, and is taken off three-quarters of a minute after it has come to a stand at the other end, as a
// passenger train of the timetable is. A local that is to be passed by a better train takes a passing track that is on
// the line today (Northbrook's, Zion's) and stands there in the clear.
//
// A train's cars are chosen afresh for each run of the simulator, as the cars standing on the sidings are
// (freight_run_seed), from the kinds its job would carry.
#include "freight_run.h"
#include "freight.h"

namespace {
const double MILE = 1609.344;
// where the middle of the train stands (model miles: metres along the line / 1609.344), when it leaves, and how many
// minutes before that it is to be standing there
struct Stop { float mile; unsigned char h, m; float stand; };
// head, tail: the vehicles at its front and rear as the standing cars are written (a letter for the kind, a digit for the
// paint: src/sim.cpp, STUB_CUTS); pool: the cars between are drawn from these, nmin to nmax of them
struct Run {
    short no; unsigned char days; signed char dir;
    const char* name; const char* head; const char* pool; unsigned char nmin, nmax; const char* tail;
    float top, accel;                    // mph; m/s2
    float siding[2];                     // a place on each passing track it takes (model miles; 0: none)
    unsigned char first, n;              // its stops in STOPS
};
const Stop STOPS[] = {
    // 951, the Racine turn north: out behind the first northbound Electroliner (which leaves North Chicago Junction at
    // 9:04), eight minutes at Kenosha by the Nash plant, at Racine a quarter of an hour ahead of the next train north
    {43.00f, 9, 9, 0}, {61.30f, 9, 54, 8.0f}, {69.90f, 10, 14, 0.5f},
    // 952, the same job home: out of Racine behind the 12:32, six minutes at Kenosha
    {69.90f, 12, 36, 0}, {61.20f, 13, 6, 6.0f}, {41.95f, 13, 48, 0.5f},
    // 953, the Skokie Valley local south with a trolley-battery locomotive, to the North Western's interchange at Oakton Street
    {41.90f, 9, 15, 0}, {20.45f, 10, 2, 0.5f},
    // 954, the local home: it leaves ahead of the 3 p.m. limited, stands in the passing track at Northbrook while that train
    // goes by, and follows it
    {20.45f, 15, 17, 0}, {28.56f, 15, 46, 9.0f}, {42.00f, 16, 20, 0.5f},
    // 955, the Zion way freight, caboose first: into the passing track at Zion, where it stands while the noon Electroliner
    // goes by
    {43.00f, 11, 7, 0}, {52.12f, 12, 40, 70.0f},
    // 956, the way freight home (so timed that the 1:19 train out of North Chicago Junction is away before it comes by)
    {52.05f, 13, 1, 0}, {41.95f, 13, 27, 0.5f},
    // 957, coal for Great Lakes: off the North Western at Oakton Street late in the evening, into the passing track at
    // Northbrook for the 11 p.m. train, at Great Lakes just after midnight
    {20.45f, 22, 16, 0}, {28.56f, 23, 16, 22.0f}, {42.00f, 24, 4, 0.5f},
    // 958, the empties back before the first morning trains
    {41.90f, 1, 10, 0}, {20.45f, 2, 20, 0.5f},
};
const char GENERAL_N[] = "a0a1a2a3a0a1b0b1b2b3b4b5b6b7b8b9r0r1g0g1t0t1f0h0h2";
const char GENERAL_S[] = "b0b1b2b3b4b5b6b7b8b9a0a1r0r1r2g2g3t2t3f1f2h1";
const char LOCAL_S[] = "b0b2b4b6b8g0g1g2h1h3t0t1t2f0r1";
const char LOCAL_N[] = "b1b3b5b7b9g3h0h2h4t3f1f2r0r2";
const char WAY[] = "b0b3b5b7r1g1g2t1h2";
const char COAL[] = "h0h1h2h3h4h0h1";
const Run RUNS[] = {
    {951, 0x7e, 1, "Racine turn", "L0", GENERAL_N, 10, 15, "c0", 35, 0.22f, {0, 0}, 0, 3},
    {952, 0x7e, -1, "Racine turn", "L0", GENERAL_S, 9, 14, "c0", 35, 0.22f, {0, 0}, 3, 3},
    {953, 0x7e, -1, "Skokie Valley local", "E0", LOCAL_S, 6, 10, "c0", 35, 0.20f, {0, 0}, 6, 2},
    {954, 0x7e, 1, "Skokie Valley local", "E0", LOCAL_N, 6, 10, "c0", 35, 0.20f, {28.56f, 0}, 8, 3},
    {955, 0x7e, 1, "Zion way freight", "P1c0", WAY, 3, 4, "", 30, 0.22f, {52.12f, 0}, 11, 2},
    {956, 0x7e, -1, "Zion way freight", "P1", WAY, 3, 4, "c0", 30, 0.22f, {0, 0}, 13, 2},
    {957, 0x7e, 1, "Great Lakes coal", "K0L0", COAL, 22, 26, "c0", 25, 0.10f, {28.56f, 0}, 15, 3},
    {958, 0x7e, -1, "Great Lakes coal empties", "K0L0", COAL, 22, 26, "c0", 25, 0.12f, {0, 0}, 18, 2},
};
const int NRUNS = (int)(sizeof RUNS / sizeof RUNS[0]), NSTOPS = (int)(sizeof STOPS / sizeof STOPS[0]);

int kind_of(char c) { const char* k = "barhgtfcLKEP"; for (int i = 0; k[i]; i++) if (k[i] == c) return i; return FR_BOX; }
unsigned SEED = 0, MADE_FOR[sizeof RUNS / sizeof RUNS[0]];
bool MADE[sizeof RUNS / sizeof RUNS[0]];
FreightCar CARS[sizeof RUNS / sizeof RUNS[0]][FREIGHT_RUN_MAX_CARS]; int NCARS[sizeof RUNS / sizeof RUNS[0]]; double LEN[sizeof RUNS / sizeof RUNS[0]];

void make(int r) {
    const Run& R = RUNS[r]; FreightCar* out = CARS[r]; int n = 0; double at = 0;
    const int seed = (int)(SEED % 100003u) + r * 271;
    auto put = [&](const char* c, bool turn) {
        if (n >= FREIGHT_RUN_MAX_CARS) return;
        const int kind = kind_of(c[0]), liv = (c[1] - '0') % freight_liveries(kind); const double len = freight_length(kind);
        out[n++] = FreightCar{(unsigned char)kind, (unsigned char)liv, (unsigned char)(turn ? 1 : 0), (float)(at + len / 2), (float)freight_truck_centres(kind)};
        at += len;
    };
    for (const char* c = R.head; c[0] && c[1]; c += 2) put(c, false);
    int pool = 0; while (R.pool[pool * 2] && R.pool[pool * 2 + 1]) pool++;
    const int want = R.nmin + (int)(hash2(seed, 977) * (R.nmax - R.nmin + 0.999));
    int last = 0;
    for (int k = 0; k < want && pool; k++) {
        // (cars of a kind tend to ride together, as they were switched: four times in ten the next is as the last)
        int pick = (int)(hash2(seed + k * 17 + 5, 613) * pool * 0.9999);
        if (k && hash2(seed + k * 29 + 3, 331) < 0.4) pick = last;
        last = pick;
        put(R.pool + 2 * pick, hash2(seed + k * 7, 19) < 0.5);
    }
    for (const char* c = R.tail; c[0] && c[1]; c += 2) put(c, false);
    NCARS[r] = n; LEN[r] = at; MADE[r] = true; MADE_FOR[r] = SEED;
}
inline void ready(int r) { if (!MADE[r] || MADE_FOR[r] != SEED) make(r); }
}   // namespace

int freight_run_count() { return NRUNS; }
int freight_run_stops() { return NSTOPS; }
void freight_run_fill(TtTrain* trains, TtStop* stops, float* stand, int firstStop) {
    for (int q = 0; q < NSTOPS; q++) { stops[q] = TtStop{(float)(STOPS[q].mile * MILE), STOPS[q].h * 3600 + STOPS[q].m * 60}; stand[q] = STOPS[q].stand * 60.0f; }
    for (int r = 0; r < NRUNS; r++) { const Run& R = RUNS[r]; trains[r] = TtTrain{R.no, 4, R.days, 0, R.dir, firstStop + R.first, R.n}; }
}
void freight_run_seed(unsigned seed) { SEED = seed; }
const FreightCar* freight_run_cars(int run, int* n) { ready(run); if (n) *n = NCARS[run]; return CARS[run]; }
double freight_run_length(int run) { ready(run); return LEN[run]; }
void freight_run_perf(int run, double* accel, double* top) { *accel = RUNS[run].accel; *top = RUNS[run].top * 0.44704; }
bool freight_run_takes(int run, double from, double to) {
    for (float m : RUNS[run].siding) if (m > 0 && m * MILE > from && m * MILE < to) return true;
    return false;
}
const char* freight_run_name(int run) { return RUNS[run].name; }
