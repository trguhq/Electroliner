#pragma once
// Written by tools/freight_tracks.py --cuts from the places' files ("turntable"): do not edit. The open pits of the turntables (src/world.cpp, build_turn_pits): the middle (x, z), the pit's radius,
// the height of the rails, of the under side of the bridge's deck and of the pit's floor, half the bridge's length, and the way it stands (x, z).
struct TurnPit { float x, z, r, rails, under, floor, half, tx, tz; };
static const TurnPit TURN_PITS[] = {
    {-20195.80f, -108121.90f, 14.25f, 188.67f, 187.80f, 186.10f, 13.60f, 0.75126f, -0.66000f},      // chase_yard_1950
    {0, 0, 0, 0, 0, 0, 0, 0, 0}
};
static const int NTURN_PITS = 1;
