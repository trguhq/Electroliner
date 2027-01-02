#!/usr/bin/env python3
"""The rail yards west of State Street about Roosevelt Road, 1950 -> data/yards_1950.json.

On the Cook County air photograph of 29 November 1938 (ISGS frame BWQ-8-50, build/chi/, placed by
data/georef/ilhap_1938_bwq08050.json) everything west of State from Polk Street to 16th Street is
railroad: Dearborn Station's approach tracks and coach yards between Clark and State, freight
houses and tracks west of Clark to the river, and south of Roosevelt the curves of the lines
along the river. Dearborn Park and River City were built over them after 1950.

The outlines below are traced on the frame by eye (frame pixels). For each yard: whether to lay
north-south tracks in it ('tracks'), or leave it as cinders with whatever tracks today's map
still has. Long freight houses seen on the frame are given as buildings. Track counts and
spacing are ESTIMATED.
"""
import os, json, numpy as np
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
G = json.load(open(os.path.join(ROOT, 'data/georef/ilhap_1938_bwq08050.json'))); H = np.array(G['H'])
def ll(x, y): p = H @ [x, y, 1.0]; return [round(p[1] / p[2], 6), round(p[0] / p[2], 6)]
def rect(x0, y0, x1, y1): return [ll(x0, y0), ll(x1, y0), ll(x1, y1), ll(x0, y1)]
YARDS = [
    ('Dearborn Station approach and coach yards, Polk Street to Roosevelt Road', (2500, 3095, 2836, 3800), True),
    ('Tracks west of Clark Street, Polk Street to Roosevelt Road', (2262, 3100, 2492, 3800), True),
    ('Freight houses west of Clark Street, Polk Street to Roosevelt Road', (2117, 3100, 2262, 3800), False),
    ('Dearborn Station yards south of Roosevelt Road to 16th Street', (2527, 3850, 2853, 4840), True),
    ('The lines along the river west of Clark Street, Roosevelt Road to 16th Street', (2117, 3850, 2520, 4867), False),
    ('The junctions west of Clark Street south of 16th Street', (2117, 4867, 2567, 5400), False),
]
SHEDS = [   # long freight houses on the frame (pixels); one storey
    (2150, 3120, 2230, 3430), (2533, 3100, 2583, 3433), (2767, 3090, 2833, 3400),
    (2558, 4317, 2642, 4683), (2742, 4350, 2808, 4667), (2117, 4525, 2225, 4792),
]
# Milwaukee: the Milwaukee Road's yards about the Sixth Street viaduct on the county's 1951 air
# photograph (aerial_1951 image service, a window -87.9300..-87.9120 E, 43.0290..43.0395 N at
# 1800 x 1050 pixels: square pixels in degrees, so the window is exact). Traced by eye. (Their ground only: their tracks
# are traced one by one, data/valley_1951.json.)
MKE_BOX, MKE_W, MKE_H = (-87.9300, 43.0290, -87.9120, 43.0395), 1800, 1050
def mke(x, y): return [round(MKE_BOX[3] - y / MKE_H * (MKE_BOX[3] - MKE_BOX[1]), 6), round(MKE_BOX[0] + x / MKE_W * (MKE_BOX[2] - MKE_BOX[0]), 6)]
def mrect(x0, y0, x1, y1): return [mke(x0, y0), mke(x1, y0), mke(x1, y1), mke(x0, y1)]
MKE_YARDS = [
    ('Milwaukee Road yard on the north bank of the Menomonee, west of the Sixth Street viaduct', (690, 482, 1148, 600), ''),
    ('Milwaukee Road yard on the north bank of the Menomonee, east of the Sixth Street viaduct', (1196, 474, 1640, 608), ''),
    ('Yards and freight houses by the harbour slips, south-east of the viaduct', (1480, 682, 1720, 900), ''),
]
out = {'note': 'Made by tools/build_yards_1950.py from the 1938 air photograph; see the tool and docs/DATA.md.',
       'yards': [{'name': n, 'poly': rect(*r), 'tracks': 'ns' if t else ''} for n, r, t in YARDS] +
                [{'name': n, 'poly': mrect(*r), 'tracks': t} for n, r, t in MKE_YARDS],
       'sheds': [{'poly': rect(*r), 'levels': 1} for r in SHEDS],
       'sheds_px_x': [[r[0], r[2]] for r in SHEDS],
       'streets_kept': ['Roosevelt', 'Clark', 'State Street', 'Polk', '6th Street', 'Sixth Street', 'St. Paul', 'Canal Street', 'Saint Paul', 'Chase Avenue', '18th Street']}
json.dump(out, open(os.path.join(ROOT, 'data/yards_1950.json'), 'w'), indent=1)
print('%d yards, %d freight houses' % (len(YARDS) + len(MKE_YARDS), len(SHEDS)))
