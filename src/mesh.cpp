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
void MeshBuilder::quad(V3 a, V3 b, V3 c, V3 d, Col col, bool blend) {
    V3 n = normalize(cross(b - a, d - a));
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
Mesh MeshBuilder::finish() {
    Mesh m;
    m.nOpaque = io.n; m.nBlend = ib.n;
    for (int i = 0; i < ib.n; i++) io.push(ib[i]);
    if (io.n) m.id = gfx_mesh_create(v.d, v.n, io.d, io.n);
    v.release(); io.release(); ib.release();
    return m;
}
void mesh_free(Mesh& m) {
    if (m.id) gfx_mesh_destroy(m.id);
    m = Mesh();
}
