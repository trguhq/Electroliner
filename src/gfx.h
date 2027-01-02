// The drawing backend. Two implementations: web/electroliner.js (WebGL 2) and
// gfx_soft.cpp (a software rasteriser for native tests and PNG renders).
#pragma once
#include "base.h"

struct Vertex { float p[3]; float n[3]; u8 c[4]; };   // 28 bytes, as a mesh is built
// ... and 20 as it is handed to the backend (MeshBuilder::finish): the normal's direction in three signed bytes (times 127)
// and its length, which says what the surface is (0, 1, 2 or 3: see below), in the fourth (over 4, times 127)
struct GpuVertex { float p[3]; signed char n[4]; u8 c[4]; };

enum { DRAW_BLEND = 1, DRAW_SKY = 2, DRAW_GLOW = 4, DRAW_FAR = 8, DRAW_HAZE = 16, DRAW_INDOOR = 32, DRAW_DIM = 64, DRAW_SHADE = 128, DRAW_TOP = 256, DRAW_MELT = 512, DRAW_HOURS = 1024 };   // shade: a car's interior seen from outside: by day it lies in the car's shadow, darker than the daylight outside   // dim: seen from inside the car, where the eye is adjusted to the daylight outside;   // indoor: lit by its own lamps once they are on;   // haze: seen through thin haze only (distant landmarks);   // far: a glow seen at any distance (a lamp's own halo, not light on the ground)
// melt: solid near by, thinning away with distance to nothing at MELT_END, so that a fine pattern (the rows of a field's crop) neither
// flickers far off nor comes and goes at once; it takes its place in depth as an opaque mesh does, and is drawn after those
const double MELT_FULL = 110.0, MELT_END = 260.0;      // (web/electroliner.js, FS, has the same two)
// top: drawn over everything, with no depth test (the name boards; drawn last)
// hours: its lamps are not the town's, which go out one by one as the night goes on, but those of a place that keeps hours of its own (an amusement park): how far they have come on is
// at ENV_HOURS, not at ENV_LIT
// haze: what stands in the far layer, behind everything near (sim.cpp): none of the frame's beams reaches it
// The haze itself goes by the distance alone, one law for everything drawn (the owner, 31 December 2026: "many buildings in distance get no distance
// fog"): to HAZE_KNEE it thickens as it always did, with the square of the distance; beyond, evenly, HAZE_EVEN of the density a metre. So the ground and
// the houses near by look as before, and a tower, the houses about it, the land and the lake behind it fade together: at 4.5 km 0.59 of the contrast
// is left, at 13 km 0.23, at 32 km 0.03. (Until 0.3.48 the far layer had 0.28 of the density: a landmark jumped from a third of its contrast to nine
// tenths as it passed into that layer at 4.5 km, and stood black among pale houses.) The page's shader has the same two figures (web/electroliner.js, FS).
const double HAZE_KNEE = 2200.0, HAZE_EVEN = 0.462;
//   // sky: unlit, no fog, no depth; glow: unlit, no fog; glow and blend: fades out beyond 380 m

