// Where snow lies on a landmark (the owner, 30 December 2026: "landmarks... don't get winter snow roofs. i dont think any of them do. some like
// skyscrapers would not really collect snow (or not many places)"). One rule for every one of them, put on as it is built, whichever routine
// built it: its faces that snow lies on are marked (gfx.h, SNOW_MARK), and are white while the season has snow.
#pragma once
#include "gfx.h"
void snow_marks(MeshBuilder& mb, int first = 0);      // before finish(); the mesh's y is the height over the landmark's ground. first: only its opaque triangles from that one on, as though they were all (a landmark made in pieces)
