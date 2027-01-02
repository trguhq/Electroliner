// Software rasteriser: the same pipeline as the WebGL shaders, for headless runs.
// Per-vertex lighting, per-pixel fog, z-buffer, alpha blending.
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "gfx.h"
#include "gfx_soft.h"

struct SMesh { Vertex* v; u32* idx; int nv, ni; bool used; signed char* halo; };      // halo: for each vertex 0, or the fourth byte of its normal where it is a corner of a lamp's halo (gfx.h; its v.n then holds the other three as they came)
static SMesh* meshes; static int nmeshes, live;
static int W, H; static u8* color; static float* depth;
static float env[ENV_FLOATS]; static long tris, calls, sent, vsent, liveBytes, handed;

const u8* soft_pixels() { return color; }
int soft_live_meshes() { return live; }
long soft_triangles_drawn() { return tris; }
long soft_draw_calls() { return calls; }
long soft_triangles_sent() { return sent; }
long soft_vertices_sent() { return vsent; }
long soft_live_bytes() { return liveBytes; }
long soft_bytes_handed() { return handed; }
static bool farClip;
void soft_far_clip(bool on) { farClip = on; }
// (for the tools: tools/shot.cpp, ZFIGHT) Where two opaque faces of different colours lie on one another. A graphics card
// keeps 24 bits of depth, which at the distance d from the eye tells faces apart that lie d * d / (near * 2^24) apart along the
// line of sight (a third of a millimetre at 100 m from the cab, 3 mm at 300 m, 4 cm at 1 km); two faces nearer one another
// than that take turns from pixel to pixel and from frame to frame. This backend's floats are finer, so its pictures do not
// show it. With soft_zfight(k) on, every pixel is marked whose nearest face has another within 4 k steps of such a buffer (or a
// fifth of a millimetre) before or behind it whose lit colour is another: soft_zfight_marks(), one byte a pixel. (any: whatever its
// colour, which shows a thing laid twice in one place; the lines along which two faces cross are marked with them.) The depth is
// taken as it is written, the layers' steps with it (gfx.h, LAYER_STEP, eight steps a layer): until 0.3.46 the distance alone was
// asked, and from some 700 m off every pane laid flat on its wall was marked for nothing.
static float zfK; static bool zfAny; static float* zfW; static float* zfC; static u8* zfM;
void soft_zfight(double k, bool any) { zfK = (float)k; zfAny = any; }
const u8* soft_zfight_marks() { return zfM; }

