// One building of the kit (src/kit.h) by itself, on a plain of its own, from wherever one likes, in a second or two: to be laid
// beside a photograph. (tools/shot.cpp shows it in its street.)
//   build/kitview <out.png> <number or part of its slug> <view> [<view> ...]     several views side by side
//   a view:  az,el,dist[,fov[,at]]     from the compass bearing az (0 north of it, 90 east, 180 south), el degrees up from its middle,
//            dist metres off (0: as far as shows it whole), fov degrees across (0: 40), looking at `at` metres over the ground (default: its middle)
//   HOUR=21 night (every lamp that is ever lit); FINE=0|1|2 its form (far, near, close; default by the distance, as the page has it);
//   SIZE=900x700 one view's picture; EYE=x,z,h  the eye itself, in metres from the plan's origin (for the first view: from a train)
#include "../src/kit.h"
#include "../src/gfx_soft.h"
#include "png.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
int main(int argc, char** argv) {
    if (argc < 4) { fprintf(stderr, "usage: kitview out.png number|slug az,el,dist[,fov[,at]] ...\n"); return 2; }
    int k = -1;
    if (strspn(argv[2], "0123456789") == strlen(argv[2])) k = atoi(argv[2]);
    else for (int i = 0; i < NKIT; i++) if (strstr(KIT_NAMES[i], argv[2])) { k = i; break; }
    if (k < 0 || k >= NKIT) { fprintf(stderr, "no such building: %s\n", argv[2]); return 1; }
    int W = 900, H = 700; if (getenv("SIZE")) sscanf(getenv("SIZE"), "%dx%d", &W, &H);
    const bool night = getenv("HOUR") && (atof(getenv("HOUR")) > 20 || atof(getenv("HOUR")) < 5);
    double hi = 0, rad = 0; const KitBuilding& B = KIT_BUILDING[k];
    for (int i = 0; i < B.nmass; i++) { const KitMass& m = KIT_MASS[B.mass + i]; hi = m_max(hi, m.y1); for (int f = 0; f < m.nface; f++) { const KitFace& q = KIT_FACE[m.face + f]; rad = m_max(rad, m_sqrt((double)q.ax * q.ax + (double)q.az * q.az)); } }
    Mesh form[3]; long tris[3] = {0, 0, 0}; bool have[3] = {false, false, false};
    auto get = [&](int f) -> const Mesh& { if (!have[f]) { MeshBuilder mb; kit_model(mb, k, V3{0, 0, 0}, 1, 0, f, 0.5); tris[f] = (mb.io.n + mb.ib.n) / 3; form[f] = mb.finish(); have[f] = true; } return form[f]; };
    MeshBuilder gb; { const double G = 900; const Col g = {118, 116, 108, 255}; const u32 i = gb.vert(V3{-G, -0.02, -G}, V3{0, 1, 0}, g); gb.vert(V3{G, -0.02, -G}, V3{0, 1, 0}, g); gb.vert(V3{G, -0.02, G}, V3{0, 1, 0}, g); gb.vert(V3{-G, -0.02, G}, V3{0, 1, 0}, g); gb.tri(i, i + 2, i + 1); gb.tri(i, i + 3, i + 2);
        for (int q = -4; q <= 4; q++) for (int e = 0; e < 2; e++) { const double a = q * 50.0; const V3 p0 = e ? V3{a - 0.15, 0, -200} : V3{-200, 0, a - 0.15}, p1 = e ? V3{a + 0.15, 0, 200} : V3{200, 0, a + 0.15}; gb.quad(V3{p0.x, 0, p0.z}, V3{p0.x, 0, p1.z}, V3{p1.x, 0, p1.z}, V3{p1.x, 0, p0.z}, Col{104, 102, 96, 255}); } }
    const Mesh ground = gb.finish(); const int n = argc - 3; u8* out = (u8*)malloc((size_t)W * n * H * 4);
    for (int i = 0; i < n; i++) {
        double az = 135, el = 10, dist = 0, fov = 40, at = hi / 2; sscanf(argv[3 + i], "%lf,%lf,%lf,%lf,%lf", &az, &el, &dist, &fov, &at); if (fov <= 0) fov = 40;
        if (dist <= 0) dist = m_max(rad * 1.2, hi * 0.72 * W / H) / tan(fov * PI / 360) + rad * 0.35;
        const double a = az * PI / 180, e = el * PI / 180; V3 look = {0, at, 0}, eye = {dist * cos(e) * sin(a), at + dist * sin(e), -dist * cos(e) * cos(a)}; if (eye.y < 1.6) eye.y = 1.6;
        if (getenv("EYE") && i == 0) sscanf(getenv("EYE"), "%lf,%lf,%lf", &eye.x, &eye.z, &eye.y);
        const V3 f = normalize(look - eye); const V3 r = normalize(cross(f, V3{0, 1, 0})), u = cross(r, f), b = f * -1.0;
        float env[ENV_FLOATS]; memset(env, 0, sizeof env); const double fl = 1 / tan(fov * PI / 360), nz = 1, fz = 4000;
        env[0] = (float)fl; env[5] = (float)(fl * W / H); env[10] = (float)((fz + nz) / (nz - fz)); env[11] = -1; env[14] = (float)(2 * fz * nz / (nz - fz));
        const float day[14] = {0.86f, 0.80f, 0.70f, 0.40f, 0.45f, 0.52f, 0.27f, 0.26f, 0.23f, 0.68f, 0.77f, 0.86f, 0, 0}, dark[14] = {0.05f, 0.055f, 0.08f, 0.06f, 0.07f, 0.10f, 0.04f, 0.04f, 0.05f, 0.04f, 0.05f, 0.08f, 0, 1}; for (int q = 0; q < 14; q++) env[16 + q] = night ? dark[q] : day[q];
        gfx_begin(W, H, env);
        // the sun of a summer morning, from the south-east (LIGHT=az,el another)
        double la = 128, le = 48; if (getenv("LIGHT")) sscanf(getenv("LIGHT"), "%lf,%lf", &la, &le); const V3 sun = {cos(le * PI / 180) * sin(la * PI / 180), sin(le * PI / 180), -cos(le * PI / 180) * cos(la * PI / 180)};
        auto put = [&](const Mesh& m, bool blend) { if (!m.id) return; float xf[22]; const V3 ax[3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}, d = eye * -1.0; for (int c = 0; c < 3; c++) { xf[c * 4] = (float)dot(r, ax[c]); xf[c * 4 + 1] = (float)dot(u, ax[c]); xf[c * 4 + 2] = (float)dot(b, ax[c]); xf[c * 4 + 3] = 0; xf[16 + c] = (float)dot(sun, ax[c]); xf[19 + c] = (float)ax[c].y; }
            xf[12] = (float)dot(r, d); xf[13] = (float)dot(u, d); xf[14] = (float)dot(b, d); xf[15] = 1; const int cnt = blend ? m.nBlend : m.nOpaque; if (cnt) gfx_draw(m.id, xf, blend ? m.nOpaque : 0, cnt, blend ? DRAW_BLEND : 0); };
        const double away = m_max(0.0, length(V3{eye.x, 0, eye.z}) - rad); const int fine = getenv("FINE") ? atoi(getenv("FINE")) : away < 260 ? KIT_CLOSE : away < 4500 ? KIT_NEAR : KIT_FAR;
        put(ground, false); const Mesh& m = get(fine < 0 ? 0 : fine > 2 ? 2 : fine); put(m, false); put(m, true); gfx_end();
        const u8* px = soft_pixels(); for (int y = 0; y < H; y++) memcpy(out + ((size_t)y * W * n + (size_t)i * W) * 4, px + (size_t)y * W * 4, (size_t)W * 4);
    }
    if (!png_write(argv[1], out, W * n, H)) { fprintf(stderr, "cannot write %s\n", argv[1]); return 1; }
    for (int f = 0; f < 3; f++) get(f);
    printf("%s: %.0f m high, reaches %.0f m; triangles far %ld, near %ld, close %ld -> %s (%dx%d)\n", KIT_NAMES[k], hi, rad, tris[0], tris[1], tris[2], argv[1], W * n, H); return 0;
}
