// Software backend extras for native tools and tests.
#pragma once
#include "base.h"
const u8* soft_pixels();        // RGBA, top row first, of the last frame
int soft_live_meshes();
long soft_triangles_drawn();    // in the last frame
// what the last frame handed to the backend, as a graphics card is given it (nothing is culled before this): the draws
// made, their triangles, and the vertices of the meshes they drew; and the size of every mesh held now, as the page holds
// them (20 bytes a vertex, 4 an index)
long soft_draw_calls(); long soft_triangles_sent(); long soft_vertices_sent(); long soft_live_bytes(); long soft_bytes_handed(); unsigned long long soft_mesh_print(int id); int soft_mesh_corners(int id); void soft_mesh_corner(int id, int i, float* p);      // (a fingerprint of a mesh's every vertex and index; 0: no mesh)
void soft_mesh_colour(int id, int i, int* c);      // (for the tests: the colour of one corner of a mesh, red, green and blue)
// The page's backend cuts off what lies beyond the projection's far plane; this one does not unless told to (the tools'
// comparisons of what the page would show: with it off, a thing 20 km away still covers its pixels, in the haze's colour).
void soft_far_clip(bool on);
// (the tools' search for Z-fighting: tools/shot.cpp, ZFIGHT) soft_zfight(k), k > 0: from the next frame on every pixel is marked where two opaque
// faces of different lit colours lie within k times what 24 bits of depth can tell apart at that distance (never less than 2 mm); the marks,
// one byte a pixel, top row first, of the last frame
// (any: of whatever colours, which finds a thing laid twice in one place)
void soft_zfight(double k, bool any = false); const u8* soft_zfight_marks();