// gfx_begin env: proj[16] sunCol[3] skyAmb[3] gndAmb[3] fogCol[3] fogDensity lit snow hours beams[60]  (92 floats; hours: what `lit` is for a draw with DRAW_HOURS)
// snow: 1 while snow lies (the season's: world.h, season_of), else 0. A face marked as one that snow lies on (SNOW_MARK, below) is then white.
// lit: how far lamps have come on, 0 by day. In an opaque triangle a vertex's alpha is
// not transparency but a lamp's threshold: the vertex glows warm once lit exceeds it
// (0 = on from dusk to dawn, 1 = never). So windows light one by one as it gets dark.
// A lamp whose colour is strongly red glows red (tail markers); any other glows warm white.
// A lamp of a dark colour (every channel under a quarter) is a window pane: a lit room behind glass, dimmer than a bulb,
// and dimmer or brighter by its own shade (times 0.46 + 2.3 red).
// A vertex whose normal has length 2 is not a lamp but a surface a lamp lights (the walls and floor of a lit room): once
// its lamp is on it shows its own colour in warm lamplight, and no brighter. A little longer, up to 2.49, says how much of that
// light reaches it (lit_length, below): the rest of its look is what it is with the lamp out. So a floodlight fades up a wall from
// corner to corner, and by day, when no lamp is on, nothing of it is seen in the wall's colour.
// A vertex whose normal has length 3 is stained glass: lit as any surface by day (dark jewel colours), and as night falls
// (whatever its alpha, opaque or blended) glowing in its own colour, lit from within; blended, a little more see-through,
// so that the lit inside shows through it.
// Marks: a plain face's normal is 32 long in the backend's 127ths of 4, and 33 to 47 say what lies flat on a wall there:
//   1..3   so many layers up, and nothing more (a sign, a band course, a door)
//   4, 5   a window's frame, of stone or of painted wood (WIN_FRAME); its colour is that of the wall it is in
//   6, 7   a bar across its glass, of steel or of painted wood (WIN_BAR); its red and its alpha are the pane's
//   8..15  its pane (WIN_PANE, + 2 * the kind of its row, WIN_KINDS, + 1 at its far end along the wall, as one walks with the
//          wall on one's left): red is the pane's own shade, green and blue hold the wall's colour in 5, 6 and 5 bits, alpha
//          the lamp's threshold as ever
// For two things (0.3.8; the owner, 29 December 2026, by Oklahoma Avenue: "zfighting on windows"):
//   - Each layer is taken LAYER_STEP nearer in depth than it is, whatever the distance, so that what is laid on a wall can lie
//     all but flat on it. Until 0.3.7 it stood 8 to 23 cm off, to be told apart far away, and on a wall seen along its length
//     frame, glass and bars slid apart by as much as a metre.
//   - What is too small to be drawn does not blink. A long works by the track, seen along its wall from 150 m off, has two or
//     three pixels to a window and its pier: glass, frame and brick took turns in each of them with every frame. By how many
//     pixels a metre along the wall has where it is, a frame goes over into its wall and a bar into its pane where they are
//     less than a quarter of a pixel wide, and where a window with its pier has less than four the panes of a row widen until
//     they meet, in the mean colour of glass and wall: the even band that such a row is to the eye.
// And 48 (LIT_SEEN): a flat face lit on whichever of its sides one looks at (0.3.9; the owner, 29 December 2026: "bright struts
// on the side of the high tension tower towards the tracks at the bottom"). A plain face is lit as the way its corners run
// round has it turned. A strut is one strip seen from both sides, and most of those, as most posts, bars and boxes, had their
// corners the other way round: the side away from the sun stood bright and the sunny side dark. Now each of them has it.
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
const int BEAM_MAX = 4, ENV_LIT = 29, ENV_SNOW = 30, ENV_HOURS = 31, ENV_BEAM = 32, ENV_BEAM_POS = ENV_BEAM + 8, ENV_BEAM_DIR = ENV_BEAM_POS + 3 * BEAM_MAX, ENV_BEAM_COL = ENV_BEAM_DIR + 3 * BEAM_MAX, ENV_BEAM_FLOOR = ENV_BEAM_COL + 3 * BEAM_MAX, ENV_FLOATS = ENV_BEAM_FLOOR + 4 * BEAM_MAX;      // (92 floats)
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

