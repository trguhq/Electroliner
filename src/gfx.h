// The drawing backend. Two implementations: web/electroliner.js (WebGL 2) and
// gfx_soft.cpp (a software rasteriser for native tests and PNG renders).
#pragma once
#include "base.h"

struct Vertex { float p[3]; float n[3]; u8 c[4]; };   // 28 bytes, as a mesh is built
// ... and 20 as it is handed to the backend (MeshBuilder::finish): the normal's direction in three signed bytes (times 127)
// and its length, which says what the surface is (0, 1, 2 or 3: see below), in the fourth (over 4, times 127)
struct GpuVertex { float p[3]; signed char n[4]; u8 c[4]; };

enum { DRAW_BLEND = 1, DRAW_SKY = 2, DRAW_GLOW = 4, DRAW_FAR = 8, DRAW_HAZE = 16, DRAW_INDOOR = 32, DRAW_DIM = 64, DRAW_SHADE = 128, DRAW_TOP = 256 };   // shade: a car's interior seen from outside: by day it lies in the car's shadow, darker than the daylight outside   // dim: seen from inside the car, where the eye is adjusted to the daylight outside;   // indoor: lit by its own lamps once they are on;   // haze: seen through thin haze only (distant landmarks);   // far: a glow seen at any distance (a lamp's own halo, not light on the ground)
// top: drawn over everything, with no depth test (the name boards; drawn last)
//   // sky: unlit, no fog, no depth; glow: unlit, no fog; glow and blend: fades out beyond 380 m

// gfx_begin env: proj[16] sunCol[3] skyAmb[3] gndAmb[3] fogCol[3] fogDensity lit spare[2]  (32 floats)
// lit: how far lamps have come on, 0 by day. In an opaque triangle a vertex's alpha is
// not transparency but a lamp's threshold: the vertex glows warm once lit exceeds it
// (0 = on from dusk to dawn, 1 = never). So windows light one by one as it gets dark.
// A lamp whose colour is strongly red glows red (tail markers); any other glows warm white.
// A lamp of a dark colour (every channel under a quarter) is a window pane: a lit room behind glass, dimmer than a bulb,
// and dimmer or brighter by its own shade (times 0.46 + 2.3 red).
// A vertex whose normal has length 2 is not a lamp but a surface a lamp lights (the walls and floor of a lit room): once
// its lamp is on it shows its own colour in warm lamplight, and no brighter.
// A vertex whose normal has length 3 is stained glass: lit as any surface by day (dark jewel colours), and as night falls
// (whatever its alpha, opaque or blended) glowing in its own colour, lit from within; blended, a little more see-through,
// so that the lit inside shows through it.
const int ENV_FLOATS = 32, ENV_LIT = 29;
// gfx_draw xf:   modelview[16] sunDirModel[3] upDirModel[3]                   (22 floats)
// The modelview is built in double precision relative to the camera, so the
// floats the backend sees are always small.
extern "C" {
int gfx_mesh_create(const GpuVertex* v, int nv, const u32* idx, int ni);
void gfx_mesh_destroy(int id);
void gfx_begin(int w, int h, const float* env);
// Start a nearer layer over what is drawn so far: a new projection (the first 16 floats of
// env) and a cleared depth buffer. The far layer holds the sky and the distant skyline.
void gfx_layer(const float* env);
void gfx_draw(int mesh, const float* xf, int first, int count, int flags);
void gfx_end();
}

struct Mesh { int id = 0, nOpaque = 0, nBlend = 0; };

struct MeshBuilder {
    Vec<Vertex> v;
    Vec<u32> io, ib;    // opaque and blended triangles
    u32 vert(V3 p, V3 n, Col c);
    void tri(u32 a, u32 b, u32 c, bool blend = false);
    // flat-shaded quad, corners in order around the face; normal from the winding
    void quad(V3 a, V3 b, V3 c, V3 d, Col col, bool blend = false);
    // recompute smooth normals for vertices >= v0 from opaque triangles >= i0
    void smooth(int v0, int i0);
    Mesh finish();
};
void mesh_free(Mesh& m);
// A run of a mesh's triangles that lie together (`count` indices from `first` among its opaque ones, or among its
// see-through ones) and the box that holds them, in the mesh's own coordinates: so that a mesh spread over a long way can be
// drawn in parts, those the eye can see.
struct MeshPart { float lo[3], hi[3]; int first, count; };
// Cut a builder's triangles into such runs, the opaque ones or the see-through ones, in the order they were made (nothing
// is moved, so the whole is drawn as it would be in one piece): a new run begins where the next triangle would make the
// run's box wider than `span` on the ground, east to west or north to south. Before finish().
void mesh_parts(const MeshBuilder& mb, bool blend, double span, Vec<MeshPart>& parts);