int gfx_mesh_room(int nv, int ni) {
    int id = -1;
    for (int i = 0; i < nmeshes; i++) if (!meshes[i].used) { id = i; break; }
    if (id < 0) { meshes = (SMesh*)realloc(meshes, sizeof(SMesh) * (size_t)(nmeshes + 1)); id = nmeshes++; }
    SMesh& m = meshes[id];
    m.v = (Vertex*)malloc(sizeof(Vertex) * (size_t)nv); m.idx = (u32*)malloc(4 * (size_t)ni); m.halo = (signed char*)calloc((size_t)(nv > 0 ? nv : 1), 1);
    m.nv = nv; m.ni = ni; m.used = true; live++; liveBytes += 20L * nv + 4L * ni;
    return id + 1;
}
void gfx_mesh_fill(int id, int v0, const GpuVertex* g, int nv, int i0, const u32* idx, int ni) {
    SMesh& m = meshes[id - 1];
    for (int i = 0; i < nv; i++) {             // unpacked as the shader does: the direction made whole, times the length
        Vertex& x = m.v[v0 + i]; const GpuVertex& o = g[i];
        float d[3], dl = 0, l = o.n[3] / 127.0f * 4;
        for (int k = 0; k < 3; k++) { d[k] = o.n[k] / 127.0f; dl += d[k] * d[k]; }
        dl = sqrtf(dl);
        for (int k = 0; k < 3; k++) { x.p[k] = o.p[k]; x.n[k] = dl > 1e-6f ? d[k] / dl * l : 0; }
        for (int k = 0; k < 4; k++) x.c[k] = o.c[k];
        m.halo[v0 + i] = o.n[3] < 0 ? o.n[3] : 0;
        if (o.n[3] < 0) for (int k = 0; k < 3; k++) x.n[k] = o.n[k];
    }
    if (ni) memcpy(m.idx + i0, idx, 4 * (size_t)ni);
    handed += 20L * nv + 4L * ni;
}
int gfx_mesh_create(const GpuVertex* g, int nv, const u32* idx, int ni) { const int id = gfx_mesh_room(nv, ni); gfx_mesh_fill(id, 0, g, nv, 0, idx, ni); return id; }
unsigned long long soft_mesh_print(int id) {      // (of its triangles whatever order they come in: the sum of each one's own)
    if (!id) return 0;
    const SMesh& m = meshes[id - 1]; unsigned long long sum = (unsigned long long)m.ni;
    for (int t = 0; t + 2 < m.ni; t += 3) {
        unsigned long long h = 1469598103934665603ull;
        for (int k = 0; k < 3; k++) { const u8* p = (const u8*)&m.v[m.idx[t + k]]; for (size_t i = 0; i < sizeof(Vertex); i++) h = (h ^ p[i]) * 1099511628211ull; }
        sum += h;
    }
    return sum;
}
int soft_mesh_corners(int id) { return id ? meshes[id - 1].ni : 0; }      // (for the tests: a mesh's triangles, corner by corner)
void soft_mesh_corner(int id, int i, float* p) { const SMesh& m = meshes[id - 1]; for (int k = 0; k < 3; k++) p[k] = m.v[m.idx[i]].p[k]; }
void soft_mesh_colour(int id, int i, int* c) { const SMesh& m = meshes[id - 1]; for (int k = 0; k < 3; k++) c[k] = m.v[m.idx[i]].c[k]; }
void gfx_mesh_destroy(int id) {
    SMesh& m = meshes[id - 1];
    free(m.v); free(m.idx); free(m.halo); m.used = false; live--; liveBytes -= 20L * m.nv + 4L * m.ni;
}
void gfx_begin(int w, int h, const float* e) {
    if (w != W || h != H) {
        W = w; H = h;
        color = (u8*)realloc(color, (size_t)(W * H * 4)); depth = (float*)realloc(depth, sizeof(float) * (size_t)(W * H));
        if (zfW) { free(zfW); free(zfC); free(zfM); zfW = nullptr; }
    }
    if (zfK > 0) {
        if (!zfW) { zfW = (float*)malloc(sizeof(float) * (size_t)(W * H)); zfC = (float*)malloc(sizeof(float) * 3 * (size_t)(W * H)); zfM = (u8*)malloc((size_t)(W * H)); }
        for (int i = 0; i < W * H; i++) { zfW[i] = 1e30f; zfM[i] = 0; }
    }
    memcpy(env, e, sizeof(env));
    for (int i = 0; i < W * H; i++) {
        color[i * 4] = (u8)(env[25] * 255); color[i * 4 + 1] = (u8)(env[26] * 255); color[i * 4 + 2] = (u8)(env[27] * 255); color[i * 4 + 3] = 255;
        depth[i] = 1e30f;
    }
    tris = calls = sent = vsent = 0;
}
void gfx_layer(const float* e) {
    memcpy(env, e, sizeof(float) * 16);
    for (int i = 0; i < W * H; i++) depth[i] = 1e30f;
    if (zfK > 0 && zfW) for (int i = 0; i < W * H; i++) zfW[i] = 1e30f;
}
void gfx_end() {}

struct SV { float x, y, z, r, g, b, a, d, ar, ag, ab, nx, ny, nz, zd, up; };     // view space position, lit colour, distance; and for the beams (gfx.h, ENV_BEAM) the surface's own colour (black where they are not to light it) and its normal in view space; zd: how far off along the view's axis it is taken to be for its depth (z, but for a lamp's halo: gfx.h)
const int SV_FLOATS = 16;      // (up: so many layers of its wall nearer in depth than it lies, gfx.h: asked by soft_zfight only)
static int beamDraw;       // how many beams light this draw: all there are, or none if the draw is one of those they leave alone
static inline float sstep(float a, float b, float x) { float t = (x - a) / (b - a); t = t < 0 ? 0 : t > 1 ? 1 : t; return t * t * (3 - 2 * t); }