// marks (above), with a unit normal; the page's shader (web/electroliner.js, VS) has the same numbers and colours, and:
//   LAYER_STEP = 9.5e-7 of the depth's range of 2, eight steps of a buffer of 24 bits
//   the rows of windows by kind: a works', a house's, a flat's or any other, a shop's front: metres from window to window (3.6,
//   2.9, 2.5, 4.2), half the pier between two (0.60, 0.97, 0.77, 0.35), and how much of the row is glass (0.66, 0.33, 0.38, 0.83)
// A great hall's pane (and the bars across it) has WIN_HALL added to its red: its lamps hang high up behind dirty steel sash, and it glows HALL_GLOW as strongly as
// a room's of the same shade (the owner, 31 December 2026, of a works by Oklahoma Avenue: "giant lighted walls"). No other pane's red comes near a half.
const int WIN_HALL = 128; const double HALL_GLOW = 0.62;
enum { WIN_FRAME = 4, WIN_BAR = 6, WIN_PANE = 8 }; enum { WIN_WORKS, WIN_HOUSE, WIN_FLAT, WIN_SHOP, WIN_KINDS };
const Col WIN_STONE = {206, 200, 186, 255}, WIN_WOOD = {226, 224, 214, 255}, WIN_STEEL = {97, 107, 102, 255}, WIN_GLASS = {34, 40, 46, 255};
const int LIT_SEEN = 16;
// And 49 to 52 (32 + SNOW_MARK + 1 to 4): a roof or other face that snow lies on, by a quarter, a half, three quarters or the whole of it, whitened by so much
// while env's snow is 1 (the owner, 30 December 2026: "landmarks... don't get winter snow roofs"). The marks are put on once, as a landmark is built (src/snow.h),
// so the season can change with nothing built again; the page's shader (VS) and gfx_soft.cpp have the same rule and the same white, the scene's own roofs' (src/buildings.cpp).
const int SNOW_MARK = 16; const Col SNOW_WHITE = {224, 228, 238, 255};
inline double snow_of(double length) { const int m = (int)(length / 4 * 127 + 0.5) - 32 - SNOW_MARK; return m > 0 && m < 5 ? m / 4.0 : 0.0; }
inline V3 marked(V3 n, int mark) { return mark ? n * ((32 + mark) * 4 / 127.0) : n; }
inline bool lit_seen(double length) { return (int)(length / 4 * 127 + 0.5) == 32 + LIT_SEEN; }
inline int mark_of(double length) { const int m = (int)(length / 4 * 127 + 0.5) - 32; return m > 0 && m < 16 ? m : 0; }
// From 64 on it is a surface a lamp lights (above): 64, length 2, has the whole of its lamp's light, and every step more a sixteenth less of it, down to one
// sixteenth at 79 (from 80 on it is stained glass). The page's shader (web/electroliner.js, VS) has the same two numbers.
const int LIT_WHOLE = 64, LIT_PARTS = 16;
inline double lit_length(double share) { const int less = (int)((1 - m_clamp(share, 0, 1)) * LIT_PARTS + 0.5); return (LIT_WHOLE + (less < LIT_PARTS ? less : LIT_PARTS - 1)) * 4 / 127.0; }
inline double lit_share(double length) { const int less = (int)(length / 4 * 127 + 0.5) - LIT_WHOLE; return less > 0 ? 1 - less / (double)LIT_PARTS : 1.0; }
// the colour of a marked face seen from near by, from the colour its vertices carry
inline Col mark_colour(int mark, Col c) {
    if (mark < WIN_FRAME) return c;
    if (mark < WIN_PANE) { Col own = mark == WIN_FRAME ? WIN_STONE : mark == WIN_BAR ? WIN_STEEL : WIN_WOOD; return own; }
    const int r = c.r < WIN_HALL ? c.r : c.r - WIN_HALL, g = r * 40 / 34, b = r * 46 / 34; return Col{(u8)r, (u8)(g < 62 ? g : 62), (u8)(b < 62 ? b : 62), c.a};
}

