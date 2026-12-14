// A route: the track centre line at even stations, with ground heights either side.
// x = east, y = up (metres above datum), z = south. Distances along the track are "s".
#pragma once
#include "base.h"

enum { SPAN_BRIDGE, SPAN_UNDERPASS };
struct RouteSpan { double s0, s1; int kind; };
struct RouteStop { const char* name; double s; };
struct RouteData {
    const char* name;
    double lat0, lon0;      // geographic position of the local origin
    double step;            // station spacing, m
    int n;                  // stations
    const double* pts;      // n * (x, y, z); y is top of rail
    int noffs;
    const float* offs;      // lateral offsets, m, + = right of travel
    const float* ground;    // n * noffs ground heights
    int nspans; const RouteSpan* spans;
    int nstops; const RouteStop* stops;
    // the wide ground: heights on a square grid, decimetres above gbase
    double gx0, gz0, gstep; int gnx, gnz; double gbase; const short* grid;
};
struct Frame { V3 p, t, r, u; };    // position, tangent, right, up

double route_length(const RouteData& rd);
Frame route_frame(const RouteData& rd, double s);
double route_ground(const RouteData& rd, double s, int k);
// 1 on a bridge, falling to 0 over `margin` metres beyond its ends
double route_bridge_weight(const RouteData& rd, double s, double margin);

// ground height from the wide grid at world (x, z)
double grid_height(const RouteData& rd, double x, double z);
// nearest point of the track to (x, z): distance along it and offset to the right
void route_locate(const RouteData& rd, double x, double z, double& s, double& lat);

extern const RouteData route_howard_dempster;
