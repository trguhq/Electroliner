#include "gfx.h"

u32 MeshBuilder::vert(V3 p, V3 n, Col c) {
    Vertex x = {{(float)p.x, (float)p.y, (float)p.z}, {(float)n.x, (float)n.y, (float)n.z}, {c.r, c.g, c.b, c.a}};
    v.push(x);
    return (u32)(v.n - 1);
}
void MeshBuilder::tri(u32 a, u32 b, u32 c, bool blend) {
    Vec<u32>& i = blend ? ib : io;
    i.push(a); i.push(b); i.push(c);
}
void MeshBuilder::quad(V3 a, V3 b, V3 c, V3 d, Col col, bool blend, bool seen) {
    V3 n = normalize(cross(b - a, d - a)); if (seen) n = marked(n, LIT_SEEN);
    u32 i = vert(a, n, col); vert(b, n, col); vert(c, n, col); vert(d, n, col);
    tri(i, i + 1, i + 2, blend); tri(i, i + 2, i + 3, blend);
}
void MeshBuilder::smooth(int v0, int i0) {
    for (int i = v0; i < v.n; i++) v[i].n[0] = v[i].n[1] = v[i].n[2] = 0;
    for (int i = i0; i + 2 < io.n; i += 3) {
        Vertex &a = v[(int)io[i]], &b = v[(int)io[i + 1]], &c = v[(int)io[i + 2]];
        V3 pa = {a.p[0], a.p[1], a.p[2]}, pb = {b.p[0], b.p[1], b.p[2]}, pc = {c.p[0], c.p[1], c.p[2]};
        V3 n = cross(pb - pa, pc - pa);     // area weighted
        Vertex* t[3] = {&a, &b, &c};
        for (Vertex* x : t) { x->n[0] += (float)n.x; x->n[1] += (float)n.y; x->n[2] += (float)n.z; }
    }
    for (int i = v0; i < v.n; i++) {
        V3 n = normalize(V3{v[i].n[0], v[i].n[1], v[i].n[2]});
        v[i].n[0] = (float)n.x; v[i].n[1] = (float)n.y; v[i].n[2] = (float)n.z;
    }
}
void MeshBuilder::clear() { if (gid) gfx_mesh_destroy(gid); v.release(); io.release(); ib.release(); po = pb = pv = gid = hv = hi = 0; packed = false; }
bool MeshBuilder::pack(int most) {
    if (packed || !(io.n || ib.n)) return true;      // (one with nothing in it stays open: marked done, what is put in it next would go out unpacked)
    if (!pv) {
        po = io.n; pb = ib.n; for (int k = 0; k < 3; k++) { b0[k] = 1e30f; b1[k] = -1e30f; }
        for (int i = 0; i < ib.n; i++) io.push(ib[i]);
    }
    // packed into the backend's 20-byte vertices in place, front to back: vertex i is read whole before it is written,
    // and its 20 bytes end before vertex i + 1's 28 begin (a phone holds every mesh of the 6.5 km about the train)
    u8* out = (u8*)v.d;
    for (; pv < v.n && most > 0; pv++, most--) {
        const Vertex x = v[pv]; GpuVertex o;
        for (int k = 0; k < 3; k++) { o.p[k] = x.p[k]; if (x.p[k] < b0[k]) b0[k] = x.p[k]; if (x.p[k] > b1[k]) b1[k] = x.p[k]; }
        for (int k = 0; k < 4; k++) o.c[k] = x.c[k];
        const float l = m_sqrt(x.n[0] * x.n[0] + x.n[1] * x.n[1] + x.n[2] * x.n[2]);
        if (l < 1e-6f) o.n[0] = o.n[1] = o.n[2] = o.n[3] = 0;
        else {
            for (int k = 0; k < 3; k++) { const float q = x.n[k] / l * 127.0f; o.n[k] = (signed char)(q < 0 ? q - 0.5f : q + 0.5f); }
            const float q = (l < 4 ? l : 4.0f) / 4 * 127.0f; o.n[3] = (signed char)(q + 0.5f);
        }
        memcpy(out + sizeof(GpuVertex) * (usize)pv, &o, sizeof(GpuVertex));
    }
    return packed = pv >= v.n;
}
bool MeshBuilder::hand(int& most) {
    pack();
    if (!io.n) return true;
    if (!gid) gid = gfx_mesh_room(v.n, io.n);
    const int nv = (int)m_min(v.n - hv, most / (int)sizeof(GpuVertex)); most -= nv * (int)sizeof(GpuVertex);
    const int ni = hv + nv < v.n ? 0 : (int)m_min(io.n - hi, most / 4); most -= ni * 4;
    if (nv || ni) gfx_mesh_fill(gid, hv, (const GpuVertex*)(const void*)v.d + hv, nv, hi, io.d + hi, ni);
    hv += nv; hi += ni;
    return hv == v.n && hi == io.n;
}
Mesh MeshBuilder::finish() {
    pack();
    Mesh m; m.nOpaque = po; m.nBlend = pb; if (pv) for (int k = 0; k < 3; k++) { m.lo[k] = b0[k]; m.hi[k] = b1[k]; }
    if (gid) { int all = 0x7fffffff; hand(all); m.id = gid; gid = 0; }
    else if (io.n) m.id = gfx_mesh_create((const GpuVertex*)(const void*)v.d, v.n, io.d, io.n);
    clear();
    return m;
}
void mesh_parts(const MeshBuilder& mb, bool blend, double span, Vec<MeshPart>& parts) {
    const Vec<u32>& idx = blend ? mb.ib : mb.io;
    parts.n = 0;
    MeshPart cur = {{0, 0, 0}, {0, 0, 0}, 0, 0};
    for (int i = 0; i + 2 < idx.n; i += 3) {
        float lo[3] = {1e30f, 1e30f, 1e30f}, hi[3] = {-1e30f, -1e30f, -1e30f};
        for (int k = 0; k < 3; k++) { const float* q = mb.v[(int)idx[i + k]].p; for (int a = 0; a < 3; a++) { if (q[a] < lo[a]) lo[a] = q[a]; if (q[a] > hi[a]) hi[a] = q[a]; } }
        if (cur.count) {
            const float x0 = lo[0] < cur.lo[0] ? lo[0] : cur.lo[0], x1 = hi[0] > cur.hi[0] ? hi[0] : cur.hi[0], z0 = lo[2] < cur.lo[2] ? lo[2] : cur.lo[2], z1 = hi[2] > cur.hi[2] ? hi[2] : cur.hi[2];
            if (x1 - x0 > span || z1 - z0 > span) { parts.push(cur); cur.count = 0; }
        }
        if (!cur.count) { cur.first = i; for (int a = 0; a < 3; a++) { cur.lo[a] = lo[a]; cur.hi[a] = hi[a]; } }
        else for (int a = 0; a < 3; a++) { if (lo[a] < cur.lo[a]) cur.lo[a] = lo[a]; if (hi[a] > cur.hi[a]) cur.hi[a] = hi[a]; }
        cur.count += 3;
    }
    if (cur.count) parts.push(cur);
}
void mesh_free(Mesh& m) {
    if (m.id) gfx_mesh_destroy(m.id);
    m = Mesh();
}