static void raster(const SV* p, int flags) {
    // project
    float sx[3], sy[3], sz[3], iw[3];
    for (int i = 0; i < 3; i++) {
        float cw = -p[i].z;
        float cx = env[0] * p[i].x + env[8] * p[i].z, cy = env[5] * p[i].y + env[9] * p[i].z, cz = env[10] * p[i].z + env[14];      // (8, 9: a picture whose middle is off the screen's, as the gauge HUD's is)
        iw[i] = 1 / cw;
        sx[i] = (cx * iw[i] * 0.5f + 0.5f) * W; sy[i] = (0.5f - cy * iw[i] * 0.5f) * H; sz[i] = cz * iw[i];
        if (zfK > 0) sz[i] -= p[i].up * 9.5e-7f;                 // (the shader's)
        if (p[i].zd != p[i].z) { sz[i] = (env[10] * p[i].zd + env[14]) / -p[i].zd; if (sz[i] < -0.9999f) sz[i] = -0.9999f; }      // (a halo's corner: its depth is that of a place nearer the eye)
    }
    float area = (sx[1] - sx[0]) * (sy[2] - sy[0]) - (sx[2] - sx[0]) * (sy[1] - sy[0]);
    if (area == 0) return;
    float minx = fminf(sx[0], fminf(sx[1], sx[2])), maxx = fmaxf(sx[0], fmaxf(sx[1], sx[2]));
    float miny = fminf(sy[0], fminf(sy[1], sy[2])), maxy = fmaxf(sy[0], fmaxf(sy[1], sy[2]));
    int x0 = minx < 0 ? 0 : (int)minx, x1 = maxx > W - 1 ? W - 1 : (int)maxx;
    int y0 = miny < 0 ? 0 : (int)miny, y1 = maxy > H - 1 ? H - 1 : (int)maxy;
    if (x0 > x1 || y0 > y1) return;
    tris++;
    bool blend = flags & DRAW_BLEND, sky = flags & DRAW_SKY, glow = flags & (DRAW_SKY | DRAW_GLOW);
    float inv = 1 / area; const float k = env[28], knee = (float)HAZE_KNEE, even = (float)HAZE_EVEN * k;
    for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; x++) {
            float px = x + 0.5f, py = y + 0.5f;
            float w0 = ((sx[1] - px) * (sy[2] - py) - (sx[2] - px) * (sy[1] - py)) * inv;
            float w1 = ((sx[2] - px) * (sy[0] - py) - (sx[0] - px) * (sy[2] - py)) * inv;
            float w2 = 1 - w0 - w1;
            if (w0 < 0 || w1 < 0 || w2 < 0) continue;
            float z = w0 * sz[0] + w1 * sz[1] + w2 * sz[2];
            float* dp = &depth[y * W + x];
            if (zfK > 0 && !sky && !blend && !(flags & (DRAW_TOP | DRAW_GLOW | DRAW_MELT))) {      // (the tools' search for faces lying on one another: above)
                const float u0 = w0 * iw[0], u1 = w1 * iw[1], u2 = w2 * iw[2], us = 1 / (u0 + u1 + u2), vw = us;      // how far off along the view's axis
                const float c3[3] = {(u0 * p[0].r + u1 * p[1].r + u2 * p[2].r) * us, (u0 * p[0].g + u1 * p[1].g + u2 * p[2].g) * us, (u0 * p[0].b + u1 * p[1].b + u2 * p[2].b) * us};
                const int i = y * W + x; const float step = 2.0f / 16777216.0f;
                const bool by = zfW[i] < 1e29f && (fabsf(z - *dp) < 4 * zfK * step || fabsf(vw - zfW[i]) < 0.0002f), other = fabsf(c3[0] - zfC[i * 3]) + fabsf(c3[1] - zfC[i * 3 + 1]) + fabsf(c3[2] - zfC[i * 3 + 2]) > 0.09f || zfAny;
                if (z < *dp) { zfM[i] = by ? (zfM[i] || other) : 0; zfW[i] = vw; for (int c = 0; c < 3; c++) zfC[i * 3 + c] = c3[c]; }
                else if (by && other) zfM[i] = 1;
            }
            if (!sky && !(flags & DRAW_TOP)) {
                if (blend) { if (z - ((flags & DRAW_GLOW) ? 0 : 3e-6f) > *dp) continue; }      // decals win ties
                else { if (z >= *dp) continue; *dp = z; }
            }
            float q0 = w0 * iw[0], q1 = w1 * iw[1], q2 = w2 * iw[2], qs = 1 / (q0 + q1 + q2);
            q0 *= qs; q1 *= qs; q2 *= qs;
            float r = q0 * p[0].r + q1 * p[1].r + q2 * p[2].r, g = q0 * p[0].g + q1 * p[1].g + q2 * p[2].g;
            float b = q0 * p[0].b + q1 * p[1].b + q2 * p[2].b, a = q0 * p[0].a + q1 * p[1].a + q2 * p[2].a;
            if (beamDraw) {      // the beams, for this pixel (as the page's shader has them: web/electroliner.js, FS)
                const float* B = env + ENV_BEAM;
                const float vx = q0 * p[0].x + q1 * p[1].x + q2 * p[2].x, vy = q0 * p[0].y + q1 * p[1].y + q2 * p[2].y, vz = q0 * p[0].z + q1 * p[1].z + q2 * p[2].z;
                float nx = q0 * p[0].nx + q1 * p[1].nx + q2 * p[2].nx, ny = q0 * p[0].ny + q1 * p[1].ny + q2 * p[2].ny, nz = q0 * p[0].nz + q1 * p[1].nz + q2 * p[2].nz;
                const float nl = sqrtf(nx * nx + ny * ny + nz * nz), ni = (nx * vx + ny * vy + nz * vz > 0 ? -1.0f : 1.0f) / (nl > 1e-6f ? nl : 1e-6f);      // (the side of the face the eye sees)
                nx *= ni; ny *= ni; nz *= ni;
                float lr = 0, lg = 0, lb = 0;
                for (int i = 0; i < beamDraw; i++) {
                    const float* P = env + ENV_BEAM_POS + 3 * i; const float* D = env + ENV_BEAM_DIR + 3 * i; const float* C = env + ENV_BEAM_COL + 3 * i; const float* F = env + ENV_BEAM_FLOOR + 4 * i;
                    float Lx = P[0] - vx, Ly = P[1] - vy, Lz = P[2] - vz; const float d2 = Lx * Lx + Ly * Ly + Lz * Lz, li = 1 / sqrtf(d2 > 1e-4f ? d2 : 1e-4f);
                    Lx *= li; Ly *= li; Lz *= li;
                    const float ca = -(Lx * D[0] + Ly * D[1] + Lz * D[2]);
                    if (ca <= B[3] || d2 * B[6] >= 1) continue;
                    const float cone = sstep(B[2], B[1], ca) + B[4] * sstep(B[3], B[2], ca), w = 1 - d2 * B[6], att = w * w / (1 + d2 * B[5]);
                    const float ndl = nx * Lx + ny * Ly + nz * Lz, turned = 1 + 20 * ndl;      // (a face turned away from the lamp: nothing, from three degrees past edge-on)
                    const float face = (B[7] + (1 - B[7]) * (ndl > 0 ? ndl : 0)) * (turned < 0 ? 0 : turned > 1 ? 1 : turned);
                    float fl = F[0] * vx + F[1] * vy + F[2] * vz + F[3]; fl = fl < 0 ? 0 : fl > 1 ? 1 : fl;      // (nothing far below its track)
                    const float kb = cone * att * face * fl;
                    lr += C[0] * kb; lg += C[1] * kb; lb += C[2] * kb;
                }
                r += (q0 * p[0].ar + q1 * p[1].ar + q2 * p[2].ar) * lr; g += (q0 * p[0].ag + q1 * p[1].ag + q2 * p[2].ag) * lg; b += (q0 * p[0].ab + q1 * p[1].ab + q2 * p[2].ab) * lb;
            }
            if (!glow) {
                float off = q0 * p[0].d + q1 * p[1].d + q2 * p[2].d;
                if (flags & DRAW_HAZE) { const float vx = q0 * p[0].x + q1 * p[1].x + q2 * p[2].x, vy = q0 * p[0].y + q1 * p[1].y + q2 * p[2].y, vz = q0 * p[0].z + q1 * p[1].z + q2 * p[2].z; off = sqrtf(vx * vx + vy * vy + vz * vz); }      // (the great plain's faces are 55 km long: by the pixel, as the page's shader has it)
                const float d = (off < knee ? off : knee) * k, f = expf(-d * d - (off > knee ? (off - knee) * even : 0));
                r = env[25] + (r - env[25]) * f; g = env[26] + (g - env[26]) * f; b = env[27] + (b - env[27]) * f;
            }
            u8* c = &color[(y * W + x) * 4];
            if (flags & DRAW_MELT) { const float dd = q0 * p[0].d + q1 * p[1].d + q2 * p[2].d, fd = (float)((MELT_END - dd) / (MELT_END - MELT_FULL)); a = fd < 0 ? 0 : fd > 1 ? 1 : fd; }
            else if (!blend) a = 1;
            else if ((flags & DRAW_GLOW) && !(flags & DRAW_FAR)) { float dd = q0 * p[0].d + q1 * p[1].d + q2 * p[2].d, fd = (380 - dd) / 240; a *= fd < 0 ? 0 : fd > 1 ? 1 : fd; }     // lamplight on the ground fades with distance
            float o[3] = {r, g, b};
            for (int i = 0; i < 3; i++) {
                float val = o[i] * a * 255 + c[i] * (1 - a);
                c[i] = (u8)(val < 0 ? 0 : val > 255 ? 255 : val);
            }
        }
}

