// The drawing backend. Two implementations: web/electroliner.js (WebGL 2) and
// gfx_soft.cpp (a software rasteriser for native tests and PNG renders).
#pragma once
#include "base.h"

struct Vertex { float p[3]; float n[3]; u8 c[4]; };   // 28 bytes, as a mesh is built
// ... and 20 as it is handed to the backend (MeshBuilder::finish): the normal's direction in three signed bytes (times 127)
// and its length, which says what the surface is (0, 1, 2 or 3: see below), in the fourth (over 4, times 127)
struct GpuVertex { float p[3]; signed char n[4]; u8 c[4]; };

enum { DRAW_BLEND = 1, DRAW_SKY = 2, DRAW_GLOW = 4, DRAW_FAR = 8, DRAW_HAZE = 16, DRAW_INDOOR = 32, DRAW_DIM = 64, DRAW_SHADE = 128, DRAW_TOP = 256, DRAW_MELT = 512 };   // shade: a car's interior seen from outside: by day it lies in the car's shadow, darker than the daylight outside   // dim: seen from inside the car, where the eye is adjusted to the daylight outside;   // indoor: lit by its own lamps once they are on;   // haze: seen through thin haze only (distant landmarks);   // far: a glow seen at any distance (a lamp's own halo, not light on the ground)
// melt: solid near by, thinning away with distance to nothing at MELT_END, so that a fine pattern (the rows of a field's crop) neither
// flickers far off nor comes and goes at once; it takes its place in depth as an opaque mesh does, and is drawn after those
const double MELT_FULL = 110.0, MELT_END = 260.0;      // (web/electroliner.js, FS, has the same two)
// top: drawn over everything, with no depth test (the name boards; drawn last)
//   // sky: unlit, no fog, no depth; glow: unlit, no fog; glow and blend: fades out beyond 380 m

// gfx_begin env: proj[16] sunCol[3] skyAmb[3] gndAmb[3] fogCol[3] fogDensity lit spare[2] beams[60]  (92 floats)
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
// beams: spotlights worked out for each pixel, up to BEAM_MAX of them: trains' headlights, where Settings has them so
// (sim.cpp, beams_collect; none, and all of this zero, by day and with the settings off: the backends then draw exactly as
// they did before there were any). At ENV_BEAM:
//   0      how many lights there are (0 to BEAM_MAX)
//   1..3   the cosines of three half-angles, the same for every light: within the first a beam is at its full strength, from
//          there it falls smoothly to nothing at the second, and between the second and the third lies the spill, a faint
//          light round the beam
//   4      the spill's strength, as a share of the beam's
//   5      1 / d0^2: the light falls off with the distance d from the lamp as 1 / (1 + (d / d0)^2) ...
//   6      1 / reach^2: ... times (1 - (d / reach)^2)^2, which takes it smoothly to nothing at its reach
//   7      what a face edge-on to the lamp catches of it (a face square to the lamp catches all, one edge-on this share, so
//          that the track, lit at a grazing angle, and thin many-sided things, poles and rails, do not go dark; a face turned
//          away from the lamp catches nothing, the share falling to nothing over the first three degrees past edge-on: so
//          the roadway of a bridge over the track is not lit from below)
//   8..19  each lamp in turn (three floats), in the eye's space (the space the modelview of gfx_draw leads to)
//   20..31 the way each points there, a unit vector
//   32..43 each one's colour times its strength
//   44..59 each one's floor (four floats: a plane in the eye's space, xyz and w): a light reaches nothing far below the track
//          its train stands on, which stands for the shadow of the structure, the bridge or the fill that carries the track
//          (the street under the 'L', the water under a bridge). A place P is lit by the share dot(xyz, P) + w of the
//          light, held between 0 and 1
// What they light: a surface's own colour, where the surface is none of a lamp, a lit window, a lamplit or floodlit face,
// stained glass, the sky, a glow, or a car's inside (DRAW_SKY, GLOW, HAZE, INDOOR, DIM, SHADE, TOP are never lit by them).
// They cast no shadows (but for the floor).
const int BEAM_MAX = 4, ENV_LIT = 29, ENV_BEAM = 32, ENV_BEAM_POS = ENV_BEAM + 8, ENV_BEAM_DIR = ENV_BEAM_POS + 3 * BEAM_MAX, ENV_BEAM_COL = ENV_BEAM_DIR + 3 * BEAM_MAX, ENV_BEAM_FLOOR = ENV_BEAM_COL + 3 * BEAM_MAX, ENV_FLOATS = ENV_BEAM_FLOOR + 4 * BEAM_MAX;      // (92 floats)
const int DRAW_NO_BEAM = DRAW_SKY | DRAW_GLOW | DRAW_HAZE | DRAW_INDOOR | DRAW_DIM | DRAW_SHADE | DRAW_TOP;       // (the page's backend has the same list: web/electroliner.js, gfx_draw)
// gfx_draw xf:   modelview[16] sunDirModel[3] upDirModel[3]                   (22 floats)
// The modelview is built in double precision relative to the camera, so the
// floats the backend sees are always small.
extern "C" {
int gfx_mesh_create(const GpuVertex* v, int nv, const u32* idx, int ni);
// The same a little at a time, over several frames: room for a mesh, then a run of its vertices (from v0 on) and one of its
// indices (from i0 on), as often as it takes. It is not to be drawn until all of it is there.
int gfx_mesh_room(int nv, int ni);
void gfx_mesh_fill(int id, int v0, const GpuVertex* v, int nv, int i0, const u32* idx, int ni);
void gfx_mesh_destroy(int id);
void gfx_begin(int w, int h, const float* env);
// Start a nearer layer over what is drawn so far: a new projection (the first 16 floats of
// env) and a cleared depth buffer. The far layer holds the sky and the distant skyline.
void gfx_layer(const float* env);
void gfx_draw(int mesh, const float* xf, int first, int count, int flags);
void gfx_end();
}

struct Mesh { int id = 0, nOpaque = 0, nBlend = 0; float lo[3] = {0, 0, 0}, hi[3] = {0, 0, 0}; };      // lo, hi: the box its points lie in (what is not in the picture is not drawn: draw_run, src/sim.cpp)

struct MeshBuilder {
    Vec<Vertex> v;
    Vec<u32> io, ib;    // opaque and blended triangles
    u32 vert(V3 p, V3 n, Col c);
    void tri(u32 a, u32 b, u32 c, bool blend = false);
    // flat-shaded quad, corners in order around the face; normal from the winding
    void quad(V3 a, V3 b, V3 c, V3 d, Col col, bool blend = false);
    // recompute smooth normals for vertices >= v0 from opaque triangles >= i0
    void smooth(int v0, int i0);
    // the first half of finish(), the part that takes time, `most` vertices of it at a go (true: done). Nothing may be added
    // once it is begun, until finish() or clear()
    bool pack(int most = 0x7fffffff);
    // the second half in pieces: what was packed is handed to the backend, `most` bytes of it at a go (taken off `most`; true: all
    // of it is over). finish() hands over what is left and gives the mesh; clear() lets a mesh go that was begun and not finished
    bool hand(int& most);
    Mesh finish();
    void clear();       // let go of all it holds, and open for the next thing
    int po = 0, pb = 0, pv = 0; bool packed = false; float b0[3] = {0, 0, 0}, b1[3] = {0, 0, 0};      // (pack: its opaque and blended indices, the vertices done, that it is done, and the box they lie in)
    int gid = 0, hv = 0, hi = 0;                          // (hand: the mesh begun, and how many of its vertices and indices are over)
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
