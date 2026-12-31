#!/usr/bin/env python3
"""The stations of an 'L' line as its record has them, for the program: data/ravenswood_1950.json -> src/gen/l_stations.cpp.

usage: python3 tools/l_stations.py [record.json [out.cpp]]

One row a station (src/ev_stations.h, LStation): the name on its signs, whether trains called, side or island platforms, and its
places in the world's metres (x east, z south): the middle, the platforms' ends, the canopy's ends, its house and, where it has
one, the house's other wing. src/ev_stations.cpp finds a row by its place, whatever the scene calls the station, and draws it with
the parts it has for the Evanston line's. Which way a house looks is worked out here: along the line or across it."""
import json, math, os, sys
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, 'data/ravenswood_1950.json'); OUT = sys.argv[2] if len(sys.argv) > 2 else os.path.join(ROOT, 'src/gen/l_stations.cpp')
LAT0, LON0, RN, RM = 42.0196566, -87.6734958, 6387724.496, 6364052.237      # the world's origin and the earth's radii there (build/route_meta.json; src/limits.cpp has the same)
def xz(p): return math.radians(p[1] - LON0) * RN * math.cos(math.radians(LAT0)), -math.radians(p[0] - LAT0) * RM
def pt(p): return '{%.2ff, %.2ff}' % xz(p)
KIND = {'brick': 'LH_BRICK', 'terra cotta': 'LH_TERRA', 'wood': 'LH_WOOD', 'stucco': 'LH_STUCCO'}
LOOK = {'north': (0, -1), 'south': (0, 1), 'east': (1, 0), 'west': (-1, 0)}
def house(h, t):
    """t: the way the line runs outward at the station"""
    if not h: return '{}'
    d = LOOK[h['faces']]; ways = {'LW_IN': (-t[0], -t[1]), 'LW_OUT': t, 'LW_RIGHT': (-t[1], t[0]), 'LW_LEFT': (t[1], -t[0])}
    way = max(ways, key=lambda k: ways[k][0] * d[0] + ways[k][1] * d[1])
    return '{%s, %s, %s, %.1ff, %.1ff, %.1ff, %s}' % (KIND[h['kind']], pt(h['front']), way, h['width'], h['depth'], h['height'], 'true' if h.get('roof') == 'gable' else 'false')
rows = []
for st in json.load(open(SRC))['stations']:
    p, c = st['platforms'], st['canopy']; a, b = xz(p['a']), xz(p['b']); l = math.dist(a, b); t = ((b[0] - a[0]) / l, (b[1] - a[1]) / l)
    wing = st['house'].get('wing'); wing = dict(st['house'], **wing) if wing else None
    rows.append('    {"%s", %s, %s, %s, %s, %s, %s, %s,\n        %s, %s},' % (st['sign'], 'true' if st['open'] else 'false', 'true' if p['kind'] == 'side' else 'false', pt(st['at']), pt(p['a']), pt(p['b']), pt(c['a']), pt(c['b']), house(st['house'], t), house(wing, t)))
with open(OUT, 'w') as f:
    f.write('// Made by tools/l_stations.py from data/%s: do not edit.\n#include "../ev_stations.h"\n\nextern const LStation L_STATIONS[] = {\n%s\n};\nextern const int NL_STATIONS = %d;\n' % (os.path.basename(SRC), '\n'.join(rows), len(rows)))
print(len(rows), 'stations ->', os.path.relpath(OUT, ROOT))
