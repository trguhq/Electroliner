# Data sources

| What | Source | Licence | Where it lands |
|---|---|---|---|
| Track alignment, Howard to Dempster | OpenStreetMap relation 2400823, "CTA Yellow Line: Howard → Dempster-Skokie", fetched 2026-12-14 from api.openstreetmap.org | ODbL 1.0, © OpenStreetMap contributors | `data/raw/osm_relation_2400823.osm`, `src/gen/route_howard_dempster.cpp` |
| Ground heights | USGS 3D Elevation Program, 3DEPElevation ImageServer, bare earth, about 2 m cells, NAVD88 | Public domain (US Government work) | `src/gen/route_howard_dempster.cpp`; the raster itself (19 MB) is not committed |

`src/gen/route_howard_dempster.cpp` is a database derived from OpenStreetMap and is
offered under the ODbL, not the GPL that covers the code.

## How the route table is made (`tools/build_route.py`)

1. The relation's track ways are chained into one line of 207 map nodes and
   projected to a local plane at the Howard stop (x east, z south, metres).
2. A centripetal Catmull-Rom curve through the nodes is resampled every 5 m and
   smoothed (Gaussian, sigma 12 m) to remove the kinks straight map chords leave.
   This pulls a 300 m radius curve inward by roughly 0.25 m.
3. Rail height is the ground height on the centre line. Bare-earth data shows
   the road or water under a bridge, so tagged bridges (plus 20 m each side) and
   any remaining sharp pits are bridged linearly, then the profile is smoothed
   (sigma 40 m) and raised 0.55 m for ballast, ties and rail.
4. Ground heights are sampled at 12 offsets out to 200 m either side.

## Known limits

- The alignment is today's Yellow Line. Where the CTA has moved track since 1950
  (Howard yard throat, the Skokie Shops area) this is not the 1950 line.
- Only one track is surveyed. The second is drawn 3.96 m to the left, an assumption.
- The steepest grade, 3.9% leaving Howard, is where the line drops from the
  embankment into the cut; it has not been checked against a profile drawing.
- No superelevation.
- OpenStreetMap tags one underpass and four bridges on this stretch. Roads crossing
  over the cut are not modelled.
