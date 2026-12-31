#!/usr/bin/env python3
"""The highest ground between the line and Lake Michigan: src/gen/far_land.cpp, a row of three numbers for every two kilometres of shore.

usage: python3 tools/far_land.py [--fetch] [--list]
  --fetch   gets the heights first: build/far_land/shore.tif, 4.7 MB (USGS 3DEP, public domain; cells of about 75 m, from Indiana Harbor to north of Milwaukee)
  --list    says what every row is

The simulator lays the lake out to the horizon behind a flat disc of far land (src/sim.cpp, build_far_ground), so that it stood in a thin line also where a rise of the ground hides it. One rule for the whole line mends that.
On lines across the land every 250 m, from the edge of the ground that is drawn (REACH from the track) to the shore, the place is looked for that stands highest to a driver's eye (EYE over the rail, with the earth's curve):
the crest. A row has the middle one of eight such lines, its crest no nearer the lake than the shore comes within a row to either side, so that what is laid through the rows stands nowhere in the water. Where the drawn ground
reaches the shore, or to within LEAST of it, as in the city, there is none. The heights are the ground's own; how much the crest is raised for the earth's curve is a matter of the eye and is done where it is drawn.
Bare ground: no trees, no houses."""
import csv, json, math, os, subprocess, sys
import numpy as np
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); TIF = os.path.join(ROOT, 'build/far_land/shore.tif'); OUT = os.path.join(ROOT, 'src/gen/far_land.cpp')
BOX, W, H = (-87.96, 41.69, -87.50, 43.26), 512, 2243      # west, south, east, north; cells
STEP, LINES = 2000, 8                    # metres from row to row; lines across the land to a row
FROM, TO = 36000, -138000                # z of the first row and of the last (metres south of the route's origin)
REACH, LEAST, EYE = 1250.0, 600.0, 2.4   # to where the ground is drawn beside the line; the least far land that has a crest; the driver's eye over the rail
LAKE = 177.05                            # what the raster holds below this is the lake (its surface is given between 175.2 and 176.9)
CURVE = 2 * 6371000.0 * 7 / 6            # twice the earth's radius, with the air's bending of light

def fetch():
    os.makedirs(os.path.dirname(TIF), exist_ok=True)
    url = ('https://elevation.nationalmap.gov/arcgis/rest/services/3DEPElevation/ImageServer/exportImage?bbox=%f,%f,%f,%f&bboxSR=4326&imageSR=4326&size=%d,%d'
           '&adjustAspectRatio=false&format=tiff&pixelType=F32&interpolation=RSP_BilinearInterpolation&f=image' % (*BOX, W, H))
    subprocess.run(['curl', '-sSf', '-m', '180', '--retry', '2', '-A', 'research-script/1.0', '-o', TIF, url], check=True)

def main():
    if '--fetch' in sys.argv: fetch()
    from PIL import Image
    v = np.asarray(Image.open(TIF), np.float32); assert v.shape == (H, W), 'another raster than this tool fetches'
    m = json.load(open(os.path.join(ROOT, 'build/route_meta.json'))); cl = math.cos(math.radians(m['lat0']))
    line = np.load(os.path.join(ROOT, 'build/route_line.npy'))[:, :2]; rail = np.array([float(r['rail']) for r in csv.DictReader(open(os.path.join(ROOT, 'build/route_profile.csv')))])
    every = max(1, int(round(50 / m['step']))); line, rail = line[::every], rail[::every][:len(line[::every])]
    def height(x, z):
        la = m['lat0'] - np.degrees(np.asarray(z, float) / m['RM']); lo = m['lon0'] + np.degrees(np.asarray(x, float) / (m['RN'] * cl))
        i = (lo - BOX[0]) / (BOX[2] - BOX[0]) * W - 0.5; j = (BOX[3] - la) / (BOX[3] - BOX[1]) * H - 0.5; i0, j0 = np.clip(i, 0, W - 2).astype(int), np.clip(j, 0, H - 2).astype(int); a, b = np.clip(i - i0, 0, 1), np.clip(j - j0, 0, 1)
        return (v[j0, i0] * (1 - a) + v[j0, i0 + 1] * a) * (1 - b) + (v[j0 + 1, i0] * (1 - a) + v[j0 + 1, i0 + 1] * a) * b
    def shore(z):      # from the open lake westward, over what is under 300 m wide: piers, breakwaters
        x = np.arange(-30000.0, 14300.0, 40.0); h = height(x, np.full(len(x), z)); at, dry = np.nan, 0
        for k in range(len(x) - 1, -1, -1):
            if h[k] < LAKE: at, dry = x[k], 0
            else: dry += 1
            if dry > 7: break
        return at
    def crest(z, xs):      # its place and height (None: no far land to speak of)
        dz = np.abs(line[:, 1] - z)
        if dz.min() < REACH - 1:
            near = dz < REACH; edge = float((line[near, 0] + np.sqrt(REACH ** 2 - dz[near] ** 2)).max()); e = float(rail[int(np.argmin(np.hypot(line[:, 0] - edge, line[:, 1] - z)))]) + EYE
        else: k = int(np.argmin(dz)); edge, e = float(line[k, 0]) + REACH, float(rail[k]) + EYE      # (beyond an end of the line: as at the end)
        if not xs - edge >= LEAST: return None
        x = np.arange(edge, xs, 40.0); h = height(x, np.full(len(x), z)); d = x - edge + REACH; k = int(np.argmax((h - d * d / CURVE - e) / d)); return float(x[k]), float(h[k])
    zs = np.arange(FROM + STEP, TO - STEP - 1, -STEP / LINES) - STEP / LINES / 2; xs = np.array([shore(z) for z in zs]); rows = []
    for z in np.arange(FROM, TO - 1, -STEP):
        own = np.abs(zs - z) < STEP / 2; far = [c for c in map(crest, zs[own], xs[own]) if c]; inland = float(np.nanmin(xs[np.abs(zs - z) < STEP]))
        x, h = np.median(np.array(far), 0) if 2 * len(far) > own.sum() else (inland, 0.0); rows.append([int(round(q)) for q in (z / 10, min(x, inland) / 10, h * 10)])
    with open(OUT, 'w') as f:
        f.write('// GENERATED by tools/far_land.py - do not edit.\n// The highest ground between the line and Lake Michigan (src/world.h). Heights: USGS 3DEP, public domain.\n#include "../world.h"\nextern const short FAR_LAND[][3] = {\n')
        for a in range(0, len(rows), 10): f.write(' ' + ' '.join('{%s},' % ','.join(map(str, r)) for r in rows[a:a + 10]) + '\n')
        f.write('};\nextern const int FAR_LANDS = %d;\n' % len(rows))
    print('%d rows, %d with far land, their crests from %.1f to %.1f m' % (len(rows), sum(r[2] > 0 for r in rows), min(r[2] for r in rows if r[2]) / 10, max(r[2] for r in rows) / 10))
    if '--list' in sys.argv:
        for r in rows: k = int(np.argmin(np.abs(line[:, 1] - r[0] * 10))); print('z %7d (%4.1f mi)  ' % (r[0] * 10, k * every * m['step'] / 1609.344) + ('crest %6d, %.1f km from the track, at %.1f m' % (r[1] * 10, (r[1] * 10 - line[k, 0]) / 1000, r[2] / 10) if r[2] else 'none: the drawn ground reaches the shore, or nearly'))
if __name__ == '__main__': main()
