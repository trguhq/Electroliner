// Names for the picture: the landmarks, the parks and cemeteries and the waters named on the boards Settings can show
// (src/gen/placards.cpp, made by tools/build_placards.py). x east and z south, metres from the route's origin; top: its
// height above the ground (a park's or a water's board: how high it stands). kind: the bit of sim_placards' mask that
// shows it (2 a landmark, 4 a park or cemetery, 8 a water); reach: from how far it is seen, m (0: by its height).
#pragma once
struct Placard { const char* name; float x, z, top; short kind, reach; };
extern const Placard PLACARDS[];
extern const int NPLACARDS;