// A lamp's halo: the soft round glow about a lit lamp, drawn with the lamplight (see-through, DRAW_GLOW). It is one flat face,
// a fan of triangles about the lamp, and both backends turn it to the eye as they place its corners (the vertex stage:
// web/electroliner.js, VS, and gfx_draw in src/gfx_soft.cpp, which have the figures below too), so that it is round from wherever
// it is seen: from beside, from above, from the cab. (Up to 0.3.17 a street lamp's was four fixed discs crossed, which showed as
// a star of ovals, and a train's or a vehicle's one fixed disc facing along it, an ellipse from the side and a line edge-on.
// The owner, 29 December 2026: "they should billboard to always face the player, right, and just be a single face".)
// Every vertex of the face stands at the lamp itself; where its corner goes is said by the four bytes of its normal, which
// lamplight has no other use for (GpuVertex::n):
//   n[3]        below zero, which no surface's is: -(1 + how far off the lamp the corner lies, in 64ths of a metre). So no
//               further than 1.97 m, times the scale of the placement the mesh is drawn with: a glare that grows with distance
//               is a face of 1 m drawn larger
//   n[2]        kind * HALO_STEPS + step - 127. kind: what the lamp is, below. step: which way off the lamp the corner lies in
//               the picture, in HALO_STEPS-ths of a turn from the picture's right
//   n[0], n[1]  the lamp's axis, the way it shines (a unit vector laid flat, the eight faces of an octahedron unfolded on a
//               square: halo_axis in src/mesh.cpp)
// The corner is put so far off the lamp in the plane of the picture. Then, for its depth alone (its place in the picture and
// the run of its colour across the face are not touched), it is brought towards the eye along the line of sight:
//   - a bare lamp's and a shaded one's by HALO_LIFT, so that the lamp's own globe or lantern does not cut the middle out of it;
//   - a beam's just as far as it takes to stand clear of the plane through the lamp square to its axis (and no further than
//     HALO_FACE times its distance off the lamp): the lamp sits in the front of a car or a signal, and seen from one side the
//     half of the glow towards the eye would else lie inside the car and be cut off along a line.
// And a lamp that shines one way shows no halo from behind (the owner, the same day: "light halos shouldn't show through the back
// of the light source ideally if seen from the side, just out the front"). By the angle at the lamp between its axis and the eye:
//   HALO_BARE   a bare bulb or a globe: the same all round
//   HALO_BEAM   a lamp behind a lens in a housing (a headlight, a marker, a signal's lens, a lit face on a wall): whole within
//               45 degrees of its axis, falling smoothly to nothing at 90, where the eye is level with the lamp's face
//   HALO_SHADE  a bulb under a shade, a cap or a roof (axis: straight down): whole from below and from level with it, falling
//               to nothing 30 degrees above that, from where one looks down on the shade
// [The figures are ASSUMED: 45 and 90 degrees, 30 degrees, a quarter of a metre.] What stands before the lamp hides its halo
// as it hides the lamp, pixel by pixel, as ever; the fading with distance (DRAW_FAR or not) is as for all lamplight.
enum { HALO_BARE, HALO_BEAM, HALO_SHADE, HALO_KINDS };
const int HALO_STEPS = 48;                              // (so a rim of 48, 24, 16, 12, 8 or 6 corners; and room for five kinds)
const float HALO_MARK = 1024.0f;                        // a builder's vertex is a halo's where its normal's x is this and more: x - HALO_MARK is -n[3] - 1, y is (n[0] + 127) * 256 + n[1] + 127, z is n[2] + 127 (MeshBuilder::pack)
const double HALO_LIFT = 0.25, HALO_FACE = 12.0, HALO_BEAM_COS = 0.7071, HALO_SHADE_COS = -0.5;      // (cos 45 degrees; cos 120 degrees)
struct MeshBuilder;
// One halo about `at`, into a builder's see-through triangles. `rings` stops from the lamp out: r[0] is 0 and c[0] the colour
// and strength (alpha) at the lamp, r[k] and c[k] those of each ring, the last one the rim (its alpha 0). The rim has `sides`
// corners (an even divisor of HALO_STEPS) and the rings within it, which are much the smaller, half as many: `sides` triangles
// with two stops, twice as many with three, three times with four.
void halo(MeshBuilder& mb, V3 at, int kind, V3 axis, int sides, int rings, const double* r, const Col* c);
// ... as the trains' and the vehicles' lamps have it: `col` at `strength` at the lamp, falling evenly to nothing at r; and over
// its middle, if rc is given, the lamp's bright core: `core`, whole at the lamp and gone at rc. (Up to 0.3.17 two discs, one
// before the other.)
void halo_cored(MeshBuilder& mb, V3 at, int kind, V3 axis, double r, Col col, double strength, double rc = 0, Col core = Col{255, 255, 255, 255}, int sides = 16);
inline double halo_reach(const Vertex& v) { return v.n[0] >= HALO_MARK ? (v.n[0] - HALO_MARK) / 64.0 : 0.0; }      // how far a builder's vertex can stand off its place in the picture (a halo's corner; any other: 0)

struct Mesh { int id = 0, nOpaque = 0, nBlend = 0; float lo[3] = {0, 0, 0}, hi[3] = {0, 0, 0}; };      // lo, hi: the box its points lie in (what is not in the picture is not drawn: draw_run, src/sim.cpp)

struct MeshBuilder {
    Vec<Vertex> v;
    Vec<u32> io, ib;    // opaque and blended triangles
    u32 vert(V3 p, V3 n, Col c);
    void tri(u32 a, u32 b, u32 c, bool blend = false);
    // flat-shaded quad, corners in order around the face; normal from the winding
    void quad(V3 a, V3 b, V3 c, V3 d, Col col, bool blend = false, bool seen = false);      // (seen: lit on the side one sees, LIT_SEEN)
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
    int po = 0, pb = 0, pv = 0; bool packed = false; float b0[3] = {0, 0, 0}, b1[3] = {0, 0, 0};      // (pack: its opaque and blended indices, the vertices done, that it is done, and the box they lie in: a halo's corners wherever they may be turned to)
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
// A builder cut in two at the plane z = zc: what lies before it (z < zc) is added to `front`, the rest to `back`; a triangle
// that lies across the plane is cut there, its new corners' colours and normals found between those of the corners it had.
// The builder itself is left as it is. (The simulator's cab light: the end of a car the motorman stands in, apart from the rest.)
void mesh_cut_z(const MeshBuilder& mb, double zc, MeshBuilder& front, MeshBuilder& back);
// Every lamp of a builder put out: no opaque face of it glows after dark, or is lit by a lamp (gfx.h: the threshold a vertex
// carries in its alpha is set to never).
void mesh_lamps_out(MeshBuilder& mb);
