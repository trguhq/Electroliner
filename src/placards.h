// Names for the picture: the landmarks named on the boards Settings can show (src/gen/placards.cpp, made by
// tools/build_placards.py). x east and z south, metres from the route's origin; top: its height above the ground.
#pragma once
struct Placard { const char* name; float x, z, top; };
extern const Placard PLACARDS[];
extern const int NPLACARDS;
