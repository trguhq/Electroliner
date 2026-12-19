// The lake's edge in June 1950 from Hollywood Avenue to the fill at Foster Avenue (Edgewater), where the fill for Lake Shore
// Drive, made from 1951, has since moved it 100-350 m out. The ground of today there is the fill's: src/route.cpp gives the
// wide grid's nodes there the heights of 1950 instead (the beach, and the lake's bed below its surface), src/world.cpp
// colours the beach sand, and tools/build_scene.py leaves out what stands there today (land made since 1950).
//
// From the Cook County air photograph of 1938-39 (the Illinois State Geological Survey's mosaic), read in the frame of the
// Edgewater Beach Hotel's model: u east along the street grid, which lies 1.2 degrees north of true east, v south, from the
// hotel's record point, at world (1581.6, 4515.9) on the main line's frame. Each row: v, and the u of the edge of the land
// (the lawns and trees) and of the water's edge [read off the photograph to about 5 m; June 1950's shore ASSUMED the
// same]. The rows end at the fill of 1933 at Foster Avenue (land in 1950 as today): north of v = 137 east of u = 440, its
// west edge running back from there to the south-west, a pocket of the lake between it and the beach.
#pragma once

constexpr double SHORE50_OX = 1581.6, SHORE50_OZ = 4515.9;          // the frame's origin (the hotel's record point), world x and z
constexpr double SHORE50_COS = 0.999780683, SHORE50_SIN = 0.020942419;   // the street grid's turn, 1.2 degrees
constexpr double SHORE50[][3] = {
    {-1060, 0, 22}, {-1000, 0, 27}, {-960, 2, 29}, {-900, 10, 28}, {-840, 13, 25}, {-800, 15, 30}, {-760, 12, 34}, {-720, 17, 37},
    {-680, 15, 39}, {-640, 21, 45}, {-600, 27, 49}, {-560, 37, 58}, {-520, 40, 62}, {-480, 38, 67}, {-440, 37, 69}, {-400, 36, 79},
    {-360, 35, 82}, {-320, 36, 91}, {-300, 38, 100}, {-260, 37, 120}, {-220, 38, 131}, {-180, 41, 151}, {-140, 45, 167},
    {-100, 49, 174}, {-80, 53, 186}, {-60, 55, 192}, {-40, 62, 207}, {-20, 70, 217}, {0, 77, 229}, {20, 90, 241}, {40, 102, 251},
    {60, 115, 255}, {80, 127, 260}, {120, 145, 280}, {160, 165, 305}, {200, 185, 345}, {220, 190, 360}};
constexpr int SHORE50_N = (int)(sizeof(SHORE50) / sizeof(SHORE50[0]));
constexpr double SHORE50_V0 = -1060, SHORE50_V1 = 220;               // the stretch: Hollywood Avenue to the fill at Foster Avenue
constexpr double SHORE50_BLEND_N = 160, SHORE50_BLEND_S = 60;        // beyond its ends the shore of 1950 goes over into today's
constexpr double SHORE50_EAST = 760;                                  // out to here (past today's shore everywhere) the lake is 1950's
constexpr double SHORE50_FILL_V = 137, SHORE50_FILL_U = 440, SHORE50_FILL_K = 0.64;     // the fill of 1933: v > FILL_V, u > FILL_U - FILL_K (v - FILL_V)
constexpr double SHORE50_BANK = 0.2;                              // the fill's bank, 1 in 5 up from the water to today's ground on it [ASSUMED]
// The beach's profile [ASSUMED]: from the water's edge, level with the lake's surface as the world draws it, rising 1 in 20
// (the lake's bed falling as much beyond it, so that the water's edge falls just where the table puts it) to a berm 1.2 m
// over the water, level across the beach's middle, then rising to the land behind it at the edge of the land; where the
// beach is narrow, more steeply all the way.
constexpr double SHORE50_SURFACE = 175.45;                            // world.h's LAKE_SURFACE, and the 0.05 m over it its sheet is laid at
constexpr double SHORE50_SLOPE = 0.05, SHORE50_BERM = 1.2;
