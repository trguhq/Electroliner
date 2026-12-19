"""The researched landmark files, read alike by tools/build_skyline.py and tools/build_scene.py.

Each is a JSON list of buildings, or an object whose "buildings" is that list (a file that also
describes grounds, as data/grantpark.json does)."""
import os, json
FILES = ('data/skyline.json', 'data/demolished.json', 'data/prominent.json', 'data/prominent_north.json',
         'data/prominent_wis.json', 'data/grantpark.json', 'data/skyline_mke.json', 'data/demolished_wis.json',
         'data/water_towers.json', 'data/stations.json')
def load(root):
    out = []
    for fn in FILES:
        p = os.path.join(root, fn)
        if not os.path.exists(p): continue
        d = json.load(open(p))
        out += d['buildings'] if isinstance(d, dict) else d
    return out
