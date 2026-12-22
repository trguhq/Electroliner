// Software backend extras for native tools and tests.
#pragma once
#include "base.h"
const u8* soft_pixels();        // RGBA, top row first, of the last frame
int soft_live_meshes();
long soft_triangles_drawn();    // in the last frame
// what the last frame handed to the backend, as a graphics card is given it (nothing is culled before this): the draws
// made, their triangles, and the vertices of the meshes they drew; and the size of every mesh held now, as the page holds
// them (20 bytes a vertex, 4 an index)
long soft_draw_calls(); long soft_triangles_sent(); long soft_vertices_sent(); long soft_live_bytes();