void gfx_draw(int mesh, const float* xf, int first, int count, int flags) {
    const SMesh& m = meshes[mesh - 1];
    calls++; sent += count / 3; vsent += m.nv;
    SV* tv = (SV*)malloc(sizeof(SV) * (size_t)m.nv);
    const float lampsNow = env[flags & DRAW_HOURS ? ENV_HOURS : ENV_LIT];      // (how far the lamps of what is drawn have come on)
    beamDraw = (flags & DRAW_NO_BEAM) ? 0 : (int)env[ENV_BEAM] < BEAM_MAX ? (int)env[ENV_BEAM] : BEAM_MAX;
    for (int i = 0; i < m.nv; i++) {
        Vertex v = m.v[i]; SV& o = tv[i];
        o.x = xf[0] * v.p[0] + xf[4] * v.p[1] + xf[8] * v.p[2] + xf[12];
        o.y = xf[1] * v.p[0] + xf[5] * v.p[1] + xf[9] * v.p[2] + xf[13];
        o.z = xf[2] * v.p[0] + xf[6] * v.p[1] + xf[10] * v.p[2] + xf[14];
        o.d = sqrtf(o.x * o.x + o.y * o.y + o.z * o.z);
        o.zd = o.z; o.up = 0;
        if (m.halo[i] < 0) {      // a corner of a lamp's halo (gfx.h, halo; the page's shader does the same, step for step): off the lamp in the picture's plane, turned to the eye
            const int code = (int)v.n[2] + 127, kind = code / HALO_STEPS; const float turn = (float)(code - kind * HALO_STEPS) * (6.2831853f / HALO_STEPS);
            const float reach = (float)(-m.halo[i] - 1) / 64.0f * sqrtf(xf[0] * xf[0] + xf[1] * xf[1] + xf[2] * xf[2]), ox = reach * cosf(turn), oy = reach * sinf(turn);
            const float away = o.d > 0.001f ? o.d : 0.001f; float shown = 1, lift = (float)HALO_LIFT;
            if (kind != HALO_BARE) {
                float a[3] = {v.n[0] / 127.0f, v.n[1] / 127.0f, 0}; a[2] = 1 - fabsf(a[0]) - fabsf(a[1]);      // the lamp's axis, folded back off the square
                if (a[2] < 0) { const float fx = (1 - fabsf(a[1])) * (a[0] < 0 ? -1.0f : 1.0f), fy = (1 - fabsf(a[0])) * (a[1] < 0 ? -1.0f : 1.0f); a[0] = fx; a[1] = fy; }
                float e[3] = {xf[0] * a[0] + xf[4] * a[1] + xf[8] * a[2], xf[1] * a[0] + xf[5] * a[1] + xf[9] * a[2], xf[2] * a[0] + xf[6] * a[1] + xf[10] * a[2]};
                const float el = sqrtf(e[0] * e[0] + e[1] * e[1] + e[2] * e[2]), ei = 1 / (el > 1e-6f ? el : 1e-6f); for (float& q : e) q *= ei;
                const float ca = -(e[0] * o.x + e[1] * o.y + e[2] * o.z) / away;      // the cosine of the angle at the lamp between its axis and the eye
                if (kind == HALO_BEAM) { shown = sstep(0, (float)HALO_BEAM_COS, ca); const float behind = -(ox * e[0] + oy * e[1]), up = (behind > 0 ? behind : 0) / (ca > 0.001f ? ca : 0.001f), most = (float)HALO_FACE * reach; lift = up < most ? up : most; }
                else shown = sstep((float)HALO_SHADE_COS, 0, ca);
            }
            if (shown > 0) { o.x += ox; o.y += oy; }
            o.d = sqrtf(o.x * o.x + o.y * o.y + o.z * o.z);
            o.zd = o.z * (1 - (lift < 0.5f * away ? lift : 0.5f * away) / (o.d > 0.001f ? o.d : 0.001f));      // (towards the eye, for the depth alone)
            o.r = v.c[0] / 255.f; o.g = v.c[1] / 255.f; o.b = v.c[2] / 255.f; o.a = v.c[3] / 255.f * shown;
            o.ar = o.ag = o.ab = o.nx = o.ny = 0; o.nz = 1;
            continue;
        }
        float L[3] = {1, 1, 1};
        float nl2 = v.n[0] * v.n[0] + v.n[1] * v.n[1] + v.n[2] * v.n[2]; bool glass = nl2 > 6.25f, surf = nl2 > 3.06f && !glass; float ninv = glass ? 1 / 3.0f : surf ? 0.5f : 1.0f; if (surf && lit_share(sqrtf(nl2)) < 1) ninv *= LIT_WHOLE * 4 / 127.0f / sqrtf(nl2); const int mark = mark_of(sqrtf(nl2)); o.up = mark < 4 ? mark : mark < 6 ? 1 : mark < 8 ? 3 : 2; const bool strip = lit_seen(sqrtf(nl2)); if (mark || strip) ninv = 1 / sqrtf(nl2); Col vc = mark_colour(mark, Col{v.c[0], v.c[1], v.c[2], v.c[3]});      // (what lies on a wall, windows: drawn as from near by, whatever the distance)      // a normal of length 2: a surface a lamp lights, not a lamp; of length 3: stained glass (gfx.h)
        if (const double sm = snow_of(sqrtf(nl2))) { ninv = 1 / sqrtf(nl2); const double k = sm * env[ENV_SNOW]; vc.r = (u8)(vc.r + (SNOW_WHITE.r - vc.r) * k); vc.g = (u8)(vc.g + (SNOW_WHITE.g - vc.g) * k); vc.b = (u8)(vc.b + (SNOW_WHITE.b - vc.b) * k); }      // (snow lies on it: gfx.h, SNOW_MARK)
        // a face lit on the side one sees: turned to the eye (the shader's)
        if (strip && (xf[0] * v.n[0] + xf[4] * v.n[1] + xf[8] * v.n[2]) * o.x + (xf[1] * v.n[0] + xf[5] * v.n[1] + xf[9] * v.n[2]) * o.y + (xf[2] * v.n[0] + xf[6] * v.n[1] + xf[10] * v.n[2]) * o.z > 0) for (float& c : v.n) c = -c;
        bool lamp = !(flags & (DRAW_SKY | DRAW_GLOW | DRAW_BLEND)) && (vc.a / 255.f + 0.002f < lampsNow || vc.a == LAMP_ALWAYS);
        // a floodlit face (the floodlit tops' threshold, 150/255, on a face not dark): its own colour in warm floodlight (the shader's)
        const bool flood = lamp && vc.a == 150 && (vc.r >= 64 || vc.g >= 64 || vc.b >= 64);
        const float share = lamp && surf ? (float)lit_share(sqrtf(nl2)) : 1.0f;      // (how much of its lamp's light a lamplit surface has: gfx.h, LIT_PARTS)
        float D[3] = {1, 1, 1};                                                       // the light with the lamp out
        if ((!lamp || share < 1) && !(flags & (DRAW_SKY | DRAW_GLOW))) {
            float ndl = (v.n[0] * xf[16] + v.n[1] * xf[17] + v.n[2] * xf[18]) * ninv; if (ndl < 0) ndl = 0;
            float hemi = 0.5f + 0.5f * (v.n[0] * xf[19] + v.n[1] * xf[20] + v.n[2] * xf[21]) * ninv;
            for (int c = 0; c < 3; c++) D[c] = env[22 + c] + (env[19 + c] - env[22 + c]) * hemi + env[16 + c] * ndl;
            if ((flags & DRAW_INDOOR) && lampsNow > 0.002f) { const float in[3] = {0.60f, 0.52f, 0.40f}; for (int c = 0; c < 3; c++) if (D[c] < in[c]) D[c] = in[c]; }
        }
        if (flood) { L[0] = 1; L[1] = 0.90f; L[2] = 0.74f; }
        else if (lamp) { L[0] = 1; L[1] = surf ? 0.86f : 0.82f; L[2] = surf ? 0.62f : 0.55f; }
        else for (int c = 0; c < 3; c++) L[c] = D[c];
        float cr = vc.r / 255.f, cg = vc.g / 255.f, cb = vc.b / 255.f;
        if (beamDraw) {      // what the beams light: the surface's own colour, unless it is a lamp, a lit window, a lamplit or floodlit face or stained glass
            const float mk = glass ? 0.0f : lamp ? 1 - share : 1.0f;
            o.ar = cr * mk; o.ag = cg * mk; o.ab = cb * mk;
            o.nx = xf[0] * v.n[0] + xf[4] * v.n[1] + xf[8] * v.n[2]; o.ny = xf[1] * v.n[0] + xf[5] * v.n[1] + xf[9] * v.n[2]; o.nz = xf[2] * v.n[0] + xf[6] * v.n[1] + xf[10] * v.n[2];
        } else o.ar = o.ag = o.ab = o.nx = o.ny = o.nz = 0;
        if (flood) { const float k = 0.66f; cr = cr * k + 0.03f; cg = cg * k + 0.025f / 0.90f; cb = cb * k + 0.015f / 0.74f; o.d *= share < 1 ? 1 - 0.275f * share : 0.725f; }
        else if (lamp && cg < cr * 0.35f) { cr *= 1.25f; cg *= 1.25f; cb *= 1.25f; L[0] = L[1] = L[2] = 1; o.d *= 0.45f; }     // a red lamp: a tail marker
        else if (lamp && surf) { cr = cr * 1.25f + 0.10f; cg = cg * 1.25f + 0.10f; cb = cb * 1.25f + 0.10f; }
        else if (lamp) { float pane = (cr < 0.25f && cg < 0.25f && cb < 0.25f) ? (0.46f + 2.3f * cr) * (mark >= WIN_PANE && v.c[0] >= WIN_HALL ? (float)HALL_GLOW : 1.0f) : 1.0f; cr = (cr * 0.75f + 0.69f) * pane; cg = (cg * 0.75f + 0.69f) * pane; cb = (cb * 0.75f + 0.69f) * pane; o.d *= 0.45f; }      // (a window pane: dimmer, by its own shade)   // lamps carry further through the haze
        if ((flags & DRAW_DIM) && !lamp) { L[0] *= 0.82f; L[1] *= 0.82f; L[2] *= 0.82f; }
        if ((flags & DRAW_SHADE) && !lamp) { float k = 0.42f + 0.58f * (lampsNow * 4 > 1 ? 1 : lampsNow * 4); L[0] *= k; L[1] *= k; L[2] *= k; }
        o.r = cr * L[0]; o.g = cg * L[1]; o.b = cb * L[2]; o.a = vc.a / 255.f;
        if (share < 1) {      // the rest of its look is what it is with the lamp out
            o.r = o.r * share + vc.r / 255.f * D[0] * (1 - share); o.g = o.g * share + vc.g / 255.f * D[1] * (1 - share); o.b = o.b * share + vc.b / 255.f * D[2] * (1 - share);
        }
        if (glass && !(flags & (DRAW_SKY | DRAW_GLOW))) {      // stained glass: after dark lit from within, glowing in its own colours
            float on = (lampsNow - 0.10f) * 2.5f; on = on < 0 ? 0 : on > 1 ? 1 : on;
            o.r = o.r * (1 - on) + (cr * 2.9f + 0.03f) * on; o.g = o.g * (1 - on) + (cg * 2.9f + 0.025f) * on; o.b = o.b * (1 - on) + (cb * 2.9f + 0.012f) * on;
            o.a *= 1 - 0.34f * on; o.d *= 1 - 0.55f * on;
        }
    }
    const float nearZ = env[14] / (env[10] - 1) * 1.01f;      // the projection's own near plane
    for (int i = first; i + 2 < first + count; i += 3) {
        SV in[3] = {tv[m.idx[i]], tv[m.idx[i + 1]], tv[m.idx[i + 2]]}, out[4]; int n = 0;
        for (int a = 0; a < 3; a++) {                         // clip against the near plane
            const SV &A = in[a], &B = in[(a + 1) % 3];
            bool ia = A.z < -nearZ, ib = B.z < -nearZ;
            if (ia) out[n++] = A;
            if (ia != ib) {
                float t = (-nearZ - A.z) / (B.z - A.z); SV c;
                const float* fa = &A.x; const float* fb = &B.x; float* fc = &c.x;
                for (int j = 0; j < SV_FLOATS; j++) fc[j] = fa[j] + (fb[j] - fa[j]) * t;
                out[n++] = c;
            }
        }
        if (farClip && n >= 3) {                              // (and, if asked, against the far plane, as the page's backend does)
            const float farZ = env[14] / (env[10] + 1); SV fc[6]; int m2 = 0;
            for (int a = 0; a < n; a++) {
                const SV &A = out[a], &B = out[(a + 1) % n];
                bool ia = A.z > -farZ, ib = B.z > -farZ;
                if (ia) fc[m2++] = A;
                if (ia != ib) {
                    float t = (-farZ - A.z) / (B.z - A.z); SV c;
                    const float* fa = &A.x; const float* fb = &B.x; float* fq = &c.x;
                    for (int j = 0; j < SV_FLOATS; j++) fq[j] = fa[j] + (fb[j] - fa[j]) * t;
                    fc[m2++] = c;
                }
            }
            for (int k = 1; k + 1 < m2; k++) { SV q[3] = {fc[0], fc[k], fc[k + 1]}; raster(q, flags); }
            continue;
        }
        if (n >= 3) raster(out, flags);
        if (n == 4) { SV q[3] = {out[0], out[2], out[3]}; raster(q, flags); }
    }
    free(tv);
}
