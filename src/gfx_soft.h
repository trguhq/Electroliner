// Software backend extras for native tools and tests.
#pragma once
#include "base.h"
const u8* soft_pixels();        // RGBA, top row first, of the last frame
int soft_live_meshes();
long soft_triangles_drawn();    // in the last frame
