// Tower 18, the interlocking tower inside the junction of the Loop 'L' at Lake and Wells Streets (src/tower18.cpp).
#pragma once
#include "gfx.h"

// Built with the section of the line it stands in (src/world.cpp, with the junction's tracks): the whole tower, its room and
// what stands round it into `near` (drawn while the section is within the render quality's lattice distance of the eye), a plain form into `far`, and the
// windows' glass into `own` (the section's own mesh, whose see-through faces are drawn with the scene's other glass).
// anchor: the section's origin. snow: the season's snow lies.
void tower18_build(MeshBuilder& own, MeshBuilder& near, MeshBuilder& far, int section, V3 anchor, bool snow);
